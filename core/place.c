/* 1.9.8: terrain 12's small places. One in a hundred or so columns holds a cabin, a lookout, a well, a broken bridge or a
 * beached rowboat, built from the wood and stone of the land it stands in; about as many hold something quiet with
 * nothing to take: a ring of stones, an old fireplace, a broken cart by a drop, a cairn, a fallen log. And what the six kinds of
 * dungeon look like (core/gen6_under.c finds them their spots), and what lies in all their chests.
 *
 * A place lies whole inside one column, so a section only ever asks its own column's, and most columns say no after one
 * hash. The drawings are letters, a string a row, and each letter is looked up in the land's own row of materials: one
 * drawing for every land. A pure function of (seed, position), like all the land. SPDX-License-Identifier: MIT */
#include "gen6_int.h"
#include "sim_int.h"
#include <string.h>

enum { S_PLACE = 7001, S_PLACE2, S_PLACE3, S_AGE, S_DUNP };

/* ---- what each land builds with ---- */
typedef struct { uint8_t wood; bid_t stone, worn, cut, slab, wall, stairs; uint8_t kind; } Look;
enum { LK_WOODS, LK_WET, LK_DRY, LK_HIGH, LK_COLD, LK_CAP, LK_SHORE };
enum { W_OAK, W_BIRCH, W_SPRUCE, W_JUNGLE, W_ACACIA, W_DARK };       /* as WOODS */

static const Look *look_of(int b)
{
    static const Look OAK   = { W_OAK,    B_COBBLE, B_MOSSY_COBBLE, B_STONE_BRICKS, B_COBBLE_SLAB, B_COBBLE_WALL, B_COBBLE_STAIRS, LK_WOODS };
    static const Look BIRCH = { W_BIRCH,  B_ANDESITE, B_COBBLE, B_POLISHED_ANDESITE, B_ANDESITE_SLAB, B_ANDESITE_WALL, B_ANDESITE_STAIRS, LK_WOODS };
    static const Look DARK  = { W_DARK,   B_MOSSY_COBBLE, B_COBBLE, B_MOSSY_STONE_BRICKS, B_MOSSY_COBBLE_SLAB, B_MOSSY_COBBLE_WALL, B_MOSSY_COBBLE_STAIRS, LK_WOODS };
    static const Look FIR   = { W_SPRUCE, B_COBBLE, B_MOSSY_COBBLE, B_STONE_BRICKS, B_COBBLE_SLAB, B_COBBLE_WALL, B_COBBLE_STAIRS, LK_WOODS };
    static const Look SNOW  = { W_SPRUCE, B_STONE_BRICKS, B_CRACKED_STONE_BRICKS, B_CHISELED_STONE_BRICKS, B_STONE_BRICK_SLAB, B_STONE_BRICK_WALL, B_STONE_BRICK_STAIRS, LK_COLD };
    static const Look SWAMP = { W_OAK,    B_MOSSY_COBBLE, B_MOSSY_STONE_BRICKS, B_MOSSY_STONE_BRICKS, B_MOSSY_COBBLE_SLAB, B_MOSSY_COBBLE_WALL, B_MOSSY_COBBLE_STAIRS, LK_WET };
    static const Look JUNG  = { W_JUNGLE, B_MOSSY_STONE_BRICKS, B_STONE_BRICKS, B_CHISELED_STONE_BRICKS, B_MOSSY_STONE_BRICK_SLAB, B_MOSSY_STONE_BRICK_WALL, B_MOSSY_STONE_BRICK_STAIRS, LK_WET };
    static const Look SAV   = { W_ACACIA, B_GRANITE, B_COBBLE, B_POLISHED_GRANITE, B_GRANITE_SLAB, B_GRANITE_WALL, B_GRANITE_STAIRS, LK_WOODS };
    static const Look SAND  = { W_ACACIA, B_SANDSTONE, B_SMOOTH_SANDSTONE, B_CUT_SANDSTONE, B_SANDSTONE_SLAB, B_SANDSTONE_WALL, B_SANDSTONE_STAIRS, LK_DRY };
    static const Look RED   = { W_DARK,   B_RED_SANDSTONE, B_ORANGE_TERRACOTTA, B_CUT_RED_SANDSTONE, B_RED_SANDSTONE_SLAB, B_RED_SANDSTONE_WALL, B_RED_SANDSTONE_STAIRS, LK_DRY };
    static const Look HILL  = { W_SPRUCE, B_ANDESITE, B_COBBLE, B_POLISHED_ANDESITE, B_ANDESITE_SLAB, B_ANDESITE_WALL, B_ANDESITE_STAIRS, LK_HIGH };
    static const Look PEAK  = { W_SPRUCE, B_DIORITE, B_ANDESITE, B_POLISHED_DIORITE, B_DIORITE_SLAB, B_DIORITE_WALL, B_DIORITE_STAIRS, LK_HIGH };
    static const Look CAP   = { W_BIRCH,  B_MUSHROOM_STEM, B_MUSHROOM_STEM, B_MUSHROOM_STEM, B_BIRCH_SLAB, B_MOSSY_COBBLE_WALL, B_MOSSY_COBBLE_STAIRS, LK_CAP };
    switch (b) {
    case LAND_BIRCH_FOREST: case LAND_TALL_BIRCH: case LAND_FLOWER_FOREST: return &BIRCH;
    case LAND_DARK_FOREST: case LAND_SEASONAL: return &DARK;
    case LAND_WINDSWEPT_SAVANNA: return &SAV;
    case LAND_MUSHROOM_FIELDS: return &CAP;
    case LAND_BADLANDS: case LAND_WOODED_BADLANDS: case LAND_ERODED_BADLANDS: return &RED;
    default: break;
    }
    if (snowy(b)) return &SNOW;
    switch (BASE(b)) {
    case BIOME_SWAMP: return &SWAMP;
    case BIOME_RAINFOREST: return &JUNG;
    case BIOME_SAVANNA: return &SAV;
    case BIOME_DESERT: return &SAND;
    case BIOME_TAIGA: return &FIR;
    case BIOME_MOUNTAINS: return b == LAND_STONY_PEAKS ? &PEAK : &HILL;
    default: return &OAK;
    }
}

/* ---- the drawings ----
 * Rows run from north to south, the front looks south; layers go up. at0 is the layer that takes the ground's place minus
 * its number: the layer at0 stands on the ground. Letters:
 *   . as the land has it   _ air              f a stone floor that is filled in under   j a post that goes on down to firm ground
 *   # stone, some worn     D dressed stone    P planks     L log upright    - log across   | log along
 *   = wooden slab  s stone slab  F fence  S stone wall  G window  ^ v < > wooden stairs, their high side that way
 *   C chest   T table   K furnace   B books   o wool   W cobweb   H ladder on the wall north of it
 *   w water   i ice (or water)   A burnt ground   m mushroom stem   c mushroom cap   u a mushroom */
typedef struct { uint8_t w, d, n, at0; const char *const *rows; uint8_t flat; } Plan;   /* flat: how uneven the ground may be */

#define E7 "......."
static const char *const CABIN[] = {
    E7, "fffffff", "fPPPPPf", "fPPPPPf", "fPPPPPf", "fffffff", E7,
    E7, "L#####L", "#CT_KB#", "#o____#", "#o___W#", "L##_##L", "..___..",
    E7, "LPGPGPL", "P____WP", "G_____G", "P_____P", "LPP_PPL", "..___..",
    E7, "-------", "P_____P", "P_____P", "P_____P", "-------", E7,
    E7, E7,        "-------", "P_____P", "-------", E7, E7,
    E7, E7,        E7,        "-------", E7, E7, E7 };
static const char *const HUT[] = {
    E7, "fffffff", "f#####f", "f#####f", "f#####f", "fffffff", E7,
    E7, "D#####D", "#C_T_K#", "#_____#", "#oo___#", "D##_##D", "..__.H.",
    E7, "D##_##D", "#_____#", "_______", "#____W#", "D##_##D", "..__.H.",
    E7, "D#####D", "#_____#", "#_____#", "#_____#", "D#####D", ".....H.",
    ".|.|.|.", "#######", "#PPPPP#", "#PPPPP#", "#PPPPP#", "#######", ".|.|.H.",
    E7, "#.#.#.#", E7, "#.....#", E7, "#.#.#.#", E7 };
static const char *const STILT[] = {
    E7, ".j...j.", E7, E7, E7, ".j.j.j.", E7,
    E7, ".L...L.", E7, E7, E7, ".L.L.L.", "...H...",
    E7, "PPPPPPP", "PPPPPPP", "PPPPPPP", "PPPPPPP", "PPPPPPP", "...H...",
    E7, ".LPPPL.", ".PC_BP.", ".P__oP.", ".LP_PL.", "F_____F", E7,
    E7, ".LPGPL.", ".P__WP.", ".G___G.", ".LP_PL.", "._____.", E7,
    E7, "-------", ".P___P.", ".P___P.", "-------", E7, E7,
    E7, E7,        "-------", "-------", E7, E7, E7 };
static const char *const CAPHUT[] = {
    E7, "..mmm..", ".m_C_m.", ".m___m.", ".mT__m.", "..m_m..", "..___..",
    E7, "..mmm..", ".m___m.", ".G___G.", ".m___m.", "..m_m..", "..___..",
    ".ccccc.", "cc___cc", "c_____c", "c_____c", "c_____c", "cc___cc", ".ccccc.",
    E7, ".ccccc.", ".ccccc.", ".ccccc.", ".ccccc.", ".ccccc.", E7 };
#define E5 "....."
static const char *const LOOKOUT[] = {
    "j...j", E5, "..j..", E5, "j...j",
    "L...L", E5, "..L..", "..H..", "L...L",
    "L...L", E5, "..L..", "..H..", "L...L",
    "L---L", E5, "..L..", "..H..", "L---L",
    "L...L", E5, "..L..", "..H..", "L...L",
    "L...L", E5, "..L..", "..H..", "L...L",
    "PPPPP", "PPPPP", "PPPPP", "PPHPP", "PPPPP",
    "LPPPL", "PC__P", "P___P", "P___P", "LPPPL",
    "L___L", "_____", "_____", "_____", "L___L",
    "-----", "-----", "-----", "-----", "-----" };
static const char *const TOWER[] = {
    ".fffff.", "f#####f", "f#####f", "f#####f", "f#####f", "f#####f", ".fffff.",
    ".#####.", "#__H__#", "#_____#", "#____W#", "#_____#", "#_____#", ".##_##.",
    ".#####.", "#__H__#", "#_____#", "_______", "#_____#", "#_____#", ".##_##.",
    ".#####.", "#__H__#", "#_____#", "#_____#", "#_____#", "#_____#", ".#####.",
    ".#####.", "#PPHPP#", "#PPPPP#", "#PPPPP#", "#PPPPP#", "#PPPPP#", ".#####.",
    ".#####.", "#C____#", "#_____#", "#_____#", "#_____#", "#____W#", ".#####.",
    ".#D_D#.", "#_____#", "D_____D", "_______", "D_____D", "#_____#", ".#D_D#.",
    ".#####.", "#_____#", "#_____#", "#_____#", "#_____#", "#_____#", ".#####.",
    ".#.#.#.", "#_____#", "._____.", "#_____#", "._____.", "#_____#", ".#.#.#." };
static const char *const WELL[] = {
    "#####", "#####", "#####", "#####", "#####",
    "#####", "#www#", "#www#", "#www#", "#####",
    "#####", "#www#", "#www#", "#www#", "#####",
    "#####", "#www#", "#www#", "#www#", "#####",
    "#####", "#iii#", "#iii#", "#iii#", "#####",
    "fffff", "f___f", "f___f", "f___f", "fffff",
    "D###D", "#___#", "#___#", "#___#", "D###D",
    E5,      E5,      "F...F", E5,      E5,
    E5,      E5,      "F.F.F", E5,      E5,
    E5,      "=====", "-----", "=====", E5 };
static const char *const DRYWELL[] = {
    "#####", "#####", "#####", "#####", "#####",
    "#####", "#_HW#", "#___#", "#CW_#", "#####",
    "#####", "#WH_#", "#___#", "#___#", "#####",
    "#####", "#_H_#", "#___#", "#___#", "#####",
    "#####", "#_H_#", "#___#", "#___#", "#####",
    "fffff", "f_H_f", "f___f", "f___f", "fffff",
    "D###D", "#___#", "#___#", "#___#", "#_##D",
    E5,      E5,      "F....", E5,      E5 };
static const char *const BRIDGE[] = {   /* from the bank in the south out over the water */
    "j.j", "...", "...", "j.j", "...", "...", "...", "j.j", "...", "...", "...", "j.j", "...", "fff", "fff",
    "LPL", "PCP", "PPP", "L.L", "...", "...", ".P.", "LPL", "PPP", "PP.", "PPP", "LPL", "PPP", "PPP", "PPP",
    "L.L", "...", "...", "L..", "...", "...", "...", "L.L", "F..", "F..", "F.F", "L.L", "..F", "___", "___" };
static const char *const ROWBOAT[] = {
    "..^..", ".<_>.", ".<=>.", ".<_>.", ".<=>.", ".<C>.", "..v.." };
static const char *const CAMP[] = {
    E7, E7, E7, "...A...", E7, E7, E7,
    E7, ".|.....", ".|.s...", "..s_s..", "...s...", E7, "..--..." };
static const char *const CART[] = {      /* three wheels on, one lying by */
    E5,      "-PPP-", ".PPP.", "-PPP.", "..|..", "..|..", "L....",
    E5,      ".PPP.", ".P.=.", ".P.P.", E5, E5, E5 };
static const char *const FALLEN[] = {
    "........", "L.------", "........",
    "........", "....u.u.", "........" };

enum { PK_CABIN, PK_HUT, PK_STILT, PK_CAPHUT, PK_LOOKOUT, PK_TOWER, PK_WELL, PK_DRYWELL, PK_BRIDGE, PK_ROWBOAT,
       PK_CAMP, PK_CART, PK_FALLEN, PK_RING, PK_CAIRN, PK_ARCH, PK_N };
static const Plan PLANS[PK_N] = {
    { 7, 7, 6, 1, CABIN, 2 }, { 7, 7, 6, 1, HUT, 2 }, { 7, 7, 7, 1, STILT, 4 }, { 7, 7, 4, 0, CAPHUT, 1 },
    { 5, 5, 10, 1, LOOKOUT, 3 }, { 7, 7, 9, 1, TOWER, 3 }, { 5, 5, 10, 6, WELL, 1 }, { 5, 5, 8, 6, DRYWELL, 1 },
    { 3, 15, 3, 1, BRIDGE, 0 }, { 5, 7, 1, 0, ROWBOAT, 1 }, { 7, 7, 2, 1, CAMP, 0 }, { 5, 7, 2, 0, CART, 1 },
    { 8, 3, 2, 0, FALLEN, 0 }, { 9, 9, 4, 1, NULL, 1 }, { 3, 3, 3, 0, NULL, 1 }, { 16, 16, 1, 0, NULL, 0 },
};

/* ---- turning: 0 as drawn, 1 the front looks west, 2 north, 3 east ---- */
static const uint8_t TURN[4][4] = { { 0, 1, 2, 3 }, { 3, 2, 0, 1 }, { 1, 0, 3, 2 }, { 2, 3, 1, 0 } };   /* south, north, east, west */
static void unturn(int t, int w, int d, int X, int Z, int *i, int *k)
{
    switch (t) {
    case 0: *i = X; *k = Z; break;
    case 1: *i = Z; *k = d - 1 - X; break;
    case 2: *i = w - 1 - X; *k = d - 1 - Z; break;
    default: *i = w - 1 - Z; *k = X; break;
    }
}
static void turned(int t, int w, int d, int i, int k, int *X, int *Z)
{
    switch (t) {
    case 0: *X = i; *Z = k; break;
    case 1: *X = d - 1 - k; *Z = i; break;
    case 2: *X = w - 1 - i; *Z = d - 1 - k; break;
    default: *X = k; *Z = w - 1 - i; break;
    }
}

/* a block turned to a side, looked up by name once and then kept (the lookup goes through the names) */
static bid_t facing(bid_t base, int dir)
{
    static const char *const F[6] = { "facing=south", "facing=north", "facing=east", "facing=west", "axis=x", "axis=z" };
    static struct { bid_t base, id; uint8_t dir; } memo[32];
    int at = (base * 7 + dir) & 31;
    if (memo[at].base != base || memo[at].dir != dir || !memo[at].id) {
        memo[at].id = (bid_t)state_with(base, F[dir]); memo[at].base = base; memo[at].dir = (uint8_t)dir;
    }
    return memo[at].id;
}
static bid_t logs(int wood, int along_x, int turn) { return facing(WOOD_BLOCK(wood, WP_LOG), 4 + ((turn & 1) ? along_x : !along_x)); }

static int kind_post(int k) { return k == PK_STILT || k == PK_LOOKOUT || k == PK_BRIDGE; }
static int tree_free(int b) { return LANDS[b].trees < 4 || LANDS[b].mix != MIX_BETA; }   /* the other woods have logs of their own (find_trees) */

/* ---- where one stands ---- */
typedef struct { uint64_t seed; int32_t cx, cz; int ok, has; Place p; } Ent;
static Ent cache[16];

static char letter(const Plan *q, int i, int l, int k)
{
    return l < 0 || l >= q->n || i < 0 || i >= q->w || k < 0 || k >= q->d ? '.' : q->rows[l * q->d + k][i];
}

/* the ground under a drawing set down at X, Z: 0 if it is too uneven, wet or cut open by a cave. The corners, the middle
 * and the middles of the sides are asked; side[] gets the sides' heights (south, north, east, west) */
static int ground(uint64_t seed, int32_t X, int32_t Z, int w, int d, int flat, int low, int side[4])
{
    int i, j, lo = 999, hi = -999;
    for (j = 0; j < 3; j++) for (i = 0; i < 3; i++) {
        int H = g6_surface(seed, X + i * (w - 1) / 2, Z + j * (d - 1) / 2);
        if (H < lo) lo = H;
        if (H > hi) hi = H;
        if (hi - lo > flat || lo < low) return 0;
        if (i == 1 && j == 2) side[0] = H;
        if (i == 1 && j == 0) side[1] = H;
        if (i == 2 && j == 1) side[2] = H;
        if (i == 0 && j == 1) side[3] = H;
    }
    if (hi > 190 || g6_open(seed, X, g6_surface(seed, X, Z), Z) || g6_open(seed, X + w - 1, g6_surface(seed, X + w - 1, Z + d - 1), Z + d - 1)) return 0;
    return hi;
}

/* a sea arch: where a cliff at least 7 over the sea falls into it inside this column. Out from the cliff's top runs a rib of its own
 * rock, over a gap the waves have made, to a pillar in the water. u counts from the land's side of the column out to the sea; the
 * place keeps in chest[] what the drawing needs: the first u with water, the rib's top there and at the pillar */
static int arch(uint64_t seed, int32_t cx, int32_t cz, Place *p)
{
    static const int8_t EX[4] = { 8, 8, 15, 0 }, EZ[4] = { 15, 0, 8, 8 };
    static const uint8_t T[4] = { 2, 0, 1, 3 };          /* so that a drawing's k runs from the land out to the sea */
    int32_t ox = cx * 16, oz = cz * 16;
    uint32_t r = gen_hash(seed, cx, 9, cz, S_PLACE2);
    int e[4], i, best = -1, u, H[16], mid = 0, wet = 0, from = 0, gap = 0, top, X, Z;
    for (i = 0; i < 4; i++) e[i] = g6_surface(seed, ox + EX[i], oz + EZ[i]);
    for (i = 0; i < 4; i++) if (e[i] >= SEA6 + 6 && e[i ^ 1] < SEA6 - 1 && (best < 0 || e[i] > e[best])) best = i;
    if (best < 0) return 0;
    memset(p, 0, sizeof(*p));
    p->r = r; p->turn = T[best]; p->kind = PK_ARCH;
    for (i = 0; i < 3 && !gap; i++) {                    /* three lines out from the cliff: the first that has room */
        mid = 5 + (pick(r, 3) + i) % 3 * 3 - 1;
        for (u = 0; u < 16; u++) { turned(p->turn, 16, 16, mid, u, &X, &Z); H[u] = g6_surface(seed, ox + X, oz + Z); }
        for (wet = 0; wet < 16 && H[wet] >= SEA6; wet++) { }
        for (u = wet; u < 16 && H[u] < SEA6; u++) { }
        for (from = wet - 1; from >= 0 && from >= wet - 4 && H[from] < SEA6 + 6; from--) { }
        if (u == 16 && wet <= 8 && from >= 0 && from >= wet - 4) gap = wet > 6 ? 12 - wet : 6;   /* the pillar takes three or four more */
    }
    if (!gap) return 0;
    top = H[from] > SEA6 + 14 ? SEA6 + 14 : H[from];
    p->x = ox; p->z = oz; p->w = p->d = 16;
    p->age = (uint8_t)(mid | (wet - from) << 4); p->land = (uint8_t)g6_grid_biome(seed, (ox + EX[best]) >> 2, (oz + EZ[best]) >> 2);
    p->look = (const void *)look_of(p->land);
    p->chest[0] = wet; p->chest[1] = top; p->chest[2] = top - 1 - pick(r >> 8, 3);
    if (p->chest[2] < SEA6 + 6) p->chest[2] = SEA6 + 6;
    p->y = SEA6; p->y0 = SEA6;
    for (u = 0; u < 6; u++) {                            /* the sea's floor under the pillar's edges */
        int floor;
        turned(p->turn, 16, 16, mid + (int)(u % 3) * 4 - 4, wet + gap + (int)(u / 3) * 3, &X, &Z);
        floor = g6_surface(seed, ox + X, oz + Z);
        if (floor < p->y0) p->y0 = (int16_t)floor;
    }
    p->y1 = (int16_t)(top + 1);
    if (p->y0 < SEA6 - 24) return 0;                      /* never a pillar out of the deep */
    return 1;
}

static int build(uint64_t seed, int32_t cx, int32_t cz, int wild, Place *p)   /* wild: 0 a place, 1 a quiet thing, 2 only by the water */
{
    int32_t ox = cx * 16, oz = cz * 16, X, Z;
    uint32_t r = gen_hash(seed, cx, 2, cz, S_PLACE2);
    int b = g6_biome(seed, ox + 8, oz + 8), base = BASE(b), roll = pick(r, 100), t, tries, H = 0, w, d, i, k, side[4], kind;
    const Look *lk = look_of(b);
    const Plan *q;
    memset(p, 0, sizeof(*p));
    p->r = r; p->land = (uint8_t)b; p->turn = (uint8_t)(r >> 28 & 3);
    p->age = (uint8_t)(1 + pick(r >> 12, 3));           /* 1 weathered, 2 worn, 3 falling down */
    if (base == BIOME_RIVER || base == BIOME_BEACH || base == BIOME_OCEAN) {   /* by the water: a bridge or a boat */
        static const int8_t EX[4] = { 8, 8, 14, 1 }, EZ[4] = { 14, 1, 8, 8 };
        int e[4], best = -1;
        for (i = 0; i < 4; i++) e[i] = g6_surface(seed, ox + EX[i], oz + EZ[i]);
        lk = look_of(g6_grid_biome(seed, (ox + 8) >> 2, (oz + 8) >> 2));   /* the land it runs through */
        p->look = (const void *)lk;
        for (i = 0; i < 4; i++) {                       /* from a low bank straight out over the water */
            int far = e[i ^ 1];
            if (e[i] >= SEA6 && e[i] <= SEA6 + 2 && far < SEA6 && g6_surface(seed, ox + 8, oz + 8) < SEA6 && (best < 0 || (r >> (20 + i) & 1))) best = i;
        }
        if (best >= 0 && roll >= 45) {
            static const uint8_t T[4] = { 0, 2, 3, 1 };
            q = &PLANS[PK_BRIDGE];
            p->kind = PK_BRIDGE; p->turn = T[best];
            w = p->turn & 1 ? q->d : q->w; d = p->turn & 1 ? q->w : q->d;
            p->x = best < 2 ? ox + 7 : ox + (best == 2); p->z = best < 2 ? oz + (best == 0) : oz + 7;
            p->y = (e[best] > SEA6 ? e[best] : SEA6 + 1) + 1;
            p->w = (uint8_t)w; p->d = (uint8_t)d;
            goto chests;
        }
        q = &PLANS[PK_ROWBOAT];
        for (tries = 0; tries < 4; tries++) {           /* on the sand or the bank, not far from the water */
            uint32_t s = gen_hash(seed, cx, 3 + tries, cz, S_PLACE2);
            int n = 0;
            t = (int)(s >> 28 & 3); w = t & 1 ? q->d : q->w; d = t & 1 ? q->w : q->d;
            X = ox + pick(s, 17 - w); Z = oz + pick(s >> 8, 17 - d);
            H = ground(seed, X, Z, w, d, 1, SEA6, side);
            if (!H || H > SEA6 + 3) continue;
            for (i = 0; i < 4; i++) n += g6_surface(seed, X + w / 2 + (i == 2 ? 7 : i == 3 ? -7 : 0), Z + d / 2 + (i == 0 ? 7 : i == 1 ? -7 : 0)) < SEA6;
            if (!n) continue;
            p->kind = PK_ROWBOAT; p->turn = (uint8_t)t; p->x = X; p->z = Z; p->y = H + 1; p->w = (uint8_t)w; p->d = (uint8_t)d;
            goto chests;
        }
        return 0;
    }
    if (wild == 2) return 0;
    if (base == BIOME_ICE_DESERT || b == LAND_JAGGED_PEAKS || b == LAND_FROZEN_PEAKS) return 0;   /* nobody lived there: igloos only */
    if (!wild) switch (lk->kind) {
    case LK_DRY:  kind = roll < 40 ? PK_HUT : roll < 65 ? PK_TOWER : roll < 78 ? PK_WELL : PK_DRYWELL; break;
    case LK_WET:  kind = roll < 50 ? PK_STILT : roll < 75 ? PK_LOOKOUT : PK_WELL; break;
    case LK_HIGH: kind = roll < 60 ? PK_TOWER : roll < 85 ? PK_CABIN : PK_DRYWELL; break;
    case LK_COLD: kind = roll < 50 ? PK_CABIN : roll < 80 ? PK_TOWER : PK_WELL; break;
    case LK_CAP:  kind = PK_CAPHUT; break;
    default:      kind = roll < 42 ? PK_CABIN : roll < 65 ? PK_LOOKOUT : roll < 74 ? PK_TOWER : roll < 92 ? PK_WELL : PK_DRYWELL; break;
    } else {
        kind = lk->kind == LK_HIGH || !(LANDS[b].flags & LF_GRASSY) ? (roll < 40 ? PK_CAIRN : roll < 80 ? PK_CART : PK_RING)
             : roll < 20 ? PK_RING : roll < 45 ? PK_CAMP : roll < 80 ? PK_CART : PK_FALLEN;
        if (kind == PK_FALLEN && tree_free(b)) { if (roll & 1) return 0; kind = PK_CAMP; }
    }
    q = &PLANS[kind];
    for (tries = 0; tries < (kind == PK_CART ? 5 : 3); tries++) {
        uint32_t s = gen_hash(seed, cx, 3 + tries, cz, S_PLACE2);
        t = (int)(s >> 28 & 3); w = t & 1 ? q->d : q->w; d = t & 1 ? q->w : q->d;
        X = ox + pick(s, 17 - w); Z = oz + pick(s >> 8, 17 - d);
        H = ground(seed, X, Z, w, d, q->flat, kind == PK_STILT ? SEA6 - 3 : SEA6 + 1, side);
        if (!H) continue;
        if (H < SEA6) H = SEA6;                         /* on stilts it may stand in a pool */
        if (q->w == q->d) {                             /* the door on the side whose ground comes nearest the floor */
            static const uint8_t T[4] = { 0, 2, 3, 1 };
            for (i = 0, k = 0; i < 4; i++) if (side[i] > side[k]) k = i;
            if (side[k] > side[t == 0 ? 0 : t == 2 ? 1 : t == 3 ? 2 : 3]) t = T[k];
        }
        if (kind == PK_CART) {                          /* where a road ended: a drop close by */
            int drop = 0;
            for (i = 0; i < 4; i++) drop |= H - g6_surface(seed, X + w / 2 + (i == 2 ? 9 : i == 3 ? -9 : 0), Z + d / 2 + (i == 0 ? 9 : i == 1 ? -9 : 0)) >= 3;
            if (!drop) continue;
        }
        p->kind = (uint8_t)kind; p->turn = (uint8_t)t; p->x = X; p->z = Z; p->y = H + 1; p->w = (uint8_t)w; p->d = (uint8_t)d;
        p->look = (const void *)lk;
        goto chests;
    }
    return 0;
chests:
    p->y0 = (int16_t)(p->y - q->at0 - (kind_post(p->kind) ? 10 : 3)); p->y1 = (int16_t)(p->y - q->at0 + q->n);
    if (q->rows) for (t = 0; t < q->n * q->d; t++) for (i = 0; i < q->w; i++) if (q->rows[t][i] == 'C') {
        turned(p->turn, q->w, q->d, i, t % q->d, &w, &d);
        p->chest[0] = p->x + w; p->chest[1] = p->y - q->at0 + t / q->d; p->chest[2] = p->z + d;
        p->loot = (uint8_t)(p->kind == PK_BRIDGE || p->kind == PK_ROWBOAT ? LOOT_WATER : p->kind == PK_LOOKOUT || p->kind == PK_TOWER ? LOOT_WATCH
                          : p->kind == PK_DRYWELL ? LOOT_WELL : LOOT_HOME);
    }
    return 1;
}

int gen_place(uint64_t seed, int gen, int32_t cx, int32_t cz, Place *p)
{
    uint32_t h;
    int wild, sea;
    Ent *e;
    (void)pn2;                                          /* this file asks for heights, never for noise */
    if (gen < 12 || IN_NETHER(cx * 16)) return 0;
    h = gen_hash(seed, cx, 1, cz, S_PLACE);
    wild = (h & 1023) < PLACE_TRIES ? 0 : (h & 1023) < PLACE_TRIES + WILD_TRIES ? 1 : 2;
    sea = (h >> 10 & 1023) < ARCH_TRIES;
    if ((h & 1023) >= WATER_TRIES && !sea) return 0;
    e = &cache[(cx & 3) | ((cz & 3) << 2)];
    if (!e->ok || e->seed != seed || e->cx != cx || e->cz != cz) {
        Igloo g;
        g6_gen = gen;
        e->ok = 0;
        e->has = !gen_igloo(seed, gen, cx, cz, &g) && ((sea && arch(seed, cx, cz, &e->p)) || ((h & 1023) < WATER_TRIES && build(seed, cx, cz, wild, &e->p)));
        e->seed = seed; e->cx = cx; e->cz = cz; e->ok = 1;
    }
    if (e->has && p) *p = e->p;
    return e->has;
}

/* does a place want this spot clear of a tree whose trunk (or fallen log) reaches this far? */
int gen_place_clears(uint64_t seed, int gen, int32_t X, int32_t Z, int reach)
{
    int32_t i, j;
    for (j = floor_shift(Z - reach, 4); j <= floor_shift(Z + reach, 4); j++) for (i = floor_shift(X - reach, 4); i <= floor_shift(X + reach, 4); i++) {
        Place p;
        Igloo g;
        if (gen_igloo(seed, gen, i, j, &g) && X > g.x - 4 - reach && X < g.x + 4 + reach && Z > g.z - 4 - reach && Z < g.z + 5 + reach) return 1;
        if (gen_place(seed, gen, i, j, &p) && p.kind != PK_CAIRN && X >= p.x - reach && X < p.x + p.w + reach && Z >= p.z - reach && Z < p.z + p.d + reach) return 1;
    }
    return 0;
}

/* ---- one cell ---- */
static int soft(bid_t id) { return id == B_AIR || BLOCKS[id].liquid || (BLOCKS[id].flags & BF_PLANT) || id == B_SNOW_LAYER || IS_LEAVES(state_base(id)); }
static bid_t rock(const Look *k, uint32_t h, int age) { return pick(h, 10) < 1 + age ? k->worn : k->stone; }

#define KEEP 0xFFFF
/* one block of a sea arch. Nothing is dug out: the rib and its pillar only fill air and water */
static bid_t arch_cell(const Place *p, int i, int y, int k, uint32_t h, bid_t cur)
{
    const Look *lk = (const Look *)p->look;
    int wet = p->chest[0], out = k - wet, mid = p->age & 15, back = p->age >> 4, gap = wet > 6 ? 12 - wet : 6, top, side, half, roof, cold = snowy(p->land);
    bid_t stone = lk->kind != LK_DRY ? B_STONE : BASE(p->land) == BIOME_DESERT ? B_SANDSTONE : B_TERRACOTTA;
    if (out < -back || out > gap + 3 || !soft(cur)) return KEEP;
    top = out < 0 ? p->chest[1] : p->chest[1] - (p->chest[1] - p->chest[2]) * out / (gap + 1);
    mid += out > 2 && (p->r >> 16 & 3) ? (p->r >> 16 & 1 ? 1 : -1) : 0;   /* it bends a little on its way */
    side = i < mid ? mid - i : i - mid;
    if (out < gap) {                                    /* the rib, thinnest over the middle of the gap; by the cliff it reaches down to it */
        roof = out < 0 ? SEA6 - 2 : top - (out == 0 ? 4 : out == 1 || out == gap - 1 ? 3 : 2);
        half = out < 1 ? 3 : 2;
        if (y == roof && (h & 3) == 0) return KEEP;
    } else {                                            /* the pillar, wider under the water */
        roof = -99;
        half = y < SEA6 ? 3 : 2;
        if (out == gap + 3 && y > SEA6 + 1 + (int)(p->r >> 20 & 3)) return KEEP;
    }
    if (y > top || y < roof || side > half) return y == top + 1 && y > SEA6 && cold && side <= half && !(BLOCKS[cur].liquid) ? B_SNOW_LAYER : KEEP;
    if (side == half && ((y == top && (h & 1)) || (h >> 4 & 7) == 0)) return KEEP;   /* worn edges */
    if (y == top && out < 3 && stone == B_STONE && (LANDS[p->land].flags & LF_GRASSY)) return B_GRASS;
    return lk->kind == LK_DRY || (h >> 8 & 15) ? stone : y < SEA6 + 1 ? B_MOSSY_COBBLE : B_ANDESITE;
}
static bid_t cell(const Place *p, int32_t x, int y, int32_t z, bid_t cur)
{
    const Plan *q = &PLANS[p->kind];
    const Look *lk = (const Look *)p->look;
    int i, k, l = y - p->y + q->at0, cold = lk->kind == LK_COLD || snowy(p->land), n;
    uint32_t h = h3(p->r, x, y, z, S_AGE);
    char c;
    unturn(p->turn, q->w, q->d, (int)(x - p->x), (int)(z - p->z), &i, &k);
    if (p->kind == PK_ARCH) return arch_cell(p, i, y, k, h, cur);
    if (p->kind == PK_RING) {                           /* eight standing stones; one has fallen in */
        static const int8_t AT[8][2] = { { 4, 0 }, { 7, 1 }, { 8, 4 }, { 7, 7 }, { 4, 8 }, { 1, 7 }, { 0, 4 }, { 1, 1 } };
        int down = (int)(p->r >> 9 & 7);
        if (i == 4 && k == 4 && l == 0) return lk->cut;
        for (n = 0; n < 8; n++) {
            int tall = 1 + (int)((p->r >> (n * 2 + 11)) % 3u);
            int a = AT[n][0], c2 = AT[n][1], ia = a + (a < 4) - (a > 4), ic = c2 + (c2 < 4) - (c2 > 4);
            if (n == down && l <= 1 && i == ia && k == ic) return l == 1 ? rock(lk, h, 2) : soft(cur) ? lk->stone : KEEP;
            if (i != a || k != c2) continue;
            if (n == down) return l == 1 ? lk->slab : soft(cur) ? lk->stone : KEEP;
            if (l >= 1 && l <= tall) return l == 3 ? lk->slab : rock(lk, h, 2);
            if (l < 1 && soft(cur)) return lk->stone;
        }
        return KEEP;
    }
    if (p->kind == PK_CAIRN) {
        int edge = (i != 1) + (k != 1);
        if (l < 0) return soft(cur) && l > -3 && edge < 2 ? lk->stone : KEEP;
        if (l == 0) return edge < 2 ? rock(lk, h, 1) : (h & 1) ? lk->slab : KEEP;
        if (l == 1) return !edge ? lk->worn : edge == 1 && (h & 3) == 0 ? lk->slab : KEEP;
        return l == 2 && !edge ? lk->wall : KEEP;
    }
    if (l < 0) {                                        /* under the lowest layer: a floor is filled in, a post goes on down */
        c = letter(q, i, 0, k);
        if (!soft(cur)) return KEEP;
        if (p->kind == PK_CAPHUT || p->kind == PK_CART || p->kind == PK_ROWBOAT)   /* where the ground dips: a longer stem, a stone under a wheel, shingle under the hull */
            return l < -2 ? KEEP : c == 'm' ? B_MUSHROOM_STEM : c == '-' || c == 'L' ? lk->worn : c == 'C' || strchr("^v<>", c) ? B_GRAVEL : KEEP;
        return c == 'j' ? WOOD_BLOCK(lk->wood, WP_LOG) : (c == 'f' || (q->at0 == 1 && (c == '#' || c == 'P'))) && l >= -3 ? lk->stone : KEEP;
    }
    c = letter(q, i, l, k);
    if (p->kind == PK_TOWER && l > 1) {                 /* the wall has come down on the side away from the chest */
        int c2 = i + k - 5, top = 9 - (c2 > 0 ? c2 * p->age / 2 : 0) - (int)(h & 1);
        if (top < 2) top = 2;
        if (l > top && c != '.') return B_AIR;
    }
    switch (c) {
    case '.':
        if (l > 0 && letter(q, i, l - 1, k) != '.' && letter(q, i, l - 1, k) != '_') {
            for (n = l + 1; n < q->n; n++) if (letter(q, i, n, k) != '.') return KEEP;
            if (cold && strchr("#DPL-|cmf", letter(q, i, l - 1, k)) && cell(p, x, y - 1, z, B_STONE) != B_AIR && (soft(cur) && !BLOCKS[cur].liquid)) return B_SNOW_LAYER;
            return (BLOCKS[cur].flags & BF_PLANT) ? B_AIR : KEEP;
        }
        if (cold && l == q->at0 && p->age > 1 && soft(cur) && !BLOCKS[cur].liquid && (h & 3)   /* snow blown up against the walls */
            && (strchr("#LDf", letter(q, i, l, k - 1)) || strchr("#LDf", letter(q, i, l, k + 1)))) return B_SNOW;
        return KEEP;
    case '_': return B_AIR;
    case 'f': case '#': return rock(lk, h, p->age);
    case 'D': return lk->cut;
    case 'j': case 'L': return WOOD_BLOCK(lk->wood, WP_LOG);
    case 'P':
        if (l > q->at0 + 1 && pick(h, 100) < p->age * 5) return B_AIR;
        return p->kind == PK_BRIDGE && pick(h, 100) < 10 ? B_AIR : WOOD_BLOCK(lk->wood, WP_PLANKS);
    case '-': case '|':
        if (l > q->at0 + 2 && pick(h, 100) < p->age * p->age * 4) return B_AIR;
        return logs(lk->wood, c == '-', p->turn);
    case '=': return pick(h, 100) < p->age * 12 ? B_AIR : WOOD_BLOCK(lk->wood, WP_SLAB);
    case 's': return lk->slab;
    case 'F': return pick(h, 100) < p->age * 12 ? B_AIR : WOOD_BLOCK(lk->wood, WP_FENCE);
    case 'S': return lk->wall;
    case 'G': return pick(h, 100) < 20 + p->age * 20 ? B_AIR : B_GLASS_PANE;
    case '^': return facing(WOOD_BLOCK(lk->wood, WP_STAIRS), TURN[p->turn][1]);
    case 'v': return facing(WOOD_BLOCK(lk->wood, WP_STAIRS), TURN[p->turn][0]);
    case '<': return facing(WOOD_BLOCK(lk->wood, WP_STAIRS), TURN[p->turn][3]);
    case '>': return facing(WOOD_BLOCK(lk->wood, WP_STAIRS), TURN[p->turn][2]);
    case 'C': return facing(B_CHEST, TURN[p->turn][0]);
    case 'T': return B_TABLE;
    case 'K': return p->age > 2 ? B_AIR : facing(B_FURNACE, TURN[p->turn][0]);
    case 'B': return p->age > 2 ? B_COBWEB : B_BOOKSHELF;
    case 'o': return (bid_t)(p->r >> 24 & 1 ? B_WOOL : B_BROWN_WOOL);
    case 'W': return p->age > 1 ? B_COBWEB : B_AIR;
    case 'H': return facing(B_LADDER, TURN[p->turn][0]);
    case 'w': return B_WATER;
    case 'i': return cold ? (p->age > 2 ? B_SNOW : B_ICE) : B_WATER;
    case 'A': return B_BLACK_TERRACOTTA;
    case 'm': return B_MUSHROOM_STEM;
    case 'c': return p->r >> 25 & 1 ? B_RED_CAP : B_BROWN_CAP;
    case 'u': return h & 1 ? B_RED_MUSHROOM : B_BROWN_MUSHROOM;
    default: return KEEP;
    }
}

/* a place's part of one section; 1 if it may hold a light */
int place_put(const Place *p, int32_t ox, int oy, int32_t oz, bid_t out[SEC_CELLS])
{
    int32_t x, z;
    int y, y0 = p->y0 > oy ? p->y0 : oy, y1 = p->y1 < oy + 15 ? p->y1 : oy + 15;
    for (y = y0; y <= y1; y++) for (z = p->z; z < p->z + p->d; z++) for (x = p->x; x < p->x + p->w; x++) {
        bid_t *c = &out[CIDX(x - ox, y - oy, z - oz)], id = cell(p, x, y, z, *c);
        if (id == B_SNOW && y == p->y && (y == oy || soft(c[-256]))) continue;   /* no drift hangs over a dip */
        if (id != KEEP) *c = id;
    }
    return y0 <= y1 && p->kind == PK_FALLEN;            /* a brown mushroom glows a little */
}

/* ---- the six kinds of dungeon ----
 * Each lies inside its own column. W across and D deep as drawn (the way in is any cave that runs past); the floor stands on
 * layer -1 */
const uint8_t DUN_SIZE[DUN_STYLES][2] = { { 7, 7 }, { 9, 9 }, { 9, 9 }, { 9, 9 }, { 7, 12 }, { 7, 15 } };

/* where things stand, as drawn: the spawner, then the two chests (i, layer, k); the second is the better one */
static const int8_t DUN_AT[DUN_STYLES][3][3] = {
    { { 3, 0, 3 }, { 1, 0, 2 }, { 5, 0, 4 } },
    { { 4, 0, 4 }, { 1, 0, 1 }, { 6, -2, 3 } },         /* on the walkway; at the bottom of the water */
    { { 3, 0, 3 }, { 1, 0, 2 }, { 7, 0, 7 } },          /* the second under the rubble */
    { { 4, 0, 4 }, { 4, 0, 1 }, { 7, 0, 6 } },
    { { 3, 0, 2 }, { 1, 0, 7 }, { 3, 0, 10 } },         /* in the cell; behind its back wall */
    { { 3, -5, 11 }, { 1, 0, 1 }, { 5, -5, 13 } } };    /* upstairs; downstairs */

/* sets a dungeon out from its corner (d->b[0], d->b[2]), its floor's layer d->y, its style and turn */
void dungeon_lay(Dungeon *d, uint32_t r)
{
    int w = DUN_SIZE[d->style][0], dd = DUN_SIZE[d->style][1], X, Z, i, tier, y = d->y;
    d->b[3] = d->b[0] + (d->turn & 1 ? dd : w) - 1; d->b[5] = d->b[2] + (d->turn & 1 ? w : dd) - 1;
    d->b[1] = y - (d->style == DUN_FLOODED ? 3 : d->style == DUN_DOUBLE ? 6 : 1); d->b[4] = y + (d->style == DUN_FALLEN ? 6 : 4);
    turned(d->turn, w, dd, DUN_AT[d->style][0][0], DUN_AT[d->style][0][2], &X, &Z);
    d->x = d->b[0] + X; d->z = d->b[2] + Z; d->y = y + DUN_AT[d->style][0][1];
    d->hx = d->hz = 3;
    d->nchest = d->style == DUN_ROOM ? 1 + (int)(r >> 3 & 1) : 2;
    tier = y > 10 ? LOOT_DUN0 : y > -30 ? LOOT_DUN1 : LOOT_DUN2;    /* the deeper, the better */
    for (i = 0; i < d->nchest; i++) {
        turned(d->turn, w, dd, DUN_AT[d->style][i + 1][0], DUN_AT[d->style][i + 1][2], &X, &Z);
        d->chest[i][0] = d->b[0] + X; d->chest[i][1] = y + DUN_AT[d->style][i + 1][1]; d->chest[i][2] = d->b[2] + Z;
        d->loot[i] = (uint8_t)(tier + (i && d->style != DUN_ROOM));      /* the one that is harder to reach is a step better */
    }
    if (d->style == DUN_LIBRARY) d->loot[0] = LOOT_BOOKS;
}

static const Look *dun_look(const Dungeon *d)
{
    static const Look UP = { W_OAK, B_COBBLE, B_MOSSY_COBBLE, B_STONE_BRICKS, B_COBBLE_SLAB, B_CRACKED_STONE_BRICKS, B_COBBLE_STAIRS, LK_WOODS };
    static const Look DEEP = { W_DARK, B_COBBLED_DEEPSLATE, B_DEEPSLATE_BRICKS, B_DEEPSLATE_BRICKS, B_COBBLED_SHALE_SLAB, B_CRACKED_DEEPSLATE_BRICKS, B_COBBLED_SHALE_STAIRS, LK_WOODS };
    int k = look_of(d->land)->kind;
    if (d->b[1] < 0) return &DEEP;
    return k == LK_DRY || k == LK_WET ? look_of(d->land) : &UP;      /* near the top it still goes by the land above */
}

static bid_t dun_cell(const Dungeon *d, const Look *lk, uint32_t r, int32_t x, int y, int32_t z, bid_t cur)
{
    int w = DUN_SIZE[d->style][0], dd = DUN_SIZE[d->style][1], i, k, l = y - (d->b[4] - (d->style == DUN_FALLEN ? 6 : 4)), n, side;
    uint32_t h = h3(r, x, y, z, S_DUNP);
    bid_t wallb = pick(h, 10) < 4 ? lk->worn : lk->stone, floorb = pick(h, 10) < 7 ? lk->worn : lk->stone;
    for (n = 0; n < d->nchest; n++) if (d->chest[n][0] == x && d->chest[n][1] == y && d->chest[n][2] == z) {
        static const uint8_t F[4] = { 0, 3, 1, 2 };     /* its front the way the drawing's is */
        return facing(B_CHEST, F[d->turn]);
    }
    if (x == d->x && y == d->y && z == d->z) return B_SPAWNER;
    unturn(d->turn, w, dd, (int)(x - d->b[0]), (int)(z - d->b[2]), &i, &k);
    side = i == 0 || i == w - 1 || k == 0 || k == dd - 1;
    switch (d->style) {
    case DUN_FLOODED: {                                 /* a walkway round a pool two deep, the cage on a pillar in it */
        int pool = i >= 2 && i <= 6 && k >= 2 && k <= 6, mid = i == 4 && k == 4;
        if (l == -3) return pool ? floorb : KEEP;
        if (l < 0) return mid ? lk->cut : pool ? B_WATER : (l == -1 || (i >= 1 && i <= 7 && k >= 1 && k <= 7)) ? floorb : KEEP;
        break;
    }
    case DUN_FALLEN: {                                  /* a corner of the roof lies on the floor */
        int far = (7 - i) + (7 - k), hole = i >= 5 && i <= 7 && k >= 5 && k <= 7;
        if (l >= 4 && hole && far < 4 - (l - 4)) return B_AIR;
        if (l > 4) return KEEP;
        if (!side && l >= 0 && l < 4 && far >= 0 && l * 2 + far + (int)(h >> 20 & 1) < 6) return (h >> 8 & 3) == 0 ? (d->b[1] < 0 ? B_TUFF : B_DIRT) : (h >> 8 & 3) == 1 ? B_GRAVEL : wallb;
        break;
    }
    case DUN_LIBRARY: {                                 /* shelves along two walls and two rows to duck behind */
        int shelf = l >= 0 && l <= 2 && (((k == 1 || k == 7) && i != 1 && i != 7) || ((i == 2 || i == 6) && k >= 3 && k <= 5 && l < 2 && k != 4));
        if (l == -1) return side ? floorb : pick(h, 10) < 8 ? WOOD_BLOCK(lk->wood, WP_PLANKS) : floorb;
        if (i == 4 && k == 1 && l > 0) return B_AIR;     /* the lid of the chest among the shelves has room */
        if (shelf) return pick(h, 10) < 5 + (l == 0) ? B_BOOKSHELF : pick(h >> 8, 10) < 4 && l ? B_COBWEB : l ? B_AIR : WOOD_BLOCK(lk->wood, WP_PLANKS);
        if (l == 0 && i == 1 && k == 4) return B_TABLE;
        if (l == 3 && !side && (i == 1 || i == 7) && (k == 1 || k == 7)) return B_COBWEB;
        break;
    }
    case DUN_CELL:                                      /* a guard room, bars, a cell, and a wall in it that rings hollow */
        if (l == -1 || l == 4) break;
        if (k == 5 && !side) return l == 3 ? wallb : i == 4 && l < 2 ? B_AIR : B_IRON_BARS;
        if (k == 6 && i == 5 && l == 0) return lk->slab;         /* a stone bed */
        if (k == 7 && i == 5 && l == 0) return lk->slab;
        if (k == 6 && i == 1 && l == 3) return B_COBWEB;
        if (k == 8) return i == 3 && l < 2 ? lk->wall : lk->cut;  /* cracked, among bricks that aren't (wall: here the cracked brick) */
        if (k > 8) return !side && i >= 2 && i <= 4 && l < 3 ? B_AIR : lk->cut;
        break;
    case DUN_DOUBLE: {                                  /* two rooms, the second five down a stair */
        int step = -(k - 4);                            /* the stair's layer in row k, 5 to 9 */
        if (i == 3 && k >= 5 && k <= 9) {
            if (l == step) return facing(lk->stairs, TURN[d->turn][1]);
            if (l > step && l <= step + 3 && l < 4) return B_AIR;
            if (l < step && l >= -6) return wallb;
        }
        if (k <= 7 && l < -1) return k == 7 ? wallb : KEEP;
        if (k > 7 && l > -1) return KEEP;
        if (k == 7) return i == 0 || i == w - 1 || l > -2 ? (cur == B_AIR && l >= 0 && l < 4 ? KEEP : wallb) : wallb;
        if (k > 7) {
            if (l == -1) return wallb;
            if (l == -6) return floorb;
            return side ? (cur == B_AIR ? KEEP : wallb) : B_AIR;
        }
        break;
    }
    default: break;
    }
    if (l < -1 || l > 4) return KEEP;
    if (l == -1) return floorb;
    if (l == 4) return wallb;
    if (side) return cur != B_AIR ? wallb : KEEP;       /* a cave running past keeps its way in */
    return B_AIR;
}

void dungeon12_put(uint64_t seed, const Dungeon *d, int32_t ox, int oy, int32_t oz, bid_t out[SEC_CELLS])
{
    const Look *lk = dun_look(d);
    uint32_t r = (uint32_t)seed ^ (uint32_t)(seed >> 32);
    int32_t x, z;
    int y, y0 = d->b[1] > oy ? d->b[1] : oy, y1 = d->b[4] < oy + 15 ? d->b[4] : oy + 15;
    for (y = y0; y <= y1; y++) for (z = d->b[2]; z <= d->b[5]; z++) for (x = d->b[0]; x <= d->b[3]; x++) {
        bid_t *c = &out[CIDX(x - ox, y - oy, z - oz)], id = dun_cell(d, lk, r, x, y, z, *c);
        if (id != KEEP) *c = id;
    }
}

/* ---- the chests ---- */
int gen_loot_at(uint64_t seed, int gen, int32_t x, int32_t y, int32_t z)
{
    int32_t cx = floor_shift(x, 4), cz = floor_shift(z, 4);
    Dungeon d;
    Place p;
    int i;
    if (gen < 12 || gen_island(seed)) return 0;         /* 1.9.9: the island's chests are filled when it is made */
    if (gen_igloo_chest(seed, gen, x, y, z)) return LOOT_ICE;
    if (gen_dungeon(seed, gen, cx, cz, &d)) for (i = 0; i < d.nchest; i++) if (d.chest[i][0] == x && d.chest[i][1] == y && d.chest[i][2] == z) return d.loot[i];
    if (gen_place(seed, gen, cx, cz, &p) && p.loot && p.chest[0] == x && p.chest[1] == y && p.chest[2] == z) return p.loot;
    return 0;
}

/* what may lie in them: which chests (a bit each), at least and at most how many, how likely. A tool or a piece of armor comes
 * used, a third to four fifths of it gone. Each chest gets its kind's own things first (FIRST), so none is a let-down */
#define K(k) (1u << LOOT_##k)
#define LOW   (K(DUN0) | K(DUN1))
#define MID   (K(DUN1) | K(DUN2))
#define BEST  (K(DUN2) | K(DUN3))
#define DUN   (LOW | BEST)
#define TOP_  (K(HOME) | K(WATCH) | K(WATER) | K(WELL) | K(ICE))
static const struct { item_t it; uint8_t lo, hi, weight; uint16_t in; } LOOT[] = {
    { I_BREAD, 1, 3, 10, TOP_ | K(DUN0) },    { I_APPLE, 1, 3, 8, K(HOME) | K(WATCH) | K(ICE) | LOW }, { I_SEEDS, 2, 6, 5, K(HOME) },
    { I_COAL, 2, 6, 9, K(HOME) | K(ICE) | DUN }, { I_STICK, 2, 6, 5, K(HOME) | K(WATCH) }, { I_STRING, 1, 4, 7, K(HOME) | K(WATER) | DUN },
    { I_FLARE, 1, 3, 7, K(WATCH) | K(WATER) | K(HOME) | MID }, { I_ARROW, 3, 9, 8, K(WATCH) | DUN }, { I_BONE, 1, 4, 7, K(ICE) | DUN },
    { I_NITRE, 1, 3, 6, K(WELL) | DUN },      { I_BOOK, 1, 2, 4, K(HOME) }, { I_BOOK, 2, 5, 14, K(BOOKS) }, { I_PAPER, 2, 7, 12, K(BOOKS) },
    { I_INK_SAC, 1, 3, 7, K(BOOKS) | K(WATER) }, { I_LEATHER, 1, 3, 6, K(HOME) | K(BOOKS) }, { I_BOWL, 1, 2, 3, K(HOME) },
    { I_RAW_FISH, 1, 4, 10, K(WATER) },       { I_COOKED_FISH, 1, 2, 6, K(WATER) }, { I_CLAY_BALL, 2, 6, 5, K(WATER) | K(WELL) },
    { I_COMPASS, 1, 1, 4, K(WATCH) | K(WATER) | K(BOOKS) }, { I_CLOCK, 1, 1, 3, K(BOOKS) | K(WATCH) }, { I_SPYGLASS, 1, 1, 4, K(WATCH) | K(BOOKS) },
    { I_BUCKET, 1, 1, 5, K(WELL) | K(DUN0) }, { I_SADDLE, 1, 1, 4, K(HOME) | LOW }, { I_COCOA_BEANS, 1, 3, 4, K(HOME) | LOW },
    { I_GOLD_NUGGET, 2, 7, 10, K(WELL) },     { I_LAPIS, 1, 4, 5, K(WELL) | K(BOOKS) | MID }, { I_EMERALD, 1, 1, 2, K(WELL) | BEST },
    { I_COPPER_INGOT, 1, 4, 9, K(HOME) | K(WATCH) | K(WELL) | K(ICE) | LOW }, { I_IRON_INGOT, 1, 4, 9, DUN }, { I_IRON_INGOT, 1, 2, 4, K(WATCH) | K(WELL) | K(ICE) },
    { I_REDSTONE, 2, 5, 5, MID },             { I_GOLD_INGOT, 1, 3, 5, MID | BEST }, { I_RUBY, 1, 2, 4, BEST }, { I_DIAMOND, 1, 1, 1, MID },
    { I_DIAMOND, 1, 2, 4, K(DUN3) },          { I_TUNGSTEN_INGOT, 1, 2, 6, BEST }, { I_GOLDEN_APPLE, 1, 1, 2, BEST },
    { I_GOLD_CROWN, 1, 1, 1, K(DUN3) },       { I_DISC_13, 1, 1, 1, DUN | K(BOOKS) }, { I_DISC_CAT, 1, 1, 1, DUN | K(HOME) },
    /* used gear */
    { I_WOOD_HELMET, 1, 1, 2, K(HOME) | K(WATCH) }, { I_WOOD_CHEST, 1, 1, 2, K(HOME) | K(WATCH) }, { I_LEATHER_CHEST, 1, 1, 4, K(ICE) | K(HOME) },
    { I_LEATHER_BOOTS, 1, 1, 4, K(ICE) | K(HOME) }, { I_LEATHER_HELMET, 1, 1, 3, K(ICE) }, { I_FISHING_ROD, 1, 1, 9, K(WATER) },
    { I_BOW, 1, 1, 5, K(WATCH) | K(DUN0) },   { I_COPPER_SHOVEL, 1, 1, 4, K(HOME) | K(ICE) | K(WELL) }, { I_COPPER_SAW, 1, 1, 4, K(HOME) },
    { I_COPPER_PICK, 1, 1, 4, K(WELL) | K(DUN0) | K(HOME) }, { I_COPPER_SWORD, 1, 1, 4, K(WATCH) | LOW },
    { I_COPPER_HELMET, 1, 1, 3, K(WATCH) | LOW }, { I_COPPER_CHEST, 1, 1, 3, LOW }, { I_COPPER_LEGS, 1, 1, 3, LOW }, { I_COPPER_BOOTS, 1, 1, 3, LOW },
    { I_IRON_PICK, 1, 1, 4, MID },            { I_IRON_SWORD, 1, 1, 4, MID }, { I_IRON_CHEST, 1, 1, 3, MID }, { I_IRON_HELMET, 1, 1, 3, MID },
    { I_TUNGSTEN_PICK, 1, 1, 2, K(DUN3) },    { I_TUNGSTEN_SWORD, 1, 1, 2, K(DUN3) }, { I_TUNGSTEN_HELMET, 1, 1, 2, K(DUN3) } };
static const struct { uint16_t in; item_t it[4]; } FIRST[] = {
    { K(HOME),  { I_COPPER_SAW, I_COPPER_SHOVEL, I_LEATHER_CHEST, I_COPPER_PICK } },
    { K(WATCH), { I_FLARE, I_BOW, I_COMPASS, I_SPYGLASS } },
    { K(WATER), { I_FISHING_ROD, I_FISHING_ROD, I_RAW_FISH, I_FLARE } },
    { K(WELL),  { I_GOLD_NUGGET, I_COPPER_PICK, I_IRON_INGOT, I_BUCKET } },
    { K(ICE),   { I_LEATHER_CHEST, I_LEATHER_BOOTS, I_COPPER_SHOVEL, I_COAL } },
    { K(DUN0),  { I_COPPER_SWORD, I_COPPER_CHEST, I_COPPER_HELMET, I_IRON_INGOT } },
    { K(DUN1),  { I_IRON_SWORD, I_IRON_PICK, I_IRON_HELMET, I_COPPER_CHEST } },
    { K(DUN2),  { I_IRON_CHEST, I_IRON_PICK, I_TUNGSTEN_INGOT, I_GOLD_INGOT } },
    { K(DUN3),  { I_TUNGSTEN_INGOT, I_DIAMOND, I_RUBY, I_GOLDEN_APPLE } },
    { K(BOOKS), { I_BOOK, I_BOOK, I_PAPER, I_COMPASS } } };

void place_loot(int kind, uint64_t seed, int32_t x, int32_t y, int32_t z, Slot out[CHEST_N])
{
    uint32_t h = gen_hash(seed, x, y, z, S_PLACE3);
    int total = 0, i, roll, n = 4 + (int)(h >> 5 & 1) + (kind >= LOOT_DUN0), slot;
    memset(out, 0, CHEST_N * sizeof(Slot));
    for (i = 0; i < (int)(sizeof(LOOT) / sizeof(LOOT[0])); i++) if (LOOT[i].in >> kind & 1) total += LOOT[i].weight;
    if (!total) return;
    for (roll = 0; roll < n; roll++) {
        uint32_t q = h3(h, roll, 0, 0, S_PLACE3);
        const ItemInfo *t;
        item_t it = 0;
        int count = 1;
        slot = pick(q >> 4, CHEST_N);
        while (out[slot].count) slot = (slot + 1) % CHEST_N;
        if (!roll) {
            for (i = 0; i < (int)(sizeof(FIRST) / sizeof(FIRST[0])); i++) if (FIRST[i].in >> kind & 1) it = FIRST[i].it[q & 3];
            for (i = 0; i < (int)(sizeof(LOOT) / sizeof(LOOT[0])); i++) if (LOOT[i].it == it && (LOOT[i].in >> kind & 1)) count = LOOT[i].lo;
        } else {
            int at = pick(h3(h, roll, 1, 0, S_PLACE3), total);
            for (i = 0; !(LOOT[i].in >> kind & 1) || at >= LOOT[i].weight; i++) if (LOOT[i].in >> kind & 1) at -= LOOT[i].weight;
            it = LOOT[i].it;
            count = LOOT[i].lo + pick(h3(h, roll, 2, 0, S_PLACE3), LOOT[i].hi - LOOT[i].lo + 1);
        }
        t = item_info(it);
        out[slot].item = it; out[slot].count = (uint8_t)count;
        if (t && t->uses) out[slot].used = (uint16_t)(t->uses * (33 + pick(h3(h, roll, 3, 0, S_PLACE3), 48)) / 100);
    }
}
