/* 0.9.5: terrain 6, land shape, climate, biomes, surface, plants and trees (see gen6.h).
 * The land is worked out on a grid of points 4 blocks apart (smooth gradient noise, a few octaves, a light domain warp)
 * and blended between them: continents and coasts, erosion (flat plains or rugged land), ridged mountain peaks,
 * rivers where a river noise crosses zero, and temperature and rainfall for Beta's 11 biomes. In the mountains a coarse
 * 3D noise (4 x 8 x 4 blocks) bends the ground into cliffs and small overhangs. Plants, cactus, snow and trees only ever
 * stand on ground that is really there. Every number is a pure function of (seed, position).
 * SPDX-License-Identifier: MIT */
#include "gen6_int.h"
#include <string.h>

/* the height that continentalness gives, in 16ths: deep ocean, shelf, coast, inland */
static int32_t base16(int32_t c)
{
    if (c < -20000) return 30 * 16;
    if (c < -12000) return 30 * 16 + (((c + 20000) * 41) >> 11);
    if (c < -7000)  return 40 * 16 + (((c + 12000) * 131) >> 12);
    if (c < -4500)  return 50 * 16 + (((c + 7000) * 367) >> 13);
    if (c < -3500)  return 57 * 16 + (((c + 4500) * 131) >> 11);
    if (c < -2000)  return 61 * 16 + (((c + 3500) * 131) >> 12);
    if (c < -500)   return 64 * 16 + (((c + 2000) * 175) >> 13);
    if (c < 5000)   return 66 * 16 + (((c + 500) * 143) >> 13);
    if (c < 14000)  return 72 * 16 + (((c - 5000) * 146) >> 13);
    return 82 * 16 + ((clampi(c - 14000, 0, 10000) * 105) >> 14);
}

static void grid_calc(uint64_t seed, int32_t gx, int32_t gz, GPt *o)
{
    int g9 = G9;
    int32_t X = gx * 4, Z = gz * 4, wx, wz, rx, rz, cont, ero, hill, riv, t, r, h16, L, e, a16, rug, m = 0, sw;
    wx = X + (pn2(seed, X, Z, 8, S_WX) >> 9);
    wz = Z + (pn2(seed, X, Z, 8, S_WZ) >> 9);
    cont = pn2(seed, wx, wz, 10, S_CONT) + pn2(seed, wx, wz, 9, S_CONT + 1) / 2 + pn2(seed, wx, wz, 8, S_CONT + 2) / 4;
    ero  = pn2(seed, X, Z, 9, S_ERO) + pn2(seed, X, Z, 8, S_ERO + 1) / 2;
    if (g9) {                                                 /* 1.6.3: hills one octave broader, their tops level off */
        int32_t a;
        hill = pn2(seed, X, Z, 7, S_HILL) + pn2(seed, X, Z, 6, S_HILL + 1) / 2;
        a = hill < 0 ? -hill : hill;
        if (a > 9000) a = 9000 + ((a - 9000) >> 2);
        hill = hill < 0 ? -a : a;
    } else hill = pn2(seed, X, Z, 6, S_HILL) + pn2(seed, X, Z, 5, S_HILL + 1) / 2;
    rx = wx + (pn2(seed, X, Z, 6, S_RWX) >> 10);   /* rivers wind a little more */
    rz = wz + (pn2(seed, X, Z, 6, S_RWZ) >> 10);
    riv  = pn2(seed, rx, rz, 10, S_RIV) + ((pn2(seed, rx, rz, 9, S_RIV + 1) * 85) >> 8);
    t = 540 + (((pn2(seed, wx, wz, 9, S_TEMP) + ((pn2(seed, X, Z, 7, S_TEMP + 1) * 85) >> 8)) * 7) >> 8);
    r = 500 + (((pn2(seed, wx, wz, 9, S_RAIN) + ((pn2(seed, X, Z, 7, S_RAIN + 1) * 85) >> 8)) * 7) >> 8);

    h16 = base16(cont);
    L = clampi(((cont + 3000) * 105) >> 11, 0, 256);          /* 0 at the coast, 256 inland */
    if (g9) {                                                 /* 1.6.3: the flat end stretched: wide level plains */
        e = clampi(((ero + 7000) * 161) >> 12, 0, 256);
        a16 = 14 + (((256 - fade(e)) * 300) >> 8);
        a16 = 14 + (((a16 - 14) * L) >> 8);
    } else {
        e = clampi(((ero + 9000) * 117) >> 13, 0, 256);       /* 0 rugged, 256 flat */
        a16 = 48 + (256 - e);                                 /* hills of 3 to 19 blocks */
        a16 = 32 + (((a16 - 32) * L) >> 8);                   /* gentle on the sea floor and the coast */
    }
    if (hill < 0) hill -= (hill * L * 85) >> 15;        /* inland, hollows are shallower than hills are high */
    h16 += (((hill * a16) >> 6) * 175) >> 15;
    rug = ((clampi(((-ero - 3500) * 37) >> 10, 0, 256)) * L) >> 8;
    if (rug > 0) {                                            /* mountains: ridged noise, sharpest on its zero line */
        int32_t rd = pn2(seed, wx, wz, 8, S_RIDGE) + pn2(seed, wx, wz, 7, S_RIDGE + 1) / 2, rp;
        rp = 256 - clampi(((rd < 0 ? -rd : rd) * 381) >> 14, 0, 256);
        m = (rug * ((rp * rp) >> 8)) >> 8;
        h16 += g9 ? (m * 150 * 16 + rug * 12 * 16) >> 8 : (m * 44 * 16 + rug * 8 * 16) >> 8;   /* 1.6.3: peaks to 240 */
    }
    if (g9) {
        if (h16 > 120 * 16) h16 = 120 * 16 + (((h16 - 120 * 16) * 3) >> 2);
        if (h16 > 222 * 16) h16 = 222 * 16;
    } else {
        if (h16 > 100 * 16) h16 = 100 * 16 + ((h16 - 100 * 16) >> 1);
        if (h16 > 122 * 16) h16 = 122 * 16;
    }
    if (h16 > 88 * 16) t -= (h16 - 88 * 16) >> 1;             /* high ground is colder: 8 per mille a block */
    o->ts = 0;
    if (G10) o->ts = (int16_t)clampi(540 + ((pn2(seed, wx, wz, 9, S_TEMP) * 7) >> 8), -2000, 2000);   /* height left out: a hot land's mountains stay bare */
    /* swamps are flat: near the swamp climate the land sinks toward the sea */
    sw = (clampi(((r - 700) * 51) >> 4, 0, 256) * clampi(((t - 330) * 41) >> 3, 0, 256)) >> 8;
    sw = (sw * clampi(((780 - t) * 41) >> 3, 0, 256)) >> 8;
    sw = (sw * clampi((SEA6 + 22) * 16 - h16, 0, 256)) >> 8;   /* only the lowland: mountains stay */
    if (sw > 0) {
        int32_t s16 = (SEA6 + 1) * 16 + ((hill * 175) >> 16);
        if (h16 > s16) h16 -= ((h16 - s16) * sw) >> 8;
    }
    o->h16 = h16;
    o->cont = (int16_t)clampi(cont, -32000, 32000);
    o->riv = (int16_t)clampi(riv, -32000, 32000);
    o->amp16 = (int16_t)((m * 10 * 16 + rug * 3 * 16) >> 8);   /* 1.6.3: terrain 9 keeps it: more makes floating lumps */
    o->ero = (int16_t)(g9 ? clampi(ero, -32000, 32000) : 0);
    o->var = o->var2 = 0;
    if (G10 && cont < -6000) {                                /* 1.7.2: now and then an island far out at sea */
        int32_t isl = pn2(seed, wx, wz, 7, S_VAR2 + 5) + pn2(seed, wx, wz, 5, S_VAR2 + 6) / 4;
        if (isl > 17000) {
            int32_t top = (SEA6 - 6) * 16 + (((isl - 17000) * 7) >> 2);   /* to about 10 over the sea */
            if (top > (SEA6 + 10) * 16) top = (SEA6 + 10) * 16 + ((top - (SEA6 + 10) * 16) >> 3);
            if (top > o->h16) o->h16 = top;
        }
    }
    if (G10) {                                                /* 1.7.2 */
        o->var = (int16_t)clampi(pn2(seed, X, Z, 8, S_VAR) + pn2(seed, X, Z, 7, S_VAR + 1) / 2, -32000, 32000);
        o->var2 = (int16_t)clampi(pn2(seed, wx, wz, 10, S_VAR2) + pn2(seed, wx, wz, 9, S_VAR2 + 1) / 2, -32000, 32000);
    }
    o->temp = (int16_t)clampi(t, -200, 1200);
    o->rain = (int16_t)clampi(r, -200, 1200);
}

/* grid points are cached by position (a 16 x 16 window never collides with itself) */
static GPt grid_point(uint64_t seed, int32_t gx, int32_t gz)
{
    static struct { uint64_t seed; int32_t gx, gz; int ok; GPt p; } cache[256];
    int i = (gx & 15) | ((gz & 15) << 4), k = 1 + G9 + G10 + G12;   /* 1.6.3: ok also says which land, terrain 9's or the older (1.7.2: or 10's) */
    if (cache[i].ok != k || cache[i].seed != seed || cache[i].gx != gx || cache[i].gz != gz) {
        if (G12) g12_grid(seed, gx, gz, &cache[i].p);        /* 1.9.8 */
        else grid_calc(seed, gx, gz, &cache[i].p);
        cache[i].seed = seed; cache[i].gx = gx; cache[i].gz = gz; cache[i].ok = k;
    }
    return cache[i].p;
}

static inline int16_t lat_val(uint64_t seed, int32_t lx, int ly, int32_t lz)
{
    return (int16_t)((int32_t)(h3(seed, lx, ly, lz, S_D3) & 0xFFFF) - 32768);
}

int g6_climate_biome(int t, int r)
{
    if (t < 170) return r < 400 ? BIOME_ICE_DESERT : BIOME_TUNDRA;
    if (t < 330) return r < 350 ? BIOME_TUNDRA : BIOME_TAIGA;
    if (t < 550) return r < 280 ? BIOME_SHRUBLAND : r < 560 ? BIOME_PLAINS : r < 800 ? BIOME_FOREST : BIOME_SWAMP;
    if (t < 780) return r < 220 ? BIOME_SAVANNA : r < 480 ? BIOME_PLAINS : r < 760 ? BIOME_SEASONAL_FOREST : BIOME_SWAMP;
    return r < 320 ? BIOME_DESERT : r < 520 ? BIOME_SAVANNA : r < 780 ? BIOME_SEASONAL_FOREST : BIOME_RAINFOREST;
}

/* 1.7.2: terrain 10's lands. Beta's climate first, as climate_biome; then heights, and the slow noises var (small lands
 * inside their parent, about 128 blocks across) and var2 (larger kinds, about 1,000 across). An ordered decision on a few
 * numbers, once a column: no search through boxes of climate */
/* snowy lands only where the slow temperature is cold, hot ones only where it is hot: the gap between keeps them apart */
int g6_land_fit(int L, int ts)
{
    int B = LANDS[L].base;
    if ((LANDS[L].flags & LF_SNOWY) && ts >= 470) {
        if (B == BIOME_TAIGA) return BIOME_FOREST;
        if (B == BIOME_MOUNTAINS) return L == LAND_JAGGED_PEAKS || L == LAND_FROZEN_PEAKS ? LAND_STONY_PEAKS : LAND_WINDSWEPT_HILLS;
        if (B == BIOME_BEACH) return BIOME_BEACH;
        if (B == BIOME_RIVER) return BIOME_RIVER;
        return L == LAND_SNOWY_SLOPES ? LAND_WINDSWEPT_HILLS : BIOME_PLAINS;
    }
    if (ts < 620) {
        if (B == BIOME_DESERT) return BIOME_SHRUBLAND;
        if (B == BIOME_SAVANNA) return L == LAND_WINDSWEPT_SAVANNA ? LAND_WINDSWEPT_HILLS : BIOME_PLAINS;
        if (B == BIOME_RAINFOREST) return BIOME_SEASONAL_FOREST;
    }
    return L;
}

static int land10(int t, int r, int32_t ero, int32_t cont, int H, int amp, int32_t var, int32_t var2)
{
    int b = g6_climate_biome(t, r), t0 = t + (H > 88 ? (H - 88) * 8 : 0);   /* t0: the climate before height cooled it */
    if (cont < -5200 && H >= SEA6) return LAND_MUSHROOM_FIELDS;   /* islands far out at sea */
    if (H >= 150) return t < 200 && t0 < 550 ? (ero < -9000 ? LAND_JAGGED_PEAKS : LAND_FROZEN_PEAKS) : LAND_STONY_PEAKS;
    if (H >= 110 && amp) {                                /* mountainsides; over hot lands they stay bare, not snowy */
        if (t < 330 && t0 < 550) return r >= 500 ? LAND_GROVE : LAND_SNOWY_SLOPES;
        if (t < 330) return LAND_WINDSWEPT_HILLS;
        if (b == BIOME_SAVANNA || b == BIOME_DESERT) return LAND_WINDSWEPT_SAVANNA;
        return r > 600 ? LAND_WINDSWEPT_FOREST : var2 > 9000 ? LAND_GRAVELLY_HILLS : LAND_WINDSWEPT_HILLS;
    }
    if (H >= 88 && amp && t >= 330 && b != BIOME_DESERT && b != BIOME_SWAMP)
        return b == BIOME_SAVANNA ? LAND_WINDSWEPT_SAVANNA : r > 600 ? LAND_WINDSWEPT_FOREST : LAND_WINDSWEPT_HILLS;
    switch (b) {
    case BIOME_ICE_DESERT: return var > 11000 ? LAND_ICE_SPIKES : b;
    case BIOME_TAIGA:
        if (t < 230) return LAND_SNOWY_TAIGA;
        return var2 > 8000 ? (var > 0 ? LAND_OLD_SPRUCE : LAND_OLD_PINE) : b;
    case BIOME_PLAINS:
        if (H > 85 && var > 6000) return LAND_MEADOW;
        return var < -11000 ? LAND_SUNFLOWER_PLAINS : b;
    case BIOME_FOREST:
        if (var > 10000) return LAND_FLOWER_FOREST;
        if (var2 > 9000) return LAND_DARK_FOREST;
        if (var2 < -9000) return var < -4000 ? LAND_TALL_BIRCH : LAND_BIRCH_FOREST;
        return b;
    case BIOME_SEASONAL_FOREST: return var2 < -10000 ? LAND_BIRCH_FOREST : b;
    case BIOME_SAVANNA:                                   /* never close to snow: the coolest savanna is plains */
        if (t < 620) return BIOME_PLAINS;
        return H >= 85 && !amp ? LAND_SAVANNA_PLATEAU : b;
    case BIOME_DESERT:
        if (var2 <= 6000) return b;
        return H > 80 ? LAND_WOODED_BADLANDS : var > 9000 ? LAND_ERODED_BADLANDS : LAND_BADLANDS;
    case BIOME_RAINFOREST:
        if (r < 830) return LAND_SPARSE_JUNGLE;
        return var2 > 7000 ? LAND_BAMBOO_JUNGLE : var2 < -4000 ? b : LAND_JUNGLE;
    default: return b;
    }
}

#define BLEND(f) (((g00->f * (4 - fx) + g10->f * fx) * (4 - fz) + (g01->f * (4 - fx) + g11->f * fx) * fz) >> 4)

/* a column from the 4 grid points around it; fx, fz 0..3 */
static void col_calc(uint64_t seed, const GPt *g00, const GPt *g10, const GPt *g01, const GPt *g11, int fx, int fz,
                     int32_t x, int32_t z, ColR *o)
{
    int32_t h16, riv, cont, amp16, v, land;
    uint32_t j;
    int H;
    if (G12) { g12_col(seed, g00, g10, g01, g11, fx, fz, x, z, o); return; }   /* 1.9.8 */
    land = h16 = BLEND(h16); riv = BLEND(riv); cont = BLEND(cont); amp16 = BLEND(amp16);
    j = h3(seed, x >> 1, 0, z >> 1, S_JIT);
    v = riv < 0 ? -riv : riv;
    if (v < WV) {                                         /* rivers: down to the sea, a valley either side */
        int32_t rh = (SEA6 - 1) * 16 - (v < WC ? (((WC - v) * 93) >> 8) : 0);
        if (v >= WC && h16 > (SEA6 - 1) * 16) rh = (SEA6 - 1) * 16 + (((h16 - (SEA6 - 1) * 16) * fade(((v - WC) * 83) >> 8)) >> 8);
        if (rh < h16) h16 = rh;
    }
    H = (h16 + 8) >> 4;
    o->H2 = H;
    o->river = v < WC && land >= (SEA6 - 1) * 16;
    amp16 = (amp16 * clampi((H - (SEA6 + 6)) * 32, 0, 256)) >> 8;
    if (H + ((amp16 + 15) >> 4) > (G9 ? TOP9 - 2 : 124)) amp16 = ((G9 ? TOP9 - 2 : 124) - H) * 16;
    o->amp16 = amp16 < 0 ? 0 : amp16;
    o->cont = cont;
    o->temp = BLEND(temp) + (int)(j & 15) - 8;            /* a little jitter, so borders are not smooth lines */
    o->rain = BLEND(rain) + (int)((j >> 4) & 15) - 8;
    if (G10) {                                            /* 1.7.2: terrain 10's lands, and its cold shores */
        int ts = BLEND(ts);
        if (o->river) o->biome = o->temp < 330 ? LAND_FROZEN_RIVER : BIOME_RIVER;
        else if (H < SEA6 && cont < -1000 && o->temp >= 330) o->biome = BIOME_OCEAN;
        else if (H >= SEA6 && H <= SEA6 + 1 && cont < -1200 && cont >= -5200)
            o->biome = BLEND(ero) < -4000 ? LAND_STONY_SHORE : o->temp < 330 ? LAND_SNOWY_BEACH : BIOME_BEACH;
        else {
            o->biome = land10(o->temp, o->rain, BLEND(ero), cont, H, o->amp16, BLEND(var), BLEND(var2));
            if (o->biome == BIOME_SWAMP && H > SEA6 + 8) o->biome = BIOME_FOREST;
        }
        o->biome = g6_land_fit(o->biome, ts);
    } else if (o->river) o->biome = BIOME_RIVER;
    else if (H < SEA6 && cont < -1000 && o->temp >= 330) o->biome = BIOME_OCEAN;   /* colder seas freeze */
    else if (H >= SEA6 && H <= SEA6 + 1 && cont < -1200 && o->temp >= 330 && !o->amp16) o->biome = BIOME_BEACH;
    else {
        o->biome = g6_climate_biome(o->temp, o->rain);
        if (o->biome == BIOME_SWAMP && H > SEA6 + 8) o->biome = BIOME_FOREST;
    }
}

/* the 3D noise of one column, blended from its 4 lattice columns */
typedef struct { int H, amp16; int32_t ny[Y3_N9]; } Col3;

/* 1.9.8: only as much of it as can matter: between y0 and y1, for heights from the ground's lowest to its highest */
static void col3_blend(const int16_t *c00, const int16_t *c10, const int16_t *c01, const int16_t *c11, int fx, int fz, int y0, int y1, Col3 *o)
{
    int j = y0 > Y3_0 ? (y0 - Y3_0) >> 3 : 0, n = G9 ? Y3_N9 : Y3_N, n1 = ((y1 - Y3_0) >> 3) + 2;
    if (n > n1) n = n1;
    for (; j < n; j++) {
        int32_t a = c00[j] + (((c10[j] - c00[j]) * fx) >> 2), b = c01[j] + (((c11[j] - c01[j]) * fx) >> 2);
        o->ny[j] = a + (((b - a) * fz) >> 2);
    }
}

static inline int solid3(const Col3 *c, int y)
{
    int32_t n;
    int j;
    if (y <= FLAT3 || !c->amp16) return y <= c->H;
    j = (y - Y3_0) >> 3;
    n = c->ny[j] + (((c->ny[j + 1] - c->ny[j]) * ((y - Y3_0) & 7)) >> 3);
    if (n > 0) n >>= 2;                                  /* it mostly cuts into the ground: few loose lumps */
    return (c->H - y) * 16 + 8 + ((n * c->amp16) >> 15) > 0;
}

/* 1.9.8: how far the 3D noise can move a column's ground either way: at H - reach3 and under all is solid, over H + reach3 none is */
static inline int reach3(int amp16) { return (amp16 + 15) >> 4; }

/* the highest solid block of a column */
static int top3(const Col3 *c)
{
    int b, hi, lo, y;
    if (!c->amp16) return c->H;
    b = reach3(c->amp16);
    hi = c->H + b + 1 < (G9 ? TOP9 - 1 : WORLD_H - 1) ? c->H + b + 1 : (G9 ? TOP9 - 1 : WORLD_H - 1);
    lo = c->H - b > FLAT3 + 1 ? c->H - b : FLAT3 + 1;
    for (y = hi; y >= lo; y--) if (solid3(c, y)) return y;
    return lo - 1;
}

/* ---- the column cache: everything the 8 sections of a column share ---- */
enum { TK_OAK, TK_BIRCH, TK_SPRUCE, TK_BIG, TK_15 };   /* 1.5: TK_15 + a TS_ kind of tree.c, terrain 8 only */
int g6_gen = 7;                       /* 1.5: the terrain being made (gen_section sets it), 8 for the new woods */
typedef struct { int16_t x, z, h; uint8_t kind, trunk, vines; uint32_t r; } Tree;   /* vines: 1.6.3, a swamp oak's */

typedef struct {
    G6Col c;                          /* first: what gen6.h shows */
    uint32_t used;
    int gen;                          /* 1.5: 0 for 6 and 7, 1 for 8 (only the trees differ); 1.6.3: 2 for 9 */
    int lat_ok, ntree;
    GPt g[GN][GN];                    /* [z][x], x and z from -8 */
    int16_t lat[GN][GN][Y3_N9];
    int16_t amp[18][18], h2[18][18];  /* the ring's 3D strength and 2D height */
    uint8_t rb[18][18];               /* the ring's biomes */
    uint8_t lo[18][18], hi[18][18];   /* tree blocks above the ground: lowest and highest y, 0 for none */
    bid_t top[16][16], under[16][16];
    uint8_t udeep[16][16], sdeep[16][16];   /* under blocks, then sandstone, in blocks */
    bid_t plant[16][16];              /* B_AIR for none */
    uint8_t ph[16][16];               /* its height */
    uint8_t snow[16][16];             /* thin snow on the ground (1) or on a tree (2) */
    int16_t h16[18][18];              /* 1.9.8: terrain 12: the ring's 2D height in 16ths */
    uint8_t rock[16][16];             /* what its cliffs are made of */
    uint8_t ice[16][16];              /* g12_ice's answer for each spot of cold sea; until ice_ok, how cold it is */
    int ice_ok, ice_any;
    Tree tree[64];
} Col;

#define NCOL 3
static Col cols[NCOL];
static uint32_t col_clock;

static void col_rel(const Col *k, uint64_t seed, int x, int z, ColR *o)   /* x, z from -8 to 23 */
{
    int gx = (x + 8) >> 2, gz = (z + 8) >> 2;
    col_calc(seed, &k->g[gz][gx], &k->g[gz][gx + 1], &k->g[gz + 1][gx], &k->g[gz + 1][gx + 1], x & 3, z & 3,
             k->c.cx * 16 + x, k->c.cz * 16 + z, o);
}

/* 1.7.3: terrain 10's eroded badlands stand tall spires on plain ground, up to 30 blocks over it */
static int spire(uint64_t seed, int32_t X, int32_t Z, const ColR *r)
{
    int32_t a, b;
    if (!G10 || r->biome != LAND_ERODED_BADLANDS || r->amp16 || r->H2 < SEA6 + 3) return 0;
    a = pn2(seed, X, Z, 3, S_SPIRE) + pn2(seed, X, Z, 2, S_SPIRE + 1) / 3;
    if (a < 11000) return 0;
    b = pn2(seed, X, Z, 6, S_SPIRE + 2);                 /* some stretches carry tall ones, some only stubs */
    a = (a - 11000) / (b > 0 ? 400 : 850);
    return a > 30 ? 30 : a;
}

static int top_rel(const Col *k, uint64_t seed, int x, int z, ColR *r)
{
    Col3 c3;
    int gx = (x + 8) >> 2, gz = (z + 8) >> 2;
    col_rel(k, seed, x, z, r);
    c3.H = r->H2; c3.amp16 = r->amp16;
    if (r->amp16) col3_blend(k->lat[gz][gx], k->lat[gz][gx + 1], k->lat[gz + 1][gx], k->lat[gz + 1][gx + 1], x & 3, z & 3,
                             r->H2 - reach3(r->amp16), r->H2 + reach3(r->amp16) + 1, &c3);
    return top3(&c3) + spire(seed, k->c.cx * 16 + x, k->c.cz * 16 + z, r);
}

/* a point query, outside any column */
static int point(uint64_t seed, int32_t x, int32_t z, ColR *r)
{
    int32_t gx = x >> 2, gz = z >> 2;
    GPt g00 = grid_point(seed, gx, gz), g10 = grid_point(seed, gx + 1, gz);
    GPt g01 = grid_point(seed, gx, gz + 1), g11 = grid_point(seed, gx + 1, gz + 1);
    Col3 c3;
    col_calc(seed, &g00, &g10, &g01, &g11, x & 3, z & 3, x, z, r);
    c3.H = r->H2; c3.amp16 = r->amp16;
    if (r->amp16) {
        int16_t c[4][Y3_N9];
        int i, j, n = G9 ? Y3_N9 : Y3_N, y0 = r->H2 - reach3(r->amp16), y1 = r->H2 + reach3(r->amp16) + 1, j0 = y0 > Y3_0 ? (y0 - Y3_0) >> 3 : 0;
        if (n > ((y1 - Y3_0) >> 3) + 2) n = ((y1 - Y3_0) >> 3) + 2;
        for (i = 0; i < 4; i++) for (j = j0; j < n; j++) c[i][j] = lat_val(seed, gx + (i & 1), j + (Y3_0 >> 3), gz + (i >> 1));
        col3_blend(c[0], c[1], c[2], c[3], x & 3, z & 3, y0, y1, &c3);
    }
    return top3(&c3) + spire(seed, x, z, r);
}

int g6_surface(uint64_t seed, int32_t x, int32_t z) { ColR r; return point(seed, x, z, &r); }

/* 1.9.8: what lies on terrain 12's sea or lake there, as g12_ice, without loading land: 0 for open water, or no water */
int g6_sea_ice(uint64_t seed, int32_t x, int32_t z)
{
    ColR r;
    int H = point(seed, x, z, &r);
    if (!G12 || H >= SEA6 || !r.cold) return 0;
    return r.biome == LAND_FROZEN_RIVER ? 1 : g12_ice(seed, x, z, SEA6 - H, r.cold);
}

int g6_biome(uint64_t seed, int32_t x, int32_t z)
{
    int32_t gx = x >> 2, gz = z >> 2;
    GPt g00 = grid_point(seed, gx, gz), g10 = grid_point(seed, gx + 1, gz);
    GPt g01 = grid_point(seed, gx, gz + 1), g11 = grid_point(seed, gx + 1, gz + 1);
    ColR r;
    col_calc(seed, &g00, &g10, &g01, &g11, x & 3, z & 3, x, z, &r);
    return r.biome;
}

/* 0.9.6: the biome the climate alone gives at a grid point (no rivers, seas, beaches or jitter), one lookup in the
 * grid's cache: for the grass and leaf colours (tint.c), which blend many of them */
int g6_grid_biome(uint64_t seed, int32_t gx, int32_t gz)
{
    GPt g = grid_point(seed, gx, gz);
    if (G12) { int H = (g.h16 + 8) >> 4; return g12_fit(g12_land(g.temp, g.rain, g.cont, H, g.mt, g.ero, g.var, g.var2, g.ts), g.ts); }   /* 1.9.8 */
    if (G10) return g6_land_fit(land10(g.temp, g.rain, g.ero, g.cont, (g.h16 + 8) >> 4, g.amp16, g.var, g.var2), g.ts);   /* 1.7.2 */
    return g6_climate_biome(g.temp, g.rain);
}

/* ---- trees ---- */
typedef struct { bid_t *out; int oy; Col *k; } Emit;
enum { PUT_LEAF, PUT_LOG, PUT_BRANCH, PUT_DIRT, PUT_VINE };
#define Y_TOP (Y0_OF(g6_gen) + HEIGHT_OF(g6_gen))   /* 1.6.3: above the highest block */

/* into a section (out), or into the ring's record of tree blocks above the ground (k). Leaves only fill air, a trunk
 * goes anywhere above its own ground, a branch into air, leaves or plants. The record keeps exactly the cells that
 * end up holding a tree block, since above the ground there is only air, water (left out) and other trees */
static void emit(Emit *e, int x, int y, int z, bid_t id, int how)
{
    if (y < 0 || y >= Y_TOP) return;
    if (e->out) {
        bid_t *c;
        int ly = y - e->oy;
        if (x < 0 || x > 15 || z < 0 || z > 15 || ly < 0 || ly > 15) return;
        c = &e->out[CIDX(x, ly, z)];
        if (how == PUT_LEAF || how == PUT_VINE) { if (*c == B_AIR) *c = id; }
        else if (how == PUT_BRANCH) { if (*c == B_AIR || IS_LEAVES(state_base(*c)) || (BLOCKS[*c].flags & BF_PLANT)) *c = id; }
        else *c = id;
    } else {
        Col *k = e->k;
        int i = z + 1, j = x + 1;
        if (how == PUT_DIRT || x < -1 || x > 16 || z < -1 || z > 16) return;
        if (y <= k->c.h[i][j] || (k->c.wet[i][j] && y <= SEA6)) return;
        if (!k->lo[i][j] || y < k->lo[i][j]) k->lo[i][j] = (uint8_t)y;
        if (y > k->hi[i][j]) k->hi[i][j] = (uint8_t)y;
    }
}

static void emit15(void *ctx, int x, int y, int z, bid_t id, int how)
{
    emit((Emit *)ctx, x, y, z, id, how == TP_LEAF ? PUT_LEAF : how == TP_BRANCH ? PUT_BRANCH : PUT_LOG);
}

static void tree_emit(const Tree *t, Emit *e)
{
    int x = t->x, z = t->z, h = t->h, T = t->trunk, dy, a, b;
    if (t->kind >= TK_15) { tree_shape(t->kind - TK_15, t->r, x, h, z, emit15, e); return; }   /* 1.5, terrain 8 */
    if (t->kind == TK_BIG) {                            /* gen.c's big oak shape */
        BigOak o;
        int c, s, bx, by, bz;
        big_oak_shape(t->r, &o);
        for (c = 0; c < o.n; c++) for (dy = -1; dy <= 2; dy++) for (b = -2; b <= 2; b++) for (a = -2; a <= 2; a++)
            if (big_oak_leaf(a, dy, b)) emit(e, x + o.c[c][0] + a, h + o.c[c][1] + dy, z + o.c[c][2] + b, B_LEAVES, PUT_LEAF);
        for (c = 1; c < o.n; c++) for (s = 1; big_oak_branch(&o, c, s, &bx, &by, &bz); s++)
            emit(e, x + bx, h + by, z + bz, B_LOG, PUT_BRANCH);
        for (dy = 1; dy <= o.trunk; dy++) emit(e, x, h + dy, z, B_LOG, PUT_LOG);
    } else if (t->kind == TK_SPRUCE) {
        /* a tip, a cross, then full 3 x 3 and rounded 5 x 5 layers by turns, down to 3 above the ground */
        int k;
        emit(e, x, h + T + 1, z, B_SPRUCE_LEAVES, PUT_LEAF);
        for (dy = T, k = 0; dy >= 3; dy--, k++) {
            int r = (k & 1) ? 2 : 1;
            for (b = -r; b <= r; b++) for (a = -r; a <= r; a++) {
                int corner = (a == r || a == -r) && (b == r || b == -r);
                if (corner && (r == 2 || k == 0)) continue;
                emit(e, x + a, h + dy, z + b, B_SPRUCE_LEAVES, PUT_LEAF);
            }
        }
        for (dy = 1; dy <= T; dy++) emit(e, x, h + dy, z, B_SPRUCE_LOG, PUT_LOG);
    } else {                                            /* oak and birch: two wide layers, two narrow, some corners off */
        bid_t log = t->kind == TK_BIRCH ? B_BIRCH_LOG : B_LOG, leaves = t->kind == TK_BIRCH ? B_BIRCH_LEAVES : B_LEAVES;
        for (dy = T - 2; dy <= T + 1; dy++) {
            int r = dy < T ? 2 : 1;
            for (b = -r; b <= r; b++) for (a = -r; a <= r; a++) {
                int corner = (a == r || a == -r) && (b == r || b == -r);
                if (corner && (dy == T + 1 || ((t->r >> ((dy - T + 2) * 4 + (a > 0) * 2 + (b > 0))) & 1))) continue;
                emit(e, x + a, h + dy, z + b, leaves, PUT_LEAF);
            }
        }
        for (dy = 1; dy <= T; dy++) emit(e, x, h + dy, z, log, PUT_LOG);
        if (t->vines) {                                 /* 1.6.3: terrain 9's swamp oaks: vines down the sides of the wide layers */
            static const char *const FACE[4] = { "facing=east", "facing=west", "facing=south", "facing=north" };
            int s;
            for (s = 0; s < 4; s++) for (a = -2; a <= 2; a++) {
                uint32_t q = h3(t->r, x * 8 + s, a, z, 0x5157);
                int vx = x + (s == 0 ? 3 : s == 1 ? -3 : a), vz = z + (s == 2 ? 3 : s == 3 ? -3 : a), n = 1 + (int)(q >> 8 & 3), k;
                bid_t v;
                if (a == -2 || a == 2 || (q & 3) == 0) continue;    /* not under a corner that may be missing; 3 in 4 hang */
                v = (bid_t)state_with(B_VINE, FACE[s]);
                for (k = 0; k < n; k++) emit(e, vx, h + T - 1 - k, vz, v, PUT_VINE);
            }
        }
    }
    emit(e, x, h, z, B_DIRT, PUT_DIRT);
}

/* trees per 5 x 5 cell, in percent, by land (1.7.1: its row) */
static int tree_chance(int b) { int t = LANDS[b].trees; return G12 && t >= 30 ? t - t / (t >= 50 ? 5 : 8) : t; }   /* 1.9.8: forests a little thinner, the thickest most */
static int grassy(int b) { return LANDS[b].flags & LF_GRASSY; }

static int32_t floor5(int32_t v) { return v >= 0 ? v / 5 : -((-v + 4) / 5); }

static void find_trees(Col *k, uint64_t seed)
{
    int g8 = k->gen, m = g8 ? 7 : 5;                    /* 1.5: terrain 8's trees reach 7 out, so look 2 further */
    int32_t ox = k->c.cx * 16, oz = k->c.cz * 16, i0 = floor5(ox - m), j0 = floor5(oz - m), i1 = floor5(ox + 15 + m), j1 = floor5(oz + 15 + m), i, j;
    k->ntree = 0;
    for (j = j0; j <= j1; j++) for (i = i0; i <= i1; i++) {
        uint32_t c = h3(seed, i, 9, j, S_TREE), s;
        int x = i * 5 + (int)(c & 3) - ox, z = j * 5 + (int)((c >> 2) & 3) - oz, H, d, steep = 0, T, kind;
        ColR r, rn;
        Tree *t;
        if (x < -m || x > 15 + m || z < -m || z > 15 + m || k->ntree >= 64) continue;
        col_rel(k, seed, x, z, &r);
        if (k->gen >= 3 && r.biome == LAND_ICE_SPIKES) {   /* 1.7.5: spikes of packed ice, placed as trees are */
            if (pick(c >> 8, 100) >= 12) continue;
            H = top_rel(k, seed, x, z, &r);
            s = h3(seed, ox + x, 10, oz + z, S_TREE + 1);
            if (H < SEA6 + 1 || g6_open(seed, ox + x, H, oz + z)) continue;
            t = &k->tree[k->ntree++];
            t->x = (int16_t)x; t->z = (int16_t)z; t->h = (int16_t)H; t->kind = (uint8_t)(TK_15 + TS_ICE_SPIKE);
            t->trunk = (uint8_t)tree_height(TS_ICE_SPIKE, s); t->r = s; t->vines = 0;
            continue;
        }
        if (pick(c >> 8, 100) >= tree_chance(r.biome) + (g8 && BASE(r.biome) == BIOME_SAVANNA ? 6 : 0) - (g8 && BASE(r.biome) == BIOME_RAINFOREST ? 15 : 0)) continue;
        H = top_rel(k, seed, x, z, &r);
        s = h3(seed, ox + x, 10, oz + z, S_TREE + 1);
        T = 4 + pick(s, 3);
        switch (BASE(r.biome)) {
        case BIOME_TAIGA: case BIOME_TUNDRA: kind = TK_SPRUCE; T = 6 + (int)(s & 3); break;
        case BIOME_FOREST: kind = pick(s >> 8, 10) < 2 ? TK_BIRCH : pick(s >> 8, 10) == 2 ? TK_BIG : TK_OAK; break;
        case BIOME_RAINFOREST: kind = pick(s >> 8, 3) == 0 ? TK_BIG : TK_OAK; T += 1; break;
        case BIOME_SEASONAL_FOREST: kind = pick(s >> 8, 10) == 0 ? TK_BIRCH : pick(s >> 8, 10) == 1 ? TK_BIG : TK_OAK; break;
        default: kind = pick(s >> 8, 10) == 0 ? TK_BIG : TK_OAK; break;
        }
        if (kind == TK_BIRCH) T += 1;
        if (g8) {                                       /* 1.5: terrain 8, the right trees in their places */
            int32_t X = ox + x, Z = oz + z;
            int dark = BASE(r.biome) == BIOME_FOREST && h3(seed, X >> 5, 13, Z >> 5, S_TREE + 2) % 10 < 4;   /* thick patches of dark oak */
            int t15 = -1;
            if (BASE(r.biome) == BIOME_RAINFOREST) t15 = pick(s >> 12, 5) == 0 ? TS_JUNGLE_BIG : TS_JUNGLE;
            else if (BASE(r.biome) == BIOME_SAVANNA) t15 = TS_ACACIA;
            else if (dark && pick(s >> 12, 10) < 6) t15 = pick(s >> 16, 3) == 0 ? TS_DARK_OAK : TS_DARK_OAK_BIG;
            if (t15 >= 0) { kind = TK_15 + t15; T = tree_height(t15, s); }
        }
        if (k->gen >= 3 && LANDS[r.biome].mix != MIX_BETA) {   /* 1.7.2: terrain 10, each land's own trees */
            int t15 = -1;
            T = 4 + pick(s, 3);
            switch (LANDS[r.biome].mix) {
            case MIX_FOREST: kind = pick(s >> 8, 10) < 2 ? TK_BIRCH : pick(s >> 8, 10) == 2 ? TK_BIG : TK_OAK; break;
            case MIX_BIRCH: kind = TK_BIRCH; break;
            case MIX_TALL_BIRCH: kind = TK_BIRCH; T += 2 + pick(s >> 20, 3); break;
            case MIX_DARK:
                if (pick(s >> 12, 10) < 8) t15 = pick(s >> 16, 3) == 0 ? TS_DARK_OAK : TS_DARK_OAK_BIG;
                else kind = pick(s >> 16, 4) == 0 ? TK_BIG : TK_OAK;
                break;
            case MIX_JUNGLE: case MIX_BAMBOO: t15 = pick(s >> 12, 5) == 0 ? TS_JUNGLE_BIG : TS_JUNGLE; break;
            case MIX_ACACIA: t15 = TS_ACACIA; break;
            case MIX_SPRUCE: kind = TK_SPRUCE; T = 6 + (int)(s & 3); break;
            case MIX_PINE: kind = TK_SPRUCE; T = 8 + (int)(s & 3); break;
            case MIX_MIXED: kind = pick(s >> 8, 3) == 0 ? TK_OAK : TK_SPRUCE; if (kind == TK_SPRUCE) T = 6 + (int)(s & 3); break;
            default: kind = pick(s >> 8, 10) == 0 ? TK_BIG : TK_OAK; break;
            }
            if (kind == TK_BIRCH) T += 1;
            {
                uint32_t s2 = (s ^ (s >> 15)) * 2246822519u;    /* a hash of its own for these choices */
                if (LANDS[r.biome].mix == MIX_PINE && pick(s2 >> 16, 3) == 0)   /* 1.7.5: giants in the old forests, */
                    t15 = r.biome == LAND_GIANT_TAIGA ? (s2 >> 24 & 3) == 0 ? TS_TALL_PINE : TS_TALL_SPRUCE : r.biome == LAND_OLD_PINE ? TS_GIANT_PINE : TS_GIANT_SPRUCE;
                if (LANDS[r.biome].mix == MIX_PINE && pick(s2 >> 16, 3) == 1 && pick(s2, 5) == 0) t15 = TS_BOULDER;   /* mossy boulders, */
                else if ((t15 < 0 || t15 == TS_JUNGLE) && pick(s2, 14) == 13 && LANDS[r.biome].mix != MIX_ACACIA && LANDS[r.biome].mix != MIX_DARK)
                t15 = kind == TK_BIRCH ? TS_FALLEN_BIRCH : kind == TK_SPRUCE ? TS_FALLEN_SPRUCE   /* and now and then a fallen tree */
                    : LANDS[r.biome].mix == MIX_JUNGLE || LANDS[r.biome].mix == MIX_BAMBOO ? TS_FALLEN_JUNGLE : TS_FALLEN_OAK;
            }
            if (t15 >= 0) { kind = TK_15 + t15; T = tree_height(t15, s); }
        }
        if (kind == TK_BIG) { BigOak o; big_oak_shape(s ^ 0x5A5A5A5Au, &o); T = o.trunk + 3; }
        if (H < SEA6 + 2 || H >= (G12 ? 182 : k->gen >= 2 ? 170 : 106) || H + T + 4 > Y_TOP - 1 || !grassy(r.biome)) continue;
        if (k->gen >= 3 && r.biome == LAND_WOODED_BADLANDS && H < 88) continue;   /* 1.7.3: its wood grows only up high */
        for (d = 0; d < 4; d++) {                       /* no trees on stone cliffs */
            int nh = top_rel(k, seed, x + (d == 0) - (d == 1), z + (d == 2) - (d == 3), &rn);
            if (nh - H >= 3 || H - nh >= 3) steep = 1;
        }
        if (steep || g6_open(seed, ox + x, H, oz + z)) continue;
        if (kind >= TK_15 + TS_FALLEN_OAK && kind <= TK_15 + TS_FALLEN_JUNGLE) {   /* 1.7.5: a fallen log needs level ground */
            static const int8_t FX[4] = { 1, -1, 0, 0 }, FZ[4] = { 0, 0, 1, -1 };
            int d2 = (int)((s >> 2) % 4u), len = 4 + (int)((s >> 4) % 3u), gap = 1 + (int)((s >> 7) % 2u), q2, flat = 1;
            for (q2 = 1; q2 <= gap + len && flat; q2++)
                flat = top_rel(k, seed, x + FX[d2] * q2, z + FZ[d2] * q2, &rn) == H && !g6_open(seed, ox + x + FX[d2] * q2, H, oz + z + FZ[d2] * q2);
            if (!flat) continue;
        }
        if (G12 && gen_place_clears(seed, 12, ox + x, oz + z, kind >= TK_15 + TS_FALLEN_OAK && kind <= TK_15 + TS_FALLEN_JUNGLE ? 8 : kind == TK_15 + TS_BOULDER ? 3 : 2)) continue;   /* 1.9.8 */
        t = &k->tree[k->ntree++];
        t->x = (int16_t)x; t->z = (int16_t)z; t->h = (int16_t)H; t->kind = (uint8_t)kind; t->trunk = (uint8_t)T;
        t->r = kind == TK_BIG ? s ^ 0x5A5A5A5Au : kind >= TK_15 ? s : h3(seed, ox + x, 11, oz + z, S_LEAF);
        t->vines = (uint8_t)(k->gen >= 2 && kind == TK_OAK && BASE(r.biome) == BIOME_SWAMP);   /* 1.6.3 */
    }
}

/* ---- surface blocks and plants ---- */
/* 1.9.8: terrain 12's (gen12.c), from the slope of the land and not only its steps */
static void surface12(Col *k, uint64_t seed, int x, int z)
{
    G12Top t;
    const int16_t (*h)[18] = (const int16_t (*)[18])k->c.h, (*f)[18] = (const int16_t (*)[18])k->h16;
    const uint8_t (*w)[18] = (const uint8_t (*)[18])k->c.wet;
    int i = z + 1, j = x + 1, H = h[i][j], sx = f[i][j + 1] - f[i][j - 1], sz = f[i + 1][j] - f[i - 1][j], rise = 0, d;
    if (sx < 0) sx = -sx;
    if (sz < 0) sz = -sz;
#define RISE(v) (d = (v) - H, d = d < 0 ? -d : d, rise = d > rise ? d : rise)
    RISE(h[i][j + 1]); RISE(h[i][j - 1]); RISE(h[i + 1][j]); RISE(h[i - 1][j]);
#undef RISE
    g12_surface(seed, k->c.cx * 16 + x, k->c.cz * 16 + z, H, k->c.biome[z][x], sx > sz ? sx + sz / 2 : sz + sx / 2, rise,
                w[i][j + 1] | w[i][j - 1] | w[i + 1][j] | w[i - 1][j], k->rock[z][x], &t);
    k->top[z][x] = t.top; k->under[z][x] = t.under; k->udeep[z][x] = (uint8_t)t.ud; k->sdeep[z][x] = (uint8_t)t.sd;
}

static void surface(Col *k, uint64_t seed, int x, int z)
{
    int32_t X = k->c.cx * 16 + x, Z = k->c.cz * 16 + z;
    int H = k->c.h[z + 1][x + 1], b = k->c.biome[z][x], d, steep = 0, shore = 0, ud = 3, sd = 0;
    uint32_t r = h3(seed, X >> 1, 12, Z >> 1, S_GRAV);
    bid_t top = B_GRASS, under = B_DIRT;
    for (d = 0; d < 4; d++) {
        int nx = x + 1 + (d == 0) - (d == 1), nz = z + 1 + (d == 2) - (d == 3), nh = k->c.h[nz][nx];
        if (nh - H >= 3 || H - nh >= 3) steep = 1;
        if (k->c.wet[nz][nx]) shore = 1;
    }
    if (H < SEA6) {                                /* under water: sand and gravel beds, clay in the shallows */
        if (BASE(b) == BIOME_RIVER) top = under = (r & 3) == 0 ? B_GRAVEL : B_SAND;
        else if (BASE(b) == BIOME_OCEAN) top = under = H < SEA6 - 14 ? ((r & 1) ? B_GRAVEL : B_SAND) : (pick(r >> 8, 7) == 0 ? B_GRAVEL : B_SAND);
        else if (BASE(b) == BIOME_SWAMP) top = under = B_DIRT;
        else top = under = (r & 7) == 0 ? B_GRAVEL : B_SAND;
        ud = 2;
        if (H >= SEA6 - 6 && BASE(b) != BIOME_RIVER && pn2(seed, X, Z, 3, S_CLAY) < -9000) top = under = B_CLAY;
    } else if (steep && H > SEA6 + 2) {
        top = under = B_STONE;                           /* bare cliffs */
    } else if (BASE(b) == BIOME_BEACH) {
        top = under = pn2(seed, X, Z, 4, S_GRAV + 1) > 9000 ? B_GRAVEL : B_SAND;   /* some gravel beaches */
        sd = 2;
    } else if (BASE(b) == BIOME_DESERT || BASE(b) == BIOME_ICE_DESERT) {
        top = under = B_SAND; ud = 4; sd = 3;
    } else if (shore && H <= SEA6 + 1 && !snowy(b) && BASE(b) != BIOME_SWAMP) {
        top = under = B_SAND; sd = 1;                    /* river and lake banks */
    } else if (H >= 106) {
        top = under = B_STONE;                           /* bare peaks */
    }
    if (G10 && H >= SEA6) {                        /* 1.7.3: terrain 10, each land's own ground */
        int32_t n = pn2(seed, X, Z, 3, S_SOIL), m = pn2(seed, X, Z, 2, S_SOIL + 1);
        switch (b) {
        case LAND_BADLANDS: case LAND_ERODED_BADLANDS: case LAND_WOODED_BADLANDS:
            /* bands of coloured clay all the way down to the sea, red sand on the low flats, a grassy wood up high */
            top = under = B_TERRACOTTA; ud = clampi(H - (SEA6 - 12), 3, 120); sd = 0;
            if (b == LAND_WOODED_BADLANDS && H >= 88 && !steep) top = n > 4000 ? B_COARSE_DIRT : B_GRASS;
            else if (!steep && H <= SEA6 + 6 + (int)(r & 3)) top = B_RED_SAND;
            break;
        case LAND_OLD_PINE: case LAND_OLD_SPRUCE:      /* the forest floor: podzol, worn bare in places */
            if (!steep && H < 106) top = n > 9000 ? B_COARSE_DIRT : m < 6000 ? B_PODZOL : B_GRASS;
            break;
        case LAND_BAMBOO_JUNGLE:
            if (!steep && n > 3000) top = B_PODZOL;
            break;
        case LAND_STONY_SHORE: top = under = B_STONE; sd = 0; break;
        case LAND_MUSHROOM_FIELDS: top = B_MYCELIUM; under = B_DIRT; ud = 3; break;
        case LAND_ICE_SPIKES: top = B_SNOW; under = B_DIRT; ud = 3; sd = 0; break;
        case LAND_GRAVELLY_HILLS: if (n > -3000 || steep) { top = under = B_GRAVEL; ud = 3; } break;
        case LAND_WINDSWEPT_HILLS: case LAND_WINDSWEPT_FOREST: if (!steep && n > 11000) top = under = B_STONE; break;
        case LAND_WINDSWEPT_SAVANNA:
            if (!steep && n > 12000) top = under = B_STONE;
            else if (!steep && m > 6000) top = B_COARSE_DIRT;
            break;
        case LAND_GROVE:                                /* snow drifts in the open, snowy grass under the firs */
            if (steep || n > 0) { top = B_SNOW; under = B_STONE; ud = 1; }
            break;
        case LAND_SNOWY_SLOPES: case LAND_JAGGED_PEAKS:  /* snow lies deep, the steepest crags stay bare */
            if (!steep || b == LAND_SNOWY_SLOPES) { top = B_SNOW; under = steep ? B_STONE : B_SNOW; ud = 2; }
            break;
        default: break;
        }
        if ((b == LAND_SNOWY_SLOPES || b == LAND_GROVE) && !steep && pn2(seed, X, Z, 2, S_SOIL + 2) > 13000) {
            top = under = B_POWDER_SNOW; ud = 2;         /* 1.7.6: pockets of powder snow, two deep, to fall into */
        }
        switch (b) {
        case LAND_FROZEN_PEAKS:                          /* snow, with packed ice where the wind scoured it */
            top = n > 5000 ? B_PACKED_ICE : B_SNOW; under = top == B_PACKED_ICE || m > 8000 ? B_PACKED_ICE : B_SNOW; ud = 2;
            break;
        case LAND_STONY_PEAKS: top = under = n > 12000 ? B_GRAVEL : B_STONE; break;
        default: break;
        }
    }
    k->top[z][x] = top; k->under[z][x] = under; k->udeep[z][x] = (uint8_t)ud; k->sdeep[z][x] = (uint8_t)sd;
}

static int plant_rate(int b, int what)   /* per mille: 0 tall grass and ferns, 1 flowers (1.7.1: the land's row) */
{
    if (G12 && b == LAND_MEADOW && !what) return 300;    /* 1.9.8: wide meadows now: as much grass as the Plains, and more flowers */
    return what ? LANDS[b].flowers : LANDS[b].grass;
}

/* 1.7.4: terrain 10's flowers, from each land's own list. Beta's own five lands keep the rose and the dandelion */
static bid_t flower10(uint64_t seed, int b, int32_t X, int32_t Z, uint32_t r)
{
    static const bid_t PLAIN[] = { B_DANDELION, B_POPPY, B_DANDELION, B_POPPY, B_AZURE_BLUET, B_OXEYE_DAISY, B_CORNFLOWER },
        MEADOW[] = { B_ALLIUM, B_AZURE_BLUET, B_OXEYE_DAISY, B_CORNFLOWER, B_POPPY, B_DANDELION },
        WOOD[] = { B_POPPY, B_DANDELION, B_POPPY, B_LILY_OF_THE_VALLEY },
        ALL[] = { B_DANDELION, B_POPPY, B_BLUE_ORCHID, B_ALLIUM, B_AZURE_BLUET, B_RED_TULIP, B_ORANGE_TULIP, B_WHITE_TULIP,
                  B_PINK_TULIP, B_OXEYE_DAISY, B_CORNFLOWER, B_LILY_OF_THE_VALLEY },
        HILL[] = { B_POPPY, B_DANDELION, B_CORNFLOWER }, WARM[] = { B_DANDELION, B_POPPY };
    const bid_t *list = WARM;
    int n = 2;
#define USE(a) (list = (a), n = (int)(sizeof(a) / sizeof((a)[0])))
    if (b == BIOME_RAINFOREST || b == BIOME_SEASONAL_FOREST || b == BIOME_SHRUBLAND || b == BIOME_TUNDRA || b == BIOME_ICE_DESERT)
        return (r >> 31) ? B_DANDELION : B_ROSE;
    switch (b) {
    case BIOME_SWAMP: return B_BLUE_ORCHID;
    case LAND_MEADOW: USE(MEADOW); break;
    case LAND_FLOWER_FOREST: USE(ALL); break;
    case BIOME_PLAINS: case LAND_SUNFLOWER_PLAINS:      /* tulips grow in patches of one colour */
        if (pn2(seed, X, Z, 4, S_PATCH + 3) > 9000) return (bid_t)(B_RED_TULIP + (h3(seed, X >> 4, 17, Z >> 4, S_PATCH) & 3));
        USE(PLAIN); break;
    case BIOME_FOREST: case LAND_BIRCH_FOREST: case LAND_TALL_BIRCH: case LAND_DARK_FOREST: case LAND_SEASONAL: USE(WOOD); break;
    case LAND_WINDSWEPT_HILLS: case LAND_GRAVELLY_HILLS: case LAND_WINDSWEPT_FOREST: case LAND_GREEN_TAIGA: USE(HILL); break;
    default: break;
    }
#undef USE
    return list[pick(r >> 16, n)];
}

/* 1.7.4: which of terrain 10's lands grow two-block plants, and of what */
static bid_t tall10(int b, uint32_t r, int what)   /* what: 0 tall grass, 1 fern, 2 flower */
{
    int q = pick(r >> 9, 12);
    if (what == 2) {
        if (b == LAND_SUNFLOWER_PLAINS) return q < 6 ? B_SUNFLOWER : B_AIR;
        if (b == LAND_FLOWER_FOREST) return q < 3 ? (bid_t)(B_LILAC + q) : B_AIR;
        if (b == BIOME_FOREST || b == LAND_BIRCH_FOREST || b == LAND_DARK_FOREST) return q < 1 ? (bid_t)(B_LILAC + pick(r >> 4, 3)) : B_AIR;
        if (b == LAND_MEADOW) return q < 1 ? B_PEONY : B_AIR;
        return B_AIR;
    }
    if (what == 1) {
        int old = b == LAND_OLD_PINE || b == LAND_OLD_SPRUCE || b == LAND_GIANT_TAIGA;
        if (BASE(b) == BIOME_TAIGA || BASE(b) == BIOME_RAINFOREST) return q < (old ? 5 : 2) ? B_LARGE_FERN : B_AIR;
        return B_AIR;
    }
    if (b == BIOME_PLAINS || b == LAND_SUNFLOWER_PLAINS || b == LAND_MEADOW || BASE(b) == BIOME_SAVANNA || BASE(b) == BIOME_RAINFOREST)
        return q < 2 ? B_LONG_GRASS : B_AIR;
    return B_AIR;
}

/* 1.7.4: one to four clumps of leaf litter or wildflowers, as a state */
static bid_t clumps(bid_t base, int n)
{
    static bid_t st[2][4];
    int w = base == B_WILDFLOWERS;
    if (!st[w][0]) {
        int k;
        for (k = 0; k < 4; k++) { char p[12]; snprintf(p, sizeof(p), "amount=%d", k + 1); st[w][k] = (bid_t)state_with(base, p); }
    }
    return st[w][n & 3];
}

/* 1.7.4: terrain 10's spring plants, berry bushes and bamboo on grass or podzol: the plant, its height in n */
static bid_t spring10(const Col *k, uint64_t seed, int b, int32_t X, int32_t Z, int i, int j, int *n)
{
    uint32_t r2 = h3(seed, X, 19, Z, S_PLANT + 2);
    int q = pick(r2, 1000), H = k->c.h[i][j], shade = k->hi[i][j] > H, wood = LANDS[b].mix != MIX_BETA && LANDS[b].trees >= 30;
    *n = 1;
    if (b == LAND_BAMBOO_JUNGLE ? q < 80 : (b == LAND_JUNGLE || b == BIOME_RAINFOREST) && q < 6) {
        *n = 6 + pick(r2 >> 16, 9);                     /* thickets of bamboo, 6 to 14 tall */
        return B_BAMBOO;
    }
    if (BASE(b) == BIOME_TAIGA && pn2(seed, X, Z, 4, S_PATCH + 5) > 8000 && q < 90)
        return (bid_t)state_with(B_SWEET_BERRY_BUSH, "age=3");   /* berry patches in the conifers */
    if ((wood || b == BIOME_FOREST) && shade && q < 120) return clumps(B_LEAF_LITTER, (int)(r2 >> 20));
    if ((b == LAND_BIRCH_FOREST || b == LAND_MEADOW || b == LAND_FLOWER_FOREST || b == LAND_TALL_BIRCH) && !shade && q >= 900 && q < 960)
        return clumps(B_WILDFLOWERS, (int)(r2 >> 20));
    if ((b == BIOME_SWAMP || k->c.wet[i - 1][j] || k->c.wet[i + 1][j] || k->c.wet[i][j - 1] || k->c.wet[i][j + 1]) && !snowy(b) && q >= 960 && q < 966)
        return B_FIREFLY_BUSH;                          /* by the water */
    if ((b == BIOME_PLAINS || b == LAND_SUNFLOWER_PLAINS || b == BIOME_FOREST || b == LAND_MEADOW || BASE(b) == BIOME_SAVANNA)
        && q >= 970 && q < 974) return B_BUSH;
    return B_AIR;
}

/* what grows on top of a column of the 16 x 16, if anything (before asking whether caves took its ground) */
static void plant(Col *k, uint64_t seed, int x, int z)
{
    int32_t X = k->c.cx * 16 + x, Z = k->c.cz * 16 + z;
    int i = z + 1, j = x + 1, H = k->c.h[i][j], b = k->c.biome[z][x], d, n = 0, lo = k->lo[i][j] ? k->lo[i][j] : 255;
    uint32_t r = h3(seed, X, 14, Z, S_PLANT), q = (uint32_t)pick(r >> 4, 1000);
    bid_t top = k->top[z][x], id = B_AIR;
    k->plant[z][x] = B_AIR; k->ph[z][x] = 0;
    if (H < SEA6 || H > (G12 ? 200 : WORLD_H - 5)) return;
    if (H == SEA6 && !snowy(b) && (top == B_GRASS || top == B_SAND || top == B_DIRT) && (r & 3) == 1) {
        for (d = 0; d < 4; d++) {                       /* sugar cane beside open water */
            int ni = i + (d == 2) - (d == 3), nj = j + (d == 0) - (d == 1), nb = k->rb[ni][nj];
            if (k->c.wet[ni][nj] && (BASE(nb) == BIOME_RIVER || !snowy(nb))) n = 1;
        }
        if (n) { id = B_SUGAR_CANE; n = 1 + pick(r >> 16, 3); goto done; }
    }
    if (top == B_SAND) {
        if (BASE(b) != BIOME_DESERT) return;
        if (!(X & 1) && !(Z & 1) && q < 40) {           /* cactus: never beside another or anything solid */
            n = 1 + pick(r >> 16, 3);
            for (d = 0; d < 4; d++) {
                int ni = i + (d == 2) - (d == 3), nj = j + (d == 0) - (d == 1);
                if (BASE(k->rb[ni][nj]) != BIOME_DESERT || k->c.h[ni][nj] > H || k->c.h[ni][nj] < SEA6
                    || (k->lo[ni][nj] && k->lo[ni][nj] <= H + n)) return;
            }
            id = B_CACTUS;
        } else if (q >= 40 && q < 55) { id = B_DEAD_BUSH; n = 1; }
        else if (G10 && q >= 55 && q < 100) { id = q < 85 ? B_SHORT_DRY_GRASS : B_TALL_DRY_GRASS; n = 1; }   /* 1.7.4 */
        goto done;
    }
    if (G10 && BASE(b) == BIOME_DESERT && (top == B_RED_SAND || (top >= B_TERRACOTTA && top <= B_BLACK_TERRACOTTA))) {   /* 1.7.4: the badlands */
        n = 1;
        id = q < 10 ? B_DEAD_BUSH : q < 34 ? B_SHORT_DRY_GRASS : q < 44 ? B_TALL_DRY_GRASS : B_AIR;
        goto done;
    }
    if (G12 && top == B_MYCELIUM) { n = 1; id = q < 14 ? B_RED_MUSHROOM : q < 28 ? B_BROWN_MUSHROOM : B_AIR; goto done; }   /* 1.9.8: the mushroom islands' own */
    if (top != B_GRASS && !(G10 && top == B_PODZOL)) return;   /* 1.7.3: ferns on the podzol of old forests */
    n = 1;
    if (G10 && (id = spring10(k, seed, b, X, Z, i, j, &n)) != B_AIR) goto done;   /* 1.7.4 */
    if (k->hi[i][j] > H && lo > H + 1 && BASE(b) != BIOME_PLAINS && BASE(b) != BIOME_SAVANNA && pick(r >> 16, 10) == 0)
        id = (r >> 28) & 1 ? B_BROWN_MUSHROOM : B_RED_MUSHROOM;           /* in the shade of a tree */
    else if (!snowy(b) && pick(h3(seed, X >> 3, 15, Z >> 3, S_PATCH), 100) == 0 && pick(r >> 16, 6) == 0)
        id = B_PUMPKIN;                                                  /* a few pumpkin patches */
    else if ((int)q < plant_rate(b, 0)) {
        id = (BASE(b) == BIOME_TAIGA || BASE(b) == BIOME_TUNDRA) ? (pick(r >> 16, 3) ? B_FERN : B_TALL_GRASS)
           : BASE(b) == BIOME_RAINFOREST && pick(r >> 16, 3) == 0 ? B_FERN : B_TALL_GRASS;
        if (G10) {                                       /* 1.7.4 */
            bid_t t = tall10(b, h3(seed, X, 18, Z, S_PLANT + 1), id == B_FERN);
            if (t != B_AIR) { id = t; n = 2; }
        }
    } else if ((int)q < plant_rate(b, 0) + plant_rate(b, 1) + (G10 && b == BIOME_SWAMP ? 10 : 0)) {   /* 1.7.4: orchids in terrain 10's swamps */
        id = (r >> 24) & 1 ? B_DANDELION : B_ROSE;
        if (G10) {                                       /* 1.7.4: a hash of its own, apart from the one that chose a flower */
            uint32_t r2 = h3(seed, X, 18, Z, S_PLANT + 1);
            bid_t t = tall10(b, r2, 2);
            if (t != B_AIR) { id = t; n = 2; }
            else id = flower10(seed, b, X, Z, r2);
        }
    }
done:
    if (id != B_AIR && lo > H + n) { k->plant[z][x] = id; k->ph[z][x] = (uint8_t)n; }
}

static Col *col_build(Col *k, uint64_t seed, int32_t cx, int32_t cz)
{
    int x, z, i, j, y;
    k->c.seed = seed; k->c.cx = cx; k->c.cz = cz;
    k->lat_ok = 0;
    for (j = 0; j < GN; j++) for (i = 0; i < GN; i++) {
        k->g[j][i] = grid_point(seed, cx * 4 - 2 + i, cz * 4 - 2 + j);
        if (k->g[j][i].amp16) k->lat_ok = 1;
    }
    if (k->lat_ok) for (j = 0; j < GN; j++) for (i = 0; i < GN; i++) for (y = 0; y < (G9 ? Y3_N9 : Y3_N); y++)
        k->lat[j][i][y] = lat_val(seed, cx * 4 - 2 + i, y + (Y3_0 >> 3), cz * 4 - 2 + j);
    k->c.maxh = 0;
    k->ice_ok = k->ice_any = 0;
    for (z = -1; z <= 16; z++) for (x = -1; x <= 16; x++) {
        ColR r;
        int h = top_rel(k, seed, x, z, &r);
        k->c.h[z + 1][x + 1] = (int16_t)h;
        k->c.wet[z + 1][x + 1] = (uint8_t)(h < SEA6);
        k->amp[z + 1][x + 1] = (int16_t)r.amp16;
        k->h2[z + 1][x + 1] = (int16_t)r.H2;
        k->rb[z + 1][x + 1] = (uint8_t)r.biome;
        if (x >= 0 && x < 16 && z >= 0 && z < 16) {
            k->c.biome[z][x] = (uint8_t)r.biome;
            if (h > k->c.maxh) k->c.maxh = h;
            if (G12) { k->rock[z][x] = (uint8_t)r.rock; k->ice[z][x] = (uint8_t)r.cold; k->ice_any |= r.cold; }   /* 1.9.8 */
        }
        if (G12) k->h16[z + 1][x + 1] = (int16_t)r.h16;
    }
    find_trees(k, seed);
    memset(k->lo, 0, sizeof(k->lo));
    memset(k->hi, 0, sizeof(k->hi));
    {
        Emit e;
        e.out = NULL; e.oy = 0; e.k = k;
        for (i = 0; i < k->ntree; i++) tree_emit(&k->tree[i], &e);
    }
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        int H = k->c.h[z + 1][x + 1], hi = k->hi[z + 1][x + 1];
        if (G12) surface12(k, seed, x, z);              /* 1.9.8 */
        else surface(k, seed, x, z);
        plant(k, seed, x, z);
        k->snow[z][x] = 0;
        if (snowy(k->c.biome[z][x]) && H >= SEA6) {
            if (hi > H) k->snow[z][x] = hi + 1 < Y_TOP ? 2 : 0;    /* on the tree's top */
            else if (k->plant[z][x] == B_AIR && H + 1 < Y_TOP && k->top[z][x] != B_SNOW) k->snow[z][x] = 1;   /* 1.7.3: not on snow blocks */
        }
        if (k->snow[z][x] == 1 && k->top[z][x] == B_GRASS) { static bid_t sg; if (!sg) sg = (bid_t)state_with(B_GRASS, "snowy=true"); k->top[z][x] = sg; }
    }
    k->c.ok = 1;
    return k;
}

#define COL_GEN (g6_gen >= 12 ? 4 : g6_gen >= 10 ? 3 : g6_gen >= 9 ? 2 : g6_gen >= 8)   /* 1.7.2: 3 for terrain 10 */
static Col *col_get(uint64_t seed, int32_t cx, int32_t cz)
{
    int i, old = 0;
    for (i = 0; i < NCOL; i++)
        if (cols[i].c.ok && cols[i].c.seed == seed && cols[i].c.cx == cx && cols[i].c.cz == cz && cols[i].gen == COL_GEN) { cols[i].used = ++col_clock; return &cols[i]; }
    for (i = 1; i < NCOL; i++) if (!cols[i].c.ok || (cols[old].c.ok && cols[i].used < cols[old].used)) old = i;
    cols[old].c.ok = 0;
    cols[old].used = ++col_clock;
    cols[old].gen = COL_GEN;
    return col_build(&cols[old], seed, cx, cz);
}

const G6Col *g6_col(uint64_t seed, int32_t cx, int32_t cz) { return &col_get(seed, cx, cz)->c; }

/* 1.9: is the column's plan already made? Looks only, changes nothing (the loading's time estimates ask) */
int gen6_col_cached(uint64_t seed, int32_t cx, int32_t cz)
{
    int i;
    for (i = 0; i < NCOL; i++)
        if (cols[i].c.ok && cols[i].c.seed == seed && cols[i].c.cx == cx && cols[i].c.cz == cz && cols[i].gen == COL_GEN) return 1;
    return 0;
}

/* ---- a section ---- */
/* 1.6.3: terrain 9's floor, ragged from -96 to -92 (the old terrains' bedrock lies at 0) */
static int floor_at(uint64_t seed, int32_t x, int y, int32_t z)
{
    if (!G9) return y == 0;
    return y == TALL_Y0 || (y <= TALL_Y0 + 4 && (int)(h3(seed, x, y, z, 0x9B0D) & 3) < TALL_Y0 + 5 - y);
}

/* 1.7.3: the badlands' bands: one table of 64 layers for each world, tipped a little by a slow wave */
static bid_t band_tab[64];
static uint64_t band_seed;
static int band_ok;
static bid_t band(uint64_t seed, int tilt, int y)
{
    if (!band_ok || band_seed != seed) {
        static const bid_t COL[8] = { B_TERRACOTTA, B_ORANGE_TERRACOTTA, B_YELLOW_TERRACOTTA, B_BROWN_TERRACOTTA,
                                      B_RED_TERRACOTTA, B_WHITE_TERRACOTTA, B_LIGHT_GRAY_TERRACOTTA, B_TERRACOTTA };
        int i = 0;
        while (i < 64) {                                /* runs of plain clay between coloured layers 1 to 3 thick */
            uint32_t h = h3(seed, i, 0, 0, S_BAND);
            int run = 1 + (int)(h & 3), c = (int)((h >> 4) % 10), j;
            bid_t id = c < 3 ? B_TERRACOTTA : COL[1 + (c - 3) % 6];
            if (id != B_TERRACOTTA && run > 3) run = 3;
            for (j = 0; j < run && i < 64; j++) band_tab[i++] = id;
        }
        band_seed = seed; band_ok = 1;
    }
    return band_tab[(y + tilt) & 63];
}

static void land(const Col *k, uint64_t seed, int oy, bid_t out[SEC_CELLS])
{
    int x, z, y, deep = G9 && oy <= TALL_Y0 + 4, solid = !deep && (G9 || oy > 0);
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        int H = k->c.h[z + 1][x + 1], amp = k->amp[z + 1][x + 1];
        bid_t top = k->top[z][x], under = k->under[z][x];
        int ud = k->udeep[z][x], sd = ud + k->sdeep[z][x], tilt = 0, bands = G10 && under == B_TERRACOTTA;
        /* 1.9.8: rock from top to bottom, as most of a column under its ground is: past the surface's blocks, and past
         * where the 3D noise reaches and the 8 it counts */
        if (solid && ((!amp || oy + 23 <= FLAT3) ? H - oy - 15 > sd : sd < 8 && k->h2[z + 1][x + 1] - reach3(amp) >= oy + 23)) {
            bid_t *p = &out[CIDX(x, 0, z)];
            for (y = 0; y < 16; y++, p += 256) *p = B_STONE;
            continue;
        }
        if (bands) tilt = pn2(seed, k->c.cx * 16 + x, k->c.cz * 16 + z, 6, S_BAND + 1) / 5000;
        if (!amp || oy + 23 <= FLAT3) {                  /* plain ground: solid up to H */
            for (y = 0; y < 16; y++) {
                int wy = oy + y, d = H - wy;
                bid_t id;
                if (deep ? floor_at(seed, k->c.cx * 16 + x, wy, k->c.cz * 16 + z) : wy == 0 && !G9) id = B_BEDROCK;
                else if (d >= 0) id = d == 0 ? top : d <= ud ? under : d <= sd ? B_SANDSTONE : B_STONE;
                else id = wy <= SEA6 ? B_WATER : B_AIR;
                if (bands && id == B_TERRACOTTA) id = band(seed, tilt, wy);
                out[CIDX(x, y, z)] = id;
            }
        } else {                                         /* bent by the 3D noise: count the solid run above each cell */
            Col3 c3;
            int run = 8, ys = oy + 23, s, gx = (x + 8) >> 2, gz = (z + 8) >> 2;
            bid_t lower = top == B_STONE || top == B_SAND ? top : B_GRASS;   /* tops under an overhang */
            if (G10 && (top == B_TERRACOTTA || top == B_RED_SAND || top == B_SNOW || top == B_PACKED_ICE || top == B_MYCELIUM
                        || top == B_GRAVEL)) lower = top;  /* 1.7.3 */
            c3.H = k->h2[z + 1][x + 1]; c3.amp16 = amp;
            col3_blend(k->lat[gz][gx], k->lat[gz][gx + 1], k->lat[gz + 1][gx], k->lat[gz + 1][gx + 1], x & 3, z & 3, oy, ys, &c3);
            if (ys > (G9 ? 255 : WORLD_H - 1)) { ys = G9 ? 255 : WORLD_H - 1; run = 0; }   /* 1.6.3: terrain 9's lattice ends at 256 */
            for (y = ys; y >= oy; y--) {
                s = solid3(&c3, y);
                if (y < oy + 16) {
                    bid_t id;
                    if (y == 0 && !G9) id = B_BEDROCK;
                    else if (s) id = run == 0 ? (y == H ? top : lower) : run <= ud ? under : run <= sd ? B_SANDSTONE : B_STONE;
                    else id = y <= SEA6 ? B_WATER : B_AIR;
                    if (bands && id == B_TERRACOTTA) id = band(seed, tilt, y);
                    out[CIDX(x, y - oy, z)] = id;
                }
                run = s ? (run < 8 ? run + 1 : 8) : 0;
            }
        }
    }
}

/* does the ground block at (x, H, z) stand after caves and lakes? In this section look, else ask the under part */
static int ground_ok(uint64_t seed, const Col *k, int oy, const bid_t out[SEC_CELLS], int x, int H, int z)
{
    if (H >= oy && H < oy + 16) { bid_t g = out[CIDX(x, H - oy, z)]; return BLOCKS[g].solid && !BLOCKS[g].liquid; }
    return !g6_open(seed, k->c.cx * 16 + x, H, k->c.cz * 16 + z);
}

static void gen6_rest(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS], int *lamps_out);

/* 1.9: a section in steps, so the DSi makes one a piece a frame: 0 the column's plan (once a column, the costliest),
 * 1 the land, 2 the ground's ores and caves, 3 the carving, 4 the rest. Each step looks its column up again, so
 * a step in between for other land changes nothing. gen6_section runs them in a row: the same blocks either way */
int gen6_step(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS], int step, int *lamps)
{
    Col *k = col_get(seed, cx, cz);
    int oy = sy * 16;
    switch (step) {
    case 0: return 1;
    case 1:
        if (oy > k->c.maxh + 3 && oy > SEA6) memset(out, 0, SEC_CELLS * sizeof(bid_t));   /* sky: only trees and snow */
        else land(k, seed, oy, out);
        return 1;
    case 2:
        if (G9) g9_ground(seed, cx, sy, cz, out);       /* 1.6.3 */
        else g6_ores(seed, cx, sy, cz, out);
        return 1;
    case 3:
        *lamps |= g6_carve(seed, &k->c, sy, out);
        return 1;
    default: break;
    }
    gen6_rest(seed, cx, sy, cz, out, lamps);
    return 0;
}

int gen6_section(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    int lamps = 0, step = 0;
    while (gen6_step(seed, cx, sy, cz, out, step, &lamps)) step++;
    return lamps;
}

/* 1.9.8: what lies on terrain 12's cold seas and lakes: ice with cracks, snow and ridges, and icebergs, half again as
 * deep under the water as they stand over it but never into the sea's floor */
static void ice12(Col *k, uint64_t seed, int oy, bid_t out[SEC_CELLS])
{
    int x, z, y;
    if (!k->ice_ok) {
        for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) if (k->ice[z][x])
            k->ice[z][x] = (uint8_t)(k->lo[z + 1][x + 1] ? 0 : k->c.biome[z][x] == LAND_FROZEN_RIVER ? 1 : g12_ice(seed, k->c.cx * 16 + x, k->c.cz * 16 + z, SEA6 - k->c.h[z + 1][x + 1], k->ice[z][x]));
        k->ice_ok = 1;
    }
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        int v = k->ice[z][x], H = k->c.h[z + 1][x + 1], up = v > 3 ? v - 3 : v == 3, y0 = SEA6 - (v > 3 ? (v - 3) * 3 / 2 : 0), y1 = SEA6 + up;
        if (!v) continue;
        if (y0 <= H) y0 = H + 1;
        for (y = y0 > oy ? y0 : oy; y <= y1 && y < oy + 16; y++) {
            bid_t *q = &out[CIDX(x, y - oy, z)];
            if (*q == B_WATER || *q == B_AIR) *q = v > 3 ? (y == y1 ? B_SNOW : B_PACKED_ICE) : y > SEA6 ? B_SNOW : B_ICE;
        }
        if (v == 2 && SEA6 + 1 >= oy && SEA6 + 1 < oy + 16 && out[CIDX(x, SEA6 + 1 - oy, z)] == B_AIR) out[CIDX(x, SEA6 + 1 - oy, z)] = B_SNOW_LAYER;
    }
}

static void gen6_rest(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS], int *lamps_out)
{
    Col *k = col_get(seed, cx, cz);                     /* the under part may have asked for other columns */
    int oy = sy * 16, x, y, z, i, lamps = *lamps_out;

    /* mushrooms on cave floors, in the dark. 1.9: a layer at a time, in the order the cells lie in memory (each cell's
     * own column, x and z, up to 5 under its ground): the same mushrooms, as each looks only at itself and the cell under
     * it, but a sixth of a new column's work on the DSi was walking up one column at a time, 512 bytes a step */
    {
        int lo = G9 ? TALL_Y0 + 8 : 11, y0 = lo - oy > 1 ? lo - oy : 1, ymax = -1;
        int8_t y1[256];
        for (i = 0; i < 256; i++) {
            int v = k->c.h[(i >> 4) + 1][(i & 15) + 1] - 5 - oy;
            y1[i] = (int8_t)(v < 15 ? (v < -1 ? -1 : v) : 15);
            if (y1[i] > ymax) ymax = y1[i];
        }
        for (y = y0; y <= ymax; y++) {
            const bid_t *row = out + (y << 8), *under = row - 256;
            for (i = 0; i < 256; i++) {
                uint32_t m;
                if (y > y1[i] || row[i] != B_AIR || !BLOCKS[under[i]].opaque || !BLOCKS[under[i]].solid) continue;
                m = h3(seed, cx * 16 + (i & 15), oy + y, cz * 16 + (i >> 4), S_MUSH);
                if ((m & 63) == 0) out[(y << 8) | i] = (m >> 8) & 1 ? (lamps = 1, B_BROWN_MUSHROOM) : B_RED_MUSHROOM;
            }
        }
    }

    /* plants: one cell over the ground is checked where it stands, taller ones always ask the under part */
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        int H = k->c.h[z + 1][x + 1], n = k->ph[z][x];
        bid_t id = k->plant[z][x];
        if (id == B_AIR || H + n < oy || H + 1 > oy + 15) continue;
        if (n > 1 ? g6_open(seed, cx * 16 + x, H, cz * 16 + z) : !ground_ok(seed, k, oy, out, x, H, z)) continue;
        for (i = 1; i <= n; i++) if (H + i >= oy && H + i < oy + 16) out[CIDX(x, H + i - oy, z)] = i == 2 && IS_TALL_PLANT(id) ? tall_upper(id) : id;
        if (id == B_BROWN_MUSHROOM || id == B_FIREFLY_BUSH) lamps = 1;   /* 1.7.4: the firefly bush glows */
        if (id == B_CACTUS && G10 && H + n + 1 >= oy && H + n + 1 < oy + 16 && out[CIDX(x, H + n + 1 - oy, z)] == B_AIR
            && h3(seed, cx * 16 + x, 20, cz * 16 + z, S_PLANT) % 5 == 0)
            out[CIDX(x, H + n + 1 - oy, z)] = B_CACTUS_FLOWER;   /* 1.7.4: one in five cacti flowers */
    }

    /* trees */
    {
        Emit e;
        e.out = out; e.oy = oy; e.k = k;
        for (i = 0; i < k->ntree; i++) {
            const Tree *t = &k->tree[i];
            if (t->h + t->trunk + 3 < oy || t->h > oy + 15) continue;
            tree_emit(t, &e);
        }
    }

    /* 1.5: terrain 8's lily pads on the swamp's still water */
    if (k->gen && SEA6 + 1 >= oy && SEA6 + 1 <= oy + 15)
        for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
            int32_t X = cx * 16 + x, Z = cz * 16 + z;
            if (BASE(k->c.biome[z][x]) != BIOME_SWAMP || !k->c.wet[z + 1][x + 1] || k->hi[z + 1][x + 1]) continue;
            if (h3(seed, X, 16, Z, S_PLANT) % 14 || out[CIDX(x, SEA6 + 1 - oy, z)] != B_AIR) continue;
            out[CIDX(x, SEA6 + 1 - oy, z)] = B_LILY_PAD;
        }

    if (G12 && k->ice_any && oy <= SEA6 + G12_BERG && oy + 15 >= SEA6 - G12_BERG * 3 / 2) ice12(k, seed, oy, out);   /* 1.9.8 */

    /* thin snow on the ground or the tree tops, ice on still sea and lakes under the open sky (rivers keep flowing) */
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        int H = k->c.h[z + 1][x + 1], s = k->snow[z][x], b = k->c.biome[z][x];
        if (s) {
            int sy0 = s == 2 ? k->hi[z + 1][x + 1] + 1 : H + 1;
            if (sy0 >= oy && sy0 < oy + 16 && out[CIDX(x, sy0 - oy, z)] == B_AIR && (s == 2 || ground_ok(seed, k, oy, out, x, H, z))
                && (sy0 == oy || out[CIDX(x, sy0 - 1 - oy, z)] != B_ICE))   /* not on a frozen lake's ice */
                out[CIDX(x, sy0 - oy, z)] = B_SNOW_LAYER;
        }
        if (!G12 && H < SEA6 && snowy(b) && !k->lo[z + 1][x + 1] && SEA6 >= oy && SEA6 < oy + 16
            && out[CIDX(x, SEA6 - oy, z)] == B_WATER) out[CIDX(x, SEA6 - oy, z)] = B_ICE;
    }

    lamps |= g6_springs(seed, cx, sy, cz, out);
    *lamps_out = lamps;
}
