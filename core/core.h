/* Voxel-X core: pure C99, integer only, no OS or GPU headers. SPDX-License-Identifier: MIT */
#ifndef OV_CORE_H
#define OV_CORE_H

#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include "ow.h"                       /* fx32 math, CRC, byte order, record logs, replays */
#include "limits.h"                   /* how much each machine takes on: creatures, living land, view */
#include "numbers.h"                  /* walking speed, hunger, damage, creatures: every number of the rules in one list */

#define SEC_N        16
#define SEC_CELLS    4096
#define WORLD_SECS_Y 8
#define WORLD_H      128            /* the height of worlds made before 1.6 (y 0 to 127) */
/* 1.2.3: the engine holds and saves worlds up to 384 tall (1.9.8: 400). 1.6.2: tall worlds play in y -96 to 287 (sections
 * -6 to 17), and terrain 12's to 303 (18);
 * each world plays from World.y0 to World.y1 - 1 (W_Y0, W_Y1), sections W_SY0 to W_SY1 - 1, and a column's sections
 * outside that are absent (NULL). Worlds made before 1.6 keep 0 to 127 */
#define SEC_BELOW    6              /* engine sections below y 0 (1.6.2: was 4) */
#define SECS_TALL    25             /* engine sections in all: -SEC_BELOW to SECS_TALL - SEC_BELOW - 1 */
#define TALL_MIN_Y   (-SEC_BELOW * SEC_N)
#define TALL_H       (SECS_TALL * SEC_N)
#define SEC_BIT(sy)  (1u << ((sy) + SEC_BELOW))   /* 1.2.3: a section's bit in Column.unsaved */
#define TALL_Y0      (-96)          /* 1.6.2: tall new worlds' lowest block and their height */
#define TALL_HEIGHT  384
#define HEIGHT_OF(gen) ((gen) >= 12 ? 400 : (gen) >= GEN_TALL ? TALL_HEIGHT : WORLD_H)   /* 1.9.8: a terrain's whole height, from Y0_OF */
#define Y0_OF(gen)   ((gen) >= GEN_TALL ? TALL_Y0 : 0)
#define GEN_TALL     9              /* 1.6.2: worlds on this terrain and newer are made tall */
#define W_Y0(w)      ((w)->y0)      /* 1.6.2: a world's lowest y, and one past its highest */
#define W_Y1(w)      ((w)->y1)
#define W_SY0(w)     ((w)->y0 >> 4)
#define W_SY1(w)     ((w)->y1 >> 4)
#define W_TALL(w)    ((w)->y1 - (w)->y0 > WORLD_H)
#define NO_Y         (-32768)       /* 1.6.2: "no height" (0 and -1 are real heights in a tall world) */
#define SEA_LEVEL    63             /* terrains 1 to 11 */
#define SEA_OF(gen)  ((gen) >= 12 ? 75 : SEA_LEVEL)   /* 1.9.8: each world's own, by the terrain it saves */
#define GEN_VERSION  12               /* the newest terrain; 1.9.8: 12, mountain ranges and frozen seas; 1.8.4: 11, terrain 10's land with igloos in it; 1 (classic), 2 and 3 stay selectable or readable; 0.9: 5; 0.9.5: 6;
                                       * 1.3: 7 (terrain 6 with the new stones and ores). 1.5: 8 (terrain 7 with the new woods' trees).
                                       * 1.6: 9, tall, y -96 to 287 (GEN_TALL). 1.7: 10, terrain 9's land with about 40 lands.
                                       * Later terrains: the menu scene
                                       * (app/pano.h) is drawn from PANO_GEN: raise it, pick a place and make title-pic again */
#define CIDX(x, y, z) (((y) << 8) | ((z) << 4) | (x))

/* ---- blocks: IDs are permanent, never renumber ---- */
enum {
    B_AIR = 0, B_STONE, B_GRASS, B_DIRT, B_COBBLE, B_PLANKS, B_LOG, B_LEAVES,
    B_SAND, B_WATER, B_GLASS, B_BEDROCK, B_COAL_ORE, B_IRON_ORE, B_LAMP, B_BRICK,
    B_TABLE, B_FURNACE, B_CHEST,
    B_PLANK_SLAB, B_COBBLE_SLAB, B_PLANK_STAIRS, B_COBBLE_STAIRS, B_DOOR,   /* 0.4.1: shaped blocks */
    B_GRAVEL, B_SANDSTONE, B_GOLD_ORE, B_DIAMOND_ORE, B_LAVA, B_OBSIDIAN, B_ICE, B_SNOW,   /* 0.5: the new world */
    B_CACTUS, B_TALL_GRASS, B_DANDELION, B_ROSE, B_DEAD_BUSH,
    B_BIRCH_LOG, B_BIRCH_LEAVES, B_SPRUCE_LOG, B_SPRUCE_LEAVES, B_SUGAR_CANE, B_PUMPKIN,   /* 0.5.1: the rest of Beta's world */
    B_BROWN_MUSHROOM, B_RED_MUSHROOM, B_CLAY, B_LAPIS_ORE, B_REDSTONE_ORE, B_SNOW_LAYER,
    B_WOOL, B_MOSSY_COBBLE, B_SPAWNER,                                                  /* 0.6: creatures and dungeons */
    B_TORCH, B_REDSTONE_TORCH, B_WIRE, B_LEVER, B_BUTTON, B_STONE_PLATE, B_WOOD_PLATE,   /* 0.7: redstone */
    B_REPEATER, B_PISTON, B_STICKY_PISTON, B_PISTON_HEAD,
    B_PORTAL, B_NETHERRACK, B_SOUL_SAND, B_GLOWSTONE,                                    /* 0.7: the Nether */
    B_OAK_SAPLING, B_BIRCH_SAPLING, B_SPRUCE_SAPLING, B_IRON_DOOR,                       /* 0.7.1: filling the gaps */
    B_STONE_SLAB, B_SANDSTONE_SLAB, B_SMOOTH_STONE, B_JACK_O_LANTERN,
    B_IRON_BLOCK, B_GOLD_BLOCK, B_DIAMOND_BLOCK, B_LAPIS_BLOCK,
    B_BIRCH_PLANKS, B_SPRUCE_PLANKS, B_BIRCH_SLAB, B_SPRUCE_SLAB, B_BIRCH_STAIRS, B_SPRUCE_STAIRS,   /* 0.7.3: each wood has its own */
    B_BIRCH_DOOR, B_SPRUCE_DOOR, B_BIRCH_BUTTON, B_SPRUCE_BUTTON, B_BIRCH_PLATE, B_SPRUCE_PLATE,
    B_SPONGE, B_COBWEB,                                           /* 0.7.3: the last two of Beta's simple blocks */
    B_BED, B_FARMLAND, B_WHEAT, B_CAKE, B_LADDER, B_FENCE, B_SIGN, B_WALL_SIGN,          /* 0.8: home and farming */
    B_BOOKSHELF, B_PAINTING, B_TRAPDOOR,
    B_ORANGE_WOOL, B_MAGENTA_WOOL, B_LIGHT_BLUE_WOOL, B_YELLOW_WOOL, B_LIME_WOOL,        /* dyed wool: colours 1..15 (white wool is 0) */
    B_PINK_WOOL, B_GRAY_WOOL, B_LIGHT_GRAY_WOOL, B_CYAN_WOOL, B_PURPLE_WOOL,
    B_BLUE_WOOL, B_BROWN_WOOL, B_GREEN_WOOL, B_RED_WOOL, B_BLACK_WOOL,
    B_FERN, B_FIRE, B_TNT, B_RAIL, B_POWERED_RAIL, B_DETECTOR_RAIL, B_NOTE_BLOCK, B_JUKEBOX, B_DISPENSER,   /* 0.9 */
    B_LOCKED_CHEST,                                           /* 0.9.3: Beta's locked chest (glows, vanishes on a random tick) */
    B_BROWN_CAP, B_RED_CAP, B_MUSHROOM_STEM,                  /* 0.9.7: a huge mushroom's blocks (bone meal on a mushroom) */
    B_GRANITE, B_POLISHED_GRANITE, B_DIORITE, B_POLISHED_DIORITE, B_ANDESITE, B_POLISHED_ANDESITE,   /* 1.3: new stones and ores */
    B_TUFF, B_CALCITE,
    B_DEEPSLATE, B_COBBLED_DEEPSLATE, B_POLISHED_DEEPSLATE, B_DEEPSLATE_BRICKS, B_DEEPSLATE_TILES, B_CHISELED_DEEPSLATE,   /* shown as shale */
    B_COPPER_ORE, B_EMERALD_ORE, B_NITRE_ORE,
    B_COAL_BLOCK, B_RAW_IRON_BLOCK, B_RAW_GOLD_BLOCK, B_RAW_COPPER_BLOCK, B_COPPER_BLOCK, B_EMERALD_BLOCK,
    B_AMETHYST_BLOCK, B_BUDDING_AMETHYST, B_AMETHYST_CLUSTER, B_TINTED_GLASS,
    /* 1.4: building shapes. Stairs, slabs and walls each stand together (IS_STAIRS, IS_SLAB, IS_WALL go by range) */
    B_STONE_BRICKS, B_MOSSY_STONE_BRICKS, B_CRACKED_STONE_BRICKS, B_CHISELED_STONE_BRICKS, B_SMOOTH_SANDSTONE,
    B_CUT_SANDSTONE, B_CHISELED_SANDSTONE, B_RED_SAND, B_RED_SANDSTONE, B_SMOOTH_RED_SANDSTONE, B_CUT_RED_SANDSTONE,
    B_CHISELED_RED_SANDSTONE, B_TERRACOTTA, B_WHITE_TERRACOTTA, B_ORANGE_TERRACOTTA, B_MAGENTA_TERRACOTTA,
    B_LIGHT_BLUE_TERRACOTTA, B_YELLOW_TERRACOTTA, B_LIME_TERRACOTTA, B_PINK_TERRACOTTA, B_GRAY_TERRACOTTA,
    B_LIGHT_GRAY_TERRACOTTA, B_CYAN_TERRACOTTA, B_PURPLE_TERRACOTTA, B_BLUE_TERRACOTTA, B_BROWN_TERRACOTTA,
    B_GREEN_TERRACOTTA, B_RED_TERRACOTTA, B_BLACK_TERRACOTTA, B_PODZOL, B_COARSE_DIRT, B_ROOTED_DIRT, B_DIRT_PATH,
    B_STRIPPED_OAK_LOG, B_STRIPPED_BIRCH_LOG, B_STRIPPED_SPRUCE_LOG, B_IRON_BARS, B_BIRCH_FENCE, B_SPRUCE_FENCE,
    B_OAK_GATE, B_BIRCH_GATE, B_SPRUCE_GATE,
    B_MOSSY_COBBLE_STAIRS, B_STONE_STAIRS, B_STONE_BRICK_STAIRS, B_MOSSY_STONE_BRICK_STAIRS, B_BRICK_STAIRS,
    B_SANDSTONE_STAIRS, B_SMOOTH_SANDSTONE_STAIRS, B_RED_SANDSTONE_STAIRS, B_SMOOTH_RED_SANDSTONE_STAIRS,
    B_GRANITE_STAIRS, B_POLISHED_GRANITE_STAIRS, B_DIORITE_STAIRS, B_POLISHED_DIORITE_STAIRS, B_ANDESITE_STAIRS,
    B_POLISHED_ANDESITE_STAIRS, B_TUFF_STAIRS, B_COBBLED_SHALE_STAIRS, B_POLISHED_SHALE_STAIRS, B_SHALE_BRICK_STAIRS,
    B_SHALE_TILE_STAIRS,
    B_MOSSY_COBBLE_SLAB, B_STONE_PLAIN_SLAB, B_STONE_BRICK_SLAB, B_MOSSY_STONE_BRICK_SLAB, B_BRICK_SLAB,
    B_SMOOTH_SANDSTONE_SLAB, B_CUT_SANDSTONE_SLAB, B_RED_SANDSTONE_SLAB, B_SMOOTH_RED_SANDSTONE_SLAB,
    B_CUT_RED_SANDSTONE_SLAB, B_GRANITE_SLAB, B_POLISHED_GRANITE_SLAB, B_DIORITE_SLAB, B_POLISHED_DIORITE_SLAB,
    B_ANDESITE_SLAB, B_POLISHED_ANDESITE_SLAB, B_TUFF_SLAB, B_COBBLED_SHALE_SLAB, B_POLISHED_SHALE_SLAB,
    B_SHALE_BRICK_SLAB, B_SHALE_TILE_SLAB,
    B_COBBLE_WALL, B_MOSSY_COBBLE_WALL, B_STONE_BRICK_WALL, B_MOSSY_STONE_BRICK_WALL, B_BRICK_WALL, B_SANDSTONE_WALL,
    B_RED_SANDSTONE_WALL, B_GRANITE_WALL, B_DIORITE_WALL, B_ANDESITE_WALL, B_TUFF_WALL, B_COBBLED_SHALE_WALL,
    B_POLISHED_SHALE_WALL, B_SHALE_BRICK_WALL, B_SHALE_TILE_WALL,
    /* 1.4.1: the gaps and the extras; its stairs, slabs and walls stand together too (the second range of each) */
    B_CRACKED_DEEPSLATE_BRICKS, B_CRACKED_DEEPSLATE_TILES, B_SMALL_AMETHYST_BUD, B_MEDIUM_AMETHYST_BUD, B_LARGE_AMETHYST_BUD,
    B_GLASS_PANE, B_STONECUTTER, B_POLISHED_TUFF, B_TUFF_BRICKS, B_CHISELED_TUFF, B_CHISELED_TUFF_BRICKS,
    B_POLISHED_TUFF_STAIRS, B_TUFF_BRICK_STAIRS, B_POLISHED_TUFF_SLAB, B_TUFF_BRICK_SLAB, B_POLISHED_TUFF_WALL, B_TUFF_BRICK_WALL,
    /* 1.5: the new woods, each in the order of WP_ (so B_JUNGLE_LOG + part), then the parts the old woods lacked, then bark */
    B_JUNGLE_LOG, B_STRIPPED_JUNGLE_LOG, B_JUNGLE_PLANKS, B_JUNGLE_LEAVES, B_JUNGLE_SAPLING, B_JUNGLE_SLAB,
    B_JUNGLE_STAIRS, B_JUNGLE_FENCE, B_JUNGLE_GATE, B_JUNGLE_DOOR, B_JUNGLE_BUTTON, B_JUNGLE_PLATE,
    B_JUNGLE_TRAPDOOR, B_JUNGLE_SIGN, B_JUNGLE_WALL_SIGN, B_ACACIA_LOG, B_STRIPPED_ACACIA_LOG, B_ACACIA_PLANKS,
    B_ACACIA_LEAVES, B_ACACIA_SAPLING, B_ACACIA_SLAB, B_ACACIA_STAIRS, B_ACACIA_FENCE, B_ACACIA_GATE,
    B_ACACIA_DOOR, B_ACACIA_BUTTON, B_ACACIA_PLATE, B_ACACIA_TRAPDOOR, B_ACACIA_SIGN, B_ACACIA_WALL_SIGN,
    B_DARK_OAK_LOG, B_STRIPPED_DARK_OAK_LOG, B_DARK_OAK_PLANKS, B_DARK_OAK_LEAVES, B_DARK_OAK_SAPLING, B_DARK_OAK_SLAB,
    B_DARK_OAK_STAIRS, B_DARK_OAK_FENCE, B_DARK_OAK_GATE, B_DARK_OAK_DOOR, B_DARK_OAK_BUTTON, B_DARK_OAK_PLATE,
    B_DARK_OAK_TRAPDOOR, B_DARK_OAK_SIGN, B_DARK_OAK_WALL_SIGN, B_OAK_BUTTON, B_BIRCH_TRAPDOOR, B_BIRCH_SIGN,
    B_BIRCH_WALL_SIGN, B_SPRUCE_TRAPDOOR, B_SPRUCE_SIGN, B_SPRUCE_WALL_SIGN, B_OAK_BARK, B_BIRCH_BARK,
    B_SPRUCE_BARK, B_JUNGLE_BARK, B_ACACIA_BARK, B_DARK_OAK_BARK, B_STRIPPED_OAK_BARK, B_STRIPPED_BIRCH_BARK,
    B_STRIPPED_SPRUCE_BARK, B_STRIPPED_JUNGLE_BARK, B_STRIPPED_ACACIA_BARK, B_STRIPPED_DARK_OAK_BARK,
    B_VINE, B_LILY_PAD, B_COCOA,                       /* 1.5: plants of the new woods */
    /* 1.6.3: the shale ores, in the order of the stone ores' pictures (B_SHALE_ORE + SHALE_OF), and bone */
    B_SHALE_COAL_ORE, B_SHALE_IRON_ORE, B_SHALE_GOLD_ORE, B_SHALE_DIAMOND_ORE, B_SHALE_LAPIS_ORE, B_SHALE_SPARK_ORE,
    B_SHALE_COPPER_ORE, B_SHALE_EMERALD_ORE, B_SHALE_NITRE_ORE, B_BONE_BLOCK,
    B_MYCELIUM, B_PACKED_ICE,                          /* 1.7.3: ground of the new lands */
    B_POPPY, B_BLUE_ORCHID, B_ALLIUM, B_AZURE_BLUET, B_RED_TULIP, B_ORANGE_TULIP, B_WHITE_TULIP, B_PINK_TULIP,
    B_OXEYE_DAISY, B_CORNFLOWER, B_LILY_OF_THE_VALLEY,   /* 1.7.4: flowers of the new lands */
    B_SUNFLOWER, B_LILAC, B_ROSE_BUSH, B_PEONY, B_LONG_GRASS, B_LARGE_FERN,   /* 1.7.4: two blocks tall, as doors are */
    B_LEAF_LITTER, B_WILDFLOWERS, B_BUSH, B_FIREFLY_BUSH, B_CACTUS_FLOWER, B_SHORT_DRY_GRASS, B_TALL_DRY_GRASS,   /* 1.7.4: spring plants */
    B_SWEET_BERRY_BUSH, B_BAMBOO,
    B_POWDER_SNOW,                                     /* 1.7.6: snow you sink into */
    B_CAMPFIRE, B_CAMPFIRE_OUT,                        /* 1.8.2: sets your spawn; water puts it out */
    B_GRAVE,                                           /* 1.8.4: what you carried when you died; it can't be broken */
    B_RUBY_ORE, B_TUNGSTEN_ORE,                        /* 1.9.8: both only in shale, deep down */
    B_COUNT
};
enum {
    T_STONE = 0, T_GRASS_TOP, T_GRASS_SIDE, T_DIRT, T_COBBLE, T_PLANKS, T_LOG_SIDE,
    T_LOG_TOP, T_LEAVES, T_SAND, T_WATER, T_GLASS, T_BEDROCK, T_COAL_ORE, T_IRON_ORE,
    T_LAMP, T_BRICK, T_TABLE_TOP, T_TABLE_SIDE, T_FURNACE_FRONT, T_FURNACE_SIDE, T_FURNACE_TOP,
    T_CHEST_FRONT, T_CHEST_SIDE, T_CHEST_TOP, T_FURNACE_LIT, T_DOOR_LOW, T_DOOR_TOP,
    T_GRAVEL, T_SANDSTONE_TOP, T_SANDSTONE_SIDE, T_GOLD_ORE, T_DIAMOND_ORE, T_LAVA, T_OBSIDIAN, T_ICE,
    T_SNOW, T_GRASS_SNOW, T_CACTUS_SIDE, T_CACTUS_TOP, T_TALL_GRASS, T_DANDELION, T_ROSE, T_DEAD_BUSH,
    T_SUGAR_CANE, T_BROWN_MUSHROOM, T_RED_MUSHROOM,                  /* plants stay together: T_TALL_GRASS..T_PLANT_LAST */
    T_BIRCH_SIDE, T_BIRCH_LEAVES, T_SPRUCE_SIDE, T_SPRUCE_LEAVES, T_PUMPKIN_TOP, T_PUMPKIN_SIDE,
    T_CLAY, T_LAPIS_ORE, T_REDSTONE_ORE, T_WOOL, T_MOSSY_COBBLE, T_SPAWNER,
    T_NETHERRACK, T_SOUL_SAND, T_GLOWSTONE,         /* 0.7. Whole cubes need a texture below 64 (the mesh key keeps 6 bits) */
    T_TORCH, T_RTORCH_ON, T_RTORCH_OFF, T_WIRE_OFF, T_WIRE_ON, T_LEVER, T_LEVER_ON,   /* drawn only on shaped blocks, so any number */
    T_REPEATER,                                     /* 8 of them: facing south, north, east, west; then the same lit */
    T_PISTON_SIDE = T_REPEATER + 8, T_PISTON_BACK, T_PISTON_FACE, T_STICKY_FACE, T_PISTON_INNER,
    T_PORTAL,
    T_OAK_SAPLING, T_BIRCH_SAPLING, T_SPRUCE_SAPLING, T_IRON_DOOR_LOW, T_IRON_DOOR_TOP,   /* 0.7.1, on shaped blocks only */
    T_SLAB_SIDE, T_SLAB_TOP, T_JACK_FACE, T_IRON_BLOCK, T_GOLD_BLOCK, T_DIAMOND_BLOCK, T_LAPIS_BLOCK,
    T_TORCH_LEAN, T_TORCH_LEAN_R, T_RTORCH_ON_LEAN, T_RTORCH_ON_LEAN_R, T_RTORCH_OFF_LEAN, T_RTORCH_OFF_LEAN_R,   /* 0.7.2: torches on walls */
    T_WIRE_J_OFF, T_WIRE_J_ON = T_WIRE_J_OFF + 16,             /* 0.7.2: wire joined to its neighbours, 16 ways each */
    T_BIRCH_PLANKS = T_WIRE_J_ON + 16, T_SPRUCE_PLANKS,             /* 0.7.3 */
    T_BIRCH_DOOR_LOW, T_BIRCH_DOOR_TOP, T_SPRUCE_DOOR_LOW, T_SPRUCE_DOOR_TOP,
    T_SPONGE, T_COBWEB,
    T_BED_FOOT, T_BED_HEAD, T_BED_SIDE, T_FARMLAND_DRY, T_FARMLAND_WET,   /* 0.8 */
    T_WHEAT,                                        /* 8 of them: the growth stages */
    T_CAKE_TOP = T_WHEAT + 8, T_CAKE_SIDE, T_CAKE_INNER, T_LADDER, T_TRAPDOOR, T_SIGN, T_BOOKSHELF,
    T_PAINTING,                                     /* 4 pictures */
    T_PAINTING_BACK = T_PAINTING + 4,
    T_DYED_WOOL,                                    /* 15: colours 1..15 */
    T_BED_TOP = T_DYED_WOOL + 15,                   /* 8: a bed's top, foot then head, each facing south, north, east, west */
    T_FERN = T_BED_TOP + 8, T_FIRE, T_TNT_SIDE, T_TNT_TOP, T_TNT_BOTTOM,   /* 0.9 (all drawn as shapes: past 64) */
    T_RAIL, T_RAIL_CORNER, T_POWERED_RAIL, T_POWERED_RAIL_ON, T_DETECTOR_RAIL, T_DETECTOR_RAIL_ON,
    T_NOTE_BLOCK, T_JUKEBOX_TOP, T_JUKEBOX_SIDE, T_DISPENSER_FRONT,
    T_BROWN_CAP, T_RED_CAP, T_MUSH_STEM, T_MUSH_PORES,      /* 0.9.7: huge mushrooms (drawn as shapes: past 64) */
    T_GRANITE, T_POLISHED_GRANITE, T_DIORITE, T_POLISHED_DIORITE, T_ANDESITE, T_POLISHED_ANDESITE,   /* 1.3, in the order of the blocks */
    T_TUFF, T_CALCITE,
    T_SHALE, T_COBBLED_SHALE, T_POLISHED_SHALE, T_SHALE_BRICKS, T_SHALE_TILES, T_CHISELED_SHALE,
    T_COPPER_ORE, T_EMERALD_ORE, T_NITRE_ORE,
    T_COAL_BLOCK, T_RAW_IRON_BLOCK, T_RAW_GOLD_BLOCK, T_RAW_COPPER_BLOCK, T_COPPER_BLOCK, T_EMERALD_BLOCK,
    T_AMETHYST_BLOCK, T_BUDDING_AMETHYST, T_AMETHYST_CLUSTER, T_TINTED_GLASS,
    T_STONE_BRICKS, T_MOSSY_STONE_BRICKS, T_CRACKED_STONE_BRICKS, T_CHISELED_STONE_BRICKS,   /* 1.4 */
    T_CUT_SANDSTONE, T_CHISELED_SANDSTONE, T_RED_SAND, T_RED_SANDSTONE_TOP, T_RED_SANDSTONE_SIDE, T_CUT_RED_SANDSTONE,
    T_CHISELED_RED_SANDSTONE, T_TERRACOTTA, T_DYED_TERRACOTTA,     /* 16: the wool colours, 0 white .. 15 black */
    T_PODZOL_TOP = T_DYED_TERRACOTTA + 16, T_PODZOL_SIDE, T_COARSE_DIRT, T_ROOTED_DIRT, T_PATH_TOP, T_PATH_SIDE,
    T_STRIPPED_OAK, T_STRIPPED_BIRCH, T_STRIPPED_SPRUCE, T_STRIPPED_OAK_TOP, T_STRIPPED_BIRCH_TOP, T_STRIPPED_SPRUCE_TOP,
    T_IRON_BARS,
    T_CRACKED_SHALE_BRICKS, T_CRACKED_SHALE_TILES, T_AMETHYST_BUD,  /* 1.4.1. Buds: 3, small to large */
    T_STONECUTTER_TOP = T_AMETHYST_BUD + 3, T_STONECUTTER_SIDE, T_POLISHED_TUFF, T_TUFF_BRICKS, T_CHISELED_TUFF, T_CHISELED_TUFF_BRICKS,
    /* 1.5: per new wood: bark, log top, stripped side and top, planks, leaves, sapling, door, trapdoor, sign */
    T_JUNGLE_SIDE, T_JUNGLE_LOG_TOP, T_STRIPPED_JUNGLE, T_STRIPPED_JUNGLE_TOP, T_JUNGLE_PLANKS, T_JUNGLE_LEAVES,
    T_JUNGLE_SAPLING, T_JUNGLE_DOOR_LOW, T_JUNGLE_DOOR_TOP, T_JUNGLE_TRAPDOOR, T_JUNGLE_SIGN, T_ACACIA_SIDE,
    T_ACACIA_LOG_TOP, T_STRIPPED_ACACIA, T_STRIPPED_ACACIA_TOP, T_ACACIA_PLANKS, T_ACACIA_LEAVES, T_ACACIA_SAPLING,
    T_ACACIA_DOOR_LOW, T_ACACIA_DOOR_TOP, T_ACACIA_TRAPDOOR, T_ACACIA_SIGN, T_DARK_OAK_SIDE, T_DARK_OAK_LOG_TOP,
    T_STRIPPED_DARK_OAK, T_STRIPPED_DARK_OAK_TOP, T_DARK_OAK_PLANKS, T_DARK_OAK_LEAVES, T_DARK_OAK_SAPLING, T_DARK_OAK_DOOR_LOW,
    T_DARK_OAK_DOOR_TOP, T_DARK_OAK_TRAPDOOR, T_DARK_OAK_SIGN, T_BIRCH_TRAPDOOR, T_BIRCH_SIGN, T_SPRUCE_TRAPDOOR,
    T_SPRUCE_SIGN,
    T_VINE, T_LILY_PAD, T_COCOA,                        /* cocoa: 3, small to ripe */
    T_SHALE_ORE = T_COCOA + 3,                          /* 1.6.3: 9, the stone ores' dots over shale */
    T_BONE_SIDE = T_SHALE_ORE + 9, T_BONE_TOP,
    T_MYCELIUM_TOP, T_MYCELIUM_SIDE, T_PACKED_ICE,     /* 1.7.3 */
    T_POPPY, T_BLUE_ORCHID, T_ALLIUM, T_AZURE_BLUET, T_RED_TULIP, T_ORANGE_TULIP, T_WHITE_TULIP, T_PINK_TULIP,
    T_OXEYE_DAISY, T_CORNFLOWER, T_LILY_OF_THE_VALLEY,   /* 1.7.4 */
    T_TALL_LOW,                                        /* 1.7.4: 12: each tall plant's lower half, then its upper (sunflower .. large fern) */
    T_LEAF_LITTER = T_TALL_LOW + 12,                   /* 1.7.4: 4: one to four clumps */
    T_WILDFLOWERS = T_LEAF_LITTER + 4,                 /* 4 */
    T_BUSH = T_WILDFLOWERS + 4, T_FIREFLY_BUSH, T_CACTUS_FLOWER, T_SHORT_DRY_GRASS, T_TALL_DRY_GRASS,
    T_BERRY_BUSH,                                      /* 4: its four ages */
    T_BAMBOO = T_BERRY_BUSH + 4,
    T_POWDER_SNOW,                                     /* 1.7.6 */
    T_CAMPFIRE_TOP, T_CAMPFIRE_OUT_TOP, T_CAMPFIRE_SIDE,   /* 1.8.2 */
    T_GRAVE, T_GRAVE_TOP,                              /* 1.8.4 */
    T_RUBY_ORE, T_TUNGSTEN_ORE,                        /* 1.9.8 */
    T_WATER_FLOW, T_LAVA_FLOW,                         /* 1.9.8: the same pictures, on water and lava that run: they move otherwise */
    T_COUNT
};
#define IS_WATER_TEX(t) ((t) == T_WATER || (t) == T_WATER_FLOW)
/* A block STATE is a block plus its properties (for example a log lying along x).
 * Every state has a 16-bit id used in memory; files store names, never ids.
 * Ids below B_COUNT are the default state of each block, and never change. */
typedef uint16_t bid_t;
#define B_SHALE_ORE B_SHALE_COAL_ORE
/* 1.6.3: a shale ore's stone ore, and the other way round (0 when there is none) */
bid_t ore_of_shale(bid_t id);
bid_t shale_of_ore(bid_t id);
/* 1.9.8: was 2048 (1,557 used). Nothing saves these numbers (files keep names), so this is only memory, about 64 bytes a
 * state on the DSi, used or not: raise it when it fills up. Any number up to 65,535 will do */
#define STATE_MAX 4096
typedef struct {
    const char *name;     /* display name */
    const char *id_name;  /* stable name stored in files, e.g. "oak_log" */
    const char *props;    /* "axis=y", or NULL when the block has no properties */
    uint8_t solid;        /* collides */
    uint8_t opaque;       /* hides faces behind it, blocks light */
    uint8_t emit;         /* block light 0..15 */
    uint16_t tex[6];      /* per face: +x -x +y -y +z -z (1.3.1: 16 bits; a quad keeps 9, see Quad) */
    uint16_t drop;        /* item given when broken in survival (an item id, see items) */
    uint8_t hard;         /* hardness in tenths; 255 = cannot be broken */
    uint8_t tool;         /* TOOL_* that digs it fastest */
    uint8_t tier;         /* lowest tool tier that gets the drop; 0 = any, even a hand */
    uint8_t shape;        /* SHAPE_*: 0 = a full cube; anything else is drawn and collides as boxes */
    uint8_t liquid;       /* LIQ_*: water or lava */
    uint8_t level;        /* liquids: 0 = a source, 1..7 = flowing (7 thinnest), 8 = falling */
    uint8_t flags;        /* BF_* */
} BlockInfo;
enum { LIQ_NONE, LIQ_WATER, LIQ_LAVA };
enum { BF_FALLS = 1,      /* sand, gravel: falls when nothing holds it up */
       BF_PLANT = 2,      /* breaks when its ground goes; liquids wash it away */
       BF_REPLACE = 4,    /* placing a block into it replaces it (tall grass) */
       BF_ATTACH = 8 };   /* 0.7: torches, wire, levers, buttons, plates, repeaters: they pop off when what holds them goes */
#define T_PLANT_LAST T_RED_MUSHROOM   /* the DS draws plant textures (T_TALL_GRASS..this) near the eye only */
#define IS_NEAR_PLANT_TEX(t) (((t) >= T_TALL_GRASS && (t) <= T_PLANT_LAST) || (t) == T_FERN \
                              || ((t) >= T_POPPY && (t) < T_BAMBOO))   /* 0.9: the fern too; 1.7.4: the new lands' plants (not bamboo) */
/* 1.9.2: grass, flowers and the like, which the Small plants setting draws near only; sugar cane and berry bushes are
 * near plants that it leaves at the usual distance, and crops and saplings are always drawn */
#define IS_SMALL_PLANT_TEX(t) (IS_NEAR_PLANT_TEX(t) && (t) != T_SUGAR_CANE && !((t) >= T_BERRY_BUSH && (t) < T_BERRY_BUSH + 4))
/* 1.5: one table for the woods. A part a wood doesn't have yet is 0 (B_AIR) */
enum { WOOD_OAK, WOOD_BIRCH, WOOD_SPRUCE, WOOD_JUNGLE, WOOD_ACACIA, WOOD_DARK_OAK, WOOD_N };
enum { WP_LOG, WP_STRIPPED, WP_PLANKS, WP_LEAVES, WP_SAPLING, WP_SLAB, WP_STAIRS, WP_FENCE, WP_GATE, WP_DOOR,
       WP_BUTTON, WP_PLATE, WP_TRAPDOOR, WP_SIGN, WP_WALL_SIGN, WP_BARK, WP_STRIPPED_BARK, WP_N, WP_NONE = 255 };
typedef struct {
    const char *name;                  /* "oak", as in the ids */
    const char *display;               /* "Oak", as on screen */
    bid_t part[WP_N];
    uint16_t tex[11];                  /* bark, log top, stripped side and top, planks, leaves, sapling, door low and top, trapdoor, sign */
    uint8_t pitch;                     /* the knock of its wood, 128 = oak's */
} Wood;
extern const Wood WOODS[WOOD_N];
extern uint8_t WOOD_OF_[], WOOD_PART_[];  /* by default state id, filled by registry_init; 255 = not wood */
#define WOOD_PART(b) ((unsigned)(b) < (unsigned)B_COUNT ? WOOD_PART_[b] : WP_NONE)
#define WOOD_OF(b)   ((unsigned)(b) < (unsigned)B_COUNT ? WOOD_OF_[b] : WP_NONE)
#define WOOD_BLOCK(w, p) (WOODS[w].part[p])
#define BOAT_OF(w)       ((item_t)((w) ? I_BIRCH_BOAT + (w) - 1 : I_BOAT))   /* 1.5 */
#define CHEST_BOAT_OF(w) ((item_t)(I_OAK_CHEST_BOAT + (w)))
#define BOAT_WOOD(it)    ((it) == I_BOAT || (it) == I_OAK_CHEST_BOAT ? 0 : (it) >= I_BIRCH_BOAT && (it) <= I_DARK_OAK_BOAT ? (it) - I_BIRCH_BOAT + 1 \
                          : (it) >= I_OAK_CHEST_BOAT && (it) <= I_DARK_OAK_CHEST_BOAT ? (it) - I_OAK_CHEST_BOAT : -1)
#define IS_BOAT_ITEM(it) (BOAT_WOOD(it) >= 0)
#define IS_CHEST_BOAT(it) ((it) >= I_OAK_CHEST_BOAT && (it) <= I_DARK_OAK_CHEST_BOAT)
#define IS_LEAVES(b) (WOOD_PART(b) == WP_LEAVES)
#define IS_LOG(b)    (WOOD_PART(b) == WP_LOG)   /* default states only */
#define IS_WOOD_DOOR(b) (WOOD_PART(b) == WP_DOOR)  /* 0.7.3: one of each wood */
#define IS_DOOR(b)   (IS_WOOD_DOOR(b) || (b) == B_IRON_DOOR)                        /* 0.7.1 */
#define IS_TALL_PLANT(b) ((b) >= B_SUNFLOWER && (b) <= B_LARGE_FERN)               /* 1.7.4: two blocks, half=lower and half=upper */
#define IS_TALL_FLOWER(b) ((b) >= B_SUNFLOWER && (b) <= B_PEONY)                  /* bone meal drops another */
bid_t tall_upper(bid_t b);                                                         /* 1.7.4: a tall plant's upper half */

#define IS_BUTTON(b) ((b) == B_BUTTON || WOOD_PART(b) == WP_BUTTON)   /* B_BUTTON is stone */
#define IS_WOOD_PLATE(b) (WOOD_PART(b) == WP_PLATE)
#define IS_PLATE(b)  ((b) == B_STONE_PLATE || IS_WOOD_PLATE(b))
#define IS_SAPLING(b) (WOOD_PART(b) == WP_SAPLING)
#define IS_PLANKS(b) (WOOD_PART(b) == WP_PLANKS)    /* 0.7.3 */
#define IS_SLAB(b)   (WOOD_PART(b) == WP_SLAB || (b) == B_COBBLE_SLAB || (b) == B_STONE_SLAB || (b) == B_SANDSTONE_SLAB \
                      || ((b) >= B_MOSSY_COBBLE_SLAB && (b) <= B_SHALE_TILE_SLAB) \
                      || (b) == B_POLISHED_TUFF_SLAB || (b) == B_TUFF_BRICK_SLAB)
#define IS_STAIRS(b) (WOOD_PART(b) == WP_STAIRS || (b) == B_COBBLE_STAIRS \
                      || ((b) >= B_MOSSY_COBBLE_STAIRS && (b) <= B_SHALE_TILE_STAIRS) || (b) == B_POLISHED_TUFF_STAIRS || (b) == B_TUFF_BRICK_STAIRS)   /* 1.4, 1.4.1 */
#define IS_WALL(b)   (((b) >= B_COBBLE_WALL && (b) <= B_SHALE_TILE_WALL) || (b) == B_POLISHED_TUFF_WALL || (b) == B_TUFF_BRICK_WALL)   /* 1.4: walls have no other states */
#define IS_FENCE(b)  (WOOD_PART(b) == WP_FENCE)          /* 1.4: one of each wood */
#define IS_GATE(b)   (WOOD_PART(b) == WP_GATE)                               /* 1.4: default states only */
#define IS_BUD(b)    ((b) >= B_SMALL_AMETHYST_BUD && (b) <= B_LARGE_AMETHYST_BUD)            /* 1.4.1 */
#define IS_STRIPPED_LOG(b) (WOOD_PART(b) == WP_STRIPPED)         /* 1.4: default states only */
/* 1.5: the new woods' trees (core/tree.c). put gets each block: TP_LEAF fills air, TP_LOG goes anywhere above the ground,
 * TP_BRANCH into air, leaves or plants, TP_ROOT is a big trunk's first log, which may sit in the ground */
enum { TS_JUNGLE, TS_JUNGLE_BIG, TS_ACACIA, TS_DARK_OAK, TS_DARK_OAK_BIG,
       TS_GIANT_SPRUCE, TS_GIANT_PINE,                 /* 1.7.5: on 2 by 2 trunks, in old spruce and pine forests (and four saplings) */
       TS_FALLEN_OAK, TS_FALLEN_BIRCH, TS_FALLEN_SPRUCE, TS_FALLEN_JUNGLE,   /* 1.7.5: a log on its side by its stump */
       TS_ICE_SPIKE, TS_BOULDER,                       /* 1.7.5: not trees, but placed as trees are */
       TS_TALL_SPRUCE, TS_TALL_PINE };                 /* 1.9.8: the giants again, their tops grown over (terrain 12) */
enum { TP_LEAF, TP_LOG, TP_BRANCH, TP_ROOT };
typedef void (*TreePut)(void *ctx, int x, int y, int z, bid_t id, int how);
void tree_shape(int kind, uint32_t r, int x, int h, int z, TreePut put, void *ctx);   /* h: the ground under it */
int  tree_height(int kind, uint32_t r);         /* the highest block above the ground */
int  tree_reach(int kind);                      /* the farthest block from the trunk, sideways */
#define IS_TRAPDOOR(b) (WOOD_PART(b) == WP_TRAPDOOR)             /* 1.5: one of each wood; default states only */
#define IS_SIGN_POST(b) (WOOD_PART(b) == WP_SIGN)
#define IS_WALL_SIGN(b) (WOOD_PART(b) == WP_WALL_SIGN)
#define IS_SIGN(b)   (IS_SIGN_POST(b) || IS_WALL_SIGN(b))
#define IS_BARK(b)   (WOOD_PART(b) == WP_BARK)
#define IS_RAIL(b)   ((b) == B_RAIL || (b) == B_POWERED_RAIL || (b) == B_DETECTOR_RAIL)           /* 0.9: default states only */
#define IS_WOOL(b)   ((b) == B_WOOL || ((b) >= B_ORANGE_WOOL && (b) <= B_BLACK_WOOL))        /* 0.8 */
#define WOOL_OF(c)   ((c) ? B_ORANGE_WOOL + (c) - 1 : B_WOOL)                                /* colour 0..15 */
#define LIQ_FALLING 8
int liquid_state(int liquid, int level);          /* the water or lava state with that level */
/* shaped blocks (slabs, stairs, doors) are made of boxes in quarter-block units, 0..4 on each axis */
enum { SHAPE_CUBE, SHAPE_SLAB_LOW, SHAPE_SLAB_HIGH, SHAPE_STAIRS_N, SHAPE_STAIRS_S, SHAPE_STAIRS_E, SHAPE_STAIRS_W,
       SHAPE_PANEL_Z0, SHAPE_PANEL_Z3, SHAPE_PANEL_X0, SHAPE_PANEL_X3,
       SHAPE_CROSS, SHAPE_FLUID_1, SHAPE_FLUID_2, SHAPE_FLUID_3,   /* 0.5: plants, flowing liquids */
       SHAPE_LAYER,                                               /* 0.5.1: thin snow */
       SHAPE_FLAT, SHAPE_PLATE, SHAPE_BLOCK,                      /* 0.7: wire (flat on its floor), plates and repeaters, a cube drawn as a shape */
       SHAPE_KNOB_DOWN, SHAPE_KNOB_S, SHAPE_KNOB_N, SHAPE_KNOB_E, SHAPE_KNOB_W,   /* levers and buttons: on the floor, or on a wall facing away from it */
       SHAPE_PISTON_UP, SHAPE_PISTON_DOWN, SHAPE_PISTON_S, SHAPE_PISTON_N, SHAPE_PISTON_E, SHAPE_PISTON_W,   /* a pushed-out base */
       SHAPE_HEAD_UP, SHAPE_HEAD_DOWN, SHAPE_HEAD_S, SHAPE_HEAD_N, SHAPE_HEAD_E, SHAPE_HEAD_W,
       SHAPE_PORTAL_X, SHAPE_PORTAL_Z,
       SHAPE_TORCH_S, SHAPE_TORCH_N, SHAPE_TORCH_E, SHAPE_TORCH_W,   /* 0.7.2: a torch leaning out from a wall to the north, south, west, east */
       SHAPE_CAKE_1, SHAPE_CAKE_2, SHAPE_CAKE_3,                    /* 0.8: a cake with slices gone from the west side */
       SHAPE_LADDER_S, SHAPE_LADDER_N, SHAPE_LADDER_E, SHAPE_LADDER_W,   /* flat on a wall, facing away from it (from here on, flat planes can be aimed at) */
       SHAPE_SIGN_X, SHAPE_SIGN_Z,                                  /* a sign on a post, its board along x or along z */
       SHAPE_WSIGN_S, SHAPE_WSIGN_N, SHAPE_WSIGN_E, SHAPE_WSIGN_W,  /* a sign on a wall */
       SHAPE_FENCE,                                                 /* a post; the mesh adds rails to fences beside it */
       SHAPE_RAIL_UP,                                               /* 0.9: an ascending rail, drawn as a slope over the ground */
       SHAPE_SIGN_POST,                                             /* 0.9.7: a sign turned between the four ways: the post (the renderer draws its board) */
       SHAPE_ART_S, SHAPE_ART_N, SHAPE_ART_E, SHAPE_ART_W,          /* 0.9.7: a cell of a painting the renderer draws: no boxes of its own */
       SHAPE_STAIRS_N_TOP, SHAPE_STAIRS_S_TOP, SHAPE_STAIRS_E_TOP, SHAPE_STAIRS_W_TOP,   /* 1.4: stairs hung upside down */
       SHAPE_WALL,                                                  /* a post; the mesh adds an arm toward each wall or block beside it */
       SHAPE_BARS,                                                  /* two crossed planes; the mesh draws a half toward each joined side */
       SHAPE_GATE_X, SHAPE_GATE_Z,                                  /* a shut fence gate across x (facing north or south) or across z */
       SHAPE_GATE_OPEN_N, SHAPE_GATE_OPEN_S, SHAPE_GATE_OPEN_E, SHAPE_GATE_OPEN_W,   /* open, its two halves swung that way */
       SHAPE_CHEST,                                                 /* 2.0: a chest, a sixteenth in from its cell's sides and two from its top (chest_box) */
       SHAPE_COUNT };
typedef struct { uint8_t n; uint8_t box[2][6]; } Shape;      /* box: x0 y0 z0 x1 y1 z1 */
extern const Shape SHAPES[SHAPE_COUNT];
extern BlockInfo BLOCKS[STATE_MAX];
extern int STATE_COUNT;
void registry_init(void);                         /* idempotent; world_init calls it */
/* 0.8.2: what the mesher and the light ask of each state, read once from BLOCKS at the end of registry_init */
enum { BFL_AIR = 1, BFL_OPAQUE = 2, BFL_SHAPE = 4, BFL_LAYER = 8, BFL_FLAT = 16,
       BFL_CUBE = 32,                                /* opaque, a full cube and not leaves: walls in the cave walk */
       BFL_LEAVES = 64,
       BFL_EMIT = 128 };                             /* 0.9.1: gives light (the light pass looks for lamps by this) */
extern uint8_t BLOCK_FL[STATE_MAX];
extern uint8_t LIGHT_COST[STATE_MAX];               /* light lost passing in: 15 (does not enter), 2 or 1 */
int  state_from_name(const char *name);           /* "oak_log[axis=x]" -> id, -1 if unknown */
int  state_name(bid_t id, char *out, size_t n);   /* writes the stored name, returns its length */
int  state_base(bid_t id);                        /* the block a state belongs to (its default state id) */
int  state_with(bid_t base, const char *props);   /* base block with these properties, or base if none match */
/* 16x16 RGB555 texels, bit 15 = opaque */
void tex_generate(int tex, uint16_t out[256]);
int  tex_tinted(int tex);                         /* 0.9.6: 1 = tinted by the biome's grass colour, 2 = its leaf colour, 0 = not */
void tex_tint(uint16_t px[256], int r, int g, int b);   /* 0.9.6: multiply a texture's opaque texels by r,g,b / 255 */
extern const uint8_t TEX_TINT_PLAINS[3][3];       /* 0.9.6: by tex_tinted: none, grass, leaves; for the menus and the map */
extern const uint8_t WOOL_RGB[16][3];             /* 0.8: wool colours 0 white .. 15 black */

/* ---- world ---- */
/* 1.6.1: packed sections. A section keeps only what is in it: one kind of block takes no array (one), up to 16 kinds
 * 4 bits a block (a 2 KB half page, pal16), up to 256 kinds 8 bits (a 4 KB page, the list pal in a half page), more
 * than that the ids themselves (two pages, wide[0] for cells 0 to 2047 and wide[1] for the rest). Light is one value
 * (light_one) or a 4 KB page (light). Pages come from the world's pool (World.pool), all the same size, so it can't
 * break into useless pieces. Read with sec_get and sec_light_get; change with sec_set, sec_light_mut and sec_pack */
#define SEC_PAGE 4096
typedef struct {
    uint8_t  *bits;                   /* 4 bits: a half page; 8 bits: a page */
    uint16_t *pal;                    /* 8 bits: 256 entries in a half page */
    uint16_t *wide[2];                /* 16 bits: the ids, 2048 a page */
    uint8_t  *light;                  /* NULL: every cell is light_one. High 4 bits sky, low 4 bits block */
    uint16_t pal16[16];
    uint16_t one, pal_n;              /* one: the block when bpb is 0; pal_n: the kinds listed */
    uint8_t  bpb, light_one;          /* bits a block: 0, 4, 8 or 16 */
    uint16_t nonair;
} Section;

static inline bid_t sec_get(const Section *s, int i)
{
    switch (s->bpb) {
    case 0:  return s->one;
    case 4:  return s->pal16[(s->bits[i >> 1] >> ((i & 1) << 2)) & 15];
    case 8:  return s->pal[s->bits[i]];
    default: return s->wide[i >> 11][i & 2047];
    }
}
static inline uint8_t sec_light_get(const Section *s, int i) { return s->light ? s->light[i] : s->light_one; }
struct World;
int      sec_set(struct World *w, Section *s, int i, bid_t id);    /* 1 if it changed; packs the section a size up if need be */
uint8_t *sec_light_mut(struct World *w, Section *s);               /* the light as 4096 bytes to change, made if it was one value */
void     sec_pack(struct World *w, Section *s, const bid_t b[SEC_CELLS]);   /* as small as it fits; counts nonair */
void     sec_one(struct World *w, Section *s, bid_t id);   /* 1.9: one kind of block all through, no array */
void     sec_unpack(const Section *s, bid_t out[SEC_CELLS]);
void     sec_light_unpack(const Section *s, uint8_t out[SEC_CELLS]);
void     sec_light_fill(struct World *w, Section *s, uint8_t v);   /* every cell v, no page */
int      sec_light_compact(struct World *w, Section *s);           /* back to one value if every cell is the same */
void     sec_free(struct World *w, Section *s);                    /* to air in the dark, its pages back in the pool */
/* the pool of pages: state per page 0 free, 1 used whole, 2 split in halves (bit 4 the first used, bit 8 the second) */
typedef struct { uint8_t *mem, *state; int n, used, cursor, low, nfree; } SecPool;   /* nfree: whole pages free */
size_t sec_pool_size(int pages);
void   sec_pool_init(SecPool *p, void *mem, int pages);
int    sec_pool_used(const struct World *w);   /* in half pages */
/* 1.6.2: the pool's pages for so many columns. Measured, a tall column of terrain 9 holds about 9 pages and at most 14,
 * a 128-tall one about 5 and at most 7; a column only starts loading with room for its worst (COL_PAGES) */
#define SEC_POOL_PAGES(cols)  ((cols) * 16 + 256)
#define COL_PAGES(w)          ((w)->win_n * 3 + 8)

/* One merged rectangle of faces. Coordinates are local to the section, in blocks;
 * a FINE quad (a face of a slab, stair or door) has them in quarter blocks instead. */
/* light: high 4 bits sky light, low 4 bits block light; the renderer dims sky light at night */
/* 1.9: the DSi runs a few of its busiest loops from its fast memory for code (ITCM, 32 KB, no waiting on the main memory)
 * and as ARM code rather than Thumb. Elsewhere (the PC, tests, the stand-in DSi) it means nothing */
#if defined(__NDS__) && defined(ARM9) && !defined(SX_NDS_H) && !defined(VX_NO_ITCM)
#define VX_HOT __attribute__((__section__(".itcm.text.vx"), __target__("arm"), __noinline__))
#else
#define VX_HOT
#endif
typedef struct { uint8_t step, lamps; } GenStep;   /* 1.9: see gen_section_step */
typedef struct { uint8_t x, y, z, w, h, face, tex, light; } Quad;
/* 1.3.1: a texture number has 9 bits, 1.9.8: 10. tex holds the low 8, h's top bit the 9th and w's the 10th (w and h are
 * at most 64): read them with QUAD_TEX, QUAD_W and QUAD_H, never q->tex, q->w or q->h alone, and set them with
 * quad_tex_set once w and h are in place. x, y and z have a free top bit each, for an 11th; quads are never saved */
#define TEX_MAX     1024
#define QUAD_W(q)   ((q)->w & 127)
#define QUAD_H(q)   ((q)->h & 127)
#define QUAD_TEX(q) ((int)(q)->tex | ((q)->h & 128) << 1 | ((q)->w & 128) << 2)
static inline void quad_tex_set(Quad *q, int t)
{
    q->tex = (uint8_t)t;
    q->h = (uint8_t)((q->h & 127) | (t >> 8 & 1) << 7);
    q->w = (uint8_t)((q->w & 127) | (t >> 9 & 1) << 7);
}
/* 1.9: leaf litter and wildflowers lie on the ground with the ground showing between them: the ground's top is drawn
 * under them, and the platforms lift their top a hair (cover_lift) so the two never fight. Wire and rails cover their
 * whole block, so the top under them is left out as before */
#define IS_COVER_TEX(t) ((t) >= T_LEAF_LITTER && (t) < T_WILDFLOWERS + 4)
static inline int quad_cover(const Quad *q) { return (q->face & 7) == 2 && IS_COVER_TEX(QUAD_TEX(q)); }
/* the light a quad shows with the sky dimmed by dark (0 day .. 11 night) */
#define QUAD_LIGHT_(l, dark) ((((l) >> 4) - (dark)) > ((l) & 15) ? (((l) >> 4) - (dark)) : ((l) & 15))
#define QUAD_LIGHT(l, dark) (QUAD_LIGHT_(l, dark) > 15 ? 15 : QUAD_LIGHT_(l, dark))   /* dark < 0 (the Nether) lifts it, up to 15 */
#define QUAD_FINE 8                   /* flag in face */
/* 0.9: rails. A fine top face may turn its texture (QUAD_ROT_SHIFT: 0..3 quarter turns) and slope up one block along the
 * texture's run (z unturned, x turned once): QUAD_SLOPE, rising toward +x or +z with QUAD_UP, toward -x or -z without */
#define QUAD_ROT_SHIFT 4
#define QUAD_SLOPE 64
#define QUAD_UP    128
/* 1.2: a wall torch. A fine side face with QUAD_LEAN has its top corners moved QUAD_LEAN_Q quarter blocks out from the
 * wall, toward (QUAD_LEAN_SHIFT, 2 bits) +z, -z, +x or -x, so both of the torch's planes lean together */
#define QUAD_LEAN  16
#define QUAD_LEAN_SHIFT 5
#define QUAD_LEAN_Q 2
/* 1.9.8: a door's side, its picture turned left to right, so the handle is always at the edge away from the hinge */
#define QUAD_MIRROR 128
#define QUAD_FACE(q) ((q)->face & 7)
#define QUADS_PER_CHUNK 32
typedef struct MeshChunk {
    struct MeshChunk *next;
    uint16_t n;
    Quad q[QUADS_PER_CHUNK];
} MeshChunk;

typedef struct {
    Section   s;
    MeshChunk *mesh;
    uint16_t  quads;
    uint8_t   dirty;                  /* mesh out of date */
    uint32_t  rev;                    /* unique per remesh, for renderer caches */
    uint8_t   conn[6];                /* 0.7.5: per face, the faces reachable from it through open blocks (bit per face) */
    uint32_t  seen;                   /* 0.7.5: equals World.vis_frame when the eye can see into it */
    uint16_t  face_at[7];             /* 1.2.4: the first quad of each face (+x, -x, +y, -y, +z, -z), then of the shapes, in the
                                       * order made; the newest MeshChunk is first and every older one is full (see mesh_at) */
} SecSlot;

/* 1.8.1: creatures that went far from the player wait here, as they were, until the player comes back near; a column's
 * herd comes once (herd: the columns that had theirs, sorted). From malloc, as long as needed; saved with the world */
#define PARK_BYTES 65                 /* MOB_BYTES + MOBX_BYTES + burning 2 + breath 2 + falling 4 + world time it left 4 */
typedef struct {
    uint8_t  *rec; uint32_t n, cap;
    uint64_t *herd; uint32_t herd_n, herd_cap;
    uint64_t *away; uint32_t *away_t; uint32_t away_n, away_cap;   /* 1.8.2: columns with growing things, and the world time they
                                                                      * left the land the game runs (sorted by column) */
    int32_t  last_cx, last_cz; uint8_t last_on;                    /* 1.8.2: last tick's 3 x 3 (not saved or packed) */
    uint8_t  *over; uint32_t over_n, over_cap;                     /* 2.1: dropped items, falling blocks and block changes a bigger
                                                                      * machine had and this one has no room for, OVER_BYTES each */
    uint8_t  *ent; uint32_t ent_n, ent_cap;                        /* 1.9: chests, furnaces, signs and the rest far from the
                                                                      * player, PARK_ENT_BYTES each (see ents_tick in core/sim.c) */
} Park;
#define PARK_ENT_BYTES (16 + CHEST_N * 6 + 1 + 4)   /* 1.9: as Sim's packed form, its height's high byte, the world time it left */
#define OVER_BYTES 32                 /* 2.1: an OVER_ kind, then its bytes (sim.c, over_tick) */
enum { OVER_DROP = 1, OVER_UPDATE, OVER_FALL, OVER_KINDS };
int  park_add_over(Park *p, const uint8_t *rec);
int  park_add_ent(Park *p, const uint8_t *rec);
int  park_set_away(Park *p, uint64_t key, uint32_t t);
int  park_take_away(Park *p, uint64_t key, uint32_t *t);         /* 1 if it was away: t, and it is no longer */
void park_clear(Park *p);             /* empty, keeping its memory */
void park_free(Park *p);
void park_swap(Park *a, Park *b);
int  park_copy(Park *to, const Park *from);   /* 0 = no memory (to is left empty) */
int  park_add_bytes(Park *p, const uint8_t *rec);
int  park_add_herd(Park *p, uint64_t key);
uint32_t park_write(const Park *p, uint8_t *o);             /* 1.8.1: the save's bytes (o NULL: just the length) */
int  park_read(Park *p, const uint8_t *b, uint32_t len);    /* the bytes read; 0 = damaged or no memory */

typedef struct {
    int32_t cx, cz;
    uint8_t loaded;
    uint32_t unsaved;                 /* SEC_BIT per section: edited since last checkpoint (1.2.3: 32-bit, for all 24) */
    uint32_t serial;                  /* 0.7.3: unique per load, so renderers can tell a reused slot */
    uint32_t edits;                   /* 0.8.1: counts block changes, so the map redraws a column only when it changed */
    uint32_t lamps;                   /* 0.9.4: bit per section that may hold a light-giving block, as loaded (1.6.2: from W_SY0) */
    uint32_t deep;                    /* 1.6.5: bit per section (from W_SY0) not made yet: plain stone in the dark until you come near */
    SecSlot *sec_tab[SECS_TALL];      /* 1.2.1: held in World.slots, not inline, so the DSi can keep a window of them */
    SecSlot **sec;                    /* 1.2.3: sec_tab + SEC_BELOW, so sec[sy] for sy -SEC_BELOW..; NULL = absent (air) */
    uint16_t tint[2][17 * 17];        /* 0.9.6: grass and leaf colours (RGB555) at each corner of its blocks, x fastest */
} Column;

typedef struct { int32_t x, z; int16_t y; uint8_t level; } LightNode;   /* 1.2.2: y 16-bit */
#ifndef LIGHT_Q                       /* Studio X says it itself: older versions have no list */
#define LIGHT_Q OW_MOST(light_queue)   /* 2.0.1: from the list in limits.h */
#endif
typedef struct { LightNode n[LIGHT_Q]; uint32_t head, tail; } LightQueue;

#define MESH_OUT 12                   /* 1.9.8 */
typedef struct Save Save;
typedef struct LightJob LightJob;     /* 0.9.4: a new column's light, worked out in steps (light.c) */
typedef struct World {
    int      radius, dim;             /* dim = 2*radius+1 columns each way */
    Column  *cols;
    MeshChunk *free_chunks;
    int      chunks_total, chunks_free;
    LightQueue *q_add, *q_del;
    uint64_t seed;
    uint16_t gen;                     /* terrain version, 1..GEN_VERSION; world_reset sets 1 */
    int32_t  ccx, ccz;                /* centre column */
    int32_t  wrap_x, wrap_z;          /* 0.8.2: multiples of dim near the centre, so finding a slot needs no division */
    Save    *save;                    /* may be NULL (tests) */
    void   (*checkpoint)(void *, const Column *);   /* called before an edited column is evicted (0.7.4: with that column) */
    void    *checkpoint_ctx;
    uint32_t lost_quads, lost_light;  /* pool overflow counters */
    int32_t  part_cx, part_cz;         /* 0.8.1: the column being loaded in parts, if part_on */
    uint8_t  part_on, part_sy;
    uint8_t  gs_on; int8_t gs_sy;      /* 1.9: the section of it being made in steps, if gs_on */
    int32_t  gs_cx, gs_cz;
    GenStep  gs;
    uint8_t  one_go;                   /* 1.9: load as 1.8 did (the speed test's second run): sections whole, light as counted */
    uint8_t  lean_mesh;               /* small screens: fewer light steps, plain leaves */
    uint32_t damaged, newer;          /* saved sections that were unreadable / from a newer build */
    uint32_t vis_frame;               /* 0.7.5: stamp of the last world_cull */
    uint8_t  cull_off;                /* 0.7.5: the last world_cull could not run, so every section counts as seen */
    uint8_t  cull_keep;               /* 1.9: world_cull keeps its answer while nothing it reads has changed (world_topo, the eye) */
    const void *cull_c; uint32_t cull_serial, cull_topo; int16_t cull_sy; uint8_t cull_reach;
    LightJob *lj;                     /* 0.9.4: the light of the column being loaded in parts */
    Column  *hint;                    /* 0.9.4: the column world_column found last (a guess, checked on every use) */
    uint8_t  smooth;                  /* 0.9.7: smooth lighting (PC): faces whose corners differ are not merged */
    uint8_t  grass_steps;             /* 1.9.8: a grass block's side over grass one lower wears the top's picture */
    SecSlot *slots;                   /* 1.2.1: the sections the columns point at (for now one per section of every column) */
    int      nslots;
    /* 1.2.3: the section window. Each column holds sections win_lo to win_lo + win_n - 1 in slots; the rest are
     * absent (NULL). While worlds play 128 tall the window is all of it (0 to 7) on the PC and the DSi, the menu
     * scene's heights included; from 2.0 the DSi's window follows the player through the taller world */
    int      win_lo, win_n;
    int      y0, y1;                  /* 1.6.2: the world's lowest y and one past its highest (0 and 128 before 1.6) */
    SecPool  pool;                    /* 1.6.1: the pages packed sections are kept in */
    uint8_t  pool_short;              /* 1.6.2: a column waited for room in the pool (tried again when the centre moves) */
    /* 1.6.5: deep land on demand. With the eye set (world_set_eye), a new section of a tall world's deep ground far under
     * the eye loads as plain stone in the dark (Column.deep) and is made when the eye comes within DEEP_NEAR of it */
    int32_t  eye_y;
    uint8_t  eye_on, deep_on;         /* deep_on: a section is being made and its column's light is in steps */
    int8_t   deep_sy;
    int32_t  deep_cx, deep_cz;
    Park     park;                    /* 1.8.1: creatures waiting far away, and the columns whose herd came */
    /* 1.9.8: blocks the mesh leaves out while they are drawn moving (app/move.c); the world itself never changes for them */
    struct { int32_t x, y, z; } out[MESH_OUT];
    int      out_n;
} World;

size_t world_mem_size(int radius, int chunks);
void   world_init(World *w, void *mem, int radius, int chunks); /* mem: world_mem_size bytes */
void   world_reset(World *w, uint64_t seed, Save *save);   /* 1.6.2: its height from the save (0 to 127 without one) */
void   world_set_height(World *w, int y0, int height);   /* 1.6.2: -96 and 384 for a tall world; frees what was loaded */
void   world_set_center(World *w, int32_t cx, int32_t cz);
/* 1.6.5: where the player's eyes are, so a tall world's deep ground far below can wait to be made. Never set (tests,
 * the menu scene), every section is made as it loads */
void   world_set_eye(World *w, int32_t y);
#define SIM_DEEP  32                  /* a tick works from this far under the player up (Sim.area_y0) */
#define DEEP_NEAR 56                  /* sections reaching within this far under y are made before a tick there (DEEP_LOW): what a
                                       * tick reads (8 under SIM_DEEP) and the light that reaches it (15 more) */
#define DEEP_LOW(y) (floor_shift((y) - DEEP_NEAR, 4))
#define W_DEEP(w, cx) ((w)->gen >= 9 && W_TALL(w) && !IN_NETHER((cx) * 16))
int    world_deep_ready(const World *w, int32_t cx, int32_t cz, int32_t y);   /* column made from DEEP_LOW(y) up, and lit */
int    world_stream(World *w, int max_columns);  /* returns columns still missing */
int    world_stream_part(World *w);              /* 0.8.1: one part of a column (a section, or its light); returns columns still missing */
/* 0.9.4: loading by work units (about a microsecond of the DSi's time each), never by the clock, so it is the same on
 * every machine. A light part is a step of up to LIGHT_PART_UNITS */
#define LIGHT_PART_UNITS 3000
int    world_stream_units(World *w, int units);  /* parts until units are spent; returns columns still missing */
int    world_part_units(World *w);               /* about what the next part takes (0: nothing left to load) */
int    world_missing(const World *w);
Column *world_column(const World *w, int32_t cx, int32_t cz);
bid_t   world_get(const World *w, int32_t x, int32_t y, int32_t z);
uint8_t world_light(const World *w, int32_t x, int32_t y, int32_t z); /* sky<<4 | block */
int     world_set(World *w, int32_t x, int32_t y, int32_t z, bid_t id);
int     world_mesh_step(World *w, int max_sections); /* returns sections still dirty */
int     world_leave_out(World *w, int32_t x, int32_t y, int32_t z, int on);   /* 1.9.8: the mesh skips this block (on 1), or no
                                       * longer does; meshes are made again by the caller's own change, world_remesh or mesh_put_back.
                                       * 0: no room for one more */
void    world_remesh(World *w, int32_t x, int32_t y, int32_t z);   /* 1.9.8: the sections this block shows in are out of date */
int     world_mesh_clean(const World *w, int32_t x, int32_t y, int32_t z);   /* 1.9.8: its section's mesh is up to date */
int     mesh_put_back(World *w, int32_t x, int32_t y, int32_t z);   /* 1.9.8: a left-out block's own faces added to its section's
                                       * mesh, without making the mesh again. 0: that mesh is out of date anyway, or not loaded */
int     door_mirrored(bid_t id);      /* 1.9.8: this state of a door is drawn with QUAD_MIRROR */
uint8_t mesh_light(const World *w, uint8_t l);   /* 1.9.8: a light as the mesh keeps it (fewer levels on small screens) */
int     world_mesh_near(World *w, int max_sections); /* 0.7.5: only the 3 x 3 columns around the centre */
/* 0.7.5: which sections the eye can see into, walking out from its own section through open blocks
 * (cave culling). Render-only: the game itself never reads it. */
void    world_cull(World *w, int32_t ex, int32_t ey, int32_t ez);
extern uint32_t world_topo;           /* 1.9: goes up whenever a column comes or goes or a section's openings change */
#define WORLD_SEEN(w, s) ((w)->cull_off || (s)->seen == (w)->vis_frame)
int     world_point_seen(const World *w, int32_t x, int32_t y, int32_t z);

/* ---- terrain: a pure function of version, seed and position ---- */
/* 1.9: making a section a step at a time: start with step and lamps 0 and call gen_section_step until it returns 0;
 * lamps is then what gen_section returns */
int  gen_plan_ready(uint64_t seed, int gen, int32_t cx, int32_t cz);
int  gen_section_step(uint64_t seed, int gen, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS], GenStep *st);
int  gen_section(uint64_t seed, int gen, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS]);   /* 0.9.4: nonzero if it may hold a light-giving block */
int  gen_height(uint64_t seed, int32_t x, int32_t z);              /* version 1 ground height */
int  gen_surface(uint64_t seed, int gen, int32_t x, int32_t z);    /* ground height for that version */
int  gen_top(uint64_t seed, int gen, int32_t x, int32_t z, int *ice);   /* 1.9.8: the highest thing you'd see from above there, trees and
                                       * plants aside: the ground, the sea, or what floats on it (ice: 0 none, 1 flat, 2 snowed over or an iceberg) */
enum { BIOME_PLAINS, BIOME_FOREST, BIOME_DESERT, BIOME_SNOWY, BIOME_MOUNTAINS, BIOME_OCEAN, BIOME_COUNT };
int  gen_biome(uint64_t seed, int32_t x, int32_t z);              /* version 2 biome */
/* 0.9.5: terrain 6's Beta biomes, after the five it shares with version 2 (plains, forest, desert, mountains and ocean;
 * snowy is version 2's alone). BIOME_COUNT stays version 2's count */
enum { BIOME_RAINFOREST = BIOME_COUNT, BIOME_SWAMP, BIOME_SEASONAL_FOREST, BIOME_SAVANNA, BIOME_SHRUBLAND, BIOME_TAIGA,
       BIOME_TUNDRA, BIOME_ICE_DESERT, BIOME_RIVER, BIOME_BEACH, BIOME_ALL };
int  gen_biome_at(uint64_t seed, int gen, int32_t x, int32_t z);   /* 0.9.5: that version's biome (plains for classic) */
/* 1.7.2: terrain 10's lands, after Beta's (made only by terrain 10; their rows say which of Beta's they follow where
 * nothing of their own is set, Land.base) */
enum { LAND_MEADOW = BIOME_ALL, LAND_SUNFLOWER_PLAINS, LAND_FLOWER_FOREST, LAND_BIRCH_FOREST, LAND_TALL_BIRCH, LAND_DARK_FOREST,
       LAND_JUNGLE, LAND_SPARSE_JUNGLE, LAND_BAMBOO_JUNGLE, LAND_SAVANNA_PLATEAU, LAND_WINDSWEPT_SAVANNA,
       LAND_BADLANDS, LAND_WOODED_BADLANDS, LAND_ERODED_BADLANDS, LAND_SNOWY_TAIGA, LAND_OLD_PINE, LAND_OLD_SPRUCE,
       LAND_ICE_SPIKES, LAND_GROVE, LAND_SNOWY_SLOPES, LAND_WINDSWEPT_HILLS, LAND_GRAVELLY_HILLS, LAND_WINDSWEPT_FOREST,
       LAND_JAGGED_PEAKS, LAND_FROZEN_PEAKS, LAND_STONY_PEAKS, LAND_SNOWY_BEACH, LAND_STONY_SHORE, LAND_FROZEN_RIVER,
       LAND_MUSHROOM_FIELDS,
       LAND_GREEN_TAIGA, LAND_GIANT_TAIGA, LAND_SEASONAL, LAND_GLACIER,   /* 1.9.8: terrain 12's own */
       LAND_ALL };
/* 1.7.2: the trees a land grows (terrain 10): Beta's lands keep their own ways (MIX_BETA) */
enum { MIX_BETA, MIX_OAK, MIX_FOREST, MIX_BIRCH, MIX_TALL_BIRCH, MIX_DARK, MIX_JUNGLE, MIX_BAMBOO, MIX_ACACIA, MIX_SPRUCE,
       MIX_PINE, MIX_MIXED };
/* 1.7.1: one row for each land (land.c) */
enum { LF_SNOWY = 1, LF_DRY = 2, LF_WOLVES = 4, LF_GRASSY = 8 };   /* snow falls and still water freezes; no rain or snow;
                                                                   * wolves can spawn; grass can carry trees and plants */
typedef struct {
    const char *name;
    uint8_t flags;
    uint8_t trees;                    /* terrain 6 on: trees per 5 x 5 cell, in percent */
    int16_t grass, flowers;           /* terrain 6 on: tall grass and ferns, and flowers, per mille of grass tops */
    uint8_t rgb[2][3];                /* grass, then leaves, 0..255 (tint.c) */
    uint8_t base;                     /* 1.7.2: the Beta land whose rules it follows where it has none of its own */
    uint8_t mix;                      /* 1.7.2: its trees (MIX_*) */
} Land;
extern const Land LANDS[LAND_ALL];
const Land *land_of(int b);           /* any number: an unknown one is the Plains */
int  land_home(int b);                /* 1.9.8: the big land that terrain 12 counts this one a patch of (itself if it is one) */
const char *land_name(int b);         /* 1.9.8: that big land's name */
int  biome_snowy(int b);                                          /* 0.9.5: snow falls and still water freezes */
int  biome_dry(int b);                                            /* 0.9.5: no rain or snow */
int  biome_wolves(int b);                                         /* 0.9.5: wolves can spawn */
uint32_t gen_hash(uint64_t seed, int32_t x, int32_t y, int32_t z, uint32_t salt);   /* 0.9.5: the terrain's hash */
/* version 4 (0.6): at most one dungeon per column, a room with a spawner and up to two chests */
enum { MOB_PIG, MOB_COW, MOB_SHEEP, MOB_CHICKEN, MOB_ZOMBIE, MOB_SKELETON, MOB_CREEPER, MOB_SPIDER,
       MOB_SQUID, MOB_WOLF, MOB_SLIME,                /* 0.6.1: squid, wolves, slimes */
       MOB_GHAST, MOB_PIGMAN,                         /* 0.7: the Ashlands' creatures; 1.9.8: the Ghost and the Revenant Raider (saved by number, so the old names stay in the code) */
       MOB_BOAT, MOB_MINECART,                        /* 0.9: vehicles, kept with the creatures; they never spawn */
       MOB_STAG,                                      /* 1.7.6: the Mossback Stag of the mushroom islands */
       MOB_VAMPIRE,                                   /* 1.8.3: in place of the Creeper, which no longer comes */
       MOB_BAT, MOB_FROST,                            /* 1.8.4: bats out of the caves at dusk; the Frost Construct you build */
       MOB_KINDS };
#define IS_VEHICLE(k) ((k) == MOB_BOAT || (k) == MOB_MINECART)
/* 0.7: the Nether is part of the same world, far out along x, so it shares the save, the streaming and the rules.
 * A block there stands for 8 in the overworld. The overworld ends before it (it is too far to walk anyway). */
#define NETHER_X0  262144             /* blocks from this x on are the Nether */
#define NETHER_MID 393216             /* the overworld's x = 0 comes out here */
#define IN_NETHER(x) ((x) >= NETHER_X0)
#define NETHER_LAVA 31                /* its lava sea */
typedef struct { int32_t x, y, z; int hx, hz; int kind; int nchest; int32_t chest[2][3];   /* x, y, z: the spawner */
                 int style, turn, land; int32_t b[6]; uint8_t loot[2]; } Dungeon;   /* 1.9.8: terrain 12's six kinds (DUN_*): which way
                                       * it lies, its corners (x, y, z twice; b[1] is the floor's own blocks) and its chests' LOOT_ */
enum { DUN_ROOM, DUN_FLOODED, DUN_FALLEN, DUN_LIBRARY, DUN_CELL, DUN_DOUBLE, DUN_STYLES };
int  gen_dungeon(uint64_t seed, int gen, int32_t cx, int32_t cz, Dungeon *d);   /* 0 = none in this column */
/* 1.9.9: the tutorial island (core/island.c): a world whose seed is ISLAND_SEED is that island, on any machine */
#define ISLAND_SEED    0x4F73746965573031ull
#define ISLAND_MID     8              /* its middle block on x and on z */
#define ISLAND_EDGE    72             /* how far from it you can go: 16 past the land's own square */
#define ISLAND_MORNING 1000           /* the time a new map starts at */
#define EDGE_KIND_ISLAND 2            /* Sim.limited there */
int  gen_island(uint64_t seed);
int  gen_island_section(int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS]);
int  gen_island_cage(int32_t cx, int32_t cz, Dungeon *d);
int  gen_island_names(int i, const char **name);
int  gen_dungeon_chest(uint64_t seed, int gen, int32_t x, int32_t y, int32_t z); /* a dungeon put a chest here */
/* 1.8.4: terrain 11's igloos: in open snowy land, about one column in 24, on level ground; half have a cellar down a
 * ladder under a trapdoor, with a chest and an empty cage. x, y, z: the middle of the floor inside */
typedef struct { int32_t x, y, z; int cellar, state; } Igloo;   /* state: 1.9.8, terrain 12: 0 as ever, 1 worn, 2 snowed in */
/* 1.9.8: terrain 12's small places (core/place.c): at most one a column and whole inside it. y: the first layer over the
 * ground; y0 to y1: every height it may reach */
typedef struct { int32_t x, y, z, chest[3]; int16_t y0, y1; uint32_t r; const void *look; uint8_t kind, turn, w, d, age, land, loot; } Place;
enum { LOOT_NONE, LOOT_HOME, LOOT_WATCH, LOOT_WATER, LOOT_WELL, LOOT_ICE, LOOT_DUN0, LOOT_DUN1, LOOT_DUN2, LOOT_DUN3, LOOT_BOOKS, LOOT_KINDS };
int  gen_place(uint64_t seed, int gen, int32_t cx, int32_t cz, Place *p);
int  gen_place_clears(uint64_t seed, int gen, int32_t X, int32_t Z, int reach);
int  place_put(const Place *p, int32_t ox, int oy, int32_t oz, bid_t out[SEC_CELLS]);
int  gen_loot_at(uint64_t seed, int gen, int32_t x, int32_t y, int32_t z);   /* 1.9.8: which LOOT_ a chest the land put here holds, 0 if it didn't */
int  gen_igloo(uint64_t seed, int gen, int32_t cx, int32_t cz, Igloo *g);
int  gen_igloo_chest(uint64_t seed, int gen, int32_t x, int32_t y, int32_t z);   /* an igloo's cellar chest is here */
/* 0.9: a big oak, as terrain 5 grows them and 1 oak sapling in 10 does. r picks the shape. Logs stand at 1..trunk above
 * the ground; each leaf cluster has a centre (x, y, z from the ground under the trunk) with a log in it; the first is the
 * trunk's top, the rest end branches that rise 2 blocks from the trunk. Every leaf is within 4 of a log (no withering),
 * and nothing reaches past 5 sideways */
typedef struct { int8_t trunk, n; int8_t c[5][3]; } BigOak;
#define BIG_OAK_REACH 5
void big_oak_shape(uint32_t r, BigOak *o);
int  big_oak_branch(const BigOak *o, int i, int s, int *x, int *y, int *z);   /* step s (from 1) of branch i: 0 past its end */
int  big_oak_leaf(int dx, int dy, int dz);                                   /* is this cell, from a cluster centre, leaves? */

/* ---- light ---- */
void light_column(World *w, Column *c);            /* the whole column's light in one go (0.9.4: light_begin, then steps) */
void light_column_once(World *w, Column *c);       /* 0.9.4: 0.9.3's one-go pass, for the tests to check against */
/* 0.9.4: a new column's light in steps of work units (about a microsecond of the DSi's time each). The column stays
 * unloaded until its last step, which crosses the borders in one go (about LIGHT_BORDER_UNITS) and loads it */
#define LIGHT_FRESH 0x40000000                     /* in lamps: the column's light is not set yet (a new column); 1.6.2: past the sections' bits */
#define LIGHT_ALL   0xFFFFFF                       /* every section: a bit for each of the column's sections, from its lowest */
#define LIGHT_BORDER_UNITS 2500
int    light_begin(World *w, Column *c, int lamps); /* lamps: sections to look for lamps in; returns units used */
int    light_step(World *w, int units);             /* returns units left over (below 0 when a step ran over) */
int    light_busy(const World *w);
int    light_next_units(const World *w);           /* the least the next step needs (the borders take theirs whole) */
void   light_cancel(World *w);
size_t light_job_size(void);
void light_block_changed(World *w, int32_t x, int32_t y, int32_t z);

/* ---- meshing ---- */
void mesh_section(World *w, Column *c, int sy);
void section_connect(SecSlot *s);     /* 0.7.5: fills conn[] from the blocks */
int  section_reach(const SecSlot *s, int cell);   /* 0.7.5: faces the open region holding cell touches */
int  column_reach(const Column *c, int sy, int cell);   /* 0.8.2: the same, remembering the last region */
void mesh_free(World *w, SecSlot *s);
/* expands a quad into 4 corners and texture coords, both in quarter blocks (section-local) */
void quad_corners(const Quad *q, uint8_t pos[4][3], uint8_t uv[4][2]);
/* one face f of a box (sixteenths), its corners and dots of the picture as quad_corners has them */
void box_face(int f, const int lo[3], const int hi[3], int mirror, int pos[4][3], uint8_t uv[4][2]);
/* 2.0: chests. A chest is CHEST_LID high to its lid's lower edge and 14 in all, in sixteenths; beside its other half
 * (join, CHEST_PAIR_*) it reaches the cell's edge, so the two are one long chest. Its mesh quads are whole-cell fine
 * quads with a chest's picture, their exact place in the upper bits of face: IS_CHEST_TEX quads go through
 * chest_corners, not quad_corners */
#define CHEST_LID 10
#define IS_CHEST_TEX(t) ((unsigned)(t) - T_CHEST_FRONT < 3u)
void chest_box(int join, uint8_t b[6]);
int  chest_part(int f, const int lo[3], const int hi[3], int join, int part, int pos[4][3], uint8_t uv[4][2]);   /* part 0 or 1 of face f of
                                           * a box of a chest (it, its lid, its rim); 0: there is no such part */
int  chest_latch(int f, int front, int join, int pos[4][3], uint8_t uv[4][2]);   /* face f of the latch (half of one on each half); 0: none */
void chest_corners(const Quad *q, uint16_t pos[4][3], uint8_t uv[4][2]);         /* sixteenths from the section's corner, and dots */
/* 0.9.7: smooth lighting (World.smooth). Each corner of a whole block's face takes the light of the open cells
 * around it in front of the face, and a soft shadow (ao 0..3) from the solid ones: l holds the light (sky << 4 |
 * block) of n open cells. Corners in quad_corners' order. 0: draw the quad flat (a shape, a liquid, a lamp) */
typedef struct { uint8_t l[4]; uint8_t n, ao; } SmoothCorner;
int  quad_smooth(const World *w, const Column *c, int sy, const Quad *q, SmoothCorner out[4]);
/* 0.9.6: biome colours for grass tops, tall grass, ferns and leaves (tint.c). tint_column fills c->tint when the
 * column loads; tint_corners gives a quad's colour at each of its corners (pos from quad_corners), to multiply
 * with its light, or 0 if its texture takes none. tint_kind: 0 none, 1 grass (grass top, tall grass, fern), 2 leaves
 * (oak only), which are c->tint[kind - 1][z * TINT_N + x] */
#define TINT_N 17
void tint_column(const World *w, Column *c);
int  tint_kind(int tex);
int  tint_corners(const Column *c, int tex, const uint8_t pos[4][3], uint16_t out[4]);
uint16_t tint_plain(int tex);        /* a held or dropped block's colour (RGB555): one for grass, one for leaves */
/* integer frustum test for a section; rel = section centre minus eye, fx */
int  view_visible(fx32 rx, fx32 ry, fx32 rz, uint16_t yaw, int16_t pitch, fx32 tan_x, fx32 tan_y);
/* 0.7.6: does any part of a quad lie within reach blocks of the eye? rel = section corner minus eye, fx.
 * The DSi draws a round view with this, so far corners of the loaded square cost no faces */
int  quad_within(const Quad *q, fx32 rx, fx32 ry, fx32 rz, int reach);
/* 0.7.6: the same frustum test, set up once a frame and used per quad. The DSi sent about twice as many
 * quads as it kept on screen; testing each one first halves what goes down the hardware's command queue */
typedef struct { fx32 sy, cy, sp, cp, tx, ty; } Frustum;
void view_set(Frustum *v, uint16_t yaw, int16_t pitch, fx32 tan_x, fx32 tan_y);
int  view_in(const Frustum *v, fx32 rx, fx32 ry, fx32 rz, fx32 R);
int  view_holds(const Frustum *v, fx32 rx, fx32 ry, fx32 rz, fx32 R);   /* 1.9: all of the ball is in view */
int  quad_in_view(const Frustum *v, const Quad *q, fx32 rx, fx32 ry, fx32 rz);   /* rel = section corner minus eye */
/* 1.2.4: quad_in_view's answer, quicker for many quads of one section. The view's depth, side and up are linear, so a
 * quad's are its section corner's plus a table entry for each axis: no multiplying per quad but two. Where that sum is
 * within QV_EPS of the edge (well over its rounding), quad_in_view itself decides, so the answer is always the same */
#define QV_STEPS 131                  /* offsets of 512 (an eighth of a block): a fine quad's 2x + 1, a block's 8x + 4 */
#define QV_EPS 512
typedef struct { const Frustum *v; int32_t t[3][3][QV_STEPS]; } QuadView;   /* [depth, side, up][x, y, z][step] */
typedef struct { fx32 rx, ry, rz, d, s, u; } QuadBase;                          /* a section corner, minus the eye */
void quad_view_set(QuadView *qv, const Frustum *v);
void quad_base_set(const QuadView *qv, QuadBase *b, fx32 rx, fx32 ry, fx32 rz);
int  quad_view_in(const QuadView *qv, const QuadBase *b, const Quad *q);
#define DS_REACH(w) ((w)->dim >= 7 ? 32 : 24)   /* DSi view, blocks: Far loads 3 columns out, Near 2 */
/* 1.2.4: the DSi's Auto view: drawn out to 24 to 32 blocks (with Far's columns loaded), whatever holds 30 frames a second.
 * Two frames in a row slower than that take it 2 blocks in; 3 seconds with none take it 1 block out. Drawing only */
#define VIEW_AUTO_MIN 24
#define VIEW_AUTO_MAX 32
#define VIEW_AUTO_SLOW_MS 34          /* a frame longer than two of the screen's 60 a second */
#define VIEW_AUTO_CALM 90             /* frames without one before it reaches further */
typedef struct { int reach, over, calm; } ViewAuto;
void view_auto_init(ViewAuto *a);
int  view_auto_step(ViewAuto *a, int frame_ms);  /* returns the reach for the next frame */

/* ---- player ---- */
typedef struct {
    fx32 x, y, z;                     /* feet centre */
    fx32 vx, vy, vz;
    uint16_t yaw;                     /* 0 looks +z, turning right decreases */
    int16_t  pitch;                   /* positive looks up, clamped near +/-90 deg */
    uint8_t  on_ground, in_water, flying;
} Player;
typedef struct { int8_t fwd, strafe; uint8_t jump, down, sprint; } TickInput;   /* 0.9.4: sprint (the player only) */
#define EYE_H 6636                    /* 1.62 blocks */
#define PITCH_MAX 16000
int  player_tick(World *w, Player *p, const TickInput *in);   /* 0.9.4: 1 x, 2 z: a wall stopped the move (or, sneaking, an edge) */
/* the same movement for a creature: its own box (half width, height) and walking speed */
void body_move(World *w, Player *p, const TickInput *in, fx32 half_w, fx32 height, fx32 speed);
int  player_box_free(const World *w, fx32 x, fx32 y, fx32 z);   /* 0.9.3: the player's box there touches no block */
int  body_box_free(const World *w, fx32 x, fx32 y, fx32 z, fx32 half_w, fx32 height);   /* 1.9.8: and a box of any size */
int body_push(World *w, Player *p, fx32 half_w, fx32 height, fx32 dx, fx32 dy, fx32 dz);
void body_shove(const World *w, Player *p, fx32 half_w, fx32 height, int32_t x, int32_t y, int32_t z, int dx, int dy, int dz);   /* 1.9.8 */
extern int body_through_lily;   /* 1.5: set while a boat moves */
extern int player_slowed;       /* 1.8.3: set while the player moves, from Sim.fx_slow */
extern int powder_floor;        /* 1.7.6: powder snow under this height holds the body up (leather boots); set while the player moves */   /* 0.9: a vehicle's move; 1 x 2 z 4 y stopped */
int player_in_web(World *w, const Player *p);   /* 0.7.3: touching a cobweb */
int player_on_ladder(const World *w, const Player *p);   /* 0.8: feet in a ladder's cell */
typedef struct { int hit; int32_t x, y, z; int32_t px, py, pz; fx32 hy; } RayHit;   /* hy: height where the ray hit */
RayHit player_raycast(const World *w, const Player *p);
RayHit player_raycast_liquid(const World *w, const Player *p);   /* also stops at water and lava */
int  player_overlaps_block(const Player *p, int32_t x, int32_t y, int32_t z);

/* ---- items (core/items.c) ----
 * Item ids below B_COUNT are the item form of that block; plain items start at 1024 (1.4: 512, before that 256), so up
 * to 1,024 blocks fit (383 now). It can move again: only replays hold the numbers, and they check I_END.
 * Ids live only in memory: files store item names, like blocks. */
typedef uint16_t item_t;
enum {
    I_STICK = 1024, I_COAL, I_CHARCOAL, I_IRON_INGOT, I_APPLE,
    I_WOOD_PICK, I_WOOD_SAW, I_WOOD_SHOVEL, I_WOOD_SWORD,
    I_COPPER_PICK, I_COPPER_SAW, I_COPPER_SHOVEL, I_COPPER_SWORD,
    I_IRON_PICK, I_IRON_SAW, I_IRON_SHOVEL, I_IRON_SWORD,
    I_GOLD_INGOT, I_DIAMOND, I_BUCKET, I_WATER_BUCKET, I_LAVA_BUCKET,   /* 0.5 */
    I_TUNGSTEN_PICK, I_TUNGSTEN_SAW, I_TUNGSTEN_SHOVEL, I_TUNGSTEN_SWORD,
    I_DIAMOND_PICK, I_DIAMOND_SAW, I_DIAMOND_SHOVEL, I_DIAMOND_SWORD,
    I_PORKCHOP, I_COOKED_PORKCHOP, I_LEATHER, I_FEATHER, I_STRING, I_BONE,   /* 0.6 */
    I_ARROW, I_FLARE, I_BOW, I_FLINT,
    I_SHEARS, I_EGG, I_MILK_BUCKET, I_SADDLE, I_SLIMEBALL, I_INK_SAC,   /* 0.6.1 */
    I_REDSTONE, I_FLINT_STEEL, I_GLOWSTONE_DUST,                        /* 0.7 */
    I_PAPER, I_SUGAR, I_BOWL, I_MUSHROOM_STEW, I_CLAY_BALL, I_BRICK, I_LAPIS, I_SNOWBALL,   /* 0.7.1 */
    I_LEATHER_HELMET, I_LEATHER_CHEST, I_LEATHER_LEGS, I_LEATHER_BOOTS,   /* 1.9.8: clothes; then armor: 5 materials, 4 pieces each, in this order */
    I_WOOD_HELMET, I_WOOD_CHEST, I_WOOD_LEGS, I_WOOD_BOOTS,
    I_COPPER_HELMET, I_COPPER_CHEST, I_COPPER_LEGS, I_COPPER_BOOTS,
    I_IRON_HELMET, I_IRON_CHEST, I_IRON_LEGS, I_IRON_BOOTS,
    I_TUNGSTEN_HELMET, I_TUNGSTEN_CHEST, I_TUNGSTEN_LEGS, I_TUNGSTEN_BOOTS,
    I_DIAMOND_HELMET, I_DIAMOND_CHEST, I_DIAMOND_LEGS, I_DIAMOND_BOOTS,
    I_GOLD_CROWN,                                                       /* 1.9.8: guards as little as a wooden helmet; Raiders respect it from 4.0 */
    I_SEEDS, I_WHEAT, I_BREAD, I_BOOK, I_FISHING_ROD, I_RAW_FISH, I_COOKED_FISH, I_GOLDEN_APPLE,
    I_COMPASS, I_CLOCK, I_MAP,
    I_ROSE_RED, I_CACTUS_GREEN, I_PURPLE_DYE, I_CYAN_DYE, I_LIGHT_GRAY_DYE, I_GRAY_DYE, I_PINK_DYE,   /* dyes */
    I_LIME_DYE, I_DANDELION_YELLOW, I_LIGHT_BLUE_DYE, I_MAGENTA_DYE, I_ORANGE_DYE, I_BONE_MEAL,
    I_COCOA_BEANS,                                                      /* 0.8.1: Beta's brown dye, found in dungeon chests */
    I_COOKIE, I_BOAT, I_MINECART, I_STORAGE_MINECART, I_POWERED_MINECART, I_DISC_13, I_DISC_CAT,   /* 0.9 */
    I_RAW_IRON, I_RAW_GOLD, I_RAW_COPPER, I_COPPER_INGOT, I_EMERALD, I_NITRE, I_AMETHYST_SHARD, I_SPYGLASS,   /* 1.3 */
    I_BIRCH_BOAT, I_SPRUCE_BOAT, I_JUNGLE_BOAT, I_ACACIA_BOAT, I_DARK_OAK_BOAT,   /* 1.5: a boat of each wood (oak's is I_BOAT), */
    I_OAK_CHEST_BOAT, I_BIRCH_CHEST_BOAT, I_SPRUCE_CHEST_BOAT, I_JUNGLE_CHEST_BOAT, I_ACACIA_CHEST_BOAT, I_DARK_OAK_CHEST_BOAT,   /* and with a chest */
    I_SWEET_BERRIES,                                                    /* 1.7.4 */
    I_VENISON, I_COOKED_VENISON, I_POWDER_SNOW_BUCKET,                  /* 1.7.6 */
    I_FANG, I_GOLD_NUGGET, I_SPOILED_MEAT,                              /* 1.8.3: the Vampire's, and a zombie's */
    I_RUBY, I_RAW_TUNGSTEN, I_TUNGSTEN_INGOT,                           /* 1.9.8 */
    I_ECTOPLASM,                                                        /* 1.9.8: a Ghost's, for potions in 6.0 */
    I_END
};
enum { TOOL_NONE, TOOL_PICK, TOOL_SAW, TOOL_SHOVEL, TOOL_SWORD, TOOL_BOW, TOOL_SHEARS, TOOL_ARMOR };   /* 0.7.1: armor (tier = its slot, speed = its material: 0 leather, 1 wood .. 5 diamond) */
enum { TIER_WOOD = 1, TIER_COPPER, TIER_IRON, TIER_TUNGSTEN, TIER_DIAMOND };   /* 1.9.8 */
#define ARMOR_N 4                     /* helmet, chestplate, leggings, boots */
#define SLOT_ARMOR 40                 /* screen slots 40..43: what the player wears */
typedef struct {
    const char *name, *id_name;
    uint8_t stack;        /* most in one slot */
    uint8_t tool, tier;   /* TOOL_*, TIER_* */
    uint8_t speed;        /* digging speed with the right block, hand = 1 */
    uint16_t uses;        /* 0 = never wears out */
    uint8_t food;         /* points of food it gives when eaten, of 100 (before 1.9.8: half drumsticks, of 20) */
    uint8_t burn_pad;
    uint16_t burn;        /* furnace fuel, ticks */
    item_t smelt;         /* what a furnace makes of it, 0 = nothing */
    item_t left;          /* what stays in the slot after it is used up (an empty bucket), 0 = nothing */
} ItemInfo;
const ItemInfo *item_info(item_t it);             /* NULL for ids that are not items */
int  item_from_name(const char *name);            /* -1 if unknown */
int  block_from_name(const char *name);           /* 1.9.8: 0 if no block has it. Safe before anything else is set up */
const char *item_id_name(item_t it);
int  dye_color(item_t it);                        /* 0.8: the wool colour (0..15) a dye gives, -1 if not a dye */
int  item_icon_tex(item_t it);                    /* block texture for block items, else -1 */
void item_icon(item_t it, uint16_t out[256]);     /* 16x16 icon for plain items */
void item_armor_icon(item_t it, int stage, uint16_t out[256]);   /* 1.9.8: armor, copper by how worn it is */
void armor_rgb(item_t it, int stage, uint8_t rgb[3]);
void item_stub_icon(item_t it, uint16_t out[256]);   /* 1.6.4: the same item worn out */
/* 1.6.4: a tool or armour worn all the way: it stays, and works as a bare hand (or protects nothing) until repaired */
#define SLOT_WORN(k) ((k)->count && item_info((k)->item) && item_info((k)->item)->uses && (k)->used >= item_info((k)->item)->uses)

/* a stack of items; used = wear on a tool */
typedef struct { item_t item; uint8_t count, pad; uint16_t used; } Slot;
int copper_stage(const Slot *k);      /* 1.9.8: how green a piece of copper armor has turned, 0..3 */
#define INV_N    36                   /* slots 0..8 are the hotbar */
#define HOTBAR_N 9
typedef struct { Slot s[INV_N]; uint8_t sel; } Inventory;
/* adds into a slot array, filling matching stacks first; returns how many did not fit */
int  slots_add(Slot *s, int n, item_t it, int count);
int  inv_count(const Inventory *inv, item_t it);
void inv_take(Inventory *inv, item_t it, int count);

#define RECIPE_IN 4                   /* 0.7: four kinds of input (the piston) */
typedef struct { item_t out; uint8_t nout; uint8_t table; item_t in[RECIPE_IN]; uint8_t n[RECIPE_IN]; } Recipe;   /* table: 0 by hand, 1 a crafting table, 2 a stonecutter (1.4.1) */
extern NUM_TABLE Recipe RECIPES[];
extern const int RECIPE_N;
int  can_craft(const Inventory *inv, int recipe);
/* 0.7.3: what a recipe counts and takes. Planks of any wood do, unless the recipe makes something of one wood (a slab, stairs) */
int  craft_count(const Inventory *inv, int recipe, int input);
void craft_take(Inventory *inv, int recipe);
/* 1.6.4: repairs. A craft of RECIPE_N + n repairs slot n (INV_N and up: the armour worn), at a crafting table */
int  repair_info(item_t it, item_t *mat);           /* how many of *mat a full repair costs, 0: not repaired */
int  repair_count(const Inventory *inv, item_t mat);
void repair_take(Inventory *inv, item_t mat, int n);
extern const item_t CREATIVE_ITEMS[];             /* what creative mode offers, ends with 0 */

/* chests and furnaces: block entities, kept for the whole world in the simulation */
enum { ENT_NONE, ENT_CHEST, ENT_FURNACE, ENT_SIGN,      /* 0.8: a sign keeps its text in its slots (see SIGN_*) */
       ENT_CART,                                         /* 0.9: a storage minecart's 27 slots */
       ENT_NOTE, ENT_JUKEBOX, ENT_DISPENSER,             /* 0.9: a note block's pitch in burn; a jukebox's disc in slot 0; 9 slots */
       ENT_PAINTING,
       ENT_GRAVE, ENT_GRAVE2 };                          /* 1.8.4: a grave's two records, at the same cell: the pockets' first 27,
                                                         * then the last 9 and the 4 worn pieces, each back where it was */                                   /* 0.9.7: a painting's kind in burn, at its lower left cell (see PAINT_*) */
/* 0.9: a storage minecart's 27 slots live in an ENT_CART record, keyed off the map: x is the cart's id, y CART_ENT_Y, z CART_ENT_Z */
#define CART_ENT_Y 255
#define CART_ENT_Z (-2147483647 - 1)
/* 0.8.3: was 64 (Beta has no cap). A new one takes the first free entry, so runs with fewer than 64 keep their digest.
 * Each entry is 180 bytes, so 1024 cost about 180 KB per Sim (see the DSi memory note in the guide) */
#define ENT_MAX OW_MOST(ents)
#define CHEST_N 27
enum { FURN_IN, FURN_FUEL, FURN_OUT };
#define DISPENSER_N 9                                    /* 0.9 */
/* a sign: 4 lines of 15 letters, three to a slot (count, then used's low and high bytes); burn is the cursor */
#define SIGN_LINES 4
#define SIGN_COLS  15
#define SIGN_CHARS (SIGN_LINES * SIGN_COLS)
typedef struct {
    int32_t x, z;
    int16_t y;                        /* 1.2.2: was 8-bit; room for heights below 0 and above 255 */
    uint8_t kind;
    uint16_t burn, burn_max, cook;    /* furnace: fuel left, fuel at start, smelt progress */
    Slot s[CHEST_N];
} BlockEnt;
/* 1.9.9: the island's signs hold a number ("#07"), and what they say comes from the app, which knows the buttons in use.
 * -1: an ordinary sign. No app: the number shows */
int  sign_numbered(const BlockEnt *e);
void sign_number(BlockEnt *e, int n);
extern void (*sign_words)(int n, char out[SIGN_LINES][SIGN_COLS + 1]);
int  sign_char(const BlockEnt *e, int i);         /* 0.8: a sign's letter at i (0..SIGN_CHARS-1), a space if none */
/* 0.9.7: large chests. Two chests side by side are one chest of 54 slots, as in Beta 1.7.3; the half further west or
 * north is the top. Where the other half of the chest at x, y, z is (0 none: also not a chest) */
enum { CHEST_PAIR_NONE, CHEST_PAIR_WEST, CHEST_PAIR_EAST, CHEST_PAIR_NORTH, CHEST_PAIR_SOUTH };
int  chest_pair(const World *w, int32_t x, int32_t y, int32_t z);
int  block_top16(bid_t id);          /* 2.0: how high a solid block's top is, in sixteenths (16 a whole block, 0 not solid) */
int  sign_line(const BlockEnt *e, int line, char out[SIGN_COLS + 1]);   /* one line's text (out may be NULL); returns its length */
/* a sign block's facing (0 south, 1 north, 2 east, 3 west: the way its front looks), -1 if id is not a sign;
 * *wall (may be NULL) says whether it hangs on a wall or stands on a post */
int  sign_facing(bid_t id, int *wall);
/* 0.9.7: standing signs turn 16 ways, as in Beta (0 south, 4 west, 8 north, 12 east); a wall sign gives its facing's
 * number. -1 if id is not a sign. The way the front looks: x -sin, z cos of rot * 22.5 degrees */
int  sign_rot16(bid_t id);
/* 0.9.7: past Beta, a dye colours a sign's writing and glowstone dust makes it glow. Kept in the entry's cook (signs
 * used none before, so old signs read as the old dark writing, not glowing): the low 5 bits 0, or 1 + the dye's
 * colour (0 white .. 15 black, as WOOL_RGB); SIGN_GLOW. */
#define SIGN_GLOW 32
uint16_t sign_ink(const BlockEnt *e);             /* the writing's colour, RGB555 */
int  sign_glows(const BlockEnt *e);
/* 0.9.7: paintings, as in Beta: 26 pictures of 1x1 to 4x4 blocks, all our own. Kinds 0..PAINT_OLD-1 are the 0.8
 * pictures, a block each, drawn by the mesh (painting[art=0..3]); the rest hang as an ENT_PAINTING entry (kind in
 * burn) at the picture's lower left cell, as seen from the front, over cells of painting[art=4..19] (4 + the cell's
 * place: across + 4 * up), which have no boxes: the renderer draws the picture as one quad */
#define PAINT_KINDS 26
#define PAINT_OLD 4
extern const uint8_t PAINT_W[PAINT_KINDS], PAINT_H[PAINT_KINDS];   /* in blocks */
const char *painting_title(int kind);
uint16_t paint_px(int kind, int x, int y);        /* x 0..16 w - 1, y 0..16 h - 1 from the top; RGB555, bit 15 set */
/* an ENT_PAINTING entry's picture: corners (1/4096 blocks, the world's) top left, top right, bottom right, bottom
 * left, lift in front of the wall; *kind; mid: the cell its light is read from. 0 if its cells are not there */
int  painting_quad(const World *w, const BlockEnt *e, fx32 lift, fx32 q[4][3], int *kind, int32_t mid[3]);
#define DAY_TICKS  24000
int  sky_dark(uint32_t time);                     /* 0 at day .. 11 at night */
int  bed_time(uint32_t time);                     /* 0.8: late enough in the evening to sleep */
int  fence_joins(bid_t id);                       /* 0.8: a fence beside this block runs a rail to it */
int  shape_joins(int shape, bid_t id, int side);  /* 1.4: a fence, wall or bars (shape) joins block id on side 0 +x, 1 -x, 2 +z, 3 -z */
bid_t slab_double(bid_t slab);
int  stairs_shaped(int shape);                    /* 1.4.1: a stairs shape (any facing, either way up) */
int  stairs_boxes(bid_t id, const bid_t nb[4], uint8_t out[3][6]);   /* 1.4.1: its boxes as the stairs beside it (+x, -x, +z, -z) turn it */                    /* 1.4: the full block two of these slabs make, B_AIR if none */
int  gate_spans_x(bid_t id);                      /* 1.4: a fence gate state runs along x (faces north or south) */
/* 0.9: note blocks and jukeboxes (core/music.c); 0.9.1: what they play is heard (app/sound.c) and still shows */
#define NOTE_PITCHES 25
enum { INSTR_HARP, INSTR_BASS_DRUM, INSTR_SNARE, INSTR_CLICKS, INSTR_BASS };
int  note_instrument(const World *w, int32_t x, int32_t y, int32_t z);   /* from the block under the note block */
const char *note_instrument_name(int instr);
const char *note_name(int pitch);                 /* "F#" for 0 .. "F#" again for 24 */
const char *disc_title(item_t it);                /* "Disc Dusk", or NULL if it is not a disc */

/* ---- simulation (core/sim.c): one 50 ms tick; the only code that changes game state ----
 * Everything a tick needs comes in through SimIn, so a recording of the SimIn stream
 * plus the start state replays the game exactly, on any platform and any view radius. */
enum { SIM_BREAK = 1, SIM_PLACE = 2, SIM_FLY = 4, SIM_PAUSED = 8,   /* PAUSED: menus only, the world does not move */
       SIM_SPRINT = 16,                /* 0.9.4 (held): the player wants to sprint (the Sim says whether they can) */
       SIM_AUTOJUMP = 32 };            /* 0.9.4 (held): auto-jump is on: walking into a one-block rise jumps */
/* screen actions, one per tick. Slots: 0..35 the inventory, SLOT_C + i the open chest or furnace */
enum { OP_NONE, OP_MOVE, OP_MOVE1, OP_HALF, OP_EAT, OP_PICK, OP_CLOSE, OP_DROP, OP_TEXT,   /* 0.8: OP_TEXT types a into the open sign (8 rubs out, 10 next line) */
       OP_DIFFICULTY,                /* 0.9.7: the world's difficulty becomes a (DIFF_*), from the pause menu */
       OP_SORT, OP_MATCH,              /* 0.9.7: sort the open chest; move every stack whose item the chest already holds into it */
       OP_RULE };                      /* 1.8.3: World settings: rule a (RULE_*) becomes b (0 off, 1 on), from the pause menu */
#define SLOT_C 64
typedef struct {
    int8_t   fwd, strafe;
    uint8_t  jump, down;
    uint8_t  held;                    /* SIM_* buttons held now */
    uint8_t  press;                   /* SIM_* buttons that went down since the previous tick */
    uint8_t  sel;                     /* hotbar slot */
    uint16_t craft;                   /* recipe index + 1, 0 = none (1.4.1: 16 bits, there are more than 255) */
    uint16_t yaw;
    int16_t  pitch;
    uint8_t  op, a, b, pad;           /* OP_*: MOVE a to b, PICK item a | b << 8 (creative) */
} SimIn;
#define SIMIN_BYTES 16
enum { SIM_EV_BROKE = 1, SIM_EV_PLACED = 2, SIM_EV_NO_ITEM = 4, SIM_EV_FLY_ON = 8, SIM_EV_FLY_OFF = 16,
       SIM_EV_CRAFTED = 32, SIM_EV_CRAFT_FAIL = 64, SIM_EV_STALL = 128,
       SIM_EV_OPEN_TABLE = 256, SIM_EV_OPEN_CHEST = 512, SIM_EV_OPEN_FURNACE = 1024,
       SIM_EV_HURT = 2048, SIM_EV_DIED = 4096, SIM_EV_ATE = 8192, SIM_EV_FULL = 16384,
       SIM_EV_TOOL_BROKE = 32768, SIM_EV_PICKED = 65536, SIM_EV_DOOR = 131072, SIM_EV_BUCKET = 262144,
       SIM_EV_HIT = 524288, SIM_EV_SHOT = 1048576, SIM_EV_BOOM = 2097152,   /* 0.6: hit a creature, fired a bow, an explosion */
       SIM_EV_TAMED = 4194304, SIM_EV_RIDE = 8388608,                       /* 0.6.1: tamed a wolf, got on a pig */
       SIM_EV_CLICK = 16777216, SIM_EV_PORTAL = 33554432, SIM_EV_LIT = 67108864,
       SIM_EV_SLEPT = 134217728, SIM_EV_NO_SLEEP = 268435456,              /* 0.8: slept the night through, could not sleep */
       SIM_EV_OPEN_SIGN = 536870912, SIM_EV_CAUGHT = 1073741824 };
#define SIM_EV_EDGE 0x80000000u                       /* 1.2.3: held at the edge of the world */           /* opened a sign to write on, caught a fish */   /* 0.7: a lever or button, went through a portal, lit a portal */
/* 1.8.3: World settings: on the New World screen and in the pause menu, one byte each in the world's record */
enum { RULE_MONSTERS, RULE_KEEP, RULE_AMBUSH, RULE_GRIEF, RULE_HUNGER, RULE_FIRE, RULE_WEATHER, RULE_N };
extern const uint8_t RULE_START[RULE_N];          /* 1, 0, 1, 1, 1, 1, 1: as the game always was */
enum { SAY_NONE, SAY_SPAWN_SET, SAY_SPAWN_RISK, SAY_FIRE_OUT, SAY_SLEEP_SAFE, SAY_SLEEP_RISK, SAY_AMBUSH,   /* 1.8.2 */
       SAY_GRAVE_BACK, SAY_GRAVE_FULL, SAY_FROST, SAY_GRAVE_MADE };   /* 1.8.4: everything back from a grave, or not all of it; a Frost Construct made */
#define SLEEP_TICKS 100                               /* 1.8.2: 5 seconds asleep, then morning (1.9.8: the night races past in them) */
enum { OPEN_NONE, OPEN_TABLE, OPEN_CHEST, OPEN_FURNACE, OPEN_SIGN, OPEN_DISPENSER, OPEN_STONECUTTER };   /* 1.4.1: a stonecutter's recipes */   /* 0.9: a dispenser's 9 slots */
#define HEALTH_MAX 100                /* 1.9.8: health, food and armor run from 0 to 100 (were 20 half hearts) */
#define FOOD_MAX   100
#define DROP_MAX OW_MOST(drops)  /* 1.9.8: was 64: three full chests broken in a row lost what was in them */
/* an item stack lying in the world */
typedef struct { fx32 x, y, z, vy; Slot k; uint16_t age; uint8_t wait, pad; } Drop;
/* blocks waiting to update: flowing liquids, falling sand, plants losing their ground */
#define TICK_MAX OW_MOST(updates)
#define TICK_STEP OW_MOST(updates_tick)  /* most updates done in one tick */
typedef struct { int32_t x, z; int16_t y; uint16_t wait; } BlockTick;   /* 1.2.2: y 16-bit */   /* wait 0 = free */
/* 0.6: creatures. A creature moves like the player, with its own box; only those in the 3 x 3 columns
 * around the player move, like drops, so a run is the same at any view distance */
/* 0.9.3: 32 entries: up to 24 creatures, as before, and up to 8 boats and minecarts, which never despawn, so vehicles
 * left about the world no longer use up the creatures' room and stop spawning */
#define MOB_MAX (OW_MOST(creatures) + OW_MOST(vehicles))
#define PORT_LINK_MAX 64             /* 1.1: portal pairs remembered (the oldest goes when full); 1.2: was 16 */
#define PORT_RATIO_OLD 8             /* 1.2: blocks outside for one in the Ashlands, in worlds made before 1.2 */
#define PORT_RATIO_NEW 4             /* 1.2: and in worlds made from 1.2 on (saved with each world) */
/* 1.2.3: the world's edge. The player is held within EDGE_* blocks of 0 on x and z in the overworld, and within that
 * divided by the portal ratio of NETHER_MID and 0 in the Ashlands, so portals always lead inside it. A Limited world
 * is 3,000 x 3,000; Unlimited (and every world from before 1.2.3) stops short of where the Ashlands begin */
#define EDGE_LIMITED   1500
#define EDGE_UNLIMITED 250000
#define PEOPLE_MAX OW_MOST(people)    /* 2.0.1: players in a world at once */
#define PLAYERS_MAX 4                /* 1.2: the players list (one player for now; groundwork for co-op) */
#define PLAYER_NAME_MAX 16
#define ARROW_MAX OW_MOST(arrows)
enum { MF_ANGRY = 1, MF_SHEARED = 2, MF_BURNING = 4, MF_SPAWNER = 8, MF_TAMED = 64, MF_SIT = 128 };   /* 16 and 32: mob.c's own */
#define MS_PENNED 0x80                 /* 1.5: in size (a slime's alone), an animal in a pen: kept when you go far */
enum { MX_SADDLE = 1, MX_PATH = 2, MX_CHARGED = 4 /* unused since 1.8.3; Studio-X names it */, MX_STRIPED = 8 };   /* 1.7.6: a jungle spider */
/* 1.8.3: a zombie's, skeleton's or Vampire's kind, in extra bits 4..5: dusty in deserts, pale in snow, and the Elder Vampire */
enum { MK_PLAIN, MK_DESERT, MK_SNOW, MK_ELDER };
#define MONSTER_KIND(m) (((m)->extra >> 4) & 3)
#define WOLF_COAT(m) (((m)->extra >> 4) & 7)   /* 1.7.6: 0 grey, 1 pale, 2 black, 3 brown, 4 sandy (new lands only) */   /* Mob.extra: a saddled pig; wx, wz hold a way round something. 0.8: bits 4..7 a sheep's wool colour */
/* 1.9.8: what a Ghost and a Raider are about to do, for the drawing too: a Ghost wailing up a flame; a Raider with its arm up,
 * and one off balance after a miss (fuse over RAIDER_MISS) */
#define GHOST_WAILS(m)  ((m)->timer != 0)
#define RAIDER_MISS     100
#define RAIDER_LIFTS(m) ((m)->fuse && (m)->fuse <= RAIDER_MISS)
#define RAIDER_OPEN(m)  ((m)->fuse > RAIDER_MISS)
/* 0.9: a minecart's kind sits in bits 4..5 of extra. A powered cart keeps its fuel (ticks) in timer and the way it pushes in
 * wx, wz; a storage cart keeps the id of its slots' record (an ENT_CART block entity) in wx */
enum { CART_PLAIN, CART_STORAGE, CART_POWERED };
#define CART_KIND(m) (((m)->extra >> 4) & 3)
typedef struct {
    Player   b;                       /* position, speed and facing */
    uint8_t  kind, health;            /* MOB_*; health 0 = a free entry */
    uint8_t  hurt, flags;             /* hurt: ticks it cannot be hurt again (and shows red); MF_* */
    uint8_t  fuse, cool;              /* fuse: a squid's, bat's or Ghost's way up or down, a Raider's blow; cool: ticks until it can attack again */
    uint16_t age, wait;               /* wait: ticks left of what it is doing now */
    uint8_t  size, extra;             /* 0.6.1: a slime's size (1, 2 or 4); MX_* */
    uint8_t  ride, foe;               /* the creature it sits on, and a tame wolf's target: index + 1, 0 = none */
    uint16_t timer;                   /* a chicken's next egg, a Ghost's wail, how long a Raider stays angry */
    int32_t  wx, wz;                  /* the next block on its way to its target (with MX_PATH) */
} Mob;
typedef struct { fx32 x, y, z, vx, vy, vz; uint8_t from, pad; uint16_t age; uint8_t who; } Arrow;   /* from: ARROW_*; age 0 = free; who: 2.0.1: whose, an index in Sim.who */
enum { ARROW_SKELETON, ARROW_PLAYER, ARROW_EGG, ARROW_FIREBALL, ARROW_SNOWBALL, ARROW_FIREBALL_BACK, ARROW_BOBBER, ARROW_FLARE };   /* 0.7: a Ghost's soul flame; 0.7.1 snowballs; 0.7.2 a flame the player hit back; 0.8 a fishing bobber */
/* 0.8: a fishing bobber is an Arrow too. pad says where it is: BOB_FLYING, BOB_GROUND (lying where it landed) or
 * BOB_WATER (bobbing on water). There it no longer moves, so vx counts the ticks until a fish bites and vz the ticks
 * left of the bite, when a reel-in catches it (the bobber dips while vz > 0) */
enum { BOB_FLYING, BOB_GROUND, BOB_WATER };
#define BOBBER_BITING(a) ((a)->from == ARROW_BOBBER && (a)->pad == BOB_WATER && (a)->vz > 0)
#define ARROW_KIND_DESERT 2             /* 1.8.3: pad of a desert skeleton's arrow (food heals nothing for a while) */
#define ARROW_KIND_SNOW 3               /* 1.8.3: and a snow skeleton's (slows) */
#define FLARE_TICKS 700                 /* 1.9.8: how long a signal flare burns; its pad is 1 once it hangs */
#define ARROW_FROST 4                   /* 1.8.4: and a snowball a Frost Construct threw (it never hits another one) */
#define ARROW_DISPENSED 1               /* 0.9.1: pad of an arrow, snowball or egg a dispenser shot: it hits the player too,
                                          * and no creature takes it for the player's */
/* 0.6.1: sand or gravel on its way down. 0.9: one with id B_TNT is primed TNT, which never lands as a block:
 * it rests on the ground and goes off when its fuse (ticks) runs out. 0.9: was 16 */
#define FALL_MAX OW_MOST(falling)
typedef struct { fx32 x, y, z, vy; bid_t id; uint8_t fuse; fx32 vx, vz; } Fall;   /* id 0 = free. 0.9.3: vx, vz from a blast
                                                                                     * or primed TNT's hop, mostly 0 */
/* what last hurt the player, for the death message */
enum { HURT_NONE, HURT_FALL, HURT_DROWN, HURT_LAVA, HURT_CACTUS, HURT_STARVE, HURT_BOOM, HURT_SHOT,
       HURT_FIRE, HURT_BLAST,         /* 0.9: burned, and TNT or a bed in the Nether */
       HURT_LIGHTNING,                /* 0.9: struck by lightning */
       HURT_ARROW,                    /* 0.9.1: an arrow a dispenser shot */
       HURT_SUFFOCATE,                /* 0.9.3: the head inside a solid block */
       HURT_BUSH,                     /* 1.7.4: a berry bush's thorns */
       HURT_FREEZE,                   /* 1.7.6: too long in powder snow */
       HURT_MOB = 16 };               /* HURT_MOB + MOB_* */
/* how a creature looks: a few boxes in 1/16 blocks from its feet, facing +z; colours 0..31 a channel */
typedef struct { int8_t x0, y0, z0, x1, y1, z1; uint8_t r, g, b, pad; } MobBox;   /* pad: 0 a body part, 1 a detail (eyes, ears...), 2 a wool detail,
                                                                                      * 3 a detail that glows, drawn at full light and from afar (1.8.5) */
int      mob_model(const Mob *m, const MobBox **out, int *scale);   /* returns the number of boxes; scale: 1, 2 or 4 times */
int      mob_model_still(const Mob *m, const MobBox **out, int *scale);   /* 1.3.1: the same, standing still (mob_model walks) */
fx32     mob_width(const Mob *m);                                   /* half width */
fx32     mob_height(const Mob *m);
const char *sim_death_text(int cause);                                /* "Slain by a Zombie" and so on */
const char *mob_name(int kind);
uint16_t yaw_toward(fx32 dx, fx32 dz);                            /* the yaw that faces along (dx, dz) */
/* 0.9.1: sounds this tick, for app/sound.c to play (core/sfx.c). Like note_fx they are cleared each tick and never
 * saved, packed or hashed, so they change nothing in the game. arg: a MAT_* for block sounds, a MOB_* for creatures,
 * pitch | instrument << 5 for a note, a disc (0 = 13, 1 = cat, SND_DISC_STOP) for a jukebox, else a small variant */
enum { SND_NONE, SND_STEP, SND_DIG, SND_BREAK, SND_PLACE, SND_HURT,
       SND_MOB_IDLE, SND_MOB_HURT, SND_MOB_DEATH,
       SND_EXPLODE, SND_FUSE, SND_FIRE, SND_LAVA, SND_FIZZ, SND_SPLASH, SND_SWIM, SND_WATER, SND_THUNDER,
       SND_DOOR, SND_CHEST, SND_CLICK, SND_PLATE, SND_PISTON, SND_BOW, SND_ARROW_HIT, SND_EAT, SND_POP,
       SND_TOOL_BREAK, SND_PORTAL, SND_PORTAL_GO, SND_MINECART, SND_BOAT, SND_DISPENSE, SND_FLINT, SND_FIREBALL /* a soul flame: 0 let go, 1 the wail before, 2 it goes out */,
       SND_NOTE, SND_DISC, SND_COUNT };
enum { MAT_STONE, MAT_WOOD, MAT_GRAVEL, MAT_GRASS, MAT_SAND, MAT_GLASS, MAT_CLOTH, MAT_SNOW, MAT_METAL, MAT_COUNT };
#define SND_MAX 32
#define SND_DISC_STOP 255
#define SND_DIG_WRONG 255                 /* 1.9.8: SND_DIG's arg for a block this tool can't mine. The app sets it, never the Sim */
typedef struct { int32_t x, z; int16_t y; uint8_t id, arg; } SoundEv;
int  sound_material(bid_t id);                    /* the MAT_* a block sounds like */
/* 0.9: a note played this tick, for the screen to show (a jukebox's notes are drawn from its block entity) */
#define NOTE_FX_MAX 8
typedef struct { int32_t x, z; int16_t y; uint8_t pitch; } NotePlay;   /* 1.2.2: y 16-bit */
/* 0.9.3: Beta's redstone torch burnout. Each time a torch is turned off it is written down; a torch with 8 turn-offs in
 * the last 100 ticks fizzes and will not light again until they are older (Beta keeps no more, and saves none of it) */
#define RS_BURN_MAX OW_MOST(burnouts)
#define RS_BURN_N   8
#define RS_BURN_TICKS 100
typedef struct { int32_t x, z; int16_t y; uint32_t t; } RsBurn;   /* 1.2.2: y 16-bit */     /* t: Sim.ticks when it went off */
/* 0.9.3: Beta's 16 achievements, in Beta's order (core/achieve.c). The Sim only reports one as it happens (Sim.ach, this
 * tick's, never saved, packed or hashed); the app keeps the earned ones for every world, as Beta does */
enum { ACH_INVENTORY, ACH_WOOD, ACH_TABLE, ACH_PICKAXE, ACH_FURNACE, ACH_IRON, ACH_HOE, ACH_BREAD, ACH_CAKE,
       ACH_BETTER_PICK, ACH_FISH, ACH_RAIL, ACH_SWORD, ACH_MONSTER, ACH_COW, ACH_PIG, ACH_COUNT };
#define ACH_EV_MAX 8
const char *ach_name(int a);
const char *ach_text(int a);                      /* what earns it, in a line */
int         ach_parent(int a);                    /* the one to earn first, -1 for none */
int         ach_earn(uint32_t *got, int a);       /* 1 if newly earned now (its parent already was), 0 otherwise */
/* 2.0.1: everything about one player, as "you": a world holds one of these for each (Sim.who). What a rule does to
 * somebody it does to the Person it is handed, never to "the" player; what belongs to the world itself is in Sim */
typedef struct {
    Player    pl;
    /* what you carry and wear */
    Inventory inv;
    Slot      armor[ARMOR_N];         /* 0.7.1: helmet, chestplate, leggings, boots */
    uint8_t   armor_carry;            /* damage armor took off, in 125ths, carried to the next hit */
    /* how you are */
    uint8_t   health;                 /* 0..HEALTH_MAX */
    uint8_t   food;                   /* hunger bar, 0..FOOD_MAX; health comes back while it is nearly full */
    uint16_t  tired;                  /* exertion since food last went down */
    uint16_t  air;                    /* ticks of breath left under water */
    uint16_t  burn;                   /* 0.9: ticks the player stays on fire */
    uint8_t   frost;                  /* 1.7.6: ticks spent in powder snow with no leather on, coming back down out of it (packed, not saved or hashed) */
    uint16_t  fx_hunger, fx_slow, fx_noheal;   /* 1.8.3: ticks left: hungry, slowed, no healing from food (packed, saved, hashed) */
    fx32      fall_top;               /* highest point since the player last stood or swam */
    uint16_t  soft_hit;               /* 1.8.2: ticks left in which a monster's hit costs AMBUSH_HURT and can't kill */
    uint8_t   last_hurt;              /* HURT_* */
    uint8_t   sprinting;              /* 0.9.4: the player sprinted this tick (worked out each tick from SimIn: not saved, packed or hashed) */
    uint8_t   riding;                 /* 0.6.1: the pig the player sits on, index + 1 */
    /* what your hands are doing */
    int8_t    break_wait, place_wait;
    uint8_t   bow_wait;
    uint8_t   digging;
    uint16_t  dig, dig_need;          /* progress on the block being dug, and what it takes */
    int32_t   dig_x, dig_y, dig_z;
    uint8_t   open;                   /* OPEN_*: the table, chest or furnace in use */
    uint8_t   open_pair;              /* 0.9.7: the open chest's other half (CHEST_PAIR_*, 0 none), found again each tick from the
                                       * world: not saved, packed or hashed. With one, SLOT_C + 0..53 run top half, then bottom */
    int32_t   open_x, open_y, open_z;
    /* where you come back to, and how you sleep */
    uint8_t   has_bed;                /* 0.8: slept in a bed, so the player comes back to life there while it stands */
    uint8_t   spawn_fire;             /* 1.8.2: has_bed's spot is a campfire, not a bed (packed, saved and hashed) */
    int32_t   bed_x, bed_y, bed_z;    /* that bed's foot */
    uint8_t   sleeping;               /* 1.8.2: ticks asleep (0 awake); at SLEEP_TICKS it is morning (packed, saved and hashed) */
    uint8_t   ambush;                 /* 1.8.2: something waits to wake the player outside (packed, saved and hashed) */
    uint32_t  sleep_from;             /* 1.9.8: the world time the player fell asleep (packed and saved; hashed while asleep) */
    uint8_t   has_grave;              /* 1.8.4: the newest grave, shown on the map and the death screen (packed, saved, hashed) */
    int32_t   grave_x, grave_y, grave_z;
    int32_t   stood_x, stood_y, stood_z;   /* 1.8.4: the last safe ground stood on, for a grave (packed, saved; not hashed) */
    /* on your way through a portal */
    uint8_t   portal;                 /* 0.7: ticks stood in a portal */
    uint8_t   port_cool;              /* ticks before a portal can take the player again */
    uint8_t   port_build;             /* 1: just went through; find or build the portal on this side once the land is in */
    uint8_t   port_has_from;          /* 1.1: port_from holds the portal the player just went through */
    int32_t   port_from[3];
    /* this tick's word, steps and achievements */
    uint8_t   say;                    /* 1.8.2: SAY_*: this tick's word to the player (not saved, packed or hashed) */
    fx32      snd_walk;               /* 0.9.1: distance walked since the last footstep (not saved: a footstep may come early after a load) */
    uint8_t   ach_n, ach[ACH_EV_MAX];  /* 0.9.3: achievements reported this tick (ACH_*), and what the cart and pig ones */
    uint8_t   ach_cart, ach_pig;       /* follow; none of it saved, packed or hashed */
    int32_t   ach_cart_x, ach_cart_z;
    fx32      ach_pig_top;
    uint32_t  ev;                     /* SIM_EV_*: this tick's events of anyone but who[0], whose sim_step returns (not saved, packed or hashed) */
} Person;
typedef struct {
    Person    who[PEOPLE_MAX];        /* 2.0.1: the players, who[0] first; the land near who[0] is what lives (area_cx) */
    uint8_t   people;                 /* 2.0.1: how many of them are here: 1 until someone can join (not packed, saved or hashed) */
    uint8_t   machine;                /* 2.0.1: whose list in limits.h it plays by: OW_DSI, OW_MIDDLE or OW_PC (LIM; not hashed) */
    uint8_t   creative;
    uint32_t  ticks;
    uint32_t  time;                   /* world time; DAY_TICKS a day, 0 = sunrise */
    uint32_t  hash;                   /* running hash of positions and edits, independent of view radius */
    uint32_t  rng;
    int32_t   spawn_x, spawn_y, spawn_z;
    BlockEnt  ent[ENT_MAX];
    Drop      drop[DROP_MAX];         /* items on the ground (count 0 = free) */
    uint16_t  nticks;                 /* used entries of tick[] */
    BlockTick tick[TICK_MAX];         /* 0.5: pending block updates, in the order they were made */
    Mob       mob[MOB_MAX];           /* 0.6 */
    Arrow     arrow[ARROW_MAX];
    uint16_t  spawner_wait;
    int32_t   area_cx, area_cz;       /* the loaded 3 x 3 columns this tick works in: around the player as the tick began (not saved) */
    int32_t   area_y0;                /* 1.6.5: and from this y up (in a tall world's deep ground SIM_DEEP under the player, else its floor) */
    Fall      fall[FALL_MAX];
    uint16_t  map_next;               /* 0.8.3: maps handed out so far; a map stack's used is its number + 1 (map_0 is 1), 0 = blank */
    uint16_t  mob_burn[MOB_MAX];      /* 0.9: the same for each creature */
    uint32_t  rain_end, thunder_end;  /* 0.9: world time the rain (or clear) and the thunder spells end; 0 = still the world's first clear spell (core/weather.c) */
    uint8_t   raining, thundering;    /* 0.9: a thunderstorm is both */
    uint8_t   bolt;                   /* 0.9: ticks left of the last lightning strike's flash, and where it struck */
    int16_t   bolt_y;                 /* 1.2.2: 16-bit (was 8-bit, beside bolt) */
    int32_t   bolt_x, bolt_z;
    uint8_t   note_n;                 /* 0.9: notes played this tick (cleared each tick; only for the screen: not saved or hashed) */
    NotePlay  note_fx[NOTE_FX_MAX];
    uint8_t   snd_n;                  /* 0.9.1: sounds this tick (cleared each tick; only for the speakers: not saved or hashed) */
    SoundEv   snd[SND_MAX];
    uint8_t   rs_burn_n;              /* 0.9.3: torch turn-offs written down, oldest first (packed for replays, not saved or hashed) */
    RsBurn    rs_burn[RS_BURN_MAX];
    uint8_t   difficulty;             /* 0.9.7: DIFF_* (worlds from before load as Normal) */
    uint16_t  mob_air[MOB_MAX];       /* 0.9.7: breath each creature has used with its head under water (0 = full) */
    fx32      mob_fall[MOB_MAX];      /* 0.9.7: how far each creature has fallen since it last stood or swam */
    int32_t   port_link[PORT_LINK_MAX][6];   /* 1.1: portals that took the player somewhere: a portal's lowest, most negative
                                       * cell, then the cell of the portal it led to. A trip through a linked portal goes
                                       * straight to its partner, so a portal is never built twice for one trip */
    uint8_t   port_links, port_link_next;    /* 1.1: entries in use, and the one the next new link overwrites when full */
    uint8_t   port_ratio;             /* 1.2: PORT_RATIO_OLD or PORT_RATIO_NEW; hashed only when not the old one */
    uint8_t   nplayers;               /* 1.2: entries in player_list; entry 0 is who[0] (not hashed) */
    uint8_t   limited;                /* 1.2.3: a Limited world (EDGE_LIMITED); 0 = Unlimited. Hashed only when set */
    struct { uint32_t id; char name[PLAYER_NAME_MAX]; } player_list[PLAYERS_MAX];
    uint8_t   rules[8];               /* 1.8.3: World settings, RULE_* (packed, saved; hashed when not as they start) */
} Sim;
/* 2.0.1: this run's number from the list in limits.h: a plain constant on the DSi */
#define LIM(s, n) OW_LIMIT((s)->machine, n)
void    sim_island_start(Sim *s, Person *me);            /* 1.9.9: a new tutorial map: where you stand, its signs, chests and creatures */
#define ISLE_STOPS 11                       /* its stops, and what is kept of them: a bit for each one done, and each secret found */
uint32_t sim_island_done(const Sim *s);
uint32_t sim_island_found(const Sim *s);
void    sim_island_stop(int i, int32_t *x, int32_t *y, int32_t *z);   /* where it is; ISLE_STOPS: the big doors */
int     sim_island_button(const World *w);  /* the button by your name is pressed */
int32_t sim_edge(const Sim *s, int ashlands);   /* 1.2.3: blocks from the middle to the edge, on x and on z */
/* 0.9.7: difficulty, as in Beta: Peaceful (no monsters, slow healing, no hunger), Easy (monsters hit softer, starving
 * stops at 5 hearts), Normal (as before 0.9.7), Hard (monsters hit harder, starving can kill). core/rules.c */
enum { DIFF_PEACEFUL, DIFF_EASY, DIFF_NORMAL, DIFF_HARD, DIFF_COUNT };
int      sim_difficulty(const Sim *s);
void     sim_set_difficulty(Sim *s, int d);   /* outside a tick (a new world); in play the pause menu sends OP_DIFFICULTY */
const char *difficulty_name(int d);
int  painting_kind(const World *w, Sim *s, int32_t x, int32_t y, int32_t z);   /* 0.9.7: the picture a cell is part of, -1 none */
/* 0.9: weather (core/weather.c) */
int      sim_sky_dark(const Sim *s);  /* sky_dark, dimmed further by rain (3 levels by day) and thunderstorms (5) */
int      sim_bed_time(const Sim *s);  /* a bed can be slept in: night, or a thunderstorm */
/* 1 rain or 2 snow is falling on the block (raining, the overworld, open sky above, not a desert); 0 none */
int      sim_rain_at(const World *w, const Sim *s, int32_t x, int32_t y, int32_t z);
void     weather_set(const World *w, Sim *s, int rain, int thunder);   /* tests: start or stop rain and thunder now */
int      note_pitch(Sim *s, int32_t x, int32_t y, int32_t z);    /* 0.9: a note block's pitch 0..24 (0 if never tuned) */
int      music_status(const World *w, Sim *s, int32_t x, int32_t y, int32_t z, char *out, int n);   /* 0.9: a line about the note
                                                               * block or jukebox at x,y,z; 0 if it is neither */
int      graves_known(const World *w, const Sim *s, const Person *me, int32_t at[][3], int most);   /* 2.0: every grave in this realm, x y z, the newest first */
int      sim_compass(const Sim *s, const Person *me, int32_t *x, int32_t *z);   /* 1.8.4: where a compass points: your bed or campfire, else the start;
                                                               * in the Molten Realm the portal you came through (2.0), else the nearest you know. 0: nowhere (it spins) */
int      sim_armor_piece(const Person *me, int i);   /* 1.9.8: one worn piece's part of that */
int      sim_armor(const Person *me);     /* 0.7.1: armor points now, 0..100 (worn armor counts less as it wears out) */
int      sim_grow(World *w, Sim *s, int32_t x, int32_t y, int32_t z, uint32_t r);   /* 0.7.1: one random tick of the block (0.8: also wheat and farmland; 0.8.3: grass, thin snow, ice); 1 if it changed */
void     sim_init(Sim *s, int creative);
extern uint8_t sim_machine;                   /* 2.0.1: OW_*: whose list in limits.h a game started or read from now on plays by; the app sets it once */
Person  *sim_join(Sim *s);                    /* 2.0.1: one more player, where the world begins; NULL when it is full */
/* a tick needs the terrain around the player; false means "stream more first" */
int      sim_ready(const World *w, const Sim *s);
uint32_t sim_sleep_end(const Person *me);  /* 1.9.8: the world time a sleep ends at (while s->sleeping) */
/* 1.9.8: the three realms, by the x a thing is at. Names on the screen only: saves and code keep nether */
enum { REALM_SURFACE, REALM_MOLTEN, REALM_OUTER };      /* the Outer Realm comes in 4.0 */
int         realm_of(int32_t x);
const char *realm_name(int realm);
/* returns SIM_EV_* bits; SIM_EV_STALL (nothing changed) if the terrain is not there yet */
uint32_t sim_step(World *w, Sim *s, const SimIn *in);
int      mob_after_player(const Sim *s, const Person *me, const Mob *m);   /* 1.9.8: it goes for the player when near enough; for drawing */
int      sim_can_mine(bid_t id, item_t held);   /* 1.9.8: 0 when it breaks slowly and leaves nothing: the wrong tool, or too soft a one */
uint32_t sim_digest(const Sim *s);    /* hash + player + inventory + health, time and block entities */
uint32_t sim_selftest(World *w);      /* scripted run, same number on every platform */
uint32_t sim_scripted(World *w, const char *record_to);   /* the same run, optionally recorded to a file */
Slot    *sim_slot(Sim *s, Person *me, int slot);  /* inventory or open container slot, NULL if none */
BlockEnt *sim_ent(Sim *s, int32_t x, int32_t y, int32_t z);
/* the whole Sim as fixed-size little-endian bytes, the same on every platform (replay start state) */
#define SIM_PACK_OF(mobs, drops, ticks, arrows, falls) \
                       (29 + INV_N * 6 + 1 + 68 + ENT_MAX * (16 + CHEST_N * 6) + 3 + (drops) * 24 + 2 + (ticks) * 11 \
                        + 3 + (mobs) * 39 + (arrows) * 28 \
                        + (mobs) * 14 + 2 + (falls) * 18 + 3 + ARMOR_N * 6 + 1 + 13 + 2 \
                        + 2 + (mobs) * 2 + (falls) + 20 + (falls) * 8 \
                        + 1 + RS_BURN_MAX * 13 \
                        + 1 + (mobs) * 6 \
                        + 2 + PORT_LINK_MAX * 24 + 13 \
                        + 2 + PLAYERS_MAX * (4 + PLAYER_NAME_MAX) \
                        + ENT_MAX + (ticks) + RS_BURN_MAX + 1 + 1 + 5 + 6 + 8 + 25 + 4)   /* 1.8.4: the grave, where you last stood. 1.8.3: effects, World settings. 1.8.2: sleep, the campfire, the ambush. 1.7.6: frost */   /* 1.2.2: the high bytes of heights. 1.2: portal ratio, players list. 1.1: portal pairs. 0.9.7: difficulty, creatures' breath and falls. 0.6: see MOB_BYTES, ARROW_BYTES; 0.6.1 MOBX_BYTES, FALL_BYTES; 0.7 portal; 0.7.1 armor; 0.8 the bed; 0.8.3 map_next; 0.9 burning, fuses, weather; 0.9.3 falls' vx, vz, torch burnout */
/* 2.1: as long as the list the run plays by (Sim.machine) needs; SIM_PACK_BYTES is room for any of them */
#define SIM_PACK_BYTES SIM_PACK_OF(MOB_MAX, DROP_MAX, TICK_MAX, ARROW_MAX, FALL_MAX)
size_t sim_pack_bytes(int machine);
void sim_pack(const Sim *s, uint8_t *o);
void sim_unpack(Sim *s, const uint8_t *o);                     /* made by sim_machine's list */
void sim_unpack_as(Sim *s, const uint8_t *o, int machine);
int      can_reach_table(const Person *me);
item_t   sim_held(const Person *me);      /* item in the selected hotbar slot */
item_t   sim_held_tool(const Person *me); /* 1.6.4: the same, or 0 (a bare hand) for a worn-out tool */

/* replay files: start state + SimIn stream (core/replay.c) */
typedef struct { OwRecorder o; } Recorder;
int  rec_start(Recorder *r, const char *path, uint64_t seed, uint16_t gen_version, const Sim *start, const Park *park);   /* 1.8.1: park may be NULL */
void rec_tick(Recorder *r, const SimIn *in);
int  rec_finish(Recorder *r, const Sim *end);       /* 1 = file complete */
/* replays a file into a fresh world; *complete = trailer found and checked.
 * returns 1 ok, 0 unreadable, -1 digest differs from the one recorded */
int  replay_run(World *w, const char *path, uint32_t *digest, uint32_t *ticks, int *complete);
/* 0.7.5: the same, a few ticks at a time (the title screen's Check replay). begin: 1 started, 0 cannot play;
 * step: 1 more to do; end: as replay_run, and 0 if it stopped before the file ended */
typedef struct { OwPlayer pl; Sim s; uint32_t t0; int n, k; uint8_t open, ended; } ReplayRun;
int  replay_begin(ReplayRun *r, World *w, const char *path);
int  replay_step(ReplayRun *r, World *w, int max_ticks);
int  replay_end(ReplayRun *r, uint32_t *digest, uint32_t *ticks, int *complete);

/* ---- save files (see core/save.c) ---- */
#define SAVE_PATH_MAX   512
#define SAVE_FORMAT     3             /* the newest format this build writes (3: survival state in level.oww) */
#define DATA_OLDEST     24            /* 1.9.8: the rules changed too much to take older worlds along (Mason, December 30: old worlds stay
                                       * as they are, and open in the version that made them): one before this doesn't open and isn't touched */
#define DATA_VERSION    24            /* the block/item set this build knows (24: 1.9.8 five materials, the saw, no TNT; 23: 1.9.8 health, food and armor from 0 to 100; 22: 1.9 chests and the rest far away wait in the commit, so 1.8 opens these worlds read-only; 21: 1.8 creatures wait far away in the commit, so 1.7.7 opens these worlds read-only; 20: 1.2.3 more than 1,024 regions and Limited worlds, so 1.2.2 opens these worlds read-only; 19: 1.2.2 heights of block entities and block updates saved 16-bit, so 1.2 opens these worlds read-only; 18: 1.2 portal ratio per world, up to 64 portal pairs and the players list saved, so 1.1 opens these worlds read-only; 17: 1.1 portal pairs saved, stews and saddles in stacks of 16, so 1.0 opens these worlds read-only; 16: 0.9.7 huge mushroom blocks, turned signs, big paintings, difficulty and creatures' falls and breath saved; 15: 0.9.3 the locked chest, more than 24 creatures and vehicles saved; 14: 0.9 fire, TNT, rails, music blocks, boats and carts, weather, terrain 5; 13: 0.8.3 numbered maps with map_N.dat files, up to 1024 chests, furnaces and signs, so 0.8.2 opens these worlds read-only; 12: 0.8.1 cocoa beans; 11: 0.8 home and farming; 10: 0.7.3 birch and spruce wood; 9: 0.7.1 saplings, iron door, slabs, ore blocks, armor; 8: 0.7 redstone and the Nether; 7: 0.6.1 shears, eggs, milk, saddles; 6: 0.6 creatures' items, wool, dungeons) */
#define REGION_SHIFT    5             /* a region is 32 x 32 columns */
#define REGION_CACHE    4             /* regions whose index is in memory; a view window of up to 32 columns never needs more */
#define REGION_COLS     (1 << (2 * REGION_SHIFT))
#define REGION_EXTRA_MAX 1024         /* records this build does not interpret, per region */
/* 1.2.3: a world's regions have no fixed limit (1.2.2 stopped at 1,024): the list of them, and the commit naming
 * them, grow in memory as you explore. Only running out of memory stops a save (Save.full) */
#define SAVE_XTRA_MAX   8             /* extra records waiting for the next checkpoint */
#define SAVE_XTRA_LEN   256
#define SAVE_STASH_MAX  512           /* 0.7.4: edited sections of columns that left the view, waiting for the next checkpoint */
#define SAVE_STASH_BYTES (192 * 1024)
typedef struct {
    uint64_t seed;
    uint16_t gen_version;
    uint8_t  creative;
    char     name[24];
    uint16_t format, min_reader, data_version, height;   /* as found in world.meta */
    int16_t  min_y;
    uint8_t  limited;                 /* 1.2.3: a Limited world (byte 48); older worlds read 0, Unlimited */
} WorldMeta;
typedef struct { uint32_t off, len; } SecLoc;                 /* len 0 = not saved */
typedef struct { int32_t cx, cz; uint8_t type, sy; uint32_t off, len; } ExtraLoc;
typedef struct {
    int       used;
    int32_t   rx, rz;
    uint32_t  stamp;                  /* least recently used goes first */
    uint32_t  end;                    /* where the next record is appended */
    int       truncated;              /* a damaged record cut the scan short */
    int       nextra;
    SecLoc   *sec;                    /* 1.2.3: REGION_COLS x Save.sec_rows, in Save.secs (one table for each world height) */
    ExtraLoc  extra[REGION_EXTRA_MAX];
} Region;
typedef struct { int32_t rx, rz; uint32_t end; } LevelRegion;  /* committed length of one region file */
struct Save {
    char      dir[SAVE_PATH_MAX];
    WorldMeta meta;
    int       readonly;               /* made by a newer build: never write */
    int       too_new;                /* set when save_open refused for that reason */
    int       too_old;                /* 1.9.8: and for this one: from before DATA_OLDEST */
    int       full;                   /* 1.2.1: the last checkpoint failed for lack of room (1.2.3: memory) for its regions */
    int       unsafe;                 /* a compaction could not be committed: reopen before saving */
    uint32_t  seq;                    /* id of the next checkpoint */
    uint32_t  level_end;              /* offset just past the last valid commit in level.oww */
    int       nlv, lv_cap;
    LevelRegion *lv;                  /* the committed state of every region (1.2.3: grows, kept across save_open) */
    int       sec_lo, sec_rows;       /* 1.2.3: the sections the world's height holds: sec_lo to sec_lo + sec_rows - 1 */
    SecLoc   *secs;                   /* 1.2.3: the regions' tables, REGION_CACHE x REGION_COLS x sec_rows (kept across opens) */
    int       secs_rows;
    Region    reg[REGION_CACHE];
    uint32_t  stamp;
    Sim       sim;                    /* player, inventory, health, time, chests and furnaces as last committed */
    Park      park;                   /* 1.8.1: the waiting creatures as last committed (world_reset takes them) */
    const Park *live;                 /* 1.8.1: then the world's, which every commit writes (NULL: park) */
    int       has_player;
    int       nxtra;                  /* extra records for the next checkpoint */
    struct { int type, sy; int32_t cx, cz; uint32_t len; uint8_t data[SAVE_XTRA_LEN]; } xtra[SAVE_XTRA_MAX];
    int       nstash;                 /* 0.7.4: packed sections kept in memory until the next checkpoint; the newest wins */
    uint32_t  stash_used;
    struct { int32_t cx, cz; int sy; uint32_t off, len; } stash[SAVE_STASH_MAX];
    uint8_t   stash_data[SAVE_STASH_BYTES];
};
extern void (*save_low_memory)(void);   /* 1.9: called once when a save finds no memory, to give some back */
extern int save_nomem;                  /* 1.9: the last save failed for want of memory */
extern int save_test_fail_alloc;        /* tests only */
int  save_read_meta(const char *dir, WorldMeta *m);   /* 1 = a world.meta this build can parse */
int  save_create(Save *s, const char *dir, const WorldMeta *m);
int  save_open(Save *s, const char *dir);             /* 0 = cannot open; s->too_new says if a newer build is needed */
int  save_is_world_file(const char *name);            /* files that belong to a world folder (for copying) */
/* 1.9.8: a small file of "key=value" lines (the settings, the statistics) that a power cut can't take: written beside the old one,
 * path with .tmp after it, and put in its place once it is whole on the card. text_open gives the one to read: the file, unless
 * only the new one is whole (its last line is end=1) */
FILE *text_begin(const char *path);
int   text_done(FILE *f, const char *path);          /* 0: it couldn't be written, and the old file is as it was */
FILE *text_open(const char *path);
int  save_set_name(const char *dir, const char *name);   /* 0.9: renames a world in its world.meta; 1 = done */
int  save_set_unlimited(const char *dir);             /* 1.2.3: a Limited world becomes Unlimited; 1 = done */
extern int save_test_region_cap;                       /* 1.2.3: tests only: 0, or the regions a save may name */
enum { SAVE_ABSENT = 0, SAVE_OK = 1, SAVE_DAMAGED = -1, SAVE_NEWER = -2 };
int  save_load_section(Save *s, int32_t cx, int sy, int32_t cz, bid_t blocks[SEC_CELLS]);
int  save_checkpoint(Save *s, World *w, const Sim *sim);
/* 0.7.4: keep a leaving column's edited sections in memory for the next checkpoint, so it leaves
 * without a save. 0 = no room (or too many regions): checkpoint instead. */
int  save_stash_column(Save *s, const Column *c);
/* Compaction rewrites files; call it when no further checkpoint follows in this session. */
int  save_compact(Save *s, int force);
/* records of other kinds (entities, block data, things from newer builds): type 16..254,
 * keyed by column and section; stored at the next checkpoint, kept untouched by compaction */
int  save_put_extra(Save *s, int type, int32_t cx, int sy, int32_t cz, const void *data, uint32_t len);
int  save_get_extra(Save *s, int type, int32_t cx, int sy, int32_t cz, void *out, uint32_t max);   /* length or -1 */
/* hashes the low bytes of every state id, then the high bytes only if any is non-zero
 * (so worlds that use only ids < 256 keep the hash they had when blocks were one byte) */
uint32_t ov_crc32_blocks(uint32_t crc, const bid_t b[SEC_CELLS]);
/* test hook: ow_fail_after (ow-core) cuts every save write after that many bytes */

/* ---- 0.8.3: held maps (core/map.c), Beta style ----
 * A crafted map is blank (used 0). The first tick it is held in the overworld it gets the next number
 * (Sim.map_next), and the first time its picture is asked for, its area is fixed: 128 x 128 blocks, one block a
 * pixel, on Beta's grid of 128 (corners at -64, 64, 192 ...) around the holder. While it is held, the ground
 * within MAP_REACH blocks fills in, a sixteenth of the pixel columns a call, and it keeps what it saw.
 * A pixel is 0 (not seen yet) or colour * 4 + shade, from Beta's 14 map colours and its shades.
 * Each map is a file map_N.dat in the world folder, written at a save; only MAP_CACHE are kept in memory. */
#define MAP_W      128
#define MAP_REACH  64
#define MAP_CACHE  4
#define MAP_COLOURS 14
enum { MC_NONE, MC_GRASS, MC_SAND, MC_CLOTH, MC_TNT, MC_ICE, MC_IRON, MC_FOLIAGE, MC_SNOW, MC_CLAY, MC_DIRT,
       MC_STONE, MC_WATER, MC_WOOD };
typedef struct {
    uint16_t id;                      /* the stack's used value (number + 1); 0 = a free entry */
    uint8_t  dirty, pad;              /* dirty: changed since it was last written */
    int32_t  x0, z0;                  /* the block at its north-west corner */
    uint32_t stamp;                   /* least recently used goes first */
    uint32_t rev;                     /* goes up whenever a pixel changes, so a screen knows to redraw */
    uint8_t  px[MAP_W * MAP_W];       /* row by row from the north, west to east */
} MapData;
typedef struct {
    char     dir[SAVE_PATH_MAX];      /* the world folder; "" keeps maps in memory only (tests) */
    uint32_t stamp;
    uint32_t failed;                  /* writes that did not go through */
    uint8_t  readonly;                /* a world from a newer build: read map files, never write them */
    MapData  m[MAP_CACHE];
} MapStore;
void     map_store_init(MapStore *ms, const char *dir);   /* dir may be NULL */
/* the numbers already on disk from next on: a save cut short can leave map files newer than its Sim */
uint16_t map_store_next(const MapStore *ms, uint16_t next);
/* the map with this used value: from memory, else its file, else a new one around block (x, z). NULL for 0 */
MapData *map_get(MapStore *ms, uint16_t id, int32_t x, int32_t z);
/* fills in what the holder at (x, z) sees: the pixel columns with (column & 15) == (step & 15); returns pixels changed */
int      map_explore(MapData *m, const World *w, int32_t x, int32_t z, uint32_t step);
int      map_flush(MapStore *ms);             /* writes every changed map; 1 = all written */
int      map_colour_of(bid_t id);             /* MC_* for a block state */
void     map_rgb(int px, uint8_t rgb[3]);     /* a pixel's colour, 0..255 a channel (unseen: a paper colour) */
int      map_number(uint16_t used);           /* map_N's N for a stack's used value, -1 for a blank map */

/* ---- 0.9.7: statistics (core/stats.c). Kept out of the Sim: sim_step_stats counts what a tick did into a Stats (the
 * world's, and the all-worlds totals) through a few hooks that only add numbers, so no rule, digest or replay changes.
 * A world keeps its own in stats.txt in its folder; the totals live in the game's data folder. Distances are in cm */
enum { SG_TICKS, SG_WALK, SG_SWIM, SG_DIVE, SG_FALL, SG_CLIMB, SG_FLY, SG_CART, SG_BOAT, SG_PIG,
       SG_JUMPS, SG_DROPPED, SG_DEALT, SG_TAKEN, SG_DEATHS, SG_KILLS, SG_FISH,   /* damage in points of 100 */
       SG_OPENED, SG_CREATED,          /* worlds opened (Beta's saves loaded) and worlds made: counted by the app */
       SG_MINED, SG_CRAFTED,           /* everything mined and crafted, for the general page */
       SG_N };
/* 1.9.8: every block and item, in one row without the gap between them (it was 256 blocks and 512 ids, so blocks past
 * 256 and, since 1.4, every plain item went uncounted), and by name in the file, so new blocks and items can't mix them up */
#define STAT_BLOCKS B_COUNT
#define STAT_ITEMS  (B_COUNT + I_END - I_STICK)
#define STAT_SLOT(it)   ((int)(it) < (int)B_COUNT ? (int)(it) : (int)(it) >= I_STICK && (int)(it) < I_END ? (int)(it) - I_STICK + (int)B_COUNT : 0)   /* an item's place in crafted, used and broken */
#define STAT_ITEM(slot) ((slot) < B_COUNT ? (item_t)(slot) : (item_t)((slot) - B_COUNT + I_STICK))                       /* and back */
#define STAT_MOBS   32
typedef struct {
    uint32_t gen[SG_N];
    uint32_t mined[STAT_BLOCKS], crafted[STAT_ITEMS], used[STAT_ITEMS], broken[STAT_ITEMS];
    uint32_t kills[STAT_MOBS];         /* by MOB_* */
    /* the Records page: deepest dig (lowest y in the overworld), longest life (ticks), nights survived, most mined in a day */
    int32_t  deepest;
    uint8_t  has_deepest;
    uint32_t best_life, nights, best_day;
    /* a world's own running state (unused in the totals): this life's ticks, the day's mined count, the night under way */
    uint32_t life, day, day_mined;
    uint8_t  day_set, night_on, night_ok;
    uint32_t carry[SG_PIG + 1];        /* distance not yet a whole cm, in fx x 100 (not saved) */
} Stats;
const char *stats_name(int g);         /* "Distance walked" and so on */
int  stats_is_dist(int g);
/* one tick of the game as sim_step, counted into world and all (either may be NULL) */
uint32_t sim_step_stats(World *w, Sim *s, const SimIn *in, Stats *world, Stats *all);
void stats_count(Stats *world, Stats *all, int g, uint32_t n);   /* the app's own (SG_OPENED, SG_CREATED) */
int  stats_save(const Stats *st, const char *path);   /* 1 = written (path.tmp, then renamed) */
int  stats_load(Stats *st, const char *path);         /* 0 = no file (st is zeroed); unknown lines are skipped */

/* ---- determinism self-check ---- */
uint32_t core_check(World *w);
#endif
