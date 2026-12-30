/* 1.9.8: you, and the armor on you: boxes and art, included by skin.c, which says how it is read. The armor is one set of boxes
 * a sixteenth bigger than you, and one picture; a few of its letters are marks that only some sets have (grain in wood,
 * stitches in leather, a gem in diamond), and lie in the plain colour beside them in the others, so each set has its own look
 * for 32 bytes of colours. All of it is our own work, drawn for this game. SPDX-License-Identifier: MIT */

/* ---------------------------------------------------------------- you: brown hair, a rust shirt with its sleeves rolled up, a belt
 * with a brass buckle, slate work trousers and leather boots; the colours of the figure in the item screens */
static const Part YOU_PART[] = {
    { P(-4, 0, -2, 0, 12, 2, 0),    ALL, -1 },             /* 0, 1 legs */
    { P(0, 0, -2, 4, 12, 2, 0),     ALL, 0 },
    { P(-4, 12, -2, 4, 24, 2, 0),   ALL & ~UP, -1 },       /* 2 body */
    { P(-4, 24, -4, 4, 32, 4, 0),   ALL, -1 },             /* 3 head */
    { P(-8, 12, -2, -4, 24, 2, 0),  ALL, -1 },             /* 4, 5 arms: -x is the right one, which holds things */
    { P(4, 12, -2, 8, 24, 2, 0),    ALL, 4 },
    { P(-8, 12, -2, -4, 18, 2, 0),  ALL & ~UP, -1 },       /* 6, 7 and what shows of them below a chestplate's shoulders */
    { P(4, 12, -2, 8, 18, 2, 0),    ALL & ~UP, 6 },
};
static const Art YOU_ART[] = {
    { 0, F_FRONT, "dddd" "dddc" "dddd" "cddd" "dddd" "dddc" "cddd" "cddc" "cccc" "ffff" "efee" "eeee" },
    { 0, F_BACK,  "dddd" "dddd" "cddd" "dddd" "dddc" "cddd" "dddd" "cddc" "cccc" "ffff" "eeee" "eeee" },
    { 0, F_LEFT,  "cddd" "cddd" "cddd" "cddd" "cddd" "ccdd" "cddd" "cddc" "cccc" "ffff" "eeef" "eeee" },
    { 0, F_RIGHT, "<" },
    { 0, F_TOP,   "c" },
    { 0, F_BOT,   "e" },
    { 2, F_FRONT, "ab5555ba"
                  "aab55baa"
                  "aaab9aaa"
                  "aaaab99a"
                  "aaaa9bba"
                  "aaaabbba"
                  "9aaa9aaa"
                  "9aaabaa9"
                  "99aa9a99"
                  "eeeffeee"
                  "dddddddd"
                  "ddddcddd" },
    { 2, F_BACK,  "aab44baa"
                  "baaaaaab"
                  "aaaaaaaa"
                  "aaa99aaa"
                  "aaaa9aaa"
                  "aaa9aaaa"
                  "9aaa9aa9"
                  "9aa9aaa9"
                  "99aa9a99"
                  "eeeeeeee"
                  "dddddddd"
                  "dddccddd" },
    { 2, F_LEFT,  "aaaa" "9aaa" "9aa9" "9aaa" "9aa9" "9aaa" "99a9" "9aa9" "9999" "eeee" "dddd" "cddc" },
    { 2, F_RIGHT, "<" },
    { 2, F_BOT,   "c" },
    { 3, F_FRONT, "23332332"
                  "22323222"
                  "25255522"
                  "25555552"
                  "57655675"
                  "55544555"
                  "55588555"
                  "45555554" },
    { 3, F_LEFT,  "22332232"
                  "23223322"
                  "22322225"
                  "12222255"
                  "12245555"
                  "12254555"
                  "11255555"
                  "14555554" },
    { 3, F_RIGHT, "<" },
    { 3, F_BACK,  "23323322"
                  "22332232"
                  "23223322"
                  "22322322"
                  "12223221"
                  "12222321"
                  "11222211"
                  "44155144" },
    { 3, F_TOP,   "22322322"
                  "23323232"
                  "23323322"
                  "22332332"
                  "23232332"
                  "23323232"
                  "22323322"
                  "23332332" },
    { 3, F_BOT,   "4" },
    { 4, F_FRONT, "abba" "aaba" "aaaa" "9aaa" "bbbb" "9999" "5554" "5555" "5554" "5555" "5555" "4554" },
    { 4, F_BACK,  "abba" "aaaa" "aaa9" "aaaa" "bbbb" "9999" "4555" "5555" "5554" "5555" "4555" "4554" },
    { 4, F_LEFT,  "abba" "abaa" "aaaa" "9aa9" "bbbb" "9999" "5555" "4555" "5555" "5555" "5455" "4454" },
    { 4, F_RIGHT, "<" },
    { 4, F_TOP,   "abba" "bbba" "abba" "aaaa" },
    { 4, F_BOT,   "4" },
    { 6, F_FRONT, "5554" "5555" "5554" "5555" "5555" "4554" },
    { 6, F_BACK,  "4555" "5555" "5554" "5555" "4555" "4554" },
    { 6, F_LEFT,  "5555" "4555" "5555" "5555" "5455" "4454" },
    { 6, F_RIGHT, "<" },
    { 6, F_BOT,   "4" },
};
#define YOU_COLOURS { { 0, 0, 0 }, { 6, 3, 2 }, { 11, 6, 3 }, { 15, 9, 5 }, { 23, 16, 12 }, { 28, 21, 16 }, { 7, 4, 3 }, { 30, 30, 29 }, \
    { 20, 12, 10 }, { 20, 6, 3 }, { 26, 9, 4 }, { 30, 13, 6 }, { 10, 10, 13 }, { 14, 14, 17 }, { 9, 5, 3 }, { 19, 12, 5 } }

/* ---------------------------------------------------------------- the armor, for all sets. 1..5 its metal, dark to light; 6 the dark
 * inside; 7, 8 straps and trim; 9 rivets. Marks: a grain (wood), b stitches (leather), c a gem (diamond), d a seam between plates
 * (the metals), e a dent or a green spot (copper). What faces the other leg is left out */
static const Part GEAR_PART[] = {
    { P(-5, 23, -5, 5, 33, 5, 0),   ALL & ~BOTTOM, -1 },           /* 0 helmet, open at the face */
    { P(-5, 29, -5, 5, 34, 5, 0),   ALL & ~(UP | BOTTOM), -1 },    /* 1 or a crown */
    { P(-4, 12, -3, 4, 24, 3, 0),   ALL, -1 },                     /* 2 chestplate */
    { P(-9, 18, -3, -4, 25, 3, 0),  ALL, -1 },                     /* 3, 4 its shoulders */
    { P(4, 18, -3, 9, 25, 3, 0),    ALL, 3 },
    { P(-5, 4, -3, 0, 12, 3, 0),    ALL & ~(BOTTOM | RIGHT), -1 }, /* 5, 6 leggings */
    { P(0, 4, -3, 5, 12, 3, 0),     ALL & ~(BOTTOM | LEFT), 5 },
    { P(-5, 0, -3, 0, 4, 4, 0),     ALL & ~RIGHT, -1 },            /* 7, 8 boots, with a toe */
    { P(0, 0, -3, 5, 4, 4, 0),      ALL & ~LEFT, 7 },
};
static const Art GEAR_ART_ON[] = {
    { 0, F_FRONT, "2344554432"
                  "3445cc5443"
                  "3a4dccd4a3"
                  "9777777779"
                  "3........3"
                  "3........3"
                  "4........4"
                  "43......34"
                  "b3......3b"
                  ".2......2." },
    { 0, F_LEFT,  "2344554432"
                  "34a4554a43"
                  "3444d44443"
                  "9777777779"
                  "34a4d44a3."
                  "3444e4433."
                  "2344d4433."
                  "23a33a33b3"
                  ".2bbbbbb2."
                  "..22222..." },
    { 0, F_RIGHT, "<" },
    { 0, F_BACK,  "2344554432"
                  "34a5554a43"
                  "34445d4443"
                  "9777777779"
                  "34a44d4a43"
                  "33444d4433"
                  "3e444d4433"
                  "33a33d3a33"
                  "2bbbbbbbb2"
                  ".22222222." },
    { 0, F_TOP,   "2334444332"
                  "3444554443"
                  "3a445d44a3"
                  "44455d5444"
                  "4a455d54a4"
                  "44e55d5444"
                  "4a455d54a4"
                  "44455d5444"
                  "3444554443"
                  "2334444332" },
    { 1, F_FRONT, "5...55...5"
                  "45..cc..54"
                  "445544c544"
                  "3944994493"
                  "2333333332" },
    { 1, F_LEFT,  "5...55...5"
                  "45..55..54"
                  "4455445544"
                  "3944994493"
                  "2333333332" },
    { 1, F_RIGHT, "<" },
    { 1, F_BACK,  "5...55...5"
                  "45..55..54"
                  "4455445544"
                  "3944994493"
                  "2333333332" },
    { 2, F_FRONT, "34666643"
                  "94566549"
                  "445dd544"
                  "4a5cc5a4"
                  "44bddb44"
                  "3a4dd4a3"
                  "3344e433"
                  "dddddddd"
                  "3a4444a3"
                  "97777779"
                  "33a34a33"
                  "2b3223b2" },
    { 2, F_BACK,  "34466443"
                  "94455449"
                  "44555544"
                  "4a4554a4"
                  "44bddb44"
                  "3a4dd4a3"
                  "3344dd33"
                  "dddddddd"
                  "3a4444a3"
                  "77777777"
                  "33a34a33"
                  "2b3223b2" },
    { 2, F_LEFT,  "3" "7" "3" "3" "7" "3" "3" "3" "3" "7" "3" "2" },
    { 2, F_RIGHT, "<" },
    { 2, F_TOP,   "34455443"
                  "34666643"
                  "44666644"
                  "44666644"
                  "34666643"
                  "34455443" },
    { 2, F_BOT,   "6" },
    { 3, F_FRONT, "34454" "44555" "9a45a" "ddddd" "34e44" "3a34a" "2bbb2" },
    { 3, F_BACK,  "34454" "44555" "a45a9" "ddddd" "34444" "3a34a" "2bbb2" },
    { 3, F_LEFT,  "345543" "455554" "9a55a9" "dddddd" "345443" "3a4ea3" "2bbbb2" },
    { 3, F_RIGHT, "<" },
    { 3, F_TOP,   "34444" "45554" "45a54" "45554" "45a54" "34444" },
    { 3, F_BOT,   "6" },
    { 5, F_FRONT, "77777" "34543" "3a5a3" "3d5d3" "94549" "3a4a3" "33433" "2bbb2" },
    { 5, F_BACK,  "77777" "34443" "3a4a3" "3d4d3" "34e43" "3a4a3" "33333" "2bbb2" },
    { 5, F_LEFT,  "777777" "344543" "3a45a3" "3d44d3" "94ee49" "3a44a3" "334433" "2bbbb2" },
    { 5, F_TOP,   "2" },
    { 7, F_FRONT, "34443" "9a5a9" "44e54" "22222" },
    { 7, F_BACK,  "34443" "9a4a9" "34443" "22222" },
    { 7, F_LEFT,  "3444433" "9a44a93" "3b44b54" "2222222" },
    { 7, F_TOP,   "66664" "66664" "66664" "66664" "66664" "66664" "34543" },
    { 7, F_BOT,   "1" },
};
/* the sets, in the order of the items (I_LEATHER_HELMET and on), then the crown and the three greens of copper. In the first,
 * where every letter is a colour of its own, a mark that isn't leather's is one step off its neighbour's */
#define GEAR_SETS 10
static const uint8_t GEAR_COL[GEAR_SETS][16][3] = {
#define SET(d, m1, m2, m3, m4, in, s1, s2, rv, grain, stitch, gem, seam, dent) { { 0, 0, 0 }, d, m1, m2, m3, m4, in, s1, s2, rv, grain, stitch, gem, seam, dent, { 0, 0, 0 } }
#define C(r, g, b) { r, g, b }
    /* leather */ SET(C(6, 3, 2), C(11, 6, 3), C(16, 9, 4), C(20, 11, 6), C(23, 14, 8), C(4, 2, 1), C(9, 5, 2), C(13, 8, 4), C(27, 22, 12), C(17, 9, 4), C(28, 23, 15), C(23, 15, 8), C(12, 6, 3), C(20, 12, 6)),
    /* wood */    SET(C(8, 5, 3), C(13, 9, 5), C(19, 14, 8), C(23, 18, 10), C(27, 22, 14), C(5, 3, 2), C(18, 15, 9), C(22, 19, 12), C(25, 21, 13), C(14, 10, 5), C(15, 11, 6), C(26, 21, 13), C(17, 12, 7), C(22, 17, 10)),
    /* copper */  SET(C(10, 4, 3), C(16, 7, 4), C(21, 11, 7), C(26, 15, 10), C(31, 22, 16), C(5, 2, 2), C(9, 6, 4), C(13, 8, 5), C(31, 26, 20), C(26, 15, 10), C(16, 7, 4), C(31, 23, 17), C(17, 8, 5), C(22, 12, 8)),
    /* iron */    SET(C(9, 9, 11), C(14, 14, 16), C(20, 20, 22), C(25, 25, 27), C(30, 30, 31), C(4, 4, 5), C(10, 8, 7), C(14, 11, 9), C(31, 31, 31), C(25, 25, 27), C(14, 14, 16), C(30, 30, 31), C(15, 15, 18), C(22, 22, 24)),
    /* tungsten */ SET(C(4, 5, 7), C(7, 9, 12), C(10, 13, 17), C(14, 17, 22), C(19, 23, 28), C(2, 2, 3), C(17, 12, 5), C(21, 16, 7), C(27, 22, 11), C(14, 17, 22), C(7, 9, 12), C(27, 21, 10), C(6, 7, 10), C(12, 15, 20)),
    /* diamond */ SET(C(3, 11, 13), C(6, 17, 18), C(9, 23, 23), C(14, 28, 27), C(23, 31, 31), C(2, 5, 6), C(8, 9, 15), C(12, 13, 20), C(31, 31, 31), C(18, 30, 29), C(6, 17, 18), C(31, 31, 31), C(5, 15, 17), C(19, 30, 30)),
    /* the crown */ SET(C(15, 9, 1), C(20, 13, 2), C(26, 19, 4), C(30, 24, 7), C(31, 30, 16), C(6, 4, 1), C(20, 13, 2), C(26, 19, 4), C(29, 4, 7), C(30, 24, 7), C(20, 13, 2), C(29, 4, 7), C(20, 13, 2), C(28, 21, 5)),
    /* greening */ SET(C(10, 5, 4), C(15, 8, 5), C(19, 12, 8), C(23, 17, 12), C(28, 23, 17), C(5, 3, 2), C(9, 6, 4), C(13, 8, 5), C(28, 24, 18), C(23, 17, 12), C(12, 14, 10), C(28, 24, 18), C(11, 14, 10), C(12, 20, 16)),
    /* greener */ SET(C(6, 8, 6), C(10, 12, 9), C(13, 16, 12), C(16, 20, 15), C(20, 25, 20), C(3, 4, 3), C(9, 6, 4), C(13, 8, 5), C(24, 24, 17), C(16, 20, 15), C(9, 17, 13), C(22, 26, 20), C(17, 12, 8), C(10, 21, 17)),
    /* green */   SET(C(4, 9, 8), C(6, 14, 12), C(9, 19, 16), C(12, 23, 19), C(18, 28, 24), C(2, 4, 4), C(9, 6, 4), C(13, 8, 5), C(20, 28, 23), C(12, 23, 19), C(6, 14, 12), C(20, 29, 25), C(6, 15, 13), C(14, 25, 21)),
#undef C
#undef SET
};
