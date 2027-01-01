/* 1.9.9: the tutorial island: one fixed piece of land, 112 x 112 blocks, with the Ostie Works building on it. Its world has
 * a seed of its own (ISLAND_SEED, the island's number in the low byte), so everything made from a seed (land, chests, the
 * cage, a replay) finds it without a new kind of terrain or save. SPDX-License-Identifier: MIT */
#include "core.h"
#include "sim_int.h"
#include "island_data.h"
#include <string.h>
#include <stdlib.h>

#define ISLE_OFF 48                   /* the script's X and Z less this are the world's */
#define ISLE_SEA 75
#define COL_CELLS (16 * 16 * ISLE_YN)

int gen_island(uint64_t seed) { return seed == ISLAND_SEED; }

/* the column of 16 x 16 last unpacked, as numbers into the palette: its sections are asked for one after the other */
static uint8_t *isle_col;            /* 12 KB, from malloc the first time a tutorial map is open: other worlds never pay for it */
static int isle_at = -1;
static bid_t isle_pal[ISLE_PAL_N];
static int isle_ready;

static int isle_open(int k)
{
    const uint8_t *p = ISLE_DATA + ISLE_AT[k], *e = ISLE_DATA + ISLE_AT[k + 1];
    uint32_t n = 0;
    int i;
    if (!isle_ready) {
        for (i = 0; i < ISLE_PAL_N; i++) { int id = state_from_name(ISLE_PAL[i]); isle_pal[i] = (bid_t)(id < 0 ? B_STONE : id); }
        isle_ready = 1;
    }
    if (isle_at == k) return 1;
    if (!isle_col && !(isle_col = (uint8_t *)malloc(COL_CELLS))) return 0;
    while (p < e && n < COL_CELLS) {
        int c = *p++, len, back;
        if (c < 128) { for (c++; c-- && n < COL_CELLS; ) isle_col[n++] = *p++; continue; }
        len = c - 128 + 3;
        back = *p++;
        if (back & 128) back = (back & 127) << 8 | *p++;
        for (; len-- && n < COL_CELLS; n++) isle_col[n] = isle_col[n - (uint32_t)back];
    }
    isle_at = k;
    return 1;
}

/* for the tests */
int gen_island_names(int i, const char **name) { if (i < 0 || i >= ISLE_PAL_N) return 0; *name = ISLE_PAL[i]; return 1; }

int gen_island_section(int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    int32_t kx = cx + ISLE_OFF / 16, kz = cz + ISLE_OFF / 16;
    int in = kx >= 0 && kx < 7 && kz >= 0 && kz < 7, x, y, z, oy = sy * SEC_N;
    if (in && oy + 15 >= ISLE_Y0 && oy < ISLE_Y0 + ISLE_YN) in = isle_open(kz * 7 + kx);
    for (y = 0; y < SEC_N; y++) {
        int wy = oy + y, ly = wy - ISLE_Y0;
        bid_t b = (bid_t)(wy == TALL_MIN_Y ? B_BEDROCK : wy < ISLE_Y0 ? B_STONE : wy <= 62 ? B_SAND : wy <= ISLE_SEA ? B_WATER : B_AIR);
        if (in && ly >= 0 && ly < ISLE_YN)
            for (z = 0; z < SEC_N; z++) for (x = 0; x < SEC_N; x++) out[CIDX(x, y, z)] = isle_pal[isle_col[(z * 16 + x) * ISLE_YN + ly]];
        else for (x = 0; x < SEC_N * SEC_N; x++) out[CIDX(0, y, 0) + x] = b;
    }
    return in;                                          /* lamps, torches, fire and lava about: let the light look */
}

/* the cage in the old cellar: one zombie at a time */
int gen_island_cage(int32_t cx, int32_t cz, Dungeon *d)
{
    int32_t x = ISLE_CAGE_X - ISLE_OFF, z = ISLE_CAGE_Z - ISLE_OFF;
    if (floor_shift(x, 4) != cx || floor_shift(z, 4) != cz) return 0;
    memset(d, 0, sizeof(*d));
    d->x = x; d->y = ISLE_CAGE_Y; d->z = z; d->hx = d->hz = 3; d->kind = MOB_ZOMBIE;
    return 1;
}

/* ---- what is there when the map is made */
static void isle_put(BlockEnt *e, int at, item_t it, int n)
{
    const ItemInfo *t = item_info(it);
    e->s[at].item = it; e->s[at].count = (uint8_t)n;
    if (it == I_COPPER_SAW && t) e->s[at].used = t->uses;   /* the worn-out saw */
}

static const struct { uint8_t chest, at; item_t it; uint8_t n; } ISLE_HOLDS[] = {
    { ISLE_CH_HALL, 10, B_LOG, 4 }, { ISLE_CH_HALL, 12, I_BREAD, 2 }, { ISLE_CH_HALL, 14, B_TORCH, 4 }, { ISLE_CH_HALL, 16, I_COAL, 2 },
    { ISLE_CH_BENCH, 11, B_OAK_SAPLING, 2 }, { ISLE_CH_BENCH, 13, I_SEEDS, 4 }, { ISLE_CH_BENCH, 15, I_PAPER, 3 },
    { ISLE_CH_FORGE, 13, I_COPPER_SAW, 1 },
    { ISLE_CH_SHED, 11, B_TORCH, 4 }, { ISLE_CH_SHED, 15, I_FLARE, 2 },
    { ISLE_CH_MOBILITY, 10, I_BOAT, 1 }, { ISLE_CH_MOBILITY, 12, I_MINECART, 1 }, { ISLE_CH_MOBILITY, 14, B_RAIL, 16 }, { ISLE_CH_MOBILITY, 16, I_COMPASS, 1 },
    { ISLE_CH_CAT, 12, I_COOKED_FISH, 3 }, { ISLE_CH_CAT, 14, I_STRING, 2 },
    { ISLE_CH_PAINTING, 13, I_DISC_CAT, 1 },
    { ISLE_CH_POND, 13, I_SPYGLASS, 1 },
    { ISLE_CH_CAMPFIRE, 13, I_GOLDEN_APPLE, 1 } };

static BlockEnt *isle_ent(Sim *s, int kind, const uint8_t at[4])
{
    int i;
    for (i = 0; i < LIM(s, ents) && s->ent[i].kind; i++) { }
    if (i == LIM(s, ents)) return NULL;
    memset(&s->ent[i], 0, sizeof(s->ent[i]));
    s->ent[i].kind = (uint8_t)kind;
    s->ent[i].x = at[0] - ISLE_OFF; s->ent[i].y = at[1]; s->ent[i].z = at[2] - ISLE_OFF;
    return &s->ent[i];
}

/* ---- the stops: what is done, kept with the world in a record off the map (a cart's, with a number no cart gets), so a
 * tutorial map saves, copies and replays like any world.
 *   burn      a bit for each stop, then ISLE_DOORS (the big doors are open) and ISLE_LIT (the ring in the floor is lit)
 *   burn_max  a bit for each secret, then what a stop has to remember
 *   cook      1 while the signs of a stop you're stuck at show their second hint
 *   s[i]      how long you've been at stop i without doing it (count, in 2 seconds; s[11]: at the dock) */
#define ISLE_REC_X (-1)
#define ISLE_ALL ((1 << ISLE_STOPS) - 1)
#define ISLE_DOORS 0x800
#define ISLE_LIT 0x1000
#define ISLE_SECRETS 0x3F
#define ISLE_MADE_FOOD 0x100
#define ISLE_CUT_WOOD 0x200
#define ISLE_IN_BOAT 0x400
#define ISLE_STUCK 60                 /* two minutes */

static const BlockEnt *isle_rec(const Sim *s)
{
    static int at;                                      /* where it was last time: looked at first */
    int i;
    for (i = -1; i < ENT_MAX; i++) {
        const BlockEnt *e = &s->ent[i < 0 ? at : i];
        if (e->kind != ENT_CART || e->x != ISLE_REC_X || e->y != CART_ENT_Y || e->z != CART_ENT_Z) continue;
        if (i >= 0) at = i;
        return e;
    }
    return NULL;
}
static BlockEnt *isle_rec_new(Sim *s)
{
    int i;
    for (i = 0; i < LIM(s, ents) && s->ent[i].kind; i++) { }
    if (i == LIM(s, ents)) return NULL;
    memset(&s->ent[i], 0, sizeof(s->ent[i]));
    s->ent[i].kind = ENT_CART; s->ent[i].x = ISLE_REC_X; s->ent[i].y = CART_ENT_Y; s->ent[i].z = CART_ENT_Z;
    return &s->ent[i];
}
uint32_t sim_island_done(const Sim *s) { const BlockEnt *r = s->limited == EDGE_KIND_ISLAND ? isle_rec(s) : NULL; return r ? r->burn : 0; }
uint32_t sim_island_found(const Sim *s) { const BlockEnt *r = s->limited == EDGE_KIND_ISLAND ? isle_rec(s) : NULL; return r ? r->burn_max & ISLE_SECRETS : 0; }
void sim_island_stop(int i, int32_t *x, int32_t *y, int32_t *z) { *x = ISLE_STOP[i][0] - ISLE_OFF; *y = ISLE_STOP[i][1]; *z = ISLE_STOP[i][2] - ISLE_OFF; }
int sim_island_button(const World *w) { return rs_on(world_get(w, ISLE_BUTTON_X - ISLE_OFF, ISLE_BUTTON_Y, ISLE_BUTTON_Z - ISLE_OFF)); }

/* what the sign that began as number n says now */
static int isle_says(const BlockEnt *r, int n)
{
    int done = r->burn, all = (done & ISLE_ALL) == ISLE_ALL, i = n / 3;
    if (n == ISLE_SAY_END) return all ? ISLE_SAY_END : ISLE_SAY_ENDW;
    if (n == ISLE_SAY_DOOR) return done & ISLE_DOORS ? ISLE_SAY_DOORB : ISLE_SAY_DOOR;
    if (n == ISLE_SAY_DOORIN) return done & ISLE_DOORS ? ISLE_SAY_DOORINB : ISLE_SAY_DOORIN;
    if (n == ISLE_SAY_C10) return !(done >> 9 & 1) && r->cook && r->s[9].count >= ISLE_STUCK ? ISLE_SAY_C10B : n;
    if (n == ISLE_SAY_S11B) return !(done >> 10 & 1) && r->cook && r->s[11].count >= ISLE_STUCK ? ISLE_SAY_S11C : n;
    if (i >= ISLE_STOPS) return n;
    if (!(done >> i & 1)) return i * 3 + (r->cook && r->s[i].count >= ISLE_STUCK);
    if (i == ISLE_STOPS - 1 && all) return ISLE_SAY_OPEN;
    if ((0x297 >> i & 1) && (done >> (i + 1) & 1)) return all ? ISLE_SAY_OPEN : ISLE_SAY_DONE;   /* it only says where to go, and you've been */
    return i * 3 + 2;
}

static void isle_signs(Sim *s, const BlockEnt *r)
{
    size_t k;
    int i, n;
    for (i = 0; i < ENT_MAX; i++) {
        BlockEnt *e = &s->ent[i];
        if (e->kind != ENT_SIGN || (n = sign_numbered(e)) < 0) continue;
        for (k = 0; k < sizeof(ISLE_SIGN) / sizeof(ISLE_SIGN[0]); k++)
            if (e->x == ISLE_SIGN[k][0] - ISLE_OFF && e->y == ISLE_SIGN[k][1] && e->z == ISLE_SIGN[k][2] - ISLE_OFF) {
                int say = isle_says(r, ISLE_SIGN[k][3]);
                if (say != n) sign_number(e, say);
                break;
            }
    }
}

static int isle_near(const Person *me, int x, int y, int z, int d, int dy)
{
    int32_t dx = fx_floor(me->pl.x) + ISLE_OFF - x, dz = fx_floor(me->pl.z) + ISLE_OFF - z, h = fx_floor(me->pl.y) - y;
    return dx <= d && dx >= -d && dz <= d && dz >= -d && h <= dy && h >= -dy;
}

static int isle_has(const Person *me, item_t it)
{
    int i, n = 0;
    for (i = 0; i < INV_N; i++) if (me->inv.s[i].item == it) n += me->inv.s[i].count;
    return n;
}

/* the shed: shut in, with a door in one of its walls */
static int isle_shed(const World *w)
{
    int x, y, z, door = 0;
    for (y = 79; y <= 81; y++) for (z = 89; z <= 94; z++) for (x = 56; x <= 62; x++) door |= IS_DOOR(state_base(world_get(w, x - ISLE_OFF, y, z - ISLE_OFF)));
    if (!door) return 0;
    for (y = 79; y <= 80; y++) for (z = 90; z <= 93; z++) for (x = 57; x <= 61; x++)
        if (!BLOCKS[world_get(w, x - ISLE_OFF, y, z - ISLE_OFF)].solid) return home_room_closed(w, x - ISLE_OFF, y, z - ISLE_OFF);
    return 0;
}

/* a torch in the cave, near you */
static int isle_torch(const World *w, const Person *me)
{
    int32_t px = fx_floor(me->pl.x) + ISLE_OFF, py = fx_floor(me->pl.y), pz = fx_floor(me->pl.z) + ISLE_OFF, x, y, z;
    if (px < 22 || px > 36 || pz < 18 || pz > 42) return 0;
    for (y = py - 3; y <= py + 6; y++) for (z = pz - 5; z <= pz + 5; z++) for (x = px - 5; x <= px + 5; x++)
        if (x >= 23 && x <= 35 && z >= 19 && z <= 39 && y >= 79 && y <= 91 && state_base(world_get(w, x - ISLE_OFF, y, z - ISLE_OFF)) == B_TORCH) return 1;
    return 0;
}

static int isle_ach(const Person *me, int a) { int i; for (i = 0; i < me->ach_n; i++) if (me->ach[i] == a) return 1; return 0; }

/* each tick on the island, last: did you just do a stop, or find something? It only looks, but for its signs, the big doors
 * and the ring in the hall's floor */
void sim_island_tick(World *w, Sim *s, Person *me, uint32_t ev)
{
    BlockEnt *r = (BlockEnt *)isle_rec(s);
    int was, sec, i, k;
    if (!r && !(r = isle_rec_new(s))) return;
    was = r->burn; sec = r->burn_max; k = was;
    if (me->ach_n) {
        if (isle_ach(me, ACH_WOOD)) sec |= ISLE_CUT_WOOD;
        if (isle_ach(me, ACH_PICKAXE) || isle_ach(me, ACH_BETTER_PICK)) k |= 1 << 2;
        if (isle_ach(me, ACH_IRON)) k |= 1 << 5;
        if (isle_ach(me, ACH_BREAD) || isle_ach(me, ACH_CAKE) || isle_ach(me, ACH_FISH)) sec |= ISLE_MADE_FOOD;
    }
    if (ev & SIM_EV_PLACED && isle_torch(w, me)) k |= 1 << 4;
    if (sec & ISLE_MADE_FOOD && (ev & SIM_EV_ATE || me->food >= FOOD_MAX)) k |= 1 << 7;   /* too full to eat: making it will do */
    if (ev & (SIM_EV_PLACED | SIM_EV_BROKE) && !(k >> 8 & 1) && isle_near(me, 59, 79, 91, 12, 8) && isle_shed(w)) k |= 1 << 8;
    if (ev & SIM_EV_SLEPT) k |= 1 << 9;
    if (s->ticks % 10 == 0) {
        int32_t dx = fx_floor(me->pl.x) + ISLE_OFF - 56, dz = fx_floor(me->pl.z) + ISLE_OFF - 52, wood = 0;
        if (dz >= 8 || dx * dx + dz * dz > 100) k |= 1;
        for (i = 0; i < INV_N; i++) if (me->inv.s[i].count && IS_LOG(me->inv.s[i].item)) wood += me->inv.s[i].count;
        if (wood >= 3 && sec & ISLE_CUT_WOOD) k |= 1 << 1;
        i = isle_has(me, I_RAW_COPPER);
        if (isle_has(me, I_COAL) && i && i + isle_has(me, I_COPPER_INGOT) >= 5) k |= 1 << 3;
        for (i = 0; i < INV_N; i++) if (me->inv.s[i].count && me->inv.s[i].item == I_COPPER_SAW && me->inv.s[i].used < item_info(I_COPPER_SAW)->uses) k |= 1 << 6;
        if (me->riding && s->mob[me->riding - 1].kind == MOB_BOAT) sec |= ISLE_IN_BOAT;
        else if (sec & ISLE_IN_BOAT && me->pl.on_ground && dx >= -9 && dx <= 9 && dz >= -34 && dz <= -10) k |= 1 << 10;
        /* the secrets: a chest opened, or gone; the sunken cart's; the note in the chimney's pipes */
        for (i = 0; i < (int)(sizeof(ISLE_CHEST) / sizeof(ISLE_CHEST[0])); i++) {
            const uint8_t *c = ISLE_CHEST[i];
            int bit = c[3] == ISLE_CH_PAINTING ? 0 : c[3] == ISLE_CH_CAT ? 1 : c[3] == ISLE_CH_CAMPFIRE ? 3 : c[3] == ISLE_CH_POND ? 5 : -1;
            if (bit < 0 || sec >> bit & 1 || !isle_near(me, c[0], c[1], c[2], 8, 8)) continue;
            if ((me->open == OPEN_CHEST && me->open_x == c[0] - ISLE_OFF && me->open_y == c[1] && me->open_z == c[2] - ISLE_OFF)
                || state_base(world_get(w, c[0] - ISLE_OFF, c[1], c[2] - ISLE_OFF)) != B_CHEST) sec |= 1 << bit;
        }
        if (me->open == OPEN_CHEST && me->open_y == CART_ENT_Y && me->open_z == CART_ENT_Z) sec |= 1 << 2;
        else if (!(sec >> 2 & 1)) { BlockEnt *c = sim_ent(s, 1, CART_ENT_Y, CART_ENT_Z); if (!c || c->kind != ENT_CART) sec |= 1 << 2; }
        if (isle_near(me, 37, 89, 36, 4, 4)) sec |= 1 << 4;
    }
    if (s->ticks % 40 == 0) for (i = 0; i <= ISLE_STOPS; i++) {   /* stuck at one? */
        Slot *t = &r->s[i];
        int at = i < ISLE_STOPS ? !(k >> i & 1) && isle_near(me, ISLE_STOP[i][0], ISLE_STOP[i][1], ISLE_STOP[i][2], i ? 11 : 9, 7)
                                : !(k >> 10 & 1) && isle_near(me, 103, 78, 64, 11, 7);
        if (at && t->count < ISLE_STUCK) { t->item = B_STONE; t->count++; }
    }
    k |= was;
    if (s->ticks % 20 == 0 && (k & ISLE_ALL) == ISLE_ALL && !(k & ISLE_DOORS) && isle_near(me, 56, 81, 43, 16, 12) && sim_in_area(s, 56 - ISLE_OFF, 43 - ISLE_OFF, 2)) {
        for (i = 54; i <= 58; i++) if (i != 56) {        /* a hidden Spark torch under each door holds it open, by the game's own rules */
            sim_set_block(w, s, i - ISLE_OFF, 79, 43 - ISLE_OFF, B_REDSTONE_TORCH);
            sim_schedule(w, s, i - ISLE_OFF, 81, 43 - ISLE_OFF); sim_schedule(w, s, i - ISLE_OFF, 82, 43 - ISLE_OFF);
        }
        k |= ISLE_DOORS;
    }
    if (s->ticks % 3 == 0 && !(k & ISLE_LIT) && (sec & ISLE_SECRETS) == ISLE_SECRETS && isle_near(me, 56, 80, 52, 9, 10)) {   /* all found: the ring lights, a block at a time, while you're there */
        int dx, dz, lit = 0, glass = state_from_name("tinted_glass");
        for (dz = -4; dz <= 4 && !lit; dz++) for (dx = -4; dx <= 4 && !lit; dx++) {
            int32_t x = 56 + dx - ISLE_OFF, z = 52 + dz - ISLE_OFF;
            if (dx * dx + dz * dz > 10 && dx * dx + dz * dz <= 20 && state_base(world_get(w, x, 79, z)) == glass) lit = sim_set_block(w, s, x, 79, z, B_LAMP);
        }
        if (!lit) k |= ISLE_LIT;
    }
    r->burn_max = (uint16_t)sec;
    i = (int)(s->ticks / 160 & 1);
    if (k != was || i != r->cook) { r->burn = (uint16_t)k; r->cook = (uint16_t)i; isle_signs(s, r); }
}

void sim_island_start(Sim *s, Person *me)
{
    size_t i, k;
    me->pl.x = FXI(ISLE_START_X - ISLE_OFF) + 2048; me->pl.y = FXI(ISLE_START_Y); me->pl.z = FXI(ISLE_START_Z - ISLE_OFF) + 2048;
    me->pl.yaw = 0; me->pl.pitch = 0;                     /* south: the front door ahead */
    me->fall_top = me->pl.y;
    s->spawn_x = ISLE_START_X - ISLE_OFF; s->spawn_y = ISLE_START_Y; s->spawn_z = ISLE_START_Z - ISLE_OFF;
    s->time = ISLAND_MORNING;
    for (i = 0; i < sizeof(ISLE_SIGN) / sizeof(ISLE_SIGN[0]); i++) {
        BlockEnt *e = isle_ent(s, ENT_SIGN, ISLE_SIGN[i]);
        if (e) sign_number(e, ISLE_SIGN[i][3]);
    }
    for (i = 0; i < sizeof(ISLE_CHEST) / sizeof(ISLE_CHEST[0]); i++) {
        BlockEnt *e = isle_ent(s, ENT_CHEST, ISLE_CHEST[i]);
        for (k = 0; e && k < sizeof(ISLE_HOLDS) / sizeof(ISLE_HOLDS[0]); k++)
            if (ISLE_HOLDS[k].chest == ISLE_CHEST[i][3]) isle_put(e, ISLE_HOLDS[k].at, ISLE_HOLDS[k].it, ISLE_HOLDS[k].n);
    }
    for (i = 0; i < sizeof(ISLE_FURNACE) / sizeof(ISLE_FURNACE[0]); i++) isle_ent(s, ENT_FURNACE, ISLE_FURNACE[i]);
    for (i = 0; i < sizeof(ISLE_MOB) / sizeof(ISLE_MOB[0]); i++) {
        const uint8_t *m = ISLE_MOB[i];
        sim_island_mob(s, m[0], m[1] - ISLE_OFF, m[2], m[3] - ISLE_OFF, m[0] == MOB_MINECART && i + 2 < sizeof(ISLE_MOB) / sizeof(ISLE_MOB[0]));
    }
    { BlockEnt *r = isle_rec_new(s); if (r) isle_signs(s, r); }
}
