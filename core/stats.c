/* 0.9.7: statistics, Beta's Statistics screen and past it: per world and all-worlds totals, plus records.
 * Nothing here changes the game: sim_step_stats runs sim_step and only reads what the tick did, and the hooks the
 * rules call (stats_mined and the rest) only add to the Stats being counted, which is never saved with the Sim,
 * packed or hashed. Replays and tests call sim_step itself, so they count nothing. SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sim_int.h"

static Stats *cur[2];                  /* the world's and the totals, while a counted tick runs */

static const char *const NAMES[SG_N] = {
    "Time played", "Distance walked", "Distance swum", "Distance dove", "Distance fallen", "Distance climbed",
    "Distance flown", "Distance by minecart", "Distance by boat", "Distance by pig",
    "Jumps", "Items dropped", "Damage dealt", "Damage taken", "Deaths", "Creatures killed", "Fish caught",
    "Worlds opened", "Worlds created", "Blocks mined", "Items crafted"
};
static const char *const KEYS[SG_N] = {
    "ticks", "walk", "swim", "dive", "fall", "climb", "fly", "cart", "boat", "pig",
    "jumps", "dropped", "dealt100", "taken100",   /* 1.9.8: in points of 100 (dealt and taken were half hearts) */
    "deaths", "kills", "fish", "opened", "created", "mined", "crafted"
};

const char *stats_name(int g) { return g >= 0 && g < SG_N ? NAMES[g] : ""; }
int stats_is_dist(int g) { return g >= SG_WALK && g <= SG_PIG; }

static void add(int g, uint32_t n)
{
    int i;
    for (i = 0; i < 2; i++) if (cur[i]) cur[i]->gen[g] += n;
}

void stats_count(Stats *world, Stats *all, int g, uint32_t n)
{
    if (g < 0 || g >= SG_N) return;
    if (world) world->gen[g] += n;
    if (all) all->gen[g] += n;
}

/* ---- the hooks ---- */
void stats_mined(int id)
{
    int i;
    if (id <= 0 || id >= STAT_BLOCKS) return;
    add(SG_MINED, 1);
    for (i = 0; i < 2; i++) if (cur[i]) cur[i]->mined[id]++;
    if (cur[0]) {                                       /* the day's count; the day itself moves in sim_step_stats */
        cur[0]->day_mined++;
        if (cur[0]->day_mined > cur[0]->best_day) cur[0]->best_day = cur[0]->day_mined;
        if (cur[1] && cur[0]->day_mined > cur[1]->best_day) cur[1]->best_day = cur[0]->day_mined;
    }
}
void stats_dealt(int dmg) { if (dmg > 0) add(SG_DEALT, (uint32_t)dmg); }
void stats_taken(int dmg) { if (dmg > 0) add(SG_TAKEN, (uint32_t)dmg); }
void stats_kill(int kind)
{
    int i;
    add(SG_KILLS, 1);
    for (i = 0; i < 2; i++) if (cur[i] && kind >= 0 && kind < STAT_MOBS) cur[i]->kills[kind]++;
}

static void add_item(int which, item_t it, uint32_t n)   /* 0 crafted, 1 used, 2 broken */
{
    int i, k = STAT_SLOT(it);
    if (!k) return;
    for (i = 0; i < 2; i++) if (cur[i]) (which == 0 ? cur[i]->crafted : which == 1 ? cur[i]->used : cur[i]->broken)[k] += n;
}

static uint32_t isqrt64(uint64_t v)
{
    uint64_t r = 0, b = (uint64_t)1 << 62;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return (uint32_t)r;
}

/* a distance in fx, carried as fx x 100 until it makes whole cm (a block is 100 cm, 4096 fx): no divide */
static void add_dist(int g, uint32_t d)
{
    int i;
    for (i = 0; i < 2; i++) {
        Stats *t = cur[i];
        if (!t) continue;
        t->carry[g] += d * 100;
        t->gen[g] += t->carry[g] >> 12;
        t->carry[g] &= 4095;
    }
}

uint32_t sim_step_stats(World *w, Sim *s, const SimIn *in, Stats *world, Stats *all)
{
    Player p0 = s->pl;
    const Slot *k = &s->inv.s[in->sel % HOTBAR_N];
    item_t held = k->count ? k->item : 0;
    int ride = s->riding ? s->mob[(s->riding - 1) % MOB_MAX].kind : -1, drop_had = 0, i;
    uint32_t ev, day;
    int64_t dx, dy, dz;
    {
        const Slot *d = in->op == OP_DROP ? sim_slot(s, in->a) : NULL;
        drop_had = d && d->count;
    }
    cur[0] = world; cur[1] = all;
    ev = sim_step(w, s, in);
    if (!world && !all) return ev;
    if (ev & SIM_EV_STALL) { cur[0] = cur[1] = NULL; return ev; }
    if (drop_had) { const Slot *d = sim_slot(s, in->a); if (!d || !d->count) add(SG_DROPPED, 1); }
    if ((ev & SIM_EV_CRAFTED) && in->craft && in->craft <= RECIPE_N) {
        const Recipe *r = &RECIPES[in->craft - 1];
        add(SG_CRAFTED, r->nout);
        add_item(0, r->out, r->nout);
    }
    if (held) {
        const ItemInfo *t = item_info(held);
        if (ev & (SIM_EV_PLACED | SIM_EV_ATE | SIM_EV_SHOT | SIM_EV_BUCKET | SIM_EV_LIT | SIM_EV_TAMED | SIM_EV_CAUGHT))
            add_item(1, held, 1);
        else if ((ev & (SIM_EV_BROKE | SIM_EV_HIT)) && t && t->uses) add_item(1, held, 1);   /* a tool at work */
        if ((ev & SIM_EV_TOOL_BROKE) && t && t->uses) add_item(2, held, 1);
    }
    if (ev & SIM_EV_DIED) {
        add(SG_DEATHS, 1);
        if (world) { world->life = 0; world->night_ok = 0; }
    }
    if (ev & SIM_EV_CAUGHT) add(SG_FISH, 1);
    if (!(in->held & SIM_PAUSED)) {
        add(SG_TICKS, 1);
        if (world && !(ev & SIM_EV_DIED)) {
            world->life++;
            if (world->life > world->best_life) world->best_life = world->life;
            if (all && world->life > all->best_life) all->best_life = world->life;
        }
        /* how the player moved: Beta's kinds, in the order Beta checks them */
        dx = (int64_t)s->pl.x - p0.x; dy = (int64_t)s->pl.y - p0.y; dz = (int64_t)s->pl.z - p0.z;
        if (!(ev & SIM_EV_DIED) && dx > -FXI(8) && dx < FXI(8) && dy > -FXI(8) && dy < FXI(8) && dz > -FXI(8) && dz < FXI(8)) {
            uint32_t flat = isqrt64((uint64_t)(dx * dx + dz * dz)), all3 = isqrt64((uint64_t)(dx * dx + dy * dy + dz * dz));
            int32_t ex = fx_floor(s->pl.x), ey = fx_floor(s->pl.y), ez = fx_floor(s->pl.z);
            bid_t eye = world_get(w, ex, fx_floor(s->pl.y + EYE_H), ez);
            int ridden = s->riding ? s->mob[(s->riding - 1) % MOB_MAX].kind : ride;
            if (ridden >= 0) {
                if (ridden == MOB_MINECART) add_dist(SG_CART, all3);
                else if (ridden == MOB_BOAT) add_dist(SG_BOAT, all3);
                else if (ridden == MOB_PIG) add_dist(SG_PIG, all3);
            } else if (BLOCKS[eye].liquid == LIQ_WATER) add_dist(SG_DIVE, all3);
            else if (s->pl.in_water == LIQ_WATER) add_dist(SG_SWIM, flat);
            else if (state_base(world_get(w, ex, ey, ez)) == B_LADDER && dy > 0) add_dist(SG_CLIMB, (uint32_t)dy);
            else if (s->pl.flying) add_dist(SG_FLY, flat);
            else {
                add_dist(SG_WALK, flat);
                if (dy < 0 && !s->pl.on_ground && !s->pl.in_water) add_dist(SG_FALL, (uint32_t)-dy);
            }
            if (p0.on_ground && !s->pl.on_ground && s->pl.vy > 0 && in->jump && !s->pl.flying && !s->pl.in_water && !s->riding)
                add(SG_JUMPS, 1);
            if (!IN_NETHER(ex))                         /* records: the deepest point reached in the overworld */
                for (i = 0; i < 2; i++)
                    if (cur[i] && (!cur[i]->has_deepest || ey < cur[i]->deepest)) { cur[i]->deepest = ey; cur[i]->has_deepest = 1; }
        }
        if (world) {                                    /* records: nights lived through, and blocks mined in a day */
            day = s->time / DAY_TICKS;
            if (!world->day_set || day != world->day) {
                if (world->day_set && day > world->day && world->night_ok) {
                    world->nights++;
                    if (all) all->nights++;
                }
                world->day = day; world->day_set = 1; world->day_mined = 0;
                world->night_on = 0; world->night_ok = 0;
            }
            if (bed_time(s->time % DAY_TICKS) && !world->night_on) { world->night_on = 1; world->night_ok = 1; }
        }
    }
    cur[0] = cur[1] = NULL;
    return ev;
}

/* ---- files: one "key=value" a line; lists as "mined.<name>=n" (1.9.8; "mined.<id>=n" before, still read for the
 * blocks). Unknown keys and names are skipped, missing ones stay 0 ---- */
static void put_named(FILE *f, const char *key, item_t it, uint32_t v)
{
    const ItemInfo *t = v ? item_info(it) : NULL;
    if (t) fprintf(f, "%s.%s=%lu\n", key, t->id_name, (unsigned long)v);
}
int stats_save(const Stats *st, const char *path)
{
    char tmp[SAVE_PATH_MAX + 8];
    FILE *f;
    int i, ok;
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (!(f = fopen(tmp, "w"))) return 0;
    fprintf(f, "voxel-x stats 1\n");
    for (i = 0; i < SG_N; i++) if (st->gen[i]) fprintf(f, "%s=%lu\n", KEYS[i], (unsigned long)st->gen[i]);
    for (i = 0; i < STAT_BLOCKS; i++) put_named(f, "mined", (item_t)i, st->mined[i]);
    for (i = 0; i < STAT_ITEMS; i++) {
        put_named(f, "crafted", STAT_ITEM(i), st->crafted[i]);
        put_named(f, "used", STAT_ITEM(i), st->used[i]);
        put_named(f, "broken", STAT_ITEM(i), st->broken[i]);
    }
    for (i = 0; i < STAT_MOBS; i++) if (st->kills[i]) fprintf(f, "kill.%d=%lu\n", i, (unsigned long)st->kills[i]);
    if (st->has_deepest) fprintf(f, "deepest=%ld\n", (long)st->deepest);
    fprintf(f, "best_life=%lu\nnights=%lu\nbest_day=%lu\n", (unsigned long)st->best_life, (unsigned long)st->nights,
            (unsigned long)st->best_day);
    fprintf(f, "life=%lu\nday=%lu\nday_mined=%lu\nday_set=%d\nnight_on=%d\nnight_ok=%d\n", (unsigned long)st->life,
            (unsigned long)st->day, (unsigned long)st->day_mined, st->day_set, st->night_on, st->night_ok);
    ok = !ferror(f);
    if (fclose(f)) ok = 0;
    if (!ok) { remove(tmp); return 0; }
    remove(path);
    return rename(tmp, path) == 0;
}

int stats_load(Stats *st, const char *path)
{
    char line[80];
    FILE *f;
    memset(st, 0, sizeof(*st));
    if (!(f = fopen(path, "r"))) {
        char tmp[SAVE_PATH_MAX + 8];                    /* a save cut short between the remove and the rename */
        snprintf(tmp, sizeof(tmp), "%s.tmp", path);
        if (!(f = fopen(tmp, "r"))) return 0;
    }
    while (fgets(line, sizeof(line), f)) {
        char *eq = strchr(line, '='), *dot;
        unsigned long v;
        long sv;
        int i, id;
        if (!eq) continue;
        *eq = 0;
        v = strtoul(eq + 1, NULL, 10);
        sv = strtol(eq + 1, NULL, 10);
        if ((dot = strchr(line, '.')) != NULL) {
            *dot = 0;
            if (dot[1] >= '0' && dot[1] <= '9') id = atoi(dot + 1);
            else if (line[0] == 'm') {                   /* mined: blocks only (the crop and the item wheat share a name) */
                for (id = B_COUNT - 1; id > 0 && strcmp(BLOCKS[id].id_name, dot + 1); id--) { }
            } else { id = item_from_name(dot + 1); id = id > 0 ? STAT_SLOT(id) : 0; }
            if (id < 0 || (!id && line[0] != 'k')) continue;
            if (!strcmp(line, "mined") && id < STAT_BLOCKS) st->mined[id] = (uint32_t)v;
            else if (!strcmp(line, "crafted") && id < STAT_ITEMS) st->crafted[id] = (uint32_t)v;
            else if (!strcmp(line, "used") && id < STAT_ITEMS) st->used[id] = (uint32_t)v;
            else if (!strcmp(line, "broken") && id < STAT_ITEMS) st->broken[id] = (uint32_t)v;
            else if (!strcmp(line, "kill") && id < STAT_MOBS) st->kills[id] = (uint32_t)v;
            continue;
        }
        for (i = 0; i < SG_N; i++) if (!strcmp(line, KEYS[i])) st->gen[i] = (uint32_t)v;
        if (!strcmp(line, "deepest")) { st->deepest = (int32_t)sv; st->has_deepest = 1; }
        else if (!strcmp(line, "best_life")) st->best_life = (uint32_t)v;
        else if (!strcmp(line, "nights")) st->nights = (uint32_t)v;
        else if (!strcmp(line, "best_day")) st->best_day = (uint32_t)v;
        else if (!strcmp(line, "life")) st->life = (uint32_t)v;
        else if (!strcmp(line, "day")) st->day = (uint32_t)v;
        else if (!strcmp(line, "day_mined")) st->day_mined = (uint32_t)v;
        else if (!strcmp(line, "day_set")) st->day_set = (uint8_t)!!v;
        else if (!strcmp(line, "night_on")) st->night_on = (uint8_t)!!v;
        else if (!strcmp(line, "night_ok")) st->night_ok = (uint8_t)!!v;
    }
    fclose(f);
    return 1;
}
