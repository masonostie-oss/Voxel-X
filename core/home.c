/* 0.8: home blocks. Beds (sleeping through the night, coming back to life there), ladders, paintings and
 * trapdoors, placed as in Beta 1.7.3. Ladders and paintings hang on their wall like redstone parts and pop off
 * through the same rule (core/redstone.c); trapdoors open with power there too. SPDX-License-Identifier: MIT */
#include "sim_int.h"
#include <stdio.h>
#include <string.h>

/* directions as everywhere: 0 south (+z), 1 north (-z), 2 east (+x), 3 west (-x) */
static const int8_t DX[4] = { 0, 0, 1, -1 }, DZ[4] = { 1, -1, 0, 0 };
static const char *const DIRN[4] = { "south", "north", "east", "west" };

static int look4(const Sim *s)                        /* the way the player looks, flat */
{
    fx32 sn = fx_sin(s->pl.yaw), cs = fx_cos(s->pl.yaw);
    fx32 as = sn < 0 ? -sn : sn, ac = cs < 0 ? -cs : cs;
    return ac >= as ? (cs > 0 ? 0 : 1) : (sn > 0 ? 2 : 3);
}

static int face_of(const RayHit *r)                   /* the side of the aimed-at block the new one goes on: 0..3, 4 top, 5 under */
{
    int k;
    for (k = 0; k < 4; k++) if (r->px == r->x + DX[k] && r->py == r->y && r->pz == r->z + DZ[k]) return k;
    if (r->px == r->x && r->pz == r->z) return r->py > r->y ? 4 : r->py < r->y ? 5 : -1;
    return -1;
}

static int room(const World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t b;
    if (y < W_Y0(w) || y >= W_Y1(w)) return 0;
    b = world_get(w, x, y, z);
    return b == B_AIR || BLOCKS[b].liquid || (BLOCKS[b].flags & BF_REPLACE);
}

static int wall(const World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t b = world_get(w, x, y, z);
    return BLOCKS[b].solid && BLOCKS[b].opaque;
}

/* ---- beds: the foot, and the head one step the way the bed faces ---- */
int home_bed_other(const World *w, bid_t id, int32_t x, int32_t y, int32_t z, int32_t *ox, int32_t *oz)
{
    int d = rs_dir(id), head;
    (void)w; (void)y;
    if (state_base(id) != B_BED || d < 0 || d > 3) return 0;
    head = strstr(BLOCKS[id].props, "part=head") != NULL;
    *ox = x + (head ? -DX[d] : DX[d]);
    *oz = z + (head ? -DZ[d] : DZ[d]);
    return 1;
}

/* half a bed whose other half is gone goes too (breaking either half by hand takes both at once, see sim.c) */
void home_bed_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int32_t ox, oz;
    bid_t o;
    if (!home_bed_other(w, id, x, y, z, &ox, &oz)) return;
    o = world_get(w, ox, y, oz);
    if (state_base(o) == B_BED && rs_dir(o) == rs_dir(id)
        && !strstr(BLOCKS[o].props, "part=head") != !strstr(BLOCKS[id].props, "part=head")) return;
    sim_set_block(w, s, x, y, z, B_AIR);
    if (!strstr(BLOCKS[id].props, "part=head") && !s->creative)   /* 0.8.2: a foot left alone (its head blown up) gives the bed, as in Beta */
        sim_drop_item(s, FXI(x) + 2048, FXI(y) + 1024, FXI(z) + 2048, B_BED, 1);
}

/* 1.8.2: is the air at x, y, z shut in? Fill outward through every cell that isn't solid (doors, trapdoors and gates
 * count as walls, open or shut; glass is a wall); run out within 4,096 cells and it is, reach 4,096 or the open sky
 * and it isn't. Up to two single cells open to the sky are allowed, for a chimney */
#define ROOM_CELLS 4096
static int room_wall(bid_t id)
{
    int b = state_base(id);
    const BlockInfo *k = &BLOCKS[id];
    return (k->solid && k->shape != SHAPE_FENCE && k->shape != SHAPE_BARS) || IS_DOOR(b) || IS_TRAPDOOR(b) || IS_GATE(b);
}
static int room_fill(const World *w, int32_t x0, int32_t y0, int32_t z0, int *owned)
{
    static int32_t q[ROOM_CELLS][3];
    static uint32_t seen[ROOM_CELLS * 2];               /* cells already in, as a small open-addressed set */
    int n = 0, head = 0, sky = 0, i;
    memset(seen, 0, sizeof(seen));
    if (room_wall(world_get(w, x0, y0, z0))) return 0;
    q[n][0] = x0; q[n][1] = y0; q[n][2] = z0; n++;
    while (head < n) {
        int32_t x = q[head][0], y = q[head][1], z = q[head][2];
        head++;
        if (!room_wall(world_get(w, x, y + 1, z))) {    /* open to the sky straight up? */
            int32_t k;
            for (k = y + 1; k < W_Y1(w) && !room_wall(world_get(w, x, k, z)); k++) { }
            if (k >= W_Y1(w)) {
                int walled = room_wall(world_get(w, x + 1, y, z)) && room_wall(world_get(w, x - 1, y, z))
                          && room_wall(world_get(w, x, y, z + 1)) && room_wall(world_get(w, x, y, z - 1));
                if (!walled || ++sky > 2) return 0;     /* out under the sky, or a third chimney */
                continue;                               /* a chimney: not followed up */
            }
        }
        for (i = 0; i < 6; i++) {
            int32_t nx = x + (i == 0) - (i == 1), ny = y + (i == 2) - (i == 3), nz = z + (i == 4) - (i == 5);
            uint32_t key = ((uint32_t)nx * 73856093u) ^ ((uint32_t)ny * 19349663u) ^ ((uint32_t)nz * 83492791u), at;
            bid_t nid;
            if (ny < W_Y0(w) || ny >= W_Y1(w)) continue;
            nid = world_get(w, nx, ny, nz);
            {                                           /* 1.8.3: a door, a bed or a campfire makes the room someone's */
                int nb = state_base(nid);
                if (owned && (IS_DOOR(nb) || IS_TRAPDOOR(nb) || IS_GATE(nb) || nb == B_BED || nb == B_CAMPFIRE || nb == B_CAMPFIRE_OUT)) *owned = 1;
            }
            if (room_wall(nid)) continue;
            for (at = key % (ROOM_CELLS * 2); seen[at]; at = (at + 1) % (ROOM_CELLS * 2)) {
                int k = (int)seen[at] - 1;
                if (q[k][0] == nx && q[k][1] == ny && q[k][2] == nz) break;
            }
            if (seen[at] || (nx == x0 && ny == y0 && nz == z0)) continue;
            if (n == ROOM_CELLS) return 0;              /* too big to be a room */
            q[n][0] = nx; q[n][1] = ny; q[n][2] = nz;
            seen[at] = (uint32_t)++n;
        }
    }
    return 1;
}

int home_room_closed(const World *w, int32_t x, int32_t y, int32_t z) { return room_fill(w, x, y, z, NULL); }
/* 1.9: a room is someone's only with a door, trapdoor, gate, bed or campfire beside it, and a room never reaches past
 * the loaded columns (what isn't loaded is a wall). So when no loaded section lists one of those among its kinds, the
 * answer is no without the walk, which in a cave could look at 4,096 cells (some 150 ms on the DSi) as a monster was
 * about to appear. A section's list can hold a kind it no longer has, which only means walking as before */
static int owner_kind(bid_t id)
{
    static uint8_t t[STATE_MAX];
    static int ready;
    if (!ready) {
        int i;
        for (i = 0; i < STATE_MAX; i++) {
            int nb = state_base((bid_t)i);
            t[i] = (uint8_t)(IS_DOOR(nb) || IS_TRAPDOOR(nb) || IS_GATE(nb) || nb == B_BED || nb == B_CAMPFIRE || nb == B_CAMPFIRE_OUT);
        }
        ready = 1;
    }
    return id < STATE_MAX && t[id];
}
static int owners_loaded(const World *w)
{
    int i, sy, k;
    for (i = 0; i < w->dim * w->dim; i++) {
        const Column *c = &w->cols[i];
        if (!c->loaded) continue;
        for (sy = W_SY0(w); sy < W_SY1(w); sy++) {
            const Section *q = &c->sec[sy]->s;
            if (!q->nonair) continue;
            switch (q->bpb) {
            case 0: if (owner_kind(q->one)) return 1; break;
            case 4: for (k = 0; k < q->pal_n; k++) if (owner_kind(q->pal16[k])) return 1; break;
            case 8: for (k = 0; k < q->pal_n; k++) if (owner_kind(q->pal[k])) return 1; break;
            default: return 1;
            }
        }
    }
    return 0;
}
int home_room_owned(const World *w, int32_t x, int32_t y, int32_t z) { int o = 0; return owners_loaded(w) && room_fill(w, x, y, z, &o) && o; }

/* 1.8.2: the spawn point is set here: a bed or a campfire, the newest one wins */
static void set_spawn(Sim *s, int fire, int32_t x, int32_t y, int32_t z)
{
    s->has_bed = 1; s->spawn_fire = (uint8_t)fire;
    s->bed_x = x; s->bed_y = y; s->bed_z = z;
    s->hash = sim_mix(sim_mix(sim_mix(s->hash, 0xBED30000u | (uint32_t)fire), (uint32_t)x), (uint32_t)z);
}

uint32_t home_campfire(World *w, Sim *s, int32_t x, int32_t y, int32_t z, item_t held)
{
    bid_t id = world_get(w, x, y, z);
    if (id == B_CAMPFIRE_OUT) {
        if (held != I_FLINT_STEEL) { s->say = SAY_FIRE_OUT; return 0; }   /* a cold campfire: light it first */
        sim_set_block(w, s, x, y, z, B_CAMPFIRE);
        return SIM_EV_LIT;
    }
    if (id != B_CAMPFIRE) return 0;
    set_spawn(s, 1, x, y, z);
    s->say = SAY_SPAWN_SET;
    return 0;
}

/* the use button on a bed. The first use makes it the spawn point (with a word of warning outside at night); the next,
 * at night, is sleep: 5 seconds, then morning. Inside a closed room with some light, nothing wakes you; outside, one
 * night in ten something does, and its first hit costs half a heart and can't kill */
uint32_t home_sleep(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    int32_t fx = x, fz = z;
    int inside;
    if (state_base(id) != B_BED) return 0;
    if (strstr(BLOCKS[id].props, "part=head") && !home_bed_other(w, id, x, y, z, &fx, &fz)) return 0;
    if (IN_NETHER(x)) {                                 /* 0.9: as in Beta, a bed used in the Nether is gone in a blast that sets fires */
        int32_t ox, oz;
        if (home_bed_other(w, id, x, y, z, &ox, &oz) && state_base(world_get(w, ox, y, oz)) == B_BED) sim_set_block(w, s, ox, y, oz, B_AIR);
        sim_set_block(w, s, x, y, z, B_AIR);
        return mob_explode(w, s, FXI(x) + 2048, FXI(y) + 2048, FXI(z) + 2048, 5, HURT_BLAST, 1);
    }
    inside = home_room_closed(w, fx, y + 1, fz) && (world_light(w, fx, y + 1, fz) & 15) >= 1;
    if (!s->has_bed || s->spawn_fire || s->bed_x != fx || s->bed_y != y || s->bed_z != fz) {
        set_spawn(s, 0, fx, y, fz);
        s->say = !inside && sim_bed_time(s) ? SAY_SPAWN_RISK : SAY_SPAWN_SET;
        return 0;
    }
    if (!sim_bed_time(s)                               /* 0.9: or a thunderstorm */
        || (!inside && mob_monster_near(s, FXI(fx) + 2048, FXI(y), FXI(fz) + 2048, 8))) return SIM_EV_NO_SLEEP;
    s->sleeping = 1;
    s->ambush = !inside && rules_sleep_ambush(s) && sim_rand(s) % 10 == 0;
    s->say = inside ? SAY_SLEEP_SAFE : SAY_SLEEP_RISK;
    s->pl.x = FXI(fx) + 2048; s->pl.z = FXI(fz) + 2048; s->pl.y = FXI(y) + 2048 + 1024;   /* lying on the bed */
    s->pl.vx = s->pl.vy = s->pl.vz = 0;
    s->hash = sim_mix(sim_mix(sim_mix(s->hash, 0xBED00000u | s->ambush), (uint32_t)fx), (uint32_t)fz);
    return 0;
}

/* 0.8.3: back to life at the bed. respawn() puts the player on the bed itself; once that ground is loaded they
 * step off beside it, as Beta does: a cell next to either half with a floor and two free cells above it.
 * With the bed gone or walled in, it is the world's spawn and the bed is forgotten ("missing or obstructed") */
static int stand_spot(const World *w, int32_t x, int32_t y, int32_t z)
{
    const BlockInfo *f = &BLOCKS[world_get(w, x, y - 1, z)], *a = &BLOCKS[world_get(w, x, y, z)], *b = &BLOCKS[world_get(w, x, y + 1, z)];
    return y >= W_Y0(w) + 1 && y + 1 < W_Y1(w) && f->solid && !f->liquid && !a->solid && !a->liquid && !b->solid && !b->liquid;
}

void home_wake(World *w, Sim *s)
{
    bid_t id = world_get(w, s->bed_x, s->bed_y, s->bed_z);
    int32_t hx = s->bed_x, hz = s->bed_z, x, z;
    int half, i, j;
    if (s->spawn_fire) {                                /* 1.8.2: beside the campfire, lit or out, while it stands */
        if (id == B_CAMPFIRE || id == B_CAMPFIRE_OUT)
            for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) for (half = 0; half < 2; half++) {
                x = s->bed_x + i; z = s->bed_z + j;
                if ((!i && !j) || !stand_spot(w, x, s->bed_y + half, z)) continue;
                s->pl.x = FXI(x) + 2048; s->pl.y = FXI(s->bed_y + half); s->pl.z = FXI(z) + 2048;
                s->fall_top = s->pl.y;
                s->hash = sim_mix(s->hash, 0xBED40000u ^ (uint32_t)(half * 9 + j * 3 + i + 4));
                return;
            }
        id = B_AIR;                                     /* gone or walled in: the world's spawn */
    }
    if (state_base(id) == B_BED && home_bed_other(w, id, s->bed_x, s->bed_y, s->bed_z, &hx, &hz))
        for (half = 0; half < 2; half++) for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) {
            x = (half ? hx : s->bed_x) + i; z = (half ? hz : s->bed_z) + j;
            if (!stand_spot(w, x, s->bed_y, z)) continue;
            s->pl.x = FXI(x) + 2048; s->pl.y = FXI(s->bed_y); s->pl.z = FXI(z) + 2048;
            s->fall_top = s->pl.y;
            s->hash = sim_mix(s->hash, 0xBED10000u ^ (uint32_t)(half * 9 + j * 3 + i + 4));
            return;
        }
    s->has_bed = 0; s->spawn_fire = 0;
    s->pl.x = FXI(s->spawn_x) + 2048; s->pl.y = FXI(s->spawn_y ? s->spawn_y : WORLD_H); s->pl.z = FXI(s->spawn_z) + 2048;
    s->fall_top = s->pl.y;
    s->hash = sim_mix(s->hash, 0xBED20000u);
}

/* ---- 0.9.7: paintings of 1x1 to 4x4 blocks. A picture's cells run to the viewer's right (RX, RZ) and up from its
 * lower left cell, which holds its ENT_PAINTING entry; the 0.8 pictures are single blocks with no entry ---- */
static const int8_t RX[4] = { 1, -1, 0, 0 }, RZ[4] = { 0, 0, -1, 1 };
static int paint_busy;                                  /* a painting being changed for another: its cells going is not it going */

static int ent_free(const Sim *s)
{
    int i;
    for (i = 0; i < ENT_MAX; i++) if (!s->ent[i].kind) return i;
    return -1;
}

/* does picture k fit with its lower left cell at a, facing d: every cell free with a wall behind it? Cells across
 * less than w0 and up less than h0 belong to the picture it replaces, so count as free */
static int paint_fits(const World *w, const Sim *s, int k, int d, int32_t ax, int32_t ay, int32_t az, int w0, int h0)
{
    int u, v;
    for (v = 0; v < PAINT_H[k]; v++) for (u = 0; u < PAINT_W[k]; u++) {
        int32_t x = ax + u * RX[d], y = ay + v, z = az + u * RZ[d];
        if (y < W_Y0(w) || y >= W_Y1(w) || !sim_in_area(s, x, z, 0)) return 0;
        if (!(u < w0 && v < h0) && !room(w, x, y, z)) return 0;
        if (!wall(w, x - DX[d], y, z - DZ[d])) return 0;
    }
    return 1;
}

static int paint_put(World *w, Sim *s, int k, int d, int32_t ax, int32_t ay, int32_t az)
{
    char props[32];
    int u, v, i;
    if (k < PAINT_OLD) {
        snprintf(props, sizeof(props), "facing=%s,art=%d", DIRN[d], k);
        return sim_set_block(w, s, ax, ay, az, (bid_t)state_with(B_PAINTING, props));
    }
    if ((i = ent_free(s)) < 0) return 0;
    memset(&s->ent[i], 0, sizeof(s->ent[i]));
    s->ent[i].kind = ENT_PAINTING;
    s->ent[i].x = ax; s->ent[i].y = (int16_t)ay; s->ent[i].z = az;
    s->ent[i].burn = (uint16_t)k;
    for (v = 0; v < PAINT_H[k]; v++) for (u = 0; u < PAINT_W[k]; u++) {
        snprintf(props, sizeof(props), "facing=%s,art=%d", DIRN[d], 4 + u + 4 * v);
        sim_set_block(w, s, ax + u * RX[d], ay + v, az + u * RZ[d], (bid_t)state_with(B_PAINTING, props));
    }
    return 1;
}

/* as in Beta: a picture is chosen at random among the largest that fit, centred on the cell aimed at (a picture
 * two or four across reaches further right, two or four high further up) */
static uint32_t paint_place(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int d)
{
    int best = 0, n = 0, k, pick[PAINT_KINDS], room_ent = ent_free(s) >= 0;
    for (k = 0; k < PAINT_KINDS; k++) {
        int a = PAINT_W[k] * PAINT_H[k], l = (PAINT_W[k] - 1) / 2;
        if ((k >= PAINT_OLD && !room_ent) || a < best) continue;
        if (!paint_fits(w, s, k, d, x - l * RX[d], y - (PAINT_H[k] - 1) / 2, z - l * RZ[d], 0, 0)) continue;
        if (a > best) { best = a; n = 0; }
        pick[n++] = k;
    }
    if (!n) return 0;
    k = pick[n > 1 ? sim_rand(s) % (uint32_t)n : 0];
    {
        int l = (PAINT_W[k] - 1) / 2;
        return paint_put(w, s, k, d, x - l * RX[d], y - (PAINT_H[k] - 1) / 2, z - l * RZ[d]) ? SIM_EV_PLACED : 0;
    }
}

void home_painting_gone(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t was)
{
    int d = BLOCKS[was].shape - SHAPE_ART_S, piece = BLOCKS[was].level - 4, k, u, v;
    int32_t ax, ay, az;
    BlockEnt *e;
    if (paint_busy || d < 0 || d > 3 || piece < 0 || piece > 15) return;
    ax = x - (piece & 3) * RX[d]; ay = y - (piece >> 2); az = z - (piece & 3) * RZ[d];
    e = sim_ent(s, ax, ay, az);
    if (!e || e->kind != ENT_PAINTING) return;          /* already going (this runs again for each cell taken) */
    k = e->burn;
    memset(e, 0, sizeof(*e));
    if (k >= PAINT_KINDS) return;
    for (v = 0; v < PAINT_H[k]; v++) for (u = 0; u < PAINT_W[k]; u++) {
        int32_t cx = ax + u * RX[d], cy = ay + v, cz = az + u * RZ[d];
        bid_t b = world_get(w, cx, cy, cz);
        if ((cx != x || cy != y || cz != z) && state_base(b) == B_PAINTING && BLOCKS[b].level == 4 + u + 4 * v
            && BLOCKS[b].shape == SHAPE_ART_S + d) sim_set_block(w, s, cx, cy, cz, B_AIR);
    }
}

int painting_kind(const World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    int lv = BLOCKS[id].level, d = rs_dir(id);
    BlockEnt *e;
    if (state_base(id) != B_PAINTING || d < 0 || d > 3) return -1;
    if (lv < PAINT_OLD) return lv;
    e = sim_ent(s, x - ((lv - 4) & 3) * RX[d], y - ((lv - 4) >> 2), z - ((lv - 4) & 3) * RZ[d]);
    return e && e->kind == ENT_PAINTING && e->burn < PAINT_KINDS ? e->burn : -1;
}

/* past Beta: sneak + use on a painting puts up the next picture (in order, round again) that fits with the same
 * lower left cell */
uint32_t home_painting_next(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    int lv = BLOCKS[id].level, d = rs_dir(id), k, j, u, v, w0, h0, ents;
    int32_t ax = x, ay = y, az = z;
    BlockEnt *e = NULL;
    if (state_base(id) != B_PAINTING || d < 0 || d > 3) return 0;
    if (lv >= PAINT_OLD) {
        ax = x - ((lv - 4) & 3) * RX[d]; ay = y - ((lv - 4) >> 2); az = z - ((lv - 4) & 3) * RZ[d];
        e = sim_ent(s, ax, ay, az);
        if (!e || e->kind != ENT_PAINTING || e->burn >= PAINT_KINDS) return 0;
        k = e->burn;
    } else k = lv;
    w0 = PAINT_W[k]; h0 = PAINT_H[k];
    ents = e || ent_free(s) >= 0;
    for (j = 1; j < PAINT_KINDS; j++) {
        int n = (k + j) % PAINT_KINDS;
        if ((n >= PAINT_OLD && !ents) || !paint_fits(w, s, n, d, ax, ay, az, w0, h0)) continue;
        paint_busy = 1;
        if (e) memset(e, 0, sizeof(*e));
        for (v = 0; v < h0; v++) for (u = 0; u < w0; u++)
            if (u >= PAINT_W[n] || v >= PAINT_H[n]) sim_set_block(w, s, ax + u * RX[d], ay + v, az + u * RZ[d], B_AIR);
        paint_put(w, s, n, d, ax, ay, az);
        paint_busy = 0;
        sim_sound_block(s, SND_PLACE, world_get(w, ax, ay, az), ax, ay, az);
        return SIM_EV_CLICK;
    }
    return 0;
}

/* ---- placing a bed, a ladder, a painting or a trapdoor ---- */
int home_place(World *w, Sim *s, item_t it, const RayHit *r, uint32_t *ev)
{
    char props[40];
    int face = face_of(r), d = -1, k;
    int32_t x = r->px, y = r->py, z = r->pz;
    bid_t st;
    *ev = 0;
    switch (it) {
    case B_BED: {
        int32_t hx, hz;
        d = look4(s);
        hx = x + DX[d]; hz = z + DZ[d];
        if (!room(w, x, y, z) || !room(w, hx, y, hz)) return 1;
        if (!BLOCKS[world_get(w, x, y - 1, z)].solid || !BLOCKS[world_get(w, hx, y - 1, hz)].solid) return 1;   /* both on a floor */
        if (player_overlaps_block(&s->pl, x, y, z) || player_overlaps_block(&s->pl, hx, y, hz)) return 1;
        if (!sim_in_area(s, hx, hz, 0)) return 1;
        snprintf(props, sizeof(props), "facing=%s,part=foot", DIRN[d]);
        if (!sim_set_block(w, s, x, y, z, (bid_t)state_with(B_BED, props))) return 1;
        snprintf(props, sizeof(props), "facing=%s,part=head", DIRN[d]);
        sim_set_block(w, s, hx, y, hz, (bid_t)state_with(B_BED, props));
        *ev = SIM_EV_PLACED;
        return 1;
    }
    case B_LADDER: case B_PAINTING: case B_TRAPDOOR: case B_VINE:   /* 1.5: a vine hangs on a wall as a ladder does */
    case B_BIRCH_TRAPDOOR: case B_SPRUCE_TRAPDOOR: case B_JUNGLE_TRAPDOOR: case B_ACACIA_TRAPDOOR: case B_DARK_OAK_TRAPDOOR:   /* 1.5 */
        if (!room(w, x, y, z)) return 1;
        if (face >= 0 && face < 4) d = face;            /* on the side that was aimed at, facing out of it */
        else if (it == B_LADDER || it == B_VINE || face < 0) {          /* aimed at a floor or a ceiling: the wall ahead, else any wall.
                                                         * 0.8.2: in place of tall grass or snow, so do paintings and trapdoors */
            int look = look4(s);
            if (wall(w, x + DX[look], y, z + DZ[look])) d = look ^ 1;
            for (k = 0; k < 4 && d < 0; k++) if (wall(w, x - DX[k], y, z - DZ[k])) d = k;
        }
        if (d < 0 || !wall(w, x - DX[d], y, z - DZ[d])) return 1;
        if (it == B_PAINTING) { *ev = paint_place(w, s, x, y, z, d); return 1; }   /* 0.9.7 */
        if (it == B_LADDER || it == B_VINE) snprintf(props, sizeof(props), "facing=%s", DIRN[d]);
        else snprintf(props, sizeof(props), "facing=%s,open=false", DIRN[d]);
        st = (bid_t)state_with((bid_t)it, props);
        if (BLOCKS[st].solid && player_overlaps_block(&s->pl, x, y, z)) return 1;
        if (sim_set_block(w, s, x, y, z, st)) *ev = SIM_EV_PLACED;
        return 1;
    }
    return 0;
}
