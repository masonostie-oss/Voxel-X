/* Greedy mesher: merges neighbouring faces that share a texture and light level.
 * SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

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
    c->q[c->n++] = q;
    s->quads++;
}

/* faces: 0 +x, 1 -x, 2 +y, 3 -y, 4 +z, 5 -z. axis order: normal, u, v */
static const uint8_t AXES[6][3] = { {0,2,1}, {0,2,1}, {1,0,2}, {1,0,2}, {2,0,1}, {2,0,1} };
static const int8_t SIGN[6] = { 1, -1, 1, -1, 1, -1 };
/* 1 when u x v points into the block, so the corner order must be reversed */
static const uint8_t FLIP[6] = { 1, 0, 1, 0, 0, 1 };

void quad_corners(const Quad *q, uint8_t pos[4][3], uint8_t uv[4][2])
{
    int f = QUAD_FACE(q), fine = q->face & QUAD_FINE, sc = fine ? 1 : 4;
    const uint8_t *a = AXES[f];
    int base[3], w = q->w * sc, h = q->h * sc, u0 = 0, v0 = 0, i;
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
        uv[i][1] = (uint8_t)((f == 2 || f == 3) ? v0 + v : fine ? 4 - v0 - v : h - v);
    }
}

/* fewer light levels merge into bigger quads (lean mesh, for the DS) */
typedef char tex_fits_mesh_key[T_GLOWSTONE < 64 ? 1 : -1];   /* the mesh key keeps 6 bits of texture: whole cubes use only the first 64 (0.7) */

static uint8_t lean_level(int l)
{
    return (uint8_t)(!l ? 0 : l > 10 ? 15 : l > 5 ? 9 : 4);
}

/* 0.7.2: which sides a wire joins: another wire beside it (or a step up or down), or a redstone part. A wire joined
 * on one side, or two facing sides, runs straight through; on none it shows a cross. Bits: 1 north, 2 south, 4 west, 8 east */
static int wire_joins(int id)
{
    int b = state_base((bid_t)id);
    return b == B_WIRE || b == B_REDSTONE_TORCH || b == B_LEVER || b == B_BUTTON || b == B_STONE_PLATE
        || b == B_WOOD_PLATE || b == B_REPEATER;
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

/* slabs, stairs, doors, plants and flowing liquids: each face of each box, in quarter blocks. A face on
 * the edge of the cell is hidden by an opaque neighbour (or the same liquid); faces inside are always drawn */
static void shaped_pass(World *w, SecSlot *s, const bid_t *blk, const uint8_t *lit)
{
    static const int STRIDE[3] = { 1, 18 * 18, 18 };
    int x, y, z, f, i;
    for (y = 0; y < 16; y++) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        int p = (y + 1) * 324 + (z + 1) * 18 + x + 1, cell[3];
        const BlockInfo *bi = &BLOCKS[blk[p]];
        const Shape *sh;
        uint8_t l;
        if (!bi->shape) continue;
        sh = &SHAPES[bi->shape];
        l = lit[p];
        if (bi->emit) l |= 15;
        if (w->lean_mesh) l = (uint8_t)(lean_level(l >> 4) << 4 | lean_level(l & 15));
        cell[0] = x; cell[1] = y; cell[2] = z;
        for (i = 0; i < sh->n; i++) {
            const uint8_t *b = sh->box[i];
            for (f = 0; f < 6; f++) {
                const uint8_t *a = AXES[f];
                int plane = SIGN[f] > 0 ? b[3 + a[0]] : b[a[0]], edge = SIGN[f] > 0 ? plane == 4 : plane == 0;
                int pos[3];
                Quad q;
                const BlockInfo *nb = &BLOCKS[blk[p + STRIDE[a[0]] * SIGN[f]]];
                if (edge && (nb->opaque || (bi->liquid && nb->liquid == bi->liquid))) continue;
                if (edge && bi->shape == SHAPE_LAYER && nb == bi && f != 2) continue;   /* snow beside snow: no walls */
                if (bi->shape == SHAPE_LAYER && (f == 2 || w->lean_mesh) && blk[p - 324] != B_AIR && !BLOCKS[blk[p - 324]].shape)
                    continue;    /* its top was drawn with the block under it; small screens draw it flat, with no sides */
                if (b[3 + a[1]] == b[a[1]] || b[3 + a[2]] == b[a[2]]) continue;   /* the edge-on side of a flat plane */
                pos[a[0]] = cell[a[0]] * 4 + plane;
                pos[a[1]] = cell[a[1]] * 4 + b[a[1]];
                pos[a[2]] = cell[a[2]] * 4 + b[a[2]];
                q.x = (uint8_t)pos[0]; q.y = (uint8_t)pos[1]; q.z = (uint8_t)pos[2];
                q.w = (uint8_t)(b[3 + a[1]] - b[a[1]]); q.h = (uint8_t)(b[3 + a[2]] - b[a[2]]);
                q.face = (uint8_t)(f | QUAD_FINE);
                q.tex = bi->tex[f];
                if (bi->shape == SHAPE_FLAT && (q.tex == T_WIRE_OFF || q.tex == T_WIRE_ON))
                    q.tex = (uint8_t)((q.tex == T_WIRE_ON ? T_WIRE_J_ON : T_WIRE_J_OFF) + wire_mask(blk, p));
                q.light = l;
                emit(w, s, q);
            }
        }
    }
}

void mesh_section(World *w, Column *c, int sy)
{
    /* 18^3 copy of the section and its shell, so inner loops never search for columns */
    static bid_t blk[18 * 18 * 18];
    static uint8_t lit[18 * 18 * 18];
    static const int STRIDE[3] = { 1, 18 * 18, 18 };   /* x, y, z */
    SecSlot *s = &c->sec[sy];
    int x, y, z, f;

    mesh_free(w, s);
    s->dirty = 0;
    {
        static uint32_t serial;       /* never repeats, even across worlds */
        s->rev = ++serial;
    }
    for (y = -1; y <= 16; y++) for (z = -1; z <= 16; z++) {
        int i = (y + 1) * 324 + (z + 1) * 18;
        int wy = sy * 16 + y;
        if (y >= 0 && y < 16 && z >= 0 && z < 16) {
            memcpy(&blk[i + 1], &s->s.blocks[CIDX(0, y, z)], 16 * sizeof(bid_t));
            memcpy(&lit[i + 1], &s->s.light[CIDX(0, y, z)], 16);
            x = -1;
            blk[i] = world_get(w, c->cx * 16 + x, wy, c->cz * 16 + z);
            lit[i] = world_light(w, c->cx * 16 + x, wy, c->cz * 16 + z);
            blk[i + 17] = world_get(w, c->cx * 16 + 16, wy, c->cz * 16 + z);
            lit[i + 17] = world_light(w, c->cx * 16 + 16, wy, c->cz * 16 + z);
        } else {
            for (x = -1; x <= 16; x++) {
                blk[i + x + 1] = world_get(w, c->cx * 16 + x, wy, c->cz * 16 + z);
                lit[i + x + 1] = world_light(w, c->cx * 16 + x, wy, c->cz * 16 + z);
            }
        }
    }

    for (f = 0; f < 6; f++) {
        const uint8_t *a = AXES[f];
        int sn = STRIDE[a[0]] * SIGN[f], su = STRIDE[a[1]], sv = STRIDE[a[2]];
        int slice;
        for (slice = 0; slice < 16; slice++) {
            uint16_t mask[16][16];
            int u, v, any = 0;
            for (v = 0; v < 16; v++) {
                int p = 1 + 18 + 324 + slice * STRIDE[a[0]] + v * sv;
                for (u = 0; u < 16; u++, p += su) {
                    bid_t b = blk[p], n = blk[p + sn];
                    uint8_t tex, l;
                    const BlockInfo *bi;
                    mask[v][u] = 0;
                    if (b == B_AIR || BLOCKS[b].shape) continue;   /* shaped blocks: see shaped_pass */
                    if (f == 2 && BLOCKS[n].shape == SHAPE_LAYER) {
                        /* thin snow: its top is drawn here, a quarter up (flat on small screens), so a snowfield merges into few quads */
                        l = lit[p + sn];
                        if (w->lean_mesh) l = (uint8_t)(lean_level(l >> 4) << 4 | lean_level(l & 15));
                        mask[v][u] = (uint16_t)(0xC000 | (l << 6) | BLOCKS[n].tex[2]);
                        any = 1;
                        continue;
                    }
                    if (f == 2 && BLOCKS[n].shape == SHAPE_FLAT) continue;   /* 0.7: wire lies here and is drawn in its place */
                    if (BLOCKS[n].opaque || n == b) {
                        /* leaves keep their inner faces so canopies look full */
                        if (w->lean_mesh || !(IS_LEAVES(b) && n == b && SIGN[f] > 0)) continue;
                    }
                    bi = &BLOCKS[b];
                    if (bi->liquid && BLOCKS[n].liquid == bi->liquid && !BLOCKS[n].shape) continue;   /* inside a pool */
                    if (bi->liquid == LIQ_WATER && f != 2 && BLOCKS[n].solid) continue;   /* water sides only show against open space */
                    tex = bi->tex[f];
                    l = lit[p + sn];              /* sky << 4 | block: the renderer dims the sky part at night */
                    if (bi->emit) l |= 15;
                    if (w->lean_mesh) l = (uint8_t)(lean_level(l >> 4) << 4 | lean_level(l & 15));
                    mask[v][u] = (uint16_t)(0x8000 | (l << 6) | tex);
                    any = 1;
                }
            }
            if (!any) continue;
            for (v = 0; v < 16; v++) for (u = 0; u < 16; u++) {
                uint16_t key = mask[v][u];
                int qw = 1, qh = 1, i, j;
                uint8_t pos[3];
                Quad q;
                if (!key) continue;
                while (u + qw < 16 && mask[v][u + qw] == key) qw++;
                while (v + qh < 16) {
                    for (i = 0; i < qw; i++) if (mask[v + qh][u + i] != key) break;
                    if (i < qw) break;
                    qh++;
                }
                for (j = 0; j < qh; j++) for (i = 0; i < qw; i++) mask[v + j][u + i] = 0;
                pos[a[0]] = (uint8_t)slice; pos[a[1]] = (uint8_t)u; pos[a[2]] = (uint8_t)v;
                q.x = pos[0]; q.y = pos[1]; q.z = pos[2];
                q.w = (uint8_t)qw; q.h = (uint8_t)qh; q.face = (uint8_t)f;
                if (key & 0x4000) {                        /* the top of thin snow, in quarter blocks */
                    q.x = (uint8_t)(q.x * 4); q.y = (uint8_t)(q.y * 4 + (w->lean_mesh ? 4 : 5)); q.z = (uint8_t)(q.z * 4);
                    q.w = (uint8_t)(qw * 4); q.h = (uint8_t)(qh * 4); q.face = (uint8_t)(f | QUAD_FINE);
                }
                q.tex = (uint8_t)(key & 63); q.light = (uint8_t)((key >> 6) & 0xFF);
                emit(w, s, q);
            }
        }
    }
    shaped_pass(w, s, blk, lit);
}

int view_visible(fx32 rx, fx32 ry, fx32 rz, uint16_t yaw, int16_t pitch, fx32 tan_x, fx32 tan_y)
{
    const fx32 R = FXI(14);            /* bounding sphere of a section */
    uint16_t pa = (uint16_t)pitch;
    fx32 sy = fx_sin(yaw), cy = fx_cos(yaw), sp = fx_sin(pa), cp = fx_cos(pa);
    fx32 flat = fx_mul(rx, sy) + fx_mul(rz, cy);
    fx32 depth = fx_mul(flat, cp) + fx_mul(ry, sp);
    fx32 side = fx_mul(rz, sy) - fx_mul(rx, cy);
    fx32 up = fx_mul(ry, cp) - fx_mul(flat, sp);
    if (depth < -R) return 0;
    if (side < 0) side = -side;
    if (up < 0) up = -up;
    if (side > fx_mul(depth, tan_x) + R + fx_mul(R, tan_x)) return 0;
    if (up > fx_mul(depth, tan_y) + R + fx_mul(R, tan_y)) return 0;
    return 1;
}
