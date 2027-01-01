/* 0.9: weather, as in Beta 1.7.3: rain (snow in snowy lands, nothing in deserts), thunder and lightning.
 * The spells are timed by a hash of the world seed and the time, never the run's random numbers, so a run
 * with no weather in it keeps its digest. SPDX-License-Identifier: MIT */
#include "sim_int.h"

#define FIRST_WINDOW 180000u          /* the world's first clear spell ends somewhere in each such stretch of time */
#define BOLT_TICKS   12               /* how long a strike flashes */

static uint32_t whash(uint64_t seed, uint32_t a, uint32_t b)
{
    uint32_t h = (uint32_t)seed * 0x9E3779B1u ^ (uint32_t)(seed >> 32) * 0x85EBCA77u ^ a * 0xC2B2AE3Du ^ b * 0x27D4EB2Fu;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return h;
}

/* Beta's spells: clear (and no thunder) 12,000 to 180,000 ticks; rain 12,000 to 24,000; thunder 3,600 to 15,600 */
static uint32_t spell_len(int on, int thunder, uint32_t h)
{
    if (!on) return 12000u + h % 168000u;
    return thunder ? 3600u + h % 12000u : 12000u + h % 12000u;
}

/* end 0: still the world's first clear spell, which keeps no state: in each 180,000-tick stretch it may end at a
 * time the seed picks (in the first stretch exactly as Beta's first spell would). Loading an older world or
 * sleeping past that time just waits for the next stretch */
static int spell_tick(const World *w, Sim *s, uint32_t *end, uint8_t *on, int thunder)
{
    uint32_t salt = thunder ? 0x7404DE00u : 0x5A140000u, h;
    if (!*end) {
        uint32_t n = s->time / FIRST_WINDOW;
        if (s->time != n * FIRST_WINDOW + 12000u + whash(w->seed, n, salt ^ 1u) % 168000u) return 0;
    } else if ((int32_t)(s->time - *end) < 0) return 0;
    *on = (uint8_t)!*on;
    h = whash(w->seed, s->time, salt);
    *end = s->time + spell_len(*on, thunder, h);
    if (!*end) *end = 1;
    return 1;
}

/* how much the sky is dimmed now: Beta takes 5/16 of the daylight away in rain, and as much again in a thunderstorm
 * (3 levels by day in rain, 5 in a thunderstorm) */
int sim_sky_dark(const Sim *s)
{
    int d = sky_dark(s->time), lit = (11 - d) * 256;
    if (s->raining) lit = lit * 11 / 16;
    if (s->raining && s->thundering) lit = lit * 11 / 16;
    return 11 - (lit + 255) / 256;
}

/* as in Beta, the bed works once the sky is dim enough: at night, or in a thunderstorm */
int sim_bed_time(const Sim *s) { return sim_sky_dark(s) >= 4; }

int sim_rain_at(const World *w, const Sim *s, int32_t x, int32_t y, int32_t z)
{
    int b;
    if (!s->raining || IN_NETHER(x) || y < W_Y0(w) || y >= W_Y1(w)) return 0;
    for (y++; y < W_Y1(w); y++) {
        bid_t id = world_get(w, x, y, z);
        if (BLOCKS[id].solid || BLOCKS[id].liquid) return 0;
    }
    b = gen_biome_at(w->seed, w->gen, x, z);   /* 0.9.5: any terrain version's biomes */
    return biome_dry(b) ? 0 : biome_snowy(b) ? 2 : 1;
}

/* the highest block that stops rain (solid or liquid) in a column, one below the world's floor for none */
static int32_t rain_top(const World *w, int32_t x, int32_t z)
{
    int32_t y;
    for (y = W_Y1(w) - 1; y >= W_Y0(w); y--) {
        bid_t id = world_get(w, x, y, z);
        if (BLOCKS[id].solid || BLOCKS[id].liquid) return y;
    }
    return W_Y0(w) - 1;
}

/* Beta: in snowy lands, while it snows, one column in 16 chunks' worth a tick gets thin snow on top of solid ground
 * (or leaves, not ice), or its still water freezes. Here: each of the 3 x 3 chunks, one tick in 16 */
static void snow_tick(World *w, Sim *s)
{
    int c, land = LIM(s, land), n = 2 * land + 1;
    for (c = 0; c < n * n; c++) {
        uint32_t h = whash(w->seed, s->time, 0x5E0A0000u + (uint32_t)c);
        int32_t x, z, y;
        bid_t top, up;
        if (h & 15) continue;
        x = (s->area_cx - land + c % n) * 16 + (int32_t)((h >> 4) & 15);
        z = (s->area_cz - land + c / n) * 16 + (int32_t)((h >> 8) & 15);
        if (!biome_snowy(gen_biome_at(w->seed, w->gen, x, z))) continue;   /* 0.9.5 */
        y = rain_top(w, x, z);
        if (y < W_Y0(w) || y + 1 >= W_Y1(w) || (world_light(w, x, y + 1, z) & 15) >= 10) continue;
        top = world_get(w, x, y, z);
        up = world_get(w, x, y + 1, z);
        if (BLOCKS[top].liquid == LIQ_WATER && BLOCKS[top].level == 0) { sim_set_block(w, s, x, y, z, B_ICE); continue; }
        if (up != B_AIR || !sim_snow_holds(top)) continue;   /* 0.9.4: the same rule that keeps it there */
        if (sim_set_block(w, s, x, y + 1, z, B_SNOW_LAYER) && top == B_GRASS)
            sim_set_block(w, s, x, y, z, (bid_t)state_with(B_GRASS, "snowy=true"));
    }
}

/* Beta strikes about once in 100,000 ticks per loaded chunk, so a strike every few seconds somewhere in its view
 * of about 400 chunks. Only the 3 x 3 chunks around the player are worked here, so the odds are per tick for that
 * whole area: one in 300, about every 15 seconds. A strike needs rain falling there (not snow, not desert) */
static uint32_t lightning_tick(World *w, Sim *s)
{
    uint32_t h = whash(w->seed, s->time, 0xB0170000u), ev = 0;
    int32_t x, z, y, land = LIM(s, land), wide = (2 * land + 1) * 16 - 2;
    if (h % BOLT_ODDS) return 0;
    h = whash(w->seed, s->time, 0xB0171111u);
    x = (s->area_cx - land) * 16 + 1 + (int32_t)(h % (uint32_t)wide);
    z = (s->area_cz - land) * 16 + 1 + (int32_t)((h >> 8) % (uint32_t)wide);
    y = rain_top(w, x, z) + 1;
    if (y <= W_Y0(w) || y >= W_Y1(w) || sim_rain_at(w, s, x, y, z) != 1) return 0;
    s->bolt = BOLT_TICKS; s->bolt_x = x; s->bolt_y = (int16_t)y; s->bolt_z = z;
    sim_sound(s, SND_THUNDER, x, y, z, 0);            /* 0.9.1: heard far off */
    s->hash = sim_mix(sim_mix(sim_mix(s->hash, 0xB0170000u), (uint32_t)x), (uint32_t)z | ((uint32_t)y << 24));
    if (world_get(w, x, y, z) == B_AIR && BLOCKS[world_get(w, x, y - 1, z)].solid && !BLOCKS[world_get(w, x, y - 1, z)].liquid)
        sim_set_block(w, s, x, y, z, B_FIRE);         /* the fire part decides what it does next */
    ev |= mob_lightning(s, FXI(x) + 2048, FXI(y), FXI(z) + 2048);
    return ev;
}

uint32_t weather_tick(World *w, Sim *s)
{
    uint32_t ev = 0;
    if (!s->rules[RULE_WEATHER]) {                      /* 1.8.3: World settings: always fair */
        if (s->raining || s->thundering) { s->raining = s->thundering = 0; s->hash = sim_mix(s->hash, 0x5A14FFFFu); }
        if (s->bolt) s->bolt--;
        return 0;
    }
    if (spell_tick(w, s, &s->rain_end, &s->raining, 0)) s->hash = sim_mix(s->hash, 0x5A140000u | s->raining);
    if (spell_tick(w, s, &s->thunder_end, &s->thundering, 1)) s->hash = sim_mix(s->hash, 0x7404DE00u | s->thundering);
    if (s->bolt) s->bolt--;
    if (!s->raining || IN_NETHER(fx_floor(HOST(s)->pl.x))) return 0;
    snow_tick(w, s);
    if (s->thundering) ev |= lightning_tick(w, s);
    return ev;
}

/* Beta: waking from a night's sleep ends the rain and the thunder, and both start new clear spells */
void weather_clear(const World *w, Sim *s)
{
    if (!s->raining && !s->thundering) return;        /* nothing to end (and a world still in its first spell keeps no state) */
    s->raining = s->thundering = 0;
    s->rain_end = s->time + spell_len(0, 0, whash(w->seed, s->time, 0x5A140002u));
    s->thunder_end = s->time + spell_len(0, 1, whash(w->seed, s->time, 0x7404DE02u));
    if (!s->rain_end) s->rain_end = 1;
    if (!s->thunder_end) s->thunder_end = 1;
    s->hash = sim_mix(s->hash, 0x5A14C1EAu);
}

/* for tests and the debug screen: start or stop rain and thunder now; their spells run from here */
void weather_set(const World *w, Sim *s, int rain, int thunder)
{
    s->raining = (uint8_t)!!rain;
    s->thundering = (uint8_t)!!thunder;
    s->rain_end = s->time + spell_len(s->raining, 0, whash(w->seed, s->time, 0x5A140003u));
    s->thunder_end = s->time + spell_len(s->thundering, 1, whash(w->seed, s->time, 0x7404DE03u));
    if (!s->rain_end) s->rain_end = 1;
    if (!s->thunder_end) s->thunder_end = 1;
}
