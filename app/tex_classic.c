/* 1.9.7: Classic: the game's pictures as they were up to 1.9, kept for good. This is core/tex.c as it stood before the
 * main set was drawn again, with its functions renamed, and the sky's and the cracks' pictures beside it. DON'T CHANGE
 * IT: tests/test_app.c pins its checksum. A picture added after 1.9 isn't here: it comes from the main set (CLASSIC_T,
 * CLASSIC_I). It relies on T_ and I_ numbers staying what they are (new ones go at the end).
 * SPDX-License-Identifier: MIT */
#include "../core/core.h"
#include "pack.h"
#include <string.h>

static const uint8_t CLASSIC_WOOL[16][3] = {
    { 226, 226, 222 }, { 232, 128, 52 }, { 188, 76, 196 }, { 108, 142, 212 }, { 204, 192, 44 }, { 70, 178, 58 },
    { 214, 134, 156 }, { 68, 68, 70 }, { 160, 164, 164 }, { 46, 118, 142 }, { 126, 62, 182 }, { 46, 58, 148 },
    { 84, 54, 32 }, { 58, 80, 28 }, { 164, 48, 42 }, { 28, 24, 24 } };   /* the wool colours of 1.9 */

/* ---- helpers ---- */
static uint32_t th(int t, int x, int y)
{
    uint32_t h = (uint32_t)t * 374761393u + (uint32_t)x * 668265263u + (uint32_t)y * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static int cl(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static uint16_t rgb(int r, int g, int b)
{
    return (uint16_t)(0x8000 | ((cl(b) >> 3) << 10) | ((cl(g) >> 3) << 5) | (cl(r) >> 3));
}
static uint16_t speck(int t, int x, int y, int r, int g, int b, int amp)
{
    int n = (int)(th(t, x, y) % (uint32_t)(2 * amp + 1)) - amp;
    return rgb(r + n, g + n, b + n);
}
/* a colour made lighter (v > 0) or darker (v < 0) in 64ths, keeping its hue */
static uint16_t tone(int r, int g, int b, int v) { return rgb(r + r * v / 64, g + g * v / 64, b + b * v / 64); }
static uint16_t tonek(const uint8_t *k, int v) { return tone(k[0], k[1], k[2], v); }
/* the same for a texel already made (5 bits a channel) */
static uint16_t retone(uint16_t p, int v)
{
    int r = p & 31, g = (p >> 5) & 31, b = (p >> 10) & 31;
    r += r * v / 64; g += g * v / 64; b += b * v / 64;
    r = r < 0 ? 0 : r > 31 ? 31 : r; g = g < 0 ? 0 : g > 31 ? 31 : g; b = b < 0 ? 0 : b > 31 ? 31 : b;
    return (uint16_t)(0x8000 | (b << 10) | (g << 5) | r);
}
/* smooth noise 0..255 that tiles over 16 texels, from a lattice every s texels (s = 2, 4 or 8) */
static int vn(int t, int x, int y, int s)
{
    int n = 16 / s, gx = x / s, gy = y / s, fx = x % s, fy = y % s;
    int a = (int)(th(t, gx, gy) & 255), b = (int)(th(t, (gx + 1) % n, gy) & 255);
    int c = (int)(th(t, gx, (gy + 1) % n) & 255), d = (int)(th(t, (gx + 1) % n, (gy + 1) % n) & 255);
    int top = a * (s - fx) + b * fx, bot = c * (s - fx) + d * fx;
    return (top * (s - fy) + bot * fy) / (s * s);
}
/* a few steps of light rather than a smooth ramp: reads as hand-placed pixels */
static int q(int v, int step) { return v >= 0 ? (v + step / 2) / step * step : -((-v + step / 2) / step * step); }

/* ---- stone and things made of it ---- */
static int stone_v(int t, int x, int y)
{
    int v = (vn(t, x, y, 4) - 128) / 9 + (vn(t + 11, x, y, 2) - 128) / 12 + (int)(th(t, x, y) % 5) - 2;
    if (vn(t + 23, x, y, 4) > 196 && (th(t + 5, x, y) & 3)) v -= 12;   /* a darker smudge */
    return q(v, 4);
}
static int crack_at(int t, int x, int y, int n)  /* 1.3.2 look: n short cracks, each a walk of a few texels */
{
    int k, i;
    for (k = 0; k < n; k++) {
        uint32_t r = th(t + 40 + k, 0, 0);
        int cx = (int)(r & 15), cy = (int)((r >> 4) & 15), len = 5 + (int)((r >> 8) % 3);
        for (i = 0; i < len; i++) {
            if (cx == x && cy == y) return 1;
            cx = (cx + 1) & 15;
            if ((r >> (12 + i * 2)) & 1) cy = (cy + (((r >> (13 + i * 2)) & 1) ? 1 : 15)) & 15;
        }
    }
    return 0;
}
static uint16_t stone_px(int x, int y)          /* 1.4 look: fine patches, one faint crack, a few specks, so a wall doesn't repeat */
{
    uint32_t h = th(T_STONE, x, y);
    int t = T_STONE, v = q((vn(t, x, y, 2) - 128) / 10 + (vn(t + 11, x, y, 4) - 128) / 14 + (int)(h % 5) - 2, 4);
    if (crack_at(t, x, y, 1)) v -= 12;
    else if (h % 11 == 0) v -= 8;
    else if (h % 19 == 0) v += 6;
    return tone(126, 126, 130, v);
}

static int isq(int v) { int r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }   /* start-up only */

/* cobbles: each texel belongs to its nearest stone (the seeds wrap, so it tiles); mortar where two stones meet */
static const int8_t COBS[10][2] = { { 2, 1 }, { 8, 2 }, { 13, 0 }, { 5, 6 }, { 11, 6 }, { 15, 10 }, { 1, 10 }, { 7, 11 }, { 11, 14 }, { 4, 15 } };
static uint16_t cobble_px(int t, int x, int y, const uint8_t *k, int moss)
{
    int i, d1 = 9999, d2 = 9999, id = 0, rx = 0, ry = 0, v, gap;
    for (i = 0; i < 10; i++) {
        int dx = x - COBS[i][0], dy = y - COBS[i][1], d;
        dx = dx > 8 ? dx - 16 : dx < -8 ? dx + 16 : dx;
        dy = dy > 8 ? dy - 16 : dy < -8 ? dy + 16 : dy;
        d = dx * dx * 16 + dy * dy * 20;
        if (d < d1) { d2 = d1; d1 = d; id = i; rx = dx; ry = dy; }
        else if (d < d2) d2 = d;
    }
    gap = isq(d2) - isq(d1);                                           /* in quarter texels, about */
    if (gap < 5) {                                                     /* mortar between the stones */
        if (moss && (th(t, x, y) % 3)) return speck(t, x, y, 64, 100, 48, 8);
        return speck(t, x, y, k[0] * 9 / 20, k[1] * 9 / 20, k[2] * 9 / 20 + 2, 3);
    }
    v = (int)(th(t + 1, id, 0) % 5) * 5 - 10;                         /* each stone a little lighter or darker */
    if (rx + ry < -1) v += 10;                                         /* lit from the top left */
    if (rx + ry > 1 && gap < 11) v -= 14;                              /* shadow at its lower right rim */
    v += (int)(th(t, x, y) % 5) - 2;
    if (moss && ry < 0 && vn(t + 3, x, y, 4) > 120) return tone(80, 124, 56, v / 2);   /* moss on top of the stones */
    return tonek(k, q(v, 4));
}

/* ---- ores: stone with lumps of the ore, each lit at its top left and shadowed at its lower right ---- */
static const int8_t ORE_AT[9][6][3] = {                                 /* x, y and shape of each lump */
    { { 1, 1, 0 }, { 9, 0, 1 }, { 5, 6, 2 }, { 12, 7, 0 }, { 0, 11, 1 }, { 8, 12, 2 } },   /* coal */
    { { 2, 1, 1 }, { 10, 3, 3 }, { 6, 7, 2 }, { 0, 9, 3 }, { 11, 11, 1 }, { 0, 0, 9 } },   /* iron */
    { { 1, 2, 3 }, { 9, 1, 1 }, { 5, 8, 3 }, { 12, 8, 2 }, { 1, 12, 1 }, { 0, 0, 9 } },   /* gold */
    { { 2, 2, 4 }, { 10, 4, 3 }, { 5, 9, 3 }, { 12, 11, 4 }, { 0, 0, 9 }, { 0, 0, 9 } },  /* diamond */
    { { 1, 1, 2 }, { 8, 0, 4 }, { 12, 5, 1 }, { 4, 7, 3 }, { 10, 11, 2 }, { 1, 12, 4 } },  /* lapis */
    { { 2, 1, 4 }, { 9, 2, 1 }, { 13, 8, 4 }, { 5, 7, 2 }, { 0, 12, 3 }, { 8, 12, 4 } },   /* redstone */
    { { 1, 0, 2 }, { 9, 1, 0 }, { 4, 6, 1 }, { 12, 7, 3 }, { 1, 11, 0 }, { 8, 12, 2 } },  /* 1.3: copper */
    { { 3, 1, 4 }, { 11, 3, 3 }, { 6, 9, 4 }, { 0, 0, 9 }, { 0, 0, 9 }, { 0, 0, 9 } },    /* emerald: three small crystals */
    { { 0, 1, 1 }, { 7, 0, 0 }, { 12, 4, 2 }, { 3, 6, 0 }, { 9, 9, 1 }, { 2, 12, 2 } } }; /* nitre: a pale crust */
static const uint8_t ORE_COL[9][3][3] = {                              /* light, body, dark */
    { { 100, 100, 108 }, { 46, 46, 50 }, { 18, 18, 20 } },
    { { 242, 216, 192 }, { 214, 172, 140 }, { 150, 104, 80 } },
    { { 255, 250, 170 }, { 248, 210, 52 }, { 184, 130, 14 } },
    { { 226, 255, 252 }, { 92, 230, 222 }, { 26, 144, 146 } },
    { { 100, 140, 238 }, { 36, 74, 190 }, { 16, 32, 112 } },
    { { 255, 124, 112 }, { 216, 24, 20 }, { 126, 8, 8 } },
    { { 240, 160, 110 }, { 196, 104, 66 }, { 82, 150, 120 } },           /* 1.3: copper, its dark edge gone green */
    { { 170, 255, 190 }, { 40, 200, 90 }, { 10, 110, 50 } },
    { { 252, 250, 238 }, { 226, 220, 200 }, { 168, 160, 140 } } };
/* lump shapes, as bits of a 4x3 box (bit = row * 4 + col): a round lump, two crooked ones, a small one, a cross */
static const uint16_t LUMP[5] = { 0x6F6, 0x673, 0xE72, 0x073, 0x272 };
static uint16_t new_stone_px(int t, int x, int y);
/* the rock an ore sits in: stone, or 1.6.3's shale */
static uint16_t ore_rock(int shale, int x, int y) { return shale ? new_stone_px(T_SHALE, x, y) : stone_px(x, y); }
static void ore_tex(int t, uint16_t out[256])
{
    static const uint8_t OF[] = { T_COAL_ORE, T_IRON_ORE, T_GOLD_ORE, T_DIAMOND_ORE, T_LAPIS_ORE, T_REDSTONE_ORE,
                                  T_COPPER_ORE, T_EMERALD_ORE, T_NITRE_ORE };
    uint8_t m[256];
    int o = 0, i, x, y, sh9 = t >= T_SHALE_ORE && t < T_SHALE_ORE + 9;
    if (sh9) o = t - T_SHALE_ORE;                       /* 1.6.3: the same dots over shale */
    else while (OF[o] != t) o++;
    memset(m, 0, sizeof(m));
    for (i = 0; i < 6; i++) {
        int sh, b;
        if (ORE_AT[o][i][2] > 4) continue;
        sh = LUMP[ORE_AT[o][i][2]];
        for (b = 0; b < 12; b++)
            if (sh >> b & 1) m[((ORE_AT[o][i][1] + b / 4) & 15) * 16 + ((ORE_AT[o][i][0] + b % 4) & 15)] = 1;
    }
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        int up = m[((y + 15) & 15) * 16 + x], lf = m[y * 16 + ((x + 15) & 15)];
        int dn = m[((y + 1) & 15) * 16 + x], rt = m[y * 16 + ((x + 1) & 15)];
        const uint8_t (*k)[3] = ORE_COL[o];
        uint16_t c;
        if (!m[y * 16 + x]) c = (up || lf) ? retone(ore_rock(sh9, x, y), -22) : ore_rock(sh9, x, y);   /* the lump's shadow */
        else if (!up || !lf) c = (!dn || !rt) ? tonek(k[1], 0) : speck(t, x, y, k[0][0], k[0][1], k[0][2], 4);
        else if (!dn || !rt) c = tonek(k[2], 0);
        else c = speck(t, x, y, k[1][0], k[1][1], k[1][2], 6);
        if ((o == 3 || o == 7) && m[y * 16 + x] && up && lf && dn && rt) c = o == 3 ? rgb(250, 255, 255) : rgb(220, 255, 230);   /* a sparkle */
        out[y * 16 + x] = c;
    }
}

/* ---- wood ---- */
static const uint8_t WOOD[3][3] = { { 180, 142, 88 }, { 214, 196, 140 }, { 124, 90, 56 } };   /* oak, birch, spruce planks */
static uint16_t plank_px(int t, int x, int y, const uint8_t *k)
{
    static const uint8_t SEAM[4] = { 4, 12, 8, 14 };
    int row = y / 4, yy = y % 4, v;
    if (yy == 3) return tonek(k, -24);                                 /* the gap under each board */
    if (x == SEAM[row]) return tonek(k, -18);                          /* where two boards meet */
    v = ((int)(th(t, (x + row * 5) / 3, y) % 7) - 3) * 2;             /* grain along the board */
    if (yy == 0) v += 6;
    if (yy == 2) v -= 4;
    if (row == 1 && (x == 6 || x == 7) && yy == 1) v -= 16;           /* a knot */
    return tonek(k, q(v, 3));
}
static uint16_t bark_px(int t, int x, int y, const uint8_t *k, int every)
{
    int xx = (x + (int)(th(t, 0, y / 3) & 1)) & 15, v;
    v = ((int)(th(t, xx / 2, y / 4) % 5) - 2) * 3;
    if (th(t + 1, xx, 0) % (uint32_t)every == 0) v -= 22;              /* a groove down the bark */
    else if (th(t + 1, (xx + 15) & 15, 0) % (uint32_t)every == 0) v += 8;   /* the ridge beside it catches light */
    return tonek(k, q(v, 3));
}

/* ---- doors and trapdoors ---- */
static uint16_t door_px(int t, int x, int y)
{
    static const uint8_t IRON[3] = { 200, 200, 206 };
    int top = t == T_DOOR_TOP || t == T_BIRCH_DOOR_TOP || t == T_SPRUCE_DOOR_TOP || t == T_IRON_DOOR_TOP;
    int iron = t == T_IRON_DOOR_LOW || t == T_IRON_DOOR_TOP;
    int wd = (t == T_BIRCH_DOOR_LOW || t == T_BIRCH_DOOR_TOP) ? 1 : (t == T_SPRUCE_DOOR_LOW || t == T_SPRUCE_DOOR_TOP) ? 2 : 0;
    const uint8_t *k = iron ? IRON : WOOD[wd];
    int frame = x <= 1 || x >= 14 || y <= 1 || y >= 14;
    if (!top && (x == 12 || x == 13) && y >= 0 && y <= 2) {            /* the handle, at the door's middle */
        if (iron) return y == 1 ? rgb(70, 70, 76) : rgb(120, 120, 126);
        return y == 0 ? rgb(200, 200, 206) : y == 1 ? rgb(150, 150, 156) : rgb(70, 70, 74);
    }
    if (frame) {
        int v = (x == 0 || y == 0) ? 8 : (x == 15 || y == 15) ? -20 : 0;
        if (iron) return tonek(k, v - 8 + (int)(th(t, x, y) % 3));
        return tonek(k, v - 10 + ((int)(th(t, x, y / 3) % 5) - 2) * 2);
    }
    if (top && x >= 3 && x <= 12 && y >= 3 && y <= (iron ? 8 : 11)) {   /* the window: four panes, or two in iron */
        if (iron ? (x == 7 || x == 8) : (x == 7 || x == 8 || y == 7)) return tonek(k, iron ? -4 : -14);
        return 0;
    }
    if (x == 2 || y == 2) return tonek(k, -30);                         /* the panel is set in: shadow on its top left */
    if (x == 13 || y == 13) return tonek(k, 14);                        /* and light on its lower right */
    if (iron) {
        if ((x == 4 || x == 11) && (y == 4 || y == 11)) return rgb(110, 110, 116);   /* rivets */
        return tonek(k, (y & 1) ? -4 : 2);
    }
    return tonek(k, ((x % 3 == 0) ? -10 : 0) + ((int)(th(t, x, y / 2) % 5) - 2) * 2);   /* boards upright */
}

/* ---- the metal and gem blocks ---- */
static uint16_t metal_px(int t, int x, int y)
{
    static const uint8_t COL[4][3] = { { 214, 214, 220 }, { 246, 206, 52 }, { 96, 222, 214 }, { 38, 70, 176 } };
    int kind = t - T_IRON_BLOCK, v;
    const uint8_t *k = COL[kind];
    if (x == 0 || y == 0) return tonek(k, 14);                          /* a bevelled edge */
    if (x == 15 || y == 15) return tonek(k, -24);
    if (x == 1 || y == 1) return tonek(k, 6);
    if (x == 14 || y == 14) return tonek(k, -12);
    switch (kind) {
    case 0:                                                              /* iron: two plates with rivets, brushed */
        if (y == 7) return tonek(k, -20);
        if (y == 8) return tonek(k, 10);
        if ((x == 3 || x == 12) && (y == 3 || y == 11)) return tonek(k, -26);
        if ((x == 4 || x == 13) && (y == 4 || y == 12)) return tonek(k, 12);
        return tonek(k, ((int)(th(t, x / 4, y) % 5) - 2) * 2);
    case 1:                                                              /* gold: shining across the middle */
        v = x - y;
        if (v >= -1 && v <= 0) return tonek(k, 10);
        if (v == 1 || v == -2) return tonek(k, 5);
        return tonek(k, ((int)(th(t, x / 2, y / 2) % 3) - 1) * 4 - (x + y > 20 ? 6 : 0));
    case 2:                                                              /* diamond: cut facets */
        if ((x + y) % 6 == 4 || (x - y + 18) % 6 == 4) return tonek(k, -16);
        v = (((x + y + 2) / 6) + ((x - y + 20) / 6)) & 1;
        return tonek(k, v ? 10 : -2);
    default:                                                             /* lapis: deep blue with flecks of gold */
        if (th(t, x, y) % 19 == 0) return rgb(226, 196, 80);
        return tonek(k, q((vn(t, x, y, 4) - 128) / 6, 4));
    }
}

/* ---- 1.3: new stones, shale and its family, metal and gem blocks, amethyst and tinted glass. Each keeps to a few
 * colours, so the DSi holds it in 16 (see tex_upload) ---- */
static const uint8_t STONE13[8][3] = { { 150, 100, 82 }, { 150, 100, 82 }, { 196, 194, 190 }, { 196, 194, 190 },
                                       { 132, 132, 134 }, { 132, 132, 134 }, { 108, 110, 100 }, { 222, 222, 214 } };
static uint16_t speckled(int t, int x, int y, const uint8_t *k, const uint8_t *fleck, int often)
{
    uint32_t h = th(t, x, y);
    int v = q((vn(t, x, y, 4) - 128) / 8 + (vn(t + 7, x, y, 2) - 128) / 14, 6);
    if (fleck && h % (uint32_t)often == 0) return tonek(fleck, (int)((h >> 8) % 3) * 6 - 6);
    return tonek(k, v < -12 ? -12 : v > 12 ? 12 : v);
}
static uint16_t polished(int t, int x, int y, const uint8_t *k)    /* a smooth face with a bevel and a little grain */
{
    int v = (vn(t, x, y, 4) - 128) / 20;
    if (x == 0 || y == 0) return tonek(k, 12);
    if (x == 15 || y == 15) return tonek(k, -18);
    if (x == 1 || y == 1) return tonek(k, 6);
    if (x == 14 || y == 14) return tonek(k, -8);
    return tonek(k, q(v, 4) < -4 ? -4 : q(v, 4) > 4 ? 4 : q(v, 4));
}
static const uint8_t SHALE[3] = { 74, 74, 82 };
static uint16_t new_stone_px(int t, int x, int y)
{
    static const uint8_t GRANITE_FL[3] = { 196, 140, 120 }, DIORITE_FL[3] = { 96, 96, 100 }, ANDESITE_FL[3] = { 160, 160, 162 };
    static const uint8_t COPPER[3] = { 200, 112, 78 }, EMERALD[3] = { 44, 190, 96 }, AMETHYST[3] = { 150, 96, 206 };
    uint32_t h = th(t, x, y);
    int v;
    switch (t) {
    case T_GRANITE:   return speckled(t, x, y, STONE13[0], GRANITE_FL, 7);
    case T_DIORITE:   return speckled(t, x, y, STONE13[2], DIORITE_FL, 5);
    case T_ANDESITE:  return speckled(t, x, y, STONE13[4], ANDESITE_FL, 9);
    case T_POLISHED_GRANITE: case T_POLISHED_DIORITE: case T_POLISHED_ANDESITE:
        return polished(t, x, y, STONE13[t - T_GRANITE]);
    case T_TUFF:                                        /* grey-green ash, with small dark pits */
        if (h % 13 == 0 || (vn(t + 3, x, y, 2) > 214)) return tone(66, 68, 60, 0);
        return speckled(t, x, y, STONE13[6], NULL, 1);
    case T_CALCITE:                                     /* chalk white, with faint grey seams */
        v = vn(t + 5, x, y, 4);
        if (v > 120 && v < 130) return tone(186, 186, 180, 0);
        return tonek(STONE13[7], (int)(h % 3) * 3 - 3);
    case T_SHALE:                                       /* dark rock in thin flat layers */
        v = (int)(th(t, 0, y) % 3) * 6 - 6 + ((y & 3) == 3 ? -10 : 0) + q((vn(t, x, y, 4) - 128) / 16, 4);
        return tonek(SHALE, v);
    case T_COBBLED_SHALE: { static const uint8_t K[3] = { 84, 84, 92 }; return cobble_px(t, x, y, K, 0); }
    case T_POLISHED_SHALE: return polished(t, x, y, SHALE);
    case T_SHALE_BRICKS: {                              /* small bricks, four rows */
        int row = y / 4, yy = y % 4, off = (row & 1) * 4;
        if (yy == 3 || (x + off) % 8 == 7) return tone(40, 40, 46, 0);
        return tonek(SHALE, (int)(th(t, ((x + off) & 15) / 8, row) % 3) * 5 - 5 + (yy == 0 ? 8 : 0));
    }
    case T_SHALE_TILES:                                 /* square tiles, four a side */
        if ((x & 3) == 3 || (y & 3) == 3) return tone(38, 38, 44, 0);
        return tonek(SHALE, (int)(th(t, x / 4, y / 4) % 3) * 5 - 5 + (((x & 3) == 0 || (y & 3) == 0) ? 7 : 0));
    case T_CHISELED_SHALE: {                            /* a carved square inside a square */
        int e = x < y ? (x < 15 - y ? x : 15 - y) : (y < 15 - x ? y : 15 - x);   /* steps in from the nearest edge */
        if (e == 0) return tonek(SHALE, 10);
        if (e == 1 || e == 5) return tone(40, 40, 46, 0);
        if (e == 2 || e == 6) return tonek(SHALE, 12);
        return tonek(SHALE, e > 6 ? -4 : 0);
    }
    case T_COAL_BLOCK:                                  /* packed black coal with grey glints */
        if (x == 0 || y == 0) return tone(52, 52, 56, 0);
        if (x == 15 || y == 15) return tone(14, 14, 16, 0);
        if (h % 11 == 0) return tone(104, 104, 112, 0);
        return tone(30, 30, 34, (int)(th(t, x / 3, y / 3) % 3) * 6 - 6);
    case T_RAW_IRON_BLOCK: case T_RAW_GOLD_BLOCK: case T_RAW_COPPER_BLOCK: {   /* rough lumps pressed together */
        static const uint8_t RAW[3][3] = { { 196, 166, 140 }, { 226, 170, 50 }, { 184, 100, 66 } };
        const uint8_t *k = RAW[t - T_RAW_IRON_BLOCK];
        return cobble_px(t, x, y, k, 0);
    }
    case T_COPPER_BLOCK:                                /* a bright sheet with four plates and the odd green fleck */
        if (x == 0 || y == 0) return tonek(COPPER, 14);
        if (x == 15 || y == 15) return tonek(COPPER, -24);
        if (x == 7 || y == 7) return tonek(COPPER, -16);
        if (x == 8 || y == 8) return tonek(COPPER, 8);
        if (h % 37 == 0) return tone(90, 160, 130, 0);
        return tonek(COPPER, (int)(th(t, x / 4, y) % 3) * 4 - 4);
    case T_EMERALD_BLOCK:                               /* cut green stone, diamond-shaped facets */
        if (x == 0 || y == 0) return tonek(EMERALD, 14);
        if (x == 15 || y == 15) return tonek(EMERALD, -26);
        v = ((x + y) & 7) == 0 || ((x - y + 16) & 7) == 0;
        return tonek(EMERALD, v ? -18 : (((x + y) >> 3) + ((x - y + 16) >> 3)) & 1 ? 10 : 0);
    case T_AMETHYST_BLOCK: case T_BUDDING_AMETHYST: {   /* purple crystal grain, lit from the top left */
        int g = (x * 2 + y) / 5 + (x - y * 2 + 32) / 6;
        v = (int)(th(t, g, 0) % 4) * 6 - 9;
        if ((x * 2 + y) % 5 == 0) v -= 12;
        if (t == T_BUDDING_AMETHYST && th(t + 1, x / 3, y / 3) % 5 == 0 && (x % 3) && (y % 3)) return tone(232, 200, 255, 0);   /* buds */
        return tonek(AMETHYST, v);
    }
    case T_AMETHYST_CLUSTER: {                          /* three crystals standing up, seen from the side */
        static const int8_t C[3][3] = { { 4, 9, 2 }, { 8, 2, 3 }, { 12, 7, 2 } };   /* x, top row, half width */
        int i;
        for (i = 0; i < 3; i++) {
            int dx = x - C[i][0], w = C[i][2] - (y < C[i][1] + 2 ? (C[i][1] + 2 - y) / 1 : 0);
            if (y < C[i][1] || dx < -w || dx > w || w < 0) continue;
            return dx < 0 ? tone(214, 168, 255, y < C[i][1] + 3 ? 10 : 0) : dx == 0 ? tone(250, 230, 255, 0) : tonek(AMETHYST, -10);
        }
        return 0;
    }
    case T_TINTED_GLASS:                                /* a dark frame; inside, see-through with a smoky haze */
        if (x == 0 || y == 0) return rgb(96, 82, 116);
        if (x == 15 || y == 15) return rgb(30, 24, 40);
        if (x == 1 || y == 1) return rgb(58, 48, 74);
        if (((x + y) & 1) && ((x ^ y) & 2)) return rgb(44, 36, 58);   /* the haze: a quarter of the texels */
        return 0;
    default: return rgb(255, 0, 255);
    }
}

/* ---- 1.4: building shapes' textures (original, drawn by code) ---- */
static uint16_t stone_brick_px(int t, int x, int y)      /* two courses of long bricks, the second half a brick along */
{
    int row = y / 8, yy = y % 8, xx = (x + row * 8) & 15, v;
    uint32_t h = th(t, x, y);
    if (yy == 7 || xx == 15) return tone(84, 84, 90, (int)(h % 3) * 3 - 3);          /* mortar */
    v = (int)(th(T_STONE_BRICKS, row, (x + row * 8) / 16) % 3) * 4 - 4 + q((vn(T_STONE_BRICKS, x, y, 2) - 128) / 12, 4) + (int)(h % 5) - 2;
    if (yy == 0 || xx == 0) v += 10;                    /* lit edges, top and left */
    else if (yy == 6 || xx == 14) v -= 10;
    if (t == T_CRACKED_STONE_BRICKS && (crack_at(t, x, y, 3) || crack_at(t + 1, y, x, 1))) return tone(70, 70, 76, 0);
    if (t == T_MOSSY_STONE_BRICKS && vn(t, x, y, 4) + (yy >= 5 ? 50 : 0) + (int)(h % 40) > 210)
        return tone(84, 112, 56, (int)(h % 5) * 3 - 6);   /* moss grows from the joints up */
    return tone(124, 124, 128, v);
}
static uint16_t carved_px(int x, int y, const uint8_t *k, int t)   /* a carved square in a square, with a dot at its heart */
{
    int e = x < y ? (x < 15 - y ? x : 15 - y) : (y < 15 - x ? y : 15 - x);
    int g = (int)(th(t, x, y) % 3) * 3 - 3;
    if (e == 0) return tonek(k, 12 + g);
    if (e == 1 || e == 4) return tonek(k, -22 + g);
    if (e == 2 || e == 5) return tonek(k, 10 + g);
    if (e == 7) return tonek(k, -18);
    return tonek(k, (e == 6 ? 6 : 0) + g);
}
static uint16_t sand_px(int t, int x, int y, const uint8_t *k)
{
    uint32_t h = th(t, x, y);
    int v = q((vn(t, x, y, 4) - 128) / 14, 3);
    if (((y * 2 + vn(t + 1, x, y, 4) / 48) % 7) == 0) v -= 4;
    if (h % 13 == 0) v -= 9;
    else if ((x * 3 + y * 5) % 11 == 0) v += 5;
    return tonek(k, v);
}
static uint16_t sandstone_px(int t, int x, int y, const uint8_t *k, int face)   /* 0 top, 1 side, 2 cut, 3 chiseled */
{
    uint32_t h = th(t, x, y);
    int v = (int)(h % 3) - 1;
    if (face == 0) {
        v = (vn(t, x, y, 4) - 128) / 12 + (int)(h % 3) - 1;
        if (x == 0 || y == 0) v += 2;
        if (x == 15 || y == 15) v -= 4;
        return tonek(k, q(v, 2));
    }
    if (face == 1) {                                    /* a rough top band, smooth layers, a darker foot */
        if (y <= 2 || (y == 3 && (h & 1))) v += 4 + (int)(h % 5) - 2;
        else if (y >= 12) v -= 8 + (int)(h % 5);
        else if (y % 3 == 2) v -= 6;
        if (y == 3 + (int)(th(t, x, 0) & 1)) v -= 10;
        return tonek(k, q(v, 2));
    }
    if (y <= 1 || y >= 14) return tonek(k, (y == 0 ? 8 : y == 15 ? -14 : y == 1 ? 2 : -6) + v);   /* bands top and foot */
    if (face == 2) {                                    /* two smooth panels, one over the other */
        int yy = (y - 2) % 6;
        if (yy == 5 || x == 15) return tonek(k, -14);
        return tonek(k, (yy == 0 || x == 0 ? 8 : 0) + v);
    }
    {   /* a carved diamond in the middle panel */
        int dx = x < 8 ? 7 - x : x - 8, dy = y < 8 ? 7 - y : y - 8, d = dx + dy;
        if (y == 2 || y == 13) return tonek(k, -16);
        if (d == 5) return tonek(k, -20);
        if (d == 6 || d == 2) return tonek(k, 10);
        if (d < 2) return tonek(k, -12);
        return tonek(k, v);
    }
}

/* ---- 1.5: the new woods, and the trapdoors and signs the old woods lacked ---- */
/* ---- 1.7.4: the new lands' flowers and tall plants ---- */
#define GRASS_R 156   /* the same as the tinted plants' below */
#define GRASS_G 186
#define GRASS_B 128
static int dist2(int x, int y, int cx, int cy) { return (x - cx) * (x - cx) + (y - cy) * (y - cy); }
static uint16_t stem_px(int t, int x, int y, int sx, int y0)   /* a stem down the middle from y0, two leaves low */
{
    if (x == sx && y >= y0) return rgb(54, 124, 42);
    if (y == 11 && (x == sx - 1 || x == sx + 1)) return rgb(72, 150, 52);
    if (y == 10 && (x == sx - 2 || x == sx + 2)) return rgb(54, 124, 42);
    (void)t;
    return 0;
}
static uint16_t tulip_px(int t, int x, int y, int r, int g, int b)   /* a cup with three points over broad leaves */
{
    if (y >= 3 && y <= 7 && x >= 5 && x <= 9) {
        int point = y == 3 && (x == 5 || x == 7 || x == 9), side = x == 5 || x == 9;
        if (y > 3 || point) return tone(r, g, b, side ? -14 : x == 6 ? 10 : (int)(th(t, x, y) % 3) * 3 - 3);
    }
    if (y >= 11 && ((x >= 4 && x <= 6 && x - 4 >= 13 - y) || (x >= 8 && x <= 10 && 10 - x >= 13 - y))) return rgb(70, 146, 56);
    return stem_px(t, x, y, 7, 8) ? rgb(54, 124, 42) : 0;
}
static uint16_t flower17_px(int t, int x, int y)
{
    uint32_t h = th(t, x, y);
    int d;
    switch (t) {
    case T_POPPY:                                       /* a red cup with a black middle */
        d = dist2(x, y, 7, 5);
        if (d <= 1) return rgb(30, 24, 20);
        if (d <= 8 && y <= 7) return (x + y) % 4 ? tone(220, 32, 30, (int)(h % 3) * 4 - 4) : rgb(170, 18, 20);
        return stem_px(t, x, y, 7, 8);
    case T_BLUE_ORCHID: {                               /* pale blue petals in a loose bunch on a bent stem */
        static const int8_t C[3][2] = { { 5, 4 }, { 9, 3 }, { 8, 7 } };
        int k;
        for (k = 0; k < 3; k++) if (dist2(x, y, C[k][0], C[k][1]) <= 2) return dist2(x, y, C[k][0], C[k][1]) == 0 ? rgb(230, 240, 255) : tone(70, 170, 240, (int)(h % 3) * 4 - 4);
        if ((x == 7 && y >= 9) || (x == 6 && y == 8) || (x == 8 && y == 6)) return rgb(54, 124, 42);
        return stem_px(t, x, y, 7, 15);
    }
    case T_ALLIUM:                                      /* a purple ball high on a long stem */
        d = dist2(x, y, 7, 4);
        if (d <= 9) return (h % 4 == 0) ? rgb(236, 170, 250) : tone(170, 86, 214, d > 5 ? -14 : (int)(h % 3) * 3);
        return stem_px(t, x, y, 7, 7);
    case T_AZURE_BLUET: {                               /* low tufts of small white flowers with yellow eyes */
        static const int8_t C[4][2] = { { 4, 8 }, { 8, 6 }, { 11, 9 }, { 7, 10 } };
        int k;
        for (k = 0; k < 4; k++) {
            d = dist2(x, y, C[k][0], C[k][1]);
            if (d == 0) return rgb(238, 210, 70);
            if (d == 1) return tone(236, 236, 240, (int)(h % 3) * 3 - 3);
        }
        if (y >= 11 && (x + y) % 3 != 0 && x >= 3 && x <= 12 && th(t, x, 0) % 3) return rgb(64, 140, 50);
        return 0;
    }
    case T_RED_TULIP:    return tulip_px(t, x, y, 214, 40, 34);
    case T_ORANGE_TULIP: return tulip_px(t, x, y, 236, 124, 32);
    case T_WHITE_TULIP:  return tulip_px(t, x, y, 230, 234, 232);
    case T_PINK_TULIP:   return tulip_px(t, x, y, 240, 156, 190);
    case T_OXEYE_DAISY:                                 /* white petals round a yellow middle */
        d = dist2(x, y, 7, 5);
        if (d <= 1) return d ? rgb(230, 180, 30) : rgb(250, 214, 60);
        if (d <= 9 && (x == 7 || y == 5 || x - 7 == y - 5 || x - 7 == 5 - y || d <= 4)) return tone(240, 240, 236, d > 5 ? -8 : (int)(h % 3) * 2);
        return stem_px(t, x, y, 7, 8);
    case T_CORNFLOWER:                                  /* a spiky blue head */
        d = dist2(x, y, 7, 5);
        if (d <= 1) return rgb(40, 60, 150);
        if (d <= 8 && ((x + y) & 1 || d <= 4)) return tone(70, 110, 230, (int)(h % 3) * 4 - 4);
        return stem_px(t, x, y, 7, 8);
    case T_LILY_OF_THE_VALLEY: {                        /* a stem bending over, small white bells under it */
        if (y >= 3 && y <= 15 && x == 6) return rgb(54, 124, 42);
        if (y == 3 && x >= 7 && x <= 10) return rgb(54, 124, 42);
        if ((x == 8 || x == 10) && (y == 4 || y == 5)) return y == 5 ? rgb(220, 220, 214) : rgb(250, 250, 246);
        if (x == 7 && (y == 6 || y == 7)) return y == 7 ? rgb(220, 220, 214) : rgb(250, 250, 246);
        if (y >= 7 && ((x >= 3 && x <= 5 && x - 3 >= (15 - y) / 3) || (x >= 7 && x <= 10 && 10 - x >= (15 - y) / 3 && y >= 10))) return rgb(70, 150, 58);
        return 0;
    }
    }
    return rgb(255, 0, 255);
}

/* 1.7.4: spring plants, the berry bush and bamboo */
static uint16_t spring17_px(int t, int x, int y)
{
    uint32_t h = th(t, x, y);
    int d, k;
    if (t >= T_LEAF_LITTER && t < T_WILDFLOWERS + 4) {  /* flat: one to four clumps, each a quarter of the block */
        int n = (t - T_LEAF_LITTER) & 3, q = (x >= 8) + 2 * (y >= 8), order[4] = { 0, 3, 1, 2 }, lx = x & 7, ly = y & 7;
        for (k = 0; k <= n; k++) if (order[k] == q) break;
        if (k > n) return 0;
        if (t < T_WILDFLOWERS) {                        /* fallen leaves, brown, rust and old gold */
            static const uint8_t K[4][3] = { { 150, 92, 44 }, { 176, 120, 52 }, { 122, 70, 36 }, { 190, 150, 70 } };
            const uint8_t *c = K[th(t, x / 2, y / 2) % 4];
            if (dist2(lx, ly, 3, 4) > 11 || th(t, x, y + 7) % 5 == 0) return 0;
            return tone(c[0], c[1], c[2], (int)(h % 3) * 4 - 4);
        }
        d = dist2(lx, ly, 3, 3);                        /* small yellow and white flowers on green stalks */
        if (d <= 1) return (q & 1) ? tone(250, 214, 60, (int)(h % 3) * 4 - 4) : tone(240, 240, 236, (int)(h % 3) * 3 - 6);
        if (d == 2) return rgb(230, 170, 40);
        if ((lx == 3 && ly > 4) || (ly == 6 && (lx == 2 || lx == 4)) || (lx == 6 && ly >= 5)) return rgb(70, 146, 56);
        return 0;
    }
    if (t >= T_BERRY_BUSH && t < T_BERRY_BUSH + 4) {    /* a dark green bush, bigger with age, red berries when ripe */
        int age = t - T_BERRY_BUSH, top = age == 0 ? 10 : age == 1 ? 6 : 2;
        int wide = (x < 8 ? 7 - x : x - 8) <= 2 + (y - top) / 2 + age;
        if (y < top || !wide || th(t, x, y / 2) % 5 == 0) return 0;
        if (age >= 2 && th(t, x / 2, y / 2) % (age == 3 ? 3 : 6) == 0 && (x + y) % 2) return age == 3 ? rgb(196, 24, 36) : rgb(120, 150, 60);
        return tone(42, 104, 58, (int)(h % 5) * 3 - 6 - (y > 13 ? 10 : 0));
    }
    switch (t) {
    case T_BUSH: case T_FIREFLY_BUSH: {                 /* a low round shrub; the firefly bush with lit specks in it */
        int in = dist2(x, y, 7, 9) <= 40 && y >= 3 && th(t, x, y / 2) % 6;
        if (t == T_FIREFLY_BUSH && in && h % 23 == 0) return rgb(238, 250, 140);
        if (in) return tone(t == T_BUSH ? 70 : 56, t == T_BUSH ? 140 : 116, t == T_BUSH ? 50 : 62, (int)(h % 5) * 3 - 6 + (y < 7 ? 6 : 0));
        if ((x == 7 || x == 8) && y >= 13) return rgb(92, 70, 40);
        return 0;
    }
    case T_CACTUS_FLOWER:                               /* a pink bloom sitting on a cactus */
        if (y >= 9 && y <= 15 && (x < 8 ? 7 - x : x - 8) <= (y - 8) / 2 + 1) return tone(236, 120, 170, y > 13 ? -14 : (int)(h % 3) * 4 - 4);
        if (y >= 7 && y < 9 && x >= 6 && x <= 9) return rgb(250, 210, 90);
        return 0;
    case T_SHORT_DRY_GRASS: case T_TALL_DRY_GRASS: {    /* straw-coloured blades */
        int col = x, hgt = (t == T_SHORT_DRY_GRASS ? 3 : 7) + (int)(th(t, col, 1) % (t == T_SHORT_DRY_GRASS ? 5 : 9)), up = 15 - y;
        if (th(t, col, 0) % 3 == 0) return 0;
        if (up < hgt) return tone(196, 170, 104, (up < 2 ? -18 : up - 4) + ((col & 1) ? -10 : 2));
        return 0;
    }
    case T_BAMBOO:                                      /* a jointed green stem, a leaf now and then */
        if (x == 7 || x == 8) return y % 8 == 0 ? rgb(120, 150, 60) : x == 7 ? tone(110, 170, 64, (int)(h % 3) * 2) : rgb(84, 136, 48);
        if ((y == 2 && x >= 9 && x <= 12 && x - 9 <= 3) || (y == 3 && x >= 10 && x <= 13)) return rgb(92, 160, 56);
        if ((y == 10 && x >= 3 && x <= 6) || (y == 11 && x >= 2 && x <= 5)) return rgb(92, 160, 56);
        return 0;
    }
    return rgb(255, 0, 255);
}
static uint16_t tall17_px(int t, int x, int y)
{
    int k = (t - T_TALL_LOW) / 2, top = (t - T_TALL_LOW) & 1, d;
    uint32_t h = th(t, x, y);
    if (k == 4) {                                       /* long grass (tinted): blades from the ground, tapering at the top */
        int col = x & 15, hgt = top ? 4 + (int)(th(t, col, 1) % 12) : 16, up = 15 - y;
        if (th(t - top, col, 0) % 4 == 0) return 0;
        if (up < hgt && !(top && up == hgt - 1 && (col & 1)))
            return tone(GRASS_R, GRASS_G, GRASS_B, (top ? up : up / 2 - 8) + ((col & 1) ? -8 : 2) + (int)(h % 3) - 1);
        return 0;
    }
    if (k == 5) {                                       /* large fern (tinted): fronds arching out, leaflets every other row */
        int yy = top ? y : y + 16, sl = 7 - (31 - yy) / 4, sr = 8 + (31 - yy) / 4, e = 99, f;
        if (!top || y >= 3) { f = x < 7 ? 7 - x : x > 8 ? x - 8 : 0; e = f; }
        f = x > sl ? x - sl : sl - x; if (f < e) e = f;
        f = x > sr ? x - sr : sr - x; if (f < e) e = f;
        if (e == 0) return tone(GRASS_R, GRASS_G, GRASS_B, -18);
        if (e <= 2 && y % 2 == 0) return tone(GRASS_R, GRASS_G, GRASS_B, e == 2 ? 6 : -4 + (int)(h % 3));
        return 0;
    }
    if (!top) {                                         /* the lower half: a stem in leaves, thick for the sunflower */
        if (k == 0) {
            if (x == 7 || x == 8) return tone(x == 7 ? 70 : 54, x == 7 ? 140 : 118, x == 7 ? 46 : 38, y % 5 == 0 ? -12 : (int)(h % 3) * 3);
            if ((y == 5 || y == 11) && x >= 3 && x <= 12 && (x < 7 ? 7 - x : x - 8) <= 4 - (y == 11))
                return tone(80, 156, 54, (x < 7 ? 7 - x : x - 8) > 2 ? -10 : (int)(h % 3) * 3);
            return 0;
        }
        d = (x < 8 ? 7 - x : x - 8);
        if (x == 7 || x == 8) return rgb(58, 120, 40);
        if (d <= 2 + y / 3 && th(t, x, y / 2) % 5 > 1) return tone(64, 138, 50, (int)(h % 5) * 3 - 6 - (y > 12 ? 8 : 0));
        return 0;
    }
    switch (k) {
    case 0:                                             /* the sunflower's head, a gold ring round a brown disc */
        if (y >= 12 && (x == 7 || x == 8)) return rgb(70, 140, 46);
        d = dist2(x, y, 7, 6);
        if (d <= 5) return (h % 3) ? rgb(96, 60, 26) : rgb(124, 82, 34);
        if (d <= 20) return tone(250, 206, 40, d > 14 ? -12 : (int)(h % 3) * 3);
        return 0;
    case 1: case 2: case 3: {                           /* lilac, rose bush, peony: blooms in a leafy top */
        static const uint8_t K[3][3] = { { 200, 150, 226 }, { 214, 34, 40 }, { 236, 170, 210 } };
        const uint8_t *c = K[k - 1];
        int leafy = (x < 8 ? 7 - x : x - 8) <= 6 - (15 - y) / 3 && y >= 3;
        int bloom = k == 1 ? (y >= 1 && y <= 11 && (x < 8 ? 7 - x : x - 8) * 2 <= y + 1 && th(t, x, y) % 6)   /* a cone of small flowers */
                  : k == 2 ? ((dist2(x, y, 5, 6) <= 2 || dist2(x, y, 10, 4) <= 2 || dist2(x, y, 8, 10) <= 2))
                           : (dist2(x, y, 7, 5) <= 8 || dist2(x, y, 11, 9) <= 3);
        if (bloom) return tone(c[0], c[1], c[2], (int)(h % 4) * 4 - 6);
        if (leafy && th(t, x, y / 2) % 4) return tone(64, 138, 50, (int)(h % 5) * 3 - 6);
        if (x == 7 || x == 8) return rgb(58, 120, 40);
        return 0;
    }
    }
    return rgb(255, 0, 255);
}

static uint16_t leaf_px(int t, int x, int y, int r, int g, int b, int holes);
static const struct { uint8_t plank[3], bark[3], bare[3], leaf[3]; uint8_t grooves; } WOOD15[3] = {
    { { 168, 118, 80 }, {  88,  68,  36 }, { 178, 132,  90 }, {  58, 130,  38 }, 2 },   /* jungle: reddish boards, mossy bark */
    { { 182,  98,  56 }, { 104,  98,  90 }, { 182, 102,  64 }, {  98, 126,  42 }, 5 },   /* acacia: orange boards, grey bark */
    { {  74,  50,  28 }, {  58,  44,  30 }, { 100,  74,  48 }, {  46,  90,  32 }, 3 },   /* dark oak: near black */
};
static uint16_t trap_k(int t, int x, int y, const uint8_t *k)
{
    int hx = (x >= 3 && x <= 6) || (x >= 9 && x <= 12), hy = (y >= 3 && y <= 6) || (y >= 9 && y <= 12);
    if (hx && hy) return 0;
    if (hx && (y == 7 || y == 13)) return tonek(k, -24);
    if (hy && (x == 7 || x == 13)) return tonek(k, -16);
    return tonek(k, (x == 0 || y == 0) ? 8 : (x == 15 || y == 15) ? -20 : ((int)(th(t, x / 3, y) % 5) - 2) * 2);
}
static uint16_t sign_k(int t, int x, int y, const uint8_t *k)
{
    if (y % 4 == 3) return tonek(k, -14);
    if (y % 4 == 0) return tonek(k, 10);
    return tonek(k, ((int)(th(t, x / 3, y) % 5) - 2) * 2);
}
static uint16_t door_k(int t, int x, int y, const uint8_t *k, int top)
{
    int frame = x <= 1 || x >= 14 || y <= 1 || y >= 14;
    if (!top && (x == 12 || x == 13) && y >= 0 && y <= 2) return y == 0 ? rgb(200, 200, 206) : y == 1 ? rgb(150, 150, 156) : rgb(70, 70, 74);
    if (frame) return tonek(k, ((x == 0 || y == 0) ? 8 : (x == 15 || y == 15) ? -20 : 0) - 10 + ((int)(th(t, x, y / 3) % 5) - 2) * 2);
    if (top && x >= 3 && x <= 12 && y >= 3 && y <= 11) return (x == 7 || x == 8 || y == 7) ? tonek(k, -14) : 0;
    if (x == 2 || y == 2) return tonek(k, -30);
    if (x == 13 || y == 13) return tonek(k, 14);
    return tonek(k, ((x % 3 == 0) ? -10 : 0) + ((int)(th(t, x, y / 2) % 5) - 2) * 2);
}
static uint16_t wood15_px(int t, int x, int y)
{
    static const uint8_t BIRCH[3] = { 214, 196, 140 }, SPRUCE[3] = { 124, 90, 56 };
    uint32_t h = th(t, x, y);
    int j, part, v;
    if (t == T_VINE) {                                        /* stems wandering down, small leaves along them */
        int col = (x + (int)(th(t, 0, y / 4) % 3) - 1) & 15, stem = th(t, col / 3, 0) % 3 == 0 && col % 3 == 1;
        if (stem) return tone(54, 92, 30, (int)(h % 5) - 2);
        if (th(t + 1, x / 2, y / 2) % 3 == 0) return tone(64, 124, 36, ((x + y) & 1 ? 6 : -6) + (int)(h % 7) - 3);
        return 0;
    }
    if (t == T_LILY_PAD) {                                    /* a round pad with a notch, veins from the middle */
        int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
        if (d > 210 || (dx > 0 && dy > 0 && dx * 3 > dy && dy * 3 > dx)) return 0;
        if (dx == dy || dx == -dy || dx == 1 || dy == 1) return tone(46, 104, 30, -6);
        return tone(64, 132, 40, (int)(h % 7) - 3 + (d > 150 ? -8 : 0));
    }
    if (t >= T_COCOA) {                                       /* a ridged pod: green, then yellow, then brown when ripe */
        static const uint8_t K[3][3] = { { 120, 150, 60 }, { 190, 150, 70 }, { 150, 86, 42 } };
        const uint8_t *k = K[t - T_COCOA];
        return tonek(k, (x % 4 == 0 ? -16 : 0) + (y < 2 ? -10 : y > 13 ? -12 : 4) + (int)(h % 5) - 2);
    }
    if (t >= T_BIRCH_TRAPDOOR) {
        const uint8_t *k = t < T_SPRUCE_TRAPDOOR ? BIRCH : SPRUCE;
        return ((t - T_BIRCH_TRAPDOOR) & 1) ? sign_k(t, x, y, k) : trap_k(t, x, y, k);
    }
    j = (t - T_JUNGLE_SIDE) / 11; part = (t - T_JUNGLE_SIDE) % 11;
    switch (part) {
    case 0:                                                   /* bark */
        if (j == 2 && th(t + 2, x / 2, y / 2) % 7 == 0) return tonek(WOOD15[j].bark, -18);   /* dark oak: deep cracks */
        if (j == 0 && th(t + 3, x, y / 2) % 13 == 0) return tone(70, 96, 40, (int)(h % 5) - 2);   /* jungle: a little moss */
        return bark_px(t, x, y, WOOD15[j].bark, WOOD15[j].grooves + 2);
    case 1: {                                                 /* log top: rings, bark round the edge */
        int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
        if (x == 0 || y == 0 || x == 15 || y == 15) return tonek(WOOD15[j].bark, (int)(h % 5) - 2);
        if (d < 12) return tonek(WOOD15[j].plank, -24);
        return tonek(WOOD15[j].plank, (((d + (int)(h % 24)) / 44) & 1) ? -14 : 2);
    }
    case 2:                                                   /* stripped side */
        v = (int)(th(t, x, 0) % 5) * 3 - 6 + q((vn(t, x * 4 & 15, y, 4) - 128) / 16, 3);
        if (th(t + 1, x, y / 5) % 9 == 0) v -= 10;
        if (x == 0) v -= 8;
        return tonek(WOOD15[j].bare, v);
    case 3: {                                                 /* stripped top */
        int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
        if (x == 0 || y == 0 || x == 15 || y == 15) return tonek(WOOD15[j].bare, -14);
        if (d < 12) return tonek(WOOD15[j].bare, -22);
        return tonek(WOOD15[j].bare, (((d + (int)(h % 24)) / 44) & 1) ? -12 : 4);
    }
    case 4: return plank_px(t, x, y, WOOD15[j].plank);
    case 5: return leaf_px(t, x, y, WOOD15[j].leaf[0], WOOD15[j].leaf[1], WOOD15[j].leaf[2], j == 0 ? 9 : 7);
    case 6: {                                                 /* sapling: a stem and its crown, each wood's own shape */
        int dx = x - 8, dy = y - (j == 1 ? 5 : 6), ax = dx < 0 ? -dx : dx;
        if ((x == 7 || x == 8) && y >= (j == 1 ? 6 : 8)) return tonek(WOOD15[j].bark, x == 7 ? 10 : -10);
        if (j == 0 ? (dx * dx + dy * dy * 2 <= 22 && (h % 4)) :                          /* jungle: broad */
            j == 1 ? (dy >= -2 && dy <= 0 && ax <= 6 - (dy + 2) && (h % 5)) :          /* acacia: flat */
                     (dx * dx + dy * dy <= 12 && (h % 6)))                              /* dark oak: tight */
            return tonek(WOOD15[j].leaf, (dx + dy < 0 ? 10 : -6) + (int)(h % 7) - 3);
        return 0;
    }
    case 7: case 8: return door_k(t, x, y, WOOD15[j].plank, part == 8);
    case 9: return trap_k(t, x, y, WOOD15[j].plank);
    default: return sign_k(t, x, y, WOOD15[j].plank);
    }
}

/* 1.8.2: a campfire: logs crossed over ash, embers and a low flame when lit, grey cold ash when out; the side shows
 * the logs' cut ends and bark */
static uint16_t campfire18_px(int t, int x, int y)
{
    static const uint8_t BARK[3] = { 104, 74, 44 }, CUT[3] = { 170, 128, 78 }, ASH[3] = { 88, 84, 80 };
    uint32_t h = th(t, x, y);
    int v = (int)(h % 7) - 3;
    if (t == T_CAMPFIRE_SIDE) {
        if (y < 8) return tone(0, 0, 0, 0) | 0;        /* the upper half is empty: the slab shape shows only the low half */
        if (y >= 14) return tonek(ASH, v - 6);
        if (((x + 1) % 5) == 0) return tonek(CUT, v - 10);   /* a gap between logs */
        if ((x % 5 == 1 || x % 5 == 2) && y >= 9 && y <= 12) return tonek(CUT, v + ((x + y) & 1 ? 4 : -2));   /* a log's cut end, its rings */
        return tonek(BARK, v + (int)(th(t, x / 2, y) % 3) * 3 - 3);
    } else {
        int lx = x >= 3 && x <= 12 && (y == 4 || y == 5 || y == 10 || y == 11), ly = y >= 3 && y <= 12 && (x == 4 || x == 5 || x == 10 || x == 11);
        int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
        if (lx || ly) return tonek(BARK, v + ((lx && ly) ? 8 : 0));
        if (t == T_CAMPFIRE_TOP && d < 36) return d < 12 ? tone(250, 220, 120, v) : tone(236, 132, 40, v);   /* the flame's heart */
        if (t == T_CAMPFIRE_TOP && h % 9 == 0) return tone(220, 90, 30, v);   /* embers in the ash */
        return tonek(ASH, v + (t == T_CAMPFIRE_OUT_TOP ? -4 : 0) + (int)(h % 11 == 0) * -12);
    }
}

/* 1.8.4: a grave: weathered grey stone, a carved cross on its sides and moss on the top */
static uint16_t grave18_px(int t, int x, int y)
{
    static const uint8_t STONEG[3] = { 128, 128, 124 }, MOSS[3] = { 84, 110, 58 };
    uint32_t h = th(t, x, y);
    int v = (int)(h % 9) - 4;
    if (t == T_GRAVE_TOP) return h % 4 == 0 ? tonek(MOSS, v) : tonek(STONEG, v - 6);
    if (x == 0 || x == 15 || y == 15) return tonek(STONEG, v - 22);   /* the stone's edge */
    if ((x == 7 || x == 8) && y >= 3 && y <= 12) return tonek(STONEG, -34);   /* the cross, cut in */
    if (y >= 5 && y <= 6 && x >= 4 && x <= 11) return tonek(STONEG, -34);
    if (y < 3 && h % 5 == 0) return tonek(MOSS, v);
    return tonek(STONEG, v + (y > 12 ? -8 : 0));
}

static uint16_t new14_px(int t, int x, int y)
{
    static const uint8_t SANDK[3] = { 214, 200, 144 }, RED[3] = { 186, 100, 46 }, REDT[3] = { 192, 106, 52 };
    static const uint8_t REDSAND[3] = { 194, 108, 52 }, TERRA[3] = { 152, 94, 67 }, STONEK[3] = { 124, 124, 128 };
    static const uint8_t WOOD14[3][3] = { { 182, 142, 88 }, { 212, 194, 136 }, { 128, 92, 56 } };   /* stripped oak, birch, spruce */
    uint32_t h = th(t, x, y);
    int v;
    if (t >= T_STONE_BRICKS && t <= T_CRACKED_STONE_BRICKS) return stone_brick_px(t, x, y);
    if (t >= T_DYED_TERRACOTTA && t < T_DYED_TERRACOTTA + 16) {   /* the dye's colour, fired into the clay */
        const uint8_t *w = CLASSIC_WOOL[t - T_DYED_TERRACOTTA];
        int lum = (w[0] * 3 + w[1] * 6 + w[2]) / 10, m = 200 + lum / 4, k[3], i;
        for (i = 0; i < 3; i++) k[i] = (w[i] * 3 + TERRA[i] * 2) / 5 * m / 255;
        v = q((vn(t, x, y, 4) - 128) / 16, 2) + (int)(h % 3) - 1 + (h % 23 == 0 ? -6 : 0);
        return tone(k[0], k[1], k[2], v);
    }
    if (t >= T_STRIPPED_OAK && t <= T_STRIPPED_SPRUCE) {     /* bare wood: long grain, a few darker streaks */
        const uint8_t *k = WOOD14[t - T_STRIPPED_OAK];
        v = (int)(th(t, x, 0) % 5) * 3 - 6 + q((vn(t, x * 4 & 15, y, 4) - 128) / 16, 3);
        if (th(t + 1, x, y / 5) % 9 == 0) v -= 10;
        if (x == 0) v -= 8;
        return tonek(k, v);
    }
    if (t >= T_STRIPPED_OAK_TOP && t <= T_STRIPPED_SPRUCE_TOP) {   /* rings to the edge, no bark */
        const uint8_t *k = WOOD14[t - T_STRIPPED_OAK_TOP];
        int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
        if (x == 0 || y == 0 || x == 15 || y == 15) return tonek(k, -14);
        if (d < 12) return tonek(k, -22);
        return tonek(k, (((d + (int)(h % 24)) / 44) & 1) ? -12 : 4);
    }
    if (t == T_CRACKED_SHALE_BRICKS || t == T_CRACKED_SHALE_TILES) {   /* 1.4.1: the shale's bricks or tiles, cracked by fire */
        if (crack_at(t, x, y, 3) || crack_at(t + 1, y, x, 2)) return tone(30, 30, 36, 0);
        return new_stone_px(t == T_CRACKED_SHALE_BRICKS ? T_SHALE_BRICKS : T_SHALE_TILES, x, y);
    }
    if (t >= T_AMETHYST_BUD && t < T_AMETHYST_BUD + 3) {   /* 1.4.1: one to three small crystals, growing */
        static const int8_t C[3][3][3] = { { { 8, 11, 1 } }, { { 6, 9, 1 }, { 10, 11, 1 } }, { { 5, 7, 2 }, { 10, 8, 2 }, { 8, 11, 1 } } };   /* x, top row, half width */
        static const uint8_t AM[3] = { 150, 96, 206 };
        int k = t - T_AMETHYST_BUD, i;
        for (i = 0; i <= k; i++) {
            int dx = x - C[k][i][0], top = C[k][i][1], wd = C[k][i][2] - (y < top + 2 ? top + 2 - y : 0);
            if (y == top && dx == 0) return rgb(255, 246, 255);   /* the lit tip */
            if (y < top || y > 15 || dx < -wd || dx > wd || wd < 0) continue;
            if (y == top + 1 && dx < 0) return tone(214, 168, 255, 20);
            return dx < 0 ? tone(214, 168, 255, y < top + 2 ? 10 : 0) : dx == 0 ? tone(250, 230, 255, 0) : tonek(AM, -10);
        }
        return 0;
    }
    switch (t) {
    case T_POLISHED_TUFF: return polished(t, x, y, STONE13[6]);   /* 1.4.1 */
    case T_TUFF_BRICKS: {                               /* small bricks, four rows, in tuff */
        int row = y / 4, yy = y % 4, off = (row & 1) * 4;
        if (yy == 3 || (x + off) % 8 == 7) return tonek(STONE13[6], -34);
        return tonek(STONE13[6], (int)(th(t, ((x + off) & 15) / 8, row) % 3) * 5 - 5 + (yy == 0 ? 8 : 0) + (int)(h % 3) - 1);
    }
    case T_CHISELED_TUFF: return carved_px(x, y, STONE13[6], t);
    case T_CHISELED_TUFF_BRICKS:                        /* carved panel with a brick band top and foot */
        if (y < 3 || y > 12) { int off = (y < 3) * 4; if (y == 2 || y == 13 || (x + off) % 8 == 7) return tonek(STONE13[6], -34);
                               return tonek(STONE13[6], (int)(th(t, (x + off) / 8, y / 3) % 3) * 5 - 4); }
        return carved_px(x, (y - 3) * 16 / 10, STONE13[6], t);
    case T_STONECUTTER_TOP: {                           /* a stone bench with a saw blade set in a slot across it */
        if (y >= 6 && y <= 9 && x >= 2 && x <= 13) {
            if (y == 6 && (x & 1)) return rgb(90, 92, 98);          /* the teeth */
            return y == 9 ? rgb(70, 70, 76) : rgb(206, 208, 214);
        }
        if (y == 5 || y == 10) return tone(84, 84, 90, 0);         /* the slot */
        if (x == 0 || y == 0) return tonek(STONEK, 12);
        if (x == 15 || y == 15) return tonek(STONEK, -20);
        return tonek(STONEK, (int)(h % 3) * 3 - 3);
    }
    case T_STONECUTTER_SIDE:                            /* stone, with a dark band under the top and a lit edge */
        if (y == 0) return tonek(STONEK, 14);
        if (y >= 2 && y <= 4) return tone(70, 70, 76, (int)(h % 3) * 3 - 3);
        if (y == 15) return tonek(STONEK, -24);
        return tonek(STONEK, (int)(th(t, x / 4, y / 4) % 3) * 4 - 4 + (int)(h % 3) - 1);
    case T_CHISELED_STONE_BRICKS: return carved_px(x, y, STONEK, t);
    case T_CUT_SANDSTONE: return sandstone_px(t, x, y, SANDK, 2);
    case T_CHISELED_SANDSTONE: return sandstone_px(t, x, y, SANDK, 3);
    case T_RED_SAND: return sand_px(t, x, y, REDSAND);
    case T_RED_SANDSTONE_TOP: return sandstone_px(t, x, y, REDT, 0);
    case T_RED_SANDSTONE_SIDE: return sandstone_px(t, x, y, RED, 1);
    case T_CUT_RED_SANDSTONE: return sandstone_px(t, x, y, RED, 2);
    case T_CHISELED_RED_SANDSTONE: return sandstone_px(t, x, y, RED, 3);
    case T_TERRACOTTA:
        v = q((vn(t, x, y, 4) - 128) / 16, 2) + (int)(h % 3) - 1 + (h % 23 == 0 ? -6 : 0);
        return tonek(TERRA, v);
    case T_PODZOL_TOP:                                  /* fallen needles and leaves, rust and dark brown */
        v = q((vn(t, x, y, 2) - 128) / 8, 4) + (int)(h % 7) - 3;
        if (h % 5 == 0) return tone(66, 44, 24, v / 2);
        if (h % 7 == 1) return tone(150, 104, 52, v / 2);
        return tone(110, 74, 38, v);
    case T_PODZOL_SIDE: {
        int fr = 2 + (int)(th(t, x, 0) % 3);
        if (y < fr) return (h % 3) ? tone(110, 74, 38, (int)(h % 5) * 3 - 6) : tone(66, 44, 24, 0);
        v = (vn(T_DIRT, x, y, 4) - 128) / 8 + ((int)(th(T_DIRT, x, y) % 7) - 3) * 2;
        return y == fr ? tone(96, 68, 44, v) : tone(134, 96, 66, q(v, 3));
    }
    case T_MYCELIUM_TOP:                                /* 1.7.3: grey-violet threads over the earth, pale specks */
        v = q((vn(t, x, y, 2) - 128) / 8, 4) + (int)(h % 7) - 3;
        if (h % 9 == 0) return tone(196, 184, 196, (int)(h % 3) * 3);
        if (h % 6 == 1) return tone(104, 86, 104, v / 2);
        return tone(132, 112, 128, v);
    case T_MYCELIUM_SIDE: {
        int fr = 2 + (int)(th(t, x, 0) % 3);
        if (y < fr) return (h % 4) ? tone(132, 112, 128, (int)(h % 5) * 3 - 6) : tone(104, 86, 104, 0);
        v = (vn(T_DIRT, x, y, 4) - 128) / 8 + ((int)(th(T_DIRT, x, y) % 7) - 3) * 2;
        return y == fr ? tone(108, 84, 70, v) : tone(134, 96, 66, q(v, 3));
    }
    case T_POWDER_SNOW:                                 /* 1.7.6: like snow, a little bluer and grainier, soft shadows */
        v = (vn(t, x, y, 3) - 128) / 10 + (int)(h % 5) - 2;
        if (h % 11 == 0) return tone(206, 222, 240, -4);
        return tone(236, 242, 250, q(v, 2));
    case T_PACKED_ICE: {                                /* 1.7.3: ice pressed hard: pale, milky, with fine cracks */
        int c = (x * 7 + y * 3 + (int)(th(t, x / 4, y / 4) % 5)) % 11;
        v = (vn(t, x, y, 4) - 128) / 12;
        if (c == 0) return tone(120, 160, 214, v);
        if (h % 13 == 0) return tone(214, 232, 250, 0);
        return tone(164, 196, 240, v);
    }
    case T_COARSE_DIRT:                                 /* dirt full of grit and small stones */
        v = q((vn(t, x, y, 2) - 128) / 8, 4) + ((int)(h % 5) - 2) * 3;
        if (h % 6 == 0) return tone(118, 108, 100, (int)(h % 5) * 3 - 6);
        if (h % 6 == 1) return tone(96, 70, 50, 0);
        return tone(128, 92, 62, v);
    case T_ROOTED_DIRT: {                               /* pale roots wandering through the earth */
        int r = (x + (int)(th(t, 0, y / 3) % 5) + (y * 3) / 4) % 7;
        v = q((vn(T_DIRT, x, y, 2) - 128) / 9, 4) + ((int)(h % 5) - 2) * 2;
        if ((r == 0 && th(t + 2, x / 2, y) % 3) || (y % 5 == 2 && th(t + 3, x / 4, y) % 4 == 0)) return tone(180, 146, 104, (int)(h % 3) * 4 - 4);
        return tone(132, 94, 64, v);
    }
    case T_PATH_TOP:                                    /* earth trodden flat, with a few marks */
        v = q((vn(t, x, y, 4) - 128) / 14, 3) + (int)(h % 3) - 1;
        if (h % 17 == 0) v -= 10;
        if (((x + y * 2 + vn(t + 1, x, y, 4) / 64) % 9) == 0) v -= 5;
        return tone(150, 122, 74, v);
    case T_PATH_SIDE:
        if (y < 2) return tone(150, 122, 74, y == 1 ? -8 : (int)(h % 3) * 2);
        v = (vn(T_DIRT, x, y, 4) - 128) / 8 + ((int)(th(T_DIRT, x, y) % 7) - 3) * 2;
        return tone(134, 96, 66, q(v, 3) + (y == 2 ? -10 : 0));
    case T_IRON_BARS: {                                 /* four upright bars, held by a rail near the top and the foot */
        int bx = x % 4, rail = y == 1 || y == 14;
        if (bx == 1 || bx == 2) return bx == 1 ? rgb(196, 198, 202) : rgb(110, 112, 118);
        if (rail) return rgb(150, 152, 158);
        if (y == 2 || y == 15) return rgb(80, 82, 88);   /* the rail's shadow */
        return 0;
    }
    default: return rgb(255, 0, 255);
    }
}

/* ---- tinted plants: pale grey-green so a biome colour multiplied over them looks right ---- */
#define GRASS_R 156
#define GRASS_G 186
#define GRASS_B 128
#define LEAF_R 150
#define LEAF_G 178
#define LEAF_B 120
static uint16_t leaf_px(int t, int x, int y, int r, int g, int b, int holes)
{
    int n = vn(t, x, y, 4), v;
    uint32_t h = th(t, x, y);
    if ((n < 70 && h % 3 == 0) || h % (uint32_t)holes == 0) return 0;   /* gaps between the clumps */
    v = (n - 128) / 6 + (int)(h % 7) - 3;
    if (th(t + 1, x, (y + 1) & 15) % (uint32_t)holes == 0) v -= 14;      /* shade under a gap */
    if (h % 11 == 0) v += 12;
    return tone(r, g, b, q(v, 4));
}

/* ---- older pictures, kept and touched up ---- */
static uint16_t torch_px(int t, int x, int y)
{
    if ((x == 7 || x == 8) && y >= 6) {                                 /* the stick, lit on its left */
        if (y == 15) return rgb(70, 50, 28);
        return x == 7 ? speck(t, x, y, 150, 112, 66, 6) : speck(t, x, y, 104, 76, 42, 6);
    }
    if (x >= 6 && x <= 9 && y >= 2 && y <= 5) {                         /* the flame or the dust */
        if (t == T_TORCH) {
            if ((x == 6 || x == 9) && (y == 2 || y == 5)) return 0;
            return (y == 2 || x == 6 || x == 9) ? rgb(250, 150, 40) : (y == 5 ? rgb(255, 210, 90) : rgb(255, 246, 180));
        }
        if ((x == 6 || x == 9) && (y == 2 || y == 5)) return 0;
        return t == T_RTORCH_ON ? ((x == 7 && y == 3) ? rgb(255, 150, 130) : speck(t, x, y, 236, 36, 26, 8))
                                : ((x == 7 && y == 3) ? rgb(130, 50, 44) : speck(t, x, y, 96, 28, 24, 4));
    }
    return 0;
}

/* 0.8: a bed's top. a runs along the bed (0 at the end toward the foot, 15 toward the head), c across it.
 * 0.9.6: a quilted red cover, a white sheet folded over at the head and a plump pillow */
static uint16_t bed_px(int head, int a, int c)
{
    uint16_t px;
    int cover = head ? a <= 4 : a >= 2;
    if (c == 0 || c == 15) return rgb(112, 20, 20);                     /* the cover hangs down the sides */
    if (cover) {
        int quilt = ((a + c) % 6 == 0) || ((a - c + 30) % 6 == 0);
        px = quilt ? rgb(132, 24, 24) : tone(180, 34, 34, ((int)(th(T_BED_FOOT, c, a) % 5) - 2) * 2 + (c <= 2 ? 6 : 0));
        if ((!head && a == 2) || (head && a == 4)) px = rgb(214, 210, 200);   /* the sheet's folded edge */
        if (!head && a < 2) px = speck(T_BED_SIDE, c, a, 226, 222, 212, 4);
        return px;
    }
    px = tone(232, 230, 222, ((int)(th(T_BED_SIDE, c, a) % 3) - 1) * 2);
    if (a >= 8 && a <= 13 && c >= 2 && c <= 13) {                       /* the pillow */
        if (a == 8 || c == 2) return rgb(196, 196, 190);
        if (a == 13 || c == 13) return rgb(214, 214, 208);
        return (a == 9 || c == 3) ? rgb(255, 255, 252) : rgb(244, 244, 238);
    }
    return px;
}

/* 0.8: the four pictures a painting can show (made up here), inside a 1-texel frame */
static uint16_t painting_px(int k, int x, int y)
{
    int dx, dy;
    if (x == 0 || y == 0 || x == 15 || y == 15) return (x == 0 || y == 0) ? rgb(134, 94, 54) : rgb(84, 56, 30);
    switch (k) {
    case 0:                                                           /* a sun going down over the sea */
        dx = x - 8; dy = y - 9;
        if (y >= 10) return (x + y) % 5 ? rgb(40, 60 + y * 4, 140) : rgb(230, 150, 70);
        if (dx * dx + dy * dy <= 12) return rgb(255, 210, 90);
        return rgb(250 - y * 8, 110 + y * 6, 90 + y * 4);
    case 1:                                                           /* green hills under a blue sky */
        if (y > 9 + (x < 8 ? (x - 4) * (x - 4) / 8 : (x - 11) * (x - 11) / 6) - 2) return speck(T_GRASS_TOP, x, y, 80, 150, 60, 14);
        if (y <= 4 && x >= 10 && x <= 13 && y >= 2) return rgb(240, 240, 240);   /* a cloud */
        return rgb(120, 170, 230);
    case 2: {                                                         /* coloured blocks */
        static const uint8_t C[4][3] = { { 200, 60, 50 }, { 240, 200, 60 }, { 50, 90, 170 }, { 236, 232, 220 } };
        const uint8_t *c = C[((x - 1) / 5 + (y - 1) / 4 * 2) & 3];
        if ((x - 1) % 5 == 4 || (y - 1) % 4 == 3) return rgb(30, 30, 30);
        return rgb(c[0], c[1], c[2]);
    }
    default:                                                          /* a tree under the stars */
        if (y >= 13) return rgb(40, 70, 36);
        if ((x == 7 || x == 8) && y >= 8) return rgb(90, 60, 34);
        dx = x - 8; dy = y - 6;
        if (dx * dx + dy * dy * 2 <= 18) return speck(T_LEAVES, x, y, 40, 100, 44, 12);
        return th(T_PAINTING + 3, x, y) % 11 == 0 ? rgb(240, 240, 200) : rgb(20, 24, 60);
    }
}

/* 0.9: rails over a bed of gravel. x runs along +x and y along +z of an unturned top face: straight rails run along y,
 * a curve joins the south (y 15) and east (x 15) edges round the corner there; the mesh turns them to fit */
static uint16_t rail_px(int t, int x, int y)
{
    int gold = t == T_POWERED_RAIL || t == T_POWERED_RAIL_ON, on = t == T_POWERED_RAIL_ON || t == T_DETECTOR_RAIL_ON;
    uint16_t c = speck(T_GRAVEL, x, y, 104, 98, 92, 16);
    int rail, tie;
    if (t == T_RAIL_CORNER) {
        int dx = 31 - 2 * x, dy = 31 - 2 * y, d = dx * dx + dy * dy, a = dy * 64 / (dx + dy);
        rail = (d >= 36 && d < 64) || (d >= 576 && d < 676);
        tie = d >= 16 && d < 900 && (a % 16 == 7 || a % 16 == 8);
    } else {
        rail = x == 3 || x == 12;
        tie = x >= 1 && x <= 14 && (y % 4 == 1 || y % 4 == 2);
    }
    if (tie) c = (y % 4 == 2 && t != T_RAIL_CORNER) ? rgb(84, 60, 36) : speck(T_PLANKS, x, y, 120, 88, 56, 6);
    if (t == T_DETECTOR_RAIL || t == T_DETECTOR_RAIL_ON) {          /* a stone plate between the rails, red when it gives power */
        if (x >= 5 && x <= 10 && y >= 4 && y <= 11) c = speck(T_STONE, x, y, 140, 140, 144, 8);
        if (x >= 7 && x <= 8 && y >= 6 && y <= 9) c = on ? rgb(240, 40, 30) : rgb(110, 20, 16);
    }
    if (gold && (x == 7 || x == 8)) c = on ? rgb(240, 50, 34) : rgb(100, 24, 18);   /* the line that shows power */
    if (rail) c = gold ? speck(t, x, y, 226, 194, 60, 8) : speck(t, x, y, 176, 176, 182, 8);
    return c;
}

static uint16_t wool_px(int t, const uint8_t *k, int x, int y)   /* 1.3.2 look: columns of knitted stitches, each a V */
{
    int c = x & 3, d = c < 2 ? (y + c) & 3 : (y + 3 - c) & 3;
    int v = c == 0 || c == 3 ? 0 : 0;
    v = d == 0 ? 8 : d == 1 ? 3 : d == 2 ? -1 : -9;
    v += (vn(t, x, y, 4) - 128) / 24;
    return tonek(k, q(v, 3));
}

void classic_tex(int t, uint16_t out[256])
{
    int x, y;
    if (t == T_COAL_ORE || t == T_IRON_ORE || t == T_GOLD_ORE || t == T_DIAMOND_ORE || t == T_LAPIS_ORE || t == T_REDSTONE_ORE
        || t == T_COPPER_ORE || t == T_EMERALD_ORE || t == T_NITRE_ORE || (t >= T_SHALE_ORE && t < T_SHALE_ORE + 9)) {
        ore_tex(t, out);
        return;
    }
    if (t == T_BONE_SIDE || t == T_BONE_TOP) {          /* 1.6.3: bone, cream with fine lines along it; the end shows rings */
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
            static const uint8_t K[3] = { 228, 222, 196 };
            int v = (int)(th(t, x, y) % 5) * 2 - 4, d;
            if (t == T_BONE_SIDE) {
                if (x == 0 || x == 15) v -= 22;
                else if (x == 5 || x == 10) v -= 10;
                if (th(t, x, y / 3) % 9 == 0) v -= 12;  /* small pits */
            } else {
                d = (x < 8 ? 7 - x : x - 8) > (y < 8 ? 7 - y : y - 8) ? (x < 8 ? 7 - x : x - 8) : (y < 8 ? 7 - y : y - 8);
                if (d == 7) v -= 22;
                else if (d == 4) v -= 10;
                else if (d <= 1) v -= 18 + (int)(th(t, x, y) % 3) * 4;   /* the hollow middle */
            }
            out[y * 16 + x] = tonek(K, v);
        }
        return;
    }
    if (t >= T_POPPY && t <= T_BAMBOO) {                /* 1.7.4: flowers, tall plants, spring plants */
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++)
            out[y * 16 + x] = t >= T_LEAF_LITTER ? spring17_px(t, x, y) : t >= T_TALL_LOW ? tall17_px(t, x, y) : flower17_px(t, x, y);
        return;
    }
    if (t == T_GRAVE || t == T_GRAVE_TOP) {             /* 1.8.4 */
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) out[y * 16 + x] = grave18_px(t, x, y);
        return;
    }
    if (t >= T_CAMPFIRE_TOP && t <= T_CAMPFIRE_SIDE) {   /* 1.8.2 */
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) out[y * 16 + x] = campfire18_px(t, x, y);
        return;
    }
    if ((t >= T_MYCELIUM_TOP && t <= T_PACKED_ICE) || t == T_POWDER_SNOW) {   /* 1.7.3: drawn with the other earths (1.7.6: powder snow) */
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) out[y * 16 + x] = new14_px(t, x, y);
        return;
    }
    if (t >= T_JUNGLE_SIDE) {                           /* 1.5 */
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) out[y * 16 + x] = wood15_px(t, x, y);
        return;
    }
    if (t > T_TINTED_GLASS) {                           /* 1.4 */
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) out[y * 16 + x] = new14_px(t, x, y);
        return;
    }
    if (t >= T_GRANITE) {                               /* 1.3 */
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) out[y * 16 + x] = new_stone_px(t, x, y);
        return;
    }
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        uint16_t c;
        uint32_t h = th(t, x, y);
        switch (t) {
        case T_STONE: c = stone_px(x, y); break;
        case T_GRASS_TOP: {                                               /* tinted */
            int v = (vn(t, x, y, 2) - 128) / 8 + (int)(h % 9) - 4;
            if (h % 7 == 0) v -= 14;                                      /* shadows between blades */
            if (h % 13 == 0) v += 10;
            c = tone(GRASS_R, GRASS_G, GRASS_B, q(v, 4));
        } break;
        case T_GRASS_SIDE:
        case T_GRASS_SNOW: {                                              /* a fringe that hangs over the dirt */
            int fr = 3 + (int)(th(t, x, 0) % 3) + ((th(t, x, 1) % 5 == 0) ? 2 : 0), v;
            if (y < fr) {
                v = y == fr - 1 ? -16 : ((int)(h % 5) - 2) * 3;
                c = t == T_GRASS_SNOW ? tone(238, 244, 250, v / 2) : tone(84, 142, 46, v);   /* untinted: the plains green */
            } else {
                v = (vn(T_DIRT, x, y, 4) - 128) / 8 + ((int)(th(T_DIRT, x, y) % 7) - 3) * 2;
                if (th(T_DIRT, x, y) % 11 == 0) v -= 16;
                c = y == fr ? tone(118, 84, 56, v) : tone(134, 96, 66, q(v, 3));
            }
        } break;
        case T_DIRT: {                                                    /* 1.3.2 look: crumbly earth, a few small stones */
            int v = q((vn(t, x, y, 2) - 128) / 9 + (vn(t + 1, x, y, 4) - 128) / 16 + ((int)(h % 5) - 2) * 2, 4) - 2;   /* 1.4: finer, so it doesn't repeat */
            if (h % 37 == 0) c = rgb(114, 96, 80);                        /* a small stone */
            else if (th(t, x, (y + 1) & 15) % 37 == 0) c = rgb(146, 120, 96);   /* lit above it */
            else c = tone(134, 96, 66, v + (h % 9 == 0 ? -10 : h % 13 == 0 ? 6 : 0));
        } break;
        case T_COBBLE: { static const uint8_t K[3] = { 130, 130, 134 }; c = cobble_px(t, x, y, K, 0); } break;
        case T_MOSSY_COBBLE: { static const uint8_t K[3] = { 126, 128, 126 }; c = cobble_px(T_COBBLE, x, y, K, 1); } break;
        case T_PLANKS: c = plank_px(t, x, y, WOOD[0]); break;
        case T_BIRCH_PLANKS: c = plank_px(t, x, y, WOOD[1]); break;            /* 0.7.3: pale birch, dark spruce */
        case T_SPRUCE_PLANKS: c = plank_px(t, x, y, WOOD[2]); break;
        case T_LOG_SIDE: { static const uint8_t K[3] = { 106, 82, 50 }; c = bark_px(t, x, y, K, 4); } break;
        case T_SPRUCE_SIDE: { static const uint8_t K[3] = { 76, 54, 34 }; c = bark_px(t, x, y, K, 3); } break;
        case T_BIRCH_SIDE: {                                              /* white bark with dark marks across it */
            int mark = th(t, x / 3, y) % 6 == 0 && (y % 3 != 1), v = ((int)(th(t, x, y / 3) % 5) - 2) * 2;
            if (mark) c = th(t, x, y) % 3 ? rgb(46, 44, 40) : rgb(90, 88, 80);
            else c = tone(220, 218, 206, v + ((x % 5 == 0) ? -6 : 0));
        } break;
        case T_LOG_TOP: {                                                 /* rings, with the bark round the edge */
            int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
            if (x == 0 || y == 0 || x == 15 || y == 15) c = speck(t, x, y, 96, 74, 44, 6);
            else if (d < 12) c = rgb(130, 96, 56);                        /* the heart */
            else c = tone(184, 146, 92, (((d + (int)(h % 24)) / 44) & 1) ? -14 : 0);
        } break;
        case T_LEAVES: c = leaf_px(t, x, y, LEAF_R, LEAF_G, LEAF_B, 7); break;   /* tinted */
        case T_BIRCH_LEAVES: c = leaf_px(t, x, y, 118, 156, 78, 7); break;
        case T_SPRUCE_LEAVES: c = leaf_px(t, x, y, 62, 98, 68, 8); break;
        case T_SAND: {                                                    /* 1.3.2 look: smooth, with fine grains and faint ripples */
            int v = q((vn(t, x, y, 4) - 128) / 14, 3);
            if (((y * 2 + vn(t + 1, x, y, 4) / 48) % 7) == 0) v -= 4;      /* ripples the wind left */
            if (h % 13 == 0) v -= 9;
            else if ((x * 3 + y * 5) % 11 == 0) v += 5;
            c = tone(220, 208, 160, v);
        } break;
        case T_SANDSTONE_TOP: {
            int v = (vn(t, x, y, 4) - 128) / 12 + (int)(h % 3) - 1;
            if (x == 0 || y == 0) v += 2;
            if (x == 15 || y == 15) v -= 4;
            c = tone(216, 202, 148, q(v, 2));
        } break;
        case T_SANDSTONE_SIDE: {                                          /* a rough top band, smooth layers, a darker foot */
            int v = (int)(h % 3) - 1;
            if (y <= 2 || (y == 3 && (h & 1))) v += 4 + (int)(h % 5) - 2;
            else if (y >= 12) v -= 8 + (int)(h % 5);
            else if (y % 3 == 2) v -= 6;
            if (y == 3 + (int)(th(t, x, 0) & 1)) v -= 10;
            c = tone(214, 200, 144, q(v, 2));
        } break;
        case T_WATER: {                                                   /* waves running across */
            static const int8_t W[16] = { 0, 1, 2, 2, 3, 3, 2, 1, 0, -1, -2, -2, -3, -3, -2, -1 };
            int w = (y * 2 + W[x] + 16) & 7, v = (int)(h % 3) - 1;
            v += w == 0 ? 16 : w == 1 ? 8 : w == 4 ? -6 : w == 5 ? -4 : 0;
            c = tone(42, 90, 204, v);
        } break;
        case T_LAVA: {
            int n = vn(t, x, y, 4) * 3 / 4 + vn(t + 1, x, y, 2) / 4 + (int)(h % 9) - 4;
            c = n > 176 ? rgb(255, 214, 80) : n > 140 ? rgb(246, 142, 32) : n > 100 ? rgb(218, 84, 16) : rgb(156, 38, 10);
        } break;
        case T_GLASS:
            if (x == 0 || y == 0) c = rgb(232, 248, 255);
            else if (x == 15 || y == 15) c = rgb(156, 188, 204);
            else if ((x + y == 5 && x >= 2 && x <= 3) || (x + y == 8 && x >= 2 && x <= 5) || (x + y == 22 && x >= 11 && x <= 13))
                c = rgb(236, 250, 255);
            else if (x == 1 || y == 1) c = rgb(196, 222, 232);              /* the frame's inner edge */
            else c = 0;
            break;
        case T_BEDROCK: {
            int n = vn(t, x, y, 2) / 2 + (int)(h & 127);
            c = n > 200 ? rgb(144, 144, 148) : n > 150 ? rgb(104, 104, 108) : n > 100 ? rgb(70, 70, 74) : rgb(36, 36, 40);
        } break;
        case T_OBSIDIAN: {                                                /* 1.3.2 look: flat dark glassy faces, a sheen on their edges */
            int k, best = 1 << 20, second = 1 << 20, cell = 0;
            for (k = 0; k < 10; k++) {
                int ddx = (x - COBS[k][0] + 24) % 16 - 8, ddy = (y - COBS[k][1] + 24) % 16 - 8, d = ddx * ddx + ddy * ddy;
                if (d < best) { second = best; best = d; cell = k; } else if (d < second) second = d;
            }
            k = (int)(th(t, cell, 0) % 4);
            c = k == 0 ? rgb(26, 18, 40) : k == 1 ? rgb(32, 22, 50) : k == 2 ? rgb(22, 16, 36) : rgb(36, 26, 56);
            if (second - best <= 2) c = rgb(52, 38, 80);                  /* where two faces meet */
            if (second - best <= 2 && th(t + 1, x, y) % 6 == 0) c = rgb(112, 90, 156);
        } break;
        case T_ICE: {
            int v = (vn(t, x, y, 4) - 128) / 16;
            c = tone(150, 190, 246, v);
            if ((x + y == 11 || x + y == 13) && x > 4 && x < 11) c = rgb(228, 244, 255);   /* streaks of light */
            if (x - y == 6 && x > 9) c = rgb(204, 228, 255);
        } break;
        case T_SNOW: c = (h % 9 == 0) ? rgb(214, 224, 236) : tone(238, 244, 250, (int)(h % 3) - 1); break;
        case T_CACTUS_SIDE: {                                             /* ribs with little spines */
            int rib = x % 5, v = rib == 2 ? 8 : rib == 0 ? -14 : 0;
            if (x == 0 || x == 15) c = rgb(28, 74, 30);
            else if (rib == 3 && y % 4 == 1) c = rgb(226, 226, 190);
            else if (rib == 3 && y % 4 == 2) c = rgb(40, 90, 36);
            else c = tone(66, 136, 54, v + (int)(h % 5) - 2);
        } break;
        case T_CACTUS_TOP: {
            int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
            if (x == 0 || y == 0 || x == 15 || y == 15) c = rgb(30, 80, 30);
            else c = tone(92, 152, 72, d < 30 ? 12 : d < 130 ? 2 : -8);
            if ((x == 1 || x == 14 || y == 1 || y == 14) && (x + y) % 4 == 0) c = rgb(220, 220, 180);   /* spines round the rim */
            if (x >= 7 && x <= 8 && y >= 7 && y <= 8) c = rgb(150, 196, 110);
        } break;
        case T_CLAY: {                                                    /* 1.3.2 look: smooth, in soft layers, so it isn't stone */
            int band = (y + vn(t, x, y, 4) / 96) % 5, v = band == 0 ? -7 : band == 1 ? 4 : 0;
            v += (vn(t + 1, x, y, 4) - 128) / 18;
            if (h % 37 == 0) v -= 10;
            c = tone(160, 166, 180, q(v, 2));
        } break;
        case T_GRAVEL: {                                                  /* pebbles on two grids, lit at their tops */
            int k, done = 0;
            c = speck(t, x, y, 76, 70, 66, 6);
            for (k = 0; k < 2 && !done; k++) {
                int ox = k * 2, gx = ((x + ox) & 15) / 4, gy = ((y + ox) & 15) / 4;
                int lx = (x + ox) % 4, ly = (y + ox) % 4;
                uint32_t g = th(t + k, gx, gy);
                int sx = (int)(g & 1), sy = (int)((g >> 1) & 1);
                int dx = 2 * (lx - sx) - 1, dy = 2 * (ly - sy) - 1;
                static const uint8_t P[4][3] = { { 150, 144, 138 }, { 118, 112, 108 }, { 166, 150, 132 }, { 96, 92, 90 } };
                if (k == 1 && (g & 8)) continue;
                if (dx >= -1 && dx <= 3 && dy >= -1 && dy <= 3 && !(dx == 3 && dy == 3)) {
                    const uint8_t *p = P[(g >> 2) & 3];
                    c = tonek(p, (dx < 1 && dy < 1) ? 12 : (dx == 3 || dy == 3) ? -14 : 0);
                    done = 1;
                }
            }
        } break;
        case T_BRICK: {
            int row = y / 4, yy = y % 4, off = (row & 1) * 4, bx = ((x + off) & 15) / 8, v;
            if (yy == 3 || (x + off) % 8 == 7) c = speck(t, x, y, 184, 176, 166, 6);
            else {
                v = (int)(th(t, bx, row) % 3) * 6 - 6 + (yy == 0 ? 8 : yy == 2 ? -6 : 0) + (int)(h % 5) - 2;
                c = tone(156, 74, 58, v);
            }
        } break;
        case T_LAMP:
            if (x == 0 || y == 0 || x == 15 || y == 15) c = (x == 15 || y == 15) ? rgb(90, 62, 30) : rgb(140, 100, 52);
            else if (x == 7 || y == 7) c = rgb(110, 78, 40);
            else {
                int dx = (x < 7 ? 3 : 11) - x, dy = (y < 7 ? 3 : 11) - y;
                int d = dx * dx + dy * dy;
                c = d <= 2 ? rgb(255, 250, 210) : d <= 6 ? rgb(252, 226, 140) : rgb(236, 186, 90);
            }
            break;
        case T_TABLE_TOP:
            if (x == 0 || y == 0 || x == 15 || y == 15) c = rgb(96, 70, 40);
            else if (x == 5 || x == 10 || y == 5 || y == 10) c = rgb(118, 88, 50);   /* the grid to make things on */
            else c = tonek(WOOD[0], ((x % 5 == 1 || y % 5 == 1) ? 6 : 0) + (int)(th(t, x / 2, y) % 5) - 2);
            break;
        case T_TABLE_SIDE:
            if (y < 3) c = y == 2 ? rgb(96, 70, 40) : plank_px(T_PLANKS, x, y, WOOD[0]);
            else if (x >= 3 && x <= 6 && y >= 5 && y <= 11 && x - 3 >= (y - 5) / 2) c = y == 5 ? rgb(220, 220, 226) : rgb(170, 170, 176);   /* a saw */
            else if (x == 3 && y >= 5 && y <= 13) c = rgb(96, 70, 40);
            else if (x >= 9 && x <= 12 && y >= 5 && y <= 6) c = y == 5 ? rgb(150, 150, 156) : rgb(100, 100, 106);   /* a hammer */
            else if (x == 10 && y >= 7 && y <= 13) c = rgb(110, 80, 44);
            else c = tonek(WOOD[0], -6 + ((x % 4 == 0) ? -10 : 0) + ((int)(h % 5) - 2));
            break;
        case T_FURNACE_FRONT:
        case T_FURNACE_LIT:
            if (x >= 4 && x <= 11 && y >= 8 && y <= 13) {
                if (y == 13 || x == 4 || x == 11) c = rgb(54, 54, 56);
                else if (t == T_FURNACE_LIT) c = (x & 1) && y >= 11 ? rgb(70, 40, 30) : speck(t, x, y, 250, y >= 11 ? 210 : 140, 40, 20);
                else c = (x & 1) && y >= 11 ? rgb(60, 60, 62) : rgb(22, 20, 20);
            } else if (y == 7 && x >= 4 && x <= 11) c = rgb(150, 150, 154);  /* the lintel */
            else if (x == 0 || y == 0 || x == 15 || y == 15) c = (x == 15 || y == 15) ? rgb(76, 76, 80) : rgb(156, 156, 160);
            else if (y >= 2 && y <= 4 && x >= 4 && x <= 11) c = rgb(84, 84, 88);   /* a vent */
            else c = tone(124, 124, 128, stone_v(t, x, y) / 2);
            break;
        case T_FURNACE_SIDE:
        case T_FURNACE_TOP:
            if (x == 0 || y == 0 || x == 15 || y == 15) c = (x == 15 || y == 15) ? rgb(76, 76, 80) : rgb(156, 156, 160);
            else c = tone(124, 124, 128, stone_v(t, x, y) / 2 + (t == T_FURNACE_SIDE && y >= 12 ? -8 : 0));
            break;
        case T_CHEST_FRONT:
        case T_CHEST_SIDE:
        case T_CHEST_TOP:
            if (x == 0 || y == 0 || x == 15 || y == 15) c = (x == 15 || y == 15) ? rgb(60, 38, 18) : rgb(98, 66, 34);
            else if (t != T_CHEST_TOP && (y == 5 || y == 6)) c = y == 5 ? rgb(66, 44, 22) : rgb(108, 74, 38);   /* the lid's edge */
            else if (t == T_CHEST_FRONT && x >= 6 && x <= 9 && y >= 4 && y <= 8)   /* the latch */
                c = (x == 6 || y == 4) ? rgb(230, 230, 236) : (x == 9 || y == 8) ? rgb(110, 110, 116) : rgb(184, 184, 190);
            else c = tone(164, 112, 56, ((int)(th(t, x / 3, y) % 5) - 2) * 3 + ((y == 1 || x == 1) ? 6 : 0));
            break;
        case T_DOOR_LOW: case T_DOOR_TOP:                                 /* 0.9.6: the oak door no longer wears the sponge's texture */
        case T_BIRCH_DOOR_LOW: case T_BIRCH_DOOR_TOP: case T_SPRUCE_DOOR_LOW: case T_SPRUCE_DOOR_TOP:
        case T_IRON_DOOR_LOW: case T_IRON_DOOR_TOP:
            c = door_px(t, x, y);
            break;
        case T_SPONGE: {                                                  /* 0.7.3: yellow with dark pores */
            uint32_t g = th(t, x / 4, y / 4);
            int px0 = (int)(g & 1) + 1, py0 = (int)((g >> 1) & 1) + 1, lx = x % 4 - px0, ly = y % 4 - py0;
            if (g % 5 && lx >= 0 && lx <= 1 && ly >= 0 && ly <= 1) c = (lx + ly == 0) ? rgb(120, 108, 24) : rgb(150, 138, 36);   /* a pore */
            else if (g % 5 && lx >= 0 && lx <= 2 && ly >= 0 && ly <= 2) c = rgb(236, 228, 110);   /* its lit rim */
            else c = tone(214, 204, 74, (int)(h % 5) - 2);
        } break;
        case T_COBWEB: {                                                  /* 0.7.3: threads, see-through between */
            int d1 = x - y, d2 = x + y - 15;
            int ax = x * 2 - 15, ay = y * 2 - 15, ring = ((ax < 0 ? -ax : ax) + (ay < 0 ? -ay : ay)) % 10 == 0;
            if (x == 7 || y == 7 || d1 == 0 || d2 == 0) c = (x == 7 && y == 7) ? rgb(250, 250, 252) : rgb(228, 228, 232);
            else if (ring) c = rgb(196, 196, 204);
            else c = 0;
        } break;
        case T_TALL_GRASS: {                                              /* tinted: blades of different heights */
            int hgt = 3 + (int)(th(t, x, 1) % 11), up = 15 - y;
            int lean = up > 6 && (th(t, x, 2) & 1) ? ((x & 1) ? -1 : 1) : 0;   /* the taller blades bend a little */
            int col = (x - lean) & 15, on = th(t, col, 0) % 5 != 0;
            hgt = 3 + (int)(th(t, col, 1) % 11);
            if (on && up < hgt && !(up == hgt - 1 && (col & 1)))
                c = tone(GRASS_R, GRASS_G, GRASS_B, (up < 3 ? -16 : up * 2 - 6) + ((col & 1) ? -8 : 2) + (int)(h % 3) - 1);
            else c = 0;
        } break;
        case T_FERN: {                                                /* 0.9: three fronds from the root, leaflets on every other row (tinted) */
            int k = 15 - y, sl = 7 - k / 2, sr = 8 + k / 2, d = 99, e;
            if (y >= 2) { e = x < 7 ? 7 - x : x > 8 ? x - 8 : 0; d = e; }      /* the middle frond */
            if (y >= 4 && y <= 13) {                                      /* the side fronds, leaning out */
                e = x > sl ? x - sl : sl - x; if (e < d) d = e;
                e = x > sr ? x - sr : sr - x; if (e < d) d = e;
            }
            if (d == 0) c = tone(GRASS_R, GRASS_G, GRASS_B, -18);
            else if (d <= (y < 5 ? 1 : 2) && y % 2 == 0) c = tone(GRASS_R, GRASS_G, GRASS_B, d == 2 ? 6 : -4 + (int)(h % 3));
            else c = 0;
        } break;
        case T_DANDELION:
        case T_ROSE:
            if (x == 7 && y >= 7) c = rgb(50, 120, 40);                   /* the stem */
            else if ((x == 6 || x == 8) && y == 11) c = rgb(70, 150, 52); /* leaves */
            else if ((x == 5 || x == 9) && y == 10) c = rgb(50, 120, 40);
            else if (y >= 2 && y <= 6 && x >= 5 && x <= 9 && !((x == 5 || x == 9) && (y == 2 || y == 6))) {
                int mid = x == 7 && y == 4, lit = x <= 6 && y <= 3, dark = x >= 8 && y >= 5;
                if (t == T_DANDELION) c = mid ? rgb(230, 160, 20) : lit ? rgb(255, 246, 110) : dark ? rgb(214, 170, 20) : rgb(250, 222, 40);
                else c = mid ? rgb(120, 10, 14) : lit ? rgb(246, 70, 60) : dark ? rgb(150, 16, 20) : ((x + y) % 3 ? rgb(210, 30, 30) : rgb(176, 20, 24));
            } else c = 0;
            break;
        case T_DEAD_BUSH:
            c = ((y >= 9 && (x == 7 || x == 8)) || (y >= 4 && y < 9 && (x - 7 == 9 - y || 8 - x == 9 - y)) ||
                 (y >= 2 && y < 6 && (x == 3 || x == 12))) ? (y < 4 ? rgb(90, 64, 34) : x <= 7 ? rgb(146, 108, 58) : rgb(108, 78, 40)) : 0;
            break;
        case T_SUGAR_CANE:                                            /* three stalks with joints and a leaf or two */
            if (x == 3 || x == 8 || x == 12) c = ((y + x) % 6 == 0) ? rgb(170, 204, 120) : speck(t, x, y, 126, 186, 94, 8);
            else if (x == 4 || x == 9 || x == 13) c = ((y + x) % 6 == 0) ? rgb(110, 160, 70) : speck(t, x, y, 92, 150, 64, 6);
            else if ((x == 5 || x == 10) && (y + x) % 6 == 1) c = rgb(100, 170, 70);
            else c = 0;
            break;
        case T_BROWN_MUSHROOM:
        case T_RED_MUSHROOM:
            if (x >= 7 && x <= 8 && y >= 10) c = x == 7 ? rgb(230, 222, 204) : rgb(190, 180, 160);   /* the stem */
            else if (y >= 6 && y <= 9 && x >= 4 && x <= 11 && !((x == 4 || x == 11) && y == 6)) {
                int v = y == 6 ? 12 : y == 9 ? -16 : x <= 5 ? 6 : 0;
                if (t == T_RED_MUSHROOM) c = (th(t, x, y) % 5 == 0 && y < 9) ? rgb(244, 244, 240) : tone(206, 32, 30, v);
                else c = tone(156, 114, 82, v);
            } else c = 0;
            break;
        case T_PUMPKIN_SIDE:
        case T_JACK_FACE: {                                               /* ribs, light in the middle of each */
            int rib = x % 4, v = rib == 0 ? -14 : rib == 2 ? 8 : 0;
            v += y == 0 ? -10 : y == 15 ? -12 : 0;
            c = tone(222, 128, 30, v + (int)(h % 5) - 2);
            if (t == T_JACK_FACE) {                                       /* the side with a lit face cut in */
                int eye = y >= 3 && y <= 6 && ((x >= 3 && x <= 5) || (x >= 10 && x <= 12)) && (y - 3 >= (x <= 5 ? 5 - x : x - 10));
                int nose = y >= 7 && y <= 8 && x >= 7 && x <= 8;
                int mouth = (y >= 10 && y <= 12 && x >= 3 && x <= 12) && !(y == 10 && (x == 5 || x == 10)) && !(y == 12 && (x == 7 || x == 8));
                if (eye || nose || mouth) c = (y == 3 || y == 7 || y == 10) ? rgb(255, 170, 40) : speck(t, x, y, 255, 228, 100, 12);
            }
        } break;
        case T_PUMPKIN_TOP: {
            int dx = x * 2 - 15, dy = y * 2 - 15;
            if (x >= 7 && x <= 8 && y >= 7 && y <= 8) c = (x == 7 && y == 7) ? rgb(120, 110, 50) : rgb(80, 70, 30);   /* the stalk */
            else c = tone(214, 120, 26, (dx == dy || dx == -dy || x == 7 || x == 8 || y == 7 || y == 8) ? -14 : (int)(h % 5) - 2);
        } break;
        case T_WOOL: c = wool_px(t, CLASSIC_WOOL[0], x, y); break;
        case T_SPAWNER:                                                  /* a dark iron cage you can see into */
            if (x == 0 || y == 0 || x == 15 || y == 15 || x % 5 == 0 || y % 5 == 0)
                c = (x % 5 == 0 && y % 5 == 0) ? rgb(84, 92, 110) : (x == 15 || y == 15) ? rgb(28, 32, 40) : speck(t, x, y, 50, 56, 70, 6);
            else if ((x + y) % 7 == 0) c = rgb(70, 82, 104);
            else c = 0;
            break;
        /* 0.7 */
        case T_NETHERRACK: {                                              /* 1.3.2 look: crusty lumps and short dark cracks */
            int v = q((vn(t, x, y, 4) - 128) / 6 + (vn(t + 2, x, y, 2) - 128) / 12, 6);
            if (crack_at(t, x, y, 4)) v = -26;
            else if (crack_at(t, x, (y + 1) & 15, 4)) v += 8;
            else if (h % 7 == 0) v -= 6;
            c = tone(118, 44, 42, v);
        } break;
        case T_SOUL_SAND:
            c = tone(86, 66, 52, (vn(t, x, y, 2) - 128) / 10 + (int)(h % 5) - 2);
            if (((x - 4) * (x - 4) + (y - 5) * (y - 5)) < 3 || ((x - 11) * (x - 11) + (y - 5) * (y - 5)) < 3
                || (y == 11 && x >= 5 && x <= 10)) c = rgb(46, 34, 26);   /* a face in the sand */
            break;
        case T_GLOWSTONE: {
            int n = vn(t, x, y, 4);
            if (x % 5 == 0 || y % 5 == 0) c = speck(t, x, y, 150, 108, 50, 8);
            else c = n > 170 ? rgb(255, 246, 200) : n > 110 ? rgb(252, 218, 130) : rgb(226, 170, 80);
        } break;
        case T_TORCH:
        case T_RTORCH_ON:
        case T_RTORCH_OFF:
            c = torch_px(t, x, y);
            break;
        case T_TORCH_LEAN: case T_TORCH_LEAN_R: case T_RTORCH_ON_LEAN: case T_RTORCH_ON_LEAN_R:
        case T_RTORCH_OFF_LEAN: case T_RTORCH_OFF_LEAN_R: {             /* 0.7.2: the same torch, moved toward the wall. 1.2: upright,
                                                                         * a quarter block from either end (the mesh leans it) */
            static const uint8_t UP[3] = { T_TORCH, T_RTORCH_ON, T_RTORCH_OFF };
            int k = t - T_TORCH_LEAN, sx = (k & 1) ? x - 4 : x + 4;
            c = sx >= 0 && sx < 16 ? torch_px(UP[k / 2], sx, y) : 0;
        } break;
        case T_WIRE_OFF:
        case T_WIRE_ON: {                                                 /* dust ground into the floor, a line each way */
            int line = (x == 7 || x == 8 || y == 7 || y == 8), lit = t == T_WIRE_ON;
            c = line ? speck(t, x, y, lit ? 240 : 110, lit ? 30 : 10, lit ? 20 : 10, 12)
                     : speck(t, x, y, lit ? 120 : 70, lit ? 30 : 28, lit ? 26 : 26, 8);
        } break;
        case T_LEVER:
        case T_LEVER_ON:
            c = (x >= 6 && x <= 9) ? tone(140, 104, 60, x == 6 ? 8 : x == 9 ? -14 : 0) : tone(124, 124, 128, stone_v(t, x, y) / 2);
            if (t == T_LEVER_ON && x >= 6 && x <= 9 && y <= 3) c = rgb(220, 40, 30);
            break;
        case T_PISTON_SIDE:
            c = (y < 4) ? plank_px(T_PLANKS, x, y, WOOD[0]) : cobble_px(T_COBBLE, x, y, (const uint8_t[3]){ 120, 120, 124 }, 0);
            if (y == 4) c = rgb(70, 70, 72);
            break;
        case T_PISTON_BACK:
            c = (x == 0 || y == 0 || x == 15 || y == 15) ? rgb(70, 70, 72) : cobble_px(T_COBBLE, x, y, (const uint8_t[3]){ 120, 120, 124 }, 0);
            if (x >= 6 && x <= 9 && y >= 6 && y <= 9) c = (x == 6 || y == 6) ? rgb(190, 190, 196) : rgb(140, 140, 146);
            break;
        case T_PISTON_FACE:
        case T_STICKY_FACE:
            c = plank_px(T_PLANKS, x, y, WOOD[0]);
            if (t == T_STICKY_FACE && x >= 2 && x <= 13 && y >= 2 && y <= 13)
                c = (x == 2 || y == 2) ? rgb(160, 230, 140) : speck(t, x, y, 110, 190, 90, 12);
            break;
        case T_PISTON_INNER:
            c = (x >= 6 && x <= 9 && y >= 6 && y <= 9) ? rgb(130, 96, 56) : cobble_px(T_COBBLE, x, y, (const uint8_t[3]){ 100, 100, 104 }, 0);
            break;
        case T_PORTAL:
            c = speck(t, (x + y) / 3, (x - y + 16) / 3, 100, 30, 200, 40);
            break;
        /* 0.7.1 */
        case T_OAK_SAPLING:
        case T_BIRCH_SAPLING:
        case T_SPRUCE_SAPLING: {                                      /* a thin stem with a small crown */
            int dx = x - 8, dy = y - 6;
            if ((x == 7 || x == 8) && y >= 8) c = t == T_BIRCH_SAPLING ? rgb(210, 208, 196) : (x == 7 ? rgb(120, 88, 50) : rgb(90, 64, 36));
            else if (t == T_SPRUCE_SAPLING ? (y >= 2 && y <= 10 && (dx < 0 ? -dx : dx) <= (y - 2) / 2)
                                           : (dx * dx + dy * dy <= 16 && (h % 5)))
                c = t == T_OAK_SAPLING ? tone(70, 140, 48, (dx + dy < 0 ? 8 : -4) + (int)(h % 7) - 3)
                  : t == T_BIRCH_SAPLING ? tone(110, 156, 70, (dx + dy < 0 ? 8 : -4) + (int)(h % 7) - 3)
                  : tone(44, 90, 58, (dx < 0 ? 8 : -4) + (int)(h % 5) - 2);
            else c = 0;
        } break;
        case T_SLAB_SIDE:                                                 /* smooth stone, with the seam between two halves */
            if (y == 0 || y == 8) c = rgb(196, 196, 200);
            else if (y == 7 || y == 15) c = rgb(110, 110, 114);
            else c = tone(166, 166, 170, ((int)(th(t, x / 4, y / 4) % 3) - 1) * 3);
            if (x == 0 && y != 7 && y != 15) c = rgb(184, 184, 188);
            break;
        case T_SLAB_TOP:
            if (x == 0 || y == 0) c = rgb(196, 196, 200);
            else if (x == 15 || y == 15) c = rgb(120, 120, 124);
            else c = tone(170, 170, 174, ((int)(th(t, x / 4, y / 4) % 3) - 1) * 3);
            break;
        case T_IRON_BLOCK: case T_GOLD_BLOCK: case T_DIAMOND_BLOCK: case T_LAPIS_BLOCK:
            c = metal_px(t, x, y);
            break;
        /* 0.8 */
        case T_BED_FOOT:                                                  /* as the bed's top facing south */
        case T_BED_HEAD:
            c = bed_px(t == T_BED_HEAD, y, x);
            break;
        case T_BED_SIDE:                                                  /* the cover hangs over a wooden frame (the lower half shows) */
            if (y < 11) c = tone(172, 30, 30, (y == 7 ? 12 : 0) + ((x + y) % 6 == 0 ? -12 : 0) + (int)(h % 3) - 1);
            else if (y == 11) c = rgb(110, 18, 18);                       /* the hem */
            else if (y <= 13) c = tone(160, 120, 74, y == 12 ? 6 : -10);  /* the frame */
            else c = (x <= 2 || x >= 13) ? tone(140, 104, 62, x == 0 || x == 13 ? 6 : -8) : 0;   /* the legs */
            break;
        case T_FARMLAND_DRY:
        case T_FARMLAND_WET: {                                            /* 1.3.2 look: furrows with lit ridges, crumbs and clods */
            int wet = t == T_FARMLAND_WET, row = y & 3;
            int v = row == 0 ? -22 : row == 1 ? 9 : row == 2 ? 2 : -6;
            uint32_t g = th(T_FARMLAND_DRY, x / 2, y);
            if (row && g % 6 == 0) v -= 12;                               /* clods two texels wide */
            else if (!row && g % 5 == 0) v = -6;                          /* crumbs in the furrow */
            v += (vn(T_FARMLAND_DRY + 1, x, y, 4) - 128) / 14;
            c = tone(wet ? 92 : 140, wet ? 60 : 100, wet ? 38 : 66, q(v, 3));
        } break;
        case T_CAKE_TOP:                                                  /* icing with red berries */
            if (x == 0 || y == 0) c = rgb(250, 246, 240);
            else if (x == 15 || y == 15) c = rgb(206, 196, 186);
            else c = tone(240, 234, 226, (int)(h % 3) - 1);
            if ((x == 4 && y == 4) || (x == 11 && y == 5) || (x == 6 && y == 11) || (x == 12 && y == 12) || (x == 8 && y == 8)) c = rgb(204, 26, 36);
            if ((x == 5 && y == 4) || (x == 12 && y == 5) || (x == 7 && y == 11) || (x == 13 && y == 12) || (x == 9 && y == 8)) c = rgb(130, 14, 20);
            break;
        case T_CAKE_SIDE:
        case T_CAKE_INNER: {                                              /* icing that drips over the sponge (rows 8..15 show) */
            int drip = 10 + (int)(th(T_CAKE_SIDE, x, 0) % 3) - ((th(T_CAKE_SIDE, x, 1) & 3) == 0 ? 0 : 1);
            if (y < drip) c = tone(244, 238, 230, y <= 8 ? 4 : y == drip - 1 ? -8 : 0);
            else if (t == T_CAKE_INNER) c = y == 12 ? rgb(196, 40, 50) : tone(222, 176, 112, ((int)(h % 5) - 2) * 3);   /* a layer of jam */
            else c = y == 15 ? rgb(130, 80, 44) : tone(180, 112, 64, ((int)(h % 5) - 2) * 3 + (y == drip ? -12 : 0));
        } break;
        case T_NOTE_BLOCK:                                                /* 0.9: dark wood with a speaker grille */
            c = plank_px(T_PLANKS, x, y, (const uint8_t[3]){ 120, 80, 52 });
            if (x >= 4 && x <= 11 && y >= 4 && y <= 11) c = ((x + y) & 1) ? rgb(40, 28, 20) : rgb(96, 66, 42);
            if (x == 3 && y >= 3 && y <= 12) c = rgb(70, 46, 30);
            if (y == 3 && x >= 3 && x <= 12) c = rgb(70, 46, 30);
            break;
        case T_JUKEBOX_SIDE:                                              /* 0.9: a plank frame round a dark panel */
        case T_JUKEBOX_TOP:
            if (x <= 1 || x >= 14 || y <= 1 || y >= 14) c = plank_px(T_PLANKS, x, y, (const uint8_t[3]){ 150, 104, 70 });
            else c = speck(t, x / 2, y / 2, 96, 62, 44, 8);
            if (t == T_JUKEBOX_TOP && y >= 7 && y <= 8 && x >= 3 && x <= 12) c = y == 7 ? rgb(16, 12, 10) : rgb(50, 36, 28);   /* the slot for the disc */
            if (t == T_JUKEBOX_SIDE && (x == 2 || x == 13 || y == 2 || y == 13) && x >= 2 && x <= 13 && y >= 2 && y <= 13)
                c = (x == 2 || y == 2) ? rgb(60, 40, 26) : rgb(130, 92, 62);
            break;
        case T_DISPENSER_FRONT:                                           /* 0.9: stone with a dark mouth */
            c = cobble_px(T_COBBLE, x, y, (const uint8_t[3]){ 120, 120, 124 }, 0);
            if (x >= 5 && x <= 10 && y >= 4 && y <= 9) c = (x == 5 || y == 4) ? rgb(54, 54, 56) : (x == 10 || y == 9) ? rgb(150, 150, 154) : rgb(20, 18, 18);
            break;
        case T_LADDER:                                                    /* two rails and four rungs */
            if (x == 2 || x == 12) c = tone(150, 112, 66, 8);
            else if (x == 3 || x == 13) c = tone(150, 112, 66, -18);
            else if (y % 4 == 2 && x > 3 && x < 12) c = tone(150, 112, 66, (int)(h % 5) - 2);
            else if (y % 4 == 3 && x > 3 && x < 12) c = tone(150, 112, 66, -26);
            else c = 0;
            break;
        case T_TRAPDOOR: {                                                /* a frame with four small openings */
            int hx = (x >= 3 && x <= 6) || (x >= 9 && x <= 12), hy = (y >= 3 && y <= 6) || (y >= 9 && y <= 12);
            if (hx && hy) c = 0;
            else if (hx && (y == 7 || y == 13)) c = tone(150, 112, 66, -24);   /* the shadow under each opening */
            else if (hy && (x == 7 || x == 13)) c = tone(150, 112, 66, -16);
            else c = tone(150, 112, 66, (x == 0 || y == 0) ? 8 : (x == 15 || y == 15) ? -20 : ((int)(th(t, x / 3, y) % 5) - 2) * 2);
        } break;
        case T_SIGN:
            c = tone(184, 146, 92, ((int)(th(t, x / 3, y) % 5) - 2) * 2);
            if (y % 4 == 3) c = rgb(150, 116, 70);
            break;
        case T_BOOKSHELF: {                                               /* two shelves of books */
            static const uint8_t B[6][3] = { { 150, 40, 36 }, { 46, 70, 140 }, { 60, 110, 52 }, { 130, 96, 50 }, { 110, 46, 110 }, { 40, 40, 44 } };
            if (y <= 1 || y >= 14 || y == 7 || y == 8) c = plank_px(T_PLANKS, x, y, (const uint8_t[3]){ 166, 124, 76 });
            else {
                int col = (x + (y > 8) * 3) / 2, low = (int)(th(t, col, 9) % 3) == 0;
                const uint8_t *k = B[th(t, col, y > 8) % 6];
                if (low && (y == 2 || y == 9)) c = rgb(46, 30, 18);      /* a shorter book leaves a gap */
                else c = (x + (y > 8) * 3) % 2 == 0 && x ? rgb(k[0] * 3 / 5, k[1] * 3 / 5, k[2] * 3 / 5) : rgb(k[0], k[1], k[2]);
                if (y == 4 || y == 11) c = rgb(210, 190, 120);           /* a band on each spine */
            }
        } break;
        case T_PAINTING_BACK:
            c = tone(150, 110, 68, ((int)(th(t, x / 4, y) % 5) - 2) * 2);
            break;
        case T_FIRE: {                                                    /* 0.9: tongues of flame, see-through above */
            int top = 15 - (6 + (int)(th(t, x, 0) % 7) + ((x == 7 || x == 8) ? 3 : 0)), d = y - top;
            if (y < top || ((x == 0 || x == 15) && y < 9)) c = 0;
            else if (d < 2) c = rgb(200, 40, 16);
            else if (d < 5 && y < 12) c = speck(t, x, y, 238, 110, 24, 16);
            else c = speck(t, x, y, 252, (y > 12) ? 236 : 186, (y > 12) ? 150 : 60, 10);
        } break;
        case T_TNT_SIDE: {                                                /* 0.9: sticks of red, a white band saying TNT */
            static const char *const W[5] = { "### #  # ###", " #  ## #  # ", " #  # ##  # ", " #  #  #  # ", " #  #  #  # " };
            if (y >= 5 && y <= 11) {
                int lx = x - 2, ly = y - 6;
                c = (ly >= 0 && ly < 5 && lx >= 0 && lx < 12 && W[ly][lx] == '#') ? rgb(26, 26, 26) : speck(t, x, y, 236, 236, 228, 4);
            } else c = (x % 4 == 3) ? rgb(130, 28, 20) : (x % 4 == 0) ? speck(t, x, y / 3, 226, 76, 56, 6) : speck(t, x, y / 3, 204, 56, 40, 6);
        } break;
        case T_TNT_TOP: case T_TNT_BOTTOM: {                              /* the ends of the sticks; the top has the fuse */
            int cx = x % 8 - 4, cy = y % 8 - 4, r2 = cx * cx + cy * cy;
            if (t == T_TNT_TOP && x >= 7 && x <= 8 && y >= 7 && y <= 8) c = rgb(60, 60, 60);
            else if (r2 <= 6) c = t == T_TNT_TOP ? speck(t, x, y, 200, 180, 160, 8) : speck(t, x, y, 150, 140, 130, 8);
            else c = speck(t, x, y, 186, 48, 36, 10);
        } break;
        case T_BROWN_CAP:                                                 /* 0.9.7: a huge mushroom's cap: soft tan, mottled */
            c = tone(152, 110, 78, q((vn(t, x, y, 4) - 128) / 6 + (int)(h % 5) - 2, 3));
            if (vn(t + 3, x, y, 2) > 200) c = tone(178, 136, 100, (int)(h % 3) - 1);   /* paler blotches */
            break;
        case T_RED_CAP: {                                                 /* 0.9.7: red, with round pale spots that tile */
            static const int8_t SP[5][2] = { { 3, 3 }, { 11, 2 }, { 7, 8 }, { 14, 11 }, { 2, 13 } };
            int i, spot = 0;
            for (i = 0; i < 5 && !spot; i++) {
                int dx = x - SP[i][0], dy = y - SP[i][1];
                dx = dx > 8 ? dx - 16 : dx < -8 ? dx + 16 : dx;
                dy = dy > 8 ? dy - 16 : dy < -8 ? dy + 16 : dy;
                spot = dx * dx + dy * dy <= 2 ? 2 : dx * dx + dy * dy <= 4 ? 1 : 0;
            }
            if (spot == 2) c = tone(236, 230, 218, (int)(h % 3) - 1);
            else if (spot == 1) c = tone(214, 196, 186, -4);
            else c = tone(196, 36, 34, q((vn(t, x, y, 4) - 128) / 7 + (int)(h % 5) - 2, 3));
        } break;
        case T_MUSH_STEM:                                                 /* 0.9.7: pale and fibrous, running up and down */
            c = tone(220, 212, 188, ((int)(th(t, x, 0) % 5) - 2) * 3 + (int)(h % 3) - 1);
            if (th(t + 1, x, y / 4) % 7 == 0) c = tone(196, 186, 160, 0);   /* a darker fibre now and then */
            break;
        case T_MUSH_PORES:                                                /* 0.9.7: gills under a cap, or a stem's cut end */
            c = ((x + (y >> 1)) & 1) ? tone(214, 182, 156, ((int)(h % 3) - 1) * 6) : tone(232, 208, 184, ((int)(h % 3) - 1) * 5);
            if ((x & 7) == 7 || (y & 7) == 7) c = tone(176, 146, 122, 0);
            break;
        default:
            if (t >= T_WHEAT && t < T_WHEAT + 8) {                        /* stalks that grow taller and turn gold */
                int k = t - T_WHEAT, tall = 3 + k * 12 / 7, stalk = (x % 3 == 1) || (x % 5 == 2 && k > 2);
                int ripe = k == 7;
                c = 0;
                if (stalk && y >= 16 - tall) {
                    c = ripe ? speck(t, x, y, 196, 168, 64, 14) : k >= 5 ? speck(t, x, y, 140, 160, 60, 14) : speck(t, x, y, 70, 150, 44, 14);
                    if (ripe && y < 16 - tall + 4) c = speck(t, x, y, 150, 116, 40, 12);   /* the heads */
                }
                break;
            }
            if (t >= T_PAINTING && t < T_PAINTING + 4) { c = painting_px(t - T_PAINTING, x, y); break; }
            if (t >= T_BED_TOP && t < T_BED_TOP + 8) {                    /* a top face: x runs along +x, y along +z */
                int f = (t - T_BED_TOP) & 3, head = t >= T_BED_TOP + 4;
                c = f == 0 ? bed_px(head, y, x) : f == 1 ? bed_px(head, 15 - y, 15 - x) : f == 2 ? bed_px(head, x, 15 - y) : bed_px(head, 15 - x, y);
                break;
            }
            if (t >= T_DYED_WOOL && t < T_DYED_WOOL + 15) { c = wool_px(T_WOOL, CLASSIC_WOOL[t - T_DYED_WOOL + 1], x, y); break; }
            if (t >= T_RAIL && t <= T_DETECTOR_RAIL_ON) { c = rail_px(t, x, y); break; }   /* 0.9 */
            if (t >= T_WIRE_J_OFF && t < T_WIRE_J_ON + 16) {             /* 0.7.2: dust with a line to each joined side */
                int m = (t - T_WIRE_J_OFF) & 15, lit = t >= T_WIRE_J_ON, cx = x == 7 || x == 8, cy = y == 7 || y == 8;
                int line = (cx && cy) || (cx && ((y < 8 && (m & 1)) || (y > 7 && (m & 2))))
                                      || (cy && ((x < 8 && (m & 4)) || (x > 7 && (m & 8))));
                c = line ? speck(T_WIRE_ON - !lit, x, y, lit ? 240 : 110, lit ? 30 : 10, lit ? 20 : 10, 12)
                         : speck(T_WIRE_ON - !lit, x, y, lit ? 120 : 70, lit ? 30 : 28, lit ? 26 : 26, 8);
                break;
            }
            if (t >= T_REPEATER && t < T_REPEATER + 8) {               /* a stone slab with an arrow along its facing */
                static const int8_t D[4][2] = { { 0, 1 }, { 0, -1 }, { 1, 0 }, { -1, 0 } };
                int f = (t - T_REPEATER) & 3, lit = t >= T_REPEATER + 4;
                int a = x * D[f][0] + y * D[f][1], b = x * D[f][1] - y * D[f][0];   /* along and across the arrow */
                int along = D[f][0] + D[f][1] > 0 ? a : a + 15, across = b < 0 ? b + 15 : b;
                c = tone(156, 156, 160, (x == 0 || y == 0) ? 8 : (x == 15 || y == 15) ? -16 : stone_v(t, x, y) / 2);
                if ((across == 7 || across == 8) && along >= 2 && along <= 13) c = lit ? rgb(240, 40, 30) : rgb(110, 20, 16);
                if (along >= 10 && along <= 13 && across >= 3 + (along - 10) && across <= 12 - (along - 10))
                    c = lit ? rgb(250, 70, 50) : rgb(130, 26, 20);   /* the arrowhead points out of the front */
            } else c = rgb(255, 0, 255);
            break;
        }
        out[y * 16 + x] = c;
    }
}

/* ---- icons for plain items (original pixel art, drawn by code) ---- */
static unsigned h16(int x, int y) { unsigned h = (unsigned)(x * 73 + y * 151) * 2654435761u; return h >> 24; }
static uint16_t px(int r, int g, int b) { return rgb(r, g, b); }

/* 0.8: the dye icons, in their wool colour. Dyes from a plant are a squeezed blob, mixed dyes and bone meal a heap of powder */
static void dye_icon(item_t it, uint16_t out[256])
{
    const uint8_t *k = CLASSIC_WOOL[dye_color(it)];
    int blob = it == I_ROSE_RED || it == I_DANDELION_YELLOW || it == I_CACTUS_GREEN, x, y;
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        int on, hi, lo;
        if (it == I_COCOA_BEANS) {                      /* 0.8.1: a bean lying corner to corner, with a groove along it */
            int a = x + y - 15, b = x - y;
            if (a * a + 3 * b * b >= 72) continue;
            out[y * 16 + x] = b == 0 && a > -6 && a < 6 ? px(k[0] * 2 / 3, k[1] * 2 / 3, k[2] * 2 / 3)
                            : b < 0 ? px(k[0] + (255 - k[0]) / 4, k[1] + (255 - k[1]) / 4, k[2] + (255 - k[2]) / 4) : px(k[0], k[1], k[2]);
            continue;
        }
        if (blob) on = (x - 8) * (x - 8) + (y - 9) * (y - 9) < 22 || (y >= 3 && y <= 5 && x >= 7 + (5 - y) && x <= 9 - (5 - y) + 1);
        else on = (x - 8) * (x - 8) + (y - 10) * (y - 10) * 3 < 44 && y >= 5 && (h16(x, y) % 5);
        if (!on) continue;
        hi = blob ? (x < 7 && y < 9) : (h16(y, x) % 4 == 0);
        lo = blob ? (x + y > 19) : ((x + y) % 5 == 0);
        if (hi) out[y * 16 + x] = px(k[0] + (255 - k[0]) / 3, k[1] + (255 - k[1]) / 3, k[2] + (255 - k[2]) / 3);
        else if (lo) out[y * 16 + x] = px(k[0] * 2 / 3, k[1] * 2 / 3, k[2] * 2 / 3);
        else out[y * 16 + x] = px(k[0], k[1], k[2]);
    }
}

/* 0.9.6: a picture from rows of letters, each letter a colour from pal ('.' is see-through) */
static void art(uint16_t out[256], const char *const rows[16], const char *keys, const uint16_t *pal)
{
    int x, y;
    for (y = 0; y < 16; y++) for (x = 0; x < 16 && rows[y][x]; x++) {
        const char *k = strchr(keys, rows[y][x]);
        if (rows[y][x] != '.' && k) out[y * 16 + x] = pal[k - keys];
    }
}

/* 0.9.6: tools, all along the same handle from the lower left to the upper right. u runs along the handle (x - y),
 * w across it (x + y: 15 is the handle's lit side, 16 its dark side) */
static void tool_icon(int tool, const uint8_t k[3][3], uint16_t out[256])
{
    uint16_t L = px(k[0][0], k[0][1], k[0][2]), M = px(k[1][0], k[1][1], k[1][2]), D = px(k[2][0], k[2][1], k[2][2]);
    uint16_t h = px(150, 112, 66), H = px(92, 66, 34);
    int x, y;
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        int u = x - y, w = x + y, top = tool == TOOL_PICK ? 5 : tool == TOOL_SHOVEL ? 5 : tool == TOOL_SWORD ? -6 : 9;
        uint16_t c = 0;
        if ((w == 15 || w == 16) && u >= -13 && u <= top) c = w == 15 ? h : H;   /* the handle */
        switch (tool) {
        case TOOL_PICK: {                                                 /* a curved head across the top of the handle */
            int dx = 2 * x + 1 - 9, dy = 2 * y + 1 - 21, d = dx * dx + dy * dy;
            if (d >= 230 && d < 420 && dx > 0 && dy < 0) c = d >= 350 ? L : d < 284 ? D : M;
            if ((x == 4 && y == 1) || (x == 13 && y == 10)) c = D;       /* its points */
        } break;
        case TOOL_AXE: {                                                  /* a broad blade on one side, a poll on the other */
            static const char *const AXE[8] = { "................", ".......LLMMD....", ".....LLLMMMMD...", "....LLMMMMMMhH..",
                                                "....LMMMMMDhH...", "....LMMMD.hH....", ".....LD..hH.....", "........hH......" };
            char ch = y < 8 ? AXE[y][x] : '.';
            if (ch == 'L') c = L; else if (ch == 'M') c = M; else if (ch == 'D') c = D;
        } break;
        case TOOL_SHOVEL: {                                               /* a rounded spade at the end */
            int a = 2 * w - 31, lim = 7 - (u > 10 ? 2 * (u - 10) : 0);
            if (u >= 5 && u <= 13 && (a < 0 ? -a : a) <= lim) c = w <= 13 ? L : w >= 18 ? D : M;
            if (u == 5 && c != 0 && (w < 14 || w > 17)) c = D;
        } break;
        case TOOL_HOE:                                                    /* a flat blade across the top, its edge turned down */
            if (y >= 2 && y <= 3 && x >= 5 && x <= 13) c = y == 2 ? L : M;
            if (y == 4 && x >= 5 && x <= 6) c = D;
            if (y == 3 && x == 13) c = D;
            break;
        case TOOL_SWORD:                                                  /* a broad blade, a guard, a grip and a pommel */
            if (w >= 14 && w <= 17 && u >= -3 && u <= 11) c = w == 14 ? L : w == 17 ? D : M;
            if (u == 12 && (w == 14 || w == 16)) c = w == 14 ? L : M;
            if (u == 13 && w == 15) c = L;
            if (u >= -3 && u <= 9 && w == 15) c = L;                      /* the edge catches the light */
            if ((u == -5 || u == -4) && w >= 12 && w <= 19) c = u == -4 ? H : px(70, 50, 26);
            if ((u == -12 || u == -11) && (w == 15 || w == 16)) c = D;
            break;
        }
        if (c) out[y * 16 + x] = c;
    }
}

/* 0.9.6: darken a picture's lower right edge and light its upper left one, so flat shapes read as solid */
static void edge_shade(uint16_t out[256])
{
    static uint16_t in[256];
    int x, y;
    memcpy(in, out, sizeof(in));
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        int l, r, u, d;
        if (!(in[y * 16 + x] & 0x8000)) continue;
        l = x > 0 && (in[y * 16 + x - 1] & 0x8000); r = x < 15 && (in[y * 16 + x + 1] & 0x8000);
        u = y > 0 && (in[(y - 1) * 16 + x] & 0x8000); d = y < 15 && (in[(y + 1) * 16 + x] & 0x8000);
        if ((!l && !r) || (!u && !d)) continue;                       /* a thin line: leave it */
        if (!r || !d) out[y * 16 + x] = retone(in[y * 16 + x], -20);
        else if (!l || !u) out[y * 16 + x] = retone(in[y * 16 + x], 10);
    }
}

static const char *const INGOT[16] = {
    "................", "................", "................", "................",
    "................", "......SLLLLLLD..", ".....LLLLLLLDDD.", "....LLLLLLLDDDD.",
    "...MMMMMMMMDDDd.", "...MMMMMMMMDDd..", "...MMMMMMMMDd...", "...ddddddddd....",
    "................", "................", "................", "................" };
static const char *const GEM[16] = {
    "................", "................", "................", ".....dddddd.....",
    "....dLSLLmmd....", "...dLLLLmmmmd...", "..dMMMMMMMMMMd..", "...dLMMMMMMDd...",
    "....dLMMMMDd....", ".....dLMMDd.....", "......dLDd......", ".......dd.......",
    "................", "................", "................", "................" };
static const char *const LUMP16[16] = {
    "................", "................", "................", "......dd........",
    "....ddLmdd......", "...dLLmmmmdd....", "..dLmmmLmmmmd...", "..dmmmLLmmmmmd..",
    ".dmmmmmmmmLmmd..", ".dmmLmmmmmmmmmd.", "..dmmmmmLmmmmd..", "..ddmmmmmmmmd...",
    "....ddmmmmdd....", "......dddd......", "................", "................" };

static const uint8_t TOOL_MAT[5][3][3] = {
    { { 196, 158, 100 }, { 160, 122, 74 }, { 104, 76, 42 } },        /* wood */
    { { 156, 156, 160 }, { 112, 112, 116 }, { 62, 62, 66 } },        /* stone */
    { { 248, 248, 252 }, { 208, 208, 214 }, { 128, 128, 136 } },     /* iron */
    { { 222, 255, 252 }, { 96, 228, 220 }, { 28, 140, 142 } },       /* diamond */
    { { 255, 248, 160 }, { 244, 206, 52 }, { 170, 126, 14 } } };     /* gold */
#define TIERED(t) ((t)->tool == TOOL_PICK || (t)->tool == TOOL_AXE || (t)->tool == TOOL_SHOVEL || (t)->tool == TOOL_SWORD || (t)->tool == TOOL_HOE)
static int tool_mat(item_t it, const ItemInfo *t)
{
    if ((it >= I_GOLD_PICK && it <= I_GOLD_SWORD) || it == I_GOLD_HOE) return 4;
    return t->tier >= 1 && t->tier <= 4 ? t->tier - 1 : 0;
}

/* 1.6.4: a worn-out tool: the handle and a nub of its head, in the head's colour; anything else worn out (a bow,
 * shears, a rod, flint and steel, armour) its own picture, dimmed and cracked */
void classic_stub(item_t it, uint16_t out[256])
{
    const ItemInfo *t = item_info(it);
    int x, y;
    if (!t || it < I_STICK) { memset(out, 0, 256 * sizeof(uint16_t)); return; }
    if (TIERED(t)) {
        const uint8_t (*k)[3] = TOOL_MAT[tool_mat(it, t)];
        uint16_t h = px(150, 112, 66), H = px(92, 66, 34);
        memset(out, 0, 256 * sizeof(uint16_t));
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
            int u = x - y, w = x + y, dx = x - 10, dy = y - 5;
            if ((w == 15 || w == 16) && u >= -13 && u <= 3) out[y * 16 + x] = w == 15 ? h : H;
            if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1 && !(dx && dy && dx == -dy))
                out[y * 16 + x] = dx + dy < 0 ? px(k[0][0], k[0][1], k[0][2]) : dx + dy > 0 ? px(k[2][0], k[2][1], k[2][2]) : px(k[1][0], k[1][1], k[1][2]);
        }
        return;
    }
    classic_icon(it, out);
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        uint16_t *p = &out[y * 16 + x];
        int cx = 7 + ((y & 3) < 2 ? (y & 3) : 4 - (y & 3));   /* a crack zigzagging down the middle */
        if (!(*p & 0x8000)) continue;
        *p = (uint16_t)(0x8000 | (((*p >> 1) & 0x3DEF) + ((*p >> 2) & 0x1CE7)));   /* three quarters as bright */
        if (x == cx && y >= 2 && y <= 13) *p = px(20, 16, 14);
    }
}

void classic_icon(item_t it, uint16_t out[256])
{
    const ItemInfo *t = item_info(it);
    int x, y, shade = 1;
    memset(out, 0, 256 * sizeof(uint16_t));
    if (!t || it < I_STICK) return;
    if (dye_color(it) >= 0 && it != I_INK_SAC && it != I_LAPIS) { dye_icon(it, out); return; }   /* 0.8 */
    if (TIERED(t)) {
        tool_icon(t->tool, TOOL_MAT[tool_mat(it, t)], out);
        return;
    }
    if (t->tool == TOOL_ARMOR) {                          /* 0.7.1: a helmet, chestplate, leggings or boots, in the material's colour */
        static const uint8_t COL[5][3] = { { 160, 92, 50 }, { 150, 150, 156 }, { 220, 220, 226 }, { 246, 214, 60 }, { 110, 230, 226 } };
        int kind = (it - I_LEATHER_HELMET) / 4;
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
            int on = 0;
            switch (t->tier) {
            case 0: on = y >= 3 && y <= 10 && x >= 3 && x <= 12 && !(y >= 7 && x >= 5 && x <= 10) && !(y == 3 && (x == 3 || x == 12)); break;
            case 1: on = y >= 2 && y <= 13 && x >= 2 && x <= 13 && !(y <= 3 && x >= 6 && x <= 9) && !(y >= 8 && (x <= 3 || x >= 12)); break;
            case 2: on = y >= 2 && y <= 13 && x >= 3 && x <= 12 && !(y >= 5 && x >= 7 && x <= 8); break;
            default: on = y >= 8 && y <= 13 && ((x >= 2 && x <= 6) || (x >= 9 && x <= 13)) && !(y < 11 && (x == 2 || x == 13)); break;
            }
            if (!on) continue;
            if (kind == 1 && (x + y) % 2) out[y * 16 + x] = px(90, 90, 96);   /* chain links */
            else out[y * 16 + x] = tone(COL[kind][0], COL[kind][1], COL[kind][2], 0);
        }
        edge_shade(out);
        return;
    }
    switch (it) {                                       /* 0.9.6: pictures drawn from letters */
    case I_IRON_INGOT: case I_GOLD_INGOT: case I_BRICK: {
        uint16_t P[5];
        if (it == I_IRON_INGOT) { P[0] = px(255, 255, 255); P[1] = px(236, 236, 240); P[2] = px(196, 196, 202); P[3] = px(150, 150, 158); P[4] = px(96, 96, 104); }
        else if (it == I_GOLD_INGOT) { P[0] = px(255, 255, 220); P[1] = px(255, 236, 120); P[2] = px(240, 196, 40); P[3] = px(196, 146, 20); P[4] = px(130, 90, 10); }
        else { P[0] = px(226, 140, 110); P[1] = px(200, 106, 80); P[2] = px(166, 76, 56); P[3] = px(126, 54, 40); P[4] = px(88, 36, 26); }
        art(out, INGOT, "SLMDd", P);
        return;
    }
    case I_DIAMOND: {
        uint16_t P[6] = { px(250, 255, 255), px(180, 255, 250), px(100, 232, 224), px(70, 206, 200), px(40, 160, 160), px(20, 110, 116) };
        art(out, GEM, "SLMmDd", P);
        return;
    }
    case I_BIRCH_BOAT: case I_SPRUCE_BOAT: case I_JUNGLE_BOAT: case I_ACACIA_BOAT: case I_DARK_OAK_BOAT:
    case I_OAK_CHEST_BOAT: case I_BIRCH_CHEST_BOAT: case I_SPRUCE_CHEST_BOAT: case I_JUNGLE_CHEST_BOAT: case I_ACACIA_CHEST_BOAT:
    case I_DARK_OAK_CHEST_BOAT: {                       /* 1.5: the hull in its wood's colour, and a chest in it */
        static const uint8_t K[6][3] = { { 150, 112, 66 }, { 206, 188, 132 }, { 120, 86, 52 }, { 164, 114, 78 }, { 178, 96, 54 }, { 76, 52, 30 } };
        const uint8_t *k = K[BOAT_WOOD(it)];
        int x, y, chest = IS_CHEST_BOAT(it);
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
            uint16_t c = 0;
            if (y >= 6 && y <= 11 && x >= 1 + (y - 6) / 2 && x <= 14 - (y - 6) / 2)
                c = (y == 6 || x % 4 == 0) ? px(k[0] * 3 / 4, k[1] * 3 / 4, k[2] * 3 / 4) : px(k[0], k[1], k[2]);
            if (y == 7 && x >= 3 && x <= 12) c = px(k[0] / 2, k[1] / 2, k[2] / 2);
            if (chest && y >= 1 && y <= 6 && x >= 5 && x <= 10)
                c = y == 1 ? px(176, 124, 64) : (x == 7 || x == 8) && y == 3 ? px(200, 200, 206) : y == 3 ? px(90, 60, 30) : px(140, 96, 48);
            out[y * 16 + x] = c;
        }
        return;
    }
    case I_RAW_IRON: case I_RAW_GOLD: case I_RAW_COPPER: case I_NITRE: {   /* 1.3: rough lumps, and a crumbly white crust */
        static const uint8_t K[4][3][3] = { { { 236, 214, 196 }, { 196, 166, 140 }, { 120, 98, 84 } },
                                            { { 255, 230, 130 }, { 226, 170, 50 }, { 150, 100, 20 } },
                                            { { 236, 150, 110 }, { 184, 98, 64 }, { 90, 120, 96 } },
                                            { { 255, 255, 250 }, { 230, 226, 212 }, { 160, 156, 144 } } };
        int k = it == I_NITRE ? 3 : it - I_RAW_IRON;
        uint16_t P[3];
        P[0] = px(K[k][0][0], K[k][0][1], K[k][0][2]); P[1] = px(K[k][1][0], K[k][1][1], K[k][1][2]); P[2] = px(K[k][2][0], K[k][2][1], K[k][2][2]);
        art(out, LUMP16, "Lmd", P);
        for (y = 4; y < 14; y++) for (x = 1; x < 15; x++)       /* pits and glints */
            if (out[y * 16 + x] == P[1] && h16(x, y) % 7 == 0) out[y * 16 + x] = h16(y, x) & 1 ? P[0] : P[2];
        return;
    }
    case I_COPPER_INGOT: {
        uint16_t P[5] = { px(255, 214, 180), px(236, 156, 112), px(204, 110, 74), px(160, 76, 50), px(104, 48, 30) };
        art(out, INGOT, "SLMDd", P);
        return;
    }
    case I_EMERALD: {
        uint16_t P[6] = { px(230, 255, 236), px(150, 250, 180), px(60, 214, 110), px(40, 184, 90), px(20, 130, 60), px(10, 86, 40) };
        art(out, GEM, "SLMmDd", P);
        return;
    }
    case I_AMETHYST_SHARD: {                            /* a long crystal, lit along one side */
        static const char *const SHARD[16] = {
            "................", "..........dd....", ".........dLmd...", "........dLmmd...",
            ".......dLmmd....", "......dLmmd.....", ".....dLmmd......", "....dLmmMd......",
            "...dLmmMd.......", "...dSmMd........", "..dLmMd.........", "..dmMd..........",
            "..dMd...........", "...d............", "................", "................" };
        uint16_t P[5] = { px(255, 240, 255), px(222, 180, 255), px(170, 116, 226), px(120, 72, 180), px(70, 36, 110) };
        art(out, SHARD, "SLmMd", P);
        return;
    }
    case I_SPYGLASS: {                                  /* a copper tube with a purple lens at its wide end */
        static const char *const SPY[16] = {
            "................", "...........aaa..", "..........aLLa..", ".........cLLMa..",
            "........cLMMa...", ".......cLMMc....", "......cLMMc.....", ".....cLMDc......",
            "....cLMDc.......", "...cLMDc........", "..cLMDc.........", "..cMDc..........",
            "..cDc...........", "...c............", "................", "................" };
        uint16_t P[5] = { px(170, 116, 226), px(244, 180, 140), px(204, 110, 74), px(150, 70, 44), px(96, 44, 26) };
        art(out, SPY, "aLMDc", P);
        return;
    }
    case I_COAL: case I_CHARCOAL: {                     /* coal: grey glints on black; charcoal: brown, with the wood's grain */
        uint16_t P[3];
        if (it == I_COAL) { P[0] = px(110, 110, 120); P[1] = px(44, 44, 48); P[2] = px(16, 16, 18); }
        else { P[0] = px(126, 98, 70); P[1] = px(62, 46, 34); P[2] = px(28, 20, 16); }
        art(out, LUMP16, "Lmd", P);
        if (it == I_CHARCOAL)
            for (y = 4; y < 14; y += 2) for (x = 1; x < 15; x++)
                if (out[y * 16 + x] == P[1] && (x + y) % 5) out[y * 16 + x] = px(46, 34, 26);
        return;
    }
    default: break;
    }
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        uint16_t c = 0;
        int d = x + y;                                     /* corner to corner */
        switch (it) {
        case I_STICK:
            if (d == 15 && x >= 3 && x <= 12) c = px(150, 112, 66);
            if (d == 16 && x >= 4 && x <= 12) c = px(92, 66, 34);
            shade = 0;
            break;
        case I_BUCKET: case I_WATER_BUCKET: case I_LAVA_BUCKET: case I_MILK_BUCKET:
            if (y >= 4 && y <= 13 && x >= 3 + (y - 4) / 4 && x <= 12 - (y - 4) / 4) {
                int l = 3 + (y - 4) / 4, r = 12 - (y - 4) / 4;
                if (y == 4 && x > l && x < r) c = it == I_BUCKET ? px(60, 60, 64) : it == I_WATER_BUCKET ? (x < 7 ? px(90, 140, 236) : px(52, 100, 220))
                                                 : it == I_MILK_BUCKET ? px(250, 250, 250) : (x % 3 ? px(240, 110, 20) : px(255, 200, 60));
                else if (y == 5 && x > l && x < r && it != I_BUCKET) c = it == I_WATER_BUCKET ? px(40, 80, 190) : it == I_MILK_BUCKET ? px(220, 220, 226) : px(200, 70, 10);
                else c = (y == 4 || y == 13 || x == r) ? px(110, 110, 116) : x == l + 1 ? px(236, 236, 240) : x == l ? px(150, 150, 156) : px(196, 196, 202);
            }
            if ((y == 2 || y == 3) && (x == 3 || x == 12)) c = px(130, 130, 136);  /* the handle */
            if (y == 1 && x >= 4 && x <= 11) c = px(150, 150, 156);
            shade = 0;
            break;
        case I_VENISON: case I_COOKED_VENISON:            /* 1.7.6: a lean dark cut, no fat */
            if ((x - 8) * (x - 8) * 3 + (y - 7) * (y - 7) * 2 < 90 - y * 2)
                c = it == I_VENISON ? ((x * 5 + y) % 9 ? px(176, 60, 60) : px(140, 40, 44)) : ((x * 5 + y) % 9 ? px(122, 70, 40) : px(92, 50, 26));
            if (c && y >= 12) c = it == I_VENISON ? px(150, 48, 50) : px(100, 56, 30);
            break;
        case I_FANG:                                      /* 1.8.3: a long white tooth, curved, darker at its root */
            if (x >= 6 + (14 - y) / 5 && x <= 9 + (14 - y) / 5 - (y < 6 ? 1 : 0) && y >= 2 && y <= 14 && !(y < 4 && x > 7 + (14 - y) / 5))
                c = y > 11 ? px(200, 186, 160) : x == 6 + (14 - y) / 5 ? px(210, 210, 204) : px(244, 242, 234);
            break;
        case I_GOLD_NUGGET:                               /* 1.8.3: a small rough lump of gold */
            if ((x - 8) * (x - 8) + (y - 9) * (y - 9) * 2 < 14 + (int)(h16(x, y) % 6))
                c = (x + y) % 5 == 0 ? px(255, 246, 160) : y > 9 ? px(200, 150, 30) : px(240, 200, 60);
            break;
        case I_SPOILED_MEAT:                              /* 1.8.3: a grey-green cut of meat, gone off */
            if ((x - 8) * (x - 8) * 3 + (y - 8) * (y - 8) * 2 < 96 - y * 2)
                c = h16(x, y) % 7 == 0 ? px(84, 110, 60) : (x * 3 + y) % 8 ? px(140, 100, 86) : px(110, 120, 80);
            if (c && y >= 12) c = px(112, 82, 70);
            break;
        case I_POWDER_SNOW_BUCKET:                         /* 1.7.6: a bucket heaped with snow */
            if (y >= 6 && y <= 14 && x >= 3 + (y - 6) / 4 && x <= 12 - (y - 6) / 4) c = (x == 3 + (y - 6) / 4 || x == 12 - (y - 6) / 4 || y == 14) ? px(110, 110, 116) : px(170, 170, 178);
            if (y >= 3 && y <= 6 && (x - 8) * (x - 8) + (y - 6) * (y - 6) * 3 < 24) c = h16(x, y) % 5 ? px(244, 248, 252) : px(214, 224, 238);
            if (y == 6 && x >= 3 && x <= 12) c = px(232, 238, 246);
            break;
        case I_PORKCHOP: case I_COOKED_PORKCHOP:          /* a chop with a strip of fat along one side */
            if ((x - 8) * (x - 8) * 2 + (y - 8) * (y - 8) * 3 < 80 + x * 2)
                c = (x + y > 19) ? px(240, 230, 210) : it == I_PORKCHOP ? px(232, 130, 130) : px(150, 90, 50);
            if (c && it == I_PORKCHOP && (x * 3 + y) % 7 == 0 && x + y <= 19) c = px(200, 90, 96);
            if (c && it == I_COOKED_PORKCHOP && (x * 3 + y) % 7 == 0 && x + y <= 19) c = px(110, 62, 30);
            break;
        case I_LEATHER:
            if (x >= 3 && x <= 12 && y >= 3 && y <= 12 && !((x == 3 || x == 12) && (y == 3 || y == 12)) && !(x == 3 && y == 8) && !(y == 12 && x == 7))
                c = (h16(x, y) % 7 == 0) ? px(130, 72, 38) : (h16(y, x) % 9 == 0) ? px(184, 112, 66) : px(160, 92, 50);
            break;
        case I_FEATHER: {
            int sx = x + y - 15;                           /* along the shaft, corner to corner */
            if (d == 15 && x >= 3 && x <= 12) c = px(190, 190, 186);
            else if (x >= 5 && x <= 12 && sx >= -3 && sx <= 3 && x - y > -9) c = sx < 0 ? px(250, 250, 246) : px(222, 222, 216);
            shade = 0;
        } break;
        case I_STRING:
            if (y == 8 + (x % 4 == 1 ? 1 : x % 4 == 3 ? -1 : 0) && x >= 2 && x <= 13) c = px(236, 236, 236);
            if (y == 9 + (x % 4 == 1 ? 1 : x % 4 == 3 ? -1 : 0) && x >= 2 && x <= 13 && x % 2 == 0) c = px(176, 176, 180);
            shade = 0;
            break;
        case I_BONE:
            if (d == 15 || d == 16) c = (x >= 3 && x <= 12) ? (d == 15 ? px(240, 236, 220) : px(200, 196, 176)) : 0;
            if ((x == 3 || x == 4) && (y == 10 || y == 13 || y == 11 || y == 12) && x + y >= 13) c = px(232, 228, 208);
            if ((x == 11 || x == 12) && (y == 2 || y == 3 || y == 4 || y == 5) && x + y <= 17) c = px(232, 228, 208);
            break;
        case I_ARROW:
            if (d == 15 && x >= 3 && x <= 11) c = px(150, 112, 66);
            if (x >= 11 && y <= 4 && x + y >= 14 && x + y <= 16) c = x + y == 16 ? px(110, 110, 116) : px(200, 200, 206);   /* the flint tip */
            if (x <= 4 && y >= 11 && (x + y == 14 || x + y == 17 || x + y == 15)) c = x + y == 17 ? px(200, 200, 200) : px(244, 244, 244);   /* feathers */
            shade = 0;
            break;
        case I_GUNPOWDER:
            if ((x - 8) * (x - 8) + (y - 10) * (y - 10) * 2 < 36 && y >= 6) c = (h16(x, y) % 4) ? (y >= 12 ? px(48, 48, 50) : px(70, 70, 72)) : px(120, 120, 124);
            shade = 0;
            break;
        case I_BOW: {
            int r2 = (x - 2) * (x - 2) + (y - 2) * (y - 2);
            if (r2 >= 100 && r2 <= 132 && x >= 2 && y >= 2) c = r2 >= 118 ? px(110, 72, 36) : px(160, 116, 64);   /* the curved wood */
            if (d == 14 && x >= 3 && x <= 11) c = px(220, 220, 220);   /* the string */
            shade = 0;
        } break;
        case I_FLINT:
            if (y >= 4 && y <= 12 && x >= 5 + (12 - y) / 3 && x <= 11 - (y - 4) / 4) c = (x + y) % 3 ? px(54, 54, 58) : px(104, 104, 110);
            break;
        case I_SHEARS:                                     /* two blades crossing, with round grips */
            if ((d == 15 || d == 16) && x >= 7 && x <= 13) c = d == 15 ? px(232, 232, 236) : px(160, 160, 166);
            if ((x == y + 1 || x == y + 2) && x >= 7 && x <= 13) c = x == y + 1 ? px(210, 210, 216) : px(150, 150, 156);
            if ((x - 4) * (x - 4) + (y - 4) * (y - 4) <= 5 && (x - 4) * (x - 4) + (y - 4) * (y - 4) >= 2) c = px(150, 40, 36);
            if ((x - 4) * (x - 4) + (y - 11) * (y - 11) <= 5 && (x - 4) * (x - 4) + (y - 11) * (y - 11) >= 2) c = px(150, 40, 36);
            shade = 0;
            break;
        case I_EGG:
            if ((x - 8) * (x - 8) * 4 + (y - 9) * (y - 9) * 3 < 110 - y * 2) c = (x < 7 && y < 8) ? px(255, 248, 230) : px(236, 220, 190);
            if (c && h16(x, y) % 9 == 0) c = px(214, 190, 150);
            break;
        case I_BOAT:                                       /* 0.9: a wooden hull from the side */
            if (y >= 6 && y <= 11 && x >= 1 + (y - 6) / 2 && x <= 14 - (y - 6) / 2) c = (y == 6 || x % 4 == 0) ? px(110, 80, 44) : px(150, 112, 66);
            if (y == 7 && x >= 3 && x <= 12) c = px(80, 56, 30);
            break;
        case I_MINECART: case I_STORAGE_MINECART: case I_POWERED_MINECART:   /* 0.9: an iron tub on wheels, and what it carries */
            if (y >= 7 && y <= 12 && x >= 1 && x <= 14) c = (y == 7 || x == 1 || x == 14) ? px(176, 176, 182) : (y == 10 ? px(96, 96, 102) : px(124, 124, 130));
            if (y == 13 && (x == 3 || x == 4 || x == 11 || x == 12)) c = px(46, 46, 50);
            if (it == I_STORAGE_MINECART && y >= 2 && y <= 6 && x >= 3 && x <= 12)
                c = y == 2 ? px(176, 124, 64) : (x == 7 || x == 8) && y == 4 ? px(200, 200, 206) : y == 4 ? px(90, 60, 30) : px(140, 96, 48);
            if (it == I_POWERED_MINECART && y >= 2 && y <= 6 && x >= 3 && x <= 12)
                c = x >= 6 && x <= 9 && y >= 4 ? px(36, 36, 38) : px(120, 120, 124);
            break;
        case I_SADDLE:                                     /* the seat, its flaps and a buckle */
            if (y >= 4 && y <= 8 && x >= 3 && x <= 12) c = y == 4 ? px(170, 100, 54) : px(130, 70, 36);
            if (y >= 9 && y <= 13 && (x == 4 || x == 5 || x == 10 || x == 11)) c = px(110, 60, 30);
            if (y == 12 && (x == 4 || x == 11)) c = px(200, 200, 206);
            break;
        case I_REDSTONE:                                   /* a little heap of red dust */
        case I_GLOWSTONE_DUST:
            if ((x - 8) * (x - 8) + (y - 10) * (y - 10) * 3 < 40 && y >= 6 && (h16(x, y) % 4))
                c = it == I_REDSTONE ? ((x + y) % 3 ? (y >= 12 ? px(140, 12, 10) : px(190, 20, 16)) : px(250, 70, 60))
                                     : ((x + y) % 3 ? (y >= 12 ? px(186, 140, 60) : px(220, 180, 90)) : px(255, 236, 160));
            shade = 0;
            break;
        case I_FLINT_STEEL:                                /* a steel ring and a flint */
            if ((x - 6) * (x - 6) + (y - 7) * (y - 7) < 20 && (x - 6) * (x - 6) + (y - 7) * (y - 7) > 7) c = x + y < 13 ? px(230, 230, 236) : px(170, 170, 176);
            if (x >= 9 && x <= 13 && y >= 8 && y <= 13 && x + y >= 19) c = (x + y) % 3 ? px(60, 60, 66) : px(110, 110, 116);
            shade = 0;
            break;
        case I_SLIMEBALL:
            if ((x - 8) * (x - 8) + (y - 8) * (y - 8) < 22) c = (x < 7 && y < 7) ? px(170, 240, 150) : px(100, 200, 80);
            if (c && x == 6 && y == 6) c = px(230, 255, 220);
            break;
        case I_INK_SAC:
            if ((x - 8) * (x - 8) + (y - 9) * (y - 9) < 24 || (x >= 7 && x <= 9 && y >= 2 && y <= 5)) c = (x < 7 && y < 8) ? px(60, 60, 80) : px(24, 24, 34);
            break;
        /* 0.7.1 */
        case I_PAPER:
            if (x >= 3 && x <= 12 && y >= 2 && y <= 13 && x - 3 + y - 2 > 1) c = (y % 3 == 1 && x > 4 && x < 11) ? px(200, 200, 196) : px(244, 244, 236);
            break;
        case I_SUGAR:
            if ((x - 8) * (x - 8) + (y - 10) * (y - 10) * 3 < 40 && y >= 6 && (h16(x, y) % 4)) c = (x + y) % 3 ? (y >= 12 ? px(200, 200, 210) : px(230, 230, 236)) : px(255, 255, 255);
            shade = 0;
            break;
        case I_BOWL: case I_MUSHROOM_STEW:
            if (y >= 7 && y <= 12 && x >= 2 + (y - 7) / 2 && x <= 13 - (y - 7) / 2) c = (y == 7) ? px(110, 76, 40) : px(150, 104, 56);
            if (it == I_MUSHROOM_STEW && y == 7 && x >= 3 && x <= 12) c = (x % 3) ? px(170, 110, 70) : px(200, 60, 50);
            break;
        case I_CLAY_BALL: case I_SNOWBALL:
            if ((x - 8) * (x - 8) + (y - 8) * (y - 8) < (it == I_SNOWBALL ? 26 : 20))
                c = it == I_SNOWBALL ? ((x < 7 && y < 7) ? px(255, 255, 255) : px(222, 232, 244)) : ((x < 7 && y < 7) ? px(190, 196, 208) : px(150, 156, 170));
            break;
        case I_LAPIS: {
            int dx = x < 8 ? 7 - x : x - 8;
            if (y >= 3 && y <= 12 && dx <= 5 - (y < 6 ? 6 - y : y > 9 ? y - 9 : 0)) c = (h16(x, y) % 3) ? px(40, 70, 190) : px(110, 150, 240);
            if (c && h16(y, x) % 13 == 0) c = px(226, 196, 80);
        } break;
        /* 0.8: farming and food */
        case I_SEEDS:                                      /* a scatter of small seeds */
            if ((h16(x, y) % 5) == 0 && x >= 3 && x <= 12 && y >= 4 && y <= 13 && (x - 8) * (x - 8) + (y - 9) * (y - 9) < 26)
                c = (x + y) % 2 ? px(70, 150, 50) : (x < 8 ? px(170, 190, 90) : px(130, 160, 64));
            shade = 0;
            break;
        case I_WHEAT: {                                    /* a sheaf: stalks tied in the middle, heads at the top */
            int sx = x - 8 + (y < 8 ? (y - 8) * (x - 8) / 8 : (8 - y) * (x - 8) / 10);
            if (y >= 2 && y <= 14 && sx >= -3 && sx <= 3 && (x + (y < 6)) % 2 == 0) c = y < 6 ? px(170, 130, 40) : px(214, 186, 80);
            if (y == 9 && x >= 6 && x <= 10) c = px(120, 90, 40);   /* the band */
            shade = 0;
        } break;
        case I_BREAD:                                      /* a long loaf with cuts across its crust */
            if ((x - 8) * (x - 8) + (y - 9) * (y - 9) * 4 < 52) {
                c = y < 9 ? px(196, 132, 60) : px(150, 92, 36);
                if (y <= 8 && (x + y) % 4 == 0 && x > 3 && x < 13) c = px(236, 196, 120);
            }
            break;
        case I_GOLDEN_APPLE:
        case I_APPLE:
            if ((x - 8) * (x - 8) + (y - 9) * (y - 9) < 30) {
                if (it == I_APPLE) c = (x < 7 && y < 8) ? px(240, 90, 80) : px(200, 30, 30);
                else c = (x < 7 && y < 8) ? px(255, 246, 170) : (h16(x, y) % 5 ? px(236, 196, 50) : px(255, 230, 110));
                if (x == 6 && y == 6) c = px(255, 255, 240);
            }
            if (x == 8 && y >= 1 && y <= 4) c = px(90, 60, 30);
            if (y == 2 && (x == 9 || x == 10)) c = px(60, 150, 50);
            break;
        case I_BOOK:                                       /* 0.8: a red cover over the pages' edge */
            if (x >= 3 && x <= 12 && y >= 2 && y <= 13) {
                c = (x + y) % 9 ? px(150, 40, 36) : px(120, 30, 28);
                if (y >= 11 && x >= 4) c = (x % 2) ? px(238, 234, 220) : px(210, 206, 190);
                if (x == 3 || y == 2) c = px(110, 26, 24);
                if (y == 6 && x >= 6 && x <= 10) c = px(230, 200, 80);   /* a gold band on the cover */
            }
            break;
        case I_SWEET_BERRIES: {                            /* 1.7.4: a few red berries on a twig */
            static const int8_t B[5][2] = { { 5, 9 }, { 9, 8 }, { 7, 11 }, { 11, 11 }, { 8, 5 } };
            int k2;
            for (k2 = 0; k2 < 5; k2++) {
                int r2 = (x - B[k2][0]) * (x - B[k2][0]) + (y - B[k2][1]) * (y - B[k2][1]);
                if (r2 <= 3) c = r2 == 0 && k2 & 1 ? px(250, 140, 140) : r2 >= 2 ? px(150, 16, 28) : px(206, 30, 44);
            }
            if (!c && ((x == 8 && y >= 2 && y <= 4) || (y == 2 && (x == 9 || x == 10)))) c = px(70, 110, 40);
        } break;
        case I_COOKIE: {                                   /* 0.9: a round biscuit with chocolate chips */
            int r2 = (x - 8) * (x - 8) + (y - 8) * (y - 8);
            if (r2 < 34) c = r2 > 22 ? px(168, 108, 50) : px(206, 146, 76);
            if (r2 < 30 && h16(x / 2, y / 2) % 4 == 0 && (x + y) % 2 == 0) c = px(76, 44, 22);
        } break;
        /* 0.8: fishing, compass, clock and map */
        case I_FISHING_ROD:                                /* the rod corner to corner, its line hanging from the tip */
            if ((d == 15 || d == 16) && x >= 2 && x <= 12) c = d == 15 ? px(150, 112, 66) : px(92, 66, 34);
            if (x == 13 && y >= 3 && y <= 11) c = px(210, 210, 210);
            if (x == 13 && y == 12) c = px(150, 150, 156);   /* the hook */
            if (x == 12 && y == 13) c = px(150, 150, 156);
            shade = 0;
            break;
        case I_RAW_FISH: case I_COOKED_FISH: {             /* a fish lying across, tail to the left */
            int body = (x - 9) * (x - 9) + (y - 8) * (y - 8) * 3 < 26 && x >= 5;
            int tail = x >= 1 && x <= 4 && (y - 8 <= 4 - x && 8 - y <= 4 - x);
            if (body || tail) c = it == I_RAW_FISH ? ((y < 8 && body) ? px(120, 160, 190) : px(80, 120, 150)) : ((y < 8 && body) ? px(200, 140, 80) : px(150, 96, 50));
            if (body && y >= 9 && it == I_RAW_FISH) c = px(220, 220, 210);   /* a pale belly */
            if (x == 11 && y == 7) c = px(20, 20, 24);     /* the eye */
        } break;
        case I_COMPASS: case I_CLOCK: {                    /* a round case with a face; the needle or the hand */
            int r2 = (x - 8) * (x - 8) + (y - 8) * (y - 8);
            if (r2 < 42) c = it == I_COMPASS ? px(150, 150, 156) : px(220, 180, 40);
            if (r2 < 26) c = it == I_COMPASS ? px(220, 220, 212) : px(250, 240, 200);
            if (it == I_COMPASS && x == 8 && y >= 4 && y <= 7) c = px(210, 30, 30);
            if (it == I_COMPASS && x == 8 && y >= 8 && y <= 11) c = px(80, 80, 90);
            if (it == I_CLOCK && r2 < 26 && y >= 9) c = px(30, 40, 90);    /* the night half */
            if (it == I_CLOCK && x == 8 && y >= 4 && y <= 8) c = px(60, 60, 64);
        } break;
        case I_MAP:                                        /* a sheet with a bit of land and water on it */
            if (x >= 2 && x <= 13 && y >= 2 && y <= 13) {
                c = px(236, 226, 190);
                if (x >= 4 && x <= 11 && y >= 4 && y <= 11) c = (h16(x / 2, y / 2) % 3) ? px(110, 160, 70) : px(70, 110, 200);
                if (x == 2 || x == 13 || y == 2 || y == 13) c = px(190, 170, 120);
            }
            break;
        case I_DISC_13: case I_DISC_CAT: {                 /* 0.9: a black disc with grooves and a coloured label */
            int r2 = (x * 2 - 15) * (x * 2 - 15) + (y * 2 - 15) * (y * 2 - 15);
            if (r2 < 200) c = (r2 / 24) % 2 ? px(30, 30, 34) : px(54, 54, 60);
            if (r2 < 200 && x + y < 11 && x + y > 7) c = px(110, 110, 120);   /* a shine across the grooves */
            if (r2 < 40) c = it == I_DISC_13 ? px(236, 220, 90) : px(110, 200, 70);
            if (r2 < 4) c = px(20, 20, 22);                /* the hole */
            shade = 0;
        } break;
        default: break;
        }
        out[y * 16 + x] = c;
    }
    if (shade) edge_shade(out);
}

/* ---- the sun and the moon, and the digging cracks (app/app.c and app/fx.c as they stood at 1.9) ---- */
static uint32_t sky_h(uint32_t a)
{
    a ^= a >> 16; a *= 0x7FEB352Du; a ^= a >> 15; a *= 0x846CA68Bu; a ^= a >> 16;
    return a;
}
void classic_sky(int moon, uint16_t px[256])
{
    int x, y;
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        int ex = x < 8 ? 7 - x : x - 8, ey = y < 8 ? 7 - y : y - 8, rim = ex > ey ? ex : ey, r, g, b;
        uint32_t h = sky_h((uint32_t)(moon * 256 + y * 16 + x) + 0x5C0D0000u);
        if (!moon) {                                    /* a hot white middle, yellow toward its square edge */
            static const uint8_t R[8][3] = { { 255, 255, 236 }, { 255, 254, 226 }, { 255, 250, 210 }, { 255, 244, 186 },
                                             { 255, 236, 160 }, { 255, 224, 128 }, { 254, 208, 98 }, { 246, 186, 72 } };
            r = R[rim][0]; g = R[rim][1]; b = R[rim][2];
            if (rim >= 3 && rim <= 5 && (h & 7) == 0) { g = g + 12 > 255 ? 255 : g + 12; b = b + 20 > 255 ? 255 : b + 20; }
        } else {                                        /* pale grey, darker seas and a few pits, a dim edge */
            int sea = ((x - 5) * (x - 5) + (y - 6) * (y - 6) < 9) || ((x - 10) * (x - 10) + (y - 10) * (y - 10) < 6)
                   || ((x - 11) * (x - 11) + (y - 4) * (y - 4) < 3);
            int v = rim == 7 ? 168 : sea ? 172 : 214;
            if ((h & 15) == 0 && rim < 7) v -= 26;
            else if ((h & 15) == 1 && !sea) v += 14;
            r = v; g = v + 2; b = v + 14 > 255 ? 255 : v + 14;
        }
        px[y * 16 + x] = (uint16_t)(0x8000 | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3));
    }
}

/* the crack: lines grown from near the middle by a few branching walks, each texel numbered as it is reached, so each
 * stage shows the first part of the same pattern; a light chip sits by some of them. Made in code, our own */
static uint8_t crack_order[256];
static int crack_total;
static const uint32_t crack_seed = 0x66B3EC6Au;          /* picked by eye: it reaches every edge */
static void crack_make(void)
{
    enum { WALKS = 16 };
    static const int8_t DX[8] = { 1, 1, 0, -1, -1, -1, 0, 1 }, DY[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
    int x[WALKS], y[WALKS], dir[WALKS], main_dir[WALKS], left[WALKS], alive = 0, i, step, ord = 0;
    uint32_t h = crack_seed;
#define CR() (h ^= h << 13, h ^= h >> 17, h ^= h << 5, h)
    memset(crack_order, 255, sizeof(crack_order));
    for (i = 0; i < 6; i++) {                        /* six arms out from near the middle, spread round */
        x[i] = 7 + (int)(CR() % 2); y[i] = 7 + (int)(CR() % 2);
        main_dir[i] = dir[i] = (i * 4 / 3 + (int)(CR() % 3) + 7) & 7;
        left[i] = 7 + (int)(CR() % 4);
        alive++;
    }
    crack_order[y[0] * 16 + x[0]] = (uint8_t)ord++;
    for (step = 0; step < 24 && ord < 240; step++) {
        for (i = 0; i < alive && ord < 240; i++) {
            int nx, ny, t;
            if (left[i] <= 0) continue;
            t = (int)(CR() % 5);                     /* wander one turn either side of the arm's way, never back */
            if (t == 0) dir[i] = (main_dir[i] + 1) & 7;
            else if (t == 1) dir[i] = (main_dir[i] + 7) & 7;
            else if (t == 2) dir[i] = main_dir[i];
            nx = x[i] + DX[dir[i]]; ny = y[i] + DY[dir[i]];
            if (nx < 0 || nx > 15 || ny < 0 || ny > 15) { left[i] = 0; continue; }
            x[i] = nx; y[i] = ny; left[i]--;
            if (crack_order[ny * 16 + nx] != 255 && step > 3) { left[i] = 0; continue; }   /* it met another: stop */
            crack_order[ny * 16 + nx] = (uint8_t)ord++;
            if (alive < WALKS && left[i] > 1 && step > 1 && CR() % 4 == 0) {   /* a side branch, off at an angle */
                x[alive] = nx; y[alive] = ny;
                main_dir[alive] = dir[alive] = (main_dir[i] + (CR() % 2 ? 1 : 7)) & 7;
                left[alive] = 2 + (int)(CR() % 4);
                alive++;
            }
        }
    }
#undef CR
    crack_total = ord;
}

void classic_crack(int stage, uint16_t px[256])
{
    int i, show;
    if (!crack_total) crack_make();
    if (stage < 0) stage = 0;
    if (stage >= CRACK_STAGES) stage = CRACK_STAGES - 1;
    show = crack_total * (stage + 1) / CRACK_STAGES;
    for (i = 0; i < 256; i++) px[i] = 0;
    for (i = 0; i < 256; i++) {
        int x = i & 15, y = i >> 4;
        if (crack_order[i] >= show) continue;
        px[i] = COL(3, 2, 2);
        /* a chip of light just below and right of some of a line's texels, where nothing else is */
        if (x < 15 && y < 15 && crack_order[i + 17] >= show && crack_order[i + 1] >= show && crack_order[i + 16] >= show
            && !(crack_order[i] % 4))
            px[i + 17] = COL(25, 25, 24);
    }
}
