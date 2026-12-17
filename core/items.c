/* Items, stacks, recipes and furnace rules. SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

#define T(n, id, tool, tier, speed, uses) { n, id, 1, tool, tier, speed, uses, 0, 0, 0, 0, 0 }
static const ItemInfo PLAIN[I_END - I_STICK] = {
    /*  name               file name         stack tool  tier speed uses food pad burn smelt */
    { "Stick",          "stick",          64, TOOL_NONE, 0, 1, 0, 0, 0, 100, 0, 0 },
    { "Coal",           "coal",           64, TOOL_NONE, 0, 1, 0, 0, 0, 1600, 0, 0 },
    { "Charcoal",       "charcoal",       64, TOOL_NONE, 0, 1, 0, 0, 0, 1600, 0, 0 },
    { "Iron ingot",     "iron_ingot",     64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Apple",          "apple",          64, TOOL_NONE, 0, 1, 0, 4, 0, 0, 0, 0 },
    T("Wooden pickaxe", "wooden_pickaxe", TOOL_PICK,   1, 2, 59),
    T("Wooden axe",     "wooden_axe",     TOOL_AXE,    1, 2, 59),
    T("Wooden shovel",  "wooden_shovel",  TOOL_SHOVEL, 1, 2, 59),
    T("Wooden sword",   "wooden_sword",   TOOL_SWORD,  1, 1, 59),
    T("Stone pickaxe",  "stone_pickaxe",  TOOL_PICK,   2, 4, 131),
    T("Stone axe",      "stone_axe",      TOOL_AXE,    2, 4, 131),
    T("Stone shovel",   "stone_shovel",   TOOL_SHOVEL, 2, 4, 131),
    T("Stone sword",    "stone_sword",    TOOL_SWORD,  2, 1, 131),
    T("Iron pickaxe",   "iron_pickaxe",   TOOL_PICK,   3, 6, 250),
    T("Iron axe",       "iron_axe",       TOOL_AXE,    3, 6, 250),
    T("Iron shovel",    "iron_shovel",    TOOL_SHOVEL, 3, 6, 250),
    T("Iron sword",     "iron_sword",     TOOL_SWORD,  3, 1, 250),
    { "Gold ingot",     "gold_ingot",     64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Diamond",        "diamond",        64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Bucket",         "bucket",         16, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Water bucket",   "water_bucket",    1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, I_BUCKET },
    { "Lava bucket",    "lava_bucket",     1, TOOL_NONE, 0, 1, 0, 0, 0, 20000, 0, I_BUCKET },
    T("Golden pickaxe", "golden_pickaxe", TOOL_PICK,   1, 12, 32),
    T("Golden axe",     "golden_axe",     TOOL_AXE,    1, 12, 32),
    T("Golden shovel",  "golden_shovel",  TOOL_SHOVEL, 1, 12, 32),
    T("Golden sword",   "golden_sword",   TOOL_SWORD,  1, 1, 32),
    T("Diamond pickaxe","diamond_pickaxe",TOOL_PICK,   4, 8, 1561),
    T("Diamond axe",    "diamond_axe",    TOOL_AXE,    4, 8, 1561),
    T("Diamond shovel", "diamond_shovel", TOOL_SHOVEL, 4, 8, 1561),
    T("Diamond sword",  "diamond_sword",  TOOL_SWORD,  4, 1, 1561),
    /* 0.6: what creatures leave, and the bow */
    { "Raw porkchop",   "porkchop",       64, TOOL_NONE, 0, 1, 0, 3, 0, 0, I_COOKED_PORKCHOP, 0 },
    { "Cooked porkchop","cooked_porkchop",64, TOOL_NONE, 0, 1, 0, 8, 0, 0, 0, 0 },
    { "Leather",        "leather",        64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Feather",        "feather",        64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "String",         "string",         64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Bone",           "bone",           64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Arrow",          "arrow",          64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Gunpowder",      "gunpowder",      64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    T("Bow",            "bow",            TOOL_BOW,    0, 1, 385),
    { "Flint",          "flint",          64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    /* 0.6.1: shears, and what tame and farm creatures give */
    T("Shears",         "shears",         TOOL_SHEARS, 0, 5, 238),
    { "Egg",            "egg",            16, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Milk bucket",    "milk_bucket",     1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, I_BUCKET },
    { "Saddle",         "saddle",          1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Slimeball",      "slime_ball",     64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Ink sac",        "ink_sac",        64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    /* 0.7 */
    { "Redstone",       "redstone",       64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    T("Flint and steel","flint_and_steel",TOOL_NONE,   0, 1, 64),
    { "Glowstone dust", "glowstone_dust", 64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
};

static ItemInfo BLOCK_ITEMS[B_COUNT];

static void build_block_items(void)
{
    static int built;
    int i;
    if (built) return;
    built = 1;
    for (i = 1; i < B_COUNT; i++) {
        ItemInfo *t = &BLOCK_ITEMS[i];
        memset(t, 0, sizeof(*t));
        t->name = BLOCKS[i].name;
        t->id_name = BLOCKS[i].id_name;
        t->stack = 64;
        t->speed = 1;
    }
    BLOCK_ITEMS[B_LOG].burn = 300;   BLOCK_ITEMS[B_LOG].smelt = I_CHARCOAL;
    BLOCK_ITEMS[B_BIRCH_LOG].burn = 300;   BLOCK_ITEMS[B_BIRCH_LOG].smelt = I_CHARCOAL;
    BLOCK_ITEMS[B_SPRUCE_LOG].burn = 300;  BLOCK_ITEMS[B_SPRUCE_LOG].smelt = I_CHARCOAL;
    BLOCK_ITEMS[B_PLANKS].burn = 300;
    BLOCK_ITEMS[B_TABLE].burn = 300;
    BLOCK_ITEMS[B_CHEST].burn = 300;
    BLOCK_ITEMS[B_PLANK_SLAB].burn = 150;
    BLOCK_ITEMS[B_PLANK_STAIRS].burn = 300;
    BLOCK_ITEMS[B_DOOR].stack = 1;
    BLOCK_ITEMS[B_COBBLE].smelt = B_STONE;
    BLOCK_ITEMS[B_SAND].smelt = B_GLASS;
    BLOCK_ITEMS[B_IRON_ORE].smelt = I_IRON_INGOT;
    BLOCK_ITEMS[B_GOLD_ORE].smelt = I_GOLD_INGOT;
    BLOCK_ITEMS[B_DEAD_BUSH].burn = 100;
    BLOCK_ITEMS[B_WOOD_PLATE].burn = 300;
    BLOCK_ITEMS[B_REDSTONE_ORE].smelt = I_REDSTONE;
    BLOCK_ITEMS[B_PISTON_HEAD].stack = 0;               /* never an item */
    BLOCK_ITEMS[B_PORTAL].stack = 0;
}

const ItemInfo *item_info(item_t it)
{
    build_block_items();
    if (it > B_AIR && it < B_COUNT) return &BLOCK_ITEMS[it];
    if (it >= I_STICK && it < I_END) return &PLAIN[it - I_STICK];
    return NULL;
}

const char *item_id_name(item_t it)
{
    const ItemInfo *t = item_info(it);
    return t ? t->id_name : "";
}

int item_from_name(const char *name)
{
    int i;
    for (i = 1; i < B_COUNT; i++) if (!strcmp(BLOCKS[i].id_name, name)) return i;
    for (i = I_STICK; i < I_END; i++) if (!strcmp(PLAIN[i - I_STICK].id_name, name)) return i;
    return -1;
}

int item_icon_tex(item_t it)
{
    if (it == B_REPEATER) return T_REPEATER;            /* its arrow, seen from above */
    return it > B_AIR && it < B_COUNT ? BLOCKS[it].tex[4] : -1;
}

/* ---- stacks ---- */
int slots_add(Slot *s, int n, item_t it, int count)
{
    const ItemInfo *t = item_info(it);
    int i, pass;
    if (!t) return count;
    for (pass = 0; pass < 2 && count > 0; pass++)
        for (i = 0; i < n && count > 0; i++) {
            int room;
            if (pass == 0 ? (s[i].item != it || !s[i].count) : s[i].count != 0) continue;
            if (pass == 1) { s[i].item = it; s[i].used = 0; }
            room = t->stack - s[i].count;
            if (room > count) room = count;
            s[i].count = (uint8_t)(s[i].count + room);
            count -= room;
        }
    return count;
}

int inv_count(const Inventory *inv, item_t it)
{
    int i, n = 0;
    for (i = 0; i < INV_N; i++) if (inv->s[i].count && inv->s[i].item == it) n += inv->s[i].count;
    return n;
}

void inv_take(Inventory *inv, item_t it, int count)
{
    int i;
    for (i = INV_N - 1; i >= 0 && count > 0; i--) {      /* the main rows first, the hotbar last */
        Slot *s = &inv->s[i];
        int k;
        if (!s->count || s->item != it) continue;
        k = s->count < count ? s->count : count;
        s->count = (uint8_t)(s->count - k);
        count -= k;
        if (!s->count) memset(s, 0, sizeof(*s));
    }
}

/* ---- recipes: shapeless, with counts. table = needs a crafting table ---- */
#define R1(o, n, t, a, na)                 { o, n, t, { a, 0, 0, 0 }, { na, 0, 0, 0 } }
#define R2(o, n, t, a, na, b, nb)          { o, n, t, { a, b, 0, 0 }, { na, nb, 0, 0 } }
#define R3(o, n, t, a, na, b, nb, c, nc)   { o, n, t, { a, b, c, 0 }, { na, nb, nc, 0 } }
#define R4(o, n, t, a, na, b, nb, c, nc, d, nd) { o, n, t, { a, b, c, d }, { na, nb, nc, nd } }
const Recipe RECIPES[] = {
    R1(B_PLANKS,       4, 0, B_LOG, 1),
    R1(I_STICK,        4, 0, B_PLANKS, 2),
    R1(B_TABLE,        1, 0, B_PLANKS, 4),
    R2(B_LAMP,         4, 0, I_COAL, 1, I_STICK, 1),
    R2(B_LAMP,         4, 0, I_CHARCOAL, 1, I_STICK, 1),
    R1(B_FURNACE,      1, 1, B_COBBLE, 8),
    R1(B_CHEST,        1, 1, B_PLANKS, 8),
    R2(I_WOOD_PICK,    1, 1, B_PLANKS, 3, I_STICK, 2),
    R2(I_WOOD_AXE,     1, 1, B_PLANKS, 3, I_STICK, 2),
    R2(I_WOOD_SHOVEL,  1, 1, B_PLANKS, 1, I_STICK, 2),
    R2(I_WOOD_SWORD,   1, 1, B_PLANKS, 2, I_STICK, 1),
    R2(I_STONE_PICK,   1, 1, B_COBBLE, 3, I_STICK, 2),
    R2(I_STONE_AXE,    1, 1, B_COBBLE, 3, I_STICK, 2),
    R2(I_STONE_SHOVEL, 1, 1, B_COBBLE, 1, I_STICK, 2),
    R2(I_STONE_SWORD,  1, 1, B_COBBLE, 2, I_STICK, 1),
    R2(I_IRON_PICK,    1, 1, I_IRON_INGOT, 3, I_STICK, 2),
    R2(I_IRON_AXE,     1, 1, I_IRON_INGOT, 3, I_STICK, 2),
    R2(I_IRON_SHOVEL,  1, 1, I_IRON_INGOT, 1, I_STICK, 2),
    R2(I_IRON_SWORD,   1, 1, I_IRON_INGOT, 2, I_STICK, 1),
    R2(B_BRICK,        4, 1, B_STONE, 2, B_DIRT, 2),
    R1(B_PLANK_SLAB,   6, 1, B_PLANKS, 3),
    R1(B_COBBLE_SLAB,  6, 1, B_COBBLE, 3),
    R1(B_PLANK_STAIRS, 4, 1, B_PLANKS, 6),
    R1(B_COBBLE_STAIRS,4, 1, B_COBBLE, 6),
    R1(B_DOOR,         1, 1, B_PLANKS, 6),
    /* 0.5: new recipes go at the end, so recorded games keep their recipe numbers */
    R1(B_SANDSTONE,    1, 0, B_SAND, 4),
    R1(I_BUCKET,       1, 1, I_IRON_INGOT, 3),
    R2(I_GOLD_PICK,    1, 1, I_GOLD_INGOT, 3, I_STICK, 2),
    R2(I_GOLD_AXE,     1, 1, I_GOLD_INGOT, 3, I_STICK, 2),
    R2(I_GOLD_SHOVEL,  1, 1, I_GOLD_INGOT, 1, I_STICK, 2),
    R2(I_GOLD_SWORD,   1, 1, I_GOLD_INGOT, 2, I_STICK, 1),
    R2(I_DIAMOND_PICK, 1, 1, I_DIAMOND, 3, I_STICK, 2),
    R2(I_DIAMOND_AXE,  1, 1, I_DIAMOND, 3, I_STICK, 2),
    R2(I_DIAMOND_SHOVEL, 1, 1, I_DIAMOND, 1, I_STICK, 2),
    R2(I_DIAMOND_SWORD, 1, 1, I_DIAMOND, 2, I_STICK, 1),
    /* 0.5.1: every log makes planks, as in Beta */
    R1(B_PLANKS,       4, 0, B_BIRCH_LOG, 1),
    R1(B_PLANKS,       4, 0, B_SPRUCE_LOG, 1),
    /* 0.6 */
    R2(I_BOW,          1, 1, I_STICK, 3, I_STRING, 3),
    R3(I_ARROW,        4, 1, I_FLINT, 1, I_STICK, 1, I_FEATHER, 1),
    R1(B_WOOL,         1, 0, I_STRING, 4),
    /* 0.6.1 */
    R1(I_SHEARS,       1, 0, I_IRON_INGOT, 2),
    /* 0.7: torches, redstone, the Nether */
    R2(B_TORCH,        4, 0, I_COAL, 1, I_STICK, 1),
    R2(B_TORCH,        4, 0, I_CHARCOAL, 1, I_STICK, 1),
    R2(B_REDSTONE_TORCH, 1, 0, I_REDSTONE, 1, I_STICK, 1),
    R2(B_LEVER,        1, 0, B_COBBLE, 1, I_STICK, 1),
    R1(B_BUTTON,       1, 0, B_STONE, 2),
    R1(B_STONE_PLATE,  1, 0, B_STONE, 2),
    R1(B_WOOD_PLATE,   1, 0, B_PLANKS, 2),
    R3(B_REPEATER,     1, 1, B_STONE, 3, B_REDSTONE_TORCH, 2, I_REDSTONE, 1),
    R4(B_PISTON,       1, 1, B_PLANKS, 3, B_COBBLE, 4, I_IRON_INGOT, 1, I_REDSTONE, 1),
    R2(B_STICKY_PISTON, 1, 0, B_PISTON, 1, I_SLIMEBALL, 1),
    R2(I_FLINT_STEEL,  1, 0, I_IRON_INGOT, 1, I_FLINT, 1),
    R1(B_GLOWSTONE,    1, 0, I_GLOWSTONE_DUST, 4),
};
const int RECIPE_N = (int)(sizeof(RECIPES) / sizeof(RECIPES[0]));

int can_craft(const Inventory *inv, int r)
{
    int i;
    if (r < 0 || r >= RECIPE_N) return 0;
    for (i = 0; i < RECIPE_IN; i++)
        if (RECIPES[r].n[i] && inv_count(inv, RECIPES[r].in[i]) < RECIPES[r].n[i]) return 0;
    return 1;
}

const item_t CREATIVE_ITEMS[] = {
    B_GRASS, B_DIRT, B_STONE, B_COBBLE, B_LOG, B_PLANKS, B_LEAVES, B_SAND, B_GLASS, B_BRICK,
    B_LAMP, B_COAL_ORE, B_IRON_ORE, B_TABLE, B_FURNACE, B_CHEST, B_PLANK_SLAB, B_COBBLE_SLAB,
    B_PLANK_STAIRS, B_COBBLE_STAIRS, B_DOOR, B_BEDROCK, B_WATER,
    B_GRAVEL, B_SANDSTONE, B_GOLD_ORE, B_DIAMOND_ORE, B_OBSIDIAN, B_ICE, B_SNOW, B_CACTUS,
    B_TALL_GRASS, B_DANDELION, B_ROSE, B_DEAD_BUSH,
    B_BIRCH_LOG, B_BIRCH_LEAVES, B_SPRUCE_LOG, B_SPRUCE_LEAVES, B_SUGAR_CANE, B_PUMPKIN,
    B_BROWN_MUSHROOM, B_RED_MUSHROOM, B_CLAY, B_LAPIS_ORE, B_REDSTONE_ORE, B_SNOW_LAYER,
    B_WOOL, B_MOSSY_COBBLE, B_SPAWNER,
    B_TORCH, B_REDSTONE_TORCH, B_LEVER, B_BUTTON, B_STONE_PLATE, B_WOOD_PLATE, B_REPEATER, B_PISTON, B_STICKY_PISTON,
    B_NETHERRACK, B_SOUL_SAND, B_GLOWSTONE, I_REDSTONE, I_FLINT_STEEL, I_GLOWSTONE_DUST,
    I_BUCKET, I_WATER_BUCKET, I_LAVA_BUCKET, I_BOW, I_ARROW, I_COOKED_PORKCHOP,
    I_SHEARS, I_EGG, I_MILK_BUCKET, I_SADDLE, I_SLIMEBALL, I_INK_SAC, 0
};

/* ---- day and night ---- */
int sky_dark(uint32_t time)
{
    int32_t t = (int32_t)(time % DAY_TICKS);
    if (t < 12000) return 0;                             /* day */
    if (t < 13800) return (t - 12000) * 11 / 1800;       /* dusk */
    if (t < 22200) return 11;                            /* night */
    return 11 - (t - 22200) * 11 / 1800;                 /* dawn */
}

/* ---- icons for plain items (original pixel art, drawn by code) ---- */
static unsigned h16(int x, int y) { unsigned h = (unsigned)(x * 73 + y * 151) * 2654435761u; return h >> 24; }
static uint16_t px(int r, int g, int b) { return (uint16_t)(0x8000 | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3)); }

void item_icon(item_t it, uint16_t out[256])
{
    const ItemInfo *t = item_info(it);
    uint16_t head = px(150, 112, 66);
    int x, y;
    memset(out, 0, 256 * sizeof(uint16_t));
    if (!t || it < I_STICK) return;
    if (t->tier == 2) head = px(130, 130, 134);
    if (t->tier == 3) head = px(220, 220, 226);
    if (t->tier == 4) head = px(110, 230, 226);
    if (it >= I_GOLD_PICK && it <= I_GOLD_SWORD) head = px(246, 214, 60);
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        uint16_t c = 0;
        int d = x + y;                                     /* the handle runs corner to corner */
        int handle = (d == 15 || d == 16) && x >= 2 && x <= 10;
        switch (it) {
        case I_STICK: if (d == 15 || d == 16) c = (x & 1) ? px(110, 80, 44) : px(150, 112, 66); if (x < 3 || x > 12) c = 0; break;
        case I_COAL: case I_CHARCOAL:
            if ((x - 8) * (x - 8) + (y - 8) * (y - 8) < 26) c = ((x * 7 + y * 3) % 5) ? px(36, 34, 36) : px(80, 78, 80);
            if (it == I_CHARCOAL && c && y < 6) c = px(70, 52, 34);
            break;
        case I_IRON_INGOT:
            if (y >= 6 && y <= 10 && x >= 2 + (10 - y) / 2 && x <= 13 - (10 - y) / 2) c = y == 6 ? px(240, 240, 240) : px(200, 200, 206);
            break;
        case I_GOLD_INGOT:
            if (y >= 6 && y <= 10 && x >= 2 + (10 - y) / 2 && x <= 13 - (10 - y) / 2) c = y == 6 ? px(255, 240, 150) : px(240, 200, 50);
            break;
        case I_DIAMOND: {
            int dx = x < 8 ? 7 - x : x - 8;
            if (y >= 3 && y <= 12 && dx <= (y < 6 ? 2 + (y - 3) * 2 : 12 - y)) c = (dx + y) % 4 ? px(110, 230, 226) : px(220, 255, 255);
        } break;
        case I_BUCKET: case I_WATER_BUCKET: case I_LAVA_BUCKET: case I_MILK_BUCKET:
            if (y >= 4 && y <= 13 && x >= 3 + (y - 4) / 4 && x <= 12 - (y - 4) / 4)
                c = (y == 4 && x > 3 && x < 12 && it != I_BUCKET) ? (it == I_WATER_BUCKET ? px(52, 100, 220) : it == I_MILK_BUCKET ? px(250, 250, 250) : px(240, 110, 20))
                  : (y == 4 || x == 3 + (y - 4) / 4 || x == 12 - (y - 4) / 4 || y == 13) ? px(150, 150, 156) : (y == 4 ? 0 : px(200, 200, 206));
            if (y == 4 && x > 3 && x < 12 && it == I_BUCKET) c = px(60, 60, 64);   /* looking into it */
            if ((y == 2 || y == 3) && (x == 3 || x == 12)) c = px(150, 150, 156);  /* the handle */
            if (y == 1 && x >= 4 && x <= 11) c = px(150, 150, 156);
            break;
        case I_PORKCHOP: case I_COOKED_PORKCHOP:          /* a chop with a strip of fat along one side */
            if ((x - 8) * (x - 8) * 2 + (y - 8) * (y - 8) * 3 < 80 + x * 2)
                c = (x + y > 19) ? px(240, 230, 210) : it == I_PORKCHOP ? px(232, 130, 130) : px(150, 90, 50);
            if (c && it == I_PORKCHOP && (x * 3 + y) % 7 == 0 && x + y <= 19) c = px(200, 90, 96);
            break;
        case I_LEATHER:
            if (x >= 3 && x <= 12 && y >= 3 && y <= 12 && !((x == 3 || x == 12) && (y == 3 || y == 12)))
                c = ((x + y) % 5 == 0) ? px(120, 64, 34) : px(160, 92, 50);
            break;
        case I_FEATHER: {
            int sx = x + y - 15;                           /* along the shaft, corner to corner */
            if (d == 15 && x >= 3 && x <= 12) c = px(200, 200, 200);
            else if (x >= 5 && x <= 12 && sx >= -3 && sx <= 3 && x - y > -9) c = px(245, 245, 240);
        } break;
        case I_STRING:
            if (y == 8 + (x % 4 == 1 ? 1 : x % 4 == 3 ? -1 : 0) && x >= 2 && x <= 13) c = px(230, 230, 230);
            break;
        case I_BONE:
            if (d == 15 || d == 16) c = (x >= 3 && x <= 12) ? px(232, 228, 208) : 0;
            if ((x == 3 || x == 4) && (y == 10 || y == 13 || y == 11 || y == 12) && x + y >= 13) c = px(232, 228, 208);
            if ((x == 11 || x == 12) && (y == 2 || y == 3 || y == 4 || y == 5) && x + y <= 17) c = px(232, 228, 208);
            break;
        case I_ARROW:
            if (d == 15 && x >= 3 && x <= 11) c = px(150, 112, 66);
            if (x >= 11 && y <= 4 && x + y >= 14 && x + y <= 16) c = px(200, 200, 206);   /* the flint tip */
            if (x <= 4 && y >= 11 && (x + y == 14 || x + y == 17 || x + y == 15)) c = px(240, 240, 240);   /* feathers */
            break;
        case I_GUNPOWDER:
            if ((x - 8) * (x - 8) + (y - 10) * (y - 10) * 2 < 36 && y >= 6) c = ((x * 5 + y * 3) % 4) ? px(70, 70, 72) : px(120, 120, 124);
            break;
        case I_BOW:
            if ((x - 2) * (x - 2) + (y - 2) * (y - 2) >= 100 && (x - 2) * (x - 2) + (y - 2) * (y - 2) <= 132 && x >= 2 && y >= 2)
                c = px(140, 96, 50);                       /* the curved wood */
            if (d == 14 && x >= 3 && x <= 11) c = px(220, 220, 220);   /* the string */
            break;
        case I_FLINT:
            if (y >= 4 && y <= 12 && x >= 5 + (12 - y) / 3 && x <= 11 - (y - 4) / 4) c = (x + y) % 3 ? px(50, 50, 54) : px(100, 100, 106);
            break;
        case I_SHEARS:                                     /* two blades crossing, with round grips */
            if ((d == 15 || d == 16) && x >= 7 && x <= 13) c = px(220, 220, 226);
            if ((x == y + 1 || x == y + 2) && x >= 7 && x <= 13) c = px(200, 200, 206);
            if ((x - 4) * (x - 4) + (y - 4) * (y - 4) <= 5 && (x - 4) * (x - 4) + (y - 4) * (y - 4) >= 2) c = px(60, 60, 64);
            if ((x - 4) * (x - 4) + (y - 11) * (y - 11) <= 5 && (x - 4) * (x - 4) + (y - 11) * (y - 11) >= 2) c = px(60, 60, 64);
            break;
        case I_EGG:
            if ((x - 8) * (x - 8) * 4 + (y - 9) * (y - 9) * 3 < 110 - y * 2) c = (x < 7 && y < 8) ? px(255, 248, 230) : px(236, 220, 190);
            break;
        case I_SADDLE:                                     /* the seat, its flaps and a buckle */
            if (y >= 4 && y <= 8 && x >= 3 && x <= 12) c = y == 4 ? px(170, 100, 54) : px(130, 70, 36);
            if (y >= 9 && y <= 13 && (x == 4 || x == 5 || x == 10 || x == 11)) c = px(110, 60, 30);
            if (y == 12 && (x == 4 || x == 11)) c = px(200, 200, 206);
            break;
        case I_REDSTONE:                                   /* a little heap of red dust */
        case I_GLOWSTONE_DUST:
            if ((x - 8) * (x - 8) + (y - 10) * (y - 10) * 3 < 40 && y >= 6 && (h16(x, y) % 4))
                c = it == I_REDSTONE ? ((x + y) % 3 ? px(190, 20, 16) : px(250, 70, 60)) : ((x + y) % 3 ? px(220, 180, 90) : px(255, 236, 160));
            break;
        case I_FLINT_STEEL:                                /* a steel ring and a flint */
            if ((x - 6) * (x - 6) + (y - 7) * (y - 7) < 20 && (x - 6) * (x - 6) + (y - 7) * (y - 7) > 7) c = px(200, 200, 206);
            if (x >= 9 && x <= 13 && y >= 8 && y <= 13 && x + y >= 19) c = px(60, 60, 66);
            break;
        case I_SLIMEBALL:
            if ((x - 8) * (x - 8) + (y - 8) * (y - 8) < 22) c = (x < 7 && y < 7) ? px(170, 240, 150) : px(100, 200, 80);
            break;
        case I_INK_SAC:
            if ((x - 8) * (x - 8) + (y - 9) * (y - 9) < 24 || (x >= 7 && x <= 9 && y >= 2 && y <= 5)) c = (x < 7 && y < 8) ? px(60, 60, 80) : px(24, 24, 34);
            break;
        case I_APPLE:
            if ((x - 8) * (x - 8) + (y - 9) * (y - 9) < 30) c = (x < 7 && y < 8) ? px(240, 90, 80) : px(200, 30, 30);
            if (x == 8 && y >= 1 && y <= 4) c = px(90, 60, 30);
            if (y == 2 && (x == 9 || x == 10)) c = px(60, 150, 50);
            break;
        default:
            if (handle) c = px(110, 80, 44);
            switch (t->tool) {
            case TOOL_PICK:   if ((y == 3 && x >= 4 && x <= 13) || (y == 4 && (x == 3 || x == 14)) || (x == 12 && y >= 3 && y <= 5)) c = head; break;
            case TOOL_AXE:    if (x >= 9 && x <= 13 && y >= 2 && y <= 6 && x - y >= 5) c = head; break;
            case TOOL_SHOVEL: if (x >= 10 && x <= 13 && y >= 2 && y <= 5) c = head; break;
            case TOOL_SWORD:  if (d == 15 || d == 16) c = x <= 4 ? px(110, 80, 44) : head; if (x == 4 && y == 10) c = px(80, 60, 30); break;
            }
            break;
        }
        out[y * 16 + x] = c;
    }
}
