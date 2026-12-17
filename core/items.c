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
    /* 0.7.1 */
    { "Paper",          "paper",          64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Sugar",          "sugar",          64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Bowl",           "bowl",           64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Mushroom stew",  "mushroom_stew",   1, TOOL_NONE, 0, 1, 0, 6, 0, 0, 0, I_BOWL },
    { "Clay ball",      "clay_ball",      64, TOOL_NONE, 0, 1, 0, 0, 0, 0, I_BRICK, 0 },
    { "Brick",          "brick",          64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Lapis lazuli",   "lapis_lazuli",   64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Snowball",       "snowball",       16, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    /* armor: tier is the slot it is worn in, speed the material (wear as in Beta: base uses x 3, doubled per level) */
#define A(n, id, slot, lv) { n, id, 1, TOOL_ARMOR, slot, lv, (uint16_t)(ARMOR_USES(slot) * 3 << (lv)), 0, 0, 0, 0, 0 }
#define ARMOR_USES(slot) ((slot) == 0 ? 11 : (slot) == 1 ? 16 : (slot) == 2 ? 15 : 13)
    A("Leather cap",        "leather_helmet",        0, 0), A("Leather tunic",        "leather_chestplate",    1, 0),
    A("Leather pants",      "leather_leggings",      2, 0), A("Leather boots",        "leather_boots",         3, 0),
    A("Chain helmet",       "chainmail_helmet",      0, 1), A("Chain chestplate",     "chainmail_chestplate",  1, 1),
    A("Chain leggings",     "chainmail_leggings",    2, 1), A("Chain boots",          "chainmail_boots",       3, 1),
    A("Iron helmet",        "iron_helmet",           0, 2), A("Iron chestplate",      "iron_chestplate",       1, 2),
    A("Iron leggings",      "iron_leggings",         2, 2), A("Iron boots",           "iron_boots",            3, 2),
    A("Golden helmet",      "golden_helmet",         0, 1), A("Golden chestplate",    "golden_chestplate",     1, 1),
    A("Golden leggings",    "golden_leggings",       2, 1), A("Golden boots",         "golden_boots",          3, 1),
    A("Diamond helmet",     "diamond_helmet",        0, 3), A("Diamond chestplate",   "diamond_chestplate",    1, 3),
    A("Diamond leggings",   "diamond_leggings",      2, 3), A("Diamond boots",        "diamond_boots",         3, 3),
#undef A
#undef ARMOR_USES
    /* 0.8: home and farming */
    T("Wooden hoe",     "wooden_hoe",     TOOL_HOE,    1, 1, 59),
    T("Stone hoe",      "stone_hoe",      TOOL_HOE,    2, 1, 131),
    T("Iron hoe",       "iron_hoe",       TOOL_HOE,    3, 1, 250),
    T("Golden hoe",     "golden_hoe",     TOOL_HOE,    1, 1, 32),
    T("Diamond hoe",    "diamond_hoe",    TOOL_HOE,    4, 1, 1561),
    { "Seeds",          "wheat_seeds",    64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Wheat",          "wheat",          64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Bread",          "bread",          64, TOOL_NONE, 0, 1, 0, 5, 0, 0, 0, 0 },
    { "Book",           "book",           64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    T("Fishing rod",    "fishing_rod",    TOOL_NONE,   0, 1, 64),
    { "Raw fish",       "cod",            64, TOOL_NONE, 0, 1, 0, 2, 0, 0, I_COOKED_FISH, 0 },
    { "Cooked fish",    "cooked_cod",     64, TOOL_NONE, 0, 1, 0, 5, 0, 0, 0, 0 },
    { "Golden apple",   "golden_apple",    1, TOOL_NONE, 0, 1, 0, 20, 0, 0, 0, 0 },
    { "Compass",        "compass",        64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Clock",          "clock",          64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Map",            "map",             1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Rose red",       "red_dye",        64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Cactus green",   "green_dye",      64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Purple dye",     "purple_dye",     64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Cyan dye",       "cyan_dye",       64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Light gray dye", "light_gray_dye", 64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Gray dye",       "gray_dye",       64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Pink dye",       "pink_dye",       64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Lime dye",       "lime_dye",       64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Dandelion yellow","yellow_dye",    64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Light blue dye", "light_blue_dye", 64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Magenta dye",    "magenta_dye",    64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Orange dye",     "orange_dye",     64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Bone meal",      "bone_meal",      64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Cocoa beans",    "cocoa_beans",    64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },   /* 0.8.1 */
    /* 0.9 */
    { "Cookie",         "cookie",          8, TOOL_NONE, 0, 1, 0, 1, 0, 0, 0, 0 },
    { "Boat",           "boat",            1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Minecart",       "minecart",        1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Storage minecart","chest_minecart", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Powered minecart","furnace_minecart",1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Music disc 13",  "music_disc_13",   1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Music disc cat", "music_disc_cat",  1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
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
    BLOCK_ITEMS[B_BIRCH_PLANKS].burn = BLOCK_ITEMS[B_SPRUCE_PLANKS].burn = 300;     /* 0.7.3 */
    BLOCK_ITEMS[B_BIRCH_SLAB].burn = BLOCK_ITEMS[B_SPRUCE_SLAB].burn = 150;
    BLOCK_ITEMS[B_BIRCH_STAIRS].burn = BLOCK_ITEMS[B_SPRUCE_STAIRS].burn = 300;
    BLOCK_ITEMS[B_DOOR].stack = BLOCK_ITEMS[B_BIRCH_DOOR].stack = BLOCK_ITEMS[B_SPRUCE_DOOR].stack = 1;
    BLOCK_ITEMS[B_BED].stack = BLOCK_ITEMS[B_CAKE].stack = BLOCK_ITEMS[B_SIGN].stack = 1;           /* 0.8, as in Beta */
    BLOCK_ITEMS[B_LADDER].burn = BLOCK_ITEMS[B_FENCE].burn = BLOCK_ITEMS[B_TRAPDOOR].burn = BLOCK_ITEMS[B_BOOKSHELF].burn = 300;
    BLOCK_ITEMS[B_COBBLE].smelt = B_STONE;
    BLOCK_ITEMS[B_SAND].smelt = B_GLASS;
    BLOCK_ITEMS[B_CACTUS].smelt = I_CACTUS_GREEN;       /* 0.8, as in Beta */
    BLOCK_ITEMS[B_IRON_ORE].smelt = I_IRON_INGOT;
    BLOCK_ITEMS[B_GOLD_ORE].smelt = I_GOLD_INGOT;
    BLOCK_ITEMS[B_DEAD_BUSH].burn = 100;
    BLOCK_ITEMS[B_WOOD_PLATE].burn = BLOCK_ITEMS[B_BIRCH_PLATE].burn = BLOCK_ITEMS[B_SPRUCE_PLATE].burn = 300;
    BLOCK_ITEMS[B_BIRCH_BUTTON].burn = BLOCK_ITEMS[B_SPRUCE_BUTTON].burn = 100;
    BLOCK_ITEMS[B_REDSTONE_ORE].smelt = I_REDSTONE;
    BLOCK_ITEMS[B_PISTON_HEAD].stack = 0;               /* never an item */
    BLOCK_ITEMS[B_PORTAL].stack = 0;
    BLOCK_ITEMS[B_IRON_DOOR].stack = 1;                 /* 0.7.1 */
    BLOCK_ITEMS[B_OAK_SAPLING].burn = 100;
    BLOCK_ITEMS[B_BIRCH_SAPLING].burn = 100;
    BLOCK_ITEMS[B_SPRUCE_SAPLING].burn = 100;
    BLOCK_ITEMS[B_NOTE_BLOCK].burn = BLOCK_ITEMS[B_JUKEBOX].burn = BLOCK_ITEMS[B_LOCKED_CHEST].burn = 300;   /* 0.9.3: wooden, as in Beta */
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
    /* 0.8.1: plain items first. The wheat crop block and the wheat item share the name "wheat", and only the
     * item is ever carried, so a saved stack of wheat must come back as wheat, not as the crop */
    for (i = I_STICK; i < I_END; i++) if (!strcmp(PLAIN[i - I_STICK].id_name, name)) return i;
    for (i = 1; i < B_COUNT; i++) if (!strcmp(BLOCKS[i].id_name, name)) return i;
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
    R1(B_BRICK,        1, 0, I_BRICK, 4),            /* 0.7.1: real bricks, from clay fired in a furnace (kept at this number) */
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
    R1(B_BIRCH_PLANKS, 4, 0, B_BIRCH_LOG, 1),    /* 0.7.3: each log makes its own planks */
    R1(B_SPRUCE_PLANKS, 4, 0, B_SPRUCE_LOG, 1),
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
    /* 0.7.1: uses for what 0.5 and 0.6 added, ore blocks, slabs, the iron door and armor */
    R1(I_PAPER,        3, 1, B_SUGAR_CANE, 3),
    R1(I_SUGAR,        1, 0, B_SUGAR_CANE, 1),
    R2(B_JACK_O_LANTERN, 1, 0, B_PUMPKIN, 1, B_TORCH, 1),
    R1(I_BOWL,         4, 1, B_PLANKS, 3),
    R3(I_MUSHROOM_STEW, 1, 0, I_BOWL, 1, B_BROWN_MUSHROOM, 1, B_RED_MUSHROOM, 1),
    R1(B_SNOW,         1, 0, I_SNOWBALL, 4),
    R1(B_CLAY,         1, 0, I_CLAY_BALL, 4),
    R1(B_IRON_BLOCK,   1, 1, I_IRON_INGOT, 9),
    R1(I_IRON_INGOT,   9, 0, B_IRON_BLOCK, 1),
    R1(B_GOLD_BLOCK,   1, 1, I_GOLD_INGOT, 9),
    R1(I_GOLD_INGOT,   9, 0, B_GOLD_BLOCK, 1),
    R1(B_DIAMOND_BLOCK, 1, 1, I_DIAMOND, 9),
    R1(I_DIAMOND,      9, 0, B_DIAMOND_BLOCK, 1),
    R1(B_LAPIS_BLOCK,  1, 1, I_LAPIS, 9),
    R1(I_LAPIS,        9, 0, B_LAPIS_BLOCK, 1),
    R1(B_STONE_SLAB,   6, 1, B_STONE, 3),
    R1(B_SANDSTONE_SLAB, 6, 1, B_SANDSTONE, 3),
    R1(B_IRON_DOOR,    1, 1, I_IRON_INGOT, 6),
    R1(I_LEATHER_HELMET, 1, 1, I_LEATHER, 5),
    R1(I_LEATHER_CHEST,  1, 1, I_LEATHER, 8),
    R1(I_LEATHER_LEGS,   1, 1, I_LEATHER, 7),
    R1(I_LEATHER_BOOTS,  1, 1, I_LEATHER, 4),
    R1(I_IRON_HELMET,    1, 1, I_IRON_INGOT, 5),
    R1(I_IRON_CHEST,     1, 1, I_IRON_INGOT, 8),
    R1(I_IRON_LEGS,      1, 1, I_IRON_INGOT, 7),
    R1(I_IRON_BOOTS,     1, 1, I_IRON_INGOT, 4),
    R1(I_GOLD_HELMET,    1, 1, I_GOLD_INGOT, 5),
    R1(I_GOLD_CHEST,     1, 1, I_GOLD_INGOT, 8),
    R1(I_GOLD_LEGS,      1, 1, I_GOLD_INGOT, 7),
    R1(I_GOLD_BOOTS,     1, 1, I_GOLD_INGOT, 4),
    R1(I_DIAMOND_HELMET, 1, 1, I_DIAMOND, 5),
    R1(I_DIAMOND_CHEST,  1, 1, I_DIAMOND, 8),
    R1(I_DIAMOND_LEGS,   1, 1, I_DIAMOND, 7),
    R1(I_DIAMOND_BOOTS,  1, 1, I_DIAMOND, 4),
    /* 0.7.3: birch and spruce make their own slabs, stairs, doors, buttons and plates */
    R1(B_BIRCH_SLAB,    6, 1, B_BIRCH_PLANKS, 3),
    R1(B_SPRUCE_SLAB,   6, 1, B_SPRUCE_PLANKS, 3),
    R1(B_BIRCH_STAIRS,  4, 1, B_BIRCH_PLANKS, 6),
    R1(B_SPRUCE_STAIRS, 4, 1, B_SPRUCE_PLANKS, 6),
    R1(B_BIRCH_DOOR,    1, 1, B_BIRCH_PLANKS, 6),
    R1(B_SPRUCE_DOOR,   1, 1, B_SPRUCE_PLANKS, 6),
    R1(B_BIRCH_BUTTON,  1, 0, B_BIRCH_PLANKS, 1),
    R1(B_SPRUCE_BUTTON, 1, 0, B_SPRUCE_PLANKS, 1),
    R1(B_BIRCH_PLATE,   1, 0, B_BIRCH_PLANKS, 2),
    R1(B_SPRUCE_PLATE,  1, 0, B_SPRUCE_PLANKS, 2),
    /* 0.8: farming, food and dyes (shapeless, so a hoe is its 2 heads and 2 sticks) */
    R2(I_WOOD_HOE,     1, 1, B_PLANKS, 2, I_STICK, 2),
    R2(I_STONE_HOE,    1, 1, B_COBBLE, 2, I_STICK, 2),
    R2(I_IRON_HOE,     1, 1, I_IRON_INGOT, 2, I_STICK, 2),
    R2(I_GOLD_HOE,     1, 1, I_GOLD_INGOT, 2, I_STICK, 2),
    R2(I_DIAMOND_HOE,  1, 1, I_DIAMOND, 2, I_STICK, 2),
    R1(I_BREAD,        1, 1, I_WHEAT, 3),
    R4(B_CAKE,         1, 1, I_MILK_BUCKET, 3, I_SUGAR, 2, I_EGG, 1, I_WHEAT, 3),   /* the 3 buckets come back empty */
    R2(I_GOLDEN_APPLE, 1, 1, B_GOLD_BLOCK, 8, I_APPLE, 1),
    R1(I_BONE_MEAL,    3, 0, I_BONE, 1),
    R1(I_ROSE_RED,     2, 0, B_ROSE, 1),
    R1(I_DANDELION_YELLOW, 2, 0, B_DANDELION, 1),
    R2(I_ORANGE_DYE,   2, 0, I_ROSE_RED, 1, I_DANDELION_YELLOW, 1),
    R2(I_PINK_DYE,     2, 0, I_ROSE_RED, 1, I_BONE_MEAL, 1),
    R2(I_LIME_DYE,     2, 0, I_CACTUS_GREEN, 1, I_BONE_MEAL, 1),
    R2(I_GRAY_DYE,     2, 0, I_INK_SAC, 1, I_BONE_MEAL, 1),
    R2(I_LIGHT_GRAY_DYE, 2, 0, I_GRAY_DYE, 1, I_BONE_MEAL, 1),
    R2(I_LIGHT_GRAY_DYE, 3, 0, I_INK_SAC, 1, I_BONE_MEAL, 2),
    R2(I_LIGHT_BLUE_DYE, 2, 0, I_LAPIS, 1, I_BONE_MEAL, 1),
    R2(I_CYAN_DYE,     2, 0, I_LAPIS, 1, I_CACTUS_GREEN, 1),
    R2(I_PURPLE_DYE,   2, 0, I_LAPIS, 1, I_ROSE_RED, 1),
    R2(I_MAGENTA_DYE,  2, 0, I_PURPLE_DYE, 1, I_PINK_DYE, 1),
    R3(I_MAGENTA_DYE,  3, 0, I_LAPIS, 1, I_ROSE_RED, 1, I_PINK_DYE, 1),
    R3(I_MAGENTA_DYE,  4, 0, I_LAPIS, 1, I_ROSE_RED, 2, I_BONE_MEAL, 1),
    /* a dye and wool of any other colour make wool of the dye's colour (bone meal: white). Brown (cocoa) is at the end, 0.8.1 */
    R2(B_ORANGE_WOOL,  1, 0, I_ORANGE_DYE, 1, B_WOOL, 1),
    R2(B_MAGENTA_WOOL, 1, 0, I_MAGENTA_DYE, 1, B_WOOL, 1),
    R2(B_LIGHT_BLUE_WOOL, 1, 0, I_LIGHT_BLUE_DYE, 1, B_WOOL, 1),
    R2(B_YELLOW_WOOL,  1, 0, I_DANDELION_YELLOW, 1, B_WOOL, 1),
    R2(B_LIME_WOOL,    1, 0, I_LIME_DYE, 1, B_WOOL, 1),
    R2(B_PINK_WOOL,    1, 0, I_PINK_DYE, 1, B_WOOL, 1),
    R2(B_GRAY_WOOL,    1, 0, I_GRAY_DYE, 1, B_WOOL, 1),
    R2(B_LIGHT_GRAY_WOOL, 1, 0, I_LIGHT_GRAY_DYE, 1, B_WOOL, 1),
    R2(B_CYAN_WOOL,    1, 0, I_CYAN_DYE, 1, B_WOOL, 1),
    R2(B_PURPLE_WOOL,  1, 0, I_PURPLE_DYE, 1, B_WOOL, 1),
    R2(B_BLUE_WOOL,    1, 0, I_LAPIS, 1, B_WOOL, 1),
    R2(B_GREEN_WOOL,   1, 0, I_CACTUS_GREEN, 1, B_WOOL, 1),
    R2(B_RED_WOOL,     1, 0, I_ROSE_RED, 1, B_WOOL, 1),
    R2(B_BLACK_WOOL,   1, 0, I_INK_SAC, 1, B_WOOL, 1),
    R2(B_WOOL,         1, 0, I_BONE_MEAL, 1, B_WOOL, 1),
    /* 0.8: home */
    R2(B_BED,           1, 1, B_WOOL, 3, B_PLANKS, 3),
    R1(B_LADDER,        2, 1, I_STICK, 7),
    R1(B_FENCE,         2, 1, I_STICK, 6),
    R1(B_TRAPDOOR,      2, 1, B_PLANKS, 6),
    R2(B_PAINTING,      1, 1, I_STICK, 8, B_WOOL, 1),
    R1(I_BOOK,          1, 0, I_PAPER, 3),
    R2(B_BOOKSHELF,     1, 1, B_PLANKS, 6, I_BOOK, 3),
    R2(B_SIGN,          3, 1, B_PLANKS, 6, I_STICK, 1),          /* 0.8: signs, fishing, compass, clock, map */
    R2(I_FISHING_ROD,   1, 1, I_STICK, 3, I_STRING, 2),
    R2(I_COMPASS,       1, 1, I_IRON_INGOT, 4, I_REDSTONE, 1),
    R2(I_CLOCK,         1, 1, I_GOLD_INGOT, 4, I_REDSTONE, 1),
    R2(I_MAP,           1, 1, I_PAPER, 8, I_COMPASS, 1),
    R2(B_BROWN_WOOL,    1, 0, I_COCOA_BEANS, 1, B_WOOL, 1),      /* 0.8.1: cocoa beans dye wool brown */
    R2(I_COOKIE,        8, 1, I_WHEAT, 2, I_COCOA_BEANS, 1),     /* 0.9: wheat, cocoa, wheat in a row, as in Beta */
    R2(B_TNT,           1, 1, I_GUNPOWDER, 5, B_SAND, 4),        /* 0.9: gunpowder and sand in an X */
    R1(I_CHAIN_HELMET,  1, 1, B_FIRE, 5),                        /* 0.9: Beta's chain armor is made of fire, which no */
    R1(I_CHAIN_CHEST,   1, 1, B_FIRE, 8),                        /* survival player can hold, so as there it is never made */
    R1(I_CHAIN_LEGS,    1, 1, B_FIRE, 7),
    R1(I_CHAIN_BOOTS,   1, 1, B_FIRE, 4),
    /* 0.9: rails, minecarts and boats, at Beta's counts */
    R2(B_RAIL,          16, 1, I_IRON_INGOT, 6, I_STICK, 1),
    R3(B_POWERED_RAIL,   6, 1, I_GOLD_INGOT, 6, I_STICK, 1, I_REDSTONE, 1),
    R3(B_DETECTOR_RAIL,  6, 1, I_IRON_INGOT, 6, B_STONE_PLATE, 1, I_REDSTONE, 1),
    R1(I_MINECART,       1, 1, I_IRON_INGOT, 5),
    R2(I_STORAGE_MINECART, 1, 0, B_CHEST, 1, I_MINECART, 1),
    R2(I_POWERED_MINECART, 1, 0, B_FURNACE, 1, I_MINECART, 1),
    R1(I_BOAT,           1, 1, B_PLANKS, 5),
    R2(B_NOTE_BLOCK,    1, 1, B_PLANKS, 8, I_REDSTONE, 1),      /* 0.9: music */
    R2(B_JUKEBOX,       1, 1, B_PLANKS, 8, I_DIAMOND, 1),
    R3(B_DISPENSER,     1, 1, B_COBBLE, 7, I_BOW, 1, I_REDSTONE, 1),
};
const int RECIPE_N = (int)(sizeof(RECIPES) / sizeof(RECIPES[0]));

/* 0.7.3: a recipe that asks for oak planks takes planks of any wood, unless what it makes is of one wood */
static int any_wood(int r, int i)
{
    item_t o = RECIPES[r].out;
    return RECIPES[r].in[i] == B_PLANKS && !IS_SLAB(o) && !IS_STAIRS(o) && !IS_PLANKS(o) && !IS_WOOD_DOOR(o)
        && !IS_BUTTON(o) && !IS_WOOD_PLATE(o);
}

/* 0.8: dyeing wool takes wool of any colour but the one it makes */
static int any_wool(int r, int i)
{
    return RECIPES[r].in[i] == B_WOOL && IS_WOOL(RECIPES[r].out);
}

int craft_count(const Inventory *inv, int r, int i)
{
    if (any_wood(r, i)) return inv_count(inv, B_PLANKS) + inv_count(inv, B_BIRCH_PLANKS) + inv_count(inv, B_SPRUCE_PLANKS);
    if (any_wool(r, i)) {
        int c, n = 0;
        for (c = 0; c < 16; c++) if (WOOL_OF(c) != RECIPES[r].out) n += inv_count(inv, (item_t)WOOL_OF(c));
        return n;
    }
    return inv_count(inv, RECIPES[r].in[i]);
}

void craft_take(Inventory *inv, int r)
{
    int i;
    for (i = 0; i < RECIPE_IN; i++) {
        int n = RECIPES[r].n[i];
        if (!n) continue;
        if (any_wood(r, i)) {                           /* oak first, then birch, then spruce */
            static const item_t W[3] = { B_PLANKS, B_BIRCH_PLANKS, B_SPRUCE_PLANKS };
            int k;
            for (k = 0; k < 3 && n > 0; k++) {
                int have = inv_count(inv, W[k]), take = have < n ? have : n;
                inv_take(inv, W[k], take);
                n -= take;
            }
        } else if (any_wool(r, i)) {                    /* white first, then the colours in order */
            int c;
            for (c = 0; c < 16 && n > 0; c++) {
                item_t wool = (item_t)WOOL_OF(c);
                int have = wool == RECIPES[r].out ? 0 : inv_count(inv, wool), take = have < n ? have : n;
                inv_take(inv, wool, take);
                n -= take;
            }
        } else inv_take(inv, RECIPES[r].in[i], n);
    }
}

int can_craft(const Inventory *inv, int r)
{
    int i;
    if (r < 0 || r >= RECIPE_N) return 0;
    for (i = 0; i < RECIPE_IN; i++)
        if (RECIPES[r].n[i] && craft_count(inv, r, i) < RECIPES[r].n[i]) return 0;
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
    I_SHEARS, I_EGG, I_MILK_BUCKET, I_SADDLE, I_SLIMEBALL, I_INK_SAC,
    B_OAK_SAPLING, B_BIRCH_SAPLING, B_SPRUCE_SAPLING, B_IRON_DOOR, B_STONE_SLAB, B_SANDSTONE_SLAB, B_SMOOTH_STONE,
    B_JACK_O_LANTERN, B_IRON_BLOCK, B_GOLD_BLOCK, B_DIAMOND_BLOCK, B_LAPIS_BLOCK,
    I_PAPER, I_SUGAR, I_BOWL, I_MUSHROOM_STEW, I_CLAY_BALL, I_BRICK, I_LAPIS, I_SNOWBALL,
    I_LEATHER_HELMET, I_LEATHER_CHEST, I_LEATHER_LEGS, I_LEATHER_BOOTS, I_CHAIN_HELMET, I_CHAIN_CHEST, I_CHAIN_LEGS, I_CHAIN_BOOTS,
    I_IRON_HELMET, I_IRON_CHEST, I_IRON_LEGS, I_IRON_BOOTS, I_GOLD_HELMET, I_GOLD_CHEST, I_GOLD_LEGS, I_GOLD_BOOTS,
    I_DIAMOND_HELMET, I_DIAMOND_CHEST, I_DIAMOND_LEGS, I_DIAMOND_BOOTS,
    B_BIRCH_PLANKS, B_SPRUCE_PLANKS, B_BIRCH_SLAB, B_SPRUCE_SLAB, B_BIRCH_STAIRS, B_SPRUCE_STAIRS,   /* 0.7.3 */
    B_BIRCH_DOOR, B_SPRUCE_DOOR, B_BIRCH_BUTTON, B_SPRUCE_BUTTON, B_BIRCH_PLATE, B_SPRUCE_PLATE, B_SPONGE, B_COBWEB,
    B_BED, B_LADDER, B_FENCE, B_SIGN, B_BOOKSHELF, B_PAINTING, B_TRAPDOOR, B_CAKE,                     /* 0.8 */
    B_ORANGE_WOOL, B_MAGENTA_WOOL, B_LIGHT_BLUE_WOOL, B_YELLOW_WOOL, B_LIME_WOOL, B_PINK_WOOL, B_GRAY_WOOL, B_LIGHT_GRAY_WOOL,
    B_CYAN_WOOL, B_PURPLE_WOOL, B_BLUE_WOOL, B_BROWN_WOOL, B_GREEN_WOOL, B_RED_WOOL, B_BLACK_WOOL,
    I_WOOD_HOE, I_STONE_HOE, I_IRON_HOE, I_GOLD_HOE, I_DIAMOND_HOE, I_SEEDS, I_WHEAT, I_BREAD, I_BOOK, I_FISHING_ROD,
    I_RAW_FISH, I_COOKED_FISH, I_GOLDEN_APPLE, I_COMPASS, I_CLOCK, I_MAP,
    I_ROSE_RED, I_CACTUS_GREEN, I_PURPLE_DYE, I_CYAN_DYE, I_LIGHT_GRAY_DYE, I_GRAY_DYE, I_PINK_DYE,
    I_LIME_DYE, I_DANDELION_YELLOW, I_LIGHT_BLUE_DYE, I_MAGENTA_DYE, I_ORANGE_DYE, I_BONE_MEAL,
    I_COCOA_BEANS,                                      /* 0.8.1 */
    B_FERN, B_TNT, B_RAIL, B_POWERED_RAIL, B_DETECTOR_RAIL, B_NOTE_BLOCK, B_JUKEBOX, B_DISPENSER,   /* 0.9 */
    I_COOKIE, I_BOAT, I_MINECART, I_STORAGE_MINECART, I_POWERED_MINECART, I_DISC_13, I_DISC_CAT,
    B_LOCKED_CHEST,                                     /* 0.9.3, and the plain items creative never offered */
    I_STICK, I_COAL, I_CHARCOAL, I_IRON_INGOT, I_GOLD_INGOT, I_DIAMOND, I_APPLE, I_PORKCHOP,
    I_LEATHER, I_FEATHER, I_STRING, I_BONE, I_GUNPOWDER, I_FLINT,
    I_WOOD_PICK, I_WOOD_AXE, I_WOOD_SHOVEL, I_WOOD_SWORD, I_STONE_PICK, I_STONE_AXE, I_STONE_SHOVEL, I_STONE_SWORD,
    I_IRON_PICK, I_IRON_AXE, I_IRON_SHOVEL, I_IRON_SWORD, I_GOLD_PICK, I_GOLD_AXE, I_GOLD_SHOVEL, I_GOLD_SWORD,
    I_DIAMOND_PICK, I_DIAMOND_AXE, I_DIAMOND_SHOVEL, I_DIAMOND_SWORD, 0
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

/* 0.8: as in Beta, a bed can be slept in once the sky has dimmed a little, until just before sunrise */
int bed_time(uint32_t time) { return sky_dark(time) >= 4; }

/* ---- icons for plain items (original pixel art, drawn by code) ---- */
static unsigned h16(int x, int y) { unsigned h = (unsigned)(x * 73 + y * 151) * 2654435761u; return h >> 24; }
static uint16_t px(int r, int g, int b) { return (uint16_t)(0x8000 | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3)); }

/* 0.8: the wool colour a dye gives (0 white .. 15 black, as WOOL_RGB). Ink and lapis are Beta's black and blue */
int dye_color(item_t it)
{
    switch (it) {
    case I_BONE_MEAL: return 0;
    case I_ORANGE_DYE: return 1;
    case I_MAGENTA_DYE: return 2;
    case I_LIGHT_BLUE_DYE: return 3;
    case I_DANDELION_YELLOW: return 4;
    case I_LIME_DYE: return 5;
    case I_PINK_DYE: return 6;
    case I_GRAY_DYE: return 7;
    case I_LIGHT_GRAY_DYE: return 8;
    case I_CYAN_DYE: return 9;
    case I_PURPLE_DYE: return 10;
    case I_LAPIS: return 11;
    case I_COCOA_BEANS: return 12;                      /* 0.8.1: brown */
    case I_CACTUS_GREEN: return 13;
    case I_ROSE_RED: return 14;
    case I_INK_SAC: return 15;
    default: return -1;
    }
}

/* 0.8: the dye icons, in their wool colour. Dyes from a plant are a squeezed blob, mixed dyes and bone meal a heap of powder */
static void dye_icon(item_t it, uint16_t out[256])
{
    const uint8_t *k = WOOL_RGB[dye_color(it)];
    int blob = it == I_ROSE_RED || it == I_DANDELION_YELLOW || it == I_CACTUS_GREEN, x, y;
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        int on, hi, lo;
        if (it == I_COCOA_BEANS) {                      /* 0.8.1: a bean lying corner to corner, with a groove along it */
            int a = x + y - 15, b = x - y;
            if (a * a + 3 * b * b >= 72) continue;
            out[y * 16 + x] = b == 0 && a > -6 && a < 6 ? px(k[0] * 2 / 3, k[1] * 2 / 3, k[2] * 2 / 3)
                            : b < 0 ? px(k[0] + (255 - k[0]) / 4, k[1] + (255 - k[1]) / 4, k[2] + (255 - k[2]) / 4) : px(k[0], k[1], k[2]);
            continue;
        }
        if (blob) on = (x - 8) * (x - 8) + (y - 9) * (y - 9) < 22 || (y >= 3 && y <= 5 && x >= 7 + (5 - y) && x <= 9 - (5 - y) + 1);
        else on = (x - 8) * (x - 8) + (y - 10) * (y - 10) * 3 < 44 && y >= 5 && (h16(x, y) % 5);
        if (!on) continue;
        hi = blob ? (x < 7 && y < 9) : (h16(y, x) % 4 == 0);
        lo = blob ? (x + y > 19) : ((x + y) % 5 == 0);
        if (hi) out[y * 16 + x] = px(k[0] + (255 - k[0]) / 3, k[1] + (255 - k[1]) / 3, k[2] + (255 - k[2]) / 3);
        else if (lo) out[y * 16 + x] = px(k[0] * 2 / 3, k[1] * 2 / 3, k[2] * 2 / 3);
        else out[y * 16 + x] = px(k[0], k[1], k[2]);
    }
}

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
    if ((it >= I_GOLD_PICK && it <= I_GOLD_SWORD) || it == I_GOLD_HOE) head = px(246, 214, 60);
    if (dye_color(it) >= 0 && it != I_INK_SAC && it != I_LAPIS) { dye_icon(it, out); return; }   /* 0.8 */
    if (t->tool == TOOL_ARMOR) {                          /* 0.7.1: a helmet, chestplate, leggings or boots, in the material's colour */
        static const uint8_t COL[5][3] = { { 160, 92, 50 }, { 150, 150, 156 }, { 220, 220, 226 }, { 246, 214, 60 }, { 110, 230, 226 } };
        int kind = (it - I_LEATHER_HELMET) / 4;
        for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
            int on = 0;
            switch (t->tier) {
            case 0: on = y >= 3 && y <= 10 && x >= 3 && x <= 12 && !(y >= 7 && x >= 5 && x <= 10) && !(y == 3 && (x == 3 || x == 12)); break;
            case 1: on = y >= 2 && y <= 13 && x >= 2 && x <= 13 && !(y <= 3 && x >= 6 && x <= 9) && !(y >= 8 && (x <= 3 || x >= 12)); break;
            case 2: on = y >= 2 && y <= 13 && x >= 3 && x <= 12 && !(y >= 5 && x >= 7 && x <= 8); break;
            default: on = y >= 8 && y <= 13 && ((x >= 2 && x <= 6) || (x >= 9 && x <= 13)) && !(y < 11 && (x == 2 || x == 13)); break;
            }
            if (!on) continue;
            if (kind == 1 && (x + y) % 2) out[y * 16 + x] = px(90, 90, 96);   /* chain links */
            else {
                int sh = (x + y) % 7 == 0 ? 40 : 0;               /* a few darker marks */
                out[y * 16 + x] = px(COL[kind][0] - sh, COL[kind][1] - sh, COL[kind][2] - sh);
            }
        }
        return;
    }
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
        case I_BOAT:                                       /* 0.9: a wooden hull from the side */
            if (y >= 6 && y <= 11 && x >= 1 + (y - 6) / 2 && x <= 14 - (y - 6) / 2) c = (y == 6 || x % 4 == 0) ? px(110, 80, 44) : px(150, 112, 66);
            if (y == 7 && x >= 3 && x <= 12) c = px(80, 56, 30);
            break;
        case I_MINECART: case I_STORAGE_MINECART: case I_POWERED_MINECART:   /* 0.9: an iron tub on wheels, and what it carries */
            if (y >= 7 && y <= 12 && x >= 1 && x <= 14) c = (y == 7 || x == 1 || x == 14) ? px(176, 176, 182) : px(120, 120, 126);
            if (y == 13 && (x == 3 || x == 4 || x == 11 || x == 12)) c = px(46, 46, 50);
            if (it == I_STORAGE_MINECART && y >= 2 && y <= 6 && x >= 3 && x <= 12)
                c = y == 2 ? px(176, 124, 64) : (x == 7 || x == 8) && y == 4 ? px(60, 60, 60) : px(140, 96, 48);
            if (it == I_POWERED_MINECART && y >= 2 && y <= 6 && x >= 3 && x <= 12)
                c = x >= 6 && x <= 9 && y >= 4 ? px(36, 36, 38) : px(112, 112, 116);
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
        /* 0.7.1 */
        case I_PAPER:
            if (x >= 3 && x <= 12 && y >= 2 && y <= 13 && x - 3 + y - 2 > 1) c = (y % 3 == 1 && x > 4 && x < 11) ? px(200, 200, 196) : px(244, 244, 236);
            break;
        case I_SUGAR:
            if ((x - 8) * (x - 8) + (y - 10) * (y - 10) * 3 < 40 && y >= 6 && (h16(x, y) % 4)) c = (x + y) % 3 ? px(236, 236, 240) : px(255, 255, 255);
            break;
        case I_BOWL: case I_MUSHROOM_STEW:
            if (y >= 7 && y <= 12 && x >= 2 + (y - 7) / 2 && x <= 13 - (y - 7) / 2) c = (y == 7) ? px(110, 76, 40) : px(150, 104, 56);
            if (it == I_MUSHROOM_STEW && y == 7 && x >= 3 && x <= 12) c = (x % 3) ? px(170, 110, 70) : px(200, 60, 50);
            break;
        case I_CLAY_BALL: case I_SNOWBALL:
            if ((x - 8) * (x - 8) + (y - 8) * (y - 8) < (it == I_SNOWBALL ? 26 : 20))
                c = it == I_SNOWBALL ? ((x < 7 && y < 7) ? px(255, 255, 255) : px(222, 232, 244)) : ((x < 7 && y < 7) ? px(190, 196, 208) : px(150, 156, 170));
            break;
        case I_BRICK:
            if (y >= 6 && y <= 10 && x >= 2 + (10 - y) / 2 && x <= 13 - (10 - y) / 2) c = y == 6 ? px(200, 110, 80) : px(160, 76, 54);
            break;
        case I_LAPIS: {
            int dx = x < 8 ? 7 - x : x - 8;
            if (y >= 3 && y <= 12 && dx <= 5 - (y < 6 ? 6 - y : y > 9 ? y - 9 : 0)) c = (h16(x, y) % 3) ? px(40, 70, 190) : px(110, 150, 240);
        } break;
        /* 0.8: farming and food */
        case I_SEEDS:                                      /* a scatter of small seeds */
            if ((h16(x, y) % 5) == 0 && x >= 3 && x <= 12 && y >= 4 && y <= 13 && (x - 8) * (x - 8) + (y - 9) * (y - 9) < 26)
                c = (x + y) % 2 ? px(70, 150, 50) : px(170, 190, 90);
            break;
        case I_WHEAT: {                                    /* a sheaf: stalks tied in the middle, heads at the top */
            int sx = x - 8 + (y < 8 ? (y - 8) * (x - 8) / 8 : (8 - y) * (x - 8) / 10);
            if (y >= 2 && y <= 14 && sx >= -3 && sx <= 3 && (x + (y < 6)) % 2 == 0) c = y < 6 ? px(170, 130, 40) : px(214, 186, 80);
            if (y == 9 && x >= 6 && x <= 10) c = px(120, 90, 40);   /* the band */
        } break;
        case I_BREAD:                                      /* a long loaf with cuts across its crust */
            if ((x - 8) * (x - 8) + (y - 9) * (y - 9) * 4 < 52) {
                c = y < 9 ? px(196, 132, 60) : px(150, 92, 36);
                if (y <= 8 && (x + y) % 4 == 0 && x > 3 && x < 13) c = px(236, 196, 120);
            }
            break;
        case I_GOLDEN_APPLE:
            if ((x - 8) * (x - 8) + (y - 9) * (y - 9) < 30) c = (x < 7 && y < 8) ? px(255, 246, 170) : (h16(x, y) % 5 ? px(236, 196, 50) : px(255, 230, 110));
            if (x == 8 && y >= 1 && y <= 4) c = px(90, 60, 30);
            if (y == 2 && (x == 9 || x == 10)) c = px(60, 150, 50);
            break;
        case I_BOOK:                                       /* 0.8: a red cover over the pages' edge */
            if (x >= 3 && x <= 12 && y >= 2 && y <= 13) {
                c = (x + y) % 9 ? px(150, 40, 36) : px(120, 30, 28);
                if (y >= 11 && x >= 4) c = (x % 2) ? px(238, 234, 220) : px(210, 206, 190);
                if (x == 3 || y == 2) c = px(110, 26, 24);
                if (y == 6 && x >= 6 && x <= 10) c = px(230, 200, 80);   /* a gold band on the cover */
            }
            break;
        case I_APPLE:
            if ((x - 8) * (x - 8) + (y - 9) * (y - 9) < 30) c = (x < 7 && y < 8) ? px(240, 90, 80) : px(200, 30, 30);
            if (x == 8 && y >= 1 && y <= 4) c = px(90, 60, 30);
            if (y == 2 && (x == 9 || x == 10)) c = px(60, 150, 50);
            break;
        case I_COOKIE: {                                   /* 0.9: a round biscuit with chocolate chips */
            int r2 = (x - 8) * (x - 8) + (y - 8) * (y - 8);
            if (r2 < 34) c = r2 > 22 ? px(168, 108, 50) : px(206, 146, 76);
            if (r2 < 30 && h16(x / 2, y / 2) % 4 == 0 && (x + y) % 2 == 0) c = px(76, 44, 22);
        } break;
        /* 0.8: fishing, compass, clock and map */
        case I_FISHING_ROD:                                /* the rod corner to corner, its line hanging from the tip */
            if ((d == 15 || d == 16) && x >= 2 && x <= 12) c = (x & 1) ? px(110, 80, 44) : px(150, 112, 66);
            if (x == 13 && y >= 3 && y <= 11) c = px(210, 210, 210);
            if (x == 13 && y == 12) c = px(150, 150, 156);   /* the hook */
            if (x == 12 && y == 13) c = px(150, 150, 156);
            break;
        case I_RAW_FISH: case I_COOKED_FISH: {             /* a fish lying across, tail to the left */
            int body = (x - 9) * (x - 9) + (y - 8) * (y - 8) * 3 < 26 && x >= 5;
            int tail = x >= 1 && x <= 4 && (y - 8 <= 4 - x && 8 - y <= 4 - x);
            if (body || tail) c = it == I_RAW_FISH ? ((y < 8 && body) ? px(120, 160, 190) : px(80, 120, 150)) : ((y < 8 && body) ? px(200, 140, 80) : px(150, 96, 50));
            if (body && y >= 9 && it == I_RAW_FISH) c = px(220, 220, 210);   /* a pale belly */
            if (x == 11 && y == 7) c = px(20, 20, 24);     /* the eye */
        } break;
        case I_COMPASS: case I_CLOCK: {                    /* a round case with a face; the needle or the hand */
            int r2 = (x - 8) * (x - 8) + (y - 8) * (y - 8);
            if (r2 < 42) c = it == I_COMPASS ? px(150, 150, 156) : px(220, 180, 40);
            if (r2 < 26) c = it == I_COMPASS ? px(220, 220, 212) : px(250, 240, 200);
            if (it == I_COMPASS && x == 8 && y >= 4 && y <= 7) c = px(210, 30, 30);
            if (it == I_COMPASS && x == 8 && y >= 8 && y <= 11) c = px(80, 80, 90);
            if (it == I_CLOCK && r2 < 26 && y >= 9) c = px(30, 40, 90);    /* the night half */
            if (it == I_CLOCK && x == 8 && y >= 4 && y <= 8) c = px(60, 60, 64);
        } break;
        case I_MAP:                                        /* a sheet with a bit of land and water on it */
            if (x >= 2 && x <= 13 && y >= 2 && y <= 13) {
                c = px(236, 226, 190);
                if (x >= 4 && x <= 11 && y >= 4 && y <= 11) c = (h16(x / 2, y / 2) % 3) ? px(110, 160, 70) : px(70, 110, 200);
                if (x == 2 || x == 13 || y == 2 || y == 13) c = px(190, 170, 120);
            }
            break;
        case I_DISC_13: case I_DISC_CAT: {                 /* 0.9: a black disc with grooves and a coloured label */
            int r2 = (x * 2 - 15) * (x * 2 - 15) + (y * 2 - 15) * (y * 2 - 15);
            if (r2 < 200) c = (r2 / 24) % 2 ? px(30, 30, 34) : px(54, 54, 60);
            if (r2 < 200 && x + y < 11 && x + y > 7) c = px(110, 110, 120);   /* a shine across the grooves */
            if (r2 < 40) c = it == I_DISC_13 ? px(236, 220, 90) : px(110, 200, 70);
            if (r2 < 4) c = px(20, 20, 22);                /* the hole */
        } break;
        default:
            if (handle) c = px(110, 80, 44);
            switch (t->tool) {
            case TOOL_PICK:   if ((y == 3 && x >= 4 && x <= 13) || (y == 4 && (x == 3 || x == 14)) || (x == 12 && y >= 3 && y <= 5)) c = head; break;
            case TOOL_AXE:    if (x >= 9 && x <= 13 && y >= 2 && y <= 6 && x - y >= 5) c = head; break;
            case TOOL_SHOVEL: if (x >= 10 && x <= 13 && y >= 2 && y <= 5) c = head; break;
            case TOOL_SWORD:  if (d == 15 || d == 16) c = x <= 4 ? px(110, 80, 44) : head; if (x == 4 && y == 10) c = px(80, 60, 30); break;
            case TOOL_HOE:    if ((y >= 2 && y <= 3 && x >= 8 && x <= 13) || (x == 13 && y == 4)) c = head; break;   /* 0.8: a blade across the top */
            }
            break;
        }
        out[y * 16 + x] = c;
    }
}
