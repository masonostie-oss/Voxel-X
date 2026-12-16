/* Replay files: the start state plus the SimIn of every tick, with a checked trailer. SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

static void p16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void p32(uint8_t *p, uint32_t v) { p16(p, v); p16(p + 2, v >> 16); }
static uint32_t g16(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
static uint32_t g32(const uint8_t *p) { return g16(p) | (g16(p + 2) << 16); }

#define HDR_BYTES (20 + 32 + 1 + 2 * B_COUNT)

static void put_simin(uint8_t *o, const SimIn *in)
{
    o[0] = (uint8_t)in->fwd; o[1] = (uint8_t)in->strafe; o[2] = in->jump; o[3] = in->down;
    o[4] = in->held; o[5] = in->press; o[6] = in->sel; o[7] = in->craft;
    p16(o + 8, in->yaw); p16(o + 10, (uint16_t)in->pitch);
}

static void get_simin(const uint8_t *o, SimIn *in)
{
    in->fwd = (int8_t)o[0]; in->strafe = (int8_t)o[1]; in->jump = o[2]; in->down = o[3];
    in->held = o[4]; in->press = o[5]; in->sel = o[6]; in->craft = o[7];
    in->yaw = (uint16_t)g16(o + 8); in->pitch = (int16_t)g16(o + 10);
}

static int out(Recorder *r, const void *d, size_t n)
{
    if (!r->f || !r->ok) return 0;
    r->crc = ov_crc32(r->crc, d, n);
    if (fwrite(d, 1, n, r->f) != n) r->ok = 0;
    return r->ok;
}

int rec_start(Recorder *r, const char *path, uint64_t seed, uint16_t gen_version, const Sim *s)
{
    uint8_t h[HDR_BYTES];
    int i;
    memset(r, 0, sizeof(*r));
    memset(h, 0, sizeof(h));
    r->f = fopen(path, "wb");
    if (!r->f) return 0;
    r->ok = 1;
    memcpy(h, "OREP", 4);
    p16(h + 4, 1); h[6] = s->creative; h[7] = B_COUNT;
    p32(h + 8, (uint32_t)seed); p32(h + 12, (uint32_t)(seed >> 32)); p16(h + 16, gen_version);
    p32(h + 20, (uint32_t)s->pl.x); p32(h + 24, (uint32_t)s->pl.y); p32(h + 28, (uint32_t)s->pl.z);
    p32(h + 32, (uint32_t)s->pl.vx); p32(h + 36, (uint32_t)s->pl.vy); p32(h + 40, (uint32_t)s->pl.vz);
    p16(h + 44, s->pl.yaw); p16(h + 46, (uint16_t)s->pl.pitch);
    h[48] = (uint8_t)(s->pl.on_ground | (s->pl.in_water << 1) | (s->pl.flying << 2));
    h[50] = (uint8_t)s->break_wait; h[51] = (uint8_t)s->place_wait;
    h[52] = s->inv.sel;
    for (i = 0; i < B_COUNT; i++) p16(h + 53 + 2 * i, s->inv.count[i]);
    return out(r, h, sizeof(h));
}

static void flush(Recorder *r)
{
    if (!r->n) return;
    r->buf[0] = (uint8_t)r->n;
    out(r, r->buf, 1 + (size_t)r->n * SIMIN_BYTES);
    r->n = 0;
}

void rec_tick(Recorder *r, const SimIn *in)
{
    if (!r->f) return;
    put_simin(r->buf + 1 + r->n * SIMIN_BYTES, in);
    r->ticks++;
    if (++r->n == 64) flush(r);
}

int rec_finish(Recorder *r, const Sim *end)
{
    uint8_t t[9], c[4];
    int ok;
    if (!r->f) return 0;
    flush(r);
    t[0] = 0; p32(t + 1, r->ticks); p32(t + 5, sim_digest(end));
    out(r, t, sizeof(t));
    p32(c, r->crc);
    if (r->ok && fwrite(c, 1, 4, r->f) != 4) r->ok = 0;
    ok = r->ok && fclose(r->f) == 0;
    if (!r->ok) fclose(r->f);
    r->f = NULL;
    return ok;
}

int replay_run(World *w, const char *path, uint32_t *digest, uint32_t *ticks, int *complete)
{
    uint8_t h[HDR_BYTES], chunk[64 * SIMIN_BYTES], n, tr[12];
    FILE *f = fopen(path, "rb");
    Sim s;
    uint32_t crc, rec_ticks = 0;
    int i, trailer = 0, result = 1;
    uint64_t seed;
    *complete = 0; *digest = 0; *ticks = 0;
    if (!f) return 0;
    if (fread(h, 1, sizeof(h), f) != sizeof(h) || memcmp(h, "OREP", 4) || g16(h + 4) != 1 || h[7] != B_COUNT) {
        fclose(f); return 0;
    }
    seed = (uint64_t)g32(h + 8) | ((uint64_t)g32(h + 12) << 32);
    if (g16(h + 16) != GEN_VERSION) { fclose(f); return 0; }
    sim_init(&s, h[6]);
    s.pl.x = (fx32)g32(h + 20); s.pl.y = (fx32)g32(h + 24); s.pl.z = (fx32)g32(h + 28);
    s.pl.vx = (fx32)g32(h + 32); s.pl.vy = (fx32)g32(h + 36); s.pl.vz = (fx32)g32(h + 40);
    s.pl.yaw = (uint16_t)g16(h + 44); s.pl.pitch = (int16_t)g16(h + 46);
    s.pl.on_ground = h[48] & 1; s.pl.in_water = (h[48] >> 1) & 1; s.pl.flying = (h[48] >> 2) & 1;
    s.break_wait = (int8_t)h[50]; s.place_wait = (int8_t)h[51];
    s.inv.sel = h[52];
    for (i = 0; i < B_COUNT; i++) s.inv.count[i] = (uint16_t)g16(h + 53 + 2 * i);
    crc = ov_crc32(0, h, sizeof(h));
    world_reset(w, seed, NULL);

    while (fread(&n, 1, 1, f) == 1) {
        int k;
        if (n == 0) {
            if (fread(tr, 1, 12, f) == 12) {
                uint8_t z = 0;
                crc = ov_crc32(ov_crc32(crc, &z, 1), tr, 8);
                trailer = g32(tr + 8) == crc;
                rec_ticks = g32(tr);
                *complete = trailer;
                if (trailer) { *digest = g32(tr + 4); }
            }
            break;
        }
        if (n > 64 || fread(chunk, 1, (size_t)n * SIMIN_BYTES, f) != (size_t)n * SIMIN_BYTES) break;
        crc = ov_crc32(ov_crc32(crc, &n, 1), chunk, (size_t)n * SIMIN_BYTES);
        for (k = 0; k < n; k++) {
            SimIn in;
            get_simin(chunk + k * SIMIN_BYTES, &in);
            world_set_center(w, floor_shift(fx_floor(s.pl.x), 4), floor_shift(fx_floor(s.pl.z), 4));
            while (world_stream(w, 1)) { }
            if (sim_step(w, &s, &in) & SIM_EV_STALL) { fclose(f); return 0; }
        }
    }
    fclose(f);
    {
        uint32_t got = sim_digest(&s), want_digest = *digest;
        *ticks = s.ticks;
        *digest = got;
        if (trailer && (want_digest != got || rec_ticks != s.ticks)) result = -1;
        if (!trailer) *complete = 0;
    }
    return result;
}
