/* 0.9.5: terrain 6, the generator for new worlds. Two files share this header:
 *   core/gen6.c        land shape, rivers, climate and biomes, surface blocks, plants, trees, snow and ice
 *   core/gen6_under.c  caves, lakes, springs, ore veins, dungeons and the Nether's fire and mushrooms
 * Like every terrain version it is a pure function of (seed, position), so load order cannot matter.
 * Once 0.9.5 ships its output must never change (a later change means a terrain 7).
 * SPDX-License-Identifier: MIT */
#ifndef VX_GEN6_H
#define VX_GEN6_H
#include "core.h"

/* One column's land, worked out once per column and shared by its 8 sections. h and wet also hold a ring of one
 * column around the 16 x 16, so the edges can see their neighbours: index [z + 1][x + 1], x and z from -1 to 16. */
typedef struct {
    int ok, maxh;                    /* maxh: the highest ground in the 16 x 16 */
    uint64_t seed;
    int32_t cx, cz;
    int16_t h[18][18];               /* the highest ground block (not water, not plants or trees) before caves and lakes */
    uint8_t wet[18][18];             /* water (sea, river or swamp pool) lies on top of that ground */
    uint8_t biome[16][16];           /* BIOME_* */
} G6Col;

/* ---- core/gen6.c ---- */
const G6Col *g6_col(uint64_t seed, int32_t cx, int32_t cz);             /* cached: the last column asked for */
extern int g6_gen;                    /* 1.5: the terrain gen6_section makes, 6 to 8 */
int  gen6_section(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS]);   /* as gen_section */
int  gen6_col_cached(uint64_t seed, int32_t cx, int32_t cz);   /* 1.9: the column's plan is made */
int  gen6_step(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS], int step, int *lamps);   /* 1.9: 1 while more steps follow */
int  g6_surface(uint64_t seed, int32_t x, int32_t z);                    /* the ground height at one x, z */
int  g6_biome(uint64_t seed, int32_t x, int32_t z);
int  g6_sea_ice(uint64_t seed, int32_t x, int32_t z);                    /* 1.9.8: terrain 12: what floats there */
int  g6_grid_biome(uint64_t seed, int32_t gx, int32_t gz);   /* 0.9.6: the climate's biome at x = 4 gx, z = 4 gz alone */

/* ---- core/gen6_under.c ----
 * gen6_section calls these in this order: the land (stone, water, air) and its surface blocks are laid first,
 * then g6_ores, then g6_carve, then the plants, trees, snow and ice (only on solid ground), then g6_springs.
 * gen_section carves dungeons after gen6_section returns. */
void g6_ores(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS]);   /* veins replace stone */
int  g6_carve(uint64_t seed, const G6Col *c, int sy, bid_t out[SEC_CELLS]);      /* caves and lakes; nonzero if lava */
int  g6_open(uint64_t seed, int32_t x, int y, int32_t z);   /* would caves or lakes remove the ground block here? */
int  g6_springs(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS]);   /* nonzero if lava */
int  g6_dungeon(uint64_t seed, int32_t cx, int32_t cz, Dungeon *d);   /* gen_dungeon for terrain 6 */
extern const uint8_t DUN_SIZE[DUN_STYLES][2];                          /* 1.9.8: core/place.c: each kind's size, */
void dungeon_lay(Dungeon *d, uint32_t r);                              /* where its spawner and chests go, */
void dungeon12_put(uint64_t seed, const Dungeon *d, int32_t ox, int oy, int32_t oz, bid_t out[SEC_CELLS]);   /* and its blocks */
void g6_nether(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS]);  /* after nether_section */
int  g7_extras(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS]);  /* 1.3: terrain 7's stones and ores */
void g9_ground(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS]);  /* 1.6.3: terrain 9's ores, shale and
                                                         * fossils, in place of g6_ores (and of g7_extras' veins) */

#endif
