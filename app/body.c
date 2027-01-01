/* 1.9.8: you, seen from outside (body.h). SPDX-License-Identifier: MIT */
#include "body.h"
#include "swing.h"
#include <string.h>

#define DEG(d) ((d) * 65536 / 360)
#define CAMERA_FAR FXI(4)                 /* how far the camera stands off */
#define CAMERA_NEAR 2600                  /* nearer than this it would be inside your head: you aren't drawn */
#define CAMERA_BOX 820                    /* half as wide as the room it needs, so no wall is cut open */
#define TWIST DEG(45)                     /* your head turns this far before your body follows */

static struct {
    int on, hurt;
    uint16_t yaw;
    fx32 dist;                            /* the camera's: in at once at a wall, out again smoothly */
} b;

void body_reset(void) { memset(&b, 0, sizeof(b)); }
void body_tick(const Sim *s, uint32_t ev)
{
    (void)s;
    if (ev & SIM_EV_HURT) b.hurt = 10;
    else if (b.hurt) b.hurt--;
}

void body_frame(const Sim *s, int ms)
{
    int off = (int16_t)(YOU_IN(s).pl.yaw - b.yaw), k = ms > 100 ? 4096 : ms * 41;
    int walks = YOU_IN(s).pl.vx > 200 || YOU_IN(s).pl.vx < -200 || YOU_IN(s).pl.vz > 200 || YOU_IN(s).pl.vz < -200;
    if (!b.on) { b.on = 1; b.yaw = YOU_IN(s).pl.yaw; return; }
    if (walks || YOU_IN(s).digging) off = off * k / 4096;           /* on the way, or at work: it comes round to where you look */
    else off = off > TWIST ? off - TWIST : off < -TWIST ? off + TWIST : 0;
    b.yaw = (uint16_t)(b.yaw + off);
    b.dist += (CAMERA_FAR - b.dist) * k / 4096;
}

/* the right arm through a swing: degrees up from hanging, and to the left, and how far the wrist lays what it holds forward,
 * at so many thousandths of it. A punch starts and ends where the arm rests */
typedef struct { int16_t at, up, across, wrist; } ArmKey;
static const ArmKey PUNCH[] = { { 0, 0, 0, 0 }, { 350, 88, 14, 50 }, { 1000, 0, 0, 0 } },
    CHOPS[]  = { { 0, 26, 0, 0 }, { 170, 142, 0, 0 }, { 350, 44, 8, 44 }, { 500, 38, 8, 40 }, { 1000, 26, 0, 0 } },
    SCOOPS[] = { { 0, 24, 0, 0 }, { 150, -8, 0, 20 }, { 350, 46, 0, 78 }, { 620, 80, 20, 40 }, { 1000, 24, 0, 0 } },
    SAWING[] = { { 0, 52, -16, 48 }, { 350, 74, 30, 68 }, { 600, 52, -16, 48 }, { 850, 74, 30, 68 }, { 1000, 52, -12, 48 } },
    SWEEPS[] = { { 0, 28, 0, 0 }, { 140, 104, -44, 30 }, { 400, 84, 40, 72 }, { 650, 62, 66, 56 }, { 1000, 28, 0, 0 } };
static const struct { const ArmKey *k; int n; } ARMS[] = { { PUNCH, 3 }, { CHOPS, 5 }, { SCOOPS, 5 }, { SAWING, 5 }, { SWEEPS, 5 } };

static int part(int from, int to, int a) { return DEG(from) + (DEG(to) - DEG(from)) * a / 4096; }
static void arm_at(int kind, int swing, int rest, Body *y)
{
    const ArmKey *k = ARMS[kind].k;
    int p = swing * 1000 / 4096, n = ARMS[kind].n, i, a, u0, u1;
    for (i = 1; i < n - 1 && p > k[i].at; i++) { }
    a = (p - k[i - 1].at) * 4096 / (k[i].at - k[i - 1].at);
    u0 = kind == SWING_PLAIN && i == 1 ? rest : k[i - 1].up;
    u1 = kind == SWING_PLAIN && i == n - 1 ? rest : k[i].up;
    y->pose.arm[0] = (int16_t)part(u0, u1, a);
    y->pose.across = (int16_t)part(k[i - 1].across, k[i].across, a);
    y->wrist = (int16_t)part(k[i - 1].wrist, k[i].wrist, a);
}

/* how far off the eye the camera can stand that way before something solid is in it, in steps of an eighth of a block */
static fx32 camera_room(const World *w, const Scene *s, fx32 dx, fx32 dy, fx32 dz)
{
    int i;
    for (i = 1; i <= CAMERA_FAR / 512; i++)
        if (!body_box_free(w, s->ex + dx * i / 8, s->ey + dy * i / 8 - CAMERA_BOX, s->ez + dz * i / 8, CAMERA_BOX, 2 * CAMERA_BOX)) break;
    return (i - 1) * 512;
}

void body_scene(Scene *s, const Sim *sim, fx32 walk, int amp)
{
    Body *y = &s->body;
    fx32 cp = fx_cos((uint16_t)s->pitch), dx = fx_mul(fx_sin(s->yaw), cp), dy = fx_sin((uint16_t)s->pitch), dz = fx_mul(fx_cos(s->yaw), cp), room;
    int i, kind = swing_kind(s->held), stride, k = s->view == VIEW_FRONT ? 1 : -1;
    int32_t sn = fx_sin((uint16_t)(walk * 20 / 3)), idle = fx_sin((uint16_t)(s->ms * 18));       /* a stride is 2.4 blocks; a breath 3.6 s */
    y->x = s->ex; y->y = s->ey - EYE_H; y->z = s->ez;
    y->yaw = b.yaw;
    y->flash = (uint8_t)(b.hurt ? 1 : YOU_IN(sim).burn ? 2 : 0);
    for (i = 0; i < ARMOR_N; i++) y->wear[i] = (uint8_t)(YOU_IN(sim).armor[i].count ? skin_gear(YOU_IN(sim).armor[i].item, copper_stage(&YOU_IN(sim).armor[i])) + 1 : 0);
    memset(&y->pose, 0, sizeof(y->pose));
    y->pose.yaw = (int16_t)(s->yaw - b.yaw);
    y->pose.pitch = (int16_t)(s->pitch > DEG(70) ? DEG(70) : s->pitch < -DEG(70) ? -DEG(70) : s->pitch);
    stride = (int)((int64_t)DEG(YOU_IN(sim).pl.vx * (int64_t)YOU_IN(sim).pl.vx + YOU_IN(sim).pl.vz * (int64_t)YOU_IN(sim).pl.vz > 1000000 ? 52 : 38) * sn / 4096 * amp / 4096);
    y->pose.leg[0] = (int16_t)stride; y->pose.leg[1] = (int16_t)-stride;
    y->pose.arm[0] = (int16_t)(-stride * 3 / 4 + idle * DEG(2) / 4096);
    y->pose.arm[1] = (int16_t)(stride * 3 / 4 - idle * DEG(2) / 4096);
    if (s->held) y->pose.arm[0] = (int16_t)(y->pose.arm[0] / 2 + DEG(held_arm(s->held)));
    y->wrist = 0;
    if (s->swing) arm_at(kind, s->swing, held_arm(s->held), y);
    if (s->pull > 1) { y->pose.arm[0] = y->pose.arm[1] = (int16_t)(y->pose.pitch + DEG(88)); y->pose.across = DEG(6); y->wrist = 0; }   /* a drawn bow */
    if (YOU_IN(sim).riding) {                                      /* sitting: your hips on the seat, and back a little for your legs */
        y->pose.leg[0] = y->pose.leg[1] = DEG(80);
        y->x -= fx_mul(1400, fx_sin(y->yaw)); y->y -= 2560; y->z -= fx_mul(1400, fx_cos(y->yaw));
    }
    room = camera_room(s->w, s, dx * k, dy * k, dz * k);
    if (b.dist > room) b.dist = room;
    y->on = (uint8_t)(b.dist >= CAMERA_NEAR);
    s->ex += fx_mul(dx, b.dist) * k; s->ey += fx_mul(dy, b.dist) * k; s->ez += fx_mul(dz, b.dist) * k;
    if (k > 0) { s->yaw = (uint16_t)(s->yaw + 32768); s->pitch = (int16_t)-s->pitch; }
}

void body_held(const Scene *s, Held *h)
{
    static const uint8_t none[4] = { 0, 0, 0, 0 };
    SkinLook l;
    fx32 far[3];
    int f, v, a;
    h->n = 0;
    if (!s->held || !skin_you(none, 0, &l)) return;
    *h = *held_shape(s->held, s->pull > 1 ? HELD_DRAWN : HELD_BODY);
    for (a = 0; a < 3; a++) far[a] = h->q[0].q[0][a] + h->thick[a];
    if (s->body.wrist) {                              /* laid forward about the fist */
        fx32 sn = fx_sin((uint16_t)s->body.wrist), cs = fx_cos((uint16_t)s->body.wrist);
        for (f = 0; f <= h->n; f++) for (v = 0; v < (f < h->n ? 4 : 1); v++) {
            fx32 *p = f < h->n ? h->q[f].q[v] : far, u = p[1] - FXI(13), z = p[2];
            p[1] = FXI(13) + fx_mul(u, cs) - fx_mul(z, sn);
            p[2] = fx_mul(u, sn) + fx_mul(z, cs);
        }
    }
    if (h->flat) skin_turned(&l, 2, &s->body.pose, far);      /* joint 2: the right arm */
    for (f = 0; f < h->n; f++) for (v = 0; v < 4; v++) {
        fx32 *at = h->q[f].q[v];
        skin_turned(&l, 2, &s->body.pose, at);
        for (a = 0; a < 3; a++) at[a] /= 16;
    }
    if (h->flat) for (a = 0; a < 3; a++) h->thick[a] = far[a] / 16 - h->q[0].q[0][a];
}

static void turned(fx32 *a, fx32 *b, int32_t by)          /* a toward b */
{
    fx32 s = fx_sin((uint16_t)by), c = fx_cos((uint16_t)by), x = *a, y = *b;
    *a = fx_mul(x, c) - fx_mul(y, s);
    *b = fx_mul(x, s) + fx_mul(y, c);
}
void body_rod_tip(const Scene *s, fx32 tip[3])
{
    static Held b;
    const Held *h = &b;
    int k, out = s->body.on;
    if (out) body_held(s, &b); else h = held_shape(s->held, HELD_EYE);
    if (!h->flat) { tip[0] = 1200; tip[1] = -900; tip[2] = -2900; return; }
    for (k = 0; k < 3; k++) {                         /* dot 12.5, 3 of its picture, from the lower left corner */
        const HeldQuad *q = &h->q[0];
        tip[k] = q->q[0][k] + (q->q[1][k] - q->q[0][k]) * 25 / 32 + (q->q[3][k] - q->q[0][k]) * 26 / 32;
    }
    if (!out) {                                       /* as the renderers turn the hand */
        turned(&tip[0], &tip[1], s->pose.turn[2]);
        turned(&tip[1], &tip[2], s->pose.turn[0]);
        turned(&tip[2], &tip[0], s->pose.turn[1]);
        for (k = 0; k < 3; k++) tip[k] += s->pose.at[k] + s->hand[k];
    } else {                                          /* the world's directions, then the camera's, as rod_line has them */
        fx32 x, y, z, flat, sy = fx_sin(s->yaw), cy = fx_cos(s->yaw), sp = fx_sin((uint16_t)s->pitch), cp = fx_cos((uint16_t)s->pitch);
        turned(&tip[2], &tip[0], s->body.yaw);
        x = tip[0] + s->body.x - s->ex; y = tip[1] + s->body.y - s->ey; z = tip[2] + s->body.z - s->ez;
        flat = fx_mul(x, sy) + fx_mul(z, cy);
        tip[0] = fx_mul(z, sy) - fx_mul(x, cy);
        tip[1] = fx_mul(y, cp) - fx_mul(flat, sp);
        tip[2] = -(fx_mul(flat, cp) + fx_mul(y, sp));
    }
}
