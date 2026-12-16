/* The simulation step: one 50 ms tick, driven only by a SimIn record. SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

static uint32_t mix32(uint32_t crc, uint32_t v)
{
    uint8_t b[4];
    b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); b[2] = (uint8_t)(v >> 16); b[3] = (uint8_t)(v >> 24);
    return ow_crc32(crc, b, 4);
}

void sim_init(Sim *s, int creative)
{
    memset(s, 0, sizeof(*s));
    s->creative = (uint8_t)creative;
}

int sim_ready(const World *w, const Sim *s)
{
    int32_t cx = floor_shift(fx_floor(s->pl.x), 4), cz = floor_shift(fx_floor(s->pl.z), 4);
    int dx, dz;
    for (dz = -1; dz <= 1; dz++) for (dx = -1; dx <= 1; dx++)
        if (!world_column(w, cx + dx, cz + dz)) return 0;
    return 1;
}

static uint32_t do_break(World *w, Sim *s)
{
    RayHit r = player_raycast(w, &s->pl);
    bid_t id;
    if (!r.hit) return 0;
    id = world_get(w, r.x, r.y, r.z);
    if (id == B_BEDROCK) return 0;
    if (!world_set(w, r.x, r.y, r.z, B_AIR)) return 0;
    s->hash = mix32(mix32(mix32(mix32(s->hash, (uint32_t)r.x), (uint32_t)r.y), (uint32_t)r.z), B_AIR);
    if (!s->creative) {
        bid_t d = BLOCKS[id].drop;
        if (d != B_AIR && s->inv.count[d] < 999) s->inv.count[d]++;
    }
    return SIM_EV_BROKE;
}

static uint32_t do_place(World *w, Sim *s)
{
    RayHit r = player_raycast(w, &s->pl);
    bid_t id = HOTBAR[s->inv.sel % HOTBAR_N], there;
    if (!r.hit) return 0;
    if (!s->creative && !s->inv.count[id]) return SIM_EV_NO_ITEM;
    there = world_get(w, r.px, r.py, r.pz);
    if (there != B_AIR && there != B_WATER) return 0;
    if (BLOCKS[id].solid && player_overlaps_block(&s->pl, r.px, r.py, r.pz)) return 0;
    if (!world_set(w, r.px, r.py, r.pz, id)) return 0;
    s->hash = mix32(mix32(mix32(mix32(s->hash, (uint32_t)r.px), (uint32_t)r.py), (uint32_t)r.pz), id);
    if (!s->creative) s->inv.count[id]--;
    return SIM_EV_PLACED;
}

/* click on the press tick, then repeat every few ticks while held */
static int want(uint8_t bit, const SimIn *in, int8_t *wait)
{
    if (in->press & bit) { *wait = 6; return 1; }
    if (in->held & bit) {
        if (--*wait <= 0) { *wait = 5; return 1; }
        return 0;
    }
    *wait = 0;
    return 0;
}

uint32_t sim_step(World *w, Sim *s, const SimIn *in)
{
    uint32_t ev = 0;
    TickInput t;
    int pitch;
    if (!(in->held & SIM_PAUSED) && !sim_ready(w, s)) return SIM_EV_STALL;

    s->pl.yaw = in->yaw;
    pitch = in->pitch;
    if (pitch > PITCH_MAX) pitch = PITCH_MAX;
    if (pitch < -PITCH_MAX) pitch = -PITCH_MAX;
    s->pl.pitch = (int16_t)pitch;
    s->inv.sel = (uint8_t)(in->sel % HOTBAR_N);

    if ((in->press & SIM_FLY) && s->creative) {
        s->pl.flying = !s->pl.flying;
        s->pl.vy = 0;
        ev |= s->pl.flying ? SIM_EV_FLY_ON : SIM_EV_FLY_OFF;
    }
    if (in->craft) {
        if (in->craft <= RECIPE_N && craft(&s->inv, in->craft - 1)) ev |= SIM_EV_CRAFTED;
        else ev |= SIM_EV_CRAFT_FAIL;
    }

    if (in->held & SIM_PAUSED) { s->ticks++; return ev; }

    t.fwd = in->fwd; t.strafe = in->strafe; t.jump = in->jump; t.down = in->down;
    player_tick(w, &s->pl, &t);
    if (want(SIM_BREAK, in, &s->break_wait)) ev |= do_break(w, s);
    if (want(SIM_PLACE, in, &s->place_wait)) ev |= do_place(w, s);

    s->ticks++;
    s->hash = mix32(mix32(mix32(s->hash, (uint32_t)s->pl.x), (uint32_t)s->pl.y), (uint32_t)s->pl.z);
    return ev;
}

uint32_t sim_digest(const Sim *s)
{
    uint32_t h = mix32(s->hash, s->ticks);
    int i;
    h = mix32(mix32(mix32(h, (uint32_t)s->pl.vx), (uint32_t)s->pl.vy), (uint32_t)s->pl.vz);
    h = mix32(h, (uint32_t)s->pl.yaw | ((uint32_t)(uint16_t)s->pl.pitch << 16));
    h = mix32(h, (uint32_t)s->pl.on_ground | ((uint32_t)s->pl.in_water << 8) | ((uint32_t)s->pl.flying << 16));
    h = mix32(h, s->inv.sel);
    for (i = 0; i < B_COUNT; i++) h = mix32(h, s->inv.count[i]);
    return h;
}

uint32_t sim_scripted(World *w, const char *record_to)
{
    Recorder rec;
    int recording = 0;
    Sim s;
    SimIn in;
    uint32_t rng = 777;
    int t, i, lamp = 0;
    memset(&in, 0, sizeof(in));
    sim_init(&s, 0);
    world_reset(w, 0x0571E5EEDull, NULL);
    for (i = 0; i < HOTBAR_N; i++) if (HOTBAR[i] == B_LAMP) lamp = i;
    s.pl.x = FXI(8); s.pl.z = FXI(8); s.pl.y = FXI(gen_height(w->seed, 8, 8) + 2);
    s.inv.count[B_LAMP] = 20;
    in.sel = (uint8_t)lamp;
    if (record_to) recording = rec_start(&rec, record_to, w->seed, GEN_VERSION, &s);
    for (t = 0; t < 800; t++) {
        if (t % 40 == 0) {
            rng = rng * 1103515245u + 12345u;
            in.fwd = 1;
            in.strafe = (int8_t)((int)((rng >> 16) % 3) - 1);
            in.jump = (uint8_t)((rng >> 20) & 1);
        }
        in.yaw = (uint16_t)(in.yaw + 450);
        in.pitch = -9000;
        in.held = 0;
        in.press = (uint8_t)(t % 25 == 10 ? (t % 50 == 10 ? SIM_BREAK : SIM_PLACE) : 0);
        if (t % 97 == 50) in.held = SIM_PLACE;                 /* a held button exercises auto repeat */
        world_set_center(w, floor_shift(fx_floor(s.pl.x), 4), floor_shift(fx_floor(s.pl.z), 4));
        while (world_stream(w, 1)) { }
        if (!(sim_step(w, &s, &in) & SIM_EV_STALL) && recording) rec_tick(&rec, &in);
    }
    if (recording) rec_finish(&rec, &s);
    return sim_digest(&s);
}

uint32_t sim_selftest(World *w) { return sim_scripted(w, NULL); }
