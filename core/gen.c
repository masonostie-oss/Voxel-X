/* Terrain generator. A pure function of (seed, position), so load order cannot matter.
 * Changing any output here means GEN_VERSION must go up. SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

static uint32_t hash3(uint64_t seed, int32_t x, int32_t y, int32_t z, uint32_t salt)
{
    uint32_t h = (uint32_t)seed ^ salt;
    h = (h ^ (uint32_t)x) * 0x9E3779B1u;  h ^= h >> 15;
    h = (h ^ (uint32_t)y ^ (uint32_t)(seed >> 32)) * 0x85EBCA6Bu;  h ^= h >> 13;
    h = (h ^ (uint32_t)z) * 0xC2B2AE35u;  h ^= h >> 16;
    return h;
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

void gen_section(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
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
