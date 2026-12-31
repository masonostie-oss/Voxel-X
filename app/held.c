/* 2.0: what a hand holds (held.h). SPDX-License-Identifier: MIT */
#include "held.h"
#include "move.h"
#include <string.h>

#define DEG(d) ((d) * 65536 / 360)

/* A tool's picture has its handle at the lower left and its head at the upper right. Turned 45 degrees it stands on its
 * handle, and what leads (a pick's point, a saw's teeth, a bow's wood) is at its right: twisted about the handle that side
 * comes ahead, so nothing is ever drawn the wrong way round.
 * grip: the dot the hand closes on, in halves; roll: the picture turned in its own plane; twist: about the handle, 90 is
 * edge ahead; eye: the picture's width in your own hand, 1/100 block; at (right, up, back), lean, yaw, lay: the hand at rest;
 * body: its width in sixteenths seen from outside; ahead: how far the handle leans away from your arm's line, 90 straight
 * ahead of the fist; out: how far in front of the fist's middle, sixteenths; arm: how far that arm is raised */
typedef struct { int8_t grip[2]; int16_t roll, twist, eye, at[3], lean, yaw, lay; int8_t body, side, ahead, out, arm; } Hold;
static const Hold HOLDS[HOLD_KINDS] = {
    [HOLD_PICK]    = { { 6, 26 },  45, 78, 62, { 54, -62, -84 }, -30,  30,  4,  14, 90,  86, 0, 26 },
    [HOLD_SHOVEL]  = { { 6, 26 },  45, 84, 62, { 54, -62, -84 }, -38,  30,  4,  14, 90,  90, 0, 24 },
    [HOLD_SAW]     = { { 8, 24 },  45, 84, 62, { 54, -60, -84 }, -40,  30,  4,  14, 90,  92, 0, 28 },
    [HOLD_SWORD]   = { { 7, 25 },  45, 84, 64, { 54, -60, -84 }, -38,  30,  4,  15, 90,  88, 0, 28 },
    [HOLD_BOW]     = { { 20, 20 }, 45, 84, 62, { 48, -40, -84 },   0,  16,  0,  13, 90,  24, 0, 24 },
    [HOLD_ROD]     = { { 7, 25 },  45, 84, 52, { 48, -54, -84 }, -30,  30,  4,  11, 90,  78, 0, 28 },
    [HOLD_SHEARS]  = { { 8, 16 },  90, 70, 44, { 46, -46, -84 }, -30,  30,  4,   9, 90,  85, 0, 28 },
    [HOLD_UPRIGHT] = { { 16, 27 },  0, 10, 54, { 46, -54, -84 }, -12,  14, -8,  11, 45,  40, 1, 32 },
    [HOLD_THING]   = { { 16, 20 },  0,  0, 40, { 46, -42, -84 },  -8,  22,  0,   8, 30,  30, 3, 30 },
    [HOLD_BLOCK]   = { { 0, 0 },    0,  0, 36, { 52, -46, -88 },   0,   0,  0,   6,  0,   0, 4, 36 } };

int hold_kind(item_t it)
{
    if (it > B_AIR && it < B_COUNT) {
        IconGeom g;
        int s = BLOCKS[it].shape;
        if (it == B_LEVER || it == B_REPEATER || BLOCKS[it].liquid || app_icon_geom(it, &g) != ICON_FLAT) return HOLD_BLOCK;
        return s == SHAPE_CROSS ? HOLD_UPRIGHT : HOLD_THING;
    }
    if (it < I_STICK || it >= I_END) return HOLD_NONE;
    switch (item_info(it)->tool) {
    case TOOL_PICK: return HOLD_PICK;
    case TOOL_SHOVEL: return HOLD_SHOVEL;
    case TOOL_SAW: return HOLD_SAW;
    case TOOL_SWORD: return HOLD_SWORD;
    default: break;
    }
    switch (it) {
    case I_BOW: return HOLD_BOW;
    case I_SHEARS: return HOLD_SHEARS;
    case I_STICK: case I_BONE: case I_ARROW: case I_FLARE: case I_FISHING_ROD: case I_SPYGLASS: case I_FEATHER: case I_AMETHYST_SHARD:
        return HOLD_ROD;
    default: return HOLD_THING;
    }
}

void held_rest(item_t it, fx32 at[3], int32_t turn[3])
{
    const Hold *o = &HOLDS[hold_kind(it)];
    int k;
    if (!o->eye) { at[0] = 2294; at[1] = -2130; at[2] = -2949; turn[0] = turn[1] = turn[2] = 0; return; }   /* the bare hand */
    for (k = 0; k < 3; k++) at[k] = o->at[k] * 4096 / 100;
    turn[0] = DEG(o->lean); turn[1] = DEG(o->yaw); turn[2] = DEG(o->lay);
}

int held_arm(item_t it) { return HOLDS[hold_kind(it)].arm; }

/* (a, b) turned by an angle, a toward b */
static void spin(fx32 *a, fx32 *b, int angle)
{
    fx32 s = fx_sin((uint16_t)angle), c = fx_cos((uint16_t)angle), x = *a, y = *b;
    *a = fx_mul(x, c) - fx_mul(y, s);
    *b = fx_mul(x, s) + fx_mul(y, c);
}

/* a point of the hand's directions (1/4096 of a sixteenth) where your right fist has it, seen from outside: you look along +z
 * there, and your right is -x */
static void to_fist(const Hold *o, int ahead, fx32 p[3], int point)
{
    fx32 y = p[1], z = -p[2];
    spin(&z, &y, DEG(-ahead));
    p[0] = -p[0] - (point ? FXI(6) : 0);
    p[1] = y + (point ? FXI(13) : 0);
    p[2] = z + (point ? FX_ONE / 2 + FXI(o->out) : 0);
}

static void picture(const Hold *o, int place, int tex, Held *h)
{
    static const uint8_t UV[4][2] = { { 0, 16 }, { 16, 16 }, { 16, 0 }, { 0, 0 } };
    HeldQuad *q = &h->q[0];
    int i, body = place == HELD_BODY || place == HELD_DRAWN, twist = body ? o->side : o->twist;
    fx32 dot = body ? o->body * FX_ONE / 16 : place == HELD_DROP ? 102 : o->eye * 4096 / 1600;   /* one dot's width */
    h->n = h->flat = 1;
    q->tex = (int16_t)tex; q->face = 2;
    memcpy(q->uv, UV, sizeof(UV));
    if (place == HELD_DROP) {                         /* upright, a little over the ground */
        for (i = 0; i < 4; i++) { q->q[i][0] = (UV[i][0] - 8) * dot; q->q[i][1] = 1100 - UV[i][1] * dot; q->q[i][2] = dot / 2; }
        h->thick[2] = -dot;
        return;
    }
    for (i = 0; i < 5; i++) {                         /* the corners; then a dot straight through the picture */
        fx32 p[3] = { 0, 0, 0 };
        if (i < 4) {
            p[0] = (UV[i][0] * 2 - o->grip[0]) * dot / 2; p[1] = (o->grip[1] - UV[i][1] * 2) * dot / 2;
            spin(&p[0], &p[1], DEG(o->roll));
        }
        p[2] = i < 4 ? dot / 2 : -dot;
        spin(&p[2], &p[0], DEG(twist));               /* the picture's right side goes ahead, to -z */
        if (body) to_fist(o, place == HELD_DRAWN ? 90 : o->ahead, p, i < 4);
        memcpy(i < 4 ? q->q[i] : h->thick, p, sizeof(p));
    }
}

/* a box in sixteenths, its faces' dots where a block has them; grow: a dot of the picture is 1 / grow of a sixteenth, counted from (at) */
static void box(Held *h, const uint8_t b[6], const uint16_t tex[6], int grow, const uint8_t at[3])
{
    int f, i, lo[3], hi[3], pos[4][3];
    for (i = 0; i < 3; i++) { lo[i] = b[i]; hi[i] = b[3 + i]; }
    for (f = 0; f < 6 && h->n < HELD_QUADS; f++) {
        HeldQuad *q = &h->q[h->n++];
        box_face(f, lo, hi, 0, pos, q->uv);
        q->tex = (int16_t)tex[f]; q->face = (uint8_t)f;
        for (i = 0; i < 4; i++) {
            q->q[i][0] = pos[i][0]; q->q[i][1] = pos[i][1]; q->q[i][2] = pos[i][2];
            if (grow > 1) {
                int u = (pos[i][f < 2 ? 2 : 0] - at[f < 2 ? 2 : 0]) * grow, v = (pos[i][1] - at[1]) * grow;
                q->uv[i][0] = (uint8_t)(u < 0 ? 0 : u > 16 ? 16 : u);
                if (f != 2 && f != 3) q->uv[i][1] = (uint8_t)(v < 0 ? 16 : v > 16 ? 0 : 16 - v);
            }
        }
    }
}

static void block(item_t it, Held *h)
{
    static const uint8_t ZERO[3] = { 0, 0, 0 };
    const BlockInfo *bi = &BLOCKS[it];
    uint16_t tex[6];
    IconGeom g;
    int i, k;
    app_icon_geom(it, &g);
    for (i = 0; i < 6; i++) tex[i] = bi->tex[i];
    if (it == B_LEVER) {                              /* a stick in a cobble foot */
        static const uint8_t FOOT[6] = { 5, 0, 4, 11, 3, 12 }, STICK[6] = { 7, 3, 7, 9, 13, 9 };
        uint16_t c[6], s[6];
        for (i = 0; i < 6; i++) { c[i] = T_COBBLE; s[i] = T_LOG_SIDE; }
        box(h, FOOT, c, 1, ZERO); box(h, STICK, s, 1, ZERO);
    } else if (g.kind == ICON_DOOR) {                 /* both halves, half as large */
        static const uint8_t LOW[6] = { 4, 0, 7, 12, 8, 9 }, TOP[6] = { 4, 8, 7, 12, 16, 9 };
        uint16_t t[6], l[6];
        for (i = 0; i < 6; i++) { l[i] = (uint16_t)g.tex2; t[i] = (uint16_t)g.tex_top; }
        box(h, LOW, l, 2, LOW); box(h, TOP, t, 2, TOP);
    } else if (g.kind == ICON_SIGN) {                 /* its board on its post */
        static const uint8_t BOARD[6] = { 0, 7, 7, 16, 16, 9 }, POST[6] = { 7, 0, 7, 9, 7, 9 };
        uint16_t s[6];
        for (i = 0; i < 6; i++) s[i] = T_LOG_SIDE;
        box(h, BOARD, tex, 1, ZERO); box(h, POST, s, 1, ZERO);
    } else {
        static const uint8_t PLATE[6] = { 0, 0, 0, 16, 4, 16 }, WHOLE[6] = { 0, 0, 0, 16, 16, 16 };
        if (it == B_REPEATER) box(h, PLATE, tex, 1, ZERO);
        else if (g.kind != ICON_BOXES) box(h, WHOLE, tex, 1, ZERO);
        else for (i = 0; i < g.n; i++) {
            uint8_t b[6];
            for (k = 0; k < 6; k++) b[k] = (uint8_t)(g.box[i][k] * 16 / g.unit);
            if (bi->shape == SHAPE_CHEST) tex[4] = T_CHEST_SIDE;
            box(h, b, tex, 1, ZERO);
        }
        if (bi->shape == SHAPE_CHEST) for (i = 0; i < 6; i++) {   /* its latch stands out */
            int pos[4][3], v;
            HeldQuad *q = &h->q[h->n];
            if (!chest_latch(i, 4, 0, pos, q->uv)) continue;
            q->tex = T_CHEST_FRONT; q->face = (uint8_t)i;
            for (v = 0; v < 4; v++) for (k = 0; k < 3; k++) q->q[v][k] = pos[v][k];
            h->n++;
        }
    }
}

const Held *held_shape(item_t it, int place)
{
    static Held kept[HELD_PLACES];
    static item_t of[HELD_PLACES];
    static uint8_t made[HELD_PLACES];
    Held *h = &kept[place];
    const Hold *o;
    int i, k, v, low = 16, high = 0, size;
    if (made[place] && of[place] == it) return h;
    made[place] = 1; of[place] = it;
    memset(h, 0, sizeof(*h));
    h->kind = hold_kind(it);
    o = &HOLDS[h->kind];
    if (h->kind == HOLD_NONE) return h;
    if (h->kind != HOLD_BLOCK) { picture(o, place, it < B_COUNT ? item_icon_tex(it) : -1, h); return h; }
    block(it, h);
    for (i = 0; i < h->n; i++) for (v = 0; v < 4; v++) {
        int y = h->q[i].q[v][1];
        if (y < low) low = y;
        if (y > high) high = y;
    }
    size = place == HELD_DROP ? 25 : o->eye;
    for (i = 0; i < h->n; i++) for (v = 0; v < 4; v++) {
        fx32 *p = h->q[i].q[v];
        for (k = 0; k < 3; k++) p[k] = (p[k] * 2 - (k == 1 ? low + high : 16)) * 2048;   /* about its middle, 1/4096 of a sixteenth */
        if (place != HELD_DROP) spin(&p[2], &p[0], DEG(-45));   /* a corner ahead: its front and its right side show */
        if (place != HELD_BODY) for (k = 0; k < 3; k++) p[k] = p[k] * size / 1600;
        else {                                        /* carried on the fist */
            for (k = 0; k < 3; k++) p[k] = p[k] * o->body / 16;
            spin(&p[2], &p[1], DEG(-o->arm));         /* level, however the arm is */
            p[0] -= FXI(6); p[1] += FXI(12); p[2] += FXI(o->out);
        }
    }
    return h;
}
