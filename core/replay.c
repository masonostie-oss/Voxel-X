/* Replay files: Voxel-X start state and SimIn frames inside an ow-core replay file. SPDX-License-Identifier: MIT
 * version 3 (0.4.1): the start state also holds hunger and items on the ground.
 * version 2 (0.4): 16-byte frames; the start state is the whole Sim in its fixed byte form. Item and block ids
 * are stored as numbers, so a replay plays only on a build with the same B_COUNT and I_END. */
#include "core.h"
#include <stdlib.h>
#include <string.h>

#define REPLAY_VERSION 33                   /* 33: 2.1 the start state is as long as its machine's list needs, and a PC keeps more land alive. 32: 2.0 chests are a little smaller than a block. 31: 2.0 spiders that nobody has hit keep away, and nip when cornered. 30: 1.9.8 128 stacks on the ground in the packed state, plain items from 1024. 29: 1.9.8 the Ghost and the Revenant Raider, ectoplasm (27 and 28 are the bars' and the gear's). 26: 1.9 the block entities waiting far away in the header. 25: 1.8 the creatures waiting far away and the herds' columns in the header; sleep, effects, World settings and the grave in the packed state, the Vampire, bats and the Frost Construct, terrain 11. 24: 1.7 terrain 10 and its lands, mycelium and packed ice. 23: 1.6.5 a tall world's tick works from 32 under the player up, monsters in deep caves, items kept under -16. 22: 1.6 tall new worlds (terrain 9), shale ores and bone, worn-out tools kept and repaired. 21: 1.5 the new woods, tree growth, dungeon chests and penned animals. (1.4.1 keeps 20: a recipe's high byte sits in a frame's spare last byte, 0 in 1.4) 20: 1.4 new blocks past 256 and plain items from 512 (the header keeps the low byte of B_COUNT); 19: 1.2.2 high bytes of block entity, update, burnout and lightning heights in the packed state; 18: 1.2 portal ratio, 64 portal pairs and the players list in the packed state; 17: 1.1 portal pairs in the packed state, stews and saddles stack; 16: 0.9.7 difficulty and creatures' falls and breath in the packed state, new blocks, large chests, painting picks and 16-way signs; 15: 0.9.3 the locked chest, torch burnout and falls' sideways speed in the packed state, 32 creature slots; 14: 0.9 new blocks and items, burning, fuses and weather in the packed state; 13: 0.8.3 the packed state holds 1024 block entities (was 64) and the map count; 12: 0.8.1 cocoa beans; 11: 0.8 home and farming; 10: 0.7.3 new wood blocks; 9: 0.7.1 armor in the packed state, new blocks; 8: 0.7 redstone, portals and the Nether; 7: 0.6.1 creature extras, falling blocks; 6: 0.6 creatures, items and terrain; 5: 0.5.1 blocks; 4: 0.5 blocks, block updates in the start state, terrain version used */
#define HDR_FIXED 20
#define HDR_PARK  262144                     /* 1.8.1: room for the waiting creatures (about 1,000, with 1,000 herds);
                                              * 1.9: and about 1,000 block entities (was 65536) */
#define HDR_BYTES (HDR_FIXED + SIM_PACK_BYTES + HDR_PARK)
static size_t hdr_len(int machine) { return HDR_FIXED + sim_pack_bytes(machine) + HDR_PARK; }   /* 2.1 */
static uint8_t *hdr;                    /* 1.2.4: HDR_BYTES from malloc when a replay is first used (about 200 KB) */
static int hdr_room(void) { return hdr || (hdr = (uint8_t *)malloc(HDR_BYTES)) != NULL; }

static void put_simin(uint8_t *o, const SimIn *in)
{
    o[0] = (uint8_t)in->fwd; o[1] = (uint8_t)in->strafe; o[2] = in->jump; o[3] = in->down;
    o[4] = in->held; o[5] = in->press; o[6] = in->sel; o[7] = in->craft;
    ow_w16(o + 8, in->yaw); ow_w16(o + 10, (uint16_t)in->pitch);
    o[12] = in->op; o[13] = in->a; o[14] = in->b; o[15] = (uint8_t)(in->craft >> 8);   /* 1.4.1: the recipe's high byte */
}

static void get_simin(const uint8_t *o, SimIn *in)
{
    memset(in, 0, sizeof(*in));
    in->fwd = (int8_t)o[0]; in->strafe = (int8_t)o[1]; in->jump = o[2]; in->down = o[3];
    in->held = o[4]; in->press = o[5]; in->sel = o[6]; in->craft = (uint16_t)(o[7] | o[15] << 8);
    in->yaw = (uint16_t)ow_r16(o + 8); in->pitch = (int16_t)ow_r16(o + 10);
    in->op = o[12]; in->a = o[13]; in->b = o[14];
}

int rec_start(Recorder *r, const char *path, uint64_t seed, uint16_t gen_version, const Sim *s, const Park *park)
{
    if (!hdr_room()) return 0;
    memset(hdr, 0, HDR_BYTES);
    memcpy(hdr, "OREP", 4);
    ow_w16(hdr + 4, REPLAY_VERSION); hdr[6] = (uint8_t)(s->creative | s->machine << 4); hdr[7] = (uint8_t)(B_COUNT & 255);
    ow_w64(hdr + 8, seed); ow_w16(hdr + 16, gen_version); ow_w16(hdr + 18, I_END);
    sim_pack(s, hdr + HDR_FIXED);
    if (park && park_write(park, NULL) > HDR_PARK) return 0;   /* 1.8.1: too many to replay */
    if (park) park_write(park, hdr + HDR_FIXED + sim_pack_bytes(s->machine));
    return ow_rec_start(&r->o, path, SIMIN_BYTES, hdr, hdr_len(s->machine));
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

/* 0.7.5: the same check in steps, so a screen can show progress while it runs */
int replay_begin(ReplayRun *r, World *w, const char *path)
{
    uint8_t first[8];
    FILE *f;
    int m;
    memset(r, 0, sizeof(*r));
    if (!hdr_room() || !(f = fopen(path, "rb"))) return 0;
    m = fread(first, 1, 8, f) == 8 && !memcmp(first, "OREP", 4) && ow_r16(first + 4) == REPLAY_VERSION ? first[6] >> 4 : OW_MACHINES;
    fclose(f);
    if (m >= OW_MACHINES) return 0;
#ifdef OW_ONE_MACHINE
    if (!ow_same_rules(m, OW_ONE_MACHINE)) return 0;   /* 2.0.1: made where more goes on at once */
#endif
    if (!ow_play_open(&r->pl, path, SIMIN_BYTES, hdr, hdr_len(m))) return 0;
    if (memcmp(hdr, "OREP", 4) || ow_r16(hdr + 4) != REPLAY_VERSION || hdr[7] != (B_COUNT & 255)
        || ow_r16(hdr + 16) < 1 || ow_r16(hdr + 16) > GEN_VERSION || ow_r16(hdr + 18) != I_END) {
        ow_play_close(&r->pl); return 0;
    }
    sim_unpack_as(&r->s, hdr + HDR_FIXED, m);          /* 2.0.1: by the list it was made by */
    r->t0 = r->s.ticks;
    world_reset(w, ow_r64(hdr + 8), NULL);
    park_read(&w->park, hdr + HDR_FIXED + sim_pack_bytes(m), HDR_PARK);   /* 1.8.1: none in a header from tests */
    w->gen = (uint16_t)ow_r16(hdr + 16);              /* the terrain the recording was made in */
    r->open = 1;
    return 1;
}

int replay_step(ReplayRun *r, World *w, int max_ticks)
{
    while (r->open && max_ticks-- > 0) {
        SimIn in;
        if (r->k >= r->n) {
            r->n = ow_play_next(&r->pl);
            r->k = 0;
            if (r->n <= 0) { r->open = 0; r->ended = 1; ow_play_close(&r->pl); break; }
        }
        get_simin(r->pl.chunk + r->k * SIMIN_BYTES, &in);
        r->k++;
        world_set_center(w, floor_shift(fx_floor(r->s.who[0].pl.x), 4), floor_shift(fx_floor(r->s.who[0].pl.z), 4));
        while (world_stream(w, 1)) { }
        if (sim_step(w, &r->s, &in) & SIM_EV_STALL) { r->open = 0; ow_play_close(&r->pl); break; }
    }
    return r->open;
}

int replay_end(ReplayRun *r, uint32_t *digest, uint32_t *ticks, int *complete)
{
    if (r->open) { r->open = 0; ow_play_close(&r->pl); }
    *ticks = r->s.ticks - r->t0;
    *digest = sim_digest(&r->s);
    *complete = r->ended && r->pl.complete;
    if (!r->ended) return 0;                           /* stopped early or stalled */
    return r->pl.complete && (r->pl.digest != *digest || r->pl.frames != *ticks) ? -1 : 1;
}

int replay_run(World *w, const char *path, uint32_t *digest, uint32_t *ticks, int *complete)
{
    ReplayRun *r = (ReplayRun *)malloc(sizeof(ReplayRun));   /* 1.2.4: from malloc (about 200 KB), not in the program */
    int ok;
    *complete = 0; *digest = 0; *ticks = 0;
    if (!r) return 0;
    if (!replay_begin(r, w, path)) { free(r); return 0; }
    while (replay_step(r, w, 1 << 30)) { }
    ok = replay_end(r, digest, ticks, complete);
    free(r);
    return ok;
}
