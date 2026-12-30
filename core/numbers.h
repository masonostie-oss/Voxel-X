/* The numbers of the rules, in one place: how fast you walk, what a fall costs, how much health a creature has. Blocks are
 * one table already, in blocks.c, and items and recipes in items.c; everything else worth changing goes here.
 *
 * In the game each of these is a plain constant, so the list costs nothing: no bytes and no time. Studio-X builds its own
 * copy with NUMBERS_LIVE, where they are variables it can change while you play. Nothing else in the game knows about that.
 *
 * N(name, value, lowest, highest, unit, group, what it is). The units:
 *   SPEED   4096ths of a block a tick (20 ticks a second)     SHARE   4096ths, 4096 = all of it
 *   TICKS   20ths of a second                                 HEARTS  half hearts
 *   PLAIN   a plain number                                    ONE_IN  1 chance in this many
 *   TIRED   tiredness: HUNGER_COST of it is a point of food (half a drumstick)
 * A name stays the same for good: saved lists of changes go by it. SPDX-License-Identifier: MIT */
#ifndef OV_NUMBERS_H
#define OV_NUMBERS_H

#define GAME_NUMBERS(N) \
    /* ---- how the player moves (player.c). GRAVITY, FALL_FASTEST, ICE_KEEP and AIR_PUSH hold for creatures too */ \
    N(PL_WALK,            883,  100,  8000, SPEED,  "Moving", "Walking speed")               /* 4.3 blocks a second */ \
    N(PL_SPRINT,         1148,  100, 10000, SPEED,  "Moving", "Sprinting speed")             /* 0.9.4: 1.3 times walking, as in later Minecraft */ \
    N(PL_SNEAK,          1229,  200,  4096, SHARE,  "Moving", "Sneaking, of walking speed")  /* 0.9.4: Beta's: 0.3 */ \
    N(PL_JUMP,           1720,  400,  6000, SPEED,  "Moving", "Jump strength")               /* 0.42 a tick */ \
    N(GRAVITY,            328,   20,  1200, SPEED,  "Moving", "Gravity")                     /* 0.08 */ \
    N(FALL_FASTEST,     16056, 1000, 16056, SPEED,  "Moving", "Fastest fall") \
    N(AIR_PUSH,           372,    0,  1860, SHARE,  "Moving", "Steering in the air") \
    N(ICE_KEEP,          3653, 2236,  4090, SHARE,  "Moving", "How slippery ice is") \
    N(PL_SWIM_UP,         492,  100,  2000, SPEED,  "Moving", "Swimming up") \
    N(PL_CLIMB,           819,  100,  3000, SPEED,  "Moving", "Climbing a ladder")           /* 0.2 */ \
    N(PL_LADDER_SLIDE,    614,  100,  3000, SPEED,  "Moving", "Sliding down a ladder")       /* 0.15, and the most it lets a body move across */ \
    N(PL_FLY,            2048,  400, 12000, SPEED,  "Moving", "Flying speed") \
    N(PL_FLY_UP,         1434,  200,  8000, SPEED,  "Moving", "Flying up and down") \
    /* ---- food, health and what hurts (sim.c, rules.c) */ \
    N(HUNGER_COST,       1000,  100, 10000, TIRED,  "Hunger and health", "Tiredness for a food point") \
    N(WALK_TIRED,           2,    0,    50, TIRED,  "Hunger and health", "A tick of walking")          /* a point of food in 25 s */ \
    N(SPRINT_TIRED,         8,    0,   100, TIRED,  "Hunger and health", "A tick of sprinting")        /* 1.1: was 7 in 0.9.4: a point in about 6 s */ \
    N(JUMP_TIRED,          50,    0,  1000, TIRED,  "Hunger and health", "A jump") \
    N(SPRINT_JUMP_TIRED,  200,    0,  1000, TIRED,  "Hunger and health", "A sprinting jump") \
    N(ATTACK_TIRED,        30,    0,  1000, TIRED,  "Hunger and health", "A hit on a creature") \
    N(HEAL_TIRED,         300,    0,  5000, TIRED,  "Hunger and health", "Healing half a heart") \
    N(HEAL_FOOD,           18,    1,    20, PLAIN,  "Hunger and health", "Food needed to heal") \
    N(HEAL_EVERY,          80,    5,  1200, TICKS,  "Hunger and health", "Time to heal half a heart")  /* and to lose one, starving */ \
    N(FALL_SAFE,            3,    0,    60, PLAIN,  "Hunger and health", "Blocks you can fall unhurt") /* creatures too */ \
    N(AIR_MAX,            300,   20,  1200, TICKS,  "Hunger and health", "Breath under water")         /* creatures too */ \
    N(DROWN_HURT,           2,    0,    20, HEARTS, "Hunger and health", "Drowning, each second") \
    N(LAVA_HURT,            4,    0,    20, HEARTS, "Hunger and health", "Lava, twice a second") \
    /* ---- fighting (mob.c, fire.c) */ \
    N(HAND_HURT,            1,    0,    40, HEARTS, "Fighting", "A bare hand") \
    N(TOOL_HURT,            2,    0,    40, HEARTS, "Fighting", "A pickaxe, axe or shovel") \
    N(SWORD_HURT,           3,    0,    40, HEARTS, "Fighting", "A sword, and 1 a level")              /* wood and gold 4, stone 5, iron 6, diamond 7 */ \
    N(BOW_HURT,             6,    0,    60, HEARTS, "Fighting", "Your arrow") \
    N(SKELETON_HURT,        3,    0,    40, HEARTS, "Fighting", "A skeleton's arrow") \
    N(TNT_FUSE,            80,    1,   250, TICKS,  "Fighting", "TNT: lit to bang")                    /* 4 seconds, as in Beta */ \
    N(TNT_POWER,            4,    1,     8, PLAIN,  "Fighting", "TNT: size of the blast") \
    N(GHAST_WAIT,          60,   10,   200, TICKS,  "Fighting", "Ghost: between soul flames") \
    N(GHOST_WAIL,          20,    1,   200, TICKS,  "Fighting", "Ghost: its wail before a flame")      /* 1.9.8: a second's warning; a hit breaks it */ \
    N(GHOST_NEAR,           6,    2,    15, PLAIN,  "Fighting", "Ghost: comes this near") \
    N(FLAME_SPEED,       1434,  200,  6000, SPEED,  "Fighting", "Ghost: speed of a soul flame")        /* 7 blocks a second */ \
    N(FLAME_HURT,           4,    0,    40, HEARTS, "Fighting", "Ghost: a soul flame") \
    N(RAIDER_SWING,        10,    1,   100, TICKS,  "Fighting", "Raider: arm up before a blow")        /* 1.9.8: half a second to step back in */ \
    N(RAIDER_DAZED,        30,    1,   150, TICKS,  "Fighting", "Raider: off balance after a miss")    /* hits count twice */ \
    N(RAIDER_CALL,         12,    0,    32, PLAIN,  "Fighting", "Raider: others this near join in") \
    N(RAIDER_FORGET,      300,   20,  6000, TICKS,  "Fighting", "Raider: forgets you, out of sight")   /* 15 seconds */ \
    /* ---- creatures as a whole (mob.c). What each kind is like: MOB_NUMBERS, below */ \
    N(MOB_SIGHT,           16,    2,    40, PLAIN,  "Creatures", "Blocks away they see you") \
    N(ANIMALS_MAX,          8,    0,    24, PLAIN,  "Creatures", "Animals near you, most")             /* 24 creatures in all (CREATURE_MAX) */ \
    N(MONSTERS_MAX,         8,    0,    24, PLAIN,  "Creatures", "Monsters near you, most") \
    N(SQUID_MAX,            4,    0,    24, PLAIN,  "Creatures", "Squid near you, most") \
    N(GHASTS_MAX,           2,    0,     8, PLAIN,  "Creatures", "Ghosts near you, most") \
    N(WOLF_HEALTH,         20,    1,   200, HEARTS, "Creatures", "A tame wolf's health") \
    N(WOLF_HURT,            4,    0,    40, HEARTS, "Creatures", "A tame wolf's bite") \
    /* ---- the world's own time (sim.c, fire.c, weather.c, redstone.c, portal.c, ride.c) */ \
    N(COOK_TICKS,         200,   10,  2400, TICKS,  "World", "A furnace cooks one thing") \
    N(DROP_AGE,          6000,  100, 60000, TICKS,  "World", "Dropped items vanish after")             /* 5 minutes */ \
    N(PORTAL_WAIT,         80,    1,   250, TICKS,  "World", "Standing in a portal")                   /* 4 seconds, as in Beta */ \
    N(PUSH_MAX,            12,    1,    15, PLAIN,  "World", "Blocks a piston pushes") \
    N(FIRE_TICKS,          40,    5,   600, TICKS,  "World", "Fire spreads every")                     /* Beta's fire looks at itself every 2 seconds */ \
    N(BOLT_ODDS,          300,   10,  5000, ONE_IN, "World", "Lightning in a storm, a tick")           /* a strike about every 15 s: see weather.c */ \
    N(CART_FASTEST,      1638,  200,  4000, SPEED,  "World", "Fastest boat and minecart")              /* 0.4 blocks a tick */ \
    N(CART_FUEL,         1200,   20, 12000, PLAIN,  "World", "Powered cart: fuel in a coal")           /* it burns one every 4 ticks, as Beta's on average */ \
    /* ---- 1.3: mining (sim.c) */ \
    N(COPPER_DROP_MOST,     3,    2,     9, PLAIN,  "Mining", "Raw copper from an ore, most")           /* at least 2 */ \
    N(NITRE_DROP_MOST,      3,    1,     9, PLAIN,  "Mining", "Nitre from a vein, most")                /* at least 1 */ \
    N(AMETHYST_GROW,        4,    1,   100, ONE_IN, "Mining", "Budding amethyst grows, a random turn")  /* a cluster in about 5 minutes */

#ifdef NUMBERS_LIVE
#define N_(name, value, lowest, highest, unit, group, what) extern int name;
GAME_NUMBERS(N_)
#define NUM_TABLE                     /* the tables of creatures, items and recipes can be written to as well */
#else
#define N_(name, value, lowest, highest, unit, group, what) name = value,
enum { GAME_NUMBERS(N_) };
#define NUM_TABLE const
#endif
#undef N_

/* M(name, health in half hearts, half its width, its height, walking speed (all three in 4096ths), attacks on sight, half
 * hearts a hit of its own costs, what it drops, at most how many), in the order of the MOB_ numbers in core.h */
#define FROST_FULL 140                /* 1.7.6: ticks of cold before powder snow hurts (7 seconds) */
#define MOB_NUMBERS(M) \
    M("Pig",      10, 1843, 3686, 410, 0, 0, I_PORKCHOP,  2) \
    M("Cow",      10, 1843, 5325, 410, 0, 0, I_LEATHER,   2) \
    M("Sheep",     8, 1843, 5325, 410, 0, 0, B_WOOL,      1) \
    M("Chicken",   4,  819, 2867, 380, 0, 0, I_FEATHER,   2) \
    M("Zombie",   20, 1229, 7373, 470, 1, 3, I_SPOILED_MEAT, 2)   /* 1.8.3: our own spoiled meat, not feathers */ \
    M("Skeleton", 20, 1229, 7373, 470, 1, 0, I_ARROW,     2) \
    M("(gone)",   20, 1229, 6963, 450, 1, 0, 0,           0)   /* the Creeper's number until 1.8.3, never used again */ \
    M("Spider",   16, 1434, 2048, 650, 1, 2, I_STRING,    2)   /* 0.7.3: about a bee's size (Beta's was 1.4 wide, 0.9 tall) */ \
    M("Squid",    10, 1638, 3891, 330, 0, 0, I_INK_SAC,   3)   /* 0.6.1 */ \
    M("Wolf",      8, 1229, 3482, 520, 0, 2, 0,           0) \
    M("Slime",    16, 1229, 2458, 480, 1, 0, I_SLIMEBALL, 2)   /* box and health for size 1; see mob_width */ \
    M("Ghost",    10, 1843, 8192, 260, 1, 0, I_ECTOPLASM, 1)   /* 0.7: the Ashlands; 1.9.8: 1 x 2, its flame is FLAME_HURT */ \
    M("Revenant Raider", 20, 1229, 7373, 470, 0, 4, I_SPOILED_MEAT, 1)   /* leaves you be until one is hit */ \
    M("Boat",      5, 3072, 2458,   0, 0, 0, I_BOAT,      1)   /* 0.9: Beta's 1.5 x 0.6; health counts hits (ride.c drops) */ \
    M("Minecart",  5, 2007, 2867,   0, 0, 0, I_MINECART,  1)   /* 0.98 x 0.7 */ \
    M("Mossback Stag", 10, 1843, 5734, 420, 0, 0, I_LEATHER, 2)   /* 1.7.6: a calm deer of the mushroom islands */ \
    M("Vampire",  20, 1229, 7578, 540, 1, 4, I_FANG,      2)   /* 1.8.3: silent, quicker than a zombie, held back by light */ \
    M("Bat",       6,  717, 1843, 500, 0, 0, 0,           0)   /* 1.8.4: out of the caves at dusk */ \
    M("Frost Construct", 8, 1434, 7782, 410, 0, 0, I_SNOWBALL, 15)   /* 1.8.4: two snow blocks and a pumpkin; throws snowballs at monsters */

/* armor points of a whole helmet, chestplate, leggings and boots: each takes a 25th off a hit */
#define ARMOR_NUMBERS { 3, 8, 6, 3 }
#endif
