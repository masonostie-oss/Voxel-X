/* 20 TPS player physics and block raycast, fixed point only. SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

#define HALF_W   1229      /* 0.3 */
#define HEIGHT   7373      /* 1.8 */
#define EDGE_STEP 205      /* 0.05: Beta pulls a sneaking move back from an edge this much at a time */

/* the box being moved: the player's, or a creature's while body_move runs */
static fx32 box_hw = HALF_W, box_h = HEIGHT;
int body_through_lily;     /* 1.5: a boat slides over lily pads */
int powder_floor = -1000000;   /* 1.7.6 */
int player_slowed;             /* 1.8.3: a snow skeleton's arrow: the player walks at 0.6 for a while */
static int mover_player;   /* 0.9.4: the player is the body being moved (sneaking's rules are only the player's) */

/* 0.8: as in Beta, a fence stops bodies as a whole cell one and a half blocks tall, so nothing jumps it */
static const Shape FENCE_BOX = { 1, { { 0, 0, 0, 4, 6, 4 }, { 0, 0, 0, 0, 0, 0 } } };

/* 1.9.8: a body already inside a block (a door shut on it, sand or a tree came down on it) could not take a step in any
 * direction. While loose is set, the boxes that hold the body at lx, ly, lz are let through; every other one still stops it */
static int loose, may_loose;   /* may_loose: a walking body (not a boat, a cart or a falling block) is being moved */
static fx32 lx, ly, lz;
static int in_box(int32_t i, int32_t j, int32_t k, const uint8_t *q, int unit, fx32 x, fx32 y, fx32 z)   /* unit: q's in 1/4096 blocks */
{
    return x - box_hw < FXI(i) + q[3] * unit && x + box_hw > FXI(i) + q[0] * unit &&
           y < FXI(j) + q[4] * unit && y + box_h > FXI(j) + q[1] * unit &&
           z - box_hw < FXI(k) + q[5] * unit && z + box_hw > FXI(k) + q[2] * unit;
}

static int box_hits(const World *w, fx32 x, fx32 y, fx32 z)
{
    static const uint8_t WHOLE[6] = { 0, 0, 0, 4, 4, 4 };
    const fx32 hw = box_hw, ht = box_h;
    int32_t x0 = fx_floor(x - hw), x1 = fx_floor(x + hw - 1);
    int32_t y0 = fx_floor(y), y1 = fx_floor(y + ht - 1);
    int32_t z0 = fx_floor(z - hw), z1 = fx_floor(z + hw - 1);
    int32_t i, j, k;
    for (j = y0 - 1; j <= y1; j++) for (k = z0; k <= z1; k++) for (i = x0; i <= x1; i++) {
        bid_t id = world_get(w, i, j, k);
        const BlockInfo *b = &BLOCKS[id];
        const Shape *sh;
        int n;
        if (!b->solid || (body_through_lily && id == B_LILY_PAD)) {
            if (id == B_POWDER_SNOW && mover_player && j >= y0 && j < powder_floor) return 1;   /* 1.7.6: leather boots walk on it */
            continue;
        }
        uint8_t corner[3][6];
        const uint8_t (*bx)[6];
        int nb, unit = 1024;
        if (b->shape == SHAPE_FENCE || b->shape == SHAPE_WALL || b->shape == SHAPE_GATE_X || b->shape == SHAPE_GATE_Z)
            sh = &FENCE_BOX;                          /* 1.4: walls and shut gates stand as tall as fences */
        else if (j < y0) continue;                    /* the cell below counts only for a fence's top half */
        else if (!b->shape || b->shape == SHAPE_BARS) {           /* 1.4: bars stop you along their whole cell */
            if (loose && in_box(i, j, k, WHOLE, 1024, lx, ly, lz)) continue;
            return 1;
        }
        else sh = &SHAPES[b->shape];                  /* slabs, stairs, doors: only their boxes */
        bx = sh->box; nb = sh->n;
        if (stairs_shaped(b->shape)) {                /* 1.4.1: as the stairs beside them turn them */
            bid_t s4[4];
            s4[0] = world_get(w, i + 1, j, k); s4[1] = world_get(w, i - 1, j, k); s4[2] = world_get(w, i, j, k + 1); s4[3] = world_get(w, i, j, k - 1);
            nb = stairs_boxes(id, s4, corner); bx = corner;
        } else if (b->shape == SHAPE_CHEST) {         /* 2.0: to the sixteenth, up to its other half */
            chest_box(chest_pair(w, i, j, k), corner[0]); bx = corner; unit = 256;
        }
        for (n = 0; n < nb; n++)
            if (in_box(i, j, k, bx[n], unit, x, y, z) && !(loose && in_box(i, j, k, bx[n], unit, lx, ly, lz))) return 1;
    }
    return 0;
}

/* move along one axis in sub-block steps; returns 1 if something stopped us */
static int step_axis(const World *w, Player *p, int axis, fx32 d)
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
            if (axis != 1 && may_loose && !loose && box_hits(w, p->x, p->y, p->z)) {   /* 1.9.8: inside it already: out it goes, sideways */
                loose = 1; lx = p->x; ly = p->y; lz = p->z;
                continue;
            }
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

static int move_axis(const World *w, Player *p, int axis, fx32 d)
{
    int hit = step_axis(w, p, axis, d);
    loose = 0;
    return hit;
}

/* walking into something half a block high (a slab, a stair) steps up onto it */
static int move_walk(const World *w, Player *p, int axis, fx32 d)
{
    fx32 start = axis == 0 ? p->x : p->z, moved;
    Player t;
    int hit;
    if (!move_axis(w, p, axis, d)) return 0;
    if (!p->on_ground || p->flying || box_hits(w, p->x, p->y + 2048, p->z)) return 1;
    t = *p;
    t.y += 2048;
    hit = move_axis(w, &t, axis, d - ((axis == 0 ? p->x : p->z) - start));
    moved = axis == 0 ? t.x - p->x : t.z - p->z;
    if (!moved) return 1;
    move_axis(w, &t, 1, -2048);                      /* settle onto the step */
    p->x = t.x; p->y = t.y; p->z = t.z;
    return hit;
}

static int move_body(World *w, Player *p, const TickInput *in, fx32 speed);

int player_tick(World *w, Player *p, const TickInput *in)
{
    int hit;
    mover_player = may_loose = 1;
    hit = move_body(w, p, in, p->flying ? PL_FLY : in->sprint ? PL_SPRINT : PL_WALK);
    mover_player = may_loose = 0;
    return hit;
}

/* 0.9.4: Beta's sneaking at an edge: is there anything under the body moved by dx, dz (the box one block down)? */
static int held_up(const World *w, const Player *p, fx32 dx, fx32 dz) { return box_hits(w, p->x + dx, p->y - FX_ONE, p->z + dz); }
static fx32 edge_cut(fx32 d) { return d < EDGE_STEP && d >= -EDGE_STEP ? 0 : d > 0 ? d - EDGE_STEP : d + EDGE_STEP; }

/* 0.9.4: as in Beta, a sneaking player on the ground never walks off an edge: the move along x, then z, then both,
 * is cut back a twentieth of a block at a time until the ground still holds the body */
static void edge_guard(const World *w, const Player *p, fx32 *mx, fx32 *mz)
{
    fx32 dx = *mx, dz = *mz;
    while (dx && !held_up(w, p, dx, 0)) dx = edge_cut(dx);
    while (dz && !held_up(w, p, 0, dz)) dz = edge_cut(dz);
    while (dx && dz && !held_up(w, p, dx, dz)) { dx = edge_cut(dx); dz = edge_cut(dz); }
    *mx = dx; *mz = dz;
}

void body_move(World *w, Player *p, const TickInput *in, fx32 half_w, fx32 height, fx32 speed)
{
    box_hw = half_w; box_h = height; may_loose = 1;
    (void)move_body(w, p, in, speed);
    may_loose = 0;
    box_hw = HALF_W; box_h = HEIGHT;
}

/* 0.9: moves a vehicle's box by a step, x then z then y, stopping at blocks; no walking, no steps up. Returns the axes
 * that were stopped: 1 x, 2 z, 4 y */
int body_push(World *w, Player *p, fx32 half_w, fx32 height, fx32 dx, fx32 dy, fx32 dz)
{
    int hit = 0;
    box_hw = half_w; box_h = height;
    if (dx && move_axis(w, p, 0, dx)) hit |= 1;
    if (dz && move_axis(w, p, 2, dz)) hit |= 2;
    if (dy && move_axis(w, p, 1, dy)) hit |= 4;
    if (dy) p->on_ground = (hit & 4) && dy < 0;
    box_hw = HALF_W; box_h = HEIGHT;
    return hit;
}

/* 1.9.8: a block that came into the cell x, y, z (a piston) pushes a body out of it along dx, dy, dz, and no farther than the
 * next block lets it. It moved a whole block whatever stood there, so a piston could push you into a wall */
void body_shove(const World *w, Player *p, fx32 half_w, fx32 height, int32_t x, int32_t y, int32_t z, int dx, int dy, int dz)
{
    int axis = dx ? 0 : dy ? 1 : 2, up = dx + dy + dz > 0;
    fx32 lo = axis == 0 ? p->x - half_w : axis == 1 ? p->y : p->z - half_w, hi = lo + (axis == 1 ? height : 2 * half_w);
    fx32 cell = FXI(axis == 0 ? x : axis == 1 ? y : z), d = up ? cell + FX_ONE - lo : cell - hi;
    if ((d > 0) != up) return;
    box_hw = half_w; box_h = height;
    loose = 1; lx = p->x; ly = p->y; lz = p->z;         /* it is inside the block that pushes it */
    step_axis(w, p, axis, d);
    loose = 0;
    box_hw = HALF_W; box_h = HEIGHT;
}

/* 0.9.3: would the player's box at x,y,z (feet) be clear of blocks? */
int player_box_free(const World *w, fx32 x, fx32 y, fx32 z) { return !box_hits(w, x, y, z); }
int body_box_free(const World *w, fx32 x, fx32 y, fx32 z, fx32 half_w, fx32 height)
{
    int hit;
    box_hw = half_w; box_h = height;
    hit = box_hits(w, x, y, z);
    box_hw = HALF_W; box_h = HEIGHT;
    return !hit;
}

/* 1.7.4: does the body's box touch a block of this kind? */
static int in_kind(World *w, const Player *p, int kind)
{
    int x, y, z, x0 = fx_floor(p->x - box_hw), x1 = fx_floor(p->x + box_hw - 1), z0 = fx_floor(p->z - box_hw), z1 = fx_floor(p->z + box_hw - 1);
    for (y = fx_floor(p->y); y <= fx_floor(p->y + box_h - 1); y++)
        for (x = x0; x <= x1; x++)
            for (z = z0; z <= z1; z++)
                if (state_base(world_get(w, x, y, z)) == kind) return 1;
    return 0;
}

/* 0.7.3: does the body's box touch a cobweb? */
static int in_web(World *w, const Player *p)
{
    int x, y, z, x0 = fx_floor(p->x - box_hw), x1 = fx_floor(p->x + box_hw - 1), z0 = fx_floor(p->z - box_hw), z1 = fx_floor(p->z + box_hw - 1);
    for (y = fx_floor(p->y); y <= fx_floor(p->y + box_h - 1); y++)
        for (x = x0; x <= x1; x++)
            for (z = z0; z <= z1; z++)
                if (state_base(world_get(w, x, y, z)) == B_COBWEB) return 1;
    return 0;
}
int player_in_web(World *w, const Player *p) { return in_web(w, p); }

/* 0.8: ladders. A body whose feet are in a ladder's cell climbs it; the wall it hangs on, as a step x, z */
static int ladder_wall(const World *w, const Player *p, int *dx, int *dz)
{
    const BlockInfo *b = &BLOCKS[world_get(w, fx_floor(p->x), fx_floor(p->y), fx_floor(p->z))];
    switch (b->shape) {                               /* a ladder faces away from its wall */
    case SHAPE_LADDER_S: *dx = 0; *dz = -1; return 1;
    case SHAPE_LADDER_N: *dx = 0; *dz = 1; return 1;
    case SHAPE_LADDER_E: *dx = -1; *dz = 0; return 1;
    case SHAPE_LADDER_W: *dx = 1; *dz = 0; return 1;
    }
    return 0;
}
int player_on_ladder(const World *w, const Player *p) { int dx, dz; return !p->flying && ladder_wall(w, p, &dx, &dz); }

static int move_body(World *w, Player *p, const TickInput *in, fx32 speed)
{
    fx32 s = fx_sin(p->yaw), c = fx_cos(p->yaw);
    fx32 wx, wz, keep = 0, mx, mz;
    int hit_x, hit_z, on_ladder = 0, ldx = 0, ldz = 0;

    p->in_water = BLOCKS[world_get(w, fx_floor(p->x), fx_floor(p->y + 2048), fx_floor(p->z))].liquid;   /* 1 water, 2 lava */
    if (p->in_water && !p->flying) speed = p->in_water == LIQ_LAVA ? speed / 4 : speed / 2;
    if (in->fwd && in->strafe) speed = fx_mul(speed, 2896);    /* 1/sqrt(2) */
    if (mover_player && in->down && !p->flying) speed = fx_mul(speed, PL_SNEAK);   /* 0.9.4 */
    if (mover_player && player_slowed && !p->flying) speed = speed * 3 / 5;   /* 1.8.3 */

    /* forward = (sin, cos), right = (-cos, sin) */
    wx = fx_mul(speed, s * in->fwd - c * in->strafe);
    wz = fx_mul(speed, c * in->fwd + s * in->strafe);
    if (p->flying || p->in_water) {
        p->vx = (p->vx + wx) / 2;
        p->vz = (p->vz + wz) / 2;
    } else {
        /* 0.7.3: Beta's walking. Each tick the wanted direction adds a little speed, then friction takes a share away
         * after the move. On the ground friction is strong, so speed comes and goes quickly; on ice it is weak, and in
         * the air weaker still with a small push, so a jump keeps the speed it started with. The top speed is the same */
        bid_t under = p->on_ground ? state_base(world_get(w, fx_floor(p->x), fx_floor(p->y - 256), fx_floor(p->z))) : B_AIR;
        int ice = under == B_ICE || under == B_PACKED_ICE;   /* 1.7.3: packed ice is as slippery */
        fx32 push = !p->on_ground ? AIR_PUSH : ice ? 443 : 1860;   /* air 0.091, ice 0.108, ground 0.454 of the top speed */
        keep = !p->on_ground ? 3727 : ice ? ICE_KEEP : 2236;      /* air 0.91, ice 0.98 x 0.91, ground 0.6 x 0.91 */
        p->vx += fx_mul(wx, push);
        p->vz += fx_mul(wz, push);
    }
    if (!in->fwd && !in->strafe) {
        if (p->vx > -16 && p->vx < 16) p->vx = 0;
        if (p->vz > -16 && p->vz < 16) p->vz = 0;
    }

    if (p->flying) {
        p->vy = in->jump ? PL_FLY_UP : in->down ? -PL_FLY_UP : 0;
    } else if (p->in_water) {
        p->vy = in->jump ? PL_SWIM_UP : p->vy / 2 - 123;
    } else {
        if (in->jump && p->on_ground) p->vy = PL_JUMP;
        else p->vy = fx_mul(p->vy - GRAVITY, 4014);              /* 0.98 */
        if (p->vy < -FALL_FASTEST) p->vy = -FALL_FASTEST;
    }

    if (!p->flying && !p->in_water && ladder_wall(w, p, &ldx, &ldz)) {
        on_ladder = 1;                                  /* 0.8: Beta's ladder: slow across, a slow slide down, held by sneaking */
        if (p->vx > PL_LADDER_SLIDE) p->vx = PL_LADDER_SLIDE;
        if (p->vx < -PL_LADDER_SLIDE) p->vx = -PL_LADDER_SLIDE;
        if (p->vz > PL_LADDER_SLIDE) p->vz = PL_LADDER_SLIDE;
        if (p->vz < -PL_LADDER_SLIDE) p->vz = -PL_LADDER_SLIDE;
        if (p->vy < -PL_LADDER_SLIDE) p->vy = -PL_LADDER_SLIDE;
        if (in->down && p->vy < 0) p->vy = 0;
    }
    if (!p->flying && in_web(w, p)) {                   /* 0.7.3: a web holds the body: a quarter across, a twentieth up and down */
        hit_x = move_walk(w, p, 0, p->vx / 4);
        hit_z = move_walk(w, p, 2, p->vz / 4);
        p->on_ground = 0;
        if (move_axis(w, p, 1, p->vy / 20) && p->vy < 0) p->on_ground = 1;
        p->vx = p->vy = p->vz = 0;
        return (hit_x ? 1 : 0) | (hit_z ? 2 : 0);
    }
    mx = p->vx; mz = p->vz;
    if (!p->flying && in_kind(w, p, B_POWDER_SNOW)) {   /* 1.7.6: sinking in powder snow: slow every way, a jump climbs */
        mx = fx_mul(mx, 2458); mz = fx_mul(mz, 2458); p->vx = mx; p->vz = mz;
        if (in->jump) p->vy = 410;
        else if (p->vy < -205) p->vy = -205;
    }
    if (!p->flying && in_kind(w, p, B_SWEET_BERRY_BUSH)) {   /* 1.7.4: a berry bush holds you back: 0.8 across, 0.75 up and down */
        mx = fx_mul(mx, 3277); mz = fx_mul(mz, 3277); p->vx = mx; p->vz = mz;
        p->vy = fx_mul(p->vy, 3072);
    }
    if (mover_player && in->down && p->on_ground && !p->flying && !p->in_water) edge_guard(w, p, &mx, &mz);   /* 0.9.4 */
    hit_x = move_walk(w, p, 0, mx) || mx != p->vx;
    hit_z = move_walk(w, p, 2, mz) || mz != p->vz;
    if (keep) {                                           /* 0.7.3: friction after the move; a wall stops it dead */
        p->vx = hit_x ? 0 : fx_mul(p->vx, keep);
        p->vz = hit_z ? 0 : fx_mul(p->vz, keep);
    }
    p->on_ground = 0;
    if (move_axis(w, p, 1, p->vy)) {
        if (p->vy < 0) p->on_ground = 1;
        p->vy = 0;
    }
    /* 0.8: pushing into the wall, or walking toward it, climbs: the same 0.2 a tick Beta gives */
    if (on_ladder && (hit_x || hit_z || (in->fwd > 0 && s * ldx + c * ldz > 1229))) p->vy = PL_CLIMB;
    /* climbing out of water onto a ledge */
    if (p->in_water && in->jump && (hit_x || hit_z)) p->vy = 1400;
    if (p->y < FXI(W_Y0(w) - 32)) { p->y = FXI(W_Y1(w)); p->vy = 0; }
    return (hit_x ? 1 : 0) | (hit_z ? 2 : 0);
}

/* the box of a shaped block that holds a point (fx, relative to the block's corner), or NULL */
static uint8_t aim_st[3][6];                         /* 1.4.1: the stairs the ray is in, as their neighbours turn them */
static int aim_n, aim_unit = 1024;                    /* 2.0: a chest's box is in sixteenths (256) */
static const uint8_t *in_shape(const BlockInfo *b, fx32 x, fx32 y, fx32 z)
{
    static const uint8_t PLANT_BOX[6] = { 1, 0, 1, 3, 3, 3 };   /* plants are flat planes; aim at their middle */
    const Shape *sh = &SHAPES[b->shape];
    int n;
    static const uint8_t WALL_TORCH[4][6] = { { 1, 0, 0, 3, 4, 3 }, { 1, 0, 1, 3, 4, 4 }, { 0, 0, 1, 3, 4, 3 }, { 1, 0, 1, 4, 4, 3 } };   /* 1.2: as it leans */
    static const uint8_t FLAT_BOX[6] = { 0, 0, 0, 4, 1, 4 };   /* 0.8.1: wire lies flat; aim at it as a thin plate */
    if ((stairs_shaped(b->shape) || b->shape == SHAPE_CHEST) && aim_n) {
        const int u = aim_unit;
        for (n = 0; n < aim_n; n++) {
            const uint8_t *q = aim_st[n];
            if (x >= q[0] * u && x < q[3] * u && y >= q[1] * u && y < q[4] * u && z >= q[2] * u && z < q[5] * u)
                return q;
        }
        return NULL;
    }
    if (b->shape == SHAPE_CROSS)
        return x >= 1024 && x < 3072 && y >= 0 && y < 3072 && z >= 1024 && z < 3072 ? PLANT_BOX : NULL;
    if (b->shape == SHAPE_FLAT) return y < 1024 ? FLAT_BOX : NULL;
    if (b->shape == SHAPE_RAIL_UP) {                  /* 0.9: an ascending rail: aim at it as a half block */
        static const uint8_t UP_BOX[6] = { 0, 0, 0, 4, 2, 4 };
        return y < 2048 ? UP_BOX : NULL;
    }
    if (b->shape >= SHAPE_TORCH_S && b->shape <= SHAPE_TORCH_W) {     /* 0.7.2: aim at the stick by the wall */
        const uint8_t *q = WALL_TORCH[b->shape - SHAPE_TORCH_S];
        return x >= q[0] * 1024 && x < q[3] * 1024 && y >= q[1] * 1024 && y < q[4] * 1024 && z >= q[2] * 1024 && z < q[5] * 1024 ? q : NULL;
    }
    if (b->shape == SHAPE_SIGN_POST) {                /* 0.9.7: a turned sign: aim at the middle of its cell, post and board */
        static const uint8_t TURNED[6] = { 1, 0, 1, 3, 4, 3 };
        return x >= 1024 && x < 3072 && z >= 1024 && z < 3072 ? TURNED : NULL;
    }
    if (b->shape >= SHAPE_ART_S && b->shape <= SHAPE_ART_W) {   /* 0.9.7: a painting's cell: a thin panel on its wall */
        static const uint8_t ART[4][6] = { { 0, 0, 0, 4, 4, 1 }, { 0, 0, 3, 4, 4, 4 }, { 0, 0, 0, 1, 4, 4 }, { 3, 0, 0, 4, 4, 4 } };
        const uint8_t *q = ART[b->shape - SHAPE_ART_S];
        return x >= q[0] * 1024 && x < q[3] * 1024 && z >= q[2] * 1024 && z < q[5] * 1024 ? q : NULL;
    }
    if (b->shape >= SHAPE_LADDER_S) {                 /* 0.8: a flat plane is aimed at as a quarter-block slab behind it */
        static uint8_t aim[2][6];
        for (n = 0; n < sh->n && n < 2; n++) {
            uint8_t *q = aim[n];
            int a;
            memcpy(q, sh->box[n], 6);
            for (a = 0; a < 3; a++)
                if (q[a] == q[a + 3]) { if (q[a] <= 2) q[a] = (uint8_t)(q[a] - (q[a] > 0)); else q[a + 3]++; }
            if (x >= q[0] * 1024 && x < q[3] * 1024 && y >= q[1] * 1024 && y < q[4] * 1024 && z >= q[2] * 1024 && z < q[5] * 1024)
                return q;
        }
        return NULL;
    }
    for (n = 0; n < sh->n; n++) {
        const uint8_t *q = sh->box[n];
        if (x >= q[0] * 1024 && x < q[3] * 1024 && y >= q[1] * 1024 && y < q[4] * 1024 && z >= q[2] * 1024 && z < q[5] * 1024)
            return q;
    }
    if (b->shape >= SHAPE_LADDER_S)                     /* 0.8: a flat plane has no inside; give it some thickness to aim at */
        for (n = 0; n < sh->n; n++) {
            const uint8_t *q = sh->box[n];
            fx32 lo[3], hi[3], v[3];
            int a, in = 1;
            v[0] = x; v[1] = y; v[2] = z;
            for (a = 0; a < 3; a++) {
                lo[a] = q[a] * 1024; hi[a] = q[a + 3] * 1024;
                if (lo[a] == hi[a]) { lo[a] -= 384; hi[a] += 384; }
                if (v[a] < lo[a] || v[a] >= hi[a]) in = 0;
            }
            if (in) return q;
        }
    return NULL;
}

static RayHit ray(const World *w, const Player *p, int liquids)
{
    RayHit r = { 0, 0, 0, 0, 0, 0, 0, 0 };
    fx32 cp = fx_cos((uint16_t)p->pitch);
    fx32 dx = fx_mul(fx_sin(p->yaw), cp), dy = fx_sin((uint16_t)p->pitch), dz = fx_mul(fx_cos(p->yaw), cp);
    fx32 ex = p->x, ey = p->y + EYE_H, ez = p->z;
    int32_t cx = fx_floor(ex), cy = fx_floor(ey), cz = fx_floor(ez), lx = cx, ly = cy, lz = cz;
    const BlockInfo *b = NULL;                                   /* the shaped block the ray is inside, if any */
    int i;
    for (i = 1; i <= 320; i++) {                                 /* 5 blocks in 1/64 steps */
        fx32 hx = ex + dx * i / 64, hy = ey + dy * i / 64, hz = ez + dz * i / 64;
        int32_t bx = fx_floor(hx), by = fx_floor(hy), bz = fx_floor(hz);
        bid_t id;
        if (bx == cx && by == cy && bz == cz) {
            const uint8_t *q;
            fx32 ox, oy, oz;
            if (!b || !(q = in_shape(b, hx - FXI(bx), hy - FXI(by), hz - FXI(bz)))) continue;
            /* reached the box from inside its own block: "placed against" is the face it came through */
            ox = ex + dx * (i - 1) / 64 - FXI(bx); oy = ey + dy * (i - 1) / 64 - FXI(by); oz = ez + dz * (i - 1) / 64 - FXI(bz);
            lx = bx; ly = by; lz = bz;
            if (oy >= q[4] * aim_unit) ly++;
            else if (oy < q[1] * aim_unit) ly--;
            else if (ox >= q[3] * aim_unit) lx++;
            else if (ox < q[0] * aim_unit) lx--;
            else if (oz >= q[5] * aim_unit) lz++;
            else lz--;
        } else {
            lx = cx; ly = cy; lz = cz;
            if ((bx != cx) + (by != cy) + (bz != cz) > 1) {
                /* 0.8.2: near an edge or a corner one step crossed two or three cell walls. Go through the cells
                 * between in the order the ray crossed the walls: a whole block there is hit, and the cell
                 * before the new one is the one it is placed against (no block lands off to one side) */
                const fx32 E[3] = { ex, ey, ez }, D[3] = { dx, dy, dz };
                const int32_t C[3] = { cx, cy, cz }, N[3] = { bx, by, bz };
                int32_t at[3];
                int ax[3], na = 0, a, k;
                int64_t num[3];
                for (a = 0; a < 3; a++) {
                    if (N[a] == C[a]) continue;
                    num[a] = (int64_t)FXI(N[a] > C[a] ? N[a] : C[a]) - E[a];
                    if (num[a] < 0) num[a] = -num[a];
                    for (k = na; k > 0; k--) {               /* sorted by the time the ray reaches each wall */
                        int b2 = ax[k - 1];
                        int64_t db = D[b2] < 0 ? -(int64_t)D[b2] : D[b2], da = D[a] < 0 ? -(int64_t)D[a] : D[a];
                        if (num[b2] * da <= num[a] * db) break;
                        ax[k] = b2;
                    }
                    ax[k] = a;
                    na++;
                }
                at[0] = cx; at[1] = cy; at[2] = cz;
                for (k = 0; k < na - 1; k++) {
                    int32_t px2 = at[0], py2 = at[1], pz2 = at[2];
                    at[ax[k]] = N[ax[k]];
                    if (at[1] < W_Y0(w) || at[1] >= W_Y1(w)) { lx = at[0]; ly = at[1]; lz = at[2]; continue; }
                    id = world_get(w, at[0], at[1], at[2]);
                    if (id != B_AIR && !BLOCKS[id].shape && (!BLOCKS[id].liquid || liquids)) {
                        r.hit = 1; r.x = at[0]; r.y = at[1]; r.z = at[2]; r.px = px2; r.py = py2; r.pz = pz2; r.hy = hy;
                        return r;
                    }
                    lx = at[0]; ly = at[1]; lz = at[2];
                }
            }
            cx = bx; cy = by; cz = bz;
            id = world_get(w, bx, by, bz);
            b = BLOCKS[id].shape && !BLOCKS[id].liquid ? &BLOCKS[id] : NULL;
            aim_n = 0; aim_unit = 1024;
            if (b && b->shape == SHAPE_CHEST) { chest_box(chest_pair(w, bx, by, bz), aim_st[0]); aim_n = 1; aim_unit = 256; }
            if (b && stairs_shaped(b->shape)) {
                bid_t s4[4];
                s4[0] = world_get(w, bx + 1, by, bz); s4[1] = world_get(w, bx - 1, by, bz);
                s4[2] = world_get(w, bx, by, bz + 1); s4[3] = world_get(w, bx, by, bz - 1);
                aim_n = stairs_boxes(id, s4, aim_st);
            }
            if (id == B_AIR || (BLOCKS[id].liquid && !liquids)) continue;
            if (b && !in_shape(b, hx - FXI(bx), hy - FXI(by), hz - FXI(bz))) continue;   /* past a slab, over a stair */
        }
        r.hit = 1; r.x = bx; r.y = by; r.z = bz; r.px = lx; r.py = ly; r.pz = lz; r.hy = hy;
        return r;
    }
    return r;
}

RayHit player_raycast(const World *w, const Player *p) { return ray(w, p, 0); }
/* the same ray, but it stops at water and lava too (buckets) */
RayHit player_raycast_liquid(const World *w, const Player *p) { return ray(w, p, 1); }

int player_overlaps_block(const Player *p, int32_t x, int32_t y, int32_t z)
{
    return p->x + HALF_W > FXI(x) && p->x - HALF_W < FXI(x + 1)
        && p->z + HALF_W > FXI(z) && p->z - HALF_W < FXI(z + 1)
        && p->y + HEIGHT > FXI(y) && p->y < FXI(y + 1);
}
