/* Terrain generator. A pure function of (seed, position), so load order cannot matter.
 * Changing any output here means GEN_VERSION must go up. SPDX-License-Identifier: MIT */
#include "core.h"
#include "gen6.h"
#include <string.h>

static uint32_t hash3(uint64_t seed, int32_t x, int32_t y, int32_t z, uint32_t salt)
{
    uint32_t h = (uint32_t)seed ^ salt;
    h = (h ^ (uint32_t)x) * 0x9E3779B1u;  h ^= h >> 15;
    h = (h ^ (uint32_t)y ^ (uint32_t)(seed >> 32)) * 0x85EBCA6Bu;  h ^= h >> 13;
    h = (h ^ (uint32_t)z) * 0xC2B2AE35u;  h ^= h >> 16;
    return h;
}

uint32_t gen_hash(uint64_t seed, int32_t x, int32_t y, int32_t z, uint32_t salt) { return hash3(seed, x, y, z, salt); }

/* 0.9.1: o % d == r with no divide, for odd d and r < d. The DSi's ARM9 has no divide instruction, so each % was a
 * call into a slow software divide (most of the DSi's terrain time). o - r is a multiple of d exactly when
 * (o - r) times d's inverse mod 2^32 is at most (2^32 - 1) / d. The inverse is Newton's steps on d (3 right bits,
 * then 6, 12, 24, 48), written as a constant expression so it is worked out when the game is built. */
#define NEWTON_(d, x) ((x) * (2u - (uint32_t)(d) * (x)))
#define INV_ODD(d) NEWTON_(d, NEWTON_(d, NEWTON_(d, NEWTON_(d, (uint32_t)(d)))))
static inline int mod_is_(uint32_t o, uint32_t r, uint32_t inv, uint32_t most) { return o >= r && (o - r) * inv <= most; }
#define mod_is(o, d, r) mod_is_((o), (r), INV_ODD(d), 0xFFFFFFFFu / (uint32_t)(d))

/* 0.9.1: the ore a 2 x 2 x 2 draw gives (the same for both rows of the pair: the depth limits are even), worked out
 * once per pair instead of once per block */
static bid_t ore_pick(uint32_t o, int wy, int v3)
{
    if (mod_is(o, 71, 0)) return B_COAL_ORE;
    if (wy < 64 && mod_is(o, 113, 1)) return B_IRON_ORE;
    if (wy < 32 && mod_is(o, 331, 2)) return B_GOLD_ORE;
    if (wy < 16 && mod_is(o, 761, 3)) return B_DIAMOND_ORE;
    if (v3 && wy < 32 && mod_is(o, 401, 4)) return B_LAPIS_ORE;
    if (v3 && wy < 16 && mod_is(o, 127, 5)) return B_REDSTONE_ORE;
    return B_STONE;
}

/* smoothstep on 0..256 */
static int32_t smooth(int32_t t) { return (t * t * (768 - 2 * t)) / 65536; }
static int32_t lerp256(int32_t a, int32_t b, int32_t t) { return a + ((b - a) * t) / 256; }

/* 2D value noise, result 0..65535, lattice spacing 2^shift blocks */
static int32_t noise2(uint64_t seed, int32_t x, int32_t z, int shift, uint32_t salt)
{
    int32_t gx = floor_shift(x, shift), gz = floor_shift(z, shift);
    int32_t tx = smooth(((x - gx * (1 << shift)) * 256) >> shift);
    int32_t tz = smooth(((z - gz * (1 << shift)) * 256) >> shift);
    int32_t a = (int32_t)(hash3(seed, gx, 0, gz, salt) & 0xFFFF);
    int32_t b = (int32_t)(hash3(seed, gx + 1, 0, gz, salt) & 0xFFFF);
    int32_t c = (int32_t)(hash3(seed, gx, 0, gz + 1, salt) & 0xFFFF);
    int32_t d = (int32_t)(hash3(seed, gx + 1, 0, gz + 1, salt) & 0xFFFF);
    return lerp256(lerp256(a, b, tx), lerp256(c, d, tx), tz);
}

int gen_height(uint64_t seed, int32_t x, int32_t z)
{
    int32_t base  = noise2(seed, x, z, 7, 11);    /* continents */
    int32_t hills = noise2(seed, x, z, 5, 23);
    int32_t fine  = noise2(seed, x, z, 3, 37);
    int32_t rough = noise2(seed, x, z, 6, 41);    /* how hilly this area is */
    int h = 54 + (int)(base / 2850) + (int)((((hills - 32768) / 256) * (rough / 256)) / 1500)
            + (int)((fine - 32768) / 13000);
    if (h < 8) h = 8;
    if (h > 112) h = 112;
    return h;
}

/* caves: trilinear noise on an 8 x 4 x 8 block lattice */
static int32_t lattice3(uint64_t seed, int32_t gx, int32_t gy, int32_t gz)
{
    return (int32_t)(hash3(seed, gx, gy, gz, 101) & 0xFFFF);
}

static void tree_info(uint64_t seed, int32_t x, int32_t z, int *h, int *trunk)
{
    uint32_t r = hash3(seed, x, 1, z, 202);
    *trunk = 0;
    /* one candidate per 6x6 cell, jittered, so trunks never touch */
    {
        int32_t cx = x >= 0 ? x / 6 : -((-x + 5) / 6), cz = z >= 0 ? z / 6 : -((-z + 5) / 6);
        uint32_t c = hash3(seed, cx, 2, cz, 303);
        if (x != cx * 6 + 1 + (int)(c % 4) || z != cz * 6 + 1 + (int)((c >> 4) % 4)) return;
        if (((c >> 8) % 100) >= 45) return;
        if (noise2(seed, x, z, 6, 77) < 30000) return;   /* open plains */
    }
    *h = gen_height(seed, x, z);
    if (*h <= SEA_LEVEL + 1) return;
    *trunk = 4 + (int)(r % 3);
}

static void put(bid_t out[SEC_CELLS], int x, int y, int z, bid_t id, int only_air)
{
    if (x < 0 || x > 15 || y < 0 || y > 15 || z < 0 || z > 15) return;
    if (only_air && out[CIDX(x, y, z)] != B_AIR) return;
    out[CIDX(x, y, z)] = id;
}

/* version 1 ("classic"): never change its output */
static void gen1_section(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    int32_t ox = cx * 16, oz = cz * 16;
    int oy = sy * 16, x, y, z, i, j, k;
    int32_t cave[5][3][3];
    int tx, tz;

    { int i; for (i = 0; i < SEC_CELLS; i++) out[i] = B_AIR; }
    for (j = 0; j < 5; j++) for (k = 0; k < 3; k++) for (i = 0; i < 3; i++)
        cave[j][k][i] = lattice3(seed, floor_shift(ox, 3) + i, (oy >> 2) + j, floor_shift(oz, 3) + k);

    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        int h = gen_height(seed, ox + x, oz + z);
        int beach = h <= SEA_LEVEL + 1;
        for (y = 0; y < 16; y++) {
            int wy = oy + y;
            bid_t id = B_AIR;
            if (wy == 0) id = B_BEDROCK;
            else if (wy <= h) {
                int i0 = x >> 3, j0 = y >> 2, k0 = z >> 3;
                int fx = (x & 7) * 32, fy = (y & 3) * 64, fz = (z & 7) * 32;
                int32_t n00 = lerp256(cave[j0][k0][i0], cave[j0][k0][i0 + 1], fx);
                int32_t n01 = lerp256(cave[j0][k0 + 1][i0], cave[j0][k0 + 1][i0 + 1], fx);
                int32_t n10 = lerp256(cave[j0 + 1][k0][i0], cave[j0 + 1][k0][i0 + 1], fx);
                int32_t n11 = lerp256(cave[j0 + 1][k0 + 1][i0], cave[j0 + 1][k0 + 1][i0 + 1], fx);
                int32_t n = lerp256(lerp256(n00, n01, fz), lerp256(n10, n11, fz), fy);

                if (wy == h) id = beach ? B_SAND : B_GRASS;
                else if (wy > h - 4) id = beach ? B_SAND : B_DIRT;
                else {
                    uint32_t o = hash3(seed, floor_shift(ox + x, 1), wy >> 1,
                                       floor_shift(oz + z, 1), 404);
                    id = B_STONE;
                    if (o % 71 == 0) id = B_COAL_ORE;
                    else if (wy < 56 && o % 113 == 1) id = B_IRON_ORE;
                }
                /* caves stay below the sea floor so water never hangs over air */
                if (n > 47500 && wy > 2 && (h > SEA_LEVEL + 1 || wy < h - 5)) id = B_AIR;
            } else if (wy <= SEA_LEVEL) id = B_WATER;
            out[CIDX(x, y, z)] = id;
        }
    }

    /* trees: look 2 blocks past each edge so canopies from neighbours appear */
    for (tz = -2; tz < 18; tz++) for (tx = -2; tx < 18; tx++) {
        int h = 0, trunk, top, dy;
        tree_info(seed, ox + tx, oz + tz, &h, &trunk);
        if (!trunk) continue;
        top = h + trunk;
        if (top + 2 < oy || h > oy + 15) continue;
        for (dy = -2; dy <= 1; dy++) {
            int r = dy < 0 ? 2 : 1, a, b;
            for (b = -r; b <= r; b++) for (a = -r; a <= r; a++) {
                if ((a == r || a == -r) && (b == r || b == -r) && (dy >= 0)) continue;
                put(out, tx + a, top + dy - oy, tz + b, B_LEAVES, 1);
            }
        }
        for (dy = 1; dy < trunk; dy++) put(out, tx, h + dy - oy, tz, B_LOG, 0);
        put(out, tx, h - oy, tz, B_DIRT, 0);
    }
}

/* ---- version 2 (0.5): biomes, bigger caves, lava, more ores, plants ----
 * Height is one smooth field; biomes only choose surface blocks and plants, so borders have no cliffs. */

static int mountain_boost(uint64_t seed, int32_t x, int32_t z)
{
    int32_t m = noise2(seed, x, z, 8, 1051) - 38000;
    return m > 0 ? (int)((m * m) / 13500000) : 0;
}

static int gen2_height(uint64_t seed, int32_t x, int32_t z, int *boost)
{
    int32_t base  = noise2(seed, x, z, 7, 1011);
    int32_t hills = noise2(seed, x, z, 5, 1023);
    int32_t fine  = noise2(seed, x, z, 3, 1037);
    int32_t rough = noise2(seed, x, z, 6, 1041);
    int b = mountain_boost(seed, x, z);
    int h = 52 + (int)(base / 2650) + (int)((((hills - 32768) / 256) * (rough / 256)) / 1300)
            + (int)((fine - 32768) / 12000) + b;
    if (boost) *boost = b;
    if (h < 8) h = 8;
    if (h > 116) h = 116;
    return h;
}

static int biome_of(uint64_t seed, int32_t x, int32_t z, int h, int boost)
{
    int32_t t = noise2(seed, x, z, 8, 1061), u = noise2(seed, x, z, 8, 1063);
    if (h < SEA_LEVEL - 4) return BIOME_OCEAN;
    if (boost > 10) return BIOME_MOUNTAINS;
    if (t > 42000 && u < 32000) return BIOME_DESERT;
    if (t < 22000) return BIOME_SNOWY;
    if (u > 34000) return BIOME_FOREST;
    return BIOME_PLAINS;
}

int gen_biome(uint64_t seed, int32_t x, int32_t z)
{
    int b, h = gen2_height(seed, x, z, &b);
    return biome_of(seed, x, z, h, b);
}

/* 0.9.5 */
int gen_biome_at(uint64_t seed, int gen, int32_t x, int32_t z)
{
    if (gen_island(seed) && !IN_NETHER(x)) return BIOME_PLAINS;   /* 1.9.9 */
    if (gen >= 6) { g6_gen = gen; return g6_biome(seed, x, z); }   /* 1.6.3: terrain 9's land differs */
    return gen >= 2 ? gen_biome(seed, x, z) : BIOME_PLAINS;
}

int biome_snowy(int b) { return (land_of(b)->flags & LF_SNOWY) != 0; }     /* 1.7.1: from the land's row */
int biome_dry(int b) { return (land_of(b)->flags & LF_DRY) != 0; }
int biome_wolves(int b) { return (land_of(b)->flags & LF_WOLVES) != 0; }   /* as in Beta: forest and taiga */

int gen_surface(uint64_t seed, int gen, int32_t x, int32_t z)
{
    if (gen >= 6) { g6_gen = gen; return g6_surface(seed, x, z); }
    return gen >= 2 ? gen2_height(seed, x, z, NULL) : gen_height(seed, x, z);
}

/* 1.9.8: gen_surface answers with the sea's floor, which is what spawn points want (never on an iceberg); a map wants this */
int gen_top(uint64_t seed, int gen, int32_t x, int32_t z, int *ice)
{
    int h = gen_surface(seed, gen, x, z), v = 0;
    *ice = 0;
    if (h >= SEA_OF(gen)) return h;
    if (gen >= 12) v = g6_sea_ice(seed, x, z);
    else if (biome_snowy(gen_biome_at(seed, gen, x, z))) v = 1;
    *ice = v > 1 ? 2 : v;
    return SEA_OF(gen) + (v > 3 ? v - 3 : v == 3);
}

enum { TREE_OAK, TREE_BIRCH, TREE_SPRUCE, TREE_BIG };

/* 0.9: big oaks. A trunk of 6 to 9, then 3 or 4 branches out to leaf clusters 2 or 3 blocks off (as in Beta, smaller) */
void big_oak_shape(uint32_t r, BigOak *o)
{
    static const int8_t D[8][2] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 } };
    int i, d0 = (int)((r >> 3) & 7);
    o->trunk = (int8_t)(6 + (r & 3));
    o->n = (int8_t)(4 + ((r >> 2) & 1));
    o->c[0][0] = 0; o->c[0][1] = o->trunk; o->c[0][2] = 0;
    for (i = 1; i < o->n; i++) {
        int d = (d0 + (i - 1) * 3) & 7, len = (d & 1 ? 1 : 2) + (int)((r >> (5 + i)) & 1);
        o->c[i][0] = (int8_t)(D[d][0] * len);
        o->c[i][1] = (int8_t)(o->trunk - 1 - (int)((r >> (10 + 2 * i)) % 3));
        o->c[i][2] = (int8_t)(D[d][1] * len);
    }
}

int big_oak_branch(const BigOak *o, int i, int s, int *x, int *y, int *z)
{
    int ax = o->c[i][0] < 0 ? -o->c[i][0] : o->c[i][0], az = o->c[i][2] < 0 ? -o->c[i][2] : o->c[i][2];
    int steps = ax > az ? ax : az;
    if (i < 1 || i >= o->n || s < 1 || s > steps) return 0;
    *x = o->c[i][0] * s / steps;
    *z = o->c[i][2] * s / steps;
    *y = o->c[i][1] - 2 + (2 * s + steps / 2) / steps;
    return 1;
}

/* a cluster: 3 x 3 under the centre, two rounded 5 x 5 layers, a small cross on top */
int big_oak_leaf(int dx, int dy, int dz)
{
    int ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz;
    if (dy == -1) return ax <= 1 && az <= 1;
    if (dy == 0 || dy == 1) return ax <= 2 && az <= 2 && !(ax == 2 && az == 2);
    if (dy == 2) return ax + az <= 1;
    return 0;
}

/* can a big-oak log go here in the generator? only into air, leaves and plants, never into the ground */
static void put_branch(bid_t out[SEC_CELLS], int x, int y, int z)
{
    bid_t *c;
    if (x < 0 || x > 15 || y < 0 || y > 15 || z < 0 || z > 15) return;
    c = &out[CIDX(x, y, z)];
    if (*c == B_AIR || IS_LEAVES(state_base(*c)) || (BLOCKS[*c].flags & BF_PLANT)) *c = B_LOG;
}

/* version 3 adds birch (some of the forest) and spruce (snowy lands and mountains); version 2 grows oak only */
static void tree2_info(uint64_t seed, int v3, int32_t x, int32_t z, int *h, int *trunk, int *kind)
{
    static const uint8_t CHANCE[BIOME_COUNT] = { 10, 80, 0, 30, 25, 0 };   /* percent of 6x6 cells, by biome */
    int32_t cx = x >= 0 ? x / 6 : -((-x + 5) / 6), cz = z >= 0 ? z / 6 : -((-z + 5) / 6);
    uint32_t c = hash3(seed, cx, 2, cz, 1303);
    int boost, biome;
    *trunk = 0;
    *kind = TREE_OAK;
    if (x != cx * 6 + 1 + (int)(c % 4) || z != cz * 6 + 1 + (int)((c >> 4) % 4)) return;
    *h = gen2_height(seed, x, z, &boost);
    biome = biome_of(seed, x, z, *h, boost);
    if ((int)((c >> 8) % 100) >= CHANCE[biome] || *h <= SEA_LEVEL + 1 || *h > 100) return;
    *trunk = 4 + (int)(hash3(seed, x, 1, z, 1202) % 3);
    if (!v3) return;
    if (biome == BIOME_SNOWY || (biome == BIOME_MOUNTAINS && (c >> 20) % 3 != 0)) {
        *kind = TREE_SPRUCE;
        *trunk += 2;                                     /* spruce stand taller */
    } else if (biome == BIOME_FOREST && (c >> 20) % 5 == 0) {
        *kind = TREE_BIRCH;
        *trunk += 1;
    }
}

/* 0.9: version 5 grows 1 oak in 10 as a big oak, as Beta does */
static void tree5_info(uint64_t seed, int v, int32_t x, int32_t z, int *h, int *trunk, int *kind)
{
    tree2_info(seed, v >= 3, x, z, h, trunk, kind);
    if (v >= 5 && *trunk && *kind == TREE_OAK && hash3(seed, x, 6, z, 1507) % 10 == 0) {
        BigOak o;
        big_oak_shape(hash3(seed, x, 5, z, 1505), &o);
        *kind = TREE_BIG;
        *trunk = o.trunk;
    }
}

/* does any side of x,z sit lower than the sea (so water touches the shore block)? */
static int by_water(uint64_t seed, const int (*hs)[16], int32_t ox, int32_t oz, int x, int z)
{
    static const int8_t D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    int i;
    for (i = 0; i < 4; i++) {
        int nx = x + D[i][0], nz = z + D[i][1];
        int nh = (nx >= 0 && nx < 16 && nz >= 0 && nz < 16) ? hs[nz][nx] : gen2_height(seed, ox + nx, oz + nz, NULL);
        if (nh < SEA_LEVEL) return 1;
    }
    return 0;
}

/* trilinear lattice noise for one section: corners precomputed, then blended per cell */
typedef struct { int sx, sy, sz, nx, ny; int32_t c[5 * 3 * 3]; } Lat;

static void lat_fill(Lat *l, uint64_t seed, int32_t ox, int oy, int32_t oz, int sx, int sy, int sz, uint32_t salt)
{
    int i, j, k, ny = (16 >> sy) + 1, nx = (16 >> sx) + 1, nz = (16 >> sz) + 1;
    l->sx = sx; l->sy = sy; l->sz = sz; l->nx = nx; l->ny = ny;
    for (k = 0; k < nz; k++) for (j = 0; j < ny; j++) for (i = 0; i < nx; i++)
        l->c[(k * ny + j) * nx + i] = (int32_t)(hash3(seed, floor_shift(ox, sx) + i, (oy >> sy) + j, floor_shift(oz, sz) + k, salt) & 0xFFFF);
}

/* 0.7.4: one x,z column of a lattice, blended across x ahead of time, so each cell down the column only
 * blends across y and z. Same sums in the same order as the full blend (lat_at, until 0.9.4), so the same numbers come out. */
typedef struct { int sy, fz; int32_t a[5], b[5]; } LatCol;

static void lat_col(const Lat *l, int x, int z, LatCol *o)
{
    int i = x >> l->sx, k = z >> l->sz, nx = l->nx, ny = l->ny, j;
    int fx = ((x & ((1 << l->sx) - 1)) * 256) >> l->sx;
    const int32_t *c0 = &l->c[k * ny * nx + i], *c1 = c0 + nx * ny;
    o->sy = l->sy;
    o->fz = ((z & ((1 << l->sz) - 1)) * 256) >> l->sz;
    for (j = 0; j < ny; j++) {
        o->a[j] = lerp256(c0[j * nx], c0[j * nx + 1], fx);
        o->b[j] = lerp256(c1[j * nx], c1[j * nx + 1], fx);
    }
}

static inline int lat_fz(const Lat *l, int z) { return ((z & ((1 << l->sz) - 1)) * 256) >> l->sz; }   /* 0.9.4: as lat_col sets fz */

static inline int32_t latc_at(const LatCol *o, int y)   /* 0.9.1: inline: called for nearly every block of the ground */
{
    int j = y >> o->sy, fy = ((y & ((1 << o->sy) - 1)) * 256) >> o->sy;
    return lerp256(lerp256(o->a[j], o->a[j + 1], fy), lerp256(o->b[j], o->b[j + 1], fy), o->fz);
}

/* 0.9.4: one cell of a section's lattice (lat_fill then lat_at, or lat_col then latc_at), from the world position
 * alone: the same corners and the same sums, so the same number comes out without filling the section's lattice */
static int32_t lat_point(uint64_t seed, int32_t x, int y, int32_t z, int sx, int sy, int sz, uint32_t salt)
{
    int32_t gx = floor_shift(x, sx), gy = y >> sy, gz = floor_shift(z, sz), c[8];
    int fx = ((x & ((1 << sx) - 1)) * 256) >> sx, fy = ((y & ((1 << sy) - 1)) * 256) >> sy, fz = ((z & ((1 << sz) - 1)) * 256) >> sz, i;
    for (i = 0; i < 8; i++) c[i] = (int32_t)(hash3(seed, gx + (i & 1), gy + ((i >> 1) & 1), gz + (i >> 2), salt) & 0xFFFF);
    return lerp256(lerp256(lerp256(c[0], c[1], fx), lerp256(c[2], c[3], fx), fy),
                   lerp256(lerp256(c[4], c[5], fx), lerp256(c[6], c[7], fx), fy), fz);
}

/* 0.9.4: does a cave open the dry-land ground block at (x, wy, z)? The same test gen2_section makes, for a cell of
 * the section below (thin snow on the bottom row of a section sits on it) */
static int cave_cut(uint64_t seed, int32_t x, int wy, int32_t z)
{
    int32_t a, b;
    return wy > 4 && (lat_point(seed, x, wy, z, 3, 2, 3, 1101) > 48500
                      || ((a = lat_point(seed, x, wy, z, 4, 3, 4, 1103) - 32768) > -2400 && a < 2400
                          && (b = lat_point(seed, x, wy, z, 4, 3, 4, 1105) - 32768) > -2400 && b < 2400));
}

/* versions 2 and 3. Version 3 only adds (v3 checks): version 2's output must never change */
/* 0.7.4: what every section of a column shares (heights, biomes and the trees that can reach it) is worked
 * out once per column, not once per section. The output is the same; only the time changes. */
typedef struct { int16_t tx, tz, h, trunk; int8_t kind; } TreeAt;
typedef struct {
    int ok, v, maxh, ntree;                          /* v: 2, 3 (also 4) or 5 */
    uint64_t seed;
    int32_t cx, cz;
    int hs[16][16], bs[16][16];
    TreeAt tree[64];
} ColInfo;

static const ColInfo *col_info(uint64_t seed, int v, int32_t cx, int32_t cz)
{
    static ColInfo ci;
    int32_t ox = cx * 16, oz = cz * 16;
    int x, z, tx, tz, far = v >= 5 ? BIG_OAK_REACH : 2;   /* 0.9: big oaks reach further, so look further */
    if (ci.ok && ci.seed == seed && ci.v == v && ci.cx == cx && ci.cz == cz) return &ci;
    ci.ok = 0;
    ci.maxh = 0;
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        int boost;
        ci.hs[z][x] = gen2_height(seed, ox + x, oz + z, &boost);
        ci.bs[z][x] = biome_of(seed, ox + x, oz + z, ci.hs[z][x], boost);
        if (ci.hs[z][x] > ci.maxh) ci.maxh = ci.hs[z][x];
    }
    ci.ntree = 0;
    for (tz = -far; tz < 16 + far; tz++) for (tx = -far; tx < 16 + far; tx++) {
        int h = 0, trunk, kind;
        tree5_info(seed, v, ox + tx, oz + tz, &h, &trunk, &kind);
        if (!trunk || ci.ntree >= 64) continue;          /* one tree per 6 x 6 cell: at most 25 here (36 in 5) */
        if (kind != TREE_BIG && (tx < -2 || tx >= 18 || tz < -2 || tz >= 18)) continue;   /* small ones reach 2 */
        ci.tree[ci.ntree].tx = (int16_t)tx; ci.tree[ci.ntree].tz = (int16_t)tz;
        ci.tree[ci.ntree].h = (int16_t)h; ci.tree[ci.ntree].trunk = (int16_t)trunk;
        ci.tree[ci.ntree].kind = (int8_t)kind;
        ci.ntree++;
    }
    ci.seed = seed; ci.v = v; ci.cx = cx; ci.cz = cz; ci.ok = 1;
    return &ci;
}

static int gen2_section(uint64_t seed, int gen, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    int32_t ox = cx * 16, oz = cz * 16;
    int oy = sy * 16, x, y, z, tx, tz, i, t, v3 = gen >= 3, v5 = gen >= 5, lamps = oy <= 10;   /* 0.9.4: cave lava, brown mushrooms */
    static Lat cheese, worm_a, worm_b, blob;
    static LatCol lcx[16], lwax[16], lbx[16];      /* 0.9.4: the x blends for the lattice cell row z is in */
    int kc = -1, kw = -1;
    const ColInfo *ci = col_info(seed, v5 ? 5 : v3 ? 3 : 2, cx, cz);
    const int (*hs)[16] = ci->hs, (*bs)[16] = ci->bs;
    bid_t snowy = (bid_t)state_with(B_GRASS, "snowy=true");

    for (i = 0; i < SEC_CELLS; i++) out[i] = B_AIR;
    /* high in the sky every cell is air (plants and cactus reach 3 above the ground): only trees can be here */
    if (oy > ci->maxh + 3 && oy > SEA_LEVEL && oy > 4) goto trees;
    lat_fill(&cheese, seed, ox, oy, oz, 3, 2, 3, 1101);
    lat_fill(&worm_a, seed, ox, oy, oz, 4, 3, 4, 1103);
    lat_fill(&worm_b, seed, ox, oy, oz, 4, 3, 4, 1105);
    lat_fill(&blob, seed, ox, oy, oz, 3, 2, 3, 1107);

    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        int h = hs[z][x], biome = bs[z][x], wet = h <= SEA_LEVEL + 1;
        bid_t top, under;
        int deep;                                  /* how far the surface blocks go down */
        uint32_t ph = hash3(seed, ox + x, 3, oz + z, 1401);
        switch (biome) {
        case BIOME_DESERT:    top = B_SAND; under = B_SAND; deep = 4; break;
        case BIOME_SNOWY:     top = snowy; under = B_DIRT; deep = 4; break;
        case BIOME_MOUNTAINS: top = h > 100 ? B_SNOW : h > 90 ? B_STONE : B_GRASS; under = h > 90 ? B_STONE : B_DIRT; deep = 4; break;
        case BIOME_OCEAN:     top = under = (noise2(seed, ox + x, oz + z, 4, 1071) < 30000) ? B_GRAVEL : B_SAND; deep = 3; break;
        default:              top = B_GRASS; under = B_DIRT; deep = 4; break;
        }
        if (wet && biome != BIOME_OCEAN) top = under = mod_is(ph, 7, 0) ? B_GRAVEL : B_SAND;   /* 0.9.1: ph % 7 == 0, no divide */
        /* v3: clay patches under shallow water */
        int clay = v3 && h < SEA_LEVEL && h > SEA_LEVEL - 8 && noise2(seed, ox + x, oz + z, 3, 1081) < 13000;
        /* v3: sugar cane on shore blocks that touch the sea, 1 to 3 tall */
        int cane = v3 && h == SEA_LEVEL && biome != BIOME_SNOWY && top != B_GRAVEL && ph % 5 == 2
                   && by_water(seed, hs, ox, oz, x, z) ? 1 + (int)((ph >> 9) % 3) : 0;
        LatCol *lc = &lcx[x], *lwa = &lwax[x], *lb = &lbx[x], lwb;
        int ore_y = -1000;
        bid_t ore = B_STONE;
        int lwb_ok = 0;                            /* 0.9.1: the second tunnel noise is rarely needed: blended on first use */
        if (oy <= h) {                             /* ground in this section: blend the lattices across x once */
            /* 0.9.4: a blend across x is the same for every z in one lattice cell, so it is made once per cell row
             * (the cheese and blob lattices are 8 blocks deep in z, the tunnels 16), and only the z fraction changes */
            int k;
            if (z >> cheese.sz != kc) for (kc = z >> cheese.sz, k = 0; k < 16; k++) { lat_col(&cheese, k, z, &lcx[k]); lat_col(&blob, k, z, &lbx[k]); }
            if (z >> worm_a.sz != kw) for (kw = z >> worm_a.sz, k = 0; k < 16; k++) lat_col(&worm_a, k, z, &lwax[k]);
            lc->fz = lat_fz(&cheese, z); lb->fz = lat_fz(&blob, z); lwa->fz = lat_fz(&worm_a, z);
        }
        for (y = 0; y < 16; y++) {
            int wy = oy + y;
            bid_t id = B_AIR;
            if (wy == 0 || (wy <= 4 && hash3(seed, ox + x, wy, oz + z, 1501) % 4 < (uint32_t)(5 - wy))) id = B_BEDROCK;
            else if (wy <= h) {
                int32_t a, b;
                /* caves: big rooms where one noise is high, tunnels where two noises cross their middle.
                 * They stay below the sea floor so water never hangs over air; the deepest fill with lava.
                 * 0.9.4: looked at first, so a cave's cells skip the ground's choice that they would replace (an ore
                 * draw is the same for both rows of its pair, so the row after a cave cell draws the same ore) */
                if (wy > 4 && (wet ? wy < h - 5 : 1) &&
                    (latc_at(lc, y) > 48500 || ((a = latc_at(lwa, y) - 32768) > -2400 && a < 2400
                                   && (lwb_ok || (lat_col(&worm_b, x, z, &lwb), lwb_ok = 1))
                                   && (b = latc_at(&lwb, y) - 32768) > -2400 && b < 2400)))
                    id = wy <= 10 ? B_LAVA : B_AIR;
                else if (clay && wy > h - 2) id = B_CLAY;
                else if (wy == h) id = top;
                else if (wy > h - deep) id = under;
                else if (biome == BIOME_DESERT && wy > h - deep - 3) id = B_SANDSTONE;
                else {                             /* one draw per 2 x 2 x 2 blocks, kept for the pair of rows */
                    if ((wy >> 1) != ore_y) ore_y = wy >> 1, ore = ore_pick(hash3(seed, floor_shift(ox + x, 1), ore_y, floor_shift(oz + z, 1), 1404), wy, v3);
                    id = (latc_at(lb, y) < 5000 && wy > 6) ? B_GRAVEL : ore;
                }
            } else if (wy <= SEA_LEVEL) {
                id = (wy == SEA_LEVEL && biome == BIOME_SNOWY) ? B_ICE : B_WATER;
            } else if (cane && wy > h && wy <= h + cane) {
                id = B_SUGAR_CANE;
            } else if (wy == h + 1 && h > SEA_LEVEL) {
                /* plants on the surface */
                if (biome == BIOME_DESERT) {
                    if (ph % 150 == 0) id = B_CACTUS;
                    else if (ph % 90 == 1) id = B_DEAD_BUSH;
                } else if (v5 && top == snowy && ph % 6 == 1) {
                    id = (ph >> 12) % 3 ? B_FERN : B_TALL_GRASS;   /* 0.9 (v5): ferns, with some grass, in the snowy taiga */
                } else if (v3 && top == snowy) {
                    /* v3: thin snow over snowy ground. 0.9.4: not where a cave opened that ground (it hung over air,
                     * about one snow cell in 13); the ground is the row below, or the section below's top row */
                    if (y ? out[CIDX(x, y - 1, z)] != B_AIR : !cave_cut(seed, ox + x, h, oz + z)) id = B_SNOW_LAYER;
                } else if (v3 && top == B_GRASS && ph % 6 == 3
                           && hash3(seed, floor_shift(ox + x, 3), 4, floor_shift(oz + z, 3), 1411) % 60 == 0) {
                    id = B_PUMPKIN;                            /* v3: a few pumpkin patches */
                } else if (top == B_GRASS) {
                    int grass = biome == BIOME_FOREST ? 8 : biome == BIOME_MOUNTAINS ? 14 : 4;
                    if (ph % (uint32_t)grass == 0) id = B_TALL_GRASS;
                    else if (ph % 53 == 1) id = (ph >> 12) & 1 ? B_DANDELION : B_ROSE;
                }
            } else if (wy > h + 1 && wy <= h + 3 && biome == BIOME_DESERT && h > SEA_LEVEL && ph % 150 == 0
                       && (uint32_t)(wy - h) <= 1 + (ph >> 8) % 3) {
                id = B_CACTUS;                         /* cactus: 1 to 3 tall */
            }
            out[CIDX(x, y, z)] = id;
        }
    }

    /* v3: mushrooms on cave floors (in the dark, as in Beta) */
    if (v3) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        /* 0.9.1: only the rows that can hold one (above 10, at least 5 under the ground), in the same order */
        int y0 = 11 - oy > 1 ? 11 - oy : 1, y1 = hs[z][x] - 5 - oy < 15 ? hs[z][x] - 5 - oy : 15;
        for (y = y0; y <= y1; y++) {
            int wy = oy + y;
            uint32_t m;
            if (out[CIDX(x, y, z)] != B_AIR) continue;
            if (!BLOCKS[out[CIDX(x, y - 1, z)]].opaque || !BLOCKS[out[CIDX(x, y - 1, z)]].solid) continue;
            m = hash3(seed, ox + x, wy, oz + z, 1421);
            if (!(m & 3) && mod_is(m, 15, 0)) out[CIDX(x, y, z)] = (m >> 8) & 1 ? (lamps = 1, B_BROWN_MUSHROOM) : B_RED_MUSHROOM;   /* 0.9.1: m % 60 == 0 */
        }
    }

trees:
    for (t = 0; t < ci->ntree; t++) {
        int h = ci->tree[t].h, trunk = ci->tree[t].trunk, top, dy, kind = ci->tree[t].kind;
        bid_t log, leaves;
        tx = ci->tree[t].tx; tz = ci->tree[t].tz;
        top = h + trunk;
        if (top + 2 < oy || h > oy + 15) continue;
        if (kind == TREE_BIG) {                          /* 0.9 (v5): leaves only fill air, logs go into air, leaves, plants */
            BigOak o;
            int c, a, b, s, bx, by, bz;
            big_oak_shape(hash3(seed, ox + tx, 5, oz + tz, 1505), &o);
            for (c = 0; c < o.n; c++) for (dy = -1; dy <= 2; dy++) for (b = -2; b <= 2; b++) for (a = -2; a <= 2; a++) {
                int lx = tx + o.c[c][0] + a, ly = h + o.c[c][1] + dy - oy, lz = tz + o.c[c][2] + b;
                if (!big_oak_leaf(a, dy, b)) continue;
                if (lx >= 0 && lx < 16 && lz >= 0 && lz < 16 && ly >= 0 && ly < 16
                    && (BLOCKS[out[CIDX(lx, ly, lz)]].flags & BF_PLANT)) out[CIDX(lx, ly, lz)] = B_AIR;
                put(out, lx, ly, lz, B_LEAVES, 1);
            }
            for (c = 1; c < o.n; c++) for (s = 1; big_oak_branch(&o, c, s, &bx, &by, &bz); s++)
                put_branch(out, tx + bx, h + by - oy, tz + bz);
            for (dy = 1; dy <= trunk; dy++) put(out, tx, h + dy - oy, tz, B_LOG, 0);
            put(out, tx, h - oy, tz, B_DIRT, 0);
            continue;
        }
        log = kind == TREE_BIRCH ? B_BIRCH_LOG : kind == TREE_SPRUCE ? B_SPRUCE_LOG : B_LOG;
        leaves = kind == TREE_BIRCH ? B_BIRCH_LEAVES : kind == TREE_SPRUCE ? B_SPRUCE_LEAVES : B_LEAVES;
        if (kind == TREE_SPRUCE) {                       /* a cone: rings of 1 and 2 down the trunk, a tip on top */
            for (dy = 1; dy >= 3 - trunk; dy--) {
                int k = 1 - dy, r = k == 0 ? 0 : k <= 2 ? 1 : 2, a, b, ly = top + dy - oy;
                for (b = -r; b <= r; b++) for (a = -r; a <= r; a++) {
                    if (r == 2 && (a == r || a == -r) && (b == r || b == -r)) continue;
                    if (tx + a >= 0 && tx + a < 16 && tz + b >= 0 && tz + b < 16 && ly >= 0 && ly < 16
                        && (BLOCKS[out[CIDX(tx + a, ly, tz + b)]].flags & BF_PLANT)) out[CIDX(tx + a, ly, tz + b)] = B_AIR;
                    put(out, tx + a, ly, tz + b, leaves, 1);
                }
            }
            for (dy = 1; dy < trunk; dy++) put(out, tx, h + dy - oy, tz, log, 0);
            put(out, tx, h - oy, tz, B_DIRT, 0);
            continue;
        }
        for (dy = -2; dy <= 1; dy++) {
            int r = dy < 0 ? 2 : 1, a, b;
            for (b = -r; b <= r; b++) for (a = -r; a <= r; a++) {
                int ly = top + dy - oy;
                if ((a == r || a == -r) && (b == r || b == -r) && (dy >= 0)) continue;
                if (tx + a >= 0 && tx + a < 16 && tz + b >= 0 && tz + b < 16 && ly >= 0 && ly < 16
                    && (BLOCKS[out[CIDX(tx + a, ly, tz + b)]].flags & BF_PLANT)) out[CIDX(tx + a, ly, tz + b)] = B_AIR;
                put(out, tx + a, ly, tz + b, leaves, 1);
            }
        }
        for (dy = 1; dy < trunk; dy++) put(out, tx, h + dy - oy, tz, log, 0);
        put(out, tx, h - oy, tz, B_DIRT, 0);
    }
    return lamps;
}

/* ---- version 4 (0.6): dungeons ----
 * About one column in eight holds a room of cobble and mossy cobble deep underground, with a spawner in the
 * middle and up to two chests against the walls. The walls only replace solid ground, so a cave running
 * past leaves an opening, as in Beta. A room can reach into the next column, so each section looks at
 * the dungeons of the 3 x 3 columns around it. */
int gen_dungeon(uint64_t seed, int gen, int32_t cx, int32_t cz, Dungeon *d)
{
    uint32_t h = hash3(seed, cx, 0x0D06, cz, 4441), h2;
    int i;
    if (gen_island(seed)) return gen_island_cage(cx, cz, d);   /* 1.9.9 */
    if (gen >= 6) { g6_gen = gen; return g6_dungeon(seed, cx, cz, d); }   /* 0.9.5 */
    if (gen < 4 || h % 8 != 0) return 0;
    h2 = hash3(seed, cx, 0x0D07, cz, 4443);
    d->x = cx * 16 + 3 + (int32_t)((h >> 4) % 10);
    d->z = cz * 16 + 3 + (int32_t)((h >> 8) % 10);
    d->y = 12 + (int32_t)((h >> 12) % 30);              /* the floor the spawner stands on is y - 1 */
    if (gen_surface(seed, gen, d->x, d->z) < d->y + 10) return 0;   /* keep it well under the ground */
    d->hx = 3 + (int)((h >> 20) & 1);                   /* inside: 5 or 7 blocks each way */
    d->hz = 3 + (int)((h >> 21) & 1);
    d->kind = (h >> 22) % 4 == 0 ? MOB_SKELETON : (h >> 22) % 4 == 1 ? MOB_SPIDER : MOB_ZOMBIE;   /* half zombies, as in Beta */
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

int gen_dungeon_chest(uint64_t seed, int gen, int32_t x, int32_t y, int32_t z)
{
    int32_t cx = floor_shift(x, 4), cz = floor_shift(z, 4), i, j;
    Dungeon d;
    int k;
    for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) {
        if (!gen_dungeon(seed, gen, cx + i, cz + j, &d)) continue;
        for (k = 0; k < d.nchest; k++) if (d.chest[k][0] == x && d.chest[k][1] == y && d.chest[k][2] == z) return 1;
    }
    return 0;
}

static void dungeon_carve(uint64_t seed, const Dungeon *d, int32_t ox, int oy, int32_t oz, bid_t out[SEC_CELLS])
{
    int32_t x, y, z;
    int k;
    for (y = d->y - 1; y <= d->y + 4; y++) {
        int ly = y - oy;
        if (ly < 0 || ly >= SEC_N) continue;
        for (z = d->z - d->hz; z <= d->z + d->hz; z++) {
            int lz = z - oz;
            if (lz < 0 || lz >= SEC_N) continue;
            for (x = d->x - d->hx; x <= d->x + d->hx; x++) {
                int lx = x - ox, wall;
                bid_t *c;
                if (lx < 0 || lx >= SEC_N) continue;
                c = &out[CIDX(lx, ly, lz)];
                wall = x == d->x - d->hx || x == d->x + d->hx || z == d->z - d->hz || z == d->z + d->hz;
                if (y == d->y - 1)                                   /* the floor: mostly moss */
                    *c = hash3(seed, x, y, z, 4447) % 4 ? B_MOSSY_COBBLE : B_COBBLE;
                else if (y == d->y + 4)
                    *c = B_COBBLE;
                else if (wall) {
                    if (*c != B_AIR) *c = B_COBBLE;                  /* a cave running past keeps its way in */
                } else
                    *c = B_AIR;
            }
        }
    }
    if (d->y >= oy && d->y < oy + SEC_N) {
        if (d->x >= ox && d->x < ox + SEC_N && d->z >= oz && d->z < oz + SEC_N) out[CIDX(d->x - ox, d->y - oy, d->z - oz)] = B_SPAWNER;
        for (k = 0; k < d->nchest; k++) {
            const int32_t *c = d->chest[k];
            if (c[0] >= ox && c[0] < ox + SEC_N && c[2] >= oz && c[2] < oz + SEC_N) out[CIDX(c[0] - ox, c[1] - oy, c[2] - oz)] = B_CHEST;
        }
    }
}

/* 0.7: the Nether, the part of every world from x = NETHER_X0 on. Netherrack caverns between a bedrock floor
 * and a bedrock roof, a lava sea up to NETHER_LAVA, glowstone hanging from the roof, soul sand and gravel.
 * New land in every terrain version: the overworld's output does not change */
/* 0.9.4: the lattices blended across x once per lattice cell row (as the overworld's caves do): the same sums in
 * the same order as the full blend it replaces, a third of the work per cell */
static int nether_solid(const LatCol *a, const LatCol *b, int y, int wy)
{
    int32_t v = (latc_at(a, y) * 2 + latc_at(b, y)) / 3;
    int32_t bias = wy < 34 ? (34 - wy) * 1100 : wy > 96 ? (wy - 96) * 1100 : 0;
    return v + bias > 37000;
}

static void nether_section(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    static Lat big, small;
    static LatCol sx_[16], bx_[16];
    int32_t ox = cx * 16, oz = cz * 16;
    int oy = sy * 16, x, y, z, ks = -1, kb = -1, k;
    bid_t lava = (bid_t)liquid_state(LIQ_LAVA, 0);
    lat_fill(&small, seed, ox, oy, oz, 3, 2, 3, 2101);
    lat_fill(&big, seed, ox, oy, oz, 4, 3, 4, 2103);
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        int32_t sand = noise2(seed, ox + x, oz + z, 3, 2105), grav = noise2(seed, ox + x, oz + z, 3, 2107);
        int32_t glow = noise2(seed, ox + x, oz + z, 3, 2109);
        LatCol *ls = &sx_[x], *lb = &bx_[x];
        if (z >> small.sz != ks) for (ks = z >> small.sz, k = 0; k < 16; k++) lat_col(&small, k, z, &sx_[k]);
        if (z >> big.sz != kb) for (kb = z >> big.sz, k = 0; k < 16; k++) lat_col(&big, k, z, &bx_[k]);
        ls->fz = lat_fz(&small, z); lb->fz = lat_fz(&big, z);
        for (y = 0; y < 16; y++) {
            int wy = oy + y;
            uint32_t h = hash3(seed, ox + x, wy, oz + z, 2111);
            bid_t id;
            if (wy == 0 || wy == WORLD_H - 1 || (wy <= 4 && h % 4 < (uint32_t)(5 - wy))
                || (wy >= WORLD_H - 5 && h % 4 < (uint32_t)(wy - (WORLD_H - 6)))) id = B_BEDROCK;
            else if (nether_solid(ls, lb, y, wy)) {
                id = B_NETHERRACK;
                if (wy >= 28 && wy <= 36 && sand < 15000) id = B_SOUL_SAND;
                else if (wy >= 60 && wy <= 66 && grav < 11000) id = B_GRAVEL;
            } else if (wy <= NETHER_LAVA) id = lava;
            else {                                     /* open air: glowstone hangs under the roof in patches */
                id = B_AIR;
                if (y < 15 && glow < 9000 && h % 3 == 0 && wy > 64 && nether_solid(ls, lb, y + 1, wy + 1)) id = B_GLOWSTONE;
            }
            out[CIDX(x, y, z)] = id;
        }
    }
}

/* 0.9.4: returns nonzero when the section may hold a block that gives light, so a new column's light looks for
 * lamps only there: the Nether's lava sea and glowstone, the overworld's cave lava (y 10 and under) and brown mushrooms */
/* 1.6.2: a tall world's sections outside 0 to 127 on terrains before 9 (only tests make those) and in the Ashlands:
 * stone down to a ragged bedrock floor at -96 to -92, air above 127; the Ashlands keep 0 to 127, solid below and open
 * above. 1.6.3: terrain 9 makes its own deep ground and high land */
static void tall_section(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    int i;
    if (sy >= WORLD_SECS_Y) { for (i = 0; i < SEC_CELLS; i++) out[i] = B_AIR; return; }
    for (i = 0; i < SEC_CELLS; i++) {
        int wy = sy * SEC_N + (i >> 8);
        uint32_t h = hash3(seed, cx * 16 + (i & 15), wy, cz * 16 + ((i >> 4) & 15), 2311);
        out[i] = IN_NETHER(cx * 16) || wy == TALL_Y0 || (wy <= TALL_Y0 + 4 && h % 4 < (uint32_t)(TALL_Y0 + 5 - wy)) ? B_BEDROCK : B_STONE;
    }
}

/* ---- 1.8.4: terrain 11: igloos. One column's own, so a section needs only its column's. A dome of snow 7 across over
 * a snow floor, a doorway to the south with a short tunnel, a torch, a table and a furnace; under half of them a
 * ladder down from a trapdoor to a stone brick cellar 9 below, with a chest and an empty cage */
#define IGLOO_DOWN 9
static int igloo_find(uint64_t seed, int gen, int32_t cx, int32_t cz, Igloo *g);
int gen_igloo(uint64_t seed, int gen, int32_t cx, int32_t cz, Igloo *g)
{
    static struct { uint64_t seed; int32_t cx, cz; int ok, has; Igloo g; } seen[8];   /* 1.9.8: trees keep off them now, so they are asked for often */
    int at = (cx & 1) | (cz & 3) << 1;
    if (gen < 12) return igloo_find(seed, gen, cx, cz, g);
    if (hash3(seed, cx, 0x1610, cz, 4451) % 12 != 0) return 0;
    if (!seen[at].ok || seen[at].seed != seed || seen[at].cx != cx || seen[at].cz != cz) {
        seen[at].has = igloo_find(seed, gen, cx, cz, &seen[at].g);
        seen[at].seed = seed; seen[at].cx = cx; seen[at].cz = cz; seen[at].ok = 1;
    }
    if (seen[at].has) *g = seen[at].g;
    return seen[at].has;
}
static int igloo_find(uint64_t seed, int gen, int32_t cx, int32_t cz, Igloo *g)
{
    uint32_t h = hash3(seed, cx, 0x1610, cz, 4451);
    int32_t x = cx * 16 + 8, z = cz * 16 + 8, H, i, j;
    int b;
    if (gen < 11 || h % (gen >= 12 ? 12 : 24) != 0 || IN_NETHER(x)) return 0;   /* 1.9.8: terrain 12's open snow is smaller, so twice as many */
    b = gen_biome_at(seed, gen, x, z);
    if (!biome_snowy(b) || land_of(b)->trees >= (gen >= 12 ? 7 : 4) || land_of(b)->base == BIOME_OCEAN || land_of(b)->base == BIOME_RIVER
        || land_of(b)->base == BIOME_MOUNTAINS || land_of(b)->base == BIOME_BEACH) return 0;
    H = gen_surface(seed, gen, x, z);
    if (H <= SEA_OF(gen) + 1) return 0;
    for (j = -4; j <= 4; j += 4) for (i = -4; i <= 4; i += 4) {   /* level ground under it all */
        int d = gen_surface(seed, gen, x + i, z + j) - H;
        if (d < -1 || d > 1) return 0;
    }
    g->x = x; g->y = H + 1; g->z = z;
    g->cellar = (int)((h >> 8) & 1);
    g->state = gen < 12 || (h >> 9 & 1) ? 0 : 1 + (int)(h >> 10 & 1);   /* 1.9.8: half of them are as ever, a quarter worn, a quarter snowed in */
    return 1;
}

int gen_igloo_chest(uint64_t seed, int gen, int32_t x, int32_t y, int32_t z)
{
    Igloo g;
    if (!gen_igloo(seed, gen, floor_shift(x, 4), floor_shift(z, 4), &g) || !g.cellar) return 0;
    return x == g.x + 2 && y == g.y - IGLOO_DOWN && z == g.z - 4;
}

static void igloo_put(bid_t out[SEC_CELLS], int32_t ox, int oy, int32_t oz, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int lx = (int)(x - ox), ly = y - oy, lz = (int)(z - oz);
    if (lx >= 0 && lx < 16 && lz >= 0 && lz < 16 && ly >= 0 && ly < SEC_N) out[CIDX(lx, ly, lz)] = id;
}

static void igloo_carve(const Igloo *g, int32_t ox, int oy, int32_t oz, bid_t out[SEC_CELLS])
{
    int dx, dy, dz;
    int32_t y0 = g->y, yc = g->y - IGLOO_DOWN;
    if (y0 + 4 < oy || (g->cellar ? yc - 1 : y0 - 4) > oy + SEC_N - 1) return;
    for (dz = -4; dz <= 4; dz++) for (dx = -4; dx <= 4; dx++) {
        int d2 = dx * dx + dz * dz;
        if (d2 > 10) continue;
        for (dy = -3; dy <= -1; dy++) igloo_put(out, ox, oy, oz, g->x + dx, y0 + dy, g->z + dz, B_SNOW);   /* its floor, and under it */
        for (dy = 0; dy <= 4; dy++) {
            bid_t id = B_AIR;
            if (dy <= 1) id = d2 >= 5 ? B_SNOW : B_AIR;
            else if (dy == 2) id = d2 >= 3 && d2 <= 8 ? B_SNOW : d2 < 3 ? B_AIR : B_AIR;
            else if (dy == 3) id = d2 <= 4 ? B_SNOW : B_AIR;
            if (g->state == 1 && id == B_SNOW && dy >= 1 && dx + dz > -dy && gen_hash((uint32_t)g->x, dx, dy, dz, (uint32_t)g->z) % 5 < 3) id = B_AIR;   /* 1.9.8: worn: the dome has come in on one side */
            igloo_put(out, ox, oy, oz, g->x + dx, y0 + dy, g->z + dz, id);
        }
    }
    for (dy = 0; dy <= 1; dy++) {                       /* the doorway and its tunnel, to the south */
        igloo_put(out, ox, oy, oz, g->x, y0 + dy, g->z + 3, B_AIR);
        igloo_put(out, ox, oy, oz, g->x, y0 + dy, g->z + 4, B_AIR);
        igloo_put(out, ox, oy, oz, g->x - 1, y0 + dy, g->z + 4, B_SNOW);
        igloo_put(out, ox, oy, oz, g->x + 1, y0 + dy, g->z + 4, B_SNOW);
    }
    for (dx = -1; dx <= 1; dx++) { igloo_put(out, ox, oy, oz, g->x + dx, y0 + 2, g->z + 4, B_SNOW); igloo_put(out, ox, oy, oz, g->x + dx, y0 - 1, g->z + 4, B_SNOW); }
    if (g->state == 1) {                                /* 1.9.8: worn: snow blew in, the torch and the bed are long gone */
        igloo_put(out, ox, oy, oz, g->x + 1, y0, g->z + 1, B_SNOW);
        igloo_put(out, ox, oy, oz, g->x + 1, y0, g->z, B_SNOW_LAYER);
        igloo_put(out, ox, oy, oz, g->x, y0, g->z + 1, B_SNOW_LAYER);
        igloo_put(out, ox, oy, oz, g->x - 1, y0, g->z - 1, B_TABLE);
        goto cellar;
    }
    if (g->state == 2) {                                /* snowed in: the tunnel is full, and drifts lie round the dome */
        for (dy = 0; dy <= 1; dy++) igloo_put(out, ox, oy, oz, g->x, y0 + dy, g->z + 4, B_SNOW);
        igloo_put(out, ox, oy, oz, g->x, y0, g->z + 3, B_SNOW);
        for (dz = -5; dz <= 5; dz++) for (dx = -5; dx <= 5; dx++) {
            int d2 = dx * dx + dz * dz, up;
            if (d2 <= 10 || d2 > 27 || (dz > 3 && dx > -2 && dx < 2)) continue;
            up = (int)(gen_hash((uint32_t)g->x, dx >> 1, 0, dz >> 1, (uint32_t)g->z) % 3u) + (d2 < 18);
            for (dy = -1; dy <= up - 1 && dy < 2; dy++) igloo_put(out, ox, oy, oz, g->x + dx, y0 + dy, g->z + dz, B_SNOW);
        }
    }
    igloo_put(out, ox, oy, oz, g->x + 1, y0, g->z - 1, B_TORCH);
    igloo_put(out, ox, oy, oz, g->x - 1, y0, g->z - 1, B_TABLE);
    igloo_put(out, ox, oy, oz, g->x - 1, y0, g->z + 1, (bid_t)state_with(B_FURNACE, "facing=east"));
    igloo_put(out, ox, oy, oz, g->x + 1, y0, g->z, (bid_t)state_with(B_BED, "facing=east,part=foot"));   /* 1.8.5: a bed, as planned */
    igloo_put(out, ox, oy, oz, g->x + 2, y0, g->z, (bid_t)state_with(B_BED, "facing=east,part=head"));
cellar:
    if (!g->cellar) return;
    igloo_put(out, ox, oy, oz, g->x, y0 - 1, g->z - 1, (bid_t)state_with(B_TRAPDOOR, "facing=south,open=false"));
    {
        bid_t ladder = (bid_t)state_with(B_LADDER, "facing=south");
        int32_t y;
        for (y = yc; y <= y0 - 2; y++) {                /* the shaft, cased in stone bricks */
            for (dz = -2; dz <= 0; dz++) for (dx = -1; dx <= 1; dx++)
                if (y > yc + 2 && (dx || dz != -1)) igloo_put(out, ox, oy, oz, g->x + dx, y, g->z + dz, B_STONE_BRICKS);
            igloo_put(out, ox, oy, oz, g->x, y, g->z - 1, ladder);
        }
        for (y = yc - 1; y <= yc + 3; y++) for (dz = -5; dz <= 1; dz++) for (dx = -3; dx <= 3; dx++) {   /* the cellar */
            int wall = y == yc - 1 || y == yc + 3 || dx == -3 || dx == 3 || dz == -5 || dz == 1;
            if (dx == 0 && dz == -1 && y >= yc) continue;   /* the ladder's own column */
            igloo_put(out, ox, oy, oz, g->x + dx, y, g->z + dz, wall ? B_STONE_BRICKS : B_AIR);
        }
        igloo_put(out, ox, oy, oz, g->x, yc + 3, g->z - 2, B_STONE_BRICKS);   /* the ladder hangs on this */
        igloo_put(out, ox, oy, oz, g->x + 2, yc, g->z - 4, (bid_t)state_with(B_CHEST, "facing=south"));
        igloo_put(out, ox, oy, oz, g->x - 2, yc, g->z - 4, B_SPAWNER);   /* the empty cage: nothing comes out of it */
        igloo_put(out, ox, oy, oz, g->x - 2, yc + 2, g->z, B_TORCH);
    }
}

/* 1.9: is the first step of a section of this column (its plan) already done? Only looks */
int gen_plan_ready(uint64_t seed, int gen, int32_t cx, int32_t cz)
{
    if (gen < 6) return 1;
    g6_gen = gen;
    return gen6_col_cached(seed, cx, cz);
}

/* 1.9: gen_section a step at a time (see GenStep in core.h); the same blocks as in one go */
int gen_section_step(uint64_t seed, int gen, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS], GenStep *st)
{
    int lamps = st->lamps;
    if (!st->step) lamps = 0;
    if (gen_island(seed) && !IN_NETHER(cx * 16)) { st->lamps = (uint8_t)gen_island_section(cx, sy, cz, out); return 0; }   /* 1.9.9 */
    if ((sy < 0 || sy >= WORLD_SECS_Y) && (gen < 9 || IN_NETHER(cx * 16))) { tall_section(seed, cx, sy, cz, out); st->lamps = 0; return 0; }   /* 1.6.2 */
    if (IN_NETHER(cx * 16)) {
        nether_section(seed, cx, sy, cz, out);
        if (gen >= 6) g6_nether(seed, cx, sy, cz, out);   /* 0.9.5: fire and mushrooms, new worlds only */
        st->lamps = 1;
        return 0;
    }
    if (gen >= 6) {                                     /* 0.9.5; 1.5: terrain 8 has its own trees */
        g6_gen = gen;
        if (gen6_step(seed, cx, sy, cz, out, st->step, &lamps)) { st->step++; st->lamps = (uint8_t)lamps; return 1; }
    } else if (gen >= 2) lamps = gen2_section(seed, gen, cx, sy, cz, out);
    else gen1_section(seed, cx, sy, cz, out);
    if (gen >= 7) lamps |= g7_extras(seed, cx, sy, cz, out);    /* 1.3: new stones, copper, emerald, nitre and geodes */
    if (gen >= 12) {                                    /* 1.9.8: small places and the six kinds of dungeon, all their own column's */
        Dungeon d;
        Place p;
        if (sy * SEC_N < 60 && gen_dungeon(seed, gen, cx, cz, &d)) dungeon12_put(seed, &d, cx * 16, sy * SEC_N, cz * 16, out);
        if (sy >= 3 && gen_place(seed, gen, cx, cz, &p)) lamps |= place_put(&p, cx * 16, sy * SEC_N, cz * 16, out);
    } else if (gen >= 4 && sy * SEC_N < 60) {           /* dungeons sit between y 11 and 46 */
        int i, j;
        Dungeon d;
        for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++)
            if (gen_dungeon(seed, gen, cx + i, cz + j, &d)) dungeon_carve(seed, &d, cx * 16, sy * SEC_N, cz * 16, out);
    }
    if (gen >= 11) {                                    /* 1.8.4: igloos */
        Igloo g;
        if (gen_igloo(seed, gen, cx, cz, &g)) { igloo_carve(&g, cx * 16, sy * SEC_N, cz * 16, out); lamps = 1; }
    }
    st->lamps = (uint8_t)(lamps != 0);
    return 0;
}

int gen_section(uint64_t seed, int gen, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    GenStep st;
    st.step = 0; st.lamps = 0;
    while (gen_section_step(seed, gen, cx, sy, cz, out, &st)) { }
    return st.lamps;
}
