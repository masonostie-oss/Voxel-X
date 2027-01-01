/* 1.9.8: how creatures hold themselves (move.h): heads look at you, arms hang, rise and strike, tails and ears move.
 * Drawing only: it reads the Sim and never changes it. SPDX-License-Identifier: MIT */
#include "move.h"
#include <string.h>

#define DEG(d) ((d) * 65536 / 360)
#define POSE_NEAR 20                      /* blocks: creatures farther off hold still (the DSi draws none past this) */
#define DETAIL_NEAR 9                     /* and tails, ears and wings move nearer than this on small screens */
#define CALM_NEAR 8                       /* an animal looks at you from this near, */
#define REACH FXI(3)                      /* a monster lifts its arms to hit from this near */

typedef struct {
    uint8_t kind, cool, near, after;      /* near: 0 not, 1 drawn, 2 details too */
    uint16_t age, shot_ms;                /* shot_ms: left of a strike or a throw */
    int16_t yaw, pitch, arm;              /* where it is going */
    uint8_t busy;                         /* a tamed wolf wags faster */
} Aim;
static Aim aim[MOB_MAX];
static MobPose pose[MOB_MAX];
static uint32_t ticks, clock_ms;

void pose_reset(void) { memset(aim, 0, sizeof(aim)); memset(pose, 0, sizeof(pose)); ticks = clock_ms = 0; }
const MobPose *pose_all(void) { return pose; }

static uint32_t mix(uint32_t a) { a *= 2654435761u; a ^= a >> 15; a *= 2246822519u; return a ^ a >> 13; }
static int hold(int v, int most) { return v > most ? most : v < -most ? -most : v; }
static int has_arms(int k) { return k == MOB_ZOMBIE || k == MOB_SKELETON || k == MOB_VAMPIRE; }   /* painted level; the Raider's and the Ghost's are painted as they hold them */

/* how far its head turns, degrees, and how high its eyes are (0: its head doesn't turn) */
static int head_of(const Mob *m, fx32 *eye)
{
    switch (m->kind) {
    case MOB_ZOMBIE: case MOB_SKELETON: case MOB_PIGMAN: case MOB_VAMPIRE: *eye = 28 * 256; return 60;
    case MOB_COW: *eye = 18 * 256; return 42;
    case MOB_SHEEP: case MOB_STAG: *eye = 17 * 256; return 42;
    case MOB_PIG: case MOB_WOLF: *eye = 11 * 256; return 42;
    case MOB_CHICKEN: *eye = 11 * 256; return 55;
    case MOB_SPIDER: *eye = 4 * 256; return 22;
    case MOB_GHAST: *eye = 28 * 256; return 45;
    case MOB_FROST: *eye = 22 * 256; return 60;
    default: return 0;
    }
}

void pose_tick(const World *w, const Sim *s)
{
    int i;
    ticks++;
    for (i = 0; i < MOB_MAX; i++) {
        const Mob *m = &s->mob[i];
        Aim *a = &aim[i];
        fx32 dx, dy, dz, ax, az, hd, eye = 0;
        int most, look, rel, after, was;
        if (!m->health) { a->kind = 0; a->near = 0; continue; }
        dx = YOU_IN(s).pl.x - m->b.x; dz = YOU_IN(s).pl.z - m->b.z;
        ax = dx < 0 ? -dx : dx; az = dz < 0 ? -dz : dz;
        if (ax > FXI(POSE_NEAR) || az > FXI(POSE_NEAR) || !(most = head_of(m, &eye))) { a->kind = 0; a->near = 0; continue; }
        if (a->kind != m->kind || m->age < a->age) {          /* a new one in this place */
            memset(a, 0, sizeof(*a)); memset(&pose[i], 0, sizeof(pose[i]));
            a->kind = m->kind; a->cool = 255;
        }
        a->age = m->age;
        hd = ax > az ? ax + az * 3 / 8 : az + ax * 3 / 8;       /* within a twelfth of the true distance */
        a->near = (uint8_t)(!w->lean_mesh || (ax < FXI(DETAIL_NEAR) && az < FXI(DETAIL_NEAR)) ? 2 : 1);
        a->busy = (uint8_t)(m->kind == MOB_WOLF ? (m->flags & MF_TAMED) ? 2 : (m->flags & MF_ANGRY) ? 0 : 1 : 1);
        dy = YOU_IN(s).pl.y + EYE_H - m->b.y - eye;
        after = hd < FXI(16) && dy < FXI(12) && dy > -FXI(12) && mob_after_player(s, &YOU_IN(s), m);
        /* an animal looks up at you about half of the time, a few seconds long; one that's after you, or yours, always */
        look = after || (hd < FXI(CALM_NEAR) && (a->busy == 2 || mix(ticks / 70 + (uint32_t)i * 977) % 2));
        if (YOU_IN(s).riding == i + 1 || !YOU_IN(s).health) look = 0;
        a->yaw = a->pitch = 0;
        if (look) {
            rel = (int16_t)(yaw_toward(dx, dz) - m->b.yaw);
            if (rel > DEG(110) || rel < -DEG(110)) look = 0;      /* you're behind it */
            else { a->yaw = (int16_t)hold(rel, DEG(most)); a->pitch = (int16_t)hold((int16_t)yaw_toward(dy, hd), DEG(30)); }
        }
        if (!look) {                                          /* else it looks about now and then */
            uint32_t r = mix(ticks / 45 + (uint32_t)i * 7919);
            if (r % 3 == 0) a->yaw = (int16_t)((r >> 8 & 1) ? DEG(18) : -DEG(18));
        }
        was = a->cool;
        a->cool = m->cool;
        a->after = (uint8_t)after;
        if (m->cool > was) a->shot_ms = 160;                   /* it struck, shot or threw just now */
        if (has_arms(m->kind)) {
            if (!after) a->arm = -DEG(68);                     /* they hang by its sides */
            else if (m->kind != MOB_SKELETON && hd < REACH && m->cool <= 8) a->arm = DEG(48);   /* raised to strike */
            else a->arm = 0;
        } else a->arm = 0;
    }
}

static int16_t go(int16_t v, int to, int k)                   /* k of 4096 of the way there */
{
    int d = to - v;
    return (int16_t)(d < 40 && d > -40 ? to : v + d * k / 4096);
}

void pose_frame(const Sim *s, int ms)
{
    int i, slow = ms * 4096 / 130, quick = ms * 4096 / 60;
    if (slow > 4096) slow = 4096;
    if (quick > 4096) quick = 4096;
    clock_ms += (uint32_t)ms;
    for (i = 0; i < MOB_MAX; i++) {
        const Mob *m = &s->mob[i];
        Aim *a = &aim[i];
        MobPose *p = &pose[i];
        uint32_t t = clock_ms + (uint32_t)i * 3137;
        if (!a->near || a->kind != m->kind) {
            if (p->yaw || p->pitch || p->arm[0] || p->arm[1] || p->tail || p->ear || p->wing) memset(p, 0, sizeof(*p));
            continue;
        }
        if (a->shot_ms) a->shot_ms = (uint16_t)(a->shot_ms > ms ? a->shot_ms - ms : 0);
        p->yaw = go(p->yaw, a->yaw, slow);
        p->pitch = go(p->pitch, a->pitch, slow);
        if (has_arms(m->kind)) {
            int l = a->arm, r = a->arm, k = slow;
            if (a->shot_ms) { l = r = m->kind == MOB_SKELETON ? DEG(12) : -DEG(16); k = quick; }   /* the blow falls; a bow kicks */
            else if (!a->after && m->b.on_ground && (m->b.vx > 200 || m->b.vx < -200 || m->b.vz > 200 || m->b.vz < -200)) {
                /* they swing with its steps, each against the leg on its side (core/skin.c, skin_look) */
                fx32 sw = fx_sin((uint16_t)((fx_mul(m->b.x, fx_sin(m->b.yaw)) + fx_mul(m->b.z, fx_cos(m->b.yaw))) * 16));
                l -= fx_mul(sw, DEG(17)); r += fx_mul(sw, DEG(17));
                k = quick;
            }
            p->arm[0] = go(p->arm[0], l, k);
            p->arm[1] = go(p->arm[1], r, k);
        } else if (m->kind == MOB_PIGMAN) {                   /* the cleaver comes down with the blow, and drops while it's off balance */
            fx32 sw = m->b.on_ground && (m->b.vx > 200 || m->b.vx < -200 || m->b.vz > 200 || m->b.vz < -200)
                      ? fx_sin((uint16_t)((fx_mul(m->b.x, fx_sin(m->b.yaw)) + fx_mul(m->b.z, fx_cos(m->b.yaw))) * 16)) : 0;
            int calm = !(m->flags & MF_ANGRY) && !RAIDER_LIFTS(m);
            p->arm[0] = go(p->arm[0], -fx_mul(sw, DEG(17)), quick);
            p->arm[1] = go(p->arm[1], RAIDER_OPEN(m) ? -DEG(50) : a->shot_ms ? -DEG(35) : calm ? fx_mul(sw, DEG(17)) : 0, quick);
        } else if (m->kind == MOB_GHAST) {                    /* its sleeves drift */
            p->arm[0] = (int16_t)fx_mul(fx_sin((uint16_t)(t * 24)), DEG(9));
            p->arm[1] = (int16_t)fx_mul(fx_sin((uint16_t)(t * 24 + 9000)), DEG(9));
        } else if (m->kind == MOB_FROST) p->arm[0] = p->arm[1] = go(p->arm[0], a->shot_ms ? DEG(38) : 0, a->shot_ms ? quick : slow);
        if (a->near < 2) { p->tail = p->ear = p->wing = 0; continue; }
        switch (m->kind) {
        case MOB_WOLF:
            p->tail = (int16_t)(a->busy == 2 ? fx_mul(fx_sin((uint16_t)(t * 145)), DEG(26)) : a->busy ? fx_mul(fx_sin((uint16_t)(t * 45)), DEG(9)) : 0);
            break;
        case MOB_COW: case MOB_STAG: {                        /* a swish or two, then a rest */
            fx32 e = fx_sin((uint16_t)(t * 12));
            p->tail = (int16_t)(e > 0 ? fx_mul(fx_mul(fx_sin((uint16_t)(t * (m->kind == MOB_COW ? 48 : 110))), e), DEG(18)) : 0);
            break; }
        case MOB_CHICKEN:                                     /* it flaps as it falls */
            p->wing = go(p->wing, m->b.on_ground || m->b.in_water ? 0 : DEG(48) + fx_mul(fx_sin((uint16_t)(t * 700)), DEG(32)), quick * 2 > 4096 ? 4096 : quick * 2);
            break;
        default: break;
        }
        if (m->kind == MOB_PIG || m->kind == MOB_SHEEP || m->kind == MOB_WOLF) {   /* an ear flick every few seconds */
            p->ear = (int16_t)(mix(t >> 8) % 11 == 0 ? fx_mul(fx_sin((uint16_t)((t & 255) * 128)), DEG(30)) : 0);
        }
    }
}
