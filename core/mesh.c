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
    const uint8_t *a = AXES[q->face];
    uint8_t base[3];
    int i;
    base[0] = q->x; base[1] = q->y; base[2] = q->z;
    if (SIGN[q->face] > 0) base[a[0]]++;
    for (i = 0; i < 4; i++) {
        int k = FLIP[q->face] ? (4 - i) & 3 : i;
        int u = (k == 1 || k == 2) ? q->w : 0;
        int v = (k >= 2) ? q->h : 0;
        pos[i][0] = base[0]; pos[i][1] = base[1]; pos[i][2] = base[2];
        pos[i][a[1]] = (uint8_t)(pos[i][a[1]] + u);
        pos[i][a[2]] = (uint8_t)(pos[i][a[2]] + v);
        uv[i][0] = (uint8_t)u;
        /* side faces: texture row 0 goes at the top of the block */
        uv[i][1] = (uint8_t)((q->face == 2 || q->face == 3) ? v : q->h - v);
    }
}

/* fewer light levels merge into bigger quads (lean mesh, for the DS) */
typedef char tex_fits_mesh_key[T_COUNT <= 64 ? 1 : -1];   /* the mesh key keeps 6 bits of texture */

static uint8_t lean_level(int l)
{
    return (uint8_t)(!l ? 0 : l > 10 ? 15 : l > 5 ? 9 : 4);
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
                    if (b == B_AIR) continue;
                    if (BLOCKS[n].opaque || n == b) {
                        /* leaves keep their inner faces so canopies look full */
                        if (w->lean_mesh || !(b == B_LEAVES && n == B_LEAVES && SIGN[f] > 0)) continue;
                    }
                    if (b == B_WATER && f != 2 && n != B_AIR) continue;
                    bi = &BLOCKS[b];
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
                q.tex = (uint8_t)(key & 63); q.light = (uint8_t)((key >> 6) & 0xFF);
                emit(w, s, q);
            }
        }
    }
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
