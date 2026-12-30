/* 1.9.8: terrain 12, for new worlds: long mountain ranges with foothills and passes in place of lone lumps, rougher
 * coasts with some cliffs, rivers that widen toward the sea and cut wide valleys through the ranges, low round islands,
 * badlands whose clay runs under their edges, and frozen seas with something on them. gen6.c does the rest (the columns,
 * the surface, plants and trees) and calls in here.
 *
 * The slow noises hardly change over a chunk, so they are worked out at nodes 16 blocks apart and blended between them;
 * only the quick ones are asked at each grid point, 4 apart. A pure function of (seed, position), like every terrain:
 * the caches only save work. Once 1.9.8 ships its output must never change. SPDX-License-Identifier: MIT */
#include "gen6_int.h"

enum { S_BELT = 6321, S_COAST = 6331, S_GULLY = 6341, S_ISLE = 6351, S_ICE12 = 6361, S_EDGE = 6381, S_VALE = 6391, S_ROUGH = 6401, S_POOL = 6411 };

/* pn2 with the last cell's four gradients kept: next door the cell is nearly always the same one. The same number */
typedef struct { uint64_t seed; int32_t gx, gz; int ok; int8_t g[8]; } Memo;
static int32_t pm(Memo *m, uint64_t seed, int32_t x, int32_t z, int sh, uint32_t salt)
{
    static const int8_t GX[8] = { 3, 1, -1, -3, -3, -1, 1, 3 }, GZ[8] = { 1, 3, 3, 1, -1, -3, -3, -1 };
    int32_t gx = x >> sh, gz = z >> sh, fx = x - (gx << sh), fz = z - (gz << sh), u, v, a, b, d00, d10, d01, d11;
    if (m->gx != gx || m->gz != gz || m->seed != seed || !m->ok) {
        int i;
        for (i = 0; i < 4; i++) {
            uint32_t k = h3(seed, gx + (i & 1), 0, gz + (i >> 1), salt) >> 29;
            m->g[i * 2] = GX[k]; m->g[i * 2 + 1] = GZ[k];
        }
        m->seed = seed; m->gx = gx; m->gz = gz; m->ok = 1;
    }
    if (sh >= 8) { fx >>= sh - 8; fz >>= sh - 8; } else { fx <<= 8 - sh; fz <<= 8 - sh; }
    u = fade(fx); v = fade(fz);
    d00 = m->g[0] * fx + m->g[1] * fz;          d10 = m->g[2] * (fx - 256) + m->g[3] * fz;
    d01 = m->g[4] * fx + m->g[5] * (fz - 256);  d11 = m->g[6] * (fx - 256) + m->g[7] * (fz - 256);
    a = d00 + (((d10 - d00) * u) >> 8);
    b = d01 + (((d11 - d01) * u) >> 8);
    return (a + (((b - a) * v) >> 8)) * 48;
}
enum { M_COAST0, M_COAST1, M_COAST2, M_HILL0, M_HILL1, M_FOOT, M_RIDGE0, M_RIDGE1, M_GULLY, M_TEMP, M_TEDGE, M_RAIN, M_REDGE,
       M_ISL0, M_ISL1, M_ISL2, M_WIND, M_WIDE, M_VAR,
       M_SOIL, M_SOIL1, M_POWDER, M_CLAY, M_BEACH, M_MASK, M_BERG0, M_BERG1, M_BERG2, M_CRK0, M_CRK1, M_BENDX, M_BENDZ, M_RDG, M_SNOWF, M_ROCK, M_ROUGH, M_POOL, M_ALL };
static Memo memos[M_ALL];
#define PM(k, x, z, sh, salt) pm(&memos[k], seed, (x), (z), (sh), (salt))

/* ---- the nodes: the slow noises, one point every 16 blocks ---- */
enum { N_WX, N_WZ, N_CONT, N_ERO, N_RIV, N_TEMP, N_RAIN, N_VAR, N_VAR2, N_BELT, N_PASS, N_VALE, N_ALL };
typedef struct { uint64_t seed; int32_t nx, nz; int ok; int32_t v[N_ALL]; } Node;

static const Node *node(uint64_t seed, int32_t nx, int32_t nz)
{
    static Node cache[64];
    Node *n = &cache[(nx & 7) | ((nz & 7) << 3)];
    int32_t X = nx * 16, Z = nz * 16, wx, wz;
    if (n->ok && n->seed == seed && n->nx == nx && n->nz == nz) return n;
    n->v[N_WX] = pn2(seed, X, Z, 8, S_WX) >> 9;
    n->v[N_WZ] = pn2(seed, X, Z, 8, S_WZ) >> 9;
    wx = X + n->v[N_WX]; wz = Z + n->v[N_WZ];
    n->v[N_CONT] = pn2(seed, wx, wz, 10, S_CONT) + pn2(seed, wx, wz, 9, S_CONT + 1) / 2 + pn2(seed, wx, wz, 8, S_CONT + 2) / 4;
    n->v[N_ERO]  = pn2(seed, X, Z, 9, S_ERO) + pn2(seed, X, Z, 8, S_ERO + 1) / 2;
    n->v[N_RIV]  = pn2(seed, wx, wz, 10, S_RIV) + ((pn2(seed, wx, wz, 9, S_RIV + 1) * 85) >> 8);
    n->v[N_TEMP] = pn2(seed, wx, wz, 9, S_TEMP);
    n->v[N_RAIN] = pn2(seed, wx, wz, 9, S_RAIN);
    n->v[N_VAR]  = pn2(seed, X, Z, 8, S_VAR);
    n->v[N_VAR2] = pn2(seed, wx, wz, 10, S_VAR2) + pn2(seed, wx, wz, 9, S_VAR2 + 1) / 2;
    n->v[N_BELT] = pn2(seed, wx, wz, 11, S_BELT) + pn2(seed, wx, wz, 9, S_BELT + 1) / 4;
    n->v[N_PASS] = pn2(seed, X, Z, 10, S_BELT + 2);
    n->v[N_VALE] = pn2(seed, wx, wz, 8, S_VALE);
    n->seed = seed; n->nx = nx; n->nz = nz; n->ok = 1;
    return n;
}

/* the height that continentalness gives, in 16ths: terrain 6's shape, 12 higher with the sea at 75, and the deep floor
 * left where it was, so the oceans are deeper */
static int32_t base16(int32_t c)
{
    if (c < -20000) return 30 * 16;
    if (c < -12000) return 30 * 16 + (((c + 20000) * 49) >> 11);     /* 42 */
    if (c < -7000)  return 42 * 16 + (((c + 12000) * 210) >> 12);    /* 58 */
    if (c < -4500)  return 58 * 16 + (((c + 7000) * 577) >> 13);     /* 69 */
    if (c < -3500)  return 69 * 16 + (((c + 4500) * 131) >> 11);     /* 73 */
    if (c < -2000)  return 73 * 16 + (((c + 3500) * 131) >> 12);     /* 76 */
    if (c < -500)   return 76 * 16 + (((c + 2000) * 175) >> 13);
    if (c < 5000)   return 78 * 16 + (((c + 500) * 143) >> 13);
    if (c < 14000)  return 84 * 16 + (((c - 5000) * 146) >> 13);
    return 94 * 16 + ((clampi(c - 14000, 0, 10000) * 105) >> 14);
}

int g12_cool(int H) { return H > 104 ? (H - 104) * 6 : 0; }     /* high ground is colder: 6 per mille a block */

void g12_grid(uint64_t seed, int32_t gx, int32_t gz, GPt *o)
{
    int32_t X = gx * 4, Z = gz * 4, nx = X >> 4, nz = Z >> 4, fx = gx & 3, fz = gz & 3, v[N_ALL];
    int32_t wx, wz, cont, ero, hill, riv, h16, L, e, a, a16, rug, m = 0, mt, sw, t, r, q, belt, foot, near, cliff, w, lm, flat;
    const Node *n00 = node(seed, nx, nz), *n10 = fx ? node(seed, nx + 1, nz) : n00;
    const Node *n01 = fz ? node(seed, nx, nz + 1) : n00, *n11 = !fz ? n10 : !fx ? n01 : node(seed, nx + 1, nz + 1);
    int i;
    for (i = 0; i < N_ALL; i++)
        v[i] = ((n00->v[i] * (4 - fx) + n10->v[i] * fx) * (4 - fz) + (n01->v[i] * (4 - fx) + n11->v[i] * fx) * fz) >> 4;
    wx = X + v[N_WX]; wz = Z + v[N_WZ];
    cont = v[N_CONT]; ero = v[N_ERO];

    /* bays, points and small islands: quicker waves in the continents, only near the shore */
    a = cont + 2500; if (a < 0) a = -a;
    near = 256 - ((a * 29) >> 10);
    if (near > 0)
        cont += ((PM(M_COAST0, wx, wz, 7, S_COAST) / 6 + PM(M_COAST1, X, Z, 6, S_COAST + 1) / 16 + PM(M_COAST2, X, Z, 5, S_COAST + 2) / 40) * near) >> 8;

    q = PM(M_RAIN, X, Z, 7, S_RAIN + 1);
    r = 500 + (((v[N_RAIN] + ((q * 85) >> 8)) * 7) >> 8) + PM(M_REDGE, X, Z, 5, S_EDGE + 1) / 450;
    /* how much this is a plain: where neither dry nor wet, which is where the climate puts the grassland */
    a = r - 400; if (a < 0) a = -a;
    flat = fade(clampi(((300 - a) * 380) >> 8, 0, 256));
    r -= (((q * 55) >> 8) * 7) >> 8;                          /* the lands take less of the quick part, so they run wider */

    hill = PM(M_HILL0, X, Z, 7, S_HILL) + PM(M_HILL1, X, Z, 6, S_HILL + 1) / 2;   /* as terrain 9's: broad, their tops level off */
    a = hill < 0 ? -hill : hill;
    if (a > 9000) a = 9000 + ((a - 9000) >> 2);
    hill = hill < 0 ? -a : a;

    h16 = base16(cont);
    L = clampi(((cont + 3000) * 105) >> 11, 0, 256);          /* 0 at the coast, 256 inland */
    e = clampi(((ero + 7000) * 161) >> 12, 0, 256);
    a16 = 14 + (((((((256 - fade(e)) * 300) >> 8) * (256 - (flat * 3 >> 3)) >> 8) + (((256 - flat) * 90) >> 8)) * L) >> 8);
    if (hill < 0) hill -= (hill * L * 85) >> 15;
    h16 += (((hill * a16) >> 6) * 175) >> 15;
    /* valleys and uplands a few hundred blocks across: level floors, level tops, a slope between */
    a = fade(clampi((v[N_VALE] >> 5) + 128, 0, 256));
    h16 += (((a * (18 * 16 - ((flat * 234) >> 8))) >> 8) * L) >> 8;

    /* cliffs where rugged land meets the sea: it stands up to 13 blocks over the water, and falls off within a few */
    cliff = clampi(((-ero - 5200) * 26) >> 8, 0, 256);
    if (cliff && cont > -3400) {
        a = fade(clampi(cont + 2650, 0, 256));
        h16 += (cliff * ((((a * 13 * 16) >> 8) * (256 - ((L * 200) >> 8))) >> 8)) >> 8;
        if (a < 256) h16 -= (cliff * (((256 - a) * clampi(cont + 3400, 0, 700) * 3) >> 14)) >> 8;
    }

    /* mountains: long belts where a very slow noise crosses zero, foothills either side, passes where they dip.
     * A crest runs down the belt's middle, spurs lead off it, gullies run down between them */
    lm = clampi(((cont + 2200) * 70) >> 11, 0, 256);          /* they stand back from the sea */
    rug = ((clampi(((-ero - 5500) * 37) >> 10, 0, 256)) * lm) >> 8;
    rug >>= 1;                                                /* lone mountains stay, lower */
    belt = v[N_BELT] < 0 ? -v[N_BELT] : v[N_BELT];
    foot = belt < 10400 ? 256 - ((belt * 25) >> 10) : 0;
    if (foot) {
        int32_t k = fade(clampi(v[N_PASS] / 32 + 220, 0, 256));
        int32_t bs = fade(clampi(256 - ((belt * 46) >> 10), 0, 256));
        foot = (((fade(foot) * k) >> 8) * lm) >> 8;
        bs = (((bs * k) >> 8) * lm) >> 8;
        if (rug < bs) rug = bs;
    }
    if (foot < rug) foot = rug;
    mt = rug;
    if (foot > 0) {
        h16 += (foot * 14 * 16) >> 8;                         /* foothills lead up to it */
        h16 += (((PM(M_FOOT, X, Z, 6, S_BELT + 3) * 7) >> 15) * 16 * foot) >> 8;
        if (rug > 0) {
            int32_t rd = PM(M_RIDGE0, wx, wz, 8, S_RIDGE) + PM(M_RIDGE1, wx, wz, 7, S_RIDGE + 1) / 2, rp, ax, g;
            rp = clampi(256 - (((rd < 0 ? -rd : rd) * 300) >> 14), 0, 256);
            ax = clampi(256 - ((belt * 130) >> 10), 0, 256);
            m = (rp * rp * 170 + ax * ax * 150) >> 16;
            if (m > 256) m = 256;
            m = (rug * m) >> 8;
            g = PM(M_GULLY, X + (rd >> 9), Z - (rd >> 9), 5, S_GULLY); if (g < 0) g = -g;
            h16 += (m * 146 * 16 + rug * 18 * 16) >> 8;
            h16 -= (((g * 14) >> 11) * clampi(m + rug / 3, 0, 256)) >> 8;
        }
    }
    if (h16 > 132 * 16) h16 = 132 * 16 + (((h16 - 132 * 16) * 3) >> 2);
    if (h16 > 212 * 16) h16 = 212 * 16 + ((h16 - 212 * 16) >> 1);    /* so the highest peaks still come to a point */
    if (h16 > 224 * 16) h16 = 224 * 16;

    /* climate, without the height's cold: that goes by each column's own height */
    t = 540 + (((v[N_TEMP] + ((PM(M_TEMP, X, Z, 7, S_TEMP + 1) * 30) >> 8)) * 7) >> 8) + PM(M_TEDGE, X, Z, 5, S_EDGE) / 450;
    o->ts = (int16_t)clampi(540 + ((v[N_TEMP] * 7) >> 8), -2000, 2000);
    a = t - g12_cool(h16 >> 4);
    sw = (clampi(((r - 700) * 51) >> 4, 0, 256) * clampi(((a - 330) * 41) >> 3, 0, 256)) >> 8;   /* swamps are flat */
    sw = (sw * clampi(((780 - a) * 41) >> 3, 0, 256)) >> 8;
    sw = (sw * clampi((SEA12 + 22) * 16 - h16, 0, 256)) >> 8;
    if (sw > 0) {
        int32_t s16 = (SEA12 + 1) * 16 + ((hill * 175) >> 16);
        if (h16 > s16) h16 -= ((h16 - s16) * sw) >> 8;
    }

    /* now and then an island far out at sea, low and round: about 8 over the water, never more than 20 */
    if (cont < -6000) {
        int32_t isl = PM(M_ISL0, wx, wz, 7, S_VAR2 + 5) + PM(M_ISL1, wx, wz, 5, S_VAR2 + 6) / 4;
        if (isl > 17000) {
            int32_t top = (SEA12 - 6) * 16 + (((isl - 17000) * 7) >> 6) + (PM(M_ISL2, X, Z, 5, S_ISLE) >> 9);
            if (top > (SEA12 + 10) * 16) top = (SEA12 + 10) * 16 + ((top - (SEA12 + 10) * 16) >> 3);
            if (top > h16) h16 = top;
        }
    }

    /* rivers: narrow in the hills, wide near the sea; the higher the land they cross, the wider their valley */
    riv = v[N_RIV] + PM(M_WIND, X, Z, 6, S_RWX) / 30;
    w = clampi(150 + ((h16 - 78 * 16) >> 1), 150, 330) + (PM(M_WIDE, X, Z, 8, S_RWZ) >> 8);
    riv = (riv >> 3) * w >> 5;
    a = h16 > 82 * 16 ? (h16 - 82 * 16) >> 4 : 0;
    o->vs = (int16_t)(1048576 / (790 + a * 46));              /* 1327 for the plains' valley */

    o->h16 = h16;
    o->cont = (int16_t)clampi(cont, -32000, 32000);
    o->riv = (int16_t)clampi(riv, -32000, 32000);
    o->mt = (int16_t)mt;
    /* the 3D noise only high up in the mountains, and a little on the sea cliffs: elsewhere it costs and shows nothing */
    a = m > 60 ? ((m - 60) * 13 * 16) >> 8 : 0;
    o->amp16 = (int16_t)a;
    o->ero = (int16_t)clampi(ero, -32000, 32000);
    o->var = (int16_t)clampi(v[N_VAR] + PM(M_VAR, X, Z, 7, S_VAR + 1) / 2, -32000, 32000);
    o->var2 = (int16_t)clampi(v[N_VAR2], -32000, 32000);
    o->temp = (int16_t)clampi(t, -200, 1200);
    o->rain = (int16_t)clampi(r, -200, 1200);
}

/* the lands: the blueprint's, fewer and bigger than terrain 10's, with the old ones left as patches in them. Heat and rain
 * choose the land, the height and how far into the mountains the spot is lift it to crags and peaks; var (patches about
 * 128 blocks across) picks what grows where inside it, and var2 (about 1,000) only parts the Dark and gold woods from the Forest
 * and the badlands from the desert, whose clay carries on up their mountainsides and under the edges of the dry lands
 * beside them. Snow lies below 330, a green taiga up to 430, so the cold comes on by steps */
#ifndef SEASON_GOLD
#define SEASON_GOLD (-7500)   /* var2 below this: a gold wood, about a sixth of what is green */
#endif
int g12_land(int t0, int r, int cont, int H, int mt, int ero, int var, int var2, int ts)
{
    int t = t0 - g12_cool(H), b = g6_climate_biome(t, r), hot = t0 >= 760 && ts >= 620;
    if (cont < -5200 && H >= SEA12)                   /* islands far out at sea: bare rock and snow in the cold ones */
        return t0 < 330 && ts < 470 ? LAND_SNOWY_SLOPES : LAND_MUSHROOM_FIELDS;
    if (hot && r < 320 && var2 > 6000 && H < 187)
        return H > 94 && H < 142 ? LAND_WOODED_BADLANDS : var > 9000 && mt < 30 ? LAND_ERODED_BADLANDS : LAND_BADLANDS;
    if (H >= 162) return t < 200 && t0 < 550 ? (ero < -9000 ? LAND_JAGGED_PEAKS : LAND_FROZEN_PEAKS) : LAND_STONY_PEAKS;
    if (hot && r < 320) return BIOME_DESERT;
    if (H >= 122 && mt > 40) {
        if (t < 330 && t0 < 550) return r >= 500 ? LAND_GROVE : LAND_SNOWY_SLOPES;
        if (t < 330) return LAND_WINDSWEPT_HILLS;
        if (b == BIOME_SAVANNA || b == BIOME_DESERT) return LAND_WINDSWEPT_SAVANNA;
        return r > 600 ? LAND_WINDSWEPT_FOREST : var > 9000 ? LAND_GRAVELLY_HILLS : LAND_WINDSWEPT_HILLS;
    }
    if (H >= 104 && mt > 60 && t >= 330 && b != BIOME_DESERT && b != BIOME_SWAMP)
        return b == BIOME_SAVANNA ? LAND_WINDSWEPT_SAVANNA : r > 600 ? LAND_WINDSWEPT_FOREST : LAND_WINDSWEPT_HILLS;
    if (t >= 330 && t < 430 && r >= 450) return var > 9000 ? LAND_GIANT_TAIGA : LAND_GREEN_TAIGA;
    if (r >= 750 && t >= 430 && t < 780) b = BIOME_SWAMP;
    switch (b) {
    case BIOME_ICE_DESERT: return var > 9000 ? LAND_ICE_SPIKES : LAND_GLACIER;
    case BIOME_TUNDRA: return b;
    case BIOME_TAIGA: return var > 11000 ? BIOME_TUNDRA : LAND_SNOWY_TAIGA;   /* open clearings */
    case BIOME_PLAINS:
        if (H > 95) return LAND_MEADOW;                  /* the uplands */
        return var < -11000 ? LAND_SUNFLOWER_PLAINS : b;
    case BIOME_FOREST:
        if (var2 > 6000) return LAND_DARK_FOREST;
        return var > 10000 ? LAND_FLOWER_FOREST : var < -14500 ? LAND_TALL_BIRCH : var < -11000 ? LAND_BIRCH_FOREST : b;
    case BIOME_SEASONAL_FOREST:                          /* green, and now and then a whole wood turned gold */
        if (var2 < SEASON_GOLD) return var < -14500 ? LAND_BIRCH_FOREST : LAND_SEASONAL;
        return var > 10000 ? LAND_FLOWER_FOREST : var < -14500 ? LAND_TALL_BIRCH : var < -11000 ? LAND_BIRCH_FOREST : BIOME_FOREST;
    case BIOME_SAVANNA:
        if (t < 620) return H > 95 ? LAND_MEADOW : BIOME_PLAINS;
        return H >= 97 && mt < 40 ? LAND_SAVANNA_PLATEAU : b;
    case BIOME_RAINFOREST: return r < 830 ? LAND_SPARSE_JUNGLE : var > 8000 ? LAND_BAMBOO_JUNGLE : LAND_JUNGLE;
    default: return b;
    }
}

/* snow only where the slow heat is cold and hot lands only where it is hot (as g6_land_fit), in terrain 12's own lands */
int g12_fit(int b, int ts)
{
    if ((LANDS[b].flags & LF_SNOWY) && ts >= 470 && LANDS[b].base == BIOME_TAIGA) return LAND_GREEN_TAIGA;
    b = g6_land_fit(b, ts);
    return b == BIOME_SEASONAL_FOREST ? LAND_SEASONAL : b;
}

#define BLEND(f) (((g00->f * (4 - fx) + g10->f * fx) * (4 - fz) + (g01->f * (4 - fx) + g11->f * fx) * fz) >> 4)

void g12_col(uint64_t seed, const GPt *g00, const GPt *g10, const GPt *g01, const GPt *g11, int fx, int fz,
             int32_t x, int32_t z, ColR *o)
{
    int32_t h16 = BLEND(h16), riv = BLEND(riv), cont = BLEND(cont), amp16 = BLEND(amp16), land = h16, v, a;
    uint32_t j = h3(seed, x >> 1, 0, z >> 1, S_JIT);
    int H, ts, pool = 0, t0 = BLEND(temp), r = BLEND(rain), var2 = BLEND(var2);
    /* quick unevenness, as much as the ground slopes, up to about a block: gentle slopes would else step down in long
     * even stairs. Level ground stays level */
    v = g11->h16 - g00->h16; a = g10->h16 - g01->h16;
    v = ((v < 0 ? -v : v) + (a < 0 ? -a : a) - 11) * 14 >> 4;
    if (v > 2) h16 += (PM(M_ROUGH, x, z, 3, S_ROUGH) * (v > 16 ? 16 : v)) >> 14;
    v = riv < 0 ? -riv : riv;
    if (v < 8192) {                                       /* rivers: down to the sea, a valley either side */
        if (v < WC) {
            int32_t rh = (SEA12 - 1) * 16 - (((WC - v) * 93) >> 8);
            if (rh < h16) h16 = rh;
        } else if (h16 > (SEA12 - 1) * 16) {
            int32_t f = (v - WC) * BLEND(vs) >> 12;
            if (f > 16 && f < 270) {                      /* the banks step unevenly too, by a block or two, high ones or low */
                int32_t amp = f < 44 ? f - 16 : 28, up = h16 - (SEA12 - 1) * 16;
                if (up > 320) amp = amp * 320 / up;
                f += (PM(M_ROUGH, x, z, 3, S_ROUGH) * amp) >> 15;
            }
            if (f < 256) h16 = (SEA12 - 1) * 16 + (((h16 - (SEA12 - 1) * 16) * fade(f)) >> 8);
        }
    }
    /* a swamp's pools: shallow, with low ground between them */
    if (r > 740 && t0 < 860 && h16 > (SEA12 - 2) * 16 && h16 < (SEA12 + 6) * 16) {
        int32_t t = t0 - g12_cool(h16 >> 4), d;
        t = clampi(t < 605 ? t - 430 : 780 - t, 0, 32) * clampi(r - 740, 0, 32) >> 2;
        if (t > 0 && (d = PM(M_POOL, x, z, 4, S_POOL) + 3500) > 0) {
            d = (d * t >> 8) * clampi((SEA12 + 6) * 16 - h16, 0, 64) / 10000;
            t = h16 - (SEA12 - 2) * 16;
            h16 -= d < t ? d : t;
            pool = d > 0 && land >= (SEA12 + 1) * 16;
        }
    }
    H = (h16 + 8) >> 4;
    o->h16 = h16;
    o->H2 = H;
    o->river = v < WC && land >= (SEA12 - 1) * 16;
    if (amp16) {
        amp16 = (amp16 * clampi((H - (SEA12 + 6)) * 32, 0, 256)) >> 8;
        if (H + ((amp16 + 15) >> 4) > TOP9 - 2) amp16 = (TOP9 - 2 - H) * 16;
        if (amp16 < 8) amp16 = 0;
    }
    o->amp16 = amp16;
    o->cont = cont;
    ts = BLEND(ts);
    /* the rock and the ice go by the climate itself; the lands get some jitter, so no smooth lines part them */
    o->cold = H < SEA12 && !o->river && ts < 470 ? clampi((372 - t0) >> 1, 0, 255) : 0;
    o->rock = ROCK_STONE;
    if (t0 >= 690 && ts >= 550 && r < 470) {              /* clay and sandstone: their edge winds, and steps in and out with the height like laid rock */
        int k = H & 15, w = (k < 8 ? k : 15 - k) * 5 - 18 + (int)(PM(M_ROCK, x, z, 4, S_SOIL + 3) >> 9);
        if (t0 + w >= 735 && ts + w >= 588) o->rock = r - w < 420 && var2 + w * 40 > 4500 ? ROCK_CLAY : r - w < 340 ? ROCK_SAND : ROCK_STONE;
    }
    t0 += (int)(j & 31) - 16;
    r += (int)((j >> 5) & 31) - 16;
    o->temp = t0 - g12_cool(H);
    o->rain = r;
    if (o->river) o->biome = o->temp < 330 ? LAND_FROZEN_RIVER : BIOME_RIVER;
    else if (H < SEA12 && cont < -1000 && o->temp >= 330 && !pool) o->biome = BIOME_OCEAN;
    else if (H >= SEA12 && H <= SEA12 + 1 && cont < -1200 && cont >= -5200 && !pool)
        o->biome = BLEND(ero) < -4000 ? LAND_STONY_SHORE : o->temp < 330 ? LAND_SNOWY_BEACH : BIOME_BEACH;
    else {
        o->biome = g12_land(t0, r, cont, H, BLEND(mt), BLEND(ero), BLEND(var), var2, ts);
        if (o->biome == BIOME_SWAMP && H > SEA12 + 8) o->biome = var2 > -3000 ? LAND_DARK_FOREST : BIOME_FOREST;   /* wet, but too high for a swamp */
    }
    o->biome = g12_fit(o->biome, ts);
    if (o->biome == LAND_FROZEN_RIVER && H < SEA12) o->cold = 255;   /* plain ice, as ever */
}

/* ---- the surface ----
 * slope is the 2D land's, in 32nds of a block a block, so a hillside is one thing and not stripes where its steps fall;
 * rise is the step to the highest or lowest block beside it, for the crags that the 3D noise makes. Past two up in one
 * the rock shows; between one and two it is loose: gravel, coarse dirt and tufts of grass */
void g12_surface(uint64_t seed, int32_t X, int32_t Z, int H, int b, int slope, int rise, int shore, int rock, G12Top *o)
{
    uint32_t r = h3(seed, X >> 1, 12, Z >> 1, S_GRAV);
    int base = BASE(b), cliff = 0, loose = 0;
    int32_t n = 0, m = 0;
    bid_t top = B_GRASS, under = B_DIRT, stone = rock == ROCK_CLAY ? B_TERRACOTTA : rock == ROCK_SAND ? B_SANDSTONE : B_STONE;
    int ud = 3, sd = 0;
    if (H < SEA12) {                                /* under water: sand and gravel beds, clay in the shallows */
        if (base == BIOME_RIVER) top = (r & 3) == 0 ? B_GRAVEL : B_SAND;
        else if (base == BIOME_OCEAN) top = H < SEA12 - 14 ? ((r & 1) ? B_GRAVEL : B_SAND) : (pick(r >> 8, 7) == 0 ? B_GRAVEL : B_SAND);
        else if (base == BIOME_SWAMP) top = B_DIRT;
        else top = (r & 7) == 0 ? B_GRAVEL : B_SAND;
        ud = 2;
        if (H >= SEA12 - 6 && base != BIOME_RIVER && PM(M_CLAY, X, Z, 3, S_CLAY) < -9000) top = B_CLAY;
        o->top = o->under = top; o->ud = ud; o->sd = 0;
        return;
    }
    if (slope > 24 || rise > 1 || H > 116 || LANDS[b].base == BIOME_MOUNTAINS || LANDS[b].base == BIOME_TAIGA || b >= LAND_MEADOW) {
        n = PM(M_SOIL, X, Z, 3, S_SOIL);
        cliff = H > SEA12 + 2 && (slope + (n >> 11) >= 62 || rise >= 4);
        loose = !cliff && H > SEA12 + 2 && slope + (n >> 10) >= 38;
    }
    switch (b) {
    case LAND_BADLANDS: case LAND_ERODED_BADLANDS: case LAND_WOODED_BADLANDS:
        /* bands of coloured clay all the way down to the sea, red sand on the low flats, a grassy wood up high */
        top = under = B_TERRACOTTA; ud = clampi(H - (SEA12 - 12), 3, 120);
        if (b == LAND_WOODED_BADLANDS && !cliff && !loose) top = n > 4000 ? B_COARSE_DIRT : B_GRASS;
        else if (!cliff && !loose && H <= SEA12 + 6 + (int)(r & 3)) top = B_RED_SAND;
        break;
    case LAND_STONY_SHORE: top = under = B_STONE; break;
    case LAND_MUSHROOM_FIELDS: top = B_MYCELIUM; break;
    case LAND_ICE_SPIKES: top = B_SNOW; under = B_PACKED_ICE; ud = 4; break;
    case LAND_GLACIER:                                  /* packed ice under snow, swept bare in streaks and on its steps */
        if (cliff && slope >= 80) { top = under = B_STONE; break; }
        n = PM(M_SOIL, X, Z, 3, S_SOIL);
        top = cliff || loose || n > 6500 ? B_PACKED_ICE : B_SNOW; under = B_PACKED_ICE; ud = 6;
        break;
    case LAND_FROZEN_PEAKS:                             /* snow, with packed ice where the wind scoured it, crags of stone */
        m = PM(M_SOIL1, X, Z, 2, S_SOIL + 1);
        if (cliff) { top = under = B_STONE; break; }
        top = n > 5000 ? B_PACKED_ICE : B_SNOW; under = top == B_PACKED_ICE || m > 8000 ? B_PACKED_ICE : B_SNOW; ud = 2;
        break;
    case LAND_SNOWY_SLOPES: case LAND_JAGGED_PEAKS: case LAND_GROVE:
        if (cliff) { top = under = B_STONE; break; }
        if (b == LAND_GROVE && n <= 0) break;           /* snowy grass under the firs, drifts in the open */
        top = B_SNOW; under = loose || b == LAND_GROVE ? B_STONE : B_SNOW; ud = 2;
        if (H < SEA12 + 24 && n > 6000) top = under = (r & 1) ? B_GRAVEL : B_STONE;   /* bare rock on the cold islands */
        else if (b != LAND_JAGGED_PEAKS && !loose && PM(M_POWDER, X, Z, 2, S_SOIL + 2) > 13000) top = under = B_POWDER_SNOW;
        break;
    case LAND_STONY_PEAKS: top = under = n > 9000 && !cliff && rock == ROCK_STONE ? B_GRAVEL : stone; break;
    default:
        if (cliff) { top = under = stone; break; }
        if (base == BIOME_BEACH) { top = under = PM(M_BEACH, X, Z, 4, S_GRAV + 1) > 9000 ? B_GRAVEL : B_SAND; sd = 2; break; }
        if (base == BIOME_DESERT || base == BIOME_ICE_DESERT) { top = under = B_SAND; ud = 4; sd = 3; if (loose) { ud = 1; sd = 6; } break; }
        if (shore && H <= SEA12 + 1 && !snowy(b) && base != BIOME_SWAMP) { top = under = B_SAND; sd = 1; break; }
        if (loose) {                                    /* the steeper, the less grass holds */
            m = PM(M_SOIL1, X, Z, 2, S_SOIL + 1) + (slope - 44) * 450;
            if (m > -2000) { top = n <= 0 ? B_COARSE_DIRT : rock == ROCK_STONE ? B_GRAVEL : stone; under = n > 0 ? top : B_DIRT; ud = 1; }
            if (m > 9000) top = under = stone;
            break;
        }
        if (H > 138 && n + (H - 156) * 700 > 0) { top = under = n > 7000 && rock == ROCK_STONE ? B_GRAVEL : stone; break; }   /* bare heights */
        switch (b) {
        case LAND_GIANT_TAIGA:                          /* the forest floor: podzol, worn bare in places */
            top = n > 9000 ? B_COARSE_DIRT : PM(M_SOIL1, X, Z, 2, S_SOIL + 1) < 6000 ? B_PODZOL : B_GRASS;
            break;
        case LAND_BAMBOO_JUNGLE: if (n > 3000) top = B_PODZOL; break;
        case LAND_GREEN_TAIGA: if (n > 8000) top = B_PODZOL; break;
        case LAND_SEASONAL: if (n > 11000) top = B_COARSE_DIRT; break;
        case LAND_GRAVELLY_HILLS: if (n > -3000) top = under = B_GRAVEL; break;
        case LAND_WINDSWEPT_HILLS: case LAND_WINDSWEPT_FOREST: if (n > 12000) top = under = B_STONE; break;
        case LAND_WINDSWEPT_SAVANNA: if (n > 6000) top = B_COARSE_DIRT; break;
        default: break;
        }
        break;
    }
    if (under == B_TERRACOTTA) ud = clampi(H - (SEA12 - 12), 3, 120);
    o->top = top; o->under = under; o->ud = ud; o->sd = sd;
}

/* ---- frozen seas ----
 * Cracks of open water where a bent slow noise crosses zero, wider in some seas than in others and toward warmer water,
 * until only loose floes are left; snow fields, ridges where two sheets met, and icebergs over deep water */
int g12_ice(uint64_t seed, int32_t X, int32_t Z, int depth, int cold)
{
    int32_t mask = PM(M_MASK, X, Z, 8, S_ICE12), a, t, b;
    int32_t wx = X + (PM(M_BENDX, X, Z, 4, S_ICE12 + 4) >> 11), wz = Z + (PM(M_BENDZ, X, Z, 4, S_ICE12 + 5) >> 11);
    if (depth >= 5) {
        b = PM(M_BERG0, wx, wz, 5, S_ICE12 + 1) + PM(M_BERG1, X, Z, 4, S_ICE12 + 2) / 3 + mask / 8 - 13000;
        if (b > 0) {                                    /* steep sides, a top that leans one way or the other */
            int cap = clampi(5 + ((PM(M_BERG2, X, Z, 6, S_ICE12 + 3) + (b >> 1)) >> 10), 2, G12_BERG), up = 1 + (b * 3 >> 9);
            return 3 + (up < cap ? up : cap);
        }
    }
    if (depth >= 2) {
        a = PM(M_CRK0, wx, wz, 6, S_ICE12 + 6) + PM(M_CRK1, wx, wz, 5, S_ICE12 + 7) / 4;
        if (a < 0) a = -a;
        t = clampi(1100 + mask / 8, 500, 2600);
        if (cold < 60) t += (60 - cold) * 200;
        if (a < t) return 0;
        a = PM(M_RDG, wx, wz, 6, S_ICE12 + 8); if (a < 0) a = -a;
        if (a < 420 && cold >= 40) return 3;
    } else if (cold < 21) return 0;
    return PM(M_SNOWF, wx + (wx >> 2), wz + (wx >> 2), 5, S_ICE12 + 9) + mask / 4 > 2500 ? 2 : 1;   /* slanted, so no edge follows the grid */
}
