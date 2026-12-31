/* 1.9.7: the looks (pack.h). SPDX-License-Identifier: MIT */
#include "pack.h"
#include <stdio.h>
#include <string.h>

/* ---------------------------------------------------------------- names
 * One for each picture, checked by the tests. New pictures get theirs at the end of each list; a name never changes */
static const char *const TEX_FILE[T_COUNT] = {
    [T_STONE] = "stone", [T_GRASS_TOP] = "grass_top", [T_GRASS_SIDE] = "grass_side", [T_DIRT] = "dirt",
    [T_COBBLE] = "cobble", [T_PLANKS] = "oak_planks", [T_LOG_SIDE] = "oak_log_side", [T_LOG_TOP] = "log_top",
    [T_LEAVES] = "oak_leaves", [T_SAND] = "sand", [T_WATER] = "water", [T_GLASS] = "glass", [T_BEDROCK] = "bedrock",
    [T_COAL_ORE] = "coal_ore", [T_IRON_ORE] = "iron_ore", [T_LAMP] = "lamp", [T_BRICK] = "bricks",
    [T_TABLE_TOP] = "crafting_table_top", [T_TABLE_SIDE] = "crafting_table_side", [T_FURNACE_FRONT] = "furnace_front",
    [T_FURNACE_SIDE] = "furnace_side", [T_FURNACE_TOP] = "furnace_top", [T_CHEST_FRONT] = "chest_front",
    [T_CHEST_SIDE] = "chest_side", [T_CHEST_TOP] = "chest_top", [T_FURNACE_LIT] = "furnace_front_lit",
    [T_DOOR_LOW] = "oak_door_bottom", [T_DOOR_TOP] = "oak_door_top", [T_GRAVEL] = "gravel",
    [T_SANDSTONE_TOP] = "sandstone_top", [T_SANDSTONE_SIDE] = "sandstone_side", [T_GOLD_ORE] = "gold_ore",
    [T_DIAMOND_ORE] = "diamond_ore", [T_LAVA] = "lava", [T_OBSIDIAN] = "obsidian", [T_ICE] = "ice", [T_SNOW] = "snow",
    [T_GRASS_SNOW] = "grass_side_snowy", [T_CACTUS_SIDE] = "cactus_side", [T_CACTUS_TOP] = "cactus_top",
    [T_TALL_GRASS] = "tall_grass", [T_DANDELION] = "dandelion", [T_ROSE] = "rose", [T_DEAD_BUSH] = "dead_bush",
    [T_SUGAR_CANE] = "sugar_cane", [T_BROWN_MUSHROOM] = "brown_mushroom", [T_RED_MUSHROOM] = "red_mushroom",
    [T_BIRCH_SIDE] = "birch_log_side", [T_BIRCH_LEAVES] = "birch_leaves", [T_SPRUCE_SIDE] = "spruce_log_side",
    [T_SPRUCE_LEAVES] = "spruce_leaves", [T_PUMPKIN_TOP] = "pumpkin_top", [T_PUMPKIN_SIDE] = "pumpkin_side",
    [T_CLAY] = "clay", [T_LAPIS_ORE] = "lapis_ore", [T_REDSTONE_ORE] = "spark_ore", [T_WOOL] = "wool",
    [T_MOSSY_COBBLE] = "mossy_cobble", [T_SPAWNER] = "spawner", [T_NETHERRACK] = "ashstone",
    [T_SOUL_SAND] = "wailing_sand", [T_GLOWSTONE] = "lanternstone", [T_TORCH] = "torch",
    [T_RTORCH_ON] = "spark_torch_on", [T_RTORCH_OFF] = "spark_torch_off", [T_WIRE_OFF] = "spark_wire_off",
    [T_WIRE_ON] = "spark_wire_on", [T_LEVER] = "lever_off", [T_LEVER_ON] = "lever_on",
    [T_REPEATER] = "repeater_off_south", [T_REPEATER + 1] = "repeater_off_north",
    [T_REPEATER + 2] = "repeater_off_east", [T_REPEATER + 3] = "repeater_off_west",
    [T_REPEATER + 4] = "repeater_on_south", [T_REPEATER + 5] = "repeater_on_north",
    [T_REPEATER + 6] = "repeater_on_east", [T_REPEATER + 7] = "repeater_on_west", [T_PISTON_SIDE] = "piston_side",
    [T_PISTON_BACK] = "piston_back", [T_PISTON_FACE] = "piston_front", [T_STICKY_FACE] = "sticky_piston_front",
    [T_PISTON_INNER] = "piston_open", [T_PORTAL] = "portal", [T_OAK_SAPLING] = "oak_sapling",
    [T_BIRCH_SAPLING] = "birch_sapling", [T_SPRUCE_SAPLING] = "spruce_sapling",
    [T_IRON_DOOR_LOW] = "iron_door_bottom", [T_IRON_DOOR_TOP] = "iron_door_top", [T_SLAB_SIDE] = "smooth_stone_side",
    [T_SLAB_TOP] = "smooth_stone_top", [T_JACK_FACE] = "jack_o_lantern_face", [T_IRON_BLOCK] = "iron_block",
    [T_GOLD_BLOCK] = "gold_block", [T_DIAMOND_BLOCK] = "diamond_block", [T_LAPIS_BLOCK] = "lapis_block",
    [T_TORCH_LEAN] = "torch_wall_left", [T_TORCH_LEAN_R] = "torch_wall_right",
    [T_RTORCH_ON_LEAN] = "spark_torch_on_wall_left", [T_RTORCH_ON_LEAN_R] = "spark_torch_on_wall_right",
    [T_RTORCH_OFF_LEAN] = "spark_torch_off_wall_left", [T_RTORCH_OFF_LEAN_R] = "spark_torch_off_wall_right",
    [T_WIRE_J_OFF] = "spark_wire_off_dot", [T_WIRE_J_OFF + 1] = "spark_wire_off_n",
    [T_WIRE_J_OFF + 2] = "spark_wire_off_s", [T_WIRE_J_OFF + 3] = "spark_wire_off_ns",
    [T_WIRE_J_OFF + 4] = "spark_wire_off_w", [T_WIRE_J_OFF + 5] = "spark_wire_off_nw",
    [T_WIRE_J_OFF + 6] = "spark_wire_off_sw", [T_WIRE_J_OFF + 7] = "spark_wire_off_nsw",
    [T_WIRE_J_OFF + 8] = "spark_wire_off_e", [T_WIRE_J_OFF + 9] = "spark_wire_off_ne",
    [T_WIRE_J_OFF + 10] = "spark_wire_off_se", [T_WIRE_J_OFF + 11] = "spark_wire_off_nse",
    [T_WIRE_J_OFF + 12] = "spark_wire_off_we", [T_WIRE_J_OFF + 13] = "spark_wire_off_nwe",
    [T_WIRE_J_OFF + 14] = "spark_wire_off_swe", [T_WIRE_J_OFF + 15] = "spark_wire_off_nswe",
    [T_WIRE_J_ON] = "spark_wire_on_dot", [T_WIRE_J_ON + 1] = "spark_wire_on_n", [T_WIRE_J_ON + 2] = "spark_wire_on_s",
    [T_WIRE_J_ON + 3] = "spark_wire_on_ns", [T_WIRE_J_ON + 4] = "spark_wire_on_w",
    [T_WIRE_J_ON + 5] = "spark_wire_on_nw", [T_WIRE_J_ON + 6] = "spark_wire_on_sw",
    [T_WIRE_J_ON + 7] = "spark_wire_on_nsw", [T_WIRE_J_ON + 8] = "spark_wire_on_e",
    [T_WIRE_J_ON + 9] = "spark_wire_on_ne", [T_WIRE_J_ON + 10] = "spark_wire_on_se",
    [T_WIRE_J_ON + 11] = "spark_wire_on_nse", [T_WIRE_J_ON + 12] = "spark_wire_on_we",
    [T_WIRE_J_ON + 13] = "spark_wire_on_nwe", [T_WIRE_J_ON + 14] = "spark_wire_on_swe",
    [T_WIRE_J_ON + 15] = "spark_wire_on_nswe", [T_BIRCH_PLANKS] = "birch_planks", [T_SPRUCE_PLANKS] = "spruce_planks",
    [T_BIRCH_DOOR_LOW] = "birch_door_bottom", [T_BIRCH_DOOR_TOP] = "birch_door_top",
    [T_SPRUCE_DOOR_LOW] = "spruce_door_bottom", [T_SPRUCE_DOOR_TOP] = "spruce_door_top", [T_SPONGE] = "sponge",
    [T_COBWEB] = "cobweb", [T_BED_FOOT] = "bed_foot", [T_BED_HEAD] = "bed_head", [T_BED_SIDE] = "bed_side",
    [T_FARMLAND_DRY] = "farmland_dry", [T_FARMLAND_WET] = "farmland_wet", [T_WHEAT] = "wheat_1",
    [T_WHEAT + 1] = "wheat_2", [T_WHEAT + 2] = "wheat_3", [T_WHEAT + 3] = "wheat_4", [T_WHEAT + 4] = "wheat_5",
    [T_WHEAT + 5] = "wheat_6", [T_WHEAT + 6] = "wheat_7", [T_WHEAT + 7] = "wheat_8", [T_CAKE_TOP] = "cake_top",
    [T_CAKE_SIDE] = "cake_side", [T_CAKE_INNER] = "cake_inner", [T_LADDER] = "ladder", [T_TRAPDOOR] = "oak_trapdoor",
    [T_SIGN] = "oak_sign", [T_BOOKSHELF] = "bookshelf", [T_PAINTING] = "painting_1", [T_PAINTING + 1] = "painting_2",
    [T_PAINTING + 2] = "painting_3", [T_PAINTING + 3] = "painting_4", [T_PAINTING_BACK] = "painting_back",
    [T_DYED_WOOL] = "orange_wool", [T_DYED_WOOL + 1] = "magenta_wool", [T_DYED_WOOL + 2] = "light_blue_wool",
    [T_DYED_WOOL + 3] = "yellow_wool", [T_DYED_WOOL + 4] = "lime_wool", [T_DYED_WOOL + 5] = "pink_wool",
    [T_DYED_WOOL + 6] = "gray_wool", [T_DYED_WOOL + 7] = "light_gray_wool", [T_DYED_WOOL + 8] = "cyan_wool",
    [T_DYED_WOOL + 9] = "purple_wool", [T_DYED_WOOL + 10] = "blue_wool", [T_DYED_WOOL + 11] = "brown_wool",
    [T_DYED_WOOL + 12] = "green_wool", [T_DYED_WOOL + 13] = "red_wool", [T_DYED_WOOL + 14] = "black_wool",
    [T_BED_TOP] = "bed_foot_south", [T_BED_TOP + 1] = "bed_foot_north", [T_BED_TOP + 2] = "bed_foot_east",
    [T_BED_TOP + 3] = "bed_foot_west", [T_BED_TOP + 4] = "bed_head_south", [T_BED_TOP + 5] = "bed_head_north",
    [T_BED_TOP + 6] = "bed_head_east", [T_BED_TOP + 7] = "bed_head_west", [T_FERN] = "fern", [T_FIRE] = "fire",
    [T_TNT_SIDE] = "tnt_side", [T_TNT_TOP] = "tnt_top", [T_TNT_BOTTOM] = "tnt_bottom", [T_RAIL] = "rail",
    [T_RAIL_CORNER] = "rail_corner", [T_POWERED_RAIL] = "powered_rail_off", [T_POWERED_RAIL_ON] = "powered_rail_on",
    [T_DETECTOR_RAIL] = "detector_rail_off", [T_DETECTOR_RAIL_ON] = "detector_rail_on", [T_NOTE_BLOCK] = "note_block",
    [T_JUKEBOX_TOP] = "jukebox_top", [T_JUKEBOX_SIDE] = "jukebox_side", [T_DISPENSER_FRONT] = "dispenser_front",
    [T_BROWN_CAP] = "brown_mushroom_cap", [T_RED_CAP] = "red_mushroom_cap", [T_MUSH_STEM] = "mushroom_stem",
    [T_MUSH_PORES] = "mushroom_pores", [T_GRANITE] = "granite", [T_POLISHED_GRANITE] = "polished_granite",
    [T_DIORITE] = "diorite", [T_POLISHED_DIORITE] = "polished_diorite", [T_ANDESITE] = "andesite",
    [T_POLISHED_ANDESITE] = "polished_andesite", [T_TUFF] = "tuff", [T_CALCITE] = "calcite", [T_SHALE] = "shale",
    [T_COBBLED_SHALE] = "cobbled_shale", [T_POLISHED_SHALE] = "polished_shale", [T_SHALE_BRICKS] = "shale_bricks",
    [T_SHALE_TILES] = "shale_tiles", [T_CHISELED_SHALE] = "chiseled_shale", [T_COPPER_ORE] = "copper_ore",
    [T_EMERALD_ORE] = "emerald_ore", [T_NITRE_ORE] = "nitre_vein", [T_COAL_BLOCK] = "coal_block",
    [T_RAW_IRON_BLOCK] = "raw_iron_block", [T_RAW_GOLD_BLOCK] = "raw_gold_block",
    [T_RAW_COPPER_BLOCK] = "raw_copper_block", [T_COPPER_BLOCK] = "copper_block", [T_EMERALD_BLOCK] = "emerald_block",
    [T_AMETHYST_BLOCK] = "amethyst_block", [T_BUDDING_AMETHYST] = "budding_amethyst",
    [T_AMETHYST_CLUSTER] = "amethyst_cluster", [T_TINTED_GLASS] = "tinted_glass", [T_STONE_BRICKS] = "stone_bricks",
    [T_MOSSY_STONE_BRICKS] = "mossy_stone_bricks", [T_CRACKED_STONE_BRICKS] = "cracked_stone_bricks",
    [T_CHISELED_STONE_BRICKS] = "chiseled_stone_bricks", [T_CUT_SANDSTONE] = "cut_sandstone",
    [T_CHISELED_SANDSTONE] = "chiseled_sandstone", [T_RED_SAND] = "red_sand",
    [T_RED_SANDSTONE_TOP] = "red_sandstone_top", [T_RED_SANDSTONE_SIDE] = "red_sandstone_side",
    [T_CUT_RED_SANDSTONE] = "cut_red_sandstone", [T_CHISELED_RED_SANDSTONE] = "chiseled_red_sandstone",
    [T_TERRACOTTA] = "terracotta", [T_DYED_TERRACOTTA] = "white_terracotta",
    [T_DYED_TERRACOTTA + 1] = "orange_terracotta", [T_DYED_TERRACOTTA + 2] = "magenta_terracotta",
    [T_DYED_TERRACOTTA + 3] = "light_blue_terracotta", [T_DYED_TERRACOTTA + 4] = "yellow_terracotta",
    [T_DYED_TERRACOTTA + 5] = "lime_terracotta", [T_DYED_TERRACOTTA + 6] = "pink_terracotta",
    [T_DYED_TERRACOTTA + 7] = "gray_terracotta", [T_DYED_TERRACOTTA + 8] = "light_gray_terracotta",
    [T_DYED_TERRACOTTA + 9] = "cyan_terracotta", [T_DYED_TERRACOTTA + 10] = "purple_terracotta",
    [T_DYED_TERRACOTTA + 11] = "blue_terracotta", [T_DYED_TERRACOTTA + 12] = "brown_terracotta",
    [T_DYED_TERRACOTTA + 13] = "green_terracotta", [T_DYED_TERRACOTTA + 14] = "red_terracotta",
    [T_DYED_TERRACOTTA + 15] = "black_terracotta", [T_PODZOL_TOP] = "podzol_top", [T_PODZOL_SIDE] = "podzol_side",
    [T_COARSE_DIRT] = "coarse_dirt", [T_ROOTED_DIRT] = "rooted_dirt", [T_PATH_TOP] = "dirt_path_top",
    [T_PATH_SIDE] = "dirt_path_side", [T_STRIPPED_OAK] = "stripped_oak_log_side",
    [T_STRIPPED_BIRCH] = "stripped_birch_log_side", [T_STRIPPED_SPRUCE] = "stripped_spruce_log_side",
    [T_STRIPPED_OAK_TOP] = "stripped_oak_log_top", [T_STRIPPED_BIRCH_TOP] = "stripped_birch_log_top",
    [T_STRIPPED_SPRUCE_TOP] = "stripped_spruce_log_top", [T_IRON_BARS] = "iron_bars",
    [T_CRACKED_SHALE_BRICKS] = "cracked_shale_bricks", [T_CRACKED_SHALE_TILES] = "cracked_shale_tiles",
    [T_AMETHYST_BUD] = "small_amethyst_bud", [T_AMETHYST_BUD + 1] = "medium_amethyst_bud",
    [T_AMETHYST_BUD + 2] = "large_amethyst_bud", [T_STONECUTTER_TOP] = "stonecutter_top",
    [T_STONECUTTER_SIDE] = "stonecutter_side", [T_POLISHED_TUFF] = "polished_tuff", [T_TUFF_BRICKS] = "tuff_bricks",
    [T_CHISELED_TUFF] = "chiseled_tuff", [T_CHISELED_TUFF_BRICKS] = "chiseled_tuff_bricks",
    [T_JUNGLE_SIDE] = "jungle_log_side", [T_JUNGLE_LOG_TOP] = "jungle_log_top",
    [T_STRIPPED_JUNGLE] = "stripped_jungle_log_side", [T_STRIPPED_JUNGLE_TOP] = "stripped_jungle_log_top",
    [T_JUNGLE_PLANKS] = "jungle_planks", [T_JUNGLE_LEAVES] = "jungle_leaves", [T_JUNGLE_SAPLING] = "jungle_sapling",
    [T_JUNGLE_DOOR_LOW] = "jungle_door_bottom", [T_JUNGLE_DOOR_TOP] = "jungle_door_top",
    [T_JUNGLE_TRAPDOOR] = "jungle_trapdoor", [T_JUNGLE_SIGN] = "jungle_sign", [T_ACACIA_SIDE] = "acacia_log_side",
    [T_ACACIA_LOG_TOP] = "acacia_log_top", [T_STRIPPED_ACACIA] = "stripped_acacia_log_side",
    [T_STRIPPED_ACACIA_TOP] = "stripped_acacia_log_top", [T_ACACIA_PLANKS] = "acacia_planks",
    [T_ACACIA_LEAVES] = "acacia_leaves", [T_ACACIA_SAPLING] = "acacia_sapling",
    [T_ACACIA_DOOR_LOW] = "acacia_door_bottom", [T_ACACIA_DOOR_TOP] = "acacia_door_top",
    [T_ACACIA_TRAPDOOR] = "acacia_trapdoor", [T_ACACIA_SIGN] = "acacia_sign", [T_DARK_OAK_SIDE] = "dark_oak_log_side",
    [T_DARK_OAK_LOG_TOP] = "dark_oak_log_top", [T_STRIPPED_DARK_OAK] = "stripped_dark_oak_log_side",
    [T_STRIPPED_DARK_OAK_TOP] = "stripped_dark_oak_log_top", [T_DARK_OAK_PLANKS] = "dark_oak_planks",
    [T_DARK_OAK_LEAVES] = "dark_oak_leaves", [T_DARK_OAK_SAPLING] = "dark_oak_sapling",
    [T_DARK_OAK_DOOR_LOW] = "dark_oak_door_bottom", [T_DARK_OAK_DOOR_TOP] = "dark_oak_door_top",
    [T_DARK_OAK_TRAPDOOR] = "dark_oak_trapdoor", [T_DARK_OAK_SIGN] = "dark_oak_sign",
    [T_BIRCH_TRAPDOOR] = "birch_trapdoor", [T_BIRCH_SIGN] = "birch_sign", [T_SPRUCE_TRAPDOOR] = "spruce_trapdoor",
    [T_SPRUCE_SIGN] = "spruce_sign", [T_VINE] = "vine", [T_LILY_PAD] = "lily_pad", [T_COCOA] = "cocoa_1",
    [T_COCOA + 1] = "cocoa_2", [T_COCOA + 2] = "cocoa_3", [T_SHALE_ORE] = "shale_coal_ore",
    [T_SHALE_ORE + 1] = "shale_iron_ore", [T_SHALE_ORE + 2] = "shale_gold_ore",
    [T_SHALE_ORE + 3] = "shale_diamond_ore", [T_SHALE_ORE + 4] = "shale_lapis_ore",
    [T_SHALE_ORE + 5] = "shale_spark_ore", [T_SHALE_ORE + 6] = "shale_copper_ore",
    [T_SHALE_ORE + 7] = "shale_emerald_ore", [T_SHALE_ORE + 8] = "shale_nitre_vein",
    [T_BONE_SIDE] = "bone_block_side", [T_BONE_TOP] = "bone_block_top", [T_MYCELIUM_TOP] = "mycelium_top",
    [T_MYCELIUM_SIDE] = "mycelium_side", [T_PACKED_ICE] = "packed_ice", [T_POPPY] = "poppy",
    [T_BLUE_ORCHID] = "blue_orchid", [T_ALLIUM] = "allium", [T_AZURE_BLUET] = "azure_bluet",
    [T_RED_TULIP] = "red_tulip", [T_ORANGE_TULIP] = "orange_tulip", [T_WHITE_TULIP] = "white_tulip",
    [T_PINK_TULIP] = "pink_tulip", [T_OXEYE_DAISY] = "oxeye_daisy", [T_CORNFLOWER] = "cornflower",
    [T_LILY_OF_THE_VALLEY] = "lily_of_the_valley", [T_TALL_LOW] = "sunflower_bottom",
    [T_TALL_LOW + 1] = "sunflower_top", [T_TALL_LOW + 2] = "lilac_bottom", [T_TALL_LOW + 3] = "lilac_top",
    [T_TALL_LOW + 4] = "rose_bush_bottom", [T_TALL_LOW + 5] = "rose_bush_top", [T_TALL_LOW + 6] = "peony_bottom",
    [T_TALL_LOW + 7] = "peony_top", [T_TALL_LOW + 8] = "long_grass_bottom", [T_TALL_LOW + 9] = "long_grass_top",
    [T_TALL_LOW + 10] = "large_fern_bottom", [T_TALL_LOW + 11] = "large_fern_top", [T_LEAF_LITTER] = "leaf_litter_1",
    [T_LEAF_LITTER + 1] = "leaf_litter_2", [T_LEAF_LITTER + 2] = "leaf_litter_3",
    [T_LEAF_LITTER + 3] = "leaf_litter_4", [T_WILDFLOWERS] = "wildflowers_1", [T_WILDFLOWERS + 1] = "wildflowers_2",
    [T_WILDFLOWERS + 2] = "wildflowers_3", [T_WILDFLOWERS + 3] = "wildflowers_4", [T_BUSH] = "bush",
    [T_FIREFLY_BUSH] = "firefly_bush", [T_CACTUS_FLOWER] = "cactus_flower", [T_SHORT_DRY_GRASS] = "short_dry_grass",
    [T_TALL_DRY_GRASS] = "tall_dry_grass", [T_BERRY_BUSH] = "sweet_berry_bush_1",
    [T_BERRY_BUSH + 1] = "sweet_berry_bush_2", [T_BERRY_BUSH + 2] = "sweet_berry_bush_3",
    [T_BERRY_BUSH + 3] = "sweet_berry_bush_4", [T_BAMBOO] = "bamboo", [T_POWDER_SNOW] = "powder_snow",
    [T_CAMPFIRE_TOP] = "campfire_top_lit", [T_CAMPFIRE_OUT_TOP] = "campfire_top_out",
    [T_CAMPFIRE_SIDE] = "campfire_side", [T_GRAVE] = "grave_side", [T_GRAVE_TOP] = "grave_top",
    [T_RUBY_ORE] = "ruby_ore", [T_TUNGSTEN_ORE] = "tungsten_ore",   /* 1.9.8 */
    [T_WATER_FLOW] = "water_flow", [T_LAVA_FLOW] = "lava_flow",
};
static const char *const ITEM_FILE[I_END - I_STICK] = {
    [I_STICK - I_STICK] = "stick", [I_COAL - I_STICK] = "coal", [I_CHARCOAL - I_STICK] = "charcoal",
    [I_IRON_INGOT - I_STICK] = "iron_ingot", [I_APPLE - I_STICK] = "apple",
    [I_WOOD_PICK - I_STICK] = "wooden_pickaxe", [I_WOOD_SHOVEL - I_STICK] = "wooden_shovel", [I_WOOD_SWORD - I_STICK] = "wooden_sword",
    [I_IRON_PICK - I_STICK] = "iron_pickaxe", [I_IRON_SHOVEL - I_STICK] = "iron_shovel", [I_IRON_SWORD - I_STICK] = "iron_sword",
    [I_GOLD_INGOT - I_STICK] = "gold_ingot", [I_DIAMOND - I_STICK] = "diamond", [I_BUCKET - I_STICK] = "bucket",
    [I_WATER_BUCKET - I_STICK] = "water_bucket", [I_LAVA_BUCKET - I_STICK] = "lava_bucket",
    [I_DIAMOND_PICK - I_STICK] = "diamond_pickaxe", [I_DIAMOND_SHOVEL - I_STICK] = "diamond_shovel", [I_DIAMOND_SWORD - I_STICK] = "diamond_sword",
    [I_PORKCHOP - I_STICK] = "raw_porkchop", [I_COOKED_PORKCHOP - I_STICK] = "cooked_porkchop",
    [I_LEATHER - I_STICK] = "leather", [I_FEATHER - I_STICK] = "feather", [I_STRING - I_STICK] = "string",
    [I_BONE - I_STICK] = "bone", [I_ARROW - I_STICK] = "arrow",
    [I_BOW - I_STICK] = "bow", [I_FLINT - I_STICK] = "flint", [I_SHEARS - I_STICK] = "shears",
    [I_EGG - I_STICK] = "egg", [I_MILK_BUCKET - I_STICK] = "milk_bucket", [I_SADDLE - I_STICK] = "saddle",
    [I_SLIMEBALL - I_STICK] = "slimeball", [I_INK_SAC - I_STICK] = "ink_sac", [I_REDSTONE - I_STICK] = "spark_dust",
    [I_FLINT_STEEL - I_STICK] = "flint_and_steel", [I_GLOWSTONE_DUST - I_STICK] = "lanternstone_dust",
    [I_PAPER - I_STICK] = "paper", [I_SUGAR - I_STICK] = "sugar", [I_BOWL - I_STICK] = "bowl",
    [I_MUSHROOM_STEW - I_STICK] = "mushroom_stew", [I_CLAY_BALL - I_STICK] = "clay_ball",
    [I_BRICK - I_STICK] = "brick", [I_LAPIS - I_STICK] = "lapis_lazuli", [I_SNOWBALL - I_STICK] = "snowball",
    [I_LEATHER_HELMET - I_STICK] = "leather_cap", [I_LEATHER_CHEST - I_STICK] = "leather_tunic",
    [I_LEATHER_LEGS - I_STICK] = "leather_pants", [I_LEATHER_BOOTS - I_STICK] = "leather_boots",
    [I_IRON_HELMET - I_STICK] = "iron_helmet", [I_IRON_CHEST - I_STICK] = "iron_chestplate",
    [I_IRON_LEGS - I_STICK] = "iron_leggings", [I_IRON_BOOTS - I_STICK] = "iron_boots",
    [I_DIAMOND_HELMET - I_STICK] = "diamond_helmet", [I_DIAMOND_CHEST - I_STICK] = "diamond_chestplate",
    [I_DIAMOND_LEGS - I_STICK] = "diamond_leggings", [I_DIAMOND_BOOTS - I_STICK] = "diamond_boots",
    [I_SEEDS - I_STICK] = "seeds",
    [I_WHEAT - I_STICK] = "wheat", [I_BREAD - I_STICK] = "bread", [I_BOOK - I_STICK] = "book",
    [I_FISHING_ROD - I_STICK] = "fishing_rod", [I_RAW_FISH - I_STICK] = "raw_fish",
    [I_COOKED_FISH - I_STICK] = "cooked_fish", [I_GOLDEN_APPLE - I_STICK] = "golden_apple",
    [I_COMPASS - I_STICK] = "compass", [I_CLOCK - I_STICK] = "clock", [I_MAP - I_STICK] = "map",
    [I_ROSE_RED - I_STICK] = "red_dye", [I_CACTUS_GREEN - I_STICK] = "green_dye",
    [I_PURPLE_DYE - I_STICK] = "purple_dye", [I_CYAN_DYE - I_STICK] = "cyan_dye",
    [I_LIGHT_GRAY_DYE - I_STICK] = "light_gray_dye", [I_GRAY_DYE - I_STICK] = "gray_dye",
    [I_PINK_DYE - I_STICK] = "pink_dye", [I_LIME_DYE - I_STICK] = "lime_dye",
    [I_DANDELION_YELLOW - I_STICK] = "yellow_dye", [I_LIGHT_BLUE_DYE - I_STICK] = "light_blue_dye",
    [I_MAGENTA_DYE - I_STICK] = "magenta_dye", [I_ORANGE_DYE - I_STICK] = "orange_dye",
    [I_BONE_MEAL - I_STICK] = "bone_meal", [I_COCOA_BEANS - I_STICK] = "cocoa_beans", [I_COOKIE - I_STICK] = "cookie",
    [I_BOAT - I_STICK] = "oak_boat", [I_MINECART - I_STICK] = "minecart",
    [I_STORAGE_MINECART - I_STICK] = "storage_minecart", [I_POWERED_MINECART - I_STICK] = "powered_minecart",
    [I_DISC_13 - I_STICK] = "music_disc_dusk", [I_DISC_CAT - I_STICK] = "music_disc_lantern",
    [I_RAW_IRON - I_STICK] = "raw_iron", [I_RAW_GOLD - I_STICK] = "raw_gold", [I_RAW_COPPER - I_STICK] = "raw_copper",
    [I_COPPER_INGOT - I_STICK] = "copper_ingot", [I_EMERALD - I_STICK] = "emerald", [I_NITRE - I_STICK] = "nitre",
    [I_AMETHYST_SHARD - I_STICK] = "amethyst_shard", [I_SPYGLASS - I_STICK] = "spyglass",
    [I_BIRCH_BOAT - I_STICK] = "birch_boat", [I_SPRUCE_BOAT - I_STICK] = "spruce_boat",
    [I_JUNGLE_BOAT - I_STICK] = "jungle_boat", [I_ACACIA_BOAT - I_STICK] = "acacia_boat",
    [I_DARK_OAK_BOAT - I_STICK] = "dark_oak_boat", [I_OAK_CHEST_BOAT - I_STICK] = "oak_chest_boat",
    [I_BIRCH_CHEST_BOAT - I_STICK] = "birch_chest_boat", [I_SPRUCE_CHEST_BOAT - I_STICK] = "spruce_chest_boat",
    [I_JUNGLE_CHEST_BOAT - I_STICK] = "jungle_chest_boat", [I_ACACIA_CHEST_BOAT - I_STICK] = "acacia_chest_boat",
    [I_DARK_OAK_CHEST_BOAT - I_STICK] = "dark_oak_chest_boat", [I_SWEET_BERRIES - I_STICK] = "sweet_berries",
    [I_VENISON - I_STICK] = "raw_venison", [I_COOKED_VENISON - I_STICK] = "cooked_venison",
    [I_POWDER_SNOW_BUCKET - I_STICK] = "powder_snow_bucket", [I_FANG - I_STICK] = "fang",
    [I_GOLD_NUGGET - I_STICK] = "gold_nugget", [I_SPOILED_MEAT - I_STICK] = "spoiled_meat",
    /* 1.9.8 */
    [I_COPPER_PICK - I_STICK] = "copper_pickaxe", [I_COPPER_SHOVEL - I_STICK] = "copper_shovel", [I_COPPER_SWORD - I_STICK] = "copper_sword",
    [I_TUNGSTEN_PICK - I_STICK] = "tungsten_pickaxe", [I_TUNGSTEN_SHOVEL - I_STICK] = "tungsten_shovel", [I_TUNGSTEN_SWORD - I_STICK] = "tungsten_sword",
    [I_WOOD_SAW - I_STICK] = "wooden_saw", [I_COPPER_SAW - I_STICK] = "copper_saw", [I_IRON_SAW - I_STICK] = "iron_saw",
    [I_TUNGSTEN_SAW - I_STICK] = "tungsten_saw", [I_DIAMOND_SAW - I_STICK] = "diamond_saw",
    [I_WOOD_HELMET - I_STICK] = "wooden_helmet", [I_WOOD_CHEST - I_STICK] = "wooden_chestplate",
    [I_WOOD_LEGS - I_STICK] = "wooden_leggings", [I_WOOD_BOOTS - I_STICK] = "wooden_boots",
    [I_COPPER_HELMET - I_STICK] = "copper_helmet", [I_COPPER_CHEST - I_STICK] = "copper_chestplate",
    [I_COPPER_LEGS - I_STICK] = "copper_leggings", [I_COPPER_BOOTS - I_STICK] = "copper_boots",
    [I_TUNGSTEN_HELMET - I_STICK] = "tungsten_helmet", [I_TUNGSTEN_CHEST - I_STICK] = "tungsten_chestplate",
    [I_TUNGSTEN_LEGS - I_STICK] = "tungsten_leggings", [I_TUNGSTEN_BOOTS - I_STICK] = "tungsten_boots",
    [I_GOLD_CROWN - I_STICK] = "gold_crown", [I_FLARE - I_STICK] = "signal_flare", [I_RUBY - I_STICK] = "ruby",
    [I_RAW_TUNGSTEN - I_STICK] = "raw_tungsten", [I_TUNGSTEN_INGOT - I_STICK] = "tungsten_ingot", [I_ECTOPLASM - I_STICK] = "ectoplasm",
};

const char *pic_name(int pic, char buf[48])
{
    if (pic < 0 || pic >= PIC_COUNT) buf[0] = 0;
    else if (pic < PIC_ITEM) snprintf(buf, 48, "blocks/%s", TEX_FILE[pic] ? TEX_FILE[pic] : "");
    else if (pic < PIC_SUN) snprintf(buf, 48, "items/%s", ITEM_FILE[pic - PIC_ITEM] ? ITEM_FILE[pic - PIC_ITEM] : "");
    else if (pic < PIC_CRACK) snprintf(buf, 48, "sky/%s", pic == PIC_SUN ? "sun" : "moon");
    else snprintf(buf, 48, "sky/crack_%d", pic - PIC_CRACK + 1);
    return buf;
}

int pic_find(const char *name)
{
    char b[48];
    int i, from = 0, to = PIC_COUNT;
    if (!strncmp(name, "blocks/", 7)) to = PIC_ITEM;
    else if (!strncmp(name, "items/", 6)) { from = PIC_ITEM; to = PIC_SUN; }
    else if (!strncmp(name, "sky/", 4)) from = PIC_SUN;
    else return -1;
    for (i = from; i < to; i++) if (!strcmp(pic_name(i, b), name)) return i;
    return -1;
}

/* ---------------------------------------------------------------- pictures made from others */
enum { MK_NONE, MK_TURN, MK_LEFT, MK_RIGHT, MK_WIRE };   /* MK_TURN + how: 0 as it is, 1 half round, 2 east, 3 west */
static int made_from(int pic, int *src, int *how)
{
    static const uint8_t UP[3] = { T_TORCH, T_RTORCH_ON, T_RTORCH_OFF };
    *how = 0;
    if (pic == T_WATER_FLOW || pic == T_LAVA_FLOW) { *src = pic == T_WATER_FLOW ? T_WATER : T_LAVA; return MK_TURN; }   /* 1.9.8 */
    if (pic >= T_BED_TOP && pic < T_BED_TOP + 8) { *src = pic < T_BED_TOP + 4 ? T_BED_FOOT : T_BED_HEAD; *how = (pic - T_BED_TOP) & 3; return MK_TURN; }
    if (pic >= T_REPEATER && pic < T_REPEATER + 8 && ((pic - T_REPEATER) & 3)) {
        *how = (pic - T_REPEATER) & 3; *src = pic - *how;
        return MK_TURN;
    }
    if (pic >= T_TORCH_LEAN && pic <= T_RTORCH_OFF_LEAN_R) { *src = UP[(pic - T_TORCH_LEAN) / 2]; return (pic - T_TORCH_LEAN) & 1 ? MK_RIGHT : MK_LEFT; }
    if (pic >= T_WIRE_J_OFF && pic < T_WIRE_J_ON) { *src = T_WIRE_OFF; *how = pic - T_WIRE_J_OFF; return MK_WIRE; }
    if (pic >= T_WIRE_J_ON && pic < T_WIRE_J_ON + 16) { *src = T_WIRE_ON; *how = pic - T_WIRE_J_ON; return MK_WIRE; }
    return MK_NONE;
}
int pic_from(int pic)
{
    int s, h;
    if (pic == T_WIRE_J_OFF || pic == T_WIRE_J_ON) return -1;   /* the dot itself: a picture of its own */
    return made_from(pic, &s, &h) ? s : -1;
}

/* where dot (x, y) of a made picture comes from in its source, n dots across; -1 none; 1 << 20 added: from the dust's
 * own dot picture (T_WIRE_J_...), where the wire has no arm */
#define FROM_DOT (1 << 20)
static int made_at(int kind, int how, int n, int x, int y)
{
    int dx = 2 * x + 1 - n, dy = 2 * y + 1 - n, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    switch (kind) {
    case MK_TURN: return how == 0 ? y * n + x : how == 1 ? (n - 1 - y) * n + n - 1 - x : how == 2 ? x * n + n - 1 - y : (n - 1 - x) * n + y;
    case MK_LEFT: return x + n / 4 < n ? y * n + x + n / 4 : -1;
    case MK_RIGHT: return x >= n / 4 ? y * n + x - n / 4 : -1;
    default:                                             /* an arm each way it's joined: north, south, west, east */
        if (ax == ay) return y * n + x;
        return y * n + x + ((how & (ay > ax ? (dy < 0 ? 1 : 2) : (dx < 0 ? 4 : 8))) ? 0 : FROM_DOT);
    }
}

/* ---------------------------------------------------------------- the looks */
static void main_pixels(int pic, uint16_t out[256])
{
    if (pic < PIC_ITEM) tex_generate(pic, out);
    else if (pic < PIC_SUN) item_icon((item_t)(I_STICK + pic - PIC_ITEM), out);
    else if (pic < PIC_CRACK) sky_texture(pic - PIC_SUN, out);
    else crack_tex(pic - PIC_CRACK, out);
}

static uint16_t to555(uint32_t p) { return (uint16_t)(0x8000 | ((p >> 19 & 31) << 10) | ((p >> 11 & 31) << 5) | (p >> 3 & 31)); }

/* a pack's picture at 16 x 16: a larger one's dots averaged in squares, those at least half full drawn */
static void to16(const uint32_t *px, int size, uint16_t out[256])
{
    int k = size / 16, x, y, i, j;
    if (size < 16) { for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) { uint32_t p = px[(y / 2) * 8 + x / 2]; out[y * 16 + x] = p >> 24 >= 128 ? to555(p) : 0; } return; }
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        uint32_t c[3] = { 0, 0, 0 }, n = 0;
        for (j = 0; j < k; j++) for (i = 0; i < k; i++) {
            uint32_t p = px[(y * k + j) * size + x * k + i];
            if (p >> 24 < 128) continue;
            c[0] += p & 255; c[1] += p >> 8 & 255; c[2] += p >> 16 & 255; n++;
        }
        out[y * 16 + x] = n * 2 >= (uint32_t)(k * k) ? to555(c[0] / n | (c[1] / n) << 8 | (c[2] / n) << 16) : 0;
    }
}

static const Vxp *saved;                                /* for LOOK_SAVED */

/* the picture itself, only if the look has it */
static int own16(int look, const Pack *p, int pic, uint16_t out[256])
{
    switch (look) {
    case LOOK_CLASSIC:
        if (!classic_has(pic)) return classic_new(pic, out);   /* 1.9.8 */
        if (pic < PIC_ITEM) classic_tex(pic, out);
        else if (pic < PIC_SUN) classic_icon((item_t)(I_STICK + pic - PIC_ITEM), out);
        else if (pic < PIC_CRACK) classic_sky(pic - PIC_SUN, out);
        else classic_crack(pic - PIC_CRACK, out);
        return 1;
    case LOOK_RETRO: {
        uint16_t s[64];
        int i;
        if (!retro_pic(pic, s)) return 0;
        for (i = 0; i < 256; i++) out[i] = s[(i >> 5) * 8 + (i & 15) / 2];
        return 1;
    }
    case LOOK_PACK:
        if (!p || !p->pic[pic].px) return 0;
        to16(p->pic[pic].px, p->pic[pic].size, out);
        return 1;
    case LOOK_SAVED: return vxp_pixels(saved, pic, out);
    default: main_pixels(pic, out); return 1;
    }
}

void look_pixels(int look, const Pack *p, int pic, uint16_t out[256])
{
    static uint16_t a[256], b[256];
    int src, how, kind, i, holes = 0;
    if (pic < 0 || pic >= PIC_COUNT) pic = 0;
    if (look == LOOK_MAIN) { main_pixels(pic, out); return; }
    if (!own16(look, p, pic, out)) {
        int dot = 0;
        kind = made_from(pic, &src, &how);
        if (!kind || !own16(look, p, src, a)) { main_pixels(pic, out); return; }
        if (kind == MK_WIRE) dot = own16(look, p, pic - how, b);   /* a pack with no dot picture: its cross everywhere */
        for (i = 0; i < 256; i++) {
            int at = made_at(kind, how, 16, i & 15, i >> 4);
            out[i] = at < 0 ? 0 : at & FROM_DOT && dot ? b[at & 255] : a[at & 255];
        }
    }
    for (i = 0; i < 256; i++) holes += !(out[i] & 0x8000);
    if (!holes) return;
    main_pixels(pic, a);                                /* solid in the main set: solid here, the main set's dots in the holes */
    for (i = 0; i < 256; i++) if (!(a[i] & 0x8000)) return;
    for (i = 0; i < 256; i++) if (!(out[i] & 0x8000)) out[i] = a[i];
}

/* ---------------------------------------------------------------- the one in use */
static int cur;
static const Pack *cur_pack;
static uint32_t rev = 1;

void pack_use(int look, const Pack *p)
{
    cur = look == LOOK_PACK && !p ? LOOK_MAIN : look;
    cur_pack = cur == LOOK_PACK ? p : NULL;
    rev++;
}
void pack_use_saved(const Vxp *v) { saved = v; pack_use(v ? LOOK_SAVED : LOOK_MAIN, NULL); }
int pack_look(void) { return cur; }
const Pack *pack_worn(void) { return cur_pack; }
int pack_coat(int skin, int kind, uint16_t out[SKIN_W * SKIN_H]) { return look_coat(cur, cur_pack, coat_of(skin, kind), out); }   /* 1.9.8 */
int vxp_coat(const Vxp *v, int c, uint8_t px[SKIN_W * SKIN_H], uint16_t pal[16])
{
    const uint8_t *r;
    int i;
    if (!v) v = saved;
    if (!v || c < 0 || c >= COATS || v->coat[c] < 0) return 0;
    r = v->skin + v->coat[c] * VXP_COAT;
    for (i = 0; i < 16; i++) pal[i] = (uint16_t)(r[4 + i * 2] | r[5 + i * 2] << 8);
    for (i = 0; i < SKIN_W * SKIN_H; i++) px[i] = r[36 + i / 2] >> (i % 2 * 4) & 15;
    return 1;
}
uint32_t pack_rev(void) { return rev; }
void pack_pixels(int pic, uint16_t out[256]) { look_pixels(cur, cur_pack, pic, out); }
void pack_tex(int t, uint16_t out[256]) { pack_pixels((unsigned)t < T_COUNT ? t : 0, out); }
void pack_icon(item_t it, uint16_t out[256])
{
    if (it >= I_STICK && it < I_END) pack_pixels(PIC_ITEM + it - I_STICK, out);
    else memset(out, 0, 256 * sizeof(uint16_t));
}

/* 1.9.8: a piece of copper armor part way green (stage 1 to 3): the main look has drawings of it, any other look's own
 * picture turns green by as much */
void pack_armor(item_t it, int stage, uint16_t out[256])
{
    int i;
    if (cur == LOOK_MAIN || !own16(cur, cur_pack, PIC_ITEM + it - I_STICK, out)) { item_armor_icon(it, stage, out); return; }
    for (i = 0; i < 256; i++) {
        int r = out[i] & 31, g = out[i] >> 5 & 31, b = out[i] >> 10 & 31, l = (r * 3 + g * 5 + b) / 9, k = stage * 10;
        if (!(out[i] & 0x8000)) continue;
        r += (l * 19 / 32 - r) * k / 32; g += (l * 38 / 32 - g) * k / 32; b += (l * 30 / 32 - b) * k / 32;
        out[i] = (uint16_t)(0x8000 | (b > 31 ? 31 : b) << 10 | (g > 31 ? 31 : g) << 5 | (r > 31 ? 31 : r));
    }
}

/* a worn-out tool: Classic's is Classic's; a pack's or Retro's is its tool snapped off short, when it draws one along
 * the usual line, the handle low on the left; anything else as the main set does it */
void pack_stub(item_t it, uint16_t out[256])
{
    const ItemInfo *t = item_info(it);
    int pic = PIC_ITEM + it - I_STICK, i, n = 0, head;
    if (cur == LOOK_CLASSIC && it >= I_STICK && it < I_END && classic_has(pic)) { classic_stub(it, out); return; }
    if (cur == LOOK_MAIN || !t || it < I_STICK || it >= I_END || !own16(cur, cur_pack, pic, out)) { item_stub_icon(it, out); return; }
    head = t->tool == TOOL_PICK || t->tool == TOOL_SAW || t->tool == TOOL_SHOVEL || t->tool == TOOL_SWORD;
    for (i = 0; i < 256; i++) {
        int x = i & 15, y = i >> 4, u = x / 2 * 2 - y / 2 * 2;   /* cut in steps of two dots, so an 8 x 8 picture keeps its size of dot */
        if (!(out[i] & 0x8000)) continue;
        if (head && (u > 2 || (t->tool == TOOL_PICK && u > -9 && (x + y < 11 || x + y > 20)))) out[i] = 0;
        else if (!head) out[i] = (uint16_t)(0x8000 | (((out[i] >> 1) & 0x3DEF) + ((out[i] >> 2) & 0x1CE7)));   /* three quarters as bright */
        n += (out[i] & 0x8000) != 0;
    }
    if (n < 8) item_stub_icon(it, out);
}

int pal_join(PackPal *pal, int *pals, int most, const uint16_t *px, int len)
{
    uint16_t c[16];
    uint32_t has = 0;
    int i, k, n = 0, clear = 0, best = -1, least = 99;
    for (i = 0; i < len; i++) {
        uint16_t v = px[i] & 0x7FFF;
        if (!(px[i] & 0x8000)) { clear = 1; continue; }
        if (n && c[n - 1] == v) continue;
        for (k = 0; k < n && c[k] != v; k++) { }
        if (k < n) continue;
        if (n == 16) return -1;
        c[n++] = v;
        has |= 1u << ((v ^ v >> 5 ^ v >> 10) & 31);
    }
    if (n + clear > 16) return -1;
    for (i = 0; i < *pals; i++) {
        PackPal *p = &pal[i];
        uint32_t d = has & ~p->has;                      /* colours surely not in it */
        int more = 0;
        if (p->clear != clear) continue;
        for (; d; d &= d - 1) more++;
        if (p->n + more > 16 || more >= least) continue;
        for (more = 0, k = 0; k < n; k++) {
            int j = clear;
            while (j < p->n && p->c[j] != c[k]) j++;
            more += j == p->n;
        }
        if (p->n + more > 16 || more >= least) continue;
        least = more; best = i;
        if (!more) return best;
    }
    if (best < 0) {
        if (*pals >= most) return -1;
        best = (*pals)++;
        memset(&pal[best], 0, sizeof(pal[best]));
        pal[best].clear = pal[best].n = (uint8_t)clear;
    }
    for (k = 0; k < n; k++) {
        PackPal *p = &pal[best];
        int j = clear;
        while (j < p->n && p->c[j] != c[k]) j++;
        if (j == p->n) p->c[p->n++] = c[k];
    }
    pal[best].has |= has;
    return best;
}

#ifndef __NDS__
int pack_full(int pic, const uint8_t **px)
{
    static uint32_t buf[PACK_BIG * PACK_BIG];
    static uint16_t a[256];
    const PackPic *s, *dot = NULL;
    int src = pic, how = 0, kind = MK_NONE, n, i, solid = 1;
    if (cur != LOOK_PACK || pic < 0 || pic >= PIC_COUNT) return 0;
    if (!cur_pack->pic[pic].px) {
        kind = made_from(pic, &src, &how);
        if (!kind || !cur_pack->pic[src].px) return 0;
        if (kind == MK_WIRE) { dot = &cur_pack->pic[pic - how]; if (!dot->px || dot->size != cur_pack->pic[src].size) dot = NULL; }
    }
    s = &cur_pack->pic[src];
    n = s->size;
    if (n < 8 || n > PACK_BIG) return 0;
    main_pixels(pic, a);
    for (i = 0; i < 256; i++) solid &= a[i] >> 15;
    for (i = 0; i < n * n; i++) {
        int at = kind ? made_at(kind, how, n, i % n, i / n) : i;
        uint32_t p = at < 0 ? 0 : at & FROM_DOT && dot ? dot->px[at & ~FROM_DOT] : s->px[at & ~FROM_DOT];
        if (p >> 24 >= 128) p |= 0xFF000000u;
        else if (solid) {
            uint16_t c = a[(i / n * 16 / n) * 16 + i % n * 16 / n];
            p = 0xFF000000u | (uint32_t)((c >> 10 & 31) * 255 / 31) << 16 | (uint32_t)((c >> 5 & 31) * 255 / 31) << 8 | (uint32_t)((c & 31) * 255 / 31);
        } else p = 0;
        ((uint8_t *)&buf[i])[0] = (uint8_t)p; ((uint8_t *)&buf[i])[1] = (uint8_t)(p >> 8);
        ((uint8_t *)&buf[i])[2] = (uint8_t)(p >> 16); ((uint8_t *)&buf[i])[3] = (uint8_t)(p >> 24);
    }
    *px = (const uint8_t *)buf;
    return n;
}
#endif
