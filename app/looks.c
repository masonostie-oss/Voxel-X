/* 0.9.7: what both front ends need to draw the paintings and the boards of signs turned between the four ways,
 * worked out here (in whole numbers) so the tests can check it. SPDX-License-Identifier: MIT */
#include "app.h"

/* an entry's middle (1/4096 blocks) and how far round it reaches, if it is one this list wants */
typedef int (*EntPick)(const Scene *s, const BlockEnt *e, fx32 mid[3], fx32 *radius);

static int pick_painting(const Scene *s, const BlockEnt *e, fx32 mid[3], fx32 *radius)
{
    fx32 q[4][3];
    int32_t m[3];
    int k, a;
    if (e->kind != ENT_PAINTING || !painting_quad(s->w, e, 0, q, &k, m)) return 0;
    if (!world_point_seen(s->w, m[0], m[1], m[2])) return 0;
    for (a = 0; a < 3; a++) mid[a] = q[0][a] + (q[2][a] - q[0][a]) / 2;
    *radius = FXI(PAINT_W[k] > PAINT_H[k] ? PAINT_W[k] : PAINT_H[k]) / 2 + FX_ONE / 2;
    return 1;
}

static int pick_turned(const Scene *s, const BlockEnt *e, fx32 mid[3], fx32 *radius)
{
    if (e->kind != ENT_SIGN || BLOCKS[world_get(s->w, e->x, e->y, e->z)].shape != SHAPE_SIGN_POST) return 0;
    if (!world_point_seen(s->w, e->x, e->y, e->z)) return 0;
    mid[0] = FXI(e->x) + FX_ONE / 2; mid[1] = FXI(e->y) + FX_ONE * 3 / 4; mid[2] = FXI(e->z) + FX_ONE / 2;
    *radius = FX_ONE;
    return 1;
}

/* the nearest most of them within range blocks, seen through the cave culling and (given a frustum) on screen */
static int nearest(const Scene *s, const Frustum *view, int range, int most, int out[], EntPick pick)
{
    int32_t dist[16], lim;
    int k, j, n = 0;
    if (!s->ents || !s->w || most <= 0 || range <= 0) return 0;
    if (most > 16) most = 16;
    if (range > 60) range = 60;
    lim = (FXI(range) >> 6) * (FXI(range) >> 6);
    for (k = 0; k < (s->decor ? s->ndecor : ENT_MAX); k++) {   /* 1.9: the signs and paintings, when the app has listed them */
        int i = s->decor ? s->decor[k] : k;
        const BlockEnt *e = &s->ents[i];
        fx32 m[3], r, dx, dy, dz;
        int32_t ax, ay, az, d;
        if (e->kind != ENT_PAINTING && e->kind != ENT_SIGN) continue;
        dx = FXI(e->x) - s->ex; dy = FXI(e->y) - s->ey; dz = FXI(e->z) - s->ez;   /* a quick look before the real one */
        if (dx > FXI(range + 4) || -dx > FXI(range + 4) || dy > FXI(range + 4) || -dy > FXI(range + 4)
            || dz > FXI(range + 4) || -dz > FXI(range + 4)) continue;
        if (!pick(s, e, m, &r)) continue;
        dx = m[0] - s->ex; dy = m[1] - s->ey; dz = m[2] - s->ez;
        ax = dx < 0 ? -dx : dx; ay = dy < 0 ? -dy : dy; az = dz < 0 ? -dz : dz;
        if (ax > FXI(range) || ay > FXI(range) || az > FXI(range)) continue;
        d = (ax >> 6) * (ax >> 6) + (ay >> 6) * (ay >> 6) + (az >> 6) * (az >> 6);
        if (d > lim) continue;
        if (view && !view_in(view, dx, dy, dz, r)) continue;
        if (n == most && d >= dist[n - 1]) continue;
        j = n < most ? n++ : n - 1;
        for (; j > 0 && dist[j - 1] > d; j--) { dist[j] = dist[j - 1]; out[j] = out[j - 1]; }
        dist[j] = d;
        out[j] = i;
    }
    return n;
}

int painting_nearest(const Scene *s, const Frustum *view, int range, int most, int out[])
{
    return nearest(s, view, range, most, out, pick_painting);
}

int sign_turned_nearest(const Scene *s, const Frustum *view, int range, int most, int out[])
{
    return nearest(s, view, range, most, out, pick_turned);
}

/* the board as one flat quad through the middle of the cell, 0.5 to 1 block up, a block across */
int sign_board_quad(const World *w, const BlockEnt *e, fx32 q[4][3])
{
    bid_t id;
    int rot, i;
    fx32 rx, rz;
    if (!e || e->kind != ENT_SIGN) return 0;
    id = world_get(w, e->x, e->y, e->z);
    if (BLOCKS[id].shape != SHAPE_SIGN_POST || (rot = sign_rot16(id)) < 0) return 0;
    rx = fx_cos((uint16_t)(rot * 4096)) / 2;            /* half the reader's right: x cos, z sin */
    rz = fx_sin((uint16_t)(rot * 4096)) / 2;
    for (i = 0; i < 4; i++) {
        int right = i == 1 || i == 2;
        q[i][0] = FXI(e->x) + FX_ONE / 2 + (right ? rx : -rx);
        q[i][1] = FXI(e->y) + (i < 2 ? FX_ONE : FX_ONE / 2);
        q[i][2] = FXI(e->z) + FX_ONE / 2 + (right ? rz : -rz);
    }
    return 1;
}

/* the picture at 8 texels a block (2 x 2 averaged), for the DSi's texture memory: *w by *h, at most 32 x 32 */
void paint_small(int kind, uint16_t *px, int *w, int *h)
{
    int x, y, W, H;
    if (kind < 0 || kind >= PAINT_KINDS) kind = 0;
    W = PAINT_W[kind] * 8; H = PAINT_H[kind] * 8;
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) {
        int r = 0, g = 0, b = 0, i;
        for (i = 0; i < 4; i++) {
            uint16_t c = paint_px(kind, x * 2 + (i & 1), y * 2 + (i >> 1));
            r += c & 31; g += (c >> 5) & 31; b += (c >> 10) & 31;
        }
        px[y * W + x] = (uint16_t)(0x8000 | ((b + 2) / 4) << 10 | ((g + 2) / 4) << 5 | (r + 2) / 4);
    }
    *w = W; *h = H;
}
