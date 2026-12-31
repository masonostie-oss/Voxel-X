/* 1.9.7: Retro: an old handheld game, bold and cheerful. Every picture is 8 x 8 and drawn by hand here, in one palette of
 * 36 colours for the whole look (pack.h). The rules it keeps, checked by tests/test_pack.c: at most 8 colours a picture;
 * a shape of its own for every ore and tool, not only a colour; no noise: each dot is a crack, a grain, a leaf.
 *
 * A picture is 8 rows of 8 letters. 0 to 9 and a to z are the palette's 36 colours, '.' is see-through, '_' is the rock
 * round an ore, and A to F are the colours its line in the list names, so one drawing serves a whole family (every wool,
 * every kind of planks). Our own drawings, from the look of the things themselves; none from anyone's pack.
 * SPDX-License-Identifier: MIT */
#include "pack.h"
#include <string.h>

const uint8_t RETRO_RGB[RETRO_COLOURS][3] = {
    { 24, 20, 36 }, { 56, 52, 72 }, { 96, 96, 112 }, { 144, 144, 152 }, { 192, 192, 192 }, { 248, 248, 240 },   /* 0 to 5: black to white */
    { 64, 40, 40 }, { 112, 72, 48 }, { 160, 112, 64 }, { 208, 160, 96 }, { 240, 216, 152 },   /* a b c d e: browns to sand */
    { 120, 24, 48 }, { 200, 48, 48 }, { 216, 128, 112 },                                      /* f g h: reds */
    { 184, 88, 40 }, { 240, 136, 48 }, { 248, 200, 48 }, { 255, 240, 136 },                   /* i j k l: rust, orange, yellows */
    { 32, 72, 56 }, { 48, 120, 56 }, { 104, 176, 64 }, { 176, 216, 88 },                      /* m n o p: greens */
    { 32, 40, 104 }, { 48, 88, 192 }, { 96, 160, 240 },                                       /* q r s: blues */
    { 24, 104, 120 }, { 64, 184, 184 }, { 184, 240, 240 },                                    /* t u v: teal to ice */
    { 72, 40, 104 }, { 136, 72, 184 }, { 200, 112, 216 }, { 248, 176, 208 },                  /* w x y z: purples to pink */
    { 128, 128, 136 }, { 96, 64, 40 }, { 56, 104, 208 }, { 72, 64, 88 }                       /* 6 7 8 9: next to stone, dirt, water and shale, so big walls and lakes stay calm */
};

/* ---------------------------------------------------------------- drawings that serve many pictures */
/* ground and rock: calm, a few marks */
static const char STONE[]   = "BBBBBBAA AABBBBBB BBBBBBBB BBBAABBB BBBBAAAB BBBBBBBB BBBBBBBB ABBBBBBA";
static const char DIRT[]    = "BBBBBBBB ABBBBBBA BBBBBBAA BBBBBBBB BBAABBBB BBABBBBB BBBBBBAB BBBBBBBB";
static const char SAND[]    = "BBBBBBBB BBABBBBB BBBBBBAB BBBBBBBB CBBBABBB BBBBBBBB BABBBBBA BBBBCBBB";
static const char COBBLE[]  = "ACCBACCA CBBBABBB BBBBABBA ABBAACCB CAACCBBB BACBBBBA BABBBBAC AABBBACB";
static const char SPECKLE[] = "BBCBBABB BBBBBBBC ABBCBBBB BBBBBBAB BCBBABBB BBBABBBB BBCBBBCB ABBBBBBB";
static const char POLISH[]  = "CCCCCCCB CBBBBBBA CBBBBBBA CBBBBBBA CBBBBBBA CBBBBBBA CBBBBBBA BAAAAAAA";
static const char BRICKS[]  = "CCCACCCA BBBABBBA BBBABBBA AAAAAAAA CACCCACC BABBBABB BABBBABB AAAAAAAA";
static const char SBRICKS[] = "CCCCCCCA CBBBBBBA BBBBBBBA AAAAAAAA CCCACCCC BBBACBBB BBBABBBB AAAAAAAA";
static const char CRACKED[] = "CCCACCCA CBAABBBA BBBABABA AAAAAAAA CCCACCAC BABACABB BBAABBAB AAAAAAAA";
static const char MOSSY[]   = "CCCCCCCA CBBBBBnA BnBBBnon Annonono CCCACCCC BBBACBBB nBBABBBn onAAAAno";
static const char CARVED[]  = "CCCCCCCB CAAAAAAB CACCCCAB CACAACAB CACAACAB CACCCCAB CAAAAAAB BBBBBBBB";
/* wood */
static const char PLANKS[]  = "CCCCCCCC BBBBBBBB BBCCBBBB AAAAAAAA CCACCCCC BBABBBBB BBABBBBB AAAAAAAA";
static const char BARK[]    = "BABBCABB BABBCABB CABABBAB CABABBAB BBABCBAB BABBCABB BABBBABB BABBCABB";
static const char RINGS[]   = "AAAAAAAA ACCCCCCA ACBBBBCA ACBCCBCA ACBCCBCA ACBBBBCA ACCCCCCA AAAAAAAA";
static const char GRAIN[]   = "CBBBCBAB CBBBCBAB CBABCBAB CBABCBBB BBABBCBB BCABBCBA BCBBBCBA CBBBCBBA";
static const char LEAVES[]  = "BCB.BBCB CCBABCCB BBA.BBBA .BBCB.AB BBCCBABB BCBABBCB BBA.BCCB A.BBABBA";
static const char DOOR_T[]  = "CBBBBBBA BAAAAAAA BA..A..C BA..A..C BAAAAAAC BA..A..C BA..A..C BACCCCCC";
static const char DOOR_B[]  = "CBBBBB4A BAAAAA2C BABCBABC BABCBABC BABCBABC BABCBABC BACCCCCC AAAAAAAA";
static const char HATCH[]   = "CCCCCCCB CA..A..A C...B..A CBBBBBBA CA..A..A C...B..A CBBBBBBA BAAAAAAA";
static const char BOARD[]   = "CCCCCCCC BBBBBBBB BBBBABBB AAAAAAAA CCCCCCCC BABBBBBB BBBBBBBB AAAAAAAA";
static const char SAPLING[] = "..CB.... .CBBB... CBBBBA.. BBBBBA.. .BBAA... ...b.... ...b.... ...a....";
/* cloth and clay */
static const char WOOL[]    = "BBCCBBBB BCBBCBBB BBBBBBBA AABBBBAB BBBBBCCB BBBBCBBC BABBBBBB BBAABBBB";
static const char CLAYS[]   = "BBAABBBB BBBBBBAA AABBBBBB BBBBAABB BBBBBBBB AAABBBBB BBBBBAAA BBBBBBBB";
/* metal and gems: few steps, a sharp light */
static const char PLATES[]  = "CCCCCCCB CBBBBBBA CBABBABA CAAAAAAA CCCCCCCA CBBBBBBA CBABBABA BAAAAAAA";
static const char SHINE[]   = "CCCCCCCB CBBBBDBA CBBBDBBA CBBDBBBA CBDBBBBA CDBBBDBA CBBBDBBA BAAAAAAA";
static const char FACETS[]  = "CCCCCCCB CBBDDBBA CBDCCBBA CDCCBBAA CDCBBAAA CBBBAABA CBBAABBA BAAAAAAA";
static const char LUMPS[]   = "ACCBAACC CCBBBACB CBBBAACB ABBAACBB AAACCBBA CCACBBBA CBBBBAAC BBBBAACC";
/* the ores: each a shape of its own. '_' is the rock */
static const char ORE[9][72] = {
    "________ _BB___B_ BBBC_BBC _BB___B_ ____BB__ _B_BBBC_ BBC_BB__ _B______",      /* coal: fat round lumps */
    "________ CCCB____ BAAA_CCC _____BAA _CCC____ _BAA____ ____CCCB ____BAAA",      /* iron: flat slabs */
    "_C______ CBB___C_ _A___CBB ______A_ __C_____ _CBB__C_ __A__CBB ______A_",      /* gold: nuggets, each a little star */
    "__C_____ _CBB____ CBBBA___ _BBA__C_ __A__CBB ____CBBB _____BBA ______A_",      /* diamond: cut stones */
    "B__C_B__ _B____C_ ___BB___ C____B_B __CB____ B_____BC _BB_C___ C___BB_B",      /* lapis: a scatter of flecks */
    "__B___B_ _BCB____ __B__B__ ____BCB_ B____B__ CB______ B__B___B __BCB___",      /* Spark: little crosses */
    "_____CB_ ____CBA_ B__CBA__ A__BA__C _____CBA _C__CBA_ CBA_BA__ BA______",      /* copper: slanting streaks */
    "________ __CB____ __CBA___ __CBA_CB __CBA_CB __BA__CB _____CBA _CB___BA",      /* emerald: tall crystals */
    "CCBCCCCB B_BC_CB_ ___B____ ________ __CCC___ CCB_BCCC BB___B_B ________"       /* nitre: a crust hanging from the cracks */
};
/* things to pick up */
static const char HELMET[]  = "........ .CCCCCB. CCBBBBBA CBBBBBBA CBA..CBA CB....BA ........ ........";
static const char CHEST[]   = "CB....CB CCB..CBB CBBBBBBA ABBBBBAA .CBBBBA. .CBBBBA. .CBBBBA. .BAAAAA.";
static const char LEGS[]    = ".CCCCCB. .CBBBBA. .CBBBBA. .CB..BA. .CB..BA. .CB..BA. .CB..BA. .BA..AA.";
static const char BOOTS[]   = "........ ........ .CB.CB.. .CB.CB.. .BB.BB.. CBB.BBB. CBBABBBA AAA.AAA.";
static const char INGOT[]   = "........ ........ ...CCCCB ..CDCCBA .CCCCBAA BBBBBAA. AAAAAA.. ........";
static const char GEM[]     = "........ ..CCBB.. .CDCBBB. CCCBBBBA .CBBBBA. ..CBBA.. ...BA... ........";
static const char LUMP[]    = "........ ..CB.... .CCBBB.. CCBBBBB. CBBBCBBA .BBBBBA. ..AAAA.. ........";
static const char POWDER[]  = "........ ........ ...C.... ..CBB... .CBCBB.. .BBBBCB. CBBABBBA .AAAAAA.";
static const char BUCKET[]  = "..4444.. .4....2. .4AAAA2. .5BBBB2. .554432. ..5432.. ..5432.. ..3222..";
static const char BOAT[]    = "........ ........ ........ C......B CCBBBBBA AAAAAAAA .BBBBBA. ........";
static const char CBOAT[]   = "..cccb.. ..c44b.. ..cccb.. C.bbbb.B CCBBBBBA AAAAAAAA .BBBBBA. ........";
static const char DISC[]    = "..0110.. .000110. 000BB110 00BCCB00 00BCCB00 011BB000 .011000. ..0000..";
static const char MEAT[]    = "........ ..CCCB.. .CBBBBB. CBBCBBBA CBBBBBCA .BBBBBCA ..AAAAA. ........";
static const char TUB[]     = "........ ........ 4....... 44333332 42222222 43333332 .222222. .10..10.";
static const char TULIP[]   = "........ ..C.C... ..CBB... ..BBA... ..n.o... ...no... .n.n.o.. ..nno...";
static const char FACE_FL[] = "........ ..B.B... .BCBCB.. ..BAB... .BCBCB.. ..BnB... ...n.o.. ...no...";

/* ---------------------------------------------------------------- every picture: its number, its colours for A to F, its drawing */
typedef struct { int16_t pic; char ramp[7]; const char *p; } Art;
static const Art ART[] = {
    /* ground */
    { T_STONE, "634", STONE }, { T_DIRT, "7bc", DIRT }, { T_COARSE_DIRT, "", "bcbabb3b abbbcbba bb3bbabb cbbabbbc babbcb3b bb3bbbab abbcbabb bcabb3bc" },
    { T_GRASS_TOP, "", "55554555 55555554 45555555 55555455 55455555 55555555 45555545 55554555" },
    { T_GRASS_SIDE, "", "pooopoop oooooooo nonoonon bnbnnbnb bbbbbbbb b77bbbbb bbbbbb7b 7bbbbbbb" },
    { T_GRASS_SNOW, "", "55555555 55555555 45455454 b4b44b4b bbbbbbbb b77bbbbb bbbbbb7b 7bbbbbbb" },
    { T_PODZOL_TOP, "", "iibiiiai ibiidiib aiiibiii iidiiiai iiaiibii biiiiidi iibiaiii iiiiibii" },
    { T_PODZOL_SIDE, "", "iidiiiid iiiaiiii aibiibia baibbaib bbbbbbbb b77bbbbb bbbbbb7b 7bbbbbbb" },
    { T_MYCELIUM_TOP, "", "33x33333 3333y3x3 x3333333 333x3343 34333x33 33333333 3x33y33x 33334333" },
    { T_MYCELIUM_SIDE, "", "33y33343 3x3333x3 x3x33x3x bxbxxbxb bbbbbbbb b77bbbbb bbbbbb7b 7bbbbbbb" },
    { T_PATH_TOP, "", "ccccdccc cdcccccc ccccccbc cccdcccc bccccccc cccccdcc cdccbccc cccccccc" },
    { T_PATH_SIDE, "", "cccdcccc bcbbccbc bbbbbbbb bbbbbbbb bccbbbbb bbbbbbbb bbbbbaab bbbbbbbb" },
    { T_ROOTED_DIRT, "", "bbdbbbab bbdbbdbb bbbddbbb abbbdbbb bbbdbbdb bcbdbddb bbdbbdba bbdbbbbb" },
    { T_FARMLAND_DRY, "", "bbbbbbbb cccccccc abaabaab bbbbbbbb bbbbbbbb cccccccc aabaabaa bbbbbbbb" },
    { T_FARMLAND_WET, "", "aaaaaaaa bbbbbbbb 0a00a00a aaaaaaaa aaaaaaaa bbbbbbbb 00a00a00 aaaaaaaa" },
    { T_SAND, "de5", SAND }, { T_RED_SAND, "ijd", SAND },
    { T_GRAVEL, "", "33c22433 3cc24432 2222433c 43312223 4331cc22 2212cc34 3c422133 cc433222" },
    { T_CLAY, "", "44444444 33334444 44443333 44444444 44334444 33443344 44444433 44444444" },
    { T_SNOW, "", "55555555 555v5555 55555555 55555554 v5555555 55555555 5555v555 55555555" },
    { T_POWDER_SNOW, "", "55vv5555 5vvvv555 55vv55v5 55555vvv 555555v5 vv555555 vvv55555 5v555555" },
    { T_ICE, "", "vsssssss sssssvss ssssv5vs sssv5vss ssv5vsss sssvssss ssssssvs vsssssss" },
    { T_PACKED_ICE, "", "ssssvsss ssssvsss vvsvssss ssvsssss ssvsssvv sssvvvss sssvssss sssvssss" },
    { T_BEDROCK, "", "01120031 13102110 20011302 02300111 11021020 30110013 12030121 00211300" },
    { T_OBSIDIAN, "", "00w00001 0w000000 w0000w00 0000wx00 000w000w 00w00000 1w000001 w00x00w0" },
    { T_NETHERRACK, "", "ffgffaff faffffgf ffaaffff gfffaffg ffffffaa affgffff faafffgf ffffafff" },
    { T_SOUL_SAND, "", "bbbbbbbb b0bbb00b b00bb0bb bbbbbbbb bbbabbbb bb000bbb b00000bb bbbabbab" },
    { T_GLOWSTONE, "", "cllkcklc lllkcklk kkkccckc cccllkcc klcllkck llkkkckl lkccccll cckllkcc" },
    { T_WATER, "", "rrrrrrrr 888rrrr8 rrrrrrrr rrrr88rr rrrrrrrr rrrrrrrr r8888rrr rrrrrrrr" },
    { T_LAVA, "", "jjkkjjgg jkllkjjg jjkkjjjj gjjjjgjj ggjjgggj jjjggkkj kkjjjkll lkjjjjkk" },
    /* rock */
    { T_COBBLE, "134", COBBLE }, { T_COBBLED_SHALE, "012", COBBLE },
    { T_MOSSY_COBBLE, "", "on14noop n1334oon 1on33n41 oopo1133 nnon1333 4314n1no 3331noop 133441on" },
    { T_SHALE, "", "11111199 99111111 11111111 11111111 19991111 11111100 11111111 91111119" },
    { T_POLISHED_SHALE, "012", POLISH }, { T_SHALE_BRICKS, "012", SBRICKS }, { T_SHALE_TILES, "", "32202110 22201110 22201110 00000000 21103220 11102220 11102220 00000000" }, { T_CHISELED_SHALE, "012", CARVED },
    { T_CRACKED_SHALE_BRICKS, "012", CRACKED },
    { T_CRACKED_SHALE_TILES, "", "32202010 20201100 02201110 00000000 21103200 10102022 01102220 00000000" },
    { T_GRANITE, "ihd", SPECKLE }, { T_POLISHED_GRANITE, "ihe", POLISH },
    { T_DIORITE, "245", SPECKLE }, { T_POLISHED_DIORITE, "345", POLISH },
    { T_ANDESITE, "", "33323333 32223343 33233333 33333223 43333332 33433333 32233323 22333333" }, { T_POLISHED_ANDESITE, "234", POLISH },
    { T_TUFF, "", "22m22322 22222222 2322m222 m2222223 22223222 22m22222 222222m2 23222222" },
    { T_POLISHED_TUFF, "m23", POLISH }, { T_TUFF_BRICKS, "m23", SBRICKS }, { T_CHISELED_TUFF, "m23", CARVED },
    { T_CHISELED_TUFF_BRICKS, "", "33333332 mmmmmmmm 32222223 3m3mm3m3 3m3mm3m3 32222223 mmmmmmmm 22222222" },
    { T_CALCITE, "", "55555545 55555455 55544555 44555555 55555555 55555544 55455455 54555555" },
    { T_STONE_BRICKS, "134", SBRICKS }, { T_CRACKED_STONE_BRICKS, "134", CRACKED }, { T_MOSSY_STONE_BRICKS, "134", MOSSY }, { T_CHISELED_STONE_BRICKS, "134", CARVED },
    { T_SLAB_SIDE, "", "44444443 43333332 43333332 32222222 44444443 43333332 43333332 32222222" },
    { T_SLAB_TOP, "", "44444443 43333332 43333332 43333332 43333332 43333332 43333332 32222222" },
    { T_BRICK, "4gh", BRICKS },
    { T_SANDSTONE_TOP, "", "eeeeeeed eeeeeeed eeeeeeed eeedeeed eeeeeeed eeeeeeed eeeeeeed dddddddd" },
    { T_SANDSTONE_SIDE, "", "eeeeeeee eeeeeeee dededded eeeeeeee eeeeeeee dddddddd eeeeeeee cdcddcdc" },
    { T_CUT_SANDSTONE, "", "eeeeeeee dddddddd eeeeeeed eeeeeeed dddddddd eeeeeeed eeeeeeed dddddddd" },
    { T_CHISELED_SANDSTONE, "", "eeeeeeee dddddddd eeeddeee eedeedee eedeedee eeeddeee dddddddd cccccccc" },
    { T_RED_SANDSTONE_TOP, "", "jjjjjjji jjjjjjji jjjjjjji jjjijjji jjjjjjji jjjjjjji jjjjjjji iiiiiiii" },
    { T_RED_SANDSTONE_SIDE, "", "jjjjjjjj jjjjjjjj ijijiiji jjjjjjjj jjjjjjjj iiiiiiii jjjjjjjj bibiibib" },
    { T_CUT_RED_SANDSTONE, "", "jjjjjjjj iiiiiiii jjjjjjji jjjjjjji iiiiiiii jjjjjjji jjjjjjji iiiiiiii" },
    { T_CHISELED_RED_SANDSTONE, "", "jjjjjjjj iiiiiiii jjjiijjj jjijjijj jjijjijj jjjiijjj iiiiiiii bbbbbbbb" },
    { T_BONE_SIDE, "", "de55e55d de5ee55d de55e55d de55e5ed de5de55d de55e55d dee5e55d de55ed5d" },
    { T_BONE_TOP, "", "dddddddd d555555d d5eeee5d d5edde5d d5edde5d d5eeee5d d555555d dddddddd" },
    { T_COAL_ORE, "002", ORE[0] }, { T_IRON_ORE, "ide", ORE[1] }, { T_GOLD_ORE, "jkl", ORE[2] }, { T_DIAMOND_ORE, "tuv", ORE[3] },
    { T_LAPIS_ORE, "qrs", ORE[4] }, { T_REDSTONE_ORE, "fgh", ORE[5] }, { T_COPPER_ORE, "tij", ORE[6] }, { T_EMERALD_ORE, "nop", ORE[7] },
    { T_NITRE_ORE, "345", ORE[8] },
    { T_SHALE_ORE, "003", ORE[0] }, { T_SHALE_ORE + 1, "ide", ORE[1] }, { T_SHALE_ORE + 2, "jkl", ORE[2] }, { T_SHALE_ORE + 3, "tuv", ORE[3] },
    { T_SHALE_ORE + 4, "qrs", ORE[4] }, { T_SHALE_ORE + 5, "fgh", ORE[5] }, { T_SHALE_ORE + 6, "tij", ORE[6] }, { T_SHALE_ORE + 7, "nop", ORE[7] },
    { T_SHALE_ORE + 8, "345", ORE[8] },
    { T_RUBY_ORE, "fgz", "_CCB____ _CBBA_C_ __BA_CBA ______A_ ___CCB__ C__CBBA_ BA__BA__ A_______" },   /* 1.9.8: ruby: round cut stones; tungsten: square lumps */
    { T_TUNGSTEN_ORE, "q24", "CCB_____ CBB_CCB_ AABBCBB_ __AA_BBA _____AA_ _CCB____ _CBB_CCB _AAA_ABB" },
    /* metal and gems */
    { T_IRON_BLOCK, "345", PLATES }, { T_GOLD_BLOCK, "jkll", SHINE }, { T_DIAMOND_BLOCK, "tuv5", FACETS }, { T_EMERALD_BLOCK, "nop5", FACETS },
    { T_LAPIS_BLOCK, "", "sssssssr srrrrkrq srkrrrrq srrrrrrq srrrkrrq skrrrrkq srrrrrrq rqqqqqqq" },
    { T_COPPER_BLOCK, "", "dddjdddj djjijjji djjijjji iiiiiiii dddjdddj djjijjji djjijjui iiiiiiii" },
    { T_COAL_BLOCK, "", "11111110 10000010 10030000 10000000 10000300 10300000 10000000 00000000" },
    { T_RAW_IRON_BLOCK, "ide", LUMPS }, { T_RAW_GOLD_BLOCK, "jkl", LUMPS }, { T_RAW_COPPER_BLOCK, "bij", LUMPS },
    { T_AMETHYST_BLOCK, "", "xxyxxwxx xyxxwxxy yxxwxxyx xxwxxyxx xwxxyxxw wxxyxxwx xxyxxwxx xyxxwxxy" },
    { T_BUDDING_AMETHYST, "", "xxyxxwxx xzzxwxxy yz5wxxyx xxwxxyxx xwxxyzzw wxxyxz5x xxyxxwxx xyxxwxxy" },
    { T_AMETHYST_CLUSTER, "", "........ ...z.... ...zy... .z.zy... .zyzyz.. .zyzyzx. .zyzxzx. .zyyxyx." },
    { T_AMETHYST_BUD, "", "........ ........ ........ ........ ........ ...z.... ...zy... ...yx..." },
    { T_AMETHYST_BUD + 1, "", "........ ........ ........ ........ ...z.... .z.zy... .zyzyz.. .yxyxy.." },
    { T_AMETHYST_BUD + 2, "", "........ ........ ........ ...z.... .z.zyz.. .zyzyzy. .zyzxzx. .yxyxyx." },
    /* woods: oak, birch, spruce, jungle, acacia, dark oak */
    { T_PLANKS, "bcd", PLANKS }, { T_BIRCH_PLANKS, "ce5", PLANKS }, { T_SPRUCE_PLANKS, "abc", PLANKS }, { T_JUNGLE_PLANKS, "bdh", PLANKS },
    { T_ACACIA_PLANKS, "fij", PLANKS }, { T_DARK_OAK_PLANKS, "0ab", PLANKS },
    { T_LOG_SIDE, "", "baabcaab baabcaab caabbaac caabbaab baaabaab baabcaab bbabcaab baabbaab" }, { T_SPRUCE_SIDE, "0ab", BARK }, { T_JUNGLE_SIDE, "", "cbccdbcc cbccdbcc dbcbccnc dbcbncbc ccbcdcbc nbccdbcc cbccnbcc cbccdbcc" },
    { T_ACACIA_SIDE, "123", BARK }, { T_DARK_OAK_SIDE, "", "101aa01a 101a101a a0110a01 a01a0a01 1a0110a0 1a01a010 101a1011 101aa01a" },
    { T_BIRCH_SIDE, "", "55545554 50054555 55545000 45555554 55500555 55545554 40055550 55545554" },
    { T_LOG_TOP, "bcd", RINGS }, { T_JUNGLE_LOG_TOP, "bdh", RINGS }, { T_ACACIA_LOG_TOP, "2ij", RINGS }, { T_DARK_OAK_LOG_TOP, "0ab", RINGS },
    { T_STRIPPED_OAK, "bcd", GRAIN }, { T_STRIPPED_BIRCH, "de5", GRAIN }, { T_STRIPPED_SPRUCE, "abc", GRAIN }, { T_STRIPPED_JUNGLE, "cdh", GRAIN },
    { T_STRIPPED_ACACIA, "fij", GRAIN }, { T_STRIPPED_DARK_OAK, "0ab", GRAIN },
    { T_STRIPPED_OAK_TOP, "", "dddddddd dccccccd dcddddcd dcdccdcd dcdccdcd dcddddcd dccccccd dddddddd" },
    { T_STRIPPED_BIRCH_TOP, "", "55555555 5eeeeee5 5e5555e5 5e5ee5e5 5e5ee5e5 5e5555e5 5eeeeee5 55555555" },
    { T_STRIPPED_SPRUCE_TOP, "", "cccccccc cbbbbbbc cbccccbc cbcbbcbc cbcbbcbc cbccccbc cbbbbbbc cccccccc" },
    { T_STRIPPED_JUNGLE_TOP, "", "hhhhhhhh hddddddh hdhhhhdh hdhddhdh hdhddhdh hdhhhhdh hddddddh hhhhhhhh" },
    { T_STRIPPED_ACACIA_TOP, "", "jjjjjjjj jiiiiiij jijjjjij jijiijij jijiijij jijjjjij jiiiiiij jjjjjjjj" },
    { T_STRIPPED_DARK_OAK_TOP, "", "bbbbbbbb baaaaaab babbbbab babaabab babaabab babbbbab baaaaaab bbbbbbbb" },
    { T_LEAVES, "345", LEAVES }, { T_BIRCH_LEAVES, "nop", LEAVES }, { T_SPRUCE_LEAVES, "1mn", LEAVES }, { T_JUNGLE_LEAVES, "mno", LEAVES },
    { T_ACACIA_LEAVES, "cop", LEAVES }, { T_DARK_OAK_LEAVES, "0mm", LEAVES },
    { T_OAK_SAPLING, "mno", SAPLING }, { T_BIRCH_SAPLING, "", "..po.... .pooo... poooon.. ooooon.. .oonn... ...5.... ...5.... ...4...." },
    { T_SPRUCE_SAPLING, "", "...n.... ...n.... ..nnm... ..nmm... .nnmmm.. .nmmmm.. ...b.... ...a...." },
    { T_JUNGLE_SAPLING, "", ".no.on.. n.noo.n. ..onno.. .o.n.o.. ...b.... ...b.... ..cb.... ...a...." },
    { T_ACACIA_SAPLING, "", "........ .ppoopo. poooooon ..b..b.. ..b.b... ...b.... ...b.... ...a...." },
    { T_DARK_OAK_SAPLING, "0mn", "..CB.... .CBBB... CBBBBA.. BBBBBA.. BBBAAA.. .AAb.... ...a.... ...a...." },
    { T_DOOR_LOW, "bcd", DOOR_B }, { T_DOOR_TOP, "bcd", DOOR_T }, { T_BIRCH_DOOR_LOW, "de5", DOOR_B }, { T_BIRCH_DOOR_TOP, "de5", DOOR_T },
    { T_SPRUCE_DOOR_LOW, "abc", DOOR_B }, { T_SPRUCE_DOOR_TOP, "abc", DOOR_T }, { T_JUNGLE_DOOR_LOW, "bdh", DOOR_B }, { T_JUNGLE_DOOR_TOP, "bdh", DOOR_T },
    { T_ACACIA_DOOR_LOW, "fij", DOOR_B }, { T_ACACIA_DOOR_TOP, "fij", DOOR_T }, { T_DARK_OAK_DOOR_LOW, "0ab", DOOR_B }, { T_DARK_OAK_DOOR_TOP, "0ab", DOOR_T },
    { T_IRON_DOOR_LOW, "", "54444410 43333332 43544534 43444434 43444434 43544534 43444434 22222222" },
    { T_IRON_DOOR_TOP, "", "54444443 43333332 43..3..4 43..3..4 43444444 43544544 43444444 42222222" },
    { T_TRAPDOOR, "bcd", HATCH }, { T_BIRCH_TRAPDOOR, "de5", HATCH }, { T_SPRUCE_TRAPDOOR, "abc", HATCH }, { T_JUNGLE_TRAPDOOR, "bdh", HATCH },
    { T_ACACIA_TRAPDOOR, "fij", HATCH }, { T_DARK_OAK_TRAPDOOR, "0ab", HATCH },
    { T_SIGN, "bcd", BOARD }, { T_BIRCH_SIGN, "de5", BOARD }, { T_SPRUCE_SIGN, "abc", BOARD }, { T_JUNGLE_SIGN, "bdh", BOARD },
    { T_ACACIA_SIGN, "fij", BOARD }, { T_DARK_OAK_SIGN, "0ab", BOARD },
    /* things built */
    { T_GLASS, "", "5vvvvvvs v.....5s v....5.s v...5..s v......s v.5....s v5.....s ssssssss" },
    { T_TINTED_GLASS, "", "xwwwwwww w1.1.1.0 w.1.1.10 w1.1.1.0 w.1.1.10 w1.1.1.0 w.1.1.10 w0000000" },
    { T_LAMP, "", "ccccccca cllkllka clllllla ckllllka ckllllka clllllla cllkllka aaaaaaaa" },
    { T_TABLE_TOP, "", "bbbbbbba bddcddca bddcddca bccbccba bddcddca bddcddca bccbccba aaaaaaaa" },
    { T_TABLE_SIDE, "", "dcdcdcdc aaaaaaaa c5bccc3c c54cc333 c544ccbc cc5bccbc cccbccbc bbbbbbbb" },
    { T_FURNACE_FRONT, "", "44444443 43222232 43333332 43444432 41000012 41000012 41010112 32222222" },
    { T_FURNACE_LIT, "", "44444443 43222232 43333332 43444432 41gjjg12 41jkkj12 41klll12 32222222" },
    { T_FURNACE_SIDE, "", "44444443 43333332 43333332 43323332 43333332 43332332 42222222 32222222" },
    { T_FURNACE_TOP, "", "44444443 43333332 43222232 43233232 43233232 43222232 43333332 32222222" },
    { T_CHEST_FRONT, "", "cccccccb cddddddb aaa54aaa cdd42ddb cddddddb cccccccb cddddddb bbbbbbbb" },
    { T_CHEST_SIDE, "", "cccccccb cddddddb aaaaaaaa cddddddb cddddddb cccccccb cddddddb bbbbbbbb" },
    { T_CHEST_TOP, "", "cccccccb cddddddb cddddddb cccccccb cddddddb cddddddb cddddddb bbbbbbbb" },
    { T_BOOKSHELF, "", "cccccccc grkgnrgx grknnrgx bbbbbbbb nxgrrkgn nxgrgkgn nxgrgkgn bbbbbbbb" },
    { T_LADDER, "", ".c....c. .cddddc. .cbbbbc. .c....c. .c....c. .cddddc. .cbbbbc. .c....c." },
    { T_SPAWNER, "", "21221221 1.1..1.1 2122122. 1.1..1.1 1.1..1.1 21221221 1.1..1.1 11111111" },
    { T_SPONGE, "", "kklkkkkl kjjkkjjk ljjkkjjk kkkkkkkk kkjjkkkk lkjjkljj kkkkkkjj kljkkkkk" },
    { T_COBWEB, "", "4..4..4. .4.4.4.. ..444... 4445444. ..444... .4.4.4.. 4..4..4. ...4...." },
    { T_WOOL, "4e5", WOOL }, { T_DYED_WOOL, "ijk", WOOL }, { T_DYED_WOOL + 1, "xyz", WOOL }, { T_DYED_WOOL + 2, "rsv", WOOL }, { T_DYED_WOOL + 3, "jkl", WOOL },
    { T_DYED_WOOL + 4, "nop", WOOL }, { T_DYED_WOOL + 5, "hz5", WOOL }, { T_DYED_WOOL + 6, "012", WOOL }, { T_DYED_WOOL + 7, "234", WOOL },
    { T_DYED_WOOL + 8, "qtu", WOOL }, { T_DYED_WOOL + 9, "wxy", WOOL }, { T_DYED_WOOL + 10, "qrs", WOOL }, { T_DYED_WOOL + 11, "abc", WOOL },
    { T_DYED_WOOL + 12, "mno", WOOL }, { T_DYED_WOOL + 13, "fgh", WOOL }, { T_DYED_WOOL + 14, "001", WOOL },
    { T_TERRACOTTA, "bi", CLAYS }, { T_DYED_TERRACOTTA, "e4", CLAYS }, { T_DYED_TERRACOTTA + 1, "ij", CLAYS }, { T_DYED_TERRACOTTA + 2, "xh", CLAYS },
    { T_DYED_TERRACOTTA + 3, "x3", CLAYS }, { T_DYED_TERRACOTTA + 4, "ck", CLAYS }, { T_DYED_TERRACOTTA + 5, "bo", CLAYS }, { T_DYED_TERRACOTTA + 6, "ih", CLAYS },
    { T_DYED_TERRACOTTA + 7, "9a", CLAYS }, { T_DYED_TERRACOTTA + 8, "b3", CLAYS }, { T_DYED_TERRACOTTA + 9, "2t", CLAYS }, { T_DYED_TERRACOTTA + 10, "fx", CLAYS },
    { T_DYED_TERRACOTTA + 11, "aq", CLAYS }, { T_DYED_TERRACOTTA + 12, "ab", CLAYS }, { T_DYED_TERRACOTTA + 13, "bn", CLAYS }, { T_DYED_TERRACOTTA + 14, "bg", CLAYS },
    { T_DYED_TERRACOTTA + 15, "a0", CLAYS },
    { T_BED_FOOT, "", "55555555 ghgghggg gggggggg gggghggh ghgggggg gggggggg gggghggh ffffffff" },
    { T_BED_HEAD, "", "gghgggff gggggggf ffffffff 55555555 54444445 54555545 54444445 cccccccc" },
    { T_BED_SIDE, "", "gggggggg gggggggg gggggggg hhhhhhhh ghgggghg ffffffff dddddddd bb....bb" },
    { T_CAKE_TOP, "", "55555554 5g555554 55555g54 55555554 55g55554 555555g4 55555554 44444444" },
    { T_CAKE_SIDE, "", "55555555 55555555 55555555 55555555 55555555 d5d55d55 cdcddcdd bbbbbbbb" },
    { T_CAKE_INNER, "", "55555555 55555555 55555555 55555555 55555555 eeeeeeee gggggggg edeeedee" },
    { T_TNT_SIDE, "", "ggfgggfg hgfhggfh 55555555 55000055 55500555 55500555 55555555 gffggffg" },
    { T_TNT_TOP, "", "gggggggg geeggeeg geeggeeg ggg11ggg ggg11ggg geeggeeg geeggeeg gggggggg" },
    { T_TNT_BOTTOM, "", "ffffffff f33ff33f f33ff33f ffffffff ffffffff f33ff33f f33ff33f ffffffff" },
    { T_NOTE_BLOCK, "", "cccccccb cbbbbbba cb0b0b0a cbb0b0ba cb0b0b0a cbb0b0ba cbbbbbba baaaaaaa" },
    { T_JUKEBOX_TOP, "", "cccccccb cbbbbbba cbbbbbba c000000a cddddd1a cbbbbbba cbbbbbba baaaaaaa" },
    { T_JUKEBOX_SIDE, "", "cccccccb caaaaaaa caabbaba cabaabaa caabbaba cabaabaa caaaaaaa baaaaaaa" },
    { T_DISPENSER_FRONT, "", "44444443 43333332 43222332 43200432 43200432 43344432 43333332 32222222" },
    { T_PISTON_SIDE, "", "ddddcddd cccccccc 11111111 34413444 33313333 11113331 44331144 13334433" },
    { T_PISTON_BACK, "", "11111111 13443341 14333331 13344131 13342231 14331141 13344331 11111111" },
    { T_PISTON_FACE, "", "dddddddc dccccccb dccbbccb dcbddbcb dcbddbcb dccbbccb dccccccb cbbbbbbb" },
    { T_STICKY_FACE, "", "dddddddc dppppppb dpoooonb dpoppoob dpoopnnb dpoooonb dnonnnnb cbbbbbbb" },
    { T_PISTON_INNER, "", "11111111 12222221 12111121 121cc121 121cb121 12111121 12222221 11111111" },
    { T_STONECUTTER_TOP, "", "44444443 43333332 43333332 11111111 45454545 43333332 43333332 32222222" },
    { T_STONECUTTER_SIDE, "", "11111111 11454511 14555541 44444443 43333332 43333332 43333332 32222222" },
    { T_IRON_BARS, "", "4..4..4. 4..4..4. 44444444 4..4..4. 4..4..4. 4..4..4. 33333333 4..4..4." },
    { T_PORTAL, "", "xxywxxxx xywxxwyx ywxxwyxx wxxxyxxw xxwyxxwy xwyxxwyx xyxxwxxx yxxxxywx" },
    { T_CAMPFIRE_TOP, "", "abbaabba bjkjjkjb bkllllkb ajlggkja ajkgglja bkllllkb bjkjjkjb abbaabba" },
    { T_CAMPFIRE_OUT_TOP, "", "abbaabba b100001b b011110b a010010a a010010a b011110b b100001b abbaabba" },
    { T_CAMPFIRE_SIDE, "", "00000000 00000000 00000000 00000000 00000000 cbccbccb caccabca baabbaab" },
    { T_GRAVE, "", "44444443 43333332 43311332 43111132 43311332 43311332 43333332 32222222" },
    { T_GRAVE_TOP, "", "4o444443 oo333332 43333332 43333332 43333no2 4333nno2 433333n2 32222222" },
    { T_PAINTING_BACK, "", "bbbbbbba bccccccb bccccccb bcccbccb bccccccb bcbccccb bccccccb abbbbbbb" },
    { T_PAINTING, "", "hhhhhhhh hhjjjjhh hjjkkjjh jjkllkjj jkllllkj rrsllsrr rsrrrrsr srrssrrs" },
    { T_PAINTING + 1, "", "ssssssss ss55ssss s5555sss ssssssss ssssspps sppppppp pooooooo oonooono" },
    { T_PAINTING + 2, "", "gg1rr1kk gg1rr1kk 11111111 55155155 55155155 11111111 kk1gg1rr kk1gg1rr" },
    { T_PAINTING + 3, "", "qqqqqqql qlqnnqqq qqnnnnqq qnnonnnq qqnnnnlq qqqbbqqq qqqbbqqq mmmmmmmm" },
    /* Spark things and rails */
    { T_TORCH, "", "........ ........ ...lk... ...kj... ...dc... ...dc... ...cb... ...cb..." },
    { T_RTORCH_ON, "", "........ ........ ...hg... ...gg... ...dc... ...dc... ...cb... ...cb..." },
    { T_RTORCH_OFF, "", "........ ........ ...ff... ...fa... ...dc... ...dc... ...cb... ...cb..." },
    { T_WIRE_OFF, "", "aaaffaaa aaaffaaa aaaffaaa ffffffff ffffffff aaaffaaa aaaffaaa aaaffaaa" },
    { T_WIRE_J_OFF, "", "aaaaaaaa aaaaaaaa aaaaaaaa aaaffaaa aaaffaaa aaaaaaaa aaaaaaaa aaaaaaaa" },
    { T_WIRE_ON, "", "fffggfff fffggfff fffggfff gghhhhgg gghhhhgg fffggfff fffggfff fffggfff" },
    { T_WIRE_J_ON, "", "ffffffff ffffffff ffffffff fffhhfff fffhhfff ffffffff ffffffff ffffffff" },
    { T_LEVER, "", "333dc333 333dc332 323dc333 333cb333 333cb333 332cb233 333cb333 333cb333" },
    { T_LEVER_ON, "", "333hg333 333gg332 323dc333 333cb333 333cb333 332cb233 333cb333 333cb333" },
    { T_REPEATER, "", "44444443 433ff332 433ff332 433ff332 433ff332 4ffffff2 43ffff32 322ff222" },
    { T_REPEATER + 4, "", "44444443 433gg332 433gg332 433gg332 433gg332 4ghhhhg2 43ghhg32 322gg222" },
    { T_RAIL, "", "24122122 bccccccb 24212222 24222122 24222221 bccccccb 14222222 24212222" },
    { T_RAIL_CORNER, "", "22122122 12224422 2224bbc2 214bc122 24bc2222 24c2222c 14b22cc2 24c122b2" },
    { T_POWERED_RAIL, "", "2k1ff1j2 bkbffbjb 2k2ff2j2 2k2ff1j2 2k2ff2j1 bkbffbjb 1k2ff2j2 2k2ff2j2" },
    { T_POWERED_RAIL_ON, "", "2k1hg1j2 bkbhgbjb 2k2hg2j2 2k2hg1j2 2k2hg2j1 bkbhgbjb 1k2hg2j2 2k2hg2j2" },
    { T_DETECTOR_RAIL, "", "24122122 bccccccb 24233222 243ff322 243ff321 24133222 bccccccb 24212222" },
    { T_DETECTOR_RAIL_ON, "", "24122122 bccccccb 24233222 243hg322 243gg321 24133222 bccccccb 24212222" },
    /* plants */
    { T_CACTUS_SIDE, "", "monoonom monlonom monoolom molonoom monoonom monolnom moloonom monoonom" },
    { T_CACTUS_TOP, "", "mmmmmmmm molooolm moooooom moopoolm mlopooom moooooom mlooloom mmmmmmmm" },
    { T_CACTUS_FLOWER, "", "........ ........ ........ ........ ..z.z... .zyzyz.. ..yky... .nyyyn.." },
    { T_TALL_GRASS, "", "........ ......5. .5..5.5. .5.45.4. 54.4545. 45.4444. 4454434. 34434343" },
    { T_FERN, "", "...5.... ..555... .5.5.5.. 55454555 .545455. 5.545.5. .55455.. ...3...." },
    { T_TALL_LOW + 8, "", ".5..5.5. .5.45.4. 54.4545. 45.4454. 4454454. 4454444. 3444434. 34434343" },
    { T_TALL_LOW + 9, "", "........ ....5... .5..5... .5..5.5. .54.5.5. .54.545. 54.4545. 45.4454." },
    { T_TALL_LOW + 10, "", "55454555 .545455. 5.545.5. 55454555 .545455. ..545... ...4.... ...3...." },
    { T_TALL_LOW + 11, "", "........ ...5.... ..555... ...5.... .55455.. ..545... 5.545.5. .545455." },
    { T_DEAD_BUSH, "", "........ .c....c. ..c..c.. c.b.b... .bcbb.c. ..bbbc.. ...bb... ...b...." },
    { T_SHORT_DRY_GRASS, "", "........ ........ ........ ........ .....d.. .d..d.d. .d.cd.c. .cdcc.c." },
    { T_TALL_DRY_GRASS, "", "......e. .e...ed. .d.e.dd. .ded.dc. .dcd.cc. .ccd.cc. ..ccccc. ..cbcbc." },
    { T_DANDELION, "", "........ ........ ..kl.... .klkk... ..kj.... ...n.... .o.n.... ..on...." },
    { T_ROSE, "", "........ ........ ..gh.... .gggh... ..fg.... ...n.... .n.no... ..nn...." },
    { T_POPPY, "", "........ ..ggg... .ggggg.. .gg0gg.. .fgggf.. ...n.... ...no... ..on...." },
    { T_BLUE_ORCHID, "", "........ .s...... ssv..s.. .s..ssv. ..n..s.. ..n.n... .onn.... ..n.o..." },
    { T_ALLIUM, "", "..yz.... .yyyz... .xyyy... ..xx.... ...o.... ...n.... ...n.... ..on...." },
    { T_AZURE_BLUET, "", "........ ........ .5...5.. 5k5.5k5. .5.5.5.. ..5k5... .n.5.n.. ..nn.n.." },
    { T_RED_TULIP, "fgh", TULIP }, { T_ORANGE_TULIP, "ijk", TULIP }, { T_WHITE_TULIP, "455", TULIP }, { T_PINK_TULIP, "yz5", TULIP },
    { T_OXEYE_DAISY, "k54", FACE_FL }, { T_CORNFLOWER, "qrs", FACE_FL },
    { T_LILY_OF_THE_VALLEY, "", "..ooo... .5...o.. .5.5.o.. ...5.on. ..n..on. ..nn.on. ...nnno. ...nnn.." },
    { T_TALL_LOW, "", "...n.... ...n.... .oon.... ..on.oo. ...noo.. ...n.... ...n.... ...m...." },
    { T_TALL_LOW + 1, "", "..k.k... .kkkkk.. kkaaakk. .kababk. kkaaakk. .kkkkk.. ..kkk... ...n...." },
    { T_TALL_LOW + 2, "", ".non.on. nnonnonn onnnonno nonmnnon .nnnmnn. onnmnno. .nmnnn.. ..mm.m.." },
    { T_TALL_LOW + 3, "", "...z.... ..zyz... ..yyy... .zyyxy.. .yyxyyz. nyxynyx. nnynnno. .onnonn." },
    { T_TALL_LOW + 4, "", ".nogon.. nnnnnngn gnnonnnn nonmnnon .nnnmnn. onnmngn. .nmnnn.. ..mm.m.." },
    { T_TALL_LOW + 5, "", "........ ...g.... ..nggn.. .gnfnog. gggnnnn. nfnognno nnngggnn .onnfnn." },
    { T_TALL_LOW + 6, "", ".non.on. nnonnonn onznonno nonmnzon .nnnmnn. onnmnno. .nmnnn.. ..mm.m.." },
    { T_TALL_LOW + 7, "", "........ ..zzz... .z5zzz.. .zzyzz.. .yzzzyn. nnyynnzz .nonnzyz onnnonzn" },
    { T_LEAF_LITTER, "", "........ .j...... jic..... .ij..... ........ ........ ........ ........" },
    { T_LEAF_LITTER + 1, "", "........ .j...... jic..... .ij..... ........ .....i.. ....cji. ......j." },
    { T_LEAF_LITTER + 2, "", "........ .j...i.. jic.ijj. .ij...c. ........ .....i.. ....cji. ......j." },
    { T_LEAF_LITTER + 3, "", "........ .j...i.. jic.ijj. .ij...c. ..i..... .jji.i.. ..c.cji. ......j." },
    { T_WILDFLOWERS, "", "........ .k...... klk..... .k...... o....... ........ ........ ........" },
    { T_WILDFLOWERS + 1, "", "........ .k...... klk..... .k...... o....... .....l.. ....lkl. .....lo." },
    { T_WILDFLOWERS + 2, "", ".....5.. .k..5k5. klk..5.. .k.o.... o....... .....l.. ....lkl. .....lo." },
    { T_WILDFLOWERS + 3, "", ".....5.. .k..5k5. klk..5.. .k.o.... o.k..... .kjk.l.. ..k.lkl. .o...lo." },
    { T_BUSH, "", "........ ..onno.. .nonnnn. nnnnonno onnmnnnn nnonnmnn .nnmnnn. ..mmmm.." },
    { T_FIREFLY_BUSH, "", "..l..... .....l.. .mnmn... mnmmnmn. nmlmmnmm mmnmmlmm .mmnmmm. ..mmmm.." },
    { T_BERRY_BUSH, "", "........ ........ ........ ........ ..o..o.. .onno... ..nnno.. ...n...." },
    { T_BERRY_BUSH + 1, "", "........ ........ ..o.o... .onnono. onnnnnn. .nnmnno. nnmnnnn. ..nmmn.." },
    { T_BERRY_BUSH + 2, "", "........ .o.no... onnnnoo. nnhnnnno onnmnhnn nnmnnnn. .nnhmnn. ..nmmn.." },
    { T_BERRY_BUSH + 3, "", "........ .o.no... ognnggo. nggnnnno onnmngnn ngmnnggn .ggnmnn. ..nmmn.." },
    { T_BAMBOO, "", "poopoooo pooooooo popppooo pooooooo nnnnnnnn pooopooo pooooooo pooooooo" },
    { T_SUGAR_CANE, "", "p..po.p. po.po.po .o.no.po po.po.no poopo.po no.po.po po.no.po po.po.po" },
    { T_BROWN_MUSHROOM, "", "........ ........ ........ ..dcc... .dcccb.. .bbbbb.. ...4.... ...4...." },
    { T_RED_MUSHROOM, "", "........ ........ ........ ..g5g... .5ggg5.. .fffff.. ...5.... ...4...." },
    { T_BROWN_CAP, "", "ccccccdc cdcccccc ccccbccc cccccccc ccdccccd bccccccc ccccdccc cccbcccc" },
    { T_RED_CAP, "", "gg55gggg g5555ggg g5555ggf gg55gggg ggggg55g fgggg55g gg5ggggg gggggfgg" },
    { T_MUSH_STEM, "", "5e55e545 5e55e545 5e54e555 5455e555 55555e55 5e555e45 5e54e545 5e55e545" },
    { T_MUSH_PORES, "", "dededede eeeeeeee edededed eeeeeeee dededede eeeeeeee edededed eeeeeeee" },
    { T_PUMPKIN_SIDE, "", "ijjijjij jkjjkjjk jkjikjik jkjikjik jkjikjik jkjikjik jjjijjij ijiiijii" },
    { T_PUMPKIN_TOP, "", "ijjijjij jjjijjjj jjijjijj ijjnmjii jjimnjjj jjijjijj jjjijjjj ijjijjij" },
    { T_JACK_FACE, "", "ijjijjij jljjjjlj jlljjllj jjjiijjj jljjjjlj jllllllj jjlljllj ijiiijii" },
    { T_VINE, "", "n.on..n. no.n.on. nn.m.nno .n.no.n. on..n..n .n.on.o. ...n..n. ...o...." },
    { T_LILY_PAD, "", "..nnnn.. .noooon. noopnoo. noonn... nopooon. noooopn. .noooon. ..nnnn.." },
    { T_COCOA, "", "noonoonn oonnoono onnooono noonooon oonoonoo onoonnoo nooonoon oonnoonn" },
    { T_COCOA + 1, "", "cdccbccc dccbcdcc ccbcccdc cccccbcc ccdcbccc cdccccbc dccbcccc ccbccdcc" },
    { T_COCOA + 2, "", "iijiibii ijiibiii jiiiiiib iiibiiji iibiijii iiiiijib biijiiii iiijiibi" },
    { T_WHEAT, "", "........ ........ ........ ........ ........ ........ .o...o.. .o.o.o.o" },
    { T_WHEAT + 1, "", "........ ........ ........ ........ ........ .o...o.. .o.o.o.o .n.o.n.o" },
    { T_WHEAT + 2, "", "........ ........ ........ ........ .o...o.. .o.o.o.o .n.o.n.o .n.n.n.n" },
    { T_WHEAT + 3, "", "........ ........ ........ .o...o.. .o.o.o.o .n.o.n.o .non.non .n.n.n.n" },
    { T_WHEAT + 4, "", "........ ........ .o...o.. .o.o.o.o .o.o.o.o .noo.noo .non.non .n.n.n.n" },
    { T_WHEAT + 5, "", "........ .p...p.. .p.p.p.p .o.p.o.p .o.o.o.o .ooo.ooo .n.o.n.o .n.n.n.n" },
    { T_WHEAT + 6, "", ".p...p.. .k.p.k.p .p.k.p.k .p.p.p.p .o.p.o.p .oop.oop .n.o.n.o .n.n.n.n" },
    { T_WHEAT + 7, "", ".k...k.. .d.k.d.k .kld.kld .dck.dck .k.d.k.d .d.k.d.k .d.d.d.d .c.d.c.d" },
    { T_FIRE, "", "...g.... .g.gg..g .ggjg.gg ggjjgggj gjkjjgjj gjkkjjkj jkllkkkj jllllllj" },
    /* items: tools */
#define ITEM(i) PIC_ITEM + I_##i - I_STICK
    /* 1.9.8: each material its own shape: wood blunt, copper round, iron slim, tungsten square, diamond jagged */
    { ITEM(WOOD_PICK), "bcd", "........ .CCBB... .BBBeB.. ....cBB. ...c.BA. ..c..AA. .c...... b......." },
    { ITEM(WOOD_SAW), "bcd", "........ .....CB. ....CBBA ...CBBA. ..CBBA.. .cBA.A.. c.c..... .cc....." },
    { ITEM(WOOD_SHOVEL), "bcd", "........ .....CB. ....CBBA ....BBBA ...cAAA. ..c..... .c...... c......." },
    { ITEM(WOOD_SWORD), "bcd", "........ .....CC. ....CBB. b..CBBA. .bCBBA.. ..bBA... .c.b.... c......." },
    { ITEM(COPPER_PICK), "aij", ".CCB.... .BBBBB.. ...ACBB. ...c.BB. ..c..ABB .c....BB c.....A. b......." },
    { ITEM(COPPER_SAW), "aij", "....CCB. ...CCBBA ..CCBBA. ..CBBAA. .cBBA... c.cA.... c.c..... .c......" },
    { ITEM(COPPER_SHOVEL), "aij", "....CC.. ...CCBB. ...CBBBA ....BBBA ...c.AA. ..c..... .c...... c......." },
    { ITEM(COPPER_SWORD), "aij", ".....CC. ....CCBB ...CCBBA b..CBBA. .bCBA... ..bA.... .c.b.... c......." },
    { ITEM(IRON_PICK), "345", "..CCBB.. .C...cB. C...c.cB ...c...B ..c....B .c....A. c....... b......." },
    { ITEM(IRON_SAW), "345", ".......C .....CCB ....CBBA ...CBBA. ..CBBA.. .cBA.A.. c.c..... .cc....." },
    { ITEM(IRON_SHOVEL), "345", ".......C ....CCCB ...CCBBA ...CBBBA ...cBBA. ..c.A... .c...... c......." },
    { ITEM(IRON_SWORD), "345", "......CC .....CBC ....CBA. b..CBA.. .bCBA... ..bA.... .c.b.... c......." },
    { ITEM(TUNGSTEN_PICK), "q24", ".CCB.... CBBBBB.. .AAcBBA. ...c.BB. ..c..BBA .c..CBBA c...ABBA b....AA." },
    { ITEM(TUNGSTEN_SAW), "q24", "....CCCB ...CBBAA ..CBBAA. .bBBA.A. cccAA... c.cA.... ccc..... ........" },
    { ITEM(TUNGSTEN_SHOVEL), "q24", "....CCCB ...CCBBA ...CBBBA ...BBBAA ...cAAA. ..c..... .c...... c......." },
    { ITEM(TUNGSTEN_SWORD), "q24", ".....CCB ....CBBA ...CBBA. CBCBBA.. .BBBA... ..AB.... .c.AB... c......." },
    { ITEM(DIAMOND_PICK), "tuv", "C.C.C... .CBCBB.. ..A.cBC. ...c.BB. ..c..ABC .c....B. c.....CB b......." },
    { ITEM(DIAMOND_SAW), "tuv", ".....C.C ....CCCB ..C.CBBA ..CCBBA. .cCBBA.. c.cA.A.. ccc..... ........" },
    { ITEM(DIAMOND_SHOVEL), "tuv", "....C.CC ...CBCCB ....CBB. ...CBBBA ...cBA.. ..c.A... .c...... c......." },
    { ITEM(DIAMOND_SWORD), "tuv", "......CC ....C.CB ....CCB. C..CBBA. .CCBA... ..BA.B.. .c.A.... c......." },
    /* armor: one plain shape in three tones, with a mark or two of its material */
#define ARMOUR(w, r, h, c, l, b) { ITEM(w##_HELMET), r, h }, { ITEM(w##_CHEST), r, c }, { ITEM(w##_LEGS), r, l }, { ITEM(w##_BOOTS), r, b }
    ARMOUR(LEATHER, "abc", "........ ..CCBB.. ..CBBB.. .eeeeee. BBBBBBBA .AAAAAA. ........ ........", "CB.CB.CB CCBABBBB CBBABBBA CBBABBBA .CBdBBA. .CBABBA. .CBdBBA. .CBABBA.", ".eeeeee. .CBBBBA. .CB..BA. .CB..BA. .CB..BA. .CB..BA. .CB..BA. .BA..AA.", "........ ........ .ee.ee.. .CB.CB.. .CB.CB.. CBB.BBB. CBBABBBA AAA.AAA."),
    ARMOUR(WOOD, "7cd", "........ .CACBAB. .CACBAB. .CACBAB. .eeeeee. .CA..AB. .CA..AB. ........", "CB....CB CCACBABB CBACBABB AeeeeeeA .CACBAB. .CACBAB. .eeeeee. .CACBAB.", ".eeeeee. .CACBAB. .CA..AB. .CA..AB. .ee..ee. .CA..AB. .CA..AB. .CA..AB.", "........ ........ .CB.CB.. .ee.ee.. .CB.CB.. CBB.BBB. CBBABBBA AAA.AAA."),
    ARMOUR(COPPER, "aij", "........ ..CCCB.. .CCBBBB. CCBBBBBA CBBBBBBA CBA..CBA .B....A. ........", CHEST, LEGS, BOOTS),
    ARMOUR(IRON, "345", HELMET, CHEST, LEGS, BOOTS),
    ARMOUR(TUNGSTEN, "q23", "........ .CCCCCB. .CBBBBA. .CBBBBA. AAAAAAAA .CB..BA. .CB..BA. ........", "CCB..CBA CBBCCBBA CBBBBBBA ABBBBBAA .CBBBBA. .CBBBBA. .CBBBBA. .AAAAAA.", ".CCCCCB. .CBBBBA. .AAAAAA. .CB..BA. .CB..BA. .CB..BA. .CB..BA. .AA..AA.", "........ ........ .CB.CB.. .CB.CB.. .BB.BB.. CBB.BBB. CBBABBBA AAAAAAAA"),
    ARMOUR(DIAMOND, "tuv", "C..CC..B CB.CB.BB CCBBBBBA CBBBBBBA CBBBBBBA CBA..CBA CB....BA ........", CHEST, LEGS, BOOTS),
    { ITEM(GOLD_CROWN), "jkl", "........ C..CC..C CB.CB.CB CCBCBCBB CBBgBBBA CBBBBBBA AAAAAAAA ........" }, { ITEM(FLARE), "fgh", "....l.k. .....5l. ....jl.. ...CB... ..CBA... .eee.... CBA..... BA......" },
    { ITEM(ECTOPLASM), "rsv", "........ ...C.... ..CCB... .CCBBB.. .C5BBBA. .CBBBBA. ..BBAA.. ........" },
    { ITEM(FISHING_ROD), "", "......d4 .....d.4 ....d..4 ...d...4 ..c....4 .c....24 b.....2. a......." },
    { ITEM(FLINT_STEEL), "", ".444.... 4...3... 4....... 3...22.. .33.212. ...2122. ...2221. ....11.." },
    { ITEM(SHEARS), "", "5.....5. .5...54. .45.54.. ..454... ..g4g... .g...g.. g.g.g.g. .g...g.." },
    { ITEM(BOW), "", "b5...... c.5..... c..5.... cd..5... cc...5.. .cd...5. .cccd..5 ...ccccd" },
    { ITEM(ARROW), "", ".....444 ......43 .....d.4 ....c... ...d.... 4.c..... 45...... .44....." },
    { ITEM(SPYGLASS), "", ".....yy. ....jxy. ...jji.. ..jji... .kji.... .jib.... ibb..... ........" },
    { ITEM(COMPASS), "", "..4433.. .455553. 455gg552 45gg5552 455rr552 4555rr52 .355552. ..2222.." },
    { ITEM(CLOCK), "", "..kkkj.. .kllllj. kl1lsslj kl11lllj k5qqqqqj kqqqq5qj .jqqqqj. ..jjjj.." },
    { ITEM(MAP), "", "eeeeeeed eoossssd eoopssrd eooosskd eboossss ebboorsd eobbossd dddddddd" },
    { ITEM(SADDLE), "", "........ .cccccc. cbbbbbbb ccbbbbcb .ab..ab. .ab..ab. .44..44. ........" },
    /* what comes out of the ground */
    { ITEM(COAL), "012", LUMP }, { ITEM(CHARCOAL), "0ab", LUMP }, { ITEM(RAW_IRON), "ide", LUMP }, { ITEM(RAW_GOLD), "jkl", LUMP },
    { ITEM(RAW_COPPER), "tij", LUMP }, { ITEM(NITRE), "345", LUMP }, { ITEM(RAW_TUNGSTEN), "q24", LUMP },
    { ITEM(FLINT), "", "........ ....21.. ...2211. ..22110. ..21110. .221100. .21100.. ..000..." },
    { ITEM(IRON_INGOT), "3455", INGOT }, { ITEM(GOLD_INGOT), "jkl5", INGOT }, { ITEM(COPPER_INGOT), "ijde", INGOT }, { ITEM(BRICK), "fghh", INGOT },
    { ITEM(DIAMOND), "tuv5", GEM }, { ITEM(RUBY), "fgz5", GEM }, { ITEM(TUNGSTEN_INGOT), "q245", INGOT },
    { ITEM(EMERALD), "", "...pp... ..p5po.. ..ppoo.. ..pooo.. ..pooo.. ..oonn.. ...nn... ........" },
    { ITEM(AMETHYST_SHARD), "", "......z. .....zy. ....zyx. ...5yx.. ..zyx... .zyx.... .yx..... ........" },
    { ITEM(LAPIS), "", "........ ..ss.... .srrr... srkrrr.. srrrrrq. .rrrkqq. ..rqqq.. ........" },
    { ITEM(GOLD_NUGGET), "", "........ ........ ...lk... ..lkkk.. ..kkkj.. ...jj... ........ ........" },
    { ITEM(REDSTONE), "fgh", POWDER }, { ITEM(GLOWSTONE_DUST), "ckl", POWDER }, { ITEM(SUGAR), "455", POWDER },
    { ITEM(BONE_MEAL), "", "........ ........ ........ ...5.... ..5e5... .55e5e.. 5e55555e .deeede." },
    { ITEM(CLAY_BALL), "", "........ ..444... .444443. .444433. .444333. ..3333.. ........ ........" },
    { ITEM(SNOWBALL), "", "........ ..555... .55555v. .5555vv. .555vvs. ..vvss.. ........ ........" },
    { ITEM(SLIMEBALL), "", "........ ..ppp... .p5pooo. .ppoooo. .pooonn. ..onnn.. ........ ........" },
    /* dyes: a pot of each colour; the ones from plants, a squeezed blob */
#define DYE(i, r) { ITEM(i), r, POWDER }
    DYE(PURPLE_DYE, "wxy"), DYE(CYAN_DYE, "qtu"), DYE(LIGHT_GRAY_DYE, "234"), DYE(GRAY_DYE, "013"), DYE(PINK_DYE, "hz5"), DYE(LIME_DYE, "nop"),
    DYE(LIGHT_BLUE_DYE, "rsv"), DYE(MAGENTA_DYE, "xyz"), DYE(ORANGE_DYE, "ijk"),
    { ITEM(ROSE_RED), "", "........ ...h.... ..hgg... .hggggf. .gggggf. .ggggff. ..ffff.. ........" },
    { ITEM(CACTUS_GREEN), "", "........ ...o.... ..onn... .onnnnm. .nnnnnm. .nnnnmm. ..mmmm.. ........" },
    { ITEM(DANDELION_YELLOW), "", "........ ...l.... ..lkk... .lkkkkj. .kkkkkj. .kkkkjj. ..jjjj.. ........" },
    { ITEM(COCOA_BEANS), "", "........ ....cc.. ...cbbb. ..cbabb. .cbabba. .bbbba.. ..aaa... ........" },
    { ITEM(INK_SAC), "", "...11... ...10... ..1110.. .131100. .110000. .110000. ..0000.. ........" },
    /* from creatures and plants */
    { ITEM(STICK), "", "......d. .....d.. ....d... ...c.... ..c..... .c...... b....... ........" },
    { ITEM(LEATHER), "", "........ .cd..dc. .cccccc. ..cccb.. .ccccbb. .ccbbbb. .bb..bb. ........" },
    { ITEM(FEATHER), "", "......55 ....5554 ...5554. ..5545.. ..5445.. ..445... .3...... 3......." },
    { ITEM(STRING), "", "........ .55..... 5..5.... ...5..5. ..5..5.5 .5...55. ..5..... ........" },
    { ITEM(BONE), "", ".....55. .....555 ....e555 ...5e... ..5e.... 555e.... 555..... .55....." },
    { ITEM(EGG), "", "........ ...55... ..5eee.. ..5eee.. .5eeeed. .eeeedd. ..eddd.. ........" },
    { ITEM(FANG), "", "...5.... ..554... ..554... ...554.. ...554.. ....54.. ....5... ........" },
    { ITEM(PAPER), "", "..55555. .555555. .533335. .555555. .533335. .555555. .533355. .444444." },
    { ITEM(BOOK), "", ".fggggg. .fgkkkg. .fggggg. .fggggg. .fggggg. .f55555. .f44444. .ffffff." },
    { ITEM(SEEDS), "", "........ ........ ..o...p. .p..o... ....p.o. ..o..... .p...p.. ........" },
    { ITEM(WHEAT), "", ".k.k.k.. .dk.kd.. ..dkd.k. ..kdkd.. ..bbbb.. ..dkd... .d.k.d.. d..d..d." },
    { ITEM(BOWL), "", "........ ........ ........ bbbbbbbb cdccccba .cccccb. ..cccb.. ........" },
    { ITEM(MUSHROOM_STEW), "", "........ ........ ..g..d.. bgicdigb cdiiiiba .cccccb. ..cccb.. ........" },
    /* food */
    { ITEM(APPLE), "", "....b.o. ...boo.. .hggbgg. hggggggf ggggggff gggggggf .gggfff. ..ff.ff." },
    { ITEM(GOLDEN_APPLE), "", "....b.o. ...boo.. .lkkbkk. lkkkkkkj kkkkkkjj kkkkkkkj .kkkjjj. ..jj.jj." },
    { ITEM(BREAD), "", "........ ........ ...dddd. ..ddedcc .ddedccb ddedccb. cccbbb.. ........" },
    { ITEM(COOKIE), "", "........ ..dddd.. .dadddc. .ddddac. .dadddc. .dddacc. ..cccc.. ........" },
    { ITEM(SWEET_BERRIES), "", "....nn.. ...n.... .hg.n... .gfhg.n. ....gfhg ..hg..gf ..gf.... ........" },
    { ITEM(RAW_FISH), "", "........ ........ s..sss.. ssssssr. .ssr0srr ss555rr. r..555.. ........" },
    { ITEM(COOKED_FISH), "", "........ ........ d..ddd.. dddcddc. .dcc0dcc ddcccbb. c..bbb.. ........" },
    { ITEM(PORKCHOP), "ghz", MEAT }, { ITEM(COOKED_PORKCHOP), "bid", MEAT },
    { ITEM(VENISON), "", "........ .g...... gghggf.. ghgggggf .ggghggf ..ggggff ...fffff ........" },
    { ITEM(COOKED_VENISON), "", "........ .b...... bbcbba.. bcbbbbba .bbbcbba ..bbbbaa ...aaaaa ........" },
    { ITEM(SPOILED_MEAT), "", "........ ..oob... .obobbn. obbnbbba bnbbbobm .bbobbbm ..nmmam. ........" },
    /* made things */
#define PAIL(i, r) { ITEM(i), r, BUCKET }
    PAIL(BUCKET, "10"), PAIL(WATER_BUCKET, "sr"), PAIL(LAVA_BUCKET, "kj"), PAIL(MILK_BUCKET, "54"), PAIL(POWDER_SNOW_BUCKET, "5v"),
    { ITEM(BOAT), "bcd", BOAT }, { ITEM(BIRCH_BOAT), "de5", BOAT }, { ITEM(SPRUCE_BOAT), "abc", BOAT }, { ITEM(JUNGLE_BOAT), "bdh", BOAT },
    { ITEM(ACACIA_BOAT), "fij", BOAT }, { ITEM(DARK_OAK_BOAT), "0ab", BOAT },
    { ITEM(OAK_CHEST_BOAT), "bcd", CBOAT }, { ITEM(BIRCH_CHEST_BOAT), "de5", CBOAT }, { ITEM(SPRUCE_CHEST_BOAT), "abc", CBOAT },
    { ITEM(JUNGLE_CHEST_BOAT), "bdh", CBOAT }, { ITEM(ACACIA_CHEST_BOAT), "fij", CBOAT }, { ITEM(DARK_OAK_CHEST_BOAT), "0ab", CBOAT },
    { ITEM(MINECART), "", TUB },
    { ITEM(STORAGE_MINECART), "", ".dccccb. .cc44cb. 4ccccccb 44333332 42222222 43333332 .222222. .10..10." },
    { ITEM(POWERED_MINECART), "", ".333332. .31jk12. 4311k122 44333332 42222222 43333332 .222222. .10..10." },
    { ITEM(DISC_13), "0kl", DISC }, { ITEM(DISC_CAT), "0op", DISC },
    /* the sky and the cracks */
    { PIC_SUN, "", "jkkkkkkj kllllllk kl5555lk kl5555lk kl5555lk kl5555lk kllllllk jkkkkkkj" },
    { PIC_MOON, "", "33444433 34454443 44334544 43334444 44444344 45443344 34444443 33444433" },
    { PIC_CRACK, "", "........ ........ ........ ...00... ....0... ........ ........ ........" },
    { PIC_CRACK + 1, "", "........ ........ ........ ..000... ....0... ....0... ........ ........" },
    { PIC_CRACK + 2, "", "........ ........ .0...... ..000... ....00.. ....0... ........ ........" },
    { PIC_CRACK + 3, "", "........ .....0.. .0..0... ..000... ....00.. ....0... ...0.... ........" },
    { PIC_CRACK + 4, "", "........ .....0.. .0..0... ..000... .0..00.. ....0.0. ...0.... ...0...." },
    { PIC_CRACK + 5, "", "......0. .0...0.. .0..0... ..000... .0..00.. 0...0.0. ...0...0 ...0...." },
    { PIC_CRACK + 6, "", "......0. .0...0.. .00.0... ..000.00 .0..00.. 0..00.0. ...0...0 ..00...." },
    { PIC_CRACK + 7, "", "0.....0. .0...0.. .00.0..0 ..000.00 .00.00.. 0..00.0. .0.0...0 0.00...0" },
    { PIC_CRACK + 8, "", "0..0..0. .0.0.00. .00.0..0 ..000.00 000.00.. 0..00.0. .0.00..0 0.00.0.0" },
    { PIC_CRACK + 9, "", "0..0..00 .000.00. .00.00.0 0.000.00 000.000. 0..00.0. 00.00.00 0.00.0.0" },
};

static int colour(char c) { return c >= '0' && c <= '5' ? c - '0' : c >= '6' && c <= '9' ? c - '6' + 32 : c >= 'a' && c <= 'z' ? c - 'a' + 6 : -1; }

int retro_pic(int pic, uint16_t out[64])
{
    static int16_t at[PIC_COUNT];                        /* 1 + its line in ART */
    static int made;
    const Art *a;
    int i, k;
    if (!made) {
        for (i = 0; i < (int)(sizeof(ART) / sizeof(ART[0])); i++) at[ART[i].pic] = (int16_t)(i + 1);
        made = 1;
    }
    if (pic < 0 || pic >= PIC_COUNT || !at[pic]) return 0;
    a = &ART[at[pic] - 1];
    for (i = 0; i < 64; i++) {
        char c = a->p[i / 8 * 9 + i % 8];
        if (c == '_') {                                  /* the rock round an ore: this look's own stone or shale */
            const Art *r = &ART[at[(pic >= T_SHALE_ORE && pic < T_SHALE_ORE + 9) || pic == T_RUBY_ORE || pic == T_TUNGSTEN_ORE ? T_SHALE : T_STONE] - 1];
            c = r->p[i / 8 * 9 + i % 8];
            if (c >= 'A' && c <= 'F') c = r->ramp[c - 'A'];
        }
        if (c >= 'A' && c <= 'F') c = a->ramp[c - 'A'];
        k = colour(c);
        out[i] = k < 0 ? 0 : (uint16_t)(0x8000 | (RETRO_RGB[k][2] >> 3) << 10 | (RETRO_RGB[k][1] >> 3) << 5 | RETRO_RGB[k][0] >> 3);
    }
    return 1;
}
