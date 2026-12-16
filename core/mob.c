/* 0.6 creatures: animals and monsters, arrows, spawning, dungeon spawners and explosions.
 * Integer only, and only the 3 x 3 columns around the player change, so a run is the same
 * at any view distance. SPDX-License-Identifier: MIT */
#include "core.h"
#include "sim_int.h"
#include <string.h>

#define PL_HW 1229                    /* the player's box: half width and height (see player.c) */
#define PL_H  7373

typedef struct {
    const char *name;
    uint8_t health;                   /* half hearts */
    fx32 hw, h, speed;                /* box half width and height; walking speed */
    uint8_t hostile, dmg;             /* dmg: a melee hit on the player */
    item_t drop;
    uint8_t most;                     /* drops 0..most of it */
} MobInfo;

static const MobInfo MOBS[MOB_KINDS] = {
    { "Pig",      10, 1843, 3686, 410, 0, 0, I_PORKCHOP,  2 },
    { "Cow",      10, 1843, 5325, 410, 0, 0, I_LEATHER,   2 },
    { "Sheep",     8, 1843, 5325, 410, 0, 0, B_WOOL,      1 },
    { "Chicken",   4,  819, 2867, 380, 0, 0, I_FEATHER,   2 },
    { "Zombie",   20, 1229, 7373, 470, 1, 3, I_FEATHER,   2 },
    { "Skeleton", 20, 1229, 7373, 470, 1, 0, I_ARROW,     2 },
    { "Creeper",  20, 1229, 6963, 450, 1, 0, I_GUNPOWDER, 2 },
    { "Spider",   16, 2867, 3686, 650, 1, 2, I_STRING,    2 },
};

enum { MF_WALK = 16, MF_PANIC = 32 };
#define FUSE_TICKS 30
#define ANIMALS_MAX  8                /* how many animals and monsters at once */
#define MONSTERS_MAX 8

const char *mob_name(int kind) { return kind >= 0 && kind < MOB_KINDS ? MOBS[kind].name : "?"; }

/* ---- integer helpers ---- */
static uint32_t isqrt64(uint64_t v)
{
    uint64_t r = 0, bit = (uint64_t)1 << 62;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1;
        bit >>= 2;
    }
    return (uint32_t)r;
}

static fx32 len3(fx32 a, fx32 b, fx32 c) { return (fx32)isqrt64((uint64_t)((int64_t)a * a + (int64_t)b * b + (int64_t)c * c)); }

uint16_t yaw_toward(fx32 dx, fx32 dz)
{
    int64_t ax = dx < 0 ? -(int64_t)dx : dx, az = dz < 0 ? -(int64_t)dz : dz;
    uint32_t a, t;
    if (!ax && !az) return 0;
    /* atan(t) on 0..1 is close to t*pi/4 + 0.273*t*(1-t); 8192 = 45 degrees */
    if (ax <= az) { t = (uint32_t)(ax * 4096 / az); a = (8192u * t + 2850u * (t * (4096u - t) / 4096u)) / 4096u; }
    else          { t = (uint32_t)(az * 4096 / ax); a = 16384u - (8192u * t + 2850u * (t * (4096u - t) / 4096u)) / 4096u; }
    if (dz < 0) a = 32768u - a;
    if (dx < 0) a = 65536u - a;
    return (uint16_t)a;
}

/* where along a ray (unit direction d, from e) it enters a box, in blocks; -1 = it misses */
static fx32 ray_box(const fx32 e[3], const fx32 d[3], const fx32 lo[3], const fx32 hi[3])
{
    fx32 tmin = 0, tmax = FXI(64);
    int a;
    for (a = 0; a < 3; a++) {
        fx32 t1, t2;
        if (d[a] == 0) {
            if (e[a] < lo[a] || e[a] > hi[a]) return -1;
            continue;
        }
        t1 = fx_div(lo[a] - e[a], d[a]);
        t2 = fx_div(hi[a] - e[a], d[a]);
        if (t1 > t2) { fx32 x = t1; t1 = t2; t2 = x; }
        if (t1 > tmin) tmin = t1;
        if (t2 < tmax) tmax = t2;
        if (tmin > tmax) return -1;
    }
    return tmin;
}

static int solid_at(const World *w, fx32 x, fx32 y, fx32 z) { return BLOCKS[world_get(w, fx_floor(x), fx_floor(y), fx_floor(z))].solid; }

/* nothing that stops light between here and the sky */
static int open_sky(const World *w, int32_t x, int32_t y, int32_t z)
{
    for (; y < WORLD_H; y++) {
        bid_t b = world_get(w, x, y, z);
        if (BLOCKS[b].opaque || BLOCKS[b].liquid) return 0;
    }
    return 1;
}

/* can the eye at a see the eye at b? Half-block steps through the blocks between */
static int can_see(const World *w, fx32 ax, fx32 ay, fx32 az, fx32 bx, fx32 by, fx32 bz)
{
    fx32 d = len3(bx - ax, by - ay, bz - az);
    int n = fx_floor(d * 2) + 1, i;
    if (n > 40) return 0;
    for (i = 1; i < n; i++) {
        fx32 x = ax + (fx32)((int64_t)(bx - ax) * i / n), y = ay + (fx32)((int64_t)(by - ay) * i / n), z = az + (fx32)((int64_t)(bz - az) * i / n);
        if (BLOCKS[world_get(w, fx_floor(x), fx_floor(y), fx_floor(z))].opaque) return 0;
    }
    return 1;
}

/* dark enough for monsters: under cover or at night, and no lamp or lava close by */
static int dark_spot(const World *w, const Sim *s, int32_t x, int32_t y, int32_t z)
{
    int32_t i, j, k;
    if (!(sky_dark(s->time) >= 8 || !open_sky(w, x, y + 2, z))) return 0;
    for (j = y - 2; j <= y + 2; j++) for (k = z - 3; k <= z + 3; k++) for (i = x - 3; i <= x + 3; i++)
        if (BLOCKS[world_get(w, i, j, k)].emit >= 8) return 0;
    return 1;
}

/* ---- life and death ---- */
static void mob_die(Sim *s, Mob *m)
{
    const MobInfo *t = &MOBS[m->kind];
    fx32 x = m->b.x, y = m->b.y + t->h / 2, z = m->b.z;
    int n = (int)(sim_rand(s) % (t->most + 1u));
    if (m->kind == MOB_SHEEP) n = (m->flags & MF_SHEARED) ? 0 : 1;
    sim_drop_item(s, x, y, z, t->drop, n);
    if (m->kind == MOB_SKELETON) sim_drop_item(s, x, y, z, I_BONE, (int)(sim_rand(s) % 3));
    s->hash = sim_mix(s->hash, 0xDE000000u | m->kind);
    memset(m, 0, sizeof(*m));
}

/* returns 1 if it took the hit (not still flashing from the last one) */
static int mob_damage(Sim *s, Mob *m, int dmg, fx32 kx, fx32 kz)
{
    if (m->hurt || !m->health) return 0;
    m->hurt = 10;
    m->b.vx += kx; m->b.vz += kz;
    if (m->b.on_ground) m->b.vy = 1600;
    if (MOBS[m->kind].hostile) m->flags |= MF_ANGRY;
    else {                                             /* animals run */
        m->flags = (uint8_t)((m->flags | MF_PANIC | MF_WALK));
        m->wait = 60;
        m->b.yaw = (uint16_t)(yaw_toward(kx, kz) + (int)(sim_rand(s) % 8192) - 4096);
    }
    if (m->kind == MOB_SHEEP && !(m->flags & MF_SHEARED)) {   /* a hit sheep sheds its wool, as in Beta */
        sim_drop_item(s, m->b.x, m->b.y + FXI(1), m->b.z, B_WOOL, 1 + (int)(sim_rand(s) % 3));
        m->flags |= MF_SHEARED;
    }
    s->hash = sim_mix(s->hash, 0xDA000000u | (uint32_t)dmg);
    if (dmg >= m->health) mob_die(s, m);
    else m->health = (uint8_t)(m->health - dmg);
    return 1;
}

static Mob *mob_new(Sim *s, int kind, int32_t x, int32_t y, int32_t z)
{
    int i;
    Mob *m;
    for (i = 0; i < MOB_MAX && s->mob[i].health; i++) { }
    if (i == MOB_MAX) return NULL;
    m = &s->mob[i];
    memset(m, 0, sizeof(*m));
    m->kind = (uint8_t)kind;
    m->health = MOBS[kind].health;
    m->b.x = FXI(x) + 2048; m->b.y = FXI(y); m->b.z = FXI(z) + 2048;
    m->b.yaw = (uint16_t)sim_rand(s);
    m->wait = (uint16_t)(20 + sim_rand(s) % 60);
    s->hash = sim_mix(s->hash, 0x5B000000u | (uint32_t)kind | ((uint32_t)x << 8));
    return m;
}

/* ---- explosions ---- */
static uint32_t explode(World *w, Sim *s, fx32 x, fx32 y, fx32 z)
{
    int32_t cx = fx_floor(x), cy = fx_floor(y), cz = fx_floor(z), i, j, k;
    uint32_t ev = SIM_EV_BOOM;
    fx32 d;
    int n;
    for (j = -3; j <= 3; j++) for (k = -3; k <= 3; k++) for (i = -3; i <= 3; i++) {
        int r2 = i * i + j * j + k * k;
        if (cy + j < 1 || cy + j >= WORLD_H) continue;
        if (r2 <= 8 || (r2 <= 12 && sim_rand(s) % 2)) sim_blast_block(w, s, cx + i, cy + j, cz + k);
    }
    d = len3(s->pl.x - x, s->pl.y + PL_H / 2 - y, s->pl.z - z);
    if (d < FXI(6)) {
        fx32 kx = s->pl.x - x, kz = s->pl.z - z, kl = len3(kx, 0, kz);
        ev |= sim_hurt(s, fx_floor((FXI(6) - d) * 3));
        if (kl > 0) { s->pl.vx += fx_div(kx, kl) / 2; s->pl.vz += fx_div(kz, kl) / 2; }
        s->pl.vy = 1800;
    }
    for (n = 0; n < MOB_MAX; n++) {
        Mob *m = &s->mob[n];
        if (!m->health) continue;
        d = len3(m->b.x - x, m->b.y - y, m->b.z - z);
        if (d < FXI(6)) mob_damage(s, m, fx_floor((FXI(6) - d) * 3), 0, 0);
    }
    s->hash = sim_mix(s->hash, 0xB0000000u ^ (uint32_t)cx ^ ((uint32_t)cz << 12) ^ ((uint32_t)cy << 24));
    return ev;
}

/* ---- arrows ---- */
static void arrow_new(Sim *s, fx32 x, fx32 y, fx32 z, fx32 vx, fx32 vy, fx32 vz, int from)
{
    int i, old = 0;
    Arrow *a;
    for (i = 0; i < ARROW_MAX && s->arrow[i].age; i++) if (s->arrow[i].age > s->arrow[old].age) old = i;
    a = &s->arrow[i < ARROW_MAX ? i : old];             /* all in flight: the oldest goes */
    a->x = x; a->y = y; a->z = z; a->vx = vx; a->vy = vy; a->vz = vz;
    a->from = (uint8_t)from; a->pad = 0; a->age = 1;
}

uint32_t bow_shoot(Sim *s)
{
    Slot *k = &s->inv.s[s->inv.sel % HOTBAR_N];
    const Player *p = &s->pl;
    fx32 cp = fx_cos((uint16_t)p->pitch), dx, dy, dz;
    if (s->bow_wait || !k->count || k->item != I_BOW) return 0;
    if (!s->creative) {
        if (!inv_count(&s->inv, I_ARROW)) return SIM_EV_NO_ITEM;
        inv_take(&s->inv, I_ARROW, 1);
        if (++k->used >= item_info(I_BOW)->uses) memset(k, 0, sizeof(*k));
    }
    dx = fx_mul(fx_sin(p->yaw), cp); dy = fx_sin((uint16_t)p->pitch); dz = fx_mul(fx_cos(p->yaw), cp);
    arrow_new(s, p->x, p->y + EYE_H - 400, p->z, dx * 5 / 2, dy * 5 / 2, dz * 5 / 2, 1);   /* 2.5 blocks a tick */
    s->bow_wait = 15;
    s->tired = (uint16_t)(s->tired + 10);
    return SIM_EV_SHOT;
}

static int inside_mob(const Mob *m, fx32 x, fx32 y, fx32 z)
{
    const MobInfo *t = &MOBS[m->kind];
    fx32 hw = t->hw + 400;
    return x > m->b.x - hw && x < m->b.x + hw && z > m->b.z - hw && z < m->b.z + hw && y > m->b.y - 400 && y < m->b.y + t->h + 400;
}

static uint32_t arrows_tick(World *w, Sim *s)
{
    uint32_t ev = 0;
    int i, step, n;
    for (i = 0; i < ARROW_MAX; i++) {
        Arrow *a = &s->arrow[i];
        int gone = 0;
        if (!a->age) continue;
        if (!sim_in_area(s, fx_floor(a->x), fx_floor(a->z), 2) || ++a->age > 400 || a->y < 0) { memset(a, 0, sizeof(*a)); continue; }
        for (step = 0; step < 4 && !gone; step++) {
            a->x += a->vx / 4; a->y += a->vy / 4; a->z += a->vz / 4;
            if (!sim_in_area(s, fx_floor(a->x), fx_floor(a->z), 1)) { gone = 1; break; }
            if (a->from) {
                for (n = 0; n < MOB_MAX; n++) {
                    Mob *m = &s->mob[n];
                    if (m->health && inside_mob(m, a->x, a->y, a->z)) {
                        mob_damage(s, m, 6, a->vx / 5, a->vz / 5);
                        ev |= SIM_EV_HIT;
                        gone = 1;
                        break;
                    }
                }
            } else if (a->x > s->pl.x - PL_HW && a->x < s->pl.x + PL_HW && a->z > s->pl.z - PL_HW && a->z < s->pl.z + PL_HW &&
                       a->y > s->pl.y && a->y < s->pl.y + PL_H) {
                ev |= sim_hurt(s, 3);
                s->pl.vx += a->vx / 5; s->pl.vz += a->vz / 5;
                gone = 1;
            }
            if (!gone && a->y < FXI(WORLD_H) && solid_at(w, a->x, a->y, a->z)) {
                if (a->from && !s->creative)              /* the player's arrows can be picked up again */
                    sim_drop_item(s, a->x - a->vx / 4, a->y - a->vy / 4, a->z - a->vz / 4, I_ARROW, 1);
                gone = 1;
            }
        }
        if (gone) { memset(a, 0, sizeof(*a)); continue; }
        a->vy -= 205;                                   /* gravity 0.05, drag 0.99, more in water */
        a->vx = fx_mul(a->vx, 4055); a->vy = fx_mul(a->vy, 4055); a->vz = fx_mul(a->vz, 4055);
        if (BLOCKS[world_get(w, fx_floor(a->x), fx_floor(a->y), fx_floor(a->z))].liquid) {
            a->vx = a->vx * 4 / 5; a->vy = a->vy * 4 / 5; a->vz = a->vz * 4 / 5;
        }
    }
    return ev;
}

/* ---- the player's click on a creature ---- */
int mob_attack(World *w, Sim *s, uint32_t *ev)
{
    const Player *p = &s->pl;
    fx32 cp = fx_cos((uint16_t)p->pitch), e[3], d[3], lo[3], hi[3], best = FXI(3) + 2048, tb;
    RayHit r = player_raycast(w, p);
    Slot *k = &s->inv.s[s->inv.sel % HOTBAR_N];
    const ItemInfo *t = k->count ? item_info(k->item) : NULL;
    Mob *hit = NULL;
    int i, dmg = 1;
    e[0] = p->x; e[1] = p->y + EYE_H; e[2] = p->z;
    d[0] = fx_mul(fx_sin(p->yaw), cp); d[1] = fx_sin((uint16_t)p->pitch); d[2] = fx_mul(fx_cos(p->yaw), cp);
    if (r.hit) {                                        /* a block in the way stops the reach */
        lo[0] = FXI(r.x); lo[1] = FXI(r.y); lo[2] = FXI(r.z);
        hi[0] = lo[0] + FX_ONE; hi[1] = lo[1] + FX_ONE; hi[2] = lo[2] + FX_ONE;
        tb = ray_box(e, d, lo, hi);
        if (tb >= 0 && tb < best) best = tb;
    }
    for (i = 0; i < MOB_MAX; i++) {
        Mob *m = &s->mob[i];
        const MobInfo *mi;
        fx32 tm;
        if (!m->health || !sim_in_area(s, fx_floor(m->b.x), fx_floor(m->b.z), 2)) continue;
        mi = &MOBS[m->kind];
        lo[0] = m->b.x - mi->hw; lo[1] = m->b.y; lo[2] = m->b.z - mi->hw;
        hi[0] = m->b.x + mi->hw; hi[1] = m->b.y + mi->h; hi[2] = m->b.z + mi->hw;
        tm = ray_box(e, d, lo, hi);
        if (tm >= 0 && tm < best) { best = tm; hit = m; }
    }
    if (!hit) return 0;
    if (t && t->tool == TOOL_SWORD) dmg = 3 + t->tier;  /* wood and gold 4, stone 5, iron 6, diamond 7 */
    else if (t && t->tool && t->tool != TOOL_BOW) dmg = 2;
    if (mob_damage(s, hit, dmg, fx_sin(p->yaw) * 2 / 5, fx_cos(p->yaw) * 2 / 5)) {
        *ev |= SIM_EV_HIT;
        if (t && t->uses && !s->creative) {             /* a sword wears 1 a hit, other tools 2 */
            k->used = (uint16_t)(k->used + (t->tool == TOOL_SWORD ? 1 : 2));
            if (k->used >= t->uses) { memset(k, 0, sizeof(*k)); *ev |= SIM_EV_TOOL_BROKE; }
        }
        if (!s->creative) s->tired = (uint16_t)(s->tired + 30);
    }
    return 1;
}

/* ---- one creature's tick ---- */
static uint32_t mob_tick(World *w, Sim *s, Mob *m)
{
    const MobInfo *t = &MOBS[m->kind];
    const Player *p = &s->pl;
    TickInput in;
    fx32 dx = p->x - m->b.x, dy = p->y - m->b.y, dz = p->z - m->b.z, dist, speed = t->speed;
    int32_t bx = fx_floor(m->b.x), bz = fx_floor(m->b.z);
    int target, walk;
    uint32_t ev = 0;

    /* far away: monsters go at once, animals once they are well out of reach */
    {
        int32_t hx = bx - fx_floor(p->x), hz = bz - fx_floor(p->z), lim = t->hostile ? 48 : 96;
        if (hx * hx + hz * hz > lim * lim || m->b.y < FXI(-16)) { memset(m, 0, sizeof(*m)); return 0; }
    }
    if (!sim_in_area(s, bx, bz, 3)) return 0;           /* out of the 3 x 3: it waits where it is */
    m->age++;
    if (m->hurt) m->hurt--;
    if (m->cool) m->cool--;
    if (m->wait) m->wait--;
    memset(&in, 0, sizeof(in));
    dist = len3(dx, dy, dz);

    target = t->hostile && !s->creative && s->health && dist < FXI(16);
    if (m->kind == MOB_SPIDER && !(m->flags & MF_ANGRY) && !dark_spot(w, s, bx, fx_floor(m->b.y), bz)) target = 0;   /* spiders leave you be in daylight */

    if (m->kind == MOB_CREEPER) {
        if (target && dist < FXI(3)) {
            if (++m->fuse >= FUSE_TICKS) {
                fx32 x = m->b.x, y = m->b.y + FXI(1), z = m->b.z;
                memset(m, 0, sizeof(*m));
                return explode(w, s, x, y, z);
            }
        } else if (m->fuse) m->fuse--;
    }

    if (target) {
        m->b.yaw = yaw_toward(dx, dz);
        in.fwd = 1;
        if (m->kind == MOB_CREEPER && m->fuse) in.fwd = 0;
        if (m->kind == MOB_SKELETON && dist < FXI(6) && m->cool) in.fwd = 0;
        if (t->dmg && !m->cool) {                       /* within arm's reach: a hit */
            fx32 hd = len3(dx, 0, dz);
            if (hd < t->hw + PL_HW + 2048 && dy > -FXI(2) && dy < FXI(2) - 1024 + t->h / 2) {
                ev |= sim_hurt(s, t->dmg);
                s->pl.vx += fx_sin(m->b.yaw) * 2 / 5; s->pl.vz += fx_cos(m->b.yaw) * 2 / 5;
                if (s->pl.on_ground) s->pl.vy = 1400;
                m->cool = 20;
            }
        }
        if (m->kind == MOB_SKELETON && !m->cool && dist < FXI(15) &&
            can_see(w, m->b.x, m->b.y + 6600, m->b.z, p->x, p->y + EYE_H, p->z)) {
            fx32 ax = dx, az = dz, ay = dy + FXI(1) - 6000, hd = len3(dx, 0, dz), l;
            ay += hd / 5;                                   /* aim a little high: the arrow drops */
            l = len3(ax, ay, az);
            if (l > 0) arrow_new(s, m->b.x, m->b.y + 6000, m->b.z,
                                 (fx32)((int64_t)ax * 6554 / l), (fx32)((int64_t)ay * 6554 / l), (fx32)((int64_t)az * 6554 / l), 0);
            m->cool = (uint8_t)(40 + sim_rand(s) % 20);
        }
        m->flags |= MF_WALK;
    } else {
        if (!m->wait) {                                 /* wander: walk a while, stand a while */
            m->flags &= (uint8_t)~MF_PANIC;
            if (sim_rand(s) % 3) { m->flags |= MF_WALK; m->b.yaw = (uint16_t)sim_rand(s); m->wait = (uint16_t)(40 + sim_rand(s) % 80); }
            else { m->flags &= (uint8_t)~MF_WALK; m->wait = (uint16_t)(40 + sim_rand(s) % 60); }
        }
        if (m->flags & MF_WALK) {
            fx32 fx = m->b.x + fx_sin(m->b.yaw), fz = m->b.z + fx_cos(m->b.yaw);
            if (!(m->flags & MF_PANIC) && m->b.on_ground && !solid_at(w, fx, m->b.y - FX_ONE, fz) && !solid_at(w, fx, m->b.y - FXI(2), fz)
                && !BLOCKS[world_get(w, fx_floor(fx), fx_floor(m->b.y - FX_ONE), fx_floor(fz))].liquid) {
                m->flags &= (uint8_t)~MF_WALK;          /* a drop ahead: stop and think again */
                m->wait = 10;
            } else in.fwd = 1;
        }
        if (m->flags & MF_PANIC) speed *= 2;
    }

    walk = in.fwd;
    if (walk) {                                         /* a block in the way: jump it, or climb it (spiders) */
        fx32 ahead = t->hw + 1024;
        fx32 fx = m->b.x + fx_mul(fx_sin(m->b.yaw), ahead), fz = m->b.z + fx_mul(fx_cos(m->b.yaw), ahead);
        if (solid_at(w, fx, m->b.y + 256, fz)) {
            if (m->kind == MOB_SPIDER) m->b.vy = 700;
            else if (!solid_at(w, fx, m->b.y + FXI(1) + 256, fz)) in.jump = 1;
        }
    }
    if (m->b.in_water) in.jump = 1;                     /* stay at the top */
    body_move(w, &m->b, &in, t->hw, t->h, speed);

    /* sunlight burns zombies and skeletons; lava burns everything */
    if (m->age % 20 == 0) {
        m->flags &= (uint8_t)~MF_BURNING;
        if ((m->kind == MOB_ZOMBIE || m->kind == MOB_SKELETON) && sky_dark(s->time) == 0 && !m->b.in_water &&
            open_sky(w, fx_floor(m->b.x), fx_floor(m->b.y + t->h), fx_floor(m->b.z))) {
            m->flags |= MF_BURNING;
            m->hurt = 0;
            mob_damage(s, m, 2, 0, 0);
            if (!m->health) return ev;
        }
    }
    if (m->b.in_water == LIQ_LAVA && m->age % 10 == 0) { m->hurt = 0; mob_damage(s, m, 4, 0, 0); }
    return ev;
}

/* ---- spawning ---- */
static void count_mobs(const Sim *s, int *animals, int *monsters)
{
    int i;
    *animals = *monsters = 0;
    for (i = 0; i < MOB_MAX; i++) if (s->mob[i].health) { if (MOBS[s->mob[i].kind].hostile) (*monsters)++; else (*animals)++; }
}

static int free_cell(const World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t a = world_get(w, x, y, z), b = world_get(w, x, y + 1, z), g = world_get(w, x, y - 1, z);
    return !BLOCKS[a].solid && !BLOCKS[a].liquid && !BLOCKS[b].solid && !BLOCKS[b].liquid && BLOCKS[g].solid && BLOCKS[g].opaque;
}

static void spawn_try(World *w, Sim *s, int monster)
{
    int32_t px = fx_floor(s->pl.x), pz = fx_floor(s->pl.z), x, y, z, top;
    int kind;
    x = px - 24 + (int32_t)(sim_rand(s) % 48);
    z = pz - 24 + (int32_t)(sim_rand(s) % 48);
    if (!sim_in_area(s, x, z, 3) || (x - px) * (x - px) + (z - pz) * (z - pz) < 100) return;
    for (top = WORLD_H - 2; top > 0; top--) {           /* the ground under the open sky */
        bid_t b = world_get(w, x, top, z);
        if (BLOCKS[b].solid || BLOCKS[b].liquid) break;
    }
    if (top <= 1) return;
    if (!monster) {
        if (world_get(w, x, top, z) != B_GRASS || !free_cell(w, x, top + 1, z)) return;
        mob_new(s, (int)(sim_rand(s) % 4), x, top + 1, z);
        return;
    }
    y = 2 + (int32_t)(sim_rand(s) % (uint32_t)(top + 16));   /* from deep caves up to just over the ground */
    if (y > top + 1) y = top + 1;
    while (y > 2 && !BLOCKS[world_get(w, x, y - 1, z)].solid && !BLOCKS[world_get(w, x, y - 1, z)].liquid) y--;   /* down to a floor */
    if (!free_cell(w, x, y, z) || !dark_spot(w, s, x, y, z)) return;
    kind = MOB_ZOMBIE + (int)(sim_rand(s) % 4);
    if (kind == MOB_SPIDER && (BLOCKS[world_get(w, x + 1, y, z)].solid || BLOCKS[world_get(w, x - 1, y, z)].solid ||
                               BLOCKS[world_get(w, x, y, z + 1)].solid || BLOCKS[world_get(w, x, y, z - 1)].solid)) kind = MOB_ZOMBIE;   /* too tight for a spider */
    mob_new(s, kind, x, y, z);
}

static void spawners_tick(World *w, Sim *s)
{
    int32_t pcx = floor_shift(fx_floor(s->pl.x), 4), pcz = floor_shift(fx_floor(s->pl.z), 4), i, j;
    if (s->spawner_wait) { s->spawner_wait--; return; }
    s->spawner_wait = 20;
    for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) {
        Dungeon d;
        fx32 sx, sy, sz;
        int n, near = 0, tries;
        if (!gen_dungeon(w->seed, w->gen, pcx + i, pcz + j, &d) || !sim_in_area(s, d.x, d.z, 6)) continue;
        if (world_get(w, d.x, d.y, d.z) != B_SPAWNER) continue;
        sx = FXI(d.x) + 2048; sy = FXI(d.y); sz = FXI(d.z) + 2048;
        if (len3(s->pl.x - sx, s->pl.y - sy, s->pl.z - sz) > FXI(16)) continue;
        for (n = 0; n < MOB_MAX; n++) {
            const Mob *m = &s->mob[n];
            if (m->health && m->kind == d.kind && len3(m->b.x - sx, m->b.y - sy, m->b.z - sz) < FXI(9)) near++;
        }
        for (tries = 0, n = 0; tries < 6 && n < 2 && near + n < 6; tries++) {
            int32_t x = d.x - 3 + (int32_t)(sim_rand(s) % 7), z = d.z - 3 + (int32_t)(sim_rand(s) % 7), y = d.y - 1 + (int32_t)(sim_rand(s) % 3);
            Mob *m;
            if (!free_cell(w, x, y, z)) continue;
            if ((m = mob_new(s, d.kind, x, y, z)) != NULL) { m->flags |= MF_SPAWNER; n++; }
        }
        s->spawner_wait = (uint16_t)(200 + sim_rand(s) % 600);
    }
}

uint32_t mobs_tick(World *w, Sim *s)
{
    uint32_t ev = 0;
    int i, animals, monsters;
    for (i = 0; i < MOB_MAX; i++) if (s->mob[i].health) ev |= mob_tick(w, s, &s->mob[i]);
    ev |= arrows_tick(w, s);
    if (s->ticks % 20 == 7) {
        count_mobs(s, &animals, &monsters);
        if (animals < ANIMALS_MAX && sky_dark(s->time) < 6) spawn_try(w, s, 0);
        if (monsters < MONSTERS_MAX) { spawn_try(w, s, 1); spawn_try(w, s, 1); }
    }
    spawners_tick(w, s);
    return ev;
}

uint32_t mob_digest(const Sim *s, uint32_t h)
{
    int i;
    h = sim_mix(h, s->bow_wait | ((uint32_t)s->spawner_wait << 8));
    for (i = 0; i < MOB_MAX; i++) {
        const Mob *m = &s->mob[i];
        if (!m->health) continue;
        h = sim_mix(sim_mix(sim_mix(h, (uint32_t)m->b.x), (uint32_t)m->b.y), (uint32_t)m->b.z);
        h = sim_mix(sim_mix(sim_mix(h, (uint32_t)m->b.vx), (uint32_t)m->b.vy), (uint32_t)m->b.vz);
        h = sim_mix(h, m->b.yaw | ((uint32_t)m->kind << 16) | ((uint32_t)m->health << 24));
        h = sim_mix(h, m->hurt | ((uint32_t)m->flags << 8) | ((uint32_t)m->fuse << 16) | ((uint32_t)m->cool << 24));
        h = sim_mix(h, m->age | ((uint32_t)m->wait << 16));
    }
    for (i = 0; i < ARROW_MAX; i++) {
        const Arrow *a = &s->arrow[i];
        if (!a->age) continue;
        h = sim_mix(sim_mix(sim_mix(h, (uint32_t)a->x), (uint32_t)a->y), (uint32_t)a->z);
        h = sim_mix(sim_mix(sim_mix(h, (uint32_t)a->vx), (uint32_t)a->vy), (uint32_t)a->vz);
        h = sim_mix(h, a->from | ((uint32_t)a->age << 8));
    }
    return h;
}

/* ---- byte forms ---- */
void mob_pack(const Mob *m, uint8_t *o)
{
    ow_w32(o, (uint32_t)m->b.x); ow_w32(o + 4, (uint32_t)m->b.y); ow_w32(o + 8, (uint32_t)m->b.z);
    ow_w32(o + 12, (uint32_t)m->b.vx); ow_w32(o + 16, (uint32_t)m->b.vy); ow_w32(o + 20, (uint32_t)m->b.vz);
    ow_w16(o + 24, m->b.yaw); ow_w16(o + 26, (uint16_t)m->b.pitch);
    o[28] = (uint8_t)(m->b.on_ground | (m->b.in_water << 1) | (m->b.flying << 3));
    o[29] = m->kind; o[30] = m->health; o[31] = m->hurt; o[32] = m->flags; o[33] = m->fuse;
    ow_w16(o + 34, m->age); ow_w16(o + 36, m->wait); o[38] = m->cool;
}

void mob_unpack(Mob *m, const uint8_t *o)
{
    m->b.x = (fx32)ow_r32(o); m->b.y = (fx32)ow_r32(o + 4); m->b.z = (fx32)ow_r32(o + 8);
    m->b.vx = (fx32)ow_r32(o + 12); m->b.vy = (fx32)ow_r32(o + 16); m->b.vz = (fx32)ow_r32(o + 20);
    m->b.yaw = (uint16_t)ow_r16(o + 24); m->b.pitch = (int16_t)ow_r16(o + 26);
    m->b.on_ground = o[28] & 1; m->b.in_water = (o[28] >> 1) & 3; m->b.flying = (o[28] >> 3) & 1;
    m->kind = o[29]; m->health = o[30]; m->hurt = o[31]; m->flags = o[32]; m->fuse = o[33];
    m->age = (uint16_t)ow_r16(o + 34); m->wait = (uint16_t)ow_r16(o + 36); m->cool = o[38];
    if (m->kind >= MOB_KINDS || m->health > MOBS[m->kind].health) memset(m, 0, sizeof(*m));
}

void arrow_pack(const Arrow *a, uint8_t *o)
{
    ow_w32(o, (uint32_t)a->x); ow_w32(o + 4, (uint32_t)a->y); ow_w32(o + 8, (uint32_t)a->z);
    ow_w32(o + 12, (uint32_t)a->vx); ow_w32(o + 16, (uint32_t)a->vy); ow_w32(o + 20, (uint32_t)a->vz);
    o[24] = a->from; o[25] = 0; ow_w16(o + 26, a->age);
}

void arrow_unpack(Arrow *a, const uint8_t *o)
{
    a->x = (fx32)ow_r32(o); a->y = (fx32)ow_r32(o + 4); a->z = (fx32)ow_r32(o + 8);
    a->vx = (fx32)ow_r32(o + 12); a->vy = (fx32)ow_r32(o + 16); a->vz = (fx32)ow_r32(o + 20);
    a->from = o[24]; a->pad = 0; a->age = (uint16_t)ow_r16(o + 26);
}

/* ---- how they look (boxes in 1/16 blocks, facing +z) ---- */
#define BX(x0, y0, z0, x1, y1, z1, r, g, b) { x0, y0, z0, x1, y1, z1, r, g, b, 0 }
static const MobBox PIG[]     = { BX(-5, 5, -8, 5, 13, 7, 30, 19, 19), BX(-4, 7, 7, 4, 15, 13, 30, 19, 19),
                                  BX(-4, 0, 3, 4, 5, 6, 27, 16, 16),  BX(-4, 0, -7, 4, 5, -4, 27, 16, 16) };
static const MobBox COW[]     = { BX(-6, 10, -9, 6, 20, 8, 12, 8, 5), BX(-4, 14, 8, 4, 22, 14, 14, 10, 7),
                                  BX(-5, 0, 4, 5, 10, 7, 9, 6, 4),    BX(-5, 0, -8, 5, 10, -5, 9, 6, 4) };
static const MobBox SHEEP[]   = { BX(-5, 9, -8, 5, 19, 7, 28, 28, 27), BX(-3, 13, 7, 3, 20, 13, 22, 20, 18),
                                  BX(-4, 0, 3, 4, 9, 6, 22, 20, 18),   BX(-4, 0, -7, 4, 9, -4, 22, 20, 18) };
static const MobBox SHORN[]   = { BX(-4, 9, -7, 4, 16, 6, 22, 20, 18), BX(-3, 13, 6, 3, 20, 12, 22, 20, 18),
                                  BX(-4, 0, 3, 4, 9, 6, 22, 20, 18),   BX(-4, 0, -7, 4, 9, -4, 22, 20, 18) };
static const MobBox CHICKEN[] = { BX(-3, 4, -4, 3, 9, 4, 30, 30, 30),  BX(-2, 8, 3, 2, 14, 6, 30, 30, 30),
                                  BX(-1, 10, 6, 1, 12, 8, 31, 20, 4),  BX(-2, 0, -1, 2, 4, 1, 28, 22, 4) };
static const MobBox ZOMBIE[]  = { BX(-4, 0, -2, 4, 12, 2, 6, 6, 18),   BX(-4, 12, -2, 4, 24, 2, 2, 16, 18),
                                  BX(-4, 24, -4, 4, 32, 4, 9, 20, 9),  BX(-8, 20, -2, 8, 24, 10, 9, 20, 9) };
static const MobBox SKELETON[]= { BX(-3, 0, -1, 3, 12, 1, 24, 24, 24), BX(-4, 12, -2, 4, 24, 2, 24, 24, 24),
                                  BX(-4, 24, -4, 4, 32, 4, 26, 26, 26),BX(-6, 21, -1, 6, 23, 9, 22, 22, 22) };
static const MobBox CREEPER[] = { BX(-4, 6, -2, 4, 18, 2, 8, 22, 6),   BX(-4, 18, -4, 4, 26, 4, 9, 24, 7),
                                  BX(-4, 0, 2, 4, 6, 6, 6, 18, 5),     BX(-4, 0, -6, 4, 6, -2, 6, 18, 5) };
static const MobBox SPIDER[]  = { BX(-5, 3, -8, 5, 11, 2, 6, 5, 5),    BX(-4, 4, 2, 4, 11, 9, 8, 6, 6),
                                  BX(-11, 4, -4, 11, 6, 4, 5, 4, 4) };

int mob_model(int kind, int sheared, const MobBox **out)
{
    switch (kind) {
    case MOB_PIG:      *out = PIG;      return 4;
    case MOB_COW:      *out = COW;      return 4;
    case MOB_SHEEP:    *out = sheared ? SHORN : SHEEP; return 4;
    case MOB_CHICKEN:  *out = CHICKEN;  return 4;
    case MOB_ZOMBIE:   *out = ZOMBIE;   return 4;
    case MOB_SKELETON: *out = SKELETON; return 4;
    case MOB_CREEPER:  *out = CREEPER;  return 4;
    case MOB_SPIDER:   *out = SPIDER;   return 3;
    }
    *out = NULL;
    return 0;
}
