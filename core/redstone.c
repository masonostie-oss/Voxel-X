/* 0.7: redstone. Torches, wire, levers, buttons, pressure plates, repeaters, pistons and powered doors.
 * Every change runs through the block update queue in sim.c, so a circuit is part of the deterministic run.
 * Rules follow Beta 1.7.3 in spirit, made simpler where noted. SPDX-License-Identifier: MIT */
#include "sim_int.h"
#include <stdio.h>
#include <string.h>

/* directions: 0 south (+z), 1 north (-z), 2 east (+x), 3 west (-x), 4 up, 5 down. d ^ 1 is the opposite */
static const int8_t DX[6] = { 0, 0, 1, -1, 0, 0 }, DY[6] = { 0, 0, 0, 0, 1, -1 }, DZ[6] = { 1, -1, 0, 0, 0, 0 };
static const char *const DIRN[6] = { "south", "north", "east", "west", "up", "down" };

/* what each state is, worked out once from its properties */
static int8_t  DIR[STATE_MAX];      /* its facing, -1 none */
static uint8_t ON[STATE_MAX];       /* lit, powered or pushed out */
static bid_t   WIRE[16], RTORCH[6][2], LEVER[6][2], BUTTON[WOOD_N + 1][6][2], PLATE[WOOD_N + 1][2], REP[4][5][2], PISTON[2][6][2], HEAD[6][2];
static int     ready;

/* 0.7.3: birch and spruce buttons, plates and doors work as the oak (stone, for the button) ones do.
 * kind() is what a block works as; the index says which of a kind it is */
static int kind(int b)
{
    if (IS_BUTTON(b)) return B_BUTTON;
    if (IS_WOOD_PLATE(b)) return B_WOOD_PLATE;
    if (IS_WOOD_DOOR(b)) return B_DOOR;
    if (IS_GATE(b)) return B_OAK_GATE;                  /* 1.4.1: every gate */
    if (IS_TRAPDOOR(b)) return B_TRAPDOOR;              /* 1.5: every trapdoor */
    return b;
}
static int button_i(int b) { int w = WOOD_PART(b) == WP_BUTTON ? WOOD_OF(b) : -1; return w < 0 ? 0 : w == WOOD_OAK ? WOOD_N : w; }   /* 0 stone, as before 1.5 */
static int kind_of(bid_t id) { return kind(state_base(id)); }
static int plate_i(int b)  { return WOOD_PART(b) == WP_PLATE ? WOOD_OF(b) + 1 : 0; }   /* 0 stone */

static int prop_dir(const char *p)
{
    const char *f = p ? strstr(p, "facing=") : NULL;
    int d;
    if (!f) return -1;
    for (d = 0; d < 6; d++) {
        size_t n = strlen(DIRN[d]);
        if (!strncmp(f + 7, DIRN[d], n) && (f[7 + n] == ',' || !f[7 + n])) return d;
    }
    return -1;
}

static void rs_init(void)
{
    int i;
    if (ready) return;
    registry_init();
    for (i = 0; i < STATE_COUNT; i++) {
        const char *p = BLOCKS[i].props;
        int b = state_base((bid_t)i), d = prop_dir(p), on;
        DIR[i] = (int8_t)d;
        on = p && (strstr(p, "lit=true") || strstr(p, "powered=true") || strstr(p, "extended=true") || strstr(p, "type=sticky"));
        ON[i] = (uint8_t)(on != 0);
        if (b == B_WIRE) WIRE[BLOCKS[i].level] = (bid_t)i;
        else if (b == B_REDSTONE_TORCH && d >= 0) RTORCH[d][on] = (bid_t)i;
        else if (b == B_LEVER && d >= 0) LEVER[d][on] = (bid_t)i;
        else if (IS_BUTTON(b) && d >= 0) BUTTON[button_i(b)][d][on] = (bid_t)i;
        else if (IS_PLATE(b)) PLATE[plate_i(b)][on] = (bid_t)i;
        else if (b == B_REPEATER && d >= 0 && d < 4) REP[d][BLOCKS[i].level][on] = (bid_t)i;
        else if ((b == B_PISTON || b == B_STICKY_PISTON) && d >= 0) PISTON[b == B_STICKY_PISTON][d][on] = (bid_t)i;
        else if (b == B_PISTON_HEAD && d >= 0) HEAD[d][on] = (bid_t)i;
    }
    ready = 1;
}

int rs_dir(bid_t id) { rs_init(); return DIR[id]; }
int rs_on(bid_t id)  { rs_init(); return ON[id]; }

static int solid_cube(bid_t id) { return BLOCKS[id].solid && BLOCKS[id].opaque; }

/* where a part hangs on: the block it faces away from */
static void held_by(bid_t id, int32_t x, int32_t y, int32_t z, int32_t *ax, int32_t *ay, int32_t *az)
{
    int d = DIR[id], b = kind_of(id);
    if (b == B_WIRE || b == B_STONE_PLATE || b == B_WOOD_PLATE || b == B_REPEATER || d < 0) d = 4;
    *ax = x - DX[d]; *ay = y - DY[d]; *az = z - DZ[d];
}

/* can this part stay here? */
int rs_supported(const World *w, bid_t id, int32_t x, int32_t y, int32_t z)
{
    int32_t ax, ay, az;
    rs_init();
    held_by(id, x, y, z, &ax, &ay, &az);
    if (ay == y - 1 && (kind_of(id) == B_TORCH || kind_of(id) == B_REDSTONE_TORCH)
        && (BLOCKS[world_get(w, ax, ay, az)].shape == SHAPE_FENCE || BLOCKS[world_get(w, ax, ay, az)].shape == SHAPE_WALL)) return 1;   /* 0.8.2: a torch stands on a fence post, as in Beta (1.4: or a wall) */
    return ay >= W_Y0(w) && solid_cube(world_get(w, ax, ay, az));
}

/* ---- who powers whom ---- */
static int is_wire(const World *w, int32_t x, int32_t y, int32_t z) { return kind_of(world_get(w, x, y, z)) == B_WIRE; }

/* the directions (bit per horizontal direction) a wire joins something in */
static int wire_links(const World *w, int32_t x, int32_t y, int32_t z)
{
    int k, m = 0, open_up = !BLOCKS[world_get(w, x, y + 1, z)].opaque;
    for (k = 0; k < 4; k++) {
        int32_t cx = x + DX[k], cz = z + DZ[k];
        bid_t c = world_get(w, cx, y, cz);
        int b = kind_of(c);
        if (b == B_WIRE || b == B_REDSTONE_TORCH || b == B_LEVER || b == B_BUTTON || b == B_STONE_PLATE || b == B_WOOD_PLATE
            || b == B_DETECTOR_RAIL                                       /* 0.9 */
            || (b == B_REPEATER && (DIR[c] >> 1) == (k >> 1))
            || (!BLOCKS[c].opaque && is_wire(w, cx, y - 1, cz))
            || (open_up && is_wire(w, cx, y + 1, cz))) m |= 1 << k;
    }
    return m;
}

/* does the wire at x,y,z push power out sideways in direction k? */
static int wire_points(const World *w, int32_t x, int32_t y, int32_t z, int k)
{
    int m = wire_links(w, x, y, z);
    if (!m) return 1;                                    /* a dot powers every side */
    if (!(m & (m - 1))) return (m >> k & 1) || (m >> (k ^ 1) & 1);   /* one link: a straight line through */
    return m >> k & 1;
}

/* how a solid block is powered: 2 strongly (it feeds wire), 1 weakly (only parts beside it), 0 not */
static int block_power(const World *w, int32_t x, int32_t y, int32_t z)
{
    int k, weak = 0;
    for (k = 0; k < 6; k++) {
        int32_t nx = x + DX[k], ny = y + DY[k], nz = z + DZ[k];
        bid_t n = world_get(w, nx, ny, nz);
        int b = kind_of(n);
        if (!ON[n] && b != B_WIRE) continue;
        switch (b) {
        case B_REDSTONE_TORCH: if (k == 5) return 2; break;              /* a lit torch under it */
        case B_LEVER: case B_BUTTON: {
            int32_t ax, ay, az;
            held_by(n, nx, ny, nz, &ax, &ay, &az);
            if (ax == x && ay == y && az == z) return 2;
        } break;
        case B_STONE_PLATE: case B_WOOD_PLATE: case B_DETECTOR_RAIL: if (k == 4) return 2; break;   /* 0.9: a detector rail as a plate */
        case B_REPEATER: if (DIR[n] == (k ^ 1)) return 2; break;           /* it points in here */
        case B_WIRE:
            if (BLOCKS[n].level && (k == 4 || (k < 4 && wire_points(w, nx, ny, nz, k ^ 1)))) weak = 1;
            break;
        }
    }
    return weak;
}

/* does the block at n give power to the cell p beside it? */
static int gives(const World *w, int32_t nx, int32_t ny, int32_t nz, int32_t px, int32_t py, int32_t pz)
{
    bid_t n = world_get(w, nx, ny, nz);
    int b = kind_of(n);
    if (b == B_WIRE) {
        if (!BLOCKS[n].level || py > ny) return 0;
        if (py < ny) return 1;
        return wire_points(w, nx, ny, nz, px > nx ? 2 : px < nx ? 3 : pz > nz ? 0 : 1);
    }
    if (b == B_REDSTONE_TORCH) {
        int32_t ax, ay, az;
        if (!ON[n]) return 0;
        held_by(n, nx, ny, nz, &ax, &ay, &az);
        return !(ax == px && ay == py && az == pz);
    }
    if (b == B_LEVER || b == B_BUTTON || b == B_STONE_PLATE || b == B_WOOD_PLATE || b == B_DETECTOR_RAIL) return ON[n];
    if (b == B_REPEATER) return ON[n] && nx + DX[DIR[n]] == px && ny == py && nz + DZ[DIR[n]] == pz;
    if (solid_cube(n) && b != B_PISTON && b != B_STICKY_PISTON) return block_power(w, nx, ny, nz) != 0;
    return 0;
}

/* is a part at x,y,z powered from any side but skip (-1: every side)? */
static int powered(const World *w, int32_t x, int32_t y, int32_t z, int skip)
{
    int k;
    for (k = 0; k < 6; k++)
        if (k != skip && gives(w, x + DX[k], y + DY[k], z + DZ[k], x, y, z)) return 1;
    return 0;
}

/* a part changed: its neighbours update, and so do the parts on the far sides of solid blocks it touches */
static void changed(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int k;
    sim_set_block(w, s, x, y, z, id);
    for (k = 0; k < 6; k++)
        if (solid_cube(world_get(w, x + DX[k], y + DY[k], z + DZ[k]))) sim_schedule_around(w, s, x + DX[k], y + DY[k], z + DZ[k]);
}

/* 0.9: for the rails in ride.c */
int  rs_powered(const World *w, int32_t x, int32_t y, int32_t z) { rs_init(); return y >= W_Y0(w) && y < W_Y1(w) && powered(w, x, y, z, -1); }
void rs_changed(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id) { rs_init(); changed(w, s, x, y, z, id); }

/* ---- wire: a whole connected run is worked out at once ---- */
#define NET_MAX OW_MOST(wires)
static void wire_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    static int32_t nx[NET_MAX], nz[NET_MAX];
    static int16_t ny[NET_MAX];
    static uint8_t pw[NET_MAX];
    int n = 1, i, j, k, lvl;
    nx[0] = x; ny[0] = (int16_t)y; nz[0] = z;
    for (i = 0; i < n; i++) {                            /* gather the run */
        int open_up = !BLOCKS[world_get(w, nx[i], ny[i] + 1, nz[i])].opaque;
        for (k = 0; k < 4; k++) {
            int dy;
            for (dy = -1; dy <= 1; dy++) {
                int32_t cx = nx[i] + DX[k], cz = nz[i] + DZ[k], cy = ny[i] + dy;
                if (cy < W_Y0(w) || cy >= W_Y1(w) || !is_wire(w, cx, cy, cz)) continue;
                if (dy < 0 && BLOCKS[world_get(w, cx, ny[i], cz)].opaque) continue;   /* down a step: nothing in the way */
                if (dy > 0 && !open_up) continue;                                       /* up a step: room above this one */
                if (!sim_in_area(s, cx, cz, 1)) continue;
                for (j = 0; j < n; j++) if (nx[j] == cx && ny[j] == cy && nz[j] == cz) break;
                if (j == n && n < LIM(s, wires)) { nx[n] = cx; ny[n] = (int16_t)cy; nz[n] = cz; n++; }
            }
        }
    }
    for (i = 0; i < n; i++) {                            /* what feeds each piece from outside the run */
        pw[i] = 0;
        for (k = 0; k < 6 && !pw[i]; k++) {
            int32_t cx = nx[i] + DX[k], cy = ny[i] + DY[k], cz = nz[i] + DZ[k];
            bid_t c = world_get(w, cx, cy, cz);
            int b = kind_of(c);
            if (b == B_WIRE || k == 4) continue;
            if (solid_cube(c) ? block_power(w, cx, cy, cz) == 2 : gives(w, cx, cy, cz, nx[i], ny[i], nz[i])) pw[i] = 15;
        }
    }
    for (lvl = 15; lvl > 1; lvl--)                       /* then it fades by one a block along the run */
        for (i = 0; i < n; i++) {
            if (pw[i] != lvl) continue;
            for (j = 0; j < n; j++) {
                int32_t ax = nx[i] - nx[j], az = nz[i] - nz[j];
                if (pw[j] >= lvl - 1 || (ax < 0 ? -ax : ax) + (az < 0 ? -az : az) != 1) continue;
                if (ny[i] != ny[j]) {                    /* a step: the same tests as when it was gathered */
                    int lo = ny[i] < ny[j] ? i : j, hi = lo == i ? j : i;
                    if (BLOCKS[world_get(w, nx[hi], ny[lo], nz[hi])].opaque || BLOCKS[world_get(w, nx[lo], ny[lo] + 1, nz[lo])].opaque) continue;
                    if (ny[hi] - ny[lo] != 1) continue;
                }
                pw[j] = (uint8_t)(lvl - 1);
            }
        }
    for (i = 0; i < n; i++)
        if (BLOCKS[world_get(w, nx[i], ny[i], nz[i])].level != pw[i]) changed(w, s, nx[i], ny[i], nz[i], WIRE[pw[i]]);
}

/* ---- pistons ---- */
static int unmovable(bid_t id)
{
    int b = kind_of(id);
    return BLOCKS[id].hard == 255 || b == B_OBSIDIAN || b == B_CHEST || b == B_FURNACE || b == B_SPAWNER || IS_DOOR(b) || b == B_BED
        || b == B_PISTON_HEAD || b == B_PORTAL || ((b == B_PISTON || b == B_STICKY_PISTON) && ON[id])
        || b == B_NOTE_BLOCK || b == B_JUKEBOX || b == B_DISPENSER;   /* 0.9: as in Beta, blocks with a block entity stay put */
}
static int breaks_when_pushed(bid_t id)               /* air, liquids, plants and redstone parts: the line ends there */
{
    return id == B_AIR || BLOCKS[id].liquid || (BLOCKS[id].flags & (BF_PLANT | BF_ATTACH | BF_REPLACE));
}

/* a block moved into a cell where the player or a creature stands: they go along */
static void shove(const World *w, Sim *s, int32_t x, int32_t y, int32_t z, int d)
{
    int i;
    for (i = 0; i < s->people; i++)
        if (player_overlaps_block(&s->who[i].pl, x, y, z)) body_shove(w, &s->who[i].pl, 1229, 7373, x, y, z, DX[d], DY[d], DZ[d]);
    for (i = 0; i < MOB_MAX; i++) {
        Mob *m = &s->mob[i];
        if (m->health && fx_floor(m->b.x) == x && fx_floor(m->b.z) == z && fx_floor(m->b.y) <= y && fx_floor(m->b.y + mob_height(m)) >= y) {
            body_shove(w, &m->b, mob_width(m), mob_height(m), x, y, z, DX[d], DY[d], DZ[d]);
        }
    }
}

static void drop_block(Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    if (BLOCKS[id].drop && !s->creative && !BLOCKS[id].liquid) sim_drop_item(s, FXI(x) + 2048, FXI(y) + 1024, FXI(z) + 2048, BLOCKS[id].drop, 1);
}

static void piston_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int d = DIR[id], sticky = kind_of(id) == B_STICKY_PISTON, on = ON[id], want = powered(w, x, y, z, d), i, n;
    int32_t hx = x + DX[d], hy = y + DY[d], hz = z + DZ[d];
    bid_t head = world_get(w, hx, hy, hz);
    if (on && !(kind_of(head) == B_PISTON_HEAD && DIR[head] == d)) {   /* its head is gone */
        changed(w, s, x, y, z, PISTON[sticky][d][0]);
        return;
    }
    if (want == on) return;
    if (want) {                                         /* push: count the line in front, up to 12 blocks */
        for (n = 0; n <= PUSH_MAX; n++) {
            int32_t cy = y + DY[d] * (n + 1);
            bid_t c;
            if (cy < W_Y0(w) || cy >= W_Y1(w) || !sim_in_area(s, x + DX[d] * (n + 1), z + DZ[d] * (n + 1), 1)) return;
            c = world_get(w, x + DX[d] * (n + 1), cy, z + DZ[d] * (n + 1));
            if (breaks_when_pushed(c)) break;
            if (unmovable(c)) return;
        }
        if (n > PUSH_MAX) return;
        {
            int32_t ex = x + DX[d] * (n + 1), ey = y + DY[d] * (n + 1), ez = z + DZ[d] * (n + 1);
            bid_t end = world_get(w, ex, ey, ez);
            if (end != B_AIR && !BLOCKS[end].liquid) drop_block(s, ex, ey, ez, end);
        }
        for (i = n; i >= 1; i--) {                      /* the far end first */
            int32_t cx = x + DX[d] * i, cy = y + DY[d] * i, cz = z + DZ[d] * i;
            sim_set_block(w, s, cx + DX[d], cy + DY[d], cz + DZ[d], world_get(w, cx, cy, cz));
            shove(w, s, cx + DX[d], cy + DY[d], cz + DZ[d], d);
        }
        changed(w, s, hx, hy, hz, HEAD[d][sticky]);
        shove(w, s, hx, hy, hz, d);
        sim_sound(s, SND_PISTON, x, y, z, 0);           /* 0.9.1 */
        changed(w, s, x, y, z, PISTON[sticky][d][1]);
    } else {                                            /* pull back; a sticky one brings the block in front with it */
        int32_t fx = hx + DX[d], fy = hy + DY[d], fz = hz + DZ[d];
        bid_t f = fy >= W_Y0(w) && fy < W_Y1(w) ? world_get(w, fx, fy, fz) : B_AIR;
        changed(w, s, x, y, z, PISTON[sticky][d][0]);
        sim_sound(s, SND_PISTON, x, y, z, 1);           /* 0.9.1 */
        if (sticky && !breaks_when_pushed(f) && !unmovable(f) && !BLOCKS[f].shape && sim_in_area(s, fx, fz, 1)) {
            sim_set_block(w, s, hx, hy, hz, f);
            sim_set_block(w, s, fx, fy, fz, B_AIR);
        } else sim_set_block(w, s, hx, hy, hz, B_AIR);
    }
}

/* ---- doors open while powered ---- */
static int door_powered(const World *w, int32_t x, int32_t y, int32_t z, int upper)
{
    int32_t ly = upper ? y - 1 : y;
    return powered(w, x, ly, z, -1) || powered(w, x, ly + 1, z, -1);
}

/* ---- 0.8: trapdoors ---- */
static bid_t trap_state(bid_t id, int open, int pow)
{
    char want[48];
    snprintf(want, sizeof(want), "facing=%s,open=%s%s", DIRN[DIR[id] & 3], open ? "true" : "false", pow ? ",powered=true" : "");
    return (bid_t)state_with((bid_t)state_base(id), want);   /* 1.5: of its own wood */
}

/* the player's hand opens or shuts it; it keeps its powered mark, as a door does */
uint32_t rs_trapdoor_use(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    rs_init();
    if (!IS_TRAPDOOR(state_base(id))) return 0;
    sim_set_block(w, s, x, y, z, trap_state(id, !strstr(BLOCKS[id].props, "open=true"), rs_door_powered(id)));
    return SIM_EV_DOOR;
}

/* ---- the update for one redstone block; 0 if the block is not one of them ---- */
/* 0.9.3: Beta's torch burnout. Forget turn-offs older than 100 ticks, then count this torch's (writing this one down) */
static int burn_count(Sim *s, int32_t x, int32_t y, int32_t z, int add)
{
    int i, k = 0, n = 0;
    for (i = 0; i < s->rs_burn_n; i++) if (s->ticks - s->rs_burn[i].t <= RS_BURN_TICKS) s->rs_burn[k++] = s->rs_burn[i];
    s->rs_burn_n = (uint8_t)k;
    if (add) {
        if (s->rs_burn_n >= LIM(s, burnouts)) { memmove(s->rs_burn, s->rs_burn + 1, sizeof(s->rs_burn) - sizeof(s->rs_burn[0])); s->rs_burn_n--; }
        s->rs_burn[s->rs_burn_n].x = x; s->rs_burn[s->rs_burn_n].y = (int16_t)y; s->rs_burn[s->rs_burn_n].z = z;
        s->rs_burn[s->rs_burn_n++].t = s->ticks;
    }
    for (i = 0; i < s->rs_burn_n; i++) n += s->rs_burn[i].x == x && s->rs_burn[i].y == y && s->rs_burn[i].z == z;
    return n;
}

int rs_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int b = kind_of(id);
    rs_init();
    if ((BLOCKS[id].flags & BF_ATTACH) && !rs_supported(w, id, x, y, z)) {   /* what held it is gone */
        drop_block(s, x, y, z, id);
        changed(w, s, x, y, z, B_AIR);
        return 1;
    }
    switch (b) {
    case B_WIRE: wire_update(w, s, x, y, z); return 1;
    case B_REDSTONE_TORCH: {
        int32_t ax, ay, az;
        int lit;
        held_by(id, x, y, z, &ax, &ay, &az);
        lit = !block_power(w, ax, ay, az);
        if (!lit && ON[id]) {                           /* 0.9.3: 8 turn-offs in 100 ticks burn it out (Beta) */
            changed(w, s, x, y, z, RTORCH[DIR[id]][0]);
            if (burn_count(s, x, y, z, 1) >= RS_BURN_N) sim_sound(s, SND_FIZZ, x, y, z, 0);
        } else if (lit && !ON[id] && burn_count(s, x, y, z, 0) < RS_BURN_N) changed(w, s, x, y, z, RTORCH[DIR[id]][1]);
        return 1;
    }
    case B_BUTTON:
        if (ON[id]) {                                   /* a pressed button springs back */
            changed(w, s, x, y, z, BUTTON[button_i(state_base(id))][DIR[id]][0]);
            sim_sound(s, SND_CLICK, x, y, z, 1);        /* 0.9.1 */
        }
        return 1;
    case B_STONE_PLATE: case B_WOOD_PLATE:
        if (ON[id] && !rs_plate_pressed(s, x, y, z, b == B_WOOD_PLATE)) {
            changed(w, s, x, y, z, PLATE[plate_i(state_base(id))][0]);
            sim_sound(s, SND_PLATE, x, y, z, 1);        /* 0.9.1 */
        }
        else if (ON[id]) sim_schedule(w, s, x, y, z);  /* still stood on: look again later */
        return 1;
    case B_REPEATER: {
        int d = DIR[id], in = gives(w, x - DX[d], y, z - DZ[d], x, y, z);
        if (in != ON[id]) changed(w, s, x, y, z, REP[d][BLOCKS[id].level][in]);
        return 1;
    }
    case B_PISTON: case B_STICKY_PISTON: piston_update(w, s, x, y, z, id); return 1;
    case B_RAIL: case B_POWERED_RAIL: case B_DETECTOR_RAIL: rail_update(w, s, x, y, z, id); return 1;   /* 0.9 */
    case B_PORTAL: portal_update(w, s, x, y, z, id); return 1;
    case B_NOTE_BLOCK: case B_DISPENSER: music_power(w, s, x, y, z, id, powered(w, x, y, z, -1)); return 1;   /* 0.9: core/music.c */
    case B_PISTON_HEAD: {
        int d = DIR[id];
        bid_t base = world_get(w, x - DX[d], y - DY[d], z - DZ[d]);
        int bb = kind_of(base);
        if (!((bb == B_PISTON || bb == B_STICKY_PISTON) && ON[base] && DIR[base] == d)) sim_set_block(w, s, x, y, z, B_AIR);
        return 1;
    }
    case B_TRAPDOOR: {                                  /* 0.8: it hangs on its wall, and opens while powered, as a door does */
        int was = rs_door_powered(id), now;
        if (!rs_supported(w, id, x, y, z)) { drop_block(s, x, y, z, id); changed(w, s, x, y, z, B_AIR); return 1; }
        now = powered(w, x, y, z, -1);
        if (now != was) {
            changed(w, s, x, y, z, trap_state(id, now, now));
            sim_sound(s, SND_DOOR, x, y, z, !now);      /* 0.9.1 */
        }
        return 1;
    }
    case B_OAK_GATE: {                                  /* 1.4.1: a gate opens while powered, as a door does */
        const char *p = BLOCKS[id].props, *f = p ? strstr(p, "facing=") : NULL;
        int was = p && strstr(p, "powered=true") != NULL, now = powered(w, x, y, z, -1), n = 0;
        char facing[8], want[48];
        if (!f || now == was) return 1;
        for (f += 7; f[n] && f[n] != ',' && n < 7; n++) facing[n] = f[n];
        facing[n] = 0;
        snprintf(want, sizeof(want), "facing=%s,open=%s%s", facing, now ? "true" : "false", now ? ",powered=true" : "");
        changed(w, s, x, y, z, (bid_t)state_with((bid_t)state_base(id), want));
        sim_sound(s, SND_DOOR, x, y, z, !now);
        return 1;
    }
    case B_DOOR: case B_IRON_DOOR: {
        const char *p = BLOCKS[id].props;
        int upper = strstr(p, "half=upper") != NULL, was = strstr(p, "powered=true") != NULL, now;
        /* 0.8.1: as in Beta, a door whose other half is gone, or with nothing solid under it, breaks (one door
         * comes back, from the lower half) */
        if (state_base(world_get(w, x, upper ? y - 1 : y + 1, z)) != state_base(id)
            || (!upper && !BLOCKS[world_get(w, x, y - 1, z)].solid)) {
            if (!upper) drop_block(s, x, y, z, id);
            changed(w, s, x, y, z, B_AIR);
            return 1;
        }
        now = door_powered(w, x, y, z, upper);
        if (now != was) {
            rs_door_set(w, s, x, y, z, now, now);
            if (!upper) sim_sound(s, SND_DOOR, x, y, z, !now);   /* 0.9.1: once a door */
        }
        return 1;
    }
    }
    return BLOCKS[id].flags & BF_ATTACH ? 1 : 0;
}

/* how long a block waits before its update; 0 = it has none here */
int rs_delay(bid_t id)
{
    int b = kind_of(id);
    rs_init();
    switch (b) {
    case B_REDSTONE_TORCH: return 2;
    case B_REPEATER: return 2 * BLOCKS[id].level;
    case B_BUTTON: case B_STONE_PLATE: case B_WOOD_PLATE: case B_DETECTOR_RAIL: return ON[id] ? 20 : 1;
    case B_DOOR: case B_IRON_DOOR: case B_PISTON: case B_STICKY_PISTON: case B_PISTON_HEAD: case B_PORTAL: case B_TRAPDOOR: return 1;
    case B_OAK_GATE: return 1;                          /* 1.4.1 */
    case B_NOTE_BLOCK: return 1;                        /* 0.9 */
    case B_DISPENSER: return 4;                         /* 0.9: Beta's dispenser waits 4 ticks */
    }
    return BLOCKS[id].flags & BF_ATTACH ? 1 : 0;
}

/* ---- the player's hand ---- */
uint32_t rs_use(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    int b = kind_of(id);
    rs_init();
    if (b == B_LEVER) changed(w, s, x, y, z, LEVER[DIR[id]][!ON[id]]);
    else if (b == B_BUTTON) { if (!ON[id]) sim_unschedule(s, x, y, z);   /* 1.9.8: an older look at it would spring it back at once */
                              if (!ON[id]) changed(w, s, x, y, z, BUTTON[button_i(state_base(id))][DIR[id]][1]); }
    else if (b == B_REPEATER) sim_set_block(w, s, x, y, z, REP[DIR[id]][BLOCKS[id].level % 4 + 1][ON[id]]);
    else return 0;
    sim_sound(s, SND_CLICK, x, y, z, b == B_LEVER && ON[id]);   /* 0.9.1: 1 a lever pulled off */
    return SIM_EV_CLICK;
}

/* the state an item becomes when placed at p, having been aimed at the face of h; 0 = it cannot go there */
bid_t rs_place_state(const World *w, const Person *me, item_t it, const RayHit *r)
{
    int face = -1, k, look;
    rs_init();
    for (k = 0; k < 6; k++)
        if (r->px == r->x + DX[k] && r->py == r->y + DY[k] && r->pz == r->z + DZ[k]) face = k;
    if (face < 0 && r->px == r->x && r->py == r->y && r->pz == r->z) face = 4;   /* 0.8.1: in place of tall grass or snow: on its floor */
    {
        fx32 sn = fx_sin(me->pl.yaw), cs = fx_cos(me->pl.yaw);
        fx32 as = sn < 0 ? -sn : sn, ac = cs < 0 ? -cs : cs;
        look = ac >= as ? (cs > 0 ? 0 : 1) : (sn > 0 ? 2 : 3);
    }
    if (IS_BUTTON(it)) {                                /* 0.7.3: stone, birch or spruce */
        bid_t st;
        if (face < 0 || face > 3) return 0;
        st = BUTTON[button_i(it)][face][0];
        return rs_supported(w, st, r->px, r->py, r->pz) ? st : 0;
    }
    if (IS_PLATE(it) || it == I_REDSTONE) {
        bid_t st = it == I_REDSTONE ? B_WIRE : (bid_t)it;
        return rs_supported(w, st, r->px, r->py, r->pz) ? st : 0;
    }
    switch (it) {
    case B_TORCH: case B_REDSTONE_TORCH: case B_LEVER: {
        bid_t st;
        if (face < 0 || face == 5) return 0;            /* nothing hangs under a ceiling */
        st = it == B_TORCH ? (bid_t)(face == 4 ? B_TORCH : state_with(B_TORCH, face == 0 ? "facing=south" : face == 1 ? "facing=north" : face == 2 ? "facing=east" : "facing=west"))
           : it == B_LEVER ? LEVER[face][0] : RTORCH[face][1];
        return rs_supported(w, st, r->px, r->py, r->pz) ? st : 0;
    }
    case B_REPEATER:
        return rs_supported(w, REP[look][1][0], r->px, r->py, r->pz) ? REP[look][1][0] : 0;
    case B_PISTON: case B_STICKY_PISTON: {            /* its face looks back at the player */
        int d = me->pl.pitch < -8000 ? 4 : me->pl.pitch > 8000 ? 5 : look ^ 1;
        return PISTON[it == B_STICKY_PISTON][d][0];
    }
    }
    return 0;
}

/* opens or shuts both halves of a door, and marks whether power holds it so */
void rs_door_set(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int open, int pow)
{
    const char *p = BLOCKS[world_get(w, x, y, z)].props, *f = strstr(p, "facing=");
    char want[64];
    int upper = strstr(p, "half=upper") != NULL, h, door = state_base(world_get(w, x, y, z));   /* 0.7.1: wooden or iron */
    int32_t ly = upper ? y - 1 : y;
    if (!f) return;
    for (h = 0; h < 2; h++) {
        int n = 0;
        bid_t st;
        if (state_base(world_get(w, x, ly + h, z)) != door) continue;
        n = snprintf(want, sizeof(want), "facing=%.5s", f + 7);
        if (n > 0 && want[n - 1] == ',') want[--n] = 0;
        snprintf(want + n, sizeof(want) - (size_t)n, ",half=%s,open=%s%s", h ? "upper" : "lower", open ? "true" : "false", pow ? ",powered=true" : "");
        st = (bid_t)state_with(door, want);
        sim_set_block(w, s, x, ly + h, z, st);
    }
}

/* is someone (or, for a wooden plate, something) standing on the plate at x,y,z? */
int rs_plate_pressed(const Sim *s, int32_t x, int32_t y, int32_t z, int wooden)
{
    int i;
    for (i = 0; i < s->people; i++) {
        const Player *p = &s->who[i].pl;
        if (fx_floor(p->x) == x && fx_floor(p->y + 256) == y && fx_floor(p->z) == z) return 1;
    }
    for (i = 0; i < MOB_MAX; i++) {
        const Mob *m = &s->mob[i];
        if (m->health && fx_floor(m->b.x) == x && fx_floor(m->b.y + 256) == y && fx_floor(m->b.z) == z
            && (wooden || !IS_VEHICLE(m->kind))) return 1;   /* 0.9: as in Beta, a boat or cart presses only a wooden plate */
    }
    if (wooden)
        for (i = 0; i < DROP_MAX; i++) {
            const Drop *d = &s->drop[i];
            if (d->k.count && fx_floor(d->x) == x && fx_floor(d->y + 256) == y && fx_floor(d->z) == z) return 1;
        }
    return 0;
}

/* once a tick: plates under the player, creatures and (wooden ones) items go down */
void rs_plates_tick(World *w, Sim *s)
{
    int i;
    rs_init();
    for (i = -s->people; i < MOB_MAX + DROP_MAX; i++) {   /* the players first: -people to -1 */
        fx32 px, py, pz;
        bid_t id;
        int b;
        if (i < 0) { const Player *p = &s->who[i + s->people].pl; px = p->x; py = p->y; pz = p->z; }
        else if (i < MOB_MAX) { if (!s->mob[i].health) continue; px = s->mob[i].b.x; py = s->mob[i].b.y; pz = s->mob[i].b.z; }
        else { const Drop *d = &s->drop[i - MOB_MAX]; if (!d->k.count) continue; px = d->x; py = d->y; pz = d->z; }
        if (!sim_in_area(s, fx_floor(px), fx_floor(pz), 1)) continue;
        id = world_get(w, fx_floor(px), fx_floor(py + 256), fx_floor(pz));
        b = kind_of(id);
        if ((b == B_STONE_PLATE && i < MOB_MAX && (i < 0 || !IS_VEHICLE(s->mob[i].kind))) || b == B_WOOD_PLATE)
            if (!ON[id]) {
                changed(w, s, fx_floor(px), fx_floor(py + 256), fx_floor(pz), PLATE[plate_i(state_base(id))][1]);
                sim_sound_at(s, SND_PLATE, px, py, pz, 0);   /* 0.9.1 */
            }
    }
}

/* when a door is used by hand, it keeps its powered mark */
int rs_door_powered(bid_t id) { const char *p = BLOCKS[id].props; return p && strstr(p, "powered=true") != NULL; }

/* 0.9: is power reaching a block at x,y,z from any side (TNT, and later the other 0.9 blocks) */
int rs_block_powered(const World *w, int32_t x, int32_t y, int32_t z) { rs_init(); return powered(w, x, y, z, -1); }
