/* Replay files: Voxel-X start state and SimIn frames inside an ow-core replay file. SPDX-License-Identifier: MIT
 * version 3 (0.4.1): the start state also holds hunger and items on the ground.
 * version 2 (0.4): 16-byte frames; the start state is the whole Sim in its fixed byte form. Item and block ids
 * are stored as numbers, so a replay plays only on a build with the same B_COUNT and I_END. */
#include "core.h"
#include <string.h>

#define REPLAY_VERSION 10                   /* 10: 0.7.3 new wood blocks; 9: 0.7.1 armor in the packed state, new blocks; 8: 0.7 redstone, portals and the Nether; 7: 0.6.1 creature extras, falling blocks; 6: 0.6 creatures, items and terrain; 5: 0.5.1 blocks; 4: 0.5 blocks, block updates in the start state, terrain version used */
#define HDR_FIXED 20
#define HDR_BYTES (HDR_FIXED + SIM_PACK_BYTES)
static uint8_t hdr[HDR_BYTES];

static void put_simin(uint8_t *o, const SimIn *in)
{
    o[0] = (uint8_t)in->fwd; o[1] = (uint8_t)in->strafe; o[2] = in->jump; o[3] = in->down;
    o[4] = in->held; o[5] = in->press; o[6] = in->sel; o[7] = in->craft;
    ow_w16(o + 8, in->yaw); ow_w16(o + 10, (uint16_t)in->pitch);
    o[12] = in->op; o[13] = in->a; o[14] = in->b; o[15] = 0;
}

static void get_simin(const uint8_t *o, SimIn *in)
{
    memset(in, 0, sizeof(*in));
    in->fwd = (int8_t)o[0]; in->strafe = (int8_t)o[1]; in->jump = o[2]; in->down = o[3];
    in->held = o[4]; in->press = o[5]; in->sel = o[6]; in->craft = o[7];
    in->yaw = (uint16_t)ow_r16(o + 8); in->pitch = (int16_t)ow_r16(o + 10);
    in->op = o[12]; in->a = o[13]; in->b = o[14];
}

int rec_start(Recorder *r, const char *path, uint64_t seed, uint16_t gen_version, const Sim *s)
{
    memset(hdr, 0, sizeof(hdr));
    memcpy(hdr, "OREP", 4);
    ow_w16(hdr + 4, REPLAY_VERSION); hdr[6] = s->creative; hdr[7] = B_COUNT;
    ow_w64(hdr + 8, seed); ow_w16(hdr + 16, gen_version); ow_w16(hdr + 18, I_END);
    sim_pack(s, hdr + HDR_FIXED);
    return ow_rec_start(&r->o, path, SIMIN_BYTES, hdr, sizeof(hdr));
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
    static Sim s;
    OwPlayer pl;
    uint32_t t0;
    int n;
    *complete = 0; *digest = 0; *ticks = 0;
    if (!ow_play_open(&pl, path, SIMIN_BYTES, hdr, sizeof(hdr))) return 0;
    if (memcmp(hdr, "OREP", 4) || ow_r16(hdr + 4) != REPLAY_VERSION || hdr[7] != B_COUNT
        || ow_r16(hdr + 16) < 1 || ow_r16(hdr + 16) > GEN_VERSION || ow_r16(hdr + 18) != I_END) {
        ow_play_close(&pl); return 0;
    }
    sim_unpack(&s, hdr + HDR_FIXED);
    t0 = s.ticks;
    world_reset(w, ow_r64(hdr + 8), NULL);
    w->gen = (uint16_t)ow_r16(hdr + 16);              /* the terrain the recording was made in */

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
    *ticks = s.ticks - t0;
    *digest = sim_digest(&s);
    *complete = pl.complete;
    return pl.complete && (pl.digest != *digest || pl.frames != *ticks) ? -1 : 1;
}
