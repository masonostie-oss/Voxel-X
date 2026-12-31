/* Greedy mesher: merges neighbouring faces that share a texture and light level.
 * SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>
#define GLOW_LV(e) ((e) == 3 ? 6 : 15)   /* 1.9.8: how bright a glowing block itself is drawn: ruby ore (3) only dimly */

void mesh_free(World *w, SecSlot *s)
{
    while (s->mesh) {
        MeshChunk *c = s->mesh;
        s->mesh = c->next;
        c->next = w->free_chunks;
        w->free_chunks = c;
        w->chunks_free++;
    }
    s->quads = 0;
    memset(s->face_at, 0, sizeof(s->face_at));          /* 1.2.4 */
}

static void emit(World *w, SecSlot *s, Quad q)
{
    MeshChunk *c = s->mesh;
    if (!c || c->n == QUADS_PER_CHUNK) {
        c = w->free_chunks;
        if (!c) { w->lost_quads++; return; }
        w->free_chunks = c->next;
        w->chunks_free--;
        c->n = 0;
        c->next = s->mesh;
        s->mesh = c;
    }
    {   /* 0.9.4: field by field: the struct copy was a memcpy call on the DSi (a Quad is 8 bytes on no alignment) */
        Quad *d = &c->q[c->n++];
        d->x = q.x; d->y = q.y; d->z = q.z; d->w = q.w; d->h = q.h; d->face = q.face; d->tex = q.tex; d->light = q.light;
    }
    s->quads++;
}

/* faces: 0 +x, 1 -x, 2 +y, 3 -y, 4 +z, 5 -z. axis order: normal, u, v */
static const uint8_t AXES[6][3] = { {0,2,1}, {0,2,1}, {1,0,2}, {1,0,2}, {2,0,1}, {2,0,1} };
static const int8_t SIGN[6] = { 1, -1, 1, -1, 1, -1 };
/* 1 when u x v points into the block, so the corner order must be reversed */
static const uint8_t FLIP[6] = { 1, 0, 1, 0, 0, 1 };

/* 1.9: which corners of a whole-block face take its width and its height, after FLIP (the loop below, worked out once) */
static const uint8_t CORNER_U[6][4] = { {0,0,1,1}, {0,1,1,0}, {0,0,1,1}, {0,1,1,0}, {0,1,1,0}, {0,0,1,1} };
static const uint8_t CORNER_V[6][4] = { {0,1,1,0}, {0,0,1,1}, {0,1,1,0}, {0,0,1,1}, {0,0,1,1}, {0,1,1,0} };

VX_HOT void quad_corners(const Quad *q, uint8_t pos[4][3], uint8_t uv[4][2])
{
    int f = QUAD_FACE(q), fine = q->face & QUAD_FINE, sc = fine ? 1 : 4;
    if (!fine) {                                      /* 1.9: whole blocks, most faces drawn: the same corners, quicker */
        const uint8_t *a = AXES[f], *cu = CORNER_U[f], *cv = CORNER_V[f];
        int w = QUAD_W(q) * 4, h = QUAD_H(q) * 4, i, top = f == 2 || f == 3;
        uint8_t b[3];
        b[0] = (uint8_t)(q->x * 4); b[1] = (uint8_t)(q->y * 4); b[2] = (uint8_t)(q->z * 4);
        if (SIGN[f] > 0) b[a[0]] = (uint8_t)(b[a[0]] + 4);
        for (i = 0; i < 4; i++) {
            int u = cu[i] ? w : 0, v = cv[i] ? h : 0;
            pos[i][0] = b[0]; pos[i][1] = b[1]; pos[i][2] = b[2];
            pos[i][a[1]] = (uint8_t)(pos[i][a[1]] + u);
            pos[i][a[2]] = (uint8_t)(pos[i][a[2]] + v);
            uv[i][0] = (uint8_t)u;
            uv[i][1] = (uint8_t)(top ? v : h - v);
        }
        return;
    }
    const uint8_t *a = AXES[f];
    int base[3], w = QUAD_W(q) * sc, h = QUAD_H(q) * sc, u0 = 0, v0 = 0, i;
    base[0] = q->x * sc; base[1] = q->y * sc; base[2] = q->z * sc;
    if (!fine && SIGN[f] > 0) base[a[0]] += 4;    /* fine quads already sit on their plane */
    if (fine) { u0 = base[a[1]] & 3; v0 = base[a[2]] & 3; }   /* texture keeps its place in the block */
    for (i = 0; i < 4; i++) {
        int k = FLIP[f] ? (4 - i) & 3 : i;
        int u = (k == 1 || k == 2) ? w : 0;
        int v = (k >= 2) ? h : 0;
        pos[i][0] = (uint8_t)base[0]; pos[i][1] = (uint8_t)base[1]; pos[i][2] = (uint8_t)base[2];
        pos[i][a[1]] = (uint8_t)(pos[i][a[1]] + u);
        pos[i][a[2]] = (uint8_t)(pos[i][a[2]] + v);
        uv[i][0] = (uint8_t)(u0 + u);
        /* side faces: texture row 0 goes at the top of the block */
        uv[i][1] = (uint8_t)((f == 2 || f == 3) ? v0 + v : fine ? 4 - v0 - v + (h > 4 ? (h + 3) / 4 * 4 : 0) : h - v);   /* 1.7.7: a tall
                                                                 * fine face (bamboo) starts whole textures up, never below 0 */
        if (fine && f == 2 && (q->face & ~15)) {     /* 0.9: a rail: its texture turned, and maybe tilted up a block */
            int r = (q->face >> QUAD_ROT_SHIFT) & 3, t;
            while (r--) { t = uv[i][0]; uv[i][0] = uv[i][1]; uv[i][1] = (uint8_t)(4 - t); }
            if ((q->face & QUAD_SLOPE) && ((((q->face >> QUAD_ROT_SHIFT) & 1) ? u == w : v == h) == !!(q->face & QUAD_UP)))
                pos[i][1] = (uint8_t)(pos[i][1] + 4);
        }
        if (f != 2 && f != 3 && (q->face & QUAD_MIRROR)) uv[i][0] = (uint8_t)(4 - uv[i][0]);   /* 1.9.8: a door */
        if (fine && f != 2 && f != 3 && (q->face & QUAD_LEAN) && v == h) {   /* 1.2: a wall torch's top leans out */
            int d = (q->face >> QUAD_LEAN_SHIFT) & 3, ax = d < 2 ? 2 : 0;
            pos[i][ax] = (uint8_t)(pos[i][ax] + ((d & 1) ? -QUAD_LEAN_Q : QUAD_LEAN_Q));
        }
    }
}

void box_face(int f, const int lo[3], const int hi[3], int mirror, int pos[4][3], uint8_t uv[4][2])
{
    const uint8_t *a = AXES[f];
    int i;
    for (i = 0; i < 4; i++) {
        int k = FLIP[f] ? (4 - i) & 3 : i, u = (k == 1 || k == 2) ? hi[a[1]] : lo[a[1]], v = k >= 2 ? hi[a[2]] : lo[a[2]];
        pos[i][a[0]] = f & 1 ? lo[a[0]] : hi[a[0]];
        pos[i][a[1]] = u;
        pos[i][a[2]] = v;
        uv[i][0] = (uint8_t)(mirror && f != 2 && f != 3 ? 16 - u : u);
        uv[i][1] = (uint8_t)(f == 2 || f == 3 ? v : 16 - v);
    }
}

/* ---------------------------------------------------------------- 2.0: chests
 * A chest's picture has its edges at dots 1 and 14 and plain boards between. The half of a large chest is a dot longer
 * than a whole one, so its long faces are drawn in two: from its end to the middle as they are, and from there to its
 * other half with the plain boards (dots CHEST_RUN on), so no edge shows where the halves meet */
#define CHEST_RUN 5
static const uint8_t CHEST_TO[5] = { 6, 1, 0, 5, 4 };   /* CHEST_PAIR_*: the face toward the other half */
void chest_box(int join, uint8_t b[6])
{
    b[0] = b[2] = 1; b[1] = 0; b[3] = b[5] = 15; b[4] = 14;
    if (join == CHEST_PAIR_WEST) b[0] = 0;
    else if (join == CHEST_PAIR_EAST) b[3] = 16;
    else if (join == CHEST_PAIR_NORTH) b[2] = 0;
    else if (join == CHEST_PAIR_SOUTH) b[5] = 16;
}

int chest_part(int f, const int lo[3], const int hi[3], int join, int part, int pos[4][3], uint8_t uv[4][2])
{
    int a = join <= CHEST_PAIR_EAST ? 0 : 2, l[3], h[3], cut, plain, i;
    if (f == CHEST_TO[join] || (part && (!join || AXES[f][0] == a))) return 0;
    for (i = 0; i < 3; i++) { l[i] = lo[i]; h[i] = hi[i]; }
    if (!join || AXES[f][0] == a) { box_face(f, l, h, 0, pos, uv); return 1; }
    if (join == CHEST_PAIR_EAST || join == CHEST_PAIR_SOUTH) { cut = 9; plain = part; }
    else { cut = 7; plain = !part; }
    if (part) { if (l[a] < cut) l[a] = cut; }
    else if (h[a] > cut) h[a] = cut;
    if (l[a] >= h[a]) return 0;
    box_face(f, l, h, 0, pos, uv);
    if (plain) for (i = 0; i < 4; i++) {
        uint8_t *u = &uv[i][(f == 2 || f == 3) && a == 2];
        *u = (uint8_t)(*u + CHEST_RUN - (part ? cut : 0));
    }
    return 1;
}

int chest_latch(int f, int front, int join, int pos[4][3], uint8_t uv[4][2])
{
    int a = front < 2 ? 2 : 0, d = 2 - a, l[3], h[3], i, to = CHEST_TO[join];
    if (join && (to < 2 ? 0 : 2) == d) { if (to == front) return 0; join = 0; to = 6; }   /* a half that looks at the other, or away from it */
    if (f == (front ^ 1) || f == to) return 0;
    l[1] = CHEST_LID - 2; h[1] = CHEST_LID + 2;
    l[d] = front & 1 ? 0 : 15; h[d] = l[d] + 1;
    l[a] = !join ? 6 : to & 1 ? 0 : 14; h[a] = !join ? 10 : l[a] + 2;
    box_face(f, l, h, 0, pos, uv);
    for (i = 0; i < 4; i++) {                         /* its picture is the middle of the chest's front */
        int along = pos[i][a] + (!join ? 0 : to & 1 ? 8 : -8), deep = pos[i][d] - l[d];
        uv[i][0] = (uint8_t)(f >> 1 == a >> 1 ? 6 + deep : along);
        uv[i][1] = (uint8_t)(f == 2 || f == 3 ? 4 + deep : 16 - pos[i][1]);
    }
    return 1;
}

static const uint8_t CHEST_FRONTS[4] = { 0, 1, 4, 5 };
/* a chest quad's upper four bits: on a body face 0, or 1 + (join - 1) * 2 + part; on the latch its front and which half */
void chest_corners(const Quad *q, uint16_t pos[4][3], uint8_t uv[4][2])
{
    int f = QUAD_FACE(q), n = q->face >> 4, p[4][3], i, k, c[3];
    c[0] = q->x; c[1] = q->y; c[2] = q->z;
    if (!(f & 1)) c[f >> 1] -= 4;                     /* back from the far side's plane to the cell's corner */
    if (QUAD_TEX(q) == T_CHEST_FRONT) {
        static const uint8_t J[2][3] = { { CHEST_PAIR_NONE, CHEST_PAIR_SOUTH, CHEST_PAIR_NORTH }, { CHEST_PAIR_NONE, CHEST_PAIR_EAST, CHEST_PAIR_WEST } };
        chest_latch(f, CHEST_FRONTS[n & 3], J[(n & 3) >> 1][n >> 2], p, uv);
    } else {
        uint8_t b[6];
        int join = n ? (n + 1) >> 1 : 0, lo[3], hi[3];
        chest_box(join, b);
        for (i = 0; i < 3; i++) { lo[i] = b[i]; hi[i] = b[3 + i]; }
        chest_part(f, lo, hi, join, n ? (n - 1) & 1 : 0, p, uv);
    }
    for (i = 0; i < 4; i++) for (k = 0; k < 3; k++) pos[i][k] = (uint16_t)(c[k] * 4 + p[i][k]);
}

/* fewer light levels merge into bigger quads (lean mesh, for the DS) */
/* a mesh key: a face is here, it is the top of thin snow, its light, its texture */
#define KEY_ON   0x80000u
#define KEY_SNOW 0x40000u
#define KEY_LIGHT 10                      /* where the light starts */
typedef char tex_fits_mesh_key[T_COUNT <= TEX_MAX && TEX_MAX == 1 << KEY_LIGHT ? 1 : -1];   /* 1.9.8: 10 bits of texture (9 from 1.3.1, 8 in 1.3, 6 to
                                                             * 1.2.5), so a whole cube may use any texture and still merge */

static uint8_t lean_level(int l)
{
    return (uint8_t)(!l ? 0 : l > 10 ? 15 : l > 5 ? 9 : 4);
}

/* 0.7.2: which sides a wire joins: another wire beside it (or a step up or down), or a redstone part. A wire joined
 * on one side, or two facing sides, runs straight through; on none it shows a cross. Bits: 1 north, 2 south, 4 west, 8 east */
static int wire_joins(int id)
{
    int b = state_base((bid_t)id);
    return b == B_WIRE || b == B_REDSTONE_TORCH || b == B_LEVER || IS_BUTTON(b) || IS_PLATE(b) || b == B_REPEATER
        || b == B_DETECTOR_RAIL;                     /* 0.9 */
}

static int wire_mask(const bid_t *blk, int p)
{
    static const int SIDE[4] = { -18, 18, -1, 1 };
    int i, m = 0, open_up = !BLOCKS[blk[p + 324]].opaque;
    for (i = 0; i < 4; i++) {
        int q = p + SIDE[i];
        if (wire_joins(blk[q]) || (!BLOCKS[blk[q]].opaque && state_base(blk[q - 324]) == B_WIRE)
            || (open_up && state_base(blk[q + 324]) == B_WIRE)) m |= 1 << i;
    }
    if (!m) return 15;
    if (!(m & 12)) m |= 3;
    if (!(m & 3)) m |= 12;
    return m;
}

/* 0.9.4: n words set to 0 by hand. GCC turns a plain clearing loop back into a memset call, and on the DSi the
 * library's memset went a byte at a time (about 40,000 instructions a section for the mesher's bit rows) */
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("no-tree-loop-distribute-patterns")))
#endif
static void zero_words(uint32_t *p, int n)
{
    for (; n >= 4; n -= 4, p += 4) { p[0] = 0; p[1] = 0; p[2] = 0; p[3] = 0; }
    for (; n > 0; n--) *p++ = 0;
}

#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("no-tree-loop-distribute-patterns")))
#endif
static void zero_u16(uint16_t *p, int n)        /* 0.9.4: the same for 16-bit rows (each array keeps its own type) */
{
    for (; n >= 4; n -= 4, p += 4) { p[0] = 0; p[1] = 0; p[2] = 0; p[3] = 0; }
    for (; n > 0; n--) *p++ = 0;
}

/* 0.8.2: the lowest set bit's place; bits is never 0 */
static int low_bit(uint32_t bits)
{
#if defined(__thumb__) && !defined(__thumb2__)
    /* 0.9.1: the DSi's Thumb code has no count-zeros instruction (__builtin_ctz was a library call): the lowest bit
     * alone, times a de Bruijn number, gives a different top 5 bits for each place */
    static const uint8_t PLACE[32] = { 0, 1, 28, 2, 29, 14, 24, 3, 30, 22, 20, 15, 25, 17, 4, 8,
                                       31, 27, 13, 23, 21, 19, 16, 7, 26, 12, 18, 6, 11, 5, 10, 9 };
    return PLACE[((bits & (0u - bits)) * 0x077CB531u) >> 27];
#elif defined(__GNUC__)
    return __builtin_ctz(bits);
#else
    int i = 0;
    while (!(bits & 1)) { bits >>= 1; i++; }
    return i;
#endif
}

/* slabs, stairs, doors, plants and flowing liquids: each face of each box, in quarter blocks. A face on
 * the edge of the cell is hidden by an opaque neighbour (or the same liquid); faces inside are always drawn */
/* 1.9.8: a door's picture has its handle at the right (x 12, 13 of 16). Half the ways a door can stand have the hinge at
 * that side, so there it's turned round: facing north both shut and open, facing east shut, facing west open */
int door_mirrored(bid_t id)
{
    const char *p = BLOCKS[id].props, *o;
    if (!p || !IS_DOOR(state_base(id)) || strncmp(p, "facing=", 7)) return 0;
    o = strstr(p, "open=true");
    return p[7] == 'n' || (p[7] == 'e' && !o) || (p[7] == 'w' && o);
}

static uint32_t mesh_serial;            /* never repeats, even across worlds (1.9.8: mesh_put_back's too) */
uint8_t mesh_light(const World *w, uint8_t l) { return w->lean_mesh ? (uint8_t)(lean_level(l >> 4) << 4 | lean_level(l & 15)) : l; }
static uint8_t cell_light(const World *w, uint8_t l) { return mesh_light(w, l); }   /* 1.7.7: a plant cell's light as the mesh keeps it */

/* 2.0: a chest's faces, and its latch's. All but the bottom are inside its cell, so they always show */
static void chest_quads(World *w, SecSlot *s, const bid_t *blk, int p, int x, int y, int z, uint8_t l)
{
    static const int16_t BESIDE[4] = { -1, 1, -18, 18 };   /* CHEST_PAIR_WEST and on */
    const BlockInfo *bi = &BLOCKS[blk[p]];
    int f, k, join = 0, front = 4, i, along, pos[4][3];
    uint8_t uv[4][2], b[6];
    int lo[3], hi[3];
    Quad q;
    if (state_base(blk[p]) == B_CHEST) for (k = 0; k < 4 && !join; k++) if (state_base(blk[p + BESIDE[k]]) == B_CHEST) join = 1 + k;
    for (f = 0; f < 6; f++) if (bi->tex[f] == T_CHEST_FRONT) front = f;
    along = !join || (CHEST_TO[join] < 2) == (front < 2) ? 0 : CHEST_TO[join] & 1 ? 2 : 1;   /* the latch: whole, or half toward the high or the low side */
    chest_box(join, b);
    for (i = 0; i < 3; i++) { lo[i] = b[i]; hi[i] = b[3 + i]; }
    q.light = l;
    for (f = 0; f < 6; f++) {
        q.x = (uint8_t)(x * 4 + (f == 0 ? 4 : 0)); q.y = (uint8_t)(y * 4 + (f == 2 ? 4 : 0)); q.z = (uint8_t)(z * 4 + (f == 4 ? 4 : 0));
        if (f != 3 || !BLOCKS[blk[p - 324]].opaque) for (k = 0; k < 2; k++) {
            if (!chest_part(f, lo, hi, join, k, pos, uv)) continue;
            q.w = q.h = 4;
            q.face = (uint8_t)(f | QUAD_FINE | (join ? 1 + (join - 1) * 2 + k : 0) << 4);
            quad_tex_set(&q, f == 2 || f == 3 ? T_CHEST_TOP : T_CHEST_SIDE);
            emit(w, s, q);
        }
        if ((f == front || !w->lean_mesh) && chest_latch(f, front, join, pos, uv)) {   /* small screens: its face only */
            q.w = q.h = 4;
            q.face = (uint8_t)(f | QUAD_FINE | ((front < 2 ? front : front - 2) | along << 2) << 4);
            quad_tex_set(&q, T_CHEST_FRONT);
            emit(w, s, q);
        }
    }
}

static void shaped_pass(World *w, SecSlot *s, const bid_t *blk, const uint8_t *lit, const uint32_t shp[18][18])
{
    static const int STRIDE[3] = { 1, 18 * 18, 18 };
    uint8_t rail[8][6], back[10], corner[3][6];
    const uint8_t *box[10];
    int x, y, z, f, i, nbox, run;
    /* 0.9.4: only the cells the face search marked as shaped (rows of bits, lowest x first: the same order as the
     * full walk over 4,096 cells it replaces); boxes are pointed at, not copied (each copy was a library call) */
    for (y = 0; y < 16; y++) for (z = 0; z < 16; z++) {
      uint32_t row = shp[y + 1][z + 1] >> 1 & 0xFFFFu;
      for (; row; row &= row - 1) {
        int p, cell[3];
        const BlockInfo *bi;
        const Shape *sh;
        uint8_t l;
        x = low_bit(row);
        p = (y + 1) * 324 + (z + 1) * 18 + x + 1;
        bi = &BLOCKS[blk[p]];
        sh = &SHAPES[bi->shape];
        l = lit[p];
        if (bi->emit) l |= GLOW_LV(bi->emit);
        if (w->lean_mesh) l = (uint8_t)(lean_level(l >> 4) << 4 | lean_level(l & 15));
        if (bi->shape == SHAPE_CHEST) { chest_quads(w, s, blk, p, x, y, z, l); continue; }   /* 2.0 */
        cell[0] = x; cell[1] = y; cell[2] = z;
        run = 1;
        if (blk[p] == B_BAMBOO) {                       /* 1.7.7: a bamboo stem as one tall face a side, not one a block */
            if (y > 0 && blk[p - 324] == B_BAMBOO && cell_light(w, lit[p - 324]) == l) continue;   /* drawn from below */
            while (y + run < 16 && blk[p + 324 * run] == B_BAMBOO && cell_light(w, lit[p + 324 * run]) == l) run++;
        }
        nbox = sh->n;
        for (i = 0; i < sh->n; i++) { box[i] = sh->box[i]; back[i] = 6; }
        if (stairs_shaped(bi->shape)) {                 /* 1.4.1: stairs turn their corners by the stairs beside them */
            bid_t s4[4];
            s4[0] = blk[p + 1]; s4[1] = blk[p - 1]; s4[2] = blk[p + 18]; s4[3] = blk[p - 18];
            nbox = stairs_boxes(blk[p], s4, corner);
            for (i = 0; i < nbox; i++) { box[i] = corner[i]; back[i] = 6; }
        } else if (bi->shape == SHAPE_FENCE || bi->shape == SHAPE_WALL || bi->shape == SHAPE_BARS) {
            /* 0.8: two rails toward each fence or solid block beside it. 1.4: a wall's arm, 3/4 high, toward each wall,
             * bars or block; iron bars draw a half plane toward each side they join, or stand crossed alone */
            static const int8_t SIDE[4] = { 1, -1, 18, -18 };
            static const uint8_t RAIL[4][6] = { { 3, 0, 1, 4, 0, 3 }, { 0, 0, 1, 1, 0, 3 }, { 1, 0, 3, 3, 0, 4 }, { 1, 0, 0, 3, 0, 1 } };
            static const uint8_t PANE[4][6] = { { 2, 0, 2, 4, 4, 2 }, { 0, 0, 2, 2, 4, 2 }, { 2, 0, 2, 2, 4, 4 }, { 2, 0, 0, 2, 4, 2 } };
            static const uint8_t BACK[4] = { 1, 0, 5, 4 };   /* the rail's end against the post is not drawn */
            int k, h, joined = 0;
            for (k = 0; k < 4; k++) {
                if (!shape_joins(bi->shape, blk[p + SIDE[k]], k)) continue;
                if (bi->shape == SHAPE_BARS) {
                    if (!joined) nbox = 0;                  /* joined somewhere: halves only, not the cross */
                    box[nbox] = PANE[k]; back[nbox++] = 6;
                } else for (h = 0; h < (bi->shape == SHAPE_FENCE ? 2 : 1); h++, nbox++) {
                    uint8_t *r = rail[nbox - sh->n];
                    int m;
                    for (m = 0; m < 6; m++) r[m] = RAIL[k][m];
                    if (bi->shape == SHAPE_FENCE) { r[1] = (uint8_t)(1 + 2 * h); r[4] = (uint8_t)(2 + 2 * h); }
                    else r[4] = 3;
                    box[nbox] = r;
                    back[nbox] = BACK[k];
                }
                joined = 1;
            }
        } else if (bi->shape == SHAPE_GATE_X || bi->shape == SHAPE_GATE_Z) {   /* 1.4: a shut gate: two stiles, two rails */
            static const uint8_t FRAME[2][4][6] = {
                { { 0, 1, 1, 1, 4, 3 }, { 3, 1, 1, 4, 4, 3 }, { 1, 1, 1, 3, 2, 3 }, { 1, 3, 1, 3, 4, 3 } },
                { { 1, 1, 0, 3, 4, 1 }, { 1, 1, 3, 3, 4, 4 }, { 1, 1, 1, 3, 2, 3 }, { 1, 3, 1, 3, 4, 3 } } };
            int g = bi->shape == SHAPE_GATE_Z;
            for (nbox = 0; nbox < 4; nbox++) { box[nbox] = FRAME[g][nbox]; back[nbox] = 6; }
        }
        for (i = 0; i < nbox; i++) {
            const uint8_t *b = box[i];
            for (f = 0; f < 6; f++) {
                const uint8_t *a = AXES[f];
                int plane = SIGN[f] > 0 ? b[3 + a[0]] : b[a[0]], edge = SIGN[f] > 0 ? plane == 4 : plane == 0;
                int pos[3], t9;
                Quad q;
                const BlockInfo *nb = &BLOCKS[blk[p + STRIDE[a[0]] * SIGN[f]]];
                if (edge && (nb->opaque || (bi->liquid && nb->liquid == bi->liquid))) continue;
                if (f == back[i] || (edge && (bi->shape == SHAPE_FENCE || bi->shape == SHAPE_WALL) && nb->shape == bi->shape)) continue;   /* 1.4: any wood */
                if (edge && bi->shape == SHAPE_LAYER && nb == bi && f != 2) continue;   /* snow beside snow: no walls */
                if (bi->shape == SHAPE_LAYER && (f == 2 || w->lean_mesh) && blk[p - 324] != B_AIR && !BLOCKS[blk[p - 324]].shape)
                    continue;    /* its top was drawn with the block under it; small screens draw it flat, with no sides */
                if (b[3 + a[1]] == b[a[1]] || b[3 + a[2]] == b[a[2]]) continue;   /* the edge-on side of a flat plane */
                pos[a[0]] = cell[a[0]] * 4 + plane;
                pos[a[1]] = cell[a[1]] * 4 + b[a[1]];
                pos[a[2]] = cell[a[2]] * 4 + b[a[2]];
                q.x = (uint8_t)pos[0]; q.y = (uint8_t)pos[1]; q.z = (uint8_t)pos[2];
                q.w = (uint8_t)(b[3 + a[1]] - b[a[1]]); q.h = (uint8_t)(b[3 + a[2]] - b[a[2]] + (a[2] == 1 ? 4 * (run - 1) : 0));
                q.face = (uint8_t)(f | QUAD_FINE);
                t9 = bi->tex[f];
                if (bi->shape == SHAPE_FLAT && (t9 == T_WIRE_OFF || t9 == T_WIRE_ON))
                    t9 = (t9 == T_WIRE_ON ? T_WIRE_J_ON : T_WIRE_J_OFF) + wire_mask(blk, p);
                quad_tex_set(&q, t9);                       /* 1.3.1: after w and h, which keep its top bits */
                if (f == 2 && t9 >= T_RAIL && t9 <= T_DETECTOR_RAIL_ON) {   /* 0.9: turn (and tilt) a rail to its shape */
                    static const uint8_t RAIL_FACE[10] = { 0, 16, 16 | QUAD_SLOPE | QUAD_UP, 16 | QUAD_SLOPE, QUAD_SLOPE,
                                                           QUAD_SLOPE | QUAD_UP, 0, 16, 32, 48 };
                    q.face = (uint8_t)(q.face | RAIL_FACE[bi->level % 10]);
                }
                if (bi->shape >= SHAPE_TORCH_S && bi->shape <= SHAPE_TORCH_W)   /* 1.2: both planes lean out together */
                    q.face = (uint8_t)(q.face | QUAD_LEAN | (bi->shape - SHAPE_TORCH_S) << QUAD_LEAN_SHIFT);
                if (bi->shape >= SHAPE_PANEL_Z0 && bi->shape <= SHAPE_PANEL_X3 && f != 2 && f != 3 && door_mirrored(blk[p]))
                    q.face = (uint8_t)(q.face | QUAD_MIRROR);      /* 1.9.8 */
                q.light = l;
                if (bi->opaque) {
                    /* 0.8.1: a whole cube drawn as a shape (spruce planks, ore blocks) holds no light of its own;
                     * each face takes the light of the cell it faces, as plain cubes do, or it draws black */
                    uint8_t fl = lit[p + STRIDE[a[0]] * SIGN[f]];
                    if (bi->emit) fl |= GLOW_LV(bi->emit);
                    if (w->lean_mesh) fl = (uint8_t)(lean_level(fl >> 4) << 4 | lean_level(fl & 15));
                    q.light = fl;
                }
                emit(w, s, q);
            }
        }
      }
    }
}

/* 0.9.1: a row of 16 blocks and their light copied by hand. On the DSi each memcpy here was a library call (two a row,
 * about 650 a section) costing more than the 16 copies, at an odd place in the shell that rules out word copies. */
/* 1.6.1: a row of 16 cells (x 0 to 15) of a packed section, from cell i */
static void copy_row(bid_t *b, uint8_t *l, const Section *s, int i0)
{
    int i;
    switch (s->bpb) {
    case 0: for (i = 0; i < 16; i++) b[i] = s->one; break;
    case 4: for (i = 0; i < 16; i += 2) { int v = s->bits[(i0 + i) >> 1]; b[i] = s->pal16[v & 15]; b[i + 1] = s->pal16[v >> 4]; } break;
    case 8: for (i = 0; i < 16; i++) b[i] = s->pal[s->bits[i0 + i]]; break;
    default: for (i = 0; i < 16; i++) b[i] = s->wide[(i0 + i) >> 11][(i0 + i) & 2047];
    }
    if (s->light) for (i = 0; i < 16; i++) l[i] = s->light[i0 + i];
    else for (i = 0; i < 16; i++) l[i] = s->light_one;
}

/* 1.6.1: a section's blocks as one array (unpacked into a buffer that the next call reuses) */
static const bid_t *sec_blocks(const SecSlot *s)
{
    static bid_t b[SEC_CELLS];
    sec_unpack(&s->s, b);
    return b;
}

static int shell_y0 = 0, shell_y1 = WORLD_H;        /* 1.6.2: the height of the world being meshed */
static void shell_cell(Column *nb[3][3], int x, int wy, int z, bid_t *b, uint8_t *l)
{
    const Column *k;
    int i;
    if (wy < shell_y0) { *b = B_BEDROCK; *l = 0; return; }
    if (wy >= shell_y1) { *b = B_AIR; *l = 0xF0; return; }
    k = nb[z < 0 ? 0 : z > 15 ? 2 : 1][x < 0 ? 0 : x > 15 ? 2 : 1];
    if (!k) { *b = B_BEDROCK; *l = 0xF0; return; }   /* unloaded counts as solid, lit by the sky */
    i = CIDX(x & 15, wy & 15, z & 15);
    *b = sec_get(&k->sec[wy >> 4]->s, i);
    *l = sec_light_get(&k->sec[wy >> 4]->s, i);
}

/* 0.8.2: a whole shell row (x from -1 to 16) at once: the 16 middle cells all come from one column, so they are
 * copied, not looked up one by one. The same values shell_cell gives. */
static void shell_row(Column *nb[3][3], int wy, int z, bid_t *b, uint8_t *l)
{
    const Column *k;
    int i;
    shell_cell(nb, -1, wy, z, &b[0], &l[0]);
    shell_cell(nb, 16, wy, z, &b[17], &l[17]);
    k = nb[z < 0 ? 0 : z > 15 ? 2 : 1][1];
    if (wy < shell_y0 || wy >= shell_y1 || !k) {
        bid_t fb = wy < shell_y0 ? B_BEDROCK : wy >= shell_y1 ? B_AIR : B_BEDROCK;
        uint8_t fl = (uint8_t)(wy < shell_y0 ? 0 : 0xF0);
        for (i = 1; i <= 16; i++) { b[i] = fb; l[i] = fl; }
        return;
    }
    copy_row(&b[1], &l[1], &k->sec[wy >> 4]->s, CIDX(0, wy & 15, z & 15));
}

/* 0.7.5: the cave-culling graph. Cells that are not whole opaque cubes are open; a flood fill over them finds
 * which faces each open region touches, and every face a region touches is joined to every other face it does. */
static uint8_t open_done[SEC_CELLS];
static int mark_solid(const SecSlot *s)
{
    const bid_t *b = sec_blocks(s);
    int i, solid = 0;
    for (i = 0; i < SEC_CELLS; i++) {
        open_done[i] = (uint8_t)((BLOCK_FL[b[i]] >> 5) & 1);   /* 0.8.2: BFL_CUBE, from the table */
        solid += open_done[i];
    }
    return solid;
}
static int flood_faces(int start)          /* faces the open region holding start touches; marks it done */
{
    static uint16_t stack[SEC_CELLS];
    int top = 0, faces = 0;
    open_done[start] = 1;
    stack[top++] = (uint16_t)start;
    while (top) {
        int p = stack[--top], x = p & 15, z = (p >> 4) & 15, y = p >> 8;
        if (x == 15) faces |= 1;
        if (x == 0) faces |= 2;
        if (y == 15) faces |= 4;
        if (y == 0) faces |= 8;
        if (z == 15) faces |= 16;
        if (z == 0) faces |= 32;
        if (x < 15 && !open_done[p + 1]) { open_done[p + 1] = 1; stack[top++] = (uint16_t)(p + 1); }
        if (x > 0 && !open_done[p - 1]) { open_done[p - 1] = 1; stack[top++] = (uint16_t)(p - 1); }
        if (y < 15 && !open_done[p + 256]) { open_done[p + 256] = 1; stack[top++] = (uint16_t)(p + 256); }
        if (y > 0 && !open_done[p - 256]) { open_done[p - 256] = 1; stack[top++] = (uint16_t)(p - 256); }
        if (z < 15 && !open_done[p + 16]) { open_done[p + 16] = 1; stack[top++] = (uint16_t)(p + 16); }
        if (z > 0 && !open_done[p - 16]) { open_done[p - 16] = 1; stack[top++] = (uint16_t)(p - 16); }
    }
    return faces;
}

/* 0.9.4: the open cells of a row (bit x), the row in the flood's reach, and grown along x to the whole runs of
 * open, not yet reached cells it touches */
static uint32_t grow_run(uint32_t b, uint32_t avail)
{
    uint32_t p;
    b &= avail;
    if (!b) return 0;
    do { p = b; b |= ((b << 1) | (b >> 1)) & avail; } while (b != p);
    return b;
}

/* 0.9.4: the graph found 16 cells at a time. Each row of x (y, z) is a 16-bit mask of open cells; a region grows
 * along x by whole runs, and to the rows above, below, before and behind by the same x bits (the 6 neighbours a
 * cell has). Regions are the same cells as the cell-by-cell flood found, so every face mask is the same; on the DSi
 * a sea or a cave section flooded each of its thousands of open cells with six table checks, 0.5 million
 * instructions, and now takes about 1 in 20 of that */
static void connect_open(SecSlot *s, const uint16_t open[256]);
void section_connect(SecSlot *s)
{
    static uint16_t open[256];
    const bid_t *b = sec_blocks(s);
    int r;
    for (r = 0; r < 256; r++) {
        const bid_t *c = b + r * 16;
        uint32_t bits = 0;
        int x;
        for (x = 0; x < 16; x++) if (!(BLOCK_FL[c[x]] & BFL_CUBE)) bits |= 1u << x;
        open[r] = (uint16_t)bits;
    }
    connect_open(s, open);
}

/* 1.9: the same, from the rows of the shell mesh_section has just made (the section's own cells in the middle of each
 * 18-cell row), so the section isn't unpacked a second time */
static void section_connect_shell(SecSlot *s, const bid_t *blk)
{
    static uint16_t open[256];
    int r;
    for (r = 0; r < 256; r++) {
        const bid_t *c = &blk[((r >> 4) + 1) * 324 + ((r & 15) + 1) * 18 + 1];
        uint32_t bits = 0;
        int x;
        for (x = 0; x < 16; x++) if (!(BLOCK_FL[c[x]] & BFL_CUBE)) bits |= 1u << x;
        open[r] = (uint16_t)bits;
    }
    connect_open(s, open);
}

static void connect_open(SecSlot *s, const uint16_t open[256])
{
    static const uint8_t POP4[16] = { 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4 };
    static uint16_t stack_r[256 * 8], stack_b[256 * 8];
    static uint16_t seen[256];
    int r, solid = 0, top;
    memset(s->conn, 0x3F, 6);
    for (r = 0; r < 256; r++) {
        uint32_t bits = open[r];
        solid += 16 - POP4[bits & 15] - POP4[bits >> 4 & 15] - POP4[bits >> 8 & 15] - POP4[bits >> 12];
    }
    if (solid < 256) return;                /* too few to wall anything off */
    memset(s->conn, 0, 6);
    zero_u16(seen, 256);
    for (r = 0; r < 256; r++) {
        uint32_t start;
        int faces = 0, f;
        while ((start = open[r] & ~seen[r] & 0xFFFFu) != 0) {
            uint32_t g = grow_run(start & (0u - start), open[r] & ~seen[r]);
            seen[r] = (uint16_t)(seen[r] | g);
            stack_r[0] = (uint16_t)r; stack_b[0] = (uint16_t)g; top = 1;
            faces = 0;
            while (top) {
                int q = stack_r[--top], y = q >> 4, z = q & 15, k;
                uint32_t bits = stack_b[top];
                if (bits & 0x8000u) faces |= 1;
                if (bits & 1u) faces |= 2;
                if (y == 15) faces |= 4;
                if (y == 0) faces |= 8;
                if (z == 15) faces |= 16;
                if (z == 0) faces |= 32;
                for (k = 0; k < 4; k++) {
                    int n = k == 0 ? (y < 15 ? q + 16 : -1) : k == 1 ? (y > 0 ? q - 16 : -1)
                          : k == 2 ? (z < 15 ? q + 1 : -1) : (z > 0 ? q - 1 : -1);
                    uint32_t add;
                    if (n < 0) continue;
                    add = grow_run(bits, open[n] & ~seen[n]);
                    if (!add) continue;
                    seen[n] = (uint16_t)(seen[n] | add);
                    stack_r[top] = (uint16_t)n; stack_b[top] = (uint16_t)add; top++;
                }
            }
            for (f = 0; f < 6; f++) if (faces & (1 << f)) s->conn[f] |= (uint8_t)faces;
        }
    }
}

int section_reach(const SecSlot *s, int cell)
{
    mark_solid(s);
    return open_done[cell] ? 0x3F : flood_faces(cell);   /* an eye inside a block sees out every way */
}

/* 0.8.2: the cave walk asked section_reach every frame, a flood over up to 4,096 cells. Its answer depends only
 * on the section's blocks and on which open region holds the eye, so keep the last region: while the column has
 * the same load (serial) and no block has changed in it (edits), an eye anywhere in that region gets the same
 * answer. */
int column_reach(const Column *c, int sy, int cell)
{
    static struct { const Column *c; uint32_t serial, edits; int sy, faces; uint8_t in[SEC_CELLS / 8]; } memo;
    const bid_t *b;
    int i;
    if (memo.c == c && memo.serial == c->serial && memo.edits == c->edits && memo.sy == sy
        && (memo.in[cell >> 3] & (1 << (cell & 7))))
        return memo.faces;
    memo.faces = section_reach(c->sec[sy], cell);
    b = sec_blocks(c->sec[sy]);
    memo.c = c; memo.serial = c->serial; memo.edits = c->edits; memo.sy = sy;
    memset(memo.in, 0, sizeof(memo.in));
    if (BLOCK_FL[b[cell]] & BFL_CUBE) memo.in[cell >> 3] |= (uint8_t)(1 << (cell & 7));   /* inside a block: that cell alone */
    else for (i = 0; i < SEC_CELLS; i++)                  /* the open cells the flood reached */
        if (open_done[i] && !(BLOCK_FL[b[i]] & BFL_CUBE)) memo.in[i >> 3] |= (uint8_t)(1 << (i & 7));
    return memo.faces;
}

/* 0.9.7: smooth lighting. A cell in front of a face casts a soft shadow on the face's corners if it is solid (opaque,
 * not leaves). A face lights evenly when the 3 x 3 cells in front of it are all open and all hold the same light as
 * the one it faces; only such faces merge, so a merged quad's four corners light the same as each of its cells */
#define SMOOTH_SOLID(flags) (((flags) & (BFL_OPAQUE | BFL_LEAVES)) == BFL_OPAQUE)
static int smooth_even(const uint8_t *fl, const uint8_t *lit, int c, int su, int sv)
{
    uint8_t l = lit[c];
    int i, j;
    for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) {
        int q = c + i * su + j * sv;
        if (SMOOTH_SOLID(fl[q]) || lit[q] != l) return 0;
    }
    return 1;
}

int quad_smooth(const World *w, const Column *c, int sy, const Quad *q, SmoothCorner out[4])
{
    uint8_t pos[4][3], uv[4][2];
    int f = QUAD_FACE(q), k, qp[3];
    const uint8_t *a = AXES[f];
    int32_t org[3];
    bid_t b;
    if (q->face & QUAD_FINE) return 0;
    org[0] = c->cx * 16; org[1] = sy * 16; org[2] = c->cz * 16;
    qp[0] = q->x; qp[1] = q->y; qp[2] = q->z;
    b = world_get(w, org[0] + qp[0], org[1] + qp[1], org[2] + qp[2]);
    if (BLOCKS[b].liquid || BLOCKS[b].emit || BLOCKS[b].shape) return 0;
    quad_corners(q, pos, uv);
    for (k = 0; k < 4; k++) {
        static const int8_t DU[4] = { 0, 1, 0, 1 }, DV[4] = { 0, 0, 1, 1 };   /* the face's cell, side, side, diagonal */
        int cu = pos[k][a[1]] >> 2, cv = pos[k][a[2]] >> 2, in_u = cu == qp[a[1]] ? cu : cu - 1, in_v = cv == qp[a[2]] ? cv : cv - 1;
        int out_u = cu == qp[a[1]] ? cu - 1 : cu, out_v = cv == qp[a[2]] ? cv - 1 : cv, solid[4], i;
        uint8_t l[4];
        SmoothCorner *o = &out[k];
        for (i = 0; i < 4; i++) {
            int32_t p[3];
            bid_t id;
            p[a[0]] = (pos[k][a[0]] >> 2) - (SIGN[f] > 0 ? 0 : 1);
            p[a[1]] = DU[i] ? out_u : in_u;
            p[a[2]] = DV[i] ? out_v : in_v;
            p[0] += org[0]; p[1] += org[1]; p[2] += org[2];
            id = world_get(w, p[0], p[1], p[2]);
            solid[i] = i && SMOOTH_SOLID(BLOCK_FL[id]);
            l[i] = world_light(w, p[0], p[1], p[2]);
        }
        o->ao = (uint8_t)(solid[1] && solid[2] ? 3 : solid[1] + solid[2] + solid[3]);
        o->n = 0;
        for (i = 0; i < 4; i++)
            if (!solid[i] && !(i == 3 && solid[1] && solid[2])) o->l[o->n++] = l[i];
    }
    return 1;
}

/* 1.9: the section and the six around it are each nothing but whole opaque cubes: nothing inside can show. 2.0: of any kinds, not one
 * alone: rock with ores and other stones in it, told from its list of kinds (which may still name one that has gone: then it is
 * looked through as before). Not while a block is drawn moving (take_out) */
static int all_cubes(const World *w, const SecSlot *s)
{
    const uint16_t *pal;
    int k;
    if (!s) return 0;
    if (s->s.bpb == 0) return (BLOCK_FL[s->s.one] & BFL_CUBE) != 0;
    if (s->s.bpb > 8 || w->out_n) return 0;
    pal = s->s.bpb == 4 ? s->s.pal16 : s->s.pal;
    for (k = 0; k < s->s.pal_n; k++) if (!(BLOCK_FL[pal[k]] & BFL_CUBE)) return 0;
    return 1;
}
static int solid_through(World *w, Column *c, int sy)
{
    static const int8_t D4[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
    int i;
    if (!all_cubes(w, c->sec[sy]) || sy + 1 >= W_SY1(w) || sy - 1 < W_SY0(w)) return 0;
    if (!all_cubes(w, c->sec[sy + 1]) || !all_cubes(w, c->sec[sy - 1])) return 0;
    for (i = 0; i < 4; i++) {
        Column *n = world_column(w, c->cx + D4[i][0], c->cz + D4[i][1]);
        if (!n || !all_cubes(w, n->sec[sy])) return 0;
    }
    return 1;
}

/* 18^3 copy of the section and its shell, so inner loops never search for columns */
static bid_t blk[18 * 18 * 18];
static uint8_t lit[18 * 18 * 18];

/* 1.9.8: blocks drawn moving are air here. A whole block holds no light, so its cell takes the brightest beside it, or
 * the faces it uncovers would be black */
static void take_out(const World *w, const Column *c, int sy)
{
    static const int16_t SIDE[6] = { 1, -1, 324, -324, 18, -18 };
    int i, k;
    for (i = 0; i < w->out_n; i++) {
        int32_t x = w->out[i].x - c->cx * 16, y = w->out[i].y - sy * 16, z = w->out[i].z - c->cz * 16;
        int p, sky = 0, lamp = 0;
        if (x < -1 || x > 16 || y < -1 || y > 16 || z < -1 || z > 16) continue;
        p = (int)((y + 1) * 324 + (z + 1) * 18 + x + 1);
        if (BLOCKS[blk[p]].opaque) {
            for (k = 0; k < 6; k++) {
                int q = p + SIDE[k];
                if ((k == 0 && x == 16) || (k == 1 && x == -1) || (k == 2 && y == 16) || (k == 3 && y == -1)
                    || (k == 4 && z == 16) || (k == 5 && z == -1)) continue;
                if (lit[q] >> 4 > sky) sky = lit[q] >> 4;
                if ((lit[q] & 15) > lamp) lamp = lit[q] & 15;
            }
            lit[p] = (uint8_t)(sky << 4 | lamp);
        }
        blk[p] = B_AIR;
    }
}

int mesh_put_back(World *w, int32_t x, int32_t y, int32_t z)
{
    static const int STRIDE[3] = { 1, 18 * 18, 18 };
    Column *c = world_column(w, floor_shift(x, 4), floor_shift(z, 4)), *nb[3][3];
    int i, j, k, f, p, lx = x & 15, ly = y & 15, lz = z & 15;
    SecSlot *s;
    if (!c || y < W_Y0(w) || y >= W_Y1(w)) return 0;
    s = c->sec[y >> 4];
    if (s->dirty) return 0;
    shell_y0 = W_Y0(w); shell_y1 = W_Y1(w);
    for (j = 0; j < 3; j++) for (i = 0; i < 3; i++) nb[j][i] = world_column(w, c->cx + i - 1, c->cz + j - 1);
    for (j = -1; j <= 1; j++) for (k = -1; k <= 1; k++) for (i = -1; i <= 1; i++) {   /* the block and those around it */
        p = (ly + j + 1) * 324 + (lz + k + 1) * 18 + lx + i + 1;
        shell_cell(nb, lx + i, (int)y + j, lz + k, &blk[p], &lit[p]);
    }
    p = (ly + 1) * 324 + (lz + 1) * 18 + lx + 1;
    if (blk[p] == B_AIR) return 1;
    s->rev = ++mesh_serial;
    if (BLOCKS[blk[p]].shape) {
        static uint32_t one[18][18];
        one[ly + 1][lz + 1] = 1u << (lx + 1);
        shaped_pass(w, s, blk, lit, one);
        one[ly + 1][lz + 1] = 0;
    } else for (f = 0; f < 6; f++) {
        int n = p + STRIDE[AXES[f][0]] * SIGN[f];
        Quad q;
        if (BLOCKS[blk[n]].opaque) continue;
        q.x = (uint8_t)lx; q.y = (uint8_t)ly; q.z = (uint8_t)lz; q.w = q.h = 1; q.face = (uint8_t)f;
        quad_tex_set(&q, BLOCKS[blk[p]].tex[f]);
        q.light = mesh_light(w, lit[n]);
        emit(w, s, q);
    }
    return 1;
}

void mesh_section(World *w, Column *c, int sy)
{
    static uint8_t fl[18 * 18 * 18];
    static uint32_t drw[18][18], hid[18][18], drw_t[18][18], hid_t[18][18];   /* 0.8.2: see below */
    static uint32_t shp[18][18], liq[2][18][18], liq_t[2][18][18];               /* 0.9.4: see below */
    static uint16_t mfl[STATE_MAX];
    static int mfl_ready, liq_t_used;
    enum { FL_AIR = 1, FL_OPAQUE = 2, FL_SHAPE = 4, FL_LAYER = 8, FL_FLAT = 16 };
    static const int STRIDE[3] = { 1, 18 * 18, 18 };   /* x, y, z */
    SecSlot *s = c->sec[sy];
    int x, y, z, f, smooth = w->smooth && !w->lean_mesh;   /* 0.9.7 */
    shell_y0 = W_Y0(w); shell_y1 = W_Y1(w);            /* 1.6.2 */

    mesh_free(w, s);
    s->dirty = 0;
    s->rev = ++mesh_serial;
    if (solid_through(w, c, sy)) {                     /* 1.9: deep stone: no face, no way through (4 meshes in 10 were these) */
        memset(s->conn, 0, 6);
        return;
    }
    {
        /* 0.7.4: the 3 x 3 columns around are looked up once, not once per shell cell (same values as world_get
         * and world_light give) */
        Column *nb[3][3];
        int i, j;
        for (j = 0; j < 3; j++) for (i = 0; i < 3; i++) nb[j][i] = world_column(w, c->cx + i - 1, c->cz + j - 1);
        for (y = -1; y <= 16; y++) for (z = -1; z <= 16; z++) {
            int r = (y + 1) * 324 + (z + 1) * 18;
            int wy = sy * 16 + y;
            if (y >= 0 && y < 16 && z >= 0 && z < 16) {
                copy_row(&blk[r + 1], &lit[r + 1], &s->s, CIDX(0, y, z));
                shell_cell(nb, -1, wy, z, &blk[r], &lit[r]);
                shell_cell(nb, 16, wy, z, &blk[r + 17], &lit[r + 17]);
            } else {
                shell_row(nb, wy, z, &blk[r], &lit[r]);
            }
        }
    }
    section_connect_shell(s, blk);                     /* 1.9: from the shell, after it is made */
    if (w->out_n) take_out(w, c, sy);                  /* 1.9.8 */

    /* 0.7.4: a section packed with whole opaque blocks (and the sides of the next sections too) has no face to
     * draw: deep stone with no cave is the common case, so skip the face search there */
    {
        /* 1.3.1: a whole opaque cube is BFL_CUBE (not air, opaque, not shaped, not leaves), read from one table; a row
         * inside the section takes its two shell cells, a row of the top or bottom shell only its 16 */
        int open = 0;
        for (y = -1; y <= 16 && !open; y++) for (z = -1; z <= 16 && !open; z++) {
            int out_y = y < 0 || y > 15, out_z = z < 0 || z > 15, x0 = out_y || out_z ? 0 : -1, x1 = out_y || out_z ? 15 : 16;
            const bid_t *row = &blk[(y + 1) * 324 + (z + 1) * 18 + 1];
            if (out_y && out_z) continue;               /* edges touch no face */
            for (x = x0; x <= x1; x++) if (!(BLOCK_FL[row[x]] & BFL_CUBE)) { open = 1; break; }
        }
        if (!open) return;
    }
    /* 0.7.4: what the face search asks of each block, read from the block table once per cell.
     * 0.8.2: from BLOCK_FL, and rows of bits beside it: drw marks cells that may show faces (not air, not shaped),
     * hid marks neighbours that hide a face for sure (opaque, and not snow, wire, or leaves on big screens, which
     * the search below looks at itself). drw/hid run along x for each y, z; drw_t/hid_t along z for each y, x. A
     * slice with no cell in drw beside no cell in hid has no face, so the search skips it, and inside a slice it
     * looks only at those cells: the same faces, found with far fewer steps. */
    /* 0.9.4: the same pass also keeps rows of shaped cells (shp: the shaped pass visits only those) and of still
     * water and still lava (liq[0], liq[1], and liq_t along z). A face between two cells of the same still liquid
     * is never drawn (the search below drops it as inside a pool), so those cells leave the search at once: a
     * section of sea made some 20,000 of these checks, nearly 0.6 million instructions on the DSi */
    int any_liq = 0;
    if (!mfl_ready) {
        int id;
        for (id = 0; id < STATE_MAX; id++)
            mfl[id] = (uint16_t)(BLOCK_FL[id] | (BLOCKS[id].shape ? 0 : BLOCKS[id].liquid == LIQ_WATER ? 0x100
                                                 : BLOCKS[id].liquid == LIQ_LAVA ? 0x200 : 0));
        mfl_ready = 1;
    }
    {
        int off = BFL_LAYER | BFL_FLAT | (w->lean_mesh ? 0 : BFL_LEAVES), i;
        zero_words(&drw_t[0][0], 18 * 18);              /* 0.9.4: see zero_words */
        zero_words(&hid_t[0][0], 18 * 18);
        for (y = 0; y < 18; y++) for (z = 0; z < 18; z++) {
            int r = y * 324 + z * 18;
            uint32_t d = 0, h = 0, sh = 0, lw = 0, ll = 0;
            for (x = 0; x < 18; x++) {
                int k = mfl[blk[r + x]];
                fl[r + x] = (uint8_t)k;
                if (!(k & (FL_AIR | FL_SHAPE))) { d |= 1u << x; drw_t[y][x] |= 1u << z; }
                if ((k & (BFL_OPAQUE | off)) == BFL_OPAQUE) { h |= 1u << x; hid_t[y][x] |= 1u << z; }
                if (k & (FL_SHAPE | 0x300)) {
                    if (k & FL_SHAPE) sh |= 1u << x;
                    else if (k & 0x100) lw |= 1u << x;
                    else ll |= 1u << x;
                }
            }
            drw[y][z] = d;
            hid[y][z] = h;
            shp[y][z] = sh;
            liq[0][y][z] = lw;
            liq[1][y][z] = ll;
            any_liq |= (int)((lw | ll) != 0);
        }
        if (any_liq || liq_t_used) {                    /* the liquid rows along z, from the rows along x */
            zero_words(&liq_t[0][0][0], 2 * 18 * 18);
            for (i = 0; i < 2; i++) for (y = 0; y < 18; y++) for (z = 0; z < 18; z++) {
                uint32_t bits = liq[i][y][z];
                for (; bits; bits &= bits - 1) liq_t[i][y][low_bit(bits)] |= 1u << z;
            }
            liq_t_used = any_liq;
        }
    }

    /* 0.9.1: the mask is cleared once here, not once a slice: an entry is set only with its bit in rows, and the merge
     * below clears every entry it takes, so each slice leaves it all clear again */
    uint32_t mask[16][16];                              /* keys, see KEY_ON */
    zero_words(&mask[0][0], 16 * 16);                   /* 0.9.4: see zero_words */
    for (f = 0; f < 6; f++) {
        const uint8_t *a = AXES[f];
        s->face_at[f] = s->quads;                        /* 1.2.4 */
        int sn = STRIDE[a[0]] * SIGN[f], su = STRIDE[a[1]], sv = STRIDE[a[2]];
        int slice;
        for (slice = 0; slice < 16; slice++) {
            uint16_t cand[16], rows[16];               /* rows: which entries of each mask row are set */
            uint16_t solo[16];                         /* 0.9.7: smooth lighting: entries whose corners differ, drawn alone */
            uint32_t all = 0;
            int u, v, any = 0, ns = slice + 1 + SIGN[f];
            for (v = 0; v < 16; v++) {
                uint32_t c = f < 2 ? drw_t[v + 1][slice + 1] & ~hid_t[v + 1][ns]
                           : f < 4 ? drw[slice + 1][v + 1] & ~hid[ns][v + 1]
                           : drw[v + 1][slice + 1] & ~hid[v + 1][ns];
                if (any_liq && c) {                    /* 0.9.4: still liquid beside the same still liquid */
                    int i;
                    for (i = 0; i < 2; i++)
                        c &= ~(f < 2 ? liq_t[i][v + 1][slice + 1] & liq_t[i][v + 1][ns]
                             : f < 4 ? liq[i][slice + 1][v + 1] & liq[i][ns][v + 1]
                             : liq[i][v + 1][slice + 1] & liq[i][v + 1][ns]);
                }
                cand[v] = (uint16_t)(c >> 1);
                all |= cand[v];
            }
            if (!all) continue;
            zero_u16(rows, 16);
            if (smooth) zero_u16(solo, 16);
            for (v = 0; v < 16; v++) {
                int p0 = 1 + 18 + 324 + slice * STRIDE[a[0]] + v * sv;
                uint32_t bits = cand[v];
                while (bits) {
                    bid_t b, n;
                    uint16_t tex;
                    uint8_t l, fn;
                    const BlockInfo *bi;
                    int p;
                    u = low_bit(bits);
                    bits &= bits - 1;
                    p = p0 + u * su;
                    b = blk[p]; n = blk[p + sn]; fn = fl[p + sn];
                    if (f == 2 && (fn & FL_LAYER)) {
                        /* thin snow: its top is drawn here, a quarter up (flat on small screens), so a snowfield merges into few quads */
                        l = lit[p + sn];
                        if (w->lean_mesh) l = (uint8_t)(lean_level(l >> 4) << 4 | lean_level(l & 15));
                        mask[v][u] = KEY_ON | KEY_SNOW | (uint32_t)l << KEY_LIGHT | BLOCKS[n].tex[2];
                        rows[v] |= (uint16_t)(1u << u);
                        any = 1;
                        continue;
                    }
                    if (f == 2 && (fn & FL_FLAT) && !IS_COVER_TEX(BLOCKS[n].tex[2])) continue;   /* 0.7: wire lies here and is drawn in its place */
                    if ((fn & FL_OPAQUE) || n == b) {
                        /* leaves keep their inner faces so canopies look full */
                        if (w->lean_mesh || !(IS_LEAVES(b) && n == b && SIGN[f] > 0)) continue;
                    }
                    if (w->lean_mesh && IS_LEAVES(state_base(n)) && IS_LOG(state_base(b))) continue;   /* 1.5: the DSi skips trunk sides inside leaves */
                    bi = &BLOCKS[b];
                    if (bi->liquid && BLOCKS[n].liquid == bi->liquid && !BLOCKS[n].shape) continue;   /* inside a pool */
                    if (bi->liquid == LIQ_WATER && f != 2 && BLOCKS[n].solid) continue;   /* water sides only show against open space */
                    tex = bi->tex[f];
                    if (tex == T_GRASS_SIDE && w->grass_steps && blk[p + sn - 324] == B_GRASS) tex = T_GRASS_TOP;   /* 1.9.8: grass carries on down a step */
                    l = lit[p + sn];              /* sky << 4 | block: the renderer dims the sky part at night */
                    if (bi->emit) l |= GLOW_LV(bi->emit);
                    if (w->lean_mesh) l = (uint8_t)(lean_level(l >> 4) << 4 | lean_level(l & 15));
                    mask[v][u] = KEY_ON | (uint32_t)l << KEY_LIGHT | tex;
                    rows[v] |= (uint16_t)(1u << u);
                    any = 1;
                    if (smooth && !bi->liquid && !bi->emit && !smooth_even(fl, lit, p + sn, su, sv)) solo[v] |= (uint16_t)(1u << u);
                }
            }
            if (!any) continue;
            /* 0.8.2: the merge visits only set entries (lowest u first in each row, as the full scan did) */
            for (v = 0; v < 16; v++) while (rows[v]) {
                uint32_t key;
                int qw = 1, qh = 1, i, j;
                uint8_t pos[3];
                Quad q;
                u = low_bit(rows[v]);
                key = mask[v][u];
                if (!smooth) {
                    while (u + qw < 16 && mask[v][u + qw] == key) qw++;
                    while (v + qh < 16) {
                        for (i = 0; i < qw; i++) if (mask[v + qh][u + i] != key) break;
                        if (i < qw) break;
                        qh++;
                    }
                } else if (!(solo[v] >> u & 1)) {      /* 0.9.7: merge only faces whose corners all agree */
                    while (u + qw < 16 && mask[v][u + qw] == key && !(solo[v] >> (u + qw) & 1)) qw++;
                    while (v + qh < 16) {
                        for (i = 0; i < qw; i++) if (mask[v + qh][u + i] != key || (solo[v + qh] >> (u + i) & 1)) break;
                        if (i < qw) break;
                        qh++;
                    }
                }
                for (j = 0; j < qh; j++) {
                    zero_words(&mask[v + j][u], qw);
                    rows[v + j] &= (uint16_t)~(((1u << qw) - 1) << u);
                }
                pos[a[0]] = (uint8_t)slice; pos[a[1]] = (uint8_t)u; pos[a[2]] = (uint8_t)v;
                q.x = pos[0]; q.y = pos[1]; q.z = pos[2];
                q.w = (uint8_t)qw; q.h = (uint8_t)qh; q.face = (uint8_t)f;
                if (key & KEY_SNOW) {                      /* the top of thin snow, in quarter blocks */
                    q.x = (uint8_t)(q.x * 4); q.y = (uint8_t)(q.y * 4 + (w->lean_mesh ? 4 : 5)); q.z = (uint8_t)(q.z * 4);
                    q.w = (uint8_t)(qw * 4); q.h = (uint8_t)(qh * 4); q.face = (uint8_t)(f | QUAD_FINE);
                }
                quad_tex_set(&q, (int)(key & (TEX_MAX - 1))); q.light = (uint8_t)((key >> KEY_LIGHT) & 0xFF);
                emit(w, s, q);
            }
        }
    }
    s->face_at[6] = s->quads;
    shaped_pass(w, s, blk, lit, shp);
}

VX_HOT int quad_within(const Quad *q, fx32 rx, fx32 ry, fx32 rz, int reach)
{
    int sc = (q->face & QUAD_FINE) ? 1 : 4, k;
    int32_t e = (QUAD_W(q) > QUAD_H(q) ? QUAD_W(q) : QUAD_H(q)) * sc, d = 0;
    int32_t p[3];                        /* quarter blocks from the eye to the quad's low corner */
    p[0] = floor_shift(rx, 10) + q->x * sc;
    p[1] = floor_shift(ry, 10) + q->y * sc;
    p[2] = floor_shift(rz, 10) + q->z * sc;
    for (k = 0; k < 3; k++) {            /* nearest point of the box the quad sits in */
        int32_t n = p[k] > 0 ? p[k] : p[k] + e < 0 ? p[k] + e : 0;
        d += n * n;
    }
    return d <= reach * reach * 16;
}

void view_set(Frustum *v, uint16_t yaw, int16_t pitch, fx32 tan_x, fx32 tan_y)
{
    uint16_t pa = (uint16_t)pitch;
    v->sy = fx_sin(yaw); v->cy = fx_cos(yaw); v->sp = fx_sin(pa); v->cp = fx_cos(pa);
    v->tx = tan_x; v->ty = tan_y;
}

/* 0.9.1: the frustum test, with each product in 32 bits where it surely fits. On the DSi (Thumb code) every fx_mul is
 * a 64-bit multiply, a library call, and the renderer runs this for each quad it may draw. With the eye-to-point
 * numbers and the radius under 2^18 (64 blocks) and the view's six numbers at most 1.0, |flat| < 2^19 and every
 * product but depth's is under 2^31; depth is checked before it is multiplied. Then p / FX_ONE in 32 bits is exactly
 * what fx_mul gives, so the answer never changes. */
#define VIEW_NEAR(a, lim) ((uint32_t)(a) + (uint32_t)(lim) <= 2u * (uint32_t)(lim))   /* -lim <= a <= lim */
#define VIEW_MUL(a, b, ok) ((ok) ? (fx32)((int32_t)(a) * (int32_t)(b) / FX_ONE) : fx_mul(a, b))
static inline int view_test(const Frustum *v, fx32 rx, fx32 ry, fx32 rz, fx32 R, int small)
{
    fx32 flat = VIEW_MUL(rx, v->sy, small) + VIEW_MUL(rz, v->cy, small);
    fx32 depth = VIEW_MUL(flat, v->cp, small) + VIEW_MUL(ry, v->sp, small);
    fx32 side = VIEW_MUL(rz, v->sy, small) - VIEW_MUL(rx, v->cy, small);
    fx32 up = VIEW_MUL(ry, v->cp, small) - VIEW_MUL(flat, v->sp, small);
    int deep = small && VIEW_NEAR(depth, 524287);
    if (depth < -R) return 0;
    if (side < 0) side = -side;
    if (up < 0) up = -up;
    if (side > VIEW_MUL(depth, v->tx, deep) + R + VIEW_MUL(R, v->tx, small)) return 0;
    if (up > VIEW_MUL(depth, v->ty, deep) + R + VIEW_MUL(R, v->ty, small)) return 0;
    return 1;
}
#undef VIEW_MUL

VX_HOT int view_in(const Frustum *v, fx32 rx, fx32 ry, fx32 rz, fx32 R)
{
    if (VIEW_NEAR(rx, 262143) && VIEW_NEAR(ry, 262143) && VIEW_NEAR(rz, 262143) && VIEW_NEAR(R, 262143)
        && VIEW_NEAR(v->sy, FX_ONE) && VIEW_NEAR(v->cy, FX_ONE) && VIEW_NEAR(v->sp, FX_ONE) && VIEW_NEAR(v->cp, FX_ONE)
        && VIEW_NEAR(v->tx, FX_ONE) && VIEW_NEAR(v->ty, FX_ONE))
        return view_test(v, rx, ry, rz, R, 1);
    return view_test(v, rx, ry, rz, R, 0);
}
#undef VIEW_NEAR

/* 1.9: is all of the ball (centre r, radius R) inside the view? Then nothing in it needs its own test. Never says yes
 * for a ball that view_in would cut: each side is taken R (1 + its slope) inside, more than the ball needs */
int view_holds(const Frustum *v, fx32 rx, fx32 ry, fx32 rz, fx32 R)
{
    fx32 flat = fx_mul(rx, v->sy) + fx_mul(rz, v->cy);
    fx32 depth = fx_mul(flat, v->cp) + fx_mul(ry, v->sp);
    fx32 side = fx_mul(rz, v->sy) - fx_mul(rx, v->cy);
    fx32 up = fx_mul(ry, v->cp) - fx_mul(flat, v->sp);
    if (depth < R) return 0;
    if (side < 0) side = -side;
    if (up < 0) up = -up;
    if (side + R + fx_mul(R, v->tx) > fx_mul(depth, v->tx)) return 0;
    if (up + R + fx_mul(R, v->ty) > fx_mul(depth, v->ty)) return 0;
    return 1;
}

void view_auto_init(ViewAuto *a) { a->reach = VIEW_AUTO_MAX; a->over = a->calm = 0; }

int view_auto_step(ViewAuto *a, int frame_ms)
{
    if (frame_ms > VIEW_AUTO_SLOW_MS) {
        a->calm = 0;
        if (++a->over >= 2) {                   /* one slow frame is often a column loading, which the view can't help */
            a->over = 0;
            a->reach = a->reach - 2 < VIEW_AUTO_MIN ? VIEW_AUTO_MIN : a->reach - 2;
        }
    } else {
        a->over = 0;
        if (++a->calm >= VIEW_AUTO_CALM) {
            a->calm = 0;
            if (a->reach < VIEW_AUTO_MAX) a->reach++;
        }
    }
    return a->reach;
}

void quad_view_set(QuadView *qv, const Frustum *v)
{
    /* depth = (x sy + z cy) cp + y sp, side = z sy - x cy, up = y cp - (x sy + z cy) sp */
    const fx32 k[3][3] = { { fx_mul(v->sy, v->cp), v->sp, fx_mul(v->cy, v->cp) },
                           { -v->cy, 0, v->sy },
                           { -fx_mul(v->sy, v->sp), v->cp, -fx_mul(v->cy, v->sp) } };
    int f, a, i;
    qv->v = v;
    for (f = 0; f < 3; f++) for (a = 0; a < 3; a++) for (i = 0; i < QV_STEPS; i++)
        qv->t[f][a][i] = (int32_t)k[f][a] * (i * 512) / FX_ONE;   /* as fx_mul gives: under 2^31 (|k| <= 1.0) */
}

void quad_base_set(const QuadView *qv, QuadBase *b, fx32 rx, fx32 ry, fx32 rz)
{
    const Frustum *v = qv->v;
    fx32 flat = fx_mul(rx, v->sy) + fx_mul(rz, v->cy);
    b->rx = rx; b->ry = ry; b->rz = rz;
    b->d = fx_mul(flat, v->cp) + fx_mul(ry, v->sp);
    b->s = fx_mul(rz, v->sy) - fx_mul(rx, v->cy);
    b->u = fx_mul(ry, v->cp) - fx_mul(flat, v->sp);
}

VX_HOT int quad_view_in(const QuadView *qv, const QuadBase *b, const Quad *q)
{
    int fine = q->face & QUAD_FINE, kx = fine ? 2 * q->x + 1 : 8 * q->x + 4, ky = fine ? 2 * q->y + 1 : 8 * q->y + 4,
        kz = fine ? 2 * q->z + 1 : 8 * q->z + 4;
    fx32 r = (QUAD_W(q) > QUAD_H(q) ? QUAD_W(q) : QUAD_H(q)) * (fine ? 1024 : 4096) + 4096;
    fx32 d = b->d + qv->t[0][0][kx] + qv->t[0][1][ky] + qv->t[0][2][kz];
    fx32 s = b->s + qv->t[1][0][kx] + qv->t[1][1][ky] + qv->t[1][2][kz];
    fx32 u = b->u + qv->t[2][0][kx] + qv->t[2][1][ky] + qv->t[2][2][kz];
    fx32 m0, m1, m2;
    if (kx >= QV_STEPS || ky >= QV_STEPS || kz >= QV_STEPS || d > 262143 || d < -262143) return quad_in_view(qv->v, q, b->rx, b->ry, b->rz);
    if (s < 0) s = -s;
    if (u < 0) u = -u;
    m0 = d + r;
    m1 = d * qv->v->tx / FX_ONE + r + r * qv->v->tx / FX_ONE - s;   /* |d|, r < 2^18 and tx, ty <= 1.0: no overflow */
    m2 = d * qv->v->ty / FX_ONE + r + r * qv->v->ty / FX_ONE - u;
    if (m0 > QV_EPS && m1 > QV_EPS && m2 > QV_EPS) return 1;
    if (m0 < -QV_EPS || m1 < -QV_EPS || m2 < -QV_EPS) return 0;
    return quad_in_view(qv->v, q, b->rx, b->ry, b->rz);    /* near the edge: the test itself */
}

int view_visible(fx32 rx, fx32 ry, fx32 rz, uint16_t yaw, int16_t pitch, fx32 tan_x, fx32 tan_y)
{
    Frustum v;
    view_set(&v, yaw, pitch, tan_x, tan_y);
    return view_in(&v, rx, ry, rz, FXI(14));      /* bounding sphere of a section */
}

int quad_in_view(const Frustum *v, const Quad *q, fx32 rx, fx32 ry, fx32 rz)
{
    int sc = (q->face & QUAD_FINE) ? 1024 : 4096;
    fx32 r = (QUAD_W(q) > QUAD_H(q) ? QUAD_W(q) : QUAD_H(q)) * sc + 4096;
    return view_in(v, rx + q->x * sc + sc / 2, ry + q->y * sc + sc / 2, rz + q->z * sc + sc / 2, r);
}
