/* 0.9.5: terrain 6 under the ground: worm caves, lakes, springs, ore veins, dungeons, the Nether's fire and mushrooms
 * (see gen6.h). Everything here is a pure function of (seed, position): the caches only save time, and what they hold
 * never depends on what was asked before. No divide by a number that is not a constant in the hot parts (the DSi has
 * no divide instruction): a draw below n is a multiply's high half. SPDX-License-Identifier: MIT */
#include "gen6.h"
#include <string.h>
#include <stddef.h>

#define SALT_CAVE   0x6A11u
#define SALT_LAKE   0x6A23u
#define SALT_ORE    0x6A37u
#define SALT_SPRING 0x6A41u
#define SALT_DUN    0x6A53u
#define SALT_NETHER 0x6A67u

#define SALT_CAVERN 0x6AB1u
#define SALT_FOSSIL 0x6AC3u
#define G9 (g6_gen >= 9)        /* 1.6.3: terrain 9, from -96 to 287 */
#define GKEY (g6_gen >= 12 ? 3 : g6_gen >= 10 ? 2 : G9)   /* 1.7.2: which land a cache entry holds: terrain 10's lands differ from 9's */
#define G12 (g6_gen >= 12)   /* as gen6_int.h */
#define SEA6 SEA_OF(g6_gen)      /* 1.9.8 */
#define BASE(b) (LANDS[b].base)   /* 1.7.2: the Beta land a land follows */
#define CAVE_LO9 (-88)          /* its worm caves reach down to here, */
#define CAVE_HI9 230            /* and up to here */
#define LAVA9 (-80)             /* and hold lava from here down (the older terrains: from 10) */

static uint32_t xs(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static int below(uint32_t r, uint32_t n) { return (int)(((r >> 16) * n) >> 16); }   /* r's share of 0..n-1 (n up to 65536) */
static int rnd(uint32_t *s, uint32_t n) { return below(xs(s), n); }


/* ---- 1.6.3: terrain 9's great caverns ----
 * One draw for each 128 x 128 area, and about 4 areas in 10 hold one: 9 rounded rooms along a wandering line, each
 * with its floor flattened, pillars left standing on a grid of 8, and one water line for the whole cavern, a few
 * blocks over its lowest floor. Every room stays 20 blocks inside its area, so two caverns never join, and its floors
 * stay at -60 or higher, so the bottom 32 blocks stay plain. A worm cave never comes within 2 blocks of a cavern at or
 * under its water line (cavern_wet_near), so the water never meets open air beside or under it. */
#define CAV_ROOMS 9
#define CAV_FLOOR (-60)
typedef struct { int32_t x, z; int y, fy, rx, ry; int32_t ix, iy, jx, jy; } CavRoom;
typedef struct { uint64_t seed; int32_t ax, az; int ok, has, wl; int32_t box[6]; CavRoom r[CAV_ROOMS]; } Cavern;
static Cavern cav_cache[4];

static void cavern_build(uint64_t seed, int32_t ax, int32_t az, Cavern *v)
{
    uint32_t rs = gen_hash(seed, ax, 0x7D, az, SALT_CAVERN) | 1u;
    int32_t X0 = ax * 128, Z0 = az * 128, x, z;
    int y, i, lo = 1000;
    uint16_t yaw;
    v->has = below(gen_hash(seed, ax, 0x7C, az, SALT_CAVERN), 10) < 4;
    if (!v->has) return;
    x = X0 + 48 + rnd(&rs, 32); z = Z0 + 48 + rnd(&rs, 32); y = -44 + rnd(&rs, 44);
    yaw = (uint16_t)(xs(&rs) >> 16);
    v->box[0] = v->box[1] = v->box[2] = 0x7FFFFFFF; v->box[3] = v->box[4] = v->box[5] = -0x7FFFFFFF;
    for (i = 0; i < CAV_ROOMS; i++) {
        CavRoom *r = &v->r[i];
        int step;
        r->rx = 7 + rnd(&rs, 8); r->ry = 5 + rnd(&rs, 5);
        r->x = x; r->z = z; r->y = y;
        r->fy = y - ((r->ry * 5) >> 3);
        if (r->fy < CAV_FLOOR) { r->y += CAV_FLOOR - r->fy; r->fy = CAV_FLOOR; }
        r->ix = 65536 / (r->rx * r->rx); r->iy = 65536 / (r->ry * r->ry);   /* once per room */
        r->jx = 65536 / ((r->rx + 2) * (r->rx + 2)); r->jy = 65536 / ((r->ry + 2) * (r->ry + 2));
        if (r->fy < lo) lo = r->fy;
        if (r->x - r->rx - 2 < v->box[0]) v->box[0] = r->x - r->rx - 2;
        if (r->x + r->rx + 2 > v->box[3]) v->box[3] = r->x + r->rx + 2;
        if (r->z - r->rx - 2 < v->box[2]) v->box[2] = r->z - r->rx - 2;
        if (r->z + r->rx + 2 > v->box[5]) v->box[5] = r->z + r->rx + 2;
        if (r->y - r->ry - 2 < v->box[1]) v->box[1] = r->y - r->ry - 2;
        if (r->y + r->ry + 2 > v->box[4]) v->box[4] = r->y + r->ry + 2;
        yaw = (uint16_t)(yaw + (int)((xs(&rs) >> 16) & 0x3FFF) - 0x2000);   /* turn up to an eighth either way */
        step = 9 + rnd(&rs, 5);
        x += (fx_cos(yaw) * step) >> 12;
        z += (fx_sin(yaw) * step) >> 12;
        x = x < X0 + 36 ? X0 + 36 : x > X0 + 92 ? X0 + 92 : x;    /* rooms of up to 14 (16 with the margin) stay inside */
        z = z < Z0 + 36 ? Z0 + 36 : z > Z0 + 92 ? Z0 + 92 : z;
        y += rnd(&rs, 9) - 4;
        y = y < -50 ? -50 : y > 10 ? 10 : y;
    }
    v->wl = lo + 2 + rnd(&rs, 5);
}

static const Cavern *cavern_get(uint64_t seed, int32_t ax, int32_t az)
{
    Cavern *v = &cav_cache[(ax & 1) | ((az & 1) << 1)];
    if (v->ok && v->seed == seed && v->ax == ax && v->az == az) return v;
    v->ok = 0;
    cavern_build(seed, ax, az, v);
    v->seed = seed; v->ax = ax; v->az = az; v->ok = 1;
    return v;
}

static const Cavern *cavern_at(uint64_t seed, int32_t x, int32_t z)   /* the cavern of the area holding x, z, or NULL */
{
    const Cavern *v = cavern_get(seed, floor_shift(x, 7), floor_shift(z, 7));
    return v->has ? v : NULL;
}

static int cav_box_meets(const Cavern *v, const int32_t box[6], int m)   /* does the cavern's box, grown by m, meet box? */
{
    return v->box[0] - m <= box[3] && v->box[3] + m >= box[0] && v->box[1] - m <= box[4] && v->box[4] + m >= box[1]
        && v->box[2] - m <= box[5] && v->box[5] + m >= box[2];
}

/* any cavern whose box (grown by m) meets a box no more than 128 across */
static int cavern_meets(uint64_t seed, const int32_t box[6], int m)
{
    int32_t a, b;
    for (b = floor_shift(box[2], 7); b <= floor_shift(box[5], 7); b++) for (a = floor_shift(box[0], 7); a <= floor_shift(box[3], 7); a++) {
        const Cavern *v = cavern_get(seed, a, b);
        if (v->has && cav_box_meets(v, box, m)) return 1;
    }
    return 0;
}

/* is (x, y, z) open in the cavern? Its rooms (over their floors, with walls a little uneven), less its pillars */
static int cavern_cell(uint64_t seed, const Cavern *v, int32_t x, int y, int32_t z)
{
    int i, in = 0;
    int32_t lim;
    if (x < v->box[0] || x > v->box[3] || y < v->box[1] || y > v->box[4] || z < v->box[2] || z > v->box[5]) return 0;
    lim = 65536 + (int32_t)(gen_hash(seed, x >> 1, y >> 1, z >> 1, SALT_CAVERN + 1) & 8191) - 4096;
    for (i = 0; i < CAV_ROOMS && !in; i++) {
        const CavRoom *r = &v->r[i];
        int32_t dx = x - r->x, dz = z - r->z, dy = y - r->y;
        if (y < r->fy || dx > r->rx || -dx > r->rx || dz > r->rx || -dz > r->rx || dy > r->ry || -dy > r->ry) continue;
        in = (dx * dx + dz * dz) * r->ix + dy * dy * r->iy < lim;
    }
    if (in) {                                           /* a pillar in one cell of 4 on a grid of 8 */
        int32_t gx = floor_shift(x, 3), gz = floor_shift(z, 3);
        uint32_t h = gen_hash(seed, gx, 0x7E, gz, SALT_CAVERN);
        if ((h & 3) == 0) {
            int32_t px = gx * 8 + 2 + (int32_t)((h >> 2) & 3) - x, pz = gz * 8 + 2 + (int32_t)((h >> 4) & 3) - z;
            if (px * px + pz * pz <= 2 + (int32_t)((h >> 6) & 3)) in = 0;
        }
    }
    return in;
}

/* is (x, y, z) within 2 blocks of a cavern, at or just over its water line? (a worm cave is not dug there) */
static int cavern_wet_near(uint64_t seed, int32_t x, int y, int32_t z)
{
    const Cavern *v = cavern_at(seed, x, z);
    int i;
    if (!v || y > v->wl + 1 || x < v->box[0] || x > v->box[3] || y < v->box[1] || z < v->box[2] || z > v->box[5]) return 0;
    for (i = 0; i < CAV_ROOMS; i++) {
        const CavRoom *r = &v->r[i];
        int32_t dx = x - r->x, dz = z - r->z, dy = y - r->y;
        if (dx > r->rx + 2 || -dx > r->rx + 2 || dz > r->rx + 2 || -dz > r->rx + 2 || dy > r->ry + 2 || -dy > r->ry + 2) continue;
        if ((dx * dx + dz * dz) * r->jx + dy * dy * r->jy < 65536 + 4096) return 1;
    }
    return 0;
}

int g9_cavern_cell(uint64_t seed, int32_t x, int y, int32_t z);   /* for the tests */
int g9_cavern_cell(uint64_t seed, int32_t x, int y, int32_t z) { const Cavern *v = cavern_at(seed, x, z); return v && cavern_cell(seed, v, x, y, z); }

/* for the tests: the cavern of the area holding x, z: its water line and box, 0 when there is none */
int g9_cavern(uint64_t seed, int32_t x, int32_t z, int *wl, int32_t box[6]);
int g9_cavern(uint64_t seed, int32_t x, int32_t z, int *wl, int32_t box[6])
{
    const Cavern *v = cavern_at(seed, x, z);
    if (!v) return 0;
    *wl = v->wl;
    memcpy(box, v->box, sizeof(v->box));
    return 1;
}

/* ---- worm caves ----
 * About one chunk in six starts 1 to 3 cave systems. A system is one tunnel, or (1 in 4) a round room with 1 to 3
 * tunnels leading off it. A tunnel walks 50 to 89 steps of one block, its heading and slope drifting, its radius
 * swelling to the middle (1.5 blocks plus up to about 3, now and then more); a wide one splits once into two branches
 * that leave to the sides. Every tunnel stays within 64 blocks of its chunk's middle and its radius under 8, so a
 * chunk can only reach cells within 72 blocks: a section looks at the systems of the chunks that far around it.
 * A system is kept as a list of points (every 4th step) and carved as balls along the lines between them. */
#define CAVE_NV 160
typedef struct { int8_t x, z; uint8_t r; int16_t y2; } CaveV;   /* x, z from the chunk's middle; y2 half blocks (1.6.3: 16 bits); r 1/8 blocks, 128: a line starts */
typedef struct {
    uint64_t seed;
    int32_t cx, cz;
    int ok, n, g9;                                      /* g9: 1.6.3, made for terrain 9 */
    int16_t x0, x1, z0, z1, y0, y1;                     /* what it can carve, from the chunk's middle (y: world) */
    CaveV v[CAVE_NV];
} CaveSys;

static int cave_has(uint64_t seed, int32_t cx, int32_t cz)
{
    uint32_t h = gen_hash(seed, cx, 0x6C, cz, SALT_CAVE);
    if (G9) {                                           /* 1.6.3: one chunk in 4 down the deeper ground, one in 12 near a great cavern */
        int32_t b[6];
        b[0] = b[3] = cx * 16 + 8; b[2] = b[5] = cz * 16 + 8; b[1] = -1000; b[4] = 1000;
        return below(h, cavern_meets(seed, b, 32) ? 12 : 4) == 0;
    }
    return below(h, 6) == 0;
}

static void cave_vert(CaveSys *c, int32_t px, int32_t py, int32_t pz, int r8, int start)
{
    CaveV *v;
    int y2 = (py * 2 + 128) >> 8;
    if (c->n >= CAVE_NV) return;                        /* a rare huge system is cut short, the same way every time */
    v = &c->v[c->n++];
    v->x = (int8_t)((px + 128) >> 8);
    v->z = (int8_t)((pz + 128) >> 8);
    v->y2 = (int16_t)(G9 ? y2 : y2 < 0 ? 0 : y2 > 255 ? 255 : y2);
    v->r = (uint8_t)((r8 > 127 ? 127 : r8) | (start ? 128 : 0));
}

/* positions in 1/256 blocks (x, z from the chunk's middle), angles in 65536ths of a turn */
static void cave_tunnel(CaveSys *c, uint32_t *rs, int32_t px, int32_t py, int32_t pz, int32_t yaw, int32_t pitch,
                        int w16, int step, int len, int branch_ok)
{
    int32_t dyaw = 0, dpitch = 0, inc = 32768 / len;    /* one divide per tunnel */
    int steep = rnd(rs, 6) == 0, branch = branch_ok && w16 > 16 ? (len / 4 + rnd(rs, (uint32_t)(len / 2))) & ~1 : -1;
    int r8 = 12, last = -1;
    /* two blocks a step (the DSi's time), a point every 4 blocks */
    for (; step < len; step += 2) {
        int32_t cp, nx, ny, nz;
        uint32_t a;
        if ((step & 3) == 0 || step == branch || last < 0) {
            r8 = 12 + ((fx_sin((uint16_t)(step * inc)) * w16) >> 13);
            if (r8 > 63) r8 = 63;
            cave_vert(c, px, py, pz, r8, last < 0);
            last = step;
        }
        if (step == branch) {                           /* two branches leave to the sides; this one ends */
            int wa = (w16 * (8 + rnd(rs, 8))) >> 4, wb = (w16 * (8 + rnd(rs, 8))) >> 4;
            cave_tunnel(c, rs, px, py, pz, yaw - 16384, (pitch * 21) >> 6, wa, step, len, 0);
            cave_tunnel(c, rs, px, py, pz, yaw + 16384, (pitch * 21) >> 6, wb, step, len, 0);
            return;
        }
        cp = fx_cos((uint16_t)pitch);
        nx = px + ((fx_cos((uint16_t)yaw) * cp) >> 15);
        nz = pz + ((fx_sin((uint16_t)yaw) * cp) >> 15);
        ny = py + (fx_sin((uint16_t)pitch) >> 3);
        if (nx < -64 * 256 || nx > 64 * 256 || nz < -64 * 256 || nz > 64 * 256
            || ny < (G9 ? CAVE_LO9 : 4) * 256 || ny > (G9 ? CAVE_HI9 - 6 : 124) * 256) break;
        px = nx; py = ny; pz = nz;
        pitch = steep ? (pitch * 225) >> 8 : (pitch * 121) >> 8;
        pitch += dpitch >> 2;
        if (pitch > 12000) pitch = 12000;               /* never steeper than about two thirds of straight down */
        if (pitch < -12000) pitch = -12000;
        yaw += dyaw >> 2;
        dpitch = (dpitch * 196) >> 8;
        dyaw = (dyaw * 9) >> 4;
        a = xs(rs);
        dpitch += (((int32_t)(a & 0xFFF) - (int32_t)((a >> 12) & 0xFFF)) * (int32_t)(a >> 24) * 3) >> 9;
        a = xs(rs);
        dyaw += (((int32_t)(a & 0xFFF) - (int32_t)((a >> 12) & 0xFFF)) * (int32_t)(a >> 24) * 3) >> 8;
    }
    r8 = 12 + ((fx_sin((uint16_t)(step * inc)) * w16) >> 13);
    if (r8 > 63) r8 = 63;
    if (last >= 0 && last != step) cave_vert(c, px, py, pz, r8, 0);
}

static void cave_build(uint64_t seed, int32_t cx, int32_t cz, CaveSys *c)
{
    uint32_t rs = gen_hash(seed, cx, 0x6D, cz, SALT_CAVE) | 1u;
    int ns = 1 + rnd(&rs, 3), s, t, i;
    c->n = 0;
    for (s = 0; s < ns; s++) {
        int32_t px = (rnd(&rs, 16) - 8) * 256 + 128, pz = (rnd(&rs, 16) - 8) * 256 + 128;
        int32_t py = G9 ? (CAVE_LO9 + 4 + rnd(&rs, (uint32_t)(8 + rnd(&rs, 160)))) * 256 + 128   /* 1.6.3: -84 to 83, most low down */
                        : (8 + rnd(&rs, (uint32_t)(8 + rnd(&rs, 64)))) * 256 + 128;
        int nt = 1;
        if (rnd(&rs, 4) == 0) {                         /* a room: one point of its own, a line of one */
            cave_vert(c, px, py, pz, 12 + rnd(&rs, 48), 1);
            nt = 1 + rnd(&rs, 3);
        }
        for (t = 0; t < nt; t++) {
            int32_t yaw = (int32_t)(xs(&rs) >> 16), pitch = rnd(&rs, 2609) - 1304;   /* slope within about 1/8 */
            int w16 = rnd(&rs, 32) + rnd(&rs, 16);
            if (rnd(&rs, 10) == 0) w16 = (w16 * (16 + rnd(&rs, 32))) >> 4;   /* now and then a wide one */
            cave_tunnel(c, &rs, px, py, pz, yaw, pitch, w16, 0, 50 + rnd(&rs, 40), 1);
        }
    }
    c->x0 = c->z0 = c->y0 = 32767; c->x1 = c->z1 = c->y1 = -32767;
    for (i = 0; i < c->n; i++) {
        const CaveV *v = &c->v[i];
        int r = ((v->r & 127) >> 3) + 1, y = v->y2 >> 1;
        if (v->x - r < c->x0) c->x0 = (int16_t)(v->x - r);
        if (v->x + r > c->x1) c->x1 = (int16_t)(v->x + r);
        if (v->z - r < c->z0) c->z0 = (int16_t)(v->z - r);
        if (v->z + r > c->z1) c->z1 = (int16_t)(v->z + r);
        if (y - r < c->y0) c->y0 = (int16_t)(y - r);
        if (y + r + 1 > c->y1) c->y1 = (int16_t)(y + r + 1);
    }
}

/* 48 systems, about 32 KB, found through a table of the chunks a 16 x 16 window holds. A section's 10 x 10 chunks
 * hold about 17 systems, so a column's 8 sections (and the next column's, which share most of them) build each
 * system once. A new one takes the place of the one farthest away */
#define CAVE_POOL 48
static CaveSys cave_pool[CAVE_POOL];
static uint8_t cave_idx[256];                           /* slot + 1, by the chunk's x and z, each mod 16 */

static const CaveSys *cave_get(uint64_t seed, int32_t cx, int32_t cz)
{
    int k = (int)((cx & 15) | ((cz & 15) << 4)), w = cave_idx[k] - 1, i, far = -1;
    CaveSys *c;
    if (w >= 0) {
        c = &cave_pool[w];
        if (c->ok && c->seed == seed && c->cx == cx && c->cz == cz && c->g9 == GKEY) return c;
    }
    for (w = i = 0; i < CAVE_POOL; i++) {
        int32_t dx, dz, d;
        c = &cave_pool[i];
        if (!c->ok) { w = i; break; }
        dx = c->cx - cx; dz = c->cz - cz;
        d = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
        if (c->seed != seed || c->g9 != GKEY) d = 0x7FFFFFFF;
        if (d > far) { far = d; w = i; }
    }
    c = &cave_pool[w];
    if (c->ok && cave_idx[(c->cx & 15) | ((c->cz & 15) << 4)] == w + 1) cave_idx[(c->cx & 15) | ((c->cz & 15) << 4)] = 0;
    c->ok = 0;
    cave_build(seed, cx, cz, c);
    c->seed = seed; c->cx = cx; c->cz = cz; c->ok = 1; c->g9 = GKEY;
    cave_idx[k] = (uint8_t)(w + 1);
    return c;
}

/* the chunks whose caves can reach the cells a..b (one axis): a chunk reaches 64 + 8 blocks from its middle */
static int32_t reach_lo(int32_t a) { return floor_shift(a - 65, 4); }
static int32_t reach_hi(int32_t b) { return floor_shift(b + 64, 4); }

/* is a line from va to vb (or a room at va, vb NULL) within the box? (X, Z: the chunk's middle) */
static int seg_hits(const CaveV *va, const CaveV *vb, int32_t X, int32_t Z, const int32_t box[6])
{
    int ax = va->x, az = va->z, ay = va->y2 >> 1, bx = ax, bz = az, by = ay, r = va->r & 127;
    if (vb) {
        bx = vb->x; bz = vb->z; by = vb->y2 >> 1;
        if ((vb->r & 127) > r) r = vb->r & 127;
    }
    r = (r >> 3) + 1;
    return X + (ax < bx ? ax : bx) - r <= box[3] && X + (ax > bx ? ax : bx) + r >= box[0]
        && (ay < by ? ay : by) - r <= box[4] && (ay > by ? ay : by) + r + 1 >= box[1]
        && Z + (az < bz ? az : bz) - r <= box[5] && Z + (az > bz ? az : bz) + r >= box[2];
}

static int sys_hits(const CaveSys *c, int32_t X, int32_t Z, const int32_t box[6])
{
    return X + c->x0 <= box[3] && X + c->x1 >= box[0] && c->y0 <= box[4] && c->y1 >= box[1]
        && Z + c->z0 <= box[5] && Z + c->z1 >= box[2];
}

/* one ball (a room: half as tall) into a 16 x 16 x 16 mask; centre and radius in 1/8 blocks from the mask's corner.
 * As in Beta, the lowest part of each ball is left, so cave floors come out flat */
static void carve_ball(uint16_t m[256], int32_t x8, int32_t y8, int32_t z8, int r8, int room)
{
    int32_t rv8 = room ? r8 >> 1 : r8, r2 = r8 * r8;
    int xa = (x8 - r8) >> 3, xb = (x8 + r8) >> 3, ya = (y8 - rv8) >> 3, yb = (y8 + rv8) >> 3;
    int za = (z8 - r8) >> 3, zb = (z8 + r8) >> 3, x, y, z;
    if (xa < 0) xa = 0;
    if (za < 0) za = 0;
    if (ya < 0) ya = 0;
    if (xb > 15) xb = 15;
    if (zb > 15) zb = 15;
    if (yb > 15) yb = 15;
    for (y = ya; y <= yb; y++) {
        int32_t dy = y * 8 + 4 - y8, t;
        if (dy * 10 < -7 * rv8) continue;
        dy = room ? dy * 2 : dy;
        t = dy * dy;
        if (t >= r2) continue;
        for (z = za; z <= zb; z++) {
            int32_t dz = z * 8 + 4 - z8, t2 = t + dz * dz;
            unsigned bits = 0;
            if (t2 >= r2) continue;
            for (x = xa; x <= xb; x++) {
                int32_t dx = x * 8 + 4 - x8;
                if (t2 + dx * dx < r2) bits |= 1u << x;
            }
            m[(y << 4) | z] |= (uint16_t)bits;
        }
    }
}

/* every worm cave cell in the 16 x 16 x 16 box from (x0, y0, z0), before the rules that keep water out */
static void worm_region(uint64_t seed, int32_t x0, int y0, int32_t z0, uint16_t m[256])
{
    int32_t box[6], ox, oz;
    int lo = G9 ? TALL_Y0 + 5 : 5, hi = G9 ? CAVE_HI9 : 126;   /* 1.6.3: terrain 9's caves from -91 */
    memset(m, 0, 256 * sizeof(uint16_t));
    if (y0 + 15 < lo || y0 > hi) return;
    box[0] = x0; box[1] = y0; box[2] = z0; box[3] = x0 + 15; box[4] = y0 + 15; box[5] = z0 + 15;
    for (oz = reach_lo(z0); oz <= reach_hi(z0 + 15); oz++) for (ox = reach_lo(x0); ox <= reach_hi(x0 + 15); ox++) {
        const CaveSys *c;
        int32_t X = ox * 16 + 8, Z = oz * 16 + 8;
        int i;
        if (!cave_has(seed, ox, oz)) continue;
        c = cave_get(seed, ox, oz);
        if (!sys_hits(c, X, Z, box)) continue;
        for (i = 0; i < c->n; i++) {
            const CaveV *a = &c->v[i], *b = i + 1 < c->n && !(c->v[i + 1].r & 128) ? &c->v[i + 1] : NULL;
            int32_t ax8 = (X + a->x - x0) * 8, ay8 = a->y2 * 4 - y0 * 8, az8 = (Z + a->z - z0) * 8;
            int ra = a->r & 127;
            if (!b) {                                   /* a line's end was carved with its last line; a room alone */
                if ((a->r & 128) && seg_hits(a, NULL, X, Z, box)) carve_ball(m, ax8, ay8, az8, ra, 1);
                continue;
            }
            if (!seg_hits(a, b, X, Z, box)) continue;
            {
                int32_t bx8 = (X + b->x - x0) * 8, by8 = b->y2 * 4 - y0 * 8, bz8 = (Z + b->z - z0) * 8;
                int rb = b->r & 127, rm = ra > rb ? ra : rb, k = rm < 20 ? 2 : rm < 36 ? 1 : 0, t;   /* 4, 2 or 1 balls */
                int last = i + 2 >= c->n || (c->v[i + 2].r & 128);
                for (t = 0; t < (1 << k); t++)
                    carve_ball(m, ax8 + (((bx8 - ax8) * t) >> k), ay8 + (((by8 - ay8) * t) >> k), az8 + (((bz8 - az8) * t) >> k),
                               ra + (((rb - ra) * t) >> k), 0);
                if (last) carve_ball(m, bx8, by8, bz8, rb, 0);
            }
        }
    }
    if (y0 < lo) for (ox = 0; ox < (lo - y0) * 16; ox++) m[ox] = 0;   /* nothing under y 5 */
    if (y0 + 15 > hi) for (ox = (hi + 1 - y0) * 16; ox < 256; ox++) m[ox] = 0;
    if (G9) {                                           /* 1.6.3: never within 2 blocks of a cavern's water */
        int32_t b[6];
        b[0] = x0; b[1] = y0; b[2] = z0; b[3] = x0 + 15; b[4] = y0 + 15; b[5] = z0 + 15;
        if (cavern_meets(seed, b, 0)) for (ox = 0; ox < 256; ox++) if (m[ox]) {
            int x, y = y0 + (ox >> 4);
            int32_t z = z0 + (ox & 15);
            for (x = 0; x < 16; x++) if (m[ox] >> x & 1 && cavern_wet_near(seed, x0 + x, y, z)) m[ox] &= (uint16_t)~(1u << x);
        }
    }
}

/* does any cave come within the box? (lakes keep clear of caves, so no lake hangs over one or drains into one) */
static int worm_touches(uint64_t seed, const int32_t box[6])
{
    int32_t ox, oz;
    for (oz = reach_lo(box[2]); oz <= reach_hi(box[5]); oz++) for (ox = reach_lo(box[0]); ox <= reach_hi(box[3]); ox++) {
        const CaveSys *c;
        int32_t X = ox * 16 + 8, Z = oz * 16 + 8;
        int i;
        if (!cave_has(seed, ox, oz)) continue;
        c = cave_get(seed, ox, oz);
        if (!sys_hits(c, X, Z, box)) continue;
        for (i = 0; i < c->n; i++) {
            const CaveV *b = i + 1 < c->n && !(c->v[i + 1].r & 128) ? &c->v[i + 1] : NULL;
            if (seg_hits(&c->v[i], b, X, Z, box)) return 1;
        }
    }
    return 0;
}

/* the ground heights around a 16 x 16 area: from the column (free), or looked up as needed */
typedef struct { const G6Col *c; uint64_t seed; int32_t x0, z0; int16_t m[18][18]; } HSrc;

static void hs_init(HSrc *s, const G6Col *c, uint64_t seed, int32_t x0, int32_t z0)
{
    s->c = c; s->seed = seed; s->x0 = x0; s->z0 = z0;
    if (!c) memset(s->m, 0xFF, sizeof(s->m));
}

static int hs_get(HSrc *s, int x, int z)                /* x, z: -1 to 16 */
{
    if (s->c) return s->c->h[z + 1][x + 1];
    if (s->m[z + 1][x + 1] < 0) s->m[z + 1][x + 1] = (int16_t)g6_surface(s->seed, s->x0 + x, s->z0 + z);
    return s->m[z + 1][x + 1];
}

/* the sea lies over ground lower than its level. A cave keeps 4 blocks of ground under such a column, and never
 * comes beside its water (or the block under it): the lowest height kept in a column, worked out once */
static int sea_skin_lo(HSrc *s, int x, int z)
{
    static const int8_t D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    int h = hs_get(s, x, z), lo = h < SEA6 ? h - 4 : 32767, i;
    for (i = 0; i < 4; i++) {
        int hn = hs_get(s, x + D[i][0], z + D[i][1]);
        if (hn < SEA6 && hn - 1 < lo) lo = hn - 1;
    }
    return lo;
}

/* 0.9.5: sand (and a beach's gravel) lies in the top few blocks of sandy land. A section cannot see the block over
 * its top layer, so there a cave keeps the ground under the top 7 blocks of sandy land: no sand hangs over a cave */
static int sandy(HSrc *s, int x, int z, int h)
{
    int b = s->c ? s->c->biome[z][x] : g6_biome(s->seed, s->x0 + x, s->z0 + z);
    b = BASE(b);
    return b == BIOME_DESERT || b == BIOME_BEACH || b == BIOME_ICE_DESERT || h < SEA6 + 3;
}

static void skin_pass(uint16_t m[256], int y0, HSrc *s)
{
    int16_t lo[256];
    int i, x;
    memset(lo, 0x7F, sizeof(lo));                       /* 0x7F7F: not yet worked out */
    for (i = 0; i < 256; i++) if (m[i]) {
        int wy = y0 + (i >> 4), z = i & 15;
        for (x = 0; x < 16; x++) if (m[i] >> x & 1) {
            int16_t *l = &lo[(z << 4) | x];
            int h;
            if (*l == 0x7F7F) *l = (int16_t)sea_skin_lo(s, x, z);
            if (wy >= *l) { m[i] &= (uint16_t)~(1u << x); continue; }
            if (i < 240 || wy + 1 < (h = hs_get(s, x, z)) - 6 || wy + 1 > h || !sandy(s, x, z, h)) continue;
            m[i] &= (uint16_t)~(1u << x);
        }
    }
}

/* ---- lakes ----
 * Beta's blob lakes: a few overlapping squashed balls in a 16 x 8 x 16 box, the lower 4 layers liquid, the upper 4
 * air. Only chunks with even x and z may hold one (its box reaches half a chunk each way), so two lakes never
 * overlap. A water lake lies on the land (its water level the lowest ground around it and the land in it no more
 * than 4 higher, so it never spills, freezing over in snowy lands) or, rarely, sealed under it; lava lakes lie
 * sealed deep down. None comes within 2 blocks of a cave, nor near the sea, a river, a beach or a swamp. */
enum { LAKE_NONE, LAKE_WATER, LAKE_LAVA };
typedef struct { uint64_t seed; int32_t cx, cz; int ok, kind, freeze, g9; int32_t x0, z0; int y0; uint16_t b[8][16]; } Lake;
static Lake lake_cache[16];

static int lake_bad_biome(int b) { b = BASE(b); return b == BIOME_OCEAN || b == BIOME_RIVER || b == BIOME_BEACH || b == BIOME_SWAMP; }

static void lake_build(uint64_t seed, int32_t cx, int32_t cz, Lake *L)
{
    uint32_t h = gen_hash(seed, cx, 0x1A, cz, SALT_LAKE), rs = gen_hash(seed, cx, 0x1B, cz, SALT_LAKE) | 1u;
    int sel = (int)(h & 15), kind, surface, n, e, x, y, z, minh = 1000, maxf = -1000, any = 0;
    static HSrc hs;                                     /* static: off the DSi's small stack */
    int32_t box[6];
    memset(L->b, 0, sizeof(L->b));
    L->kind = LAKE_NONE; L->freeze = 0;
    if (sel < 6) kind = LAKE_WATER, surface = 1;        /* 3 in 8 tries a lake on the land */
    else if (sel == 6) kind = LAKE_WATER, surface = 0;
    else if (sel < 10) kind = LAKE_LAVA, surface = 0;
    else return;
    L->x0 = cx * 16 - 8 + rnd(&rs, 16);
    L->z0 = cz * 16 - 8 + rnd(&rs, 16);
    n = 4 + rnd(&rs, 4);
    for (e = 0; e < n; e++) {                           /* half-block units: radii 1.5 to 4 across, 1 to 2.5 high */
        int rx = 3 + rnd(&rs, 6), rz = 3 + rnd(&rs, 6), ry = 2 + rnd(&rs, 4);
        int cx2 = rx + 2 + rnd(&rs, (uint32_t)(29 - 2 * rx)), cz2 = rz + 2 + rnd(&rs, (uint32_t)(29 - 2 * rz));
        int cy2 = ry + 2 + rnd(&rs, (uint32_t)(13 - 2 * ry));
        int32_t ix = 65536 / (rx * rx), iy = 65536 / (ry * ry), iz = 65536 / (rz * rz);   /* rare: once per ball */
        for (y = (cy2 - ry) >> 1; y <= (cy2 + ry) >> 1 && y < 8; y++) {   /* only the cells the ball can reach */
            int32_t dy = 2 * y + 1 - cy2, ty = dy * dy * iy;
            if (ty >= 65536) continue;
            for (z = (cz2 - rz) >> 1; z <= (cz2 + rz) >> 1 && z < 16; z++) {
                int32_t dz = 2 * z + 1 - cz2, tz = ty + dz * dz * iz;
                if (tz >= 65536) continue;
                for (x = (cx2 - rx) >> 1; x <= (cx2 + rx) >> 1 && x < 16; x++) {
                    int32_t dx = 2 * x + 1 - cx2;
                    if (tz + dx * dx * ix < 65536) L->b[y][z] |= (uint16_t)(1u << x);
                }
            }
        }
    }
    hs_init(&hs, NULL, seed, L->x0, L->z0);
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        int in = 0, k;
        for (y = 0; y < 8; y++) in |= L->b[y][z] >> x & 1;
        if (!in) continue;
        any = 1;
        k = hs_get(&hs, x, z);
        if (k > maxf) maxf = k;
        if (k < minh) minh = k;
        for (k = 0; k < 4; k++) {                       /* and the ground around it */
            int hn = hs_get(&hs, x + (k == 0) - (k == 1), z + (k == 2) - (k == 3));
            if (hn < minh) minh = hn;
        }
    }
    if (!any) return;
    if (surface) {
        int wl = minh;
        if (wl < SEA6 || maxf > wl + 4 || wl + 4 > (G9 ? 240 : WORLD_H - 2)) return;
        if (lake_bad_biome(g6_biome(seed, L->x0 + 8, L->z0 + 8)) || lake_bad_biome(g6_biome(seed, L->x0, L->z0))
            || lake_bad_biome(g6_biome(seed, L->x0 + 15, L->z0)) || lake_bad_biome(g6_biome(seed, L->x0, L->z0 + 15))
            || lake_bad_biome(g6_biome(seed, L->x0 + 15, L->z0 + 15))) return;
        L->y0 = wl - 3;
        L->freeze = biome_snowy(g6_biome(seed, L->x0 + 8, L->z0 + 8));
    } else {
        if (G9) L->y0 = kind == LAKE_LAVA ? TALL_Y0 + 5 + rnd(&rs, 9) : -40 + rnd(&rs, 80);   /* 1.6.3: lava only from -80 down */
        else L->y0 = kind == LAKE_LAVA ? 8 + rnd(&rs, (uint32_t)(8 + rnd(&rs, 36))) : 12 + rnd(&rs, 36);
        if (minh < L->y0 + 12) return;                  /* sealed: at least 4 blocks of ground over its box */
    }
    box[0] = L->x0 - 2; box[1] = L->y0 - 2; box[2] = L->z0 - 2; box[3] = L->x0 + 17; box[4] = L->y0 + 9; box[5] = L->z0 + 17;
    if (worm_touches(seed, box)) return;
    if (G9 && cavern_meets(seed, box, 2)) return;       /* 1.6.3: nor near a great cavern */
    L->kind = kind;
}

static const Lake *lake_get(uint64_t seed, int32_t cx, int32_t cz)   /* cx, cz even */
{
    Lake *L = &lake_cache[((cx >> 1) & 3) | (((cz >> 1) & 3) << 2)];
    if (L->ok && L->seed == seed && L->cx == cx && L->cz == cz && L->g9 == GKEY) return L;
    L->ok = 0;
    lake_build(seed, cx, cz, L);
    L->seed = seed; L->cx = cx; L->cz = cz; L->ok = 1; L->g9 = GKEY;
    return L;
}

/* for the tests: the lake an even chunk holds (0 none, 1 water, 2 lava) */
int g6_lake_kind(uint64_t seed, int32_t cx, int32_t cz);
int g6_lake_kind(uint64_t seed, int32_t cx, int32_t cz) { return (cx | cz) & 1 ? 0 : lake_get(seed, cx, cz)->kind; }

static int lake_cell(const Lake *L, int32_t x, int y, int32_t z)   /* the layer (0 to 7) if the lake holds x, y, z, else -1 */
{
    int32_t lx = x - L->x0, lz = z - L->z0;
    int ly = y - L->y0;
    if (lx < 0 || lx > 15 || ly < 0 || ly > 7 || lz < 0 || lz > 15) return -1;
    return L->b[ly][lz] >> lx & 1 ? ly : -1;
}

/* the lakes that can reach a chunk: those of the even chunks next to it */
static int lakes_near(uint64_t seed, int32_t cx, int32_t cz, const Lake *out[4])
{
    int32_t x, z;
    int n = 0;
    for (z = cz - 1; z <= cz + 1; z++) for (x = cx - 1; x <= cx + 1; x++) {
        const Lake *L;
        if ((x | z) & 1) continue;
        L = lake_get(seed, x, z);
        if (L->kind != LAKE_NONE) out[n++] = L;
    }
    return n;
}

/* ---- what caves and lakes take away, as a mask of a section: the answer g6_open gives, worked out once ---- */
typedef struct { uint64_t seed; int32_t cx, cz; int sy, ok, g9; uint16_t m[256]; } OpenMask;
static OpenMask open_cache[4];
static unsigned open_next;
static OpenMask *open_last;                             /* 1.9.8: the one handed out last: never the next to go, as a vein holds two at once */

static const uint16_t *open_mask(uint64_t seed, int32_t cx, int sy, int32_t cz, const G6Col *c)
{
    static HSrc hs;
    const Lake *lk[4];
    OpenMask *o;
    int i, n, y, z;
    for (i = 0; i < 4; i++) {
        o = &open_cache[i];
        if (o->ok && o->seed == seed && o->cx == cx && o->cz == cz && o->sy == sy && o->g9 == GKEY) { open_last = o; return o->m; }
    }
    n = lakes_near(seed, cx, cz, lk);                   /* first: building a lake looks up ground heights */
    if (&open_cache[open_next & 3] == open_last) open_next++;
    o = &open_cache[open_next++ & 3];
    o->ok = 0;
    worm_region(seed, cx * 16, sy * 16, cz * 16, o->m);
    hs_init(&hs, c, seed, cx * 16, cz * 16);
    skin_pass(o->m, sy * 16, &hs);
    for (i = 0; i < n; i++) for (y = 0; y < 16; y++) {
        int ly = sy * 16 + y - lk[i]->y0, sh = (int)(lk[i]->x0 - cx * 16);
        if (ly < 0 || ly > 7) continue;
        for (z = 0; z < 16; z++) {
            int lz = (int)(cz * 16 + z - lk[i]->z0);
            uint32_t b;
            if (lz < 0 || lz > 15) continue;
            b = lk[i]->b[ly][lz];
            o->m[(y << 4) | z] |= (uint16_t)(sh >= 0 ? b << sh : b >> -sh);
        }
    }
    o->seed = seed; o->cx = cx; o->cz = cz; o->sy = sy; o->ok = 1; o->g9 = GKEY;
    open_last = o;
    return o->m;
}

int g6_open(uint64_t seed, int32_t x, int y, int32_t z)
{
    static const OpenMask *last;                        /* the section asked about last time, if still held */
    const uint16_t *m;
    int32_t cx = floor_shift(x, 4), cz = floor_shift(z, 4);
    if (G9 ? y < TALL_Y0 + 1 || y >= TALL_Y0 + HEIGHT_OF(g6_gen) : y < 1 || y >= WORLD_H) return 0;
    if (last && last->ok && last->cx == cx && last->cz == cz && last->sy == floor_shift(y, 4) && last->seed == seed && last->g9 == GKEY) m = last->m;
    else {
        m = open_mask(seed, cx, floor_shift(y, 4), cz, NULL);
        last = (const OpenMask *)((const char *)m - offsetof(OpenMask, m));
    }
    return m[((y & 15) << 4) | (z & 15)] >> (x & 15) & 1;
}

static int wet_side(const G6Col *c, int x, int wy, int z)   /* the column's own water marks (a river above the sea too) */
{
    int i;
    if (c->wet[z + 1][x + 1] && wy >= c->h[z + 1][x + 1] - 4) return 1;
    for (i = 0; i < 4; i++) {
        int nx = x + 1 + (i == 0) - (i == 1), nz = z + 1 + (i == 2) - (i == 3);
        if (c->wet[nz][nx] && wy >= c->h[nz][nx] - 1) return 1;
    }
    return 0;
}

static int watery(bid_t id) { return BLOCKS[id].liquid == LIQ_WATER || id == B_ICE; }

int g6_carve(uint64_t seed, const G6Col *c, int sy, bid_t out[SEC_CELLS])
{
    const Lake *lk[4];
    const uint16_t *m;
    int16_t deep[256];
    int oy = sy * 16, x, y, z, i, lamps = 0, n, lava_y = G9 ? LAVA9 : 10;
    if (oy > c->maxh) return 0;                         /* 0.9.5: no ground to take away (and nothing that g6_open sees) */
    n = lakes_near(seed, c->cx, c->cz, lk);             /* before anything reads the column (see open_mask) */
    m = open_mask(seed, c->cx, sy, c->cz, c);
    /* caves: never into water, bedrock or ice, and (as far as this section shows) never beside or under water, nor
     * under sand or gravel. These only keep ground that g6_open calls open, never the other way round. Water, sand
     * and ice lie on the land (gravel veins keep off caves themselves), so cells more than 12 under the ground of
     * a column and its neighbours need no look around */
    memset(deep, 0x7F, sizeof(deep));                   /* 0x7F7F: not yet worked out */
    for (y = 0; y < 16; y++) for (z = 0; z < 16; z++) {
        unsigned bits = m[(y << 4) | z];
        if (!bits) continue;
        for (x = 0; x < 16; x++) {
            bid_t *p, id;
            int16_t *d = &deep[(z << 4) | x];
            if (!(bits >> x & 1)) continue;
            if (*d == 0x7F7F) {
                int h = c->h[z + 1][x + 1];
                if (c->h[z][x + 1] < h) h = c->h[z][x + 1];
                if (c->h[z + 2][x + 1] < h) h = c->h[z + 2][x + 1];
                if (c->h[z + 1][x] < h) h = c->h[z + 1][x];
                if (c->h[z + 1][x + 2] < h) h = c->h[z + 1][x + 2];
                *d = (int16_t)(h - 12);
            }
            p = &out[CIDX(x, y, z)];
            id = *p;
            if (oy + y < *d && id != B_BEDROCK) { if (oy + y <= lava_y) { *p = B_LAVA; lamps = 1; } else *p = B_AIR; continue; }
            if (id == B_AIR || BLOCKS[id].liquid || id == B_BEDROCK || id == B_ICE) continue;
            if (wet_side(c, x, oy + y, z)) continue;
            if ((x > 0 && watery(out[CIDX(x - 1, y, z)])) || (x < 15 && watery(out[CIDX(x + 1, y, z)]))
                || (z > 0 && watery(out[CIDX(x, y, z - 1)])) || (z < 15 && watery(out[CIDX(x, y, z + 1)]))) continue;
            if (y < 15 && (watery(id = out[CIDX(x, y + 1, z)]) || (BLOCKS[id].flags & BF_FALLS))) continue;
            if (oy + y <= lava_y) { *p = B_LAVA; lamps = 1; } else *p = B_AIR;
        }
    }
    if (G9) {                                           /* 1.6.3: a great cavern, kept 10 blocks under the ground over it */
        const Cavern *v = cavern_at(seed, c->cx * 16, c->cz * 16);
        if (v && v->box[4] >= oy && v->box[1] <= oy + 15 && v->box[3] >= c->cx * 16 && v->box[0] <= c->cx * 16 + 15
            && v->box[5] >= c->cz * 16 && v->box[2] <= c->cz * 16 + 15)
            for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
                int h = c->h[z + 1][x + 1];
                if (c->h[z][x + 1] < h) h = c->h[z][x + 1];
                if (c->h[z + 2][x + 1] < h) h = c->h[z + 2][x + 1];
                if (c->h[z + 1][x] < h) h = c->h[z + 1][x];
                if (c->h[z + 1][x + 2] < h) h = c->h[z + 1][x + 2];
                for (y = 0; y < 16; y++) {
                    bid_t *p = &out[CIDX(x, y, z)];
                    int wy = oy + y;
                    if (wy >= h - 10 || *p == B_BEDROCK || !cavern_cell(seed, v, c->cx * 16 + x, wy, c->cz * 16 + z)) continue;
                    *p = wy <= v->wl ? (bid_t)B_WATER : (bid_t)B_AIR;
                }
            }
    }
    /* lakes (0.9.5: never in or beside a column under water, such as a river: there the land stays as it was):
     * water or lava below, air above, ice on top in snowy lands; bare dirt beside a lake's air turns to grass;
     * a lava lake is walled with stone wherever it would meet air or water */
    for (i = 0; i < n; i++) {
        const Lake *L = lk[i];
        int lava = L->kind == LAKE_LAVA;
        bid_t liq = lava ? (bid_t)B_LAVA : (bid_t)B_WATER;
        int32_t ox = c->cx * 16, oz = c->cz * 16;
        int xa = (int)(L->x0 - 1 - ox), xb = (int)(L->x0 + 16 - ox), za = (int)(L->z0 - 1 - oz), zb = (int)(L->z0 + 16 - oz);
        if (xa < 0) xa = 0;
        if (za < 0) za = 0;
        if (xb > 15) xb = 15;
        if (zb > 15) zb = 15;
        for (y = 0; y < 16; y++) {
            int wy = oy + y, ly = wy - L->y0;
            if (ly < -1 || ly > 7) continue;
            for (z = za; z <= zb; z++) for (x = xa; x <= xb; x++) {
                int32_t wx = ox + x, wz = oz + z;
                int l = lake_cell(L, wx, wy, wz);
                bid_t *p = &out[CIDX(x, y, z)];
                if (l < 0 && ly < 3 && !lava) continue;
                if (c->wet[z + 1][x + 1] | c->wet[z][x + 1] | c->wet[z + 2][x + 1] | c->wet[z + 1][x] | c->wet[z + 1][x + 2]) continue;
                if (l >= 4) *p = B_AIR;
                else if (l >= 0) { *p = (l == 3 && L->freeze) ? (bid_t)B_ICE : liq; lamps |= lava; }
                else if (ly >= 3 && *p == B_DIRT && lake_cell(L, wx, wy + 1, wz) >= 4) *p = B_GRASS;
                else if (lava && ly <= 3 && (*p == B_AIR || BLOCKS[*p].liquid || (BLOCKS[*p].flags & BF_PLANT))
                         && (lake_cell(L, wx + 1, wy, wz) >= 0 || lake_cell(L, wx - 1, wy, wz) >= 0 || lake_cell(L, wx, wy, wz + 1) >= 0
                             || lake_cell(L, wx, wy, wz - 1) >= 0 || (unsigned)lake_cell(L, wx, wy + 1, wz) <= 3)) *p = B_STONE;
            }
        }
    }
    return lamps;
}

/* ---- ore veins ----
 * Per chunk a fixed list of tries, at about Beta's counts and depths. A vein is a short line of n points a quarter
 * block apart, each point a block a step off the line, replacing stone only. Veins reach at most 5 blocks past their
 * chunk, so a section applies those of the 3 x 3 chunks around it, in a fixed order: the same either side of an edge */
typedef struct { uint8_t tries, n, top; } OreKind;
static const OreKind ORES[8] = {
    { 20, 28, 128 }, { 10, 28, 128 }, { 20, 22, 128 }, { 20, 8, 64 },
    { 2, 8, 32 }, { 8, 7, 16 }, { 1, 7, 16 }, { 1, 6, 0 },     /* top 0, lapis: 0 to 30, most near 15 */
};
static const bid_t ORE_ID[8] = { B_DIRT, B_GRAVEL, B_COAL_ORE, B_IRON_ORE, B_GOLD_ORE, B_REDSTONE_ORE, B_DIAMOND_ORE, B_LAPIS_ORE };

/* 0.9.5: gravel never lies over a cell that caves or lakes open (the one under a section's floor too), so none falls */
typedef struct { uint64_t seed; int32_t cx, cz; int sy; const uint16_t *m[2]; } OreCtx;   /* m: looked up when first needed */

static int open_below(OreCtx *o, int lx, int ly, int lz)
{
    int k = ly > 0 ? 0 : 1, y = ly > 0 ? ly - 1 : 15;
    if (o->sy - k < (G9 ? TALL_Y0 / 16 : 0)) return 0;
    if (!o->m[k]) o->m[k] = open_mask(o->seed, o->cx, o->sy - k, o->cz, g6_col(o->seed, o->cx, o->cz));   /* the column being made */
    return o->m[k][(y << 4) | lz] >> lx & 1;
}

static void vein(OreCtx *o, int32_t sx, int sy0, int32_t sz, int n, uint32_t vs, bid_t id, int32_t ox, int oy, int32_t oz, bid_t out[SEC_CELLS])
{
    uint16_t yaw = (uint16_t)(vs >> 16);
    int32_t cp = 4096 - (int32_t)((vs & 0xFF) << 2);    /* 1/64 blocks a step: up to a quarter block across */
    int32_t dx = (fx_cos(yaw) * cp) >> 20, dz = (fx_sin(yaw) * cp) >> 20, dy = ((int32_t)((vs >> 8) & 0xFF) - 128) >> 4;
    uint32_t r = vs | 1u;
    int i;
    {   /* 1.3.1: the vein's own reach (its steps run straight, each a cell either way at most): one that cannot touch
         * this section writes nothing, so it is skipped before its steps */
        int32_t s0 = -(n >> 1), s1 = n - 1 - (n >> 1);
        int32_t ax = sx - ox, az = sz - oz, ay = sy0 - oy;
        int32_t x0 = ax + ((dx * (dx < 0 ? s1 : s0)) >> 6) - 1, x1 = ax + ((dx * (dx < 0 ? s0 : s1)) >> 6) + 1;
        int32_t z0 = az + ((dz * (dz < 0 ? s1 : s0)) >> 6) - 1, z1 = az + ((dz * (dz < 0 ? s0 : s1)) >> 6) + 1;
        int32_t y0 = ay + ((dy * (dy < 0 ? s1 : s0)) >> 6) - 1, y1 = ay + ((dy * (dy < 0 ? s0 : s1)) >> 6) + 1;
        if (n <= 0 || x1 < 0 || x0 > 15 || z1 < 0 || z0 > 15 || y1 < 0 || y0 > 15) return;
    }
    for (i = 0; i < n; i++) {
        int32_t s = i - (n >> 1);
        uint32_t j = xs(&r);
        int lx = (int)(sx + ((dx * s) >> 6) - ox) + (int)((j & 3) == 0) - (int)((j & 3) == 1);
        int ly = sy0 + (int)((dy * s) >> 6) - oy + (int)(((j >> 2) & 3) == 0) - (int)(((j >> 2) & 3) == 1);
        int lz = (int)(sz + ((dz * s) >> 6) - oz) + (int)(((j >> 4) & 3) == 0) - (int)(((j >> 4) & 3) == 1);
        bid_t *p;
        if ((unsigned)lx > 15 || (unsigned)ly > 15 || (unsigned)lz > 15) continue;
        p = &out[CIDX(lx, ly, lz)];
        if (*p == B_STONE && (id != B_GRAVEL || !open_below(o, lx, ly, lz))) *p = id;
    }
}

/* a chunk's tries, worked out once (16 chunks, about 10 KB): a section looks at those of the 3 x 3 chunks around it */
#define ORE_TRIES 82
typedef struct { uint64_t seed; int32_t cx, cz; int ok; uint8_t xz[ORE_TRIES], y[ORE_TRIES]; uint32_t vs[ORE_TRIES]; } OreChunk;
static OreChunk ore_cache[16];

static const OreChunk *ore_get(uint64_t seed, int32_t cx, int32_t cz)
{
    OreChunk *e = &ore_cache[(cx & 3) | ((cz & 3) << 2)];
    uint32_t rs;
    int k, t, n = 0;
    if (e->ok && e->seed == seed && e->cx == cx && e->cz == cz) return e;
    rs = gen_hash(seed, cx, 0x0E, cz, SALT_ORE) | 1u;
    for (k = 0; k < 8; k++) for (t = 0; t < ORES[k].tries; t++, n++) {
        int x = rnd(&rs, 16), z = rnd(&rs, 16);
        e->xz[n] = (uint8_t)(x | (z << 4));
        e->y[n] = (uint8_t)(ORES[k].top ? rnd(&rs, ORES[k].top) : rnd(&rs, 16) + rnd(&rs, 16));
        e->vs[n] = xs(&rs);
    }
    e->seed = seed; e->cx = cx; e->cz = cz; e->ok = 1;
    return e;
}

void g6_ores(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    int32_t i, j;
    int oy = sy * 16, k, t, n;
    OreCtx o;
    if (oy > g6_col(seed, cx, cz)->maxh) return;        /* no stone in the section (the column being made) */
    o.seed = seed; o.cx = cx; o.cz = cz; o.sy = sy; o.m[0] = o.m[1] = NULL;
    for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) {
        const OreChunk *e = ore_get(seed, cx + i, cz + j);
        for (n = k = 0; k < 8; k++) {
            const OreKind *ok = &ORES[k];
            int reach = (ok->n >> 3) + 2;
            for (t = 0; t < ok->tries; t++, n++) {
                int x = i * 16 + (e->xz[n] & 15), z = j * 16 + (e->xz[n] >> 4), y = e->y[n];
                if (y + reach < oy || y - reach > oy + 15 || x + reach < 0 || x - reach > 15 || z + reach < 0 || z - reach > 15) continue;
                vein(&o, cx * 16 + x, y, cz * 16 + z, ok->n, e->vs[n], ORE_ID[k], cx * 16, oy, cz * 16, out);
            }
        }
    }
}


/* ---- 1.6.3: terrain 9's ores, shale and fossils ----
 * One table: each kind's lowest, best and highest height, tries a chunk and vein size. A try's height is the sum of
 * two halves (low to best, best to high), so most land near the best height. Iron and emeralds up high need the
 * column's own high ground. Veins replace plain stone only (today's vein()), then stone and its ores turn to shale
 * from 0 down, mixed with stone up to 8. */
typedef struct { bid_t id; int16_t lo, best, hi; uint8_t tries, n, high; } Ore9;
static const Ore9 ORES9[] = {
    { B_DIRT,         0,  80, 160, 20, 28, 0 }, { B_GRAVEL,    -64,  48, 160, 10, 28, 0 },
    { B_GRANITE,      0,  48,  96, 10, 33, 0 }, { B_DIORITE,     0,  48,  96, 10, 33, 0 },
    { B_ANDESITE,     0,  48,  96, 10, 33, 0 }, { B_TUFF,      -90, -45,   0,  6, 33, 0 },
    { B_COAL_ORE,     0,  88, 190, 30, 22, 0 }, { B_COPPER_ORE, -24,  40, 104, 10, 10, 0 },
    { B_IRON_ORE,   -80,   0,  80, 26,  8, 0 }, { B_IRON_ORE,  112, 176, 240, 10,  8, 112 },
    { B_GOLD_ORE,   -80, -28,  24,  4,  8, 0 }, { B_LAPIS_ORE,  -72, -16,  40,  4,  6, 0 },
    { B_REDSTONE_ORE, -92, -60, 0, 20,  7, 0 }, { B_DIAMOND_ORE, -92, -72, -8, 4,  7, 0 },
    { B_EMERALD_ORE, 88, 164, 240,  3,  2, 100 },
};
/* 1.9.8: terrain 12's: the blueprint's depths. Ruby and tungsten lie only in the shale, tungsten above the diamonds it
 * leads to; emeralds only under Mountain Peaks (high 1); and a few small veins of copper just under the grass (high 2:
 * their heights count down from the ground) */
static const Ore9 ORES12[] = {
    { B_DIRT,         0,  92, 180, 20, 28, 0 }, { B_GRAVEL,    -64,  56, 180, 10, 28, 0 },
    { B_GRANITE,      0,  56, 120, 10, 33, 0 }, { B_DIORITE,     0,  56, 120, 10, 33, 0 },
    { B_ANDESITE,     0,  56, 120, 10, 33, 0 }, { B_TUFF,      -90, -45,   0,  6, 33, 0 },
    { B_COAL_ORE,     0,  88, 190, 30, 22, 0 }, { B_COPPER_ORE, -24,  48, 120, 12, 10, 0 },
    { B_IRON_ORE,   -80,   0,  80, 26,  8, 0 }, { B_IRON_ORE,  112, 176, 240, 10,  8, 124 },
    { B_GOLD_ORE,   -80, -28,  24,  4,  8, 0 }, { B_LAPIS_ORE,  -72, -16,  40,  4,  6, 0 },
    { B_REDSTONE_ORE, -92, -60, 0, 18,  7, 0 }, { B_DIAMOND_ORE, -92, -72, -16, 4,  7, 0 },
    { B_EMERALD_ORE, 88, 164, 240,  6,  2, 1 }, { B_RUBY_ORE,  -92, -68, -24,  3,  5, 0 },
    { B_TUNGSTEN_ORE, -92, -56, -32, 7, 6, 0 }, { B_COPPER_ORE, -10,  -6,  -4,  1,  5, 2 },
};
#define ORE9_N ((int)(sizeof(ORES9) / sizeof(ORES9[0])))
#define ORE12_N ((int)(sizeof(ORES12) / sizeof(ORES12[0])))
#define ORE9_TRIES 191
typedef struct { uint64_t seed; int32_t cx, cz; int ok; uint8_t xz[ORE9_TRIES]; int16_t y[ORE9_TRIES]; uint32_t vs[ORE9_TRIES]; } Ore9Chunk;
static Ore9Chunk ore9_cache[16];

static const Ore9Chunk *ore9_get(uint64_t seed, int32_t cx, int32_t cz)
{
    Ore9Chunk *e = &ore9_cache[(cx & 3) | ((cz & 3) << 2)];
    uint32_t rs;
    const Ore9 *tab = G12 ? ORES12 : ORES9;
    int k, t, n = 0, kinds = G12 ? ORE12_N : ORE9_N, ok = 1 + G12;
    if (e->ok == ok && e->seed == seed && e->cx == cx && e->cz == cz) return e;
    rs = gen_hash(seed, cx, 0x0E, cz, SALT_ORE + 9) | 1u;
    for (k = 0; k < kinds; k++) for (t = 0; t < tab[k].tries; t++, n++) {
        const Ore9 *o = &tab[k];
        e->xz[n] = (uint8_t)(rnd(&rs, 16) | (rnd(&rs, 16) << 4));
        if (G12) {                                      /* 1.9.8: most of all at the best height, fewer and fewer up to the ends */
            int up = rnd(&rs, (uint32_t)(o->hi - o->lo + 1)) >= o->best - o->lo, w = up ? o->hi - o->best + 1 : o->best - o->lo + 1;
            int a = rnd(&rs, (uint32_t)w), b = rnd(&rs, (uint32_t)w);
            if (b < a) a = b;
            e->y[n] = (int16_t)(up ? o->best + a : o->best - a);
        } else e->y[n] = (int16_t)(o->lo + rnd(&rs, (uint32_t)(o->best - o->lo + 1)) + rnd(&rs, (uint32_t)(o->hi - o->best + 1)));
        if (o->high == 2) e->y[n] = (int16_t)(e->y[n] + g6_surface(seed, cx * 16 + (e->xz[n] & 15), cz * 16 + (e->xz[n] >> 4)));
        e->vs[n] = xs(&rs);
    }
    e->seed = seed; e->cx = cx; e->cz = cz; e->ok = ok;
    return e;
}

/* stone becomes shale from 0 down, and by turns up to 8 */
static int shale_cell(uint64_t seed, int32_t x, int y, int32_t z)
{
    return y < 0 || (y < 8 && (int)(gen_hash(seed, x, y, z, SALT_ORE + 10) % 9u) < 8 - y);
}

/* a fossil: now and then deep under deserts and swamps, a spine with ribs, wholly inside its chunk */
static void fossil(uint64_t seed, const G6Col *col, int oy, bid_t out[SEC_CELLS])
{
    uint32_t r = gen_hash(seed, col->cx, 0x0F, col->cz, SALT_FOSSIL) | 1u;
    int b = col->biome[8][8], len, x0, z0, y0, along, i, k;
    if ((BASE(b) != BIOME_DESERT && BASE(b) != BIOME_SWAMP) || rnd(&r, 12)) return;
    len = 6 + rnd(&r, 5); along = rnd(&r, 2);
    x0 = along ? 3 + rnd(&r, 16 - len - 5) : 4 + rnd(&r, 8);
    z0 = along ? 4 + rnd(&r, 8) : 3 + rnd(&r, 16 - len - 5);
    y0 = -60 + rnd(&r, 40);
    if (y0 + 1 < oy || y0 - 2 > oy + 15) return;
    for (i = 0; i < len; i++) for (k = -2; k <= 2; k++) {
        static const int8_t LO[5] = { -2, 0, 0, 0, -2 }, HI[5] = { 0, 1, 0, 1, 0 };   /* a rib: up beside the spine, down past it */
        int y;
        if (k && (i & 1)) continue;                     /* ribs on every other bone of the spine */
        for (y = LO[k + 2]; y <= HI[k + 2]; y++) {
            int x = along ? x0 + i : x0 + k, z = along ? z0 + k : z0 + i, wy = y0 + y, ly = wy - oy;
            bid_t *p;
            uint32_t h;
            if (ly < 0 || ly > 15) continue;
            p = &out[CIDX(x, ly, z)];
            if (!BLOCKS[*p].solid || BLOCKS[*p].liquid || *p == B_BEDROCK) continue;
            h = gen_hash(seed, col->cx * 16 + x, wy, col->cz * 16 + z, SALT_FOSSIL + 1);
            *p = h % 8 ? (bid_t)B_BONE_BLOCK : wy < -40 ? (bid_t)B_SHALE_DIAMOND_ORE : (bid_t)B_SHALE_COAL_ORE;
        }
    }
}

void g9_ground(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    const G6Col *col = g6_col(seed, cx, cz);
    int32_t i, j;
    const Ore9 *tab = G12 ? ORES12 : ORES9;
    int oy = sy * 16, k, t, n, x, y, z, kinds = G12 ? ORE12_N : ORE9_N, peaks;
    OreCtx o;
    if (oy > col->maxh) return;                         /* no stone in the section */
    peaks = land_home(col->biome[8][8]) == LAND_STONY_PEAKS || land_home(col->biome[2][2]) == LAND_STONY_PEAKS || land_home(col->biome[13][13]) == LAND_STONY_PEAKS;
    o.seed = seed; o.cx = cx; o.cz = cz; o.sy = sy; o.m[0] = o.m[1] = NULL;
    for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) {
        const Ore9Chunk *e = ore9_get(seed, cx + i, cz + j);
        for (n = k = 0; k < kinds; k++) {
            const Ore9 *ok = &tab[k];
            int reach = (ok->n >> 3) + 2;
            for (t = 0; t < ok->tries; t++, n++) {
                int vx = i * 16 + (e->xz[n] & 15), vz = j * 16 + (e->xz[n] >> 4), vy = e->y[n];
                if (ok->high == 1 ? !peaks : col->maxh < ok->high) continue;   /* this column's own ground decides */
                if (vy + reach < oy || vy - reach > oy + 15 || vx + reach < 0 || vx - reach > 15 || vz + reach < 0 || vz - reach > 15) continue;
                vein(&o, cx * 16 + vx, vy, cz * 16 + vz, ok->n, e->vs[n], ok->id, cx * 16, oy, cz * 16, out);
            }
        }
    }
    if (GKEY >= 2) {                                    /* 1.7.3: terrain 10's badlands hold gold well up, under the clay */
        int bl = col->biome[8][8];
        if (bl == LAND_BADLANDS || bl == LAND_WOODED_BADLANDS || bl == LAND_ERODED_BADLANDS) {
            uint32_t rs = gen_hash(seed, cx, 0x10, cz, SALT_ORE + 11) | 1u;
            for (t = 0; t < 20; t++) {
                int vx = rnd(&rs, 16), vz = rnd(&rs, 16), vy = SEA6 - 31 + rnd(&rs, 49);
                uint32_t vs = xs(&rs);
                if (vy + 3 < oy || vy - 3 > oy + 15) continue;
                vein(&o, cx * 16 + vx, vy, cz * 16 + vz, 8, vs, B_GOLD_ORE, cx * 16, oy, cz * 16, out);
            }
        }
    }
    if (oy < 8) for (y = 0; y < 16; y++) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        bid_t *p = &out[CIDX(x, y, z)], sh = 0;
        if (oy + y >= 8 || (*p != B_STONE && !(sh = shale_of_ore(*p)))) continue;
        if (!shale_cell(seed, cx * 16 + x, oy + y, cz * 16 + z)) continue;
        *p = *p == B_STONE ? (bid_t)B_DEEPSLATE : sh;
    }
    if (oy < 0) fossil(seed, col, oy, out);
}

/* ---- springs ----
 * As in Beta: a single water source (lava, lower down) set into rock with rock above and below, rock on 3 sides and
 * air on the 4th, so it pours out of a cave wall or a cliff. Each section tries a few cells well inside itself, so
 * its own blocks decide. g6_spring_spots gives those cells, so the game can start new springs flowing once loaded. */
static int rock(bid_t id)
{
    return id == B_STONE || id == B_DIRT || id == B_COAL_ORE || id == B_IRON_ORE || id == B_GOLD_ORE || id == B_DIAMOND_ORE
        || id == B_REDSTONE_ORE || id == B_LAPIS_ORE || id == B_SANDSTONE || id == B_CLAY
        || id == B_DEEPSLATE || ore_of_shale(id) || id == B_TUFF || id == B_GRANITE || id == B_DIORITE || id == B_ANDESITE
        || id == B_COPPER_ORE || id == B_EMERALD_ORE || id == B_RUBY_ORE || id == B_TUNGSTEN_ORE;      /* 1.6.3: terrain 9 lays these first (the older ones, after) */
}

#define SPRING_TRIES 16
int g6_spring_spots(uint64_t seed, int32_t cx, int sy, int32_t cz, int32_t xyz[16][3], int lava[16]);
int g6_spring_spots(uint64_t seed, int32_t cx, int sy, int32_t cz, int32_t xyz[16][3], int lava[16])
{
    uint32_t rs = gen_hash(seed, cx, sy, cz, SALT_SPRING) | 1u;
    int n = 0, k, nw = sy <= 5 ? 10 : 0, nl = sy <= 2 ? 6 : 0;   /* water under y 96, lava under y 48 */
    if (G9) nl = sy <= TALL_Y0 / 16 ? 6 : 0;            /* 1.6.3: lava only in the lowest 16 */
    for (k = 0; k < nw + nl; k++) {
        xyz[n][0] = cx * 16 + 1 + rnd(&rs, 14);
        xyz[n][1] = sy * 16 + 1 + rnd(&rs, 14);
        xyz[n][2] = cz * 16 + 1 + rnd(&rs, 14);
        lava[n] = k >= nw;
        n++;
    }
    return n;
}

int g6_springs(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    int32_t s[SPRING_TRIES][3];
    int lv[SPRING_TRIES], n = g6_spring_spots(seed, cx, sy, cz, s, lv), k, lamps = 0;
    for (k = 0; k < n; k++) {
        int x = (int)(s[k][0] - cx * 16), y = s[k][1] - sy * 16, z = (int)(s[k][2] - cz * 16), nr, na;
        if (!rock(out[CIDX(x, y, z)]) || !rock(out[CIDX(x, y + 1, z)]) || !rock(out[CIDX(x, y - 1, z)])) continue;
        nr = rock(out[CIDX(x + 1, y, z)]) + rock(out[CIDX(x - 1, y, z)]) + rock(out[CIDX(x, y, z + 1)]) + rock(out[CIDX(x, y, z - 1)]);
        na = (out[CIDX(x + 1, y, z)] == B_AIR) + (out[CIDX(x - 1, y, z)] == B_AIR) + (out[CIDX(x, y, z + 1)] == B_AIR)
           + (out[CIDX(x, y, z - 1)] == B_AIR);
        if (nr != 3 || na != 1) continue;
        out[CIDX(x, y, z)] = lv[k] ? (bid_t)B_LAVA : (bid_t)B_WATER;
        lamps |= lv[k];
    }
    return lamps;
}

/* ---- dungeons ----
 * As in terrains 4 and 5 (one chunk in eight tries), but under y 56, only where caves open at least 3 of its wall
 * cells (and no more than 24: not lost in a cavern), and never in a lake's box. Worked out once per chunk. */
typedef struct { uint64_t seed; int32_t cx, cz; int ok, has, g9; Dungeon d; } DunEnt;
static DunEnt dun_cache[8];

#define SALT_GEODE  0x6A97u
/* 1.6.3: a chunk's own geode in terrain 9's ground: how many times the usual size (0: none) and its middle in the chunk */
static int geode9_at(uint64_t seed, int32_t cx, int32_t cz, int *gx, int *gy, int *gz)
{
    uint32_t r = gen_hash(seed, cx, 0x0F, cz, SALT_GEODE + 9) | 1u;
    int s;
    if (rnd(&r, 24)) return 0;
    s = rnd(&r, 3) ? 1 : 2 + rnd(&r, 2);
    *gx = 4 + rnd(&r, 8); *gz = 4 + rnd(&r, 8); *gy = -70 + rnd(&r, 110);
    return s;
}

/* 1.9.8: terrain 12's: six kinds (core/place.c draws them), each whole inside its column, so a section asks no neighbours.
 * The same rules: a cave opens the first room's walls a little, no lake and no great cavern near */
static int dun_build12(uint64_t seed, int32_t cx, int32_t cz, uint32_t h, Dungeon *d)
{
    static uint16_t m[256];
    uint32_t h2 = gen_hash(seed, cx, 0x0D07, cz, SALT_DUN);
    const Lake *lk[4];
    int32_t x, y, z, x0, z0, x1, z1, box[6];
    int i, open = 0, n, w, dd, roll = (int)((h2 >> 16) % 100u);
    memset(d, 0, sizeof(*d));
    d->style = roll < 25 ? DUN_ROOM : roll < 41 ? DUN_FLOODED : roll < 57 ? DUN_FALLEN : roll < 71 ? DUN_LIBRARY : roll < 85 ? DUN_CELL : DUN_DOUBLE;
    d->turn = (int)(h2 & 3);
    w = DUN_SIZE[d->style][d->turn & 1]; dd = DUN_SIZE[d->style][!(d->turn & 1)];
    d->b[0] = cx * 16 + (int32_t)((h >> 4 & 0xFFu) * (uint32_t)(17 - w) >> 8);
    d->b[2] = cz * 16 + (int32_t)((h >> 12 & 0xFFu) * (uint32_t)(17 - dd) >> 8);
    d->y = -76 + (int32_t)((h2 >> 4) % 120u);
    if (d->style == DUN_DOUBLE && d->y < -70) d->y += 8;
    y = d->y;
    dungeon_lay(d, h2);
    d->land = g6_biome(seed, d->x, d->z);
    if (g6_surface(seed, d->x, d->z) < d->b[4] + 6 || g6_surface(seed, d->b[0], d->b[2]) < d->b[4] + 4 || g6_surface(seed, d->b[3], d->b[5]) < d->b[4] + 4) return 0;
    for (i = 0; i < 6; i++) box[i] = d->b[i];
    if (cavern_meets(seed, box, 2)) return 0;
    for (i = 0; i < 9; i++) {                           /* nor in a geode's hollow */
        int gx, gy, gz, R = 5 * geode9_at(seed, cx + i % 3 - 1, cz + i / 3 - 1, &gx, &gy, &gz);
        if (!R) continue;
        gx += (int)(cx + i % 3 - 1) * 16; gz += (int)(cz + i / 3 - 1) * 16;
        if (gx + R >= d->b[0] && gx - R <= d->b[3] && gy + R >= d->b[1] && gy - R <= d->b[4] && gz + R >= d->b[2] && gz - R <= d->b[5]) return 0;
    }
    n = lakes_near(seed, cx, cz, lk);
    for (i = 0; i < n; i++)
        if (d->b[3] >= lk[i]->x0 && d->b[0] <= lk[i]->x0 + 15 && d->b[5] >= lk[i]->z0 && d->b[2] <= lk[i]->z0 + 15
            && d->b[4] >= lk[i]->y0 && d->b[1] <= lk[i]->y0 + 7) return 0;
    x0 = d->b[0]; z0 = d->b[2]; x1 = d->b[3]; z1 = d->b[5];
    n = d->style == DUN_CELL ? 5 : d->style == DUN_DOUBLE ? 7 : 0;   /* only the room you should come in by counts: its rows 0 to n */
    if (n) switch (d->turn) {
    case 0: z1 = z0 + n; break;
    case 1: x0 = x1 - n; break;
    case 2: z0 = z1 - n; break;
    default: x1 = x0 + n; break;
    }
    worm_region(seed, x0, y - 1, z0, m);
    for (; y <= d->b[1] + 20 && y < d->b[4] - (d->style == DUN_FALLEN ? 2 : 0); y++) for (z = z0; z <= z1; z++) for (x = x0; x <= x1; x++) {
        if (x != x0 && x != x1 && z != z0 && z != z1) continue;
        open += m[((y - (d->b[4] - (d->style == DUN_FALLEN ? 6 : 4)) + 1) << 4) | (z - z0)] >> (x - x0) & 1;
    }
    if (open < 3 || open > 28) return 0;
    d->kind = (h >> 22) % 5 < 2 ? MOB_SKELETON : MOB_ZOMBIE;
    if (d->style == DUN_FLOODED) d->kind = MOB_ZOMBIE;  /* no arrows while you swim */
    return 1;
}

static int dun_build(uint64_t seed, int32_t cx, int32_t cz, uint32_t h, Dungeon *d)
{
    static uint16_t m[256];
    uint32_t h2 = gen_hash(seed, cx, 0x0D07, cz, SALT_DUN);
    const Lake *lk[4];
    int32_t x, y, z, x0, z0;
    int i, open = 0, n;
    d->x = cx * 16 + 3 + (int32_t)((h >> 4) % 10);
    d->z = cz * 16 + 3 + (int32_t)((h >> 8) % 10);
    d->y = G9 ? -76 + (int32_t)((h >> 12) % 120) : 12 + (int32_t)((h >> 12) % 40);   /* its roof (y + 4) at most 55; 1.6.3: -76 to 43 */
    d->hx = 3 + (int)((h >> 20) & 1);
    d->hz = 3 + (int)((h >> 21) & 1);
    if (g6_surface(seed, d->x, d->z) < d->y + 10) return 0;
    if (G9) {                                           /* 1.6.3: never in a great cavern */
        int32_t b[6];
        b[0] = d->x - d->hx; b[1] = d->y - 1; b[2] = d->z - d->hz; b[3] = d->x + d->hx; b[4] = d->y + 4; b[5] = d->z + d->hz;
        if (cavern_meets(seed, b, 2)) return 0;
    }
    n = lakes_near(seed, cx, cz, lk);
    for (i = 0; i < n; i++)
        if (d->x + d->hx >= lk[i]->x0 && d->x - d->hx <= lk[i]->x0 + 15 && d->z + d->hz >= lk[i]->z0
            && d->z - d->hz <= lk[i]->z0 + 15 && d->y + 4 >= lk[i]->y0 && d->y - 1 <= lk[i]->y0 + 7) return 0;
    x0 = d->x - 8; z0 = d->z - 8;
    worm_region(seed, x0, d->y - 2, z0, m);
    for (y = d->y; y <= d->y + 3; y++) for (z = d->z - d->hz; z <= d->z + d->hz; z++) for (x = d->x - d->hx; x <= d->x + d->hx; x++) {
        if (x != d->x - d->hx && x != d->x + d->hx && z != d->z - d->hz && z != d->z + d->hz) continue;
        open += m[((y - d->y + 2) << 4) | (z - z0)] >> (x - x0) & 1;
    }
    if (open < 3 || open > 24) return 0;
    d->kind = (h >> 22) % 4 == 0 ? MOB_SKELETON : (h >> 22) % 4 == 1 ? (G9 ? MOB_SKELETON : MOB_SPIDER) : MOB_ZOMBIE;   /* half zombies;
                                                         * 1.6.3: no spider rooms in new land, since our spiders are harmless */
    d->nchest = 1 + (int)((h2 >> 3) & 1);
    for (i = 0; i < d->nchest; i++) {                   /* against a wall, never on the spawner */
        uint32_t r = h2 >> (6 + i * 10);
        int side = (int)(r & 3), along = (int)((r >> 2) % 5) - 2;
        int32_t *c = d->chest[i];
        c[1] = d->y;
        if (side < 2) { c[0] = d->x + (side ? d->hx - 1 : -(d->hx - 1)); c[2] = d->z + along; }
        else          { c[2] = d->z + (side == 3 ? d->hz - 1 : -(d->hz - 1)); c[0] = d->x + along; }
        if (i == 1 && c[0] == d->chest[0][0] && c[2] == d->chest[0][2]) d->nchest = 1;
    }
    return 1;
}

int g6_dungeon(uint64_t seed, int32_t cx, int32_t cz, Dungeon *d)
{
    uint32_t h = gen_hash(seed, cx, 0x0D06, cz, SALT_DUN);
    DunEnt *e;
    if (h % 8 != 0) return 0;
    e = &dun_cache[(cx & 1) | ((cz & 3) << 1)];
    if (!e->ok || e->seed != seed || e->cx != cx || e->cz != cz || e->g9 != GKEY) {
        e->ok = 0;
        e->has = G12 ? dun_build12(seed, cx, cz, h, &e->d) : dun_build(seed, cx, cz, h, &e->d);
        e->seed = seed; e->cx = cx; e->cz = cz; e->ok = 1; e->g9 = GKEY;
    }
    if (e->has) *d = e->d;
    return e->has;
}

/* ---- the Nether ----
 * Now and then a patch of fire burning on netherrack, and a few mushrooms in the shade of an overhang, away from
 * lava. Only cells whose ground is inside the section, so nothing floats and each section decides alone. */
void g6_nether(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    uint32_t h = gen_hash(seed, cx, sy, cz, SALT_NETHER), rs = h | 1u;
    int k, t;
    if (h % 5 == 0) for (k = 1 + rnd(&rs, 2); k > 0; k--) {   /* fire patches */
        int px = rnd(&rs, 16), py = 1 + rnd(&rs, 15), pz = rnd(&rs, 16);
        for (t = 0; t < 24; t++) {
            int x = px + rnd(&rs, 7) - 3, y = py + rnd(&rs, 5) - 2, z = pz + rnd(&rs, 7) - 3;
            if ((unsigned)x > 15 || y < 1 || y > 15 || (unsigned)z > 15) continue;
            if (out[CIDX(x, y, z)] == B_AIR && out[CIDX(x, y - 1, z)] == B_NETHERRACK) out[CIDX(x, y, z)] = B_FIRE;
        }
    }
    if ((h >> 8) % 4 == 0) {                            /* a few mushrooms */
        bid_t mush = (h >> 16) & 1 ? (bid_t)B_BROWN_MUSHROOM : (bid_t)B_RED_MUSHROOM;
        int px = rnd(&rs, 16), py = 1 + rnd(&rs, 13), pz = rnd(&rs, 16);
        for (t = 0; t < 16; t++) {
            int x = px + rnd(&rs, 7) - 3, y = py + rnd(&rs, 5) - 2, z = pz + rnd(&rs, 7) - 3, u, shade = 0;
            bid_t g;
            if ((unsigned)x > 15 || y < 1 || y > 15 || (unsigned)z > 15 || out[CIDX(x, y, z)] != B_AIR) continue;
            g = out[CIDX(x, y - 1, z)];
            if (g != B_NETHERRACK && g != B_SOUL_SAND) continue;
            if ((x > 0 && BLOCKS[out[CIDX(x - 1, y, z)]].liquid) || (x < 15 && BLOCKS[out[CIDX(x + 1, y, z)]].liquid)
                || (z > 0 && BLOCKS[out[CIDX(x, y, z - 1)]].liquid) || (z < 15 && BLOCKS[out[CIDX(x, y, z + 1)]].liquid)) continue;
            for (u = y + 1; u < 16 && u <= y + 6; u++) if (BLOCKS[out[CIDX(x, u, z)]].opaque) { shade = 1; break; }
            if (shade) out[CIDX(x, y, z)] = mush;
        }
    }
}

/* ---- 1.3: terrain 7, what it adds to terrain 6 (gen_section calls it after gen6_section, before dungeons) ----
 * Blobs of granite, diorite and andesite through the stone, tuff deep down, copper veins, emeralds under high ground,
 * nitre crusting cave walls and, now and then, a small amethyst geode in a shell of calcite. Everything replaces
 * stone only (a geode, any solid rock), so terrain 6's caves, water, ores and springs stay where they were. */
#define SALT_G7     0x6A79u
#define SALT_NITRE  0x6A83u
static const OreKind ORES7[7] = {
    { 10, 33, 80 }, { 10, 33, 80 }, { 10, 33, 80 }, { 4, 33, 20 },   /* granite, diorite, andesite, tuff */
    { 10, 10, 96 }, { 3, 2, 32 },                                     /* copper, emerald (high ground only) */
    { 0, 0, 0 } };
static const bid_t ORE7_ID[6] = { B_GRANITE, B_DIORITE, B_ANDESITE, B_TUFF, B_COPPER_ORE, B_EMERALD_ORE };
#define ORE7_TRIES 47
typedef struct { uint64_t seed; int32_t cx, cz; int ok; uint8_t xz[ORE7_TRIES], y[ORE7_TRIES]; uint32_t vs[ORE7_TRIES]; } Ore7Chunk;
static Ore7Chunk ore7_cache[16];

static const Ore7Chunk *ore7_get(uint64_t seed, int32_t cx, int32_t cz)
{
    Ore7Chunk *e = &ore7_cache[(cx & 3) | ((cz & 3) << 2)];
    uint32_t rs;
    int k, t, n = 0;
    if (e->ok && e->seed == seed && e->cx == cx && e->cz == cz) return e;
    rs = gen_hash(seed, cx, 0x0E, cz, SALT_G7) | 1u;
    for (k = 0; k < 6; k++) for (t = 0; t < ORES7[k].tries; t++, n++) {
        e->xz[n] = (uint8_t)(rnd(&rs, 16) | (rnd(&rs, 16) << 4));
        e->y[n] = (uint8_t)rnd(&rs, ORES7[k].top);
        e->vs[n] = xs(&rs);
    }
    e->seed = seed; e->cx = cx; e->cz = cz; e->ok = 1;
    return e;
}

/* a geode's middle in this chunk, if it has one: about one chunk in 24, wholly inside the chunk, y 8 to 39 */
static int geode_at(uint64_t seed, int32_t cx, int32_t cz, int *gx, int *gy, int *gz)
{
    uint32_t r = gen_hash(seed, cx, 0x0F, cz, SALT_GEODE) | 1u;
    if (rnd(&r, 24)) return 0;
    *gx = 5 + rnd(&r, 6); *gz = 5 + rnd(&r, 6); *gy = 8 + rnd(&r, 32);
    return 1;
}
#define GEODE_AIR 9                                     /* squared distances: hollow inside, amethyst, then calcite */
#define GEODE_AMETHYST 16
#define GEODE_CALCITE 25
static int geode_budding(uint64_t seed, int32_t x, int y, int32_t z) { return (gen_hash(seed, x, y, z, SALT_GEODE + 1) & 7) == 0; }

/* 1.6.3: terrain 9's geodes: as many, from -70 to 40, and 1 in 3 two or three times as wide, so a geode may reach into
 * the chunks around it (its middle stays in its own) */
static int geodes9(uint64_t seed, int32_t cx, int oy, int32_t cz, bid_t out[SEC_CELLS])
{
    int i, j, lamps = 0;
    for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) {
        int s, gx, gy, gz, x, y, z, R, x0, x1, z0, z1, y0, y1;
        if (!(s = geode9_at(seed, cx + i, cz + j, &gx, &gy, &gz))) continue;
        gx += i * 16; gz += j * 16;
        R = 5 * s;
        if (gy + R < oy || gy - R > oy + 15 || gx + R < 0 || gx - R > 15 || gz + R < 0 || gz - R > 15) continue;
        {   /* never into a great cavern (its hollow would let the cavern's water out) */
            int32_t b[6];
            b[0] = cx * 16 + gx - R; b[3] = cx * 16 + gx + R; b[1] = gy - R; b[4] = gy + R; b[2] = cz * 16 + gz - R; b[5] = cz * 16 + gz + R;
            if (cavern_meets(seed, b, 2)) continue;
        }
        x0 = gx - R < 0 ? 0 : gx - R; x1 = gx + R > 15 ? 15 : gx + R;
        z0 = gz - R < 0 ? 0 : gz - R; z1 = gz + R > 15 ? 15 : gz + R;
        y0 = gy - R - oy < 0 ? 0 : gy - R - oy; y1 = gy + R - oy > 15 ? 15 : gy + R - oy;
        for (y = y0; y <= y1; y++) for (z = z0; z <= z1; z++) for (x = x0; x <= x1; x++) {
            int wy = oy + y, d = (x - gx) * (x - gx) + (wy - gy) * (wy - gy) + (z - gz) * (z - gz), ss = s * s;
            bid_t *p = &out[CIDX(x, y, z)], was = *p;
            if (d > GEODE_CALCITE * ss || !BLOCKS[was].solid || BLOCKS[was].liquid || was == B_BEDROCK) continue;
            if (d > GEODE_AMETHYST * ss) *p = B_CALCITE;
            else if (d > GEODE_AIR * ss) *p = geode_budding(seed, cx * 16 + x, wy, cz * 16 + z) ? B_BUDDING_AMETHYST : B_AMETHYST_BLOCK;
            else {
                int db = (x - gx) * (x - gx) + (wy - 1 - gy) * (wy - 1 - gy) + (z - gz) * (z - gz);
                *p = B_AIR;
                if (db > GEODE_AIR * ss && db <= GEODE_AMETHYST * ss && geode_budding(seed, cx * 16 + x, wy - 1, cz * 16 + z)) {
                    *p = B_AMETHYST_CLUSTER;
                    lamps = 1;
                }
            }
        }
    }
    return lamps;
}

int g7_extras(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    const G6Col *col = g6_col(seed, cx, cz);
    int32_t i, j;
    int oy = sy * 16, k, t, n, x, y, z, lamps = 0, high = col->maxh >= 88, gx, gy, gz, g9 = G9;
    OreCtx o;
    if (oy <= col->maxh) {
        o.seed = seed; o.cx = cx; o.cz = cz; o.sy = sy; o.m[0] = o.m[1] = NULL;
        if (!g9) for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) {   /* 1.6.3: terrain 9 lays these with its other ores */
            const Ore7Chunk *e = ore7_get(seed, cx + i, cz + j);
            for (n = k = 0; k < 6; k++) {
                const OreKind *ok = &ORES7[k];
                int reach = (ok->n >> 3) + 2;
                for (t = 0; t < ok->tries; t++, n++) {
                    int vx = i * 16 + (e->xz[n] & 15), vz = j * 16 + (e->xz[n] >> 4), vy = e->y[n];
                    if (k == 5 && !high) continue;      /* emeralds: this column's own ground decides (asking the columns
                                                         * around would push this one out of the column cache) */
                    if (vy + reach < oy || vy - reach > oy + 15 || vx + reach < 0 || vx - reach > 15 || vz + reach < 0 || vz - reach > 15) continue;
                    vein(&o, cx * 16 + vx, vy, cz * 16 + vz, ok->n, e->vs[n], ORE7_ID[k], cx * 16, oy, cz * 16, out);
                }
            }
        }
        /* nitre: in patches (about one 4 x 4 x 4 cube in 20), on stone that touches the open air of a cave, under y 64.
         * 1.3.1: the cubes line up with the section, so each cube's chance is asked once and the 19 in 20 that miss
         * are skipped whole (the same cells as asking cell by cell) */
        if (oy < 64) for (y = 0; y < 16; y++) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
            int32_t wx = cx * 16 + x, wz = cz * 16 + z;
            int wy = oy + y;
            bid_t *p = &out[CIDX(x, y, z)];
            if (!(x & 3)) {                             /* the start of a row of 4 in one cube */
                static uint8_t hit[64];                 /* each cube's answer, asked at its first row */
                int ci = (y >> 2) << 4 | (z >> 2) << 2 | x >> 2;
                if (!((y & 3) | (z & 3))) hit[ci] = !(gen_hash(seed, wx >> 2, wy >> 2, wz >> 2, SALT_NITRE) % 20u);
                if (!hit[ci]) { x += 3; continue; }
            }
            if ((*p != B_STONE && *p != B_DEEPSLATE) || wy >= 64 || wy < (g9 ? TALL_Y0 + 6 : 4)) continue;
            if (!((x > 0 && out[CIDX(x - 1, y, z)] == B_AIR) || (x < 15 && out[CIDX(x + 1, y, z)] == B_AIR)
                  || (z > 0 && out[CIDX(x, y, z - 1)] == B_AIR) || (z < 15 && out[CIDX(x, y, z + 1)] == B_AIR)
                  || (y > 0 && out[CIDX(x, y - 1, z)] == B_AIR) || (y < 15 && out[CIDX(x, y + 1, z)] == B_AIR))) continue;
            if (gen_hash(seed, wx, wy, wz, SALT_NITRE + 1) & 1) *p = *p == B_DEEPSLATE ? (bid_t)B_SHALE_NITRE_ORE : (bid_t)B_NITRE_ORE;
        }
    }
    if (g9) return lamps | geodes9(seed, cx, oy, cz, out);
    /* a geode wholly inside this chunk: hollow, lined with amethyst (some of it budding, with a cluster on top), in calcite */
    if (geode_at(seed, cx, cz, &gx, &gy, &gz) && gy + 5 >= oy && gy - 5 <= oy + 15)
        for (y = 0; y < 16; y++) for (z = gz - 5; z <= gz + 5; z++) for (x = gx - 5; x <= gx + 5; x++) {
            int wy = oy + y, d = (x - gx) * (x - gx) + (wy - gy) * (wy - gy) + (z - gz) * (z - gz);
            bid_t *p = &out[CIDX(x, y, z)], was = *p;
            if (d > GEODE_CALCITE || !BLOCKS[was].solid || BLOCKS[was].liquid || was == B_BEDROCK) continue;
            if (d > GEODE_AMETHYST) *p = B_CALCITE;
            else if (d > GEODE_AIR) *p = geode_budding(seed, cx * 16 + x, wy, cz * 16 + z) ? B_BUDDING_AMETHYST : B_AMETHYST_BLOCK;
            else {
                int db = (x - gx) * (x - gx) + (wy - 1 - gy) * (wy - 1 - gy) + (z - gz) * (z - gz);   /* the cell under it */
                *p = B_AIR;
                if (db > GEODE_AIR && db <= GEODE_AMETHYST && geode_budding(seed, cx * 16 + x, wy - 1, cz * 16 + z)) {
                    *p = B_AMETHYST_CLUSTER;
                    lamps = 1;
                }
            }
        }
    return lamps;
}
