/* ow-core tests: run on their own, with nothing from any game. SPDX-License-Identifier: MIT */
#include "ow.h"
#include "ow_frame.h"
#include "ow_limits.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, m); fails++; } } while (0)

static void test_fx(void)
{
    int32_t in[6] = { 0, 15, 16, -1, -16, -17 }, out[6] = { 0, 0, 1, -1, -1, -2 };
    int i;
    for (i = 0; i < 6; i++) CHECK(floor_shift(in[i], 4) == out[i], "floor_shift");
    CHECK(fx_floor(-1) == -1 && fx_floor(FXI(3)) == 3, "fx_floor");
    CHECK(fx_mul(FXI(3), FX_ONE / 2) == FXI(3) / 2, "fx_mul");
    CHECK(fx_mul(-3, 2048) == -1, "fx_mul rounds toward zero");
    CHECK(fx_div(FXI(1), FXI(4)) == FX_ONE / 4, "fx_div");
    CHECK(fx_sin(0) == 0 && fx_sin(16384) == FX_ONE && fx_sin(32768) == 0 && fx_sin(49152) == -FX_ONE, "fx_sin");
    for (i = 0; i < 65536; i += 977) CHECK(fx_cos((uint16_t)i) == fx_sin((uint16_t)(i + 16384)), "fx_cos");
}

static void test_bytes_crc(void)
{
    uint8_t b[8];
    ow_w64(b, 0x0123456789ABCDEFull);
    CHECK(b[0] == 0xEF && b[7] == 0x01, "little-endian");
    CHECK(ow_r64(b) == 0x0123456789ABCDEFull && ow_r32(b) == 0x89ABCDEFu && ow_r16(b) == 0xCDEFu, "read back");
    CHECK(ow_crc32(0, "123456789", 9) == 0xCBF43926u, "crc32 check value");
    CHECK(ow_crc32(ow_crc32(0, "1234", 4), "56789", 5) == 0xCBF43926u, "crc32 chained");
}

static void test_arena(void)
{
    static uint64_t mem[8];
    OwArena a;
    uint8_t *p, *q;
    ow_arena_init(&a, mem, sizeof(mem));
    p = ow_arena_take(&a, 3, 1);
    q = ow_arena_take(&a, 8, 8);
    CHECK(p == (uint8_t *)mem && q == (uint8_t *)mem + 8, "arena aligns");
    CHECK(ow_arena_take(&a, 49, 1) == NULL, "arena refuses too much");
    CHECK(ow_arena_take(&a, 48, 1) != NULL && ow_arena_used(&a) == 64, "arena fills exactly");
}

#define PATH "build/t_ow_log"
static uint8_t buf[OW_REC_OVER + 256];
static const OwLog LOG = { 0x74736554u, buf, 256 };

/* writes records 0..n-1 (payload i, i+1, ...); returns the file length */
static uint32_t write_log(int n, int cut)
{
    FILE *f = fopen(PATH, "wb");
    uint32_t off = 0;
    int i, k;
    if (cut >= 0) ow_fail_after = cut;
    for (i = 0; i < n; i++) {
        for (k = 0; k < 10 + i; k++) ow_rec_payload(&LOG)[k] = (uint8_t)(i + k);
        if (!ow_rec_put(f, &LOG, 7, i, -i, 1000 + i, (uint32_t)(10 + i), &off)) break;
    }
    ow_fail_after = -1;
    fclose(f);
    return off;
}

/* counts whole records from the start; *bad = the scan stopped at a damaged one */
static int scan_log(int *bad)
{
    FILE *f = fopen(PATH, "rb");
    uint32_t off = 0, total;
    int n = 0, st, k, ok = 1;
    while ((st = ow_rec_get(f, &LOG, off, 0xFFFFFFFFu, &total)) == 1) {
        ok &= ow_rec_type(&LOG) == 7 && ow_rec_sub(&LOG) == n && ow_rec_a(&LOG) == -n && ow_rec_b(&LOG) == 1000 + n;
        ok &= ow_rec_len(&LOG) == (uint32_t)(10 + n);
        for (k = 0; k < 10 + n; k++) ok &= ow_rec_payload(&LOG)[k] == (uint8_t)(n + k);
        off += total;
        n++;
    }
    fclose(f);
    CHECK(ok, "records read back as written");
    *bad = st < 0;
    return n;
}

static void test_log(void)
{
    uint32_t len = write_log(5, -1), cut;
    int bad, n, whole = 0, cuts = 0;
    FILE *f;
    CHECK(len == 5 * OW_REC_OVER + 10 + 11 + 12 + 13 + 14, "log length");
    CHECK(scan_log(&bad) == 5 && !bad, "five records");
    for (cut = 0; cut <= len; cut++) {        /* a power cut after every byte */
        write_log(5, (int)cut);
        n = scan_log(&bad);
        CHECK(n <= 5, "never more records than written");
        CHECK(bad == (cut != len && n * OW_REC_OVER + 10 * n + n * (n - 1) / 2 != (int)cut), "a cut record reads as damaged");
        whole += n;
        cuts++;
    }
    CHECK(cuts == (int)len + 1 && whole > 0, "power cuts ran");
    write_log(3, -1);
    f = fopen(PATH, "r+b");
    fseek(f, OW_REC_OVER + 10 + OW_REC_HDR + 2, SEEK_SET);
    fputc(0xFF, f);
    fclose(f);
    CHECK(scan_log(&bad) == 1 && bad, "a flipped byte stops the scan there");
    printf("record log: %u power cuts, every record before the cut intact\n", (unsigned)len + 1);
}

#define RPATH "build/t_ow_replay"
static void test_replay(void)
{
    OwRecorder r;
    OwPlayer p;
    uint8_t hdr[5] = { 'H', 'E', 'A', 'D', 9 }, got[5], fr[3];
    uint32_t seen = 0, sum = 0;
    int i, n, k;
    CHECK(ow_rec_start(&r, RPATH, 3, hdr, sizeof(hdr)), "recorder opens");
    for (i = 0; i < 150; i++) { fr[0] = (uint8_t)i; fr[1] = (uint8_t)(i >> 8); fr[2] = 0x5A; ow_rec_frame(&r, fr); }
    CHECK(ow_rec_finish(&r, 0xDEADBEEFu), "recorder finishes");

    CHECK(ow_play_open(&p, RPATH, 3, got, sizeof(got)) && !memcmp(got, hdr, 5), "header back");
    while ((n = ow_play_next(&p)) > 0) {
        CHECK(n <= OW_CHUNK, "chunk size");
        for (k = 0; k < n; k++) { sum += p.chunk[k * 3] | (p.chunk[k * 3 + 1] << 8); CHECK(p.chunk[k * 3 + 2] == 0x5A, "frame bytes"); }
        seen += (uint32_t)n;
    }
    ow_play_close(&p);
    CHECK(seen == 150 && sum == 149 * 150 / 2, "every frame back in order");
    CHECK(p.complete && p.frames == 150 && p.digest == 0xDEADBEEFu, "trailer checked");

    {   /* the same file with one frame byte changed: frames still come back, the trailer no longer checks */
        FILE *f = fopen(RPATH, "r+b");
        fseek(f, 5 + 1 + 10, SEEK_SET);              /* frame 3, its high byte: was 0 */
        fputc(0xFF, f);
        fclose(f);
        ow_play_open(&p, RPATH, 3, got, sizeof(got));
        while (ow_play_next(&p) > 0) { }
        ow_play_close(&p);
        CHECK(!p.complete, "a changed byte fails the check");
    }
    {   /* cut short: no trailer */
        FILE *f;
        ow_rec_start(&r, RPATH, 3, hdr, sizeof(hdr));
        for (i = 0; i < 70; i++) ow_rec_frame(&r, fr);
        f = r.f; r.f = NULL; fclose(f);      /* the game stopped without finishing */
        ow_play_open(&p, RPATH, 3, got, sizeof(got));
        seen = 0;
        while ((n = ow_play_next(&p)) > 0) seen += (uint32_t)n;
        ow_play_close(&p);
        CHECK(seen == 64 && !p.complete, "an unfinished file gives its whole chunks, marked incomplete");
    }
    CHECK(!ow_rec_start(&r, RPATH, OW_FRAME_MAX + 1, hdr, 5), "frame size limit");
}

/* a game on a pretend screen for ten seconds: the milliseconds its frames get must add up to the time that passed */
static void test_frame(void)
{
    static const struct { int hz, min_ms, vsync, fps; } T[] = {
        { 60, 16, 1, 60 }, { 60, 8, 1, 60 }, { 60, 7, 1, 60 }, { 60, 1, 1, 60 },
        { 120, 16, 1, 62 }, { 120, 8, 1, 120 }, { 120, 7, 1, 120 }, { 120, 1, 1, 120 },
        { 144, 16, 1, 62 }, { 144, 8, 1, 125 }, { 144, 7, 1, 144 }, { 144, 1, 1, 144 },
        { 165, 16, 1, 62 }, { 165, 8, 1, 125 }, { 165, 7, 1, 145 }, { 165, 1, 1, 165 },
        { 0, 16, 0, 0 }, { 0, 8, 0, 0 }, { 0, 7, 0, 0 }, { 0, 1, 0, 0 },
    };
    static const int64_t FREQ[3] = { 10000000, 3579545, 2441406 };
    unsigned i, f;
    for (f = 0; f < 3; f++) for (i = 0; i < sizeof(T) / sizeof(T[0]); i++) {
        int64_t freq = FREQ[f], now = 1234567890123, start = now, last = now, end = now + 10 * freq, at = now, sum = 0;
        int frames = 0;
        while (now < end) {
            int wait, ms = ow_frame_ms(&last, freq, now, T[i].min_ms, &wait);
            if (!ms) { CHECK(wait >= 1 && wait <= T[i].min_ms, "waits a sensible time"); now += wait * freq / 1000 + 1; continue; }
            CHECK(!wait, "no wait with a frame");
            sum += ms;
            at = now;
            frames++;
            now += freq * (300 + (frames * 37) % 100) / 1000000;       /* the game's own work, a little uneven */
            if (T[i].vsync) {                                          /* then the screen's next picture */
                int64_t n = (now - start) * T[i].hz / freq + 1;
                now = start + (n * freq + T[i].hz - 1) / T[i].hz;
            }
        }
        sum -= (at - start) * 1000 / freq;
        CHECK(sum >= (f ? -2 : -1) && sum <= (f ? 2 : 0), "the clock keeps real time");    /* 10 MHz, as Windows counts, divides evenly */
        if (T[i].vsync) CHECK(abs(frames - T[i].fps * 10) <= 10 + T[i].fps / 5, "frames a second on this screen");
        if (!f) printf("frame clock: %3d Hz%s, at least %d ms: %d frames in 10 s, clock off by %d ms\n", T[i].hz,
                       T[i].vsync ? "" : " (no vsync)", T[i].min_ms, frames, (int)sum);
    }
}

/* ---- ow_limits.h: a list for each machine ---- */
#define TEST_LIMITS(L) \
    L(cats,   4,  8, 99, OW_RULES, "Cats at once") \
    L(boxes,  6,  6,  6, OW_RULES, "Boxes") \
    L(sight,  3, 12, 32, OW_DRAW,  "How far you see")
OW_LIMITS(TEST_LIMITS)
OW_LIMITS_TABLE(TEST_LIMITS)
static void test_limits(void)
{
    int m, cats[OW_MOST(cats)];
    CHECK(ow_dsi_cats == 4 && ow_middle_cats == 8 && ow_pc_cats == 99 && ow_pc_sight == 32, "each machine's own number");
    CHECK(sizeof(cats) / sizeof(cats[0]) == 99 && OW_MOST(boxes) == 6, "room for the biggest list");
    for (m = 0; m < OW_MACHINES; m++) CHECK(OW_LIMIT(m, cats) == ow_limit_rows[0].of[m] && OW_LIMIT(m, sight) == ow_limit_rows[2].of[m], "picked as it runs");
    CHECK(ow_limit_count == 3 && !strcmp(ow_limit_rows[1].name, "boxes") && !strcmp(ow_limit_rows[2].what, "How far you see"), "rows for tools to show");
    CHECK(ow_same_rules(OW_PC, OW_PC) && !ow_same_rules(OW_DSI, OW_PC), "a rules number that differs tells two machines apart");
}

int main(void)
{
    printf("ow-core %s\n", OW_CORE_VERSION);
    test_limits();
    test_fx();
    test_bytes_crc();
    test_arena();
    test_log();
    test_replay();
    test_frame();
    remove(PATH);
    remove(RPATH);
    if (fails) { printf("%d ow-core checks failed\n", fails); return 1; }
    printf("ow-core: all checks passed\n");
    return 0;
}
