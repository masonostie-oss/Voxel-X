/* 0.9.6: grass and leaf colours by biome. Each column keeps the colour at every corner of its blocks (17 x 17),
 * worked out once when it loads from the biomes on an 8-block grid around it, each grid point the average of the
 * 3 x 3 about it (24 blocks across), so terrain 6's jittered borders blend instead of speckling. Neighbours
 * share the grid, so their shared edge matches. The renderers multiply a quad's light by the colour at each of its
 * corners (tint_corners). Drawing only: nothing here touches the blocks, the light or the Sim.
 * SPDX-License-Identifier: MIT */
#include "gen6.h"

/* our own colours, 0..255: grass, then leaves. Warm yellow-greens where it is dry and hot, deep greens where it
 * is wet, blue-greens where it is cold */
static const uint8_t BIOME_RGB[BIOME_ALL][2][3] = {
    { { 134, 186,  82 }, {  96, 158,  50 } },   /* plains */
    { { 112, 178,  70 }, {  80, 150,  46 } },   /* forest */
    { { 190, 182,  88 }, { 168, 162,  60 } },   /* desert: its edges */
    { { 126, 178, 150 }, {  94, 156, 122 } },   /* snowy (version 2) */
    { { 122, 168, 108 }, {  92, 144,  84 } },   /* mountains */
    { { 128, 184,  86 }, {  92, 156,  54 } },   /* ocean */
    { {  74, 172,  46 }, {  48, 148,  28 } },   /* rainforest */
    { { 104, 122,  58 }, {  80, 102,  42 } },   /* swamp */
    { { 150, 188,  66 }, { 118, 166,  40 } },   /* seasonal forest */
    { { 184, 180,  84 }, { 160, 158,  58 } },   /* savanna */
    { { 162, 178,  84 }, { 138, 156,  58 } },   /* shrubland */
    { { 108, 164, 128 }, {  80, 140, 104 } },   /* taiga */
    { { 124, 170, 148 }, {  96, 148, 124 } },   /* tundra */
    { { 136, 176, 162 }, { 106, 154, 138 } },   /* ice desert */
    { { 128, 184,  86 }, {  92, 156,  54 } },   /* river */
    { { 140, 186,  84 }, { 104, 160,  52 } },   /* beach */
};
static const uint8_t CLASSIC_RGB[2][3] = { { 128, 186, 80 }, { 92, 158, 50 } };   /* classic worlds: one colour */

static uint16_t rgb555(int r, int g, int b) { return (uint16_t)(0x8000 | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3)); }

void tint_column(const World *w, Column *c)
{
    int16_t sum[3][5][2][3];                            /* sums of 3 grid rows, then of the 3 x 3 box */
    uint8_t bio[5][5];
    int16_t pt[3][3][2][3];                             /* the blended colour at grid points 0, 8 and 16 */
    int i, j, k, ch, x, z;
    if (w->gen < 2 || IN_NETHER(c->cx * 16)) {
        for (k = 0; k < 2; k++) {
            uint16_t v = rgb555(CLASSIC_RGB[k][0], CLASSIC_RGB[k][1], CLASSIC_RGB[k][2]);
            for (i = 0; i < TINT_N * TINT_N; i++) c->tint[k][i] = v;
        }
        return;
    }
    /* the biomes every 8 blocks from 8 before the column to 8 past it; terrain 6 reads its climate grid's cache,
     * which the column's own terrain uses next */
    if (w->gen >= 6) g6_gen = w->gen;                 /* 1.6.3: terrain 9's land differs */
    for (j = 0; j < 5; j++) for (i = 0; i < 5; i++) {
        int b = w->gen >= 6 ? g6_grid_biome(w->seed, c->cx * 4 + i * 2 - 2, c->cz * 4 + j * 2 - 2)
                            : gen_biome_at(w->seed, w->gen, c->cx * 16 + i * 8 - 8, c->cz * 16 + j * 8 - 8);
        bio[j][i] = (uint8_t)(b >= 0 && b < BIOME_ALL ? b : BIOME_PLAINS);
    }
    /* each of the column's 9 grid points averages the 9 about it (24 blocks across) */
    for (j = 0; j < 3; j++) for (i = 0; i < 5; i++) for (k = 0; k < 2; k++) for (ch = 0; ch < 3; ch++)
        sum[j][i][k][ch] = (int16_t)(BIOME_RGB[bio[j][i]][k][ch] + BIOME_RGB[bio[j + 1][i]][k][ch] + BIOME_RGB[bio[j + 2][i]][k][ch]);
    for (j = 0; j < 3; j++) for (i = 0; i < 3; i++) for (k = 0; k < 2; k++) for (ch = 0; ch < 3; ch++)
        pt[j][i][k][ch] = (int16_t)(((sum[j][i][k][ch] + sum[j][i + 1][k][ch] + sum[j][i + 2][k][ch]) * 455 + 2048) >> 12);   /* / 9 */
    /* each corner from its 4 grid points, straight lines between: down a row of grid points first (in 8ths), then
     * across in steps (in 64ths), so the 289 corners take additions only */
    for (z = 0; z < TINT_N; z++) {
        int gj = z >> 3, fz = z & 7, j1 = gj < 2 ? gj + 1 : 2;
        int zc[3][2][3];
        for (i = 0; i < 3; i++) for (k = 0; k < 2; k++) for (ch = 0; ch < 3; ch++)
            zc[i][k][ch] = pt[gj][i][k][ch] * (8 - fz) + pt[j1][i][k][ch] * fz;
        for (k = 0; k < 2; k++) {
            uint16_t *o = &c->tint[k][z * TINT_N];
            for (i = 0; i < 2; i++) {
                int r = zc[i][k][0] * 8 + 32, g = zc[i][k][1] * 8 + 32, b = zc[i][k][2] * 8 + 32;
                int dr = zc[i + 1][k][0] - zc[i][k][0], dg = zc[i + 1][k][1] - zc[i][k][1], db = zc[i + 1][k][2] - zc[i][k][2];
                for (x = 0; x < 8; x++, r += dr, g += dg, b += db)
                    *o++ = (uint16_t)(0x8000 | ((b >> 9) << 10) | ((g >> 9) << 5) | (r >> 9));
            }
            *o = (uint16_t)(0x8000 | (((zc[2][k][2] * 8 + 32) >> 9) << 10) | (((zc[2][k][1] * 8 + 32) >> 9) << 5) | ((zc[2][k][0] * 8 + 32) >> 9));
        }
    }
}

/* which colour a texture takes: the textures drawn pale for it (birch and spruce leaves keep their own colours, as
 * in Beta). The same ids as the texture part's tex_tinted(), which can take its place at the join */
int tint_kind(int tex)
{
    return tex_tinted(tex);                             /* the textures core/tex.c draws pale for this */
}

int tint_corners(const Column *c, int tex, const uint8_t pos[4][3], uint16_t out[4])
{
    int kind = tint_kind(tex), k;
    if (!kind) return 0;
    for (k = 0; k < 4; k++) {                           /* quarter blocks; a corner past the column takes its edge */
        int x = pos[k][0] >> 2, z = pos[k][2] >> 2;
        if (x > 16) x = 16;
        if (z > 16) z = 16;
        out[k] = c->tint[kind - 1][z * TINT_N + x];
    }
    return 1;
}

/* a held or dropped block of a tinted texture: the classic worlds' colour (white for any other texture) */
uint16_t tint_plain(int tex)
{
    int kind = tint_kind(tex);
    return kind ? rgb555(CLASSIC_RGB[kind - 1][0], CLASSIC_RGB[kind - 1][1], CLASSIC_RGB[kind - 1][2]) : 0xFFFF;
}
