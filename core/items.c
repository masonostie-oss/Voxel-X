/* Items, stacks, recipes and furnace rules. SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

#define T(n, id, tool, tier, speed, uses) { n, id, 1, tool, tier, speed, uses, 0, 0, 0, 0, 0 }
static NUM_TABLE ItemInfo PLAIN[I_END - I_STICK] = {
    /*  name               file name         stack tool  tier speed uses food pad burn smelt */
    { "Stick",          "stick",          64, TOOL_NONE, 0, 1, 0, 0, 0, 100, 0, 0 },
    { "Coal",           "coal",           64, TOOL_NONE, 0, 1, 0, 0, 0, 1600, 0, 0 },
    { "Charcoal",       "charcoal",       64, TOOL_NONE, 0, 1, 0, 0, 0, 1600, 0, 0 },
    { "Iron ingot",     "iron_ingot",     64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Apple",          "apple",          64, TOOL_NONE, 0, 1, 0, 20, 0, 0, 0, 0 },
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
    { "Raw porkchop",   "porkchop",       64, TOOL_NONE, 0, 1, 0, 15, 0, 0, I_COOKED_PORKCHOP, 0 },
    { "Cooked porkchop","cooked_porkchop",64, TOOL_NONE, 0, 1, 0, 40, 0, 0, 0, 0 },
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
    { "Saddle",         "saddle",         16, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Slimeball",      "slime_ball",     64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Ink sac",        "ink_sac",        64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    /* 0.7 */
    { "Spark dust",     "redstone",       64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    T("Flint and steel","flint_and_steel",TOOL_NONE,   0, 1, 64),
    { "Lanternstone dust", "glowstone_dust", 64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    /* 0.7.1 */
    { "Paper",          "paper",          64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Sugar",          "sugar",          64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Bowl",           "bowl",           64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Mushroom stew",  "mushroom_stew",  16, TOOL_NONE, 0, 1, 0, 30, 0, 0, 0, I_BOWL },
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
    { "Bread",          "bread",          64, TOOL_NONE, 0, 1, 0, 25, 0, 0, 0, 0 },
    { "Book",           "book",           64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    T("Fishing rod",    "fishing_rod",    TOOL_NONE,   0, 1, 64),
    { "Raw fish",       "cod",            64, TOOL_NONE, 0, 1, 0, 10, 0, 0, I_COOKED_FISH, 0 },
    { "Cooked fish",    "cooked_cod",     64, TOOL_NONE, 0, 1, 0, 25, 0, 0, 0, 0 },
    { "Golden apple",   "golden_apple",    1, TOOL_NONE, 0, 1, 0, 100, 0, 0, 0, 0 },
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
    { "Cookie",         "cookie",          8, TOOL_NONE, 0, 1, 0, 5, 0, 0, 0, 0 },
    { "Boat",           "boat",            1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Minecart",       "minecart",        1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Storage minecart","chest_minecart", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Powered minecart","furnace_minecart",1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Music disc Dusk", "music_disc_13",   1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Music disc Lantern", "music_disc_cat",  1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },    /* 1.3: new stones and ores */
    { "Raw iron",       "raw_iron",       64, TOOL_NONE, 0, 1, 0, 0, 0, 0, I_IRON_INGOT, 0 },
    { "Raw gold",       "raw_gold",       64, TOOL_NONE, 0, 1, 0, 0, 0, 0, I_GOLD_INGOT, 0 },
    { "Raw copper",     "raw_copper",     64, TOOL_NONE, 0, 1, 0, 0, 0, 0, I_COPPER_INGOT, 0 },
    { "Copper ingot",   "copper_ingot",   64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Emerald",        "emerald",        64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Nitre",          "nitre",          64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },     /* our own: gunpowder's saltpetre */
    { "Amethyst shard", "amethyst_shard", 64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Spyglass",       "spyglass",        1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    /* 1.5 */
    { "Birch boat", "birch_boat", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Spruce boat", "spruce_boat", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Jungle boat", "jungle_boat", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Acacia boat", "acacia_boat", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Dark oak boat", "dark_oak_boat", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Oak boat with a chest", "oak_chest_boat", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Birch boat with a chest", "birch_chest_boat", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Spruce boat with a chest", "spruce_chest_boat", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Jungle boat with a chest", "jungle_chest_boat", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Acacia boat with a chest", "acacia_chest_boat", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Dark oak boat with a chest", "dark_oak_chest_boat", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Sweet berries", "sweet_berries", 64, TOOL_NONE, 0, 1, 0, 10, 0, 0, 0, 0 },   /* 1.7.4: one drumstick; planted, a bush */
    { "Raw venison",   "venison",       64, TOOL_NONE, 0, 1, 0, 15, 0, 0, I_COOKED_VENISON, 0 },   /* 1.7.6: from the Stag */
    { "Cooked venison", "cooked_venison", 64, TOOL_NONE, 0, 1, 0, 40, 0, 0, 0, 0 },
    { "Powder snow bucket", "powder_snow_bucket", 1, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, I_BUCKET },   /* 1.7.6 */
    { "Fang", "fang", 64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },                  /* 1.8.3: a Vampire's; night vision in 6.0 */
    { "Gold nugget", "gold_nugget", 64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
    { "Spoiled meat", "spoiled_meat", 64, TOOL_NONE, 0, 1, 0, 10, 0, 0, 0, 0 },  /* 1.8.3: a zombie's; one bite in three makes you hungry */
    { "Ruby", "ruby", 64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },                   /* 1.9.8: enchanting's, in 6.0 */
    { "Raw tungsten", "raw_tungsten", 64, TOOL_NONE, 0, 1, 0, 0, 0, 0, I_TUNGSTEN_INGOT, 0 },
    { "Tungsten ingot", "tungsten_ingot", 64, TOOL_NONE, 0, 1, 0, 0, 0, 0, 0, 0 },
};

static ItemInfo BLOCK_ITEMS[B_COUNT];

static void build_block_items(void)
{
    static int built;
    int i;
    if (built) return;
    built = 1;
    registry_init();                                    /* 1.5: the new woods' blocks are filled in there */
    for (i = 1; i < B_COUNT; i++) {
        ItemInfo *t = &BLOCK_ITEMS[i];
        memset(t, 0, sizeof(*t));
        t->name = BLOCKS[i].name;
        t->id_name = BLOCKS[i].id_name;
        t->stack = 64;
        t->speed = 1;
    }
    {   /* 1.5: the woods by their table, as Beta's numbers */
        static const int16_t BURN[WP_N] = { 300, 300, 300, 0, 100, 150, 300, 300, 300, 0, 100, 300, 300, 0, 0 };
        int w, p;
        for (w = 0; w < WOOD_N; w++) for (p = 0; p < WP_N; p++) {
            bid_t b = WOOD_BLOCK(w, p);
            if (!b) continue;
            if (BURN[p]) BLOCK_ITEMS[b].burn = BURN[p];
            if (p == WP_LOG || p == WP_STRIPPED) BLOCK_ITEMS[b].smelt = I_CHARCOAL;
        }
    }
    BLOCK_ITEMS[B_TABLE].burn = 300;
    BLOCK_ITEMS[B_CHEST].burn = 300;
    BLOCK_ITEMS[B_BED].stack = BLOCK_ITEMS[B_CAKE].stack = 1;           /* 0.8, as in Beta. 1.5: doors and signs stack to 64 */
    BLOCK_ITEMS[B_LADDER].burn = BLOCK_ITEMS[B_FENCE].burn = BLOCK_ITEMS[B_TRAPDOOR].burn = BLOCK_ITEMS[B_BOOKSHELF].burn = 300;
    BLOCK_ITEMS[B_COBBLE].smelt = B_STONE;
    BLOCK_ITEMS[B_SAND].smelt = B_GLASS;
    BLOCK_ITEMS[B_CACTUS].smelt = I_CACTUS_GREEN;       /* 0.8, as in Beta */
    BLOCK_ITEMS[B_IRON_ORE].smelt = I_IRON_INGOT;
    BLOCK_ITEMS[B_GOLD_ORE].smelt = I_GOLD_INGOT;
    BLOCK_ITEMS[B_DEAD_BUSH].burn = 100;
    BLOCK_ITEMS[B_BAMBOO].burn = 50;                    /* 1.7.4 */
    BLOCK_ITEMS[B_SWEET_BERRY_BUSH].stack = 0;          /* 1.7.4: its berries plant it */
    BLOCK_ITEMS[B_REDSTONE_ORE].smelt = I_REDSTONE;
    BLOCK_ITEMS[B_PISTON_HEAD].stack = 0;               /* never an item */
    BLOCK_ITEMS[B_COCOA].stack = 0;                     /* 1.5: beans plant it */
    BLOCK_ITEMS[B_PORTAL].stack = 0;
    BLOCK_ITEMS[B_NOTE_BLOCK].burn = BLOCK_ITEMS[B_JUKEBOX].burn = BLOCK_ITEMS[B_LOCKED_CHEST].burn = 300;   /* 0.9.3: wooden, as in Beta */
    BLOCK_ITEMS[B_COAL_BLOCK].burn = 16000;             /* 1.3: nine coal's worth */
    BLOCK_ITEMS[B_COBBLED_DEEPSLATE].smelt = B_DEEPSLATE;
    BLOCK_ITEMS[B_COPPER_ORE].smelt = I_COPPER_INGOT;
    BLOCK_ITEMS[B_EMERALD_ORE].smelt = I_EMERALD;
    BLOCK_ITEMS[B_NITRE_ORE].smelt = I_NITRE;
    BLOCK_ITEMS[B_RUBY_ORE].smelt = I_RUBY;             /* 1.9.8 */
    BLOCK_ITEMS[B_TUNGSTEN_ORE].smelt = I_TUNGSTEN_INGOT;
    BLOCK_ITEMS[B_RED_SAND].smelt = B_GLASS;
    BLOCK_ITEMS[B_CLAY].smelt = B_TERRACOTTA;            /* a clay block fired whole */
    BLOCK_ITEMS[B_STONE_BRICKS].smelt = B_CRACKED_STONE_BRICKS;
    BLOCK_ITEMS[B_SANDSTONE].smelt = B_SMOOTH_SANDSTONE;
    BLOCK_ITEMS[B_RED_SANDSTONE].smelt = B_SMOOTH_RED_SANDSTONE;
    BLOCK_ITEMS[B_STONE].smelt = B_SMOOTH_STONE;          /* 1.4.1 */
    BLOCK_ITEMS[B_DEEPSLATE_BRICKS].smelt = B_CRACKED_DEEPSLATE_BRICKS;
    BLOCK_ITEMS[B_DEEPSLATE_TILES].smelt = B_CRACKED_DEEPSLATE_TILES;
    for (i = B_SHALE_ORE; i < B_SHALE_ORE + 9; i++) BLOCK_ITEMS[i].smelt = BLOCK_ITEMS[ore_of_shale((bid_t)i)].smelt;   /* 1.6.3 */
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
    if (IS_TALL_PLANT(it)) return BLOCKS[it].tex[4] + 1;   /* 1.7.4: a tall plant shows its top */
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
/* 1.5: one wood's whole set, from its table row: B_<W>_LOG onward are in the order of WP_ */
#define WP_(w, p) ((item_t)((w) + (p)))
#define WOOD_SET(w) \
    R1(WP_(w, WP_PLANKS),  4, 0, WP_(w, WP_LOG), 1),           R1(WP_(w, WP_PLANKS), 4, 0, WP_(w, WP_STRIPPED), 1), \
    R1(WP_(w, WP_SLAB),    6, 1, WP_(w, WP_PLANKS), 3),        R1(WP_(w, WP_STAIRS), 4, 1, WP_(w, WP_PLANKS), 6), \
    R2(WP_(w, WP_FENCE),   3, 1, WP_(w, WP_PLANKS), 4, I_STICK, 2), R2(WP_(w, WP_GATE), 1, 1, WP_(w, WP_PLANKS), 2, I_STICK, 4), \
    R1(WP_(w, WP_DOOR),    1, 1, WP_(w, WP_PLANKS), 6),        R1(WP_(w, WP_BUTTON), 1, 0, WP_(w, WP_PLANKS), 1), \
    R1(WP_(w, WP_PLATE),   1, 0, WP_(w, WP_PLANKS), 2),        R1(WP_(w, WP_TRAPDOOR), 2, 1, WP_(w, WP_PLANKS), 6), \
    R2(WP_(w, WP_SIGN),    3, 1, WP_(w, WP_PLANKS), 6, I_STICK, 1)
/* bark: 4 logs make 4 (Minecraft makes 3), and it makes planks as a log does; the stonecutter cuts planks one by one */
#define BARK_SET(pl, log, strip, bark, sbark) \
    R1(bark, 4, 0, log, 4), R1(sbark, 4, 0, strip, 4), R1(pl, 4, 0, bark, 1), R1(pl, 4, 0, sbark, 1)
#define CUT_SET(pl, stairs, slab) R1(stairs, 1, 2, pl, 1), R1(slab, 2, 2, pl, 1)
NUM_TABLE Recipe RECIPES[] = {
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
    R3(B_DISPENSER,     1, 1, B_COBBLE, 7, I_BOW, 1, I_REDSTONE, 1),    /* 1.3: new stones and ores. Four of a stone polish it; shale goes on to bricks and tiles, as stone goes to bricks */
    R1(B_POLISHED_GRANITE,   4, 0, B_GRANITE, 4),
    R1(B_POLISHED_DIORITE,   4, 0, B_DIORITE, 4),
    R1(B_POLISHED_ANDESITE,  4, 0, B_ANDESITE, 4),
    R1(B_POLISHED_DEEPSLATE, 4, 0, B_COBBLED_DEEPSLATE, 4),
    R1(B_DEEPSLATE_BRICKS,   4, 0, B_POLISHED_DEEPSLATE, 4),
    R1(B_DEEPSLATE_TILES,    4, 0, B_DEEPSLATE_BRICKS, 4),
    R1(B_CHISELED_DEEPSLATE, 1, 0, B_POLISHED_DEEPSLATE, 1),
    R1(B_COAL_BLOCK,     1, 1, I_COAL, 9),
    R1(I_COAL,           9, 0, B_COAL_BLOCK, 1),
    R1(B_RAW_IRON_BLOCK, 1, 1, I_RAW_IRON, 9),
    R1(I_RAW_IRON,       9, 0, B_RAW_IRON_BLOCK, 1),
    R1(B_RAW_GOLD_BLOCK, 1, 1, I_RAW_GOLD, 9),
    R1(I_RAW_GOLD,       9, 0, B_RAW_GOLD_BLOCK, 1),
    R1(B_RAW_COPPER_BLOCK, 1, 1, I_RAW_COPPER, 9),
    R1(I_RAW_COPPER,     9, 0, B_RAW_COPPER_BLOCK, 1),
    R1(B_COPPER_BLOCK,   1, 1, I_COPPER_INGOT, 9),
    R1(I_COPPER_INGOT,   9, 0, B_COPPER_BLOCK, 1),
    R1(B_EMERALD_BLOCK,  1, 1, I_EMERALD, 9),
    R1(I_EMERALD,        9, 0, B_EMERALD_BLOCK, 1),
    R2(I_GUNPOWDER,      2, 0, I_NITRE, 2, I_CHARCOAL, 1),     /* the night's monsters no longer carry it: see the plan */
    R1(B_AMETHYST_BLOCK, 1, 0, I_AMETHYST_SHARD, 4),
    R2(B_TINTED_GLASS,   2, 1, I_AMETHYST_SHARD, 4, B_GLASS, 1),
    R2(I_SPYGLASS,       1, 1, I_COPPER_INGOT, 2, I_AMETHYST_SHARD, 1),
    /* 1.4: building shapes. Six of a stone make four stairs, three make six slabs, six make six walls */
    R1(B_MOSSY_COBBLE_STAIRS, 4, 1, B_MOSSY_COBBLE, 6),
    R1(B_STONE_STAIRS, 4, 1, B_STONE, 6),
    R1(B_STONE_BRICK_STAIRS, 4, 1, B_STONE_BRICKS, 6),
    R1(B_MOSSY_STONE_BRICK_STAIRS, 4, 1, B_MOSSY_STONE_BRICKS, 6),
    R1(B_BRICK_STAIRS, 4, 1, B_BRICK, 6),
    R1(B_SANDSTONE_STAIRS, 4, 1, B_SANDSTONE, 6),
    R1(B_SMOOTH_SANDSTONE_STAIRS, 4, 1, B_SMOOTH_SANDSTONE, 6),
    R1(B_RED_SANDSTONE_STAIRS, 4, 1, B_RED_SANDSTONE, 6),
    R1(B_SMOOTH_RED_SANDSTONE_STAIRS, 4, 1, B_SMOOTH_RED_SANDSTONE, 6),
    R1(B_GRANITE_STAIRS, 4, 1, B_GRANITE, 6),
    R1(B_POLISHED_GRANITE_STAIRS, 4, 1, B_POLISHED_GRANITE, 6),
    R1(B_DIORITE_STAIRS, 4, 1, B_DIORITE, 6),
    R1(B_POLISHED_DIORITE_STAIRS, 4, 1, B_POLISHED_DIORITE, 6),
    R1(B_ANDESITE_STAIRS, 4, 1, B_ANDESITE, 6),
    R1(B_POLISHED_ANDESITE_STAIRS, 4, 1, B_POLISHED_ANDESITE, 6),
    R1(B_TUFF_STAIRS, 4, 1, B_TUFF, 6),
    R1(B_COBBLED_SHALE_STAIRS, 4, 1, B_COBBLED_DEEPSLATE, 6),
    R1(B_POLISHED_SHALE_STAIRS, 4, 1, B_POLISHED_DEEPSLATE, 6),
    R1(B_SHALE_BRICK_STAIRS, 4, 1, B_DEEPSLATE_BRICKS, 6),
    R1(B_SHALE_TILE_STAIRS, 4, 1, B_DEEPSLATE_TILES, 6),
    R1(B_MOSSY_COBBLE_SLAB, 6, 1, B_MOSSY_COBBLE, 3),
    R1(B_STONE_PLAIN_SLAB, 6, 1, B_STONE, 3),
    R1(B_STONE_BRICK_SLAB, 6, 1, B_STONE_BRICKS, 3),
    R1(B_MOSSY_STONE_BRICK_SLAB, 6, 1, B_MOSSY_STONE_BRICKS, 3),
    R1(B_BRICK_SLAB, 6, 1, B_BRICK, 3),
    R1(B_SMOOTH_SANDSTONE_SLAB, 6, 1, B_SMOOTH_SANDSTONE, 3),
    R1(B_CUT_SANDSTONE_SLAB, 6, 1, B_CUT_SANDSTONE, 3),
    R1(B_RED_SANDSTONE_SLAB, 6, 1, B_RED_SANDSTONE, 3),
    R1(B_SMOOTH_RED_SANDSTONE_SLAB, 6, 1, B_SMOOTH_RED_SANDSTONE, 3),
    R1(B_CUT_RED_SANDSTONE_SLAB, 6, 1, B_CUT_RED_SANDSTONE, 3),
    R1(B_GRANITE_SLAB, 6, 1, B_GRANITE, 3),
    R1(B_POLISHED_GRANITE_SLAB, 6, 1, B_POLISHED_GRANITE, 3),
    R1(B_DIORITE_SLAB, 6, 1, B_DIORITE, 3),
    R1(B_POLISHED_DIORITE_SLAB, 6, 1, B_POLISHED_DIORITE, 3),
    R1(B_ANDESITE_SLAB, 6, 1, B_ANDESITE, 3),
    R1(B_POLISHED_ANDESITE_SLAB, 6, 1, B_POLISHED_ANDESITE, 3),
    R1(B_TUFF_SLAB, 6, 1, B_TUFF, 3),
    R1(B_COBBLED_SHALE_SLAB, 6, 1, B_COBBLED_DEEPSLATE, 3),
    R1(B_POLISHED_SHALE_SLAB, 6, 1, B_POLISHED_DEEPSLATE, 3),
    R1(B_SHALE_BRICK_SLAB, 6, 1, B_DEEPSLATE_BRICKS, 3),
    R1(B_SHALE_TILE_SLAB, 6, 1, B_DEEPSLATE_TILES, 3),
    R1(B_COBBLE_WALL, 6, 1, B_COBBLE, 6),
    R1(B_MOSSY_COBBLE_WALL, 6, 1, B_MOSSY_COBBLE, 6),
    R1(B_STONE_BRICK_WALL, 6, 1, B_STONE_BRICKS, 6),
    R1(B_MOSSY_STONE_BRICK_WALL, 6, 1, B_MOSSY_STONE_BRICKS, 6),
    R1(B_BRICK_WALL, 6, 1, B_BRICK, 6),
    R1(B_SANDSTONE_WALL, 6, 1, B_SANDSTONE, 6),
    R1(B_RED_SANDSTONE_WALL, 6, 1, B_RED_SANDSTONE, 6),
    R1(B_GRANITE_WALL, 6, 1, B_GRANITE, 6),
    R1(B_DIORITE_WALL, 6, 1, B_DIORITE, 6),
    R1(B_ANDESITE_WALL, 6, 1, B_ANDESITE, 6),
    R1(B_TUFF_WALL, 6, 1, B_TUFF, 6),
    R1(B_COBBLED_SHALE_WALL, 6, 1, B_COBBLED_DEEPSLATE, 6),
    R1(B_POLISHED_SHALE_WALL, 6, 1, B_POLISHED_DEEPSLATE, 6),
    R1(B_SHALE_BRICK_WALL, 6, 1, B_DEEPSLATE_BRICKS, 6),
    R1(B_SHALE_TILE_WALL, 6, 1, B_DEEPSLATE_TILES, 6),
    R1(B_STONE_BRICKS,         4, 0, B_STONE, 4),
    R1(B_CHISELED_STONE_BRICKS, 1, 1, B_STONE_BRICK_SLAB, 2),
    R1(B_CUT_SANDSTONE,        4, 0, B_SANDSTONE, 4),
    R1(B_CHISELED_SANDSTONE,   1, 1, B_SANDSTONE_SLAB, 2),
    R1(B_RED_SANDSTONE,        1, 0, B_RED_SAND, 4),
    R1(B_CUT_RED_SANDSTONE,    4, 0, B_RED_SANDSTONE, 4),
    R1(B_CHISELED_RED_SANDSTONE, 1, 1, B_RED_SANDSTONE_SLAB, 2),
    R2(B_COARSE_DIRT,          4, 0, B_DIRT, 2, B_GRAVEL, 2),
    R1(B_IRON_BARS,           16, 1, I_IRON_INGOT, 6),
    R2(B_FENCE,                3, 1, B_PLANKS, 4, I_STICK, 2),        /* the newer way, beside Beta's six sticks */
    R2(B_BIRCH_FENCE,          3, 1, B_BIRCH_PLANKS, 4, I_STICK, 2),
    R2(B_SPRUCE_FENCE,         3, 1, B_SPRUCE_PLANKS, 4, I_STICK, 2),
    R2(B_OAK_GATE,             1, 1, B_PLANKS, 2, I_STICK, 4),
    R2(B_BIRCH_GATE,           1, 1, B_BIRCH_PLANKS, 2, I_STICK, 4),
    R2(B_SPRUCE_GATE,          1, 1, B_SPRUCE_PLANKS, 2, I_STICK, 4),
    R1(B_PLANKS,               4, 0, B_STRIPPED_OAK_LOG, 1),
    R1(B_BIRCH_PLANKS,         4, 0, B_STRIPPED_BIRCH_LOG, 1),
    R1(B_SPRUCE_PLANKS,        4, 0, B_STRIPPED_SPRUCE_LOG, 1),
    R2(B_WHITE_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_BONE_MEAL, 1),
    R2(B_ORANGE_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_ORANGE_DYE, 1),
    R2(B_MAGENTA_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_MAGENTA_DYE, 1),
    R2(B_LIGHT_BLUE_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_LIGHT_BLUE_DYE, 1),
    R2(B_YELLOW_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_DANDELION_YELLOW, 1),
    R2(B_LIME_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_LIME_DYE, 1),
    R2(B_PINK_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_PINK_DYE, 1),
    R2(B_GRAY_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_GRAY_DYE, 1),
    R2(B_LIGHT_GRAY_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_LIGHT_GRAY_DYE, 1),
    R2(B_CYAN_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_CYAN_DYE, 1),
    R2(B_PURPLE_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_PURPLE_DYE, 1),
    R2(B_BLUE_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_LAPIS, 1),
    R2(B_BROWN_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_COCOA_BEANS, 1),
    R2(B_GREEN_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_CACTUS_GREEN, 1),
    R2(B_RED_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_ROSE_RED, 1),
    R2(B_BLACK_TERRACOTTA, 8, 1, B_TERRACOTTA, 8, I_INK_SAC, 1),
    /* 1.4.1: the stonecutter: one block of stone makes one stairs, two slabs or one wall, or the dressed stones made from it */
    R1(B_COBBLE_STAIRS, 1, 2, B_COBBLE, 1),
    R1(B_COBBLE_SLAB, 2, 2, B_COBBLE, 1),
    R1(B_COBBLE_WALL, 1, 2, B_COBBLE, 1),
    R1(B_MOSSY_COBBLE_STAIRS, 1, 2, B_MOSSY_COBBLE, 1),
    R1(B_MOSSY_COBBLE_SLAB, 2, 2, B_MOSSY_COBBLE, 1),
    R1(B_MOSSY_COBBLE_WALL, 1, 2, B_MOSSY_COBBLE, 1),
    R1(B_STONE_STAIRS, 1, 2, B_STONE, 1),
    R1(B_STONE_PLAIN_SLAB, 2, 2, B_STONE, 1),
    R1(B_STONE_BRICK_STAIRS, 1, 2, B_STONE_BRICKS, 1),
    R1(B_STONE_BRICK_SLAB, 2, 2, B_STONE_BRICKS, 1),
    R1(B_STONE_BRICK_WALL, 1, 2, B_STONE_BRICKS, 1),
    R1(B_MOSSY_STONE_BRICK_STAIRS, 1, 2, B_MOSSY_STONE_BRICKS, 1),
    R1(B_MOSSY_STONE_BRICK_SLAB, 2, 2, B_MOSSY_STONE_BRICKS, 1),
    R1(B_MOSSY_STONE_BRICK_WALL, 1, 2, B_MOSSY_STONE_BRICKS, 1),
    R1(B_BRICK_STAIRS, 1, 2, B_BRICK, 1),
    R1(B_BRICK_SLAB, 2, 2, B_BRICK, 1),
    R1(B_BRICK_WALL, 1, 2, B_BRICK, 1),
    R1(B_SANDSTONE_STAIRS, 1, 2, B_SANDSTONE, 1),
    R1(B_SANDSTONE_SLAB, 2, 2, B_SANDSTONE, 1),
    R1(B_SANDSTONE_WALL, 1, 2, B_SANDSTONE, 1),
    R1(B_SMOOTH_SANDSTONE_STAIRS, 1, 2, B_SMOOTH_SANDSTONE, 1),
    R1(B_SMOOTH_SANDSTONE_SLAB, 2, 2, B_SMOOTH_SANDSTONE, 1),
    R1(B_CUT_SANDSTONE_SLAB, 2, 2, B_CUT_SANDSTONE, 1),
    R1(B_RED_SANDSTONE_STAIRS, 1, 2, B_RED_SANDSTONE, 1),
    R1(B_RED_SANDSTONE_SLAB, 2, 2, B_RED_SANDSTONE, 1),
    R1(B_RED_SANDSTONE_WALL, 1, 2, B_RED_SANDSTONE, 1),
    R1(B_SMOOTH_RED_SANDSTONE_STAIRS, 1, 2, B_SMOOTH_RED_SANDSTONE, 1),
    R1(B_SMOOTH_RED_SANDSTONE_SLAB, 2, 2, B_SMOOTH_RED_SANDSTONE, 1),
    R1(B_CUT_RED_SANDSTONE_SLAB, 2, 2, B_CUT_RED_SANDSTONE, 1),
    R1(B_GRANITE_STAIRS, 1, 2, B_GRANITE, 1),
    R1(B_GRANITE_SLAB, 2, 2, B_GRANITE, 1),
    R1(B_GRANITE_WALL, 1, 2, B_GRANITE, 1),
    R1(B_POLISHED_GRANITE_STAIRS, 1, 2, B_POLISHED_GRANITE, 1),
    R1(B_POLISHED_GRANITE_SLAB, 2, 2, B_POLISHED_GRANITE, 1),
    R1(B_DIORITE_STAIRS, 1, 2, B_DIORITE, 1),
    R1(B_DIORITE_SLAB, 2, 2, B_DIORITE, 1),
    R1(B_DIORITE_WALL, 1, 2, B_DIORITE, 1),
    R1(B_POLISHED_DIORITE_STAIRS, 1, 2, B_POLISHED_DIORITE, 1),
    R1(B_POLISHED_DIORITE_SLAB, 2, 2, B_POLISHED_DIORITE, 1),
    R1(B_ANDESITE_STAIRS, 1, 2, B_ANDESITE, 1),
    R1(B_ANDESITE_SLAB, 2, 2, B_ANDESITE, 1),
    R1(B_ANDESITE_WALL, 1, 2, B_ANDESITE, 1),
    R1(B_POLISHED_ANDESITE_STAIRS, 1, 2, B_POLISHED_ANDESITE, 1),
    R1(B_POLISHED_ANDESITE_SLAB, 2, 2, B_POLISHED_ANDESITE, 1),
    R1(B_TUFF_STAIRS, 1, 2, B_TUFF, 1),
    R1(B_TUFF_SLAB, 2, 2, B_TUFF, 1),
    R1(B_TUFF_WALL, 1, 2, B_TUFF, 1),
    R1(B_COBBLED_SHALE_STAIRS, 1, 2, B_COBBLED_DEEPSLATE, 1),
    R1(B_COBBLED_SHALE_SLAB, 2, 2, B_COBBLED_DEEPSLATE, 1),
    R1(B_COBBLED_SHALE_WALL, 1, 2, B_COBBLED_DEEPSLATE, 1),
    R1(B_POLISHED_SHALE_STAIRS, 1, 2, B_POLISHED_DEEPSLATE, 1),
    R1(B_POLISHED_SHALE_SLAB, 2, 2, B_POLISHED_DEEPSLATE, 1),
    R1(B_POLISHED_SHALE_WALL, 1, 2, B_POLISHED_DEEPSLATE, 1),
    R1(B_SHALE_BRICK_STAIRS, 1, 2, B_DEEPSLATE_BRICKS, 1),
    R1(B_SHALE_BRICK_SLAB, 2, 2, B_DEEPSLATE_BRICKS, 1),
    R1(B_SHALE_BRICK_WALL, 1, 2, B_DEEPSLATE_BRICKS, 1),
    R1(B_SHALE_TILE_STAIRS, 1, 2, B_DEEPSLATE_TILES, 1),
    R1(B_SHALE_TILE_SLAB, 2, 2, B_DEEPSLATE_TILES, 1),
    R1(B_SHALE_TILE_WALL, 1, 2, B_DEEPSLATE_TILES, 1),
    R1(B_POLISHED_TUFF_STAIRS, 1, 2, B_POLISHED_TUFF, 1),
    R1(B_POLISHED_TUFF_SLAB, 2, 2, B_POLISHED_TUFF, 1),
    R1(B_POLISHED_TUFF_WALL, 1, 2, B_POLISHED_TUFF, 1),
    R1(B_TUFF_BRICK_STAIRS, 1, 2, B_TUFF_BRICKS, 1),
    R1(B_TUFF_BRICK_SLAB, 2, 2, B_TUFF_BRICKS, 1),
    R1(B_TUFF_BRICK_WALL, 1, 2, B_TUFF_BRICKS, 1),
    R1(B_STONE_SLAB, 2, 2, B_SMOOTH_STONE, 1),
    R1(B_STONE_BRICKS, 1, 2, B_STONE, 1),
    R1(B_CHISELED_STONE_BRICKS, 1, 2, B_STONE, 1),
    R1(B_STONE_BRICK_STAIRS, 1, 2, B_STONE, 1),
    R1(B_STONE_BRICK_WALL, 1, 2, B_STONE, 1),
    R1(B_POLISHED_GRANITE, 1, 2, B_GRANITE, 1),
    R1(B_POLISHED_DIORITE, 1, 2, B_DIORITE, 1),
    R1(B_POLISHED_ANDESITE, 1, 2, B_ANDESITE, 1),
    R1(B_CUT_SANDSTONE, 1, 2, B_SANDSTONE, 1),
    R1(B_CHISELED_SANDSTONE, 1, 2, B_SANDSTONE, 1),
    R1(B_CUT_RED_SANDSTONE, 1, 2, B_RED_SANDSTONE, 1),
    R1(B_CHISELED_RED_SANDSTONE, 1, 2, B_RED_SANDSTONE, 1),
    R1(B_POLISHED_DEEPSLATE, 1, 2, B_COBBLED_DEEPSLATE, 1),
    R1(B_DEEPSLATE_BRICKS, 1, 2, B_COBBLED_DEEPSLATE, 1),
    R1(B_DEEPSLATE_TILES, 1, 2, B_COBBLED_DEEPSLATE, 1),
    R1(B_CHISELED_DEEPSLATE, 1, 2, B_COBBLED_DEEPSLATE, 1),
    R1(B_POLISHED_TUFF, 1, 2, B_TUFF, 1),
    R1(B_TUFF_BRICKS, 1, 2, B_TUFF, 1),
    R1(B_CHISELED_TUFF, 1, 2, B_TUFF, 1),
    R1(B_CHISELED_TUFF_BRICKS, 1, 2, B_TUFF, 1),
    R1(B_TUFF_BRICKS, 1, 2, B_POLISHED_TUFF, 1),
    R1(B_CHISELED_TUFF_BRICKS, 1, 2, B_POLISHED_TUFF, 1),
    /* 1.4.1: the rest */
    R2(B_STONECUTTER,          1, 1, I_IRON_INGOT, 1, B_STONE, 3),
    R1(B_GLASS_PANE,          16, 1, B_GLASS, 6),
    R1(B_STONE_SLAB,           6, 1, B_SMOOTH_STONE, 3),       /* the newer way, beside Beta's from stone */
    R1(B_POLISHED_TUFF,        4, 0, B_TUFF, 4),
    R1(B_TUFF_BRICKS,          4, 0, B_POLISHED_TUFF, 4),
    R1(B_CHISELED_TUFF,        1, 1, B_TUFF_SLAB, 2),
    R1(B_CHISELED_TUFF_BRICKS, 1, 1, B_TUFF_BRICK_SLAB, 2),
    R1(B_POLISHED_TUFF_STAIRS, 4, 1, B_POLISHED_TUFF, 6),
    R1(B_TUFF_BRICK_STAIRS,    4, 1, B_TUFF_BRICKS, 6),
    R1(B_POLISHED_TUFF_SLAB,   6, 1, B_POLISHED_TUFF, 3),
    R1(B_TUFF_BRICK_SLAB,      6, 1, B_TUFF_BRICKS, 3),
    R1(B_POLISHED_TUFF_WALL,   6, 1, B_POLISHED_TUFF, 6),
    R1(B_TUFF_BRICK_WALL,      6, 1, B_TUFF_BRICKS, 6),
    /* 1.5: the new woods, each from its row of the wood table */
    WOOD_SET(B_JUNGLE_LOG), WOOD_SET(B_ACACIA_LOG), WOOD_SET(B_DARK_OAK_LOG),
    /* and what the old woods lacked */
    R1(B_OAK_BUTTON,           1, 0, B_PLANKS, 1),
    R1(B_BIRCH_TRAPDOOR,       2, 1, B_BIRCH_PLANKS, 6),   R1(B_SPRUCE_TRAPDOOR, 2, 1, B_SPRUCE_PLANKS, 6),
    R2(B_BIRCH_SIGN,           3, 1, B_BIRCH_PLANKS, 6, I_STICK, 1), R2(B_SPRUCE_SIGN, 3, 1, B_SPRUCE_PLANKS, 6, I_STICK, 1),
    BARK_SET(B_PLANKS, B_LOG, B_STRIPPED_OAK_LOG, B_OAK_BARK, B_STRIPPED_OAK_BARK),
    BARK_SET(B_BIRCH_PLANKS, B_BIRCH_LOG, B_STRIPPED_BIRCH_LOG, B_BIRCH_BARK, B_STRIPPED_BIRCH_BARK),
    BARK_SET(B_SPRUCE_PLANKS, B_SPRUCE_LOG, B_STRIPPED_SPRUCE_LOG, B_SPRUCE_BARK, B_STRIPPED_SPRUCE_BARK),
    BARK_SET(B_JUNGLE_PLANKS, B_JUNGLE_LOG, B_STRIPPED_JUNGLE_LOG, B_JUNGLE_BARK, B_STRIPPED_JUNGLE_BARK),
    BARK_SET(B_ACACIA_PLANKS, B_ACACIA_LOG, B_STRIPPED_ACACIA_LOG, B_ACACIA_BARK, B_STRIPPED_ACACIA_BARK),
    BARK_SET(B_DARK_OAK_PLANKS, B_DARK_OAK_LOG, B_STRIPPED_DARK_OAK_LOG, B_DARK_OAK_BARK, B_STRIPPED_DARK_OAK_BARK),
    CUT_SET(B_PLANKS, B_PLANK_STAIRS, B_PLANK_SLAB), CUT_SET(B_BIRCH_PLANKS, B_BIRCH_STAIRS, B_BIRCH_SLAB),
    CUT_SET(B_SPRUCE_PLANKS, B_SPRUCE_STAIRS, B_SPRUCE_SLAB), CUT_SET(B_JUNGLE_PLANKS, B_JUNGLE_STAIRS, B_JUNGLE_SLAB),
    CUT_SET(B_ACACIA_PLANKS, B_ACACIA_STAIRS, B_ACACIA_SLAB), CUT_SET(B_DARK_OAK_PLANKS, B_DARK_OAK_STAIRS, B_DARK_OAK_SLAB),
    R1(I_BIRCH_BOAT, 1, 1, B_BIRCH_PLANKS, 5), R1(I_SPRUCE_BOAT, 1, 1, B_SPRUCE_PLANKS, 5), R1(I_JUNGLE_BOAT, 1, 1, B_JUNGLE_PLANKS, 5),
    R1(I_ACACIA_BOAT, 1, 1, B_ACACIA_PLANKS, 5), R1(I_DARK_OAK_BOAT, 1, 1, B_DARK_OAK_PLANKS, 5),
    R2(I_OAK_CHEST_BOAT, 1, 0, I_BOAT, 1, B_CHEST, 1), R2(I_BIRCH_CHEST_BOAT, 1, 0, I_BIRCH_BOAT, 1, B_CHEST, 1),
    R2(I_SPRUCE_CHEST_BOAT, 1, 0, I_SPRUCE_BOAT, 1, B_CHEST, 1), R2(I_JUNGLE_CHEST_BOAT, 1, 0, I_JUNGLE_BOAT, 1, B_CHEST, 1),
    R2(I_ACACIA_CHEST_BOAT, 1, 0, I_ACACIA_BOAT, 1, B_CHEST, 1), R2(I_DARK_OAK_CHEST_BOAT, 1, 0, I_DARK_OAK_BOAT, 1, B_CHEST, 1),
    /* 1.6.3 */
    R1(B_BONE_BLOCK,           1, 1, I_BONE_MEAL, 9),
    R1(I_BONE_MEAL,            9, 0, B_BONE_BLOCK, 1),
    R1(B_PACKED_ICE,           1, 1, B_ICE, 9),               /* 1.7.3: nine ice pressed into one */
    /* 1.7.4: a dye from each new flower, two from a tall one */
    R1(I_ROSE_RED,             1, 0, B_POPPY, 1),          R1(I_LIGHT_BLUE_DYE,       1, 0, B_BLUE_ORCHID, 1),
    R1(I_MAGENTA_DYE,          1, 0, B_ALLIUM, 1),         R1(I_LIGHT_GRAY_DYE,       1, 0, B_AZURE_BLUET, 1),
    R1(I_ROSE_RED,             1, 0, B_RED_TULIP, 1),      R1(I_ORANGE_DYE,           1, 0, B_ORANGE_TULIP, 1),
    R1(I_LIGHT_GRAY_DYE,       1, 0, B_WHITE_TULIP, 1),    R1(I_PINK_DYE,             1, 0, B_PINK_TULIP, 1),
    R1(I_LIGHT_GRAY_DYE,       1, 0, B_OXEYE_DAISY, 1),    R1(I_LAPIS,                1, 0, B_CORNFLOWER, 1),
    R1(I_BONE_MEAL,            1, 0, B_LILY_OF_THE_VALLEY, 1),
    R1(I_DANDELION_YELLOW,     2, 0, B_SUNFLOWER, 1),      R1(I_MAGENTA_DYE,          2, 0, B_LILAC, 1),
    R1(I_ROSE_RED,             2, 0, B_ROSE_BUSH, 1),      R1(I_PINK_DYE,             2, 0, B_PEONY, 1),
    R1(I_STICK,                1, 0, B_BAMBOO, 2),         R1(I_DANDELION_YELLOW,     1, 0, B_WILDFLOWERS, 1),
    R1(I_PINK_DYE,             1, 0, B_CACTUS_FLOWER, 1),
    R3(B_CAMPFIRE,             1, 0, I_STICK, 3, I_COAL, 1, B_LOG, 3),       R3(B_CAMPFIRE,             1, 0, I_STICK, 3, I_CHARCOAL, 1, B_LOG, 3),   /* 1.8.2 */
    R1(I_GOLD_INGOT,           1, 0, I_GOLD_NUGGET, 9),    R1(I_GOLD_NUGGET,          9, 0, I_GOLD_INGOT, 1),   /* 1.8.3 */
};
const int RECIPE_N = (int)(sizeof(RECIPES) / sizeof(RECIPES[0]));

/* 0.7.3: a recipe that asks for oak planks takes planks of any wood, unless what it makes is of one wood */
static int any_wood(int r, int i)
{
    item_t o = RECIPES[r].out;
    return RECIPES[r].in[i] == B_PLANKS && WOOD_PART(o) == WP_NONE && !IS_BOAT_ITEM(o);   /* 1.5: boats too */   /* 1.4: each wood has its own; 1.5: by the wood table */
}

/* 0.8: dyeing wool takes wool of any colour but the one it makes */
static int any_wool(int r, int i)
{
    return RECIPES[r].in[i] == B_WOOL && IS_WOOL(RECIPES[r].out);
}

int craft_count(const Inventory *inv, int r, int i)
{
    if (any_wood(r, i)) {
        int w, n = 0;
        for (w = 0; w < WOOD_N; w++) n += inv_count(inv, WOOD_BLOCK(w, WP_PLANKS));
        return n;
    }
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
        if (any_wood(r, i)) {                           /* in the table's order: oak, birch, spruce, then 1.5's */
            int k;
            for (k = 0; k < WOOD_N && n > 0; k++) {
                item_t pl = WOOD_BLOCK(k, WP_PLANKS);
                int have = inv_count(inv, pl), take = have < n ? have : n;
                inv_take(inv, pl, take);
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

/* 1.6.4: repair at the crafting table, with what the thing was made of. A tool costs one less than a new one (2 for a
 * pickaxe or axe, 1 for a sword, shovel or hoe), a bow or rod 1 string, shears or flint and steel 1 iron, armour half a
 * new piece, rounded up. Each one put in gives back its share. Returns the cost, 0 for a thing that is not repaired */
int repair_info(item_t it, item_t *mat)
{
    const ItemInfo *t = item_info(it);
    static const item_t TIER_MAT[5] = { B_PLANKS, B_COBBLE, I_IRON_INGOT, I_DIAMOND, I_GOLD_INGOT };
    static const item_t ARMOR_MAT[5] = { I_LEATHER, I_IRON_INGOT, I_IRON_INGOT, I_GOLD_INGOT, I_DIAMOND };
    static const uint8_t ARMOR_COST[4] = { 3, 4, 4, 2 };   /* helmet 5, chestplate 8, leggings 7, boots 4 when new */
    if (!t || !t->uses) return 0;
    if (it == I_BOW || it == I_FISHING_ROD) { *mat = I_STRING; return 1; }
    if (it == I_SHEARS || it == I_FLINT_STEEL) { *mat = I_IRON_INGOT; return 1; }
    if (t->tool == TOOL_ARMOR && it >= I_LEATHER_HELMET && it <= I_DIAMOND_BOOTS) {
        *mat = ARMOR_MAT[(it - I_LEATHER_HELMET) / 4];
        return ARMOR_COST[(it - I_LEATHER_HELMET) % 4];
    }
    if (t->tool == TOOL_PICK || t->tool == TOOL_AXE || t->tool == TOOL_SHOVEL || t->tool == TOOL_SWORD || t->tool == TOOL_HOE) {
        int m = ((it >= I_GOLD_PICK && it <= I_GOLD_SWORD) || it == I_GOLD_HOE) ? 4 : t->tier >= 1 && t->tier <= 4 ? t->tier - 1 : 0;
        *mat = TIER_MAT[m];
        return t->tool == TOOL_PICK || t->tool == TOOL_AXE ? 2 : 1;
    }
    return 0;
}

/* how many of mat a repair can use now, and how much each gives back */
int repair_count(const Inventory *inv, item_t mat)
{
    int w, n = 0;
    if (mat != B_PLANKS) return inv_count(inv, mat);
    for (w = 0; w < WOOD_N; w++) n += inv_count(inv, WOOD_BLOCK(w, WP_PLANKS));   /* planks of any wood */
    return n;
}
void repair_take(Inventory *inv, item_t mat, int n)
{
    int w;
    if (mat != B_PLANKS) { inv_take(inv, mat, n); return; }
    for (w = 0; w < WOOD_N && n > 0; w++) {
        item_t pl = WOOD_BLOCK(w, WP_PLANKS);
        int have = inv_count(inv, pl), take = have < n ? have : n;
        inv_take(inv, pl, take);
        n -= take;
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
    B_BROWN_CAP, B_RED_CAP, B_MUSHROOM_STEM,             /* 0.9.7 */
    B_GRANITE, B_POLISHED_GRANITE, B_DIORITE, B_POLISHED_DIORITE, B_ANDESITE, B_POLISHED_ANDESITE, B_TUFF, B_CALCITE,   /* 1.3 */
    B_DEEPSLATE, B_COBBLED_DEEPSLATE, B_POLISHED_DEEPSLATE, B_DEEPSLATE_BRICKS, B_DEEPSLATE_TILES, B_CHISELED_DEEPSLATE,
    B_COPPER_ORE, B_EMERALD_ORE, B_NITRE_ORE, B_COAL_BLOCK, B_RAW_IRON_BLOCK, B_RAW_GOLD_BLOCK, B_RAW_COPPER_BLOCK,
    B_COPPER_BLOCK, B_EMERALD_BLOCK, B_AMETHYST_BLOCK, B_BUDDING_AMETHYST, B_AMETHYST_CLUSTER, B_TINTED_GLASS,
    I_RAW_IRON, I_RAW_GOLD, I_RAW_COPPER, I_COPPER_INGOT, I_EMERALD, I_NITRE, I_AMETHYST_SHARD, I_SPYGLASS,
    I_BIRCH_BOAT, I_SPRUCE_BOAT, I_JUNGLE_BOAT, I_ACACIA_BOAT, I_DARK_OAK_BOAT, I_OAK_CHEST_BOAT, I_BIRCH_CHEST_BOAT,
    I_SPRUCE_CHEST_BOAT, I_JUNGLE_CHEST_BOAT, I_ACACIA_CHEST_BOAT, I_DARK_OAK_CHEST_BOAT,
    /* 1.4 */
    B_STONE_BRICKS, B_MOSSY_STONE_BRICKS, B_CRACKED_STONE_BRICKS, B_CHISELED_STONE_BRICKS, B_SMOOTH_SANDSTONE,
    B_CUT_SANDSTONE, B_CHISELED_SANDSTONE, B_RED_SAND, B_RED_SANDSTONE, B_SMOOTH_RED_SANDSTONE, B_CUT_RED_SANDSTONE,
    B_CHISELED_RED_SANDSTONE, B_TERRACOTTA, B_WHITE_TERRACOTTA, B_ORANGE_TERRACOTTA, B_MAGENTA_TERRACOTTA,
    B_LIGHT_BLUE_TERRACOTTA, B_YELLOW_TERRACOTTA, B_LIME_TERRACOTTA, B_PINK_TERRACOTTA, B_GRAY_TERRACOTTA,
    B_LIGHT_GRAY_TERRACOTTA, B_CYAN_TERRACOTTA, B_PURPLE_TERRACOTTA, B_BLUE_TERRACOTTA, B_BROWN_TERRACOTTA,
    B_GREEN_TERRACOTTA, B_RED_TERRACOTTA, B_BLACK_TERRACOTTA, B_PODZOL, B_COARSE_DIRT, B_ROOTED_DIRT, B_DIRT_PATH,
    B_STRIPPED_OAK_LOG, B_STRIPPED_BIRCH_LOG, B_STRIPPED_SPRUCE_LOG, B_IRON_BARS, B_BIRCH_FENCE, B_SPRUCE_FENCE,
    B_OAK_GATE, B_BIRCH_GATE, B_SPRUCE_GATE, B_MOSSY_COBBLE_STAIRS, B_STONE_STAIRS, B_STONE_BRICK_STAIRS,
    B_MOSSY_STONE_BRICK_STAIRS, B_BRICK_STAIRS, B_SANDSTONE_STAIRS, B_SMOOTH_SANDSTONE_STAIRS, B_RED_SANDSTONE_STAIRS,
    B_SMOOTH_RED_SANDSTONE_STAIRS, B_GRANITE_STAIRS, B_POLISHED_GRANITE_STAIRS, B_DIORITE_STAIRS,
    B_POLISHED_DIORITE_STAIRS, B_ANDESITE_STAIRS, B_POLISHED_ANDESITE_STAIRS, B_TUFF_STAIRS, B_COBBLED_SHALE_STAIRS,
    B_POLISHED_SHALE_STAIRS, B_SHALE_BRICK_STAIRS, B_SHALE_TILE_STAIRS, B_MOSSY_COBBLE_SLAB, B_STONE_PLAIN_SLAB,
    B_STONE_BRICK_SLAB, B_MOSSY_STONE_BRICK_SLAB, B_BRICK_SLAB, B_SMOOTH_SANDSTONE_SLAB, B_CUT_SANDSTONE_SLAB,
    B_RED_SANDSTONE_SLAB, B_SMOOTH_RED_SANDSTONE_SLAB, B_CUT_RED_SANDSTONE_SLAB, B_GRANITE_SLAB,
    B_POLISHED_GRANITE_SLAB, B_DIORITE_SLAB, B_POLISHED_DIORITE_SLAB, B_ANDESITE_SLAB, B_POLISHED_ANDESITE_SLAB,
    B_TUFF_SLAB, B_COBBLED_SHALE_SLAB, B_POLISHED_SHALE_SLAB, B_SHALE_BRICK_SLAB, B_SHALE_TILE_SLAB, B_COBBLE_WALL,
    B_MOSSY_COBBLE_WALL, B_STONE_BRICK_WALL, B_MOSSY_STONE_BRICK_WALL, B_BRICK_WALL, B_SANDSTONE_WALL,
    B_RED_SANDSTONE_WALL, B_GRANITE_WALL, B_DIORITE_WALL, B_ANDESITE_WALL, B_TUFF_WALL, B_COBBLED_SHALE_WALL,
    B_POLISHED_SHALE_WALL, B_SHALE_BRICK_WALL, B_SHALE_TILE_WALL,
    B_CRACKED_DEEPSLATE_BRICKS, B_CRACKED_DEEPSLATE_TILES, B_SMALL_AMETHYST_BUD, B_MEDIUM_AMETHYST_BUD, B_LARGE_AMETHYST_BUD,   /* 1.4.1 */
    B_GLASS_PANE, B_STONECUTTER, B_POLISHED_TUFF, B_TUFF_BRICKS, B_CHISELED_TUFF, B_CHISELED_TUFF_BRICKS, B_POLISHED_TUFF_STAIRS,
    B_TUFF_BRICK_STAIRS, B_POLISHED_TUFF_SLAB, B_TUFF_BRICK_SLAB, B_POLISHED_TUFF_WALL, B_TUFF_BRICK_WALL,
    /* 1.5 */
    B_JUNGLE_LOG, B_STRIPPED_JUNGLE_LOG, B_JUNGLE_PLANKS, B_JUNGLE_LEAVES, B_JUNGLE_SAPLING, B_JUNGLE_SLAB,
    B_JUNGLE_STAIRS, B_JUNGLE_FENCE, B_JUNGLE_GATE, B_JUNGLE_DOOR, B_JUNGLE_BUTTON, B_JUNGLE_PLATE,
    B_JUNGLE_TRAPDOOR, B_JUNGLE_SIGN, B_ACACIA_LOG, B_STRIPPED_ACACIA_LOG, B_ACACIA_PLANKS,
    B_ACACIA_LEAVES, B_ACACIA_SAPLING, B_ACACIA_SLAB, B_ACACIA_STAIRS, B_ACACIA_FENCE, B_ACACIA_GATE,
    B_ACACIA_DOOR, B_ACACIA_BUTTON, B_ACACIA_PLATE, B_ACACIA_TRAPDOOR, B_ACACIA_SIGN,
    B_DARK_OAK_LOG, B_STRIPPED_DARK_OAK_LOG, B_DARK_OAK_PLANKS, B_DARK_OAK_LEAVES, B_DARK_OAK_SAPLING, B_DARK_OAK_SLAB,
    B_DARK_OAK_STAIRS, B_DARK_OAK_FENCE, B_DARK_OAK_GATE, B_DARK_OAK_DOOR, B_DARK_OAK_BUTTON, B_DARK_OAK_PLATE,
    B_DARK_OAK_TRAPDOOR, B_DARK_OAK_SIGN, B_OAK_BUTTON, B_BIRCH_TRAPDOOR, B_BIRCH_SIGN,
    B_SPRUCE_TRAPDOOR, B_SPRUCE_SIGN, B_OAK_BARK, B_BIRCH_BARK,
    B_SPRUCE_BARK, B_JUNGLE_BARK, B_ACACIA_BARK, B_DARK_OAK_BARK, B_STRIPPED_OAK_BARK, B_STRIPPED_BIRCH_BARK,
    B_STRIPPED_SPRUCE_BARK, B_STRIPPED_JUNGLE_BARK, B_STRIPPED_ACACIA_BARK, B_STRIPPED_DARK_OAK_BARK, B_VINE, B_LILY_PAD,
    B_SHALE_COAL_ORE, B_SHALE_IRON_ORE, B_SHALE_GOLD_ORE, B_SHALE_DIAMOND_ORE, B_SHALE_LAPIS_ORE, B_SHALE_SPARK_ORE,   /* 1.6.3 */
    B_SHALE_COPPER_ORE, B_SHALE_EMERALD_ORE, B_SHALE_NITRE_ORE, B_BONE_BLOCK, B_MYCELIUM, B_PACKED_ICE,
    B_POPPY, B_BLUE_ORCHID, B_ALLIUM, B_AZURE_BLUET, B_RED_TULIP, B_ORANGE_TULIP, B_WHITE_TULIP, B_PINK_TULIP, B_OXEYE_DAISY,
    B_CORNFLOWER, B_LILY_OF_THE_VALLEY, B_SUNFLOWER, B_LILAC, B_ROSE_BUSH, B_PEONY, B_LONG_GRASS, B_LARGE_FERN,
    B_LEAF_LITTER, B_WILDFLOWERS, B_BUSH, B_FIREFLY_BUSH, B_CACTUS_FLOWER, B_SHORT_DRY_GRASS, B_TALL_DRY_GRASS, B_BAMBOO, I_SWEET_BERRIES,
    I_VENISON, I_COOKED_VENISON, B_POWDER_SNOW, I_POWDER_SNOW_BUCKET, B_CAMPFIRE, I_FANG, I_GOLD_NUGGET, I_SPOILED_MEAT,
    B_RUBY_ORE, B_TUNGSTEN_ORE, I_RUBY, I_RAW_TUNGSTEN, I_TUNGSTEN_INGOT,   /* 1.9.8 */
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

