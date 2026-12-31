/* 1.9.8: the painted creatures' boxes and art, included by skin.c, which says how it is read. All of it is our own work, drawn for
 * this game from what the animals look like. SPDX-License-Identifier: MIT */

/* ---------------------------------------------------------------- the cow: chestnut, with cream patches, a blaze down its face
 * and cream socks. Its muzzle, horns and wide-set eyes are where they were as boxes */
static const Part COW_PART[] = {
    { P(-6, 10, -9, 6, 20, 8, 0),   ALL, -1 },     /* 0 body */
    { P(-4, 14, 8, 4, 22, 14, 0),   ALL, -1 },     /* 1 head */
    { P(-5, 0, 4, -2, 10, 7, 0),    ALL, -1 },     /* 2..5 legs, one paint for all */
    { P(2, 0, 4, 5, 10, 7, 0),      ALL, 2 },
    { P(-5, 0, -8, -2, 10, -5, 0),  ALL, 2 },
    { P(2, 0, -8, 5, 10, -5, 0),    ALL, 2 },
    { P(-3, 14, 14, 3, 18, 15, 1),  ALL & ~BACK, -1 },      /* 6 muzzle */
    { P(-5, 22, 10, -4, 25, 11, 1), ALL, -1 },     /* 7, 8 horns */
    { P(4, 22, 10, 5, 25, 11, 1),   ALL, 7 },
    { P(-1, 11, -10, 1, 19, -9, 1), ALL & ~FRONT, -1 },     /* 9 tail */
};
static const Art COW_ART[] = {
    { 0, F_LEFT,  "66666666666666666"
                  "66666ddd666666665"
                  "5666deeed66666655"
                  "555ddeeeed6555555"
                  "555ddeeeedd555554"
                  "5555ddeeeed555544"
                  "55555ddddd5555544"
                  "45555555555555444"
                  "44455555555544444"
                  "4444899444444dddd" },
    { 0, F_RIGHT, "66666666666666666"
                  "56666666666666666"
                  "5566666666ddd6666"
                  "555dd5555deeed555"
                  "45deedd55ddeed555"
                  "45deeeedd5ddd5555"
                  "44ddeeeeed5555555"
                  "444ddeeed55555554"
                  "44444ddd555554444"
                  "dddd4444449984444" },
    { 0, F_TOP,   "566666666665"
                  "666677776666"
                  "6666777766dd"
                  "ddd67777dddd"
                  "eedd77dddeed"
                  "eeed7ddeeedd"
                  "eedd7deeed66"
                  "ddd677ddd666"
                  "666677776666"
                  "666677776666"
                  "666677776666"
                  "666677776666"
                  "666677776666"
                  "666677776666"
                  "666677776666"
                  "666777777666"
                  "666777777666" },
    { 0, F_BOT,   "cddddddddddc"
                  "cddddddddddc"
                  "cddddddddddc"
                  "cddddddddddc"
                  "4cddddddddc4"
                  "4cddddddddc4"
                  "4cddddddddc4"
                  "4cddddddddc4"
                  "4cddddddddc4"
                  "4cddddddddc4"
                  "44cd9999dc44"
                  "44c998899c44"
                  "44c999999c44"
                  "44c998899c44"
                  "444c9999c444"
                  "444444444444"
                  "444444444444" },
    { 0, F_FRONT, "666666666666"
                  "566666666665"
                  "555555555555"
                  "555555555555"
                  "555555555555"
                  "455555555554"
                  "44d444444d44"
                  "44dddddddd44"
                  "4dddeeeeddd4"
                  "dddddddddddd" },
    { 0, F_BACK,  "666666666666"
                  "566666666665"
                  "555554455555"
                  "555554455555"
                  "555554455555"
                  "455554455554"
                  "445544445544"
                  "444444444444"
                  "444489984444"
                  "444999999444" },
    { 1, F_FRONT, "566ee665"
                  "666ee666"
                  "616ee616"
                  "566ee665"
                  "56deed65"
                  "55deed55"
                  "455dd554"
                  "44444444" },
    { 1, F_LEFT,  "666666"
                  "444566"
                  "498466"
                  "544555"
                  "555555"
                  "455555"
                  "445555"
                  "444444" },
    { 1, F_RIGHT, "666666"
                  "665444"
                  "664894"
                  "555445"
                  "555555"
                  "555554"
                  "555544"
                  "444444" },
    { 1, F_TOP,   "66666666"
                  "66677666"
                  "677ee776"
                  "677ee776"
                  "667ee766"
                  "666ee666" },
    { 1, F_BACK,  "66666666"
                  "56666665"
                  "55555555"
                  "55555555"
                  "44444444"
                  "44444444"
                  "44444444"
                  "44444444" },
    { 1, F_BOT,   "444444444444444444444444444444444444444444444444" },
    { 2, F_FRONT, "444" "555" "555" "555" "555" "454" "ddd" "ddd" "ccc" "212" },
    { 2, F_BACK,  "444" "555" "555" "555" "555" "454" "ddd" "ddd" "ccc" "222" },
    { 2, F_LEFT,  "444" "455" "455" "455" "445" "444" "ddd" "ddd" "ccc" "222" },
    { 2, F_RIGHT, "444" "554" "554" "554" "544" "444" "ddd" "ddd" "ccc" "222" },
    { 2, F_TOP,   "555555555" },
    { 2, F_BOT,   "222212222" },
    { 6, F_FRONT, "aaaaaa"
                  "a8aa8a"
                  "aaaaaa"
                  "aa88aa" },
    { 6, F_LEFT,  "a" "a" "a" "a" },
    { 6, F_RIGHT, "a" "a" "a" "a" },
    { 6, F_TOP,   "aaaaaa" },
    { 6, F_BOT,   "888888" },
    { 7, F_FRONT, "e" "b" "b" }, { 7, F_BACK, "e" "b" "b" }, { 7, F_LEFT, "e" "b" "b" }, { 7, F_RIGHT, "e" "b" "b" },
    { 7, F_TOP,   "f" }, { 7, F_BOT, "b" },
    { 9, F_BACK,  "55" "55" "45" "45" "44" "dd" "ed" "dd" },
    { 9, F_LEFT,  "5" "5" "4" "4" "4" "d" "d" "d" },
    { 9, F_RIGHT, "5" "5" "4" "4" "4" "d" "d" "d" },
    { 9, F_TOP,   "66" }, { 9, F_BOT, "dd" },
};
#define COW_COLOURS { { 0, 0, 0 }, { 3, 3, 5 }, { 7, 5, 6 }, { 9, 6, 6 }, { 12, 8, 6 }, { 15, 10, 7 }, { 17, 12, 8 }, { 20, 14, 9 }, \
    { 17, 11, 11 }, { 25, 17, 16 }, { 24, 20, 17 }, { 24, 22, 17 }, { 23, 22, 22 }, { 27, 26, 24 }, { 30, 29, 26 }, { 31, 31, 28 } }

/* ---------------------------------------------------------------- the zombie: a farmhand who never went home. Moss green, a few
 * strands of hair, sunken eyes with a pale light in them, teeth showing through one cheek; a torn checked work shirt, slate
 * trousers with a hole at the knee, one boot */
static const Part ZOMBIE_PART[] = {
    { P(-4, 0, -2, 0, 12, 2, 0),    ALL, -1 },     /* 0, 1 legs */
    { P(0, 0, -2, 4, 12, 2, 0),     ALL, -1 },
    { P(-4, 12, -2, 4, 24, 2, 0),   ALL & ~UP, -1 },       /* 2 body: the head sits on all of its top */
    { P(-4, 24, -4, 4, 32, 4, 0),   ALL, -1 },     /* 3 head */
    { P(-8, 20, -2, -4, 24, 10, 0), ALL, -1 },     /* 4, 5 arms */
    { P(4, 20, -2, 8, 24, 10, 0),   ALL, -1 },
};
static const Art ZOMBIE_ART[] = {
    { 3, F_FRONT, "22b22bb2"
                  "8bbddbb8"
                  "b11bb11b"
                  "81f88f18"
                  "bbb84bbb"
                  "8bbbbb11"
                  "8b111e1e"
                  "4888e8e4" },
    { 3, F_LEFT,  "22222222"
                  "2222b2b2"
                  "22b2bbbb"
                  "b2bb88bb"
                  "bbbb4bbb"
                  "8bbbb8bb"
                  "88bbbbbb"
                  "44888888" },
    { 3, F_RIGHT, "22222222"
                  "2b222222"
                  "bbbb2222"
                  "bb88bb2b"
                  "bbb4bbbb"
                  "11bbbbb8"
                  "e1ebbb88"
                  "1e888844" },
    { 3, F_BACK,  "22222222"
                  "22222222"
                  "22222222"
                  "2222b222"
                  "b22bb2b2"
                  "bb2bbbbb"
                  "88bbbb88"
                  "44888844" },
    { 3, F_TOP,   "22222222"
                  "22222222"
                  "22d22222"
                  "2dd22222"
                  "22d22d22"
                  "2222dd22"
                  "222dd222"
                  "22d22dd2" },
    { 3, F_BOT,   "4444444444444444444444444444444444444444444444444444444444444444" },
    { 2, F_FRONT, "7a5bb5a7"
                  "7a78b7a7"
                  "acaa5aca"
                  "7a7757a7"
                  "7a7757a7"
                  "7a7757a7"
                  "acaa5ac8"
                  "7a775bb8"
                  "7a758ee4"
                  "5a75b8b8"
                  "5ca58ee4"
                  "533338b8" },
    { 2, F_BACK,  "7a7777a7"
                  "7a7777a7"
                  "acaaaaca"
                  "7a5777a7"
                  "78b577a7"
                  "5b8577a7"
                  "acb5aaca"
                  "7a5777a7"
                  "7a7777a7"
                  "7a7775a7"
                  "aca57aca"
                  "5b533335" },
    { 2, F_LEFT,  "7a77" "7a77" "acaa" "7a77" "7a77" "7a77" "acaa" "7a77" "7a77" "5a75" "aca5" "5335" },
    { 2, F_RIGHT, "77a7" "77a7" "aaca" "77a7" "77a7" "77a7" "8aca" "b5a7" "87a7" "b5a5" "85ca" "8335" },
    { 2, F_BOT,   "33333333333333333333333333333333" },
    { 0, F_FRONT, "6963" "6963" "6963" "6663" "6883" "68b3" "6386" "6663" "6663" "3633" "8b84" "bdb8" },
    { 0, F_LEFT,  "6696" "6696" "6696" "6666" "6668" "6666" "6666" "6666" "6636" "3868" "8b8b" "8bbb" },
    { 0, F_RIGHT, "6666" "6666" "6666" "3666" "8336" "3636" "6666" "6666" "3666" "8386" "8b8b" "bbb8" },
    { 0, F_BACK,  "3666" "3666" "3666" "3666" "3666" "3333" "3666" "3666" "3636" "8638" "4b8b" "4888" },
    { 0, F_TOP,   "3333333333333333" },
    { 0, F_BOT,   "4444444444444444" },
    { 1, F_FRONT, "6696" "6696" "6696" "6666" "6666" "6336" "6666" "6666" "6636" "2222" "2552" "2222" },
    { 1, F_LEFT,  "6666" "6666" "6666" "6663" "6633" "6666" "6666" "6666" "6636" "2222" "2255" "2222" },
    { 1, F_RIGHT, "6966" "6966" "6966" "6666" "6666" "6666" "6666" "6666" "3666" "2222" "5522" "2222" },
    { 1, F_BACK,  "6666" "6666" "6666" "6666" "6666" "3333" "6666" "6666" "6366" "2222" "2222" "2222" },
    { 1, F_TOP,   "3333333333333333" },
    { 1, F_BOT,   "1111111111111111" },
    /* the left arm (-x): the sleeve torn off short. On F_LEFT the hand is to the right */
    { 4, F_LEFT,  "77a777bbbbbb"
                  "aacaa5bbbbdb"
                  "77a75b8bbbb4"
                  "55a5588888b4" },
    { 4, F_RIGHT, "bbbbbb777a77"
                  "bbbbb5aacaaa"
                  "4bbb8b57a777"
                  "4b8888855a55" },
    { 4, F_TOP,   "7777" "7777" "aaaa" "7777" "7577" "b7b5" "bbbb" "bdbb" "bddb" "bbdb" "bbbb" "4b4b" },
    { 4, F_BOT,   "4848" "8888" "8888" "8888" "8888" "8888" "8885" "5855" "5555" "aaaa" "5555" "5555" },
    { 4, F_FRONT, "b4b4" "b4b4" "8484" "4444" },
    { 4, F_BACK,  "7777" "aaaa" "7777" "5555" },
    /* the right arm (+x): the sleeve goes down to the wrist, frayed */
    { 5, F_RIGHT, "bb577a7777a7"
                  "bbbaacaaaaca"
                  "4b577a7777a7"
                  "4b85555555a5" },
    { 5, F_LEFT,  "7a7777a775bb"
                  "acaaaacaabbb"
                  "7a7777a775b4"
                  "5a55555558b4" },
    { 5, F_TOP,   "7777" "aaaa" "7777" "7777" "7777" "7777" "aaaa" "7777" "7777" "b75b" "bbbb" "4b4b" },
    { 5, F_BOT,   "4848" "8888" "5858" "5555" "5555" "aaaa" "5555" "5555" "5555" "5555" "aaaa" "5555" },
    { 5, F_FRONT, "4b4b" "4b4b" "4848" "4444" },
    { 5, F_BACK,  "7777" "aaaa" "7777" "5555" },
};
#define ZOMBIE_COLOURS { { 0, 0, 0 }, { 2, 3, 5 }, { 6, 5, 6 }, { 5, 6, 11 }, { 4, 9, 8 }, { 10, 5, 6 }, { 8, 10, 15 }, { 16, 8, 6 }, \
    { 7, 14, 8 }, { 12, 14, 18 }, { 21, 12, 7 }, { 10, 19, 10 }, { 26, 19, 11 }, { 15, 23, 12 }, { 27, 26, 20 }, { 28, 30, 15 } }


/* ---------------------------------------------------------------- the pig: a dusky patch on one shoulder, a curl of a tail */
static const Part PIG_PART[] = {
    { P(-5, 5, -8, 5, 13, 7, 0), ALL, -1 }, { P(-4, 7, 7, 4, 15, 13, 0), ALL, -1 },
    { P(-4, 0, 3, -1, 5, 6, 0), ALL, -1 }, { P(1, 0, 3, 4, 5, 6, 0), ALL, 2 },
    { P(-4, 0, -7, -1, 5, -4, 0), ALL, 2 }, { P(1, 0, -7, 4, 5, -4, 0), ALL, 2 },
    { P(-2, 7, 13, 2, 10, 15, 1), ALL & ~BACK, -1 },                                                     /* snout */
    { P(-4, 15, 8, -2, 16, 10, 1), ALL & ~BOTTOM, -1 }, { P(2, 15, 8, 4, 16, 10, 1), ALL & ~BOTTOM, 7 },    /* ears */
    { P(-5, 13, -3, 5, 14, 3, 0), ALL & ~BOTTOM, -1, ON_SADDLE },
};
static const Art PIG_ART[] = {
    { 0, F_LEFT,  "999999999777999" "9999aaa97777799" "999aaaa99777799" "8999aa999977798"
                  "889999999999988" "888999999999888" "788888999888887" "777888888888777" },
    { 0, F_RIGHT, "999999999999999" "99999aaaa999999" "8999aaaaaa99999" "88999aaaa999998"
                  "889999999997798" "888999999977778" "788888999887777" "777888888888777" },
    { 0, F_TOP,   "9999999999" "999aaaa999" "999aaaa999" "999aaaa999" "999aaaa999" "999aaaa999" "999aaaa999" "999aaaa999" "9999aa9999"
                  "7799aa9999" "7779aa9999" "7777aa9999" "7779aa9999" "7799aa9999" "9999aa9999" },
    { 0, F_BOT,   "7" }, { 0, F_FRONT, "99988877" },
    { 0, F_BACK,  "9999999999" "9999999999" "9999555999" "9999599599" "8999955998" "8899999988" "8888888888" "7788888877" },
    { 1, F_FRONT, "99999999" "99aaaa99" "999aa999" "91999919" "8b9999b8" "88888888" "88888888" "77777777" },
    { 1, F_LEFT,  "999999" "999999" "999999" "999999" "899999" "889998" "888888" "777777" }, { 1, F_RIGHT, "<" },
    { 1, F_TOP,   "|99aaaa99" }, { 1, F_BACK, "99998887" }, { 1, F_BOT, "7" },
    { 2, F_FRONT, "98873" }, { 2, F_BACK, "88773" }, { 2, F_LEFT, "98873" }, { 2, F_RIGHT, "<" }, { 2, F_TOP, "8" }, { 2, F_BOT, "3" },
    { 6, F_FRONT, "bbbb" "5bb5" "aaaa" }, { 6, F_LEFT, "ba9" }, { 6, F_RIGHT, "<" }, { 6, F_TOP, "b" }, { 6, F_BOT, "9" },
    { 7, F_FRONT, "7" }, { 7, F_BACK, "8" }, { 7, F_LEFT, "8" }, { 7, F_RIGHT, "8" }, { 7, F_TOP, "a" },
    { 9, F_TOP,   "2444444442" "4466666644" "4666666664" "4666666664" "4466666644" "2444444442" },
    { 9, F_LEFT,  "2" }, { 9, F_RIGHT, "2" }, { 9, F_FRONT, "4" }, { 9, F_BACK, "4" },
};
#define PIG_COLOURS { { 0, 0, 0 }, { 3, 2, 4 }, { 9, 5, 4 }, { 12, 6, 8 }, { 14, 8, 5 }, { 17, 9, 11 }, { 19, 12, 7 }, { 22, 13, 14 }, \
    { 25, 15, 16 }, { 28, 18, 18 }, { 30, 21, 20 }, { 31, 25, 23 } }

/* ---------------------------------------------------------------- the sheep: its wool is painted in plain greys and takes the
 * dye's colour; its face, ears and legs stay. The shorn one shows the shears' tracks and shares its colours */
#define SHEEP_FACE(head, leg, ear) \
    { head, F_FRONT, "666666" "677776" "677776" "617716" "567765" "558855" "458854" }, \
    { head, F_LEFT,  "666666" "666666" "666677" "566667" "556667" "555566" "445555" }, { head, F_RIGHT, "<" }, \
    { head, F_TOP,   "6" }, { head, F_BACK, "5" }, { head, F_BOT, "4" }, \
    { leg, F_FRONT,  "665555442" }, { leg, F_BACK, "655544442" }, { leg, F_LEFT, "665555442" }, { leg, F_RIGHT, "<" }, \
    { leg, F_TOP,    "6" }, { leg, F_BOT, "2" }, \
    { ear, F_FRONT,  "8" }, { ear, F_BACK, "5" }, { ear, F_LEFT, "5" }, { ear, F_RIGHT, "5" }, { ear, F_TOP, "6" }, { ear, F_BOT, "4" }
static const Part SHEEP_PART[] = {
    { P(-5, 9, -8, 5, 19, 7, 0), ALL, -1, 0, WOOL }, { P(-3, 13, 7, 3, 20, 13, 0), ALL, -1 },
    { P(-4, 0, 3, -1, 9, 6, 0), ALL, -1 }, { P(1, 0, 3, 4, 9, 6, 0), ALL, 2 },
    { P(-4, 0, -7, -1, 9, -4, 0), ALL, 2 }, { P(1, 0, -7, 4, 9, -4, 0), ALL, 2 },
    { P(-3, 20, 7, 3, 22, 12, 1), ALL & ~BOTTOM, -1, 0, WOOL },                                          /* the fluff on its head */
    { P(-5, 17, 8, -3, 18, 11, 1), ALL, -1 }, { P(3, 17, 8, 5, 18, 11, 1), ALL, 7 },
};
static const Art SHEEP_ART[] = {
    { 0, F_LEFT,  "eefeeeefeeeefee" "efffeefffeefffe" "eefeddefeddefed" "deeddeeeddeeedd" "eefeeeefeeeefee"
                  "efffeefffeefffe" "eefeddefeddefed" "deeddeeeddeeedd" "ddedccdedccdedc" "ccdcbbcdcbbcdcb" },
    { 0, F_RIGHT, "<" },
    { 0, F_TOP,   "eefeeeefee" "efffeefffe" "eefeedefee" "deeeeeeeed" "eefeeeefee" "efffeefffe" "eefeedefee" "deeeeeeeed"
                  "eefeeeefee" "efffeefffe" "eefeedefee" "deeeeeeeed" "eefeeeefee" "efffeefffe" "eefeedefee" },
    { 0, F_BOT,   "c" },
    { 0, F_FRONT, "eefeeeefee" "efffeefffe" "eefeddefed" "deeddeeedd" "eefeeeefee" "efffeefffe" "eefeddefed" "deeddeeedd" "ddedccdedc" "ccdcbbcdcb" },
    { 0, F_BACK,  "eefeeeefee" "efffeefffe" "eefddddfed" "deddffdded" "eedfffedee" "efdeffedfe" "eedceecdee" "deedccdeed" "ddedccdedc" "ccdcbbcdcb" },
    { 6, F_FRONT, "efeefe" "ffeffe" }, { 6, F_BACK, "e" }, { 6, F_LEFT, "efeef" "eeffe" }, { 6, F_RIGHT, "<" },
    { 6, F_TOP,   "eefeee" "efffee" "eefeef" "deeeff" "efeeef" },
    SHEEP_FACE(1, 2, 7),
};
static const Part SHORN_PART[] = {
    { P(-4, 9, -7, 4, 16, 6, 0), ALL, -1 }, { P(-3, 13, 6, 3, 20, 12, 0), ALL, -1 },
    { P(-4, 0, 3, -1, 9, 6, 0), ALL, -1 }, { P(1, 0, 3, 4, 9, 6, 0), ALL, 2 },
    { P(-4, 0, -7, -1, 9, -4, 0), ALL, 2 }, { P(1, 0, -7, 4, 9, -4, 0), ALL, 2 },
    { P(-5, 17, 7, -3, 18, 10, 1), ALL, -1 }, { P(3, 17, 7, 5, 18, 10, 1), ALL, 6 },
};
static const Art SHORN_ART[] = {
    { 0, F_LEFT,  "7777777777777" "6666667777776" "7777766666677" "6666677777766" "5666666666665" "5566666666655" "5555555555555" },
    { 0, F_RIGHT, "<" }, { 0, F_TOP, "|67766776" }, { 0, F_BOT, "5" }, { 0, F_FRONT, "7666555" }, { 0, F_BACK, "7676655" },
    SHEEP_FACE(1, 2, 6),
};
#define SHEEP_COLOURS { { 0, 0, 0 }, { 3, 2, 4 }, { 7, 6, 7 }, { 13, 11, 11 }, { 17, 15, 14 }, { 20, 18, 16 }, { 22, 20, 18 }, { 25, 23, 20 }, \
    { 20, 13, 13 }, { 0, 0, 0 }, { 0, 0, 0 }, { 19, 19, 19 }, { 23, 23, 23 }, { 26, 26, 26 }, { 29, 29, 29 }, { 31, 31, 31 } }

/* ---------------------------------------------------------------- the chicken: a white hen with brown wing tips and tail */
static const Part CHICKEN_PART[] = {
    { P(-3, 4, -4, 3, 9, 4, 0), ALL, -1 }, { P(-2, 8, 3, 2, 14, 6, 0), ALL, -1 }, { P(-1, 10, 6, 1, 12, 8, 0), ALL & ~BACK, -1 },
    { P(-3, 0, -1, -1, 4, 1, 0), ALL & ~UP, -1 }, { P(1, 0, -1, 3, 4, 1, 0), ALL & ~UP, 3 },
    { P(-4, 5, -3, -3, 9, 3, 1), ALL, -1 }, { P(3, 5, -3, 4, 9, 3, 1), ALL, -1 },           /* wings */
    { P(-1, 7, -6, 1, 11, -4, 1), ALL & ~FRONT, -1 },                                                    /* tail */
    { P(0, 14, 2, 0, 17, 6, 1), LEFT | RIGHT, -1 },                                                      /* comb, cut out */
};
static const Art CHICKEN_ART[] = {
    { 0, F_LEFT,  "bbbbbccc" "abbbbbcc" "aabbbbbb" "8aabbbba" "88aaaaa8" }, { 0, F_RIGHT, "<" },
    { 0, F_FRONT, "cccccc" "cccccc" "bccccb" "abbbba" "8aaaa8" }, { 0, F_BACK, "bb66bb" "b6336b" "bb66bb" "abbbba" "8aaaa8" },
    { 0, F_TOP,   "|bccccb" }, { 0, F_BOT, "8" },
    { 1, F_FRONT, "cccc" "cccc" "1cc1" "cccc" "b44b" "a42a" }, { 1, F_LEFT, "ccc" "ccc" "cc1" "bcc" "bbb" "aab" }, { 1, F_RIGHT, "<" },
    { 1, F_BACK,  "ccbbaa" }, { 1, F_TOP, "c" }, { 1, F_BOT, "a" },
    { 2, F_FRONT, "99" "77" }, { 2, F_LEFT, "99" "77" }, { 2, F_RIGHT, "<" }, { 2, F_TOP, "9" }, { 2, F_BOT, "5" },
    { 3, F_FRONT, "7757" }, { 3, F_BACK, "7555" }, { 3, F_LEFT, "7757" }, { 3, F_RIGHT, "<" }, { 3, F_BOT, "5" },
    { 5, F_RIGHT, "a" }, { 6, F_LEFT, "a" }, { 5, F_LEFT,  "bccccc" "bbcccb" "66bbcb" "3366bb" }, { 5, F_FRONT, "b" }, { 5, F_BACK, "b663" }, { 5, F_TOP, "c" }, { 5, F_BOT, "6" },
    { 6, F_RIGHT, "cccccb" "bcccbb" "bcbb66" "bb6633" }, { 6, F_FRONT, "b" }, { 6, F_BACK, "b663" }, { 6, F_TOP, "c" }, { 6, F_BOT, "6" },
    { 7, F_BACK,  "36bb" }, { 7, F_LEFT, "36" "66" "bb" "bb" }, { 7, F_RIGHT, "<" }, { 7, F_TOP, "3" }, { 7, F_BOT, "a" },
    { 8, F_LEFT,  "4.4." "4444" ".442" }, { 8, F_RIGHT, "<" },
};
#define CHICKEN_COLOURS { { 0, 0, 0 }, { 3, 2, 4 }, { 18, 3, 5 }, { 15, 10, 8 }, { 27, 5, 5 }, { 18, 12, 4 }, { 21, 15, 10 }, { 25, 18, 5 }, \
    { 20, 19, 21 }, { 30, 22, 7 }, { 24, 23, 24 }, { 27, 27, 27 }, { 31, 31, 29 } }

/* ---------------------------------------------------------------- the skeleton: old bone with a crack in its skull and what is
 * left of a purple sash. The bow is one flat picture with the gaps left open */
static const Part SKELETON_PART[] = {
    { P(-3, 0, -1, -1, 12, 1, 0), ALL, -1 }, { P(1, 0, -1, 3, 12, 1, 0), ALL, 0 },
    { P(-4, 12, -2, 4, 24, 2, 0), ALL & ~UP, -1 }, { P(-4, 24, -4, 4, 32, 4, 0), ALL, -1 },
    { P(-6, 21, -1, -4, 23, 9, 0), ALL, -1 }, { P(4, 21, -1, 6, 23, 9, 0), ALL, 4 },
    { P(5, 17, 6, 5, 27, 11, 1), LEFT | RIGHT, -1 },
};
static const Art SKELETON_ART[] = {
    { 0, F_FRONT, "a9998ba9989a" }, { 0, F_BACK, "988868988689" }, { 0, F_LEFT, "a9998aa99899" }, { 0, F_RIGHT, "<" }, { 0, F_TOP, "8" }, { 0, F_BOT, "6" },
    { 2, F_FRONT, "99aaaa99" "3a3883a3" "aaa88aaa" "31188113" "9aa88aa9" "31188113" "9aa88aa9" "11188111" "11188111" "55555555" "25525552" "12512521" },
    { 2, F_BACK,  "99aaaa99" "3a3993a3" "aaa99aaa" "31199113" "9aa88aa9" "31199113" "9aa88aa9" "11199111" "11188111" "55555555" "55525552" "25512521" },
    { 2, F_LEFT,  "9aa9" "3113" "aaaa" "1111" "aaaa" "1111" "9aa9" "1111" "1111" "5555" "2552" "1251" }, { 2, F_RIGHT, "<" }, { 2, F_BOT, "2" },
    { 3, F_FRONT, "9aabb6a9" "aabb6baa" "abbaa6ba" "a11aa11a" "911aa119" "99a11a99" "9b1b1b19" "88888888" },
    { 3, F_LEFT,  "9aaaaaa9" "aabbbbaa" "abbbbbba" "9abbbbaa" "99aa66a9" "8899aa99" "668899b1" "33666888" }, { 3, F_RIGHT, "<" },
    { 3, F_BACK,  "9aaaaaa9" "aabbbbaa" "abbbbbba" "aabbbbaa" "99aaaa99" "88999988" "66888866" "33666633" },
    { 3, F_TOP,   "9aaaaaa9" "aabbbbaa" "abbbbbba" "abbbbbba" "abbbb6ba" "abbbb66a" "aabbbb6a" "9aabb6a9" }, { 3, F_BOT, "6" },
    { 4, F_LEFT,  "aa99bba99a" "8886998868" }, { 4, F_RIGHT, "<" }, { 4, F_TOP, "aa99bba99b" }, { 4, F_BOT, "8688888868" }, { 4, F_FRONT, "a9" "96" }, { 4, F_BACK, "8" },
    { 6, F_LEFT,  "c7..." "c47.." "c.47." "c..47" "c..77" "c..77" "c..47" "c.47." "c47.." "c7..." }, { 6, F_RIGHT, "<" },
};
#define SKELETON_COLOURS { { 0, 0, 0 }, { 3, 3, 5 }, { 8, 5, 10 }, { 10, 10, 12 }, { 13, 8, 5 }, { 14, 9, 16 }, { 15, 14, 15 }, { 18, 12, 7 }, \
    { 19, 19, 18 }, { 23, 22, 20 }, { 26, 26, 23 }, { 29, 29, 26 }, { 27, 28, 30 } }

/* ---------------------------------------------------------------- the Vampire: a dark red cloak with a high collar, slicked hair,
 * two fangs. Its eyes are holes in the head's paint, filled by a part that glows */
static const Part VAMPIRE_PART[] = {
    { P(-4, 0, -2, 0, 12, 2, 0), ALL, -1 }, { P(0, 0, -2, 4, 12, 2, 0), ALL, 0 },
    { P(-4, 12, -2, 4, 24, 2, 0), ALL & ~UP, -1 }, { P(-4, 24, -4, 4, 32, 4, 0), ALL, -1 },
    { P(-8, 20, -2, -4, 24, 10, 0), ALL, -1 }, { P(4, 20, -2, 8, 24, 10, 0), ALL, 4 },
    { P(-3, 28, 4, 3, 30, 4, 3), FRONT, -1 },
};
static const Art VAMPIRE_ART[] = {
    { 0, F_FRONT, "4444" "4444" "4443" "4443" "4443" "4433" "4433" "4433" "1111" "3131" "1111" "1111" }, { 0, F_BACK, "333333331111" },
    { 0, F_LEFT,  "444443331111" }, { 0, F_RIGHT, "<" }, { 0, F_TOP, "3" }, { 0, F_BOT, "1" },
    { 2, F_FRONT, "65299256" "652cc256" "652cc256" "65233256" "65239256" "65233256" "65239256" "65233256" "65233256" "65444456" "65443456" "25443452" },
    { 2, F_BACK,  "66666666" "65565565" "65565565" "65565565" "65565565" "65565565" "65565565" "65565565" "65565565" "65255256" "55255255" "25225225" },
    { 2, F_LEFT,  "6666" "5565" "5565" "5565" "5565" "5565" "5565" "5565" "5565" "5565" "5525" "2522" }, { 2, F_RIGHT, "<" }, { 2, F_BOT, "3" },
    { 3, F_FRONT, "11111111" "1bb11bb1" "b..bb..b" "b8.bb.8b" "abbaabba" "8abbbba8" "a7e77e7a" "88aaaa88" },
    { 3, F_LEFT,  "11111111" "11111111" "1111c1bb" "1113ccbb" "1111babb" "31111aab" "66511aab" "55558888" }, { 3, F_RIGHT, "<" },
    { 3, F_BACK,  "11111111" "11311311" "11311311" "11311311" "11111111" "11111111" "66666666" "55555555" },
    { 3, F_TOP,   "|11311311" }, { 3, F_BOT, "8" },
    { 4, F_LEFT,  "6666666669cb" "5565555659bb" "5555555559ba" "222222222988" }, { 4, F_RIGHT, "<" },
    { 4, F_TOP,   "6666666669cb" }, { 4, F_BOT, "889222222222" }, { 4, F_FRONT, "cbcb" "bbbb" "abab" "8181" }, { 4, F_BACK, "6552" },
    { 6, F_FRONT, "dd..dd" ".d..d." },
};
#define VAMPIRE_COLOURS { { 0, 0, 0 }, { 3, 2, 5 }, { 7, 1, 4 }, { 5, 5, 9 }, { 8, 8, 13 }, { 12, 2, 6 }, { 17, 3, 7 }, { 18, 6, 9 }, \
    { 16, 14, 18 }, { 22, 16, 6 }, { 21, 19, 22 }, { 25, 23, 25 }, { 28, 27, 28 }, { 31, 4, 3 }, { 31, 31, 31 } }

/* ---------------------------------------------------------------- the spider: bee sized, eight legs cut out of two flat pictures,
 * one seen from above and one from the front. The jungle's is the same picture in gold with dark bands */
static const Part SPIDER_PART[] = {
    { P(-3, 2, -4, 3, 6, 1, 0), ALL, -1 }, { P(-2, 2, 1, 2, 6, 5, 0), ALL & ~BACK, -1 },
    { P(-6, 3, -4, 6, 3, 4, 0), UP | BOTTOM, -1 }, { P(-6, 0, 0, 6, 4, 0, 0), FRONT | BACK, -1 },
};
static const Art SPIDER_ART[] = {
    { 0, F_TOP,   "344443" "466664" "444444" "466664" "344443" }, { 0, F_LEFT, "46464" "36463" "33333" "22222" }, { 0, F_RIGHT, "<" },
    { 0, F_BACK,  "344443" "466664" "334433" "222222" }, { 0, F_FRONT, "3322" }, { 0, F_BOT, "2" },
    { 1, F_FRONT, "3443" "7337" "3663" "2112" }, { 1, F_LEFT, "3333" "3347" "3333" "2222" }, { 1, F_RIGHT, "<" },
    { 1, F_TOP,   "3443" "4554" "4554" "3443" }, { 1, F_BOT, "2" },
    { 2, F_TOP,   "2..........2" ".3........3." "2.3......3.2" ".233....332." "223......322" ".3........3." "2.3......3.2" "2..........2" }, { 2, F_BOT, "<" },
    { 3, F_FRONT, ".33......33." "3..3....3..3" "2..........2" "2..........2" }, { 3, F_BACK, "<" },
};
#define SPIDER_COLOURS { { 0, 0, 0 }, { 2, 2, 4 }, { 5, 4, 5 }, { 7, 6, 7 }, { 10, 8, 8 }, { 13, 11, 10 }, { 15, 7, 7 }, { 29, 5, 4 } }
#define SPIDER_GOLD    { { 0, 0, 0 }, { 3, 2, 2 }, { 8, 6, 3 }, { 16, 12, 4 }, { 21, 17, 5 }, { 26, 22, 9 }, { 6, 4, 3 }, { 29, 5, 4 } }

/* ---------------------------------------------------------------- the bat: wings and ears cut out of flat pictures */
static const Part BAT_PART[] = {
    { P(-2, 2, -2, 2, 6, 2, 0), ALL, -1 }, { P(-2, 6, -1, 2, 9, 2, 0), ALL, -1 },
    { P(-8, 5, -2, 8, 5, 3, 0), UP | BOTTOM, -1 }, { P(-8, 3, 0, 8, 7, 0, 0), FRONT | BACK, -1 }, { P(-2, 9, 0, 2, 11, 0, 1), FRONT | BACK, -1 },
};
static const Art BAT_ART[] = {
    { 0, F_FRONT, "5445" "4554" "3443" "3333" }, { 0, F_BACK, "4433" }, { 0, F_LEFT, "4433" }, { 0, F_RIGHT, "<" }, { 0, F_TOP, "4" }, { 0, F_BOT, "2" },
    { 1, F_FRONT, "4554" "7447" "3663" }, { 1, F_LEFT, "444" "445" "345" }, { 1, F_RIGHT, "<" }, { 1, F_BACK, "443" }, { 1, F_TOP, "5" }, { 1, F_BOT, "3" },
    { 2, F_TOP,   "2...2..22..2...2" "22.222.22.222.22" "2332333223332332" "3333333333333333" ".44444444444444." }, { 2, F_BOT, "<" },
    { 3, F_FRONT, "3..............3" "233..........332" "2323333333333232" "2..22.2..2.22..2" }, { 3, F_BACK, "<" },
    { 4, F_FRONT, "4..4" "6446" }, { 4, F_BACK, "4..4" "4444" },
};
#define BAT_COLOURS { { 0, 0, 0 }, { 3, 2, 3 }, { 6, 4, 4 }, { 8, 6, 5 }, { 11, 8, 6 }, { 14, 10, 8 }, { 18, 11, 11 }, { 24, 4, 4 } }

/* ---------------------------------------------------------------- the Frost Construct: packed snow, a teal scarf, coal buttons, a
 * carved pumpkin with a light in it, twigs for arms */
static const Part FROST_PART[] = {
    { P(-5, 0, -5, 5, 10, 5, 0), ALL, -1 }, { P(-4, 10, -4, 4, 18, 4, 0), ALL & ~BOTTOM, -1 },
    { P(-4, 18, -4, 4, 26, 4, 0), ALL, -1 },
    { P(-10, 13, 0, -4, 18, 0, 1), FRONT | BACK, -1 }, { P(4, 13, 0, 10, 18, 0, 1), FRONT | BACK, -1 },
};
#define SNOWBALL "cddddddddc" "ddeeeeeedd" "deeeeeeeed" "deeeeeeeed" "ddeeeeeddd" "dddddddddd" "cddddddddc" "ccddddddcc" "bccccccccb" "bbccccccbb"
static const Art FROST_ART[] = {
    { 0, F_FRONT, SNOWBALL }, { 0, F_BACK, SNOWBALL }, { 0, F_LEFT, SNOWBALL }, { 0, F_RIGHT, "<" }, { 0, F_BOT, "b" },
    { 0, F_TOP,   "dddddddddd" "dddddddddd" "ddccccccdd" "ddccccccdd" "ddccccccdd" "ddccccccdd" "ddccccccdd" "ddccccccdd" "dddddddddd" "dddddddddd" },
    { 1, F_FRONT, "88888888" "68868868" "dd88eeed" "de68eeed" "de88e1ed" "dd68eedd" "cdddd1dc" "bccccccb" },
    { 1, F_BACK,  "88888888" "68868868" "ddeeeedd" "deeeeeed" "deeeeeed" "ddeeeedd" "cddddddc" "bccccccb" },
    { 1, F_LEFT,  "88888888" "68868868" "ddeeeedd" "deeeeeed" "deeeeeed" "ddeeeedd" "cddddddc" "bccccccb" }, { 1, F_RIGHT, "<" }, { 1, F_TOP, "c" },
    { 2, F_BOT,   "5" }, { 2, F_FRONT, "57999975" "79a99a97" "71f99f17" "71199117" "79a77a97" "71a99a17" "791f1197" "57777775" },
    { 2, F_BACK,  "57999975" "79a99a97" "79a99a97" "79a99a97" "79a99a97" "79a99a97" "79799797" "57777775" },
    { 2, F_LEFT,  "57999975" "79a99a97" "79a99a97" "79a99a97" "79a99a97" "79a99a97" "79799797" "57777775" }, { 2, F_RIGHT, "<" },
    { 2, F_TOP,   "57777775" "79977997" "79997997" "77944977" "77944977" "79979997" "79977997" "57777775" },
    { 3, F_FRONT, "3..3.." ".3.3.." "..33.." "3333.." "...333" }, { 3, F_BACK, "<" },
    { 4, F_FRONT, "..3..3" "..3.3." "..33.." "..3333" "333..." }, { 4, F_BACK, "<" },
};
#undef SNOWBALL
#define FROST_COLOURS { { 0, 0, 0 }, { 3, 2, 4 }, { 8, 5, 4 }, { 13, 9, 7 }, { 8, 13, 5 }, { 15, 7, 4 }, { 5, 14, 16 }, { 21, 11, 4 }, \
    { 9, 20, 21 }, { 26, 15, 5 }, { 30, 20, 8 }, { 20, 22, 27 }, { 24, 26, 29 }, { 28, 29, 30 }, { 31, 31, 31 }, { 31, 27, 12 } }

/* ---------------------------------------------------------------- the Mossback Stag: spots on its sides, a pale rump, antlers cut
 * out of three flat pictures, and a mossy back with a toadstool until it is shorn */
static const Part STAG_PART[] = {
    { P(-5, 11, -8, 5, 19, 7, 0), ALL, -1 }, { P(-3, 17, 7, 3, 23, 13, 0), ALL, -1 },
    { P(-4, 0, 3, -2, 11, 5, 0), ALL, -1 }, { P(2, 0, 3, 4, 11, 5, 0), ALL, 2 },
    { P(-4, 0, -7, -2, 11, -5, 0), ALL, 2 }, { P(2, 0, -7, 4, 11, -5, 0), ALL, 2 },
    { P(-2, 17, 13, 2, 20, 16, 1), ALL & ~BACK, -1 },                                                    /* muzzle */
    { P(-7, 23, 9, 7, 30, 9, 1), FRONT | BACK, -1 },                                                     /* antlers */
    { P(-3, 23, 6, -3, 30, 12, 1), LEFT | RIGHT, -1 }, { P(3, 23, 6, 3, 30, 12, 1), LEFT | RIGHT, 8 },
    { P(-1, 15, -9, 1, 18, -8, 1), ALL & ~FRONT, -1 },                                                   /* tail */
    { P(-5, 19, -7, 5, 20, 6, 1), ALL & ~BOTTOM, -1, ON_MOSS }, { P(-3, 20, 3, -1, 22, 5, 1), ALL & ~BOTTOM, -1, ON_MOSS },
};
static const Art STAG_ART[] = {
    { 0, F_LEFT,  "888888888888888" "88d88d888d88888" "888888d88888888" "78d888888d88877" "777888888888777" "777777777777777" "577777777777755" "5eeeeeeeeeee775" },
    { 0, F_RIGHT, "<" }, { 0, F_TOP, "|88aaaaaa88" }, { 0, F_BOT, "e" },
    { 0, F_FRONT, "8888888888" "8888888888" "877eeee778" "77eeeeee77" "77eeeeee77" "77eeeeee77" "57eeeeee75" "55eeeeee55" },
    { 0, F_BACK,  "8888888888" "88eeeeee88" "8eeeeeeee8" "8eeeeeeee8" "8eeeeeeee8" "78eeeeee87" "7777777777" "5555555555" },
    { 1, F_FRONT, "888888" "1a88a1" "8a88a8" "7a77a7" "777777" "555555" },
    { 1, F_LEFT,  "888888" "7e7881" "8e7888" "877788" "777777" "eee555" }, { 1, F_RIGHT, "<" }, { 1, F_TOP, "|8aaaa8" }, { 1, F_BACK, "887755" }, { 1, F_BOT, "e" },
    { 2, F_FRONT, "87775555322" }, { 2, F_BACK, "77755533322" }, { 2, F_LEFT, "87775555322" }, { 2, F_RIGHT, "<" }, { 2, F_TOP, "7" }, { 2, F_BOT, "2" },
    { 6, F_FRONT, "7227" "7227" "eeee" }, { 6, F_LEFT, "87e" }, { 6, F_RIGHT, "<" }, { 6, F_TOP, "|8aa8" }, { 6, F_BOT, "e" },
    { 7, F_FRONT, "d.d........d.d" "d.d..d..d..d.d" ".dd..d..d..dd." "..dd.d..d.dd.." "...ddd..ddd..." "....d....d...." "....c....c...." }, { 7, F_BACK, "<" },
    { 8, F_LEFT,  "d...d." ".d..d." ".d.d.d" "..dd.d" "..ddd." "...d.." "...c.." }, { 8, F_RIGHT, "<" },
    { 10, F_BACK, "8ee" }, { 10, F_LEFT, "8ee" }, { 10, F_RIGHT, "8ee" }, { 10, F_TOP, "8" }, { 10, F_BOT, "e" },
    { 11, F_TOP,  "...9999..." "..999b999." ".999bbb999" "9999bbb999" "999cc99999" "99cc949999" ".999999bb9" "9949999bbb" "9999b99999"
                  "999bbb9949" ".999b9999." "..999999.." "...99.9..." },
    { 11, F_LEFT, ".9949999499.." }, { 11, F_RIGHT, "..99499999.9." }, { 11, F_FRONT, "...99.9..." }, { 11, F_BACK, "...9949..." },
    { 12, F_FRONT, "66" "ee" }, { 12, F_BACK, "66" "ee" }, { 12, F_LEFT, "e6" "ee" }, { 12, F_RIGHT, "66" "ee" }, { 12, F_TOP, "6e" "66" },
};
#define STAG_COLOURS { { 0, 0, 0 }, { 3, 2, 4 }, { 6, 4, 5 }, { 9, 5, 5 }, { 5, 11, 6 }, { 13, 8, 6 }, { 24, 6, 6 }, { 16, 10, 6 }, \
    { 19, 12, 7 }, { 8, 16, 6 }, { 22, 15, 9 }, { 12, 21, 8 }, { 20, 16, 12 }, { 26, 22, 16 }, { 29, 28, 25 } }

/* ---------------------------------------------------------------- the squid: pale rings on its mantle, an eye on each side */
static const Part SQUID_PART[] = {
    { P(-6, 6, -6, 6, 18, 6, 0), ALL, -1 }, { P(-5, 4, -5, 5, 6, 5, 0), ALL & ~UP, -1 },
    { P(-5, 0, -5, -2, 4, -2, 1), ALL & ~UP, -1 }, { P(2, 0, -5, 5, 4, -2, 1), ALL & ~UP, 2 },
    { P(-5, 0, 2, -2, 4, 5, 1), ALL & ~UP, 2 }, { P(2, 0, 2, 5, 4, 5, 1), ALL & ~UP, 2 },
};
static const Art SQUID_ART[] = {
    { 0, F_LEFT,  "445555555544" "455665555554" "456776555554" "455665555554" "455555555554" "445555558885" "446655558115" "444665558885"
                  "444555555544" "344444455443" "334444444433" "333333333333" }, { 0, F_RIGHT, "<" },
    { 0, F_FRONT, "445555555544" "455556655554" "455567765554" "455556655554" "455555555554" "445565555654" "445676556764" "444565555654"
                  "444455555544" "344444444443" "334444444433" "333333333333" }, { 0, F_BACK, "<" },
    { 0, F_TOP,   "455555555554" "555555555555" "555666666555" "556665566655" "556655556655" "556555555655" "556555555655" "556655556655"
                  "556665566655" "555666666555" "555555555555" "455555555554" }, { 0, F_BOT, "2" },
    { 1, F_LEFT,  "32" }, { 1, F_RIGHT, "32" }, { 1, F_FRONT, "32" }, { 1, F_BACK, "32" }, { 1, F_BOT, "2" },
    { 2, F_FRONT, "444" "374" "444" "373" }, { 2, F_BACK, "444" "374" "444" "373" }, { 2, F_LEFT, "4433" }, { 2, F_RIGHT, "4433" }, { 2, F_BOT, "2" },
};
#define SQUID_COLOURS { { 0, 0, 0 }, { 2, 2, 5 }, { 3, 5, 11 }, { 4, 7, 14 }, { 5, 9, 17 }, { 7, 12, 21 }, { 11, 17, 25 }, { 17, 23, 27 }, { 30, 30, 29 } }

/* ---------------------------------------------------------------- the wolf: a dark saddle, pale legs and belly, amber beside its
 * eyes. Colours 2 to 8 are its fur and take the coat's colour. Sitting it is other boxes, with the same head */
#define WOLF_HEAD(head, snout, tail, ear, collar) \
    { head, F_FRONT,  "554455" "655556" "196691" "777777" "877778" "888888" }, \
    { head, F_LEFT,   "44455" "45556" "55666" "66677" "77788" "78888" }, { head, F_RIGHT, "<" }, \
    { head, F_TOP,    "|544445" }, { head, F_BACK, "445566" }, { head, F_BOT, "8" }, \
    { snout, F_FRONT, "118" }, { snout, F_LEFT, "667" "778" "888" }, { snout, F_RIGHT, "<" }, { snout, F_TOP, "665" }, { snout, F_BOT, "8" }, \
    { tail, F_LEFT,   "8755" "8765" }, { tail, F_RIGHT, "<" }, { tail, F_TOP, "8744" }, { tail, F_BOT, "5678" }, { tail, F_BACK, "8" }, \
    { ear, F_FRONT,   "55" "aa" }, { ear, F_BACK, "4" }, { ear, F_LEFT, "4" }, { ear, F_RIGHT, "4" }, { ear, F_TOP, "5" }, \
    { collar, F_FRONT, "cccccccc" "cccccccc" "bbbddbbb" }, { collar, F_BACK, "ccb" }, { collar, F_LEFT, "ccb" }, { collar, F_RIGHT, "ccb" }, \
    { collar, F_TOP,  "c" }, { collar, F_BOT, "b" }
static const Part WOLF_PART[] = {
    { P(-3, 6, -6, 3, 12, 4, 0), ALL, -1 }, { P(-3, 8, 4, 3, 14, 9, 0), ALL, -1 }, { P(-1, 9, 9, 1, 12, 12, 0), ALL & ~BACK, -1 },
    { P(-3, 0, 2, -1, 6, 4, 0), ALL, -1 }, { P(1, 0, 2, 3, 6, 4, 0), ALL, 3 }, { P(-3, 0, -5, -1, 6, -3, 0), ALL, 3 }, { P(1, 0, -5, 3, 6, -3, 0), ALL, 3 },
    { P(-1, 9, -10, 1, 11, -6, 0), ALL & ~FRONT, -1 },
    { P(-3, 14, 5, -1, 16, 7, 1), ALL & ~BOTTOM, -1 }, { P(1, 14, 5, 3, 16, 7, 1), ALL & ~BOTTOM, 8 },
    { P(-4, 7, 3, 4, 10, 5, 0), ALL, -1, ON_TAME },
};
static const Art WOLF_ART[] = {
    { 0, F_LEFT,  "4444455555" "5444556666" "6555666677" "6666667777" "7777777788" "7788888888" }, { 0, F_RIGHT, "<" },
    { 0, F_TOP,   "344443" "334433" "334433" "334433" "344443" "344443" "444444" "455554" "455554" "555555" }, { 0, F_BOT, "8" },
    { 0, F_FRONT, "567788" }, { 0, F_BACK, "444444" "544445" "666666" "667766" "777777" "788887" },
    { 3, F_FRONT, "667788" }, { 3, F_BACK, "566677" }, { 3, F_LEFT, "667788" }, { 3, F_RIGHT, "<" }, { 3, F_TOP, "5" }, { 3, F_BOT, "3" },
    WOLF_HEAD(1, 2, 7, 8, 10),
};
static const Part SITTING_PART[] = {
    { P(-3, 3, -5, 3, 11, 3, 0), ALL, -1 }, { P(-3, 8, 3, 3, 14, 8, 0), ALL, -1 }, { P(-1, 9, 8, 1, 12, 11, 0), ALL & ~BACK, -1 },
    { P(-3, 0, -6, 3, 3, 3, 0), ALL, -1 }, { P(-3, 0, 3, -1, 8, 5, 0), ALL, -1 }, { P(1, 0, 3, 3, 8, 5, 0), ALL, 4 },
    { P(-1, 0, -9, 1, 2, -5, 0), ALL & ~FRONT, -1 },
    { P(-3, 14, 4, -1, 16, 6, 1), ALL & ~BOTTOM, -1 }, { P(1, 14, 4, 3, 16, 6, 1), ALL & ~BOTTOM, 7 },
    { P(-4, 7, 2, 4, 10, 4, 0), ALL, -1, ON_TAME },
};
static const Art SITTING_ART[] = {
    { 0, F_LEFT,  "34444555" "34445556" "44455666" "44556667" "55566677" "56666777" "66667778" "66677788" }, { 0, F_RIGHT, "<" },
    { 0, F_TOP,   "|433334" }, { 0, F_BOT, "7" }, { 0, F_FRONT, "56777888" }, { 0, F_BACK, "|533335" },
    { 3, F_LEFT,  "556666777" "566667777" "677777888" }, { 3, F_RIGHT, "<" }, { 3, F_TOP, "5" }, { 3, F_BOT, "6" }, { 3, F_FRONT, "778" }, { 3, F_BACK, "567" },
    { 4, F_FRONT, "66677888" }, { 4, F_BACK, "66667777" }, { 4, F_LEFT, "66677788" }, { 4, F_RIGHT, "<" }, { 4, F_TOP, "6" }, { 4, F_BOT, "3" },
    WOLF_HEAD(1, 2, 6, 7, 9),
};
#define WOLF_COLOURS { { 0, 0, 0 }, { 3, 3, 5 }, { 9, 9, 10 }, { 13, 13, 14 }, { 17, 17, 17 }, { 20, 20, 20 }, { 23, 23, 22 }, { 26, 26, 25 }, \
    { 29, 29, 28 }, { 26, 18, 6 }, { 21, 14, 14 }, { 20, 3, 5 }, { 28, 5, 5 }, { 29, 24, 9 } }

/* ---------------------------------------------------------------- the slime: a shine on its corner, a leaf and a pebble inside */
static const Part SLIME_PART[] = { { P(-5, 0, -5, 5, 10, 5, 0), ALL, -1 } };
static const Art SLIME_ART[] = {
    { 0, F_FRONT, "5666666665" "6775555556" "6755555556" "5511551155" "5511551155" "5555555555" "5555115555" "4555555554" "4444444444" "3333333333" },
    { 0, F_LEFT,  "5666666665" "6775555556" "6755555556" "5555584555" "5555884455" "5558845555" "4555455555" "4445554444" "4444444444" "3333333333" },
    { 0, F_RIGHT, "5666666665" "6775555556" "6755555556" "5555555555" "5554445555" "5542224555" "4442224554" "4444444444" "4444444444" "3333333333" },
    { 0, F_BACK,  "5666666665" "6775555556" "6755555556" "5555555555" "5555444555" "5554444555" "4555444554" "4444444444" "4444444444" "3333333333" },
    { 0, F_TOP,   "6666666666" "6777666666" "6776666666" "6766555566" "6665555566" "6665555566" "6665555566" "6666666666" "6666666666" "6666666666" }, { 0, F_BOT, "3" },
};
#define SLIME_COLOURS { { 0, 0, 0 }, { 2, 7, 5 }, { 7, 11, 8 }, { 6, 17, 7 }, { 9, 21, 8 }, { 12, 25, 10 }, { 17, 28, 14 }, { 25, 31, 21 }, { 15, 14, 5 } }

/* ---------------------------------------------------------------- the Ghost: a hooded shroud with nobody in it, two lit eyes,
 * and a hem worn to threads that ends in a wisp. Its sleeves hang; when it wails they lift, and a soul flame grows between them */
static const Part GHOST_PART[] = {
    { P(-4, 23, -4, 4, 32, 4, 0),  ALL, -1 },                  /* 0 hood */
    { P(-5, 13, -3, 5, 23, 3, 0),  ALL, -1 },                  /* 1 shoulders */
    { P(-4, 5, -2, 4, 13, 3, 0),   ALL & ~UP & ~BOTTOM, -1 },  /* 2 hem */
    { P(-2, 0, -4, 2, 6, 0, 0),    ALL & ~BOTTOM, -1 },        /* 3 wisp */
    { P(-3, 27, 4, 3, 29, 5, 3),   FRONT, -1 },                /* 4 eyes, lit from inside */
    { P(-7, 12, -1, -5, 22, 3, 0), ALL, -1, ON_CALM },         /* 5, 6 sleeves, hanging */
    { P(5, 12, -1, 7, 22, 3, 0),   ALL, 5, ON_CALM },
    { P(-7, 19, 0, -5, 23, 10, 0), ALL, -1, ON_ACT },          /* 7, 8 and lifted */
    { P(5, 19, 0, 7, 23, 10, 0),   ALL, 7, ON_ACT },
    { P(-2, 18, 10, 2, 23, 14, 3), ALL, -1, ON_ACT },          /* 9 the flame */
};
static const Art GHOST_ART[] = {
    { 0, F_FRONT, "56677665" "56777765" "57322375" "53211235" "42111124" "42111124" "43111134" "43211234" "44333344" },
    { 0, F_LEFT,  "45566665" "55667776" "55667775" "45566764" "45566653" "44556653" "44555643" "34455543" "33444433" }, { 0, F_RIGHT, "<" },
    { 0, F_BACK,  "56677665" "56777765" "56777765" "55677655" "55667655" "45566554" "45566554" "44555544" "34444443" },
    { 0, F_TOP,   "55666655" "56677665" "56788765" "56788765" "56788765" "56777765" "55777755" "45666654" }, { 0, F_BOT, "2" },
    { 1, F_FRONT, "4566776654" "4567777654" "5566336655" "5656336565" "5565335655" "4565445654" "4556445654" "4556445544" "3456345443" "3445334443" },
    { 1, F_BACK,  "4566776654" "4567777654" "5567777655" "5566776655" "4556766554" "4556665554" "4455655544" "4455655544" "3445554443" "3344544433" },
    { 1, F_LEFT,  "345665" "345665" "455665" "455655" "445655" "445554" "344554" "344544" "334544" "333443" }, { 1, F_RIGHT, "<" },
    { 1, F_TOP,   "|4556666554" }, { 1, F_BOT, "2" },
    { 2, F_FRONT, "34555543" "34565543" "33455543" "33454533" "23454433" "234.4432" "2.3.34.2" "..3..3.." }, { 2, F_BACK, "<" },
    { 2, F_LEFT,  "34554" "34454" "33454" "33443" "23443" "2.343" "..33." "..3.." }, { 2, F_RIGHT, "<" },
    { 3, F_FRONT, "3443" "3443" "2343" "2332" ".32." ".2.." }, { 3, F_BACK, "<" },
    { 3, F_LEFT,  "3443" "3343" "2333" "233." ".32." "..2." }, { 3, F_RIGHT, "<" }, { 3, F_TOP, "3" },
    { 4, F_FRONT, ".b..b." "bc..cb" },
    { 5, F_FRONT, "5665554432" }, { 5, F_BACK, "4555544332" }, { 5, F_LEFT, "4566" "5566" "5566" "5566" "4556" "4555" "3455" "3445" "3344" "2..3" },
    { 5, F_RIGHT, "<" }, { 5, F_TOP, "6" }, { 5, F_BOT, "1" },
    { 7, F_FRONT, "6112" }, { 7, F_BACK, "4" }, { 7, F_LEFT, "4455566667" "4455566667" "3445555664" "..334.45.." }, { 7, F_RIGHT, "<" },
    { 7, F_TOP,   "4455566667" }, { 7, F_BOT, "3" },
    { 9, F_FRONT, "acba" "bccb" "bccb" "abba" "9aa9" }, { 9, F_BACK, "<" }, { 9, F_LEFT, "acba" "bccb" "bccb" "abba" "9aa9" }, { 9, F_RIGHT, "<" },
    { 9, F_TOP,   "abba" "bccb" "bccb" "abba" }, { 9, F_BOT, "9" },
};
#define GHOST_COLOURS { { 0, 0, 0 }, { 2, 3, 6 }, { 10, 11, 16 }, { 16, 18, 23 }, { 20, 22, 26 }, { 24, 26, 29 }, { 27, 28, 30 }, { 29, 30, 31 }, { 31, 31, 31 }, \
    { 5, 17, 21 }, { 9, 24, 26 }, { 18, 31, 30 }, { 28, 31, 31 } }

/* ---------------------------------------------------------------- the Revenant Raider: a soldier long dead, his ash-grey skin
 * cracked over embers, with a rusted half helm and its torn plume, a crimson tabard, one gilt shoulder plate and a notched
 * cleaver. Left alone his arms hang; roused he holds the blade out, and before a blow he lifts it across, over his head */
static const Part RAIDER_PART[] = {
    { P(-4, 0, -2, 0, 12, 2, 0),    ALL & ~UP, -1 }, { P(0, 0, -2, 4, 12, 2, 0), ALL & ~UP, 0 },
    { P(-4, 12, -2, 4, 24, 2, 0),   ALL & ~UP, -1 }, { P(-4, 24, -4, 4, 32, 4, 0), ALL & ~BOTTOM, -1 },
    { P(-8, 12, -2, -4, 24, 2, 0),  ALL, -1 },                 /* 4 left arm */
    { P(-9, 21, -3, -3, 25, 3, 1),  FRONT | BACK | LEFT | UP, -1 },     /* 5 shoulder plate */
    { P(0, 32, -5, 0, 36, 4, 0),    LEFT | RIGHT, -1 },        /* 6 plume */
    { P(4, 12, -2, 8, 24, 2, 0),    ALL, 4, ON_CALM },         /* 7..9 right arm: hanging, held out, raised */
    { P(4, 20, -2, 8, 24, 10, 0),   ALL, -1, ON_ROUSED },
    { P(4, 24, -2, 8, 28, 10, 0),   ALL, 8, ON_ACT },
    { P(6, 12, 1, 6, 18, 12, 0),    LEFT | RIGHT, -1, ON_CALM },        /* 10..12 the cleaver with it; raised, it lies across, so you see it from the front */
    { P(6, 20, 8, 6, 26, 19, 0),    LEFT | RIGHT, 10, ON_ROUSED },
    { P(-5, 28, 10, 6, 34, 10, 0),  FRONT | BACK, -1, ON_ACT },
};
static const Art RAIDER_ART[] = {
    { 0, F_FRONT, "2992" "2992" "2222" "2332" "2662" "2672" "3443" "3443" "3433" "3333" "2332" "1221" }, { 0, F_BACK, "222226633321" },
    { 0, F_LEFT,  "222226443321" }, { 0, F_RIGHT, "<" }, { 0, F_BOT, "1" },
    { 2, F_FRONT, "34666643" "349aa943" "369aa963" "369aaa63" "36b9aa63" "37cb9a73" "36bba963" "2699a962" "22dddd22" "2119a112" "29aaa992" "21919a12" },
    { 2, F_BACK,  "36677663" "36777763" "36777763" "36677663" "36666663" "36677663" "35666653" "25566552" "22dddd22" "29aaaa92" "299aa992" "219a9912" },
    { 2, F_LEFT,  "3663" "3673" "3773" "3763" "3663" "3653" "3653" "2552" "2dd2" "2992" "2992" "2192" }, { 2, F_RIGHT, "<" }, { 2, F_BOT, "1" },
    { 3, F_FRONT, "34444443" "34433443" "23322332" "2cb33bc2" "61122116" "67677676" "5f1ff1f5" "56766765" },
    { 3, F_LEFT,  "33444443" "34444443" "23344332" "23333322" "22356776" "55667776" "55666f1f" "55566766" }, { 3, F_RIGHT, "<" },
    { 3, F_BACK,  "34444443" "34444443" "23344332" "23333332" "22233222" "56677665" "55677655" "55566555" }, { 3, F_TOP, "|34433443" },
    { 4, F_LEFT,  "9aa9" "99a9" "9699" "6766" "6776" "67b6" "6bc6" "66b6" "3443" "3443" "5765" "5665" }, { 4, F_RIGHT, "<" },
    { 4, F_FRONT, "9aa9" "9a99" "6996" "6776" "6776" "6676" "6b76" "6676" "3443" "3333" "6776" "5665" }, { 4, F_BACK, "999666666335" },
    { 4, F_TOP,   "9" }, { 4, F_BOT, "5" },
    { 5, F_FRONT, "ddeedd" "deeeed" "ddeddd" "ddd1dd" }, { 5, F_BACK, "<" }, { 5, F_LEFT, "ddeedd" "deeeed" "dde1dd" "dd1ddd" }, { 5, F_TOP, "|deeeed" },
    { 6, F_LEFT,  "9a..a...." "aa9aa9a.." "9aaaaaa9." "99a9aa9a9" }, { 6, F_RIGHT, "<" },
    { 8, F_LEFT,  "aa9677764477" "9a96677b4476" "999666bc3376" "999556653355" }, { 8, F_RIGHT, "<" },
    { 8, F_TOP,   "aa9677774477" }, { 8, F_BOT, "999555553355" }, { 8, F_FRONT, "6776" "6666" "5665" "5555" }, { 8, F_BACK, "9" },
    { 10, F_LEFT, ".......4fff" ".....44ffff" "...44.4fff." "d.434fff..." "9d33ff....." "99d........" }, { 10, F_RIGHT, "<" },
    { 12, F_FRONT, "fff4......." "ffff44....." ".fff4.44..." "...fff434.d" ".....ff33d9" "........d99" }, { 12, F_BACK, "<" },
};
#define RAIDER_COLOURS { { 0, 0, 0 }, { 3, 3, 4 }, { 6, 6, 8 }, { 10, 10, 12 }, { 15, 15, 17 }, { 10, 9, 10 }, { 14, 12, 12 }, { 18, 16, 15 }, { 22, 20, 18 }, \
    { 12, 3, 4 }, { 19, 5, 5 }, { 27, 10, 3 }, { 31, 22, 7 }, { 16, 11, 3 }, { 24, 18, 6 }, { 24, 26, 27 } }
