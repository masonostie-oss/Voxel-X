/* Block registry, recipes and original procedural textures. SPDX-License-Identifier: MIT */
#include "core.h"
#include <stdio.h>
#include <string.h>

/* 1.3.1: every face one texture (textures are 16 bits now, so a memset of bytes no longer does it) */
static void tex_all(BlockInfo *b, int t) { int f; for (f = 0; f < 6; f++) b->tex[f] = (uint16_t)t; }

#define BLK(disp, idn, pr, sol, opq, em, top, side, bot, dr, hd, tl, tr) \
    { disp, idn, pr, sol, opq, em, { side, side, top, bot, side, side }, dr, hd, tl, tr, SHAPE_CUBE, 0, 0, 0 }
#define SHP(disp, idn, pr, tex, dr, hd, tl, tr, shape) \
    { disp, idn, pr, 1, 0, 0, { tex, tex, tex, tex, tex, tex }, dr, hd, tl, tr, shape, 0, 0, 0 }
/* 0.5: blocks with flags (falling, plants) */
#define BLF(disp, idn, sol, opq, top, side, bot, dr, hd, tl, tr, fl) \
    { disp, idn, NULL, sol, opq, 0, { side, side, top, bot, side, side }, dr, hd, tl, tr, SHAPE_CUBE, 0, 0, fl }
/* 0.7: redstone parts. They hold on to a block (BF_ATTACH), never collide, and a liquid washes them away */
#define RS(disp, idn, pr, em, tex, dr, hd, shape) \
    { disp, idn, pr, 0, 0, em, { tex, tex, tex, tex, tex, tex }, dr, hd, TOOL_NONE, 0, shape, 0, 0, BF_ATTACH }
#define PLANT(disp, idn, tex, dr, fl) \
    { disp, idn, NULL, 0, 0, 0, { tex, tex, tex, tex, tex, tex }, dr, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT | (fl) }

BlockInfo BLOCKS[STATE_MAX] = {
    /*  display        file name         props          solid opaque emit top          side          bottom        drop        hard tool       tier */
    BLK("Air",         "air",            NULL,          0, 0,  0, 0,             0,             0,            B_AIR,      255, TOOL_NONE,   0),
    BLK("Stone",       "stone",          NULL,          1, 1,  0, T_STONE,       T_STONE,       T_STONE,      B_COBBLE,    15, TOOL_PICK,   1),
    BLK("Grass",       "grass_block",    NULL,          1, 1,  0, T_GRASS_TOP,   T_GRASS_SIDE,  T_DIRT,       B_DIRT,       6, TOOL_SHOVEL, 0),
    BLK("Dirt",        "dirt",           NULL,          1, 1,  0, T_DIRT,        T_DIRT,        T_DIRT,       B_DIRT,       5, TOOL_SHOVEL, 0),
    BLK("Cobble",      "cobblestone",    NULL,          1, 1,  0, T_COBBLE,      T_COBBLE,      T_COBBLE,     B_COBBLE,    20, TOOL_PICK,   1),
    BLK("Oak planks",  "oak_planks",     NULL,          1, 1,  0, T_PLANKS,      T_PLANKS,      T_PLANKS,     B_PLANKS,    20, TOOL_SAW,    0),
    BLK("Log",         "oak_log",        "axis=y",      1, 1,  0, T_LOG_TOP,     T_LOG_SIDE,    T_LOG_TOP,    B_LOG,       20, TOOL_SAW,    0),
    BLK("Leaves",      "oak_leaves",     NULL,          1, 0,  0, T_LEAVES,      T_LEAVES,      T_LEAVES,     B_AIR,        2, TOOL_NONE,   0),
    BLF("Sand",        "sand",           1, 1, T_SAND,          T_SAND,           T_SAND,          B_SAND,         5, TOOL_SHOVEL, 0, BF_FALLS),
    BLK("Water",       "water",          NULL,          0, 0,  0, T_WATER,       T_WATER,       T_WATER,      B_AIR,      255, TOOL_NONE,   0),
    BLK("Glass",       "glass",          NULL,          1, 0,  0, T_GLASS,       T_GLASS,       T_GLASS,      B_AIR,        3, TOOL_NONE,   0),
    BLK("Bedrock",     "bedrock",        NULL,          1, 1,  0, T_BEDROCK,     T_BEDROCK,     T_BEDROCK,    B_AIR,      255, TOOL_NONE,   0),
    BLK("Coal ore",    "coal_ore",       NULL,          1, 1,  0, T_COAL_ORE,    T_COAL_ORE,    T_COAL_ORE,   I_COAL,      30, TOOL_PICK,   1),
    BLK("Iron ore",    "iron_ore",       NULL,          1, 1,  0, T_IRON_ORE,    T_IRON_ORE,    T_IRON_ORE,   I_RAW_IRON,  30, TOOL_PICK,   2),
    BLK("Lamp",        "lamp",           NULL,          1, 1, 14, T_LAMP,        T_LAMP,        T_LAMP,       B_LAMP,       3, TOOL_NONE,   0),
    BLK("Brick",       "bricks",         NULL,          1, 1,  0, T_BRICK,       T_BRICK,       T_BRICK,      B_BRICK,     20, TOOL_PICK,   1),
    BLK("Crafting table", "crafting_table", NULL,       1, 1,  0, T_TABLE_TOP,   T_TABLE_SIDE,  T_PLANKS,     B_TABLE,     25, TOOL_SAW,    0),
    BLK("Furnace",     "furnace",        "facing=south", 1, 1, 0, T_FURNACE_TOP, T_FURNACE_SIDE, T_FURNACE_TOP, B_FURNACE, 35, TOOL_PICK,   1),
    BLK("Chest",       "chest",          "facing=south", 1, 1, 0, T_CHEST_TOP,   T_CHEST_SIDE,  T_CHEST_TOP,  B_CHEST,     25, TOOL_SAW,    0),
    SHP("Oak slab",          "oak_slab",           "type=bottom",  T_PLANKS,   B_PLANK_SLAB,    20, TOOL_SAW,  0, SHAPE_SLAB_LOW),
    SHP("Cobble slab",       "cobblestone_slab",   "type=bottom",  T_COBBLE,   B_COBBLE_SLAB,   20, TOOL_PICK, 1, SHAPE_SLAB_LOW),
    SHP("Oak stairs",        "oak_stairs",         "facing=south", T_PLANKS,   B_PLANK_STAIRS,  20, TOOL_SAW,  0, SHAPE_STAIRS_S),
    SHP("Cobble stairs",     "cobblestone_stairs", "facing=south", T_COBBLE,   B_COBBLE_STAIRS, 20, TOOL_PICK, 1, SHAPE_STAIRS_S),
    SHP("Oak door",          "oak_door",           "facing=south,half=lower,open=false", T_DOOR_LOW, B_DOOR, 30, TOOL_SAW, 0, SHAPE_PANEL_Z0),
    /*  display        file name         solid opaque top              side              bottom           drop          hard tool        tier flags */
    BLF("Gravel",      "gravel",         1, 1, T_GRAVEL,        T_GRAVEL,         T_GRAVEL,        B_GRAVEL,       6, TOOL_SHOVEL, 0, BF_FALLS),
    BLF("Sandstone",   "sandstone",      1, 1, T_SANDSTONE_TOP, T_SANDSTONE_SIDE, T_SANDSTONE_TOP, B_SANDSTONE,    8, TOOL_PICK,   1, 0),
    BLF("Gold ore",    "gold_ore",       1, 1, T_GOLD_ORE,      T_GOLD_ORE,       T_GOLD_ORE,      I_RAW_GOLD,    30, TOOL_PICK,   3, 0),
    BLF("Diamond ore", "diamond_ore",    1, 1, T_DIAMOND_ORE,   T_DIAMOND_ORE,    T_DIAMOND_ORE,   I_DIAMOND,     30, TOOL_PICK,   4, 0),
    { "Lava", "lava", NULL, 0, 1, 15, { T_LAVA, T_LAVA, T_LAVA, T_LAVA, T_LAVA, T_LAVA }, B_AIR, 255, TOOL_NONE, 0, SHAPE_CUBE, LIQ_LAVA, 0, 0 },
    BLF("Obsidian",    "obsidian",       1, 1, T_OBSIDIAN,      T_OBSIDIAN,       T_OBSIDIAN,      B_OBSIDIAN,   250, TOOL_PICK,   4, 0),
    BLF("Ice",         "ice",            1, 0, T_ICE,           T_ICE,            T_ICE,           B_AIR,          5, TOOL_PICK,   0, 0),
    BLF("Snow",        "snow_block",     1, 1, T_SNOW,          T_SNOW,           T_SNOW,          I_SNOWBALL,     2, TOOL_SHOVEL, 1, 0),
    BLF("Cactus",      "cactus",         1, 1, T_CACTUS_TOP,    T_CACTUS_SIDE,    T_CACTUS_TOP,    B_CACTUS,       4, TOOL_NONE,   0, BF_PLANT),
    PLANT("Tall grass",  "tall_grass", T_TALL_GRASS, B_AIR,       BF_REPLACE),
    PLANT("Dandelion",   "dandelion",  T_DANDELION,  B_DANDELION, 0),
    PLANT("Rose",        "rose",       T_ROSE,       B_ROSE,      0),
    PLANT("Dead bush",   "dead_bush",  T_DEAD_BUSH,  B_AIR,       BF_REPLACE),
    /* 0.5.1: the rest of Beta's world. Lapis and redstone ore drop themselves until their uses arrive */
    BLK("Birch log",     "birch_log",      "axis=y",    1, 1,  0, T_LOG_TOP,      T_BIRCH_SIDE,    T_LOG_TOP,      B_BIRCH_LOG,  20, TOOL_SAW,  0),
    BLK("Birch leaves",  "birch_leaves",   NULL,        1, 0,  0, T_BIRCH_LEAVES, T_BIRCH_LEAVES,  T_BIRCH_LEAVES, B_AIR,         2, TOOL_NONE, 0),
    BLK("Spruce log",    "spruce_log",     "axis=y",    1, 1,  0, T_LOG_TOP,      T_SPRUCE_SIDE,   T_LOG_TOP,      B_SPRUCE_LOG, 20, TOOL_SAW,  0),
    BLK("Spruce leaves", "spruce_leaves",  NULL,        1, 0,  0, T_SPRUCE_LEAVES,T_SPRUCE_LEAVES, T_SPRUCE_LEAVES,B_AIR,         2, TOOL_NONE, 0),
    PLANT("Sugar cane",    "sugar_cane",     T_SUGAR_CANE,     B_SUGAR_CANE,     0),
    BLF("Pumpkin",       "pumpkin",        1, 1, T_PUMPKIN_TOP, T_PUMPKIN_SIDE, T_PUMPKIN_TOP, B_PUMPKIN,     10, TOOL_SAW,    0, 0),
    { "Brown mushroom", "brown_mushroom", NULL, 0, 0, 1, { T_BROWN_MUSHROOM, T_BROWN_MUSHROOM, T_BROWN_MUSHROOM, T_BROWN_MUSHROOM, T_BROWN_MUSHROOM, T_BROWN_MUSHROOM }, B_BROWN_MUSHROOM, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT },   /* 0.8.2: light 1, as in Beta */
    PLANT("Red mushroom",  "red_mushroom",   T_RED_MUSHROOM,   B_RED_MUSHROOM,   0),
    BLF("Clay",          "clay",           1, 1, T_CLAY,        T_CLAY,         T_CLAY,        I_CLAY_BALL,    6, TOOL_SHOVEL, 0, 0),
    BLF("Lapis ore",     "lapis_ore",      1, 1, T_LAPIS_ORE,   T_LAPIS_ORE,    T_LAPIS_ORE,   I_LAPIS,       30, TOOL_PICK,   2, 0),
    BLF("Spark ore",      "redstone_ore",   1, 1, T_REDSTONE_ORE,T_REDSTONE_ORE, T_REDSTONE_ORE,I_REDSTONE,    30, TOOL_PICK,   3, 0),
    { "Snow layer", "snow", NULL, 0, 0, 0, { T_SNOW, T_SNOW, T_SNOW, T_SNOW, T_SNOW, T_SNOW }, I_SNOWBALL, 1, TOOL_SHOVEL, 1, SHAPE_LAYER, 0, 0, BF_PLANT | BF_REPLACE },
    /* 0.6 */
    BLK("Wool",        "white_wool",     NULL,          1, 1,  0, T_WOOL,        T_WOOL,        T_WOOL,       B_WOOL,       8, TOOL_NONE,   0),
    BLK("Mossy cobble","mossy_cobblestone", NULL,       1, 1,  0, T_MOSSY_COBBLE,T_MOSSY_COBBLE,T_MOSSY_COBBLE,B_MOSSY_COBBLE,20, TOOL_PICK, 1),
    BLK("Spawner",     "spawner",        NULL,          1, 0,  0, T_SPAWNER,     T_SPAWNER,     T_SPAWNER,    B_AIR,       50, TOOL_PICK,   1),
    /* 0.7: redstone. "facing" points away from the block a part hangs on (up: it stands on the floor) */
    RS("Torch",          "torch",              "facing=up",                          14, T_TORCH,     B_TORCH,          0, SHAPE_CROSS),
    RS("Spark torch",    "redstone_torch",     "facing=up,lit=true",                  7, T_RTORCH_ON, B_REDSTONE_TORCH, 0, SHAPE_CROSS),
    RS("Spark wire",     "redstone_wire",      "power=0",                             0, T_WIRE_OFF,  I_REDSTONE,       0, SHAPE_FLAT),
    RS("Lever",          "lever",              "facing=up,powered=false",             0, T_LEVER,     B_LEVER,          5, SHAPE_KNOB_DOWN),
    RS("Button",         "stone_button",       "facing=south,powered=false",          0, T_STONE,     B_BUTTON,         5, SHAPE_KNOB_S),
    RS("Stone plate",    "stone_pressure_plate", "powered=false",                     0, T_STONE,     B_STONE_PLATE,    5, SHAPE_PLATE),
    RS("Wooden plate",   "wooden_pressure_plate", "powered=false",                    0, T_PLANKS,    B_WOOD_PLATE,     5, SHAPE_PLATE),
    RS("Repeater",       "repeater",           "facing=south,delay=1,powered=false",  0, T_STONE,     B_REPEATER,       0, SHAPE_PLATE),
    { "Piston",        "piston",        "facing=up,extended=false", 1, 1, 0, { T_PISTON_SIDE, T_PISTON_SIDE, T_PISTON_FACE, T_PISTON_BACK, T_PISTON_SIDE, T_PISTON_SIDE },
      B_PISTON, 5, TOOL_NONE, 0, SHAPE_BLOCK, 0, 0, 0 },
    { "Sticky piston", "sticky_piston", "facing=up,extended=false", 1, 1, 0, { T_PISTON_SIDE, T_PISTON_SIDE, T_STICKY_FACE, T_PISTON_BACK, T_PISTON_SIDE, T_PISTON_SIDE },
      B_STICKY_PISTON, 5, TOOL_NONE, 0, SHAPE_BLOCK, 0, 0, 0 },
    { "Piston head",   "piston_head",   "facing=up,type=normal", 1, 0, 0, { T_PISTON_SIDE, T_PISTON_SIDE, T_PISTON_FACE, T_PISTON_SIDE, T_PISTON_SIDE, T_PISTON_SIDE },
      B_AIR, 5, TOOL_NONE, 0, SHAPE_HEAD_UP, 0, 0, 0 },
    /* 0.7: the Nether */
    { "Portal",      "nether_portal", "axis=x", 0, 0, 11, { T_PORTAL, T_PORTAL, T_PORTAL, T_PORTAL, T_PORTAL, T_PORTAL }, B_AIR, 255, TOOL_NONE, 0, SHAPE_PORTAL_X, 0, 0, 0 },
    BLF("Ashstone",    "netherrack",     1, 1, T_NETHERRACK,    T_NETHERRACK,     T_NETHERRACK,    B_NETHERRACK,   4, TOOL_PICK,   1, 0),
    BLF("Wailing sand", "soul_sand",      1, 1, T_SOUL_SAND,     T_SOUL_SAND,      T_SOUL_SAND,     B_SOUL_SAND,    5, TOOL_SHOVEL, 0, 0),
    { "Lanternstone", "glowstone",     NULL, 1, 1, 15, { T_GLOWSTONE, T_GLOWSTONE, T_GLOWSTONE, T_GLOWSTONE, T_GLOWSTONE, T_GLOWSTONE }, I_GLOWSTONE_DUST, 3, TOOL_NONE, 0, SHAPE_CUBE, 0, 0, 0 },
    /* 0.7.1: filling the gaps. Whole cubes were drawn as shapes (SHAPE_BLOCK) to use textures past 63; 1.3.1: plain cubes again */
    PLANT("Oak sapling",    "oak_sapling",    T_OAK_SAPLING,    B_OAK_SAPLING,    0),
    PLANT("Birch sapling",  "birch_sapling",  T_BIRCH_SAPLING,  B_BIRCH_SAPLING,  0),
    PLANT("Spruce sapling", "spruce_sapling", T_SPRUCE_SAPLING, B_SPRUCE_SAPLING, 0),
    SHP("Iron door",         "iron_door",          "facing=south,half=lower,open=false", T_IRON_DOOR_LOW, B_IRON_DOOR, 50, TOOL_PICK, 1, SHAPE_PANEL_Z0),
    SHP("Smooth stone slab", "stone_slab",         "type=bottom",  T_SLAB_SIDE,      B_STONE_SLAB,     20, TOOL_PICK, 1, SHAPE_SLAB_LOW),
    SHP("Sandstone slab",    "sandstone_slab",     "type=bottom",  T_SANDSTONE_SIDE, B_SANDSTONE_SLAB, 20, TOOL_PICK, 1, SHAPE_SLAB_LOW),
    { "Smooth stone",  "smooth_stone",   NULL, 1, 1, 0, { T_SLAB_SIDE, T_SLAB_SIDE, T_SLAB_TOP, T_SLAB_TOP, T_SLAB_SIDE, T_SLAB_SIDE },
      B_SMOOTH_STONE, 20, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },        /* 1.4.1: gives itself back (it gave two slabs, Beta's slab on a slab) */
    { "Jack o'lantern", "jack_o_lantern", "facing=south", 1, 1, 15, { T_PUMPKIN_SIDE, T_PUMPKIN_SIDE, T_PUMPKIN_TOP, T_PUMPKIN_TOP, T_JACK_FACE, T_PUMPKIN_SIDE },
      B_JACK_O_LANTERN, 10, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Iron block",    "iron_block",     NULL, 1, 1, 0, { T_IRON_BLOCK, T_IRON_BLOCK, T_IRON_BLOCK, T_IRON_BLOCK, T_IRON_BLOCK, T_IRON_BLOCK },
      B_IRON_BLOCK, 50, TOOL_PICK, 2, SHAPE_CUBE, 0, 0, 0 },
    { "Gold block",    "gold_block",     NULL, 1, 1, 0, { T_GOLD_BLOCK, T_GOLD_BLOCK, T_GOLD_BLOCK, T_GOLD_BLOCK, T_GOLD_BLOCK, T_GOLD_BLOCK },
      B_GOLD_BLOCK, 30, TOOL_PICK, 3, SHAPE_CUBE, 0, 0, 0 },
    { "Diamond block", "diamond_block",  NULL, 1, 1, 0, { T_DIAMOND_BLOCK, T_DIAMOND_BLOCK, T_DIAMOND_BLOCK, T_DIAMOND_BLOCK, T_DIAMOND_BLOCK, T_DIAMOND_BLOCK },
      B_DIAMOND_BLOCK, 50, TOOL_PICK, 4, SHAPE_CUBE, 0, 0, 0 },
    { "Lapis block",   "lapis_block",    NULL, 1, 1, 0, { T_LAPIS_BLOCK, T_LAPIS_BLOCK, T_LAPIS_BLOCK, T_LAPIS_BLOCK, T_LAPIS_BLOCK, T_LAPIS_BLOCK },
      B_LAPIS_BLOCK, 30, TOOL_PICK, 2, SHAPE_CUBE, 0, 0, 0 },
    /* 0.7.3: birch and spruce planks, slabs and stairs (Beta made every log into oak planks) */
    { "Birch planks",  "birch_planks",   NULL, 1, 1, 0, { T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS },
      B_BIRCH_PLANKS, 20, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Spruce planks", "spruce_planks",  NULL, 1, 1, 0, { T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS },
      B_SPRUCE_PLANKS, 20, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },
    SHP("Birch slab",     "birch_slab",     "type=bottom",  T_BIRCH_PLANKS,  B_BIRCH_SLAB,    20, TOOL_SAW, 0, SHAPE_SLAB_LOW),
    SHP("Spruce slab",    "spruce_slab",    "type=bottom",  T_SPRUCE_PLANKS, B_SPRUCE_SLAB,   20, TOOL_SAW, 0, SHAPE_SLAB_LOW),
    SHP("Birch stairs",   "birch_stairs",   "facing=south", T_BIRCH_PLANKS,  B_BIRCH_STAIRS,  20, TOOL_SAW, 0, SHAPE_STAIRS_S),
    SHP("Spruce stairs",  "spruce_stairs",  "facing=south", T_SPRUCE_PLANKS, B_SPRUCE_STAIRS, 20, TOOL_SAW, 0, SHAPE_STAIRS_S),
    SHP("Birch door",     "birch_door",     "facing=south,half=lower,open=false", T_BIRCH_DOOR_LOW,  B_BIRCH_DOOR,  30, TOOL_SAW, 0, SHAPE_PANEL_Z0),
    SHP("Spruce door",    "spruce_door",    "facing=south,half=lower,open=false", T_SPRUCE_DOOR_LOW, B_SPRUCE_DOOR, 30, TOOL_SAW, 0, SHAPE_PANEL_Z0),
    RS("Birch button",    "birch_button",   "facing=south,powered=false", 0, T_BIRCH_PLANKS,  B_BIRCH_BUTTON,  5, SHAPE_KNOB_S),
    RS("Spruce button",   "spruce_button",  "facing=south,powered=false", 0, T_SPRUCE_PLANKS, B_SPRUCE_BUTTON, 5, SHAPE_KNOB_S),
    RS("Birch plate",     "birch_pressure_plate",  "powered=false",       0, T_BIRCH_PLANKS,  B_BIRCH_PLATE,   5, SHAPE_PLATE),
    RS("Spruce plate",    "spruce_pressure_plate", "powered=false",       0, T_SPRUCE_PLANKS, B_SPRUCE_PLATE,  5, SHAPE_PLATE),
    /* 0.7.3: a sponge does nothing in Beta; a cobweb holds whatever walks into it and gives string */
    { "Sponge",        "sponge",         NULL, 1, 1, 0, { T_SPONGE, T_SPONGE, T_SPONGE, T_SPONGE, T_SPONGE, T_SPONGE },
      B_SPONGE, 6, TOOL_NONE, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Cobweb",        "cobweb",         NULL, 0, 0, 0, { T_COBWEB, T_COBWEB, T_COBWEB, T_COBWEB, T_COBWEB, T_COBWEB },
      I_STRING, 40, TOOL_SWORD, 0, SHAPE_CROSS, 0, 0, 0 },
    /* 0.8: home and farming (1.3.1: its whole cubes are plain cubes, which merge) */
    { "Bed",         "bed",          "facing=south,part=foot", 1, 0, 0, { T_BED_SIDE, T_BED_SIDE, T_BED_FOOT, T_PLANKS, T_BED_SIDE, T_BED_SIDE },
      B_BED, 2, TOOL_NONE, 0, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Farmland",    "farmland",     "moisture=0", 1, 1, 0, { T_DIRT, T_DIRT, T_FARMLAND_DRY, T_DIRT, T_DIRT, T_DIRT },
      B_DIRT, 6, TOOL_SHOVEL, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Wheat",       "wheat",        "age=0", 0, 0, 0, { T_WHEAT, T_WHEAT, T_WHEAT, T_WHEAT, T_WHEAT, T_WHEAT },
      I_SEEDS, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT },
    { "Cake",        "cake",         "bites=0", 1, 0, 0, { T_CAKE_SIDE, T_CAKE_SIDE, T_CAKE_TOP, T_CAKE_SIDE, T_CAKE_SIDE, T_CAKE_SIDE },
      B_AIR, 5, TOOL_NONE, 0, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Ladder",      "ladder",       "facing=south", 0, 0, 0, { T_LADDER, T_LADDER, T_LADDER, T_LADDER, T_LADDER, T_LADDER },
      B_LADDER, 4, TOOL_SAW, 0, SHAPE_LADDER_S, 0, 0, BF_ATTACH },
    { "Oak fence",   "fence",        NULL, 1, 0, 0, { T_PLANKS, T_PLANKS, T_PLANKS, T_PLANKS, T_PLANKS, T_PLANKS },
      B_FENCE, 20, TOOL_SAW, 0, SHAPE_FENCE, 0, 0, 0 },
    { "Sign",        "sign",         "rotation=south", 0, 0, 0, { T_SIGN, T_SIGN, T_SIGN, T_SIGN, T_SIGN, T_SIGN },
      B_SIGN, 10, TOOL_SAW, 0, SHAPE_SIGN_X, 0, 0, BF_ATTACH },
    { "Wall sign",   "wall_sign",    "facing=south", 0, 0, 0, { T_SIGN, T_SIGN, T_SIGN, T_SIGN, T_SIGN, T_SIGN },
      B_SIGN, 10, TOOL_SAW, 0, SHAPE_WSIGN_S, 0, 0, BF_ATTACH },
    { "Bookshelf",   "bookshelf",    NULL, 1, 1, 0, { T_BOOKSHELF, T_BOOKSHELF, T_PLANKS, T_PLANKS, T_BOOKSHELF, T_BOOKSHELF },
      I_BOOK, 15, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Painting",    "painting",     "facing=south,art=0", 0, 0, 0, { T_PAINTING_BACK, T_PAINTING_BACK, T_PAINTING_BACK, T_PAINTING_BACK, T_PAINTING, T_PAINTING_BACK },
      B_PAINTING, 0, TOOL_NONE, 0, SHAPE_PANEL_Z0, 0, 0, BF_ATTACH },
    { "Trapdoor",    "trapdoor",     "facing=south,open=false", 1, 0, 0, { T_TRAPDOOR, T_TRAPDOOR, T_TRAPDOOR, T_TRAPDOOR, T_TRAPDOOR, T_TRAPDOOR },
      B_TRAPDOOR, 30, TOOL_SAW, 0, SHAPE_PLATE, 0, 0, 0 },
#define WOOL(disp, idn, c) { disp, idn, NULL, 1, 1, 0, { T_DYED_WOOL + c - 1, T_DYED_WOOL + c - 1, T_DYED_WOOL + c - 1, T_DYED_WOOL + c - 1, T_DYED_WOOL + c - 1, T_DYED_WOOL + c - 1 }, \
                             B_ORANGE_WOOL + c - 1, 8, TOOL_NONE, 0, SHAPE_CUBE, 0, 0, 0 }
    WOOL("Orange wool", "orange_wool", 1), WOOL("Magenta wool", "magenta_wool", 2), WOOL("Light blue wool", "light_blue_wool", 3),
    WOOL("Yellow wool", "yellow_wool", 4), WOOL("Lime wool", "lime_wool", 5), WOOL("Pink wool", "pink_wool", 6),
    WOOL("Gray wool", "gray_wool", 7), WOOL("Light gray wool", "light_gray_wool", 8), WOOL("Cyan wool", "cyan_wool", 9),
    WOOL("Purple wool", "purple_wool", 10), WOOL("Blue wool", "blue_wool", 11), WOOL("Brown wool", "brown_wool", 12),
    WOOL("Green wool", "green_wool", 13), WOOL("Red wool", "red_wool", 14), WOOL("Black wool", "black_wool", 15),
#undef WOOL
    /* 0.9: placeholders made in one go so the parts built side by side agree on ids; each part finishes its own */
    { "Fern",        "fern",         NULL, 0, 0, 0, { T_FERN, T_FERN, T_FERN, T_FERN, T_FERN, T_FERN },
      B_AIR, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT | BF_REPLACE },
    { "Fire",        "fire",         "age=0", 0, 0, 15, { T_FIRE, T_FIRE, T_FIRE, T_FIRE, T_FIRE, T_FIRE },
      B_AIR, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_REPLACE },
    { "TNT",         "tnt",          NULL, 1, 1, 0, { T_TNT_SIDE, T_TNT_SIDE, T_TNT_TOP, T_TNT_BOTTOM, T_TNT_SIDE, T_TNT_SIDE },
      B_TNT, 0, TOOL_NONE, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Rail",        "rail",         "shape=north_south", 0, 0, 0, { T_RAIL, T_RAIL, T_RAIL, T_RAIL, T_RAIL, T_RAIL },
      B_RAIL, 7, TOOL_PICK, 0, SHAPE_FLAT, 0, 0, BF_ATTACH },
    { "Powered rail", "powered_rail", "shape=north_south,powered=false", 0, 0, 0, { T_POWERED_RAIL, T_POWERED_RAIL, T_POWERED_RAIL, T_POWERED_RAIL, T_POWERED_RAIL, T_POWERED_RAIL },
      B_POWERED_RAIL, 7, TOOL_PICK, 0, SHAPE_FLAT, 0, 0, BF_ATTACH },
    { "Detector rail", "detector_rail", "shape=north_south,powered=false", 0, 0, 0, { T_DETECTOR_RAIL, T_DETECTOR_RAIL, T_DETECTOR_RAIL, T_DETECTOR_RAIL, T_DETECTOR_RAIL, T_DETECTOR_RAIL },
      B_DETECTOR_RAIL, 7, TOOL_PICK, 0, SHAPE_FLAT, 0, 0, BF_ATTACH },
    { "Note block",  "note_block",   NULL, 1, 1, 0, { T_NOTE_BLOCK, T_NOTE_BLOCK, T_NOTE_BLOCK, T_NOTE_BLOCK, T_NOTE_BLOCK, T_NOTE_BLOCK },
      B_NOTE_BLOCK, 8, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Jukebox",     "jukebox",      NULL, 1, 1, 0, { T_JUKEBOX_SIDE, T_JUKEBOX_SIDE, T_JUKEBOX_TOP, T_JUKEBOX_SIDE, T_JUKEBOX_SIDE, T_JUKEBOX_SIDE },
      B_JUKEBOX, 20, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Dispenser",   "dispenser",    "facing=south", 1, 1, 0, { T_FURNACE_SIDE, T_FURNACE_SIDE, T_FURNACE_TOP, T_FURNACE_TOP, T_DISPENSER_FRONT, T_FURNACE_SIDE },
      B_DISPENSER, 35, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    /* 0.9.3: Beta's locked chest: a chest that gives full light, breaks at a touch and is gone at its first random tick */
    { "Locked chest", "locked_chest", "facing=south", 1, 1, 15, { T_CHEST_SIDE, T_CHEST_SIDE, T_CHEST_TOP, T_CHEST_TOP, T_CHEST_FRONT, T_CHEST_SIDE },
      B_LOCKED_CHEST, 0, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },
    /* 0.9.7: a huge mushroom (bone meal on a mushroom), as Beta 1.8 has them. Whole cubes drawn as shapes, so their
     * textures may sit past 64; a cap shows its gills underneath and drops 0 to 2 mushrooms (sim.c), a stem nothing */
    { "Brown mushroom block", "brown_mushroom_block", NULL, 1, 1, 0, { T_BROWN_CAP, T_BROWN_CAP, T_BROWN_CAP, T_MUSH_PORES, T_BROWN_CAP, T_BROWN_CAP },
      B_BROWN_MUSHROOM, 2, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Red mushroom block", "red_mushroom_block", NULL, 1, 1, 0, { T_RED_CAP, T_RED_CAP, T_RED_CAP, T_MUSH_PORES, T_RED_CAP, T_RED_CAP },
      B_RED_MUSHROOM, 2, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Mushroom stem", "mushroom_stem", NULL, 1, 1, 0, { T_MUSH_STEM, T_MUSH_STEM, T_MUSH_PORES, T_MUSH_PORES, T_MUSH_STEM, T_MUSH_STEM },
      B_AIR, 2, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },    /* 1.3: new stones and ores. The mesh key now holds any texture, so these are plain cubes that merge into big quads.
     * Deepslate is shown as shale (Minecraft's own word stays only in the saved name, for later conversion) */
#define CUBE(disp, idn, tex, dr, hd, tl, tr) \
    { disp, idn, NULL, 1, 1, 0, { tex, tex, tex, tex, tex, tex }, dr, hd, tl, tr, SHAPE_CUBE, 0, 0, 0 }
    CUBE("Granite",            "granite",            T_GRANITE,            B_GRANITE,            15, TOOL_PICK, 1),
    CUBE("Polished granite",   "polished_granite",   T_POLISHED_GRANITE,   B_POLISHED_GRANITE,   15, TOOL_PICK, 1),
    CUBE("Diorite",            "diorite",            T_DIORITE,            B_DIORITE,            15, TOOL_PICK, 1),
    CUBE("Polished diorite",   "polished_diorite",   T_POLISHED_DIORITE,   B_POLISHED_DIORITE,   15, TOOL_PICK, 1),
    CUBE("Andesite",           "andesite",           T_ANDESITE,           B_ANDESITE,           15, TOOL_PICK, 1),
    CUBE("Polished andesite",  "polished_andesite",  T_POLISHED_ANDESITE,  B_POLISHED_ANDESITE,  15, TOOL_PICK, 1),
    CUBE("Tuff",               "tuff",               T_TUFF,               B_TUFF,               15, TOOL_PICK, 1),
    CUBE("Calcite",            "calcite",            T_CALCITE,            B_CALCITE,             8, TOOL_PICK, 1),
    CUBE("Shale",              "deepslate",          T_SHALE,              B_COBBLED_DEEPSLATE,  22, TOOL_PICK, 2),   /* 1.6.3: was 30 */
    CUBE("Cobbled shale",      "cobbled_deepslate",  T_COBBLED_SHALE,      B_COBBLED_DEEPSLATE,  35, TOOL_PICK, 2),
    CUBE("Polished shale",     "polished_deepslate", T_POLISHED_SHALE,     B_POLISHED_DEEPSLATE, 35, TOOL_PICK, 2),
    CUBE("Shale bricks",       "deepslate_bricks",   T_SHALE_BRICKS,       B_DEEPSLATE_BRICKS,   35, TOOL_PICK, 2),
    CUBE("Shale tiles",        "deepslate_tiles",    T_SHALE_TILES,        B_DEEPSLATE_TILES,    35, TOOL_PICK, 2),
    CUBE("Chiseled shale",     "chiseled_deepslate", T_CHISELED_SHALE,     B_CHISELED_DEEPSLATE, 35, TOOL_PICK, 2),
    CUBE("Copper ore",         "copper_ore",         T_COPPER_ORE,         I_RAW_COPPER,         30, TOOL_PICK, 1),
    CUBE("Emerald ore",        "emerald_ore",        T_EMERALD_ORE,        I_EMERALD,            30, TOOL_PICK, 3),
    CUBE("Nitre vein",         "nitre_ore",          T_NITRE_ORE,          I_NITRE,              20, TOOL_PICK, 1),   /* our own: gunpowder's saltpetre */
    CUBE("Coal block",         "coal_block",         T_COAL_BLOCK,         B_COAL_BLOCK,         50, TOOL_PICK, 1),
    CUBE("Raw iron block",     "raw_iron_block",     T_RAW_IRON_BLOCK,     B_RAW_IRON_BLOCK,     50, TOOL_PICK, 2),
    CUBE("Raw gold block",     "raw_gold_block",     T_RAW_GOLD_BLOCK,     B_RAW_GOLD_BLOCK,     50, TOOL_PICK, 3),
    CUBE("Raw copper block",   "raw_copper_block",   T_RAW_COPPER_BLOCK,   B_RAW_COPPER_BLOCK,   50, TOOL_PICK, 1),
    CUBE("Copper block",       "copper_block",       T_COPPER_BLOCK,       B_COPPER_BLOCK,       30, TOOL_PICK, 1),
    CUBE("Emerald block",      "emerald_block",      T_EMERALD_BLOCK,      B_EMERALD_BLOCK,      50, TOOL_PICK, 3),
    CUBE("Amethyst block",     "amethyst_block",     T_AMETHYST_BLOCK,     B_AMETHYST_BLOCK,     15, TOOL_PICK, 2),
    CUBE("Budding amethyst",   "budding_amethyst",   T_BUDDING_AMETHYST,   B_AIR,                15, TOOL_PICK, 2),   /* grows clusters; never an item in survival */
    { "Amethyst cluster", "amethyst_cluster", NULL, 0, 0, 5, { T_AMETHYST_CLUSTER, T_AMETHYST_CLUSTER, T_AMETHYST_CLUSTER, T_AMETHYST_CLUSTER,
      T_AMETHYST_CLUSTER, T_AMETHYST_CLUSTER }, I_AMETHYST_SHARD, 15, TOOL_PICK, 0, SHAPE_CROSS, 0, 0, BF_PLANT },   /* sits on a block, as a plant does */
    { "Tinted glass", "tinted_glass", NULL, 1, 0, 0, { T_TINTED_GLASS, T_TINTED_GLASS, T_TINTED_GLASS, T_TINTED_GLASS, T_TINTED_GLASS, T_TINTED_GLASS },
      B_TINTED_GLASS, 3, TOOL_NONE, 0, SHAPE_CUBE, 0, 0, 0 },           /* see-through as glass is, but no light passes (LIGHT_COST) */
#undef CUBE
    /* 1.4: building shapes. Stairs, slabs and walls take their stone's faces and hardness */
    { "Stone bricks", "stone_bricks", NULL, 1, 1, 0, { T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS },
      B_STONE_BRICKS, 15, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Mossy stone bricks", "mossy_stone_bricks", NULL, 1, 1, 0, { T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS },
      B_MOSSY_STONE_BRICKS, 15, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Cracked stone bricks", "cracked_stone_bricks", NULL, 1, 1, 0, { T_CRACKED_STONE_BRICKS, T_CRACKED_STONE_BRICKS, T_CRACKED_STONE_BRICKS, T_CRACKED_STONE_BRICKS, T_CRACKED_STONE_BRICKS, T_CRACKED_STONE_BRICKS },
      B_CRACKED_STONE_BRICKS, 15, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Chiseled stone bricks", "chiseled_stone_bricks", NULL, 1, 1, 0, { T_CHISELED_STONE_BRICKS, T_CHISELED_STONE_BRICKS, T_CHISELED_STONE_BRICKS, T_CHISELED_STONE_BRICKS, T_CHISELED_STONE_BRICKS, T_CHISELED_STONE_BRICKS },
      B_CHISELED_STONE_BRICKS, 15, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Smooth sandstone", "smooth_sandstone", NULL, 1, 1, 0, { T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_TOP },
      B_SMOOTH_SANDSTONE, 20, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Cut sandstone", "cut_sandstone", NULL, 1, 1, 0, { T_CUT_SANDSTONE, T_CUT_SANDSTONE, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_CUT_SANDSTONE, T_CUT_SANDSTONE },
      B_CUT_SANDSTONE, 8, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Chiseled sandstone", "chiseled_sandstone", NULL, 1, 1, 0, { T_CHISELED_SANDSTONE, T_CHISELED_SANDSTONE, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_CHISELED_SANDSTONE, T_CHISELED_SANDSTONE },
      B_CHISELED_SANDSTONE, 8, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Red sand", "red_sand", NULL, 1, 1, 0, { T_RED_SAND, T_RED_SAND, T_RED_SAND, T_RED_SAND, T_RED_SAND, T_RED_SAND },
      B_RED_SAND, 5, TOOL_SHOVEL, 0, SHAPE_CUBE, 0, 0, BF_FALLS },
    { "Red sandstone", "red_sandstone", NULL, 1, 1, 0, { T_RED_SANDSTONE_SIDE, T_RED_SANDSTONE_SIDE, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_SIDE, T_RED_SANDSTONE_SIDE },
      B_RED_SANDSTONE, 8, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Smooth red sandstone", "smooth_red_sandstone", NULL, 1, 1, 0, { T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP },
      B_SMOOTH_RED_SANDSTONE, 20, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Cut red sandstone", "cut_red_sandstone", NULL, 1, 1, 0, { T_CUT_RED_SANDSTONE, T_CUT_RED_SANDSTONE, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_CUT_RED_SANDSTONE, T_CUT_RED_SANDSTONE },
      B_CUT_RED_SANDSTONE, 8, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Chiseled red sandstone", "chiseled_red_sandstone", NULL, 1, 1, 0, { T_CHISELED_RED_SANDSTONE, T_CHISELED_RED_SANDSTONE, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_CHISELED_RED_SANDSTONE, T_CHISELED_RED_SANDSTONE },
      B_CHISELED_RED_SANDSTONE, 8, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Terracotta", "terracotta", NULL, 1, 1, 0, { T_TERRACOTTA, T_TERRACOTTA, T_TERRACOTTA, T_TERRACOTTA, T_TERRACOTTA, T_TERRACOTTA },
      B_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "White terracotta", "white_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 0, T_DYED_TERRACOTTA + 0, T_DYED_TERRACOTTA + 0, T_DYED_TERRACOTTA + 0, T_DYED_TERRACOTTA + 0, T_DYED_TERRACOTTA + 0 },
      B_WHITE_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Orange terracotta", "orange_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 1, T_DYED_TERRACOTTA + 1, T_DYED_TERRACOTTA + 1, T_DYED_TERRACOTTA + 1, T_DYED_TERRACOTTA + 1, T_DYED_TERRACOTTA + 1 },
      B_ORANGE_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Magenta terracotta", "magenta_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 2, T_DYED_TERRACOTTA + 2, T_DYED_TERRACOTTA + 2, T_DYED_TERRACOTTA + 2, T_DYED_TERRACOTTA + 2, T_DYED_TERRACOTTA + 2 },
      B_MAGENTA_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Light blue terracotta", "light_blue_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 3, T_DYED_TERRACOTTA + 3, T_DYED_TERRACOTTA + 3, T_DYED_TERRACOTTA + 3, T_DYED_TERRACOTTA + 3, T_DYED_TERRACOTTA + 3 },
      B_LIGHT_BLUE_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Yellow terracotta", "yellow_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 4, T_DYED_TERRACOTTA + 4, T_DYED_TERRACOTTA + 4, T_DYED_TERRACOTTA + 4, T_DYED_TERRACOTTA + 4, T_DYED_TERRACOTTA + 4 },
      B_YELLOW_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Lime terracotta", "lime_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 5, T_DYED_TERRACOTTA + 5, T_DYED_TERRACOTTA + 5, T_DYED_TERRACOTTA + 5, T_DYED_TERRACOTTA + 5, T_DYED_TERRACOTTA + 5 },
      B_LIME_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Pink terracotta", "pink_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 6, T_DYED_TERRACOTTA + 6, T_DYED_TERRACOTTA + 6, T_DYED_TERRACOTTA + 6, T_DYED_TERRACOTTA + 6, T_DYED_TERRACOTTA + 6 },
      B_PINK_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Gray terracotta", "gray_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 7, T_DYED_TERRACOTTA + 7, T_DYED_TERRACOTTA + 7, T_DYED_TERRACOTTA + 7, T_DYED_TERRACOTTA + 7, T_DYED_TERRACOTTA + 7 },
      B_GRAY_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Light gray terracotta", "light_gray_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 8, T_DYED_TERRACOTTA + 8, T_DYED_TERRACOTTA + 8, T_DYED_TERRACOTTA + 8, T_DYED_TERRACOTTA + 8, T_DYED_TERRACOTTA + 8 },
      B_LIGHT_GRAY_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Cyan terracotta", "cyan_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 9, T_DYED_TERRACOTTA + 9, T_DYED_TERRACOTTA + 9, T_DYED_TERRACOTTA + 9, T_DYED_TERRACOTTA + 9, T_DYED_TERRACOTTA + 9 },
      B_CYAN_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Purple terracotta", "purple_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 10, T_DYED_TERRACOTTA + 10, T_DYED_TERRACOTTA + 10, T_DYED_TERRACOTTA + 10, T_DYED_TERRACOTTA + 10, T_DYED_TERRACOTTA + 10 },
      B_PURPLE_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Blue terracotta", "blue_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 11, T_DYED_TERRACOTTA + 11, T_DYED_TERRACOTTA + 11, T_DYED_TERRACOTTA + 11, T_DYED_TERRACOTTA + 11, T_DYED_TERRACOTTA + 11 },
      B_BLUE_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Brown terracotta", "brown_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 12, T_DYED_TERRACOTTA + 12, T_DYED_TERRACOTTA + 12, T_DYED_TERRACOTTA + 12, T_DYED_TERRACOTTA + 12, T_DYED_TERRACOTTA + 12 },
      B_BROWN_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Green terracotta", "green_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 13, T_DYED_TERRACOTTA + 13, T_DYED_TERRACOTTA + 13, T_DYED_TERRACOTTA + 13, T_DYED_TERRACOTTA + 13, T_DYED_TERRACOTTA + 13 },
      B_GREEN_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Red terracotta", "red_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 14, T_DYED_TERRACOTTA + 14, T_DYED_TERRACOTTA + 14, T_DYED_TERRACOTTA + 14, T_DYED_TERRACOTTA + 14, T_DYED_TERRACOTTA + 14 },
      B_RED_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Black terracotta", "black_terracotta", NULL, 1, 1, 0, { T_DYED_TERRACOTTA + 15, T_DYED_TERRACOTTA + 15, T_DYED_TERRACOTTA + 15, T_DYED_TERRACOTTA + 15, T_DYED_TERRACOTTA + 15, T_DYED_TERRACOTTA + 15 },
      B_BLACK_TERRACOTTA, 13, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Podzol", "podzol", NULL, 1, 1, 0, { T_PODZOL_SIDE, T_PODZOL_SIDE, T_PODZOL_TOP, T_DIRT, T_PODZOL_SIDE, T_PODZOL_SIDE },
      B_DIRT, 5, TOOL_SHOVEL, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Coarse dirt", "coarse_dirt", NULL, 1, 1, 0, { T_COARSE_DIRT, T_COARSE_DIRT, T_COARSE_DIRT, T_COARSE_DIRT, T_COARSE_DIRT, T_COARSE_DIRT },
      B_COARSE_DIRT, 5, TOOL_SHOVEL, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Rooted dirt", "rooted_dirt", NULL, 1, 1, 0, { T_ROOTED_DIRT, T_ROOTED_DIRT, T_ROOTED_DIRT, T_ROOTED_DIRT, T_ROOTED_DIRT, T_ROOTED_DIRT },
      B_ROOTED_DIRT, 5, TOOL_SHOVEL, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Dirt path", "dirt_path", NULL, 1, 1, 0, { T_PATH_SIDE, T_PATH_SIDE, T_PATH_TOP, T_DIRT, T_PATH_SIDE, T_PATH_SIDE },
      B_DIRT, 6, TOOL_SHOVEL, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Stripped oak log", "stripped_oak_log", "axis=y", 1, 1, 0, { T_STRIPPED_OAK, T_STRIPPED_OAK, T_STRIPPED_OAK_TOP, T_STRIPPED_OAK_TOP, T_STRIPPED_OAK, T_STRIPPED_OAK },
      B_STRIPPED_OAK_LOG, 20, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Stripped birch log", "stripped_birch_log", "axis=y", 1, 1, 0, { T_STRIPPED_BIRCH, T_STRIPPED_BIRCH, T_STRIPPED_BIRCH_TOP, T_STRIPPED_BIRCH_TOP, T_STRIPPED_BIRCH, T_STRIPPED_BIRCH },
      B_STRIPPED_BIRCH_LOG, 20, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Stripped spruce log", "stripped_spruce_log", "axis=y", 1, 1, 0, { T_STRIPPED_SPRUCE, T_STRIPPED_SPRUCE, T_STRIPPED_SPRUCE_TOP, T_STRIPPED_SPRUCE_TOP, T_STRIPPED_SPRUCE, T_STRIPPED_SPRUCE },
      B_STRIPPED_SPRUCE_LOG, 20, TOOL_SAW, 0, SHAPE_CUBE, 0, 0, 0 },
    { "Iron bars", "iron_bars", NULL, 1, 0, 0, { T_IRON_BARS, T_IRON_BARS, T_IRON_BARS, T_IRON_BARS, T_IRON_BARS, T_IRON_BARS },
      B_IRON_BARS, 50, TOOL_PICK, 1, SHAPE_BARS, 0, 0, 0 },
    { "Birch fence", "birch_fence", NULL, 1, 0, 0, { T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS },
      B_BIRCH_FENCE, 20, TOOL_SAW, 0, SHAPE_FENCE, 0, 0, 0 },
    { "Spruce fence", "spruce_fence", NULL, 1, 0, 0, { T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS },
      B_SPRUCE_FENCE, 20, TOOL_SAW, 0, SHAPE_FENCE, 0, 0, 0 },
    { "Oak fence gate", "oak_fence_gate", "facing=south,open=false", 1, 0, 0, { T_PLANKS, T_PLANKS, T_PLANKS, T_PLANKS, T_PLANKS, T_PLANKS },
      B_OAK_GATE, 20, TOOL_SAW, 0, SHAPE_GATE_X, 0, 0, 0 },
    { "Birch fence gate", "birch_fence_gate", "facing=south,open=false", 1, 0, 0, { T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS },
      B_BIRCH_GATE, 20, TOOL_SAW, 0, SHAPE_GATE_X, 0, 0, 0 },
    { "Spruce fence gate", "spruce_fence_gate", "facing=south,open=false", 1, 0, 0, { T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS },
      B_SPRUCE_GATE, 20, TOOL_SAW, 0, SHAPE_GATE_X, 0, 0, 0 },
    { "Mossy cobble stairs", "mossy_cobblestone_stairs", "facing=south", 1, 0, 0, { T_MOSSY_COBBLE, T_MOSSY_COBBLE, T_MOSSY_COBBLE, T_MOSSY_COBBLE, T_MOSSY_COBBLE, T_MOSSY_COBBLE },
      B_MOSSY_COBBLE_STAIRS, 20, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Stone stairs", "stone_stairs", "facing=south", 1, 0, 0, { T_STONE, T_STONE, T_STONE, T_STONE, T_STONE, T_STONE },
      B_STONE_STAIRS, 15, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Stone brick stairs", "stone_brick_stairs", "facing=south", 1, 0, 0, { T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS },
      B_STONE_BRICK_STAIRS, 15, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Mossy stone brick stairs", "mossy_stone_brick_stairs", "facing=south", 1, 0, 0, { T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS },
      B_MOSSY_STONE_BRICK_STAIRS, 15, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Brick stairs", "brick_stairs", "facing=south", 1, 0, 0, { T_BRICK, T_BRICK, T_BRICK, T_BRICK, T_BRICK, T_BRICK },
      B_BRICK_STAIRS, 20, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Sandstone stairs", "sandstone_stairs", "facing=south", 1, 0, 0, { T_SANDSTONE_SIDE, T_SANDSTONE_SIDE, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_SIDE, T_SANDSTONE_SIDE },
      B_SANDSTONE_STAIRS, 8, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Smooth sandstone stairs", "smooth_sandstone_stairs", "facing=south", 1, 0, 0, { T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_TOP },
      B_SMOOTH_SANDSTONE_STAIRS, 20, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Red sandstone stairs", "red_sandstone_stairs", "facing=south", 1, 0, 0, { T_RED_SANDSTONE_SIDE, T_RED_SANDSTONE_SIDE, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_SIDE, T_RED_SANDSTONE_SIDE },
      B_RED_SANDSTONE_STAIRS, 8, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Smooth red sandstone stairs", "smooth_red_sandstone_stairs", "facing=south", 1, 0, 0, { T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP },
      B_SMOOTH_RED_SANDSTONE_STAIRS, 20, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Granite stairs", "granite_stairs", "facing=south", 1, 0, 0, { T_GRANITE, T_GRANITE, T_GRANITE, T_GRANITE, T_GRANITE, T_GRANITE },
      B_GRANITE_STAIRS, 15, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Polished granite stairs", "polished_granite_stairs", "facing=south", 1, 0, 0, { T_POLISHED_GRANITE, T_POLISHED_GRANITE, T_POLISHED_GRANITE, T_POLISHED_GRANITE, T_POLISHED_GRANITE, T_POLISHED_GRANITE },
      B_POLISHED_GRANITE_STAIRS, 15, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Diorite stairs", "diorite_stairs", "facing=south", 1, 0, 0, { T_DIORITE, T_DIORITE, T_DIORITE, T_DIORITE, T_DIORITE, T_DIORITE },
      B_DIORITE_STAIRS, 15, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Polished diorite stairs", "polished_diorite_stairs", "facing=south", 1, 0, 0, { T_POLISHED_DIORITE, T_POLISHED_DIORITE, T_POLISHED_DIORITE, T_POLISHED_DIORITE, T_POLISHED_DIORITE, T_POLISHED_DIORITE },
      B_POLISHED_DIORITE_STAIRS, 15, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Andesite stairs", "andesite_stairs", "facing=south", 1, 0, 0, { T_ANDESITE, T_ANDESITE, T_ANDESITE, T_ANDESITE, T_ANDESITE, T_ANDESITE },
      B_ANDESITE_STAIRS, 15, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Polished andesite stairs", "polished_andesite_stairs", "facing=south", 1, 0, 0, { T_POLISHED_ANDESITE, T_POLISHED_ANDESITE, T_POLISHED_ANDESITE, T_POLISHED_ANDESITE, T_POLISHED_ANDESITE, T_POLISHED_ANDESITE },
      B_POLISHED_ANDESITE_STAIRS, 15, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Tuff stairs", "tuff_stairs", "facing=south", 1, 0, 0, { T_TUFF, T_TUFF, T_TUFF, T_TUFF, T_TUFF, T_TUFF },
      B_TUFF_STAIRS, 15, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Cobbled shale stairs", "cobbled_deepslate_stairs", "facing=south", 1, 0, 0, { T_COBBLED_SHALE, T_COBBLED_SHALE, T_COBBLED_SHALE, T_COBBLED_SHALE, T_COBBLED_SHALE, T_COBBLED_SHALE },
      B_COBBLED_SHALE_STAIRS, 35, TOOL_PICK, 2, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Polished shale stairs", "polished_deepslate_stairs", "facing=south", 1, 0, 0, { T_POLISHED_SHALE, T_POLISHED_SHALE, T_POLISHED_SHALE, T_POLISHED_SHALE, T_POLISHED_SHALE, T_POLISHED_SHALE },
      B_POLISHED_SHALE_STAIRS, 35, TOOL_PICK, 2, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Shale brick stairs", "deepslate_brick_stairs", "facing=south", 1, 0, 0, { T_SHALE_BRICKS, T_SHALE_BRICKS, T_SHALE_BRICKS, T_SHALE_BRICKS, T_SHALE_BRICKS, T_SHALE_BRICKS },
      B_SHALE_BRICK_STAIRS, 35, TOOL_PICK, 2, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Shale tile stairs", "deepslate_tile_stairs", "facing=south", 1, 0, 0, { T_SHALE_TILES, T_SHALE_TILES, T_SHALE_TILES, T_SHALE_TILES, T_SHALE_TILES, T_SHALE_TILES },
      B_SHALE_TILE_STAIRS, 35, TOOL_PICK, 2, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Mossy cobble slab", "mossy_cobblestone_slab", "type=bottom", 1, 0, 0, { T_MOSSY_COBBLE, T_MOSSY_COBBLE, T_MOSSY_COBBLE, T_MOSSY_COBBLE, T_MOSSY_COBBLE, T_MOSSY_COBBLE },
      B_MOSSY_COBBLE_SLAB, 20, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Stone slab", "plain_stone_slab", "type=bottom", 1, 0, 0, { T_STONE, T_STONE, T_STONE, T_STONE, T_STONE, T_STONE },
      B_STONE_PLAIN_SLAB, 15, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Stone brick slab", "stone_brick_slab", "type=bottom", 1, 0, 0, { T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS },
      B_STONE_BRICK_SLAB, 15, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Mossy stone brick slab", "mossy_stone_brick_slab", "type=bottom", 1, 0, 0, { T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS },
      B_MOSSY_STONE_BRICK_SLAB, 15, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Brick slab", "brick_slab", "type=bottom", 1, 0, 0, { T_BRICK, T_BRICK, T_BRICK, T_BRICK, T_BRICK, T_BRICK },
      B_BRICK_SLAB, 20, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Smooth sandstone slab", "smooth_sandstone_slab", "type=bottom", 1, 0, 0, { T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_TOP },
      B_SMOOTH_SANDSTONE_SLAB, 20, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Cut sandstone slab", "cut_sandstone_slab", "type=bottom", 1, 0, 0, { T_CUT_SANDSTONE, T_CUT_SANDSTONE, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_CUT_SANDSTONE, T_CUT_SANDSTONE },
      B_CUT_SANDSTONE_SLAB, 8, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Red sandstone slab", "red_sandstone_slab", "type=bottom", 1, 0, 0, { T_RED_SANDSTONE_SIDE, T_RED_SANDSTONE_SIDE, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_SIDE, T_RED_SANDSTONE_SIDE },
      B_RED_SANDSTONE_SLAB, 8, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Smooth red sandstone slab", "smooth_red_sandstone_slab", "type=bottom", 1, 0, 0, { T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP },
      B_SMOOTH_RED_SANDSTONE_SLAB, 20, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Cut red sandstone slab", "cut_red_sandstone_slab", "type=bottom", 1, 0, 0, { T_CUT_RED_SANDSTONE, T_CUT_RED_SANDSTONE, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_CUT_RED_SANDSTONE, T_CUT_RED_SANDSTONE },
      B_CUT_RED_SANDSTONE_SLAB, 8, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Granite slab", "granite_slab", "type=bottom", 1, 0, 0, { T_GRANITE, T_GRANITE, T_GRANITE, T_GRANITE, T_GRANITE, T_GRANITE },
      B_GRANITE_SLAB, 15, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Polished granite slab", "polished_granite_slab", "type=bottom", 1, 0, 0, { T_POLISHED_GRANITE, T_POLISHED_GRANITE, T_POLISHED_GRANITE, T_POLISHED_GRANITE, T_POLISHED_GRANITE, T_POLISHED_GRANITE },
      B_POLISHED_GRANITE_SLAB, 15, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Diorite slab", "diorite_slab", "type=bottom", 1, 0, 0, { T_DIORITE, T_DIORITE, T_DIORITE, T_DIORITE, T_DIORITE, T_DIORITE },
      B_DIORITE_SLAB, 15, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Polished diorite slab", "polished_diorite_slab", "type=bottom", 1, 0, 0, { T_POLISHED_DIORITE, T_POLISHED_DIORITE, T_POLISHED_DIORITE, T_POLISHED_DIORITE, T_POLISHED_DIORITE, T_POLISHED_DIORITE },
      B_POLISHED_DIORITE_SLAB, 15, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Andesite slab", "andesite_slab", "type=bottom", 1, 0, 0, { T_ANDESITE, T_ANDESITE, T_ANDESITE, T_ANDESITE, T_ANDESITE, T_ANDESITE },
      B_ANDESITE_SLAB, 15, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Polished andesite slab", "polished_andesite_slab", "type=bottom", 1, 0, 0, { T_POLISHED_ANDESITE, T_POLISHED_ANDESITE, T_POLISHED_ANDESITE, T_POLISHED_ANDESITE, T_POLISHED_ANDESITE, T_POLISHED_ANDESITE },
      B_POLISHED_ANDESITE_SLAB, 15, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Tuff slab", "tuff_slab", "type=bottom", 1, 0, 0, { T_TUFF, T_TUFF, T_TUFF, T_TUFF, T_TUFF, T_TUFF },
      B_TUFF_SLAB, 15, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Cobbled shale slab", "cobbled_deepslate_slab", "type=bottom", 1, 0, 0, { T_COBBLED_SHALE, T_COBBLED_SHALE, T_COBBLED_SHALE, T_COBBLED_SHALE, T_COBBLED_SHALE, T_COBBLED_SHALE },
      B_COBBLED_SHALE_SLAB, 35, TOOL_PICK, 2, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Polished shale slab", "polished_deepslate_slab", "type=bottom", 1, 0, 0, { T_POLISHED_SHALE, T_POLISHED_SHALE, T_POLISHED_SHALE, T_POLISHED_SHALE, T_POLISHED_SHALE, T_POLISHED_SHALE },
      B_POLISHED_SHALE_SLAB, 35, TOOL_PICK, 2, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Shale brick slab", "deepslate_brick_slab", "type=bottom", 1, 0, 0, { T_SHALE_BRICKS, T_SHALE_BRICKS, T_SHALE_BRICKS, T_SHALE_BRICKS, T_SHALE_BRICKS, T_SHALE_BRICKS },
      B_SHALE_BRICK_SLAB, 35, TOOL_PICK, 2, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Shale tile slab", "deepslate_tile_slab", "type=bottom", 1, 0, 0, { T_SHALE_TILES, T_SHALE_TILES, T_SHALE_TILES, T_SHALE_TILES, T_SHALE_TILES, T_SHALE_TILES },
      B_SHALE_TILE_SLAB, 35, TOOL_PICK, 2, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Cobble wall", "cobblestone_wall", NULL, 1, 0, 0, { T_COBBLE, T_COBBLE, T_COBBLE, T_COBBLE, T_COBBLE, T_COBBLE },
      B_COBBLE_WALL, 20, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    { "Mossy cobble wall", "mossy_cobblestone_wall", NULL, 1, 0, 0, { T_MOSSY_COBBLE, T_MOSSY_COBBLE, T_MOSSY_COBBLE, T_MOSSY_COBBLE, T_MOSSY_COBBLE, T_MOSSY_COBBLE },
      B_MOSSY_COBBLE_WALL, 20, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    { "Stone brick wall", "stone_brick_wall", NULL, 1, 0, 0, { T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS, T_STONE_BRICKS },
      B_STONE_BRICK_WALL, 15, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    { "Mossy stone brick wall", "mossy_stone_brick_wall", NULL, 1, 0, 0, { T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_MOSSY_STONE_BRICKS },
      B_MOSSY_STONE_BRICK_WALL, 15, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    { "Brick wall", "brick_wall", NULL, 1, 0, 0, { T_BRICK, T_BRICK, T_BRICK, T_BRICK, T_BRICK, T_BRICK },
      B_BRICK_WALL, 20, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    { "Sandstone wall", "sandstone_wall", NULL, 1, 0, 0, { T_SANDSTONE_SIDE, T_SANDSTONE_SIDE, T_SANDSTONE_TOP, T_SANDSTONE_TOP, T_SANDSTONE_SIDE, T_SANDSTONE_SIDE },
      B_SANDSTONE_WALL, 8, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    { "Red sandstone wall", "red_sandstone_wall", NULL, 1, 0, 0, { T_RED_SANDSTONE_SIDE, T_RED_SANDSTONE_SIDE, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_SIDE, T_RED_SANDSTONE_SIDE },
      B_RED_SANDSTONE_WALL, 8, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    { "Granite wall", "granite_wall", NULL, 1, 0, 0, { T_GRANITE, T_GRANITE, T_GRANITE, T_GRANITE, T_GRANITE, T_GRANITE },
      B_GRANITE_WALL, 15, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    { "Diorite wall", "diorite_wall", NULL, 1, 0, 0, { T_DIORITE, T_DIORITE, T_DIORITE, T_DIORITE, T_DIORITE, T_DIORITE },
      B_DIORITE_WALL, 15, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    { "Andesite wall", "andesite_wall", NULL, 1, 0, 0, { T_ANDESITE, T_ANDESITE, T_ANDESITE, T_ANDESITE, T_ANDESITE, T_ANDESITE },
      B_ANDESITE_WALL, 15, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    { "Tuff wall", "tuff_wall", NULL, 1, 0, 0, { T_TUFF, T_TUFF, T_TUFF, T_TUFF, T_TUFF, T_TUFF },
      B_TUFF_WALL, 15, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    { "Cobbled shale wall", "cobbled_deepslate_wall", NULL, 1, 0, 0, { T_COBBLED_SHALE, T_COBBLED_SHALE, T_COBBLED_SHALE, T_COBBLED_SHALE, T_COBBLED_SHALE, T_COBBLED_SHALE },
      B_COBBLED_SHALE_WALL, 35, TOOL_PICK, 2, SHAPE_WALL, 0, 0, 0 },
    { "Polished shale wall", "polished_deepslate_wall", NULL, 1, 0, 0, { T_POLISHED_SHALE, T_POLISHED_SHALE, T_POLISHED_SHALE, T_POLISHED_SHALE, T_POLISHED_SHALE, T_POLISHED_SHALE },
      B_POLISHED_SHALE_WALL, 35, TOOL_PICK, 2, SHAPE_WALL, 0, 0, 0 },
    { "Shale brick wall", "deepslate_brick_wall", NULL, 1, 0, 0, { T_SHALE_BRICKS, T_SHALE_BRICKS, T_SHALE_BRICKS, T_SHALE_BRICKS, T_SHALE_BRICKS, T_SHALE_BRICKS },
      B_SHALE_BRICK_WALL, 35, TOOL_PICK, 2, SHAPE_WALL, 0, 0, 0 },
    { "Shale tile wall", "deepslate_tile_wall", NULL, 1, 0, 0, { T_SHALE_TILES, T_SHALE_TILES, T_SHALE_TILES, T_SHALE_TILES, T_SHALE_TILES, T_SHALE_TILES },
      B_SHALE_TILE_WALL, 35, TOOL_PICK, 2, SHAPE_WALL, 0, 0, 0 },
    /* 1.4.1: the gaps and the extras */
    { "Cracked shale bricks", "cracked_deepslate_bricks", NULL, 1, 1, 0, { T_CRACKED_SHALE_BRICKS, T_CRACKED_SHALE_BRICKS, T_CRACKED_SHALE_BRICKS, T_CRACKED_SHALE_BRICKS, T_CRACKED_SHALE_BRICKS, T_CRACKED_SHALE_BRICKS },
      B_CRACKED_DEEPSLATE_BRICKS, 35, TOOL_PICK, 2, SHAPE_CUBE, 0, 0, 0 },
    { "Cracked shale tiles", "cracked_deepslate_tiles", NULL, 1, 1, 0, { T_CRACKED_SHALE_TILES, T_CRACKED_SHALE_TILES, T_CRACKED_SHALE_TILES, T_CRACKED_SHALE_TILES, T_CRACKED_SHALE_TILES, T_CRACKED_SHALE_TILES },
      B_CRACKED_DEEPSLATE_TILES, 35, TOOL_PICK, 2, SHAPE_CUBE, 0, 0, 0 },
    { "Small amethyst bud", "small_amethyst_bud", NULL, 0, 0, 1, { T_AMETHYST_BUD, T_AMETHYST_BUD, T_AMETHYST_BUD, T_AMETHYST_BUD, T_AMETHYST_BUD, T_AMETHYST_BUD },
      B_AIR, 15, TOOL_PICK, 0, SHAPE_CROSS, 0, 0, BF_PLANT },
    { "Medium amethyst bud", "medium_amethyst_bud", NULL, 0, 0, 2, { T_AMETHYST_BUD + 1, T_AMETHYST_BUD + 1, T_AMETHYST_BUD + 1, T_AMETHYST_BUD + 1, T_AMETHYST_BUD + 1, T_AMETHYST_BUD + 1 },
      B_AIR, 15, TOOL_PICK, 0, SHAPE_CROSS, 0, 0, BF_PLANT },
    { "Large amethyst bud", "large_amethyst_bud", NULL, 0, 0, 4, { T_AMETHYST_BUD + 2, T_AMETHYST_BUD + 2, T_AMETHYST_BUD + 2, T_AMETHYST_BUD + 2, T_AMETHYST_BUD + 2, T_AMETHYST_BUD + 2 },
      B_AIR, 15, TOOL_PICK, 0, SHAPE_CROSS, 0, 0, BF_PLANT },
    { "Glass pane", "glass_pane", NULL, 1, 0, 0, { T_GLASS, T_GLASS, T_GLASS, T_GLASS, T_GLASS, T_GLASS },
      B_AIR, 3, TOOL_NONE, 0, SHAPE_BARS, 0, 0, 0 },
    { "Stonecutter", "stonecutter", NULL, 1, 1, 0, { T_STONECUTTER_SIDE, T_STONECUTTER_SIDE, T_STONECUTTER_TOP, T_SLAB_TOP, T_STONECUTTER_SIDE, T_STONECUTTER_SIDE },
      B_STONECUTTER, 35, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Polished tuff", "polished_tuff", NULL, 1, 1, 0, { T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF },
      B_POLISHED_TUFF, 15, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Tuff bricks", "tuff_bricks", NULL, 1, 1, 0, { T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS },
      B_TUFF_BRICKS, 15, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Chiseled tuff", "chiseled_tuff", NULL, 1, 1, 0, { T_CHISELED_TUFF, T_CHISELED_TUFF, T_CHISELED_TUFF, T_POLISHED_TUFF, T_CHISELED_TUFF, T_CHISELED_TUFF },
      B_CHISELED_TUFF, 15, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Chiseled tuff bricks", "chiseled_tuff_bricks", NULL, 1, 1, 0, { T_CHISELED_TUFF_BRICKS, T_CHISELED_TUFF_BRICKS, T_CHISELED_TUFF_BRICKS, T_TUFF_BRICKS, T_CHISELED_TUFF_BRICKS, T_CHISELED_TUFF_BRICKS },
      B_CHISELED_TUFF_BRICKS, 15, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    { "Polished tuff stairs", "polished_tuff_stairs", "facing=south", 1, 0, 0, { T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF },
      B_POLISHED_TUFF_STAIRS, 15, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Tuff brick stairs", "tuff_brick_stairs", "facing=south", 1, 0, 0, { T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS },
      B_TUFF_BRICK_STAIRS, 15, TOOL_PICK, 1, SHAPE_STAIRS_S, 0, 0, 0 },
    { "Polished tuff slab", "polished_tuff_slab", "type=bottom", 1, 0, 0, { T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF },
      B_POLISHED_TUFF_SLAB, 15, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Tuff brick slab", "tuff_brick_slab", "type=bottom", 1, 0, 0, { T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS },
      B_TUFF_BRICK_SLAB, 15, TOOL_PICK, 1, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Polished tuff wall", "polished_tuff_wall", NULL, 1, 0, 0, { T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF, T_POLISHED_TUFF },
      B_POLISHED_TUFF_WALL, 15, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    { "Tuff brick wall", "tuff_brick_wall", NULL, 1, 0, 0, { T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS, T_TUFF_BRICKS },
      B_TUFF_BRICK_WALL, 15, TOOL_PICK, 1, SHAPE_WALL, 0, 0, 0 },
    /* 1.5: the new woods' blocks are filled in from their models at start-up (woods_init); these three are plants */
    [B_VINE] = { "Vine", "vine", "facing=south", 0, 0, 0, { T_VINE, T_VINE, T_VINE, T_VINE, T_VINE, T_VINE },
      B_AIR, 2, TOOL_NONE, 0, SHAPE_LADDER_S, 0, 0, BF_REPLACE },
    [B_LILY_PAD] = { "Lily pad", "lily_pad", NULL, 1, 0, 0, { T_LILY_PAD, T_LILY_PAD, T_LILY_PAD, T_LILY_PAD, T_LILY_PAD, T_LILY_PAD },
      B_LILY_PAD, 0, TOOL_NONE, 0, SHAPE_PLATE, 0, 0, 0 },
    [B_COCOA] = { "Cocoa", "cocoa", "facing=south,age=0", 0, 0, 0, { T_COCOA, T_COCOA, T_COCOA, T_COCOA, T_COCOA, T_COCOA },
      I_COCOA_BEANS, 2, TOOL_SAW, 0, SHAPE_KNOB_S, 0, 0, BF_ATTACH },
    /* 1.6.3: the shale ores give what the stone ones give, need the same pickaxe, and dig half as slow again */
#define CUBE(disp, idn, tex, dr, hd, tl, tr) \
    { disp, idn, NULL, 1, 1, 0, { tex, tex, tex, tex, tex, tex }, dr, hd, tl, tr, SHAPE_CUBE, 0, 0, 0 }
    [B_SHALE_COAL_ORE]    = CUBE("Shale coal ore",    "deepslate_coal_ore",     T_SHALE_ORE + 0, I_COAL,       45, TOOL_PICK, 2),
    [B_SHALE_IRON_ORE]    = CUBE("Shale iron ore",    "deepslate_iron_ore",     T_SHALE_ORE + 1, I_RAW_IRON,   45, TOOL_PICK, 2),
    [B_SHALE_GOLD_ORE]    = CUBE("Shale gold ore",    "deepslate_gold_ore",     T_SHALE_ORE + 2, I_RAW_GOLD,   45, TOOL_PICK, 3),
    [B_SHALE_DIAMOND_ORE] = CUBE("Shale diamond ore", "deepslate_diamond_ore",  T_SHALE_ORE + 3, I_DIAMOND,    45, TOOL_PICK, 4),
    [B_SHALE_LAPIS_ORE]   = CUBE("Shale lapis ore",   "deepslate_lapis_ore",    T_SHALE_ORE + 4, I_LAPIS,      45, TOOL_PICK, 2),
    [B_SHALE_SPARK_ORE]   = CUBE("Shale Spark ore",   "deepslate_redstone_ore", T_SHALE_ORE + 5, I_REDSTONE,   45, TOOL_PICK, 3),
    [B_SHALE_COPPER_ORE]  = CUBE("Shale copper ore",  "deepslate_copper_ore",   T_SHALE_ORE + 6, I_RAW_COPPER, 45, TOOL_PICK, 2),
    [B_SHALE_EMERALD_ORE] = CUBE("Shale emerald ore", "deepslate_emerald_ore",  T_SHALE_ORE + 7, I_EMERALD,    45, TOOL_PICK, 3),
    [B_SHALE_NITRE_ORE]   = CUBE("Shale nitre vein",  "deepslate_nitre_ore",    T_SHALE_ORE + 8, I_NITRE,      30, TOOL_PICK, 2),
    [B_BONE_BLOCK] = { "Bone block", "bone_block", NULL, 1, 1, 0, { T_BONE_SIDE, T_BONE_SIDE, T_BONE_TOP, T_BONE_TOP, T_BONE_SIDE, T_BONE_SIDE },
      B_BONE_BLOCK, 20, TOOL_PICK, 1, SHAPE_CUBE, 0, 0, 0 },
    /* 1.7.3: the mushroom islands' ground, and ice packed hard that never melts */
    [B_MYCELIUM] = { "Mycelium", "mycelium", NULL, 1, 1, 0, { T_MYCELIUM_SIDE, T_MYCELIUM_SIDE, T_MYCELIUM_TOP, T_DIRT, T_MYCELIUM_SIDE, T_MYCELIUM_SIDE },
      B_DIRT, 6, TOOL_SHOVEL, 0, SHAPE_CUBE, 0, 0, 0 },
    [B_PACKED_ICE] = CUBE("Packed ice", "packed_ice", T_PACKED_ICE, B_PACKED_ICE, 5, TOOL_PICK, 0),
    /* 1.7.4: the new lands' flowers, each with a dye of its own; Beta's rose stays in Beta's own lands */
    [B_POPPY]          = PLANT("Poppy",          "poppy",          T_POPPY,          B_POPPY, 0),
    [B_BLUE_ORCHID]    = PLANT("Blue orchid",    "blue_orchid",    T_BLUE_ORCHID,    B_BLUE_ORCHID, 0),
    [B_ALLIUM]         = PLANT("Allium",         "allium",         T_ALLIUM,         B_ALLIUM, 0),
    [B_AZURE_BLUET]    = PLANT("Azure bluet",    "azure_bluet",    T_AZURE_BLUET,    B_AZURE_BLUET, 0),
    [B_RED_TULIP]      = PLANT("Red tulip",      "red_tulip",      T_RED_TULIP,      B_RED_TULIP, 0),
    [B_ORANGE_TULIP]   = PLANT("Orange tulip",   "orange_tulip",   T_ORANGE_TULIP,   B_ORANGE_TULIP, 0),
    [B_WHITE_TULIP]    = PLANT("White tulip",    "white_tulip",    T_WHITE_TULIP,    B_WHITE_TULIP, 0),
    [B_PINK_TULIP]     = PLANT("Pink tulip",     "pink_tulip",     T_PINK_TULIP,     B_PINK_TULIP, 0),
    [B_OXEYE_DAISY]    = PLANT("Oxeye daisy",    "oxeye_daisy",    T_OXEYE_DAISY,    B_OXEYE_DAISY, 0),
    [B_CORNFLOWER]     = PLANT("Cornflower",     "cornflower",     T_CORNFLOWER,     B_CORNFLOWER, 0),
    [B_LILY_OF_THE_VALLEY] = PLANT("Lily of the valley", "lily_of_the_valley", T_LILY_OF_THE_VALLEY, B_LILY_OF_THE_VALLEY, 0),
    /* 1.7.4: two blocks tall, the lower half here and the upper as a state; grass and fern give nothing back */
    [B_SUNFLOWER]      = { "Sunflower",  "sunflower",  "half=lower", 0, 0, 0, { T_TALL_LOW, T_TALL_LOW, T_TALL_LOW, T_TALL_LOW, T_TALL_LOW, T_TALL_LOW },
      B_SUNFLOWER, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT },
    [B_LILAC]          = { "Lilac",      "lilac",      "half=lower", 0, 0, 0, { T_TALL_LOW + 2, T_TALL_LOW + 2, T_TALL_LOW + 2, T_TALL_LOW + 2, T_TALL_LOW + 2, T_TALL_LOW + 2 },
      B_LILAC, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT },
    [B_ROSE_BUSH]      = { "Rose bush",  "rose_bush",  "half=lower", 0, 0, 0, { T_TALL_LOW + 4, T_TALL_LOW + 4, T_TALL_LOW + 4, T_TALL_LOW + 4, T_TALL_LOW + 4, T_TALL_LOW + 4 },
      B_ROSE_BUSH, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT },
    [B_PEONY]          = { "Peony",      "peony",      "half=lower", 0, 0, 0, { T_TALL_LOW + 6, T_TALL_LOW + 6, T_TALL_LOW + 6, T_TALL_LOW + 6, T_TALL_LOW + 6, T_TALL_LOW + 6 },
      B_PEONY, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT },
    [B_LONG_GRASS]     = { "Long grass", "long_grass", "half=lower", 0, 0, 0, { T_TALL_LOW + 8, T_TALL_LOW + 8, T_TALL_LOW + 8, T_TALL_LOW + 8, T_TALL_LOW + 8, T_TALL_LOW + 8 },
      B_AIR, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT | BF_REPLACE },
    [B_LARGE_FERN]     = { "Large fern", "large_fern", "half=lower", 0, 0, 0, { T_TALL_LOW + 10, T_TALL_LOW + 10, T_TALL_LOW + 10, T_TALL_LOW + 10, T_TALL_LOW + 10, T_TALL_LOW + 10 },
      B_AIR, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT | BF_REPLACE },
    /* 1.7.4: spring plants. Leaf litter and wildflowers lie flat, one to four clumps in a block (amount, in level) */
    [B_LEAF_LITTER]    = { "Leaf litter", "leaf_litter", "amount=1", 0, 0, 0, { T_LEAF_LITTER, T_LEAF_LITTER, T_LEAF_LITTER, T_LEAF_LITTER, T_LEAF_LITTER, T_LEAF_LITTER },
      B_LEAF_LITTER, 0, TOOL_NONE, 0, SHAPE_FLAT, 0, 1, BF_PLANT },
    [B_WILDFLOWERS]    = { "Wildflowers", "wildflowers", "amount=1", 0, 0, 0, { T_WILDFLOWERS, T_WILDFLOWERS, T_WILDFLOWERS, T_WILDFLOWERS, T_WILDFLOWERS, T_WILDFLOWERS },
      B_WILDFLOWERS, 0, TOOL_NONE, 0, SHAPE_FLAT, 0, 1, BF_PLANT },
    [B_BUSH]           = PLANT("Bush",           "bush",           T_BUSH,           B_BUSH, 0),
    [B_FIREFLY_BUSH]   = { "Firefly bush", "firefly_bush", NULL, 0, 0, 2, { T_FIREFLY_BUSH, T_FIREFLY_BUSH, T_FIREFLY_BUSH, T_FIREFLY_BUSH, T_FIREFLY_BUSH, T_FIREFLY_BUSH },
      B_FIREFLY_BUSH, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT },   /* a little light, for the fireflies */
    [B_CACTUS_FLOWER]  = PLANT("Cactus flower",  "cactus_flower",  T_CACTUS_FLOWER,  B_CACTUS_FLOWER, 0),
    [B_SHORT_DRY_GRASS] = PLANT("Short dry grass", "short_dry_grass", T_SHORT_DRY_GRASS, B_AIR, BF_REPLACE),
    [B_TALL_DRY_GRASS] = PLANT("Tall dry grass", "tall_dry_grass", T_TALL_DRY_GRASS, B_AIR, BF_REPLACE),
    /* 1.7.4: a berry bush grows through four ages (in level); bamboo grows up to 14 tall */
    [B_SWEET_BERRY_BUSH] = { "Sweet berry bush", "sweet_berry_bush", "age=0", 0, 0, 0, { T_BERRY_BUSH, T_BERRY_BUSH, T_BERRY_BUSH, T_BERRY_BUSH, T_BERRY_BUSH, T_BERRY_BUSH },
      B_AIR, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT },
    [B_BAMBOO]         = PLANT("Bamboo",         "bamboo",         T_BAMBOO,         B_BAMBOO, 0),
    /* 1.7.6: drawn as a whole block, but a body sinks into it (unless it wears leather boots); a bucket takes it up */
    [B_POWDER_SNOW]    = { "Powder snow", "powder_snow", NULL, 0, 1, 0, { T_POWDER_SNOW, T_POWDER_SNOW, T_POWDER_SNOW, T_POWDER_SNOW, T_POWDER_SNOW, T_POWDER_SNOW },
      B_AIR, 3, TOOL_SHOVEL, 0, SHAPE_CUBE, 0, 0, 0 },
    /* 1.8.2: a campfire: use it to set your spawn. Rain leaves it burning; running water puts it out, and it still keeps
     * your spawn until it is broken */
    [B_CAMPFIRE]       = { "Campfire", "campfire", NULL, 1, 0, 15, { T_CAMPFIRE_SIDE, T_CAMPFIRE_SIDE, T_CAMPFIRE_TOP, T_CAMPFIRE_SIDE, T_CAMPFIRE_SIDE, T_CAMPFIRE_SIDE },
      B_CAMPFIRE, 20, TOOL_SAW, 0, SHAPE_SLAB_LOW, 0, 0, 0 },
    [B_CAMPFIRE_OUT]   = { "Campfire (out)", "campfire_out", NULL, 1, 0, 0, { T_CAMPFIRE_SIDE, T_CAMPFIRE_SIDE, T_CAMPFIRE_OUT_TOP, T_CAMPFIRE_SIDE, T_CAMPFIRE_SIDE, T_CAMPFIRE_SIDE },
      B_CAMPFIRE, 20, TOOL_SAW, 0, SHAPE_SLAB_LOW, 0, 0, 0 },
    /* 1.8.4: a grave holds what you carried when you died; it can't be broken (not by a blast either); use it */
    [B_GRAVE]          = { "Grave", "grave", NULL, 1, 1, 0, { T_GRAVE, T_GRAVE, T_GRAVE_TOP, T_GRAVE_TOP, T_GRAVE, T_GRAVE },
      B_AIR, 255, TOOL_NONE, 0, SHAPE_CUBE, 0, 0, 0 },
    /* 1.9.8: deep in the shale, an iron pickaxe for both. Ruby glows a little, so it shows red in a dark cave */
    [B_RUBY_ORE]       = { "Ruby ore", "ruby_ore", NULL, 1, 1, 3, { T_RUBY_ORE, T_RUBY_ORE, T_RUBY_ORE, T_RUBY_ORE, T_RUBY_ORE, T_RUBY_ORE },
      I_RUBY, 45, TOOL_PICK, 3, SHAPE_CUBE, 0, 0, 0 },
    [B_TUNGSTEN_ORE]   = CUBE("Tungsten ore", "tungsten_ore", T_TUNGSTEN_ORE, I_RAW_TUNGSTEN, 45, TOOL_PICK, 3),
#undef CUBE
};
static const bid_t SHALE_ORES_OF[9] = { B_COAL_ORE, B_IRON_ORE, B_GOLD_ORE, B_DIAMOND_ORE, B_LAPIS_ORE, B_REDSTONE_ORE,
                                        B_COPPER_ORE, B_EMERALD_ORE, B_NITRE_ORE };
bid_t ore_of_shale(bid_t id) { return id >= B_SHALE_ORE && id < B_SHALE_ORE + 9 ? SHALE_ORES_OF[id - B_SHALE_ORE] : 0; }
bid_t shale_of_ore(bid_t id)
{
    int i;
    for (i = 0; i < 9; i++) if (SHALE_ORES_OF[i] == id) return (bid_t)(B_SHALE_ORE + i);
    return 0;
}
typedef char tex_fits_quad[T_COUNT <= TEX_MAX ? 1 : -1];   /* 1.9.8: a quad and the mesh key keep 10 bits of texture (9 from 1.3.1) */
typedef char blocks_fit_below_items[(int)B_COUNT <= (int)I_STICK ? 1 : -1];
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
    /* 0.7 */
    { 1, { { 0, 0, 0, 4, 0, 4 } } },                         /* flat: wire, drawn in place of the top of the block under it */
    { 1, { { 0, 0, 0, 4, 1, 4 } } },                         /* plates and repeaters */
    { 1, { { 0, 0, 0, 4, 4, 4 } } },                         /* a whole cube that needs more textures than whole cubes may use */
    { 1, { { 1, 0, 1, 3, 1, 3 } } },                         /* knobs: on the floor */
    { 1, { { 1, 1, 0, 3, 3, 1 } } },                         /* on a wall to the north, facing south */
    { 1, { { 1, 1, 3, 3, 3, 4 } } },
    { 1, { { 0, 1, 1, 1, 3, 3 } } },
    { 1, { { 3, 1, 1, 4, 3, 3 } } },
    { 1, { { 0, 0, 0, 4, 3, 4 } } },                         /* a pushed-out piston base: facing up */
    { 1, { { 0, 1, 0, 4, 4, 4 } } },                         /* down */
    { 1, { { 0, 0, 0, 4, 4, 3 } } },                         /* south */
    { 1, { { 0, 0, 1, 4, 4, 4 } } },                         /* north */
    { 1, { { 0, 0, 0, 3, 4, 4 } } },                         /* east */
    { 1, { { 1, 0, 0, 4, 4, 4 } } },                         /* west */
    { 2, { { 0, 3, 0, 4, 4, 4 }, { 1, 0, 1, 3, 3, 3 } } },   /* piston heads: the plate and the rod, facing up */
    { 2, { { 0, 0, 0, 4, 1, 4 }, { 1, 1, 1, 3, 4, 3 } } },
    { 2, { { 0, 0, 3, 4, 4, 4 }, { 1, 1, 0, 3, 3, 3 } } },
    { 2, { { 0, 0, 0, 4, 4, 1 }, { 1, 1, 1, 3, 3, 4 } } },
    { 2, { { 3, 0, 0, 4, 4, 4 }, { 0, 1, 1, 3, 3, 3 } } },
    { 2, { { 0, 0, 0, 1, 4, 4 }, { 1, 1, 1, 4, 3, 3 } } },
    { 1, { { 0, 0, 1, 4, 4, 3 } } },                         /* portals: a sheet across x */
    { 1, { { 1, 0, 0, 3, 4, 4 } } },                         /* across z */
    /* 0.7.2: wall torches, two planes: one along the wall, one across it. 1.2: both show the same upright stick and
     * the mesh leans their tops out from the wall together (QUAD_LEAN), so they cross at the stick and read as one
     * torch; the plane across covers only the half by the wall, where its stick is */
    { 2, { { 0, 0, 1, 4, 4, 1 }, { 2, 0, 0, 2, 4, 2 } } },   /* facing south: on a wall to the north */
    { 2, { { 0, 0, 3, 4, 4, 3 }, { 2, 0, 2, 2, 4, 4 } } },   /* facing north */
    { 2, { { 1, 0, 0, 1, 4, 4 }, { 0, 0, 2, 2, 4, 2 } } },   /* facing east: on a wall to the west */
    { 2, { { 3, 0, 0, 3, 4, 4 }, { 2, 0, 2, 4, 4, 2 } } },   /* facing west */
    /* 0.8 */
    { 1, { { 1, 0, 0, 4, 2, 4 } } },                         /* a cake with a quarter, a half, three quarters eaten */
    { 1, { { 2, 0, 0, 4, 2, 4 } } },
    { 1, { { 3, 0, 0, 4, 2, 4 } } },
    { 1, { { 0, 0, 1, 4, 4, 1 } } },                         /* ladders: facing south, on a wall to the north */
    { 1, { { 0, 0, 3, 4, 4, 3 } } },
    { 1, { { 1, 0, 0, 1, 4, 4 } } },
    { 1, { { 3, 0, 0, 3, 4, 4 } } },
    { 2, { { 0, 2, 2, 4, 4, 2 }, { 2, 0, 2, 3, 2, 3 } } },   /* a sign on a post: the board along x, and the post */
    { 2, { { 2, 2, 0, 2, 4, 4 }, { 2, 0, 2, 3, 2, 3 } } },   /* the board along z */
    { 1, { { 0, 1, 1, 4, 3, 1 } } },                         /* signs on walls, like ladders */
    { 1, { { 0, 1, 3, 4, 3, 3 } } },
    { 1, { { 1, 1, 0, 1, 3, 4 } } },
    { 1, { { 3, 1, 0, 3, 3, 4 } } },
    { 1, { { 1, 0, 1, 3, 4, 3 } } },                         /* a fence post */
    { 1, { { 0, 0, 0, 4, 0, 4 } } },                         /* 0.9: an ascending rail: the floor plane, which the mesh tilts */
    { 1, { { 2, 0, 2, 3, 2, 3 } } },                         /* 0.9.7: a turned sign's post (the board is drawn turned) */
    { 0, { { 0 } } }, { 0, { { 0 } } }, { 0, { { 0 } } }, { 0, { { 0 } } },   /* 0.9.7: painting cells: the picture is drawn whole */
    { 2, { { 0, 2, 0, 4, 4, 4 }, { 0, 0, 0, 4, 2, 2 } } },   /* 1.4: stairs hung upside down: a top slab, the step under its north half */
    { 2, { { 0, 2, 0, 4, 4, 4 }, { 0, 0, 2, 4, 2, 4 } } },
    { 2, { { 0, 2, 0, 4, 4, 4 }, { 2, 0, 0, 4, 2, 4 } } },
    { 2, { { 0, 2, 0, 4, 4, 4 }, { 0, 0, 0, 2, 2, 4 } } },
    { 1, { { 1, 0, 1, 3, 4, 3 } } },                         /* a wall's post */
    { 2, { { 0, 0, 2, 4, 4, 2 }, { 2, 0, 0, 2, 4, 4 } } },   /* iron bars alone: two planes, crossed */
    { 1, { { 0, 1, 1, 4, 4, 3 } } },                         /* a shut gate across x (the mesh draws it as a frame) */
    { 1, { { 1, 1, 0, 3, 4, 4 } } },                         /* across z */
    { 2, { { 0, 1, 0, 1, 4, 2 }, { 3, 1, 0, 4, 4, 2 } } },   /* open, swung north: each half against its post */
    { 2, { { 0, 1, 2, 1, 4, 4 }, { 3, 1, 2, 4, 4, 4 } } },
    { 2, { { 2, 1, 0, 4, 4, 1 }, { 2, 1, 3, 4, 4, 4 } } },
    { 2, { { 0, 1, 0, 2, 4, 1 }, { 0, 1, 3, 2, 4, 4 } } },
    { 1, { { 0, 0, 0, 4, 4, 4 } } },   /* a chest: about this; chest_box has it to the sixteenth */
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
    static char door[16][64], stairs[4][16], lit[4][32];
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
        if (h) tex_all(b, T_DOOR_TOP);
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

/* 1.4: building shapes' states, after every older state so none of them moves */
static void shapes14_states(void)
{
    static const uint8_t STAIR[4] = { SHAPE_STAIRS_S, SHAPE_STAIRS_N, SHAPE_STAIRS_E, SHAPE_STAIRS_W };
    static const uint8_t UNDER[4] = { SHAPE_STAIRS_S_TOP, SHAPE_STAIRS_N_TOP, SHAPE_STAIRS_E_TOP, SHAPE_STAIRS_W_TOP };
    static const uint8_t SWUNG[4] = { SHAPE_GATE_OPEN_S, SHAPE_GATE_OPEN_N, SHAPE_GATE_OPEN_E, SHAPE_GATE_OPEN_W };
    static const bid_t OLD_STAIRS[4] = { B_PLANK_STAIRS, B_COBBLE_STAIRS, B_BIRCH_STAIRS, B_SPRUCE_STAIRS };
    static char st[8][32], gate[8][32];
    int f, b, o, k;
    for (f = 0; f < 4; f++) {
        snprintf(st[f], sizeof(st[f]), "facing=%s", FACING[f]);
        snprintf(st[4 + f], sizeof(st[4 + f]), "facing=%s,half=top", FACING[f]);
    }
    for (b = B_MOSSY_COBBLE_STAIRS; b <= B_SHALE_TILE_STAIRS; b++) for (f = 1; f < 4; f++) add_state((bid_t)b, st[f])->shape = STAIR[f];
    for (b = B_MOSSY_COBBLE_SLAB; b <= B_SHALE_TILE_SLAB; b++) add_state((bid_t)b, "type=top")->shape = SHAPE_SLAB_HIGH;
    for (k = 0; k < 4 + B_SHALE_TILE_STAIRS - B_MOSSY_COBBLE_STAIRS + 1; k++) {        /* every stairs, old and new, upside down */
        bid_t s = k < 4 ? OLD_STAIRS[k] : (bid_t)(B_MOSSY_COBBLE_STAIRS + k - 4);
        for (f = 0; f < 4; f++) add_state(s, st[4 + f])->shape = UNDER[f];
    }
    for (b = B_STRIPPED_OAK_LOG; b <= B_STRIPPED_SPRUCE_LOG; b++) {   /* lying along x or z, as logs do */
        int t = BLOCKS[b].tex[2], sd = BLOCKS[b].tex[0];
        BlockInfo *x = add_state((bid_t)b, "axis=x"), *z;
        x->tex[0] = x->tex[1] = (uint16_t)t; x->tex[2] = x->tex[3] = x->tex[4] = x->tex[5] = (uint16_t)sd;
        z = add_state((bid_t)b, "axis=z");
        z->tex[4] = z->tex[5] = (uint16_t)t; z->tex[0] = z->tex[1] = z->tex[2] = z->tex[3] = (uint16_t)sd;
    }
    for (f = 0, k = 0; f < 4; f++) for (o = 0; o < 2; o++, k++)
        snprintf(gate[k], sizeof(gate[k]), "facing=%s,open=%s", FACING[f], o ? "true" : "false");
    for (b = B_OAK_GATE; b <= B_SPRUCE_GATE; b++) for (k = 1; k < 8; k++) {   /* open ones stand aside: nothing to bump into */
        BlockInfo *g = add_state((bid_t)b, gate[k]);
        f = k / 2; o = k & 1;
        g->shape = o ? SWUNG[f] : f < 2 ? SHAPE_GATE_X : SHAPE_GATE_Z;
        g->solid = (uint8_t)!o;
    }
}

/* 1.4.1: the tuff stairs and slabs, and gates kept open or shut by power, after every older state */
static void shapes141_states(void)
{
    static const uint8_t STAIR[4] = { SHAPE_STAIRS_S, SHAPE_STAIRS_N, SHAPE_STAIRS_E, SHAPE_STAIRS_W };
    static const uint8_t UNDER[4] = { SHAPE_STAIRS_S_TOP, SHAPE_STAIRS_N_TOP, SHAPE_STAIRS_E_TOP, SHAPE_STAIRS_W_TOP };
    static const uint8_t SWUNG[4] = { SHAPE_GATE_OPEN_S, SHAPE_GATE_OPEN_N, SHAPE_GATE_OPEN_E, SHAPE_GATE_OPEN_W };
    static char st[8][32], gate[8][48];
    int f, b, o, k;
    for (f = 0; f < 4; f++) {
        snprintf(st[f], sizeof(st[f]), "facing=%s", FACING[f]);
        snprintf(st[4 + f], sizeof(st[4 + f]), "facing=%s,half=top", FACING[f]);
    }
    for (b = B_POLISHED_TUFF_STAIRS; b <= B_TUFF_BRICK_STAIRS; b++) {
        for (f = 1; f < 4; f++) add_state((bid_t)b, st[f])->shape = STAIR[f];
        for (f = 0; f < 4; f++) add_state((bid_t)b, st[4 + f])->shape = UNDER[f];
    }
    for (b = B_POLISHED_TUFF_SLAB; b <= B_TUFF_BRICK_SLAB; b++) add_state((bid_t)b, "type=top")->shape = SHAPE_SLAB_HIGH;
    for (f = 0, k = 0; f < 4; f++) for (o = 0; o < 2; o++, k++)
        snprintf(gate[k], sizeof(gate[k]), "facing=%s,open=%s,powered=true", FACING[f], o ? "true" : "false");
    for (b = B_OAK_GATE; b <= B_SPRUCE_GATE; b++) for (k = 0; k < 8; k++) {
        BlockInfo *g = add_state((bid_t)b, gate[k]);
        f = k / 2; o = k & 1;
        g->shape = o ? SWUNG[f] : f < 2 ? SHAPE_GATE_X : SHAPE_GATE_Z;
        g->solid = (uint8_t)!o;
    }
}

int stairs_shaped(int s)
{
    return (s >= SHAPE_STAIRS_N && s <= SHAPE_STAIRS_W) || (s >= SHAPE_STAIRS_N_TOP && s <= SHAPE_STAIRS_W_TOP);
}
static int st_dir(int s)                            /* which way it climbs: 0 +x, 1 -x, 2 +z, 3 -z */
{
    static const int8_t D[4] = { 3, 2, 0, 1 };     /* N S E W */
    return D[s >= SHAPE_STAIRS_N_TOP ? s - SHAPE_STAIRS_N_TOP : s - SHAPE_STAIRS_N];
}
static int st_top(int s) { return s >= SHAPE_STAIRS_N_TOP; }
static void st_half(int d, uint8_t r[4])            /* the half of the cell toward d: x0 x1 z0 z1 */
{
    r[0] = 0; r[1] = 4; r[2] = 0; r[3] = 4;
    if (d == 0) r[0] = 2; else if (d == 1) r[1] = 2; else if (d == 2) r[2] = 2; else r[3] = 2;
}
/* 1.4.1: stairs turn a corner by the stairs beside them, the way later Minecraft does it: stairs behind the high side,
 * turned across, make an outer corner (a quarter of the step); stairs in front of the low side, turned across, make an
 * inner one (three quarters). Nothing is stored: stairs already standing in a world turn their corners too */
int stairs_boxes(bid_t id, const bid_t nb[4], uint8_t out[3][6])
{
    int s = BLOCKS[id].shape, f = st_dir(s), top = st_top(s), kind = 0, side = 0, n = 0, k;
    int ulo = top ? 0 : 2, uhi = top ? 2 : 4;
    uint8_t a[4], c[4];
    bid_t back = nb[f], front = nb[f ^ 1];
    int bs = BLOCKS[back].shape, fs = BLOCKS[front].shape;
#define TAKES(x) (!stairs_shaped(BLOCKS[x].shape) || st_dir(BLOCKS[x].shape) != f || st_top(BLOCKS[x].shape) != top)
    if (stairs_shaped(bs) && st_top(bs) == top && (st_dir(bs) >> 1) != (f >> 1) && TAKES(nb[st_dir(bs) ^ 1])) { kind = 1; side = st_dir(bs); }
    else if (stairs_shaped(fs) && st_top(fs) == top && (st_dir(fs) >> 1) != (f >> 1) && TAKES(nb[st_dir(fs)])) { kind = 2; side = st_dir(fs); }
#undef TAKES
    out[n][0] = 0; out[n][1] = (uint8_t)(top ? 2 : 0); out[n][2] = 0; out[n][3] = 4; out[n][4] = (uint8_t)(top ? 4 : 2); out[n][5] = 4; n++;
    st_half(f, a);
    if (kind == 1) { st_half(side, c); for (k = 0; k < 4; k += 2) { if (c[k] > a[k]) a[k] = c[k]; if (c[k + 1] < a[k + 1]) a[k + 1] = c[k + 1]; } }
    out[n][0] = a[0]; out[n][1] = (uint8_t)ulo; out[n][2] = a[2]; out[n][3] = a[1]; out[n][4] = (uint8_t)uhi; out[n][5] = a[3]; n++;
    if (kind == 2) {                                /* and the quarter of the other half on that side */
        st_half(side, c); st_half(f ^ 1, a);
        for (k = 0; k < 4; k += 2) { if (c[k] > a[k]) a[k] = c[k]; if (c[k + 1] < a[k + 1]) a[k + 1] = c[k + 1]; }
        out[n][0] = a[0]; out[n][1] = (uint8_t)ulo; out[n][2] = a[2]; out[n][3] = a[1]; out[n][4] = (uint8_t)uhi; out[n][5] = a[3]; n++;
    }
    return n;
}

/* 1.4: two slabs, one on the other, make this block */
bid_t slab_double(bid_t slab)
{
    if (WOOD_PART(slab) == WP_SLAB) return WOOD_BLOCK(WOOD_OF(slab), WP_PLANKS);   /* 1.5: any wood's, by its table */
    static const bid_t TWO[][2] = {
        { B_PLANK_SLAB, B_PLANKS },
        { B_COBBLE_SLAB, B_COBBLE },
        { B_STONE_SLAB, B_SMOOTH_STONE },
        { B_SANDSTONE_SLAB, B_SANDSTONE },
        { B_BIRCH_SLAB, B_BIRCH_PLANKS },
        { B_SPRUCE_SLAB, B_SPRUCE_PLANKS },
        { B_MOSSY_COBBLE_SLAB, B_MOSSY_COBBLE },
        { B_STONE_PLAIN_SLAB, B_STONE },
        { B_POLISHED_TUFF_SLAB, B_POLISHED_TUFF },
        { B_TUFF_BRICK_SLAB, B_TUFF_BRICKS },
        { B_STONE_BRICK_SLAB, B_STONE_BRICKS },
        { B_MOSSY_STONE_BRICK_SLAB, B_MOSSY_STONE_BRICKS },
        { B_BRICK_SLAB, B_BRICK },
        { B_SMOOTH_SANDSTONE_SLAB, B_SMOOTH_SANDSTONE },
        { B_CUT_SANDSTONE_SLAB, B_CUT_SANDSTONE },
        { B_RED_SANDSTONE_SLAB, B_RED_SANDSTONE },
        { B_SMOOTH_RED_SANDSTONE_SLAB, B_SMOOTH_RED_SANDSTONE },
        { B_CUT_RED_SANDSTONE_SLAB, B_CUT_RED_SANDSTONE },
        { B_GRANITE_SLAB, B_GRANITE },
        { B_POLISHED_GRANITE_SLAB, B_POLISHED_GRANITE },
        { B_DIORITE_SLAB, B_DIORITE },
        { B_POLISHED_DIORITE_SLAB, B_POLISHED_DIORITE },
        { B_ANDESITE_SLAB, B_ANDESITE },
        { B_POLISHED_ANDESITE_SLAB, B_POLISHED_ANDESITE },
        { B_TUFF_SLAB, B_TUFF },
        { B_COBBLED_SHALE_SLAB, B_COBBLED_DEEPSLATE },
        { B_POLISHED_SHALE_SLAB, B_POLISHED_DEEPSLATE },
        { B_SHALE_BRICK_SLAB, B_DEEPSLATE_BRICKS },
        { B_SHALE_TILE_SLAB, B_DEEPSLATE_TILES }
    };
    unsigned i;
    for (i = 0; i < sizeof(TWO) / sizeof(TWO[0]); i++) if (TWO[i][0] == slab) return TWO[i][1];
    return B_AIR;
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
    int l, k, i;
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
        for (i = 0; i < 6; i++) b->tex[i] = k == LIQ_WATER ? T_WATER_FLOW : T_LAVA_FLOW;   /* 1.9.8: it runs; a lake only sways */
        LIQUID[k][l] = (bid_t)(b - BLOCKS);
    }
}

/* 0.7: redstone and portal states. Directions: 0 south (+z), 1 north, 2 east (+x), 3 west, 4 up, 5 down */
static const char *const DIR6[6] = { "south", "north", "east", "west", "up", "down" };

/* 0.7.2: a torch on a wall (d: 0 south, 1 north, 2 east, 3 west, the way it faces) leans out from it. The plane across
 * the wall shows the stick a quarter block from the wall (lean: by the low end, lean + 1 by the high end); 1.2: upright,
 * as the mesh leans both planes together */
static void wall_torch(BlockInfo *b, int d, int lean)
{
    static const uint8_t SH[4] = { SHAPE_TORCH_S, SHAPE_TORCH_N, SHAPE_TORCH_E, SHAPE_TORCH_W };
    int up = b->tex[0], across = d < 2 ? 0 : 4;          /* x faces show z, z faces show x */
    b->shape = SH[d];
    b->tex[across] = b->tex[across + 1] = (uint8_t)(lean + (d & 1));
    b->tex[4 - across] = b->tex[5 - across] = (uint8_t)up;
}

static void redstone_states(void)
{
    static const uint8_t KNOB[4] = { SHAPE_KNOB_S, SHAPE_KNOB_N, SHAPE_KNOB_E, SHAPE_KNOB_W };
    static const uint8_t PBASE[6] = { SHAPE_PISTON_S, SHAPE_PISTON_N, SHAPE_PISTON_E, SHAPE_PISTON_W, SHAPE_PISTON_UP, SHAPE_PISTON_DOWN };
    static const uint8_t PHEAD[6] = { SHAPE_HEAD_S, SHAPE_HEAD_N, SHAPE_HEAD_E, SHAPE_HEAD_W, SHAPE_HEAD_UP, SHAPE_HEAD_DOWN };
    static const uint8_t FACE[6] = { 4, 5, 0, 1, 2, 3 };   /* the texture face each direction points out of */
    static char torch[4][16], rtorch[9][32], wire[16][12], lever[9][40], button[7][40], rep[31][48], pist[2][11][40], head[11][40];
    int f, k, i, p, n;
    BlockInfo *b;
    for (f = 0; f < 4; f++) {
        snprintf(torch[f], sizeof(torch[f]), "facing=%s", DIR6[f]);
        wall_torch(add_state(B_TORCH, torch[f]), f, T_TORCH_LEAN);
    }
    for (k = 0, i = 0; k < 2; k++) for (f = 0; f < 5; f++) {   /* lit on the walls, then every way unlit */
        int d = f < 4 ? f : 4;
        if (!k && f == 4) continue;
        snprintf(rtorch[i], sizeof(rtorch[i]), "facing=%s,lit=%s", DIR6[d], k ? "false" : "true");
        b = add_state(B_REDSTONE_TORCH, rtorch[i++]);
        if (k) { tex_all(b, T_RTORCH_OFF); b->emit = 0; }
        if (d < 4) wall_torch(b, d, k ? T_RTORCH_OFF_LEAN : T_RTORCH_ON_LEAN);
    }
    for (p = 1; p <= 15; p++) {
        snprintf(wire[p], sizeof(wire[p]), "power=%d", p);
        b = add_state(B_WIRE, wire[p]);
        tex_all(b, T_WIRE_ON);
        b->level = (uint8_t)p;                     /* the renderer can dim the dust by its power */
    }
    for (k = 0, i = 0; k < 2; k++) for (f = 0; f < 5; f++) {
        int d = f < 4 ? f : 4;
        if (!k && f == 4) continue;
        snprintf(lever[i], sizeof(lever[i]), "facing=%s,powered=%s", DIR6[d], k ? "true" : "false");
        b = add_state(B_LEVER, lever[i++]);
        b->shape = d < 4 ? KNOB[d] : SHAPE_KNOB_DOWN;
        if (k) tex_all(b, T_LEVER_ON);
    }
    for (k = 0, i = 0; k < 2; k++) for (f = 0; f < 4; f++) {
        if (!k && !f) continue;
        snprintf(button[i], sizeof(button[i]), "facing=%s,powered=%s", DIR6[f], k ? "true" : "false");
        add_state(B_BUTTON, button[i++])->shape = KNOB[f];
    }
    add_state(B_STONE_PLATE, "powered=true");
    add_state(B_WOOD_PLATE, "powered=true");
    BLOCKS[B_REPEATER].tex[2] = T_REPEATER;
    for (k = 0, i = 0; k < 2; k++) for (n = 1; n <= 4; n++) for (f = 0; f < 4; f++) {
        if (!k && n == 1 && !f) continue;
        snprintf(rep[i], sizeof(rep[i]), "facing=%s,delay=%d,powered=%s", DIR6[f], n, k ? "true" : "false");
        b = add_state(B_REPEATER, rep[i++]);
        b->tex[2] = (uint8_t)(T_REPEATER + f + 4 * k);
        b->level = (uint8_t)n;                     /* the delay, in redstone ticks */
        if (k) b->emit = 9;                        /* 0.9.3: a powered repeater glows a little, as in Beta */
    }
    for (p = 0; p < 2; p++) {
        bid_t base = p ? B_STICKY_PISTON : B_PISTON;
        for (k = 0, i = 0; k < 2; k++) for (f = 0; f < 6; f++) {
            if (!k && f == 4) continue;
            snprintf(pist[p][i], sizeof(pist[p][i]), "facing=%s,extended=%s", DIR6[f], k ? "true" : "false");
            b = add_state(base, pist[p][i++]);
            tex_all(b, T_PISTON_SIDE);
            b->tex[FACE[f]] = k ? T_PISTON_INNER : p ? T_STICKY_FACE : T_PISTON_FACE;
            b->tex[FACE[f] ^ 1] = T_PISTON_BACK;
            if (k) { b->shape = PBASE[f]; b->opaque = 0; }
        }
        BLOCKS[base].tex[3] = T_PISTON_BACK;
    }
    for (k = 0, i = 0; k < 2; k++) for (f = 0; f < 6; f++) {
        if (!k && f == 4) continue;
        snprintf(head[i], sizeof(head[i]), "facing=%s,type=%s", DIR6[f], k ? "sticky" : "normal");
        b = add_state(B_PISTON_HEAD, head[i++]);
        tex_all(b, T_PISTON_SIDE);
        b->tex[FACE[f]] = k ? T_STICKY_FACE : T_PISTON_FACE;
        b->shape = PHEAD[f];
    }
    add_state(B_PORTAL, "axis=z")->shape = SHAPE_PORTAL_Z;
    BLOCKS[B_REPEATER].level = 1;
    /* doors held open or shut by power: the same doors with powered=true, last so no older state moves */
    {
        static const uint8_t SHUT[4] = { SHAPE_PANEL_Z0, SHAPE_PANEL_Z3, SHAPE_PANEL_X0, SHAPE_PANEL_X3 };
        static const uint8_t OPEN[4] = { SHAPE_PANEL_X0, SHAPE_PANEL_X3, SHAPE_PANEL_Z3, SHAPE_PANEL_Z0 };
        static char door[16][64];
        int h, o;
        for (f = 0, i = 0; f < 4; f++) for (h = 0; h < 2; h++) for (o = 0; o < 2; o++, i++) {
            snprintf(door[i], sizeof(door[i]), "facing=%s,half=%s,open=%s,powered=true", DIR6[f], h ? "upper" : "lower", o ? "true" : "false");
            b = add_state(B_DOOR, door[i]);
            b->shape = o ? OPEN[f] : SHUT[f];
            if (h) tex_all(b, T_DOOR_TOP);
        }
    }
}

/* 0.7.1: the new blocks' states, after every older one so no older state moves */
static void gap_states(void)
{
    static const uint8_t SHUT[4] = { SHAPE_PANEL_Z0, SHAPE_PANEL_Z3, SHAPE_PANEL_X0, SHAPE_PANEL_X3 };
    static const uint8_t OPEN[4] = { SHAPE_PANEL_X0, SHAPE_PANEL_X3, SHAPE_PANEL_Z3, SHAPE_PANEL_Z0 };
    static const uint8_t FRONT[4] = { 4, 5, 0, 1 };
    static char door[2][16][64], jack[4][16];
    BlockInfo *b;
    int f, h, o, p, i;
    BLOCKS[B_STONE_SLAB].tex[2] = BLOCKS[B_STONE_SLAB].tex[3] = T_SLAB_TOP;
    BLOCKS[B_SANDSTONE_SLAB].tex[2] = BLOCKS[B_SANDSTONE_SLAB].tex[3] = T_SANDSTONE_TOP;
    add_state(B_STONE_SLAB, "type=top")->shape = SHAPE_SLAB_HIGH;
    add_state(B_SANDSTONE_SLAB, "type=top")->shape = SHAPE_SLAB_HIGH;
    for (p = 0; p < 2; p++)                          /* an iron door has every state a wooden door has */
        for (f = 0, i = 0; f < 4; f++) for (h = 0; h < 2; h++) for (o = 0; o < 2; o++, i++) {
            if (!p && !f && !h && !o) continue;          /* the default state */
            snprintf(door[p][i], sizeof(door[p][i]), "facing=%s,half=%s,open=%s%s", FACING[f], h ? "upper" : "lower",
                     o ? "true" : "false", p ? ",powered=true" : "");
            b = add_state(B_IRON_DOOR, door[p][i]);
            b->shape = o ? OPEN[f] : SHUT[f];
            if (h) tex_all(b, T_IRON_DOOR_TOP);
        }
    add_state(B_LEAVES, "persistent=true");           /* leaves the player put down never decay */
    add_state(B_BIRCH_LEAVES, "persistent=true");
    add_state(B_SPRUCE_LEAVES, "persistent=true");
    for (f = 1; f < 4; f++) {                        /* a jack o'lantern's face looks back at the player, like a furnace */
        snprintf(jack[f], sizeof(jack[f]), "facing=%s", FACING[f]);
        b = add_state(B_JACK_O_LANTERN, jack[f]);
        b->tex[0] = b->tex[1] = b->tex[4] = b->tex[5] = T_PUMPKIN_SIDE;
        b->tex[FRONT[f]] = T_JACK_FACE;
    }
    add_state(B_OAK_SAPLING, "stage=1");              /* half grown: the next growth makes a tree */
    add_state(B_BIRCH_SAPLING, "stage=1");
    add_state(B_SPRUCE_SAPLING, "stage=1");
}

/* 0.7.3: the new woods' slabs, stairs, doors, buttons and plates have the same states as oak's (stone's, for the button) */
static void wood_states(void)
{
    static const uint8_t STAIR[4] = { SHAPE_STAIRS_S, SHAPE_STAIRS_N, SHAPE_STAIRS_E, SHAPE_STAIRS_W };
    static const uint8_t SHUT[4] = { SHAPE_PANEL_Z0, SHAPE_PANEL_Z3, SHAPE_PANEL_X0, SHAPE_PANEL_X3 };
    static const uint8_t OPEN[4] = { SHAPE_PANEL_X0, SHAPE_PANEL_X3, SHAPE_PANEL_Z3, SHAPE_PANEL_Z0 };
    static const uint8_t KNOB[4] = { SHAPE_KNOB_S, SHAPE_KNOB_N, SHAPE_KNOB_E, SHAPE_KNOB_W };
    static char stairs[4][16], door[2][16][64], button[8][40];
    int f, h, o, p, i, k, w;
    add_state(B_BIRCH_SLAB, "type=top")->shape = SHAPE_SLAB_HIGH;
    add_state(B_SPRUCE_SLAB, "type=top")->shape = SHAPE_SLAB_HIGH;
    for (f = 1; f < 4; f++) {
        snprintf(stairs[f], sizeof(stairs[f]), "facing=%s", FACING[f]);
        add_state(B_BIRCH_STAIRS, stairs[f])->shape = STAIR[f];
        add_state(B_SPRUCE_STAIRS, stairs[f])->shape = STAIR[f];
    }
    for (p = 0; p < 2; p++)
        for (f = 0, i = 0; f < 4; f++) for (h = 0; h < 2; h++) for (o = 0; o < 2; o++, i++) {
            if (!p && !f && !h && !o) continue;
            snprintf(door[p][i], sizeof(door[p][i]), "facing=%s,half=%s,open=%s%s", FACING[f], h ? "upper" : "lower",
                     o ? "true" : "false", p ? ",powered=true" : "");
            for (w = 0; w < 2; w++) {
                BlockInfo *b = add_state(w ? B_SPRUCE_DOOR : B_BIRCH_DOOR, door[p][i]);
                b->shape = o ? OPEN[f] : SHUT[f];
                if (h) tex_all(b, w ? T_SPRUCE_DOOR_TOP : T_BIRCH_DOOR_TOP);
            }
        }
    for (k = 0, i = 0; k < 2; k++) for (f = 0; f < 4; f++) {
        if (!k && !f) continue;
        snprintf(button[i], sizeof(button[i]), "facing=%s,powered=%s", FACING[f], k ? "true" : "false");
        add_state(B_BIRCH_BUTTON, button[i])->shape = KNOB[f];
        add_state(B_SPRUCE_BUTTON, button[i++])->shape = KNOB[f];
    }
    add_state(B_BIRCH_PLATE, "powered=true");
    add_state(B_SPRUCE_PLATE, "powered=true");
}

/* 0.8: home and farming, after every older state */
static void home_states(void)
{
    static const uint8_t SHUT[4] = { SHAPE_PANEL_Z0, SHAPE_PANEL_Z3, SHAPE_PANEL_X0, SHAPE_PANEL_X3 };
    static const uint8_t LADDER[4] = { SHAPE_LADDER_S, SHAPE_LADDER_N, SHAPE_LADDER_E, SHAPE_LADDER_W };
    static const uint8_t WSIGN[4] = { SHAPE_WSIGN_S, SHAPE_WSIGN_N, SHAPE_WSIGN_E, SHAPE_WSIGN_W };
    static const uint8_t FRONT[4] = { 4, 5, 0, 1 };
    static char bed[8][32], age[8][8], bites[6][10], ladder[4][16], sign[4][20], wsign[4][16], art[16][24], trap[16][48];
    BlockInfo *b;
    int f, k, o, p, i;
    BLOCKS[B_BED].tex[2] = T_BED_TOP;                   /* the top turns with the bed, so the pillow is at the head end */
    for (f = 0, i = 0; f < 4; f++) for (k = 0; k < 2; k++, i++) {   /* the foot, and the head one step the way it faces */
        if (!f && !k) continue;
        snprintf(bed[i], sizeof(bed[i]), "facing=%s,part=%s", FACING[f], k ? "head" : "foot");
        b = add_state(B_BED, bed[i]);
        b->tex[2] = (uint8_t)(T_BED_TOP + k * 4 + f);
    }
    add_state(B_FARMLAND, "moisture=7")->tex[2] = T_FARMLAND_WET;
    for (k = 1; k < 8; k++) {
        snprintf(age[k], sizeof(age[k]), "age=%d", k);
        b = add_state(B_WHEAT, age[k]);
        tex_all(b, T_WHEAT + k);
        b->level = (uint8_t)k;
        if (k == 7) b->drop = I_WHEAT;
    }
    for (k = 1; k < 6; k++) {
        snprintf(bites[k], sizeof(bites[k]), "bites=%d", k);
        b = add_state(B_CAKE, bites[k]);
        b->shape = k <= 2 ? SHAPE_CAKE_1 : k <= 4 ? SHAPE_CAKE_2 : SHAPE_CAKE_3;
        b->tex[1] = T_CAKE_INNER;                       /* the cut side shows the inside */
        b->level = (uint8_t)k;
    }
    for (f = 0; f < 4; f++) {
        if (f) {
            snprintf(ladder[f], sizeof(ladder[f]), "facing=%s", FACING[f]);
            add_state(B_LADDER, ladder[f])->shape = LADDER[f];
            snprintf(sign[f], sizeof(sign[f]), "rotation=%s", FACING[f]);
            add_state(B_SIGN, sign[f])->shape = f < 2 ? SHAPE_SIGN_X : SHAPE_SIGN_Z;
            snprintf(wsign[f], sizeof(wsign[f]), "facing=%s", FACING[f]);
            add_state(B_WALL_SIGN, wsign[f])->shape = WSIGN[f];
        }
        for (k = 0; k < 4; k++) {
            if (!f && !k) continue;
            snprintf(art[f * 4 + k], sizeof(art[0]), "facing=%s,art=%d", FACING[f], k);
            b = add_state(B_PAINTING, art[f * 4 + k]);
            tex_all(b, T_PAINTING_BACK);
            b->tex[FRONT[f]] = (uint8_t)(T_PAINTING + k);
            b->shape = SHUT[f];
            b->level = (uint8_t)k;
        }
        for (o = 0, i = 0; o < 2; o++) for (p = 0; p < 2; p++, i++) {   /* shut: lying on the floor of its cell; open: up against one side */
            if (!f && !o && !p) continue;
            snprintf(trap[f * 4 + i], sizeof(trap[0]), "facing=%s,open=%s%s", FACING[f], o ? "true" : "false", p ? ",powered=true" : "");
            add_state(B_TRAPDOOR, trap[f * 4 + i])->shape = o ? SHUT[f] : SHAPE_PLATE;
        }
    }
}

/* 0.9: fire ages 0..15 (in level), as in Beta; it looks the same at every age */
static void fire_states(void)
{
    static char age[16][8];
    int k;
    for (k = 1; k < 16; k++) {
        snprintf(age[k], sizeof(age[k]), "age=%d", k);
        add_state(B_FIRE, age[k])->level = (uint8_t)k;
    }
}

/* 0.9: rails. level holds Beta's shape number 0..9: north_south, east_west, ascending east, west, north, south, then the
 * curves south_east, south_west, north_west, north_east. Powered and detector rails only run straight or up, and have
 * powered=false/true. An ascending rail is drawn as a slope (SHAPE_RAIL_UP), a flat one in place of the floor's top */
static const char *const RAIL_SHAPE[10] = { "north_south", "east_west", "ascending_east", "ascending_west", "ascending_north",
                                            "ascending_south", "south_east", "south_west", "north_west", "north_east" };
static void rail_look(BlockInfo *b, int sh, int on)
{
    int t = b->tex[0];
    if (t == T_POWERED_RAIL_ON || t == T_DETECTOR_RAIL_ON) t--;
    if (t == T_RAIL_CORNER) t = T_RAIL;
    if (sh >= 6) t = T_RAIL_CORNER;
    else if (on) t++;
    tex_all(b, t);
    b->level = (uint8_t)sh;
    b->shape = sh >= 2 && sh <= 5 ? SHAPE_RAIL_UP : SHAPE_FLAT;
}

static void rail_states(void)
{
    static char plain[10][24], pr[2][12][40];
    int sh, on, k;
    for (sh = 1; sh < 10; sh++) {
        snprintf(plain[sh], sizeof(plain[0]), "shape=%s", RAIL_SHAPE[sh]);
        rail_look(add_state(B_RAIL, plain[sh]), sh, 0);
    }
    for (k = 0; k < 2; k++)
        for (sh = 0; sh < 6; sh++) for (on = 0; on < 2; on++) {
            BlockInfo *b;
            if (!sh && !on) continue;
            snprintf(pr[k][sh * 2 + on], sizeof(pr[0][0]), "shape=%s,powered=%s", RAIL_SHAPE[sh], on ? "true" : "false");
            b = add_state(k ? B_DETECTOR_RAIL : B_POWERED_RAIL, pr[k][sh * 2 + on]);
            rail_look(b, sh, on);
        }
}

uint8_t BLOCK_FL[STATE_MAX];
uint8_t LIGHT_COST[STATE_MAX];
static uint16_t base_of[STATE_MAX];          /* 0.8.2: state_base's answers, worked out once */
static int tables_ready;

static int find_base(bid_t id)
{
    int i;
    if (id < B_COUNT || id >= STATE_COUNT) return id < STATE_COUNT ? id : B_AIR;
    for (i = 1; i < B_COUNT; i++) if (BLOCKS[i].id_name == BLOCKS[id].id_name) return i;
    return B_AIR;
}

/* 1.9.8: finds a state by its name without looking at every state: name_head holds the first state of each hash, and
 * name_next the next one with the same hash (0: no more; air is not listed). It took the place of a list of every
 * name written out, 128 KB on the DSi and twice that with room for 4,096 states */
#define NAME_HEADS 1024
static uint16_t name_head[NAME_HEADS], name_next[STATE_MAX];

static unsigned name_hash(const char *idn, size_t nid, const char *props, size_t npr)
{
    uint32_t h = 2166136261u;
    size_t i;
    for (i = 0; i < nid; i++) h = (h ^ (uint8_t)idn[i]) * 16777619u;
    if (props) h = (h ^ '[') * 16777619u;
    for (i = 0; i < npr; i++) h = (h ^ (uint8_t)props[i]) * 16777619u;
    return (h ^ h >> 10 ^ h >> 20) & (NAME_HEADS - 1);
}

static void block_tables(void)
{
    int i;
    for (i = 0; i < STATE_MAX; i++)             /* 1.9.8: a block's states mostly stand together: the one before knows */
        base_of[i] = i > B_COUNT && i < STATE_COUNT && BLOCKS[i].id_name == BLOCKS[i - 1].id_name ? base_of[i - 1] : (uint16_t)find_base((bid_t)i);
    for (i = STATE_COUNT - 1; i > 0; i--) {     /* from the last, so that the lowest id comes first */
        const char *n = BLOCKS[i].id_name, *p = BLOCKS[i].props;
        unsigned h = name_hash(n, strlen(n), p, p ? strlen(p) : 0);
        name_next[i] = name_head[h];
        name_head[h] = (uint16_t)i;
    }
    for (i = 0; i < STATE_MAX; i++) {                /* past STATE_COUNT the entries are empty, as BLOCKS is */
        const BlockInfo *b = &BLOCKS[i];
        int leaves = IS_LEAVES(i);
        BLOCK_FL[i] = (uint8_t)((i == B_AIR ? BFL_AIR : 0) | (b->opaque ? BFL_OPAQUE : 0) | (b->shape ? BFL_SHAPE : 0)
                                | (b->shape == SHAPE_LAYER ? BFL_LAYER : 0) | (b->shape == SHAPE_FLAT ? BFL_FLAT : 0)
                                | (b->opaque && !b->shape && !leaves ? BFL_CUBE : 0) | (leaves ? BFL_LEAVES : 0) | (b->emit ? BFL_EMIT : 0));
        LIGHT_COST[i] = (uint8_t)(b->opaque || i == B_TINTED_GLASS ? 15 : (b->liquid == LIQ_WATER || leaves || i == B_ICE) ? 2 : 1);   /* 1.3: tinted glass */
    }
    tables_ready = 1;
}

/* 0.9: a note block remembers being powered (it plays on the rising edge); a dispenser faces 4 ways, likewise */
static void music_states(void)
{
    static const char *const F[4] = { "south", "north", "east", "west" };
    static const uint8_t FRONT[4] = { 4, 5, 0, 1 };
    static char disp[8][32];
    int f, t, k = 0;
    add_state(B_NOTE_BLOCK, "powered=true");
    for (t = 0; t < 2; t++) for (f = 0; f < 4; f++, k++) {
        BlockInfo *b;
        if (!t && !f) continue;                         /* the default state */
        snprintf(disp[k], sizeof(disp[k]), "facing=%s%s", F[f], t ? ",triggered=true" : "");
        b = add_state(B_DISPENSER, disp[k]);
        b->tex[0] = b->tex[1] = b->tex[4] = b->tex[5] = T_FURNACE_SIDE;
        b->tex[FRONT[f]] = T_DISPENSER_FRONT;
    }
}

/* 0.9.7: standing signs turned between the four ways (Beta's rotation numbers; 0, 4, 8 and 12 are the 0.8 states),
 * and the cells of the paintings bigger than the 0.8 ones: art 4 + across + 4 * up, facing each way */
static void looks_states(void)
{
    static char rot[16][16], art[4][16][32];
    int r, f, k;
    for (r = 0; r < 16; r++) {
        if (!(r & 3)) continue;
        snprintf(rot[r], sizeof(rot[r]), "rotation=%d", r);
        add_state(B_SIGN, rot[r])->shape = SHAPE_SIGN_POST;
    }
    for (f = 0; f < 4; f++) for (k = 0; k < 16; k++) {
        BlockInfo *b;
        snprintf(art[f][k], sizeof(art[f][k]), "facing=%s,art=%d", FACING[f], 4 + k);
        b = add_state(B_PAINTING, art[f][k]);
        tex_all(b, T_PAINTING_BACK);
        b->shape = (uint8_t)(SHAPE_ART_S + f);
        b->level = (uint8_t)(4 + k);
    }
}

/* 1.5: the woods, one row each. Order of parts as WP_ */
const Wood WOODS[WOOD_N] = {
    { "oak", "Oak", { B_LOG, B_STRIPPED_OAK_LOG, B_PLANKS, B_LEAVES, B_OAK_SAPLING, B_PLANK_SLAB, B_PLANK_STAIRS, B_FENCE, B_OAK_GATE, B_DOOR, B_OAK_BUTTON, B_WOOD_PLATE, B_TRAPDOOR, B_SIGN, B_WALL_SIGN, B_OAK_BARK, B_STRIPPED_OAK_BARK },
      { T_LOG_SIDE, T_LOG_TOP, T_STRIPPED_OAK, T_STRIPPED_OAK_TOP, T_PLANKS, T_LEAVES, T_OAK_SAPLING, T_DOOR_LOW, T_DOOR_TOP, T_TRAPDOOR, T_SIGN }, 128 },
    { "birch", "Birch", { B_BIRCH_LOG, B_STRIPPED_BIRCH_LOG, B_BIRCH_PLANKS, B_BIRCH_LEAVES, B_BIRCH_SAPLING, B_BIRCH_SLAB, B_BIRCH_STAIRS, B_BIRCH_FENCE, B_BIRCH_GATE, B_BIRCH_DOOR, B_BIRCH_BUTTON, B_BIRCH_PLATE, B_BIRCH_TRAPDOOR, B_BIRCH_SIGN, B_BIRCH_WALL_SIGN, B_BIRCH_BARK, B_STRIPPED_BIRCH_BARK },
      { T_BIRCH_SIDE, T_LOG_TOP, T_STRIPPED_BIRCH, T_STRIPPED_BIRCH_TOP, T_BIRCH_PLANKS, T_BIRCH_LEAVES, T_BIRCH_SAPLING, T_BIRCH_DOOR_LOW, T_BIRCH_DOOR_TOP, T_BIRCH_TRAPDOOR, T_BIRCH_SIGN }, 140 },
    { "spruce", "Spruce", { B_SPRUCE_LOG, B_STRIPPED_SPRUCE_LOG, B_SPRUCE_PLANKS, B_SPRUCE_LEAVES, B_SPRUCE_SAPLING, B_SPRUCE_SLAB, B_SPRUCE_STAIRS, B_SPRUCE_FENCE, B_SPRUCE_GATE, B_SPRUCE_DOOR, B_SPRUCE_BUTTON, B_SPRUCE_PLATE, B_SPRUCE_TRAPDOOR, B_SPRUCE_SIGN, B_SPRUCE_WALL_SIGN, B_SPRUCE_BARK, B_STRIPPED_SPRUCE_BARK },
      { T_SPRUCE_SIDE, T_LOG_TOP, T_STRIPPED_SPRUCE, T_STRIPPED_SPRUCE_TOP, T_SPRUCE_PLANKS, T_SPRUCE_LEAVES, T_SPRUCE_SAPLING, T_SPRUCE_DOOR_LOW, T_SPRUCE_DOOR_TOP, T_SPRUCE_TRAPDOOR, T_SPRUCE_SIGN }, 116 },
    { "jungle", "Jungle", { B_JUNGLE_LOG, B_STRIPPED_JUNGLE_LOG, B_JUNGLE_PLANKS, B_JUNGLE_LEAVES, B_JUNGLE_SAPLING, B_JUNGLE_SLAB, B_JUNGLE_STAIRS, B_JUNGLE_FENCE, B_JUNGLE_GATE, B_JUNGLE_DOOR, B_JUNGLE_BUTTON, B_JUNGLE_PLATE, B_JUNGLE_TRAPDOOR, B_JUNGLE_SIGN, B_JUNGLE_WALL_SIGN, B_JUNGLE_BARK, B_STRIPPED_JUNGLE_BARK },
      { T_JUNGLE_SIDE, T_JUNGLE_LOG_TOP, T_STRIPPED_JUNGLE, T_STRIPPED_JUNGLE_TOP, T_JUNGLE_PLANKS, T_JUNGLE_LEAVES, T_JUNGLE_SAPLING, T_JUNGLE_DOOR_LOW, T_JUNGLE_DOOR_TOP, T_JUNGLE_TRAPDOOR, T_JUNGLE_SIGN }, 134 },
    { "acacia", "Acacia", { B_ACACIA_LOG, B_STRIPPED_ACACIA_LOG, B_ACACIA_PLANKS, B_ACACIA_LEAVES, B_ACACIA_SAPLING, B_ACACIA_SLAB, B_ACACIA_STAIRS, B_ACACIA_FENCE, B_ACACIA_GATE, B_ACACIA_DOOR, B_ACACIA_BUTTON, B_ACACIA_PLATE, B_ACACIA_TRAPDOOR, B_ACACIA_SIGN, B_ACACIA_WALL_SIGN, B_ACACIA_BARK, B_STRIPPED_ACACIA_BARK },
      { T_ACACIA_SIDE, T_ACACIA_LOG_TOP, T_STRIPPED_ACACIA, T_STRIPPED_ACACIA_TOP, T_ACACIA_PLANKS, T_ACACIA_LEAVES, T_ACACIA_SAPLING, T_ACACIA_DOOR_LOW, T_ACACIA_DOOR_TOP, T_ACACIA_TRAPDOOR, T_ACACIA_SIGN }, 152 },
    { "dark_oak", "Dark oak", { B_DARK_OAK_LOG, B_STRIPPED_DARK_OAK_LOG, B_DARK_OAK_PLANKS, B_DARK_OAK_LEAVES, B_DARK_OAK_SAPLING, B_DARK_OAK_SLAB, B_DARK_OAK_STAIRS, B_DARK_OAK_FENCE, B_DARK_OAK_GATE, B_DARK_OAK_DOOR, B_DARK_OAK_BUTTON, B_DARK_OAK_PLATE, B_DARK_OAK_TRAPDOOR, B_DARK_OAK_SIGN, B_DARK_OAK_WALL_SIGN, B_DARK_OAK_BARK, B_STRIPPED_DARK_OAK_BARK },
      { T_DARK_OAK_SIDE, T_DARK_OAK_LOG_TOP, T_STRIPPED_DARK_OAK, T_STRIPPED_DARK_OAK_TOP, T_DARK_OAK_PLANKS, T_DARK_OAK_LEAVES, T_DARK_OAK_SAPLING, T_DARK_OAK_DOOR_LOW, T_DARK_OAK_DOOR_TOP, T_DARK_OAK_TRAPDOOR, T_DARK_OAK_SIGN }, 100 },
};
uint8_t WOOD_OF_[B_COUNT], WOOD_PART_[B_COUNT];
/* 1.5: what each part is called, on screen ("%s" is the wood) and in files */
static const char *const PART_SHOW[WP_N] = { "%s log", "Stripped %s log", "%s planks", "%s leaves", "%s sapling", "%s slab",
    "%s stairs", "%s fence", "%s fence gate", "%s door", "%s button", "%s plate", "%s trapdoor", "%s sign", "%s sign",
    "%s bark", "Stripped %s bark" };
static const char *const PART_FILE[WP_N] = { "%s_log", "stripped_%s_log", "%s_planks", "%s_leaves", "%s_sapling", "%s_slab",
    "%s_stairs", "%s_fence", "%s_fence_gate", "%s_door", "%s_button", "%s_pressure_plate", "%s_trapdoor", "%s_sign",
    "%s_wall_sign", "%s_wood", "stripped_%s_wood" };
static int tex_in(const Wood *w, int t)
{
    int i;
    for (i = 0; i < 11; i++) if (w->tex[i] == t) return i;
    return -1;
}
/* one block of wood `to` made from the same part of wood `from`: its pictures and what it drops changed to its own */
static void wood_copy(BlockInfo *b, const BlockInfo *src, int from, int to)
{
    int f, k, p;
    *b = *src;
    for (f = 0; f < 6; f++) if ((k = tex_in(&WOODS[from], b->tex[f])) >= 0) b->tex[f] = WOODS[to].tex[k];
    for (p = 0; p < WP_N; p++) if (WOODS[from].part[p] && b->drop == WOODS[from].part[p]) { b->drop = WOODS[to].part[p]; break; }
}
static int part_new(int w, int p)                   /* a part 1.5 adds, and the wood it is copied from */
{
    if (w >= WOOD_JUNGLE) return p == WP_BUTTON ? WOOD_BIRCH : WOOD_OAK;
    if (p == WP_BARK || p == WP_STRIPPED_BARK) return WOOD_OAK;
    if (w == WOOD_OAK && p == WP_BUTTON) return WOOD_BIRCH;
    if (w != WOOD_OAK && (p == WP_TRAPDOOR || p == WP_SIGN || p == WP_WALL_SIGN)) return WOOD_OAK;
    return -1;
}
static void woods_init(void)
{
    static char show[WOOD_N][WP_N][40], file[WOOD_N][WP_N][40];
    static int made;
    int w, p;
    memset(WOOD_OF_, WP_NONE, sizeof(WOOD_OF_));
    memset(WOOD_PART_, WP_NONE, sizeof(WOOD_PART_));
    for (w = 0; w < WOOD_N; w++) for (p = 0; p < WP_N; p++) {
        bid_t b = WOODS[w].part[p];
        WOOD_OF_[b] = (uint8_t)w;
        WOOD_PART_[b] = (uint8_t)p;
    }
    if (made++) return;
    for (w = 0; w < WOOD_N; w++) for (p = 0; p < WP_N; p++) {
        int from = part_new(w, p), f;
        BlockInfo *b = &BLOCKS[WOODS[w].part[p]];
        char low[24];
        if (from < 0) continue;
        if (p == WP_BARK || p == WP_STRIPPED_BARK) {    /* the side of its log all round */
            *b = BLOCKS[WOODS[w].part[p == WP_BARK ? WP_LOG : WP_STRIPPED]];
            for (f = 0; f < 6; f++) b->tex[f] = WOODS[w].tex[p == WP_BARK ? 0 : 2];
            b->props = NULL;
            b->drop = WOODS[w].part[p];
        } else wood_copy(b, &BLOCKS[WOODS[from].part[p]], from, w);
        for (f = 0; WOODS[w].display[f] && f < 23; f++) low[f] = (char)(WOODS[w].display[f] | (f || p == WP_STRIPPED || p == WP_STRIPPED_BARK ? 0x20 : 0));
        low[f] = 0;
        if (p == WP_STRIPPED || p == WP_STRIPPED_BARK) snprintf(show[w][p], sizeof(show[w][p]), PART_SHOW[p], low);
        else snprintf(show[w][p], sizeof(show[w][p]), PART_SHOW[p], WOODS[w].display);
        snprintf(file[w][p], sizeof(file[w][p]), PART_FILE[p], WOODS[w].name);
        b->name = show[w][p];
        b->id_name = file[w][p];
    }
}

/* 1.5: the new parts have every state their wood's model has, in the same order, after every older state */
static void wood_copy_states(int from, int to, int p)
{
    bid_t a = WOODS[from].part[p], z = WOODS[to].part[p];
    int i, n = STATE_COUNT;
    for (i = B_COUNT; i < n; i++) if (BLOCKS[i].id_name == BLOCKS[a].id_name) {
        BlockInfo *b = &BLOCKS[STATE_COUNT++];
        wood_copy(b, &BLOCKS[i], from, to);
        b->name = BLOCKS[z].name;
        b->id_name = BLOCKS[z].id_name;
    }
}
/* 1.5: a log the player puts down is marked, so a felled tree never takes it */
/* 1.7.4: each tall plant's upper half, drawn with the next picture; a flower's top gives the flower back */
static bid_t tall_up[B_LARGE_FERN - B_SUNFLOWER + 1];
static void tall_states(void)
{
    BlockInfo *b2;
    int k;
    for (k = 0; k <= B_LARGE_FERN - B_SUNFLOWER; k++) {
        BlockInfo *b = add_state((bid_t)(B_SUNFLOWER + k), "half=upper");
        tex_all(b, T_TALL_LOW + k * 2 + 1);
        tall_up[k] = (bid_t)(b - BLOCKS);
    }
    for (k = 1; k < 4; k++) {                           /* more clumps, and an older berry bush */
        static char amt[4][10], age[4][8];
        snprintf(amt[k], sizeof(amt[k]), "amount=%d", k + 1);
        b2 = add_state(B_LEAF_LITTER, amt[k]); tex_all(b2, T_LEAF_LITTER + k); b2->level = (uint8_t)(k + 1);
        b2 = add_state(B_WILDFLOWERS, amt[k]); tex_all(b2, T_WILDFLOWERS + k); b2->level = (uint8_t)(k + 1);
        snprintf(age[k], sizeof(age[k]), "age=%d", k);
        b2 = add_state(B_SWEET_BERRY_BUSH, age[k]); tex_all(b2, T_BERRY_BUSH + k); b2->level = (uint8_t)k;
        if (k >= 2) b2->drop = I_SWEET_BERRIES;
    }
}

bid_t tall_upper(bid_t b) { return IS_TALL_PLANT(b) ? tall_up[b - B_SUNFLOWER] : b; }

static void placed_log_states(void)
{
    static const char *const AX[3] = { "axis=y,placed=true", "axis=x,placed=true", "axis=z,placed=true" };
    int w, a, i;
    for (w = 0; w < WOOD_N; w++) for (a = 0; a < 3; a++) {
        bid_t lg = WOODS[w].part[WP_LOG];
        const BlockInfo *src = &BLOCKS[lg];
        BlockInfo *b;
        for (i = B_COUNT; a && i < STATE_COUNT; i++)
            if (BLOCKS[i].id_name == BLOCKS[lg].id_name && BLOCKS[i].props && !strcmp(BLOCKS[i].props, a == 1 ? "axis=x" : "axis=z")) { src = &BLOCKS[i]; break; }
        b = &BLOCKS[STATE_COUNT++];
        *b = *src;
        b->props = AX[a];
    }
}
static void shapes15_states(void)
{
    static const uint8_t FLAT[4] = { SHAPE_LADDER_S, SHAPE_LADDER_N, SHAPE_LADDER_E, SHAPE_LADDER_W };
    static const uint8_t KNOB[4] = { SHAPE_KNOB_S, SHAPE_KNOB_N, SHAPE_KNOB_E, SHAPE_KNOB_W };
    static char vine[8][32], cocoa[12][32];
    int w, p, f, k;
    for (k = 1; k < 8; k++) {                           /* a vine hangs on a side, like a ladder; stopped ones grow no further */
        snprintf(vine[k], sizeof(vine[k]), "facing=%s%s", FACING[k & 3], k >= 4 ? ",stop=true" : "");
        add_state(B_VINE, vine[k])->shape = FLAT[k & 3];
    }
    for (f = 0, k = 0; f < 4; f++) for (p = 0; p < 3; p++, k++) {   /* cocoa: on a jungle log's side, three sizes */
        BlockInfo *b;
        if (!k) continue;
        snprintf(cocoa[k], sizeof(cocoa[k]), "facing=%s,age=%d", FACING[f], p);
        b = add_state(B_COCOA, cocoa[k]);
        b->shape = KNOB[f];
        tex_all(b, T_COCOA + p);
        b->level = (uint8_t)p;
    }
    for (w = 0; w < WOOD_N; w++) for (p = 0; p < WP_N; p++) {
        int from = part_new(w, p);
        if (from >= 0 && p != WP_BARK && p != WP_STRIPPED_BARK) wood_copy_states(from, w, p);
    }
}

void registry_init(void)
{
    enum { S = T_FURNACE_SIDE, F = T_FURNACE_FRONT, U = T_FURNACE_TOP, C = T_CHEST_SIDE, K = T_CHEST_FRONT, V = T_CHEST_TOP };
    static const struct { bid_t base; const char *props; uint16_t tex[6]; } X[] = {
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
    /* 0.9.3: after every older state, so none of them moves */
    static const struct { const char *props; uint16_t tex[6]; } LOCKED[] = {
        { "facing=north", { C, C, V, V, C, K } }, { "facing=east", { K, C, V, V, C, C } }, { "facing=west", { C, K, V, V, C, C } },
    };
    unsigned i;
    woods_init();
    if (STATE_COUNT != B_COUNT) return;
    BLOCKS[B_FURNACE].tex[4] = T_FURNACE_FRONT;
    BLOCKS[B_CHEST].tex[4] = T_CHEST_FRONT;
    BLOCKS[B_CHEST].shape = BLOCKS[B_LOCKED_CHEST].shape = SHAPE_CHEST;   /* 2.0: smaller than its cell, so what is behind it shows and light passes */
    BLOCKS[B_CHEST].opaque = BLOCKS[B_LOCKED_CHEST].opaque = 0;
    for (i = 0; i < sizeof(X) / sizeof(X[0]); i++) {
        BlockInfo *b = &BLOCKS[STATE_COUNT++];
        *b = BLOCKS[X[i].base];
        b->props = X[i].props;
        memcpy(b->tex, X[i].tex, sizeof(b->tex));
    }
    shaped_states();
    world_states();
    redstone_states();
    gap_states();
    wood_states();
    home_states();
    fire_states();
    rail_states();                                   /* 0.9 */
    music_states();                                     /* 0.9 */
    for (i = 0; i < sizeof(LOCKED) / sizeof(LOCKED[0]); i++) memcpy(add_state(B_LOCKED_CHEST, LOCKED[i].props)->tex, LOCKED[i].tex, sizeof(LOCKED[i].tex));   /* 1.4: was 6 bytes, three faces once tex grew to 16 bits */
    looks_states();                                     /* 0.9.7 */
    shapes14_states();                                  /* 1.4 */
    shapes141_states();                                 /* 1.4.1 */
    shapes15_states();                                  /* 1.5 */
    placed_log_states();
    tall_states();                                      /* 1.7.4 */
    block_tables();
}

/* 0.8: fences join other fences and whole solid blocks */
int fence_joins(bid_t id)
{
    return BLOCKS[id].shape == SHAPE_FENCE || (BLOCKS[id].solid && BLOCKS[id].opaque);   /* 1.4: a fence of any wood */
}

int gate_spans_x(bid_t id)
{
    int s = BLOCKS[id].shape;
    return s == SHAPE_GATE_X || s == SHAPE_GATE_OPEN_N || s == SHAPE_GATE_OPEN_S;
}

/* 1.4: fences join fences; walls and iron bars join each other; fences and walls join a gate in line with them;
 * all of them join a whole solid block */
int shape_joins(int shape, bid_t id, int side)
{
    const BlockInfo *b = &BLOCKS[id];
    int s = b->shape;
    if (b->solid && b->opaque) return 1;
    if (shape == SHAPE_FENCE) { if (s == SHAPE_FENCE) return 1; }
    else if (s == SHAPE_WALL || s == SHAPE_BARS) return 1;
    if (shape == SHAPE_BARS && (id == B_GLASS || id == B_TINTED_GLASS)) return 1;   /* 1.4.1: panes and bars meet glass */
    if (shape != SHAPE_BARS && s >= SHAPE_GATE_X && s <= SHAPE_GATE_OPEN_W) return side < 0 || gate_spans_x(id) == (side < 2);
    return 0;
}

int state_base(bid_t id)
{
    /* 0.8.2: a table once the registry is built (the search below took up to a hundred steps for a block in a
     * non-default state, and creatures ask this for every cell they look at when finding their way) */
    if (tables_ready) return id < STATE_MAX ? base_of[id] : B_AIR;
    registry_init();
    if (tables_ready) return id < STATE_MAX ? base_of[id] : B_AIR;
    return find_base(id);                      /* while the registry is still being built */
}

/* the state with this id_name and props, from the name index, no lower than from; -1 if there is none */
static int find_state(const char *idn, size_t nid, const char *props, size_t npr, int from)
{
    int i;
    for (i = name_head[name_hash(idn, nid, props, npr)]; i; i = name_next[i]) {
        const BlockInfo *b = &BLOCKS[i];
        if (i < from || (b->id_name != idn && (strncmp(b->id_name, idn, nid) || b->id_name[nid]))) continue;
        if (!props ? !b->props : b->props && !strncmp(b->props, props, npr) && !b->props[npr]) return i;
    }
    return -1;
}

int state_with(bid_t base, const char *props)
{
    int i;
    registry_init();
    if (BLOCKS[base].props && !strcmp(BLOCKS[base].props, props)) return base;
    if (tables_ready) {
        i = find_state(BLOCKS[base].id_name, strlen(BLOCKS[base].id_name), props, strlen(props), B_COUNT);
        return i < 0 ? base : i;
    }
    for (i = B_COUNT; i < STATE_COUNT; i++)     /* while the registry is still being built */
        if (BLOCKS[i].id_name == BLOCKS[base].id_name && BLOCKS[i].props && !strcmp(BLOCKS[i].props, props)) return i;
    return base;
}

/* stored names: "oak_log[axis=x]", or "stone" without properties; at most STATE_NAME_MAX letters */
#define STATE_NAME_MAX 63

int state_name(bid_t id, char *out, size_t n)
{
    size_t a, p;
    const BlockInfo *b;
    registry_init();
    if (id >= STATE_COUNT) return -1;
    b = &BLOCKS[id];
    a = strlen(b->id_name);
    p = b->props ? strlen(b->props) + 2 : 0;
    if (a + p >= n || a + p > STATE_NAME_MAX) return -1;
    memcpy(out, b->id_name, a);
    if (p) {
        out[a] = '[';
        memcpy(out + a + 1, b->props, p - 2);
        out[a + p - 1] = ']';
    }
    out[a + p] = 0;
    return (int)(a + p);
}

int state_from_name(const char *name)
{
    size_t n = strlen(name), a;
    const char *br = strchr(name, '[');
    registry_init();
    if (!br) return strcmp(name, "air") ? find_state(name, n, NULL, 0, 1) : B_AIR;
    a = (size_t)(br - name);
    if (name[n - 1] != ']') return -1;
    return find_state(name, a, br + 1, n - a - 2, 1);
}


/* 0.8: the wool colours, 0 white .. 15 black (dyes, sheep and the map use them too) */
const uint8_t WOOL_RGB[16][3] = {
    { 226, 226, 222 }, { 232, 128, 52 }, { 188, 76, 196 }, { 108, 142, 212 }, { 204, 192, 44 }, { 70, 178, 58 },
    { 214, 134, 156 }, { 68, 68, 70 }, { 160, 164, 164 }, { 46, 118, 142 }, { 126, 62, 182 }, { 46, 58, 148 },
    { 84, 54, 32 }, { 58, 80, 28 }, { 164, 48, 42 }, { 28, 24, 24 } };
