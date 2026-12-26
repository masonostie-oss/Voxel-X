/* 1.9.8: painted creatures. A creature with a skin keeps its blocky shape, but its eyes, spots and clothes are painted on one
 * 64 x 32 picture of at most 15 colours in place of being small boxes of their own: fewer faces for the DSi, more to look at.
 * Everything here is only for drawing: nothing in the game reads it. Creatures without a skin yet are drawn as before (mob.c).
 *
 * The art is drawn by hand below, a face at a time, as seen from outside, one letter a texel: 1..9 a..f are the creature's
 * colours, in order from dark to light. Where each face lies on the picture follows from the boxes alone (skin_place), so a
 * skin can be written out as one picture and read back. SPDX-License-Identifier: MIT */
#include "skin.h"
#include <string.h>

#define FACE_ALL 0x3F
#define NO_TOP   (FACE_ALL & ~(1 << F_TOP))
#define NO_BACK  (FACE_ALL & ~(1 << F_BACK))
#define NO_FRONT (FACE_ALL & ~(1 << F_FRONT))
enum { F_BACK, F_FRONT, F_TOP, F_BOT, F_LEFT, F_RIGHT };   /* -z, +z, +y, -y, -x, +x: the order both renderers' box16 has */

/* one face's art. Sides are as you see them when you stand there: on F_LEFT the creature looks to the right, on F_RIGHT to the
 * left; on F_TOP it looks down the page; F_BOT is seen from below, looking up the page */
typedef struct { uint8_t part, face; const char *art; } Art;
/* a part: a box, the faces of it that can ever be seen, and the earlier part whose paint it shares (-1: its own) */
typedef struct { MobBox b; uint8_t faces; int8_t like; } Part;
typedef struct {
    const Part *part; int nparts;
    const Art *art; int nart;
    int8_t legs[4], nlegs;
    uint8_t col[16][3];
} Skin;

#define NA(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define P(x0, y0, z0, x1, y1, z1, detail) { x0, y0, z0, x1, y1, z1, 0, 0, 0, detail }

/* ---------------------------------------------------------------- the cow: chestnut, with cream patches, a blaze down its face
 * and cream socks. Its muzzle, horns and wide-set eyes are where they were as boxes */
static const Part COW_PART[] = {
    { P(-6, 10, -9, 6, 20, 8, 0),   FACE_ALL, -1 },     /* 0 body */
    { P(-4, 14, 8, 4, 22, 14, 0),   FACE_ALL, -1 },     /* 1 head */
    { P(-5, 0, 4, -2, 10, 7, 0),    FACE_ALL, -1 },     /* 2..5 legs, one paint for all */
    { P(2, 0, 4, 5, 10, 7, 0),      FACE_ALL, 2 },
    { P(-5, 0, -8, -2, 10, -5, 0),  FACE_ALL, 2 },
    { P(2, 0, -8, 5, 10, -5, 0),    FACE_ALL, 2 },
    { P(-3, 14, 14, 3, 18, 15, 1),  NO_BACK, -1 },      /* 6 muzzle */
    { P(-5, 22, 10, -4, 25, 11, 1), FACE_ALL, -1 },     /* 7, 8 horns */
    { P(4, 22, 10, 5, 25, 11, 1),   FACE_ALL, 7 },
    { P(-1, 11, -10, 1, 19, -9, 1), NO_FRONT, -1 },     /* 9 tail */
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
    { P(-4, 0, -2, 0, 12, 2, 0),    FACE_ALL, -1 },     /* 0, 1 legs */
    { P(0, 0, -2, 4, 12, 2, 0),     FACE_ALL, -1 },
    { P(-4, 12, -2, 4, 24, 2, 0),   NO_TOP, -1 },       /* 2 body: the head sits on all of its top */
    { P(-4, 24, -4, 4, 32, 4, 0),   FACE_ALL, -1 },     /* 3 head */
    { P(-8, 20, -2, -4, 24, 10, 0), FACE_ALL, -1 },     /* 4, 5 arms */
    { P(4, 20, -2, 8, 24, 10, 0),   FACE_ALL, -1 },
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

static const Skin SKINS[SKIN_N] = {
    { COW_PART, NA(COW_PART), COW_ART, NA(COW_ART), { 2, 3, 4, 5 }, 4, COW_COLOURS },
    { ZOMBIE_PART, NA(ZOMBIE_PART), ZOMBIE_ART, NA(ZOMBIE_ART), { 0, 1 }, 2, ZOMBIE_COLOURS },
};

/* ---------------------------------------------------------------- where each face lies, and the picture */
static int face_w(const MobBox *b, int f) { return f == F_LEFT || f == F_RIGHT ? b->z1 - b->z0 : b->x1 - b->x0; }
static int face_h(const MobBox *b, int f) { return f == F_TOP || f == F_BOT ? b->z1 - b->z0 : b->y1 - b->y0; }

/* Lays a skin's faces on the picture, tallest first, each as high up and then as far left as it fits. The places follow from
 * the boxes and nothing else. 0: they don't all fit */
int skin_place(int k, uint8_t at[SKIN_PARTS][6][2])
{
    const Skin *s = &SKINS[k];
    uint8_t low[SKIN_W];
    int size, part, f, i, x;
    memset(low, 0, sizeof(low));
    memset(at, 0, SKIN_PARTS * 6 * 2);
    for (size = 64 * 64; size > 0; size--)            /* tallest first, then widest, then in the order of the parts */
        for (part = 0; part < s->nparts; part++) {
            const MobBox *b = &s->part[part].b;
            if (s->part[part].like >= 0) continue;
            for (f = 0; f < 6; f++) {
                int w = face_w(b, f), h = face_h(b, f), best = SKIN_H + 1, bx = 0;
                if (!(s->part[part].faces >> f & 1) || h * 64 + w != size) continue;
                for (x = 0; x + w <= SKIN_W; x++) {
                    int y = 0;
                    for (i = 0; i < w; i++) if (low[x + i] > y) y = low[x + i];
                    if (y < best) { best = y; bx = x; }
                }
                if (best + h > SKIN_H) return 0;
                for (i = 0; i < w; i++) low[bx + i] = (uint8_t)(best + h);
                at[part][f][0] = (uint8_t)bx;
                at[part][f][1] = (uint8_t)best;
            }
        }
    for (part = 0; part < s->nparts; part++) if (s->part[part].like >= 0) memcpy(at[part], at[s->part[part].like], 12);
    return 1;
}

static uint8_t place[SKIN_N][SKIN_PARTS][6][2];
static uint8_t placed;
static void place_all(void)
{
    int k;
    if (placed) return;
    for (k = 0; k < SKIN_N; k++) skin_place(k, place[k]);
    placed = 1;
}

/* the picture: a colour number a texel, 0 where nothing lies. The number of faces painted wrongly: must be 0 (test_core) */
int skin_pixels(int k, uint8_t px[SKIN_W * SKIN_H])
{
    const Skin *s = &SKINS[k];
    uint8_t done[SKIN_PARTS];
    int i, x, y, part, bad = 0;
    place_all();
    memset(px, 0, SKIN_W * SKIN_H);
    memset(done, 0, sizeof(done));
    for (i = 0; i < s->nart; i++) {
        const Art *a = &s->art[i];
        const Part *p = &s->part[a->part];
        int w = face_w(&p->b, a->face), h = face_h(&p->b, a->face);
        if ((int)strlen(a->art) != w * h || p->like >= 0 || !(p->faces >> a->face & 1) || done[a->part] >> a->face & 1) { bad++; continue; }
        done[a->part] |= (uint8_t)(1 << a->face);
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
            int c = a->art[y * w + x];
            uint8_t *o = &px[(place[k][a->part][a->face][1] + y) * SKIN_W + place[k][a->part][a->face][0] + x];
            c = c >= '1' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0;
            if (!c || *o) bad++;
            *o = (uint8_t)c;
        }
    }
    for (part = 0; part < s->nparts; part++) if (s->part[part].like < 0 && done[part] != s->part[part].faces) bad++;
    return bad;
}

/* its colours, RGB555 (red lowest); entry 0 is not used. kind: a monster's kind (MONSTER_KIND), in the same shift of colour as
 * mob.c's boxes had. flash: 1 just hit, 2 burning: every skin's colours run from dark to light, so one set serves them all */
void skin_colours(int k, int kind, uint16_t pal[16])
{
    static const int8_t K[4][3] = { { 0, 0, 0 }, { 6, 3, -4 }, { 4, 6, 8 }, { -6, -4, -3 } };
    int i, c;
    for (i = 0; i < 16; i++) {
        pal[i] = 0;
        for (c = 0; c < 3; c++) {
            int v = SKINS[k].col[i][c] + K[i ? kind & 3 : 0][c];
            v = v < 1 ? 1 : v > 31 ? 31 : v;
            pal[i] |= (uint16_t)(v << (c * 5));
        }
    }
}
void skin_flash(int flash, uint16_t pal[16])
{
    int i;
    for (i = 0; i < 16; i++) {
        int r = 17 + i * 14 / 15, g = flash == 2 ? 6 + i * 18 / 15 : 2 + i * 11 / 15, b = flash == 2 ? 1 + i * 7 / 15 : 2 + i * 11 / 15;
        pal[i] = (uint16_t)(r | g << 5 | b << 10);
    }
}

/* how a creature is drawn with its skin: 0 = it has none yet. Legs step as mob.c's do: up to 2 sixteenths forward and back,
 * lifted one as they swing forward, a stride a block */
int skin_look(const Mob *m, SkinLook *l)
{
    const Skin *s;
    int i, step, moving, k;
    switch (m->kind) {
    case MOB_COW: k = SKIN_COW; break;
    case MOB_ZOMBIE: k = SKIN_ZOMBIE; break;
    default: return 0;
    }
    place_all();
    s = &SKINS[k];
    l->skin = (uint8_t)k;
    l->kind = (uint8_t)(k == SKIN_ZOMBIE ? MONSTER_KIND(m) : 0);
    l->flash = (uint8_t)(m->hurt ? 1 : (m->flags & MF_BURNING) ? 2 : 0);
    l->n = (uint8_t)s->nparts;
    moving = (m->b.vx > 200 || m->b.vx < -200 || m->b.vz > 200 || m->b.vz < -200) && m->b.on_ground;
    for (i = 0; i < s->nparts; i++) {
        l->p[i].b = s->part[i].b;
        l->p[i].faces = s->part[i].faces;
        memcpy(l->p[i].uv, place[k][i], 12);
    }
    if (moving) {
        uint16_t ph = (uint16_t)((fx_mul(m->b.x, fx_sin(m->b.yaw)) + fx_mul(m->b.z, fx_cos(m->b.yaw))) * 16);
        fx32 sn = fx_sin(ph);
        int up = fx_cos(ph) > 0;
        step = (sn * 2 + (sn > 0 ? 2048 : -2048)) / 4096;
        for (i = 0; i < s->nlegs; i++) {
            MobBox *b = &l->p[s->legs[i]].b;
            int pair = i == 0 || i == 3, d = pair ? step : -step;
            b->z0 = (int8_t)(b->z0 + d); b->z1 = (int8_t)(b->z1 + d);
            if ((pair ? up : !up) && d) { b->y0 = (int8_t)(b->y0 + 1); b->y1 = (int8_t)(b->y1 + 1); }
        }
    }
    return 1;
}

/* one face's four corners, in the order and winding of the renderers' box16, in sixteenths of a block, and its corners on the
 * picture in sixteenths of a texel (one short of the far edge, so a neighbour's paint never shows) */
void skin_face(const SkinPart *p, int f, int8_t pos[4][3], int16_t uv[4][2])
{
    static const uint8_t cube[6][4][3] = {
        { {0,0,0},{0,1,0},{1,1,0},{1,0,0} }, { {0,0,1},{1,0,1},{1,1,1},{0,1,1} },
        { {0,1,0},{0,1,1},{1,1,1},{1,1,0} }, { {0,0,0},{1,0,0},{1,0,1},{0,0,1} },
        { {0,0,0},{0,0,1},{0,1,1},{0,1,0} }, { {1,0,0},{1,1,0},{1,1,1},{1,0,1} } };
    const MobBox *b = &p->b;
    int w = face_w(b, f), h = face_h(b, f), i;
    for (i = 0; i < 4; i++) {
        const uint8_t *c = cube[f][i];
        int right = f == F_BACK ? !c[0] : f == F_LEFT ? c[2] : f == F_RIGHT ? !c[2] : c[0];
        int down = f == F_TOP ? c[2] : f == F_BOT ? !c[2] : !c[1];
        pos[i][0] = c[0] ? b->x1 : b->x0; pos[i][1] = c[1] ? b->y1 : b->y0; pos[i][2] = c[2] ? b->z1 : b->z0;
        uv[i][0] = (int16_t)(p->uv[f][0] * 16 + (right ? w * 16 - 1 : 0));
        uv[i][1] = (int16_t)(p->uv[f][1] * 16 + (down ? h * 16 - 1 : 0));
    }
}
