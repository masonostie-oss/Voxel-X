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
    int off = (int16_t)(s->pl.yaw - b.yaw), k = ms > 100 ? 4096 : ms * 41;
    int walks = s->pl.vx > 200 || s->pl.vx < -200 || s->pl.vz > 200 || s->pl.vz < -200;
    if (!b.on) { b.on = 1; b.yaw = s->pl.yaw; return; }
    if (walks || s->digging) off = off * k / 4096;           /* on the way, or at work: it comes round to where you look */
    else off = off > TWIST ? off - TWIST : off < -TWIST ? off + TWIST : 0;
    b.yaw = (uint16_t)(b.yaw + off);
    b.dist += (CAMERA_FAR - b.dist) * k / 4096;
}

/* the right arm through a swing: degrees up from hanging, and to the left, at so many thousandths of it */
typedef struct { int16_t at, up, across; } ArmKey;
static const ArmKey PUNCH[] = { { 0, 0, 0 }, { 350, 88, 14 }, { 1000, 0, 0 } },
    CHOPS[]  = { { 0, 30, 0 }, { 170, 142, 0 }, { 350, 40, 8 }, { 500, 34, 8 }, { 1000, 30, 0 } },
    SCOOPS[] = { { 0, 20, 0 }, { 150, -12, 0 }, { 350, 48, 0 }, { 620, 82, 20 }, { 1000, 20, 0 } },
    SAWING[] = { { 0, 66, -16 }, { 350, 70, 34 }, { 600, 66, -16 }, { 850, 70, 34 }, { 1000, 66, -12 } },
    SWEEPS[] = { { 0, 24, 0 }, { 140, 104, -44 }, { 400, 84, 40 }, { 650, 62, 66 }, { 1000, 24, 0 } };
static const struct { const ArmKey *k; int n; } ARMS[] = { { PUNCH, 3 }, { CHOPS, 5 }, { SCOOPS, 5 }, { SAWING, 5 }, { SWEEPS, 5 } };

static void arm_at(int kind, int swing, int16_t *up, int16_t *across)
{
    const ArmKey *k = ARMS[kind].k;
    int p = swing * 1000 / 4096, i, a;
    for (i = 1; i < ARMS[kind].n - 1 && p > k[i].at; i++) { }
    a = (p - k[i - 1].at) * 4096 / (k[i].at - k[i - 1].at);
    *up = (int16_t)(DEG(k[i - 1].up) + (DEG(k[i].up) - DEG(k[i - 1].up)) * a / 4096);
    *across = (int16_t)(DEG(k[i - 1].across) + (DEG(k[i].across) - DEG(k[i - 1].across)) * a / 4096);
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
    y->flash = (uint8_t)(b.hurt ? 1 : sim->burn ? 2 : 0);
    for (i = 0; i < ARMOR_N; i++) y->wear[i] = (uint8_t)(sim->armor[i].count ? skin_gear(sim->armor[i].item, copper_stage(&sim->armor[i])) + 1 : 0);
    memset(&y->pose, 0, sizeof(y->pose));
    y->pose.yaw = (int16_t)(s->yaw - b.yaw);
    y->pose.pitch = (int16_t)(s->pitch > DEG(70) ? DEG(70) : s->pitch < -DEG(70) ? -DEG(70) : s->pitch);
    stride = (int)((int64_t)DEG(sim->pl.vx * (int64_t)sim->pl.vx + sim->pl.vz * (int64_t)sim->pl.vz > 1000000 ? 52 : 38) * sn / 4096 * amp / 4096);
    y->pose.leg[0] = (int16_t)stride; y->pose.leg[1] = (int16_t)-stride;
    y->pose.arm[0] = (int16_t)(-stride * 3 / 4 + idle * DEG(2) / 4096);
    y->pose.arm[1] = (int16_t)(stride * 3 / 4 - idle * DEG(2) / 4096);
    if (s->held) y->pose.arm[0] = (int16_t)(y->pose.arm[0] / 2 + DEG(kind == SWING_SCOOP ? 20 : kind == SWING_CHOP ? 30 : 24));
    if (s->swing) arm_at(kind, s->swing, &y->pose.arm[0], &y->pose.across);
    if (s->pull > 1) { y->pose.arm[0] = y->pose.arm[1] = (int16_t)(y->pose.pitch + DEG(88)); y->pose.across = DEG(6); }   /* a drawn bow */
    if (sim->riding) {                                      /* sitting: your hips on the seat, and back a little for your legs */
        y->pose.leg[0] = y->pose.leg[1] = DEG(80);
        y->x -= fx_mul(1400, fx_sin(y->yaw)); y->y -= 2560; y->z -= fx_mul(1400, fx_cos(y->yaw));
    }
    room = camera_room(s->w, s, dx * k, dy * k, dz * k);
    if (b.dist > room) b.dist = room;
    y->on = (uint8_t)(b.dist >= CAMERA_NEAR);
    s->ex += fx_mul(dx, b.dist) * k; s->ey += fx_mul(dy, b.dist) * k; s->ez += fx_mul(dz, b.dist) * k;
    if (k > 0) { s->yaw = (uint16_t)(s->yaw + 32768); s->pitch = (int16_t)-s->pitch; }
}

void body_held(const Scene *s, int layer, BodyHeld *h)
{
    static const uint8_t cube[6][4][3] = {
        { {0,0,0},{0,1,0},{1,1,0},{1,0,0} }, { {0,0,1},{1,0,1},{1,1,1},{0,1,1} },
        { {0,1,0},{0,1,1},{1,1,1},{1,1,0} }, { {0,0,0},{1,0,0},{1,0,1},{0,0,1} },
        { {0,0,0},{0,0,1},{0,1,1},{0,1,0} }, { {1,0,0},{1,1,0},{1,1,1},{1,0,1} } };
    static const uint8_t UV[4][2] = { {0,1},{0,0},{1,0},{1,1} };
    static const uint8_t none[4] = { 0, 0, 0, 0 };
    SkinLook l;
    int f, v, a, tool = s->pose.tool, size = tool ? 14 : 9;        /* sixteenths */
    memset(h, 0, sizeof(*h));
    if (!s->held || !skin_you(none, 0, &l)) return;
    memcpy(h->uv, UV, sizeof(UV));
    h->kind = item_icon_tex(s->held) >= 0 ? 2 : s->held >= I_STICK && s->held < I_END;
    if (!h->kind) return;
    h->n = h->kind == 2 ? 6 : 1;
    for (f = 0; f < h->n; f++) for (v = 0; v < 4; v++) {
        fx32 at[3];                                               /* 1/4096 of a sixteenth, as skin_turned takes them */
        if (h->kind == 2) {                                       /* a small block at the end of the arm */
            at[0] = FXI(-9 + cube[f][v][0] * 6); at[1] = FXI(8 + cube[f][v][1] * 6); at[2] = FXI(cube[f][v][2] * 6);
        } else {                                                  /* upright and ahead, its lower left (a handle's end) in the hand */
            int u = UV[v][0] * 16, w = 16 - UV[v][1] * 16, gu = tool ? 4 : 5, gw = tool ? 4 : 4;
            at[0] = FXI(-6) + layer * FX_ONE / 5;
            at[1] = FXI(13) + (w - gw) * size * FX_ONE / 16;
            at[2] = FXI(1) + (u - gu) * size * FX_ONE / 16;
        }
        skin_turned(&l, 2, &s->body.pose, at);                    /* joint 2: the right arm */
        for (a = 0; a < 3; a++) h->q[f][v][a] = at[a] / 16;
    }
}
