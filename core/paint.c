/* 0.9.7: the paintings. 26 pictures, all made up here in code (landscapes, shapes and creatures of our own), from one
 * block to four by four, 16 texels a block, inside a frame of light and dark wood. Kinds 0..3 are the 0.8 pictures
 * (core/tex.c draws them as block textures). SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

const uint8_t PAINT_W[PAINT_KINDS] = { 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 1, 1, 2, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4 };
const uint8_t PAINT_H[PAINT_KINDS] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 4, 4, 4 };

static const char *const TITLE[PAINT_KINDS] = {
    "Evening Sea", "Green Hills", "Blocks", "Starry Tree",               /* 0.8 */
    "Toadstool", "Daisy Pot", "Rings",
    "Twin Hills", "Three Sails", "Dune Sun", "Night Lights", "Rhythm",
    "Lighthouse", "Falls",
    "Night Owl", "Fruit Bowl", "Fire Mountain", "Round Window", "Balloon", "Deep Fish",
    "Harbour Town",
    "Four Seasons", "Hill Castle",
    "Whale Moon", "Maze", "Mirror Lake" };

const char *painting_title(int kind) { return kind >= 0 && kind < PAINT_KINDS ? TITLE[kind] : "Painting"; }

/* ---- helpers ---- */
static uint32_t ph(int k, int x, int y)
{
    uint32_t h = (uint32_t)(k + 977) * 2654435761u ^ (uint32_t)x * 2246822519u ^ (uint32_t)y * 3266489917u;
    h = (h ^ (h >> 15)) * 668265263u;
    return h ^ (h >> 13);
}
static int cl(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static uint16_t rgb(int r, int g, int b) { return (uint16_t)(0x8000 | ((cl(b) >> 3) << 10) | ((cl(g) >> 3) << 5) | (cl(r) >> 3)); }
/* from colour a to b, t of 256 */
static uint16_t ramp(int r0, int g0, int b0, int r1, int g1, int b1, int t)
{
    t = t < 0 ? 0 : t > 256 ? 256 : t;
    return rgb(r0 + (r1 - r0) * t / 256, g0 + (g1 - g0) * t / 256, b0 + (b1 - b0) * t / 256);
}
static int in_disc(int x, int y, int cx, int cy, int r2) { return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r2; }
static int iabs(int v) { return v < 0 ? -v : v; }
/* a smooth bump 0..256 over a period of p texels (a triangle wave softened) */
static int wave(int x, int p)
{
    int t = ((x % p) + p) % p * 512 / p;                   /* 0..511 */
    t = t < 256 ? t : 511 - t;                             /* 0..255..0 */
    return t * t * (768 - 2 * t) >> 16;                    /* smoothstep */
}

/* ---- the pictures: x, y from the top left inside the whole picture, W x H texels ---- */
static uint16_t toadstool(int x, int y)                    /* a red-capped toadstool on a dark wood floor */
{
    if (y >= 12) return (ph(4, x, y) & 3) ? rgb(46, 34, 22) : rgb(66, 50, 30);
    if (x >= 6 && x <= 9 && y >= 7) return x == 9 ? rgb(196, 186, 160) : rgb(236, 228, 204);
    if (y <= 7 && in_disc(x * 2, y * 3, 15, 22, 70)) {
        if ((x == 5 && y == 4) || (x == 9 && y == 3) || (x == 11 && y == 6) || (x == 7 && y == 6)) return rgb(250, 246, 236);
        return y == 7 ? rgb(150, 30, 28) : rgb(206, 44, 38);
    }
    return ramp(24, 40, 34, 40, 64, 48, y * 20);
}

static uint16_t daisy_pot(int x, int y)                    /* a white daisy in a clay pot by a window */
{
    if (y >= 11 && y <= 14 && x >= 5 + (y - 11) / 2 && x <= 10 - (y - 11) / 2) return y == 11 ? rgb(196, 104, 64) : rgb(170, 86, 52);
    if ((x == 8 && y >= 6 && y <= 10) || (x == 9 && y == 9) || (x == 10 && y == 8)) return rgb(60, 130, 50);
    if (in_disc(x, y, 8, 4, 1)) return rgb(240, 190, 40);
    if (in_disc(x, y, 8, 4, 8) && (iabs(x - 8) + iabs(y - 4)) % 2 == 0) return rgb(248, 248, 244);
    if (in_disc(x, y, 8, 4, 8)) return rgb(220, 224, 228);
    if (x == 8 || y == 7) return rgb(120, 100, 80);         /* the window's bars */
    return y < 7 ? rgb(150, 196, 236) : rgb(126, 176, 222);
}

static uint16_t rings(int x, int y)                         /* bands of colour round the middle, in diamonds */
{
    static const uint8_t C[5][3] = { { 30, 40, 90 }, { 220, 170, 60 }, { 180, 60, 70 }, { 60, 140, 130 }, { 240, 232, 210 } };
    int d = iabs(2 * x - 15) + iabs(2 * y - 15);
    const uint8_t *c = C[(d / 4) % 5];
    return rgb(c[0], c[1], c[2]);
}

static uint16_t twin_hills(int x, int y, int W, int H)     /* dawn over two round hills and a river between */
{
    int h1 = 9 + (x - 8) * (x - 8) / 12, h2 = 8 + (x - 24) * (x - 24) / 14, h = h1 < h2 ? h1 : h2;
    (void)W;
    if (y >= h) {
        if (y >= 12 && iabs(x - 16 - (y - 12)) <= 1 + (y - 12) / 2) return rgb(90, 140, 200);   /* the river */
        return (ph(7, x, y) % 5) ? rgb(70 + y * 3, 130, 56) : rgb(96, 156, 70);
    }
    if (in_disc(x, y, 16, 9, 6)) return rgb(255, 226, 140);
    return ramp(120, 150, 210, 250, 170, 120, y * 256 / H);
}

static uint16_t three_sails(int x, int y, int W, int H)    /* three small boats on a calm sea */
{
    static const int8_t BX[3] = { 6, 15, 25 }, BY[3] = { 9, 10, 8 };
    int i;
    (void)W;
    for (i = 0; i < 3; i++) {
        int dx = x - BX[i], dy = y - BY[i];
        if (dy >= -5 && dy <= -1 && dx >= 0 && dx <= (dy + 6) / 2) return i == 1 ? rgb(220, 70, 60) : rgb(246, 244, 236);
        if (dy >= -6 && dy <= 0 && dx == -1) return rgb(80, 60, 40);
        if (dy == 1 && dx >= -3 && dx <= 3) return rgb(120, 76, 44);
        if (dy == 2 && dx >= -2 && dx <= 2) return rgb(96, 60, 34);
    }
    if (y >= 10) return (ph(8, x / 3, y) & 7) == 0 ? rgb(180, 210, 236) : rgb(50, 100 + (y - 10) * 6, 170);
    if (y <= 3 && x >= 19 && x <= 23 + (y == 2)) return rgb(248, 248, 248);
    return ramp(150, 200, 240, 210, 230, 246, y * 256 / H);
}

static uint16_t dune_sun(int x, int y, int W, int H)       /* a big pale sun over sand hills and two cacti */
{
    int dune = 9 + wave(x + 4, 18) * 3 / 256, dune2 = 12 + wave(x + 13, 11) * 2 / 256;
    (void)W;
    if ((x == 6 || x == 24) && y >= dune - 5 && y < dune + 1) return rgb(60, 120, 50);
    if (((x == 5 || x == 7) && y == dune - 3) || ((x == 23 || x == 25) && y == dune - 2)) return rgb(70, 136, 58);
    if (y >= dune2) return rgb(214, 170, 100);
    if (y >= dune) return (ph(9, x, y) & 7) ? rgb(232, 196, 128) : rgb(244, 214, 150);
    if (in_disc(x, y, 17, 6, 12)) return rgb(255, 244, 200);
    return ramp(240, 150, 90, 250, 210, 150, y * 256 / H);
}

static uint16_t night_lights(int x, int y, int W, int H)   /* green and violet curtains of light over snowy peaks */
{
    int peak = 9 + iabs((x % 11) - 5) * 4 / 5 - (x > 12 && x < 20 ? 2 : 0);
    (void)W; (void)H;
    if (y >= peak) return y <= peak + 1 && y < 12 ? rgb(236, 240, 248) : rgb(70, 80, 110);
    {
        int band = 4 + wave(x * 3, 23) * 3 / 256, d = y - band;
        if (d >= 0 && d <= 2) return d == 0 ? rgb(120, 240, 170) : d == 1 ? rgb(70, 200, 150) : rgb(60, 110, 150);
        if (d == -1 && (x & 1)) return rgb(140, 100, 200);
    }
    if (ph(10, x, y) % 23 == 0) return rgb(240, 240, 220);
    return rgb(16, 20, 50 + y * 3);
}

static uint16_t rhythm(int x, int y, int W, int H)         /* bands across, with rounds and bars in time */
{
    static const uint8_t C[4][3] = { { 40, 50, 80 }, { 230, 200, 160 }, { 200, 90, 60 }, { 70, 130, 150 } };
    int band = y * 4 / H, i;
    (void)W;
    for (i = 0; i < 4; i++) if (in_disc(x, y, 4 + i * 8, i & 1 ? 5 : 10, 6)) return rgb(C[(i + 1) & 3][0], C[(i + 1) & 3][1], C[(i + 1) & 3][2]);
    if (x % 8 == 7) return rgb(24, 24, 30);
    return rgb(C[band][0], C[band][1], C[band][2]);
}

static uint16_t lighthouse(int x, int y, int W, int H)     /* a striped lighthouse at night, its beam out to sea */
{
    (void)W;
    if (y >= 26) return (ph(12, x, y) & 3) ? rgb(30, 50, 90) : rgb(60, 90, 130);
    if (y >= 22) return rgb(70, 66, 60);                    /* the rock */
    if (y >= 9 && y < 22) {
        int half = 2 + (y - 9) / 5;
        if (iabs(2 * x - 15) <= 2 * half) return ((y - 9) / 3) & 1 ? rgb(200, 50, 44) : rgb(238, 234, 226);
    }
    if (y >= 5 && y < 9 && x >= 5 && x <= 10) return y == 5 ? rgb(40, 40, 40) : rgb(255, 236, 150);
    if (y >= 3 && y < 5 && x >= 6 && x <= 9) return rgb(50, 50, 56);
    if (x < 6 && y >= 6 - (6 - x) / 3 && y <= 8 + (6 - x) / 3) return rgb(110, 110, 90);   /* the beam */
    if (ph(13, x, y) % 19 == 0) return rgb(230, 230, 210);
    return ramp(10, 14, 40, 30, 40, 80, y * 256 / H);
}

static uint16_t falls(int x, int y, int W, int H)          /* water falling down a cliff into a green pool */
{
    (void)W; (void)H;
    if (y >= 26) return (ph(14, x, y / 2) & 3) ? rgb(60, 150, 130) : rgb(200, 240, 236);
    if (x >= 6 && x <= 9 && y >= 6) return ((y + x * 3) % 5 == 0) ? rgb(230, 246, 250) : rgb(120, 190, 230);
    if (y >= 6) return (ph(15, x / 2, y / 3) & 3) == 0 ? rgb(96, 90, 84) : rgb(128, 120, 110);
    if (y >= 4) return rgb(70, 140, 60);
    return rgb(150, 200, 236);
}

static uint16_t night_owl(int x, int y, int W, int H)      /* a round owl on a branch under a full moon */
{
    int dx = x - 15, dy = y - 17;
    (void)W; (void)H;
    if (in_disc(x, y, 25, 7, 20)) return in_disc(x, y, 23, 6, 3) ? rgb(220, 220, 200) : rgb(246, 244, 226);
    if (y >= 25 && y <= 26 && x >= 2) return y == 25 ? rgb(104, 72, 44) : rgb(76, 50, 30);   /* the branch */
    if (y == 24 && (x == 12 || x == 13 || x == 17 || x == 18)) return rgb(220, 170, 60);    /* its feet */
    if (dx * dx * 64 + dy * dy * 36 <= 2304 || ((x == 10 || x == 20) && y >= 9 && y <= 10)) {
        if (in_disc(x, y, 12, 14, 5) || in_disc(x, y, 18, 14, 5)) {
            if (in_disc(x, y, 12, 14, 1) || in_disc(x, y, 18, 14, 1)) return rgb(10, 10, 10);
            return in_disc(x, y, 12, 14, 2) || in_disc(x, y, 18, 14, 2) ? rgb(250, 200, 50) : rgb(236, 226, 200);
        }
        if (x == 15 && (y == 16 || y == 17)) return rgb(230, 150, 40);
        if (y >= 19 && ((x + y) & 3) == 0) return rgb(220, 200, 160);
        if (iabs(dx) >= 5 && y >= 15) return rgb(100, 70, 44);   /* the wings */
        return y >= 19 ? rgb(180, 140, 96) : rgb(136, 98, 64);
    }
    if (ph(16, x, y) % 31 == 0) return rgb(230, 230, 200);
    return rgb(20, 26, 60);
}

static uint16_t fruit_bowl(int x, int y, int W, int H)     /* apples, a pear and grapes in a blue bowl */
{
    (void)W; (void)H;
    if (y >= 24) return rgb(120, 80, 50);                   /* the table */
    if (y >= 18 && y < 24 && iabs(2 * x - 31) <= 26 - (y - 18) * 2) return y == 18 ? rgb(120, 160, 220) : rgb(50, 80, 160);
    if (in_disc(x, y, 10, 15, 14)) return in_disc(x, y, 8, 13, 2) ? rgb(250, 160, 150) : rgb(200, 40, 40);
    if (in_disc(x, y, 21, 15, 12)) return in_disc(x, y, 19, 13, 2) ? rgb(250, 240, 150) : rgb(210, 190, 60);
    if (in_disc(x, y, 16, 10, 9) || in_disc(x * 2, y, 32, 6, 8)) return rgb(140, 190, 70);
    if (x == 16 && y >= 2 && y <= 4) return rgb(80, 60, 40);
    {
        int gy, gx;                                         /* grapes: rows of round ones, fewer to a row lower down */
        for (gy = 0; gy < 4; gy++) for (gx = 0; gx < 4 - gy; gx++)
            if (in_disc(x, y, 24 + gx * 2 + gy, 9 + gy * 2, 1)) return ((gx + gy) & 1) ? rgb(110, 50, 120) : rgb(150, 80, 160);
    }
    return ramp(220, 200, 160, 180, 150, 110, y * 9);
}

static uint16_t fire_mountain(int x, int y, int W, int H)  /* a mountain throwing fire into the night */
{
    int slope = 10 + iabs(2 * x - 31) * 2 / 3;
    (void)W; (void)H;
    if (y >= slope) {
        if (iabs(2 * x - 31 + (y - 10) / 4) <= 2 && y < 26) return rgb(250, 120 + (y & 3) * 20, 30);   /* lava down its side */
        return (ph(17, x, y) & 3) ? rgb(60, 44, 40) : rgb(80, 60, 52);
    }
    if (y < 10 && iabs(2 * x - 31) < (12 - y) * 2 && (ph(18, x, y) % 3)) return y > 5 ? rgb(250, 200, 60) : rgb(240, 90, 30);
    if (ph(19, x / 2, y / 2) % 7 == 0 && y < 12) return rgb(90, 80, 80);   /* smoke */
    return ramp(30, 10, 20, 90, 30, 30, y * 8);
}

static uint16_t round_window(int x, int y, int W, int H)   /* a round window of coloured glass, eight petals */
{
    static const uint8_t C[4][3] = { { 200, 50, 60 }, { 50, 90, 190 }, { 230, 190, 60 }, { 60, 150, 90 } };
    int dx = 2 * x - 31, dy = 2 * y - 31, r2 = dx * dx + dy * dy;
    (void)W; (void)H;
    if (r2 > 30 * 30) return rgb(90, 84, 80);              /* the stone round it */
    if (r2 > 27 * 27) return rgb(60, 56, 52);
    if (r2 < 7 * 7) return r2 < 4 * 4 ? rgb(250, 230, 120) : rgb(60, 56, 52);
    {
        int ax = iabs(dx), ay = iabs(dy), oct = (dx < 0) * 4 + (dy < 0) * 2 + (ax > ay), lead = iabs(ax - ay) < 2 || ax < 2 || ay < 2;
        const uint8_t *c = C[oct & 3];
        if (lead || (r2 > 17 * 17 && r2 < 19 * 19)) return rgb(40, 36, 34);
        return r2 > 18 * 18 ? rgb(c[0] * 3 / 4, c[1] * 3 / 4, c[2] * 3 / 4) : rgb(c[0], c[1], c[2]);
    }
}

static uint16_t balloon(int x, int y, int W, int H)        /* a striped hot-air balloon over fields */
{
    (void)W; (void)H;
    if (y >= 24) {
        static const uint8_t F[3][3] = { { 110, 160, 60 }, { 200, 180, 80 }, { 80, 130, 60 } };
        const uint8_t *c = F[((x + (y - 24) * 3) / 7) % 3];
        return rgb(c[0], c[1], c[2]);
    }
    if (in_disc(x, y, 17, 10, 64) && y <= 15) {
        int s = ((x - 17) * 8 / (2 + (y < 10 ? 10 - (10 - y) / 2 : 9 - (y - 10)))) & 1;
        return s ? rgb(230, 60, 50) : rgb(250, 220, 80);
    }
    if (y > 15 && y < 19 && iabs(2 * x - 34) <= 2 * (19 - y) && (x == 14 || x == 20 || y == 16)) return rgb(90, 70, 50);
    if (y >= 19 && y <= 21 && x >= 15 && x <= 19) return rgb(150, 100, 60);   /* the basket */
    if (y <= 4 && x >= 3 && x <= 8 + (y == 3)) return rgb(250, 250, 250);
    return ramp(110, 170, 236, 180, 220, 246, y * 10);
}

static uint16_t deep_fish(int x, int y, int W, int H)      /* a round orange fish deep in blue water, bubbles going up */
{
    int dx = x - 15, dy = y - 16;
    (void)W; (void)H;
    if (dx * dx * 2 + dy * dy * 5 <= 260) {
        if (x == 20 && y == 14) return rgb(10, 10, 10);
        if (x == 21 && (y == 16 || y == 17)) return rgb(120, 40, 20);
        return (x & 3) == 1 && dx < 4 ? rgb(250, 230, 200) : rgb(240, 130, 40);
    }
    if (x <= 5 && x >= 1 && iabs(y - 16) <= 6 - x && iabs(y - 16) >= 0) return rgb(230, 110, 30);   /* its tail */
    if (in_disc(x, y, 25, 9, 2) || in_disc(x, y, 23, 5, 1) || in_disc(x, y, 26, 2, 1)) return rgb(200, 230, 250);
    if (y >= 28) return (ph(20, x, y) & 3) ? rgb(170, 150, 100) : rgb(60, 120, 60);
    if ((x == 4 || x == 28) && y >= 20 + (x & 3)) return rgb(40, 130, 70);   /* weed */
    return ramp(40, 120, 190, 10, 30, 90, y * 9);
}

static uint16_t harbour_town(int x, int y, int W, int H)   /* little houses along a harbour, boats in the water */
{
    int col = x / 7, roof = 6 + (int)(ph(21, col, 0) % 6), wall_top = roof + 3;
    (void)W; (void)H;
    if (y >= 24) {
        if (y == 25 && ((x / 6) % 3 == 1)) return rgb(120, 70, 40);   /* boats */
        if (y == 24 && ((x / 6) % 3 == 1) && (x % 6 == 2)) return rgb(240, 240, 230);
        return ((x + y * 3) % 9 == 0) ? rgb(200, 220, 240) : rgb(40, 90, 150);
    }
    if (y >= 21) return rgb(150, 140, 120);                 /* the quay */
    if (x % 7 != 6 && y >= roof && y < wall_top && iabs(2 * (x % 7) - 5) <= (y - roof) * 2 + 1) return col & 1 ? rgb(170, 70, 50) : rgb(90, 90, 110);
    if (x % 7 != 6 && y >= wall_top) {
        static const uint8_t WALL[4][3] = { { 236, 220, 180 }, { 200, 220, 230 }, { 240, 200, 170 }, { 220, 230, 200 } };
        const uint8_t *c = WALL[ph(22, col, 1) & 3];
        if ((x % 7 == 2 || x % 7 == 4) && (y - wall_top) % 4 == 2) return rgb(60, 70, 90);
        if (x % 7 == 3 && y >= 18) return rgb(100, 64, 40);
        return rgb(c[0], c[1], c[2]);
    }
    if (in_disc(x, y, 52, 5, 6)) return rgb(255, 240, 190);
    return ramp(140, 190, 240, 236, 220, 200, y * 10);
}

static uint16_t four_seasons(int x, int y, int W, int H)   /* one tree in spring, summer, autumn and winter, left to right */
{
    static const uint8_t SKY[4][3] = { { 170, 210, 240 }, { 110, 170, 240 }, { 230, 190, 140 }, { 190, 200, 210 } };
    static const uint8_t LEAF[4][3] = { { 250, 190, 210 }, { 60, 140, 50 }, { 220, 110, 30 }, { 0, 0, 0 } };
    static const uint8_t GROUND[4][3] = { { 110, 180, 80 }, { 80, 150, 50 }, { 150, 110, 50 }, { 240, 244, 248 } };
    int q = x / 16, lx = x % 16;
    (void)W; (void)H;
    if (lx == 0 && x) return rgb(80, 56, 34);              /* the frames between */
    if (y >= 38) return rgb(GROUND[q][0], GROUND[q][1], GROUND[q][2]);
    if ((lx == 7 || lx == 8) && y >= 24) return rgb(90, 60, 36);
    if (in_disc(lx * 3, y * 2, 23, 34, q == 3 ? 0 : 330) && (q != 2 || (ph(23, x, y) & 3))) {
        if (q == 0 && (ph(24, x, y) & 3) == 0) return rgb(250, 250, 250);
        if (q == 1 && (ph(25, x, y) % 7) == 0) return rgb(200, 40, 40);   /* apples */
        return rgb(LEAF[q][0], LEAF[q][1], LEAF[q][2]);
    }
    if (q == 3 && (((lx == 7 || lx == 8) && y >= 14) || (y >= 17 && y <= 22 && lx == 8 + (22 - y))
                   || (y >= 19 && y <= 24 && lx == 7 - (24 - y)) || (y >= 15 && y <= 18 && lx == 8 + (18 - y) / 2)))
        return rgb(90, 60, 36);                             /* bare branches */
    if (q == 3 && (ph(26, x, y) % 9) == 0) return rgb(250, 250, 250);   /* snow falling */
    return rgb(SKY[q][0], SKY[q][1], SKY[q][2]);
}

static uint16_t hill_castle(int x, int y, int W, int H)    /* a castle with flags on a green hill */
{
    int hill = 30 + (x - 32) * (x - 32) / 40;
    (void)W; (void)H;
    if (y >= hill) return (ph(27, x, y) % 6) ? rgb(80, 150, 60) : rgb(110, 170, 70);
    if (x >= 20 && x <= 43 && y >= 18 && y < hill) {
        if (x >= 29 && x <= 34 && y >= 24) return rgb(60, 40, 30);   /* the gate */
        if ((x == 24 || x == 39) && y >= 21 && y <= 23) return rgb(40, 40, 50);
        return ((x + (y / 3) * 3) % 6 == 0 || y % 3 == 0) ? rgb(150, 146, 140) : rgb(186, 182, 172);
    }
    if (((x >= 16 && x <= 21) || (x >= 42 && x <= 47)) && y >= 10 && y < hill) {   /* towers */
        if (y < 12 && (x & 1)) return ramp(120, 170, 230, 200, 220, 240, y * 5);
        return y % 3 == 0 ? rgb(150, 146, 140) : rgb(176, 172, 164);
    }
    if (y >= 15 && y < 18 && x >= 20 && x <= 43 && (x & 1)) return rgb(176, 172, 164);
    if ((x == 18 || x == 44) && y >= 4 && y < 10) return rgb(70, 60, 50);
    if ((x == 19 || x == 20 || x == 45 || x == 46) && y >= 4 && y <= 6) return rgb(210, 50, 50);
    if (in_disc(x, y, 8, 8, 14) && !in_disc(x, y, 10, 7, 12)) return rgb(250, 250, 230);   /* a thin moon */
    return ramp(120, 170, 230, 200, 220, 240, y * 5);
}

static uint16_t whale_moon(int x, int y, int W, int H)     /* a great whale's tail rising from the sea under a big moon */
{
    int dx = x - 22, ad = iabs(x - 22);
    (void)W; (void)H;
    if (in_disc(x, y, 44, 16, 100)) return in_disc(x, y, 40, 14, 9) || in_disc(x, y, 48, 20, 4) ? rgb(220, 220, 196) : rgb(244, 240, 214);
    if (y >= 40) {
        if (iabs(x - 44) <= 6 - (y - 40) / 5 && (ph(34, x, y) % 3) == 0) return rgb(240, 236, 200);   /* the moon on the water */
        return ((x * 3 + y * 7) % 13 == 0) ? rgb(70, 110, 160) : rgb(24, 50 + (y - 40), 100);
    }
    if (ad <= 14) {                                         /* the flukes: wide, tips curling up, a notch in the middle */
        int top = 16 + (14 - ad) * 2 / 5, thick = 2 + (14 - ad) / 4;
        if (y >= top && y <= top + thick && !(ad == 0 && y < top + 2)) return y == top ? rgb(110, 130, 160) : dx < 0 ? rgb(70, 84, 110) : rgb(50, 62, 86);
    }
    if (y > 22 && y < 40 && ad <= 1 + (y - 22) / 6) return dx < 0 ? rgb(70, 84, 110) : rgb(44, 54, 76);   /* the stalk */
    if (y >= 37 && ad <= 9 && (ph(35, x, y) % 3) == 0) return rgb(230, 240, 250);   /* spray */
    if (ph(28, x, y) % 41 == 0) return rgb(230, 230, 210);
    return ramp(8, 10, 34, 30, 44, 90, y * 6);
}

static uint16_t maze(int x, int y, int W, int H)           /* a maze of hedges seen from above, a gold way through */
{
    int cx = x / 4, cy = y / 4, lx = x % 4, ly = y % 4;
    (void)W; (void)H;
    if (lx == 0 || ly == 0) {                               /* the hedge lines between cells: a wall where the hash says */
        int wall_h = ly == 0 && lx && (ph(29, cx, cy) & 1), wall_v = lx == 0 && ly && (ph(30, cx, cy) & 1);
        if (lx == 0 && ly == 0) return rgb(30, 80, 40);
        if (wall_h || wall_v || cx == 0 || cy == 0) return (ph(31, x, y) & 3) ? rgb(40, 110, 50) : rgb(60, 140, 60);
    }
    if ((cy == 7 && cx <= 12) || (cx == 12 && cy >= 7) || (cx == 3 && cy <= 7) || (cy == 2 && cx >= 3 && cx <= 9))
        return rgb(236, 196, 80);                           /* the way through */
    if (cx == 9 && cy == 2 && lx == 2 && ly == 2) return rgb(200, 40, 40);
    return (ph(32, x, y) & 7) ? rgb(206, 190, 150) : rgb(186, 170, 130);
}

static uint16_t mirror_lake(int x, int y, int W, int H)    /* mountains and pines, and the same again in a still lake */
{
    int my = y < 36 ? y : 71 - y, water = y >= 36;
    int peak = 14 + iabs((x % 26) - 13) * 3 / 4 + (x > 30 ? 4 : 0);
    uint16_t c;
    (void)W; (void)H;
    if (water && (y % 5 == 0) && (ph(33, x / 4, y) & 1)) return rgb(200, 220, 240);   /* a ripple line */
    if (my >= 28 && (iabs((x % 9) - 4) <= (my - 26) / 3)) c = rgb(30, 80, 50);         /* pines */
    else if (my >= peak) c = my < peak + 3 && my < 22 ? rgb(240, 244, 250) : rgb(110, 110, 130);
    else c = ramp(110, 170, 230, 230, 200, 190, my * 7);
    if (water) {
        int r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
        r = r * 3 / 4; g = g * 3 / 4; b = b * 3 / 4 + 4;
        return (uint16_t)(0x8000 | ((b > 31 ? 31 : b) << 10) | (g << 5) | r);
    }
    return c;
}

uint16_t paint_px(int k, int x, int y)
{
    int W, H;
    if (k < 0 || k >= PAINT_KINDS) return rgb(0, 0, 0);
    if (k < PAINT_OLD) {                                   /* the 0.8 pictures are block textures */
        static uint16_t old[PAINT_OLD][256];
        static int made;
        if (!made) { int i; for (i = 0; i < PAINT_OLD; i++) tex_generate(T_PAINTING + i, old[i]); made = 1; }
        return (uint16_t)(old[k][(y & 15) * 16 + (x & 15)] | 0x8000);
    }
    W = PAINT_W[k] * 16; H = PAINT_H[k] * 16;
    if (x == 0 || y == 0) return rgb(134, 94, 54);          /* the frame, as the 0.8 pictures have */
    if (x == W - 1 || y == H - 1) return rgb(84, 56, 30);
    switch (k) {
    case 4: return toadstool(x, y);
    case 5: return daisy_pot(x, y);
    case 6: return rings(x, y);
    case 7: return twin_hills(x, y, W, H);
    case 8: return three_sails(x, y, W, H);
    case 9: return dune_sun(x, y, W, H);
    case 10: return night_lights(x, y, W, H);
    case 11: return rhythm(x, y, W, H);
    case 12: return lighthouse(x, y, W, H);
    case 13: return falls(x, y, W, H);
    case 14: return night_owl(x, y, W, H);
    case 15: return fruit_bowl(x, y, W, H);
    case 16: return fire_mountain(x, y, W, H);
    case 17: return round_window(x, y, W, H);
    case 18: return balloon(x, y, W, H);
    case 19: return deep_fish(x, y, W, H);
    case 20: return harbour_town(x, y, W, H);
    case 21: return four_seasons(x, y, W, H);
    case 22: return hill_castle(x, y, W, H);
    case 23: return whale_moon(x, y, W, H);
    case 24: return maze(x, y, W, H);
    default: return mirror_lake(x, y, W, H);
    }
}

int painting_quad(const World *w, const BlockEnt *e, fx32 lift, fx32 q[4][3], int *kind, int32_t mid[3])
{
    static const int8_t FX[4] = { 0, 0, 1, -1 }, FZ[4] = { 1, -1, 0, 0 }, RX[4] = { 1, -1, 0, 0 }, RZ[4] = { 0, 0, -1, 1 };
    bid_t id;
    int d, k, i;
    fx32 b[3];
    if (!e || e->kind != ENT_PAINTING || e->burn < PAINT_OLD || e->burn >= PAINT_KINDS) return 0;
    id = world_get(w, e->x, e->y, e->z);
    if (state_base(id) != B_PAINTING || BLOCKS[id].level != 4) return 0;
    d = BLOCKS[id].shape - SHAPE_ART_S;
    if (d < 0 || d > 3) return 0;
    k = e->burn;
    b[0] = FXI(e->x) + FX_ONE / 2 - FX[d] * (FX_ONE / 2 - lift) - RX[d] * (FX_ONE / 2);
    b[1] = FXI(e->y);
    b[2] = FXI(e->z) + FX_ONE / 2 - FZ[d] * (FX_ONE / 2 - lift) - RZ[d] * (FX_ONE / 2);
    for (i = 0; i < 4; i++) {
        int right = i == 1 || i == 2, top = i < 2;
        q[i][0] = b[0] + (right ? RX[d] * FXI(PAINT_W[k]) : 0);
        q[i][1] = b[1] + (top ? FXI(PAINT_H[k]) : 0);
        q[i][2] = b[2] + (right ? RZ[d] * FXI(PAINT_W[k]) : 0);
    }
    if (kind) *kind = k;
    if (mid) {
        mid[0] = e->x + RX[d] * ((PAINT_W[k] - 1) / 2);
        mid[1] = e->y + (PAINT_H[k] - 1) / 2;
        mid[2] = e->z + RZ[d] * ((PAINT_W[k] - 1) / 2);
    }
    return 1;
}
