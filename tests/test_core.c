/* Host tests for the shared core. SPDX-License-Identifier: MIT */
#include "../core/core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (line %d)\n", msg, __LINE__); fails++; } } while (0)

static World *new_world(int radius, int chunks)
{
    World *w = (World *)malloc(sizeof(World));
    world_init(w, malloc(world_mem_size(radius, chunks)), radius, chunks);
    return w;
}
static void fill(World *w) { while (world_stream(w, 1)) { } }

static uint32_t area_hash(World *w, int r, int light)
{
    uint32_t h = 0;
    int dx, dz, sy;
    for (dz = -r; dz <= r; dz++) for (dx = -r; dx <= r; dx++) {
        Column *c = world_column(w, dx, dz);
        if (!c) return 0;
        for (sy = 0; sy < WORLD_SECS_Y; sy++)
            h = light ? ov_crc32(h, c->sec[sy].s.light, SEC_CELLS) : ov_crc32_blocks(h, c->sec[sy].s.blocks);
    }
    return h;
}

static void random_edits(World *w, int n, uint32_t seed)
{
    uint32_t r = seed;
    int i;
    for (i = 0; i < n; i++) {
        static const uint8_t ids[] = { B_AIR, B_AIR, B_AIR, B_STONE, B_LAMP, B_GLASS, B_LEAVES, B_WATER };
        int x, y, z;
        r = r * 1664525u + 1013904223u; x = (int)(r >> 8) % 20 - 2;
        r = r * 1664525u + 1013904223u; z = (int)(r >> 8) % 20 - 2;
        r = r * 1664525u + 1013904223u;
        y = gen_height(w->seed, x, z) + (int)((r >> 8) % 17) - 10;
        r = r * 1664525u + 1013904223u;
        world_set(w, x, y, z, ids[(r >> 8) % sizeof(ids)]);
    }
}

static void test_math(void)
{
    static const int in[] = { -33, -32, -17, -16, -15, -1, 0, 1, 15, 16 };
    static const int out[] = { -3, -2, -2, -1, -1, -1, 0, 0, 0, 1 };
    int i;
    for (i = 0; i < 10; i++) CHECK(floor_shift(in[i], 4) == out[i], "floor_shift");
    CHECK(fx_mul(FXI(3), FXI(-2)) == FXI(-6), "fx_mul");
    CHECK(fx_sin(16384) == FX_ONE && fx_cos(32768) == -FX_ONE, "sine table");
}

static void test_load_order(World *a, World *b)
{
    uint64_t seed;
    for (seed = 1; seed <= 10; seed++) {
        world_reset(a, seed * 7919, NULL);
        fill(a);
        world_reset(b, seed * 7919, NULL);
        world_set_center(b, 3, -2);             /* a different load order */
        fill(b);
        world_set_center(b, 0, 0);
        fill(b);
        CHECK(area_hash(a, 1, 0) && area_hash(a, 1, 0) == area_hash(b, 1, 0), "blocks vs load order");
        CHECK(area_hash(a, 0, 1) == area_hash(b, 0, 1), "light vs load order");
        world_set_center(a, 0, 0);
    }
}

/* incremental relighting must agree with lighting the edited world from scratch */
static void test_light(World *a)
{
    static uint8_t want[WORLD_SECS_Y][SEC_CELLS];
    int round, sy, k, bad;
    for (round = 0; round < 12; round++) {
        Column *c;
        world_reset(a, 500 + (uint64_t)round, NULL);
        fill(a);
        random_edits(a, 250, (uint32_t)round * 99 + 1);
        c = world_column(a, 0, 0);
        for (sy = 0; sy < WORLD_SECS_Y; sy++) memcpy(want[sy], c->sec[sy].s.light, SEC_CELLS);
        {
            int dx, dz, i;
            for (i = 0; i < a->dim * a->dim; i++)
                for (sy = 0; sy < WORLD_SECS_Y; sy++) memset(a->cols[i].sec[sy].s.light, 0, SEC_CELLS);
            for (dz = -2; dz <= 2; dz++) for (dx = -2; dx <= 2; dx++) {
                Column *n = world_column(a, dx, dz);
                if (n) light_column(a, n);
            }
        }
        bad = 0;
        for (sy = 0; sy < WORLD_SECS_Y; sy++)
            for (k = 0; k < SEC_CELLS; k++) bad += want[sy][k] != c->sec[sy].s.light[k];
        if (bad) printf("  round %d: %d cells differ\n", round, bad);
        CHECK(!bad, "incremental light");
        CHECK(a->lost_light == 0, "light queue overflow");
    }
}

/* merged quads must cover exactly the faces a naive mesher would draw */
static void test_mesh(World *a)
{
    int sy, total_q = 0, total_f = 0;
    world_reset(a, 42, NULL);
    fill(a);
    while (world_mesh_step(a, 64)) { }
    CHECK(a->lost_quads == 0, "quad pool overflow");
    for (sy = 0; sy < WORLD_SECS_Y; sy++) {
        SecSlot *s = &world_column(a, 0, 0)->sec[sy];
        MeshChunk *m;
        long area = 0, naive = 0;
        int k, f, i;
        for (m = s->mesh; m; m = m->next) for (i = 0; i < m->n; i++) area += m->q[i].w * m->q[i].h;
        for (k = 0; k < SEC_CELLS; k++) {
            static const int d[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
            int x = k & 15, z = (k >> 4) & 15, y = sy * 16 + (k >> 8);
            bid_t b = s->s.blocks[k];
            if (b == B_AIR) continue;
            for (f = 0; f < 6; f++) {
                bid_t n = world_get(a, x + d[f][0], y + d[f][1], z + d[f][2]);
                if ((BLOCKS[n].opaque || n == b) && !(b == B_LEAVES && n == B_LEAVES && !(f & 1))) continue;
                if (b == B_WATER && f != 2 && n != B_AIR) continue;
                naive++;
            }
        }
        CHECK(area == naive, "mesh area");
        total_q += s->quads;
        total_f += (int)naive;
    }
    printf("  centre column: %d faces merged into %d quads\n", total_f, total_q);
}

static uint32_t disk_state(World *w, const char *dir, Player *p)
{
    static Save s;
    if (!save_open(&s, dir)) return 0;
    world_reset(w, s.meta.seed, &s);
    fill(w);
    *p = s.player;
    return area_hash(w, 1, 0) ^ (uint32_t)s.player.x ^ s.inv.count[B_STONE];
}

static void test_save(World *a, World *b)
{
    static Save s;
    WorldMeta m;
    Player p, q;
    Inventory inv;
    uint32_t before, after, got;
    long cut;
    int old_n = 0, new_n = 0;
    memset(&m, 0, sizeof(m));
    memset(&p, 0, sizeof(p));
    memset(&inv, 0, sizeof(inv));
    m.seed = 99;
    strcpy(m.name, "Test");
    mkdir("build/t_save", 0777);
    CHECK(save_create(&s, "build/t_save", &m), "create");
    world_reset(a, m.seed, &s);
    fill(a);
    random_edits(a, 100, 5);
    p.x = FXI(3); inv.count[B_STONE] = 7;
    CHECK(save_checkpoint(&s, a, &p, &inv), "checkpoint");
    before = disk_state(b, "build/t_save", &q);
    CHECK(before == (area_hash(a, 1, 0) ^ (uint32_t)p.x ^ 7u), "round trip");
    CHECK(q.x == FXI(3), "player position");
    {   /* the log ends in a zeroed marker, so leftovers of a failed write never read as records */
        uint8_t tail[4] = { 1, 1, 1, 1 };
        FILE *f = fopen("build/t_save/save.oww", "rb");
        fseek(f, (long)s.end, SEEK_SET);
        CHECK(fread(tail, 1, 4, f) == 4, "read tail");
        fclose(f);
        CHECK(!tail[0] && !tail[1] && !tail[2] && !tail[3], "no end marker after the last commit");
    }

    /* cut the power at every kind of offset during the next checkpoint */
    {
        static uint8_t keep[1 << 20];
        size_t keep_n;
        Save s0 = s;
        FILE *f = fopen("build/t_save/save.oww", "rb");
        keep_n = fread(keep, 1, sizeof(keep), f);
        fclose(f);
        for (cut = 0; ; cut += (cut < 200 ? 1 : 37)) {
            int ok;
            f = fopen("build/t_save/save.oww", "wb");
            fwrite(keep, 1, keep_n, f);
            fclose(f);
            s = s0;
            world_reset(a, m.seed, &s);
            fill(a);
            random_edits(a, 60, 77);
            p.x = FXI(9); inv.count[B_STONE] = 1;
            after = area_hash(a, 1, 0) ^ (uint32_t)p.x ^ 1u;
            save_fail_after = cut;
            ok = save_checkpoint(&s, a, &p, &inv);
            save_fail_after = -1;
            got = disk_state(b, "build/t_save", &q);
            if (got == before) old_n++;
            else if (got == after) new_n++;
            else { CHECK(0, "power cut left a mixed state"); break; }
            if (ok) { CHECK(got == after, "completed save not visible"); break; }
        }
    }
    printf("  power cuts: %d kept the old state, %d the new\n", old_n, new_n);

    /* compaction, including being cut off part way */
    CHECK(save_open(&s, "build/t_save"), "reopen");
    before = disk_state(b, "build/t_save", &q);
    for (cut = 0; cut < 4000; cut += 61) {
        CHECK(save_open(&s, "build/t_save"), "reopen");
        save_fail_after = cut;
        save_compact(&s, 1);
        save_fail_after = -1;
        CHECK(disk_state(b, "build/t_save", &q) == before, "cut during compaction");
    }
    CHECK(save_open(&s, "build/t_save") && save_compact(&s, 1), "compact");
    CHECK(disk_state(b, "build/t_save", &q) == before, "state after compaction");

    /* damaged bytes must be rejected, not crash */
    for (cut = 0; cut < 400; cut += 13) {
        FILE *f = fopen("build/t_save/save.oww", "r+b");
        int c;
        fseek(f, cut, SEEK_SET);
        c = fgetc(f);
        fseek(f, cut, SEEK_SET);
        fputc(c ^ 0x5A, f);
        fclose(f);
        disk_state(b, "build/t_save", &q);
        f = fopen("build/t_save/save.oww", "r+b");
        fseek(f, cut, SEEK_SET);
        fputc(c, f);
        fclose(f);
    }
    CHECK(disk_state(b, "build/t_save", &q) == before, "state after repair");

    /* unreadable data is reported, not silently replaced */
    {
        static bid_t blocks[SEC_CELLS];
        FILE *f;
        CHECK(save_open(&s, "build/t_save") && s.n > 0, "reopen for damage checks");
        CHECK(save_load_section(&s, 1 << 20, 0, 1 << 20, blocks) == SAVE_ABSENT, "absent section");
        CHECK(save_load_section(&s, s.e[0].sx, s.e[0].sy, s.e[0].sz, blocks) == SAVE_OK, "good section");
        f = fopen("build/t_save/save.oww", "r+b");          /* flip a byte inside the first section */
        fseek(f, (long)s.e[0].off + 24, SEEK_SET);
        { int c = fgetc(f); fseek(f, (long)s.e[0].off + 24, SEEK_SET); fputc(c ^ 0x33, f); }
        fclose(f);
        CHECK(save_load_section(&s, s.e[0].sx, s.e[0].sy, s.e[0].sz, blocks) == SAVE_DAMAGED, "damaged section");
        /* undo, then give the section a block id from the future, with a valid checksum */
        f = fopen("build/t_save/save.oww", "r+b");
        fseek(f, (long)s.e[0].off + 24, SEEK_SET);
        { int c = fgetc(f); fseek(f, (long)s.e[0].off + 24, SEEK_SET); fputc(c ^ 0x33, f); }
        fclose(f);
        {
            static uint8_t rec[8300];
            uint32_t len = s.e[0].len - 24, crc;
            f = fopen("build/t_save/save.oww", "r+b");
            fseek(f, (long)s.e[0].off, SEEK_SET);
            CHECK(fread(rec, 1, s.e[0].len, f) == s.e[0].len, "read record");
            rec[21] = 200;                                   /* first run's block id */
            crc = ov_crc32(0, rec, 20 + len);
            rec[20 + len] = (uint8_t)crc; rec[21 + len] = (uint8_t)(crc >> 8);
            rec[22 + len] = (uint8_t)(crc >> 16); rec[23 + len] = (uint8_t)(crc >> 24);
            fseek(f, (long)s.e[0].off, SEEK_SET);
            fwrite(rec, 1, s.e[0].len, f);
            fclose(f);
            CHECK(save_load_section(&s, s.e[0].sx, s.e[0].sy, s.e[0].sz, blocks) == SAVE_NEWER, "newer-build section");
            rec[21] = 1;                                     /* put a valid id back; contents differ, so just check it loads */
            crc = ov_crc32(0, rec, 20 + len);
            rec[20 + len] = (uint8_t)crc; rec[21 + len] = (uint8_t)(crc >> 8);
            rec[22 + len] = (uint8_t)(crc >> 16); rec[23 + len] = (uint8_t)(crc >> 24);
            f = fopen("build/t_save/save.oww", "r+b");
            fseek(f, (long)s.e[0].off, SEEK_SET);
            fwrite(rec, 1, s.e[0].len, f);
            fclose(f);
        }
        CHECK(save_load_section(&s, s.e[0].sx, s.e[0].sy, s.e[0].sz, blocks) == SAVE_OK, "repaired section");
    }
}

/* block states: every id has a unique stored name that maps back to the same id */
static void test_states(World *a)
{
    char n1[64], n2[64];
    int i, j, bad = 0, x = 3, y = 70, z = 3, lx;
    registry_init();
    CHECK(STATE_COUNT > B_COUNT, "variant states registered");
    for (i = 0; i < STATE_COUNT; i++) {
        CHECK(state_name((bid_t)i, n1, sizeof(n1)) > 0, "state has a name");
        if (state_from_name(n1) != i) bad++;
        for (j = i + 1; j < STATE_COUNT; j++) {
            state_name((bid_t)j, n2, sizeof(n2));
            if (!strcmp(n1, n2)) bad++;
        }
    }
    CHECK(!bad, "state names unique and round-trip");
    CHECK(state_from_name("oak_log[axis=x]") >= B_COUNT, "oak_log[axis=x] known");
    CHECK(state_from_name("minecraft_unknown") == -1, "unknown name rejected");
    CHECK(BLOCKS[state_from_name("oak_log[axis=x]")].drop == B_LOG, "variant drops the plain block");
    CHECK(BLOCKS[state_from_name("oak_log[axis=x]")].tex[0] != BLOCKS[B_LOG].tex[0], "variant uses its own faces");

    world_reset(a, 42, NULL);
    fill(a);
    lx = state_from_name("oak_log[axis=x]");
    CHECK(world_set(a, x, y, z, (bid_t)lx), "place variant state");
    CHECK(world_get(a, x, y, z) == (bid_t)lx, "variant state reads back");
    CHECK(!world_set(a, x, y, z, (bid_t)(STATE_COUNT + 5)), "unknown state id refused");
}

/* the simulation must give the same result for the same inputs, whatever the view radius,
 * and a recorded run must replay to the same digest */
static void test_sim(World *a)
{
    World *c = new_world(4, 400), *d = new_world(1, 60);
    uint32_t h1, h2, h3, dg = 0, ticks = 0, rd;
    int complete = 0, r;
    FILE *f;
    long size;
    static uint8_t file[200000];
    Sim s;
    SimIn in;

    h1 = sim_scripted(a, "build/t1.orp");
    h2 = sim_selftest(c);
    h3 = sim_selftest(d);
    CHECK(h1 == h2 && h2 == h3, "sim digest depends on view radius");
    printf("  sim digest: %08X\n", (unsigned)h1);

    r = replay_run(c, "build/t1.orp", &dg, &ticks, &complete);
    CHECK(r == 1 && complete && dg == h1 && ticks == 800, "replay reproduces the recorded digest");
    r = replay_run(d, "build/t1.orp", &rd, &ticks, &complete);
    CHECK(r == 1 && complete && rd == h1, "replay at another radius");

    f = fopen("build/t1.orp", "rb");
    size = f ? (long)fread(file, 1, sizeof(file), f) : 0;
    if (f) fclose(f);
    CHECK(size > 800 * SIMIN_BYTES / 2 && size < (long)sizeof(file), "replay file size sane");

    /* a flipped byte in the input stream must be noticed */
    file[400] ^= 0x10;
    f = fopen("build/t2.orp", "wb"); fwrite(file, 1, (size_t)size, f); fclose(f);
    file[400] ^= 0x10;
    r = replay_run(c, "build/t2.orp", &rd, &ticks, &complete);
    CHECK(r != 1 || !complete, "corrupted replay is not reported as verified");

    /* a cut-off recording (crash) still replays up to the last full block */
    f = fopen("build/t3.orp", "wb"); fwrite(file, 1, (size_t)size - 200, f); fclose(f);
    r = replay_run(c, "build/t3.orp", &rd, &ticks, &complete);
    CHECK(r == 1 && !complete && ticks > 600 && ticks < 800, "truncated replay replays what is there");
    CHECK(replay_run(c, "build/missing.orp", &rd, &ticks, &complete) == 0, "missing replay file");

    /* no terrain around the player: the tick must do nothing at all */
    world_reset(c, 5, NULL);
    sim_init(&s, 1);
    memset(&in, 0, sizeof(in));
    in.fwd = 1;
    s.pl.x = FXI(8); s.pl.y = FXI(80); s.pl.z = FXI(8);
    CHECK(!sim_ready(c, &s), "no terrain yet");
    CHECK((sim_step(c, &s, &in) & SIM_EV_STALL) && s.ticks == 0 && s.pl.y == FXI(80), "stalled tick changes nothing");
    free(c); free(d);
}

int main(void)
{
    World *a = new_world(2, 6000), *b = new_world(2, 6000);
    uint32_t h1, h2;
    mkdir("build", 0777);
    test_math();
    test_load_order(a, b);
    test_light(a);
    test_mesh(a);
    test_save(a, b);
    test_states(a);
    test_sim(a);
    h1 = core_check(a);
    h2 = core_check(new_world(4, 100));
    CHECK(h1 == h2, "self-check depends on view radius");
    printf("  self-check hash: %08X\n", (unsigned)h1);
    printf(fails ? "%d FAILURES\n" : "all core tests passed\n", fails);
    return fails != 0;
}
