/* 0.9: rails, boats and minecarts, after Beta 1.7.3. Rails join their neighbours when placed (Beta's rail logic),
 * powered rails pass power along up to 8 rails and brake carts while unpowered, detector rails give power while a
 * cart is on them. Boats sit on water and are paddled the way the rider looks; minecarts follow the rails with momentum.
 * Vehicles are creatures of their own kinds (MOB_BOAT, MOB_MINECART), so they keep, save and draw as creatures do.
 * Integer only; every step is bounded. SPDX-License-Identifier: MIT */
#include "sim_int.h"
#include <string.h>

#define BOAT_HW  3072                 /* 0.75: Beta's boat is 1.5 x 0.6 */
#define BOAT_H   2458
#define CART_HW  2007                 /* 0.49: and a minecart 0.98 x 0.7 */
#define CART_H   2867
#define PL_HW    1229                 /* the player's box (player.c) */
#define PL_H     7373
#define IDX(s, m) ((int)((m) - (s)->mob))

/* ---- rails ---- */
/* where each shape leads: the two cells it joins, the higher one a block up on a slope (Beta's setConnections) */
static const int8_t JOIN[10][2][3] = {
    { { 0, 0, -1 }, { 0, 0, 1 } }, { { -1, 0, 0 }, { 1, 0, 0 } }, { { -1, 0, 0 }, { 1, 1, 0 } }, { { -1, 1, 0 }, { 1, 0, 0 } },
    { { 0, 1, -1 }, { 0, 0, 1 } }, { { 0, 0, -1 }, { 0, 1, 1 } }, { { 1, 0, 0 }, { 0, 0, 1 } }, { { -1, 0, 0 }, { 0, 0, 1 } },
    { { -1, 0, 0 }, { 0, 0, -1 } }, { { 1, 0, 0 }, { 0, 0, -1 } } };
/* and the two ends a cart runs between, measured from the top of a slope (Beta's minecart table) */
static const int8_t ENDS[10][2][3] = {
    { { 0, 0, -1 }, { 0, 0, 1 } }, { { -1, 0, 0 }, { 1, 0, 0 } }, { { -1, -1, 0 }, { 1, 0, 0 } }, { { -1, 0, 0 }, { 1, -1, 0 } },
    { { 0, 0, -1 }, { 0, -1, 1 } }, { { 0, -1, -1 }, { 0, 0, 1 } }, { { 0, 0, 1 }, { 1, 0, 0 } }, { { 0, 0, 1 }, { -1, 0, 0 } },
    { { 0, 0, -1 }, { -1, 0, 0 } }, { { 0, 0, -1 }, { 1, 0, 0 } } };

static bid_t RAIL_ST[3][10][2];       /* [rail - B_RAIL][shape][powered] */
static int rails_ready;

static void rails_init(void)
{
    int i;
    if (rails_ready) return;
    registry_init();
    for (i = 0; i < STATE_COUNT; i++) {
        int b = state_base((bid_t)i);
        if (IS_RAIL(b)) RAIL_ST[b - B_RAIL][BLOCKS[i].level % 10][rs_on((bid_t)i) != 0] = (bid_t)i;
    }
    rails_ready = 1;
}

static int solid_cube(const World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t id = y >= W_Y0(w) && y < W_Y1(w) ? world_get(w, x, y, z) : B_AIR;
    return BLOCKS[id].solid && BLOCKS[id].opaque;
}
static int rail_at(const World *w, int32_t x, int32_t y, int32_t z)
{
    return y >= W_Y0(w) && y < W_Y1(w) && IS_RAIL(state_base(world_get(w, x, y, z)));
}
static int track_near(const World *w, int32_t x, int32_t y, int32_t z)   /* a rail here, a block up or a block down */
{
    return rail_at(w, x, y, z) || rail_at(w, x, y + 1, z) || rail_at(w, x, y - 1, z);
}

/* one rail and the cells it joins, as Beta's RailLogic */
typedef struct { int32_t x, y, z, c[2][3]; int base, straight, n; } Rail;

static void rl_joins(Rail *r, int sh)
{
    int k;
    r->n = 2;
    for (k = 0; k < 2; k++) {
        r->c[k][0] = r->x + JOIN[sh][k][0]; r->c[k][1] = r->y + JOIN[sh][k][1]; r->c[k][2] = r->z + JOIN[sh][k][2];
    }
}
static int rl_get(const World *w, int32_t x, int32_t y, int32_t z, Rail *r)
{
    bid_t id;
    if (!rail_at(w, x, y, z)) return 0;
    id = world_get(w, x, y, z);
    r->x = x; r->y = y; r->z = z;
    r->base = state_base(id);
    r->straight = r->base != B_RAIL;
    rl_joins(r, BLOCKS[id].level % 10);
    return 1;
}
static int rl_find(const World *w, int32_t x, int32_t y, int32_t z, Rail *r)
{
    return rl_get(w, x, y, z, r) || rl_get(w, x, y + 1, z, r) || rl_get(w, x, y - 1, z, r);
}
static int rl_has(const Rail *r, int32_t x, int32_t z)
{
    int k;
    for (k = 0; k < r->n; k++) if (r->c[k][0] == x && r->c[k][2] == z) return 1;
    return 0;
}
/* keep only the joins whose rail joins back */
static void rl_refresh(const World *w, Rail *r)
{
    int k = 0;
    while (k < r->n) {
        Rail o;
        if (!rl_find(w, r->c[k][0], r->c[k][1], r->c[k][2], &o) || !rl_has(&o, r->x, r->z)) {
            if (k == 0) memcpy(r->c[0], r->c[1], sizeof(r->c[0]));
            r->n--;
            continue;
        }
        r->c[k][0] = o.x; r->c[k][1] = o.y; r->c[k][2] = o.z;
        k++;
    }
}
static int rl_can(const Rail *r, const Rail *o) { return rl_has(r, o->x, o->z) || r->n < 2; }

static bid_t rl_state(const World *w, const Rail *r, int sh)
{
    bid_t cur = world_get(w, r->x, r->y, r->z);
    return RAIL_ST[r->base - B_RAIL][sh][r->straight && rs_on(cur)];
}

/* o turns to join r too (Beta's connectTo) */
static void rl_connect(World *w, Sim *s, Rail *o, const Rail *r)
{
    int n, sth, we, ea, sh = -1;
    if (o->n < 2) { o->c[o->n][0] = r->x; o->c[o->n][1] = r->y; o->c[o->n][2] = r->z; o->n++; }
    n = rl_has(o, o->x, o->z - 1); sth = rl_has(o, o->x, o->z + 1);
    we = rl_has(o, o->x - 1, o->z); ea = rl_has(o, o->x + 1, o->z);
    if (n || sth) sh = 0;
    if (we || ea) sh = 1;
    if (!o->straight) {
        if (sth && ea) sh = 6;
        if (sth && we) sh = 7;
        if (n && we) sh = 8;
        if (n && ea) sh = 9;
    }
    if (sh == 0) {
        if (rail_at(w, o->x, o->y + 1, o->z - 1)) sh = 4;
        if (rail_at(w, o->x, o->y + 1, o->z + 1)) sh = 5;
    }
    if (sh == 1) {
        if (rail_at(w, o->x + 1, o->y + 1, o->z)) sh = 2;
        if (rail_at(w, o->x - 1, o->y + 1, o->z)) sh = 3;
    }
    if (sh < 0) sh = 0;
    sim_set_block(w, s, o->x, o->y, o->z, rl_state(w, o, sh));
}

/* would the rail in that cell (or a block up or down) join r? */
static int rl_accepts(const World *w, int32_t x, int32_t y, int32_t z, const Rail *r)
{
    Rail o;
    if (!rl_find(w, x, y, z, &o)) return 0;
    rl_refresh(w, &o);
    return rl_can(&o, r);
}

/* choose r's shape from its neighbours, and have them turn to it (Beta's func_792_a). pw: power reaches it, which
 * decides which way a crossing of three turns */
static void rl_place(World *w, Sim *s, Rail *r, int pw, int placing)
{
    int n = rl_accepts(w, r->x, r->y, r->z - 1, r), sth = rl_accepts(w, r->x, r->y, r->z + 1, r);
    int we = rl_accepts(w, r->x - 1, r->y, r->z, r), ea = rl_accepts(w, r->x + 1, r->y, r->z, r);
    int sh = -1, k;
    bid_t want;
    if ((n || sth) && !we && !ea) sh = 0;
    if ((we || ea) && !n && !sth) sh = 1;
    if (!r->straight) {
        if (sth && ea && !n && !we) sh = 6;
        if (sth && we && !n && !ea) sh = 7;
        if (n && we && !sth && !ea) sh = 8;
        if (n && ea && !sth && !we) sh = 9;
    }
    if (sh < 0) {
        if (n || sth) sh = 0;
        if (we || ea) sh = 1;
        if (!r->straight) {
            if (pw) {
                if (sth && ea) sh = 6;
                if (we && sth) sh = 7;
                if (ea && n) sh = 9;
                if (n && we) sh = 8;
            } else {
                if (n && we) sh = 8;
                if (ea && n) sh = 9;
                if (we && sth) sh = 7;
                if (sth && ea) sh = 6;
            }
        }
    }
    if (sh == 0) {
        if (rail_at(w, r->x, r->y + 1, r->z - 1)) sh = 4;
        if (rail_at(w, r->x, r->y + 1, r->z + 1)) sh = 5;
    }
    if (sh == 1) {
        if (rail_at(w, r->x + 1, r->y + 1, r->z)) sh = 2;
        if (rail_at(w, r->x - 1, r->y + 1, r->z)) sh = 3;
    }
    if (sh < 0) sh = 0;
    rl_joins(r, sh);
    want = rl_state(w, r, sh);
    if (!placing && world_get(w, r->x, r->y, r->z) == want) return;
    sim_set_block(w, s, r->x, r->y, r->z, want);
    for (k = 0; k < r->n; k++) {
        Rail o;
        if (!rl_find(w, r->c[k][0], r->c[k][1], r->c[k][2], &o)) continue;
        rl_refresh(w, &o);
        if (rl_can(&o, r)) rl_connect(w, s, &o, r);
    }
}

/* a powered rail passes power along a straight run of powered rails, 8 at most (Beta's func_27044_a) */
static int chain_at(const World *w, int32_t x, int32_t y, int32_t z, int dir, int depth, int sh);
static int chain(const World *w, int32_t x, int32_t y, int32_t z, int sh, int dir, int depth)
{
    int down = 1;
    if (depth >= 8) return 0;
    switch (sh) {
    case 0: z += dir ? 1 : -1; break;
    case 1: x += dir ? -1 : 1; break;
    case 2: if (dir) x--; else { x++; y++; down = 0; } sh = 1; break;
    case 3: if (dir) { x--; y++; down = 0; } else x++; sh = 1; break;
    case 4: if (dir) z++; else { z--; y++; down = 0; } sh = 0; break;
    case 5: if (dir) { z++; y++; down = 0; } else z--; sh = 0; break;
    default: return 0;
    }
    return chain_at(w, x, y, z, dir, depth, sh) || (down && chain_at(w, x, y - 1, z, dir, depth, sh));
}
static int chain_at(const World *w, int32_t x, int32_t y, int32_t z, int dir, int depth, int sh)
{
    bid_t id;
    int s2;
    if (y < W_Y0(w) || y >= W_Y1(w)) return 0;
    id = world_get(w, x, y, z);
    if (state_base(id) != B_POWERED_RAIL || !rs_on(id)) return 0;
    s2 = BLOCKS[id].level;
    if (sh == 1 && (s2 == 0 || s2 == 4 || s2 == 5)) return 0;
    if (sh == 0 && (s2 == 1 || s2 == 2 || s2 == 3)) return 0;
    if (rs_powered(w, x, y, z) || rs_powered(w, x, y + 1, z)) return 1;
    return chain(w, x, y, z, s2, dir, depth + 1);
}

/* a minecart in the cell? (on the rail there, or at the top of its slope) */
static int cart_on(const Sim *s, int32_t x, int32_t y, int32_t z)
{
    int i;
    for (i = 0; i < MOB_MAX; i++) {
        const Mob *m = &s->mob[i];
        int32_t my;
        if (!m->health || m->kind != MOB_MINECART || fx_floor(m->b.x) != x || fx_floor(m->b.z) != z) continue;
        my = fx_floor(m->b.y);
        if (my == y || my == y + 1) return 1;
    }
    return 0;
}

static int power_part_near(const World *w, int32_t x, int32_t y, int32_t z)   /* something that gives power is beside it */
{
    static const int8_t D[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    int k;
    for (k = 0; k < 6; k++) {
        int b;
        if (y + D[k][1] < W_Y0(w) || y + D[k][1] >= W_Y1(w)) continue;
        b = state_base(world_get(w, x + D[k][0], y + D[k][1], z + D[k][2]));
        if (b == B_WIRE || b == B_REDSTONE_TORCH || b == B_LEVER || IS_BUTTON(b) || IS_PLATE(b) || b == B_REPEATER || b == B_DETECTOR_RAIL)
            return 1;
    }
    return 0;
}

/* a rail's update: a slope with nothing to lean on breaks; powered rails follow their power, detector rails let go
 * once no cart is on them; a plain rail where three meet turns with power (Beta's onNeighborBlockChange) */
void rail_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int base = state_base(id), sh = BLOCKS[id].level % 10, on = rs_on(id);
    rails_init();
    if ((sh == 2 && !solid_cube(w, x + 1, y, z)) || (sh == 3 && !solid_cube(w, x - 1, y, z))
        || (sh == 4 && !solid_cube(w, x, y, z - 1)) || (sh == 5 && !solid_cube(w, x, y, z + 1))) {
        if (!s->creative) sim_drop_item(s, FXI(x) + 2048, FXI(y) + 1024, FXI(z) + 2048, (item_t)base, 1);
        rs_changed(w, s, x, y, z, B_AIR);
        return;
    }
    if (base == B_POWERED_RAIL) {
        int want = rs_powered(w, x, y, z) || rs_powered(w, x, y + 1, z) || chain(w, x, y, z, sh, 1, 0) || chain(w, x, y, z, sh, 0, 0);
        if (want != on) {
            rs_changed(w, s, x, y, z, RAIL_ST[1][sh][want]);
            if (sh >= 2) sim_schedule_around(w, s, x, y + 1, z);
        }
    } else if (base == B_DETECTOR_RAIL) {
        if (on && !cart_on(s, x, y, z)) rs_changed(w, s, x, y, z, RAIL_ST[2][sh][0]);
        else if (on) sim_schedule(w, s, x, y, z);       /* still a cart on it: look again later */
    } else if (power_part_near(w, x, y, z)) {
        int near = track_near(w, x, y, z - 1) + track_near(w, x, y, z + 1) + track_near(w, x - 1, y, z) + track_near(w, x + 1, y, z);
        Rail r;
        if (near == 3 && rl_get(w, x, y, z, &r)) rl_place(w, s, &r, rs_powered(w, x, y, z), 0);
    }
}

/* ---- vehicles ---- */
static fx32 hyp(fx32 a, fx32 b)
{
    uint64_t v = (uint64_t)((int64_t)a * a + (int64_t)b * b), r = 0, bit = (uint64_t)1 << 62;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1;
        bit >>= 2;
    }
    return (fx32)r;
}
static fx32 clampv(fx32 v) { return v > CART_FASTEST ? CART_FASTEST : v < -CART_FASTEST ? -CART_FASTEST : v; }

fx32 ride_seat(const Mob *m) { return m->kind == MOB_BOAT ? 205 : m->kind == MOB_MINECART ? 410 : 2458; }

static BlockEnt *cart_ent(Sim *s, int32_t id) { return id ? sim_ent(s, id, CART_ENT_Y, CART_ENT_Z) : NULL; }
#define HOLDS_CHEST(m) (((m)->kind == MOB_MINECART && CART_KIND(m) == CART_STORAGE) || ((m)->kind == MOB_BOAT && ((m)->extra & 8)))   /* 1.5: chest boats too */
/* a storage record of 27 slots, numbered after the others; 0 if none is free */
static int32_t new_cart_ent(Sim *s)
{
    int32_t id = 0;
    int i;
    for (i = 0; i < ENT_MAX; i++) if (s->ent[i].kind == ENT_CART && s->ent[i].x > id) id = s->ent[i].x;
    for (i = 0; i < ENT_MAX && s->ent[i].kind; i++) { }
    if (i == ENT_MAX) return 0;
    memset(&s->ent[i], 0, sizeof(s->ent[i]));
    s->ent[i].kind = ENT_CART; s->ent[i].x = id + 1; s->ent[i].y = CART_ENT_Y; s->ent[i].z = CART_ENT_Z;
    return id + 1;
}

/* 1.9.9: a creature or vehicle the tutorial map starts with; store: a storage cart with something in it */
void sim_island_mob(Sim *s, int kind, int32_t x, int32_t y, int32_t z, int store)
{
    Mob *m = mob_add(s, kind, x, y, z);
    if (!m) return;
    if (kind == MOB_MINECART || kind == MOB_BOAT) { m->b.yaw = 16384; m->wait = 0; }   /* facing east */
    if (store) {
        int32_t id = new_cart_ent(s);
        BlockEnt *e = cart_ent(s, id);
        if (!e) return;
        m->extra = CART_STORAGE << 4; m->wx = id;
        e->s[12].item = I_COPPER_INGOT; e->s[12].count = 5;
        e->s[14].item = I_DIAMOND; e->s[14].count = 1;
    }
}

void ride_forget(Sim *s, const Mob *m)
{
    BlockEnt *e = HOLDS_CHEST(m) ? cart_ent(s, m->wx) : NULL;
    if (e && e->kind == ENT_CART) memset(e, 0, sizeof(*e));
}

/* Beta: a punched boat or cart leaves itself (a cart also its chest and what it held, or its furnace) */
void ride_broken(Sim *s, Mob *m)
{
    fx32 x = m->b.x, y = m->b.y + 2048, z = m->b.z;
    BlockEnt *e = HOLDS_CHEST(m) ? cart_ent(s, m->wx) : NULL;
    if (e && e->kind == ENT_CART) {
        if (!s->creative) sim_spill(s, x, y, z, e->s, CHEST_N);
        memset(e, 0, sizeof(*e));
    }
    if (s->creative) return;
    if (m->kind == MOB_BOAT) {                          /* 1.5: of its own wood, and its chest */
        sim_drop_item(s, x, y, z, BOAT_OF(m->extra & 7), 1);
        if (m->extra & 8) sim_drop_item(s, x, y, z, B_CHEST, 1);
        return;
    }
    sim_drop_item(s, x, y, z, I_MINECART, 1);
    if (CART_KIND(m) == CART_STORAGE) sim_drop_item(s, x, y, z, B_CHEST, 1);
    if (CART_KIND(m) == CART_POWERED) sim_drop_item(s, x, y, z, B_FURNACE, 1);
}

int ride_cart_near(const Sim *s, int32_t id)
{
    int i;
    for (i = 0; i < MOB_MAX; i++) {
        const Mob *m = &s->mob[i];
        int64_t dx, dy, dz;
        if (!m->health || !HOLDS_CHEST(m) || m->wx != id) continue;
        dx = fx_floor(m->b.x) - fx_floor(s->pl.x); dy = fx_floor(m->b.y) - fx_floor(s->pl.y); dz = fx_floor(m->b.z) - fx_floor(s->pl.z);
        return dx * dx + dy * dy + dz * dz <= 64;
    }
    return 0;
}

/* 1.1: where the player gets off a boat, cart or pig. On top of it if the player's box fits there (as before), else
 * the nearest open cell beside it, one with ground under it first, never in lava. With no room anywhere the player
 * stays on, unless must (the mount is gone), when it is on top as before. Returns 1 if the player got off */
static int open_spot(const World *w, fx32 x, fx32 y, fx32 z)
{
    int32_t bx = fx_floor(x), by = fx_floor(y), bz = fx_floor(z);
    return player_box_free(w, x, y, z) && BLOCKS[world_get(w, bx, by, bz)].liquid != LIQ_LAVA
        && BLOCKS[world_get(w, bx, by + 1, bz)].liquid != LIQ_LAVA;
}

int ride_get_off(World *w, Sim *s, const Mob *m, int must)
{
    static const int8_t SIDE[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
    fx32 x = m->b.x, y = m->b.y + mob_height(m), z = m->b.z;
    int32_t bx = fx_floor(m->b.x), by = fx_floor(m->b.y), bz = fx_floor(m->b.z);
    int pass, dy, i, found = open_spot(w, x, y, z);
    for (pass = 0; pass < 2 && !found; pass++) for (dy = 0; dy < 2 && !found; dy++) for (i = 0; i < 8 && !found; i++) {
        int32_t cx = bx + SIDE[i][0], cy = by + dy, cz = bz + SIDE[i][1];
        if (pass == 0 && !BLOCKS[world_get(w, cx, cy - 1, cz)].solid) continue;
        if (open_spot(w, FXI(cx) + 2048, FXI(cy), FXI(cz) + 2048)) { x = FXI(cx) + 2048; y = FXI(cy); z = FXI(cz) + 2048; found = 1; }
    }
    if (!found && !must) return 0;
    s->riding = 0;
    s->pl.x = x; s->pl.y = y; s->pl.z = z;
    s->fall_top = s->pl.y;
    return 1;
}

/* the use button on a vehicle: in, out, open a storage cart, or feed a powered one coal */
int ride_use(World *w, Sim *s, const SimIn *in, uint32_t *ev)
{
    Mob *m = mob_aimed(w, s);
    Slot *k = &s->inv.s[s->inv.sel % HOTBAR_N];
    int id;
    if (!m || !IS_VEHICLE(m->kind)) return 0;
    if (!(in->press & SIM_PLACE)) return 1;            /* a held button does nothing more */
    id = IDX(s, m) + 1;
    if (s->riding == id) {                              /* out again: on top of it, or 1.1 beside it if that has no room */
        if (ride_get_off(w, s, m, 0)) *ev |= SIM_EV_RIDE;
        return 1;
    }
    if (m->kind == MOB_BOAT && !(m->extra & 8) && k->count && k->item == B_CHEST && !s->riding) {   /* 1.5: a chest put in a boat */
        int32_t cid = new_cart_ent(s);
        if (!cid) { *ev |= SIM_EV_FULL; return 1; }
        m->wx = cid; m->extra |= 8;
        if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
        s->hash = sim_mix(s->hash, 0xC4E50000u ^ (uint32_t)id);
        *ev |= SIM_EV_PLACED;
        return 1;
    }
    if ((m->kind == MOB_MINECART && CART_KIND(m) == CART_STORAGE) || (m->kind == MOB_BOAT && (m->extra & 8) && (in->down || s->riding == id))) {
        if (!cart_ent(s, m->wx)) return 1;          /* 1.5: a chest boat's chest: sneak and use it (or use it while riding) */
        s->open = OPEN_CHEST;
        s->open_x = m->wx; s->open_y = CART_ENT_Y; s->open_z = CART_ENT_Z;
        *ev |= SIM_EV_OPEN_CHEST;
        return 1;
    }
    if (m->kind == MOB_MINECART && CART_KIND(m) == CART_POWERED) {   /* Beta: coal keeps it pushing away from the player */
        if (!k->count || (k->item != I_COAL && k->item != I_CHARCOAL)) return 1;
        if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
        m->timer = (uint16_t)(m->timer > 65535 - CART_FUEL ? 65535 : m->timer + CART_FUEL);
        m->wx = m->b.x - s->pl.x; m->wz = m->b.z - s->pl.z;
        s->hash = sim_mix(s->hash, 0xF0E10000u ^ (uint32_t)id);
        *ev |= SIM_EV_PLACED;
        return 1;
    }
    if (s->riding) return 1;
    s->riding = (uint8_t)id;
    *ev |= SIM_EV_RIDE;
    return 1;
}

/* placing a rail, a boat or a minecart */
int ride_place(World *w, Sim *s, const SimIn *in, const RayHit *r, uint32_t *ev)
{
    Slot *k = &s->inv.s[s->inv.sel % HOTBAR_N];
    item_t it = k->count ? k->item : 0;
    Mob *m;
    rails_init();
    if (IS_RAIL(it)) {
        int32_t x = r->px, y = r->py, z = r->pz;
        bid_t there;
        Rail rl;
        if (!r->hit) return 0;
        if (BLOCKS[world_get(w, r->x, r->y, r->z)].flags & BF_REPLACE) { x = r->x; y = r->y; z = r->z; }
        if (y < W_Y0(w) + 1 || y >= W_Y1(w)) return 1;
        there = world_get(w, x, y, z);
        if (there != B_AIR && !BLOCKS[there].liquid && !(BLOCKS[there].flags & BF_REPLACE)) return 1;
        if (!solid_cube(w, x, y - 1, z)) return 1;      /* a rail lies on a whole block */
        if (!sim_set_block(w, s, x, y, z, (bid_t)it)) return 1;
        if (rl_get(w, x, y, z, &rl)) rl_place(w, s, &rl, rs_powered(w, x, y, z), 1);
        if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
        *ev |= SIM_EV_PLACED;
        return 1;
    }
    if (IS_BOAT_ITEM(it)) {                             /* Beta: on top of the water (or block) it is aimed at. 1.5: any wood */
        RayHit lr = player_raycast_liquid(w, &s->pl);
        int32_t cid = 0;
        if (!(in->press & SIM_PLACE)) return 1;
        if (!lr.hit || lr.y + 1 >= W_Y1(w) || !sim_in_area(s, lr.x, lr.z, 1)) return 1;
        if (BLOCKS[world_get(w, lr.x, lr.y + 1, lr.z)].solid) return 1;   /* 1.9.8: aimed at the foot of a wall, it went inside the wall */
        if (IS_CHEST_BOAT(it) && !(cid = new_cart_ent(s))) { *ev |= SIM_EV_FULL; return 1; }
        m = mob_add(s, MOB_BOAT, lr.x, lr.y + 1, lr.z);
        if (!m) { BlockEnt *e = cart_ent(s, cid); if (e) memset(e, 0, sizeof(*e)); *ev |= SIM_EV_FULL; return 1; }
        m->extra = (uint8_t)(BOAT_WOOD(it) | (cid ? 8 : 0));
        if (cid) m->wx = cid;
    } else if (it == I_MINECART || it == I_STORAGE_MINECART || it == I_POWERED_MINECART) {
        int kind = it == I_STORAGE_MINECART ? CART_STORAGE : it == I_POWERED_MINECART ? CART_POWERED : CART_PLAIN, i = ENT_MAX;
        int32_t id = 0;
        if (!(in->press & SIM_PLACE)) return 1;
        if (!r->hit || !rail_at(w, r->x, r->y, r->z)) return 1;   /* only on a rail */
        if (kind == CART_STORAGE) {                     /* its 27 slots: a record of their own, numbered after the others */
            for (i = 0; i < ENT_MAX; i++) if (s->ent[i].kind == ENT_CART && s->ent[i].x > id) id = s->ent[i].x;
            id++;
            for (i = 0; i < ENT_MAX && s->ent[i].kind; i++) { }
            if (i == ENT_MAX) { *ev |= SIM_EV_FULL; return 1; }
        }
        m = mob_add(s, MOB_MINECART, r->x, r->y, r->z);
        if (!m) { *ev |= SIM_EV_FULL; return 1; }
        m->extra = (uint8_t)(kind << 4);
        if (i < ENT_MAX) {
            memset(&s->ent[i], 0, sizeof(s->ent[i]));
            s->ent[i].kind = ENT_CART; s->ent[i].x = id; s->ent[i].y = CART_ENT_Y; s->ent[i].z = CART_ENT_Z;
            m->wx = id;
        }
    } else return 0;
    m->b.yaw = s->pl.yaw;
    m->wait = 0;
    if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
    *ev |= SIM_EV_PLACED;
    return 1;
}

/* the rider paddles: Beta adds a fifth of the rider's own push, about 0.0036 a tick toward where they steer */
void ride_steer(Sim *s, const SimIn *in)
{
    Mob *m = &s->mob[s->riding - 1];
    fx32 sn = fx_sin(s->pl.yaw), cs = fx_cos(s->pl.yaw), ax, az, a = 15;
    if (m->kind != MOB_BOAT || !m->health || (!in->fwd && !in->strafe)) return;
    if (in->fwd && in->strafe) a = 11;
    ax = sn * in->fwd - cs * in->strafe;
    az = cs * in->fwd + sn * in->strafe;
    m->b.vx += fx_mul(ax, a); m->b.vz += fx_mul(az, a);
}

/* the height of the rail's top under a point, if there is a rail there (Beta's func_514_g, less its half block) */
static int rail_height(const World *w, fx32 x, fx32 y, fx32 z, fx32 *h)
{
    int32_t i = fx_floor(x), j = fx_floor(y), k = fx_floor(z);
    int sh;
    fx32 fx_ = x - FXI(i), fz = z - FXI(k);
    if (rail_at(w, i, j - 1, k)) j--;
    if (!rail_at(w, i, j, k)) return 0;
    sh = BLOCKS[world_get(w, i, j, k)].level % 10;
    if (fx_ < 0) fx_ = 0;
    if (fx_ > FX_ONE) fx_ = FX_ONE;
    if (fz < 0) fz = 0;
    if (fz > FX_ONE) fz = FX_ONE;
    *h = FXI(j) + (sh == 2 ? fx_ : sh == 3 ? FX_ONE - fx_ : sh == 4 ? FX_ONE - fz : sh == 5 ? fz : 0);
    return 1;
}

/* Beta's EntityMinecart.onUpdate, on a rail and off it */
static void cart_tick(World *w, Sim *s, Mob *m, int ridden)
{
    Player *b = &m->b;
    int32_t i = fx_floor(b->x), j = fx_floor(b->y), k = fx_floor(b->z);
    int kind = CART_KIND(m), pushing = 0;
    bid_t id;
    b->vy -= 164;                                       /* 0.04 */
    if (rail_at(w, i, j - 1, k)) j--;
    id = rail_at(w, i, j, k) ? world_get(w, i, j, k) : B_AIR;
    if (IS_RAIL(state_base(id))) {
        int sh = BLOCKS[id].level % 10, boost = 0, brake = 0, dx, dz;
        const int8_t (*e)[3] = ENDS[sh];
        fx32 h0 = 0, h1, sp, x0, z0, ddx, ddz, t, mx, mz;
        int had = rail_height(w, b->x, b->y, b->z, &h0);
        if (state_base(id) == B_POWERED_RAIL) { boost = rs_on(id); brake = !boost; }
        b->y = FXI(j) + (sh >= 2 && sh <= 5 ? FX_ONE : 0);
        if (sh == 2) b->vx -= 32;                       /* downhill pulls (1/128) */
        if (sh == 3) b->vx += 32;
        if (sh == 4) b->vz += 32;
        if (sh == 5) b->vz -= 32;
        dx = e[1][0] - e[0][0]; dz = e[1][2] - e[0][2];
        if ((int64_t)b->vx * dx + (int64_t)b->vz * dz < 0) { dx = -dx; dz = -dz; }
        sp = hyp(b->vx, b->vz);                         /* all the speed goes along the rail */
        if (dx && dz) { b->vx = dx > 0 ? fx_mul(sp, 2896) : -fx_mul(sp, 2896); b->vz = dz > 0 ? fx_mul(sp, 2896) : -fx_mul(sp, 2896); }
        else { b->vx = dx > 0 ? sp : dx < 0 ? -sp : 0; b->vz = dz > 0 ? sp : dz < 0 ? -sp : 0; }
        if (brake) {                                    /* an unpowered powered rail stops a slow cart, halves a fast one */
            if (hyp(b->vx, b->vz) < 123) b->vx = b->vz = 0;
            else { b->vx /= 2; b->vz /= 2; }
        }
        x0 = FXI(i) + 2048 + e[0][0] * 2048; z0 = FXI(k) + 2048 + e[0][2] * 2048;   /* onto the line between the ends */
        ddx = (e[1][0] - e[0][0]) * 2048; ddz = (e[1][2] - e[0][2]) * 2048;
        if (!ddx) { b->x = FXI(i) + 2048; t = b->z - FXI(k); }
        else if (!ddz) { b->z = FXI(k) + 2048; t = b->x - FXI(i); }
        else t = 2 * (fx_mul(b->x - x0, ddx) + fx_mul(b->z - z0, ddz));
        b->x = x0 + fx_mul(ddx, t); b->z = z0 + fx_mul(ddz, t);
        mx = clampv(ridden ? b->vx * 3 / 4 : b->vx); mz = clampv(ridden ? b->vz * 3 / 4 : b->vz);
        {
            int hit = body_push(w, b, CART_HW, CART_H, mx, 0, mz);
            if (hit & 1) b->vx = 0;
            if (hit & 2) b->vz = 0;
        }
        if (e[0][1] && fx_floor(b->x) - i == e[0][0] && fx_floor(b->z) - k == e[0][2]) b->y += FXI(e[0][1]);
        else if (e[1][1] && fx_floor(b->x) - i == e[1][0] && fx_floor(b->z) - k == e[1][2]) b->y += FXI(e[1][1]);
        if (ridden) { b->vx = fx_mul(b->vx, 4084); b->vz = fx_mul(b->vz, 4084); }   /* 0.997 */
        else {
            if (kind == CART_POWERED) {
                fx32 pl = hyp(m->wx, m->wz);
                if (pl > 41) {                          /* its fire pushes it along */
                    pushing = 1;
                    b->vx = fx_mul(b->vx, 3277) + (fx32)((int64_t)m->wx * 164 / pl);
                    b->vz = fx_mul(b->vz, 3277) + (fx32)((int64_t)m->wz * 164 / pl);
                } else { b->vx = fx_mul(b->vx, 3686); b->vz = fx_mul(b->vz, 3686); }
            }
            b->vx = fx_mul(b->vx, 3932); b->vz = fx_mul(b->vz, 3932);   /* 0.96 */
        }
        b->vy = 0;
        if (rail_height(w, b->x, b->y, b->z, &h1)) {   /* going down a slope gains speed, going up loses it */
            if (had) {
                fx32 gain = (h0 - h1) / 20;
                sp = hyp(b->vx, b->vz);
                if (sp > 0) {
                    fx32 to = sp + gain < 0 ? 0 : sp + gain;
                    b->vx = (fx32)((int64_t)b->vx * to / sp); b->vz = (fx32)((int64_t)b->vz * to / sp);
                }
            }
            b->y = h1;
        }
        if (fx_floor(b->x) != i || fx_floor(b->z) != k) {   /* into the next cell: the speed points that way */
            sp = hyp(b->vx, b->vz);
            b->vx = sp * (fx_floor(b->x) - i); b->vz = sp * (fx_floor(b->z) - k);
        }
        if (kind == CART_POWERED) {                     /* it keeps pushing the way it goes, unless turned back */
            fx32 pl = hyp(m->wx, m->wz);
            if (pl > 41 && hyp(b->vx, b->vz) > 130) {
                if ((int64_t)m->wx * b->vx + (int64_t)m->wz * b->vz < 0) m->wx = m->wz = 0;
                else { m->wx = b->vx; m->wz = b->vz; }
            }
        }
        if (boost) {                                    /* a powered rail speeds a moving cart, and starts a still one off a wall */
            sp = hyp(b->vx, b->vz);
            if (sp > 41) { b->vx += (fx32)((int64_t)b->vx * 246 / sp); b->vz += (fx32)((int64_t)b->vz * 246 / sp); }
            else if (sh == 1) { if (solid_cube(w, i - 1, j, k)) b->vx = 82; else if (solid_cube(w, i + 1, j, k)) b->vx = -82; }
            else if (sh == 0) { if (solid_cube(w, i, j, k - 1)) b->vz = 82; else if (solid_cube(w, i, j, k + 1)) b->vz = -82; }
        }
    } else {                                            /* off the rails: it rolls and falls */
        int hit;
        b->vx = clampv(b->vx); b->vz = clampv(b->vz);
        if (b->on_ground) { b->vx /= 2; b->vy /= 2; b->vz /= 2; }
        hit = body_push(w, b, CART_HW, CART_H, b->vx, b->vy, b->vz);
        if (hit & 1) b->vx = 0;
        if (hit & 2) b->vz = 0;
        if (hit & 4) b->vy = 0;
        if (!b->on_ground) { b->vx = fx_mul(b->vx, 3891); b->vy = fx_mul(b->vy, 3891); b->vz = fx_mul(b->vz, 3891); }
    }
    if (kind == CART_POWERED && pushing && m->timer && !(m->age & 3) && !--m->timer) m->wx = m->wz = 0;
    if (hyp(b->vx, b->vz) > 41) {                       /* it lines up with the way it rolls, either end first */
        uint16_t to = yaw_toward(b->vx, b->vz);
        int d = (int16_t)(uint16_t)(to - b->yaw);
        if (d > 16384 || d < -16384) to = (uint16_t)(to + 32768);
        b->yaw = to;
    }
    {                                                   /* on a detector rail: it gives power */
        int32_t x = fx_floor(b->x), y = fx_floor(b->y), z = fx_floor(b->z);
        if (rail_at(w, x, y - 1, z) && !rail_at(w, x, y, z)) y--;
        id = rail_at(w, x, y, z) ? world_get(w, x, y, z) : B_AIR;
        if (state_base(id) == B_DETECTOR_RAIL && !rs_on(id) && sim_in_area(s, x, z, 1))
            rs_changed(w, s, x, y, z, RAIL_ST[2][BLOCKS[id].level % 10][1]);
    }
}

/* Beta's EntityBoat.onUpdate: water lifts it, a hard knock on a bank breaks it */
static uint32_t boat_tick(World *w, Sim *s, Mob *m)
{
    Player *b = &m->b;
    int n = 0, j, hit;
    fx32 sp;
    for (j = 0; j < 5; j++) {                           /* how many fifths of it sit in water */
        fx32 y = b->y + BOAT_H * (2 * j + 1) / 10 - 512;
        if (y >= FXI(W_Y0(w)) && y < FXI(W_Y1(w)) && BLOCKS[world_get(w, fx_floor(b->x), fx_floor(y), fx_floor(b->z))].liquid == LIQ_WATER) n++;
    }
    if (n < 5) b->vy += 164 * (2 * n - 5) / 5;
    else { if (b->vy < 0) b->vy /= 2; b->vy += 29; }
    b->vx = clampv(b->vx); b->vz = clampv(b->vz);
    if (b->on_ground) { b->vx /= 2; b->vy /= 2; b->vz /= 2; }
    sp = hyp(b->vx, b->vz);
    body_through_lily = 1;                              /* 1.5: no smashing them, no stopping */
    hit = body_push(w, b, BOAT_HW, BOAT_H, b->vx, b->vy, b->vz);
    body_through_lily = 0;
    if (hit & 4) b->vy = 0;
    if ((hit & 3) && sp > 614) {                        /* 0.15 a tick into something: it breaks up */
        fx32 x = b->x, y = b->y + 1024, z = b->z;
        if (!s->creative) {                              /* 1.5: planks of its wood; a chest boat keeps its chest and things */
            BlockEnt *e = (m->extra & 8) ? cart_ent(s, m->wx) : NULL;
            sim_drop_item(s, x, y, z, WOOD_BLOCK(m->extra & 7, WP_PLANKS), 3); sim_drop_item(s, x, y, z, I_STICK, 2);
            if (m->extra & 8) sim_drop_item(s, x, y, z, B_CHEST, 1);
            if (e && e->kind == ENT_CART) { sim_spill(s, x, y, z, e->s, CHEST_N); memset(e, 0, sizeof(*e)); }
        }
        s->hash = sim_mix(s->hash, 0xB0A70000u ^ (uint32_t)IDX(s, m));
        mob_remove(s, m);
        return SIM_EV_BROKE;
    }
    if (hit & 1) b->vx = 0;
    if (hit & 2) b->vz = 0;
    b->vx = fx_mul(b->vx, 4055); b->vy = fx_mul(b->vy, 3891); b->vz = fx_mul(b->vz, 4055);   /* 0.99, 0.95 */
    if (sp > 41) {                                      /* it turns, at most 20 degrees a tick, the way it moves */
        int d = (int16_t)(uint16_t)(yaw_toward(b->vx, b->vz) - b->yaw);
        if (d > 3641) d = 3641;
        if (d < -3641) d = -3641;
        b->yaw = (uint16_t)(b->yaw + d);
    }
    return 0;
}

uint32_t ride_tick(World *w, Sim *s, Mob *m)
{
    int ridden = IDX(s, m) + 1 == s->riding;
    uint32_t ev = 0;
    rails_init();
    if (m->health < MOBS_VEHICLE_HEALTH && m->age % 2 == 0) m->health++;   /* a knock wears off, as Beta's damage does */
    if (m->kind == MOB_BOAT) { ev = boat_tick(w, s, m); if (!m->health) return ev; }
    else cart_tick(w, s, m, ridden);
    {                                                   /* 0.9.1: a rolling cart rumbles, a moving boat laps the water */
        fx32 v = (m->b.vx < 0 ? -m->b.vx : m->b.vx) + (m->b.vz < 0 ? -m->b.vz : m->b.vz);
        if (m->kind == MOB_MINECART && v > 160 && m->age % 8 == 0)
            sim_sound_at(s, SND_MINECART, m->b.x, m->b.y, m->b.z, v > 2400 ? 3 : v / 800);
        else if (m->kind == MOB_BOAT && v > 300 && m->age % 12 == 0) sim_sound_at(s, SND_BOAT, m->b.x, m->b.y, m->b.z, 0);
    }
    if (!s->riding) {                                   /* the player walking into it pushes it, and is pushed back a little */
        fx32 hw = m->kind == MOB_BOAT ? BOAT_HW : CART_HW, h = m->kind == MOB_BOAT ? BOAT_H : CART_H;
        fx32 dx = s->pl.x - m->b.x, dz = s->pl.z - m->b.z, d;
        if (dx > -(hw + PL_HW) && dx < hw + PL_HW && dz > -(hw + PL_HW) && dz < hw + PL_HW
            && s->pl.y < m->b.y + h && s->pl.y + PL_H > m->b.y && (d = hyp(dx, dz)) > 41) {
            fx32 f = d < FX_ONE ? 205 : (fx32)((int64_t)205 * FX_ONE / d);   /* 0.05, less from farther */
            fx32 px = (fx32)((int64_t)dx * f / d), pz = (fx32)((int64_t)dz * f / d);
            m->b.vx -= px; m->b.vz -= pz;
            if (m->kind == MOB_BOAT) { s->pl.vx += px; s->pl.vz += pz; }
            else { s->pl.vx += px / 4; s->pl.vz += pz / 4; }
        }
    }
    return ev;
}
