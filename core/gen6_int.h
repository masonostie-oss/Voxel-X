/* 1.9.8: what core/gen6.c and core/gen12.c share: the salts, the hash, the gradient noise, a grid point and a column's
 * numbers. Moved here from gen6.c as they were, so terrains 6 to 11 make the same land. SPDX-License-Identifier: MIT */
#ifndef VX_GEN6_INT_H
#define VX_GEN6_INT_H
#include "gen6.h"

enum { S_WX = 6101, S_WZ, S_CONT = 6111, S_ERO = 6121, S_HILL = 6131, S_RIDGE = 6141, S_RIV = 6151, S_RWX = 6161, S_RWZ,
       S_TEMP = 6171, S_RAIN = 6181, S_D3 = 6191, S_JIT = 6201, S_GRAV = 6211, S_CLAY = 6221, S_PLANT = 6231, S_PATCH,
       S_TREE = 6241, S_LEAF = 6251, S_MUSH = 6261, S_VAR = 6271, S_VAR2 = 6281,   /* 1.7.2: S_VAR, S_VAR2 */
       S_SPIRE = 6291, S_BAND = 6301, S_SOIL = 6311 };   /* 1.7.3 */

#define GN   9           /* grid points each way per column: x and z from -8 to 24, 4 apart */
#define Y3_0 64          /* the 3D lattice: y 64 to 128, 8 apart */
#define Y3_N 9
#define Y3_N9 25         /* 1.6.3: terrain 9's reaches 256 */
#define G9 (g6_gen >= 9) /* 1.6.3: terrain 9 (tall worlds): flatter plains, peaks to 240, land below 0 */
#define TOP9 240         /* terrain 9's land never reaches higher */
#define G10 (g6_gen >= 10) /* 1.7.2: terrain 10: terrain 9's land with about 40 lands on it */
#define G12 (g6_gen >= 12) /* 1.9.8: terrain 12: mountain ranges, gentler islands, frozen seas (core/gen12.c) */
#define BASE(b) (LANDS[b].base)   /* 1.7.2: the Beta land a land follows (itself for Beta's) */
#define SEA12 SEA_OF(12)
#define SEA6 SEA_OF(g6_gen)  /* 1.9.8: the sea of the terrain being made */
#define FLAT3 (SEA6 + 2)   /* at and under this the ground is 2D only, so water never hangs over air */
#define WC   110         /* river noise: the channel */
#define WV   900         /*              and its valley */

static inline uint32_t h3(uint64_t seed, int32_t x, int32_t y, int32_t z, uint32_t salt)
{
    uint32_t h = (uint32_t)seed ^ salt;
    h = (h ^ (uint32_t)x) * 0x9E3779B1u;  h ^= h >> 15;
    h = (h ^ (uint32_t)y ^ (uint32_t)(seed >> 32)) * 0x85EBCA6Bu;  h ^= h >> 13;
    h = (h ^ (uint32_t)z) * 0xC2B2AE35u;  h ^= h >> 16;
    return h;
}

/* biome_snowy without a call (1.7.1: the land's row) */
#define snowy(b) (LANDS[b].flags & LF_SNOWY)
/* 0.9.5: a number from 0 to n - 1 from 16 bits of a hash, with no divide (the DSi has none) */
static inline int pick(uint32_t r, int n) { return (int)(((r & 0xFFFFu) * (uint32_t)n) >> 16); }
static inline int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int32_t fade(int32_t t) { return (t * t * (768 - 2 * t)) >> 16; }   /* smoothstep on 0..256 */

/* gradient noise: 8 slanted gradients at the corners of a 2^sh grid, blended with smoothstep. About -25000..25000,
 * spread 8200. Shifts of 8 and more step the fraction by 2^(sh - 8) blocks, too little to see */
static int32_t pn2(uint64_t seed, int32_t x, int32_t z, int sh, uint32_t salt)
{
    static const int8_t GX[8] = { 3, 1, -1, -3, -3, -1, 1, 3 }, GZ[8] = { 1, 3, 3, 1, -1, -3, -3, -1 };
    int32_t gx = x >> sh, gz = z >> sh, fx = x - (gx << sh), fz = z - (gz << sh), u, v, a, b, d00, d10, d01, d11;
    uint32_t k00, k10, k01, k11;
    if (sh >= 8) { fx >>= sh - 8; fz >>= sh - 8; } else { fx <<= 8 - sh; fz <<= 8 - sh; }
    u = fade(fx); v = fade(fz);
    k00 = h3(seed, gx, 0, gz, salt) >> 29;     k10 = h3(seed, gx + 1, 0, gz, salt) >> 29;
    k01 = h3(seed, gx, 0, gz + 1, salt) >> 29; k11 = h3(seed, gx + 1, 0, gz + 1, salt) >> 29;
    d00 = GX[k00] * fx + GZ[k00] * fz;          d10 = GX[k10] * (fx - 256) + GZ[k10] * fz;
    d01 = GX[k01] * fx + GZ[k01] * (fz - 256);  d11 = GX[k11] * (fx - 256) + GZ[k11] * (fz - 256);
    a = d00 + (((d10 - d00) * u) >> 8);
    b = d01 + (((d11 - d01) * u) >> 8);
    return (a + (((b - a) * v) >> 8)) * 48;
}

/* ---- the grid: one point every 4 blocks ---- */
typedef struct {
    int32_t h16;            /* land height in 16ths of a block, before rivers */
    int16_t cont, riv;      /* continentalness, the river noise */
    int16_t amp16;          /* how far the 3D noise moves the ground, in 16ths */
    int16_t temp, rain;     /* per mille */
    int16_t ero;            /* 1.6.3: the erosion noise, kept for 1.7's lands (terrain 9 only) */
    int16_t var, var2;      /* 1.7.2: terrain 10: slow noises that pick a land's smaller lands and its larger ones */
    int16_t ts;             /* 1.7.2: terrain 10: the temperature without its finer wave, so hot lands never touch snow */
    int16_t mt, vs;         /* 1.9.8: terrain 12: how far into the mountains (0 to 256), and how wide a river's valley is here */
} GPt;

/* ---- one column ---- */
typedef struct {
    int H2, amp16, biome, temp, rain, cont, river;   /* 2D height, 3D strength, biome, climate */
    int h16, rock, cold;             /* 1.9.8: terrain 12: the 2D height in 16ths, what its cliffs are made of (ROCK_*), and
                                      * how far a sea is into the cold that freezes it (0: not at all, 21: Beta's edge) */
} ColR;
enum { ROCK_STONE, ROCK_SAND, ROCK_CLAY };

/* ---- core/gen6.c's own, that terrain 12 uses too ---- */
int g6_climate_biome(int t, int r);
int g6_land_fit(int L, int ts);

/* ---- core/gen12.c: terrain 12 ---- */
void g12_grid(uint64_t seed, int32_t gx, int32_t gz, GPt *o);             /* a grid point, 4 blocks apart */
void g12_col(uint64_t seed, const GPt *g00, const GPt *g10, const GPt *g01, const GPt *g11, int fx, int fz,
             int32_t x, int32_t z, ColR *o);                              /* one column between four of them */
int  g12_land(int t0, int r, int cont, int H, int mt, int ero, int var, int var2, int ts);   /* the land there */
int g12_fit(int b, int ts);
typedef struct { bid_t top, under; int ud, sd; } G12Top;                   /* the surface: under goes ud deep, sandstone sd more */
void g12_surface(uint64_t seed, int32_t X, int32_t Z, int H, int b, int slope, int rise, int shore, int rock, G12Top *o);
/* what lies on a cold sea: 0 open water, 1 bare ice, 2 ice under thin snow, 3 a ridge one high, 4 and up an iceberg (n - 3) high */
int  g12_ice(uint64_t seed, int32_t X, int32_t Z, int depth, int cold);
#define G12_BERG 13                                                       /* the highest iceberg, over the water */
int  g12_cool(int H);                                                     /* how much colder it is at a height */

#endif
