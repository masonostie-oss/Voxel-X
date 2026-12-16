/* Replay files: Voxel-X start state and SimIn frames inside an ow-core replay file. SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

#define HDR_BYTES (20 + 32 + 1 + 2 * B_COUNT)

static void put_simin(uint8_t *o, const SimIn *in)
{
    o[0] = (uint8_t)in->fwd; o[1] = (uint8_t)in->strafe; o[2] = in->jump; o[3] = in->down;
    o[4] = in->held; o[5] = in->press; o[6] = in->sel; o[7] = in->craft;
    ow_w16(o + 8, in->yaw); ow_w16(o + 10, (uint16_t)in->pitch);
}

static void get_simin(const uint8_t *o, SimIn *in)
{
    in->fwd = (int8_t)o[0]; in->strafe = (int8_t)o[1]; in->jump = o[2]; in->down = o[3];
    in->held = o[4]; in->press = o[5]; in->sel = o[6]; in->craft = o[7];
    in->yaw = (uint16_t)ow_r16(o + 8); in->pitch = (int16_t)ow_r16(o + 10);
}

int rec_start(Recorder *r, const char *path, uint64_t seed, uint16_t gen_version, const Sim *s)
{
    uint8_t h[HDR_BYTES];
    int i;
    memset(h, 0, sizeof(h));
    memcpy(h, "OREP", 4);
    ow_w16(h + 4, 1); h[6] = s->creative; h[7] = B_COUNT;
    ow_w64(h + 8, seed); ow_w16(h + 16, gen_version);
    ow_w32(h + 20, (uint32_t)s->pl.x); ow_w32(h + 24, (uint32_t)s->pl.y); ow_w32(h + 28, (uint32_t)s->pl.z);
    ow_w32(h + 32, (uint32_t)s->pl.vx); ow_w32(h + 36, (uint32_t)s->pl.vy); ow_w32(h + 40, (uint32_t)s->pl.vz);
    ow_w16(h + 44, s->pl.yaw); ow_w16(h + 46, (uint16_t)s->pl.pitch);
    h[48] = (uint8_t)(s->pl.on_ground | (s->pl.in_water << 1) | (s->pl.flying << 2));
    h[50] = (uint8_t)s->break_wait; h[51] = (uint8_t)s->place_wait;
    h[52] = s->inv.sel;
    for (i = 0; i < B_COUNT; i++) ow_w16(h + 53 + 2 * i, s->inv.count[i]);
    return ow_rec_start(&r->o, path, SIMIN_BYTES, h, sizeof(h));
}

void rec_tick(Recorder *r, const SimIn *in)
{
    uint8_t f[SIMIN_BYTES];
    put_simin(f, in);
    ow_rec_frame(&r->o, f);
}

int rec_finish(Recorder *r, const Sim *end)
{
    return ow_rec_finish(&r->o, sim_digest(end));
}

int replay_run(World *w, const char *path, uint32_t *digest, uint32_t *ticks, int *complete)
{
    uint8_t h[HDR_BYTES];
    OwPlayer pl;
    Sim s;
    int i, n;
    *complete = 0; *digest = 0; *ticks = 0;
    if (!ow_play_open(&pl, path, SIMIN_BYTES, h, sizeof(h))) return 0;
    if (memcmp(h, "OREP", 4) || ow_r16(h + 4) != 1 || h[7] != B_COUNT || ow_r16(h + 16) != GEN_VERSION) {
        ow_play_close(&pl); return 0;
    }
    sim_init(&s, h[6]);
    s.pl.x = (fx32)ow_r32(h + 20); s.pl.y = (fx32)ow_r32(h + 24); s.pl.z = (fx32)ow_r32(h + 28);
    s.pl.vx = (fx32)ow_r32(h + 32); s.pl.vy = (fx32)ow_r32(h + 36); s.pl.vz = (fx32)ow_r32(h + 40);
    s.pl.yaw = (uint16_t)ow_r16(h + 44); s.pl.pitch = (int16_t)ow_r16(h + 46);
    s.pl.on_ground = h[48] & 1; s.pl.in_water = (h[48] >> 1) & 1; s.pl.flying = (h[48] >> 2) & 1;
    s.break_wait = (int8_t)h[50]; s.place_wait = (int8_t)h[51];
    s.inv.sel = h[52];
    for (i = 0; i < B_COUNT; i++) s.inv.count[i] = (uint16_t)ow_r16(h + 53 + 2 * i);
    world_reset(w, ow_r64(h + 8), NULL);

    while ((n = ow_play_next(&pl)) > 0) {
        int k;
        for (k = 0; k < n; k++) {
            SimIn in;
            get_simin(pl.chunk + k * SIMIN_BYTES, &in);
            world_set_center(w, floor_shift(fx_floor(s.pl.x), 4), floor_shift(fx_floor(s.pl.z), 4));
            while (world_stream(w, 1)) { }
            if (sim_step(w, &s, &in) & SIM_EV_STALL) { ow_play_close(&pl); return 0; }
        }
    }
    ow_play_close(&pl);
    *ticks = s.ticks;
    *digest = sim_digest(&s);
    *complete = pl.complete;
    return pl.complete && (pl.digest != *digest || pl.frames != s.ticks) ? -1 : 1;
}
