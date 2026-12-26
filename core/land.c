/* 1.7.1: one row for each land: what grows there and how much, its colours, whether snow falls, whether rain falls,
 * whether wolves live there. The surface, the trees, the plants, the colours, the weather and the creatures all read
 * it, where they each kept a list of their own before. The rows of Beta's lands hold exactly what those lists held,
 * so terrains 1 to 9 make the same land.
 * SPDX-License-Identifier: MIT */
#include "core.h"

#define G LF_GRASSY
const Land LANDS[LAND_ALL] = {
    /*                              flags                trees grass flowers  grass rgb         leaves rgb */
    [BIOME_PLAINS]          = { "Plains",           G,                     3, 300, 15, { { 134, 186,  82 }, {  96, 158,  50 } } },
    [BIOME_FOREST]          = { "Forest",           G | LF_WOLVES,        60, 110, 15, { { 112, 178,  70 }, {  80, 150,  46 } } },
    [BIOME_DESERT]          = { "Desert",           LF_DRY,                0,   0,  0, { { 190, 182,  88 }, { 168, 162,  60 } } },
    [BIOME_SNOWY]           = { "Snowy",            G | LF_SNOWY | LF_WOLVES, 0, 0, 0, { { 126, 178, 150 }, {  94, 156, 122 } } },
    [BIOME_MOUNTAINS]       = { "Mountains",        G,                     0,   0,  0, { { 122, 168, 108 }, {  92, 144,  84 } } },
    [BIOME_OCEAN]           = { "Ocean",            0,                     0,   0,  0, { { 128, 184,  86 }, {  92, 156,  54 } } },
    [BIOME_RAINFOREST]      = { "Rainforest",       G,                    70, 300,  8, { {  74, 172,  46 }, {  48, 148,  28 } } },
    [BIOME_SWAMP]           = { "Swamp",            G,                    30,  90,  0, { { 104, 122,  58 }, {  80, 102,  42 } } },
    [BIOME_SEASONAL_FOREST] = { "Seasonal forest",  G,                    40, 140, 25, { { 150, 188,  66 }, { 118, 166,  40 } } },
    [BIOME_SAVANNA]         = { "Savanna",          G,                     4, 330,  8, { { 184, 180,  84 }, { 160, 158,  58 } } },
    [BIOME_SHRUBLAND]       = { "Shrubland",        G,                    10, 160, 15, { { 162, 178,  84 }, { 138, 156,  58 } } },
    [BIOME_TAIGA]           = { "Taiga",            G | LF_SNOWY | LF_WOLVES, 55, 110, 0, { { 108, 164, 128 }, {  80, 140, 104 } } },
    [BIOME_TUNDRA]          = { "Tundra",           G | LF_SNOWY,          6,  30,  0, { { 124, 170, 148 }, {  96, 148, 124 } } },
    [BIOME_ICE_DESERT]      = { "Ice desert",       LF_SNOWY,              0,   0,  0, { { 136, 176, 162 }, { 106, 154, 138 } } },
    [BIOME_RIVER]           = { "River",            0,                     0,   0,  0, { { 128, 184,  86 }, {  92, 156,  54 } } },
    [BIOME_BEACH]           = { "Beach",            0,                     0,   0,  0, { { 140, 186,  84 }, { 104, 160,  52 } } },
};
#undef G

const Land *land_of(int b) { return &LANDS[b >= 0 && b < LAND_ALL ? b : BIOME_PLAINS]; }
