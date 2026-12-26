/* Determinism self-check: the same number must come out on every platform.
 * Generates terrain, lights it, walks a scripted player for 600 ticks while digging
 * and building, then hashes the result. SPDX-License-Identifier: MIT */
#include "core.h"

static uint32_t mix32(uint32_t crc, uint32_t v)
{
    uint8_t b[4];
    b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); b[2] = (uint8_t)(v >> 16); b[3] = (uint8_t)(v >> 24);
    return ow_crc32(crc, b, 4);
}

uint32_t core_check(World *w)
{
    static bid_t sb[SEC_CELLS];               /* 1.6.1: a section unpacked, to sum it as before */
    static uint8_t sl[SEC_CELLS];
    uint32_t h = 0, rng = 12345;
    Player p = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    TickInput in = { 0, 0, 0, 0, 0 };
    int t, dx, dz, sy;

    world_reset(w, 0x0571E5EEDull, NULL);
    while (world_stream(w, 1)) { }
    p.x = FXI(8); p.z = FXI(8); p.y = FXI(gen_height(w->seed, 8, 8) + 2);

    for (t = 0; t < 600; t++) {
        if (t % 40 == 0) {
            rng = rng * 1103515245u + 12345u;
            in.fwd = 1;
            in.strafe = (int8_t)((int)((rng >> 16) % 3) - 1);
            in.jump = (uint8_t)((rng >> 20) & 1);
        }
        p.yaw = (uint16_t)(p.yaw + 450);                  /* walk in circles */
        p.pitch = -9000;
        player_tick(w, &p, &in);
        if (t % 25 == 10) {
            RayHit r = player_raycast(w, &p);
            if (r.hit) {
                if (t % 50 == 10) world_set(w, r.x, r.y, r.z, B_AIR);
                else if (!player_overlaps_block(&p, r.px, r.py, r.pz))
                    world_set(w, r.px, r.py, r.pz, B_LAMP);
            }
        }
        h = mix32(h, (uint32_t)p.x);
        h = mix32(h, (uint32_t)p.y);
        h = mix32(h, (uint32_t)p.z);
    }
    for (dz = -1; dz <= 1; dz++) for (dx = -1; dx <= 1; dx++) {
        Column *c = world_column(w, dx, dz);
        if (c) for (sy = W_SY0(w); sy < W_SY1(w); sy++) { sec_unpack(&c->sec[sy]->s, sb); h = ov_crc32_blocks(h, sb); }   /* 1.6.1 */
    }
    {
        Column *c = world_column(w, 0, 0);
        if (c) for (sy = W_SY0(w); sy < W_SY1(w); sy++) { sec_light_unpack(&c->sec[sy]->s, sl); h = ow_crc32(h, sl, SEC_CELLS); }
    }
    return h;
}
