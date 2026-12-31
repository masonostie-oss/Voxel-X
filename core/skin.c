/* 1.9.8: painted creatures. A creature with a skin keeps its blocky shape, but its eyes, spots and clothes are painted on one
 * 64 x 32 picture of at most 15 colours in place of being small boxes of their own: fewer faces for the DSi, more to look at.
 * Everything here is only for drawing: nothing in the game reads it. Boats and carts are drawn as before (mob.c).
 *
 * The art (skin_art.h) is drawn by hand, a face at a time, as seen from outside, one letter a texel: 1..9 a..f are the
 * creature's colours, dark ones first, and . is a gap. Where each face lies on the picture follows from the boxes alone
 * (skin_place), so a skin can be written out as one picture and read back. SPDX-License-Identifier: MIT */
#include "skin.h"
#include <string.h>

enum { F_BACK, F_FRONT, F_TOP, F_BOT, F_LEFT, F_RIGHT };   /* -z, +z, +y, -y, -x, +x: the order both renderers' box16 has */
enum { BACK = 1 << F_BACK, FRONT = 1 << F_FRONT, UP = 1 << F_TOP, BOTTOM = 1 << F_BOT, LEFT = 1 << F_LEFT, RIGHT = 1 << F_RIGHT, ALL = 63 };
enum { ON_ALWAYS, ON_SADDLE, ON_TAME, ON_MOSS, ON_CALM, ON_ROUSED, ON_ACT };           /* when a part is there; the last three: at rest, angry, about to strike */
enum { WOOL = 1 };                                         /* and it takes the dye's colour */

/* one face's art. Sides are as you see them when you stand there: on F_LEFT the creature looks to the right, on F_RIGHT to the
 * left; on F_TOP it looks down the page; F_BOT is seen from below, looking up the page. Short ways to write it: one letter
 * fills the face; as many letters as it is high colour a row each; | and one row repeats the row; < is the face across from it,
 * mirrored (F_RIGHT of F_LEFT, F_BACK of F_FRONT, F_BOT of F_TOP) */
typedef struct { uint8_t part, face; const char *art; } Art;
/* a part: a box (a flat one, with no thickness, is a cut-out seen from both sides), the faces of it that can ever be seen, and
 * the earlier part whose paint it shares (-1: its own) */
typedef struct { MobBox b; uint8_t faces; int8_t like; uint8_t when, wool; } Part;
typedef struct {
    const Part *part; int nparts;
    const Art *art; int nart;
    int8_t legs[4]; uint8_t nlegs;
    uint8_t kinds, set;                                    /* how many sets of colours, and whose they are (its own number, mostly) */
    uint8_t col[16][3];
} Skin;

#define NA(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define P(x0, y0, z0, x1, y1, z1, detail) { x0, y0, z0, x1, y1, z1, 0, 0, 0, detail }
#ifdef __GNUC__
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"   /* most parts are always there, and few are wool */
#endif
#include "skin_art.h"
#include "body_art.h"

#define SKIN(name) name##_PART, NA(name##_PART), name##_ART, NA(name##_ART)
static const Skin SKINS[SKIN_N] = {
    { SKIN(COW),      { 2, 3, 4, 5 }, 4, 1, SKIN_COW, COW_COLOURS },
    { SKIN(ZOMBIE),   { 0, 1 }, 2, 4, SKIN_ZOMBIE, ZOMBIE_COLOURS },
    { SKIN(PIG),      { 2, 3, 4, 5 }, 4, 1, SKIN_PIG, PIG_COLOURS },
    { SKIN(SHEEP),    { 2, 3, 4, 5 }, 4, 1, SKIN_SHEEP, SHEEP_COLOURS },
    { SKIN(SHORN),    { 2, 3, 4, 5 }, 4, 1, SKIN_SHEEP, SHEEP_COLOURS },
    { SKIN(CHICKEN),  { 3, 4 }, 2, 1, SKIN_CHICKEN, CHICKEN_COLOURS },
    { SKIN(SKELETON), { 0, 1 }, 2, 4, SKIN_SKELETON, SKELETON_COLOURS },
    { SKIN(VAMPIRE),  { 0, 1 }, 2, 4, SKIN_VAMPIRE, VAMPIRE_COLOURS },
    { SKIN(SPIDER),   { 0 }, 0, 2, SKIN_SPIDER, SPIDER_COLOURS },
    { SKIN(BAT),      { 0 }, 0, 1, SKIN_BAT, BAT_COLOURS },
    { SKIN(FROST),    { 0 }, 0, 1, SKIN_FROST, FROST_COLOURS },
    { SKIN(STAG),     { 2, 3, 4, 5 }, 4, 1, SKIN_STAG, STAG_COLOURS },
    { SKIN(SQUID),    { 0 }, 0, 1, SKIN_SQUID, SQUID_COLOURS },
    { SKIN(WOLF),     { 3, 4, 5, 6 }, 4, 5, SKIN_WOLF, WOLF_COLOURS },
    { SKIN(SITTING),  { 0 }, 0, 5, SKIN_WOLF, WOLF_COLOURS },
    { SKIN(SLIME),    { 0 }, 0, 1, SKIN_SLIME, SLIME_COLOURS },
    { SKIN(GHOST),    { 0 }, 0, 1, SKIN_GHOST, GHOST_COLOURS },
    { SKIN(RAIDER),   { 0, 1 }, 2, 1, SKIN_RAIDER, RAIDER_COLOURS },
    { SKIN(YOU),      { 0 }, 0, 1, SKIN_YOU, YOU_COLOURS },            /* 1.9.8: legs that swing at the hip */
    { GEAR_PART, NA(GEAR_PART), GEAR_ART_ON, NA(GEAR_ART_ON), { 0 }, 0, GEAR_SETS, SKIN_GEAR, { { 0, 0, 0 } } },   /* its colours: GEAR_COL */
};
static const uint8_t GOLD[16][3] = SPIDER_GOLD;

/* what turns, and about which point: a head at its neck, an arm at its shoulder */
#define B(n) (1 << (n))
#define EARS(l, x, y, z) { TURN_EAR_L, { -(x), y, z }, B(l) }, { TURN_EAR_R, { x, y, z }, B((l) + 1) }
static const SkinJoint
    COW_J[]      = { { TURN_HEAD, { 0, 17, 9 }, B(1) | B(6) | B(7) | B(8) }, { TURN_SWAY, { 0, 19, -9 }, B(9) } },
    HUMAN_J[]    = { { TURN_HEAD, { 0, 24, 0 }, B(3) }, { TURN_ARM_L, { -6, 22, 0 }, B(4) }, { TURN_ARM_R, { 6, 22, 0 }, B(5) } },
    BLADE_J[]    = { { TURN_HEAD, { 0, 24, 0 }, B(3) }, { TURN_ARM_L, { -6, 22, 0 }, B(4) }, { TURN_ARM_R, { 6, 22, 0 }, B(5) | B(6) } },
    VAMPIRE_J[]  = { { TURN_HEAD, { 0, 24, 0 }, B(3) | B(6) }, { TURN_ARM_L, { -6, 22, 0 }, B(4) }, { TURN_ARM_R, { 6, 22, 0 }, B(5) } },
    PIG_J[]      = { { TURN_HEAD, { 0, 10, 8 }, B(1) | B(6) | B(7) | B(8) }, EARS(7, 2, 15, 9) },
    SHEEP_J[]    = { { TURN_HEAD, { 0, 16, 8 }, B(1) | B(6) | B(7) | B(8) }, EARS(7, 3, 18, 9) },
    SHORN_J[]    = { { TURN_HEAD, { 0, 16, 7 }, B(1) | B(6) | B(7) }, EARS(6, 3, 18, 8) },
    CHICKEN_J[]  = { { TURN_HEAD, { 0, 9, 4 }, B(1) | B(2) | B(8) }, { TURN_WING_L, { -3, 9, 0 }, B(5) }, { TURN_WING_R, { 3, 9, 0 }, B(6) } },
    SPIDER_J[]   = { { TURN_HEAD, { 0, 4, 2 }, B(1) } },
    FROST_J[]    = { { TURN_HEAD, { 0, 18, 0 }, B(2) }, { TURN_TWIG_L, { -4, 14, 0 }, B(3) }, { TURN_TWIG_R, { 4, 14, 0 }, B(4) } },
    STAG_J[]     = { { TURN_HEAD, { 0, 19, 8 }, B(1) | B(6) | B(7) | B(8) | B(9) }, { TURN_SWAY, { 0, 18, -8 }, B(10) } },
    WOLF_J[]     = { { TURN_HEAD, { 0, 11, 5 }, B(1) | B(2) | B(8) | B(9) }, { TURN_WAG, { 0, 10, -5 }, B(7) }, EARS(8, 1, 14, 6) },
    /* 1.9.8: the Ghost's lifted sleeves and flame, and the Raider's shoulder plate, stay as painted */
    GHOST_J[]    = { { TURN_HEAD, { 0, 23, 0 }, B(0) | B(4) }, { TURN_ARM_L, { -6, 22, 1 }, B(5) }, { TURN_ARM_R, { 6, 22, 1 }, B(6) } },
    RAIDER_J[]   = { { TURN_HEAD, { 0, 24, 0 }, B(3) | B(6) }, { TURN_ARM_L, { -6, 22, 0 }, B(4) },
                     { TURN_ARM_R, { 6, 22, 0 }, B(7) | B(8) | B(9) | B(10) | B(11) | B(12) } },
    YOU_J[]      = { { TURN_HEAD, { 0, 24, 0 }, B(3) }, { TURN_ARM_L, { -6, 22, 0 }, B(4) | B(6) }, { TURN_ARM_R, { 6, 22, 0 }, B(5) | B(7) },
                     { TURN_LEG_L, { -2, 12, 0 }, B(0) }, { TURN_LEG_R, { 2, 12, 0 }, B(1) } },
    GEAR_J[]     = { { TURN_HEAD, { 0, 24, 0 }, B(0) | B(1) }, { TURN_ARM_L, { -6, 22, 0 }, B(3) }, { TURN_ARM_R, { 6, 22, 0 }, B(4) },
                     { TURN_LEG_L, { -2, 12, 0 }, B(5) | B(7) }, { TURN_LEG_R, { 2, 12, 0 }, B(6) | B(8) } },
    SITTING_J[]  = { { TURN_HEAD, { 0, 11, 4 }, B(1) | B(2) | B(7) | B(8) }, { TURN_WAG, { 0, 1, -5 }, B(6) }, EARS(7, 1, 14, 5) };
#define J(k, a) [k] = { a, NA(a) }
static const struct { const SkinJoint *j; int n; } JOINTS[SKIN_N] = {
    J(SKIN_COW, COW_J), J(SKIN_ZOMBIE, HUMAN_J), J(SKIN_PIG, PIG_J), J(SKIN_SHEEP, SHEEP_J), J(SKIN_SHORN, SHORN_J), J(SKIN_CHICKEN, CHICKEN_J),
    J(SKIN_SKELETON, BLADE_J), J(SKIN_VAMPIRE, VAMPIRE_J), J(SKIN_SPIDER, SPIDER_J), J(SKIN_FROST, FROST_J), J(SKIN_STAG, STAG_J),
    J(SKIN_WOLF, WOLF_J), J(SKIN_SITTING, SITTING_J), J(SKIN_GHOST, GHOST_J), J(SKIN_RAIDER, RAIDER_J),
    J(SKIN_YOU, YOU_J), J(SKIN_GEAR, GEAR_J) };

/* ---------------------------------------------------------------- where each face lies, and the picture */
static int face_w(const MobBox *b, int f) { return f == F_LEFT || f == F_RIGHT ? b->z1 - b->z0 : b->x1 - b->x0; }
static int face_h(const MobBox *b, int f) { return f == F_TOP || f == F_BOT ? b->z1 - b->z0 : b->y1 - b->y0; }

/* Lays a skin's faces on the picture, tallest first, each as high up and then as far left as it fits. The places follow from
 * the boxes and nothing else. 0: they don't all fit */
int skin_place(int k, uint8_t at[SKIN_PARTS][6][2])
{
    const Skin *s = &SKINS[k];
    uint8_t low[SKIN_W], done[SKIN_PARTS];
    int part, f, i, x;
    memset(low, 0, sizeof(low));
    memset(done, 0, sizeof(done));
    memset(at, 0, SKIN_PARTS * 6 * 2);
    for (;;) {                                        /* tallest first, then widest, then in the order of the parts */
        int most = 0, p0 = 0, f0 = 0, w, h, best = SKIN_H + 1, bx = 0;
        for (part = 0; part < s->nparts; part++) {
            if (s->part[part].like >= 0) continue;
            for (f = 0; f < 6; f++) if ((s->part[part].faces & ~done[part]) >> f & 1) {
                int size = face_h(&s->part[part].b, f) * 64 + face_w(&s->part[part].b, f);
                if (size > most) { most = size; p0 = part; f0 = f; }
            }
        }
        if (!most) break;
        done[p0] |= (uint8_t)(1 << f0);
        w = face_w(&s->part[p0].b, f0); h = face_h(&s->part[p0].b, f0);
        for (x = 0; x + w <= SKIN_W; x++) {
            int y = 0;
            for (i = 0; i < w; i++) if (low[x + i] > y) y = low[x + i];
            if (y < best) { best = y; bx = x; }
        }
        if (best + h > SKIN_H) return 0;
        for (i = 0; i < w; i++) low[bx + i] = (uint8_t)(best + h);
        at[p0][f0][0] = (uint8_t)bx;
        at[p0][f0][1] = (uint8_t)best;
    }
    for (part = 0; part < s->nparts; part++) if (s->part[part].like >= 0) {
        int o = s->part[part].like;
        memcpy(at[part], at[o], 12);
        if (s->part[part].faces & ~s->part[o].faces & RIGHT) memcpy(at[part][F_RIGHT], at[o][F_LEFT], 2);   /* 1.9.8: a mirrored piece's outside */
    }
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

/* the letter at x, y of a face, by its art's way of writing; 0: the art is not the face's size */
static int art_at(const Skin *s, const Art *a, int w, int h, int x, int y)
{
    int n = (int)strlen(a->art), i;
    if (a->art[0] == '<') {
        static const uint8_t ACROSS[6] = { F_FRONT, 6, 6, F_TOP, 6, F_LEFT };
        for (i = 0; i < s->nart; i++) if (s->art[i].part == a->part && s->art[i].face == ACROSS[a->face] && s->art[i].art[0] != '<')
            return a->face == F_BOT ? art_at(s, &s->art[i], w, h, x, h - 1 - y) : art_at(s, &s->art[i], w, h, w - 1 - x, y);
        return 0;
    }
    if (a->art[0] == '|') return n == w + 1 ? a->art[1 + x] : 0;
    if (n == w * h) return a->art[y * w + x];
    if (n == 1) return a->art[0];
    return n == h ? a->art[y] : 0;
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
        int w = face_w(&p->b, a->face), h = face_h(&p->b, a->face), wrong = 0;
        if (p->like >= 0 || !(p->faces >> a->face & 1) || done[a->part] >> a->face & 1) { bad++; continue; }
        done[a->part] |= (uint8_t)(1 << a->face);
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
            int c = art_at(s, a, w, h, x, y);
            if (c == '.') continue;
            c = c >= '1' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0;
            if (!c || (k == SKIN_GEAR ? c == 15 : !(s->col[c][0] | s->col[c][1] | s->col[c][2]))) wrong = 1;
            px[(place[k][a->part][a->face][1] + y) * SKIN_W + place[k][a->part][a->face][0] + x] = (uint8_t)c;
        }
        bad += wrong;
    }
    for (part = 0; part < s->nparts; part++) if (s->part[part].like < 0 && done[part] != s->part[part].faces) bad++;
    return bad;
}

int skin_kinds(int k) { return SKINS[k].kinds; }
int skin_set(int k) { return SKINS[k].set; }

/* its colours, RGB555 (red lowest); entry 0 is the gap. kind: a monster's kind (MONSTER_KIND), a wolf's coat or the jungle's
 * spider, in the same shifts of colour as mob.c's boxes have */
static const int8_t K[4][3] = { { 0, 0, 0 }, { 6, 3, -4 }, { 4, 6, 8 }, { -6, -4, -3 } };
static const uint8_t COAT[5][3] = { { 25, 25, 25 }, { 31, 30, 24 }, { 8, 8, 9 }, { 18, 12, 7 }, { 26, 21, 13 } };
int skin_tint(int k, int kind, int add[3], int mul[3])
{
    int c, set = SKINS[k].set;
    if (set == SKIN_SPIDER || set >= SKIN_YOU) return 0;
    for (c = 0; c < 3; c++) { add[c] = set == SKIN_WOLF ? 0 : K[kind & 3][c]; mul[c] = set == SKIN_WOLF ? COAT[kind % 5][c] : 25; }
    return 1;
}
void skin_colours(int k, int kind, uint16_t pal[16])
{
    int i, c, set = SKINS[k].set;
    for (i = 0; i < 16; i++) {
        pal[i] = 0;
        for (c = 0; c < 3; c++) {
            int v = set == SKIN_SPIDER && kind ? GOLD[i][c] : set == SKIN_GEAR ? GEAR_COL[kind][i][c] : SKINS[k].col[i][c];
            if (set == SKIN_WOLF) { if (i >= 2 && i <= 8) v = v * COAT[kind][c] / 25; }
            else if (i && set != SKIN_SPIDER && set < SKIN_YOU) v += K[kind & 3][c];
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

/* how a creature is drawn with its skin: 0 = it has none. Legs step up to 2 sixteenths forward and back, lifted one as they
 * swing forward, a stride a block */
int skin_look(const Mob *m, SkinLook *l)
{
    static const uint8_t OF[MOB_KINDS] = {                 /* 0: none, else its skin and one */
        [MOB_COW] = SKIN_COW + 1, [MOB_ZOMBIE] = SKIN_ZOMBIE + 1, [MOB_PIG] = SKIN_PIG + 1, [MOB_SHEEP] = SKIN_SHEEP + 1,
        [MOB_CHICKEN] = SKIN_CHICKEN + 1, [MOB_SKELETON] = SKIN_SKELETON + 1, [MOB_VAMPIRE] = SKIN_VAMPIRE + 1, [MOB_SPIDER] = SKIN_SPIDER + 1,
        [MOB_BAT] = SKIN_BAT + 1, [MOB_FROST] = SKIN_FROST + 1, [MOB_STAG] = SKIN_STAG + 1, [MOB_SQUID] = SKIN_SQUID + 1,
        [MOB_WOLF] = SKIN_WOLF + 1, [MOB_SLIME] = SKIN_SLIME + 1, [MOB_GHAST] = SKIN_GHOST + 1, [MOB_PIGMAN] = SKIN_RAIDER + 1 };
    const Skin *s;
    int i, j, n = 0, step, moving, k = m->kind < MOB_KINDS ? OF[m->kind] - 1 : -1;
    int pose = m->kind == MOB_GHAST ? (GHOST_WAILS(m) ? ON_ACT : ON_CALM) : RAIDER_LIFTS(m) ? ON_ACT : (m->flags & MF_ANGRY) ? ON_ROUSED : ON_CALM;
    if (k < 0) return 0;
    if (k == SKIN_SHEEP && (m->flags & MF_SHEARED)) k = SKIN_SHORN;
    if (k == SKIN_WOLF && (m->flags & MF_SIT)) k = SKIN_SITTING;
    place_all();
    s = &SKINS[k];
    l->skin = (uint8_t)k;
    l->joint = JOINTS[k].j; l->joints = (uint8_t)JOINTS[k].n;
    l->kind = (uint8_t)(k == SKIN_ZOMBIE || k == SKIN_SKELETON || k == SKIN_VAMPIRE ? MONSTER_KIND(m) : k == SKIN_SPIDER ? !!(m->extra & MX_STRIPED)
                        : s->set == SKIN_WOLF && WOLF_COAT(m) < 5 ? WOLF_COAT(m) : 0);
    l->flash = (uint8_t)(m->hurt ? 1 : (m->flags & MF_BURNING) ? 2 : 0);
    l->dye = 0x7FFF;
    if (k == SKIN_SHEEP && m->extra >> 4) {
        const uint8_t *c = WOOL_RGB[m->extra >> 4];
        l->dye = (uint16_t)(c[0] >> 3 | c[1] >> 3 << 5 | c[2] >> 3 << 10);
    }
    moving = (m->b.vx > 200 || m->b.vx < -200 || m->b.vz > 200 || m->b.vz < -200) && m->b.on_ground;
    for (i = 0; i < s->nparts; i++) {                      /* the parts that come and go are last, so legs keep their numbers */
        const Part *p = &s->part[i];
        if ((p->when == ON_SADDLE && !(m->extra & MX_SADDLE)) || (p->when == ON_TAME && !(m->flags & MF_TAMED))
            || (p->when == ON_MOSS && (m->flags & MF_SHEARED)) || (p->when >= ON_CALM && p->when != pose)) continue;
        l->p[n].b = p->b;
        l->p[n].faces = p->faces;
        l->p[n].wool = (uint8_t)(p->wool && !l->flash);
        l->p[n].joint = 0; l->p[n].id = (uint8_t)i;
        for (j = 0; j < l->joints; j++) if (l->joint[j].parts >> i & 1) l->p[n].joint = (uint8_t)(j + 1);   /* an ear is its own, not the head's */
        memcpy(l->p[n].uv, place[k][i], 12);
        n++;
    }
    l->n = (uint8_t)n;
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

/* 1.9.8: you, and the armor on you. What armor hides altogether is left out, for the DSi's sake */
int skin_gear(item_t it, int stage)
{
    if (it == I_GOLD_CROWN) return 6;
    if (it < I_LEATHER_HELMET || it > I_DIAMOND_BOOTS) return 3;
    return it >= I_COPPER_HELMET && it <= I_COPPER_BOOTS && stage > 0 ? 6 + (stage > 3 ? 3 : stage) : (it - I_LEATHER_HELMET) / 4;
}

int skin_you(const uint8_t wear[4], int what, SkinLook *l)
{
    static const uint16_t PIECE[5] = { 255, B(0), B(2) | B(3) | B(4), B(5) | B(6), B(7) | B(8) };
    int k = what ? SKIN_GEAR : SKIN_YOU, i, j, n = 0;
    const Skin *s = &SKINS[k];
    if (what && !wear[what - 1]) return 0;
    place_all();
    memset(l, 0, sizeof(*l));
    l->skin = (uint8_t)k; l->kind = (uint8_t)(what ? wear[what - 1] - 1 : 0); l->dye = 0x7FFF;
    l->joint = JOINTS[k].j; l->joints = (uint8_t)JOINTS[k].n;
    for (i = 0; i < s->nparts; i++) {
        SkinPart *p = &l->p[n];
        int faces = s->part[i].faces;
        if (!((what == 1 && l->kind == 6 ? B(1) : PIECE[what]) >> i & 1)) continue;
        if (!what && i < 2 && wear[3]) faces &= wear[2] ? (i ? LEFT : RIGHT) : ~BOTTOM;
        if (!what && (wear[1] ? i == 2 || i == 4 || i == 5 : i > 5)) continue;
        p->b = s->part[i].b; p->faces = (uint8_t)faces; p->id = (uint8_t)i;
        for (j = 0; j < l->joints; j++) if (l->joint[j].parts >> i & 1) p->joint = (uint8_t)(j + 1);
        memcpy(p->uv, place[k][i], 12);
        n++;
    }
    l->n = (uint8_t)n;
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

int skin_still(int k, int id, SkinPart *p)
{
    if (id >= SKINS[k].nparts) return 0;
    place_all();
    memset(p, 0, sizeof(*p));
    p->b = SKINS[k].part[id].b; p->faces = SKINS[k].part[id].faces; p->id = (uint8_t)id;
    memcpy(p->uv, place[k][id], 12);
    return 1;
}

int skin_turn(const SkinJoint *j, const MobPose *p, int16_t t[3])
{
    t[0] = t[1] = t[2] = 0;
    if (!p) return 0;
    switch (j->what) {
    case TURN_HEAD:   t[0] = p->yaw; t[1] = (int16_t)-p->pitch; break;
    case TURN_ARM_L:  t[1] = (int16_t)-p->arm[0]; t[0] = p->across; break;
    case TURN_ARM_R:  t[1] = (int16_t)-p->arm[1]; break;
    case TURN_LEG_L:  t[1] = (int16_t)-p->leg[0]; break;
    case TURN_LEG_R:  t[1] = (int16_t)-p->leg[1]; break;
    case TURN_WAG:    t[0] = p->tail; break;
    case TURN_SWAY:   t[2] = p->tail; break;
    case TURN_EAR_L:  t[2] = p->ear; break;
    case TURN_EAR_R:  t[2] = (int16_t)-p->ear; break;
    case TURN_WING_L: t[2] = (int16_t)-p->wing; break;
    case TURN_WING_R: t[2] = p->wing; break;
    case TURN_TWIG_L: t[2] = (int16_t)-p->arm[0]; break;
    default:          t[2] = p->arm[1]; break;
    }
    return t[0] || t[1] || t[2];
}

static void spin(fx32 *a, fx32 *b, int angle)              /* a towards b */
{
    fx32 s = fx_sin((uint16_t)angle), c = fx_cos((uint16_t)angle), x = *a, y = *b;
    *a = fx_mul(x, c) - fx_mul(y, s);
    *b = fx_mul(x, s) + fx_mul(y, c);
}

void skin_turned(const SkinLook *l, int joint, const MobPose *p, fx32 at[3])
{
    while (joint) {
        const SkinJoint *j = &l->joint[joint - 1];
        int16_t t[3];
        int k;
        if (skin_turn(j, p, t)) {
            for (k = 0; k < 3; k++) at[k] -= FXI(j->at[k]);
            if (t[2]) spin(&at[0], &at[1], t[2]);
            if (t[1]) spin(&at[1], &at[2], t[1]);
            if (t[0]) spin(&at[2], &at[0], t[0]);
            for (k = 0; k < 3; k++) at[k] += FXI(j->at[k]);
        }
        joint = SKIN_ON_HEAD(j->what) ? 1 : 0;
    }
}
