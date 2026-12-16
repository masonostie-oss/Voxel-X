/* Block registry, recipes and original procedural textures. SPDX-License-Identifier: MIT */
#include "core.h"
#include <stdio.h>
#include <string.h>

#define BLK(disp, idn, pr, sol, opq, em, top, side, bot, dr, hd, tl, tr) \
    { disp, idn, pr, sol, opq, em, { side, side, top, bot, side, side }, dr, hd, tl, tr, SHAPE_CUBE, 0, 0, 0 }
#define SHP(disp, idn, pr, tex, dr, hd, tl, tr, shape) \
    { disp, idn, pr, 1, 0, 0, { tex, tex, tex, tex, tex, tex }, dr, hd, tl, tr, shape, 0, 0, 0 }
/* 0.5: blocks with flags (falling, plants) */
#define BLF(disp, idn, sol, opq, top, side, bot, dr, hd, tl, tr, fl) \
    { disp, idn, NULL, sol, opq, 0, { side, side, top, bot, side, side }, dr, hd, tl, tr, SHAPE_CUBE, 0, 0, fl }
#define PLANT(disp, idn, tex, dr, fl) \
    { disp, idn, NULL, 0, 0, 0, { tex, tex, tex, tex, tex, tex }, dr, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT | (fl) }

BlockInfo BLOCKS[STATE_MAX] = {
    /*  display        file name         props          solid opaque emit top          side          bottom        drop        hard tool       tier */
    BLK("Air",         "air",            NULL,          0, 0,  0, 0,             0,             0,            B_AIR,      255, TOOL_NONE,   0),
    BLK("Stone",       "stone",          NULL,          1, 1,  0, T_STONE,       T_STONE,       T_STONE,      B_COBBLE,    15, TOOL_PICK,   1),
    BLK("Grass",       "grass_block",    NULL,          1, 1,  0, T_GRASS_TOP,   T_GRASS_SIDE,  T_DIRT,       B_DIRT,       6, TOOL_SHOVEL, 0),
    BLK("Dirt",        "dirt",           NULL,          1, 1,  0, T_DIRT,        T_DIRT,        T_DIRT,       B_DIRT,       5, TOOL_SHOVEL, 0),
    BLK("Cobble",      "cobblestone",    NULL,          1, 1,  0, T_COBBLE,      T_COBBLE,      T_COBBLE,     B_COBBLE,    20, TOOL_PICK,   1),
    BLK("Planks",      "oak_planks",     NULL,          1, 1,  0, T_PLANKS,      T_PLANKS,      T_PLANKS,     B_PLANKS,    20, TOOL_AXE,    0),
    BLK("Log",         "oak_log",        "axis=y",      1, 1,  0, T_LOG_TOP,     T_LOG_SIDE,    T_LOG_TOP,    B_LOG,       20, TOOL_AXE,    0),
    BLK("Leaves",      "oak_leaves",     NULL,          1, 0,  0, T_LEAVES,      T_LEAVES,      T_LEAVES,     B_AIR,        2, TOOL_NONE,   0),
    BLF("Sand",        "sand",           1, 1, T_SAND,          T_SAND,           T_SAND,          B_SAND,         5, TOOL_SHOVEL, 0, BF_FALLS),
    BLK("Water",       "water",          NULL,          0, 0,  0, T_WATER,       T_WATER,       T_WATER,      B_AIR,      255, TOOL_NONE,   0),
    BLK("Glass",       "glass",          NULL,          1, 0,  0, T_GLASS,       T_GLASS,       T_GLASS,      B_AIR,        3, TOOL_NONE,   0),
    BLK("Bedrock",     "bedrock",        NULL,          1, 1,  0, T_BEDROCK,     T_BEDROCK,     T_BEDROCK,    B_AIR,      255, TOOL_NONE,   0),
    BLK("Coal ore",    "coal_ore",       NULL,          1, 1,  0, T_COAL_ORE,    T_COAL_ORE,    T_COAL_ORE,   I_COAL,      30, TOOL_PICK,   1),
    BLK("Iron ore",    "iron_ore",       NULL,          1, 1,  0, T_IRON_ORE,    T_IRON_ORE,    T_IRON_ORE,   B_IRON_ORE,  30, TOOL_PICK,   2),
    BLK("Lamp",        "lamp",           NULL,          1, 1, 14, T_LAMP,        T_LAMP,        T_LAMP,       B_LAMP,       3, TOOL_NONE,   0),
    BLK("Brick",       "bricks",         NULL,          1, 1,  0, T_BRICK,       T_BRICK,       T_BRICK,      B_BRICK,     20, TOOL_PICK,   1),
    BLK("Crafting table", "crafting_table", NULL,       1, 1,  0, T_TABLE_TOP,   T_TABLE_SIDE,  T_PLANKS,     B_TABLE,     25, TOOL_AXE,    0),
    BLK("Furnace",     "furnace",        "facing=south", 1, 1, 0, T_FURNACE_TOP, T_FURNACE_SIDE, T_FURNACE_TOP, B_FURNACE, 35, TOOL_PICK,   1),
    BLK("Chest",       "chest",          "facing=south", 1, 1, 0, T_CHEST_TOP,   T_CHEST_SIDE,  T_CHEST_TOP,  B_CHEST,     25, TOOL_AXE,    0),
    SHP("Oak slab",          "oak_slab",           "type=bottom",  T_PLANKS,   B_PLANK_SLAB,    20, TOOL_AXE,  0, SHAPE_SLAB_LOW),
    SHP("Cobble slab",       "cobblestone_slab",   "type=bottom",  T_COBBLE,   B_COBBLE_SLAB,   20, TOOL_PICK, 1, SHAPE_SLAB_LOW),
    SHP("Oak stairs",        "oak_stairs",         "facing=south", T_PLANKS,   B_PLANK_STAIRS,  20, TOOL_AXE,  0, SHAPE_STAIRS_S),
    SHP("Cobble stairs",     "cobblestone_stairs", "facing=south", T_COBBLE,   B_COBBLE_STAIRS, 20, TOOL_PICK, 1, SHAPE_STAIRS_S),
    SHP("Oak door",          "oak_door",           "facing=south,half=lower,open=false", T_DOOR_LOW, B_DOOR, 30, TOOL_AXE, 0, SHAPE_PANEL_Z0),
    /*  display        file name         solid opaque top              side              bottom           drop          hard tool        tier flags */
    BLF("Gravel",      "gravel",         1, 1, T_GRAVEL,        T_GRAVEL,         T_GRAVEL,        B_GRAVEL,       6, TOOL_SHOVEL, 0, BF_FALLS),
    BLF("Sandstone",   "sandstone",      1, 1, T_SANDSTONE_TOP, T_SANDSTONE_SIDE, T_SANDSTONE_TOP, B_SANDSTONE,    8, TOOL_PICK,   1, 0),
    BLF("Gold ore",    "gold_ore",       1, 1, T_GOLD_ORE,      T_GOLD_ORE,       T_GOLD_ORE,      B_GOLD_ORE,    30, TOOL_PICK,   3, 0),
    BLF("Diamond ore", "diamond_ore",    1, 1, T_DIAMOND_ORE,   T_DIAMOND_ORE,    T_DIAMOND_ORE,   I_DIAMOND,     30, TOOL_PICK,   3, 0),
    { "Lava", "lava", NULL, 0, 1, 15, { T_LAVA, T_LAVA, T_LAVA, T_LAVA, T_LAVA, T_LAVA }, B_AIR, 255, TOOL_NONE, 0, SHAPE_CUBE, LIQ_LAVA, 0, 0 },
    BLF("Obsidian",    "obsidian",       1, 1, T_OBSIDIAN,      T_OBSIDIAN,       T_OBSIDIAN,      B_OBSIDIAN,   250, TOOL_PICK,   4, 0),
    BLF("Ice",         "ice",            1, 0, T_ICE,           T_ICE,            T_ICE,           B_AIR,          5, TOOL_PICK,   0, 0),
    BLF("Snow",        "snow_block",     1, 1, T_SNOW,          T_SNOW,           T_SNOW,          B_SNOW,         2, TOOL_SHOVEL, 0, 0),
    BLF("Cactus",      "cactus",         1, 1, T_CACTUS_TOP,    T_CACTUS_SIDE,    T_CACTUS_TOP,    B_CACTUS,       4, TOOL_NONE,   0, BF_PLANT),
    PLANT("Tall grass",  "tall_grass", T_TALL_GRASS, B_AIR,       BF_REPLACE),
    PLANT("Dandelion",   "dandelion",  T_DANDELION,  B_DANDELION, 0),
    PLANT("Rose",        "rose",       T_ROSE,       B_ROSE,      0),
    PLANT("Dead bush",   "dead_bush",  T_DEAD_BUSH,  B_AIR,       BF_REPLACE),
    /* 0.5.1: the rest of Beta's world. Lapis and redstone ore drop themselves until their uses arrive */
    BLK("Birch log",     "birch_log",      "axis=y",    1, 1,  0, T_LOG_TOP,      T_BIRCH_SIDE,    T_LOG_TOP,      B_BIRCH_LOG,  20, TOOL_AXE,  0),
    BLK("Birch leaves",  "birch_leaves",   NULL,        1, 0,  0, T_BIRCH_LEAVES, T_BIRCH_LEAVES,  T_BIRCH_LEAVES, B_AIR,         2, TOOL_NONE, 0),
    BLK("Spruce log",    "spruce_log",     "axis=y",    1, 1,  0, T_LOG_TOP,      T_SPRUCE_SIDE,   T_LOG_TOP,      B_SPRUCE_LOG, 20, TOOL_AXE,  0),
    BLK("Spruce leaves", "spruce_leaves",  NULL,        1, 0,  0, T_SPRUCE_LEAVES,T_SPRUCE_LEAVES, T_SPRUCE_LEAVES,B_AIR,         2, TOOL_NONE, 0),
    PLANT("Sugar cane",    "sugar_cane",     T_SUGAR_CANE,     B_SUGAR_CANE,     0),
    BLF("Pumpkin",       "pumpkin",        1, 1, T_PUMPKIN_TOP, T_PUMPKIN_SIDE, T_PUMPKIN_TOP, B_PUMPKIN,     10, TOOL_AXE,    0, 0),
    PLANT("Brown mushroom","brown_mushroom", T_BROWN_MUSHROOM, B_BROWN_MUSHROOM, 0),
    PLANT("Red mushroom",  "red_mushroom",   T_RED_MUSHROOM,   B_RED_MUSHROOM,   0),
    BLF("Clay",          "clay",           1, 1, T_CLAY,        T_CLAY,         T_CLAY,        B_CLAY,         6, TOOL_SHOVEL, 0, 0),
    BLF("Lapis ore",     "lapis_ore",      1, 1, T_LAPIS_ORE,   T_LAPIS_ORE,    T_LAPIS_ORE,   B_LAPIS_ORE,   30, TOOL_PICK,   2, 0),
    BLF("Redstone ore",  "redstone_ore",   1, 1, T_REDSTONE_ORE,T_REDSTONE_ORE, T_REDSTONE_ORE,B_REDSTONE_ORE,30, TOOL_PICK,   3, 0),
    { "Snow layer", "snow", NULL, 0, 0, 0, { T_SNOW, T_SNOW, T_SNOW, T_SNOW, T_SNOW, T_SNOW }, B_AIR, 1, TOOL_SHOVEL, 0, SHAPE_LAYER, 0, 0, BF_PLANT | BF_REPLACE },
    /* 0.6 */
    BLK("Wool",        "white_wool",     NULL,          1, 1,  0, T_WOOL,        T_WOOL,        T_WOOL,       B_WOOL,       8, TOOL_NONE,   0),
    BLK("Mossy cobble","mossy_cobblestone", NULL,       1, 1,  0, T_MOSSY_COBBLE,T_MOSSY_COBBLE,T_MOSSY_COBBLE,B_MOSSY_COBBLE,20, TOOL_PICK, 1),
    BLK("Spawner",     "spawner",        NULL,          1, 0,  0, T_SPAWNER,     T_SPAWNER,     T_SPAWNER,    B_AIR,       50, TOOL_PICK,   1),
};
int STATE_COUNT = B_COUNT;

/* extra states: a copy of the default state with different properties and faces */
/* boxes in quarter blocks. Stairs climb toward their facing (the way the player looked when placing).
 * Door panels: a closed door stands on the side nearest the player who placed it */
const Shape SHAPES[SHAPE_COUNT] = {
    { 1, { { 0, 0, 0, 4, 4, 4 } } },
    { 1, { { 0, 0, 0, 4, 2, 4 } } },
    { 1, { { 0, 2, 0, 4, 4, 4 } } },
    { 2, { { 0, 0, 0, 4, 2, 4 }, { 0, 2, 0, 4, 4, 2 } } },   /* north: -z */
    { 2, { { 0, 0, 0, 4, 2, 4 }, { 0, 2, 2, 4, 4, 4 } } },   /* south: +z */
    { 2, { { 0, 0, 0, 4, 2, 4 }, { 2, 2, 0, 4, 4, 4 } } },   /* east: +x */
    { 2, { { 0, 0, 0, 4, 2, 4 }, { 0, 2, 0, 2, 4, 4 } } },   /* west: -x */
    { 1, { { 0, 0, 0, 4, 4, 1 } } },
    { 1, { { 0, 0, 3, 4, 4, 4 } } },
    { 1, { { 0, 0, 0, 1, 4, 4 } } },
    { 1, { { 3, 0, 0, 4, 4, 4 } } },
    { 2, { { 0, 0, 2, 4, 4, 2 }, { 2, 0, 0, 2, 4, 4 } } },   /* plants: two crossed planes, drawn from both sides */
    { 1, { { 0, 0, 0, 4, 1, 4 } } },                         /* flowing liquid, thin */
    { 1, { { 0, 0, 0, 4, 2, 4 } } },
    { 1, { { 0, 0, 0, 4, 3, 4 } } },
    { 1, { { 0, 0, 0, 4, 1, 4 } } },                         /* a thin layer of snow */
};

static const char *const FACING[4] = { "south", "north", "east", "west" };

static BlockInfo *add_state(bid_t base, const char *props)
{
    BlockInfo *b = &BLOCKS[STATE_COUNT++];
    *b = BLOCKS[base];
    b->props = props;
    return b;
}

/* states of the 0.4.1 blocks: slab tops, stair facings, doors, lit furnaces */
static void shaped_states(void)
{
    static const uint8_t STAIR[4] = { SHAPE_STAIRS_S, SHAPE_STAIRS_N, SHAPE_STAIRS_E, SHAPE_STAIRS_W };
    static const uint8_t SHUT[4] = { SHAPE_PANEL_Z0, SHAPE_PANEL_Z3, SHAPE_PANEL_X0, SHAPE_PANEL_X3 };
    static const uint8_t OPEN[4] = { SHAPE_PANEL_X0, SHAPE_PANEL_X3, SHAPE_PANEL_Z3, SHAPE_PANEL_Z0 };
    static const uint8_t FRONT[4] = { 4, 5, 0, 1 };
    static char door[16][48], stairs[4][16], lit[4][32];
    int f, h, o, k = 0;
    add_state(B_PLANK_SLAB, "type=top")->shape = SHAPE_SLAB_HIGH;
    add_state(B_COBBLE_SLAB, "type=top")->shape = SHAPE_SLAB_HIGH;
    for (f = 1; f < 4; f++) {
        snprintf(stairs[f], sizeof(stairs[f]), "facing=%s", FACING[f]);
        add_state(B_PLANK_STAIRS, stairs[f])->shape = STAIR[f];
        add_state(B_COBBLE_STAIRS, stairs[f])->shape = STAIR[f];
    }
    for (f = 0; f < 4; f++) for (h = 0; h < 2; h++) for (o = 0; o < 2; o++, k++) {
        BlockInfo *b;
        if (!f && !h && !o) continue;                   /* the default state */
        snprintf(door[k], sizeof(door[k]), "facing=%s,half=%s,open=%s", FACING[f], h ? "upper" : "lower", o ? "true" : "false");
        b = add_state(B_DOOR, door[k]);
        b->shape = o ? OPEN[f] : SHUT[f];
        if (h) memset(b->tex, T_DOOR_TOP, 6);
    }
    for (f = 0; f < 4; f++) {
        BlockInfo *b;
        snprintf(lit[f], sizeof(lit[f]), "facing=%s,lit=true", FACING[f]);
        b = add_state(B_FURNACE, lit[f]);
        b->tex[0] = b->tex[1] = b->tex[4] = b->tex[5] = T_FURNACE_SIDE;
        b->tex[FRONT[f]] = T_FURNACE_LIT;
        b->emit = 13;
    }
}

/* water and lava: level=1..7 flowing (lower as they spread), level=8 falling; the default state is the source */
static bid_t LIQUID[3][9];

int liquid_state(int liquid, int level)
{
    registry_init();
    if (liquid < LIQ_WATER || liquid > LIQ_LAVA || level < 0 || level > 8) return B_AIR;
    return LIQUID[liquid][level];
}

static void world_states(void)
{
    static char lv[9][12];
    int l, k;
    BlockInfo *b = add_state(B_GRASS, "snowy=true");
    b->tex[0] = b->tex[1] = b->tex[4] = b->tex[5] = T_GRASS_SNOW;
    b->tex[2] = T_SNOW;
    BLOCKS[B_WATER].liquid = LIQ_WATER;
    LIQUID[LIQ_WATER][0] = B_WATER;
    LIQUID[LIQ_LAVA][0] = B_LAVA;
    for (k = LIQ_WATER; k <= LIQ_LAVA; k++) for (l = 1; l <= 8; l++) {
        snprintf(lv[l], sizeof(lv[l]), "level=%d", l);
        b = add_state(k == LIQ_WATER ? B_WATER : B_LAVA, lv[l]);
        b->level = (uint8_t)l;
        b->shape = l == 8 ? SHAPE_CUBE : l <= 2 ? SHAPE_FLUID_3 : l <= 5 ? SHAPE_FLUID_2 : SHAPE_FLUID_1;
        b->solid = 0;
        if (b->shape) b->opaque = 0;       /* thin lava lets you see what is behind it */
        LIQUID[k][l] = (bid_t)(b - BLOCKS);
    }
}

void registry_init(void)
{
    enum { S = T_FURNACE_SIDE, F = T_FURNACE_FRONT, U = T_FURNACE_TOP, C = T_CHEST_SIDE, K = T_CHEST_FRONT, V = T_CHEST_TOP };
    static const struct { bid_t base; const char *props; uint8_t tex[6]; } X[] = {
        { B_LOG, "axis=x", { T_LOG_TOP, T_LOG_TOP, T_LOG_SIDE, T_LOG_SIDE, T_LOG_SIDE, T_LOG_SIDE } },
        { B_LOG, "axis=z", { T_LOG_SIDE, T_LOG_SIDE, T_LOG_SIDE, T_LOG_SIDE, T_LOG_TOP, T_LOG_TOP } },
        { B_BIRCH_LOG,  "axis=x", { T_LOG_TOP, T_LOG_TOP, T_BIRCH_SIDE, T_BIRCH_SIDE, T_BIRCH_SIDE, T_BIRCH_SIDE } },
        { B_BIRCH_LOG,  "axis=z", { T_BIRCH_SIDE, T_BIRCH_SIDE, T_BIRCH_SIDE, T_BIRCH_SIDE, T_LOG_TOP, T_LOG_TOP } },
        { B_SPRUCE_LOG, "axis=x", { T_LOG_TOP, T_LOG_TOP, T_SPRUCE_SIDE, T_SPRUCE_SIDE, T_SPRUCE_SIDE, T_SPRUCE_SIDE } },
        { B_SPRUCE_LOG, "axis=z", { T_SPRUCE_SIDE, T_SPRUCE_SIDE, T_SPRUCE_SIDE, T_SPRUCE_SIDE, T_LOG_TOP, T_LOG_TOP } },
        /* faces: +x -x +y -y +z -z. south = front on +z */
        { B_FURNACE, "facing=north", { S, S, U, U, S, F } },
        { B_FURNACE, "facing=east",  { F, S, U, U, S, S } },
        { B_FURNACE, "facing=west",  { S, F, U, U, S, S } },
        { B_CHEST,   "facing=north", { C, C, V, V, C, K } },
        { B_CHEST,   "facing=east",  { K, C, V, V, C, C } },
        { B_CHEST,   "facing=west",  { C, K, V, V, C, C } },
    };
    unsigned i;
    if (STATE_COUNT != B_COUNT) return;
    BLOCKS[B_FURNACE].tex[4] = T_FURNACE_FRONT;
    BLOCKS[B_CHEST].tex[4] = T_CHEST_FRONT;
    for (i = 0; i < sizeof(X) / sizeof(X[0]); i++) {
        BlockInfo *b = &BLOCKS[STATE_COUNT++];
        *b = BLOCKS[X[i].base];
        b->props = X[i].props;
        memcpy(b->tex, X[i].tex, 6);
    }
    shaped_states();
    world_states();
}

int state_base(bid_t id)
{
    int i;
    registry_init();
    if (id < B_COUNT || id >= STATE_COUNT) return id < STATE_COUNT ? id : B_AIR;
    for (i = 1; i < B_COUNT; i++) if (BLOCKS[i].id_name == BLOCKS[id].id_name) return i;
    return B_AIR;
}

int state_with(bid_t base, const char *props)
{
    int i;
    registry_init();
    if (BLOCKS[base].props && !strcmp(BLOCKS[base].props, props)) return base;
    for (i = B_COUNT; i < STATE_COUNT; i++)
        if (BLOCKS[i].id_name == BLOCKS[base].id_name && BLOCKS[i].props && !strcmp(BLOCKS[i].props, props)) return i;
    return base;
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
        case T_TABLE_TOP:
            c = (x == 0 || y == 0 || x == 15 || y == 15 || x == 7 || y == 7) ? rgb(96, 70, 40)
                                                                            : speck(t, x / 3, y, 176, 138, 82, 10);
            break;
        case T_TABLE_SIDE:
            if (y < 3) c = speck(t, x, y, 150, 112, 66, 8);
            else if ((x >= 3 && x <= 5) || (x >= 10 && x <= 12)) c = rgb(70, 60, 56);   /* tools on the wall */
            else c = speck(t, x / 3, y, 166, 128, 76, 10);
            break;
        case T_FURNACE_FRONT:
            if (x >= 4 && x <= 11 && y >= 8 && y <= 13) c = (y == 13 || x == 4 || x == 11) ? rgb(60, 60, 62) : rgb(24, 20, 20);
            else c = speck(T_COBBLE, x / 2, y / 2, 118, 118, 120, 16);
            break;
        case T_FURNACE_SIDE:
        case T_FURNACE_TOP:
            c = (t == T_FURNACE_TOP && (x == 0 || y == 0 || x == 15 || y == 15)) ? rgb(80, 80, 82)
                                                                                : speck(T_COBBLE, x / 2, y / 2, 118, 118, 120, 16);
            break;
        case T_FURNACE_LIT:
            if (x >= 4 && x <= 11 && y >= 8 && y <= 13)
                c = (y == 13 || x == 4 || x == 11) ? rgb(60, 60, 62) : speck(t, x, y, 250, (y & 1) ? 150 : 200, 40, 30);
            else c = speck(T_COBBLE, x / 2, y / 2, 118, 118, 120, 16);
            break;
        case T_DOOR_LOW:
        case T_DOOR_TOP:
            if (x == 0 || x == 15 || y == 0 || y == 15) c = rgb(96, 70, 40);
            else if (t == T_DOOR_TOP && x >= 3 && x <= 12 && y >= 3 && y <= 12 && x != 7 && x != 8 && y != 7 && y != 8) c = 0;
            else if (t == T_DOOR_LOW && x == 12 && y >= 1 && y <= 2) c = rgb(60, 60, 64);   /* the handle */
            else c = speck(t, x / 3, y, 176, 138, 82, 10);
            break;
        case T_CHEST_FRONT:
        case T_CHEST_SIDE:
        case T_CHEST_TOP:
            if (x == 0 || y == 0 || x == 15 || y == 15) c = rgb(78, 52, 26);
            else if (t != T_CHEST_TOP && y == 6) c = rgb(78, 52, 26);
            else if (t == T_CHEST_FRONT && x >= 7 && x <= 8 && y >= 5 && y <= 8) c = rgb(200, 200, 206);
            else c = speck(t, x / 3, y, 160, 108, 52, 10);
            break;
        case T_GRAVEL: {
            uint32_t g = th(t, x / 2, y / 2) % 5;
            c = speck(t, x, y, g == 0 ? 96 : g == 1 ? 150 : 124, g == 0 ? 90 : g == 1 ? 140 : 118, g == 0 ? 88 : g == 1 ? 132 : 116, 10);
        } break;
        case T_SANDSTONE_TOP:  c = speck(t, x, y, 214, 200, 146, 8); break;
        case T_SANDSTONE_SIDE: c = (y % 5 == 4) ? speck(t, x, y, 186, 168, 116, 6) : speck(t, x, y / 2, 214, 200, 146, 8); break;
        case T_GOLD_ORE:
        case T_DIAMOND_ORE:
            c = speck(T_STONE, x / 2, y, 128, 128, 132, 14);
            if (th(t, x / 3, y / 3) % 4 == 0 && h % 4 != 0)
                c = (t == T_GOLD_ORE) ? speck(t, x, y, 246, 214, 60, 14) : speck(t, x, y, 110, 230, 226, 14);
            break;
        case T_LAVA:      c = speck(t, x / 2, (y + x / 3) / 2, 230, (th(t, x / 3, y / 3) & 1) ? 120 : 70, 20, 20); break;
        case T_OBSIDIAN:  c = speck(t, x / 2, y / 2, (h % 7 == 0) ? 70 : 30, 20, (h % 7 == 0) ? 90 : 44, 8); break;
        case T_ICE:       c = (x + y == 11 || x + y == 13) && x > 4 ? rgb(230, 244, 255) : speck(t, x / 4, y / 4, 150, 186, 240, 8); break;
        case T_SNOW:      c = speck(t, x, y, 238, 244, 250, 6); break;
        case T_GRASS_SNOW:
            c = (y < 3 + (int)(th(t, x, 0) % 3)) ? speck(t, x, y, 238, 244, 250, 6) : speck(t, x, y, 134, 96, 66, 16);
            break;
        case T_CACTUS_SIDE:
            c = (x == 0 || x == 15) ? rgb(30, 80, 30) : (x % 5 == 2 && y % 4 == 1) ? rgb(220, 220, 180) : speck(t, x / 2, y, 60, 130, 50, 12);
            break;
        case T_CACTUS_TOP:
            c = (x == 0 || y == 0 || x == 15 || y == 15) ? rgb(30, 80, 30) : speck(t, x, y, 90, 150, 70, 10);
            break;
        case T_TALL_GRASS: {
            int blade = (int)(th(t, x, 0) % 9);                           /* how tall this column's blade is */
            c = (x % 2 == 0 && 15 - y < 5 + blade) ? speck(t, x, y, 80, 150, 56, 20) : 0;
        } break;
        case T_DANDELION:
        case T_ROSE:
            if (x == 7 && y >= 7) c = rgb(50, 120, 40);                   /* the stem */
            else if ((x == 6 || x == 9) && y == 11) c = rgb(60, 140, 46); /* leaves */
            else if (y >= 2 && y <= 6 && x >= 5 && x <= 9 && !((x == 5 || x == 9) && (y == 2 || y == 6)))
                c = t == T_DANDELION ? speck(t, x, y, 250, 220, 40, 14) : speck(t, x, y, 210, 30, 30, 14);
            else c = 0;
            break;
        case T_DEAD_BUSH:
            c = ((y >= 9 && (x == 7 || x == 8)) || (y >= 4 && y < 9 && (x - 7 == 9 - y || 8 - x == 9 - y)) ||
                 (y >= 2 && y < 6 && (x == 3 || x == 12))) ? rgb(130, 96, 50) : 0;
            break;
        case T_SUGAR_CANE:                                            /* three stalks with joints */
            if (x == 3 || x == 8 || x == 12) c = ((y + x) % 6 == 0) ? rgb(150, 190, 110) : speck(t, x, y, 120, 180, 90, 12);
            else if ((x == 4 || x == 9 || x == 13) && (y + x) % 6 == 1) c = rgb(100, 160, 70);
            else c = 0;
            break;
        case T_BROWN_MUSHROOM:
        case T_RED_MUSHROOM:
            if (x >= 7 && x <= 8 && y >= 10) c = rgb(220, 210, 190);     /* the stem */
            else if (y >= 6 && y <= 9 && x >= 4 && x <= 11 && !((x == 4 || x == 11) && y == 6)) {
                if (t == T_RED_MUSHROOM) c = (th(t, x, y) % 5 == 0) ? rgb(240, 240, 240) : speck(t, x, y, 200, 30, 30, 10);
                else c = speck(t, x, y, 150, 110, 80, 10);
            } else c = 0;
            break;
        case T_BIRCH_SIDE:
            c = (th(t, x / 3, y / 2) % 7 == 0) ? rgb(50, 50, 46) : speck(t, x, y / 4, 216, 214, 204, 8);
            break;
        case T_BIRCH_LEAVES:
            c = (h % 6 == 0) ? 0 : speck(t, x, y, 96, 140, 60, 24);
            break;
        case T_SPRUCE_SIDE: c = speck(t, x, y / 5, (x % 3 == 0) ? 52 : 82, (x % 3 == 0) ? 36 : 58, 30, 8); break;
        case T_SPRUCE_LEAVES:
            c = (h % 7 == 0) ? 0 : speck(t, x, y, 40, 80, 52, 18);
            break;
        case T_PUMPKIN_TOP:
            if (x >= 7 && x <= 8 && y >= 7 && y <= 8) c = rgb(90, 80, 30);   /* the stalk */
            else c = speck(t, x, y, 214, 120, 24, 12);
            break;
        case T_PUMPKIN_SIDE: c = (x % 4 == 0) ? speck(t, x, y, 170, 88, 16, 8) : speck(t, x, y, 220, 128, 28, 10); break;
        case T_CLAY:         c = speck(t, x / 2, y / 2, 160, 166, 178, 8); break;
        case T_LAPIS_ORE:
        case T_REDSTONE_ORE:
            c = speck(T_STONE, x / 2, y, 128, 128, 132, 14);
            if (th(t, x / 3, y / 3) % 4 == 0 && h % 4 != 0)
                c = (t == T_LAPIS_ORE) ? speck(t, x, y, 30, 60, 170, 14) : speck(t, x, y, 200, 20, 20, 14);
            break;
        case T_WOOL:         c = speck(t, x / 2, y / 2, 226, 226, 222, 10); break;
        case T_MOSSY_COBBLE: {
            int cx = (x + ((y / 4) & 1) * 3) % 6, edge = (cx == 0) || (y % 4 == 0);
            c = edge ? speck(t, x, y, 78, 78, 80, 8) : speck(t, x / 2, y / 2, 138, 138, 140, 20);
            if (th(t, x / 3, y / 2) % 3 == 0) c = speck(t, x, y, 70, 118, 60, 14);   /* moss in the cracks and on the stones */
        } break;
        case T_SPAWNER:                                                  /* a dark iron cage you can see into */
            if (x == 0 || y == 0 || x == 15 || y == 15 || x % 5 == 0 || y % 5 == 0) c = speck(t, x, y, 44, 50, 62, 8);
            else if ((x + y) % 7 == 0) c = rgb(70, 82, 104);
            else c = 0;
            break;
        default:          c = rgb(255, 0, 255); break;
        }
        out[y * 16 + x] = c;
    }
}
