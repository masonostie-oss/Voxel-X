/* 0.9.5: terrain 6 under the ground: caves, lakes, springs, ore veins, dungeons, the Nether's fire and mushrooms
 * (see gen6.h). STUB from the 0.9.5 base: does nothing; the under part replaces it. SPDX-License-Identifier: MIT */
#include "gen6.h"

void g6_ores(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS]) { (void)seed; (void)cx; (void)sy; (void)cz; (void)out; }
int  g6_carve(uint64_t seed, const G6Col *c, int sy, bid_t out[SEC_CELLS]) { (void)seed; (void)c; (void)sy; (void)out; return 0; }
int  g6_open(uint64_t seed, int32_t x, int y, int32_t z) { (void)seed; (void)x; (void)y; (void)z; return 0; }
int  g6_springs(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS]) { (void)seed; (void)cx; (void)sy; (void)cz; (void)out; return 0; }
int  g6_dungeon(uint64_t seed, int32_t cx, int32_t cz, Dungeon *d) { (void)seed; (void)cx; (void)cz; (void)d; return 0; }
void g6_nether(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS]) { (void)seed; (void)cx; (void)sy; (void)cz; (void)out; }
