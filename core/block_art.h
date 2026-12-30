/* 1.9.8: the art: the weak old blocks drawn again for the main look. Part of tex.c. art_block answers for the pictures
 * listed there and leaves every other to tex_generate. Our own drawings. SPDX-License-Identifier: MIT */

/* a log's end: bark round the edge, then rings you can count, light and dark in turn, a little off round */
static uint16_t rings_px(int t, int x, int y, const uint8_t *wood, const uint8_t *bark, int deep)
{
    int dx = 2 * x - 15, dy = 2 * y - 15, r = isq(dx * dx * 5 + dy * dy * 5 + (int)(th(t, x / 3, y / 3) % 40)) * 2 / 11;   /* 0 the heart .. 8 */
    if (x == 0 || y == 0 || x == 15 || y == 15) return tonek(bark, ((x + y) & 3) == 0 ? -14 : 0);
    if (r == 0) return tonek(wood, -deep - 8);
    return tonek(wood, (r & 1) ? 6 : -deep);
}

/* fired clay: broad soft patches, and thin layers that run on from block to block */
static uint16_t clay_px(int x, int y, const uint8_t *k)
{
    int v = q((vn(T_TERRACOTTA, x, y, 8) - 128) / 12, 5), d = k[0] + k[1] + k[2] < 210;
    if ((y == 4 && x != 9 && x != 10) || (y == 11 && x > 2) || (y == 12 && x < 3)) v -= 9;       /* a layer's shadow */
    else if ((y == 5 && x != 9) || (y == 13 && x < 9)) v += 6;                                   /* and the lip under it */
    else if (th(T_TERRACOTTA + 1, x / 2, y) % 13 == 0) v += 5;
    if (d) return rgb(k[0] + v, k[1] + v * 7 / 8, k[2] + v * 7 / 8);                             /* dark clays by steps, not by share */
    return tonek(k, v);
}

/* the furnace's face: a stone front with a rim, a grille over a wide arched mouth; lit: fire from white to red */
static const char FURNACE_ART[] =
    "aaaaaaaaaaaaaaab abbbbbbbbbbbbbbc abssssssssssssbc abs2222222222sbc "
    "absaaaaaaaaaasbc abssssssssssssbc abssaaaaaaaassbc absa22222222asbc "
    "abb20000000021bc abb20000000021bc abb20000000021bc abb20000000021bc "
    "abb20100100121bc abb23333333321bc abssssssssssssbc bccccccccccccccc";
static const char FURNACE_FIRE[] =                       /* over the mouth's rows 7 to 13, columns 3 to 12 */
    ".rrrrrrrr. rRrRRrRRrr rRooRRoRRr rRoYoRoYoR roYWYooWYo rYWWWYYWWr rrRrRrRrRr";
static uint16_t furnace_px(int x, int y, int lit)
{
    static const uint8_t G[8][3] = { { 24, 22, 28 }, { 62, 60, 68 }, { 44, 42, 50 }, { 84, 84, 92 },
                                     { 176, 176, 182 }, { 138, 138, 144 }, { 88, 88, 98 }, { 122, 122, 128 } };
    static const char *const K = "0123abcs";
    static const char *const F = "rRoYW";
    static const uint8_t FR[5][3] = { { 150, 34, 20 }, { 222, 74, 22 }, { 250, 138, 34 }, { 255, 206, 74 }, { 255, 250, 200 } };
    const uint8_t *k = G[strchr(K, FURNACE_ART[y * 17 + x]) - K];
    if (lit && y >= 7 && y <= 13 && x >= 3 && x <= 12 && FURNACE_FIRE[(y - 7) * 11 + x - 3] != '.')
        k = FR[strchr(F, FURNACE_FIRE[(y - 7) * 11 + x - 3]) - F];
    if (lit && y == 6 && x >= 4 && x <= 11) return rgb(236, 168, 110);   /* the arch catches the light */
    return tonek(k, FURNACE_ART[y * 17 + x] == 's' ? (int)(th(T_FURNACE_FRONT, x / 2, y / 2) % 3) * 4 - 4 : 0);
}

/* a piston's plate: planks in an iron rim, a rivet in each corner */
static uint16_t plate_px(int x, int y)
{
    int ex = x < 8 ? x : 15 - x, ey = y < 8 ? y : 15 - y, e = ex < ey ? ex : ey;
    static const uint8_t IRON[3] = { 176, 178, 188 };
    if (ex == 1 && ey == 1) return rgb(240, 242, 246);
    if (e == 0) return tonek(IRON, x == 15 || y == 15 ? -30 : 10);
    if (e == 1 || ex + ey == 4) return tonek(IRON, x < y ? -6 : -14);
    if (e == 2) return rgb(92, 66, 42);
    return plank_px(T_PLANKS, x, y, WOOD[0]);
}

/* snow: wide soft drifts, blue in their hollows, and a glint here and there */
static uint16_t snow_px(int x, int y)
{
    int d = (y * 2 + x + vn(T_SNOW, x, y, 8) / 12) & 15, h = (int)(th(T_SNOW, x, y) % 41);
    if (h == 0) return rgb(255, 255, 255);
    if (d < 2) return rgb(214, 226, 240);
    if (d < 5) return rgb(228, 236, 246);
    return rgb(242, 247, 251);
}

/* a campfire gone cold: black charred logs, pale ash heaped between them, a burnt end or two */
static uint16_t cold_fire_px(int x, int y)
{
    static const uint8_t CHAR[3] = { 50, 42, 42 }, ASH[3] = { 150, 146, 144 };
    int lx = x >= 2 && x <= 13 && (y == 4 || y == 5 || y == 10 || y == 11), ly = y >= 2 && y <= 13 && (x == 4 || x == 5 || x == 10 || x == 11);
    int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
    if (lx || ly) return (lx ? (y == 4 || y == 10) : (x == 4 || x == 10)) ? tonek(CHAR, 34) : ((x * 3 + y * 5) % 11 == 0) ? tonek(ASH, -14) : tonek(CHAR, -6);
    if (d < 60) return tonek(ASH, th(T_CAMPFIRE_OUT_TOP, x, y) % 3 == 0 ? -4 : dx + dy < 0 ? 16 : 6);
    if (d < 150) return tonek(ASH, -6 - (int)(th(T_CAMPFIRE_OUT_TOP, x / 2, y) % 3) * 6);
    return tone(96, 88, 86, (int)(th(T_CAMPFIRE_OUT_TOP, x, y / 2) % 3) * 6 - 6);
}

/* wool in a dark colour: the same stitches, but by steps, or they'd vanish */
static uint16_t dark_wool_px(const uint8_t *k, int x, int y)
{
    int c = x & 3, d = c < 2 ? (y + c) & 3 : (y + 3 - c) & 3, v = d == 0 ? 26 : d == 1 ? 14 : d == 2 ? 2 : -10;
    return rgb(k[0] + v, k[1] + v, k[2] + v * 9 / 8);
}

static int art_block(int t, uint16_t out[256])
{
    static const uint8_t OAK[3] = { 190, 150, 94 }, OAK_BARK[3] = { 96, 72, 44 };
    const uint8_t *k = NULL, *bark = NULL;
    int i, deep = 16, clay = 0;
    if (t == T_LOG_TOP) { k = OAK; bark = OAK_BARK; }
    else if (t >= T_JUNGLE_SIDE && t < T_JUNGLE_SIDE + 33 && (t - T_JUNGLE_SIDE) % 11 == 1) {
        static const uint8_t DARK[3] = { 116, 82, 52 };  /* dark oak's planks are too dark to show rings */
        int j = (t - T_JUNGLE_SIDE) / 11;
        k = j == 2 ? DARK : WOOD15[j].plank; bark = WOOD15[j].bark; deep = j == 2 ? 24 : 16;
    } else if (t == T_TERRACOTTA || (t >= T_DYED_TERRACOTTA && t < T_DYED_TERRACOTTA + 16)) clay = 1;
    else if (t != T_FURNACE_FRONT && t != T_FURNACE_LIT && t != T_PISTON_FACE && t != T_STICKY_FACE && t != T_SNOW && t != T_CAMPFIRE_OUT_TOP
             && !(t >= T_DYED_WOOL && t < T_DYED_WOOL + 15)) return 0;
    if (t >= T_DYED_WOOL && t < T_DYED_WOOL + 15) {
        k = WOOL_RGB[t - T_DYED_WOOL + 1];
        if (k[0] * 2 + k[1] * 5 + k[2] > 8 * 72) return 0;   /* light enough for the old weave */
        for (i = 0; i < 256; i++) out[i] = dark_wool_px(k, i & 15, i >> 4);
        return 1;
    }
    for (i = 0; i < 256; i++) {
        int x = i & 15, y = i >> 4;
        if (clay) {
            uint8_t f[3];
            clay_rgb(t, f);
            out[i] = clay_px(x, y, f);
        } else if (k) out[i] = rings_px(t, x, y, k, bark, deep);
        else if (t == T_SNOW) out[i] = snow_px(x, y);
        else if (t == T_CAMPFIRE_OUT_TOP) out[i] = cold_fire_px(x, y);
        else if (t == T_FURNACE_FRONT || t == T_FURNACE_LIT) out[i] = furnace_px(x, y, t == T_FURNACE_LIT);
        else if (t == T_STICKY_FACE && x >= 3 && x <= 12 && y >= 3 && y <= 12) {
            int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;      /* a blob of slime, lit at its top left */
            out[i] = d > 110 ? plate_px(x, y) : dx + dy < -9 ? rgb(176, 236, 136) : d > 70 && dx + dy > 0 ? rgb(66, 136, 62) : rgb(114, 194, 92);
        } else out[i] = plate_px(x, y);
    }
    return 1;
}
