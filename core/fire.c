/* 0.9: fire and TNT, as in Beta 1.7.3. Fire ages 0..15 and looks at itself every 2 seconds: it catches the
 * flammable blocks beside it (Beta's flammability), spreads into the air near them (Beta's encouragement), and burns
 * out with nothing to feed it, except on netherrack. Lava lights flammable blocks near it. TNT is lit by flint and
 * steel, fire, redstone power or another explosion, and goes off 4 seconds later as primed TNT, which is a falling
 * block (Fall) that never lands. Only the 3 x 3 columns around the player change, like every other rule.
 * SPDX-License-Identifier: MIT */
#include "sim_int.h"
#include <string.h>

#define FIRE_STEP  8                  /* most fire updates in one tick (the DSi); the rest wait for their next turn */

static uint8_t ENC[STATE_MAX], FLAM[STATE_MAX], LAVA_LIGHTS[STATE_MAX];
static bid_t FIRE_AGE[16];
static int ready, budget;

static void fire_init(void)
{
    int i;
    if (ready) return;
    registry_init();
    for (i = 0; i < STATE_COUNT; i++) {
        int b = state_base((bid_t)i), e = 0, f = 0;
        /* Beta's setBurnRate: (encouragement, flammability). Its wooden slabs are stone, so they never burn */
        if (IS_PLANKS(b) || IS_FENCE(b) || IS_GATE(b) || WOOD_PART(b) == WP_STAIRS) { e = 5; f = 20; }   /* 1.4: every fence and gate */
        else if (IS_LOG(b) || IS_STRIPPED_LOG(b)) { e = 5; f = 5; }
        else if (IS_LEAVES(b) || IS_WOOL(b)) { e = 30; f = 60; }
        else if (b == B_BOOKSHELF) { e = 30; f = 20; }
        else if (b == B_TNT) { e = 15; f = 100; }
        else if (b == B_TALL_GRASS || b == B_FERN) { e = 60; f = 100; }
        ENC[i] = (uint8_t)e; FLAM[i] = (uint8_t)f;
        /* lava lights fire beside anything made of a material that burns: the above, and Beta's other wooden blocks */
        LAVA_LIGHTS[i] = (uint8_t)(f || b == B_TABLE || b == B_CHEST || IS_WOOD_DOOR(b) || IS_SIGN(b)
                                   || IS_TRAPDOOR(b) || IS_BARK(b) || IS_WOOD_PLATE(b) || b == B_NOTE_BLOCK || b == B_JUKEBOX
                                   || b == B_BED || b == B_DEAD_BUSH);   /* 0.9.3: Beta's beds are cloth, dead bushes vines: both burn */
        if (b == B_FIRE) FIRE_AGE[BLOCKS[i].level & 15] = (bid_t)i;
    }
    ready = 1;
}

int fire_burns(bid_t id) { fire_init(); return FLAM[id]; }

int fire_delay(bid_t id)
{
    int b = state_base(id);
    return b == B_FIRE ? FIRE_TICKS : b == B_TNT ? 1 : 0;   /* TNT: is it powered now? */
}

void fire_tick_begin(void) { budget = FIRE_STEP; }

/* 0.9: weather is built beside fire; until then it never rains on fire. Every rain check fire makes is this one */
static int rain_at(const World *w, const Sim *s, int32_t x, int32_t y, int32_t z)
{
    return sim_rain_at(w, s, x, y, z) == 1;            /* 0.9: rain, not snow, puts fire out (Beta) */
}

/* 0.9.3: Beta's fire goes out in rain falling on it or on any of the 4 cells beside it (a fire in a doorway under a roof
 * still gets wet). The own column is looked at first; a side is looked at from its own cell up, since a wall there keeps
 * the rain off. Each look stops at the first roof, so a covered fire costs a few short looks, an open one only its own */
static int rained_on(const World *w, const Sim *s, int32_t x, int32_t y, int32_t z)
{
    if (!s->raining) return 0;
    return rain_at(w, s, x, y, z) || rain_at(w, s, x - 1, y - 1, z) || rain_at(w, s, x + 1, y - 1, z)
        || rain_at(w, s, x, y - 1, z - 1) || rain_at(w, s, x, y - 1, z + 1);
}

static int solid_cube(bid_t id)                         /* Beta's "normal cube": fire stands on it */
{
    const BlockInfo *b = &BLOCKS[id];
    return b->solid && b->opaque && (b->shape == SHAPE_CUBE || b->shape == SHAPE_BLOCK);
}

static const int8_t NX[6] = { 1, -1, 0, 0, 0, 0 }, NY[6] = { 0, 0, -1, 1, 0, 0 }, NZ[6] = { 0, 0, 0, 0, -1, 1 };

static int flammable_near(const World *w, int32_t x, int32_t y, int32_t z)
{
    int k;
    for (k = 0; k < 6; k++) if (ENC[world_get(w, x + NX[k], y + NY[k], z + NZ[k])]) return 1;
    return 0;
}

static int can_stay(const World *w, int32_t x, int32_t y, int32_t z)
{
    return solid_cube(world_get(w, x, y - 1, z)) || flammable_near(w, x, y, z);
}

/* how much the blocks around an empty cell draw fire into it: the most of its neighbours' encouragement */
static int encourage(const World *w, int32_t x, int32_t y, int32_t z)
{
    int k, e = 0;
    if (world_get(w, x, y, z) != B_AIR) return 0;
    for (k = 0; k < 6; k++) {
        int n = ENC[world_get(w, x + NX[k], y + NY[k], z + NZ[k])];
        if (n > e) e = n;
    }
    return e;
}

int fire_place(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int age)
{
    fire_init();
    if (y < W_Y0(w) + 1 || y >= W_Y1(w) || !sim_in_area(s, x, z, 0)) return 0;
    if (world_get(w, x, y - 1, z) == B_OBSIDIAN && world_get(w, x, y, z) == B_AIR && portal_try(w, s, x, y, z)) return 1;   /* Beta: fire in a frame lights it */
    if (!can_stay(w, x, y, z)) return 0;
    return sim_set_block(w, s, x, y, z, FIRE_AGE[age & 15]);
}

/* Beta's onNeighborBlockChange: fire beside a change goes out once nothing holds it up or feeds it */
void fire_neighbour_changed(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    int k;
    for (k = 0; k < 6; k++) {
        int32_t fx = x + NX[k], fy = y + NY[k], fz = z + NZ[k];
        if (fy < W_Y0(w) + 1 || fy >= W_Y1(w) || state_base(world_get(w, fx, fy, fz)) != B_FIRE) continue;
        fire_init();
        if (!can_stay(w, fx, fy, fz)) sim_set_block(w, s, fx, fy, fz, B_AIR);
    }
}

/* the fire at age next to x,y,z may catch that block: it burns away, or becomes fire itself. chance: 300 to the
 * sides, 250 above and below */
static void catch_fire(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int chance, int age)
{
    bid_t id = world_get(w, x, y, z);
    int tnt;
    if (!FLAM[id] || (int)(sim_rand(s) % (uint32_t)chance) >= FLAM[id]) return;
    tnt = state_base(id) == B_TNT;
    if ((int)(sim_rand(s) % (uint32_t)(age + 10)) < 5 && !rain_at(w, s, x, y, z)) {
        int n = age + (int)(sim_rand(s) % 5) / 4;
        if (!fire_place(w, s, x, y, z, n > 15 ? 15 : n)) sim_set_block(w, s, x, y, z, B_AIR);
    } else sim_set_block(w, s, x, y, z, B_AIR);
    if (tnt) tnt_prime(w, s, x, y, z, TNT_FUSE);
}

static int fire_tick(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    bid_t below = world_get(w, x, y - 1, z);
    int forever = below == B_NETHERRACK, age = BLOCKS[id].level & 15, i, j, k;
    if (budget <= 0) { sim_schedule(w, s, x, y, z); return 1; }   /* enough fire this tick: its turn comes again */
    budget--;
    if (!can_stay(w, x, y, z)) { sim_set_block(w, s, x, y, z, B_AIR); return 1; }
    if (!forever && rained_on(w, s, x, y, z)) { sim_set_block(w, s, x, y, z, B_AIR); return 1; }
    if (age < 15) {
        int n = age + (int)(sim_rand(s) % 3) / 2;
        if (n != age) sim_set_block(w, s, x, y, z, FIRE_AGE[n]);
    }
    sim_schedule(w, s, x, y, z);
    if (!forever && !flammable_near(w, x, y, z)) {     /* nothing to burn: it dies down, at once off a solid floor */
        if (!solid_cube(below) || age > 3) sim_set_block(w, s, x, y, z, B_AIR);
        return 1;
    }
    if (!forever && !ENC[below] && age == 15 && sim_rand(s) % 4 == 0) { sim_set_block(w, s, x, y, z, B_AIR); return 1; }
    if (!s->rules[RULE_FIRE]) return 1;                 /* 1.8.3: World settings: fire doesn't spread */
    catch_fire(w, s, x + 1, y, z, 300, age);
    catch_fire(w, s, x - 1, y, z, 300, age);
    catch_fire(w, s, x, y - 1, z, 250, age);
    catch_fire(w, s, x, y + 1, z, 250, age);
    catch_fire(w, s, x, y, z - 1, 300, age);
    catch_fire(w, s, x, y, z + 1, 300, age);
    for (i = -1; i <= 1; i++) for (k = -1; k <= 1; k++) for (j = -1; j <= 4; j++) {   /* spreads up to 4 above, less likely higher */
        int32_t cy = y + j;
        int d = 100 + (j > 1 ? (j - 1) * 100 : 0), e;
        if ((!i && !j && !k) || cy < W_Y0(w) + 1 || cy >= W_Y1(w)) continue;
        e = encourage(w, x + i, cy, z + k);
        if (e > 0 && (int)(sim_rand(s) % (uint32_t)d) <= e && !rain_at(w, s, x + i, cy, z + k)) fire_place(w, s, x + i, cy, z + k, 0);
    }
    return 1;
}

int fire_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int b = state_base(id);
    if (b == B_TNT) {                                   /* powered: it is lit */
        if (rs_block_powered(w, x, y, z) && sim_set_block(w, s, x, y, z, B_AIR)) tnt_prime(w, s, x, y, z, TNT_FUSE);
        return 1;
    }
    if (b != B_FIRE) return 0;
    fire_init();
    if (sim_sound_odds(s, (uint32_t)x * 31u ^ (uint32_t)z * 977u ^ (uint32_t)y, 3)) sim_sound(s, SND_FIRE, x, y, z, 0);   /* 0.9.1: a crackle */
    return fire_tick(w, s, x, y, z, id);
}

/* Beta's still lava: up to 2 steps up and sideways, a cell of air beside something that burns catches fire */
void fire_lava_tick(World *w, Sim *s, int32_t x, int32_t y, int32_t z, uint32_t r)
{
    int n = (int)(r % 3), i, k;
    fire_init();
    if (y + 1 < W_Y1(w) && world_get(w, x, y + 1, z) == B_AIR) sim_sound(s, SND_LAVA, x, y, z, 0);   /* 0.9.1: a pop from open lava */
    r /= 3;
    for (i = 0; i < n; i++, r /= 9) {
        bid_t at;
        x += (int32_t)(r % 3) - 1; y++; z += (int32_t)((r / 3) % 3) - 1;
        if (y >= W_Y1(w) || !sim_in_area(s, x, z, 0)) return;
        at = world_get(w, x, y, z);
        if (at != B_AIR) { if (BLOCKS[at].solid) return; continue; }
        for (k = 0; k < 6; k++)
            if (LAVA_LIGHTS[world_get(w, x + NX[k], y + NY[k], z + NZ[k])]) { fire_place(w, s, x, y, z, 0); return; }
    }
}

/* flint and steel on a block: lights a portal frame, or fire in front of the clicked face (in the clicked cell
 * when that is tall grass or the like, as placing does) */
uint32_t fire_light(World *w, Sim *s, Person *me, const RayHit *r)
{
    uint32_t ev;
    int32_t x = r->px, y = r->py, z = r->pz;
    bid_t at = world_get(w, r->x, r->y, r->z);
    if ((ev = portal_light(w, s, me, r)) != 0) { sim_sound(s, SND_FLINT, r->x, r->y, r->z, 0); return ev; }   /* 0.9.1 */
    if (state_base(at) == B_FIRE) return 0;
    if (BLOCKS[at].flags & BF_REPLACE) { x = r->x; y = r->y; z = r->z; }
    else if (world_get(w, x, y, z) != B_AIR) return 0;
    if (!sim_in_area(s, x, z, 1) || !fire_place(w, s, x, y, z, 0)) return 0;
    sim_sound(s, SND_FLINT, x, y, z, 0);                /* 0.9.1 */
    ev = SIM_EV_PLACED;
    sim_wear(s, me, &ev);
    return ev;
}

int tnt_prime(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int fuse)
{
    int i;
    Fall *f;
    (void)w;
    for (i = 0; i < LIM(s, falling) && s->fall[i].id; i++) { }
    if (i == LIM(s, falling)) {                                /* every falling block in use: it is lost as an item instead */
        sim_drop_item(s, FXI(x) + 2048, FXI(y) + 1024, FXI(z) + 2048, B_TNT, 1);
        return 0;
    }
    f = &s->fall[i];
    sim_sound(s, SND_FUSE, x, y, z, 0);                 /* 0.9.1 */
    f->x = FXI(x) + 2048; f->y = FXI(y); f->z = FXI(z) + 2048;
    f->vy = 819;                                        /* it hops up 0.2 a tick, as in Beta */
    {   /* 0.9.3: and 0.02 a tick across. Beta picks an angle of 0 to 6.28 but reads it as degrees, so the hop is nearly
         * always toward -z (north), a little toward -x; kept as Beta has it. From a hash, not the run's random numbers */
        uint16_t a = (uint16_t)(sim_mix(sim_mix(s->hash, s->ticks), (uint32_t)x ^ ((uint32_t)z << 12) ^ ((uint32_t)y << 24)) % 1144u);
        f->vx = -fx_mul(fx_sin(a), 82); f->vz = -fx_mul(fx_cos(a), 82);
    }
    f->id = B_TNT;
    f->fuse = (uint8_t)(fuse < 1 ? 1 : fuse > 255 ? 255 : fuse);
    s->hash = sim_mix(s->hash, 0x7E000000u ^ (uint32_t)y ^ ((uint32_t)x << 8) ^ ((uint32_t)z << 20));
    return 1;
}

/* primed TNT: falls (through anything that does not collide), rests on the ground, and goes off */
uint32_t tnt_fall_tick(World *w, Sim *s, Fall *f)
{
    int32_t x = fx_floor(f->x), z = fx_floor(f->z), cy;
    fx32 ny;
    f->vy = fx_mul(f->vy - 164, 4014);                  /* gravity 0.04 a tick, drag 0.98 */
    if (f->vy < -FX_ONE) f->vy = -FX_ONE;
    ny = f->y + f->vy;
    if (f->vy > 0) {                                    /* on its way up: a block above stops it */
        cy = fx_floor(ny + FX_ONE - 1);
        if (cy < W_Y1(w) && BLOCKS[world_get(w, x, cy, z)].solid) f->vy = 0;
        else f->y = ny;
    } else {
        cy = fx_floor(ny);
        if (cy >= W_Y0(w) && !BLOCKS[world_get(w, x, cy, z)].solid) f->y = ny;
        else { f->y = FXI(cy + 1); f->vy = 0; }         /* resting on top of cy */
    }
    if (f->vx || f->vz) {                               /* 0.9.3: its hop, or a blast's push, carries it across */
        int32_t gy = fx_floor(f->y) - 1;
        sim_fall_slide(w, f, f->vy == 0 && gy >= 0 && f->y == FXI(gy + 1) && BLOCKS[world_get(w, x, gy, z)].solid);
    }
    if (f->fuse > 1) { f->fuse--; return 0; }
    {
        fx32 ex = f->x, ey = f->y + 2048, ez = f->z;
        memset(f, 0, sizeof(*f));
        return mob_explode(w, s, ex, ey, ez, TNT_POWER, HURT_BLAST, 0);
    }
}
