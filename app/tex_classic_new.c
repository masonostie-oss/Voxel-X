/* 1.9.8: Classic's drawings of what 1.9 didn't have: the new gear, ores and gems, in the old style, so the look stays whole.
 * Nothing here is frozen: tex_classic.c is. Drawing only. SPDX-License-Identifier: MIT */
#include "pack.h"
#include <string.h>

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
static uint16_t px(int r, int g, int b) { return rgb(r, g, b); }
static unsigned h16(int x, int y) { unsigned h = (unsigned)(x * 73 + y * 151) * 2654435761u; return h >> 24; }

/* the two new ores, as dots in shale */
static const int8_t ORE_AT[2][6][3] = {
    { { 2, 2, 4 }, { 11, 1, 4 }, { 7, 6, 3 }, { 1, 10, 4 }, { 12, 11, 4 }, { 0, 0, 9 } },
    { { 0, 1, 2 }, { 8, 1, 1 }, { 11, 6, 0 }, { 3, 7, 1 }, { 9, 12, 2 }, { 0, 12, 3 } } };
static const uint8_t ORE_COL[2][3][3] = {
    { { 255, 130, 150 }, { 224, 26, 66 }, { 130, 4, 34 } }, { { 214, 226, 240 }, { 140, 156, 180 }, { 44, 52, 74 } } };
static const uint16_t LUMP[5] = { 0x6F6, 0x673, 0xE72, 0x073, 0x272 };
static void ore(int o, uint16_t out[256])
{
    int t = T_RUBY_ORE + o;
    uint8_t m[256];
    int i, x, y;
    classic_tex(T_SHALE, out);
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
        if (!m[y * 16 + x]) c = (up || lf) ? retone(out[y * 16 + x], -22) : out[y * 16 + x];   /* the lump's shadow */
        else if (!up || !lf) c = (!dn || !rt) ? tonek(k[1], 0) : speck(t, x, y, k[0][0], k[0][1], k[0][2], 4);
        else if (!dn || !rt) c = tonek(k[2], 0);
        else c = speck(t, x, y, k[1][0], k[1][1], k[1][2], 6);
        if (o == 0 && m[y * 16 + x] && up && lf && dn && rt) c = rgb(255, 214, 222);   /* a sparkle */
        out[y * 16 + x] = c;
    }
}

static void art(uint16_t out[256], const char *const rows[16], const char *keys, const uint16_t *pal)
{
    int x, y;
    for (y = 0; y < 16; y++) for (x = 0; x < 16 && rows[y][x]; x++) {
        const char *k = strchr(keys, rows[y][x]);
        if (rows[y][x] != '.' && k) out[y * 16 + x] = pal[k - keys];
    }
}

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
        case TOOL_SAW: {                                                  /* 1.9.8: a broad blade off the handle, its teeth along the lower edge */
            static const char *const SAW[16] = {
                "................", "............hh..", "...........hHh..", "..........hH.h..", ".........LhHhh..", "........LMMhH...",
                ".......LMMMMD...", "......LMMMMD....", ".....LMMMMDd....", "....LMMMMD.D....", "...LMMMMDd......", "..LMMMMD.D......",
                "..MMMMDd........", "..DMMD.D........", "...Dd...........", "................" };
            char ch = SAW[x][y];                         /* turned so the grip is at the lower left, in the hand */
            c = ch == 'L' ? L : ch == 'M' ? M : ch == 'D' || ch == 'd' ? D : ch == 'h' ? h : ch == 'H' ? H : 0;
        } break;
        case TOOL_SHOVEL: {                                               /* a rounded spade at the end */
            int a = 2 * w - 31, lim = 7 - (u > 10 ? 2 * (u - 10) : 0);
            if (u >= 5 && u <= 13 && (a < 0 ? -a : a) <= lim) c = w <= 13 ? L : w >= 18 ? D : M;
            if (u == 5 && c != 0 && (w < 14 || w > 17)) c = D;
        } break;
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

static const uint8_t TOOL_MAT[5][3][3] = {               /* by TIER_* - 1. 1.9.8: plain recolours for now, their own drawings come with the art */
    { { 196, 158, 100 }, { 160, 122, 74 }, { 104, 76, 42 } },        /* wood */
    { { 255, 196, 150 }, { 212, 120, 78 }, { 128, 62, 38 } },        /* copper */
    { { 248, 248, 252 }, { 208, 208, 214 }, { 128, 128, 136 } },     /* iron */
    { { 176, 192, 220 }, { 104, 120, 150 }, { 44, 52, 74 } },        /* tungsten */
    { { 222, 255, 252 }, { 96, 228, 220 }, { 28, 140, 142 } } };     /* diamond */
static void armor(item_t it, uint16_t out[256])
{
    const ItemInfo *t = item_info(it);
    int x, y, crown = it == I_GOLD_CROWN, wood = it >= I_WOOD_HELMET && it <= I_WOOD_BOOTS;
    uint8_t c[3];
    memset(out, 0, 256 * sizeof(uint16_t));
    armor_rgb(it, 0, c);
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        int on = 0;
        if (crown) {                                    /* four points on a band, a red stone in the middle */
            on = x >= 2 && x <= 13 && y >= 4 && y <= 12 && (y >= 8 || (x - 2) % 4 == 0 || ((x - 2) % 4 == 3 && x > 2) || (y >= 6 && (x - 2) % 4 != 1 + (y & 1)));
            if (on) out[y * 16 + x] = (y == 9 || y == 10) && (x == 7 || x == 8) ? px(214, 40, 60) : tone(c[0], c[1], c[2], 0);
            continue;
        }
        switch (t->tier) {
        case 0: on = y >= 3 && y <= 10 && x >= 3 && x <= 12 && !(y >= 7 && x >= 5 && x <= 10) && !(y == 3 && (x == 3 || x == 12)); break;
        case 1: on = y >= 2 && y <= 13 && x >= 2 && x <= 13 && !(y <= 3 && x >= 6 && x <= 9) && !(y >= 8 && (x <= 3 || x >= 12)); break;
        case 2: on = y >= 2 && y <= 13 && x >= 3 && x <= 12 && !(y >= 5 && x >= 7 && x <= 8); break;
        default: on = y >= 8 && y <= 13 && ((x >= 2 && x <= 6) || (x >= 9 && x <= 13)) && !(y < 11 && (x == 2 || x == 13)); break;
        }
        if (!on) continue;
        if (wood && x % 4 == 3) out[y * 16 + x] = px(104, 76, 42);   /* plates strung side by side */
        else out[y * 16 + x] = tone(c[0], c[1], c[2], 0);
    }
    edge_shade(out);
}

/* 0 if it's nothing new */
int classic_new(int pic, uint16_t out[256])
{
    item_t it = (item_t)(I_STICK + pic - PIC_ITEM);
    const ItemInfo *t;
    int x, y;
    if (pic == T_RUBY_ORE || pic == T_TUNGSTEN_ORE) { ore(pic - T_RUBY_ORE, out); return 1; }
    if (pic < PIC_ITEM || pic >= PIC_SUN || classic_has(pic) || !(t = item_info(it))) return 0;
    memset(out, 0, 256 * sizeof(uint16_t));
    if (t->tool == TOOL_ARMOR) { armor(it, out); return 1; }
    if (t->tool >= TOOL_PICK && t->tool <= TOOL_SWORD) { tool_icon(t->tool, TOOL_MAT[t->tier >= 1 && t->tier <= 5 ? t->tier - 1 : 0], out); return 1; }
    if (it == I_RUBY) {
        const uint16_t P[6] = { px(255, 236, 240), px(255, 150, 170), px(238, 50, 86), px(206, 20, 58), px(146, 6, 40), px(94, 2, 26) };
        art(out, GEM, "SLMmDd", P);
    } else if (it == I_TUNGSTEN_INGOT) {
        const uint16_t P[5] = { px(224, 236, 250), px(160, 176, 202), px(112, 128, 156), px(76, 88, 114), px(40, 48, 68) };
        art(out, INGOT, "SLMDd", P);
    } else if (it == I_RAW_TUNGSTEN) {
        const uint16_t P[3] = { px(206, 218, 234), px(128, 144, 168), px(52, 60, 82) };
        art(out, LUMP16, "Lmd", P);
        for (y = 4; y < 14; y++) for (x = 1; x < 15; x++)
            if (out[y * 16 + x] == P[1] && h16(x, y) % 7 == 0) out[y * 16 + x] = h16(y, x) & 1 ? P[0] : P[2];
    } else if (it == I_FLARE) {                          /* a red stick of nitre with a burning tip */
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
            uint16_t c = 0;
            if (x >= 6 && x <= 9 && y >= 5 && y <= 14) c = x == 6 ? px(236, 92, 76) : x == 9 ? px(130, 26, 26) : y == 8 || y == 12 ? px(240, 226, 196) : px(200, 44, 40);
            if (y <= 4 && y >= 1 && (x - 8) * (x - 8) + (y - 3) * (y - 3) * 2 < 6) c = y >= 3 ? px(255, 236, 150) : px(255, 150, 60);
            out[y * 16 + x] = c;
        }
        edge_shade(out);
    } else return 0;
    return 1;
}
