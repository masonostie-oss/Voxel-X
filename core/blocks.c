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
    BLK("Oak planks",  "oak_planks",     NULL,          1, 1,  0, T_PLANKS,      T_PLANKS,      T_PLANKS,     B_PLANKS,    20, TOOL_AXE,    0),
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
    BLF("Snow",        "snow_block",     1, 1, T_SNOW,          T_SNOW,           T_SNOW,          I_SNOWBALL,     2, TOOL_SHOVEL, 1, 0),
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
    { "Brown mushroom", "brown_mushroom", NULL, 0, 0, 1, { T_BROWN_MUSHROOM, T_BROWN_MUSHROOM, T_BROWN_MUSHROOM, T_BROWN_MUSHROOM, T_BROWN_MUSHROOM, T_BROWN_MUSHROOM }, B_BROWN_MUSHROOM, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT },   /* 0.8.2: light 1, as in Beta */
    PLANT("Red mushroom",  "red_mushroom",   T_RED_MUSHROOM,   B_RED_MUSHROOM,   0),
    BLF("Clay",          "clay",           1, 1, T_CLAY,        T_CLAY,         T_CLAY,        I_CLAY_BALL,    6, TOOL_SHOVEL, 0, 0),
    BLF("Lapis ore",     "lapis_ore",      1, 1, T_LAPIS_ORE,   T_LAPIS_ORE,    T_LAPIS_ORE,   I_LAPIS,       30, TOOL_PICK,   2, 0),
    BLF("Redstone ore",  "redstone_ore",   1, 1, T_REDSTONE_ORE,T_REDSTONE_ORE, T_REDSTONE_ORE,I_REDSTONE,    30, TOOL_PICK,   3, 0),
    { "Snow layer", "snow", NULL, 0, 0, 0, { T_SNOW, T_SNOW, T_SNOW, T_SNOW, T_SNOW, T_SNOW }, I_SNOWBALL, 1, TOOL_SHOVEL, 1, SHAPE_LAYER, 0, 0, BF_PLANT | BF_REPLACE },
    /* 0.6 */
    BLK("Wool",        "white_wool",     NULL,          1, 1,  0, T_WOOL,        T_WOOL,        T_WOOL,       B_WOOL,       8, TOOL_NONE,   0),
    BLK("Mossy cobble","mossy_cobblestone", NULL,       1, 1,  0, T_MOSSY_COBBLE,T_MOSSY_COBBLE,T_MOSSY_COBBLE,B_MOSSY_COBBLE,20, TOOL_PICK, 1),
    BLK("Spawner",     "spawner",        NULL,          1, 0,  0, T_SPAWNER,     T_SPAWNER,     T_SPAWNER,    B_AIR,       50, TOOL_PICK,   1),
    /* 0.7: redstone. "facing" points away from the block a part hangs on (up: it stands on the floor) */
    RS("Torch",          "torch",              "facing=up",                          14, T_TORCH,     B_TORCH,          0, SHAPE_CROSS),
    RS("Redstone torch", "redstone_torch",     "facing=up,lit=true",                  7, T_RTORCH_ON, B_REDSTONE_TORCH, 0, SHAPE_CROSS),
    RS("Redstone wire",  "redstone_wire",      "power=0",                             0, T_WIRE_OFF,  I_REDSTONE,       0, SHAPE_FLAT),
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
    BLF("Netherrack",  "netherrack",     1, 1, T_NETHERRACK,    T_NETHERRACK,     T_NETHERRACK,    B_NETHERRACK,   4, TOOL_PICK,   1, 0),
    BLF("Soul sand",   "soul_sand",      1, 1, T_SOUL_SAND,     T_SOUL_SAND,      T_SOUL_SAND,     B_SOUL_SAND,    5, TOOL_SHOVEL, 0, 0),
    { "Glowstone",   "glowstone",     NULL, 1, 1, 15, { T_GLOWSTONE, T_GLOWSTONE, T_GLOWSTONE, T_GLOWSTONE, T_GLOWSTONE, T_GLOWSTONE }, I_GLOWSTONE_DUST, 3, TOOL_NONE, 0, SHAPE_CUBE, 0, 0, 0 },
    /* 0.7.1: filling the gaps. New whole cubes are drawn as shapes (SHAPE_BLOCK), so they may use any texture number */
    PLANT("Oak sapling",    "oak_sapling",    T_OAK_SAPLING,    B_OAK_SAPLING,    0),
    PLANT("Birch sapling",  "birch_sapling",  T_BIRCH_SAPLING,  B_BIRCH_SAPLING,  0),
    PLANT("Spruce sapling", "spruce_sapling", T_SPRUCE_SAPLING, B_SPRUCE_SAPLING, 0),
    SHP("Iron door",         "iron_door",          "facing=south,half=lower,open=false", T_IRON_DOOR_LOW, B_IRON_DOOR, 50, TOOL_PICK, 1, SHAPE_PANEL_Z0),
    SHP("Stone slab",        "stone_slab",         "type=bottom",  T_SLAB_SIDE,      B_STONE_SLAB,     20, TOOL_PICK, 1, SHAPE_SLAB_LOW),
    SHP("Sandstone slab",    "sandstone_slab",     "type=bottom",  T_SANDSTONE_SIDE, B_SANDSTONE_SLAB, 20, TOOL_PICK, 1, SHAPE_SLAB_LOW),
    { "Smooth stone",  "smooth_stone",   NULL, 1, 1, 0, { T_SLAB_SIDE, T_SLAB_SIDE, T_SLAB_TOP, T_SLAB_TOP, T_SLAB_SIDE, T_SLAB_SIDE },
      B_STONE_SLAB, 20, TOOL_PICK, 1, SHAPE_BLOCK, 0, 0, 0 },          /* two stone slabs, one on the other: breaks into both */
    { "Jack o'lantern", "jack_o_lantern", "facing=south", 1, 1, 15, { T_PUMPKIN_SIDE, T_PUMPKIN_SIDE, T_PUMPKIN_TOP, T_PUMPKIN_TOP, T_JACK_FACE, T_PUMPKIN_SIDE },
      B_JACK_O_LANTERN, 10, TOOL_AXE, 0, SHAPE_BLOCK, 0, 0, 0 },
    { "Iron block",    "iron_block",     NULL, 1, 1, 0, { T_IRON_BLOCK, T_IRON_BLOCK, T_IRON_BLOCK, T_IRON_BLOCK, T_IRON_BLOCK, T_IRON_BLOCK },
      B_IRON_BLOCK, 50, TOOL_PICK, 2, SHAPE_BLOCK, 0, 0, 0 },
    { "Gold block",    "gold_block",     NULL, 1, 1, 0, { T_GOLD_BLOCK, T_GOLD_BLOCK, T_GOLD_BLOCK, T_GOLD_BLOCK, T_GOLD_BLOCK, T_GOLD_BLOCK },
      B_GOLD_BLOCK, 30, TOOL_PICK, 3, SHAPE_BLOCK, 0, 0, 0 },
    { "Diamond block", "diamond_block",  NULL, 1, 1, 0, { T_DIAMOND_BLOCK, T_DIAMOND_BLOCK, T_DIAMOND_BLOCK, T_DIAMOND_BLOCK, T_DIAMOND_BLOCK, T_DIAMOND_BLOCK },
      B_DIAMOND_BLOCK, 50, TOOL_PICK, 3, SHAPE_BLOCK, 0, 0, 0 },
    { "Lapis block",   "lapis_block",    NULL, 1, 1, 0, { T_LAPIS_BLOCK, T_LAPIS_BLOCK, T_LAPIS_BLOCK, T_LAPIS_BLOCK, T_LAPIS_BLOCK, T_LAPIS_BLOCK },
      B_LAPIS_BLOCK, 30, TOOL_PICK, 2, SHAPE_BLOCK, 0, 0, 0 },
    /* 0.7.3: birch and spruce planks, slabs and stairs (Beta made every log into oak planks) */
    { "Birch planks",  "birch_planks",   NULL, 1, 1, 0, { T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS, T_BIRCH_PLANKS },
      B_BIRCH_PLANKS, 20, TOOL_AXE, 0, SHAPE_BLOCK, 0, 0, 0 },
    { "Spruce planks", "spruce_planks",  NULL, 1, 1, 0, { T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS, T_SPRUCE_PLANKS },
      B_SPRUCE_PLANKS, 20, TOOL_AXE, 0, SHAPE_BLOCK, 0, 0, 0 },
    SHP("Birch slab",     "birch_slab",     "type=bottom",  T_BIRCH_PLANKS,  B_BIRCH_SLAB,    20, TOOL_AXE, 0, SHAPE_SLAB_LOW),
    SHP("Spruce slab",    "spruce_slab",    "type=bottom",  T_SPRUCE_PLANKS, B_SPRUCE_SLAB,   20, TOOL_AXE, 0, SHAPE_SLAB_LOW),
    SHP("Birch stairs",   "birch_stairs",   "facing=south", T_BIRCH_PLANKS,  B_BIRCH_STAIRS,  20, TOOL_AXE, 0, SHAPE_STAIRS_S),
    SHP("Spruce stairs",  "spruce_stairs",  "facing=south", T_SPRUCE_PLANKS, B_SPRUCE_STAIRS, 20, TOOL_AXE, 0, SHAPE_STAIRS_S),
    SHP("Birch door",     "birch_door",     "facing=south,half=lower,open=false", T_BIRCH_DOOR_LOW,  B_BIRCH_DOOR,  30, TOOL_AXE, 0, SHAPE_PANEL_Z0),
    SHP("Spruce door",    "spruce_door",    "facing=south,half=lower,open=false", T_SPRUCE_DOOR_LOW, B_SPRUCE_DOOR, 30, TOOL_AXE, 0, SHAPE_PANEL_Z0),
    RS("Birch button",    "birch_button",   "facing=south,powered=false", 0, T_BIRCH_PLANKS,  B_BIRCH_BUTTON,  5, SHAPE_KNOB_S),
    RS("Spruce button",   "spruce_button",  "facing=south,powered=false", 0, T_SPRUCE_PLANKS, B_SPRUCE_BUTTON, 5, SHAPE_KNOB_S),
    RS("Birch plate",     "birch_pressure_plate",  "powered=false",       0, T_BIRCH_PLANKS,  B_BIRCH_PLATE,   5, SHAPE_PLATE),
    RS("Spruce plate",    "spruce_pressure_plate", "powered=false",       0, T_SPRUCE_PLANKS, B_SPRUCE_PLATE,  5, SHAPE_PLATE),
    /* 0.7.3: a sponge does nothing in Beta; a cobweb holds whatever walks into it and gives string */
    { "Sponge",        "sponge",         NULL, 1, 1, 0, { T_SPONGE, T_SPONGE, T_SPONGE, T_SPONGE, T_SPONGE, T_SPONGE },
      B_SPONGE, 6, TOOL_NONE, 0, SHAPE_BLOCK, 0, 0, 0 },
    { "Cobweb",        "cobweb",         NULL, 0, 0, 0, { T_COBWEB, T_COBWEB, T_COBWEB, T_COBWEB, T_COBWEB, T_COBWEB },
      I_STRING, 40, TOOL_SWORD, 0, SHAPE_CROSS, 0, 0, 0 },
    /* 0.8: home and farming. Whole cubes are drawn as shapes, as in 0.7.1 */
    { "Bed",         "bed",          "facing=south,part=foot", 1, 0, 0, { T_BED_SIDE, T_BED_SIDE, T_BED_FOOT, T_PLANKS, T_BED_SIDE, T_BED_SIDE },
      B_BED, 2, TOOL_NONE, 0, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Farmland",    "farmland",     "moisture=0", 1, 1, 0, { T_DIRT, T_DIRT, T_FARMLAND_DRY, T_DIRT, T_DIRT, T_DIRT },
      B_DIRT, 6, TOOL_SHOVEL, 0, SHAPE_BLOCK, 0, 0, 0 },
    { "Wheat",       "wheat",        "age=0", 0, 0, 0, { T_WHEAT, T_WHEAT, T_WHEAT, T_WHEAT, T_WHEAT, T_WHEAT },
      I_SEEDS, 0, TOOL_NONE, 0, SHAPE_CROSS, 0, 0, BF_PLANT },
    { "Cake",        "cake",         "bites=0", 1, 0, 0, { T_CAKE_SIDE, T_CAKE_SIDE, T_CAKE_TOP, T_CAKE_SIDE, T_CAKE_SIDE, T_CAKE_SIDE },
      B_AIR, 5, TOOL_NONE, 0, SHAPE_SLAB_LOW, 0, 0, 0 },
    { "Ladder",      "ladder",       "facing=south", 0, 0, 0, { T_LADDER, T_LADDER, T_LADDER, T_LADDER, T_LADDER, T_LADDER },
      B_LADDER, 4, TOOL_AXE, 0, SHAPE_LADDER_S, 0, 0, BF_ATTACH },
    { "Fence",       "fence",        NULL, 1, 0, 0, { T_PLANKS, T_PLANKS, T_PLANKS, T_PLANKS, T_PLANKS, T_PLANKS },
      B_FENCE, 20, TOOL_AXE, 0, SHAPE_FENCE, 0, 0, 0 },
    { "Sign",        "sign",         "rotation=south", 0, 0, 0, { T_SIGN, T_SIGN, T_SIGN, T_SIGN, T_SIGN, T_SIGN },
      B_SIGN, 10, TOOL_AXE, 0, SHAPE_SIGN_X, 0, 0, BF_ATTACH },
    { "Wall sign",   "wall_sign",    "facing=south", 0, 0, 0, { T_SIGN, T_SIGN, T_SIGN, T_SIGN, T_SIGN, T_SIGN },
      B_SIGN, 10, TOOL_AXE, 0, SHAPE_WSIGN_S, 0, 0, BF_ATTACH },
    { "Bookshelf",   "bookshelf",    NULL, 1, 1, 0, { T_BOOKSHELF, T_BOOKSHELF, T_PLANKS, T_PLANKS, T_BOOKSHELF, T_BOOKSHELF },
      I_BOOK, 15, TOOL_AXE, 0, SHAPE_BLOCK, 0, 0, 0 },
    { "Painting",    "painting",     "facing=south,art=0", 0, 0, 0, { T_PAINTING_BACK, T_PAINTING_BACK, T_PAINTING_BACK, T_PAINTING_BACK, T_PAINTING, T_PAINTING_BACK },
      B_PAINTING, 0, TOOL_NONE, 0, SHAPE_PANEL_Z0, 0, 0, BF_ATTACH },
    { "Trapdoor",    "trapdoor",     "facing=south,open=false", 1, 0, 0, { T_TRAPDOOR, T_TRAPDOOR, T_TRAPDOOR, T_TRAPDOOR, T_TRAPDOOR, T_TRAPDOOR },
      B_TRAPDOOR, 30, TOOL_AXE, 0, SHAPE_PLATE, 0, 0, 0 },
#define WOOL(disp, idn, c) { disp, idn, NULL, 1, 1, 0, { T_DYED_WOOL + c - 1, T_DYED_WOOL + c - 1, T_DYED_WOOL + c - 1, T_DYED_WOOL + c - 1, T_DYED_WOOL + c - 1, T_DYED_WOOL + c - 1 }, \
                             B_ORANGE_WOOL + c - 1, 8, TOOL_NONE, 0, SHAPE_BLOCK, 0, 0, 0 }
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
      B_TNT, 0, TOOL_NONE, 0, SHAPE_BLOCK, 0, 0, 0 },
    { "Rail",        "rail",         "shape=north_south", 0, 0, 0, { T_RAIL, T_RAIL, T_RAIL, T_RAIL, T_RAIL, T_RAIL },
      B_RAIL, 7, TOOL_PICK, 0, SHAPE_FLAT, 0, 0, BF_ATTACH },
    { "Powered rail", "powered_rail", "shape=north_south,powered=false", 0, 0, 0, { T_POWERED_RAIL, T_POWERED_RAIL, T_POWERED_RAIL, T_POWERED_RAIL, T_POWERED_RAIL, T_POWERED_RAIL },
      B_POWERED_RAIL, 7, TOOL_PICK, 0, SHAPE_FLAT, 0, 0, BF_ATTACH },
    { "Detector rail", "detector_rail", "shape=north_south,powered=false", 0, 0, 0, { T_DETECTOR_RAIL, T_DETECTOR_RAIL, T_DETECTOR_RAIL, T_DETECTOR_RAIL, T_DETECTOR_RAIL, T_DETECTOR_RAIL },
      B_DETECTOR_RAIL, 7, TOOL_PICK, 0, SHAPE_FLAT, 0, 0, BF_ATTACH },
    { "Note block",  "note_block",   NULL, 1, 1, 0, { T_NOTE_BLOCK, T_NOTE_BLOCK, T_NOTE_BLOCK, T_NOTE_BLOCK, T_NOTE_BLOCK, T_NOTE_BLOCK },
      B_NOTE_BLOCK, 8, TOOL_AXE, 0, SHAPE_BLOCK, 0, 0, 0 },
    { "Jukebox",     "jukebox",      NULL, 1, 1, 0, { T_JUKEBOX_SIDE, T_JUKEBOX_SIDE, T_JUKEBOX_TOP, T_JUKEBOX_SIDE, T_JUKEBOX_SIDE, T_JUKEBOX_SIDE },
      B_JUKEBOX, 20, TOOL_AXE, 0, SHAPE_BLOCK, 0, 0, 0 },
    { "Dispenser",   "dispenser",    "facing=south", 1, 1, 0, { T_FURNACE_SIDE, T_FURNACE_SIDE, T_FURNACE_TOP, T_FURNACE_TOP, T_DISPENSER_FRONT, T_FURNACE_SIDE },
      B_DISPENSER, 35, TOOL_PICK, 1, SHAPE_BLOCK, 0, 0, 0 },
    /* 0.9.3: Beta's locked chest: a chest that gives full light, breaks at a touch and is gone at its first random tick */
    { "Locked chest", "locked_chest", "facing=south", 1, 1, 15, { T_CHEST_SIDE, T_CHEST_SIDE, T_CHEST_TOP, T_CHEST_TOP, T_CHEST_FRONT, T_CHEST_SIDE },
      B_LOCKED_CHEST, 0, TOOL_AXE, 0, SHAPE_CUBE, 0, 0, 0 },
};
typedef char whole_cube_tex_fits_mesh_key[T_GLOWSTONE < 64 ? 1 : -1];   /* whole cubes: see mesh.c */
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
    /* 0.7.2: wall torches, two planes: one along the wall, one across it showing the stick leaning out */
    { 2, { { 0, 0, 1, 4, 4, 1 }, { 2, 0, 0, 2, 4, 4 } } },   /* facing south: on a wall to the north */
    { 2, { { 0, 0, 3, 4, 4, 3 }, { 2, 0, 0, 2, 4, 4 } } },   /* facing north */
    { 2, { { 1, 0, 0, 1, 4, 4 }, { 0, 0, 2, 4, 4, 2 } } },   /* facing east: on a wall to the west */
    { 2, { { 3, 0, 0, 3, 4, 4 }, { 0, 0, 2, 4, 4, 2 } } },   /* facing west */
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

/* 0.7: redstone and portal states. Directions: 0 south (+z), 1 north, 2 east (+x), 3 west, 4 up, 5 down */
static const char *const DIR6[6] = { "south", "north", "east", "west", "up", "down" };

/* 0.7.2: a torch on a wall (d: 0 south, 1 north, 2 east, 3 west, the way it faces) leans out from it. The plane across
 * the wall shows the leaning stick (lean: the texture with the stick's foot at the small end, lean + 1 the other way) */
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
        if (k) { memset(b->tex, T_RTORCH_OFF, 6); b->emit = 0; }
        if (d < 4) wall_torch(b, d, k ? T_RTORCH_OFF_LEAN : T_RTORCH_ON_LEAN);
    }
    for (p = 1; p <= 15; p++) {
        snprintf(wire[p], sizeof(wire[p]), "power=%d", p);
        b = add_state(B_WIRE, wire[p]);
        memset(b->tex, T_WIRE_ON, 6);
        b->level = (uint8_t)p;                     /* the renderer can dim the dust by its power */
    }
    for (k = 0, i = 0; k < 2; k++) for (f = 0; f < 5; f++) {
        int d = f < 4 ? f : 4;
        if (!k && f == 4) continue;
        snprintf(lever[i], sizeof(lever[i]), "facing=%s,powered=%s", DIR6[d], k ? "true" : "false");
        b = add_state(B_LEVER, lever[i++]);
        b->shape = d < 4 ? KNOB[d] : SHAPE_KNOB_DOWN;
        if (k) memset(b->tex, T_LEVER_ON, 6);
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
            memset(b->tex, T_PISTON_SIDE, 6);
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
        memset(b->tex, T_PISTON_SIDE, 6);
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
            if (h) memset(b->tex, T_DOOR_TOP, 6);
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
            if (h) memset(b->tex, T_IRON_DOOR_TOP, 6);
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
                if (h) memset(b->tex, w ? T_SPRUCE_DOOR_TOP : T_BIRCH_DOOR_TOP, 6);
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
        memset(b->tex, T_WHEAT + k, 6);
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
            memset(b->tex, T_PAINTING_BACK, 6);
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
    uint8_t t = b->tex[0];
    if (t == T_POWERED_RAIL_ON || t == T_DETECTOR_RAIL_ON) t--;
    if (t == T_RAIL_CORNER) t = T_RAIL;
    if (sh >= 6) t = T_RAIL_CORNER;
    else if (on) t++;
    memset(b->tex, t, 6);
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

static void block_tables(void)
{
    int i;
    for (i = 0; i < STATE_MAX; i++) base_of[i] = (uint16_t)find_base((bid_t)i);
    for (i = 0; i < STATE_MAX; i++) {                /* past STATE_COUNT the entries are empty, as BLOCKS is */
        const BlockInfo *b = &BLOCKS[i];
        int leaves = IS_LEAVES(i);
        BLOCK_FL[i] = (uint8_t)((i == B_AIR ? BFL_AIR : 0) | (b->opaque ? BFL_OPAQUE : 0) | (b->shape ? BFL_SHAPE : 0)
                                | (b->shape == SHAPE_LAYER ? BFL_LAYER : 0) | (b->shape == SHAPE_FLAT ? BFL_FLAT : 0)
                                | (b->opaque && !b->shape && !leaves ? BFL_CUBE : 0) | (leaves ? BFL_LEAVES : 0) | (b->emit ? BFL_EMIT : 0));
        LIGHT_COST[i] = (uint8_t)(b->opaque ? 15 : (b->liquid == LIQ_WATER || leaves || i == B_ICE) ? 2 : 1);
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
    /* 0.9.3: after every older state, so none of them moves */
    static const struct { const char *props; uint8_t tex[6]; } LOCKED[] = {
        { "facing=north", { C, C, V, V, C, K } }, { "facing=east", { K, C, V, V, C, C } }, { "facing=west", { C, K, V, V, C, C } },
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
    redstone_states();
    gap_states();
    wood_states();
    home_states();
    fire_states();
    rail_states();                                   /* 0.9 */
    music_states();                                     /* 0.9 */
    for (i = 0; i < sizeof(LOCKED) / sizeof(LOCKED[0]); i++) memcpy(add_state(B_LOCKED_CHEST, LOCKED[i].props)->tex, LOCKED[i].tex, 6);
    block_tables();
}

/* 0.8: fences join other fences and whole solid blocks */
int fence_joins(bid_t id)
{
    return state_base(id) == B_FENCE || (BLOCKS[id].solid && BLOCKS[id].opaque);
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
static char NAMES[STATE_MAX][64];   /* 0.7: powered doors need more than 48 */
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

static uint16_t torch_px(int t, int x, int y)
{
    if ((x == 7 || x == 8) && y >= 6) return speck(t, x, y, 120, 88, 50, 8);       /* the stick */
    if (x >= 6 && x <= 9 && y >= 2 && y <= 5) {                                   /* the flame or the dust */
        if (t == T_TORCH) return (y == 2 || x == 6 || x == 9) ? rgb(250, 160, 40) : rgb(255, 240, 150);
        return t == T_RTORCH_ON ? speck(t, x, y, 250, 40, 30, 10) : speck(t, x, y, 100, 30, 26, 6);
    }
    return 0;
}

/* 0.8: the wool colours, 0 white .. 15 black (dyes, sheep and the map use them too) */
const uint8_t WOOL_RGB[16][3] = {
    { 226, 226, 222 }, { 232, 128, 52 }, { 188, 76, 196 }, { 108, 142, 212 }, { 204, 192, 44 }, { 70, 178, 58 },
    { 214, 134, 156 }, { 68, 68, 70 }, { 160, 164, 164 }, { 46, 118, 142 }, { 126, 62, 182 }, { 46, 58, 148 },
    { 84, 54, 32 }, { 58, 80, 28 }, { 164, 48, 42 }, { 28, 24, 24 } };

/* 0.8: a bed's top. a runs along the bed (0 at the end toward the foot, 15 toward the head), c across it */
static uint16_t bed_px(int head, int a, int c)
{
    uint16_t px;
    if (!head) {                                                      /* the cover, its sheet folded back at the foot end */
        px = a <= 1 ? speck(T_BED_SIDE, c, a, 224, 222, 214, 6) : speck(T_BED_FOOT, c / 2, a, 176, 34, 34, 10);
        if (a == 2) px = rgb(140, 26, 26);
    } else {                                                          /* the cover ends; a sheet and a pillow at the head */
        px = a <= 4 ? speck(T_BED_FOOT, c / 2, a, 176, 34, 34, 10) : speck(T_BED_SIDE, c, a, 224, 222, 214, 6);
        if (a == 4) px = rgb(140, 26, 26);
        if (a >= 8 && a <= 13 && c >= 2 && c <= 13) px = (a == 8 || c == 2) ? rgb(206, 206, 200) : speck(T_BED_HEAD, c, a / 2, 244, 244, 238, 4);
    }
    if (c == 0 || c == 15) px = rgb(120, 22, 22);
    return px;
}

/* 0.8: the four pictures a painting can show (made up here), inside a 1-texel frame */
static uint16_t painting_px(int k, int x, int y)
{
    int dx, dy;
    if (x == 0 || y == 0 || x == 15 || y == 15) return speck(T_PAINTING_BACK, x, y, 110, 74, 40, 6);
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
    if (tie) c = speck(T_PLANKS, x, y, 112, 82, 52, 8);
    if (t == T_DETECTOR_RAIL || t == T_DETECTOR_RAIL_ON) {          /* a stone plate between the rails, red when it gives power */
        if (x >= 5 && x <= 10 && y >= 4 && y <= 11) c = speck(T_STONE, x, y, 140, 140, 144, 8);
        if (x >= 7 && x <= 8 && y >= 6 && y <= 9) c = on ? rgb(240, 40, 30) : rgb(110, 20, 16);
    }
    if (gold && (x == 7 || x == 8)) c = on ? rgb(240, 50, 34) : rgb(100, 24, 18);   /* the line that shows power */
    if (rail) c = gold ? speck(t, x, y, 226, 194, 60, 10) : speck(t, x, y, 170, 170, 176, 10);
    return c;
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
        case T_BIRCH_PLANKS:                                              /* 0.7.3: pale birch, dark spruce */
            if (y % 4 == 3 || x == (y / 4) * 5 % 16) c = rgb(156, 140, 96);
            else c = speck(t, x / 3, y, 206, 190, 136, 8);
            break;
        case T_SPRUCE_PLANKS:
            if (y % 4 == 3 || x == (y / 4) * 5 % 16) c = rgb(70, 50, 28);
            else c = speck(t, x / 3, y, 120, 88, 54, 8);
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
        case T_SPONGE: {                                                  /* 0.7.3: yellow with dark pores */
            uint32_t r = th(t, x / 2, y / 2);
            c = (r % 5 == 0) ? rgb(150, 140, 40) : speck(t, x, y, 214, 204, 72, 10);
        } break;
        case T_COBWEB: {                                                  /* 0.7.3: threads, see-through between */
            int d1 = x - y, d2 = x + y - 15;
            int ax = x * 2 - 15, ay = y * 2 - 15, ring = ((ax < 0 ? -ax : ax) + (ay < 0 ? -ay : ay)) % 10 == 0;
            if (x == 7 || y == 7 || d1 == 0 || d2 == 0 || ring) c = rgb(228, 228, 232);
            else c = 0;
        } break;
        case T_BIRCH_DOOR_LOW: case T_BIRCH_DOOR_TOP: case T_SPRUCE_DOOR_LOW: case T_SPRUCE_DOOR_TOP: {
            int top = t == T_DOOR_TOP || t == T_BIRCH_DOOR_TOP || t == T_SPRUCE_DOOR_TOP;
            int wd = t >= T_SPRUCE_DOOR_LOW ? 2 : t >= T_BIRCH_DOOR_LOW ? 1 : 0;      /* 0.7.3: oak, birch, spruce */
            static const uint8_t EDGE[3][3] = { { 96, 70, 40 }, { 150, 134, 92 }, { 58, 40, 22 } };
            static const uint8_t WOOD[3][3] = { { 176, 138, 82 }, { 206, 190, 136 }, { 120, 88, 54 } };
            if (x == 0 || x == 15 || y == 0 || y == 15) c = rgb(EDGE[wd][0], EDGE[wd][1], EDGE[wd][2]);
            else if (top && x >= 3 && x <= 12 && y >= 3 && y <= 12 && x != 7 && x != 8 && y != 7 && y != 8) c = 0;
            else if (!top && x == 12 && y >= 1 && y <= 2) c = rgb(60, 60, 64);   /* the handle */
            else c = speck(t, x / 3, y, WOOD[wd][0], WOOD[wd][1], WOOD[wd][2], 10);
        } break;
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
            } else c = (x % 4 == 3) ? rgb(130, 28, 20) : speck(t, x, y / 3, 204, 56, 40, 10);
        } break;
        case T_TNT_TOP: case T_TNT_BOTTOM: {                              /* the ends of the sticks; the top has the fuse */
            int cx = x % 8 - 4, cy = y % 8 - 4, r2 = cx * cx + cy * cy;
            if (t == T_TNT_TOP && x >= 7 && x <= 8 && y >= 7 && y <= 8) c = rgb(60, 60, 60);
            else if (r2 <= 6) c = t == T_TNT_TOP ? speck(t, x, y, 200, 180, 160, 8) : speck(t, x, y, 150, 140, 130, 8);
            else c = speck(t, x, y, 186, 48, 36, 10);
        } break;
        case T_TALL_GRASS: {
            int blade = (int)(th(t, x, 0) % 9);                           /* how tall this column's blade is */
            c = (x % 2 == 0 && 15 - y < 5 + blade) ? speck(t, x, y, 80, 150, 56, 20) : 0;
        } break;
        case T_FERN: {                                                /* 0.9: three fronds from the root, leaflets on every other row */
            int k = 15 - y, sl = 7 - k / 2, sr = 8 + k / 2, d = 99, e;
            if (y >= 2) { e = x < 7 ? 7 - x : x > 8 ? x - 8 : 0; d = e; }      /* the middle frond */
            if (y >= 4 && y <= 13) {                                      /* the side fronds, leaning out */
                e = x > sl ? x - sl : sl - x; if (e < d) d = e;
                e = x > sr ? x - sr : sr - x; if (e < d) d = e;
            }
            if (d == 0) c = speck(t, x, y, 44, 112, 40, 12);
            else if (d <= (y < 5 ? 1 : 2) && y % 2 == 0) c = speck(t, x, y, d == 2 ? 92 : 64, d == 2 ? 162 : 140, 52, 16);
            else c = 0;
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
        /* 0.7 */
        case T_NETHERRACK: c = speck(t, x / 2, y / 2, (h % 5 == 0) ? 150 : 112, (h % 5 == 0) ? 60 : 40, (h % 5 == 0) ? 56 : 40, 14); break;
        case T_SOUL_SAND:
            c = speck(t, x, y, 86, 66, 52, 12);
            if (((x - 4) * (x - 4) + (y - 5) * (y - 5)) < 3 || ((x - 11) * (x - 11) + (y - 5) * (y - 5)) < 3
                || (y == 11 && x >= 5 && x <= 10)) c = rgb(52, 38, 30);   /* a face in the sand */
            break;
        case T_GLOWSTONE:
            c = (x % 5 == 0 || y % 5 == 0) ? speck(t, x, y, 150, 110, 50, 10) : speck(t, x / 2, y / 2, 250, 214, 130, 26);
            break;
        case T_TORCH:
        case T_RTORCH_ON:
        case T_RTORCH_OFF:
            c = torch_px(t, x, y);
            break;
        case T_TORCH_LEAN: case T_TORCH_LEAN_R: case T_RTORCH_ON_LEAN: case T_RTORCH_ON_LEAN_R:
        case T_RTORCH_OFF_LEAN: case T_RTORCH_OFF_LEAN_R: {             /* 0.7.2: the same torch, its foot moved toward the wall */
            static const uint8_t UP[3] = { T_TORCH, T_RTORCH_ON, T_RTORCH_OFF };
            int k = t - T_TORCH_LEAN, shift = (y > 2 ? y - 2 : 0) * 6 / 13, sx = (k & 1) ? x - shift : x + shift;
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
            c = (x >= 6 && x <= 9) ? speck(t, x, y, 130, 96, 56, 8) : speck(T_COBBLE, x / 2, y / 2, 118, 118, 120, 16);
            if (t == T_LEVER_ON && x >= 6 && x <= 9 && y <= 3) c = rgb(220, 40, 30);
            break;
        case T_PISTON_SIDE:
            c = (y < 4) ? speck(t, x / 3, y, 176, 138, 82, 10) : speck(T_COBBLE, x / 2, y / 2, 118, 118, 120, 16);
            if (y == 4) c = rgb(70, 70, 72);
            break;
        case T_PISTON_BACK:
            c = (x == 0 || y == 0 || x == 15 || y == 15) ? rgb(70, 70, 72) : speck(T_COBBLE, x / 2, y / 2, 118, 118, 120, 16);
            if (x >= 6 && x <= 9 && y >= 6 && y <= 9) c = rgb(150, 150, 156);
            break;
        case T_PISTON_FACE:
        case T_STICKY_FACE:
            if (y % 4 == 3 || x == (y / 4) * 5 % 16) c = rgb(110, 84, 48);
            else c = speck(T_PLANKS, x / 3, y, 176, 138, 82, 10);
            if (t == T_STICKY_FACE && x >= 2 && x <= 13 && y >= 2 && y <= 13) c = speck(t, x, y, 110, 190, 90, 18);
            break;
        case T_PISTON_INNER:
            c = (x >= 6 && x <= 9 && y >= 6 && y <= 9) ? rgb(130, 96, 56) : speck(T_COBBLE, x / 2, y / 2, 100, 100, 104, 16);
            break;
        case T_PORTAL:
            c = speck(t, (x + y) / 3, (x - y + 16) / 3, 100, 30, 200, 40);
            break;
        /* 0.7.1 */
        case T_OAK_SAPLING:
        case T_BIRCH_SAPLING:
        case T_SPRUCE_SAPLING: {                                      /* a thin stem with a small crown */
            int dx = x - 8, dy = y - 6;
            if ((x == 7 || x == 8) && y >= 8) c = t == T_BIRCH_SAPLING ? rgb(210, 208, 196) : rgb(104, 76, 44);
            else if (t == T_SPRUCE_SAPLING ? (y >= 2 && y <= 10 && (dx < 0 ? -dx : dx) <= (y - 2) / 2)
                                           : (dx * dx + dy * dy <= 16 && (h % 5)))
                c = t == T_OAK_SAPLING ? speck(t, x, y, 70, 140, 48, 18) : t == T_BIRCH_SAPLING ? speck(t, x, y, 110, 156, 70, 18)
                                                                         : speck(t, x, y, 44, 90, 58, 14);
            else c = 0;
        } break;
        case T_IRON_DOOR_LOW:
        case T_IRON_DOOR_TOP:
            if (x == 0 || x == 15 || y == 0 || y == 15) c = rgb(150, 150, 156);
            else if (t == T_IRON_DOOR_TOP && x >= 3 && x <= 12 && y >= 3 && y <= 7 && x != 7 && x != 8) c = 0;   /* two small windows */
            else if (t == T_IRON_DOOR_LOW && x == 12 && y >= 1 && y <= 2) c = rgb(70, 70, 74);
            else if (x == 7 || x == 8) c = rgb(176, 176, 182);
            else c = speck(t, x / 4, y / 2, 206, 206, 212, 6);
            break;
        case T_SLAB_SIDE:                                                 /* smooth stone, with the seam between two halves */
            c = (y == 0 || y == 7 || y == 8 || y == 15) ? rgb(120, 120, 124) : speck(t, x / 4, y / 4, 168, 168, 172, 4);
            break;
        case T_SLAB_TOP:
            c = (x == 0 || y == 0 || x == 15 || y == 15) ? rgb(130, 130, 134) : speck(t, x / 4, y / 4, 172, 172, 176, 4);
            break;
        case T_JACK_FACE: {                                               /* the pumpkin side with a lit face cut in */
            int eye = y >= 3 && y <= 6 && ((x >= 3 && x <= 5) || (x >= 10 && x <= 12)) && (y - 3 >= (x <= 5 ? 5 - x : x - 10));
            int nose = y >= 7 && y <= 8 && x >= 7 && x <= 8;
            int mouth = (y >= 10 && y <= 12 && x >= 3 && x <= 12) && !(y == 10 && (x == 5 || x == 10)) && !(y == 12 && (x == 7 || x == 8));
            if (eye || nose || mouth) c = speck(t, x, y, 255, 220, 80, 20);
            else c = (x % 4 == 0) ? speck(t, x, y, 170, 88, 16, 8) : speck(t, x, y, 220, 128, 28, 10);
        } break;
        case T_IRON_BLOCK:
        case T_GOLD_BLOCK:
        case T_DIAMOND_BLOCK:
        case T_LAPIS_BLOCK: {                                             /* a polished block with a bevelled edge */
            static const uint8_t COL[4][3] = { { 220, 220, 224 }, { 250, 214, 60 }, { 110, 230, 222 }, { 40, 70, 180 } };
            const uint8_t *k = COL[t - T_IRON_BLOCK];
            int edge = x == 0 || y == 0 || x == 15 || y == 15, lit = x == 1 || y == 1;
            if (edge) c = rgb(k[0] * 3 / 5, k[1] * 3 / 5, k[2] * 3 / 5);
            else if (lit) c = rgb(k[0] + 30, k[1] + 30, k[2] + 30);
            else c = speck(t, x / 2, y / 2, k[0], k[1], k[2], 8);
        } break;
        /* 0.8 */
        case T_BED_FOOT:                                                  /* as the bed's top facing south */
        case T_BED_HEAD:
            c = bed_px(t == T_BED_HEAD, y, x);
            break;
        case T_BED_SIDE:                                                  /* the cover hangs over a wooden frame (the lower half shows) */
            c = y < 12 ? speck(t, x / 2, y, 166, 30, 30, 8) : speck(T_PLANKS, x / 4, y, 160, 120, 74, 8);
            if (y >= 14 && x > 2 && x < 13) c = 0;
            break;
        case T_FARMLAND_DRY:
        case T_FARMLAND_WET: {                                            /* furrows across tilled earth */
            int wet = t == T_FARMLAND_WET, row = y % 4;
            c = row == 0 ? speck(t, x, y, wet ? 62 : 104, wet ? 40 : 72, wet ? 26 : 46, 10)
                         : speck(t, x, y, wet ? 92 : 140, wet ? 60 : 100, wet ? 38 : 66, 14);
        } break;
        case T_CAKE_TOP:                                                  /* icing with red berries */
            c = speck(t, x, y, 240, 234, 226, 6);
            if (x == 0 || y == 0 || x == 15 || y == 15) c = rgb(210, 200, 190);
            if ((x == 4 && y == 4) || (x == 11 && y == 5) || (x == 6 && y == 11) || (x == 12 && y == 12)) c = rgb(200, 30, 40);
            break;
        case T_CAKE_SIDE:
        case T_CAKE_INNER:                                                /* icing over sponge (the lower half shows) */
            if (y < 10) c = speck(T_CAKE_TOP, x, y, 240, 234, 226, 6);
            else if (t == T_CAKE_INNER) c = y == 12 ? rgb(236, 226, 200) : speck(t, x, y, 210, 160, 100, 12);
            else c = speck(t, x / 2, y, 170, 104, 62, 10);
            break;
        case T_NOTE_BLOCK:                                                /* 0.9: dark wood with a speaker grille */
            c = speck(T_PLANKS, x / 3, y, 120, 80, 52, 10);
            if (y % 5 == 4) c = rgb(84, 56, 36);
            if (x >= 4 && x <= 11 && y >= 4 && y <= 11) c = ((x + y) & 1) ? rgb(40, 28, 20) : rgb(96, 66, 42);
            break;
        case T_JUKEBOX_SIDE:                                              /* 0.9: a plank frame round a dark panel */
        case T_JUKEBOX_TOP:
            if (x <= 1 || x >= 14 || y <= 1 || y >= 14) c = speck(T_PLANKS, x / 3, y, 150, 104, 70, 8);
            else c = speck(t, x / 2, y / 2, 96, 62, 44, 8);
            if (t == T_JUKEBOX_TOP && y >= 7 && y <= 8 && x >= 3 && x <= 12) c = rgb(24, 18, 16);   /* the slot for the disc */
            if (t == T_JUKEBOX_SIDE && (x == 2 || x == 13 || y == 2 || y == 13) && x >= 2 && x <= 13 && y >= 2 && y <= 13) c = rgb(70, 46, 30);
            break;
        case T_DISPENSER_FRONT:                                           /* 0.9: stone with a dark mouth */
            c = speck(T_COBBLE, x / 2, y / 2, 118, 118, 120, 16);
            if (x >= 5 && x <= 10 && y >= 4 && y <= 9) c = (x == 5 || x == 10 || y == 4 || y == 9) ? rgb(60, 60, 62) : rgb(20, 18, 18);
            break;
        case T_LADDER:                                                    /* two rails and four rungs */
            c = (x == 2 || x == 3 || x == 12 || x == 13 || (y % 4 == 2 && x > 3 && x < 12)) ? speck(t, x, y / 2, 150, 112, 66, 10) : 0;
            break;
        case T_TRAPDOOR:                                                  /* a frame with four small openings */
            c = ((x >= 3 && x <= 6) || (x >= 9 && x <= 12)) && ((y >= 3 && y <= 6) || (y >= 9 && y <= 12)) ? 0
              : speck(T_PLANKS, x / 4, y, 150, 112, 66, 10);
            break;
        case T_SIGN:
            c = speck(t, x / 4, y, 184, 146, 92, 8);
            if (y % 4 == 3) c = rgb(150, 116, 70);
            break;
        case T_BOOKSHELF: {                                               /* two shelves of books */
            static const uint8_t B[6][3] = { { 150, 40, 36 }, { 46, 70, 140 }, { 60, 110, 52 }, { 130, 96, 50 }, { 110, 46, 110 }, { 40, 40, 44 } };
            if (y <= 1 || y >= 14 || y == 7 || y == 8) c = speck(T_PLANKS, x / 4, y, 160, 120, 74, 8);
            else {
                int col = (x + (y > 8) * 3) / 2;
                const uint8_t *k = B[th(t, col, y > 8) % 6];
                c = (x + (y > 8) * 3) % 2 == 0 && x ? rgb(k[0] / 2, k[1] / 2, k[2] / 2) : rgb(k[0], k[1], k[2]);
                if (y == 4 || y == 11) c = rgb(200, 180, 120);           /* a band on each spine */
            }
        } break;
        case T_PAINTING_BACK:
            c = speck(t, x / 4, y, 150, 110, 68, 8);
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
            if (t >= T_DYED_WOOL && t < T_DYED_WOOL + 15) {
                const uint8_t *k = WOOL_RGB[t - T_DYED_WOOL + 1];
                c = speck(T_WOOL, x / 2, y / 2, k[0], k[1], k[2], 10);
                break;
            }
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
                c = speck(T_STONE, x / 2, y, 150, 150, 154, 10);
                if ((across == 7 || across == 8) && along >= 2 && along <= 13) c = lit ? rgb(240, 40, 30) : rgb(110, 20, 16);
                if (along >= 10 && along <= 13 && across >= 3 + (along - 10) && across <= 12 - (along - 10))
                    c = lit ? rgb(250, 70, 50) : rgb(130, 26, 20);   /* the arrowhead points out of the front */
            } else c = rgb(255, 0, 255);
            break;
        }
        out[y * 16 + x] = c;
    }
}
