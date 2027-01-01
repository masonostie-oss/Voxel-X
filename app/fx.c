/* 0.9.6: digging cracks, particles and creature shadows, worked out here for both platforms (and the tests).
 * Drawing only: everything reads the World and the Sim (its sound events, creatures, arrows, falling blocks and
 * drops) and writes neither, and the random numbers are this file's own, so the game runs exactly the same with
 * particles on or off. Integer only (fx32), so the DSi runs it quickly. SPDX-License-Identifier: MIT */
#include "app.h"
#include "pack.h"
#include <string.h>

enum { FXK_BIT, FXK_SMOKE, FXK_FLAME, FXK_DUST, FXK_DROP, FXK_BLAST, FXK_SPARK,   /* a spark falls like a bit, and glows */
       FXK_FIREFLY, FXK_LEAF };                         /* 2.0, PC: specks over the grass at night, leaves falling in woods */
typedef struct {
    fx32 x, y, z, vx, vy, vz;                       /* blocks, and blocks a second (1/4096) */
    uint16_t age, life;                             /* ms; life 0 = a free entry */
    uint16_t col;                                   /* RGB555 */
    uint8_t kind, size;                             /* FXK_*; half its width in 1/64 blocks */
} Part;

#define POOL OW_MOST(particles)                     /* 2.0.1: the DSi keeps room for its own few, not the PC's 400 */
static Part pool[POOL];
static int ring, cap = POOL, lvl_now = -1;
static uint32_t rs = 0x2545F491u;                   /* xorshift: never the Sim's rng */
static bid_t aim_id;
static int32_t aim_x, aim_y = -1, aim_z;
static uint8_t was_wet[MOB_MAX];
static uint32_t ticks;

static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int rr(int n) { return (int)(((rnd() >> 16) * (uint32_t)n) >> 16); }   /* 0..n-1, no divide (the DSi has none) */
static fx32 rf(fx32 lo, fx32 hi) { return lo + (fx32)(((rnd() >> 16) * (uint32_t)(hi - lo)) >> 16); }   /* lo..hi, hi - lo < 65536 */

void fx_reset(void)
{
    memset(pool, 0, sizeof(pool));
    memset(was_wet, 0, sizeof(was_wet));
    ring = 0;
    aim_y = -1;
}

int fx_count(void)
{
    int i, n = 0;
    for (i = 0; i < cap; i++) n += pool[i].life != 0;
    return n;
}

/* the room and how many come: All, a third as many (Fewer), or the DSi's few */
static void set_level(int level)
{
    int c = level == FX_DSI ? FX_PART_DS : level == FX_FEWER ? FX_PART_PC / 3 : FX_PART_PC;
    if (c > POOL) c = POOL;
    if (level == lvl_now) return;
    lvl_now = level;
    if (c != cap || level == FX_OFF) { memset(pool, 0, sizeof(pool)); ring = 0; }
    cap = c;
}
static int many(int n, int level)
{
    if (level == FX_OFF) return 0;
    if (level == FX_DSI) return (n + 3) / 4;
    if (level == FX_FEWER) return (n + 2) / 3;
    return n;
}

static Part *spawn(int kind, fx32 x, fx32 y, fx32 z, int life_ms, int size, uint16_t col)
{
    Part *p = &pool[ring];
    ring = ring + 1 >= cap ? 0 : ring + 1;           /* full: the oldest gives way */
    p->x = x; p->y = y; p->z = z;
    p->vx = p->vy = p->vz = 0;
    p->age = 0;
    p->life = (uint16_t)(life_ms < 1 ? 1 : life_ms);
    p->kind = (uint8_t)kind;
    p->size = (uint8_t)size;
    p->col = col;
    return p;
}

/* ---------------------------------------------------------------- colours */
/* four colours from each block texture, made the first time a block of it breaks */
static uint16_t tpal[T_COUNT][4];
static uint8_t tdone[T_COUNT];
static uint16_t tex_colour(int t)
{
    static uint32_t rev;
    if (rev != pack_rev()) { memset(tdone, 0, sizeof(tdone)); rev = pack_rev(); }   /* 1.9.7: another texture pack */
    if (t < 0 || t >= T_COUNT) return COL(16, 16, 16);
    if (!tdone[t]) {
        static uint16_t px[256];
        static const uint8_t AT[4] = { 0x37, 0x6A, 0xA5, 0xC9 };   /* spread over the picture */
        int k, i;
        pack_tex(t, px);
        for (k = 0; k < 4; k++) {
            tpal[t][k] = COL(16, 16, 16);
            for (i = 0; i < 256; i++) {               /* the first drawn texel from there on */
                uint16_t c = px[(AT[k] + i * 7) & 255];
                if (c & 0x8000) { tpal[t][k] = c | 0x8000; break; }
            }
        }
        tdone[t] = 1;
    }
    return tpal[t][rr(4)];
}
static uint16_t mat_colour(int mat)                 /* when the block is gone and unknown: its sound's stuff */
{
    static const uint16_t C[MAT_COUNT] = { COL(15, 15, 15), COL(18, 13, 7), COL(17, 12, 8), COL(9, 19, 6), COL(27, 25, 17),
                                           COL(24, 28, 30), COL(28, 28, 28), COL(30, 31, 31), COL(24, 24, 25) };
    uint16_t c = C[(mat & 15) < MAT_COUNT ? mat & 15 : 0];   /* 1.5 sweep: a wood rides in the high bits */
    int d = rr(5) - 2, r = (c & 31) + d, g = ((c >> 5) & 31) + d, b = ((c >> 10) & 31) + d;
    r = r < 0 ? 0 : r > 31 ? 31 : r; g = g < 0 ? 0 : g > 31 ? 31 : g; b = b < 0 ? 0 : b > 31 ? 31 : b;
    return COL(r, g, b);
}
static uint16_t grey(int lo, int hi) { int v = lo + rr(hi - lo + 1); return COL(v, v, v); }

/* ---------------------------------------------------------------- bursts */
/* bits of a block flying out from it: when it breaks (n many, from all of it) */
static void bits(bid_t id, int mat, int32_t x, int32_t y, int32_t z, int n)
{
    int t = id ? BLOCKS[id].tex[0] : -1;
    while (n-- > 0) {
        fx32 ox = rf(512, 3584), oy = rf(512, 3584), oz = rf(512, 3584);
        Part *p = spawn(FXK_BIT, FXI(x) + ox, FXI(y) + oy, FXI(z) + oz, 500 + rr(700), 3 + rr(3),
                        id ? tex_colour(t) : mat_colour(mat));
        p->vx = (ox - 2048) * 3 / 2 + rf(-1200, 1200);
        p->vz = (oz - 2048) * 3 / 2 + rf(-1200, 1200);
        p->vy = (oy - 2048) + rf(2048, 7000);
    }
}

/* a chip knocked off the face of the dug block that faces the eye */
static void chip(bid_t id, int mat, int32_t x, int32_t y, int32_t z, fx32 ex, fx32 ey, fx32 ez)
{
    fx32 c[3], d[3], o[3];
    int a, k, t = id ? BLOCKS[id].tex[0] : -1;
    Part *p;
    c[0] = FXI(x) + 2048; c[1] = FXI(y) + 2048; c[2] = FXI(z) + 2048;
    d[0] = ex - c[0]; d[1] = ey - c[1]; d[2] = ez - c[2];
    a = 0;
    for (k = 1; k < 3; k++) if ((d[k] < 0 ? -d[k] : d[k]) > (d[a] < 0 ? -d[a] : d[a])) a = k;
    for (k = 0; k < 3; k++) o[k] = c[k] + rf(-1843, 1843);
    o[a] = c[a] + (d[a] < 0 ? -2150 : 2150);        /* just out from the face */
    p = spawn(FXK_BIT, o[0], o[1], o[2], 300 + rr(400), 2 + rr(2), id ? tex_colour(t) : mat_colour(mat));
    p->vx = rf(-2000, 2000); p->vz = rf(-2000, 2000); p->vy = rf(1000, 4000);
    if (a != 1) { if (a == 0) p->vx = d[0] < 0 ? -2500 : 2500; else p->vz = d[2] < 0 ? -2500 : 2500; }
}

static void smoke(fx32 x, fx32 y, fx32 z, int big)
{
    Part *p = spawn(FXK_SMOKE, x, y, z, big ? 1600 + rr(900) : 1100 + rr(700), big ? 5 + rr(4) : 3 + rr(2),
                    big ? grey(10, 17) : grey(6, 12));
    p->vx = rf(-300, 300); p->vz = rf(-300, 300); p->vy = rf(2400, 4000);
}

static void flame(fx32 x, fx32 y, fx32 z)
{
    Part *p = spawn(FXK_FLAME, x, y, z, 350 + rr(300), 2, rr(3) ? COL(31, 22, 6) : COL(31, 29, 14));
    p->vy = rf(300, 900);
}

static void dust(fx32 x, fx32 y, fx32 z, int power)
{
    int r = 12 + power + rr(4);
    Part *p = spawn(FXK_DUST, x, y, z, 500 + rr(500), 2, COL(r > 31 ? 31 : r, 1 + rr(3), 1));
    p->vy = rf(100, 500);
}

/* 1.9.8: a lick of soul flame, cold blue */
static void soul(fx32 x, fx32 y, fx32 z, fx32 spread)
{
    Part *p = spawn(FXK_FLAME, x + rf(-spread, spread), y + rf(-spread, spread), z + rf(-spread, spread), 300 + rr(350), 2, rr(3) ? COL(12, 27, 28) : COL(25, 31, 31));
    p->vy = rf(300, 1500);
}

/* a big puff cloud: TNT (r 2 blocks) and small ones (r 1) */
static void blast(fx32 x, fx32 y, fx32 z, int r, int n)
{
    while (n-- > 0) {
        fx32 dx = rf(-FX_ONE, FX_ONE), dy = rf(-FX_ONE, FX_ONE), dz = rf(-FX_ONE, FX_ONE);
        Part *p = spawn(FXK_BLAST, x + dx * r, y + dy * r, z + dz * r, 700 + rr(1000), 6 + rr(7) + r * 2,
                        rr(4) ? grey(20, 29) : grey(9, 14));
        p->vx = dx * 3; p->vy = dy * 2 + 2000; p->vz = dz * 3;
    }
}

/* droplets thrown up from the water's top above (x, y, z) */
static void splash(const World *w, int32_t x, int32_t y, int32_t z, int n)
{
    int k;
    fx32 top;
    for (k = 0; k < 4 && BLOCKS[world_get(w, x, y + 1, z)].liquid == LIQ_WATER; k++) y++;
    top = FXI(y + 1) - 512;
    while (n-- > 0) {
        Part *p = spawn(FXK_DROP, FXI(x) + rf(0, FX_ONE), top, FXI(z) + rf(0, FX_ONE), 500 + rr(400), 2 + rr(2),
                        rr(3) ? COL(22, 26, 31) : COL(29, 30, 31));
        p->vx = rf(-2400, 2400); p->vz = rf(-2400, 2400); p->vy = rf(6000, 11000);
    }
}

static fx32 dist_max(fx32 dx, fx32 dy, fx32 dz)
{
    dx = dx < 0 ? -dx : dx; dy = dy < 0 ? -dy : dy; dz = dz < 0 ? -dz : dz;
    return dx > dy ? (dx > dz ? dx : dz) : (dy > dz ? dy : dz);
}

void fx_aim(const World *w, int32_t x, int32_t y, int32_t z)
{
    aim_x = x; aim_y = y; aim_z = z;
    aim_id = world_get(w, x, y, z);
}

void fx_sound(const World *w, const SoundEv *e, int n, fx32 ex, fx32 ey, fx32 ez, int level)
{
    fx32 far = level == FX_DSI ? FXI(24) : FXI(48);
    int i;
    set_level(level);
    if (level == FX_OFF) return;
    for (i = 0; i < n; i++) {
        fx32 x = FXI(e[i].x) + 2048, y = FXI(e[i].y) + 2048, z = FXI(e[i].z) + 2048;
        int k;
        bid_t id;
        if (dist_max(x - ex, y - ey, z - ez) > far) continue;
        switch (e[i].id) {
        case SND_BREAK:                              /* the block is gone now: the one aimed at, else its sound's stuff */
            id = e[i].x == aim_x && e[i].y == aim_y && e[i].z == aim_z ? aim_id : 0;
            bits(id, e[i].arg, e[i].x, e[i].y, e[i].z, many(32, level));
            break;
        case SND_DIG:
            id = world_get(w, e[i].x, e[i].y, e[i].z);
            if (id == B_AIR || BLOCKS[id].liquid) id = 0;   /* a boat or minecart being hit: its stuff */
            for (k = many(3, level); k > 0; k--) chip(id, e[i].arg, e[i].x, e[i].y, e[i].z, ex, ey, ez);
            break;
        case SND_EXPLODE:
            blast(x, y, z, e[i].arg ? 1 : 2, many(e[i].arg ? 16 : 48, level));
            break;
        case SND_SPLASH:
            splash(w, e[i].x, e[i].y, e[i].z, many(e[i].arg ? 6 : 20, level));
            break;
        case SND_FIZZ:                               /* lava meets water, a torch washed off, a fire put out */
            for (k = many(8, level); k > 0; k--) smoke(x + rf(-1600, 1600), y + rf(0, 1600), z + rf(-1600, 1600), 1);
            break;
        case SND_FIREBALL:                           /* 1.9.8: a soul flame goes out */
            if (e[i].arg == 2) for (k = many(14, level); k > 0; k--) soul(x, y, z, 2400);
            break;
        case SND_FIRE:
            if (level != FX_DSI || (rnd() & 1)) smoke(x + rf(-1600, 1600), y + rf(0, 2400), z + rf(-1600, 1600), 1);
            break;
        case SND_MOB_DEATH:                          /* a creature goes in a white puff, as in Beta */
            for (k = many(12, level); k > 0; k--) {
                Part *p = spawn(FXK_BLAST, x + rf(-2400, 2400), y - 2048 + rf(0, 6000), z + rf(-2400, 2400),
                                500 + rr(500), 4 + rr(4), grey(24, 31));
                p->vx = rf(-1200, 1200); p->vy = rf(400, 2000); p->vz = rf(-1200, 1200);
            }
            break;
        default: break;
        }
    }
}

/* ---------------------------------------------------------------- now and then: torches, fire, furnaces, redstone */
enum { FXE_NONE, FXE_TORCH, FXE_RTORCH, FXE_FIRE, FXE_FURNACE, FXE_WIRE, FXE_LAVA, FXE_PORTAL, FXE_SPAWNER, FXE_LEAVES, FXE_BUSH };
static uint8_t emit[STATE_MAX];                     /* FXE_* | detail << 4 */
static int emit_ok;
static void emit_init(void)
{
    int id;
    for (id = 0; id < STATE_COUNT && id < STATE_MAX; id++) {
        const BlockInfo *b = &BLOCKS[id];
        int base = state_base((bid_t)id), k = FXE_NONE, d = 0;
        if (base == B_TORCH) {
            k = FXE_TORCH;
            d = b->shape >= SHAPE_TORCH_S && b->shape <= SHAPE_TORCH_W ? 1 + b->shape - SHAPE_TORCH_S : 0;
        } else if (base == B_REDSTONE_TORCH && b->emit) {
            k = FXE_RTORCH;
            d = b->shape >= SHAPE_TORCH_S && b->shape <= SHAPE_TORCH_W ? 1 + b->shape - SHAPE_TORCH_S : 0;
        } else if (base == B_FIRE) k = FXE_FIRE;
        else if (base == B_FURNACE && b->emit) {
            int f;
            k = FXE_FURNACE;
            for (f = 0; f < 6; f++) if (b->tex[f] == T_FURNACE_LIT) d = f;
        } else if (base == B_WIRE && b->level) { k = FXE_WIRE; d = b->level; }
        else if (b->liquid == LIQ_LAVA && b->level == 0) k = FXE_LAVA;
        else if (base == B_PORTAL) k = FXE_PORTAL;
        else if (base == B_SPAWNER) k = FXE_SPAWNER;
        else if (base == B_FIREFLY_BUSH) k = FXE_BUSH;
        else if (IS_LEAVES(base) && WOOD_OF(base) != WOOD_SPRUCE && WOOD_OF(base) != WOOD_JUNGLE) k = FXE_LEAVES;   /* needles and big wet leaves stay on */
        emit[id] = (uint8_t)(k | d << 4);
    }
    emit_ok = 1;
}

/* ---------------------------------------------------------------- 2.0: fireflies and falling leaves (PC) */
#define FLIES_MOST 32                               /* alive at once with Particles on All, by grass; twice that in a swamp */
#define LEAVES_MOST 36
static int n_flies, n_leaves, flies_on;             /* alive now, and whether it is a night for them; counted each tick */

static void firefly(const World *w, fx32 x, fx32 y, fx32 z)
{
    if (world_get(w, fx_floor(x), fx_floor(y), fx_floor(z)) != B_AIR) return;
    spawn(FXK_FIREFLY, x, y, z, 3500 + rr(3500), 2, rr(3) ? COL(27, 31, 9) : COL(31, 29, 11));
    n_flies++;
}

/* one goes up here and there round the player: over grass under the open sky, on a dry night, in lands neither cold nor bare */
static void flies_tick(const World *w, int32_t px, int32_t py, int32_t pz, int level)
{
    int32_t x = px + rr(29) - 14, z = pz + rr(29) - 14, y;
    const Land *l;
    int k, most = many(FLIES_MOST, level);
    if (!flies_on || n_flies >= most * 2) return;
    for (y = py + 6, k = 0; k < 14 && world_get(w, x, y, z) != B_GRASS; k++) y--;
    if (k == 14 || (world_light(w, x, y + 2, z) >> 4) < 14) return;
    l = land_of(gen_biome_at(w->seed, w->gen, x, z));
    if (!(l->flags & LF_GRASSY) || (l->flags & (LF_SNOWY | LF_DRY))) return;
    if (n_flies >= most && l != land_of(BIOME_SWAMP)) return;
    firefly(w, FXI(x) + rf(0, FX_ONE), FXI(y + 1) + rf(1600, 9000), FXI(z) + rf(0, FX_ONE));
}

static void leaf(const World *w, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int t = BLOCKS[id].tex[2];
    uint16_t col = tex_colour(t), k;
    const Column *c;
    if (world_get(w, x, y - 1, z) != B_AIR || world_get(w, x, y - 2, z) != B_AIR || n_leaves >= many(LEAVES_MOST, lvl_now)) return;
    if (tint_kind(t) && (c = world_column(w, floor_shift(x, 4), floor_shift(z, 4))) != NULL) {   /* the land's own leaf colour */
        k = c->tint[tint_kind(t) - 1][(z & 15) * TINT_N + (x & 15)];
        col = COL((col & 31) * (k & 31) / 31, (col >> 5 & 31) * (k >> 5 & 31) / 31, (col >> 10 & 31) * (k >> 10 & 31) / 31);
    }
    spawn(FXK_LEAF, FXI(x) + rf(300, 3800), FXI(y) - 200, FXI(z) + rf(300, 3800), 14000, 4 + rr(2), col)->vy = -rf(2900, 4700);
    n_leaves++;
}

static void ambient_at(const World *w, int32_t x, int32_t y, int32_t z, int e)
{
    /* the top of a torch: standing, or leaning out from a wall to the north, south, west or east (its box's middle) */
    static const int16_t TOP[5][3] = { { 2048, 2867, 2048 }, { 2048, 3768, 1024 }, { 2048, 3768, 3072 },
                                       { 1024, 3768, 2048 }, { 3072, 3768, 2048 } };
    static const int8_t OUT[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    fx32 bx = FXI(x), by = FXI(y), bz = FXI(z);
    int d = e >> 4;
    switch (e & 15) {
    case FXE_TORCH:
        if (d > 4) d = 0;
        smoke(bx + TOP[d][0], by + TOP[d][1], bz + TOP[d][2], 0);
        flame(bx + TOP[d][0], by + TOP[d][1], bz + TOP[d][2]);
        break;
    case FXE_RTORCH:
        if (d > 4) d = 0;
        dust(bx + TOP[d][0] + rf(-300, 300), by + TOP[d][1] - 400 + rf(0, 400), bz + TOP[d][2] + rf(-300, 300), 15);
        break;
    case FXE_FIRE:
        smoke(bx + rf(0, FX_ONE), by + rf(1024, 4096), bz + rf(0, FX_ONE), 1);
        if (rnd() & 1) smoke(bx + rf(0, FX_ONE), by + rf(1024, 4096), bz + rf(0, FX_ONE), 1);
        break;
    case FXE_FURNACE: {                              /* at its lit front, low down: smoke and a lick of flame */
        fx32 px = bx + 2048 + OUT[d][0] * 2150, pz = bz + 2048 + OUT[d][2] * 2150, py = by + rf(400, 2400);
        if (OUT[d][0]) pz += rf(-1200, 1200); else px += rf(-1200, 1200);
        smoke(px, py, pz, 0);
        flame(px, py, pz);
        break;
    }
    case FXE_WIRE:
        dust(bx + rf(400, 3700), by + rf(100, 500), bz + rf(400, 3700), d);
        break;
    case FXE_LAVA:                                   /* a spark now and then from open lava */
        if (rr(6) == 0 && world_get(w, x, y + 1, z) == B_AIR) {
            Part *p = spawn(FXK_SPARK, bx + rf(0, FX_ONE), by + FX_ONE, bz + rf(0, FX_ONE), 900 + rr(600), 2, COL(31, 18 + rr(8), 3));
            p->vx = rf(-1200, 1200); p->vz = rf(-1200, 1200); p->vy = rf(5000, 9000);
        }
        break;
    case FXE_PORTAL: {                               /* purple specks drifting out of a portal */
        Part *p = spawn(FXK_DUST, bx + rf(0, FX_ONE), by + rf(0, FX_ONE), bz + rf(0, FX_ONE), 800 + rr(700), 2,
                        rr(2) ? COL(20, 6, 28) : COL(27, 14, 31));
        p->vx = rf(-900, 900); p->vy = rf(-600, 900); p->vz = rf(-900, 900);
        break;
    }
    case FXE_LEAVES:                                 /* 2.0 */
        if (lvl_now != FX_DSI && !rr(12)) leaf(w, x, y, z, world_get(w, x, y, z));
        break;
    case FXE_BUSH:                                   /* 2.0: where they live: more of them, close by */
        if (flies_on && n_flies < many(FLIES_MOST * 2, lvl_now)) firefly(w, bx + rf(-6000, 10000), by + rf(1500, 8000), bz + rf(-6000, 10000));
        break;
    case FXE_SPAWNER:                                /* a spawner's cage smokes and flickers */
        smoke(bx + rf(400, 3700), by + rf(400, 3700), bz + rf(400, 3700), 0);
        flame(bx + rf(600, 3500), by + rf(600, 3500), bz + rf(600, 3500));
        break;
    default: break;
    }
}

void fx_crumbs(const World *w, const Sim *s, item_t it, int level)
{
    static uint16_t px[256];
    const Player *pl = &YOU_IN(s).pl;
    uint16_t up = (uint16_t)pl->pitch;
    fx32 cp = fx_cos(up), x = pl->x + fx_mul(fx_mul(fx_sin(pl->yaw), cp), 1800), y = pl->y + EYE_H + fx_mul(fx_sin(up), 1800) - 700,
         z = pl->z + fx_mul(fx_mul(fx_cos(pl->yaw), cp), 1800);
    int k, i;
    (void)w;
    set_level(level);
    if (level == FX_OFF || it < I_STICK || it >= I_END) return;
    pack_icon(it, px);
    for (k = many(9, level); k > 0; k--) {
        uint16_t c = COL(20, 14, 8);
        Part *p;
        for (i = 0; i < 8; i++) { uint16_t t = px[(4 + rr(8)) * 16 + 4 + rr(8)]; if (t & 0x8000) { c = t; break; } }
        p = spawn(FXK_BIT, x + rf(-500, 500), y + rf(-300, 300), z + rf(-500, 500), 350 + rr(300), 1 + rr(2), c);
        p->vx = rf(-1500, 1500); p->vz = rf(-1500, 1500); p->vy = rf(500, 3500);
    }
}

void fx_tick(const World *w, const Sim *s, int level)
{
    const Player *pl = &YOU_IN(s).pl;
    int32_t px = fx_floor(pl->x), py = fx_floor(pl->y + EYE_H), pz = fx_floor(pl->z);
    int i, n, r, sh;
    fx32 ex = pl->x, ey = pl->y + EYE_H, ez = pl->z;
    ticks++;
    fx_sound(w, s->snd, s->snd_n, ex, ey, ez, level);
    for (i = 0; i < MOB_MAX; i++) {                  /* a creature falling into water splashes */
        const Mob *m = &s->mob[i];
        int wet = m->health && m->b.in_water == LIQ_WATER;
        if (wet && !was_wet[i] && m->b.vy < -400 && level != FX_OFF
            && dist_max(m->b.x - ex, m->b.y - ey, m->b.z - ez) < FXI(level == FX_DSI ? 24 : 48))
            splash(w, fx_floor(m->b.x), fx_floor(m->b.y), fx_floor(m->b.z), many(12, level));
        was_wet[i] = (uint8_t)wet;
    }
    if (level == FX_OFF) return;
    for (i = 0; i < ARROW_MAX; i++) {                /* 0.7: a soul flame leaves licks of itself behind */
        const Arrow *a = &s->arrow[i];
        if (!a->age || (a->from != ARROW_FIREBALL && a->from != ARROW_FIREBALL_BACK)) continue;
        if ((level == FX_DSI && (ticks & 1)) || dist_max(a->x - ex, a->y - ey, a->z - ez) > FXI(32)) continue;
        soul(a->x, a->y, a->z, 1024);
    }
    for (i = 0; i < ARROW_MAX; i++) {                /* 1.9.8: a signal flare: red sparks falling, smoke rising */
        const Arrow *a = &s->arrow[i];
        Part *p;
        if (!a->age || a->from != ARROW_FLARE || (level == FX_DSI && (ticks & 3)) || dist_max(a->x - ex, a->y - ey, a->z - ez) > FXI(64)) continue;
        p = spawn(FXK_FLAME, a->x + rf(-600, 600), a->y + rf(-600, 600), a->z + rf(-600, 600), 500 + rr(500), 2, rr(3) ? COL(31, 8, 5) : COL(31, 24, 14));
        p->vx = rf(-1500, 1500); p->vy = rf(-2500, 800); p->vz = rf(-1500, 1500);
        if (!(ticks & 3)) smoke(a->x, a->y, a->z, 0);
    }
    for (i = 0; i < FALL_MAX; i++) {                 /* lit TNT smokes from its top */
        const Fall *f = &s->fall[i];
        if (f->id != B_TNT || (level == FX_DSI && (ticks & 3)) || dist_max(f->x - ex, f->y - ey, f->z - ez) > FXI(32)) continue;
        smoke(f->x, f->y + FX_ONE + 200, f->z, 0);
    }
    /* Beta's way: blocks picked at random around the eye now and then show they are lit. The DSi looks nearer, less */
    if (!emit_ok) emit_init();
    if (level != FX_DSI) {                           /* 2.0 */
        flies_on = sky_dark(s->time) >= 6 && !s->raining;
        for (n_flies = n_leaves = i = 0; i < cap; i++) if (pool[i].life) { n_flies += pool[i].kind == FXK_FIREFLY; n_leaves += pool[i].kind == FXK_LEAF; }
        flies_tick(w, px, py, pz, level);
    } else flies_on = 0;
    n = level == FX_DSI ? 64 : level == FX_FEWER ? 200 : 600;
    r = level == FX_DSI ? 8 : 16;
    sh = level == FX_DSI ? 4 : 5;
    for (i = 0; i < n; i++) {
        uint32_t h = rnd();
        int32_t x = px + (int32_t)(h & ((1u << sh) - 1)) - r, y = py + (int32_t)((h >> 10) & ((1u << sh) - 1)) - r;
        int32_t z = pz + (int32_t)((h >> 20) & ((1u << sh) - 1)) - r;
        bid_t id;
        if (y < W_Y0(w) || y >= W_Y1(w)) continue;
        id = world_get(w, x, y, z);
        if (id < STATE_MAX && emit[id]) ambient_at(w, x, y, z, emit[id]);
    }
}

/* ---------------------------------------------------------------- moving */
static int solid_at(const World *w, fx32 x, fx32 y, fx32 z)
{
    bid_t id = world_get(w, fx_floor(x), fx_floor(y), fx_floor(z));
    return BLOCKS[id].solid && BLOCKS[id].shape == SHAPE_CUBE;
}

void fx_move(const World *w, int ms)
{
    int i, k1000, k600, k900, k250, g_bit, g_drop;
    if (ms > 100) ms = 100;
    if (ms <= 0) return;
    /* each frame's steps as fractions of 65536 once, so each particle multiplies and shifts (no divide on the DSi) */
    k1000 = ms * 65536 / 1000; k600 = ms * 65536 / 600; k900 = ms * 65536 / 900; k250 = ms * 65536 / 250;
    g_bit = 16 * 4096 * ms / 1000; g_drop = 22 * 4096 * ms / 1000;
    for (i = 0; i < cap; i++) {
        Part *p = &pool[i];
        fx32 nx, ny, nz;
        if (!p->life) continue;
        if (p->age + ms >= p->life) { p->life = 0; continue; }
        p->age = (uint16_t)(p->age + ms);
        switch (p->kind) {
        case FXK_BIT: case FXK_DROP: case FXK_SPARK:   /* falling, a little drag */
            p->vy -= p->kind == FXK_DROP ? g_drop : g_bit;
            p->vx -= (p->vx * k1000) >> 16; p->vz -= (p->vz * k1000) >> 16;
            break;
        case FXK_SMOKE:                              /* rising, slowing to a drift */
            p->vx -= (p->vx * k600) >> 16; p->vz -= (p->vz * k600) >> 16; p->vy -= ((p->vy - 1200) * k900) >> 16;
            break;
        case FXK_BLAST:                              /* thrown out fast, stopping soon, then rising */
            p->vx -= (p->vx * k250) >> 16; p->vz -= (p->vz * k250) >> 16; p->vy -= ((p->vy - 1000) * k250) >> 16;
            break;
        case FXK_FIREFLY: {                          /* wandering slowly, each its own way */
            uint32_t a = p->age + (uint32_t)i * 7919u;
            p->vx = fx_sin((uint16_t)(a * 13)) * 2 / 5; p->vz = fx_cos((uint16_t)(a * 11)) * 2 / 5; p->vy = fx_sin((uint16_t)(a * 23)) / 4;
            break;
        }
        case FXK_LEAF:                               /* swaying down; vy 0: it lies on the ground */
            p->vx = p->vy ? fx_sin((uint16_t)(p->age * 30 + i * 9973)) * 2 / 3 + 500 : 0;
            p->vz = p->vy ? fx_cos((uint16_t)(p->age * 25 + i * 6131)) / 2 : 0;
            break;
        default:                                     /* flames and dust: slow */
            break;
        }
        nx = p->x + ((p->vx * k1000) >> 16);
        ny = p->y + ((p->vy * k1000) >> 16);
        nz = p->z + ((p->vz * k1000) >> 16);
        if (p->kind == FXK_BIT || p->kind == FXK_DROP || p->kind == FXK_SPARK) {   /* they land, and slide to a stop */
            if (solid_at(w, p->x, ny, p->z)) {
                if (p->kind == FXK_DROP) { p->life = 0; continue; }
                ny = p->vy < 0 ? FXI(fx_floor(ny) + 1) + 16 : p->y;
                p->vy = 0; p->vx /= 2; p->vz /= 2;
            }
            if (solid_at(w, nx, ny, nz)) { nx = p->x; nz = p->z; p->vx = p->vz = 0; }
            if (p->kind == FXK_DROP && p->vy < 0 && BLOCKS[world_get(w, fx_floor(nx), fx_floor(ny), fx_floor(nz))].liquid) {
                p->life = 0;
                continue;
            }
        }
        if (p->kind == FXK_FIREFLY && world_get(w, fx_floor(nx), fx_floor(ny), fx_floor(nz)) != B_AIR) continue;   /* it turns back */
        if (p->kind == FXK_LEAF && p->vy) {
            if (solid_at(w, nx, p->y, nz)) { nx = p->x; nz = p->z; }
            if (solid_at(w, nx, ny, nz) || BLOCKS[world_get(w, fx_floor(nx), fx_floor(ny), fx_floor(nz))].liquid) {   /* down: it lies a moment, and fades */
                ny = FXI(fx_floor(ny) + 1) + (solid_at(w, nx, ny, nz) ? 90 : -400);
                p->vy = 0;
                if (p->life > p->age + 2400) p->life = (uint16_t)(p->age + 2400);
            }
        }
        p->x = nx; p->y = ny; p->z = nz;
    }
}

/* ---------------------------------------------------------------- quads */
/* 1.9.9: the light: four faces one on the other, fading upward, turned to the eye. Never drawn further than 22 blocks off (the
 * DSi's corners reach 32), but that way: it is there to walk toward */
static int beam_on;
static fx32 beam_at[3];
void fx_beam(int on, fx32 x, fx32 y, fx32 z) { beam_on = on; beam_at[0] = x; beam_at[1] = y; beam_at[2] = z; }
static int beam_quads(const Scene *s, FxQuad out[])
{
    static const uint8_t A_[4] = { 17, 13, 9, 4 };
    fx32 d[3], m, wx = -fx_cos(s->yaw) / 4, wz = fx_sin(s->yaw) / 4, lo, hi;
    int i, c;
    for (i = 0; i < 3; i++) d[i] = beam_at[i] - (i == 0 ? s->ex : i == 1 ? s->ey : s->ez);
    m = dist_max(d[0], 0, d[2]);
    if (m > FXI(22)) for (i = 0; i < 3; i++) d[i] = (d[i] >> 4) * (FXI(22) >> 4) / (m >> 8);
    lo = d[1] < -FXI(20) ? -FXI(20) : d[1];
    for (i = 0; i < 4; i++, lo = hi) {
        hi = lo + FXI(5);
        for (c = 0; c < 4; c++) {
            int right = c == 1 || c == 2;
            out[i].q[c][0] = d[0] + (right ? wx : -wx); out[i].q[c][1] = c >= 2 ? hi : lo; out[i].q[c][2] = d[2] + (right ? wz : -wz);
        }
        out[i].col = COL(31, 28, 13); out[i].alpha = A_[i]; out[i].light = 15;
    }
    return 4;
}

int fx_particle_quads(const Scene *s, int most, FxQuad out[])
{
    fx32 sy = fx_sin(s->yaw), cy = fx_cos(s->yaw), sp = fx_sin((uint16_t)s->pitch), cp = fx_cos((uint16_t)s->pitch);
    fx32 R[3], U[3], F[3], far = s->fx == FX_DSI ? FXI(24) : FXI(48);
    int i, n = 0, k, c;
    if (beam_on && most >= 4) n = beam_quads(s, out);
    if (s->fx == FX_OFF || most <= n) return n;
    R[0] = -cy; R[1] = 0; R[2] = sy;                 /* the eye's right, up and ahead */
    U[0] = -fx_mul(sy, sp); U[1] = cp; U[2] = -fx_mul(cy, sp);
    F[0] = fx_mul(sy, cp); F[1] = sp; F[2] = fx_mul(cy, cp);
    k = ring;                                        /* newest first, so a short budget keeps the fresh ones */
    for (i = 0; i < cap && n < most; i++) {
        const Part *p;
        k = k ? k - 1 : cap - 1;
        p = &pool[k];
        fx32 d[3], h, rx, rz, ux, uy, uz;
        int gx, gy;
        FxQuad *o;
        int a;
        if (!p->life) continue;
        d[0] = p->x - s->ex; d[1] = p->y - s->ey; d[2] = p->z - s->ez;
        if (dist_max(d[0], d[1], d[2]) > far) continue;
        h = p->size * 64;                            /* 1/64 blocks to 1/4096 */
        if (p->kind == FXK_SMOKE || p->kind == FXK_BLAST) h += h * p->age / p->life / 2;   /* puffs swell, */
        else if (p->kind == FXK_FLAME) h -= h * p->age / p->life / 2;   /* flames shrink */
        /* 32-bit products (d within 48 blocks, h under a block, the axes at most 1): the DSi's Thumb code has no 64-bit multiply */
        if (((d[0] >> 4) * F[0] + (d[1] >> 4) * F[1] + (d[2] >> 4) * F[2]) >> 8 < -h) continue;   /* behind the eye */
        a = 31;
        if (p->kind == FXK_FIREFLY) {                /* 2.0: it lights up and goes dark, about every two seconds */
            a = fx_sin((uint16_t)((p->age + (uint32_t)k * 4177u) * 33)) * 40 / 4096;
            if (a < 2) continue;
            if (a > 31) a = 31;
        }
        o = &out[n++];
        o->col = p->col;
        rx = (R[0] * h) >> 12; rz = (R[2] * h) >> 12;
        if (p->kind == FXK_LEAF && p->vy) {          /* 2.0: turning over as it falls */
            int turn = fx_cos((uint16_t)(p->age * 45 + k * 9973));
            turn = 1000 + (turn < 0 ? -turn : turn) * 3 / 4;
            rx = (rx * turn) >> 12; rz = (rz * turn) >> 12;
        }
        ux = (U[0] * h) >> 12; uy = (U[1] * h) >> 12; uz = (U[2] * h) >> 12;
        for (c = 0; c < 4; c++) {
            gx = (c == 1 || c == 2) ? 1 : -1;
            gy = c >= 2 ? 1 : -1;
            o->q[c][0] = d[0] + gx * rx + gy * ux;
            o->q[c][1] = d[1] + gy * uy;
            o->q[c][2] = d[2] + gx * rz + gy * uz;
        }
        if (p->kind == FXK_SMOKE) a = 22 * (p->life - p->age) / p->life;
        else if (p->kind == FXK_BLAST) a = 28 * (p->life - p->age) / p->life;
        else if (p->kind == FXK_DROP) a = 24;
        else if (p->kind != FXK_FIREFLY && p->age * 4 > p->life * 3) a = 31 * (p->life - p->age) * 4 / p->life;   /* the rest fade at the end */
        o->alpha = (uint8_t)(a < 1 ? 1 : a);
        if (p->kind == FXK_FLAME || p->kind == FXK_DUST || p->kind == FXK_SPARK || p->kind == FXK_FIREFLY)
            o->light = 15;                           /* flames, redstone and lava sparks glow */
        else {
            int l = world_light(s->w, fx_floor(p->x), fx_floor(p->y), fx_floor(p->z));
            o->light = (uint8_t)QUAD_LIGHT(l, s->dark);
        }
        if (p->kind == FXK_FIREFLY && n < most) {    /* 2.0: and a soft glow round it, four times as wide */
            FxQuad *g = &out[n++];
            *g = *o;
            for (c = 0; c < 4; c++) for (gx = 0; gx < 3; gx++) g->q[c][gx] = d[gx] + (o->q[c][gx] - d[gx]) * 4;
            g->alpha = (uint8_t)(1 + a / 6);
        }
    }
    return n;
}

/* the top of the ground under (x, z) from y down, within 4 blocks: its height (1/4096 blocks), or -1 */
static fx32 ground_under(const World *w, fx32 x, fx32 y, fx32 z)
{
    int32_t bx = fx_floor(x), by = fx_floor(y), bz = fx_floor(z), k;
    for (k = 0; k <= 4; k++) {
        bid_t id = world_get(w, bx, by - k, bz);
        const BlockInfo *b = &BLOCKS[id];
        fx32 top;
        if (b->liquid) top = FXI(by - k) + 3584;
        else if (!b->solid) continue;
        else if (b->shape == SHAPE_CUBE) top = FXI(by - k + 1);
        else {
            int hi = block_top16(id);
            top = FXI(by - k) + (hi ? hi * 256 : FX_ONE);
        }
        if (top > y + 256) continue;                 /* its feet are inside it, so look below */
        return top;
    }
    return -1;
}

int fx_shadow_quads(const Scene *s, int most, FxShadow out[])
{
    typedef struct { fx32 x, y, z, r, d; } Cand;
    static Cand c[MOB_MAX + DROP_MAX + 1];
    fx32 range = s->fx == FX_DSI ? FXI(16) : FXI(24);
    int nc = 0, i, j, n = 0;
    if (most <= 0) return 0;
    for (i = 0; s->mobs && i < MOB_MAX; i++) {
        const Mob *m = &s->mobs[i];
        fx32 d;
        if (!m->health || m->ride) continue;          /* a rider's shadow is its mount's */
        d = dist_max(m->b.x - s->ex, m->b.y - s->ey, m->b.z - s->ez);
        if (d > range) continue;
        c[nc].x = m->b.x; c[nc].y = m->b.y; c[nc].z = m->b.z; c[nc].d = d;
        c[nc].r = mob_width(m) + 410;
        if (c[nc].r > FXI(2)) c[nc].r = FXI(2);
        nc++;
    }
    if (s->body.on) {                                /* 1.9.8: and yours */
        c[nc].x = s->body.x; c[nc].y = s->body.y; c[nc].z = s->body.z; c[nc].d = 0; c[nc].r = 1640;
        nc++;
    }
    for (i = 0; s->drops && i < DROP_MAX; i++) {
        const Drop *dr = &s->drops[i];
        fx32 d;
        if (!dr->k.count) continue;
        d = dist_max(dr->x - s->ex, dr->y - s->ey, dr->z - s->ez);
        if (d > range) continue;
        c[nc].x = dr->x; c[nc].y = dr->y; c[nc].z = dr->z; c[nc].d = d; c[nc].r = 700;
        nc++;
    }
    for (i = 1; i < nc; i++) {                       /* nearest first */
        Cand t = c[i];
        for (j = i; j > 0 && c[j - 1].d > t.d; j--) c[j] = c[j - 1];
        c[j] = t;
    }
    for (i = 0; i < nc && n < most; i++) {
        fx32 top = ground_under(s->w, c[i].x, c[i].y, c[i].z), h, r, y;
        int a;
        if (top < 0) continue;
        if (!world_point_seen(s->w, fx_floor(c[i].x), fx_floor(top), fx_floor(c[i].z))) continue;
        h = c[i].y - top;
        if (h < 0) h = 0;
        if (h >= FXI(4)) continue;
        a = 16 * (FXI(4) - h) / FXI(4);              /* fading with height, at most about half dark */
        if (a < 1) continue;
        r = c[i].r - fx_mul(c[i].r, h) / 8;          /* and a little smaller */
        y = top + (s->fx == FX_DSI ? 96 : 24) - s->ey;   /* just above the ground (the DSi's depth is coarser) */
        out[n].q[0][0] = c[i].x - r - s->ex; out[n].q[0][2] = c[i].z - r - s->ez;
        out[n].q[1][0] = c[i].x + r - s->ex; out[n].q[1][2] = c[i].z - r - s->ez;
        out[n].q[2][0] = c[i].x + r - s->ex; out[n].q[2][2] = c[i].z + r - s->ez;
        out[n].q[3][0] = c[i].x - r - s->ex; out[n].q[3][2] = c[i].z + r - s->ez;
        out[n].q[0][1] = out[n].q[1][1] = out[n].q[2][1] = out[n].q[3][1] = y;
        out[n].alpha = (uint8_t)a;
        n++;
    }
    return n;
}

/* ---------------------------------------------------------------- cracks */
int crack_quads(const Scene *s, fx32 q[3][4][3], uint8_t uv[3][4][2])
{
    const BlockInfo *b;
    int lo[3] = { 0, 0, 0 }, hi[3] = { 4, 4, 4 }, n = 0, a, k;   /* quarter blocks, then sixteenths */
    fx32 o[3], e[3];
    if (!s->crack || !s->w) return 0;
    b = &BLOCKS[world_get(s->w, s->crack_x, s->crack_y, s->crack_z)];
    if (b->shape == SHAPE_CHEST) ;                   /* 2.0: below */
    else if (b->shape != SHAPE_CUBE && SHAPES[b->shape].n && b->shape != SHAPE_CROSS) {   /* the boxes' bounds */
        const Shape *sh = &SHAPES[b->shape];
        int j;
        for (k = 0; k < 3; k++) { lo[k] = 4; hi[k] = 0; }
        for (j = 0; j < sh->n; j++) for (k = 0; k < 3; k++) {
            if (sh->box[j][k] < lo[k]) lo[k] = sh->box[j][k];
            if (sh->box[j][k + 3] > hi[k]) hi[k] = sh->box[j][k + 3];
        }
        for (k = 0; k < 3; k++) if (hi[k] <= lo[k]) { lo[k] = 0; hi[k] = 4; }
        if (b->shape == SHAPE_FLAT) hi[1] = 1;
    } else if (b->shape >= SHAPE_ART_S && b->shape <= SHAPE_ART_W) {   /* 0.9.7: a painting's cell: a thin panel on its wall */
        int d = b->shape - SHAPE_ART_S;
        if (d == 0 || d == 2) hi[d ? 0 : 2] = 1;
        else lo[d == 1 ? 2 : 0] = 3;
    }
    for (k = 0; k < 3; k++) { lo[k] *= 4; hi[k] *= 4; }
    if (b->shape == SHAPE_CHEST) {
        uint8_t box[6];
        chest_box(chest_pair(s->w, s->crack_x, s->crack_y, s->crack_z), box);
        for (k = 0; k < 3; k++) { lo[k] = box[k]; hi[k] = box[3 + k]; }
    }
    o[0] = FXI(s->crack_x) - s->ex; o[1] = FXI(s->crack_y) - s->ey; o[2] = FXI(s->crack_z) - s->ez;
    for (k = 0; k < 3; k++) e[k] = -o[k];            /* the eye from the block's corner */
    for (a = 0; a < 3; a++) {
        int side, u, v, c;
        fx32 at;
        if (e[a] < lo[a] * 256) side = 0;           /* the eye is below that face: it faces the eye */
        else if (e[a] > hi[a] * 256) side = 1;
        else continue;
        at = (side ? hi[a] * 256 + 24 : lo[a] * 256 - 24);
        if (a == 0 || a == 2) { u = a == 0 ? 2 : 0; v = 1; }   /* sides: across, and up */
        else { u = 0; v = 2; }
        for (c = 0; c < 4; c++) {
            int cu = (c == 1 || c == 2), cv = c >= 2;
            fx32 p[3];
            p[a] = at;
            p[u] = (cu ? hi[u] : lo[u]) * 256 + (cu ? 24 : -24);
            p[v] = (cv ? hi[v] : lo[v]) * 256 + (cv ? 24 : -24);
            for (k = 0; k < 3; k++) q[n][c][k] = o[k] + p[k];
            uv[n][c][0] = (uint8_t)(cu ? hi[u] : lo[u]);
            uv[n][c][1] = (uint8_t)(16 - (cv ? hi[v] : lo[v]));   /* texel rows run down */
        }
        n++;
    }
    return n;
}

/* the crack: lines grown from near the middle by a few branching walks, each texel numbered as it is reached, so each
 * stage shows the first part of the same pattern; a light chip sits by some of them. Made in code, our own */
static uint8_t crack_order[256];
static int crack_total;
static const uint32_t crack_seed = 0x66B3EC6Au;          /* picked by eye: it reaches every edge */
static void crack_make(void)
{
    enum { WALKS = 16 };
    static const int8_t DX[8] = { 1, 1, 0, -1, -1, -1, 0, 1 }, DY[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
    int x[WALKS], y[WALKS], dir[WALKS], main_dir[WALKS], left[WALKS], alive = 0, i, step, ord = 0;
    uint32_t h = crack_seed;
#define CR() (h ^= h << 13, h ^= h >> 17, h ^= h << 5, h)
    memset(crack_order, 255, sizeof(crack_order));
    for (i = 0; i < 6; i++) {                        /* six arms out from near the middle, spread round */
        x[i] = 7 + (int)(CR() % 2); y[i] = 7 + (int)(CR() % 2);
        main_dir[i] = dir[i] = (i * 4 / 3 + (int)(CR() % 3) + 7) & 7;
        left[i] = 7 + (int)(CR() % 4);
        alive++;
    }
    crack_order[y[0] * 16 + x[0]] = (uint8_t)ord++;
    for (step = 0; step < 24 && ord < 240; step++) {
        for (i = 0; i < alive && ord < 240; i++) {
            int nx, ny, t;
            if (left[i] <= 0) continue;
            t = (int)(CR() % 5);                     /* wander one turn either side of the arm's way, never back */
            if (t == 0) dir[i] = (main_dir[i] + 1) & 7;
            else if (t == 1) dir[i] = (main_dir[i] + 7) & 7;
            else if (t == 2) dir[i] = main_dir[i];
            nx = x[i] + DX[dir[i]]; ny = y[i] + DY[dir[i]];
            if (nx < 0 || nx > 15 || ny < 0 || ny > 15) { left[i] = 0; continue; }
            x[i] = nx; y[i] = ny; left[i]--;
            if (crack_order[ny * 16 + nx] != 255 && step > 3) { left[i] = 0; continue; }   /* it met another: stop */
            crack_order[ny * 16 + nx] = (uint8_t)ord++;
            if (alive < WALKS && left[i] > 1 && step > 1 && CR() % 4 == 0) {   /* a side branch, off at an angle */
                x[alive] = nx; y[alive] = ny;
                main_dir[alive] = dir[alive] = (main_dir[i] + (CR() % 2 ? 1 : 7)) & 7;
                left[alive] = 2 + (int)(CR() % 4);
                alive++;
            }
        }
    }
#undef CR
    crack_total = ord;
}

void crack_tex(int stage, uint16_t px[256])
{
    int i, show;
    if (!crack_total) crack_make();
    if (stage < 0) stage = 0;
    if (stage >= CRACK_STAGES) stage = CRACK_STAGES - 1;
    show = crack_total * (stage + 1) / CRACK_STAGES;
    for (i = 0; i < 256; i++) px[i] = 0;
    for (i = 0; i < 256; i++) {
        int x = i & 15, y = i >> 4;
        if (crack_order[i] >= show) continue;
        px[i] = COL(3, 2, 2);
        /* a chip of light just below and right of some of a line's texels, where nothing else is */
        if (x < 15 && y < 15 && crack_order[i + 17] >= show && crack_order[i + 1] >= show && crack_order[i + 16] >= show
            && !(crack_order[i] % 4))
            px[i + 17] = COL(25, 25, 24);
    }
}

void shadow_tex(uint16_t px[256], uint8_t alpha[256])
{
    int i;
    for (i = 0; i < 256; i++) {
        int x = (i & 15) * 2 - 15, y = (i >> 4) * 2 - 15, d = x * x + y * y;   /* from the middle, in half texels */
        int a = d >= 225 ? 0 : 255 - d * 255 / 225;
        alpha[i] = (uint8_t)(a > 180 ? 180 : a);
        px[i] = d < 150 || (d < 220 && ((i ^ (i >> 4)) & 1)) ? COL(0, 0, 0) : 0;   /* the DSi: dithered at the rim */
    }
}
