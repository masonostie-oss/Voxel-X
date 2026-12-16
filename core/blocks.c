/* Block registry, recipes and original procedural textures. SPDX-License-Identifier: MIT */
#include "core.h"
#include "sintab.h"
#include <stdio.h>
#include <string.h>

fx32 fx_sin(uint16_t a) { return SINTAB[a >> 6]; }
fx32 fx_cos(uint16_t a) { return SINTAB[(uint16_t)(a + 16384u) >> 6]; }

#define BLK(disp, idn, pr, sol, opq, em, top, side, bot, dr) \
    { disp, idn, pr, sol, opq, em, { side, side, top, bot, side, side }, dr }

BlockInfo BLOCKS[STATE_MAX] = {
    /*  display     file name      props     solid opaque emit top          side          bottom        drop */
    BLK("Air",      "air",         NULL,     0, 0,  0, 0,           0,            0,           B_AIR),
    BLK("Stone",    "stone",       NULL,     1, 1,  0, T_STONE,     T_STONE,      T_STONE,     B_COBBLE),
    BLK("Grass",    "grass_block", NULL,     1, 1,  0, T_GRASS_TOP, T_GRASS_SIDE, T_DIRT,      B_DIRT),
    BLK("Dirt",     "dirt",        NULL,     1, 1,  0, T_DIRT,      T_DIRT,       T_DIRT,      B_DIRT),
    BLK("Cobble",   "cobblestone", NULL,     1, 1,  0, T_COBBLE,    T_COBBLE,     T_COBBLE,    B_COBBLE),
    BLK("Planks",   "oak_planks",  NULL,     1, 1,  0, T_PLANKS,    T_PLANKS,     T_PLANKS,    B_PLANKS),
    BLK("Log",      "oak_log",     "axis=y", 1, 1,  0, T_LOG_TOP,   T_LOG_SIDE,   T_LOG_TOP,   B_LOG),
    BLK("Leaves",   "oak_leaves",  NULL,     1, 0,  0, T_LEAVES,    T_LEAVES,     T_LEAVES,    B_LEAVES),
    BLK("Sand",     "sand",        NULL,     1, 1,  0, T_SAND,      T_SAND,       T_SAND,      B_SAND),
    BLK("Water",    "water",       NULL,     0, 0,  0, T_WATER,     T_WATER,      T_WATER,     B_AIR),
    BLK("Glass",    "glass",       NULL,     1, 0,  0, T_GLASS,     T_GLASS,      T_GLASS,     B_GLASS),
    BLK("Bedrock",  "bedrock",     NULL,     1, 1,  0, T_BEDROCK,   T_BEDROCK,    T_BEDROCK,   B_AIR),
    BLK("Coal ore", "coal_ore",    NULL,     1, 1,  0, T_COAL_ORE,  T_COAL_ORE,   T_COAL_ORE,  B_COAL_ORE),
    BLK("Iron ore", "iron_ore",    NULL,     1, 1,  0, T_IRON_ORE,  T_IRON_ORE,   T_IRON_ORE,  B_IRON_ORE),
    BLK("Lamp",     "lamp",        NULL,     1, 1, 14, T_LAMP,      T_LAMP,       T_LAMP,      B_LAMP),
    BLK("Brick",    "bricks",      NULL,     1, 1,  0, T_BRICK,     T_BRICK,      T_BRICK,     B_BRICK),
};
int STATE_COUNT = B_COUNT;

/* extra states: a copy of the default state with different properties and faces */
void registry_init(void)
{
    static const struct { bid_t base; const char *props; uint8_t tex[6]; } V[] = {
        { B_LOG, "axis=x", { T_LOG_TOP, T_LOG_TOP, T_LOG_SIDE, T_LOG_SIDE, T_LOG_SIDE, T_LOG_SIDE } },
        { B_LOG, "axis=z", { T_LOG_SIDE, T_LOG_SIDE, T_LOG_SIDE, T_LOG_SIDE, T_LOG_TOP, T_LOG_TOP } },
    };
    unsigned i;
    if (STATE_COUNT != B_COUNT) return;
    for (i = 0; i < sizeof(V) / sizeof(V[0]); i++) {
        BlockInfo *b = &BLOCKS[STATE_COUNT++];
        *b = BLOCKS[V[i].base];
        b->props = V[i].props;
        memcpy(b->tex, V[i].tex, 6);
        b->drop = V[i].base;
    }
}

/* stored names, built once so section loads can compare strings instead of formatting them */
static char NAMES[STATE_MAX][48];
static int names_built;

static void build_names(void)
{
    int i;
    registry_init();
    if (names_built == STATE_COUNT) return;
    for (i = 0; i < STATE_COUNT; i++) {
        const BlockInfo *b = &BLOCKS[i];
        int len = b->props ? snprintf(NAMES[i], sizeof(NAMES[i]), "%s[%s]", b->id_name, b->props)
                           : snprintf(NAMES[i], sizeof(NAMES[i]), "%s", b->id_name);
        if (len < 0 || (size_t)len >= sizeof(NAMES[i])) NAMES[i][0] = 0;
    }
    names_built = STATE_COUNT;
}

int state_name(bid_t id, char *out, size_t n)
{
    size_t len;
    build_names();
    if (id >= STATE_COUNT) return -1;
    len = strlen(NAMES[id]);
    if (len >= n) return -1;
    memcpy(out, NAMES[id], len + 1);
    return (int)len;
}

int state_from_name(const char *name)
{
    int i;
    build_names();
    for (i = 0; i < STATE_COUNT; i++)
        if (!strcmp(NAMES[i], name)) return i;
    return -1;
}


const uint8_t HOTBAR[HOTBAR_N] = {
    B_GRASS, B_DIRT, B_STONE, B_COBBLE, B_LOG, B_PLANKS,
    B_LEAVES, B_SAND, B_GLASS, B_BRICK, B_LAMP, B_COAL_ORE
};

const Recipe RECIPES[RECIPE_N] = {
    { "4 Planks  <  1 Log",            B_LOG,    1, B_AIR,    0, B_PLANKS, 4 },
    { "4 Lamp    <  1 Coal + 1 Planks", B_COAL_ORE, 1, B_PLANKS, 1, B_LAMP,   4 },
    { "1 Glass   <  1 Sand + 1 Coal",  B_SAND,   1, B_COAL_ORE, 1, B_GLASS, 1 },
    { "1 Stone   <  1 Cobble + 1 Coal", B_COBBLE, 1, B_COAL_ORE, 1, B_STONE, 1 },
    { "4 Brick   <  2 Stone + 2 Dirt", B_STONE,  2, B_DIRT,   2, B_BRICK,  4 },
};

int craft(Inventory *inv, int r)
{
    const Recipe *k;
    if (r < 0 || r >= RECIPE_N) return 0;
    k = &RECIPES[r];
    if (inv->count[k->in1] < k->n1) return 0;
    if (k->in2 != B_AIR && inv->count[k->in2] < k->n2) return 0;
    if (inv->count[k->out] + k->nout > 999) return 0;
    inv->count[k->in1] = (uint16_t)(inv->count[k->in1] - k->n1);
    if (k->in2 != B_AIR) inv->count[k->in2] = (uint16_t)(inv->count[k->in2] - k->n2);
    inv->count[k->out] = (uint16_t)(inv->count[k->out] + k->nout);
    return 1;
}

/* ---- textures ---- */
static uint32_t th(int t, int x, int y)
{
    uint32_t h = (uint32_t)t * 374761393u + (uint32_t)x * 668265263u + (uint32_t)y * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static uint16_t rgb(int r, int g, int b)
{
    if (r < 0) r = 0;
    if (r > 255) r = 255;
    if (g < 0) g = 0;
    if (g > 255) g = 255;
    if (b < 0) b = 0;
    if (b > 255) b = 255;
    return (uint16_t)(0x8000 | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3));
}
static uint16_t speck(int t, int x, int y, int r, int g, int b, int amp)
{
    int n = (int)(th(t, x, y) % (uint32_t)(2 * amp + 1)) - amp;
    return rgb(r + n, g + n, b + n);
}

void tex_generate(int t, uint16_t out[256])
{
    int x, y;
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        uint16_t c;
        uint32_t h = th(t, x, y);
        switch (t) {
        case T_STONE:     c = speck(t, x / 2, y, 128, 128, 132, 14); break;
        case T_GRASS_TOP: c = speck(t, x, y, 88, 158, 62, 22); break;
        case T_GRASS_SIDE:
            c = (y < 3 + (int)(th(t, x, 0) % 3)) ? speck(t, x, y, 88, 158, 62, 18)
                                                 : speck(t, x, y, 134, 96, 66, 16);
            break;
        case T_DIRT:      c = speck(t, x, y, 134, 96, 66, 20); break;
        case T_COBBLE: {
            int cx = (x + ((y / 4) & 1) * 3) % 6, edge = (cx == 0) || (y % 4 == 0);
            c = edge ? speck(t, x, y, 78, 78, 80, 8) : speck(t, x / 2, y / 2, 138, 138, 140, 20);
        } break;
        case T_PLANKS:
            if (y % 4 == 3 || x == (y / 4) * 5 % 16) c = rgb(110, 84, 48);
            else c = speck(t, x / 3, y, 176, 138, 82, 10);
            break;
        case T_LOG_SIDE:  c = speck(t, x, y / 5, (x % 4 == 0) ? 74 : 112, (x % 4 == 0) ? 54 : 84, 48, 10); break;
        case T_LOG_TOP: {
            int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
            if (x == 0 || y == 0 || x == 15 || y == 15) c = rgb(100, 76, 46);
            else c = speck(t, x, y, ((d / 40) & 1) ? 150 : 180, ((d / 40) & 1) ? 116 : 142, 86, 6);
        } break;
        case T_LEAVES:
            c = (h % 6 == 0) ? 0 : speck(t, x, y, 56, 118, 44, 28);
            break;
        case T_SAND:      c = speck(t, x, y, 218, 204, 150, 12); break;
        case T_WATER:     c = speck(t, x / 4, y, 52, 100, 200, 10); break;
        case T_GLASS:
            if (x == 0 || y == 0 || x == 15 || y == 15) c = rgb(200, 232, 240);
            else if ((x + y == 7 || x + y == 9) && x < 7) c = rgb(235, 250, 255);
            else c = 0;
            break;
        case T_BEDROCK:   c = speck(t, x / 2, y / 2, 70, 70, 74, 34); break;
        case T_COAL_ORE:
        case T_IRON_ORE:
            c = speck(T_STONE, x / 2, y, 128, 128, 132, 14);
            if (th(t, x / 3, y / 3) % 4 == 0 && h % 4 != 0)
                c = (t == T_COAL_ORE) ? speck(t, x, y, 36, 36, 40, 10) : speck(t, x, y, 216, 170, 130, 14);
            break;
        case T_LAMP:
            if (x == 0 || y == 0 || x == 15 || y == 15 || x == 7 || y == 7) c = rgb(120, 84, 40);
            else c = speck(t, x, y, 252, 220, 130, 18);
            break;
        case T_BRICK: {
            int off = ((y / 4) & 1) * 4;
            c = (y % 4 == 3 || (x + off) % 8 == 7) ? rgb(186, 176, 166) : speck(t, x, y, 156, 76, 60, 12);
        } break;
        default:          c = rgb(255, 0, 255); break;
        }
        out[y * 16 + x] = c;
    }
}
