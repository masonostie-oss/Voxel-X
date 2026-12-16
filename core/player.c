/* 20 TPS player physics and block raycast, fixed point only. SPDX-License-Identifier: MIT */
#include "core.h"

#define HALF_W   1229      /* 0.3 */
#define HEIGHT   7373      /* 1.8 */
#define GRAVITY  328       /* 0.08 */
#define JUMP_V   1720      /* 0.42 */
#define WALK     883       /* 4.3 blocks/s */
#define FLY      2048
#define TERMINAL 16056

static int box_hits(const World *w, fx32 x, fx32 y, fx32 z)
{
    int32_t x0 = fx_floor(x - HALF_W), x1 = fx_floor(x + HALF_W - 1);
    int32_t y0 = fx_floor(y), y1 = fx_floor(y + HEIGHT - 1);
    int32_t z0 = fx_floor(z - HALF_W), z1 = fx_floor(z + HALF_W - 1);
    int32_t i, j, k;
    for (j = y0; j <= y1; j++) for (k = z0; k <= z1; k++) for (i = x0; i <= x1; i++)
        if (BLOCKS[world_get(w, i, j, k)].solid) return 1;
    return 0;
}

/* move along one axis in sub-block steps; returns 1 if something stopped us */
static int move_axis(const World *w, Player *p, int axis, fx32 d)
{
    while (d != 0) {
        fx32 step = d > 2048 ? 2048 : d < -2048 ? -2048 : d;
        fx32 nx = p->x + (axis == 0 ? step : 0);
        fx32 ny = p->y + (axis == 1 ? step : 0);
        fx32 nz = p->z + (axis == 2 ? step : 0);
        if (box_hits(w, nx, ny, nz)) {
            /* creep up to the obstacle */
            fx32 s = step > 0 ? 64 : -64;
            int i;
            for (i = 0; i < 32; i++) {
                nx = p->x + (axis == 0 ? s : 0);
                ny = p->y + (axis == 1 ? s : 0);
                nz = p->z + (axis == 2 ? s : 0);
                if (box_hits(w, nx, ny, nz)) break;
                p->x = nx; p->y = ny; p->z = nz;
            }
            return 1;
        }
        p->x = nx; p->y = ny; p->z = nz;
        d -= step;
    }
    return 0;
}

void player_tick(World *w, Player *p, const TickInput *in)
{
    fx32 s = fx_sin(p->yaw), c = fx_cos(p->yaw);
    fx32 speed = p->flying ? FLY : WALK;
    fx32 wx, wz;
    int hit_x, hit_z;

    p->in_water = world_get(w, fx_floor(p->x), fx_floor(p->y + 2048), fx_floor(p->z)) == B_WATER;
    if (p->in_water && !p->flying) speed = speed / 2;
    if (in->fwd && in->strafe) speed = fx_mul(speed, 2896);    /* 1/sqrt(2) */

    /* forward = (sin, cos), right = (-cos, sin) */
    wx = fx_mul(speed, s * in->fwd - c * in->strafe);
    wz = fx_mul(speed, c * in->fwd + s * in->strafe);
    p->vx = (p->vx + wx) / 2;
    p->vz = (p->vz + wz) / 2;
    if (!in->fwd && !in->strafe) {
        if (p->vx > -16 && p->vx < 16) p->vx = 0;
        if (p->vz > -16 && p->vz < 16) p->vz = 0;
    }

    if (p->flying) {
        p->vy = in->jump ? 1434 : in->down ? -1434 : 0;
    } else if (p->in_water) {
        p->vy = in->jump ? 492 : p->vy / 2 - 123;
    } else {
        if (in->jump && p->on_ground) p->vy = JUMP_V;
        else p->vy = fx_mul(p->vy - GRAVITY, 4014);              /* 0.98 */
        if (p->vy < -TERMINAL) p->vy = -TERMINAL;
    }

    hit_x = move_axis(w, p, 0, p->vx);
    hit_z = move_axis(w, p, 2, p->vz);
    p->on_ground = 0;
    if (move_axis(w, p, 1, p->vy)) {
        if (p->vy < 0) p->on_ground = 1;
        p->vy = 0;
    }
    /* climbing out of water onto a ledge */
    if (p->in_water && in->jump && (hit_x || hit_z)) p->vy = 1400;
    if (p->y < FXI(-32)) { p->y = FXI(WORLD_H); p->vy = 0; }
}

RayHit player_raycast(const World *w, const Player *p)
{
    RayHit r = { 0, 0, 0, 0, 0, 0, 0 };
    fx32 cp = fx_cos((uint16_t)p->pitch);
    fx32 dx = fx_mul(fx_sin(p->yaw), cp), dy = fx_sin((uint16_t)p->pitch), dz = fx_mul(fx_cos(p->yaw), cp);
    fx32 ex = p->x, ey = p->y + EYE_H, ez = p->z;
    int32_t lx = fx_floor(ex), ly = fx_floor(ey), lz = fx_floor(ez);
    int i;
    for (i = 1; i <= 320; i++) {                                 /* 5 blocks in 1/64 steps */
        int32_t bx = fx_floor(ex + dx * i / 64), by = fx_floor(ey + dy * i / 64),
                bz = fx_floor(ez + dz * i / 64);
        bid_t id;
        if (bx == lx && by == ly && bz == lz) continue;
        id = world_get(w, bx, by, bz);
        if (id != B_AIR && id != B_WATER) {
            r.hit = 1; r.x = bx; r.y = by; r.z = bz; r.px = lx; r.py = ly; r.pz = lz;
            return r;
        }
        lx = bx; ly = by; lz = bz;
    }
    return r;
}

int player_overlaps_block(const Player *p, int32_t x, int32_t y, int32_t z)
{
    return p->x + HALF_W > FXI(x) && p->x - HALF_W < FXI(x + 1)
        && p->z + HALF_W > FXI(z) && p->z - HALF_W < FXI(z + 1)
        && p->y + HEIGHT > FXI(y) && p->y < FXI(y + 1);
}
