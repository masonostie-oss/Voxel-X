/* 0.9.5: terrain 6, land shape, climate, biomes, surface, plants and trees (see gen6.h).
 * STUB from the 0.9.5 base: plain rolling land so the other part has ground to work in; the shape part replaces it.
 * SPDX-License-Identifier: MIT */
#include "gen6.h"
#include <string.h>

static int32_t vnoise(uint64_t seed, int32_t x, int32_t z, int shift, uint32_t salt)
{
    int32_t gx = floor_shift(x, shift), gz = floor_shift(z, shift);
    int32_t tx = ((x - gx * (1 << shift)) * 256) >> shift, tz = ((z - gz * (1 << shift)) * 256) >> shift;
    int32_t a = (int32_t)(gen_hash(seed, gx, 0, gz, salt) & 0xFFFF), b = (int32_t)(gen_hash(seed, gx + 1, 0, gz, salt) & 0xFFFF);
    int32_t c = (int32_t)(gen_hash(seed, gx, 0, gz + 1, salt) & 0xFFFF), d = (int32_t)(gen_hash(seed, gx + 1, 0, gz + 1, salt) & 0xFFFF);
    int32_t ab = a + ((b - a) * tx) / 256, cd = c + ((d - c) * tx) / 256;
    return ab + ((cd - ab) * tz) / 256;
}

int g6_surface(uint64_t seed, int32_t x, int32_t z) { return 56 + (int)(vnoise(seed, x, z, 5, 6001) / 2600); }
int g6_biome(uint64_t seed, int32_t x, int32_t z) { return g6_surface(seed, x, z) < SEA_LEVEL - 4 ? BIOME_OCEAN : BIOME_PLAINS; }

const G6Col *g6_col(uint64_t seed, int32_t cx, int32_t cz)
{
    static G6Col c;
    int x, z;
    if (c.ok && c.seed == seed && c.cx == cx && c.cz == cz) return &c;
    c.maxh = 0;
    for (z = -1; z <= 16; z++) for (x = -1; x <= 16; x++) {
        int h = g6_surface(seed, cx * 16 + x, cz * 16 + z);
        c.h[z + 1][x + 1] = (int16_t)h;
        c.wet[z + 1][x + 1] = (uint8_t)(h < SEA_LEVEL);
        if (x >= 0 && x < 16 && z >= 0 && z < 16) {
            c.biome[z][x] = (uint8_t)g6_biome(seed, cx * 16 + x, cz * 16 + z);
            if (h > c.maxh) c.maxh = h;
        }
    }
    c.seed = seed; c.cx = cx; c.cz = cz; c.ok = 1;
    return &c;
}

int gen6_section(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    const G6Col *c = g6_col(seed, cx, cz);
    int x, y, z, oy = sy * 16, lamps = 0;
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        int h = c->h[z + 1][x + 1];
        for (y = 0; y < 16; y++) {
            int wy = oy + y;
            bid_t id = B_AIR;
            if (wy == 0) id = B_BEDROCK;
            else if (wy < h - 3) id = B_STONE;
            else if (wy < h) id = c->wet[z + 1][x + 1] ? B_SAND : B_DIRT;
            else if (wy == h) id = c->wet[z + 1][x + 1] ? B_SAND : B_GRASS;
            else if (wy <= SEA_LEVEL) id = B_WATER;
            out[CIDX(x, y, z)] = id;
        }
    }
    g6_ores(seed, cx, sy, cz, out);
    lamps |= g6_carve(seed, c, sy, out);
    lamps |= g6_springs(seed, cx, sy, cz, out);
    return lamps;
}
