/* 0.6 creatures: animals and monsters, arrows, spawning, dungeon spawners and explosions; 0.6.1 squid, wolves,
 * slimes, finding a way round walls, and what the use button does to a creature.
 * Integer only, and only the 3 x 3 columns around the player change, so a run is the same
 * at any view distance. SPDX-License-Identifier: MIT */
#include "core.h"
#include "sim_int.h"
#include <stdlib.h>
#include <string.h>

#define PL_HW 1229                    /* the player's box: half width and height (see player.c) */
#define PL_H  7373

#define MOB_ROW(name, health, hw, h, speed, hostile, dmg, drop, most) { name, health, hw, h, speed, hostile, dmg, drop, most },
#ifdef NUMBERS_LIVE
#define MOB_HEALTH_TOP 255
MobInfo MOBS[MOB_KINDS] = { MOB_NUMBERS(MOB_ROW) };
#else
#define MOB_HEALTH_TOP ELDER_HEALTH   /* a creature saved with more than this is damaged data: raise it with the numbers */
static const MobInfo MOBS[MOB_KINDS] = { MOB_NUMBERS(MOB_ROW) };   /* core/numbers.h */
#define MOB_FITS(name, health, hw, h, speed, hostile, dmg, drop, most) && (health) <= MOB_HEALTH_TOP
typedef char mob_health_fits[WOLF_HEALTH <= MOB_HEALTH_TOP MOB_NUMBERS(MOB_FITS) ? 1 : -1];
#endif

enum { MF_WALK = 16, MF_PANIC = 32 };
#define IDX(s, m) ((int)((m) - (s)->mob))

const char *mob_name(int kind) { return kind >= 0 && kind < MOB_KINDS ? MOBS[kind].name : "?"; }

fx32 mob_width(const Mob *m)  { return m->kind == MOB_SLIME ? MOBS[MOB_SLIME].hw * (m->size ? m->size : 1) : MOBS[m->kind].hw; }
fx32 mob_height(const Mob *m) { return m->kind == MOB_SLIME ? MOBS[MOB_SLIME].h * (m->size ? m->size : 1) : MOBS[m->kind].h; }

static int mob_max_health(const Mob *m)
{
    if (m->kind == MOB_SLIME) return m->size * m->size * 5;
    if (m->kind == MOB_WOLF && (m->flags & MF_TAMED)) return WOLF_HEALTH;
    if (m->kind == MOB_VAMPIRE && MONSTER_KIND(m) == MK_ELDER) return ELDER_HEALTH;   /* 1.9.8: was lost when the world was saved */
    return MOBS[m->kind].health;
}

static int targets_player(const Mob *m)
{
    if (m->kind == MOB_WOLF) return (m->flags & (MF_ANGRY | MF_TAMED)) == MF_ANGRY;
    if (m->kind == MOB_PIGMAN || m->kind == MOB_SPIDER) return (m->flags & MF_ANGRY) != 0;   /* 0.7.3: spiders only once hit */
    return MOBS[m->kind].hostile;
}

int mob_after_player(const Sim *s, const Person *me, const Mob *m) { return targets_player(m) && !s->creative && me->health; }   /* 1.9.8 */

static int free_cell(const World *w, int32_t x, int32_t y, int32_t z);

/* 1.1: a tame wolf left behind lands on a safe cell by the player: its own cell or one of the 24 round it, with
 * solid ground under it, room for its body, and no fire, lava or water. Returns 0 (it stays) if there is none */
static int wolf_safe(const World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t a = world_get(w, x, y, z), b = world_get(w, x, y + 1, z), g = world_get(w, x, y - 1, z);
    if (!free_cell(w, x, y, z)) return 0;
    if (state_base(a) == B_FIRE || state_base(b) == B_FIRE || BLOCKS[g].liquid || state_base(g) == B_CACTUS) return 0;
    return 1;
}

static int wolf_catch_up(const World *w, const Person *me, Mob *m)
{
    int32_t px = fx_floor(me->pl.x), py = fx_floor(me->pl.y), pz = fx_floor(me->pl.z), r, i, k;
    if (wolf_safe(w, px, py, pz)) { m->b.x = me->pl.x; m->b.y = me->pl.y; m->b.z = me->pl.z; return 1; }
    for (r = 1; r <= 2; r++) for (k = -r; k <= r; k++) for (i = -r; i <= r; i++) {
        if (i > -r && i < r && k > -r && k < r) continue;   /* the ring at distance r only */
        if (!wolf_safe(w, px + i, py, pz + k)) continue;
        m->b.x = FXI(px + i) + 2048; m->b.y = FXI(py); m->b.z = FXI(pz + k) + 2048;
        return 1;
    }
    return 0;
}

/* 0.8: a creature that would attack the player, within r blocks each way (a bed will not let anyone sleep then) */
int mob_monster_near(const Sim *s, fx32 x, fx32 y, fx32 z, int r)
{
    int i;
    for (i = 0; i < MOB_MAX; i++) {
        const Mob *m = &s->mob[i];
        fx32 dx = m->b.x - x, dy = m->b.y - y, dz = m->b.z - z;
        if (!m->health || !targets_player(m) || (m->flags & MF_TAMED)) continue;
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dz < 0) dz = -dz;
        if (dx <= FXI(r) && dy <= FXI(r) && dz <= FXI(r)) return 1;
    }
    return 0;
}

static int melee_dmg(const Mob *m)
{
    if (m->kind == MOB_SLIME) return m->size >= 2 ? m->size * 5 : 0;   /* the smallest slimes only push */
    return MOBS[m->kind].dmg;
}

const char *sim_death_text(int cause)
{
    static const char *KILLED[MOB_KINDS] = {
        "A Pig got you", "A Cow got you", "A Sheep got you", "A Chicken got you", "A Zombie got you",
        "A Skeleton got you", NULL /* 1.8.3: the Creeper, gone */, "A Spider got you", "A Squid got you", "A Wolf got you", "A Slime got you",
        "A Ghost's soul flame got you", "A Revenant Raider got you", "A Boat got you", "A Minecart got you",
        "A Mossback Stag got you", "A Vampire got you" };
    switch (cause) {
    case HURT_FALL:   return "You fell too far";
    case HURT_DROWN:  return "You ran out of air";
    case HURT_LAVA:   return "Lava burned you";
    case HURT_CACTUS: return "A cactus pricked you";
    case HURT_STARVE: return "You starved";
    case HURT_BOOM:   return "A blast got you";   /* 1.8.3: no more Creepers */
    case HURT_SHOT:   return "A Skeleton's arrow got you";
    case HURT_FIRE:   return "You burned to death";    /* 0.9 */
    case HURT_BLAST:  return "You blew up";
    case HURT_LIGHTNING: return "Lightning struck you";   /* 0.9 */
    case HURT_ARROW:  return "An arrow got you";      /* 0.9.1: from a dispenser */
    case HURT_SUFFOCATE: return "You suffocated in a wall";   /* 0.9.3 */
    case HURT_BUSH: return "You were pricked to death by a berry bush";   /* 1.7.4 */
    case HURT_FREEZE: return "You froze to death";   /* 1.7.6 */
    }
    if (cause >= HURT_MOB && cause < HURT_MOB + MOB_KINDS && KILLED[cause - HURT_MOB]) return KILLED[cause - HURT_MOB];
    return "You died";
}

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
    for (; y < W_Y1(w); y++) {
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
    /* 0.9.3: as in Beta, in a thunderstorm monsters see the sky as dark as 10 (5 light left), whatever the time */
    if (!((s->raining && s->thundering ? 10 : sky_dark(s->time)) >= 8 || !open_sky(w, x, y + 2, z))) return 0;
    (void)i; (void)j; (void)k;
    return (world_light(w, x, y, z) & 15) == 0;          /* 1.8.3: only in full darkness: any torch light at all keeps it safe */
}

/* ---- life and death ---- */
/* a free entry, and nothing points at it any more */
static void mob_free(Sim *s, Mob *m)
{
    int i, id = IDX(s, m) + 1;
    Person *me = sim_rider(s, id);
    if (m->kind == MOB_MINECART) ride_forget(s, m);   /* 0.9 */
    memset(m, 0, sizeof(*m));
    s->mob_burn[id - 1] = 0;                            /* 0.9 */
    s->mob_air[id - 1] = 0; s->mob_fall[id - 1] = 0;    /* 0.9.7 */
    for (i = 0; i < MOB_MAX; i++) {
        if (s->mob[i].ride == id) s->mob[i].ride = 0;
        if (s->mob[i].foe == id) s->mob[i].foe = 0;
    }
    if (me) { me->riding = 0; me->fall_top = me->pl.y; }
}

static Mob *mob_new(Sim *s, int kind, int32_t x, int32_t y, int32_t z);
static int frost_fight(World *w, Sim *s, Mob *m);    /* 1.8.4 */
static void frost_after(World *w, Sim *s, Mob *m);
/* 2.1: a spot this far off fills up ahead of you too: past the DSi's 24 blocks of view, and small and far on a PC. Before,
 * whoever walked on met nothing, because all of it came up behind them */
#define FAR_SIGHT(s) (LIM(s, land) > 1 ? 56 : 26)
#define FAR_OFF 40                    /* and the far land's monsters keep this far, so what is close to you is as on a DSi */
static int in_view(const Sim *s, int32_t x, int32_t z);
static int close_by(const Sim *s, int32_t x, int32_t z, int r)   /* 2.0.1: is anyone within r blocks, height aside? */
{
    const Player *p = &sim_near(s, x, z)->pl;
    int64_t dx = x - fx_floor(p->x), dz = z - fx_floor(p->z);
    return dx * dx + dz * dz < (int64_t)r * r;
}

static void mob_die(Sim *s, Mob *m)
{
    const MobInfo *t = &MOBS[m->kind];
    fx32 x = m->b.x, y = m->b.y + mob_height(m) / 2, z = m->b.z;
    int n, kind = m->kind, size = m->size;
    if (IS_VEHICLE(kind)) {                             /* 0.9: a boat or minecart breaks into its item (ride.c) */
        sim_sound_at(s, SND_BREAK, x, y, z, kind == MOB_BOAT ? MAT_WOOD : MAT_METAL);   /* 0.9.1 */
        ride_broken(s, m);
        s->hash = sim_mix(s->hash, 0xDE000000u | m->kind);
        mob_free(s, m);
        return;
    }
    sim_sound_at(s, SND_MOB_DEATH, x, y, z, kind);    /* 0.9.1 */
    n = (int)(sim_rand(s) % (t->most + 1u));
    if (m->kind == MOB_SHEEP) n = (m->flags & MF_SHEARED) ? 0 : 1;
    if (m->kind == MOB_SQUID) n = 1 + (int)(sim_rand(s) % 3);
    if (m->kind == MOB_SLIME && size > 1) n = 0;        /* only the smallest leave slimeballs */
    item_t drop = m->kind == MOB_SHEEP ? (item_t)WOOL_OF(m->extra >> 4) : t->drop;   /* 0.8: its own colour */
    if (m->kind == MOB_PIG && s->mob_burn[IDX(s, m)]) drop = I_COOKED_PORKCHOP;   /* 0.9: a pig that burns to death, as in Beta */
    if (drop) sim_drop_item(s, x, y, z, drop, n);
    if (m->kind == MOB_SKELETON) sim_drop_item(s, x, y, z, I_BONE, (int)(sim_rand(s) % 3));
    if (kind == MOB_PIGMAN) sim_drop_item(s, x, y, z, I_GOLD_NUGGET, (int)(sim_rand(s) % 3));   /* 1.9.8: a Raider's pay */
    if (kind == MOB_VAMPIRE && sim_rand(s) % 20 == 0) sim_drop_item(s, x, y, z, I_GOLD_NUGGET, 1);   /* 1.8.3: now and then */
    if (m->kind == MOB_STAG) sim_drop_item(s, x, y, z, s->mob_burn[IDX(s, m)] ? I_COOKED_VENISON : I_VENISON, 1 + (int)(sim_rand(s) % 3));   /* 1.7.6 */
    if (m->extra & MX_SADDLE) sim_drop_item(s, x, y, z, I_SADDLE, 1);
    s->hash = sim_mix(s->hash, 0xDE000000u | m->kind);
    mob_free(s, m);
    if (kind == MOB_SLIME && size > 1) {                /* a big slime breaks into 2 to 4 smaller ones */
        int k, parts = 2 + (int)(sim_rand(s) % 3);
        for (k = 0; k < parts; k++) {
            Mob *c = mob_new(s, MOB_SLIME, fx_floor(x), fx_floor(y - MOBS[MOB_SLIME].h * size / 2), fx_floor(z));
            if (!c) break;
            c->size = (uint8_t)(size / 2);
            c->health = (uint8_t)mob_max_health(c);
            c->b.x = x + (fx32)(sim_rand(s) % 2048) - 1024; c->b.z = z + (fx32)(sim_rand(s) % 2048) - 1024;
            c->flags |= MF_ANGRY;
        }
    }
}

/* by: the player who did it (or whose arrow it was), NULL for anything else. Returns 1 if it took the hit (not still flashing) */
static int mob_damage(Sim *s, Mob *m, int dmg, fx32 kx, fx32 kz, Person *by)
{
    int i;
    if (IS_VEHICLE(m->kind) && m->health) {             /* 0.9: no flashing, no knock back; each hit counts (Beta) */
        m->hurt = 10;
        if (dmg < m->health && !(by && s->creative))     /* 0.9.1: a knock on its wood or iron */
            sim_sound_at(s, SND_DIG, m->b.x, m->b.y, m->b.z, m->kind == MOB_BOAT ? MAT_WOOD : MAT_METAL);
        s->hash = sim_mix(s->hash, 0xDA000000u | (uint32_t)dmg);
        if (dmg >= m->health || (by && s->creative)) mob_die(s, m);
        else m->health = (uint8_t)(m->health - dmg);
        (void)kx; (void)kz;
        return 1;
    }
    if (m->hurt || !m->health) return 0;
    m->hurt = 10;
    m->b.vx += kx; m->b.vz += kz;
    if (m->b.on_ground) m->b.vy = 1600;
    if (m->kind == MOB_WOLF) {
        if (by && !(m->flags & MF_TAMED))               /* a wild wolf's pack turns on whoever hit it */
            for (i = 0; i < MOB_MAX; i++) {
                Mob *o = &s->mob[i];
                if (o->health && o->kind == MOB_WOLF && !(o->flags & MF_TAMED) && len3(o->b.x - m->b.x, 0, o->b.z - m->b.z) < FXI(16)) {
                    o->flags |= MF_ANGRY; o->flags &= (uint8_t)~MF_SIT;
                }
            }
        m->flags &= (uint8_t)~MF_SIT;
    } else if (m->kind == MOB_GHAST) {                  /* 1.9.8: a hit breaks a Ghost's wail: no flame comes of it */
        m->flags |= MF_ANGRY;
        if (m->timer) { m->timer = 0; m->cool = GHAST_WAIT / 2; }
    } else if (m->kind == MOB_PIGMAN) {                 /* 0.7: hit one and every Raider near turns on you */
        if (RAIDER_OPEN(m)) dmg *= 2;                   /* 1.9.8: caught off balance */
        if (by)
            for (i = 0; i < MOB_MAX; i++) {
                Mob *o = &s->mob[i];
                if (o->health && o->kind == MOB_PIGMAN && len3(o->b.x - m->b.x, o->b.y - m->b.y, o->b.z - m->b.z) < FXI(RAIDER_CALL)) {
                    o->flags |= MF_ANGRY; o->timer = RAIDER_FORGET;   /* 1.9.8: see raider_minds */
                }
            }
    } else if (MOBS[m->kind].hostile) m->flags |= MF_ANGRY;
    else {                                             /* animals run */
        m->flags = (uint8_t)((m->flags | MF_PANIC | MF_WALK));
        m->wait = 60;
        m->b.yaw = (uint16_t)(yaw_toward(kx, kz) + (int)(sim_rand(s) % 8192) - 4096);
    }
    s->hash = sim_mix(s->hash, 0xDA000000u | (uint32_t)dmg);
    if (dmg >= m->health && by && (m->kind == MOB_ZOMBIE || m->kind == MOB_SKELETON || m->kind == MOB_VAMPIRE
                                   || m->kind == MOB_SPIDER || m->kind == MOB_PIGMAN))
        sim_achieve(by, ACH_MONSTER);                    /* 0.9.3: Beta's monsters (not slimes or Ghosts) */
    if (by == HOST(s)) {                                /* 0.9.7: statistics, counts only */
        stats_dealt(dmg >= m->health ? m->health : dmg);
        if (dmg >= m->health) stats_kill(m->kind);
    }
    if (dmg >= m->health) mob_die(s, m);
    else {
        m->health = (uint8_t)(m->health - dmg);
        sim_sound_at(s, SND_MOB_HURT, m->b.x, m->b.y, m->b.z, m->kind);   /* 0.9.1 */
    }
    return 1;
}

Mob *mob_add(Sim *s, int kind, int32_t x, int32_t y, int32_t z) { return mob_new(s, kind, x, y, z); }

/* 0.9.7: a fall or drowning (core/rules.c): it flashes and may die, but is not knocked back, and nothing is made
 * angry or sent running by it (a passive spider stays passive) */
void mob_hurt_env(Sim *s, Mob *m, int dmg)
{
    if (!m->health || dmg <= 0) return;
    m->hurt = 10;
    s->hash = sim_mix(s->hash, 0xDB000000u | (uint32_t)dmg);
    if (dmg >= m->health) { mob_die(s, m); return; }
    m->health = (uint8_t)(m->health - dmg);
    sim_sound_at(s, SND_MOB_HURT, m->b.x, m->b.y, m->b.z, m->kind);
}
void mob_remove(Sim *s, Mob *m) { mob_free(s, m); }

/* 1.8.1: a free slot for a creature of this kind (its share of the 32 not full), or -1 */
static int mob_slot(const Sim *s, int kind)
{
    int i, n = 0;
    for (i = 0; i < MOB_MAX; i++) n += s->mob[i].health && (!IS_VEHICLE(s->mob[i].kind) == !IS_VEHICLE(kind));
    if (n >= (IS_VEHICLE(kind) ? LIM(s, vehicles) : LIM(s, creatures))) return -1;   /* 0.9.3: each has its own share */
    for (i = 0; i < MOB_MAX && s->mob[i].health; i++) { }
    return i == MOB_MAX ? -1 : i;
}

static void mob_init(Sim *s, Mob *m, int kind, int32_t x, int32_t y, int32_t z);
static Mob *mob_new(Sim *s, int kind, int32_t x, int32_t y, int32_t z)
{
    int i = mob_slot(s, kind);
    Mob *m;
    if (i < 0) return NULL;
    m = &s->mob[i];
    s->mob_burn[i] = 0;                                 /* 0.9 */
    s->mob_air[i] = 0; s->mob_fall[i] = 0;              /* 0.9.7 */
    mob_init(s, m, kind, x, y, z);
    return m;
}

/* a new creature of this kind standing at the block x, y, z */
static void mob_init(Sim *s, Mob *m, int kind, int32_t x, int32_t y, int32_t z)
{
    memset(m, 0, sizeof(*m));
    m->kind = (uint8_t)kind;
    m->size = 1;
    m->health = MOBS[kind].health;
    if (kind == MOB_SLIME) {                           /* size 1, 2 or 4 */
        m->size = (uint8_t)(1 << (sim_rand(s) % 3));
        m->health = (uint8_t)mob_max_health(m);
    }
    if (kind == MOB_CHICKEN) m->timer = (uint16_t)(6000 + sim_rand(s) % 6000);
    if (kind == MOB_GHAST) m->b.flying = 1;
    m->b.x = FXI(x) + 2048; m->b.y = FXI(y); m->b.z = FXI(z) + 2048;
    m->b.yaw = (uint16_t)sim_rand(s);
    m->wait = (uint16_t)(20 + sim_rand(s) % 60);
    s->hash = sim_mix(s->hash, 0x5B000000u | (uint32_t)kind | ((uint32_t)x << 8));
}

/* ---- explosions ---- */
/* r: 4 for TNT (0.9), 5 for a bed in
 * the Nether, which also sets fire (flaming) to a third of the cells it emptied that have a solid block under them */
/* 0.9.3: Beta's blast push: away from the centre, 1 a tick at the centre down to 0 at twice the power. Beta weighs it by
 * how much of the body the centre can see; here a single look at the body's middle, all or nothing */
static void blast_push(const World *w, fx32 x, fx32 y, fx32 z, fx32 reach, fx32 px, fx32 py, fx32 pz, fx32 mid, fx32 *v)
{
    fx32 dx = px - x, dy = py - y, dz = pz - z, d = len3(dx, dy, dz), imp;
    if (d >= reach || d <= 0 || !can_see(w, x, y, z, px, py + mid, pz)) return;
    imp = FX_ONE - fx_div(d, reach);
    v[0] += fx_mul(fx_div(dx, d), imp); v[1] += fx_mul(fx_div(dy, d), imp); v[2] += fx_mul(fx_div(dz, d), imp);
}

static uint32_t explode_at(World *w, Sim *s, fx32 x, fx32 y, fx32 z, int r, int cause, int flaming)
{
    int32_t cx = fx_floor(x), cy = fx_floor(y), cz = fx_floor(z), i, j, k;
    uint32_t ev = SIM_EV_BOOM;
    fx32 d, reach = FXI(2 * r);
    sim_sound_at(s, SND_EXPLODE, x, y, z, r <= 1 ? 1 : 0);   /* 0.9.1: a fireball's burst is smaller */
    int n, in = r * r - r / 2, edge = r * r + r;        /* r 3: 8 and 12, as before */
    for (n = 0; n < MOB_MAX; n++) {                     /* 0.9.3: as in Beta, what is near is pushed before any block goes */
        Mob *m = &s->mob[n];
        fx32 v[3];
        if (!m->health) continue;
        v[0] = m->b.vx; v[1] = m->b.vy; v[2] = m->b.vz;
        blast_push(w, x, y, z, reach, m->b.x, m->b.y, m->b.z, mob_height(m) / 2, v);
        m->b.vx = v[0]; m->b.vy = v[1]; m->b.vz = v[2];
    }
    for (n = 0; n < FALL_MAX; n++) {                    /* falling sand and gravel, and other primed TNT */
        Fall *f = &s->fall[n];
        fx32 v[3];
        if (!f->id) continue;
        v[0] = f->vx; v[1] = f->vy; v[2] = f->vz;
        blast_push(w, x, y, z, reach, f->x, f->y + 2048, f->z, 0, v);
        f->vx = v[0] > FX_ONE ? FX_ONE : v[0] < -FX_ONE ? -FX_ONE : v[0];
        f->vy = v[1] > FX_ONE ? FX_ONE : v[1];
        f->vz = v[2] > FX_ONE ? FX_ONE : v[2] < -FX_ONE ? -FX_ONE : v[2];
    }
    sim_blast_begin(s, cx, cy, cz, r);                 /* 0.9.4 */
    for (j = -r; j <= r; j++) for (k = -r; k <= r; k++) for (i = -r; i <= r; i++) {
        int r2 = i * i + j * j + k * k;
        if (cy + j < W_Y0(w) + 1 || cy + j >= W_Y1(w)) continue;
        if (r2 <= in || (r2 <= edge && sim_rand(s) % 2)) sim_blast_block(w, s, cx + i, cy + j, cz + k);
    }
    sim_blast_end();
    if (flaming)
        for (j = -r; j <= r; j++) for (k = -r; k <= r; k++) for (i = -r; i <= r; i++) {
            if (i * i + j * j + k * k > edge || cy + j < W_Y0(w) + 1 || cy + j >= W_Y1(w)) continue;
            if (world_get(w, cx + i, cy + j, cz + k) == B_AIR && BLOCKS[world_get(w, cx + i, cy + j - 1, cz + k)].opaque
                && sim_rand(s) % 3 == 0) fire_place(w, s, cx + i, cy + j, cz + k, 0);
        }
    for (n = 0; n < s->people; n++) {
        Person *me = &s->who[n];
        d = len3(me->pl.x - x, me->pl.y + PL_H / 2 - y, me->pl.z - z);
        if (d >= reach) continue;
        fx32 kx = me->pl.x - x, kz = me->pl.z - z, kl = len3(kx, 0, kz);
        ev |= sim_hurt(s, me, fx_floor((reach - d) * BLAST_HURT), cause);
        if (kl > 0) { me->pl.vx += fx_div(kx, kl) / 2; me->pl.vz += fx_div(kz, kl) / 2; }
        me->pl.vy = 1800;
    }
    for (n = 0; n < MOB_MAX; n++) {
        Mob *m = &s->mob[n];
        if (!m->health) continue;
        d = len3(m->b.x - x, m->b.y - y, m->b.z - z);
        if (d < reach) mob_damage(s, m, fx_floor((reach - d) * BLAST_HURT), 0, 0, NULL);
    }
    s->hash = sim_mix(s->hash, 0xB0000000u ^ (uint32_t)cx ^ ((uint32_t)cz << 12) ^ ((uint32_t)cy << 24));
    return ev;
}
uint32_t mob_explode(World *w, Sim *s, fx32 x, fx32 y, fx32 z, int r, int cause, int flaming) { return explode_at(w, s, x, y, z, r, cause, flaming); }

/* ---- 0.9: lightning ----
 * As in Beta, a strike hurts whatever stands within 3 blocks of it (and up to 9 above): 5 points, and it catches
 * fire. (1.9.8: a pig only burns now; Beta made a monster of it) */
static int near_bolt(fx32 dx, fx32 dy, fx32 dz)
{
    return dx > -FXI(3) && dx < FXI(3) && dz > -FXI(3) && dz < FXI(3) && dy > -FXI(3) && dy < FXI(9);
}

uint32_t mob_lightning(Sim *s, fx32 x, fx32 y, fx32 z)
{
    uint32_t ev = 0;
    int i;
    for (i = 0; i < MOB_MAX; i++) {
        Mob *m = &s->mob[i];
        if (!m->health || IS_VEHICLE(m->kind) || !near_bolt(m->b.x - x, m->b.y - y, m->b.z - z)) continue;   /* 0.9: vehicles are left alone */
        m->flags |= MF_BURNING;
        if (m->kind != MOB_GHAST && s->mob_burn[i] < 160) s->mob_burn[i] = 160;   /* 0.9: alight for 8 s, as in Beta */
        mob_damage(s, m, BOLT_HURT, 0, 0, NULL);
    }
    for (i = 0; i < s->people; i++) {
        Person *me = &s->who[i];
        if (!me->health || !near_bolt(me->pl.x - x, me->pl.y - y, me->pl.z - z)) continue;
        ev |= sim_hurt(s, me, BOLT_HURT, HURT_LIGHTNING);
        if (me->burn < 160) me->burn = 160;               /* 0.9: alight for 8 s */
    }
    return ev;
}

/* ---- arrows and thrown eggs ---- */
static Arrow *arrow_new(Sim *s, fx32 x, fx32 y, fx32 z, fx32 vx, fx32 vy, fx32 vz, int from)
{
    int i, old = 0, most = LIM(s, arrows);
    Arrow *a;
    for (i = 0; i < most && s->arrow[i].age; i++) if (s->arrow[i].age > s->arrow[old].age) old = i;
    a = &s->arrow[i < most ? i : old];                  /* all in flight: the oldest goes */
    a->x = x; a->y = y; a->z = z; a->vx = vx; a->vy = vy; a->vz = vz;
    a->from = (uint8_t)from; a->pad = 0; a->age = 1; a->who = 0;
    return a;
}

Arrow *mob_arrow_new(Sim *s, fx32 x, fx32 y, fx32 z, fx32 vx, fx32 vy, fx32 vz, int from) { return arrow_new(s, x, y, z, vx, vy, vz, from); }   /* 0.9 */

/* 2.0.1: one a player shot, threw or cast */
static void arrow_own(Sim *s, const Person *me, fx32 x, fx32 y, fx32 z, fx32 vx, fx32 vy, fx32 vz, int from)
{
    arrow_new(s, x, y, z, vx, vy, vz, from)->who = (uint8_t)(me - s->who);
}

static void look_dir(const Player *p, fx32 *dx, fx32 *dy, fx32 *dz)
{
    fx32 cp = fx_cos((uint16_t)p->pitch);
    *dx = fx_mul(fx_sin(p->yaw), cp); *dy = fx_sin((uint16_t)p->pitch); *dz = fx_mul(fx_cos(p->yaw), cp);
}

uint32_t bow_shoot(Sim *s, Person *me)
{
    Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    const Player *p = &me->pl;
    fx32 dx, dy, dz;
    uint32_t ev = 0;
    if (me->bow_wait || !k->count || k->item != I_BOW) return 0;
    if (!s->creative) {
        if (!inv_count(&me->inv, I_ARROW)) return SIM_EV_NO_ITEM;
        inv_take(&me->inv, I_ARROW, 1);
        if (++k->used >= item_info(I_BOW)->uses) { k->used = item_info(I_BOW)->uses; ev = SIM_EV_TOOL_BROKE; }   /* 0.8.3: say so; 1.6.4: kept, worn out */
    }
    look_dir(p, &dx, &dy, &dz);
    arrow_own(s, me, p->x, p->y + EYE_H - 400, p->z, dx * 5 / 2, dy * 5 / 2, dz * 5 / 2, ARROW_PLAYER);   /* 2.5 blocks a tick */
    me->bow_wait = 15;
    me->tired = (uint16_t)(me->tired + 10);
    sim_sound_at(s, SND_BOW, p->x, p->y, p->z, 0);   /* 0.9.1 */
    return SIM_EV_SHOT | ev;
}

/* 0.6.1: an egg flies like an arrow and sometimes hatches a chicken where it lands. 0.7.1: a snowball flies the same way */
uint32_t egg_throw(Sim *s, Person *me)
{
    Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    const Player *p = &me->pl;
    fx32 dx, dy, dz;
    int kind;
    if (!k->count || (k->item != I_EGG && k->item != I_SNOWBALL)) return 0;
    kind = k->item == I_EGG ? ARROW_EGG : ARROW_SNOWBALL;
    if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
    look_dir(p, &dx, &dy, &dz);
    arrow_own(s, me, p->x, p->y + EYE_H - 400, p->z, dx * 3 / 2, dy * 3 / 2, dz * 3 / 2, kind);
    sim_sound_at(s, SND_BOW, p->x, p->y, p->z, 1);   /* 0.9.1: a throw, softer than a bow */
    return SIM_EV_SHOT;
}

/* 1.9.8: a signal flare goes up some 24 blocks, then hangs and burns red for half a minute, sinking slowly. It hurts
 * nothing; the map shows it too, so a place can be found again */
uint32_t flare_fire(Sim *s, Person *me)
{
    Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    const Player *p = &me->pl;
    if (!k->count || k->item != I_FLARE) return 0;
    if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
    arrow_own(s, me, p->x, p->y + EYE_H, p->z, fx_sin(p->yaw) / 8, 5000, fx_cos(p->yaw) / 8, ARROW_FLARE);
    sim_sound_at(s, SND_FUSE, p->x, p->y + EYE_H, p->z, 0);
    return SIM_EV_SHOT;
}

static void flare_tick(World *w, Sim *s, Arrow *a)
{
    const Person *me = sim_near(s, fx_floor(a->x), fx_floor(a->z));
    int step;
    fx32 dx = a->x - me->pl.x, dz = a->z - me->pl.z;
    if (++a->age > FLARE_TICKS || dx > FXI(160) || dx < -FXI(160) || dz > FXI(160) || dz < -FXI(160)) { memset(a, 0, sizeof(*a)); return; }
    if (a->pad) { if (!solid_at(w, a->x, a->y - 512, a->z)) a->y -= 40; return; }
    for (step = 0; step < 4; step++) {
        fx32 x = a->x + a->vx / 4, y = a->y + a->vy / 4, z = a->z + a->vz / 4;
        if (y < FXI(W_Y1(w)) && solid_at(w, x, y, z)) { a->vy = 0; break; }   /* a roof: it burns under it */
        a->x = x; a->y = y; a->z = z;
    }
    a->vy -= 123;
    if (a->vy < 200) { a->pad = 1; a->vx = a->vy = a->vz = 0; }
}

static int inside_mob(const Mob *m, fx32 x, fx32 y, fx32 z)
{
    fx32 hw = mob_width(m) + 400;
    return x > m->b.x - hw && x < m->b.x + hw && z > m->b.z - hw && z < m->b.z + hw && y > m->b.y - 400 && y < m->b.y + mob_height(m) + 400;
}

static void egg_hatch(World *w, Sim *s, const Arrow *a)
{
    Mob *c;
    int32_t x = fx_floor(a->x - a->vx / 4), y = fx_floor(a->y - a->vy / 4), z = fx_floor(a->z - a->vz / 4);
    (void)w;
    if (sim_rand(s) % 8 || !sim_in_area3(s, x, y, z, 2)) return;
    if ((c = mob_new(s, MOB_CHICKEN, x, y, z)) != NULL) { c->b.x = a->x - a->vx / 4; c->b.z = a->z - a->vz / 4; }
}

/* ---- 0.8: fishing. The bobber is an Arrow (ARROW_BOBBER) that flies like a thrown egg, then lies where it lands
 * or bobs on water. There it waits a while (from the sim's own dice, so a replay waits the same), then
 * dips for a second or so: reeling in then brings up a fish */
static int bobber_of(const Sim *s, const Person *me)
{
    int i;
    for (i = 0; i < ARROW_MAX; i++) if (s->arrow[i].age && s->arrow[i].from == ARROW_BOBBER && &s->who[s->arrow[i].who] == me) return i;
    return -1;
}

static int liquid_at(const World *w, fx32 x, fx32 y, fx32 z)
{
    if (y < FXI(W_Y0(w)) || y >= FXI(W_Y1(w))) return LIQ_NONE;
    return BLOCKS[world_get(w, fx_floor(x), fx_floor(y), fx_floor(z))].liquid;
}

uint32_t fish_use(World *w, Sim *s, Person *me)
{
    const Player *p = &me->pl;
    fx32 dx, dy, dz;
    uint32_t ev = 0;
    int b = bobber_of(s, me);
    (void)w;
    if (b >= 0) {                                       /* reel in */
        if (BOBBER_BITING(&s->arrow[b])) {
            if (slots_add(me->inv.s, INV_N, I_RAW_FISH, 1)) sim_drop_item(s, p->x, p->y + FXI(1), p->z, I_RAW_FISH, 1);
            ev |= SIM_EV_CAUGHT;
        }
        sim_wear(s, me, &ev);                               /* Beta: a reel-in wears the rod, a catch or not */
        memset(&s->arrow[b], 0, sizeof(s->arrow[b]));
        return ev;
    }
    look_dir(p, &dx, &dy, &dz);
    arrow_own(s, me, p->x, p->y + EYE_H - 400, p->z, dx * 3 / 4, dy * 3 / 4 + 160, dz * 3 / 4, ARROW_BOBBER);
    return SIM_EV_SHOT;
}

static void bobber_tick(World *w, Sim *s, Arrow *a)
{
    const Person *me = &s->who[a->who];                 /* whose line it is on */
    int step, liq;
    fx32 ddx = a->x - me->pl.x, ddz = a->z - me->pl.z;
    if (sim_held(me) != I_FISHING_ROD || !sim_in_area(s, fx_floor(a->x), fx_floor(a->z), 1) || a->y < FXI(W_Y0(w)) ||
        ddx > FXI(32) || ddx < -FXI(32) || ddz > FXI(32) || ddz < -FXI(32)) { memset(a, 0, sizeof(*a)); return; }
    if (a->pad == BOB_WATER) {
        if (liquid_at(w, a->x, a->y - 512, a->z) != LIQ_WATER) { a->pad = BOB_FLYING; a->vx = a->vz = 0; a->vy = 0; return; }
        if (a->vz > 0) { if (!--a->vz) a->vx = 100 + (fx32)(sim_rand(s) % 500); return; }   /* the fish got away */
        if (a->vx > 0 && --a->vx) return;
        a->vz = 20 + (fx32)(sim_rand(s) % 20);          /* a bite */
        sim_sound_at(s, SND_SPLASH, a->x, a->y, a->z, 1);   /* 0.9.1: the bobber dips */
        return;
    }
    if (a->pad == BOB_GROUND) {
        if (!solid_at(w, a->x, a->y - 256, a->z)) a->pad = BOB_FLYING;   /* its ground went */
        return;
    }
    for (step = 0; step < 4; step++) {
        a->x += a->vx / 4; a->y += a->vy / 4; a->z += a->vz / 4;
        if (a->y >= FXI(W_Y1(w))) continue;
        liq = liquid_at(w, a->x, a->y, a->z);
        if (liq == LIQ_LAVA) { memset(a, 0, sizeof(*a)); return; }
        if (liq == LIQ_WATER) {                         /* it bobs at the top of the water */
            int32_t y = fx_floor(a->y);
            while (y + 1 < W_Y1(w) && BLOCKS[world_get(w, fx_floor(a->x), y + 1, fx_floor(a->z))].liquid == LIQ_WATER) y++;
            a->y = FXI(y) + FX_ONE - 512;
            a->vx = 100 + (fx32)(sim_rand(s) % 500); a->vy = 0; a->vz = 0;
            a->pad = BOB_WATER;
            sim_sound_at(s, SND_SPLASH, a->x, a->y, a->z, 1);   /* 0.9.1: a small splash */
            return;
        }
        if (solid_at(w, a->x, a->y, a->z)) {
            a->x -= a->vx / 4; a->y -= a->vy / 4; a->z -= a->vz / 4;
            a->vx = a->vy = a->vz = 0;
            a->pad = BOB_GROUND;
            return;
        }
    }
    a->vy -= 164;                                       /* gravity 0.04, drag 0.92 */
    a->vx = fx_mul(a->vx, 3768); a->vy = fx_mul(a->vy, 3768); a->vz = fx_mul(a->vz, 3768);
}

/* 0.9: as in Beta, a skeleton's arrow hits creatures too (not other skeletons while it is just away, so never the one
 * that shot it), and a Vampire it kills leaves a music disc */
static int skeleton_arrow_hit(Sim *s, const Arrow *a)
{
    int n;
    for (n = 0; n < MOB_MAX; n++) {
        Mob *m = &s->mob[n];
        fx32 x, y, z;
        int vampire;
        if (!m->health || !inside_mob(m, a->x, a->y, a->z) || (m->kind == MOB_SKELETON && a->age < 4)) continue;
        x = m->b.x; y = m->b.y + mob_height(m) / 2; z = m->b.z;
        vampire = m->kind == MOB_VAMPIRE;               /* 1.8.3 */
        mob_damage(s, m, 20, a->vx / 5, a->vz / 5, NULL);
        if (vampire && !m->health) sim_drop_item(s, x, y, z, sim_rand(s) % 2 ? I_DISC_CAT : I_DISC_13, 1);
        return 1;
    }
    return 0;
}

/* 1.9.8: a soul flame goes out: a puff and a hiss. It breaks nothing and sets nothing alight */
static void flame_out(Sim *s, const Arrow *a)
{
    sim_sound_at(s, SND_FIREBALL, a->x, a->y, a->z, 2);
    s->hash = sim_mix(s->hash, 0xF1000000u ^ (uint32_t)(a - s->arrow));
}

/* 2.0.1: whose body the point is inside of, or NULL */
static Person *hits_who(Sim *s, const Arrow *a)
{
    int i;
    for (i = 0; i < s->people; i++) {
        const Player *p = &s->who[i].pl;
        if (a->x > p->x - PL_HW && a->x < p->x + PL_HW && a->z > p->z - PL_HW && a->z < p->z + PL_HW && a->y > p->y && a->y < p->y + PL_H) return &s->who[i];
    }
    return NULL;
}

static uint32_t arrows_tick(World *w, Sim *s)
{
    uint32_t ev = 0;
    int i, step, n;
    for (i = 0; i < ARROW_MAX; i++) {
        Arrow *a = &s->arrow[i];
        Person *own = &s->who[a->who], *me;
        int gone = 0;
        if (!a->age) continue;
        if (a->from == ARROW_BOBBER) { bobber_tick(w, s, a); continue; }   /* 0.8: it does not age */
        if (a->from == ARROW_FLARE) { flare_tick(w, s, a); continue; }   /* 1.9.8 */
        if (!sim_in_area3(s, fx_floor(a->x), fx_floor(a->y), fx_floor(a->z), 2) || ++a->age > 400 || a->y < FXI(W_Y0(w))) { memset(a, 0, sizeof(*a)); continue; }
        for (step = 0; step < 4 && !gone; step++) {
            a->x += a->vx / 4; a->y += a->vy / 4; a->z += a->vz / 4;
            if (!sim_in_area3(s, fx_floor(a->x), fx_floor(a->y), fx_floor(a->z), 1)) { gone = 1; break; }
            if (a->from == ARROW_SKELETON && skeleton_arrow_hit(s, a)) { gone = 1; break; }   /* 0.9 */
            if (a->from != ARROW_SKELETON && a->from != ARROW_FIREBALL) {
                for (n = 0; n < MOB_MAX; n++) {
                    Mob *m = &s->mob[n];
                    if (m->health && inside_mob(m, a->x, a->y, a->z) && !(a->from == ARROW_EGG && a->age < 3 && m->kind == MOB_CHICKEN)
                        && !(a->pad == ARROW_FROST && m->kind == MOB_FROST)   /* 1.8.4: its own snowballs fly on */
                        && !(IS_VEHICLE(m->kind) && n + 1 == own->riding)) {   /* 0.9: not the boat or cart it was shot from */
                        if (a->from == ARROW_FIREBALL_BACK) {      /* 0.7.2: a soul flame sent back hits hard */
                            mob_damage(s, m, 100, a->vx / 5, a->vz / 5, own);
                            flame_out(s, a);
                        } else if (a->from == ARROW_PLAYER) mob_damage(s, m, BOW_HURT, a->vx / 5, a->vz / 5, a->pad != ARROW_DISPENSED ? own : NULL);   /* 0.9.1 */
                        else { m->b.vx += a->vx / 8; m->b.vz += a->vz / 8; if (a->from == ARROW_EGG) egg_hatch(w, s, a); }   /* a snowball only pushes */
                        ev |= SIM_EV_HIT;
                        gone = 1;
                        break;
                    }
                }
                if (!gone && a->pad == ARROW_DISPENSED && (me = hits_who(s, a)) != NULL && me->health) {
                    /* 0.9.1: what a dispenser shoots hits the player too, as in Beta: an arrow hurts, a snowball or egg pushes */
                    if (a->from == ARROW_PLAYER) ev |= sim_hurt(s, me, SKELETON_HURT, HURT_ARROW);
                    me->pl.vx += a->vx / 5; me->pl.vz += a->vz / 5;
                    gone = 1;
                }
            } else if ((me = hits_who(s, a)) != NULL) {
                if (a->from == ARROW_FIREBALL) {        /* 1.9.8: a soul flame burns once and pushes a little */
                    ev |= sim_hurt(s, me, FLAME_HURT, HURT_MOB + MOB_GHAST);
                    me->pl.vx += a->vx / 3; me->pl.vz += a->vz / 3;
                    flame_out(s, a); gone = 1; break;
                }
                ev |= sim_hurt(s, me, SKELETON_HURT, HURT_SHOT);
                if (a->pad == ARROW_KIND_DESERT && !s->creative) me->fx_noheal = 400;   /* 1.8.3: food heals nothing for 20 s */
                if (a->pad == ARROW_KIND_SNOW && !s->creative) me->fx_slow = 200;       /* 1.8.3: slowed for 10 s */
                me->pl.vx += a->vx / 5; me->pl.vz += a->vz / 5;
                gone = 1;
            }
            if (!gone && a->y < FXI(W_Y1(w)) && solid_at(w, a->x, a->y, a->z)) {
                if (a->from == ARROW_FIREBALL || a->from == ARROW_FIREBALL_BACK) {   /* 0.7: it goes out where it lands; 1.9.8: and breaks nothing */
                    flame_out(s, a);
                    gone = 1;
                    break;
                }
                if (a->from == ARROW_PLAYER && !s->creative)   /* the player's arrows can be picked up again */
                    sim_drop_item(s, a->x - a->vx / 4, a->y - a->vy / 4, a->z - a->vz / 4, I_ARROW, 1);
                if (a->from == ARROW_EGG) egg_hatch(w, s, a);
                gone = 1;
            }
        }
        if (gone) {                                     /* 0.9.1: an arrow's thud, or a soft one for an egg or snowball */
            if (a->from != ARROW_FIREBALL && a->from != ARROW_FIREBALL_BACK)
                sim_sound_at(s, SND_ARROW_HIT, a->x, a->y, a->z, a->from == ARROW_EGG || a->from == ARROW_SNOWBALL);
            memset(a, 0, sizeof(*a));
            continue;
        }
        if (a->from == ARROW_FIREBALL || a->from == ARROW_FIREBALL_BACK) continue;   /* a soul flame flies straight, through liquids too */
        a->vy -= a->from == ARROW_EGG || a->from == ARROW_SNOWBALL ? 123 : 205;   /* gravity (an egg or snowball 0.03, an arrow 0.05), drag 0.99, more in water */
        a->vx = fx_mul(a->vx, 4055); a->vy = fx_mul(a->vy, 4055); a->vz = fx_mul(a->vz, 4055);
        if (BLOCKS[world_get(w, fx_floor(a->x), fx_floor(a->y), fx_floor(a->z))].liquid) {
            a->vx = a->vx * 4 / 5; a->vy = a->vy * 4 / 5; a->vz = a->vz * 4 / 5;
        }
    }
    return ev;
}

/* ---- the player's clicks on a creature ---- */
/* the creature the player looks at, within reach and before any block; NULL if none */
static Mob *mob_looked_at(World *w, Sim *s, Person *me)
{
    const Player *p = &me->pl;
    fx32 e[3], d[3], lo[3], hi[3], best = FXI(3) + 2048, tb;
    RayHit r = player_raycast(w, p);
    Mob *hit = NULL;
    int i;
    e[0] = p->x; e[1] = p->y + EYE_H; e[2] = p->z;
    look_dir(p, &d[0], &d[1], &d[2]);
    if (r.hit && !IS_RAIL(state_base(world_get(w, r.x, r.y, r.z)))) {   /* a block in the way stops the reach (0.9: not a cart's rail) */
        lo[0] = FXI(r.x); lo[1] = FXI(r.y); lo[2] = FXI(r.z);
        hi[0] = lo[0] + FX_ONE; hi[1] = lo[1] + FX_ONE; hi[2] = lo[2] + FX_ONE;
        tb = ray_box(e, d, lo, hi);
        if (tb >= 0 && tb < best) best = tb;
    }
    for (i = 0; i < MOB_MAX; i++) {
        Mob *m = &s->mob[i];
        fx32 tm, hw;
        if (!m->health || !sim_in_area3(s, fx_floor(m->b.x), fx_floor(m->b.y), fx_floor(m->b.z), 2) || (IDX(s, m) + 1 == me->riding && !IS_VEHICLE(m->kind)))
            continue;                                   /* 0.9: the boat or cart the player sits in can still be used or hit */
        hw = mob_width(m);
        lo[0] = m->b.x - hw; lo[1] = m->b.y; lo[2] = m->b.z - hw;
        hi[0] = m->b.x + hw; hi[1] = m->b.y + mob_height(m); hi[2] = m->b.z + hw;
        tm = ray_box(e, d, lo, hi);
        if (tm >= 0 && tm < best) { best = tm; hit = m; }
    }
    return hit;
}
Mob *mob_aimed(World *w, Sim *s, Person *me) { return mob_looked_at(w, s, me); }

/* tame wolves that are not sitting go for this creature */
static void wolves_go_for(Sim *s, const Mob *foe)
{
    int i;
    if ((foe->kind == MOB_WOLF && (foe->flags & MF_TAMED)) || IS_VEHICLE(foe->kind)) return;
    for (i = 0; i < MOB_MAX; i++) {
        Mob *o = &s->mob[i];
        if (o->health && o->kind == MOB_WOLF && (o->flags & MF_TAMED) && !(o->flags & MF_SIT) && o != foe) o->foe = (uint8_t)(IDX(s, foe) + 1);
    }
}

/* 0.7.2: a click on a Ghost's soul flame within reach sends it back the way the player looks */
static int fireball_back(World *w, Sim *s, Person *me, uint32_t *ev)
{
    const Player *p = &me->pl;
    fx32 e[3], d[3], lo[3], hi[3], best = FXI(3) + 2048, t;
    RayHit r = player_raycast(w, p);
    Arrow *pick = NULL;
    int i;
    e[0] = p->x; e[1] = p->y + EYE_H; e[2] = p->z;
    look_dir(p, &d[0], &d[1], &d[2]);
    if (r.hit) {
        lo[0] = FXI(r.x); lo[1] = FXI(r.y); lo[2] = FXI(r.z);
        hi[0] = lo[0] + FX_ONE; hi[1] = lo[1] + FX_ONE; hi[2] = lo[2] + FX_ONE;
        t = ray_box(e, d, lo, hi);
        if (t >= 0 && t < best) best = t;
    }
    for (i = 0; i < ARROW_MAX; i++) {
        Arrow *a = &s->arrow[i];
        if (!a->age || a->from != ARROW_FIREBALL) continue;
        lo[0] = a->x - 2048; lo[1] = a->y - 2048; lo[2] = a->z - 2048;
        hi[0] = a->x + 2048; hi[1] = a->y + 2048; hi[2] = a->z + 2048;
        t = ray_box(e, d, lo, hi);
        if (t >= 0 && t < best) { best = t; pick = a; }
    }
    if (!pick) return 0;
    pick->vx = fx_mul(d[0], 3277); pick->vy = fx_mul(d[1], 3277); pick->vz = fx_mul(d[2], 3277);
    pick->from = ARROW_FIREBALL_BACK;
    pick->age = 1;
    s->hash = sim_mix(s->hash, 0xFB000000u ^ (uint32_t)(pick - s->arrow));
    *ev |= SIM_EV_HIT;
    return 1;
}

int mob_attack(World *w, Sim *s, Person *me, uint32_t *ev)
{
    const Player *p = &me->pl;
    Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    const ItemInfo *t = k->count && !SLOT_WORN(k) ? item_info(k->item) : NULL;   /* 1.6.4: a worn-out tool hits as a hand */
    Mob *hit;
    int dmg = HAND_HURT, weapon = t && (t->tool == TOOL_SWORD || t->tool == TOOL_PICK || t->tool == TOOL_SAW || t->tool == TOOL_SHOVEL);
    if (fireball_back(w, s, me, ev)) return 1;
    hit = mob_looked_at(w, s, me);
    if (!hit) return 0;
    if (t && t->tool == TOOL_SWORD) dmg = SWORD_HURT + SWORD_STEP * t->tier;
    else if (weapon) dmg = TOOL_HURT;                   /* 0.8.3: held armor, a rod or flint and steel hit as a hand does */
    wolves_go_for(s, hit);
    if (mob_damage(s, hit, dmg, fx_sin(p->yaw) * 2 / 5, fx_cos(p->yaw) * 2 / 5, me)) {
        *ev |= SIM_EV_HIT;
        if (weapon && t->uses && !s->creative) {        /* a sword wears 1 a hit, other tools 2; 0.8.3: nothing else wears */
            k->used = (uint16_t)(k->used + (t->tool == TOOL_SWORD ? 1 : 2));
            if (k->used >= t->uses) { k->used = t->uses; *ev |= SIM_EV_TOOL_BROKE; }
        }
        if (!s->creative) me->tired = (uint16_t)(me->tired + ATTACK_TIRED);
    }
    return 1;
}

/* 0.6.1: the use button on a creature: shear a sheep, milk a cow, saddle and ride a pig, tame or sit a wolf.
 * Returns 1 if the click was on a creature (even if nothing came of it) */
int mob_use(World *w, Sim *s, Person *me, uint32_t *ev)
{
    Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    item_t it = k->count && !SLOT_WORN(k) ? k->item : 0;   /* 1.6.4: worn-out shears shear nothing */
    Mob *m = mob_looked_at(w, s, me);
    if (!m) return 0;
    switch (m->kind) {
    case MOB_SHEEP:
        if (dye_color(it) >= 0 && it != I_SHEARS) {     /* 0.8: a dye colours a sheep that has its wool, as in Beta */
            int c = dye_color(it);
            if ((m->flags & MF_SHEARED) || (m->extra >> 4) == c) return 0;
            m->extra = (uint8_t)((m->extra & 15) | (c << 4));
            if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
            *ev |= SIM_EV_PLACED;
            break;
        }
        if (it != I_SHEARS || (m->flags & MF_SHEARED)) return 0;
        sim_drop_item(s, m->b.x, m->b.y + FXI(1), m->b.z, (item_t)WOOL_OF(m->extra >> 4), 1 + (int)(sim_rand(s) % 3));
        m->flags |= MF_SHEARED;
        if (!s->creative && ++k->used >= item_info(I_SHEARS)->uses) { k->used = item_info(I_SHEARS)->uses; *ev |= SIM_EV_TOOL_BROKE; }
        *ev |= SIM_EV_PICKED;
        break;
    case MOB_STAG:                                      /* 1.7.6: shears take its moss and mushrooms; no milk */
        if (it != I_SHEARS || (m->flags & MF_SHEARED)) return 0;
        sim_drop_item(s, m->b.x, m->b.y + FXI(1), m->b.z, B_RED_MUSHROOM, 3);
        sim_drop_item(s, m->b.x, m->b.y + FXI(1), m->b.z, B_BROWN_MUSHROOM, 2);
        m->flags |= MF_SHEARED;
        if (!s->creative && ++k->used >= item_info(I_SHEARS)->uses) { k->used = item_info(I_SHEARS)->uses; *ev |= SIM_EV_TOOL_BROKE; }
        *ev |= SIM_EV_PICKED;
        break;
    case MOB_COW:
        if (it != I_BUCKET) return 0;
        if (s->creative) { *ev |= SIM_EV_BUCKET; return 1; }
        if (k->count == 1) { k->item = I_MILK_BUCKET; k->used = 0; }
        else {
            k->count--;
            if (slots_add(me->inv.s, INV_N, I_MILK_BUCKET, 1)) sim_drop_item(s, me->pl.x, me->pl.y + FXI(1), me->pl.z, I_MILK_BUCKET, 1);
        }
        *ev |= SIM_EV_BUCKET;
        break;
    case MOB_PIG:
        if (!(m->extra & MX_SADDLE)) {
            if (it != I_SADDLE) return 0;
            m->extra |= MX_SADDLE;
            if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));   /* 1.1: saddles stack, so one is used */
            *ev |= SIM_EV_PLACED;
        } else if (!me->riding) {
            me->riding = (uint8_t)(IDX(s, m) + 1);
            *ev |= SIM_EV_RIDE;
        } else return 0;
        break;
    case MOB_WOLF:
        if ((m->flags & MF_TAMED) && m->health < WOLF_HEALTH && (it == I_SPOILED_MEAT || it == I_PORKCHOP || it == I_COOKED_PORKCHOP
                                                              || it == I_VENISON || it == I_COOKED_VENISON)) {   /* 1.8.3: meat heals, spoiled too */
            if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
            m->health = (uint8_t)(m->health + 20 > WOLF_HEALTH ? WOLF_HEALTH : m->health + 20);
        } else if (m->flags & MF_TAMED) {
            m->flags ^= MF_SIT;
            m->foe = 0; m->extra &= (uint8_t)~MX_PATH;
        } else if (it == I_BONE && !(m->flags & MF_ANGRY)) {
            if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
            if (sim_rand(s) % 3 == 0) {                 /* about one bone in three */
                m->flags = (uint8_t)((m->flags | MF_TAMED | MF_SIT) & ~(MF_WALK | MF_PANIC));
                m->health = WOLF_HEALTH;
                *ev |= SIM_EV_TAMED;
            }
        } else return 0;
        break;
    default:
        return 0;
    }
    s->hash = sim_mix(s->hash, 0x05E00000u | ((uint32_t)m->kind << 8) | m->flags);
    return 1;
}

/* ---- finding a way (0.6.1) ----
 * A breadth-first search over the blocks around a creature, 21 x 21 columns: a step can climb 1 block,
 * drop up to 3, and pass an open door. The creature heads for the first block of the way, and looks
 * again once it gets there. Always in the same order, so a run is the same everywhere. */
#define PATH_R 10
#define PATH_N (2 * PATH_R + 1)

static int passable(const World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    const BlockInfo *b = &BLOCKS[id];
    if (b->liquid == LIQ_LAVA || id == B_CACTUS) return 0;
    if (IS_DOOR(state_base(id))) return strstr(b->props, "open=true") != NULL;
    return !b->solid;
}

/* can a creature c blocks tall stand with its feet in x,y,z? */
static int stand_ok(const World *w, int32_t x, int32_t y, int32_t z, int c)
{
    int i;
    bid_t g;
    if (y < W_Y0(w) + 1 || y + c >= W_Y1(w)) return 0;
    for (i = 0; i < c; i++) if (!passable(w, x, y + i, z)) return 0;
    g = world_get(w, x, y - 1, z);
    return (BLOCKS[g].solid && !IS_DOOR(state_base(g)) && g != B_CACTUS) || BLOCKS[world_get(w, x, y, z)].liquid == LIQ_WATER;
}

static int path_step(const World *w, const Sim *s, const Mob *m, int32_t tx, int32_t ty, int32_t tz, int32_t *wx, int32_t *wz)
{
    static int16_t feet[PATH_N * PATH_N], from[PATH_N * PATH_N], queue[PATH_N * PATH_N];
    static const int8_t D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    int32_t ox = fx_floor(m->b.x) - PATH_R, oz = fx_floor(m->b.z) - PATH_R, sy = fx_floor(m->b.y + 256);
    int c = (mob_height(m) + FX_ONE - 1) / FX_ONE, head = 0, tail = 0, best = -1, i, at;
    int64_t best_d = 0x7FFFFFFFFFFFLL;
    if (c < 1) c = 1;
    if (c > 3) c = 3;
    for (i = 0; i < PATH_N * PATH_N; i++) from[i] = -1;
    at = PATH_R * PATH_N + PATH_R;
    feet[at] = (int16_t)sy; from[at] = (int16_t)at; queue[tail++] = (int16_t)at;
    while (head < tail) {
        int cur = queue[head++], cx = cur % PATH_N, cz = cur / PATH_N, y = feet[cur], dir;
        int64_t ddx = ox + cx - tx, ddz = oz + cz - tz, dd = ddx * ddx + ddz * ddz;
        if (dd < best_d || (dd == best_d && cur == best)) { best_d = dd; best = cur; }
        if (dd == 0 && y >= ty - 2 && y <= ty + 2) break;   /* there */
        for (dir = 0; dir < 4; dir++) {
            int nx = cx + D[dir][0], nz = cz + D[dir][1], n, dy, ny = NO_Y;   /* 1.6.2: heights below 0 are real */
            int32_t X, Z;
            if (nx < 0 || nz < 0 || nx >= PATH_N || nz >= PATH_N) continue;
            n = nz * PATH_N + nx;
            if (from[n] >= 0) continue;
            X = ox + nx; Z = oz + nz;
            for (dy = 0; dy >= -3 && ny == NO_Y; dy = dy == 0 ? 1 : dy == 1 ? -1 : dy - 1) {
                int k, clear = 1;
                if (!stand_ok(w, X, y + dy, Z, c)) continue;
                if (dy > 0 && !passable(w, ox + cx, y + c, oz + cz)) continue;   /* room to jump */
                for (k = y + dy + c; k < y + c && clear; k++) clear = passable(w, X, k, Z);   /* the way down is open */
                if (clear) ny = y + dy;
            }
            if (ny == NO_Y) continue;
            feet[n] = (int16_t)ny; from[n] = (int16_t)cur; queue[tail++] = (int16_t)n;
        }
    }
    (void)s;
    if (best < 0 || best == at) return 0;
    while (from[best] != at) best = from[best];         /* back along the way to its first block */
    *wx = ox + best % PATH_N; *wz = oz + best / PATH_N;
    return 1;
}

/* where in the next block of the way to aim: its middle, or the open part of a doorway beside the door */
static void way_aim(const World *w, const Mob *m, fx32 *ax, fx32 *az)
{
    bid_t id = world_get(w, m->wx, fx_floor(m->b.y + 512), m->wz);
    const uint8_t *q;
    *ax = FXI(m->wx) + 2048; *az = FXI(m->wz) + 2048;
    if (!IS_DOOR(state_base(id)) || !BLOCKS[id].shape) return;
    q = SHAPES[BLOCKS[id].shape].box[0];                /* a thin panel along one side */
    if (q[3] - q[0] < 4) *ax = FXI(m->wx) + (q[0] ? q[0] * 512 : (q[3] * 1024 + FX_ONE) / 2);
    if (q[5] - q[2] < 4) *az = FXI(m->wz) + (q[2] ? q[2] * 512 : (q[5] * 1024 + FX_ONE) / 2);
}

/* the yaw that heads for x,z: by the found way while there is one, else straight */
static uint16_t steer(World *w, Sim *s, Mob *m, fx32 x, fx32 y, fx32 z)
{
    fx32 dx = x - m->b.x, dz = z - m->b.z;
    if (m->kind == MOB_SPIDER || m->kind == MOB_SLIME || m->kind == MOB_SQUID || m->kind == MOB_GHAST || len3(dx, 0, dz) < FXI(2)) {
        m->extra &= (uint8_t)~MX_PATH;                  /* spiders climb, slimes hop: straight at it */
        return yaw_toward(dx, dz);
    }
    if (m->extra & MX_PATH) {
        fx32 ex, ez;
        way_aim(w, m, &ex, &ez);
        ex -= m->b.x; ez -= m->b.z;
        if ((ex < 1434 && ex > -1434 && ez < 1434 && ez > -1434) || (m->age + IDX(s, m)) % 40 == 0) m->extra &= (uint8_t)~MX_PATH;
    }
    if (!(m->extra & MX_PATH) && (m->b.on_ground || m->b.in_water) &&
        path_step(w, s, m, fx_floor(x), fx_floor(y), fx_floor(z), &m->wx, &m->wz)) m->extra |= MX_PATH;
    if (m->extra & MX_PATH) {
        fx32 ax, az;
        way_aim(w, m, &ax, &az);
        return yaw_toward(ax - m->b.x, az - m->b.z);
    }
    return yaw_toward(dx, dz);
}

/* 0.8.1: a creature that lands on farmland may trample it, by the player's rule: a landing from half a block or
 * more, 1 time in 4. A creature keeps no fall height, so its speed tells: falling from rest, it is past
 * TRAMPLE_VY at the end of its third tick, which a drop of under about 0.46 blocks never reaches.
 * A step up (a jump onto a block) lands slower than that */
#define TRAMPLE_VY (-900)
static void mob_landed(World *w, Sim *s, const Mob *m, int was_ground, fx32 vy0)
{
    int32_t x = fx_floor(m->b.x), y = fx_floor(m->b.y - 64), z = fx_floor(m->b.z);
    if (was_ground || !m->b.on_ground || m->b.in_water || vy0 > TRAMPLE_VY) return;
    if (state_base(world_get(w, x, y, z)) != B_FARMLAND || sim_rand(s) % 4) return;
    sim_set_block(w, s, x, y, z, B_DIRT);
}

/* ---- one creature's tick ---- */
/* 0.9: standing in fire hurts and sets a creature alight for 15 seconds (lava: 30), as in Beta; burning hurts once a
 * second; water puts it out. Ghosts and Raiders never burn */
static void mob_fire(World *w, Sim *s, Mob *m);
/* a Vampire's next step would take it into block light of 8 or more, and no darker than where it is (so it can walk out) */
static int torch_ahead(const World *w, const Mob *m)
{
    fx32 r = mob_width(m) + 2048, ax = m->b.x + fx_mul(fx_sin(m->b.yaw), r), az = m->b.z + fx_mul(fx_cos(m->b.yaw), r);
    int32_t y = fx_floor(m->b.y);
    int feet = world_light(w, fx_floor(ax), y, fx_floor(az)) & 15, head = world_light(w, fx_floor(ax), y + 1, fx_floor(az)) & 15;
    int l = feet > head ? feet : head;                  /* 2.1: its feet too: beside a torch on the floor they are a step brighter */
    return l >= 8 && l >= (world_light(w, fx_floor(m->b.x), y, fx_floor(m->b.z)) & 15);
}
static void mob_fire(World *w, Sim *s, Mob *m)
{
    uint16_t *burn = &s->mob_burn[IDX(s, m)];
    fx32 hw = mob_width(m) - 4, h = mob_height(m) - 4;
    int32_t x, y, z;
    int fire = 0;
    if (m->b.in_water == LIQ_WATER || m->kind == MOB_GHAST || m->kind == MOB_PIGMAN || IS_VEHICLE(m->kind)   /* 0.9: boats and carts don't burn */
        || (*burn && s->raining && sim_rain_at(w, s, fx_floor(m->b.x), fx_floor(m->b.y + h), fx_floor(m->b.z)) == 1)) {   /* 0.9: rain too */
        *burn = 0; return;
    }
    for (y = fx_floor(m->b.y + 4); y <= fx_floor(m->b.y + h) && !fire; y++)
        for (z = fx_floor(m->b.z - hw); z <= fx_floor(m->b.z + hw) && !fire; z++)
            for (x = fx_floor(m->b.x - hw); x <= fx_floor(m->b.x + hw) && !fire; x++)
                fire = state_base(world_get(w, x, y, z)) == B_FIRE;
    if (m->b.in_water == LIQ_LAVA) *burn = 600;
    if (fire) {
        if (*burn < 300) *burn = 300;
        if (m->age % 10 == 0) { m->hurt = 0; mob_damage(s, m, BURN_HURT, 0, 0, NULL); }
    } else if (*burn && m->b.in_water != LIQ_LAVA && !(--*burn % 20)) { m->hurt = 0; mob_damage(s, m, BURN_HURT, 0, 0, NULL); }
    if (m->health && *burn) m->flags |= MF_BURNING;
}

enum { GROUP_ANIMAL, GROUP_MONSTER, GROUP_WATER };
static int group_of(int kind);

/* ---- 1.8.1: creatures that wait far away ---- */
/* (1.5's pen guard, which kept up to 8 penned animals in their slots, is gone: every animal now waits where it was) */
#define PARK_GO   96                  /* an animal, vehicle or tame one farther than this goes to wait */
#define PARK_BACK 80                  /* and comes back once the player is this near */
void park_clear(Park *p) { p->n = 0; p->herd_n = 0; p->away_n = 0; p->last_on = 0; p->ent_n = 0; p->over_n = 0; }

static int away_find(const Park *p, uint64_t key, uint32_t *at)
{
    uint32_t lo = 0, hi = p->away_n;
    while (lo < hi) { uint32_t mid = (lo + hi) / 2; if (p->away[mid] < key) lo = mid + 1; else hi = mid; }
    *at = lo;
    return lo < p->away_n && p->away[lo] == key;
}

int park_set_away(Park *p, uint64_t key, uint32_t t)
{
    uint32_t at;
    if (away_find(p, key, &at)) { p->away_t[at] = t; return 1; }
    if (p->away_n == p->away_cap) {
        uint32_t cap = p->away_cap < 64 ? 64 : p->away_cap + p->away_cap / 2;
        uint64_t *k = (uint64_t *)realloc(p->away, sizeof(uint64_t) * cap);
        uint32_t *tt;
        if (!k) return 0;
        p->away = k;
        if (!(tt = (uint32_t *)realloc(p->away_t, sizeof(uint32_t) * cap))) return 0;
        p->away_t = tt; p->away_cap = cap;
    }
    memmove(p->away + at + 1, p->away + at, sizeof(uint64_t) * (p->away_n - at));
    memmove(p->away_t + at + 1, p->away_t + at, sizeof(uint32_t) * (p->away_n - at));
    p->away[at] = key; p->away_t[at] = t;
    p->away_n++;
    return 1;
}

int park_take_away(Park *p, uint64_t key, uint32_t *t)
{
    uint32_t at;
    if (!away_find(p, key, &at)) return 0;
    *t = p->away_t[at];
    memmove(p->away + at, p->away + at + 1, sizeof(uint64_t) * (p->away_n - at - 1));
    memmove(p->away_t + at, p->away_t + at + 1, sizeof(uint32_t) * (p->away_n - at - 1));
    p->away_n--;
    return 1;
}
void park_free(Park *p) { free(p->rec); free(p->herd); free(p->away); free(p->away_t); free(p->ent); free(p->over); memset(p, 0, sizeof(*p)); }
/* 1.9: a block entity waiting far away */
int park_add_ent(Park *p, const uint8_t *rec)
{
    if (p->ent_n >= p->ent_cap) {
        uint32_t cap = p->ent_cap < 64 ? 64 : p->ent_cap + p->ent_cap / 2;
        uint8_t *e = (uint8_t *)realloc(p->ent, (size_t)cap * PARK_ENT_BYTES);
        if (!e) return 0;
        p->ent = e; p->ent_cap = cap;
    }
    memcpy(p->ent + (size_t)p->ent_n * PARK_ENT_BYTES, rec, PARK_ENT_BYTES);
    p->ent_n++;
    return 1;
}
int park_add_over(Park *p, const uint8_t *rec)          /* 2.1 */
{
    if (p->over_n >= p->over_cap) {
        uint32_t cap = p->over_cap < 64 ? 64 : p->over_cap + p->over_cap / 2;
        uint8_t *e = (uint8_t *)realloc(p->over, (size_t)cap * OVER_BYTES);
        if (!e) return 0;
        p->over = e; p->over_cap = cap;
    }
    memcpy(p->over + (size_t)p->over_n * OVER_BYTES, rec, OVER_BYTES);
    p->over_n++;
    return 1;
}
void park_swap(Park *a, Park *b) { Park t = *a; *a = *b; *b = t; }
static int park_room(Park *p, uint32_t n);
int park_copy(Park *to, const Park *from)
{
    park_clear(to);
    if (!park_room(to, from->n)) return 0;
    if (from->n) memcpy(to->rec, from->rec, (size_t)from->n * PARK_BYTES);
    to->n = from->n;
    if (from->herd_n > to->herd_cap) {
        uint64_t *h = (uint64_t *)realloc(to->herd, sizeof(uint64_t) * from->herd_n);
        if (!h) { park_clear(to); return 0; }
        to->herd = h; to->herd_cap = from->herd_n;
    }
    if (from->herd_n) memcpy(to->herd, from->herd, sizeof(uint64_t) * from->herd_n);
    to->herd_n = from->herd_n;
    { uint32_t i; for (i = 0; i < from->away_n; i++) if (!park_set_away(to, from->away[i], from->away_t[i])) { park_clear(to); return 0; } }
    { uint32_t i; for (i = 0; i < from->ent_n; i++) if (!park_add_ent(to, from->ent + (size_t)i * PARK_ENT_BYTES)) { park_clear(to); return 0; } }   /* 1.9 */
    { uint32_t i; for (i = 0; i < from->over_n; i++) if (!park_add_over(to, from->over + (size_t)i * OVER_BYTES)) { park_clear(to); return 0; } }   /* 2.1 */
    return 1;
}

/* "PK", the creatures (u32 count, PARK_BYTES each), the herds' columns (u32 count, two i32 each) */
uint32_t park_write(const Park *p, uint8_t *o)
{
    uint32_t n = 2 + 4 + p->n * PARK_BYTES + 4 + p->herd_n * 8 + 4 + p->away_n * 12 + 4 + p->ent_n * PARK_ENT_BYTES
                 + (p->over_n ? 6 + p->over_n * OVER_BYTES : 0), i;   /* 1.9: the block entities; 2.1: what had no room, when there is any */
    if (!o) return n;
    o[0] = 'P'; o[1] = 'K';
    ow_w32(o + 2, p->n);
    if (p->n) memcpy(o + 6, p->rec, (size_t)p->n * PARK_BYTES);
    o += 6 + p->n * PARK_BYTES;
    ow_w32(o, p->herd_n);
    for (i = 0; i < p->herd_n; i++) { ow_w32(o + 4 + i * 8, (uint32_t)(p->herd[i] >> 32)); ow_w32(o + 8 + i * 8, (uint32_t)p->herd[i]); }
    o += 4 + p->herd_n * 8;                             /* 1.8.2: the columns away, and when they left */
    ow_w32(o, p->away_n);
    for (i = 0; i < p->away_n; i++) {
        ow_w32(o + 4 + i * 12, (uint32_t)(p->away[i] >> 32)); ow_w32(o + 8 + i * 12, (uint32_t)p->away[i]); ow_w32(o + 12 + i * 12, p->away_t[i]);
    }
    o += 4 + p->away_n * 12;                            /* 1.9: the block entities waiting far away */
    ow_w32(o, p->ent_n);
    if (p->ent_n) memcpy(o + 4, p->ent, (size_t)p->ent_n * PARK_ENT_BYTES);
    if (p->over_n) {
        o += 4 + p->ent_n * PARK_ENT_BYTES;
        o[0] = 'O'; o[1] = 'V';
        ow_w32(o + 2, p->over_n);
        memcpy(o + 6, p->over, (size_t)p->over_n * OVER_BYTES);
    }
    return n;
}

int park_read(Park *p, const uint8_t *b, uint32_t len)
{
    uint32_t n, h, i;
    park_clear(p);
    if (len < 10 || b[0] != 'P' || b[1] != 'K') return 0;
    n = ow_r32(b + 2);
    if (n > (len - 10) / PARK_BYTES) return 0;
    h = ow_r32(b + 6 + n * PARK_BYTES);
    if (h > (len - 10 - n * PARK_BYTES) / 8) return 0;
    for (i = 0; i < n; i++) {
        const uint8_t *r = b + 6 + i * PARK_BYTES;
        if (r[29] >= MOB_KINDS || !r[30]) continue;    /* a creature this build does not know: left out */
        if (!park_add_bytes(p, r)) return 0;
    }
    for (b += 10 + n * PARK_BYTES, i = 0; i < h; i++)
        if (!park_add_herd(p, (uint64_t)ow_r32(b + i * 8) << 32 | ow_r32(b + i * 8 + 4))) return 0;
    len -= 10 + n * PARK_BYTES + h * 8;
    b += h * 8;
    if (len >= 4) {                                     /* 1.8.2 */
        uint32_t a2 = ow_r32(b);
        if (a2 > (len - 4) / 12) return 0;
        for (i = 0; i < a2; i++)
            if (!park_set_away(p, (uint64_t)ow_r32(b + 4 + i * 12) << 32 | ow_r32(b + 8 + i * 12), ow_r32(b + 12 + i * 12))) return 0;
        len -= 4 + a2 * 12;
        b += 4 + a2 * 12;
        if (len >= 4) {                                 /* 1.9: the block entities */
            uint32_t e = ow_r32(b);
            if (e > (len - 4) / PARK_ENT_BYTES) return 0;
            for (i = 0; i < e; i++) {
                const uint8_t *r = b + 4 + (size_t)i * PARK_ENT_BYTES;
                if (!r[9] || r[9] > ENT_GRAVE2) continue;   /* a kind this build does not know: left out */
                if (!park_add_ent(p, r)) return 0;
            }
            len -= 4 + e * PARK_ENT_BYTES;
            b += 4 + (size_t)e * PARK_ENT_BYTES;
            i = 0;
            if (len >= 6 && b[0] == 'O' && b[1] == 'V') {   /* 2.1 */
                uint32_t v = ow_r32(b + 2), k;
                if (v > (len - 6) / OVER_BYTES) return 0;
                for (k = 0; k < v; k++) if (!park_add_over(p, b + 6 + (size_t)k * OVER_BYTES)) return 0;
                i = 6 + v * OVER_BYTES;
            }
            return (int)(10 + n * PARK_BYTES + h * 8 + 4 + a2 * 12 + 4 + e * PARK_ENT_BYTES + i);
        }
        return (int)(10 + n * PARK_BYTES + h * 8 + 4 + a2 * 12);
    }
    return (int)(10 + n * PARK_BYTES + h * 8);
}

static int park_room(Park *p, uint32_t n)
{
    uint8_t *r;
    uint32_t cap;
    if (n <= p->cap) return 1;
    cap = p->cap < 64 ? 64 : p->cap + p->cap / 2;
    if (cap < n) cap = n;
    if (!(r = (uint8_t *)realloc(p->rec, (size_t)cap * PARK_BYTES))) return 0;
    p->rec = r; p->cap = cap;
    return 1;
}

int park_add_bytes(Park *p, const uint8_t *b)
{
    if (!park_room(p, p->n + 1)) return 0;
    memcpy(p->rec + (size_t)p->n * PARK_BYTES, b, PARK_BYTES);
    p->n++;
    return 1;
}

void mob_park_pack(const Mob *m, uint16_t burn, uint16_t air, fx32 fall, uint32_t time, uint8_t *o)
{
    Mob t = *m;
    t.ride = t.foe = 0;                                 /* nothing it pointed at comes along */
    mob_pack(&t, o);
    mobx_pack(&t, o + MOB_BYTES);
    ow_w16(o + MOB_BYTES + MOBX_BYTES, burn); ow_w16(o + MOB_BYTES + MOBX_BYTES + 2, air);
    ow_w32(o + MOB_BYTES + MOBX_BYTES + 4, (uint32_t)fall);
    ow_w32(o + MOB_BYTES + MOBX_BYTES + 8, time);
}

void mob_park_unpack(Mob *m, uint16_t *burn, uint16_t *air, fx32 *fall, const uint8_t *r)
{
    mob_unpack(m, r);
    mobx_unpack(m, r + MOB_BYTES);
    m->ride = m->foe = 0;
    *burn = (uint16_t)ow_r16(r + MOB_BYTES + MOBX_BYTES);
    *air = (uint16_t)ow_r16(r + MOB_BYTES + MOBX_BYTES + 2);
    *fall = (fx32)ow_r32(r + MOB_BYTES + MOBX_BYTES + 4);
}

/* this creature goes to wait; 0 if there is no memory for it (then it stays) */
static int park_put(World *w, Sim *s, Mob *m)
{
    uint8_t b[PARK_BYTES];
    int i = IDX(s, m);
    mob_park_pack(m, s->mob_burn[i], s->mob_air[i], s->mob_fall[i], s->time, b);
    if (!park_add_bytes(&w->park, b)) return 0;
    s->hash = sim_mix(s->hash, 0x9A000000u | m->kind);
    mob_free(s, m);
    return 1;
}

static int herd_find(const Park *p, uint64_t key, uint32_t *at)
{
    uint32_t lo = 0, hi = p->herd_n;
    while (lo < hi) { uint32_t mid = (lo + hi) / 2; if (p->herd[mid] < key) lo = mid + 1; else hi = mid; }
    *at = lo;
    return lo < p->herd_n && p->herd[lo] == key;
}

int park_add_herd(Park *p, uint64_t key)
{
    uint32_t at;
    if (herd_find(p, key, &at)) return 1;
    if (p->herd_n == p->herd_cap) {
        uint32_t cap = p->herd_cap < 64 ? 64 : p->herd_cap + p->herd_cap / 2;
        uint64_t *h = (uint64_t *)realloc(p->herd, sizeof(uint64_t) * cap);
        if (!h) return 0;
        p->herd = h; p->herd_cap = cap;
    }
    memmove(p->herd + at + 1, p->herd + at, sizeof(uint64_t) * (p->herd_n - at));
    p->herd[at] = key;
    p->herd_n++;
    return 1;
}

#define HERD_KEY(cx, cz) ((uint64_t)(uint32_t)(cx) << 32 | (uint32_t)(cz))
static int land_animal(int b, int kind, uint32_t r);
static int wolf_coat_of(int b);
static int free_cell(const World *w, int32_t x, int32_t y, int32_t z);

/* the open-sky ground of a column cell for a herd, or -1 */
static int32_t herd_ground(const World *w, int32_t x, int32_t z, int stag)
{
    int32_t top;
    bid_t g;
    for (top = W_Y1(w) - 2; top > W_Y0(w); top--) {
        bid_t b = world_get(w, x, top, z);
        if (BLOCKS[b].solid || BLOCKS[b].liquid) break;
    }
    g = world_get(w, x, top, z);
    if (stag ? g != B_MYCELIUM : g != B_GRASS && g != B_PODZOL && g != B_COARSE_DIRT) return -1;
    if (!free_cell(w, x, top + 1, z) || (world_light(w, x, top + 1, z) >> 4) < 13) return -1;   /* under the sky, not a roof */
    return top + 1;
}

/* 1.8.1: new land comes with animals: one column in eight has a herd of 2 to 4 that fits it. It comes the first time the
 * column is in the land the game runs around the player, its spot is 24 or more blocks off and not ahead of the player,
 * so it is found, not seen arriving. All of it from the seed and the column, never the dice, so every machine agrees */
static void herds_tick(World *w, Sim *s)
{
    const Person *me = HOST(s);
    int32_t i, j, land = LIM(s, land);
    fx32 fx = fx_sin(me->pl.yaw), fz = fx_cos(me->pl.yaw);
    if (gen_island(w->seed)) return;                    /* 1.9.9: the tutorial map has its own */
    for (j = -land; j <= land; j++) for (i = -land; i <= land; i++) {
        int32_t cx = s->area_cx + i, cz = s->area_cz + j, x, z, y, k;
        int64_t dx, dz, d2;
        uint32_t h, at;
        int n, kind, b, stag;
        h = gen_hash(w->seed, cx, 0, cz, 0x4E8D1u);
        if (h % 8 || IN_NETHER(cx * 16) || herd_find(&w->park, HERD_KEY(cx, cz), &at)) continue;
        x = cx * 16 + 4 + (int32_t)(h >> 8 & 7); z = cz * 16 + 4 + (int32_t)(h >> 11 & 7);
        dx = x - fx_floor(me->pl.x); dz = z - fx_floor(me->pl.z); d2 = dx * dx + dz * dz;
        if (d2 < 24 * 24) continue;                     /* too near: later */
        {                                               /* not within 60 degrees of where the player looks */
            int64_t dot = (int64_t)fx * dx + (int64_t)fz * dz;
            if (d2 > 1 << 20) continue;                     /* in another realm */
        if (d2 < (int64_t)FAR_SIGHT(s) * FAR_SIGHT(s) && dot > 0 && dot * dot * 4 > (int64_t)FX_ONE * FX_ONE * d2) continue;
        }
        if (!park_add_herd(&w->park, HERD_KEY(cx, cz))) return;   /* once only, whether or not a herd fits there */
        b = gen_biome_at(w->seed, w->gen, x, z);
        stag = w->gen >= 10 && b == LAND_MUSHROOM_FIELDS;
        for (k = 0, y = -1; k < 8 && y < 0; k++) {     /* a few spots in the column: not in a tree, a pond or a house */
            uint32_t r = gen_hash(w->seed, cx, -1 - k, cz, 0x4E8D3u);
            if (k) { x = cx * 16 + 2 + (int32_t)(r % 12); z = cz * 16 + 2 + (int32_t)(r / 12 % 12); }
            y = herd_ground(w, x, z, stag);
        }
        if (y < 0) continue;
        if (stag) kind = MOB_STAG;
        else {
            kind = (int)(h >> 14 & 3);
            if (w->gen >= 10) kind = land_animal(b, kind, h >> 16);
            if (biome_wolves(b) && (h >> 20) % 5 == 0) kind = MOB_WOLF;
        }
        n = 2 + (int)((h >> 24) % 3);
        for (k = 0; k < n; k++) {
            uint32_t r = gen_hash(w->seed, cx, k + 1, cz, 0x4E8D2u);
            int32_t ax = x + (int32_t)(r % 5) - 2, az = z + (int32_t)(r / 5 % 5) - 2, ay = herd_ground(w, ax, az, stag);
            int slot;
            Mob m;
            if (ay < 0) { ax = x; az = z; ay = y; }
            memset(&m, 0, sizeof(m));
            m.kind = (uint8_t)kind; m.size = 1; m.health = MOBS[kind].health;
            m.b.x = FXI(ax) + 2048; m.b.y = FXI(ay); m.b.z = FXI(az) + 2048;
            m.b.yaw = (uint16_t)(r >> 8); m.wait = (uint16_t)(20 + (r >> 24) % 60);
            if (kind == MOB_CHICKEN) m.timer = (uint16_t)(6000 + (r >> 4) % 6000);
            if (kind == MOB_SHEEP) m.extra = (uint8_t)(m.extra | mob_sheep_colour(s, ax, az) << 4);
            if (kind == MOB_WOLF && w->gen >= 10) m.extra = (uint8_t)(m.extra | wolf_coat_of(b) << 4);
            s->hash = sim_mix(s->hash, 0x9C000000u | (uint32_t)kind | ((uint32_t)ax << 8));
            if ((slot = mob_slot(s, kind)) >= 0) {
                s->mob[slot] = m;
                s->mob_burn[slot] = 0; s->mob_air[slot] = 0; s->mob_fall[slot] = 0;
            } else {
                uint8_t rec[PARK_BYTES];
                mob_park_pack(&m, 0, 0, 0, s->time, rec);
                if (!park_add_bytes(&w->park, rec)) return;
            }
        }
    }
}

/* 1.8.1: twice a second, the nearest waiting creatures within PARK_BACK whose land is loaded come back, while their
 * share of the 32 slots has room; nothing is ever thrown away */
static void park_tick(World *w, Sim *s)
{
    Park *p = &w->park;
    const Person *me = HOST(s);
    int k;
    if (s->ticks % 10 != 3 || IN_NETHER(fx_floor(me->pl.x))) return;
    if (s->ticks % 20 == 13) herds_tick(w, s);
    for (k = 0; k < 4; k++) {
        uint32_t i, best = 0xFFFFFFFFu;
        int64_t bd = (int64_t)PARK_BACK * PARK_BACK + 1;
        int slot;
        Mob *m;
        for (i = 0; i < p->n; i++) {
            const uint8_t *r = p->rec + (size_t)i * PARK_BYTES;
            int32_t x = fx_floor((fx32)ow_r32(r)), y = fx_floor((fx32)ow_r32(r + 4)), z = fx_floor((fx32)ow_r32(r + 8));
            int64_t dx = x - fx_floor(me->pl.x), dz = z - fx_floor(me->pl.z), d = dx * dx + dz * dz;
            if (d >= bd || !sim_in_area3(s, x, y, z, 0)) continue;
            bd = d; best = i;
        }
        if (best == 0xFFFFFFFFu) return;
        {
            const uint8_t *r = p->rec + (size_t)best * PARK_BYTES;
            if ((slot = mob_slot(s, r[29])) < 0) return;
            m = &s->mob[slot];
            mob_park_unpack(m, &s->mob_burn[slot], &s->mob_air[slot], &s->mob_fall[slot], r);
            s->hash = sim_mix(s->hash, 0x9B000000u | m->kind);
            {                                           /* 1.8.2: what the time away gave it: eggs laid, wool and moss back */
                uint32_t away = s->time - ow_r32(r + MOB_BYTES + MOBX_BYTES + 8), eggs;
                if (away > 100u * DAY_TICKS) away = 100u * DAY_TICKS;
                if (m->kind == MOB_CHICKEN && (eggs = away / 9000u) > 0)
                    sim_drop_item(s, m->b.x, m->b.y + 1024, m->b.z, I_EGG, (int)(eggs > 3 ? 3 : eggs));
                if ((m->kind == MOB_SHEEP || m->kind == MOB_STAG) && away >= 2400u) m->flags &= (uint8_t)~MF_SHEARED;
            }
        }
        p->n--;                                          /* the last takes its place */
        if (best != p->n) memcpy(p->rec + (size_t)best * PARK_BYTES, p->rec + (size_t)p->n * PARK_BYTES, PARK_BYTES);
        if (!m->health) memset(m, 0, sizeof(*m));
    }
}

/* ---- 1.9.8: the Ghost and the Revenant Raider. Each shows what it is about to do, and each has more than one answer ---- */
/* A Ghost comes to GHOST_NEAR blocks and hangs there, low enough for a sword. When it sees you it wails (timer counts down,
 * the flame grows in its hands), then lets a slow soul flame go. A hit breaks the wail, cover stops the flame, stepping aside
 * dodges it, and hitting the flame sends it back. Gives whether it moves */
static int ghost_haunts(World *w, Sim *s, Person *me, Mob *m, uint32_t *ev)
{
    const Player *p = &me->pl;
    fx32 dx = p->x - m->b.x, dy = p->y - m->b.y, dz = p->z - m->b.z;
    if (m->timer) {
        fx32 ax = dx, ay = dy + EYE_H - 5120, az = dz, l = len3(ax, ay, az);
        if (--m->timer) return 0;
        m->cool = (uint8_t)(GHAST_WAIT + sim_rand(s) % 40);
        if (l <= 0 || !can_see(w, m->b.x, m->b.y + 6554, m->b.z, p->x, p->y + EYE_H, p->z)) return 0;
        arrow_new(s, m->b.x + fx_sin(m->b.yaw) * 3 / 4, m->b.y + 5120, m->b.z + fx_cos(m->b.yaw) * 3 / 4,
                  (fx32)((int64_t)ax * FLAME_SPEED / l), (fx32)((int64_t)ay * FLAME_SPEED / l), (fx32)((int64_t)az * FLAME_SPEED / l), ARROW_FIREBALL);
        *ev |= SIM_EV_SHOT;
        sim_sound_at(s, SND_FIREBALL, m->b.x, m->b.y + FXI(1), m->b.z, 0);
        return 0;
    }
    if (!m->cool && can_see(w, m->b.x, m->b.y + 6554, m->b.z, p->x, p->y + EYE_H, p->z)) {
        m->timer = GHOST_WAIL;
        sim_sound_at(s, SND_FIREBALL, m->b.x, m->b.y + FXI(1), m->b.z, 1);
        return 0;
    }
    return len3(dx, dy, dz) > FXI(GHOST_NEAR);
}

/* An angry Raider forgets the fight once it hasn't seen you for RAIDER_FORGET (timer), looked at twice a second */
static void raider_minds(World *w, Sim *s, Person *me, Mob *m, fx32 dist)
{
    const Player *p = &me->pl;
    if ((m->age + IDX(s, m)) % 10) return;
    if (dist < FXI(MOB_SIGHT) && me->health && can_see(w, m->b.x, m->b.y + 6600, m->b.z, p->x, p->y + EYE_H, p->z)) m->timer = RAIDER_FORGET;
    else if (m->timer > 10) m->timer = (uint16_t)(m->timer - 10);
    else { m->timer = 0; m->fuse = 0; m->flags &= (uint8_t)~(MF_ANGRY | MF_WALK); m->wait = 20; }
}

/* It walks up, lifts its cleaver (fuse counts RAIDER_SWING down), and strikes. Step back while the arm is up and it misses:
 * then it stumbles (fuse over RAIDER_MISS counts down) and every hit counts twice. Gives whether it moves */
static int raider_fights(World *w, Sim *s, Person *me, Mob *m, uint32_t *ev)
{
    fx32 dy = me->pl.y - m->b.y, h = mob_height(m), hd = len3(me->pl.x - m->b.x, 0, me->pl.z - m->b.z);
    int near = hd < mob_width(m) + PL_HW + 2560 && dy > -FXI(2) && dy < FXI(2) - 1024 + h / 2;
    (void)w;
    if (RAIDER_OPEN(m)) { if (--m->fuse == RAIDER_MISS) m->fuse = 0; return 0; }
    if (m->fuse) {
        if (--m->fuse) return 0;
        if (near) {
            *ev |= sim_hurt(s, me, melee_dmg(m), HURT_MOB + MOB_PIGMAN);
            me->pl.vx += fx_sin(m->b.yaw) * 2 / 5; me->pl.vz += fx_cos(m->b.yaw) * 2 / 5;
            if (me->pl.on_ground) me->pl.vy = 1400;
            m->cool = 20;
            wolves_go_for(s, m);
        } else {
            m->fuse = RAIDER_MISS + RAIDER_DAZED;
            sim_sound_at(s, SND_BOW, m->b.x, m->b.y + FXI(1), m->b.z, 1);   /* it cuts the air */
        }
        return 0;
    }
    if (near && !m->cool) {
        m->fuse = RAIDER_SWING;
        sim_sound_at(s, SND_MOB_IDLE, m->b.x, m->b.y + FXI(1), m->b.z, MOB_PIGMAN);
        return 0;
    }
    return 1;
}

/* 2.0: a spider nobody has hit keeps out of your way: come within 2 blocks and it scuttles off, round or up what it can
 * climb. With nowhere left to go it turns to face you and hisses, and a second later nips once (SPIDER_NIP, never the
 * last of your health); then it lets you be until you've been 4 blocks away for half a minute. Returns 2 it runs, 1 it's cornered, 0 neither.
 * fuse: ticks cornered; timer: how long it still lets you be */
#define SPIDER_HISS 20
static int spider_way(const World *w, const Mob *m, uint16_t yaw)
{
    fx32 far = mob_width(m) + 1024, x = m->b.x + fx_mul(fx_sin(yaw), far), y = m->b.y + 256, z = m->b.z + fx_mul(fx_cos(yaw), far);
    int k;
    if (!solid_at(w, x, y, z)) {                        /* open: but not off a height, nor into water or lava */
        for (k = 0; k <= 3; k++) {
            if (BLOCKS[world_get(w, fx_floor(x), fx_floor(y) - k, fx_floor(z))].liquid) return 0;
            if (k && solid_at(w, x, y - FXI(k), z)) return 1;
        }
        return 0;
    }
    for (k = 1; k <= 3; k++) {                          /* a wall it can get up and over */
        if (solid_at(w, m->b.x, y + FXI(k), m->b.z)) return 0;
        if (!solid_at(w, x, y + FXI(k), z)) return 1;
    }
    return 0;
}
static int spider_shies(const World *w, Sim *s, Person *me, Mob *m, fx32 dx, fx32 dy, fx32 dz, uint32_t *ev)
{
    static const int16_t TURN[5] = { 0, 8192, -8192, 16384, -16384 };
    fx32 hd = len3(dx, 0, dz);
    uint16_t away;
    int k;
    if (m->timer) { if (hd > FXI(4)) m->timer--; return 0; }
    if ((m->flags & MF_ANGRY) || s->creative || !me->health || hd >= FXI(2) || dy > FXI(2) || dy < -FXI(2)) { m->fuse = 0; return 0; }
    away = yaw_toward(-dx, -dz);
    for (k = 0; k < 5; k++) if (spider_way(w, m, (uint16_t)(away + TURN[k]))) {
        m->b.yaw = (uint16_t)(away + TURN[k]);
        m->fuse = 0;
        m->flags = (uint8_t)((m->flags | MF_WALK) & ~MF_PANIC);
        m->wait = 15;                                   /* and a little further once you're out of the way */
        return 2;
    }
    m->b.yaw = yaw_toward(dx, dz);
    if (!m->fuse++) sim_sound_at(s, SND_MOB_IDLE, m->b.x, m->b.y, m->b.z, MOB_SPIDER);
    if (m->fuse > SPIDER_HISS) {
        m->fuse = 0;
        m->timer = 600;
        if (me->health > SPIDER_NIP) *ev |= sim_hurt(s, me, SPIDER_NIP, HURT_MOB + MOB_SPIDER);
    }
    return 1;
}

static uint32_t mob_tick(World *w, Sim *s, Mob *m)
{
    const MobInfo *t = &MOBS[m->kind];
    Person *me = sim_nearest(s, m->b.x, m->b.y, m->b.z);   /* 2.0.1: the one it minds: whoever is nearest */
    const Player *p = &me->pl;
    const int ridden = sim_rider(s, IDX(s, m) + 1) != NULL;
    TickInput in;
    fx32 dx = p->x - m->b.x, dy = p->y - m->b.y, dz = p->z - m->b.z, dist, speed = t->speed, hw = mob_width(m), h = mob_height(m);
    int32_t bx = fx_floor(m->b.x), bz = fx_floor(m->b.z);
    int target, walk, shy = 0, keep = (m->flags & MF_TAMED) || (m->extra & MX_SADDLE) || ridden || IS_VEHICLE(m->kind), was_ground;
    fx32 vy0, y0;
    Mob *mount = m->ride ? &s->mob[m->ride - 1] : NULL, *foe = m->foe ? &s->mob[m->foe - 1] : NULL;
    uint32_t ev = 0;

    if (m->kind == MOB_CREEPER) { mob_free(s, m); return 0; }   /* 1.8.3: gone, with nothing left behind; its number is never used again */
    /* far away: monsters go at once; 1.8.1: animals, vehicles and tame ones wait where they were (none ridden) */
    if (!ridden && m->kind != MOB_SLIME && (keep || group_of(m->kind) == GROUP_ANIMAL) && m->b.y >= FXI(W_Y0(w) - 16)) {
        int64_t hx = bx - fx_floor(p->x), hz = bz - fx_floor(p->z);
        if (hx * hx + hz * hz > (int64_t)PARK_GO * PARK_GO && park_put(w, s, m)) return 0;
        if (hx * hx + hz * hz > (int64_t)PARK_GO * PARK_GO) keep = 1;   /* no room to wait: it stays */
    }
    if (!keep && group_of(m->kind) == GROUP_ANIMAL && m->kind != MOB_SLIME) keep = 1;
    if (!keep) {
        int64_t hx = bx - fx_floor(p->x), hz = bz - fx_floor(p->z), lim = targets_player(m) ? 32 + 16 * LIM(s, land) : 96;   /* 0.8.1: 64 bits, a Nether trip is far */
        if (hx * hx + hz * hz > lim * lim || m->b.y < FXI(W_Y0(w) - 16)) { mob_free(s, m); return 0; }   /* 1.6.5: the world's own floor, not 0's */
    } else if (m->b.y < FXI(W_Y0(w) - 16)) { mob_free(s, m); return 0; }
    if (!sim_in_area3(s, bx, fx_floor(m->b.y), bz, 3)) return 0;   /* out of the 3 x 3 (1.6.5: or under it): it waits where it is */
    m->age++;
    if (m->hurt) m->hurt--;
    if (m->cool) m->cool--;
    if (m->wait) m->wait--;
    if (IS_VEHICLE(m->kind)) return ride_tick(w, s, m);   /* 0.9: boats and minecarts (ride.c) */
    /* 0.9.1: a creature's own noise now and then (about every 20 seconds; an angry one more often); squid are
     * silent. From the tick and its slot, not the rng, so the game runs the same */
    if (m->kind != MOB_SQUID && m->kind != MOB_VAMPIRE && sim_sound_odds(s, (uint32_t)IDX(s, m) * 0x9E37u + m->kind, (m->flags & MF_ANGRY) ? 160 : 400))
        sim_sound_at(s, SND_MOB_IDLE, m->b.x, m->b.y, m->b.z, m->kind);
    memset(&in, 0, sizeof(in));
    dist = len3(dx, dy, dz);
    if (mount && (!mount->health || mount->kind == MOB_SPIDER)) mount = NULL, m->ride = 0;   /* 0.7.3: a jockey from an older world gets off */
    if (foe && !foe->health) foe = NULL, m->foe = 0;

    if (m->kind == MOB_PIGMAN && (m->flags & MF_ANGRY)) raider_minds(w, s, me, m, dist);   /* 1.9.8 */
    target = targets_player(m) && !s->creative && me->health && dist < FXI(MOB_SIGHT);
    if (m->kind == MOB_SPIDER) shy = spider_shies(w, s, me, m, dx, dy, dz, &ev);   /* 2.0 */
    if (!target && m->kind == MOB_GHAST) m->timer = 0;  /* 1.9.8: a wail, or a blow, with nobody there comes to nothing */
    if (!target && m->kind == MOB_PIGMAN) m->fuse = 0;

    if (m->kind == MOB_CHICKEN && m->timer && !--m->timer) {   /* a chicken lays an egg now and then */
        sim_drop_item(s, m->b.x, m->b.y + 1024, m->b.z, I_EGG, 1);
        m->timer = (uint16_t)(6000 + sim_rand(s) % 6000);
    }

    if (m->kind == MOB_WOLF && (m->flags & MF_TAMED)) {  /* a tame wolf: sits, fights for the player, or follows */
        target = 0;
        if (m->flags & MF_SIT) m->flags &= (uint8_t)~MF_WALK;
        else if (foe && len3(foe->b.x - m->b.x, 0, foe->b.z - m->b.z) < FXI(16)) {
            fx32 fd = len3(foe->b.x - m->b.x, foe->b.y - m->b.y, foe->b.z - m->b.z);
            m->b.yaw = steer(w, s, m, foe->b.x, foe->b.y, foe->b.z);
            in.fwd = 1;
            if (fd < hw + mob_width(foe) + 2048 && !m->cool) {
                mob_damage(s, foe, WOLF_HURT, fx_sin(m->b.yaw) * 2 / 5, fx_cos(m->b.yaw) * 2 / 5, NULL);
                m->cool = 20;
                if (!foe->health) m->foe = 0;
            }
        } else {
            m->foe = 0;
            if (len3(dx, 0, dz) > FXI(12) && me->pl.on_ground && wolf_catch_up(w, me, m)) {   /* left behind: it catches up at once */
                m->b.vx = m->b.vy = m->b.vz = 0;                    /* 1.1: only onto safe ground; else it walks on */
                m->extra &= (uint8_t)~MX_PATH;
            } else if (len3(dx, 0, dz) > FXI(3)) { m->b.yaw = steer(w, s, m, p->x, p->y, p->z); in.fwd = 1; }
        }
        if (in.fwd) speed = speed * 3 / 2;
    } else if (target) {
        m->b.yaw = steer(w, s, m, p->x, p->y, p->z);
        in.fwd = 1;
        if (m->kind == MOB_VAMPIRE) {                   /* 1.8.3: it won't step into light of 8 or more: a torch holds it back */
            if (torch_ahead(w, m)) in.fwd = 0;
        }
        if (m->kind == MOB_SKELETON && dist < FXI(6) && m->cool) in.fwd = 0;
        if (m->kind == MOB_PIGMAN) in.fwd = raider_fights(w, s, me, m, &ev);   /* 1.9.8 */
        else if (melee_dmg(m) && !m->cool) {            /* within arm's reach: a hit */
            fx32 hd = len3(dx, 0, dz);
            if (hd < hw + PL_HW + 2048 && dy > -FXI(2) && dy < FXI(2) - 1024 + h / 2) {
                ev |= sim_hurt(s, me, melee_dmg(m), HURT_MOB + m->kind);
                if (m->kind == MOB_ZOMBIE && MONSTER_KIND(m) == MK_DESERT && !s->creative) me->fx_hunger = 600;   /* 1.8.3: 30 seconds hungry */
                me->pl.vx += fx_sin(m->b.yaw) * 2 / 5; me->pl.vz += fx_cos(m->b.yaw) * 2 / 5;
                if (me->pl.on_ground) me->pl.vy = 1400;
                m->cool = 20;
                wolves_go_for(s, m);
            }
        }
        if (m->kind == MOB_GHAST) in.fwd = ghost_haunts(w, s, me, m, &ev);   /* 1.9.8 */
        if (m->kind == MOB_SKELETON && !m->cool && dist < FXI(15) &&
            can_see(w, m->b.x, m->b.y + 6600, m->b.z, p->x, p->y + EYE_H, p->z)) {
            fx32 ax = dx, az = dz, ay = dy + FXI(1) - 6000, hd = len3(dx, 0, dz), l;
            ay += hd / 5;                                   /* aim a little high: the arrow drops */
            l = len3(ax, ay, az);
            if (l > 0) {
                Arrow *ar = arrow_new(s, m->b.x, m->b.y + 6000, m->b.z,
                                      (fx32)((int64_t)ax * 6554 / l), (fx32)((int64_t)ay * 6554 / l), (fx32)((int64_t)az * 6554 / l), ARROW_SKELETON);
                if (ar) ar->pad = (uint8_t)(MONSTER_KIND(m) == MK_DESERT ? ARROW_KIND_DESERT : MONSTER_KIND(m) == MK_SNOW ? ARROW_KIND_SNOW : 0);   /* 1.8.3 */
            }
            m->cool = (uint8_t)(40 + sim_rand(s) % 20);
            sim_sound_at(s, SND_BOW, m->b.x, m->b.y, m->b.z, 0);   /* 0.9.1 */
        }
        m->flags |= MF_WALK;
    } else if (shy) in.fwd = shy > 1;
    else {
        if (!m->wait) {                                 /* wander: walk a while, stand a while */
            m->flags &= (uint8_t)~MF_PANIC;
            if (sim_rand(s) % 3) { m->flags |= MF_WALK; m->b.yaw = (uint16_t)sim_rand(s); m->wait = (uint16_t)(40 + sim_rand(s) % 80); }
            else { m->flags &= (uint8_t)~MF_WALK; m->wait = (uint16_t)(40 + sim_rand(s) % 60); }
            if (m->kind == MOB_SQUID) m->fuse = (uint8_t)(sim_rand(s) % 3);   /* a squid's way up or down: 0 sink, 1 rise, 2 drift */
        }
        if (m->flags & MF_WALK) {
            fx32 fx = m->b.x + fx_sin(m->b.yaw), fz = m->b.z + fx_cos(m->b.yaw);
            if (m->kind != MOB_SQUID && !(m->flags & MF_PANIC) && m->b.on_ground && !solid_at(w, fx, m->b.y - FX_ONE, fz) && !solid_at(w, fx, m->b.y - FXI(2), fz)
                && !BLOCKS[world_get(w, fx_floor(fx), fx_floor(m->b.y - FX_ONE), fx_floor(fz))].liquid) {
                m->flags &= (uint8_t)~MF_WALK;          /* a drop ahead: stop and think again */
                m->wait = 10;
            } else if (m->kind == MOB_VAMPIRE && torch_ahead(w, m)) {
                m->flags &= (uint8_t)~MF_WALK;          /* 2.1: torchlight ahead, the same. It kept out only while it was after you */
                m->wait = 10;
            } else in.fwd = 1;
        }
        if (m->flags & MF_PANIC) speed *= 2;
    }

    if (m->kind == MOB_FROST && frost_fight(w, s, m)) in.fwd = 0;   /* 1.8.4: it stands and throws */
    if (mount) {                                        /* a spider jockey's rider goes where its spider goes */
        m->b.x = mount->b.x; m->b.y = mount->b.y + mob_height(mount) - 1024; m->b.z = mount->b.z;
        m->b.vx = m->b.vy = m->b.vz = 0;
        m->b.on_ground = 1; m->b.in_water = mount->b.in_water;
    } else if (m->kind == MOB_SLIME) {                  /* slimes hop: a jump forward, then a rest */
        if (m->b.on_ground && !m->wait) {
            if (!target) m->b.yaw = (uint16_t)(m->b.yaw + (int)(sim_rand(s) % 16384) - 8192);
            in.jump = 1;
            m->flags |= MF_WALK;
            m->wait = (uint16_t)((target ? 10 : 20) + sim_rand(s) % 20);
        }
        in.fwd = !m->b.on_ground || in.jump;
        was_ground = m->b.on_ground; vy0 = m->b.vy; y0 = m->b.y;
        body_move(w, &m->b, &in, hw, h, speed);
        mob_landed(w, s, m, was_ground, vy0);
        rules_mob_tick(s, m, w, y0, 0);                 /* 0.9.7: slimes drown, but take no falls (Beta) */
        if (!m->health) return ev;
    } else if (m->kind == MOB_GHAST) {                  /* floats: drifts up or down now and then; 1.9.8: comes down to just over the ground you stand on, so a sword reaches it */
        int32_t gy = fx_floor(m->b.y);
        m->b.flying = 1;
        if (target) m->fuse = (uint8_t)(dy > 0 ? 1 : dy < -FXI(1) ? 0 : 2);
        else if (!m->wait) m->fuse = (uint8_t)(sim_rand(s) % 3);
        in.jump = m->fuse == 1 && m->age % 4 == 0 && gy < W_Y1(w) - 12;
        in.down = m->fuse == 0 && m->age % 4 == 0 && !solid_at(w, m->b.x, m->b.y - FXI(1), m->b.z);
        body_move(w, &m->b, &in, hw, h, speed);
    } else if (m->kind == MOB_BAT) {                    /* 1.8.4: flits about: a new way every second or two, never landing */
        m->b.flying = 1;
        if (!m->wait) {
            m->b.yaw = (uint16_t)sim_rand(s);
            m->fuse = (uint8_t)(sim_rand(s) % 3);       /* 0 down, 1 up, 2 level */
            m->wait = (uint16_t)(10 + sim_rand(s) % 30);
        }
        in.fwd = 1;
        in.jump = m->fuse == 1 && fx_floor(m->b.y) < W_Y1(w) - 4;
        in.down = m->fuse == 0 && !solid_at(w, m->b.x, m->b.y - FX_ONE, m->b.z);
        body_move(w, &m->b, &in, hw, h, speed);
        if (m->b.vx == 0 && m->b.vz == 0) m->wait = 0;  /* into a wall: turn */
        if (sky_dark(s->time) == 0 && (world_light(w, bx, fx_floor(m->b.y), bz) >> 4) >= 13) { mob_free(s, m); return ev; }   /* morning: gone back in */
    } else if (m->kind == MOB_SQUID) {
        int water_above = BLOCKS[world_get(w, bx, fx_floor(m->b.y + h + 1024), bz)].liquid == LIQ_WATER;
        in.jump = m->b.in_water == LIQ_WATER && water_above && (m->fuse == 1 || (m->fuse == 2 && m->age % 3 == 0));
        if (m->b.in_water != LIQ_WATER) in.fwd = 0;
        body_move(w, &m->b, &in, hw, h, speed);
        if (m->b.in_water != LIQ_WATER && m->age % 20 == 0) { m->hurt = 0; mob_damage(s, m, 5, 0, 0, NULL); if (!m->health) return ev; }
    } else {
        walk = in.fwd;
        if (walk) {                                     /* a block in the way: jump it, or climb it (spiders) */
            fx32 ahead = hw + 1024;
            fx32 fx = m->b.x + fx_mul(fx_sin(m->b.yaw), ahead), fz = m->b.z + fx_mul(fx_cos(m->b.yaw), ahead);
            if (solid_at(w, fx, m->b.y + 256, fz)) {
                int32_t dxb = fx_floor(fx), dyb = fx_floor(m->b.y + 256), dzb = fx_floor(fz);
                if (m->kind == MOB_ZOMBIE && target && sim_difficulty(s) == DIFF_HARD && s->rules[RULE_GRIEF]
                    && IS_WOOD_DOOR(state_base(world_get(w, dxb, dyb, dzb)))) {   /* 1.8.3: on Hard, a zombie breaks a wooden door */
                    if (++m->fuse >= 120) {
                        m->fuse = 0;
                        sim_set_block(w, s, dxb, dyb, dzb, B_AIR);
                        sim_sound_at(s, SND_BREAK, fx, m->b.y, fz, MAT_WOOD);
                    }
                }
                if (m->kind == MOB_SPIDER) { m->b.vy = 700; s->mob_fall[IDX(s, m)] = 0; }   /* 0.9.7: climbing breaks a fall */
                else if (!solid_at(w, fx, m->b.y + FXI(1) + 256, fz)) in.jump = 1;
            }
        }
        if (m->b.in_water) in.jump = 1;                 /* stay at the top */
        was_ground = m->b.on_ground; vy0 = m->b.vy; y0 = m->b.y;
        body_move(w, &m->b, &in, hw, h, speed);
        mob_landed(w, s, m, was_ground, vy0);
        rules_mob_tick(s, m, w, y0, m->kind != MOB_CHICKEN);   /* 0.9.7: falls (not chickens: they flap) and drowning */
        if (!m->health) return ev;
        if (m->kind == MOB_FROST) { frost_after(w, s, m); if (!m->health) return ev; }   /* 1.8.4 */
        if (m->kind == MOB_SHEEP && (m->flags & MF_SHEARED) && m->b.on_ground && !(m->extra & MX_PATH)
            && sim_mix(0x6EA70000u ^ s->ticks, (uint32_t)IDX(s, m)) % 1000 == 0) {   /* 0.8.1: a shorn sheep grazes */
            int32_t gx = fx_floor(m->b.x), gy = fx_floor(m->b.y) - 1, gz = fx_floor(m->b.z);
            if (world_get(w, gx, gy, gz) == B_GRASS && sim_set_block(w, s, gx, gy, gz, B_DIRT)) m->flags &= (uint8_t)~MF_SHEARED;
        }
        if (m->kind == MOB_STAG && (m->flags & MF_SHEARED) && m->b.on_ground && !(m->extra & MX_PATH)
            && sim_mix(0x57A60000u ^ s->ticks, (uint32_t)IDX(s, m)) % 1000 == 0) {   /* 1.7.6: it grazes, and its moss grows back */
            bid_t g = world_get(w, fx_floor(m->b.x), fx_floor(m->b.y) - 1, fx_floor(m->b.z));
            if (g == B_MYCELIUM || g == B_GRASS) m->flags &= (uint8_t)~MF_SHEARED;   /* the ground is left as it was */
        }
    }
    if (m->kind == MOB_SLIME && target && !m->cool) {    /* a slime hurts by touching */
        fx32 hd = len3(dx, 0, dz);
        if (hd < hw + PL_HW + 1024 && dy > -h && dy < h) {
            int d = melee_dmg(m);
            if (d) ev |= sim_hurt(s, me, d, HURT_MOB + MOB_SLIME);
            m->cool = 20;
        }
    }

    /* sunlight burns zombies and skeletons; lava burns everything */
    if (m->age % 20 == 0) {
        m->flags &= (uint8_t)~MF_BURNING;
        if ((m->kind == MOB_SKELETON || m->kind == MOB_VAMPIRE || (m->kind == MOB_ZOMBIE && MONSTER_KIND(m) != MK_DESERT))   /* 1.8.3 */
            && sky_dark(s->time) == 0 && !m->b.in_water &&
            open_sky(w, fx_floor(m->b.x), fx_floor(m->b.y + h), fx_floor(m->b.z))
            && sim_bed_time(s) == 0 && sim_rain_at(w, s, fx_floor(m->b.x), fx_floor(m->b.y + h), fx_floor(m->b.z)) != 1) {   /* 0.9: rain puts it out; a thunderstorm is too dark */
            m->flags |= MF_BURNING;
            m->hurt = 0;
            mob_damage(s, m, 10, 0, 0, NULL);
            if (!m->health) return ev;
        }
    }
    if (m->b.in_water == LIQ_LAVA && m->age % 10 == 0 && m->kind != MOB_GHAST && m->kind != MOB_PIGMAN) { m->hurt = 0; mob_damage(s, m, LAVA_HURT, 0, 0, NULL); }
    if (m->health) mob_fire(w, s, m);                   /* 0.9 */
    return ev;
}

/* ---- spawning ---- */
static int group_of(int kind) { return kind == MOB_SQUID || kind == MOB_BAT ? GROUP_WATER : MOBS[kind].hostile || kind == MOB_PIGMAN ? GROUP_MONSTER : GROUP_ANIMAL; }   /* 1.8.4: bats are let go as squid are */

/* 2.1: close to you: the living land a DSi has, or as far on a bigger machine, so nights there are as hard up close */
static int near_land(const Sim *s, int32_t x, int32_t z)
{
    if (LIM(s, land) > 1) return close_by(s, x, z, FAR_OFF);
    int32_t dx = floor_shift(x, 4) - s->area_cx, dz = floor_shift(z, 4) - s->area_cz;
    return dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1;
}
/* 2.1: up in the open air, or not far under it: it is a night out, not a walk in a cave */
static int in_the_open(const World *w, const Person *me)
{
    int32_t x = fx_floor(me->pl.x), y = fx_floor(me->pl.y), z = fx_floor(me->pl.z);
    return (world_light(w, x, y + 1, z) >> 4) > 0 || open_sky(w, x, y + 1, z);
}

/* near: the three groups where you are; far: the same further out; up: the near monsters standing under the sky.
 * 2.1: a monster left behind, out of the living land, no longer takes the place of one that could come */
static void count_mobs(const World *w, const Sim *s, int n[3], int far[3], int *up)
{
    int i;
    n[0] = n[1] = n[2] = far[0] = far[1] = far[2] = *up = 0;
    for (i = 0; i < MOB_MAX; i++) {
        const Mob *m = &s->mob[i];
        if (!m->health || IS_VEHICLE(m->kind) || m->kind == MOB_BAT) continue;   /* 1.8.4: bats keep their own count */
        {
            int32_t x = fx_floor(m->b.x), z = fx_floor(m->b.z);
            int g = group_of(m->kind);
            if (g == GROUP_MONSTER && !sim_in_area(s, x, z, 0)) continue;
            if (!near_land(s, x, z)) { if (LIM(s, far_groups)) far[g]++; else n[g]++; continue; }
            n[g]++;
            *up += g == GROUP_MONSTER && open_sky(w, x, fx_floor(m->b.y) + 1, z);
        }
    }
}

static int free_cell(const World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t a = world_get(w, x, y, z), b = world_get(w, x, y + 1, z), g = world_get(w, x, y - 1, z);
    return !BLOCKS[a].solid && !BLOCKS[a].liquid && !BLOCKS[b].solid && !BLOCKS[b].liquid && BLOCKS[g].solid && BLOCKS[g].opaque;
}

/* about one 16 x 16 column in ten has slimes deep down, whatever the light */
static int slime_column(uint64_t seed, int32_t cx, int32_t cz)
{
    uint32_t h = (uint32_t)seed ^ (uint32_t)(seed >> 32) ^ ((uint32_t)cx * 0x4C1906u) ^ ((uint32_t)cz * 0x5AC0DBu) ^ 0x3AD8025Fu;
    h *= 2654435761u; h ^= h >> 15; h *= 0x85EBCA6Bu; h ^= h >> 13;
    return h % 10 == 0;
}

/* 0.7: the Ashlands have Ghosts in their open caverns and Raiders on their floors, whatever the light */
static void nether_spawn(World *w, Sim *s, int32_t x, int32_t z)
{
    int32_t y = 32 + (int32_t)(sim_rand(s) % 72), i, j, k, ghosts = 0;
    for (i = 0; i < MOB_MAX; i++) if (s->mob[i].health && s->mob[i].kind == MOB_GHAST && near_land(s, fx_floor(s->mob[i].b.x), fx_floor(s->mob[i].b.z)) == near_land(s, x, z)) ghosts++;
    if (ghosts < GHASTS_MAX * (near_land(s, x, z) ? 1 : LIM(s, far_groups)) && sim_rand(s) % 4 == 0) {   /* a Ghost wants open air round it: 5 x 5 x 5 */
        for (j = 0; j < 5; j++) for (k = -2; k <= 2; k++) for (i = -2; i <= 2; i++)
            if (world_get(w, x + i, y + j, z + k) != B_AIR) return;
        mob_new(s, MOB_GHAST, x, y, z);
        return;
    }
    while (y > 2 && !BLOCKS[world_get(w, x, y - 1, z)].solid) { if (BLOCKS[world_get(w, x, y - 1, z)].liquid) return; y--; }
    if (free_cell(w, x, y, z)) mob_new(s, MOB_PIGMAN, x, y, z);
}

/* 0.8.1: a new sheep's wool, at Beta's odds: black 5 in 100, gray 5, light gray 5, brown 3, pink 1 in 500 of
 * the rest, else white. From a hash of the tick and the place, so the run's random numbers are not touched */
int mob_sheep_colour(const Sim *s, int32_t x, int32_t z)
{
    uint32_t h = sim_mix(sim_mix(0x5EE90000u ^ s->ticks, (uint32_t)x), (uint32_t)z), r = h % 100;
    if (r < 5) return 15;
    if (r < 10) return 7;
    if (r < 15) return 8;
    if (r < 18) return 12;
    return (h / 100) % 500 == 0 ? 6 : 0;
}

/* 1.7.6: in new lands the animals fit where they live: no pigs on snow or peaks, more sheep in hills and meadows, more
 * chickens in jungles; a wolf's coat by its land */
#define BASE_LAND(b) (land_of(b)->base)
static int land_animal(int b, int kind, uint32_t r)
{
    int snowy = (land_of(b)->flags & LF_SNOWY) || b == LAND_STONY_PEAKS;
    if (b == LAND_MEADOW || b == LAND_WINDSWEPT_HILLS || b == LAND_GRAVELLY_HILLS || b == LAND_WINDSWEPT_FOREST || b == LAND_SNOWY_SLOPES
        || b == LAND_GROVE) { if (r % 2 == 0) kind = MOB_SHEEP; }
    else if (BASE_LAND(b) == BIOME_RAINFOREST) { if (r % 2 == 0) kind = MOB_CHICKEN; }
    if (snowy && kind == MOB_PIG) kind = MOB_SHEEP;
    return kind;
}
static int wolf_coat_of(int b)
{
    if (land_of(b)->flags & LF_SNOWY) return b == LAND_OLD_PINE || b == LAND_OLD_SPRUCE ? 2 : 1;
    if (b == LAND_OLD_PINE || b == LAND_OLD_SPRUCE || b == LAND_GIANT_TAIGA) return 2;
    if (BASE_LAND(b) == BIOME_SAVANNA) return 4;
    if (BASE_LAND(b) == BIOME_FOREST || BASE_LAND(b) == BIOME_SEASONAL_FOREST || BASE_LAND(b) == BIOME_TAIGA) return 3;
    return 0;
}

int land_animal_test(int b, int kind, uint32_t r) { return land_animal(b, kind, r); }   /* for the tests */
int wolf_coat_test(int b) { return wolf_coat_of(b); }

/* ---- 1.8.4: the Frost Construct: two snow blocks and a pumpkin. It throws snowballs at the monsters it sees (they only
 * push), leaves thin snow where it walks, and melts in hot land */
static int hot_land(const World *w, int32_t x, int32_t z)
{
    int b;
    if (IN_NETHER(x)) return 1;
    b = gen_biome_at(w->seed, w->gen, x, z);
    return BASE_LAND(b) == BIOME_DESERT || BASE_LAND(b) == BIOME_SAVANNA || b == LAND_BADLANDS || b == LAND_WOODED_BADLANDS
        || b == LAND_ERODED_BADLANDS;
}

int mob_frost_build(World *w, Sim *s, Person *me, int32_t x, int32_t y, int32_t z)
{
    Mob *m;
    if (world_get(w, x, y - 1, z) != B_SNOW || world_get(w, x, y - 2, z) != B_SNOW) return 0;
    sim_set_block(w, s, x, y, z, B_AIR); sim_set_block(w, s, x, y - 1, z, B_AIR); sim_set_block(w, s, x, y - 2, z, B_AIR);
    if (!(m = mob_new(s, MOB_FROST, x, y - 2, z))) return 0;
    m->b.yaw = yaw_toward(me->pl.x - m->b.x, me->pl.z - m->b.z);
    me->say = SAY_FROST;
    return 1;
}

/* the nearest monster in sight within 10 blocks: face it and throw. 1 while it has one */
static int frost_fight(World *w, Sim *s, Mob *m)
{
    int i, best = -1;
    fx32 bd = FXI(10);
    for (i = 0; i < MOB_MAX; i++) {
        const Mob *o = &s->mob[i];
        fx32 d;
        if (!o->health || !rules_monster(o->kind)) continue;
        d = len3(o->b.x - m->b.x, o->b.y - m->b.y, o->b.z - m->b.z);
        if (d < bd && can_see(w, m->b.x, m->b.y + FXI(1), m->b.z, o->b.x, o->b.y + FXI(1), o->b.z)) { bd = d; best = i; }
    }
    if (best < 0) return 0;
    {
        const Mob *o = &s->mob[best];
        fx32 ax = o->b.x - m->b.x, az = o->b.z - m->b.z, ay = o->b.y + FXI(1) - (m->b.y + 6600) + len3(ax, 0, az) / 6, l = len3(ax, ay, az);
        m->b.yaw = yaw_toward(ax, az);
        if (!m->cool && l > 0) {
            Arrow *a = arrow_new(s, m->b.x, m->b.y + 6600, m->b.z, (fx32)((int64_t)ax * 6144 / l), (fx32)((int64_t)ay * 6144 / l),
                                 (fx32)((int64_t)az * 6144 / l), ARROW_SNOWBALL);
            if (a) a->pad = ARROW_FROST;
            m->cool = 20;
            sim_sound_at(s, SND_BOW, m->b.x, m->b.y, m->b.z, 0);
        }
    }
    return 1;
}

static void frost_after(World *w, Sim *s, Mob *m)
{
    int32_t x = fx_floor(m->b.x), y = fx_floor(m->b.y), z = fx_floor(m->b.z);
    bid_t g = world_get(w, x, y - 1, z);
    int hot;
    if (m->age % 20 == 0) m->timer = (uint16_t)hot_land(w, x, z);   /* the land looked up once a second (timer: 1 hot) */
    hot = m->timer == 1;
    if (m->age % 20 == 0 && hot) { m->hurt = 0; mob_damage(s, m, 5, 0, 0, NULL); return; }   /* it melts */
    if (!hot && m->b.on_ground && world_get(w, x, y, z) == B_AIR && BLOCKS[g].solid && BLOCKS[g].opaque && BLOCKS[g].shape == SHAPE_CUBE
        && g != B_ICE && g != B_PACKED_ICE)
        sim_set_block(w, s, x, y, z, B_SNOW_LAYER);   /* its trail */
}

/* 1.8.4: at dusk bats come out of the caves: two or three from a cave the daylight just reaches, 8 to 32 blocks off */
#define BATS_MAX 6
static void bats_try(World *w, Sim *s)
{
    const Person *me = HOST(s);
    int32_t px = fx_floor(me->pl.x), pz = fx_floor(me->pl.z), x, z, y, top;
    int32_t t = (int32_t)(s->time % DAY_TICKS);
    int i, n = 0, k;
    if (t < 12000 || t >= 14400 || IN_NETHER(px)) return;   /* dusk, and a little after */
    for (i = 0; i < MOB_MAX; i++) n += s->mob[i].health && s->mob[i].kind == MOB_BAT;
    if (n >= BATS_MAX) return;
    x = px - 32 + (int32_t)(sim_rand(s) % 64);
    z = pz - 32 + (int32_t)(sim_rand(s) % 64);
    if (!sim_in_area(s, x, z, 3) || close_by(s, x, z, 8) || in_view(s, x, z)) return;
    for (top = W_Y1(w) - 2; top > W_Y0(w) + 1; top--) if (BLOCKS[world_get(w, x, top, z)].solid) break;
    for (y = top - 2; y > top - 24 && y > W_Y0(w) + 1; y--) {   /* down through the ground: a cave lit a little from outside */
        int sky = world_light(w, x, y, z) >> 4;
        if (world_get(w, x, y, z) != B_AIR || world_get(w, x, y + 1, z) != B_AIR || sky < 1 || sky > 11) continue;
        if (y + 1 < s->area_y0) return;
        k = 2 + (int)(sim_rand(s) % 2);
        for (i = 0; i < k && n < BATS_MAX; i++, n++) mob_new(s, MOB_BAT, x, y, z);
        return;
    }
}

/* 1.8.4: a spot within 60 degrees of where the player looks: nothing appears there */
static int in_view(const Sim *s, int32_t x, int32_t z)
{
    int i;
    for (i = 0; i < s->people; i++) {
        const Player *p = &s->who[i].pl;
        int64_t dx = x - fx_floor(p->x), dz = z - fx_floor(p->z), d2 = dx * dx + dz * dz;
        int64_t dot = (int64_t)fx_sin(p->yaw) * dx + (int64_t)fx_cos(p->yaw) * dz;
        if (d2 > 1 << 20 || d2 >= (int64_t)FAR_SIGHT(s) * FAR_SIGHT(s)) continue;   /* in another realm, or 2.1: too far off to be seen arriving */
        if (dot > 0 && dot * dot * 4 > (int64_t)FX_ONE * FX_ONE * d2) return 1;
    }
    return 0;
}

/* where: NEAR_ANY as ever, NEAR_UP on the ground under the sky, FAR_ANY and FAR_UP out past the near land (a PC's) */
enum { NEAR_ANY, NEAR_UP, FAR_ANY, FAR_UP };
static void spawn_try(World *w, Sim *s, int group, int where)
{
    const int32_t wide = (where >= FAR_ANY ? LIM(s, land) + 1 : 2) * 16;   /* 2.1: as far as its living land can reach */
    const Person *me = HOST(s);                         /* a spot in the living land, round who[0] */
    int32_t px = fx_floor(me->pl.x), pz = fx_floor(me->pl.z), x, y, z, top, lo;
    int kind;
    Mob *m;
    if (group == GROUP_ANIMAL) {                        /* 1.8.1: old land fills up again slowly, 24 or more away, unseen */
        fx32 fx = fx_sin(me->pl.yaw), fz = fx_cos(me->pl.yaw);
        x = px - wide + (int32_t)(sim_rand(s) % (uint32_t)(2 * wide));
        z = pz - wide + (int32_t)(sim_rand(s) % (uint32_t)(2 * wide));
        if (!sim_in_area(s, x, z, 3) || close_by(s, x, z, 24) || (where >= FAR_ANY && near_land(s, x, z))) return;
        if (where < FAR_ANY && (int64_t)fx * (x - px) + (int64_t)fz * (z - pz) > 0) return;   /* only behind the player */
    } else {
        int32_t r = where == NEAR_ANY ? 24 : wide;
        x = px - r + (int32_t)(sim_rand(s) % (uint32_t)(2 * r));
        z = pz - r + (int32_t)(sim_rand(s) % (uint32_t)(2 * r));
        if (!sim_in_area(s, x, z, 3) || close_by(s, x, z, where == NEAR_UP ? NIGHT_NEAR : where >= FAR_ANY && group == GROUP_MONSTER ? FAR_OFF : 10) || (where >= FAR_ANY && near_land(s, x, z))) return;
        if (group == GROUP_MONSTER && in_view(s, x, z)) return;   /* 1.8.4: never where the player is looking */
    }
    if (IN_NETHER(x)) { if (group == GROUP_MONSTER) nether_spawn(w, s, x, z); return; }
    for (top = W_Y1(w) - 2; top > W_Y0(w); top--) {           /* the ground under the open sky */
        bid_t b = world_get(w, x, top, z);
        if (BLOCKS[b].solid || BLOCKS[b].liquid) break;
    }
    if (top <= (W_TALL(w) ? W_Y0(w) + 1 : 1) || top + 1 < s->area_y0) return;   /* 1.6.5: the tall world's own floor */
    if (group == GROUP_WATER) {                         /* squid: in open water two blocks deep */
        y = top - 1 - (int32_t)(sim_rand(s) % 3);
        if (BLOCKS[world_get(w, x, top, z)].liquid != LIQ_WATER || BLOCKS[world_get(w, x, y, z)].liquid != LIQ_WATER ||
            BLOCKS[world_get(w, x, y + 1, z)].liquid != LIQ_WATER) return;
        mob_new(s, MOB_SQUID, x, y, z);
        return;
    }
    if (group == GROUP_ANIMAL) {
        int b = gen_biome_at(w->seed, w->gen, x, z);   /* 0.9.5 */
        if (w->gen >= 10 && b == LAND_MUSHROOM_FIELDS) {   /* 1.7.6: the mushroom islands keep only the Stag */
            if (world_get(w, x, top, z) != B_MYCELIUM || !free_cell(w, x, top + 1, z)) return;
            mob_new(s, MOB_STAG, x, top + 1, z);
            return;
        }
        if (world_get(w, x, top, z) != B_GRASS || !free_cell(w, x, top + 1, z)) return;
        kind = (int)(sim_rand(s) % 4);
        if (w->gen >= 10) kind = land_animal(b, kind, sim_rand(s));   /* 1.7.6: animals fit their land */
        if (biome_wolves(b) && sim_rand(s) % 5 == 0) kind = MOB_WOLF;   /* wolves keep to the woods and the snow */
        m = mob_new(s, kind, x, top + 1, z);
        if (m && kind == MOB_SHEEP) m->extra = (uint8_t)(m->extra | mob_sheep_colour(s, x, z) << 4);   /* 0.8.1 */
        if (m && kind == MOB_WOLF && w->gen >= 10) m->extra = (uint8_t)(m->extra | wolf_coat_of(b) << 4);   /* 1.7.6 */
        return;
    }
    if (where == NEAR_UP || where == FAR_UP) {          /* 2.1: on the ground, also the ground under a tree */
        for (y = top; y > top - 32 && y > W_Y0(w) + 1; y--) {
            bid_t b = world_get(w, x, y, z);
            if (BLOCKS[b].liquid) return;
            if (BLOCKS[b].solid && !IS_LEAVES(state_base(b)) && !IS_LOG(state_base(b))) break;
        }
        y++;
        if (y < s->area_y0) return;
    } else {
    lo = W_TALL(w) ? W_Y0(w) + 6 : 2;                   /* 1.6.5: a tall world's deep caves too, over its bedrock */
    if (lo < s->area_y0) lo = s->area_y0;               /* and no lower than the tick works */
    y = lo + (int32_t)(sim_rand(s) % (uint32_t)(top + 18 - lo));   /* from deep caves up to just over the ground */
    if (y > top + 1) y = top + 1;
    while (y > lo && !BLOCKS[world_get(w, x, y - 1, z)].solid && !BLOCKS[world_get(w, x, y - 1, z)].liquid) y--;   /* down to a floor */
    }
    if (!free_cell(w, x, y, z)) return;
    if (w->gen >= 10) {                                 /* 1.7.6 */
        int b = gen_biome_at(w->seed, w->gen, x, z), n = 0, i;
        if (b == LAND_MUSHROOM_FIELDS) return;          /* no monsters on the mushroom islands, above or below */
        if (b == BIOME_SWAMP && y >= top && sky_dark(s->time) >= 4 && sim_rand(s) % 3 == 0) {   /* swamp slimes, dusk to dawn */
            for (i = 0; i < MOB_MAX; i++) n += s->mob[i].health && s->mob[i].kind == MOB_SLIME;
            if (n < 3 && (world_get(w, x, y - 1, z) == B_GRASS || world_get(w, x, y - 1, z) == B_DIRT)) {
                Mob *sl = mob_new(s, MOB_SLIME, x, y, z);
                if (sl) { sl->size = (uint8_t)(1 << (sim_rand(s) % 3)); sl->health = (uint8_t)mob_max_health(sl); }
            }
            return;
        }
        if (dark_spot(w, s, x, y, z) && (BASE_LAND(b) == BIOME_RAINFOREST) && sim_rand(s) % 4 == 0) {   /* the jungle's striped spider */
            Mob *sp = mob_new(s, MOB_SPIDER, x, y, z);
            if (sp) sp->extra |= MX_STRIPED;
            return;
        }
    }
    if (y < 40 && slime_column(w->seed, floor_shift(x, 4), floor_shift(z, 4)) && sim_rand(s) % 3 == 0) {
        mob_new(s, MOB_SLIME, x, y, z);
        return;
    }
    if (!dark_spot(w, s, x, y, z) || home_room_owned(w, x, y, z)) return;   /* 1.8.3: never out of thin air in your own closed room */
    if (open_sky(w, x, y + 2, z) && close_by(s, x, z, NIGHT_NEAR)) return;   /* 1.8.4: in the open, a good way off */
    kind = MOB_ZOMBIE + (int)(sim_rand(s) % 4);
    if (kind == MOB_CREEPER) kind = MOB_VAMPIRE;        /* 1.8.3: the Vampire comes in its place */
    if (kind == MOB_VAMPIRE && sim_difficulty(s) == DIFF_EASY && s->time / DAY_TICKS < 2) kind = MOB_ZOMBIE;   /* Easy: none before the third night */
    m = mob_new(s, kind, x, y, z);                      /* 0.7.3: no spider jockeys; a skeleton can't ride a bee-sized spider */
    if (m && (kind == MOB_ZOMBIE || kind == MOB_SKELETON || kind == MOB_VAMPIRE)) {   /* 1.8.3: dusty in deserts, pale in snow */
        int b = gen_biome_at(w->seed, w->gen, x, z), mk = MK_PLAIN;
        if (BASE_LAND(b) == BIOME_DESERT || b == LAND_BADLANDS || b == LAND_WOODED_BADLANDS || b == LAND_ERODED_BADLANDS) mk = MK_DESERT;
        else if (biome_snowy(b)) mk = MK_SNOW;
        if (kind == MOB_VAMPIRE && sim_difficulty(s) == DIFF_HARD && sim_rand(s) % 20 == 0) mk = MK_ELDER;   /* the rare Elder */
        if (mk == MK_ELDER) m->health = ELDER_HEALTH;
        m->extra = (uint8_t)((m->extra & ~0x30) | mk << 4);
    }
}

static void spawners_tick(World *w, Sim *s)
{
    int32_t pcx = floor_shift(fx_floor(HOST(s)->pl.x), 4), pcz = floor_shift(fx_floor(HOST(s)->pl.z), 4), i, j, land = 1;   /* 2.1: a cage only works within 16 blocks of you */
    if (s->spawner_wait) { s->spawner_wait--; return; }
    if (sim_difficulty(s) == DIFF_PEACEFUL) return;     /* 0.9.7: as in Beta, nothing comes out on Peaceful */
    s->spawner_wait = 20;
    for (j = -land; j <= land; j++) for (i = -land; i <= land; i++) {
        Dungeon d;
        const Player *p;
        fx32 sx, sy, sz;
        int n, near = 0, tries, isle = gen_island(w->seed), most = isle ? 1 : 6;   /* 1.9.9: one at a time in the tutorial */
        if (!gen_dungeon(w->seed, w->gen, pcx + i, pcz + j, &d) || !sim_in_area3(s, d.x, d.y, d.z, 6)) continue;
        if (world_get(w, d.x, d.y, d.z) != B_SPAWNER) continue;
        sx = FXI(d.x) + 2048; sy = FXI(d.y); sz = FXI(d.z) + 2048;
        p = &sim_nearest(s, sx, sy, sz)->pl;
        if (len3(p->x - sx, p->y - sy, p->z - sz) > FXI(16)) continue;
        for (n = 0; n < MOB_MAX; n++) {
            const Mob *m = &s->mob[n];
            if (m->health && m->kind == d.kind && (isle || len3(m->b.x - sx, m->b.y - sy, m->b.z - sz) < FXI(9))) near++;
        }
        for (tries = 0, n = 0; tries < 6 && n < 2 && near + n < most; tries++) {
            int32_t x = d.x - 3 + (int32_t)(sim_rand(s) % 7), z = d.z - 3 + (int32_t)(sim_rand(s) % 7), y = d.y - 1 + (int32_t)(sim_rand(s) % 3);
            Mob *m;
            if (!free_cell(w, x, y, z) || !dark_spot(w, s, x, y, z)) continue;   /* 0.8.3: as in Beta, a torch by it stops it */
            if ((m = mob_new(s, d.kind, x, y, z)) != NULL) { m->flags |= MF_SPAWNER; n++; }
        }
        s->spawner_wait = (uint16_t)(200 + sim_rand(s) % 600);
    }
}

uint32_t mobs_tick(World *w, Sim *s)
{
    uint32_t ev = 0;
    int i, n[3], far[3], up, more = LIM(s, far_groups);
    int peaceful = sim_difficulty(s) == DIFF_PEACEFUL, isle = gen_island(w->seed);   /* 1.9.9: there, only what was put there and the cage's zombie */
    for (i = 0; i < MOB_MAX; i++) {
        if (!s->mob[i].health) continue;
        if (peaceful && rules_monster(s->mob[i].kind)) { mob_free(s, &s->mob[i]); continue; }   /* 0.9.7: Peaceful takes them away */
        ev |= mob_tick(w, s, &s->mob[i]);
    }
    ev |= arrows_tick(w, s);
    if (s->ticks % 20 == 7) {
        int near = 0;
        count_mobs(w, s, n, far, &up);
        for (i = 0; i < MOB_MAX; i++) {                 /* 1.8.1: animals within 48 */
            const Mob *m = &s->mob[i];
            int64_t dx = fx_floor(m->b.x) - fx_floor(HOST(s)->pl.x), dz = fx_floor(m->b.z) - fx_floor(HOST(s)->pl.z);
            near += m->health && !IS_VEHICLE(m->kind) && group_of(m->kind) == GROUP_ANIMAL && dx * dx + dz * dz <= 48 * 48;
        }
        if (!isle && n[GROUP_ANIMAL] < ANIMALS_MAX && near < 4 && sim_sky_dark(s) < 4) spawn_try(w, s, GROUP_ANIMAL, NEAR_ANY);   /* 1.8.1: by day, few about */
        if (!isle && n[GROUP_MONSTER] < MONSTERS_MAX && !peaceful && s->rules[RULE_MONSTERS]) {
            /* 2.1: on a night out NIGHT_KEEP of them are the open land's, which a cave below can't fill, and two more tries a
             * second look there alone. The same number in all */
            int out = sky_dark(s->time) >= 8 && !IN_NETHER(fx_floor(HOST(s)->pl.x)) && in_the_open(w, HOST(s));
            if (!out || n[GROUP_MONSTER] - up < MONSTERS_MAX - NIGHT_KEEP) { spawn_try(w, s, GROUP_MONSTER, NEAR_ANY); spawn_try(w, s, GROUP_MONSTER, NEAR_ANY); }
            if (out) { spawn_try(w, s, GROUP_MONSTER, NEAR_UP); spawn_try(w, s, GROUP_MONSTER, NEAR_UP); }
        }
        for (i = 0; i < 2 * more && !isle; i++) {       /* 2.1: and the far land a PC keeps alive */
            if (far[GROUP_MONSTER] < MONSTERS_MAX * more && !peaceful && s->rules[RULE_MONSTERS])
                spawn_try(w, s, GROUP_MONSTER, sky_dark(s->time) >= 8 && i % 2 ? FAR_UP : FAR_ANY);
            if (i % 2 == 0 && far[GROUP_ANIMAL] < ANIMALS_MAX * more && sim_sky_dark(s) < 4) spawn_try(w, s, GROUP_ANIMAL, FAR_ANY);
            if (i % 2 == 0 && far[GROUP_WATER] < SQUID_MAX * more) spawn_try(w, s, GROUP_WATER, FAR_ANY);
        }
        if (n[GROUP_WATER] < SQUID_MAX) spawn_try(w, s, GROUP_WATER, NEAR_ANY);
        if (!isle) bats_try(w, s);                                 /* 1.8.4 */
    }
    if (s->rules[RULE_MONSTERS]) spawners_tick(w, s);   /* 1.8.3: World settings: no monsters at all */
    park_tick(w, s);                                    /* 1.8.1 */
    return ev;
}

uint32_t mob_digest(const Sim *s, uint32_t h)
{
    const Person *me = HOST(s);
    int i;
    h = sim_mix(h, me->bow_wait | ((uint32_t)s->spawner_wait << 8));
    for (i = 0; i < MOB_MAX; i++) {
        const Mob *m = &s->mob[i];
        if (!m->health) continue;
        h = sim_mix(sim_mix(sim_mix(h, (uint32_t)m->b.x), (uint32_t)m->b.y), (uint32_t)m->b.z);
        h = sim_mix(sim_mix(sim_mix(h, (uint32_t)m->b.vx), (uint32_t)m->b.vy), (uint32_t)m->b.vz);
        h = sim_mix(h, m->b.yaw | ((uint32_t)m->kind << 16) | ((uint32_t)m->health << 24));
        h = sim_mix(h, m->hurt | ((uint32_t)m->flags << 8) | ((uint32_t)m->fuse << 16) | ((uint32_t)m->cool << 24));
        h = sim_mix(h, m->age | ((uint32_t)m->wait << 16));
        h = sim_mix(h, m->size | ((uint32_t)m->extra << 8) | ((uint32_t)m->ride << 16) | ((uint32_t)m->foe << 24));   /* 0.6.1 */
        h = sim_mix(sim_mix(sim_mix(h, m->timer), (uint32_t)m->wx), (uint32_t)m->wz);
        if (s->mob_burn[i]) h = sim_mix(h, 0xF1000000u | s->mob_burn[i]);   /* 0.9: only while it burns, so older runs keep their digest */
    }
    for (i = 0; i < ARROW_MAX; i++) {
        const Arrow *a = &s->arrow[i];
        if (!a->age) continue;
        h = sim_mix(sim_mix(sim_mix(h, (uint32_t)a->x), (uint32_t)a->y), (uint32_t)a->z);
        h = sim_mix(sim_mix(sim_mix(h, (uint32_t)a->vx), (uint32_t)a->vy), (uint32_t)a->vz);
        h = sim_mix(h, (a->from | (uint32_t)a->who << 4) | ((uint32_t)a->age << 8) | ((uint32_t)a->pad << 24));
    }
    h = sim_mix(h, me->riding | ((uint32_t)me->last_hurt << 8) | ((uint32_t)me->portal << 16) | ((uint32_t)me->port_cool << 24) | ((uint32_t)me->port_build << 25));   /* 0.7 */
    for (i = 0; i < FALL_MAX; i++) {
        const Fall *f = &s->fall[i];
        if (!f->id) continue;
        h = sim_mix(sim_mix(sim_mix(sim_mix(sim_mix(h, (uint32_t)f->x), (uint32_t)f->y), (uint32_t)f->z), (uint32_t)f->vy), f->id);
        if (f->fuse) h = sim_mix(h, f->fuse);           /* 0.9: primed TNT */
        if (f->vx | f->vz) h = sim_mix(sim_mix(h, (uint32_t)f->vx), (uint32_t)f->vz);   /* 0.9.3: only while it moves across */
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
    int top;
    m->b.x = (fx32)ow_r32(o); m->b.y = (fx32)ow_r32(o + 4); m->b.z = (fx32)ow_r32(o + 8);
    m->b.vx = (fx32)ow_r32(o + 12); m->b.vy = (fx32)ow_r32(o + 16); m->b.vz = (fx32)ow_r32(o + 20);
    m->b.yaw = (uint16_t)ow_r16(o + 24); m->b.pitch = (int16_t)ow_r16(o + 26);
    m->b.on_ground = o[28] & 1; m->b.in_water = (o[28] >> 1) & 3; m->b.flying = (o[28] >> 3) & 1;
    m->kind = o[29]; m->health = o[30]; m->hurt = o[31]; m->flags = o[32]; m->fuse = o[33];
    m->age = (uint16_t)ow_r16(o + 34); m->wait = (uint16_t)ow_r16(o + 36); m->cool = o[38];
    m->size = 1; m->extra = m->ride = m->foe = 0; m->timer = 0; m->wx = m->wz = 0;   /* the extras follow in their own bytes */
    top = MOB_HEALTH_TOP;
    if (m->kind >= MOB_KINDS || m->health > top) memset(m, 0, sizeof(*m));
}

/* the 0.6.1 extras; ride and foe are passed through as they are (callers renumber them) */
void mobx_pack(const Mob *m, uint8_t *o)
{
    o[0] = m->size; o[1] = m->extra; o[2] = m->ride; o[3] = m->foe;
    ow_w16(o + 4, m->timer); ow_w32(o + 6, (uint32_t)m->wx); ow_w32(o + 10, (uint32_t)m->wz);
}

void mobx_unpack(Mob *m, const uint8_t *o)
{
    m->size = o[0]; m->extra = o[1]; m->ride = o[2]; m->foe = o[3];
    m->timer = (uint16_t)ow_r16(o + 4); m->wx = (int32_t)ow_r32(o + 6); m->wz = (int32_t)ow_r32(o + 10);
    {   /* 1.5: an animal's pen mark rides in size's top bit */
        uint8_t pen = m->kind != MOB_SLIME ? (uint8_t)(m->size & MS_PENNED) : 0, sz = (uint8_t)(m->size & 0x7F);
        m->size = (uint8_t)((sz != 1 && sz != 2 && sz != 4 ? 1 : sz) | pen);
    }
    if (m->ride > MOB_MAX) m->ride = 0;
    if (m->foe > MOB_MAX) m->foe = 0;
    if (m->health && m->health > mob_max_health(m)) m->health = (uint8_t)mob_max_health(m);
}

void arrow_pack(const Arrow *a, uint8_t *o)
{
    ow_w32(o, (uint32_t)a->x); ow_w32(o + 4, (uint32_t)a->y); ow_w32(o + 8, (uint32_t)a->z);
    ow_w32(o + 12, (uint32_t)a->vx); ow_w32(o + 16, (uint32_t)a->vy); ow_w32(o + 20, (uint32_t)a->vz);
    o[24] = (uint8_t)(a->from | a->who << 4); o[25] = a->pad; ow_w16(o + 26, a->age);
}

void arrow_unpack(Arrow *a, const uint8_t *o)
{
    a->x = (fx32)ow_r32(o); a->y = (fx32)ow_r32(o + 4); a->z = (fx32)ow_r32(o + 8);
    a->vx = (fx32)ow_r32(o + 12); a->vy = (fx32)ow_r32(o + 16); a->vz = (fx32)ow_r32(o + 20);
    a->who = (uint8_t)((o[24] >> 4) % PEOPLE_MAX);      /* 2.0.1: 0 in every file so far */
    a->from = (o[24] & 15) <= ARROW_FLARE ? o[24] & 15 : ARROW_PLAYER;   /* 2.0.1: a flare too: saved while it burned, it came back as an arrow */
    a->pad = a->from == ARROW_BOBBER ? (o[25] <= BOB_WATER ? o[25] : 0) : o[25] <= ARROW_FROST ? o[25] : 0;   /* 0.9.3: a dispenser's shot stays one */ a->age = (uint16_t)ow_r16(o + 26);
}

void fall_pack(const Fall *f, uint8_t *o)
{
    ow_w32(o, (uint32_t)f->x); ow_w32(o + 4, (uint32_t)f->y); ow_w32(o + 8, (uint32_t)f->z); ow_w32(o + 12, (uint32_t)f->vy);
    ow_w16(o + 16, f->id);
}

void fall_unpack(Fall *f, const uint8_t *o)
{
    f->x = (fx32)ow_r32(o); f->y = (fx32)ow_r32(o + 4); f->z = (fx32)ow_r32(o + 8); f->vy = (fx32)ow_r32(o + 12);
    f->id = (bid_t)ow_r16(o + 16);
    if (f->id >= B_COUNT) f->id = 0;
}

/* ---- how they look (boxes in 1/16 blocks, facing +z) ---- */
#define BX(x0, y0, z0, x1, y1, z1, r, g, b) { x0, y0, z0, x1, y1, z1, r, g, b, 0 }
/* 0.9.6: small extras (eyes, ears, snouts, spots) are detail boxes: the DSi draws them only up close and only while it has
 * polygons to spare, Windows draws all. BW is a detail that is wool: a dyed sheep's takes the dye too. */
#define BD(x0, y0, z0, x1, y1, z1, r, g, b) { x0, y0, z0, x1, y1, z1, r, g, b, 1 }
#define BG(x0, y0, z0, x1, y1, z1, r, g, b) { x0, y0, z0, x1, y1, z1, r, g, b, 3 }   /* 1.8.5: a detail that glows (lit in the dark) */
#define BW(x0, y0, z0, x1, y1, z1, r, g, b) { x0, y0, z0, x1, y1, z1, r, g, b, 2 }
#define NB(a) ((int)(sizeof(a) / sizeof((a)[0])))
/* In every animal the body parts come first (the sheep's wool body is always box 0), then the details, and last the
 * saddle or collar that only some have. */
static const MobBox PIG[]     = { BX(-5, 5, -8, 5, 13, 7, 30, 19, 19), BX(-4, 7, 7, 4, 15, 13, 30, 19, 19),
                                  BX(-4, 0, 3, -1, 5, 6, 27, 16, 16), BX(1, 0, 3, 4, 5, 6, 27, 16, 16),
                                  BX(-4, 0, -7, -1, 5, -4, 27, 16, 16), BX(1, 0, -7, 4, 5, -4, 27, 16, 16),
                                  BD(-2, 7, 13, 2, 10, 15, 31, 24, 24),                                        /* snout */
                                  BD(-2, 8, 15, -1, 9, 16, 18, 9, 9),  BD(1, 8, 15, 2, 9, 16, 18, 9, 9),      /* nostrils */
                                  BD(-3, 11, 13, -2, 12, 14, 2, 2, 3), BD(2, 11, 13, 3, 12, 14, 2, 2, 3),     /* eyes */
                                  BD(-4, 15, 8, -2, 16, 10, 27, 16, 16), BD(2, 15, 8, 4, 16, 10, 27, 16, 16), /* ears */
                                  BD(-1, 10, -9, 1, 11, -8, 28, 17, 17),                                       /* tail */
                                  BX(-5, 13, -3, 5, 14, 3, 14, 8, 4) };   /* the saddle, when it has one */
static const MobBox COW[]     = { BX(-6, 10, -9, 6, 20, 8, 12, 8, 5), BX(-4, 14, 8, 4, 22, 14, 14, 10, 7),
                                  BX(-5, 0, 4, -2, 10, 7, 9, 6, 4),   BX(2, 0, 4, 5, 10, 7, 9, 6, 4),
                                  BX(-5, 0, -8, -2, 10, -5, 9, 6, 4), BX(2, 0, -8, 5, 10, -5, 9, 6, 4),
                                  BD(-7, 13, -5, -6, 18, 0, 28, 28, 27), BD(6, 11, 0, 7, 16, 5, 28, 28, 27),   /* white patches */
                                  BD(-3, 20, -6, 3, 21, -1, 28, 28, 27),
                                  BD(-3, 14, 14, 3, 18, 15, 23, 19, 16),                                       /* muzzle */
                                  BD(-3, 19, 14, -2, 20, 15, 2, 2, 3), BD(2, 19, 14, 3, 20, 15, 2, 2, 3),     /* eyes */
                                  BD(-5, 22, 10, -4, 25, 11, 29, 28, 23), BD(4, 22, 10, 5, 25, 11, 29, 28, 23), /* horns */
                                  BD(-2, 8, -6, 2, 10, -3, 30, 21, 21),                                        /* udder */
                                  BD(-1, 11, -10, 1, 19, -9, 10, 7, 4) };                                      /* tail */
static const MobBox SHEEP[]   = { BX(-5, 9, -8, 5, 19, 7, 28, 28, 27), BX(-3, 13, 7, 3, 20, 13, 22, 20, 18),
                                  BX(-4, 0, 3, -1, 9, 6, 22, 20, 18),  BX(1, 0, 3, 4, 9, 6, 22, 20, 18),
                                  BX(-4, 0, -7, -1, 9, -4, 22, 20, 18), BX(1, 0, -7, 4, 9, -4, 22, 20, 18),
                                  BW(-3, 20, 7, 3, 22, 12, 28, 28, 27),                                        /* fluffy head */
                                  BW(-2, 15, -9, 2, 18, -8, 28, 28, 27),                                       /* tail */
                                  BD(-2, 16, 13, -1, 17, 14, 2, 2, 3), BD(1, 16, 13, 2, 17, 14, 2, 2, 3),     /* eyes */
                                  BD(-5, 17, 8, -3, 18, 11, 20, 17, 15), BD(3, 17, 8, 5, 18, 11, 20, 17, 15) }; /* ears */
static const MobBox SHORN[]   = { BX(-4, 9, -7, 4, 16, 6, 22, 20, 18), BX(-3, 13, 6, 3, 20, 12, 22, 20, 18),
                                  BX(-4, 0, 3, -1, 9, 6, 22, 20, 18),  BX(1, 0, 3, 4, 9, 6, 22, 20, 18),
                                  BX(-4, 0, -7, -1, 9, -4, 22, 20, 18), BX(1, 0, -7, 4, 9, -4, 22, 20, 18),
                                  BD(-2, 16, 12, -1, 17, 13, 2, 2, 3), BD(1, 16, 12, 2, 17, 13, 2, 2, 3),
                                  BD(-5, 17, 7, -3, 18, 10, 26, 18, 17), BD(3, 17, 7, 5, 18, 10, 26, 18, 17) };
static const MobBox CHICKEN[] = { BX(-3, 4, -4, 3, 9, 4, 30, 30, 30),  BX(-2, 8, 3, 2, 14, 6, 30, 30, 30),
                                  BX(-1, 10, 6, 1, 12, 8, 31, 20, 4),
                                  BX(-3, 0, -1, -1, 4, 1, 28, 22, 4),  BX(1, 0, -1, 3, 4, 1, 28, 22, 4),
                                  BD(-4, 5, -3, -3, 9, 3, 27, 27, 27), BD(3, 5, -3, 4, 9, 3, 27, 27, 27),     /* wings */
                                  BD(-1, 7, -6, 1, 11, -4, 27, 27, 27),                                        /* tail feathers */
                                  BD(-1, 14, 3, 1, 16, 5, 28, 3, 3),   BD(-1, 8, 6, 1, 10, 7, 28, 3, 3),      /* comb, wattle */
                                  BD(-2, 11, 6, -1, 12, 7, 2, 2, 3),   BD(1, 11, 6, 2, 12, 7, 2, 2, 3) };     /* eyes */
/* 1.5: monsters drawn with the animals' care: one human shape (two legs, a body, a head, two arms of their own), a
 * colour each, then faces and the skeleton's bow last, as details (the DSi draws details only near) */
static const MobBox ZOMBIE[]  = { BX(-4, 0, -2, 0, 12, 2, 6, 6, 18),    BX(0, 0, -2, 4, 12, 2, 5, 5, 16),
                                  BX(-4, 12, -2, 4, 24, 2, 2, 16, 18),  BX(-4, 24, -4, 4, 32, 4, 9, 20, 9),
                                  BX(-8, 20, -2, -4, 24, 10, 9, 20, 9), BX(4, 20, -2, 8, 24, 10, 8, 18, 8),
                                  BD(-3, 28, 4, -1, 30, 5, 2, 5, 2),    BD(1, 28, 4, 3, 30, 5, 2, 5, 2),
                                  BD(-2, 25, 4, 2, 26, 5, 4, 9, 4) };
static const MobBox SKELETON[]= { BX(-3, 0, -1, -1, 12, 1, 24, 24, 24), BX(1, 0, -1, 3, 12, 1, 23, 23, 23),
                                  BX(-4, 12, -2, 4, 24, 2, 24, 24, 24), BX(-4, 24, -4, 4, 32, 4, 26, 26, 26),
                                  BX(-6, 21, -1, -4, 23, 9, 22, 22, 22), BX(4, 21, -1, 6, 23, 9, 22, 22, 22),
                                  BD(-4, 15, 2, 4, 16, 3, 15, 15, 15),  BD(-4, 19, 2, 4, 20, 3, 15, 15, 15),   /* ribs */
                                  BD(-3, 27, 4, -1, 29, 5, 3, 3, 3),    BD(1, 27, 4, 3, 29, 5, 3, 3, 3),
                                  BD(5, 17, 9, 6, 27, 10, 14, 9, 5),    BD(5, 18, 7, 6, 26, 8, 26, 26, 24) };   /* the bow and its string */
/* 1.8.4: a bat: a small brown body, wings spread, ears up, two dark red eyes */
static const MobBox BAT[]     = { BX(-2, 2, -2, 2, 6, 2, 9, 6, 4),     BX(-2, 6, -1, 2, 9, 2, 10, 7, 5),
                                  BX(-8, 4, -1, -2, 5, 2, 6, 4, 3),    BX(2, 4, -1, 8, 5, 2, 6, 4, 3),
                                  BD(-2, 9, 0, -1, 11, 1, 8, 5, 3),    BD(1, 9, 0, 2, 11, 1, 8, 5, 3),
                                  BD(-2, 7, 2, -1, 8, 3, 18, 2, 2),    BD(1, 7, 2, 2, 8, 3, 18, 2, 2) };
/* 1.8.4: the Frost Construct: two packed snowballs, a pumpkin head with a carved face, stick arms */
static const MobBox FROST[]   = { BX(-5, 0, -5, 5, 10, 5, 29, 30, 31), BX(-4, 10, -4, 4, 18, 4, 30, 30, 31),
                                  BX(-4, 18, -4, 4, 26, 4, 28, 16, 2),
                                  BD(-10, 14, -1, -4, 15, 1, 12, 8, 4), BD(4, 14, -1, 10, 15, 1, 12, 8, 4),
                                  BD(-3, 22, 4, -1, 24, 5, 6, 3, 0),   BD(1, 22, 4, 3, 24, 5, 6, 3, 0),
                                  BD(-2, 19, 4, 2, 20, 5, 6, 3, 0),    BD(-1, 26, -1, 1, 27, 1, 8, 12, 3) };
/* 1.8.3: the Vampire: the zombie's build in a dark red cloak, a pale face, red eyes and two white fangs */
static const MobBox VAMPIRE[] = { BX(-4, 0, -2, 0, 12, 2, 5, 4, 8),     BX(0, 0, -2, 4, 12, 2, 4, 3, 7),
                                  BX(-4, 12, -2, 4, 24, 2, 14, 2, 6),   BX(-4, 24, -4, 4, 32, 4, 26, 24, 26),
                                  BX(-8, 20, -2, -4, 24, 10, 12, 2, 5), BX(4, 20, -2, 8, 24, 10, 11, 2, 5),
                                  BG(-3, 28, 4, -1, 30, 5, 31, 2, 2),   BG(1, 28, 4, 3, 30, 5, 31, 2, 2),   /* 1.8.5: its eyes glow red in the dark */
                                  BD(-2, 25, 4, -1, 26, 5, 31, 31, 31), BD(1, 25, 4, 2, 26, 5, 31, 31, 31) };
static const MobBox SPIDER[]  = { BX(-3, 2, -4, 3, 6, 1, 6, 5, 5),     BX(-2, 2, 1, 2, 6, 5, 8, 6, 6),     /* 0.7.3: half size */
                                  BX(-6, 2, -2, 6, 3, 2, 5, 4, 4),
                                  BD(-2, 4, 5, -1, 5, 6, 28, 4, 4),    BD(1, 4, 5, 2, 5, 6, 28, 4, 4) };   /* 1.5: red eyes */
/* 1.7.6: the jungle's spider: the same bee-sized spider, gold with dark bands */
static const MobBox SPIDER_JUNGLE[] = { BX(-3, 2, -4, 3, 6, 1, 20, 16, 4), BX(-2, 2, 1, 2, 6, 5, 6, 5, 3),
                                  BX(-6, 2, -2, 6, 3, 2, 5, 4, 3),
                                  BD(-2, 4, 5, -1, 5, 6, 28, 4, 4),    BD(1, 4, 5, 2, 5, 6, 28, 4, 4),
                                  BD(-3, 6, -3, 3, 7, -2, 4, 3, 2),    BD(-3, 6, -1, 3, 7, 0, 4, 3, 2) };   /* bands over its back */
/* 1.7.6: the Mossback Stag: slim, brown, antlers, a white tail; on its back moss and mushrooms (the last four boxes,
 * gone once it is shorn) */
static const MobBox STAG[]    = { BX(-5, 11, -8, 5, 19, 7, 18, 11, 6),  BX(-3, 17, 7, 3, 23, 13, 19, 12, 7),
                                  BX(-4, 0, 3, -2, 11, 5, 15, 9, 5),   BX(2, 0, 3, 4, 11, 5, 15, 9, 5),
                                  BX(-4, 0, -7, -2, 11, -5, 15, 9, 5), BX(2, 0, -7, 4, 11, -5, 15, 9, 5),
                                  BD(-2, 17, 13, 2, 20, 16, 13, 8, 4),                                         /* muzzle */
                                  BD(-3, 21, 13, -2, 22, 14, 2, 2, 3), BD(2, 21, 13, 3, 22, 14, 2, 2, 3),     /* eyes */
                                  BD(-3, 23, 9, -2, 28, 10, 27, 23, 17), BD(2, 23, 9, 3, 28, 10, 27, 23, 17), /* antlers */
                                  BD(-6, 26, 9, -3, 27, 10, 27, 23, 17), BD(3, 26, 9, 6, 27, 10, 27, 23, 17),
                                  BD(-1, 15, -9, 1, 18, -8, 29, 28, 25),                                       /* tail */
                                  BD(-5, 19, -7, 5, 20, 6, 9, 17, 6),  BD(-3, 20, -5, 1, 21, 2, 8, 15, 5),    /* moss */
                                  BD(-3, 20, 3, -1, 22, 5, 26, 6, 6),  BD(1, 20, -4, 3, 21, -2, 20, 14, 9) }; /* mushrooms */
static const MobBox SQUID[]   = { BX(-6, 6, -6, 6, 18, 6, 5, 9, 17),   BX(-5, 4, -5, 5, 6, 5, 4, 7, 14),
                                  BD(-5, 0, -5, -2, 4, -2, 4, 7, 14),  BD(2, 0, -5, 5, 4, -2, 4, 7, 14),      /* tentacles */
                                  BD(-5, 0, 2, -2, 4, 5, 4, 7, 14),    BD(2, 0, 2, 5, 4, 5, 4, 7, 14),
                                  BD(-7, 10, 2, -6, 13, 5, 30, 30, 30), BD(6, 10, 2, 7, 13, 5, 30, 30, 30),   /* eyes */
                                  BD(-8, 11, 3, -7, 12, 5, 2, 2, 4),   BD(7, 11, 3, 8, 12, 5, 2, 2, 4) };
static const MobBox WOLF[]    = { BX(-3, 6, -6, 3, 12, 4, 25, 25, 24), BX(-3, 8, 4, 3, 14, 9, 25, 25, 24),
                                  BX(-1, 9, 9, 1, 12, 12, 22, 22, 21),
                                  BX(-3, 0, 2, -1, 6, 4, 23, 23, 22),  BX(1, 0, 2, 3, 6, 4, 23, 23, 22),
                                  BX(-3, 0, -5, -1, 6, -3, 23, 23, 22), BX(1, 0, -5, 3, 6, -3, 23, 23, 22),
                                  BX(-1, 9, -10, 1, 11, -6, 23, 23, 22),
                                  BD(-3, 14, 5, -1, 16, 7, 24, 24, 23), BD(1, 14, 5, 3, 16, 7, 24, 24, 23),   /* ears */
                                  BD(-1, 10, 12, 1, 12, 13, 4, 4, 4),                                          /* nose */
                                  BD(-3, 11, 9, -2, 12, 10, 2, 2, 3),  BD(2, 11, 9, 3, 12, 10, 2, 2, 3),     /* eyes */
                                  BD(-2, 12, -5, 2, 13, 2, 19, 19, 18),                                        /* darker back */
                                  BD(-1, 9, -11, 1, 11, -10, 29, 29, 28),                                      /* pale tail tip */
                                  BX(-4, 7, 3, 4, 10, 5, 28, 4, 4) };       /* the collar, when it is tame */
static const MobBox WOLF_SIT[]= { BX(-3, 3, -5, 3, 11, 3, 25, 25, 24), BX(-3, 8, 3, 3, 14, 8, 25, 25, 24),
                                  BX(-1, 9, 8, 1, 12, 11, 22, 22, 21), BX(-3, 0, -6, 3, 3, 3, 23, 23, 22),
                                  BX(-3, 0, 3, -1, 8, 5, 23, 23, 22),  BX(1, 0, 3, 3, 8, 5, 23, 23, 22),
                                  BX(-1, 0, -9, 1, 2, -5, 23, 23, 22),
                                  BD(-3, 14, 4, -1, 16, 6, 24, 24, 23), BD(1, 14, 4, 3, 16, 6, 24, 24, 23),
                                  BD(-1, 10, 11, 1, 12, 12, 4, 4, 4),
                                  BD(-3, 11, 8, -2, 12, 9, 2, 2, 3),   BD(2, 11, 8, 3, 12, 9, 2, 2, 3),
                                  BD(-2, 11, -4, 2, 12, 2, 19, 19, 18),
                                  BX(-4, 7, 2, 4, 10, 4, 28, 4, 4) };
/* 1.9.8: the Ghost, as plain boxes: a hooded shroud that thins to a wisp, two lit eyes, and the soul flame it wails up (last) */
static const MobBox GHOST[]   = { BX(-4, 23, -4, 4, 32, 4, 25, 27, 30), BX(-5, 13, -3, 5, 23, 3, 22, 24, 28),
                                  BX(-4, 5, -2, 4, 13, 3, 18, 20, 25),  BX(-2, 0, -4, 2, 6, 0, 13, 15, 21),
                                  BX(-7, 12, -1, -5, 22, 3, 20, 22, 27), BX(5, 12, -1, 7, 22, 3, 20, 22, 27),
                                  BG(-3, 26, 4, -1, 28, 5, 18, 31, 30), BG(1, 26, 4, 3, 28, 5, 18, 31, 30),
                                  BG(-2, 18, 10, 2, 23, 14, 18, 31, 30) };
/* 1.9.8: the Revenant Raider, as plain boxes: an ash-grey dead soldier in an iron half helm and a crimson rag, with a cleaver */
static const MobBox RAIDER[]  = { BX(-4, 0, -2, 0, 12, 2, 8, 6, 8),     BX(0, 0, -2, 4, 12, 2, 7, 5, 7),
                                  BX(-4, 12, -2, 4, 24, 2, 17, 6, 6),   BX(-4, 24, -4, 4, 29, 4, 18, 16, 15),
                                  BX(-4, 29, -4, 4, 32, 4, 13, 13, 15), BX(-8, 12, -2, -4, 24, 2, 16, 14, 13),
                                  BX(4, 20, -2, 8, 24, 10, 16, 14, 13), BX(5, 21, 9, 7, 24, 19, 15, 15, 17),
                                  BX(-9, 21, -3, -3, 25, 3, 21, 15, 5),
                                  BG(-3, 28, 4, -1, 29, 5, 31, 20, 6),  BG(1, 28, 4, 3, 29, 5, 31, 20, 6) };
static const MobBox SLIME[]   = { BX(-5, 0, -5, 5, 10, 5, 10, 24, 8),  BX(-3, 5, 5, -1, 7, 6, 3, 8, 3),
                                  BX(1, 5, 5, 3, 7, 6, 3, 8, 3) };

/* 0.9: a boat (24 long, 16 wide), and a minecart's tub with what it carries */
static const MobBox BOAT[]    = { BX(-8, 0, -12, 8, 2, 12, 18, 13, 8), BX(-8, 2, -12, -6, 6, 12, 20, 15, 9),
                                  BX(6, 2, -12, 8, 6, 12, 20, 15, 9),  BX(-6, 2, -12, 6, 6, -10, 20, 15, 9),
                                  BX(-6, 2, 10, 6, 6, 12, 20, 15, 9) };
static const MobBox CART[]    = { BX(-8, 1, -10, 8, 3, 10, 15, 15, 16), BX(-8, 3, -10, -7, 10, 10, 20, 20, 21),
                                  BX(7, 3, -10, 8, 10, 10, 20, 20, 21),  BX(-7, 3, -10, 7, 10, -9, 20, 20, 21),
                                  BX(-7, 3, 9, 7, 10, 10, 20, 20, 21),
                                  BX(-7, 3, -7, 7, 16, 7, 21, 15, 8),    BX(-1, 11, 7, 1, 14, 8, 8, 8, 8) };   /* a chest and its lock */
static const MobBox FURNACE_CART[] = { BX(-8, 1, -10, 8, 3, 10, 15, 15, 16), BX(-8, 3, -10, -7, 10, 10, 20, 20, 21),
                                  BX(7, 3, -10, 8, 10, 10, 20, 20, 21),  BX(-7, 3, -10, 7, 10, -9, 20, 20, 21),
                                  BX(-7, 3, 9, 7, 10, 10, 20, 20, 21),
                                  BX(-7, 3, -7, 7, 16, 7, 14, 14, 14),   BX(-3, 5, 7, 3, 10, 8, 3, 3, 3),     /* a furnace, cold */
                                  BX(-3, 5, 7, 3, 10, 8, 31, 20, 4) };   /* its mouth when it burns */

/* 0.8: a dyed sheep's wool takes its colour (channels 0..31 from WOOL_RGB) */
static const MobBox *sheep_model(int c)
{
    static MobBox dyed[16][NB(SHEEP)];
    static uint8_t made[16];
    MobBox *b = dyed[c & 15];
    int j;
    if (!(c & 15)) return SHEEP;
    if (!made[c & 15]) {
        memcpy(b, SHEEP, sizeof(dyed[0]));
        for (j = 0; j < NB(SHEEP); j++)
            if (j == 0 || b[j].pad == 2) {      /* the body and the wool details */
                b[j].r = (uint8_t)(WOOL_RGB[c & 15][0] >> 3); b[j].g = (uint8_t)(WOOL_RGB[c & 15][1] >> 3); b[j].b = (uint8_t)(WOOL_RGB[c & 15][2] >> 3);
            }
        made[c & 15] = 1;
    }
    return b;
}

/* 1.3.1: legs that walk. While a creature moves, each leg steps forward and back by up to 2 sixteenths, lifted a sixteenth
 * as it swings forward, diagonal pairs together, about a stride a block. Drawing only: it reads where the creature stands
 * and how fast it goes, never changes the game, and draws the same number of boxes */
static const int8_t LEGS_FOUR[4] = { 2, 3, 4, 5 }, LEGS_WOLF[4] = { 3, 4, 5, 6 }, LEGS_TWO[2] = { 3, 4 }, LEGS_HUMAN[2] = { 0, 1 };
static int walk_model(const Mob *m, const MobBox **out, int n)
{
    static MobBox anim[24];
    const int8_t *legs = NULL;
    int nl = 0, i, step, lift, moving;
    fx32 along;
    switch (m->kind) {
    case MOB_PIG: case MOB_COW: case MOB_SHEEP: case MOB_STAG: legs = LEGS_FOUR; nl = 4; break;
    case MOB_WOLF: if (!(m->flags & MF_SIT)) { legs = LEGS_WOLF; nl = 4; } break;
    case MOB_CHICKEN: legs = LEGS_TWO; nl = 2; break;
    case MOB_ZOMBIE: case MOB_SKELETON: case MOB_PIGMAN: case MOB_VAMPIRE: legs = LEGS_HUMAN; nl = 2; break;   /* 1.9.8: two boxes since 1.5; the left one was still cut in two and the right one stood still */
    default: return n;
    }
    if (n > (int)(sizeof(anim) / sizeof(anim[0]))) return n;
    moving = (m->b.vx > 200 || m->b.vx < -200 || m->b.vz > 200 || m->b.vz < -200) && m->b.on_ground;
    along = fx_mul(m->b.x, fx_sin(m->b.yaw)) + fx_mul(m->b.z, fx_cos(m->b.yaw));   /* how far it has come along its facing */
    {
        uint16_t ph = (uint16_t)(along * 16);           /* a stride a block: 4096 a block, 65536 a turn */
        fx32 sn = fx_sin(ph);
        step = moving ? (sn * 2 + (sn > 0 ? 2048 : -2048)) / 4096 : 0;   /* -2..2 */
        lift = moving && fx_cos(ph) > 0;
    }
    if (!moving) return n;
    memcpy(anim, *out, sizeof(MobBox) * (size_t)n);
    for (i = 0; i < nl && legs[i] < n; i++) {
        MobBox *b = &anim[legs[i]];
        int pair = nl == 4 ? (i == 0 || i == 3) : i == 0, d = pair ? step : -step;
        b->z0 = (int8_t)(b->z0 + d); b->z1 = (int8_t)(b->z1 + d);
        if ((pair ? lift : !lift) && d) { b->y0 = (int8_t)(b->y0 + 1); b->y1 = (int8_t)(b->y1 + 1); }
    }
    *out = anim;
    return n;
}

/* 1.7.6: a wolf's coat by where it was born (only its look): grey, pale, black, brown or sandy. The grey fur's boxes
 * take the coat's colour at their own brightness; eyes, nose and collar stay */
static const MobBox *coat(const MobBox *in, int n, int c, int sit)
{
    static MobBox made[2][5][24];
    static const uint8_t K[5][3] = { { 25, 25, 24 }, { 30, 30, 29 }, { 7, 7, 8 }, { 18, 12, 7 }, { 26, 21, 13 } };
    MobBox *o;
    int i;
    if (c <= 0 || c > 4 || n > 24) return in;
    o = made[sit][c];
    if (!o[0].x1) for (i = 0; i < n; i++) {
        o[i] = in[i];
        if (in[i].r >= 18 && in[i].r == in[i].g + 0 && in[i].r - in[i].b <= 1) {   /* the grey fur */
            o[i].r = (uint8_t)(K[c][0] * in[i].r / 25); o[i].g = (uint8_t)(K[c][1] * in[i].g / 25); o[i].b = (uint8_t)(K[c][2] * in[i].b / 25);
            if (o[i].r > 31) o[i].r = 31;
            if (o[i].g > 31) o[i].g = 31;
            if (o[i].b > 31) o[i].b = 31;
        }
    }
    return o;
}

/* 1.8.3: a monster's kind, in its colours: dusty and tan in the desert, pale and frosted in the snow, the Elder darker */
static const MobBox *kinded(const MobBox *in, int n, int kind, int which)
{
    static MobBox made[3][4][16];
    static const int8_t K[4][3] = { { 0, 0, 0 }, { 6, 3, -4 }, { 4, 6, 8 }, { -6, -4, -3 } };
    MobBox *o;
    int i, c;
    if (kind <= 0 || kind > 3 || n > 16) return in;
    o = made[which][kind];
    if (!o[0].x1) for (i = 0; i < n; i++) {
        o[i] = in[i];
        if (in[i].r == 31 && in[i].g < 8) continue;    /* red eyes stay red */
        for (c = 0; c < 3; c++) {
            int v = (c == 0 ? in[i].r : c == 1 ? in[i].g : in[i].b) + K[kind][c];
            v = v < 1 ? 1 : v > 31 ? 31 : v;
            if (c == 0) o[i].r = (uint8_t)v; else if (c == 1) o[i].g = (uint8_t)v; else o[i].b = (uint8_t)v;
        }
    }
    return o;
}

int mob_model(const Mob *m, const MobBox **out, int *scale)
{
    int n = mob_model_still(m, out, scale);
    return n ? walk_model(m, out, n) : 0;
}

int mob_model_still(const Mob *m, const MobBox **out, int *scale)
{
    *scale = 1;
    switch (m->kind) {
    case MOB_PIG:      *out = PIG;      return (m->extra & MX_SADDLE) ? NB(PIG) : NB(PIG) - 1;
    case MOB_COW:      *out = COW;      return NB(COW);
    case MOB_SHEEP:    if (m->flags & MF_SHEARED) { *out = SHORN; return NB(SHORN); }
                       *out = sheep_model(m->extra >> 4); return NB(SHEEP);
    case MOB_CHICKEN:  *out = CHICKEN;  return NB(CHICKEN);
    case MOB_ZOMBIE:   *out = kinded(ZOMBIE, NB(ZOMBIE), MONSTER_KIND(m), 0);   return NB(ZOMBIE);
    case MOB_SKELETON: *out = kinded(SKELETON, NB(SKELETON), MONSTER_KIND(m), 1); return NB(SKELETON);
    case MOB_VAMPIRE:  *out = kinded(VAMPIRE, NB(VAMPIRE), MONSTER_KIND(m), 2);   return NB(VAMPIRE);   /* 1.8.3 */
    case MOB_BAT:      *out = BAT;      return NB(BAT);     /* 1.8.4 */
    case MOB_FROST:    *out = FROST;    return NB(FROST);
    case MOB_SPIDER:   if (m->extra & MX_STRIPED) { *out = SPIDER_JUNGLE; return NB(SPIDER_JUNGLE); }   /* 1.7.6 */
                       *out = SPIDER;   return NB(SPIDER);
    case MOB_STAG:     *out = STAG;     return (m->flags & MF_SHEARED) ? NB(STAG) - 4 : NB(STAG);   /* 1.7.6: its moss last */
    case MOB_SQUID:    *out = SQUID;    return NB(SQUID);
    case MOB_WOLF:     if (m->flags & MF_SIT) { *out = coat(WOLF_SIT, NB(WOLF_SIT), WOLF_COAT(m), 1); return (m->flags & MF_TAMED) ? NB(WOLF_SIT) : NB(WOLF_SIT) - 1; }
                       *out = coat(WOLF, NB(WOLF), WOLF_COAT(m), 0); return (m->flags & MF_TAMED) ? NB(WOLF) : NB(WOLF) - 1;
    case MOB_SLIME:    *out = SLIME;    *scale = m->size ? m->size : 1; return 3;
    case MOB_GHAST:    *out = GHOST;    return GHOST_WAILS(m) ? NB(GHOST) : NB(GHOST) - 1;   /* 1.9.8: its flame last */
    case MOB_PIGMAN:   *out = RAIDER;   return NB(RAIDER);
    case MOB_BOAT:                                      /* 1.5: each wood's colour, and a chest boat's chest at the back */
        if (!m->extra) { *out = BOAT; return 5; }
        {
            static MobBox boats[WOOD_N * 2][7];
            static const uint8_t K[WOOD_N][2][3] = { { { 18, 13, 8 }, { 20, 15, 9 } }, { { 25, 23, 16 }, { 27, 25, 18 } },
                { { 14, 10, 6 }, { 16, 12, 7 } }, { { 20, 14, 10 }, { 22, 16, 11 } }, { { 22, 12, 7 }, { 24, 13, 8 } },
                { { 9, 6, 4 }, { 11, 7, 4 } } };
            int wd = m->extra & 7, ch = (m->extra >> 3) & 1, i, n = 5;
            MobBox *b = boats[(wd < WOOD_N ? wd : 0) * 2 + ch];
            if (wd >= WOOD_N) wd = 0;
            if (!b[0].x1) {
                memcpy(b, BOAT, sizeof(BOAT));
                for (i = 0; i < 5; i++) { b[i].r = K[wd][i > 0][0]; b[i].g = K[wd][i > 0][1]; b[i].b = K[wd][i > 0][2]; }
                if (ch) {
                    MobBox c = BX(-6, 2, -10, 6, 12, 1, 21, 15, 8), l = BX(-1, 7, 1, 1, 10, 2, 8, 8, 8);
                    b[5] = c; b[6] = l;
                }
            }
            if (ch) n = 7;
            *out = b;
            return n;
        }
    case MOB_MINECART:
        if (CART_KIND(m) == CART_POWERED) {
            static MobBox lit[7];
            if (!m->timer) { *out = FURNACE_CART; return 7; }
            if (!lit[0].x1) { memcpy(lit, FURNACE_CART, sizeof(lit)); lit[6] = FURNACE_CART[7]; }
            *out = lit;
            return 7;
        }
        *out = CART;
        return CART_KIND(m) == CART_STORAGE ? 7 : 5;
    }
    *out = NULL;
    return 0;
}
