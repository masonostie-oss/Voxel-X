/* 1.7.1: one row for each land: what grows there and how much, its colours, whether snow falls, whether rain falls,
 * whether wolves live there. The surface, the trees, the plants, the colours, the weather and the creatures all read
 * it, where they each kept a list of their own before. The rows of Beta's lands hold exactly what those lists held,
 * so terrains 1 to 9 make the same land.
 * SPDX-License-Identifier: MIT */
#include "core.h"

#define G LF_GRASSY
#define S LF_SNOWY
#define W LF_WOLVES
#define D LF_DRY
const Land LANDS[LAND_ALL] = {
    /*                              name                flags   trees grass flowers  grass rgb           leaves rgb          base  mix */
    [BIOME_PLAINS]          = { "Plains",           G,          3, 300, 15, { { 134, 186,  82 }, {  96, 158,  50 } }, BIOME_PLAINS, MIX_BETA },
    [BIOME_FOREST]          = { "Forest",           G | W,     60, 110, 15, { { 112, 178,  70 }, {  80, 150,  46 } }, BIOME_FOREST, MIX_BETA },
    [BIOME_DESERT]          = { "Desert",           D,          0,   0,  0, { { 190, 182,  88 }, { 168, 162,  60 } }, BIOME_DESERT, MIX_BETA },
    [BIOME_SNOWY]           = { "Snowy",            G | S | W,  0,   0,  0, { { 126, 178, 150 }, {  94, 156, 122 } }, BIOME_SNOWY, MIX_BETA },
    [BIOME_MOUNTAINS]       = { "Mountains",        G,          0,   0,  0, { { 122, 168, 108 }, {  92, 144,  84 } }, BIOME_MOUNTAINS, MIX_BETA },
    [BIOME_OCEAN]           = { "Ocean",            0,          0,   0,  0, { { 128, 184,  86 }, {  92, 156,  54 } }, BIOME_OCEAN, MIX_BETA },
    [BIOME_RAINFOREST]      = { "Rainforest",       G,         70, 300,  8, { {  74, 172,  46 }, {  48, 148,  28 } }, BIOME_RAINFOREST, MIX_BETA },
    [BIOME_SWAMP]           = { "Swamp",            G,         30,  90,  0, { { 104, 122,  58 }, {  80, 102,  42 } }, BIOME_SWAMP, MIX_BETA },
    [BIOME_SEASONAL_FOREST] = { "Seasonal forest",  G,         40, 140, 25, { { 150, 188,  66 }, { 118, 166,  40 } }, BIOME_SEASONAL_FOREST, MIX_BETA },
    [BIOME_SAVANNA]         = { "Savanna",          G,          4, 330,  8, { { 184, 180,  84 }, { 160, 158,  58 } }, BIOME_SAVANNA, MIX_BETA },
    [BIOME_SHRUBLAND]       = { "Shrubland",        G,         10, 160, 15, { { 162, 178,  84 }, { 138, 156,  58 } }, BIOME_SHRUBLAND, MIX_BETA },
    [BIOME_TAIGA]           = { "Taiga",            G | S | W, 55, 110,  0, { { 108, 164, 128 }, {  80, 140, 104 } }, BIOME_TAIGA, MIX_BETA },
    [BIOME_TUNDRA]          = { "Tundra",           G | S,      6,  30,  0, { { 124, 170, 148 }, {  96, 148, 124 } }, BIOME_TUNDRA, MIX_BETA },
    [BIOME_ICE_DESERT]      = { "Ice desert",       S,          0,   0,  0, { { 136, 176, 162 }, { 106, 154, 138 } }, BIOME_ICE_DESERT, MIX_BETA },
    [BIOME_RIVER]           = { "River",            0,          0,   0,  0, { { 128, 184,  86 }, {  92, 156,  54 } }, BIOME_RIVER, MIX_BETA },
    [BIOME_BEACH]           = { "Beach",            0,          0,   0,  0, { { 140, 186,  84 }, { 104, 160,  52 } }, BIOME_BEACH, MIX_BETA },
    /* 1.7.2: terrain 10's */
    [LAND_MEADOW]           = { "Meadow",           G,          1, 420, 60, { { 120, 196,  96 }, {  90, 168,  64 } }, BIOME_PLAINS, MIX_OAK },
    [LAND_SUNFLOWER_PLAINS] = { "Sunflower plains", G,          2, 320, 30, { { 140, 190,  80 }, { 100, 162,  48 } }, BIOME_PLAINS, MIX_OAK },
    [LAND_FLOWER_FOREST]    = { "Flower forest",    G | W,     30, 120, 120, { { 118, 184,  74 }, {  84, 156,  48 } }, BIOME_FOREST, MIX_FOREST },
    [LAND_BIRCH_FOREST]     = { "Birch forest",     G | W,     55, 110, 15, { { 128, 182,  78 }, { 108, 164,  64 } }, BIOME_FOREST, MIX_BIRCH },
    [LAND_TALL_BIRCH]       = { "Tall birch forest", G | W,    60, 110, 15, { { 124, 180,  76 }, { 104, 162,  62 } }, BIOME_FOREST, MIX_TALL_BIRCH },
    [LAND_DARK_FOREST]      = { "Dark forest",      G | W,     85,  60,  5, { {  90, 150,  56 }, {  62, 124,  36 } }, BIOME_FOREST, MIX_DARK },
    [LAND_JUNGLE]           = { "Jungle",           G,         65, 300,  8, { {  70, 176,  40 }, {  44, 152,  24 } }, BIOME_RAINFOREST, MIX_JUNGLE },
    [LAND_SPARSE_JUNGLE]    = { "Sparse jungle",    G,         20, 320,  8, { {  88, 178,  50 }, {  60, 154,  32 } }, BIOME_RAINFOREST, MIX_JUNGLE },
    [LAND_BAMBOO_JUNGLE]    = { "Bamboo jungle",    G,         35, 260,  8, { {  80, 180,  44 }, {  54, 156,  28 } }, BIOME_RAINFOREST, MIX_BAMBOO },
    [LAND_SAVANNA_PLATEAU]  = { "Savanna plateau",  G,          8, 330,  6, { { 180, 176,  82 }, { 156, 154,  56 } }, BIOME_SAVANNA, MIX_ACACIA },
    [LAND_WINDSWEPT_SAVANNA] = { "Windswept savanna", G,        5, 280,  4, { { 176, 174,  86 }, { 152, 152,  60 } }, BIOME_SAVANNA, MIX_ACACIA },
    [LAND_BADLANDS]         = { "Badlands",         D,          0,   0,  0, { { 168, 140,  86 }, { 150, 128,  66 } }, BIOME_DESERT, MIX_BETA },
    [LAND_WOODED_BADLANDS]  = { "Wooded badlands",  D | G,      8,  60,  0, { { 160, 140,  82 }, { 142, 128,  62 } }, BIOME_DESERT, MIX_OAK },
    [LAND_ERODED_BADLANDS]  = { "Eroded badlands",  D,          0,   0,  0, { { 172, 138,  84 }, { 154, 126,  64 } }, BIOME_DESERT, MIX_BETA },
    [LAND_SNOWY_TAIGA]      = { "Snowy taiga",      G | S | W, 50,  90,  0, { { 112, 160, 140 }, {  84, 136, 114 } }, BIOME_TAIGA, MIX_SPRUCE },
    [LAND_OLD_PINE]         = { "Old pine forest",  G | S | W, 50, 130,  0, { { 104, 154, 104 }, {  76, 130,  80 } }, BIOME_TAIGA, MIX_PINE },
    [LAND_OLD_SPRUCE]       = { "Old spruce forest", G | S | W, 55, 120, 0, { { 100, 152, 108 }, {  72, 128,  84 } }, BIOME_TAIGA, MIX_PINE },
    [LAND_ICE_SPIKES]       = { "Ice spikes",       S,          0,   0,  0, { { 140, 178, 168 }, { 110, 156, 142 } }, BIOME_ICE_DESERT, MIX_BETA },
    [LAND_GROVE]            = { "Grove",            G | S | W, 35,  40,  0, { { 116, 168, 146 }, {  86, 146, 120 } }, BIOME_TAIGA, MIX_SPRUCE },
    [LAND_SNOWY_SLOPES]     = { "Snowy slopes",     S,          0,   0,  0, { { 130, 172, 156 }, { 100, 150, 130 } }, BIOME_TUNDRA, MIX_BETA },
    [LAND_WINDSWEPT_HILLS]  = { "Windswept hills",  G,          4, 120,  6, { { 118, 164, 112 }, {  88, 140,  86 } }, BIOME_MOUNTAINS, MIX_MIXED },
    [LAND_GRAVELLY_HILLS]   = { "Gravelly hills",   G,          2,  60,  4, { { 120, 160, 114 }, {  90, 138,  88 } }, BIOME_MOUNTAINS, MIX_MIXED },
    [LAND_WINDSWEPT_FOREST] = { "Windswept forest", G | W,     40, 100,  6, { { 112, 162, 110 }, {  82, 138,  84 } }, BIOME_MOUNTAINS, MIX_MIXED },
    [LAND_JAGGED_PEAKS]     = { "Jagged peaks",     S,          0,   0,  0, { { 132, 170, 158 }, { 102, 148, 132 } }, BIOME_MOUNTAINS, MIX_BETA },
    [LAND_FROZEN_PEAKS]     = { "Frozen peaks",     S,          0,   0,  0, { { 136, 174, 164 }, { 106, 152, 138 } }, BIOME_MOUNTAINS, MIX_BETA },
    [LAND_STONY_PEAKS]      = { "Stony peaks",      0,          0,   0,  0, { { 126, 166, 112 }, {  96, 142,  88 } }, BIOME_MOUNTAINS, MIX_BETA },
    [LAND_SNOWY_BEACH]      = { "Snowy beach",      S,          0,   0,  0, { { 132, 176, 158 }, { 102, 154, 132 } }, BIOME_BEACH, MIX_BETA },
    [LAND_STONY_SHORE]      = { "Stony shore",      0,          0,   0,  0, { { 126, 176, 100 }, {  92, 152,  70 } }, BIOME_BEACH, MIX_BETA },
    [LAND_FROZEN_RIVER]     = { "Frozen river",     S,          0,   0,  0, { { 128, 172, 154 }, {  98, 150, 128 } }, BIOME_RIVER, MIX_BETA },
    [LAND_MUSHROOM_FIELDS]  = { "Mushroom fields",  G,          0,  40,  0, { {  96, 188,  70 }, {  70, 164,  44 } }, BIOME_PLAINS, MIX_BETA },
    /* 1.9.8: terrain 12's: a green taiga where no snow falls, with stands of giants in it, an autumn wood, and the glacier */
    [LAND_GREEN_TAIGA]      = { "Taiga",            G | W,     50, 120,  4, { { 104, 160,  92 }, {  74, 134,  72 } }, BIOME_TAIGA, MIX_SPRUCE },
    [LAND_GIANT_TAIGA]      = { "Giant taiga",      G | W,     50, 150,  0, { { 100, 154,  88 }, {  70, 128,  68 } }, BIOME_TAIGA, MIX_PINE },
    [LAND_SEASONAL]         = { "Seasonal forest",  G | W,     45, 130, 20, { { 162, 176,  70 }, { 188, 142,  44 } }, BIOME_SEASONAL_FOREST, MIX_FOREST },
    [LAND_GLACIER]          = { "Glacier",          S,          0,   0,  0, { { 140, 178, 168 }, { 110, 156, 142 } }, BIOME_ICE_DESERT, MIX_BETA },
};
#undef S
#undef W
#undef D
#undef G

const Land *land_of(int b) { return &LANDS[b >= 0 && b < LAND_ALL ? b : BIOME_PLAINS]; }

/* 1.9.8: the blueprint's lands: fewer and bigger ones, with what used to be lands of their own as patches in them */
int land_home(int b)
{
    switch (b) {
    case LAND_SUNFLOWER_PLAINS: return BIOME_PLAINS;
    case LAND_FLOWER_FOREST: case LAND_BIRCH_FOREST: case LAND_TALL_BIRCH: return BIOME_FOREST;
    case BIOME_SEASONAL_FOREST: return LAND_SEASONAL;
    case BIOME_RAINFOREST: case LAND_SPARSE_JUNGLE: case LAND_BAMBOO_JUNGLE: return LAND_JUNGLE;
    case LAND_SAVANNA_PLATEAU: return BIOME_SAVANNA;
    case LAND_WOODED_BADLANDS: case LAND_ERODED_BADLANDS: return LAND_BADLANDS;
    case BIOME_TAIGA: case LAND_OLD_PINE: case LAND_OLD_SPRUCE: case BIOME_SNOWY: case BIOME_TUNDRA: return LAND_SNOWY_TAIGA;
    case LAND_GIANT_TAIGA: return LAND_GREEN_TAIGA;
    case BIOME_ICE_DESERT: case LAND_ICE_SPIKES: return LAND_GLACIER;
    case LAND_GRAVELLY_HILLS: case LAND_WINDSWEPT_FOREST: case LAND_WINDSWEPT_SAVANNA: return LAND_WINDSWEPT_HILLS;
    case BIOME_MOUNTAINS: case LAND_JAGGED_PEAKS: case LAND_FROZEN_PEAKS: case LAND_SNOWY_SLOPES: case LAND_GROVE: return LAND_STONY_PEAKS;
    case BIOME_BEACH: case LAND_SNOWY_BEACH: case LAND_STONY_SHORE: case LAND_FROZEN_RIVER: return BIOME_RIVER;
    default: return b >= 0 && b < LAND_ALL ? b : BIOME_PLAINS;
    }
}
const char *land_name(int b)
{
    b = land_home(b);
    return b == LAND_WINDSWEPT_HILLS ? "Highland crags" : b == LAND_STONY_PEAKS ? "Mountain peaks" : b == BIOME_RIVER ? "Rivers and coastlines"
         : b == LAND_SNOWY_TAIGA ? "Snowy taiga and tundra" : b == LAND_GLACIER ? "Glacier and ice spikes" : b == LAND_MUSHROOM_FIELDS ? "Mushroom islands"
         : LANDS[b].name;
}
