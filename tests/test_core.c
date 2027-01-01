/* Host tests for the shared core. SPDX-License-Identifier: MIT */
#include "../core/core.h"
#include "../core/sim_int.h"
#include "../core/gen6.h"
#include "../core/skin.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <time.h>
#include <sys/resource.h>
#include <sys/wait.h>
#define SUM13_PIN 0x8B2D34C2u          /* 1.3: the textures and icons added in 1.3 (see test_tex096) */
#define SUM14_PIN 0x7676A43Bu          /* 1.4.1: was 0800EBEA; 11 textures added after */          /* 1.4: the textures added in 1.4: stone bricks, sandstones, terracotta, earth, bare wood, bars */

#define SKIN_PIN 0x9103C3A3u               /* 1.9.8: the painted creatures */
static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s (line %d)\n", msg, __LINE__); fails++; } } while (0)

/* 1.6.1: a packed section's blocks and light as plain arrays (two buffers each, so two can be compared) */
static const bid_t *TB(const Section *s) { static bid_t b[2][SEC_CELLS]; static int k; k ^= 1; sec_unpack(s, b[k]); return b[k]; }
static const uint8_t *TL(const Section *s) { static uint8_t l[2][SEC_CELLS]; static int k; k ^= 1; sec_light_unpack(s, l[k]); return l[k]; }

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
            h = light ? ow_crc32(h, TL(&c->sec[sy]->s), SEC_CELLS) : ov_crc32_blocks(h, TB(&c->sec[sy]->s));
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
        for (sy = 0; sy < WORLD_SECS_Y; sy++) memcpy(want[sy], TL(&c->sec[sy]->s), SEC_CELLS);
        {
            int dx, dz, i;
            for (i = 0; i < a->dim * a->dim; i++)
                for (sy = 0; sy < WORLD_SECS_Y; sy++) sec_light_fill(a, &a->cols[i].sec[sy]->s, 0);
            for (dz = -2; dz <= 2; dz++) for (dx = -2; dx <= 2; dx++) {
                Column *n = world_column(a, dx, dz);
                if (n) light_column(a, n);
            }
        }
        bad = 0;
        for (sy = 0; sy < WORLD_SECS_Y; sy++)
            { const uint8_t *l = TL(&c->sec[sy]->s); for (k = 0; k < SEC_CELLS; k++) bad += want[sy][k] != l[k]; }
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
        SecSlot *s = world_column(a, 0, 0)->sec[sy];
        MeshChunk *m;
        long area = 0, naive = 0;
        int k, f, i;
        for (m = s->mesh; m; m = m->next) for (i = 0; i < m->n; i++) area += QUAD_W(&m->q[i]) * QUAD_H(&m->q[i]);
        for (k = 0; k < SEC_CELLS; k++) {
            static const int d[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
            int x = k & 15, z = (k >> 4) & 15, y = sy * 16 + (k >> 8);
            bid_t b = sec_get(&s->s, k);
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
    *p = s.sim.who[0].pl;
    return area_hash(w, 1, 0) ^ (uint32_t)s.sim.who[0].pl.x ^ (uint32_t)inv_count(&s.sim.who[0].inv, B_STONE);
}

/* ---- save format 2 ---- */
#define TS_DIR "build/t_save"
#define TS_FILES 32
typedef struct { char name[256]; long n; uint8_t *data; } SnapFile;
typedef struct { int n; SnapFile f[TS_FILES]; } Snap;

static long file_size(const char *dir, const char *name)
{
    char path[600];
    struct stat st;
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    return stat(path, &st) ? -1 : (long)st.st_size;
}

static void snap_free(Snap *sn)
{
    int i;
    for (i = 0; i < sn->n; i++) free(sn->f[i].data);
    sn->n = 0;
}

/* every file of the world folder, byte for byte */
static void snap_take(Snap *sn, const char *dir)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    snap_free(sn);
    while (d && (e = readdir(d)) != NULL) {
        char path[600];
        struct stat st;
        FILE *f;
        SnapFile *s;
        if (e->d_name[0] == '.' || sn->n >= TS_FILES) continue;
        s = &sn->f[sn->n];
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        if (stat(path, &st) || !S_ISREG(st.st_mode)) continue;
        snprintf(s->name, sizeof(s->name), "%s", e->d_name);
        f = fopen(path, "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        s->n = ftell(f);
        fseek(f, 0, SEEK_SET);
        s->data = (uint8_t *)malloc((size_t)s->n + 1);
        if (fread(s->data, 1, (size_t)s->n, f) != (size_t)s->n) s->n = 0;
        fclose(f);
        sn->n++;
    }
    if (d) closedir(d);
}

static void snap_put(const Snap *sn, const char *dir)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    int i;
    while (d && (e = readdir(d)) != NULL) {         /* remove what was not there */
        char path[600];
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        remove(path);
    }
    if (d) closedir(d);
    for (i = 0; i < sn->n; i++) {
        char path[600];
        FILE *f;
        snprintf(path, sizeof(path), "%s/%s", dir, sn->f[i].name);
        f = fopen(path, "wb");
        fwrite(sn->f[i].data, 1, (size_t)sn->f[i].n, f);
        fclose(f);
    }
}

static int snap_same(const Snap *x, const Snap *y)
{
    int i, j;
    if (x->n != y->n) return 0;
    for (i = 0; i < x->n; i++) {
        for (j = 0; j < y->n && strcmp(x->f[i].name, y->f[j].name); j++) { }
        if (j == y->n || x->f[i].n != y->f[j].n || memcmp(x->f[i].data, y->f[j].data, (size_t)x->f[i].n)) return 0;
    }
    return 1;
}

/* opens a world and loads the area round the origin, so its regions are in the cache */
static int open_loaded(Save *s, World *w, const char *dir)
{
    if (!save_open(s, dir)) return 0;
    world_reset(w, s->meta.seed, s);
    fill(w);
    return 1;
}

/* 1.2.3: a Save's region list and section tables come from malloc, so a copy of one needs its own */
static void save_dup(Save *d, const Save *src)
{
    LevelRegion *lv = d->lv;
    SecLoc *secs = d->secs;
    int cap = d->lv_cap, rows = d->secs_rows, i;
    size_t per = (size_t)REGION_COLS * (size_t)src->sec_rows;
    if (!lv || cap < src->nlv + 1) { cap = src->nlv + 64; lv = (LevelRegion *)realloc(lv, sizeof(LevelRegion) * (size_t)cap); }
    if (!secs || rows < src->sec_rows) { rows = src->sec_rows; secs = (SecLoc *)realloc(secs, sizeof(SecLoc) * REGION_CACHE * per); }
    *d = *src;
    d->lv = lv; d->lv_cap = cap; d->secs = secs; d->secs_rows = rows;
    if (src->nlv) memcpy(lv, src->lv, sizeof(LevelRegion) * (size_t)src->nlv);
    memcpy(secs, src->secs, sizeof(SecLoc) * REGION_CACHE * per);
    for (i = 0; i < REGION_CACHE; i++) d->reg[i].sec = secs + (size_t)i * per;
}

/* a checkpoint cut short at every kind of offset must leave the old state or the new, never a mix */
static void power_cuts(World *a, World *b, Save *s, uint32_t edits, fx32 px, uint16_t stone, int *old_n, int *new_n)
{
    static Snap keep;
    static Save s0;
    static Sim sim;
    Player q;
    uint32_t before, after, got;
    long cut;
    save_dup(&s0, s);
    snap_take(&keep, TS_DIR);
    before = disk_state(b, TS_DIR, &q);
    sim_init(&sim, 0);
    for (cut = 0; ; cut += (cut < 200 ? 1 : 61)) {
        int ok;
        snap_put(&keep, TS_DIR);
        save_dup(s, &s0);
        world_reset(a, s->meta.seed, s);
        fill(a);
        random_edits(a, 60, edits);
        memset(sim.who[0].inv.s, 0, sizeof(sim.who[0].inv.s));
        sim.who[0].pl.x = px; slots_add(sim.who[0].inv.s, INV_N, B_STONE, stone);
        after = area_hash(a, 1, 0) ^ (uint32_t)px ^ stone;
        ow_fail_after = cut;
        ok = save_checkpoint(s, a, &sim);
        ow_fail_after = -1;
        got = disk_state(b, TS_DIR, &q);
        if (got == before) (*old_n)++;
        else if (got == after) (*new_n)++;
        else { CHECK(0, "power cut left a mixed state"); break; }
        if (ok) { CHECK(got == after, "completed save not visible"); break; }
    }
}

static int rewrite_meta(const char *dir, int format, int min_reader, int data_version)
{
    char path[600];
    uint8_t m[64];
    uint32_t crc;
    FILE *f;
    snprintf(path, sizeof(path), "%s/world.meta", dir);
    f = fopen(path, "r+b");
    if (!f || fread(m, 1, 64, f) != 64) { if (f) fclose(f); return 0; }
    m[4] = (uint8_t)format; m[5] = (uint8_t)(format >> 8);
    m[6] = (uint8_t)min_reader; m[7] = (uint8_t)(min_reader >> 8);
    m[10] = (uint8_t)data_version; m[11] = (uint8_t)(data_version >> 8);
    crc = ow_crc32(0, m, 60);
    m[60] = (uint8_t)crc; m[61] = (uint8_t)(crc >> 8); m[62] = (uint8_t)(crc >> 16); m[63] = (uint8_t)(crc >> 24);
    fseek(f, 0, SEEK_SET);
    fwrite(m, 1, 64, f);
    fclose(f);
    return 1;
}

/* rewrites one section record in place after edit() changes its payload, with a valid checksum */
static void patch_section(const char *dir, const Region *r, const SecLoc *l, void (*edit)(uint8_t *pay, uint32_t len))
{
    static uint8_t rec[50000];
    char path[600];
    uint32_t len, crc;
    FILE *f;
    snprintf(path, sizeof(path), "%s/r.%d.%d.orr", dir, (int)r->rx, (int)r->rz);
    f = fopen(path, "r+b");
    fseek(f, (long)l->off, SEEK_SET);
    if (fread(rec, 1, l->len, f) != l->len) { fclose(f); return; }
    len = l->len - 24;
    edit(rec + 20, len);
    crc = ow_crc32(0, rec, 20 + len);
    rec[20 + len] = (uint8_t)crc; rec[21 + len] = (uint8_t)(crc >> 8);
    rec[22 + len] = (uint8_t)(crc >> 16); rec[23 + len] = (uint8_t)(crc >> 24);
    fseek(f, (long)l->off, SEEK_SET);
    fwrite(rec, 1, l->len, f);
    fclose(f);
}
static void name_from_future(uint8_t *p, uint32_t len) { (void)len; p[4] = 'z'; }   /* first palette name: "zir" etc. */
static void name_too_long(uint8_t *p, uint32_t len) { p[3] = (uint8_t)len; }       /* first name runs off the end */

static long region_bytes(const char *dir)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    long n = 0;
    while (d && (e = readdir(d)) != NULL) {
        size_t l = strlen(e->d_name);
        if (l > 4 && !strcmp(e->d_name + l - 4, ".orr")) n += file_size(dir, e->d_name);
    }
    if (d) closedir(d);
    return n;
}

static int low_calls;
static void low_mem(void) { low_calls++; }   /* 1.9: stands in for the DSi giving back its draw lists */

static void test_save(World *a, World *b)
{
    static Save s;
    static Snap s1, s2;
    WorldMeta m;
    static Sim sim;
    Player *p = &sim.who[0].pl, q;
    uint32_t before;
    long cut;
    int old_n = 0, new_n = 0, i, log_x;
    memset(&m, 0, sizeof(m));
    sim_init(&sim, 0);
    m.seed = 99;
    strcpy(m.name, "Test");
    mkdir(TS_DIR, 0777);
    snap_free(&s1);
    snap_put(&s1, TS_DIR);                               /* start from an empty folder */
    CHECK(save_create(&s, TS_DIR, &m), "create");
    CHECK(s.meta.format == SAVE_FORMAT && s.meta.data_version == DATA_VERSION && s.meta.height == WORLD_H, "meta fields");

    /* round trip: blocks (with a block state), player and inventory, across four region files */
    world_reset(a, m.seed, &s);
    fill(a);
    random_edits(a, 100, 5);
    log_x = state_from_name("oak_log[axis=x]");
    CHECK(log_x >= B_COUNT, "oak_log[axis=x] is a state");
    world_set(a, 1, 70, 1, (bid_t)log_x);
    world_set(a, -3, 70, -3, (bid_t)log_x);
    p->x = FXI(3); p->y = FXI(-2); p->yaw = 40000; p->pitch = -1200;
    slots_add(sim.who[0].inv.s, INV_N, B_STONE, 7); slots_add(sim.who[0].inv.s, INV_N, B_LOG, 200); sim.who[0].inv.sel = 4;
    sim.who[0].inv.s[30].item = I_IRON_PICK; sim.who[0].inv.s[30].count = 1; sim.who[0].inv.s[30].used = 17;
    sim.who[0].health = 45; sim.who[0].air = 120; sim.time = 30000; sim.spawn_x = -4; sim.spawn_y = 71; sim.spawn_z = 12; sim.rng = 777;
    sim.ent[5].kind = ENT_FURNACE; sim.ent[5].x = -9; sim.ent[5].y = 64; sim.ent[5].z = 3;
    sim.ent[5].burn = 300; sim.ent[5].burn_max = 1600; sim.ent[5].cook = 41;
    sim.ent[5].s[FURN_IN].item = I_APPLE; sim.ent[5].s[FURN_IN].count = 3;
    sim.ent[9].kind = ENT_CHEST; sim.ent[9].x = 2; sim.ent[9].y = 70; sim.ent[9].z = -2;
    sim.ent[9].s[26].item = B_GLASS; sim.ent[9].s[26].count = 64;
    sim.who[0].food = 35; sim.who[0].tired = 345;
    sim.drop[3].x = FXI(5) + 100; sim.drop[3].y = FXI(66); sim.drop[3].z = -FXI(2); sim.drop[3].vy = -300;
    sim.drop[3].k.item = I_IRON_PICK; sim.drop[3].k.count = 1; sim.drop[3].k.used = 9; sim.drop[3].age = 77; sim.drop[3].wait = 5;
    sim.drop[8].x = FXI(1); sim.drop[8].k.item = B_DOOR; sim.drop[8].k.count = 1;
    sim.mob[2].kind = MOB_SHEEP; sim.mob[2].health = 25; sim.mob[2].flags = MF_SHEARED; sim.mob[2].b.x = FXI(4) + 7;
    sim.mob[2].b.yaw = 1234; sim.mob[2].wait = 33; sim.mob[2].cool = 9;
    sim.arrow[1].x = FXI(2); sim.arrow[1].vz = -900; sim.arrow[1].age = 12; sim.arrow[1].from = 1;
    sim.mob[6].kind = MOB_WOLF; sim.mob[6].health = 100; sim.mob[6].flags = MF_TAMED | MF_SIT; sim.mob[6].b.x = FXI(6);
    sim.mob[6].size = 1; sim.mob[6].timer = 4321; sim.mob[6].wx = FXI(7); sim.mob[6].wz = -FXI(3); sim.mob[6].extra = MX_PATH;
    sim.mob[9].kind = MOB_PIG; sim.mob[9].health = 50; sim.mob[9].extra = MX_SADDLE; sim.mob[9].size = 1;
    sim.mob[6].foe = 10; sim.who[0].riding = 10; sim.who[0].last_hurt = HURT_LAVA;   /* references renumber when saved */
    sim.fall[3].x = FXI(1) + 2048; sim.fall[3].y = FXI(80); sim.fall[3].z = FXI(2) + 2048; sim.fall[3].vy = -500; sim.fall[3].id = B_GRAVEL;
    sim.who[0].bow_wait = 4; sim.spawner_wait = 321;
    sim.who[0].portal = 37; sim.who[0].port_cool = 1; sim.who[0].port_build = 1;       /* 0.7: halfway through a portal */
    sim.who[0].armor[1].item = I_IRON_CHEST; sim.who[0].armor[1].count = 1; sim.who[0].armor[1].used = 5;   /* 0.7.1: what the player wears */
    sim.who[0].armor[3].item = I_DIAMOND_BOOTS; sim.who[0].armor[3].count = 1; sim.who[0].armor_carry = 13;
    sim.who[0].has_bed = 1; sim.who[0].bed_x = -7; sim.who[0].bed_y = 66; sim.who[0].bed_z = 9;   /* 0.8: slept in a bed */
    {                                                   /* 1.8.1: a cow waiting far away, and a column whose herd came */
        uint8_t rec[PARK_BYTES];
        memset(rec, 0, sizeof(rec));
        ow_w32(rec, (uint32_t)FXI(900)); rec[29] = MOB_COW; rec[30] = 7;
        park_clear(&a->park);
        park_add_bytes(&a->park, rec);
        park_add_herd(&a->park, (uint64_t)(uint32_t)-5 << 32 | 9u);
        s.live = &a->park;
    }
    CHECK(save_checkpoint(&s, a, &sim), "checkpoint");
    low_calls = 0; save_low_memory = low_mem; save_test_fail_alloc = 1;   /* 1.9 */
    CHECK(save_checkpoint(&s, a, &sim) && low_calls == 1 && !save_nomem, "1.9: a save short of memory gives back what it can and saves");
    low_calls = 0; save_test_fail_alloc = 2;
    CHECK(!save_checkpoint(&s, a, &sim) && low_calls == 1 && save_nomem, "1.9: still short, the save fails and says why");
    save_test_fail_alloc = 0; save_low_memory = NULL;
    CHECK(save_checkpoint(&s, a, &sim) && !save_nomem, "1.9: and saves again once there is room");
    before = disk_state(b, TS_DIR, &q);
    CHECK(before == (area_hash(a, 1, 0) ^ (uint32_t)p->x ^ 7u), "round trip");
    CHECK(q.x == FXI(3) && q.y == FXI(-2) && q.yaw == 40000 && q.pitch == -1200, "player position");
    CHECK(world_get(b, 1, 70, 1) == log_x && world_get(b, -3, 70, -3) == log_x, "block state kept");
    CHECK(save_open(&s, TS_DIR) && inv_count(&s.sim.who[0].inv, B_LOG) == 200 && s.sim.who[0].inv.sel == 4, "inventory");
    CHECK(s.park.n == 1 && s.park.rec[29] == MOB_COW && s.park.rec[30] == 7 && ow_r32(s.park.rec) == (uint32_t)FXI(900)
          && s.park.herd_n == 1 && s.park.herd[0] == ((uint64_t)(uint32_t)-5 << 32 | 9u), "1.8.1: the creatures waiting far away are kept");
    CHECK(s.sim.who[0].portal == 37 && s.sim.who[0].port_cool == 1 && s.sim.who[0].port_build == 1, "time in a portal kept");
    CHECK(s.sim.who[0].armor[1].item == I_IRON_CHEST && s.sim.who[0].armor[1].used == 5 && s.sim.who[0].armor[3].item == I_DIAMOND_BOOTS
          && !s.sim.who[0].armor[0].count && s.sim.who[0].armor_carry == 13, "armor kept");
    CHECK(s.sim.who[0].has_bed == 1 && s.sim.who[0].bed_x == -7 && s.sim.who[0].bed_y == 66 && s.sim.who[0].bed_z == 9, "the bed the player comes back to is kept");
    CHECK(s.sim.who[0].inv.s[30].item == I_IRON_PICK && s.sim.who[0].inv.s[30].used == 17, "tool wear kept");
    CHECK(s.sim.who[0].food == 35 && s.sim.who[0].tired == 345 && s.sim.drop[0].k.item == I_IRON_PICK && s.sim.drop[0].k.used == 9
          && s.sim.drop[0].x == FXI(5) + 100 && s.sim.drop[0].vy == -300 && s.sim.drop[0].age == 77 && s.sim.drop[0].wait == 5
          && s.sim.drop[1].k.item == B_DOOR && !s.sim.drop[2].k.count, "hunger and items on the ground kept");
    CHECK(s.sim.who[0].health == 45 && s.sim.who[0].air == 120 && s.sim.time == 30000 && s.sim.spawn_y == 71 && s.sim.rng == 777,
          "health, time and spawn kept");
    /* 1.8.4: each in its own slot (they were packed together before) */
    CHECK(s.sim.mob[2].kind == MOB_SHEEP && s.sim.mob[2].health == 25 && s.sim.mob[2].flags == MF_SHEARED
          && s.sim.mob[2].b.x == FXI(4) + 7 && s.sim.mob[2].b.yaw == 1234 && s.sim.mob[2].wait == 33 && s.sim.mob[2].cool == 9
          && !s.sim.mob[0].health && !s.sim.mob[3].health && s.sim.arrow[0].vz == -900 && s.sim.arrow[0].age == 12 && s.sim.arrow[0].from == 1
          && s.sim.who[0].bow_wait == 4 && s.sim.spawner_wait == 321, "creatures and arrows kept");
    CHECK(s.sim.mob[6].kind == MOB_WOLF && (s.sim.mob[6].flags & MF_TAMED) && (s.sim.mob[6].flags & MF_SIT)
          && s.sim.mob[6].timer == 4321 && s.sim.mob[6].wx == FXI(7) && s.sim.mob[6].wz == -FXI(3)
          && s.sim.mob[9].kind == MOB_PIG && s.sim.mob[9].extra == MX_SADDLE && s.sim.mob[6].foe == 10 && s.sim.who[0].riding == 10
          && s.sim.who[0].last_hurt == HURT_LAVA, "tame wolf, saddle, riding and last hurt kept (0.6.1)");
    {
        int k, got = 0;
        for (k = 0; k < FALL_MAX; k++)
            if (s.sim.fall[k].id == B_GRAVEL && s.sim.fall[k].y == FXI(80) && s.sim.fall[k].vy == -500) got++;
        CHECK(got == 1, "falling gravel kept (0.6.1)");
    }
    {
        int fi = -1, ci = -1, k;
        for (k = 0; k < ENT_MAX; k++) {
            if (s.sim.ent[k].kind == ENT_FURNACE) fi = k;
            if (s.sim.ent[k].kind == ENT_CHEST) ci = k;
        }
        CHECK(fi >= 0 && s.sim.ent[fi].x == -9 && s.sim.ent[fi].cook == 41 && s.sim.ent[fi].burn == 300
              && s.sim.ent[fi].s[FURN_IN].item == I_APPLE && s.sim.ent[fi].s[FURN_IN].count == 3, "furnace kept");
        CHECK(ci >= 0 && s.sim.ent[ci].z == -2 && s.sim.ent[ci].s[26].item == B_GLASS && s.sim.ent[ci].s[26].count == 64,
              "chest kept");
    }
    CHECK(file_size(TS_DIR, "r.0.0.orr") > 0 && file_size(TS_DIR, "r.-1.-1.orr") > 0, "region files");
    CHECK(save_is_world_file("r.-1.0.orr") && save_is_world_file("level.oww") && save_is_world_file("world.meta")
          && save_is_world_file("r.3.4.bak") && !save_is_world_file("notes.txt") && !save_is_world_file("level.txt"),
          "world file names");

    /* power cuts during the next checkpoint, which touches four region files and the level log */
    CHECK(open_loaded(&s, a, TS_DIR), "reopen");
    power_cuts(a, b, &s, 77, FXI(9), 1, &old_n, &new_n);
    printf("  power cuts: %d kept the old state, %d the new\n", old_n, new_n);

    /* compaction, including being cut off part way */
    before = disk_state(b, TS_DIR, &q);
    snap_take(&s1, TS_DIR);
    for (cut = 0; ; cut += 499) {
        int ok;
        snap_put(&s1, TS_DIR);
        CHECK(open_loaded(&s, a, TS_DIR), "reopen");
        ow_fail_after = cut;
        ok = save_compact(&s, 1);
        ow_fail_after = -1;
        CHECK(disk_state(b, TS_DIR, &q) == before, "cut during compaction");
        if (ok) break;
    }
    snap_put(&s1, TS_DIR);
    {
        long was = region_bytes(TS_DIR);
        CHECK(open_loaded(&s, a, TS_DIR) && save_compact(&s, 1), "compact");
        CHECK(region_bytes(TS_DIR) < was, "compaction drops old records");
        CHECK(disk_state(b, TS_DIR, &q) == before, "state after compaction");
    }

    /* a compaction whose level log never got written, then cut checkpoints on top of it */
    {
        uint32_t live = 0;
        int k, j;
        snap_put(&s1, TS_DIR);
        CHECK(open_loaded(&s, a, TS_DIR), "reopen");
        for (k = 0; k < REGION_CACHE; k++) {
            const Region *r = &s.reg[k];
            uint32_t l = 0;
            if (!r->used) continue;
            for (j = 0; j < REGION_COLS * s.sec_rows; j++) l += r->sec[j].len;
            for (j = 0; j < r->nextra; j++) l += r->extra[j].len;
            if (r->end > l) live += l;
        }
        ow_fail_after = (long)live;                    /* every region file is rewritten; the level log is not */
        CHECK(!save_compact(&s, 1) && s.unsafe, "compaction without its commit");
        ow_fail_after = -1;
        CHECK(!save_checkpoint(&s, a, &sim), "no checkpoint until reopened");
        CHECK(disk_state(b, TS_DIR, &q) == before, "state after half a compaction");
        old_n = new_n = 0;
        CHECK(open_loaded(&s, a, TS_DIR), "reopen");
        power_cuts(a, b, &s, 91, FXI(5), 2, &old_n, &new_n);
        CHECK(old_n > 0 && new_n == 1, "cuts after half a compaction");
        CHECK(open_loaded(&s, a, TS_DIR) && save_compact(&s, 1), "compact again");
        before = disk_state(b, TS_DIR, &q);
    }

    /* damaged bytes anywhere must be rejected, not crash */
    snap_take(&s1, TS_DIR);
    for (i = 0; i < s1.n; i++) {
        long n = s1.f[i].n, step = n / 16 + 1;
        if (!strcmp(s1.f[i].name, "world.meta")) continue;
        for (cut = 0; cut < n; cut += step) {
            s1.f[i].data[cut] ^= 0x5A;
            snap_put(&s1, TS_DIR);
            disk_state(b, TS_DIR, &q);
            s1.f[i].data[cut] ^= 0x5A;
        }
    }
    snap_put(&s1, TS_DIR);
    CHECK(disk_state(b, TS_DIR, &q) == before, "state after repair");

    /* unreadable data is reported, not silently replaced */
    {
        static bid_t blocks[SEC_CELLS];
        const Region *r;
        SecLoc l;
        int slot;
        FILE *f;
        CHECK(save_open(&s, TS_DIR), "reopen for damage checks");
        CHECK(save_load_section(&s, 1 << 20, 0, 1 << 20, blocks) == SAVE_ABSENT, "absent section");
        CHECK(save_load_section(&s, 0, 4, 0, blocks) == SAVE_OK, "good section");
        for (r = &s.reg[0]; r < &s.reg[REGION_CACHE - 1] && !(r->used && r->rx == 0 && r->rz == 0); r++) { }
        CHECK(r->used && r->rx == 0 && r->rz == 0, "region in cache");
        slot = 4;                                        /* column 0,0, section 4 */
        l = r->sec[slot];
        CHECK(l.len > 0, "section is saved");
        f = fopen(TS_DIR "/r.0.0.orr", "r+b");            /* flip a byte inside it */
        fseek(f, (long)l.off + 30, SEEK_SET);
        { int c = fgetc(f); fseek(f, (long)l.off + 30, SEEK_SET); fputc(c ^ 0x33, f); }
        fclose(f);
        CHECK(save_load_section(&s, 0, 4, 0, blocks) == SAVE_DAMAGED, "damaged section");
        snap_put(&s1, TS_DIR);
        patch_section(TS_DIR, r, &l, name_from_future);
        CHECK(save_load_section(&s, 0, 4, 0, blocks) == SAVE_NEWER, "section with a block from a newer build");
        snap_put(&s1, TS_DIR);
        patch_section(TS_DIR, r, &l, name_too_long);
        CHECK(save_load_section(&s, 0, 4, 0, blocks) == SAVE_DAMAGED, "damaged palette name");
        snap_put(&s1, TS_DIR);
        CHECK(save_load_section(&s, 0, 4, 0, blocks) == SAVE_OK, "repaired section");

        /* a region file cut short inside a record: what it lost reads as damaged, not as never saved.
         * (A cut exactly between two records looks like a compacted file and reads as a shorter save.) */
        {
            uint32_t keep = l.off + l.len + 9;
            int lost = 0, sy, cx, cz;
            CHECK(truncate(TS_DIR "/r.0.0.orr", (off_t)keep) == 0, "truncate");
            CHECK(save_open(&s, TS_DIR), "reopen truncated");
            CHECK(save_load_section(&s, 0, 4, 0, blocks) == SAVE_OK, "section before the cut");
            for (cz = 0; cz < 2; cz++) for (cx = 0; cx < 2; cx++) for (sy = 0; sy < WORLD_SECS_Y; sy++)
                lost += save_load_section(&s, cx, sy, cz, blocks) == SAVE_DAMAGED;
            CHECK(lost > 0, "sections after the cut are damaged");
            world_reset(b, s.meta.seed, &s);
            fill(b);
            CHECK(b->damaged > 0, "world counts damaged sections");
            snap_put(&s1, TS_DIR);
        }
    }

    /* records of other kinds survive checkpoints, compaction and reopening */
    {
        static const char note[] = "a chest from a newer build";
        char got[64];
        int n;
        CHECK(open_loaded(&s, a, TS_DIR), "reopen");
        CHECK(save_put_extra(&s, 40, 1, 3, 1, note, sizeof(note)), "put extra");
        CHECK(!save_put_extra(&s, 3, 1, 3, 1, note, sizeof(note)), "reserved type refused");
        CHECK(save_get_extra(&s, 40, 1, 3, 1, got, sizeof(got)) == (int)sizeof(note), "extra before checkpoint");
        random_edits(a, 20, 123);
        CHECK(save_checkpoint(&s, a, &sim), "checkpoint with extra");
        CHECK(save_put_extra(&s, 41, 300, 0, -300, note, 5), "extra in a far region");
        CHECK(save_checkpoint(&s, NULL, &sim), "checkpoint with only an extra");
        CHECK(file_size(TS_DIR, "r.9.-10.orr") > 0, "far region file");
        before = disk_state(b, TS_DIR, &q);
        CHECK(open_loaded(&s, a, TS_DIR) && save_compact(&s, 1), "compact with extras");
        CHECK(save_open(&s, TS_DIR), "reopen");
        memset(got, 0, sizeof(got));
        n = save_get_extra(&s, 40, 1, 3, 1, got, sizeof(got));
        CHECK(n == (int)sizeof(note) && !strcmp(got, note), "extra after compaction");
        CHECK(save_get_extra(&s, 41, 300, 0, -300, got, sizeof(got)) == 5, "far extra");
        CHECK(save_get_extra(&s, 40, 1, 2, 1, got, sizeof(got)) == -1, "missing extra");
        CHECK(disk_state(b, TS_DIR, &q) == before, "blocks after compaction with extras");
    }

    /* worlds from newer builds: readable ones are never written, others are refused */
    snap_take(&s1, TS_DIR);
    {
        CHECK(rewrite_meta(TS_DIR, SAVE_FORMAT + 1, SAVE_FORMAT, DATA_VERSION), "meta: newer format");
        snap_take(&s2, TS_DIR);
        CHECK(open_loaded(&s, a, TS_DIR) && s.readonly && !s.too_new, "newer format opens read-only");
        random_edits(a, 30, 9);
        CHECK(save_checkpoint(&s, a, &sim) && save_compact(&s, 1), "read-only save calls succeed");
        snap_take(&s1, TS_DIR);
        CHECK(snap_same(&s1, &s2), "read-only world unchanged on disk");
        CHECK(rewrite_meta(TS_DIR, SAVE_FORMAT, SAVE_FORMAT, DATA_VERSION + 1), "meta: newer blocks");
        CHECK(save_open(&s, TS_DIR) && s.readonly, "newer data version opens read-only");
        CHECK(rewrite_meta(TS_DIR, SAVE_FORMAT + 1, SAVE_FORMAT + 1, DATA_VERSION), "meta: needs newer reader");
        CHECK(!save_open(&s, TS_DIR) && s.too_new, "newer reader refused");
        CHECK(rewrite_meta(TS_DIR, SAVE_FORMAT, SAVE_FORMAT, DATA_VERSION), "meta: back");
        CHECK(save_open(&s, TS_DIR) && !s.readonly && !s.too_new, "opens normally again");
        /* 1.9.8: a world from before DATA_OLDEST doesn't open, says why, and isn't touched */
        CHECK(rewrite_meta(TS_DIR, SAVE_FORMAT, SAVE_FORMAT, DATA_OLDEST - 1), "meta: an older world");
        snap_take(&s1, TS_DIR);
        CHECK(!save_open(&s, TS_DIR) && s.too_old && !s.too_new, "1.9.8: an older world is refused");
        snap_take(&s2, TS_DIR);
        CHECK(snap_same(&s1, &s2), "1.9.8: and left as it was on disk");
        CHECK(rewrite_meta(TS_DIR, SAVE_FORMAT, SAVE_FORMAT, DATA_VERSION) && save_open(&s, TS_DIR) && !s.too_old, "meta: back again");
    }

    /* far more sections than format 1 could hold */
    {
        World *big = new_world(12, 100), *big2 = new_world(12, 100);
        int k, saved = 0, ok = 1, cx, cz, sy;
        uint32_t h;
        static bid_t blocks[SEC_CELLS];
        mkdir(TS_DIR "_big", 0777);
        snap_free(&s2);
        snap_put(&s2, TS_DIR "_big");
        CHECK(save_create(&s, TS_DIR "_big", &m), "create big");
        world_reset(big, m.seed, &s);
        fill(big);
        world_set(big, 190, 60, -190, B_GLASS);
        for (k = 0; k < big->dim * big->dim; k++) big->cols[k].unsaved = 0xFFu << SEC_BELOW;
        CHECK(save_checkpoint(&s, big, &sim), "checkpoint 5000 sections");
        h = area_hash(big, 12, 0);
        CHECK(save_open(&s, TS_DIR "_big"), "reopen big");
        for (cz = -12; cz <= 12; cz++) for (cx = -12; cx <= 12; cx++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
            int st = save_load_section(&s, cx, sy, cz, blocks);
            saved += st == SAVE_OK;
            ok &= st == SAVE_OK;
        }
        CHECK(ok && saved == 25 * 25 * WORLD_SECS_Y && saved > 4096, "every section saved");
        world_reset(big2, m.seed, &s);
        fill(big2);
        CHECK(area_hash(big2, 12, 0) == h && world_get(big2, 190, 60, -190) == B_GLASS && !big2->damaged, "big round trip");
    }
    snap_free(&s1);
    snap_free(&s2);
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
    static uint8_t file[600000];             /* 0.8.3: the start state holds 1024 block entities, about 194 KB; 1.9: and 256 KB for what waits far away */
    Sim s;
    SimIn in;

    h1 = sim_scripted(a, "build/t1.orp");
    h2 = sim_selftest(c);
    h3 = sim_selftest(d);
    CHECK(h1 == h2 && h2 == h3, "sim digest depends on view radius");
    printf("  sim digest: %08X\n", (unsigned)h1);

    r = replay_run(c, "build/t1.orp", &dg, &ticks, &complete);
    CHECK(r == 1 && complete && dg == h1 && ticks == 1200, "replay reproduces the recorded digest");
    r = replay_run(d, "build/t1.orp", &rd, &ticks, &complete);
    CHECK(r == 1 && complete && rd == h1, "replay at another radius");

    f = fopen("build/t1.orp", "rb");
    size = f ? (long)fread(file, 1, sizeof(file), f) : 0;
    if (f) fclose(f);
    CHECK(size > 1200 * SIMIN_BYTES / 2 && size < (long)sizeof(file), "replay file size sane");

    /* a flipped byte in the input stream must be noticed */
    file[size - 4000] ^= 0x10;
    f = fopen("build/t2.orp", "wb"); fwrite(file, 1, (size_t)size, f); fclose(f);
    file[size - 4000] ^= 0x10;
    r = replay_run(c, "build/t2.orp", &rd, &ticks, &complete);
    CHECK(r != 1 || !complete, "corrupted replay is not reported as verified");

    /* a cut-off recording (crash) still replays up to the last full block */
    f = fopen("build/t3.orp", "wb"); fwrite(file, 1, (size_t)size - 200, f); fclose(f);
    r = replay_run(c, "build/t3.orp", &rd, &ticks, &complete);
    CHECK(r == 1 && !complete && ticks > 1000 && ticks < 1200, "truncated replay replays what is there");
    CHECK(replay_run(c, "build/missing.orp", &rd, &ticks, &complete) == 0, "missing replay file");

    /* no terrain around the player: the tick must do nothing at all */
    world_reset(c, 5, NULL);
    sim_init(&s, 1);
    memset(&in, 0, sizeof(in));
    in.fwd = 1;
    s.who[0].pl.x = FXI(8); s.who[0].pl.y = FXI(80); s.who[0].pl.z = FXI(8);
    CHECK(!sim_ready(c, &s), "no terrain yet");
    CHECK((sim_step(c, &s, &in) & SIM_EV_STALL) && s.ticks == 0 && s.who[0].pl.y == FXI(80), "stalled tick changes nothing");
    free(c); free(d);
}

/* ---- survival: crafting, the furnace through screen actions, fall damage, day and night ---- */
static uint32_t step_n(World *w, Sim *s, const SimIn *in, int n)
{
    uint32_t ev = 0;
    while (n-- > 0) ev |= sim_step(w, s, in);
    return ev;
}

static void test_survival(World *w)
{
    static Sim s;
    SimIn in;
    int y, k, fx;
    BlockEnt *e;
    world_reset(w, 7, NULL);
    fill(w);
    for (y = WORLD_H - 1; y > 0 && !BLOCKS[world_get(w, 8, y, 8)].solid; y--) { }
    sim_init(&s, 0);
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(8) + 2048; s.who[0].pl.y = FXI(y + 1); s.who[0].fall_top = s.who[0].pl.y;
    s.spawn_x = 8; s.spawn_y = y + 1; s.spawn_z = 8;
    slots_add(s.who[0].inv.s, INV_N, B_LOG, 3);
    slots_add(s.who[0].inv.s, INV_N, B_COBBLE, 2);
    slots_add(s.who[0].inv.s, INV_N, I_COAL, 1);
    memset(&in, 0, sizeof(in));
    in.held = SIM_PAUSED;
    in.craft = 1;
    CHECK((sim_step(w, &s, &in) & SIM_EV_CRAFTED) && inv_count(&s.who[0].inv, B_PLANKS) == 4 && inv_count(&s.who[0].inv, B_LOG) == 2,
          "craft planks by hand");
    for (k = 0; k < RECIPE_N && RECIPES[k].out != I_WOOD_PICK; k++) { }
    in.craft = (uint8_t)(k + 1);
    CHECK((sim_step(w, &s, &in) & SIM_EV_CRAFT_FAIL) && !inv_count(&s.who[0].inv, I_WOOD_PICK), "a pickaxe needs a table");
    CHECK(sky_dark(0) == 0 && sky_dark(DAY_TICKS / 2 + 3000) == 11, "day and night");

    /* a furnace beside the player, filled and emptied with screen actions */
    fx = 10;
    world_set(w, fx, y + 1, 8, B_FURNACE);
    e = &s.ent[0];
    memset(e, 0, sizeof(*e));
    e->kind = ENT_FURNACE; e->x = fx; e->y = (uint8_t)(y + 1); e->z = 8;
    s.who[0].open = OPEN_FURNACE; s.who[0].open_x = fx; s.who[0].open_y = y + 1; s.who[0].open_z = 8;
    in.craft = 0;
    in.op = OP_MOVE;
    for (k = 0; k < INV_N && s.who[0].inv.s[k].item != B_COBBLE; k++) { }
    in.a = (uint8_t)k; in.b = SLOT_C + FURN_IN;
    sim_step(w, &s, &in);
    for (k = 0; k < INV_N && s.who[0].inv.s[k].item != I_COAL; k++) { }
    in.a = (uint8_t)k; in.b = SLOT_C + FURN_FUEL;
    sim_step(w, &s, &in);
    CHECK(e->s[FURN_IN].count == 2 && e->s[FURN_FUEL].count == 1 && !inv_count(&s.who[0].inv, B_COBBLE), "fill the furnace");
    in.op = OP_CLOSE;
    sim_step(w, &s, &in);
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2 * COOK_TICKS + 20);
    CHECK(e->s[FURN_OUT].item == B_STONE && e->s[FURN_OUT].count == 2 && !e->s[FURN_IN].count && e->burn > 0,
          "the furnace smelts cobblestone into stone");

        CHECK(BLOCKS[world_get(w, fx, y + 1, 8)].props && strstr(BLOCKS[world_get(w, fx, y + 1, 8)].props, "lit=true")
          && BLOCKS[world_get(w, fx, y + 1, 8)].emit, "a burning furnace looks lit");

    /* a fall of ten blocks costs 35 of 100 (food below 90, so nothing heals meanwhile) */
    s.who[0].food = 85;
    s.who[0].pl.y += FXI(10); s.who[0].fall_top = s.who[0].pl.y; s.who[0].pl.vy = 0; s.who[0].health = HEALTH_MAX;
    step_n(w, &s, &in, 60);
    CHECK(s.who[0].health == HEALTH_MAX - 35, "fall damage");
    printf("  survival: health %d after a 10-block fall\n", s.who[0].health);

    /* hunger: nearly full food heals, empty food hurts down to one half heart, apples fill it */
    s.who[0].food = FOOD_MAX; s.who[0].health = 50; s.who[0].tired = 0;
    step_n(w, &s, &in, 400);
    CHECK(s.who[0].health == 75 && s.who[0].food < FOOD_MAX, "full food heals and costs food");
    s.who[0].food = 0; s.who[0].health = 15;
    step_n(w, &s, &in, 400);
    CHECK(s.who[0].health == 5, "an empty food bar hurts, but never kills");
    memset(&s.who[0].inv.s[0], 0, sizeof(Slot));
    s.who[0].inv.s[0].item = I_APPLE; s.who[0].inv.s[0].count = 2;
    in.sel = 0; in.op = OP_EAT;
    sim_step(w, &s, &in);
    CHECK(s.who[0].food == 20 && s.who[0].inv.s[0].count == 1, "an apple fills 20");
    in.op = 0;

    /* a thrown stack lies on the ground, then comes back when the player walks over it */
    s.who[0].food = FOOD_MAX; s.who[0].health = HEALTH_MAX;
    s.who[0].inv.s[1].item = B_DIRT; s.who[0].inv.s[1].count = 5;
    in.op = OP_DROP; in.a = 1;
    sim_step(w, &s, &in);
    in.op = 0;
    for (k = 0; k < DROP_MAX && s.drop[k].k.item != B_DIRT; k++) { }
    CHECK(k < DROP_MAX && s.drop[k].k.count == 5 && !inv_count(&s.who[0].inv, B_DIRT), "a thrown stack lands on the ground");
    step_n(w, &s, &in, 30);
    CHECK(s.drop[k].k.count == 5 && s.drop[k].vy == 0 && !(s.drop[k].y & (FX_ONE - 1))
          && BLOCKS[world_get(w, fx_floor(s.drop[k].x), fx_floor(s.drop[k].y) - 1, fx_floor(s.drop[k].z))].solid,
          "it falls to the floor and waits");
    s.who[0].pl.x = s.drop[k].x; s.who[0].pl.z = s.drop[k].z;
    CHECK((step_n(w, &s, &in, 20) & SIM_EV_PICKED) && inv_count(&s.who[0].inv, B_DIRT) == 5 && !s.drop[k].k.count,
          "walking over it picks it up");

    /* dying leaves everything carried where the player fell; 1.8.4: in a grave there */
    {
        int32_t dx = fx_floor(s.who[0].pl.x), dz = fx_floor(s.who[0].pl.z);
        int on_ground = 0, total = 0, carried = 0, kept = 0, back = 0;
        for (k = 0; k < INV_N; k++) carried += s.who[0].inv.s[k].count;
        s.who[0].health = 0;
        CHECK(sim_step(w, &s, &in) & SIM_EV_DIED, "died");
        for (k = 0; k < INV_N; k++) total += s.who[0].inv.s[k].count;
        for (k = 0; k < DROP_MAX; k++) on_ground += s.drop[k].k.count;
        for (k = 0; k < ENT_MAX; k++) if (s.ent[k].kind == ENT_GRAVE || s.ent[k].kind == ENT_GRAVE2) {
            int j;
            for (j = 0; j < CHEST_N; j++) kept += s.ent[k].s[j].count;
        }
        CHECK(total == 0 && carried > 5 && !on_ground && kept == carried && s.who[0].has_grave && world_get(w, s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z) == B_GRAVE
              && abs(s.who[0].grave_x - dx) <= 2 && abs(s.who[0].grave_z - dz) <= 2, "1.8.4: the items wait in a grave where the player died");
        CHECK(s.who[0].health == HEALTH_MAX && s.who[0].food == FOOD_MAX, "respawn with full health and food");
        grave_use(w, &s, &s.who[0], s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z);
        for (k = 0; k < INV_N; k++) back += s.who[0].inv.s[k].count;
        CHECK(back == carried && !s.who[0].has_grave && world_get(w, s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z) == B_AIR, "1.8.4: using the grave gives everything back");
    }
}

/* ---- slabs, stairs and doors ---- */
static int fine_quads(World *w, int32_t x, int32_t y, int32_t z)
{
    Column *c;
    const MeshChunk *m;
    int i, n = 0;
    world_mesh_step(w, 100000);
    c = world_column(w, x >> 4, z >> 4);
    for (m = c->sec[y >> 4]->mesh; m; m = m->next) for (i = 0; i < m->n; i++) if (m->q[i].face & QUAD_FINE) n++;
    return n;
}

static void test_shapes(World *w)
{
    static Sim s;
    SimIn in;
    int y = 100, k, x, z, slab = state_from_name("oak_slab[type=top]"), door;
    world_reset(w, 7, NULL);
    fill(w);
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {     /* a stone floor high above the land */
        world_set(w, x, y, z, B_STONE);
        for (k = y + 1; k < y + 6; k++) world_set(w, x, k, z, B_AIR);
    }
    CHECK(slab >= B_COUNT && BLOCKS[slab].shape == SHAPE_SLAB_HIGH, "slab states");
    CHECK(state_from_name("oak_door[facing=west,half=upper,open=true]") > 0 && state_from_name("furnace[facing=east,lit=true]") > 0,
          "door and lit furnace states");

    /* drawing: a slab is six faces in quarter blocks, a stair twelve less the hidden ones */
    world_set(w, 8, y + 1, 8, B_PLANK_SLAB);
    CHECK(fine_quads(w, 8, y + 1, 8) == 5, "a slab on the ground shows five faces");
    {
        Quad q;
        uint8_t pos[4][3], uv[4][2];
        q.x = 32; q.y = 2; q.z = 32; q.w = 4; q.h = 4; q.face = 2 | QUAD_FINE; q.tex = 0; q.light = 0;
        quad_corners(&q, pos, uv);
        CHECK(pos[0][1] == 2 && pos[2][1] == 2 && (pos[0][0] == 32 || pos[0][0] == 36), "the top of a slab sits half way up");
        q.x = 2; q.y = 2; q.z = 2; q.w = 1; q.h = 1; q.face = 0;
        quad_corners(&q, pos, uv);
        CHECK(pos[0][0] == 12 && uv[0][1] == 4 && uv[2][1] == 0, "whole-block quads come out in quarters");
    }

    /* walking into the slab steps up onto it; a stair too; a full block stops the player */
    sim_init(&s, 0);
    s.who[0].pl.x = FXI(6) + 2048; s.who[0].pl.z = FXI(8) + 2048; s.who[0].pl.y = FXI(y + 1); s.who[0].pl.yaw = 16384;   /* looking +x */
    s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    in.yaw = 16384;
    step_n(w, &s, &in, 5);
    in.fwd = 1;
    {
        fx32 top = 0;
        for (k = 0; k < 30; k++) { sim_step(w, &s, &in); if (s.who[0].pl.y > top) top = s.who[0].pl.y; }
        CHECK(top == FXI(y + 1) + 2048 && s.who[0].pl.x > FXI(10), "walk up over a slab");
    }
    world_set(w, 8, y + 1, 8, B_STONE);                    /* a whole block is too high to step onto */
    s.who[0].pl.x = FXI(6) + 2048; s.who[0].pl.y = FXI(y + 1); s.who[0].pl.vx = 0; s.who[0].pl.vy = 0;
    step_n(w, &s, &in, 30);
    CHECK(s.who[0].pl.x < FXI(8) && s.who[0].pl.y < FXI(y + 2), "a full block stops the player");
    world_set(w, 8, y + 1, 8, B_AIR);

    /* placing: slab on slab makes a full block; a door goes in as two halves and opens and shuts */
    sim_init(&s, 0);
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(8) + 328; s.who[0].pl.y = FXI(y + 1); s.who[0].fall_top = s.who[0].pl.y;
    s.who[0].inv.s[0].item = B_PLANK_SLAB; s.who[0].inv.s[0].count = 2;
    s.who[0].inv.s[1].item = B_DOOR; s.who[0].inv.s[1].count = 1;
    memset(&in, 0, sizeof(in));
    in.yaw = 0; in.pitch = -8192;                          /* looking +z and 45 degrees down, at the next block */
    step_n(w, &s, &in, 3);
    {
        RayHit r = player_raycast(w, &s.who[0].pl);
        int32_t tx = r.px, ty = r.py, tz = r.pz;
        CHECK(r.hit && r.py == y + 1, "aiming at the ground ahead");
        in.press = SIM_PLACE;
        sim_step(w, &s, &in);
        CHECK(world_get(w, tx, ty, tz) == B_PLANK_SLAB, "a slab on the ground is a bottom slab");
        sim_step(w, &s, &in);
        CHECK(world_get(w, tx, ty, tz) == B_PLANKS && !s.who[0].inv.s[0].count, "slab on slab makes planks");
        world_set(w, tx, ty, tz, B_AIR);
        in.sel = 1;
        sim_step(w, &s, &in);
        door = world_get(w, tx, ty, tz);
        CHECK(state_base(door) == B_DOOR && state_base(world_get(w, tx, ty + 1, tz)) == B_DOOR
              && strstr(BLOCKS[door].props, "open=false") && !s.who[0].inv.s[1].count, "a door is placed as two halves");
        CHECK(sim_step(w, &s, &in) & SIM_EV_DOOR, "using a door");
        CHECK(strstr(BLOCKS[world_get(w, tx, ty, tz)].props, "open=true") && strstr(BLOCKS[world_get(w, tx, ty + 1, tz)].props, "open=true"),
              "both halves open");
        s.who[0].pl.x = FXI(8) + 200;                             /* the open door is along the side now */
        CHECK(sim_step(w, &s, &in) & SIM_EV_DOOR, "using it again");
        CHECK(strstr(BLOCKS[world_get(w, tx, ty, tz)].props, "open=false"), "shut again");
        s.who[0].pl.x = FXI(8) + 2048;
        /* breaking the top half takes the bottom too, and leaves one door on the ground */
        in.press = 0; in.held = SIM_BREAK; in.pitch = 2000;
        s.who[0].inv.sel = 0; in.sel = 0;
        for (k = 0; k < 200 && state_base(world_get(w, tx, ty, tz)) == B_DOOR; k++) sim_step(w, &s, &in);
        CHECK(world_get(w, tx, ty, tz) == B_AIR && world_get(w, tx, ty + 1, tz) == B_AIR, "a broken door goes whole");
        in.held = 0;
        step_n(w, &s, &in, 60);
        CHECK(inv_count(&s.who[0].inv, B_DOOR) == 1 || (s.drop[0].k.item == B_DOOR && s.drop[0].k.count == 1), "one door back");
    }
}

/* ---- 0.5: the version 2 terrain, liquids, falling blocks, plants, buckets ---- */
static void queue(Sim *s, int32_t x, int32_t y, int32_t z)      /* what an edit by the player does */
{
    BlockTick *t;
    if (s->nticks >= TICK_MAX) { printf("  queue full\n"); return; }
    t = &s->tick[s->nticks++];
    t->x = x; t->y = (int16_t)y; t->z = z; t->wait = 0;
}

static int ds_cull, sky_open;            /* count as plat/ds draws; is the eye under open sky */
/* sections a DS-sized view would send from an eye, counting only faces that point at it (like plat/ds) */
static int ds_vis;                       /* 0.7.5: skip sections the cave-culling walk did not reach */
static long ds_tests;                    /* 0.9.1: quads the DSi's frustum test looks at */
static int ds_view_quads(World *w, fx32 ex, fx32 ey, fx32 ez, uint16_t yaw)
{
    int i, sy, n = 0;
    Frustum view;
    view_set(&view, yaw, 0, 3824, 2868);
    if (ds_vis) world_cull(w, fx_floor(ex), fx_floor(ey), fx_floor(ez));
    sky_open = (world_light(w, fx_floor(ex), fx_floor(ey), fx_floor(ez)) >> 4) == 15;
    for (i = 0; i < w->dim * w->dim; i++) {
        const Column *c = &w->cols[i];
        if (!c->loaded) continue;
        for (sy = W_SY0(w); sy < W_SY1(w); sy++) {   /* 1.6.3: a tall world's too */
            const MeshChunk *m;
            fx32 vx = FXI(c->cx * 16) - ex, vy = FXI(sy * 16) - ey, vz = FXI(c->cz * 16) - ez;
            int k;
            if (!view_visible(vx + FXI(8), vy + FXI(8), vz + FXI(8), yaw, 0, 3824, 2868)) continue;
            if (ds_vis && !WORLD_SEEN(w, c->sec[sy])) continue;
            for (m = c->sec[sy]->mesh; m; m = m->next) for (k = 0; k < m->n; k++) {
                const Quad *q = &m->q[k];
                int front;
                switch (q->face) {
                case 0: front = vx + FXI(q->x + 1) < 0; break;
                case 1: front = vx + FXI(q->x) > 0; break;
                case 2: front = vy + FXI(q->y + 1) < 0; break;
                case 3: front = vy + FXI(q->y) > 0; break;
                case 4: front = vz + FXI(q->z + 1) < 0; break;
                case 5: front = vz + FXI(q->z) > 0; break;
                default: front = !(q->face & 1);       /* fine quads come in back-to-back pairs: the hardware drops one */
                }
                if (front && ds_cull) {                /* what plat/ds skips: unlit faces under open sky, far plants */
                    int32_t dx = fx_floor(vx) + 8, dy = fx_floor(vy) + 8, dz = fx_floor(vz) + 8;
                    if (q->light == 0 && sky_open) front = 0;
                    if (q->light == 0 && !sky_open && !quad_within(q, vx, vy, vz, 12)) front = 0;   /* 1.6.3: no unlit face past 12 */
                    if (IS_NEAR_PLANT_TEX(QUAD_TEX(q)) && dx * dx + dy * dy + dz * dz > 20 * 20) front = 0;
                    if (front && !quad_within(q, vx, vy, vz, DS_REACH(w))) front = 0;   /* 0.7.6: the round view */
                }
                if (front) { ds_tests++; front = quad_in_view(&view, q, vx, vy, vz); }   /* only what is inside the view (plat/ds tests it too); 0.9.1: counted */
                n += front;
            }
        }
    }
    return n;
}

static int busiest_view(World *w, int gen, uint64_t seed, int32_t x, int32_t z)
{
    int yaw, most = 0;
    fx32 ey;
    world_reset(w, seed, NULL);
    w->gen = (uint16_t)gen;
    w->lean_mesh = 1;
    world_set_center(w, floor_shift(x, 4), floor_shift(z, 4));
    fill(w);
    while (world_mesh_step(w, 64)) { }
    {   /* stand on the ground (the eye is 1.6 blocks up), out from under any tree */
        int top = WORLD_H - 1;
        while (top > 0 && !BLOCKS[world_get(w, x, top, z)].solid) top--;
        ey = FXI(top + 1) + 6554;
    }
    for (yaw = 0; yaw < 65536; yaw += 8192) {
        int n = ds_view_quads(w, FXI(x), ey, FXI(z), (uint16_t)yaw);
        if (n > most) most = n;
    }
    w->lean_mesh = 0;
    return most;
}

/* 0.7.5 cave culling: an open world sees everything, a sealed stone box sees only itself and the ground it
 * walls in, and the busiest DSi spots in each biome send fewer faces */
static void test_cull_counts(World *w)
{
    static const int SPOT[][2] = { {0, 0}, {300, -200}, {-640, 512}, {1500, 900}, {-2200, -1800}, {64, 2600} };
    int i, worst = 0, worst_cut = 0, total = 0, total_cut = 0, sy, n = 0, seen = 0;
    ds_cull = 1;
    for (i = 0; i < (int)(sizeof(SPOT) / sizeof(SPOT[0])); i++) {
        int a, b;
        ds_vis = 0;
        a = busiest_view(w, 3, 1234, SPOT[i][0], SPOT[i][1]);
        ds_vis = 1;
        b = busiest_view(w, 3, 1234, SPOT[i][0], SPOT[i][1]);
        ds_vis = 0;
        CHECK(b <= a, "culling never adds faces");
        if (a > worst) worst = a;
        if (b > worst_cut) worst_cut = b;
        total += a; total_cut += b;
    }
    ds_cull = 0;
    printf("  cave culling at 6 DSi spots: busiest %d -> %d faces, all spots %d -> %d\n", worst, worst_cut, total, total_cut);
    {   /* in caves: an eye in open air deep down at each spot, looking 8 ways */
        int a = 0, b = 0, caves = 0;
        ds_cull = 1;
        for (i = 0; i < (int)(sizeof(SPOT) / sizeof(SPOT[0])); i++) {
            int x0 = SPOT[i][0], z0 = SPOT[i][1], x, y, z, found = 0, yaw;
            world_reset(w, 1234, NULL);
            w->gen = 3;
            w->lean_mesh = 1;
            world_set_center(w, floor_shift(x0, 4), floor_shift(z0, 4));
            fill(w);
            while (world_mesh_step(w, 64)) { }
            for (y = 20; y < 40 && !found; y++) for (z = z0 - 8; z < z0 + 8 && !found; z++) for (x = x0 - 8; x < x0 + 8 && !found; x++)
                if (world_get(w, x, y, z) == B_AIR && world_get(w, x, y + 1, z) == B_AIR && !(world_light(w, x, y, z) >> 4)) {
                    found = 1;
                    caves++;
                    for (yaw = 0; yaw < 65536; yaw += 8192) {
                        ds_vis = 0;
                        a += ds_view_quads(w, FXI(x) + 2048, FXI(y + 1) + 2048, FXI(z) + 2048, (uint16_t)yaw);
                        ds_vis = 1;
                        b += ds_view_quads(w, FXI(x) + 2048, FXI(y + 1) + 2048, FXI(z) + 2048, (uint16_t)yaw);
                        ds_vis = 0;
                    }
                }
            w->lean_mesh = 0;
        }
        ds_cull = 0;
        CHECK(b <= a, "culling never adds faces in caves");
        printf("  cave culling in %d caves (8 ways each): %d -> %d faces\n", caves, a, b);
    }

    /* underground: in a sealed room 40 blocks down, almost nothing is seen */
    world_reset(w, 1234, NULL);
    w->gen = 3;
    world_set_center(w, 0, 0);
    fill(w);
    {
        int x, y, z;
        for (y = 18; y <= 22; y++) for (z = 2; z <= 6; z++) for (x = 2; x <= 6; x++)
            world_set(w, x, y, z, (x == 2 || x == 6 || y == 18 || y == 22 || z == 2 || z == 6) ? B_STONE : B_AIR);
        for (y = 14; y <= 26; y++) for (z = -2; z <= 10; z++) for (x = -2; x <= 10; x++)   /* thick walls */
            if (x < 2 || x > 6 || y < 18 || y > 22 || z < 2 || z > 6) world_set(w, x, y, z, B_STONE);
    }
    while (world_mesh_step(w, 64)) { }
    world_cull(w, 4, 20, 4);
    for (i = 0; i < w->dim * w->dim; i++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
        if (!w->cols[i].loaded) continue;
        n++;
        seen += WORLD_SEEN(w, w->cols[i].sec[sy]);
    }
    CHECK(!w->cull_off && seen <= 8, "a sealed room sees only the sections around it");
    printf("  sealed room deep down: %d of %d sections seen\n", seen, n);
    {   /* 1.9: kept answers (the DSi): the same, and a shaft dug up to the sky opens the view the frame it is meshed */
        int a = 0, b = 0, c2 = 0, y;
        w->cull_keep = 1;
        world_cull(w, 4, 20, 4);
        world_cull(w, 4, 20, 4);                     /* kept */
        for (i = 0; i < w->dim * w->dim; i++) if (w->cols[i].loaded) for (sy = 0; sy < WORLD_SECS_Y; sy++) a += WORLD_SEEN(w, w->cols[i].sec[sy]);
        CHECK(a == seen, "a kept cull is the same");
        for (y = 22; y < W_Y1(w); y++) world_set(w, 4, y, 4, B_AIR);
        world_mesh_near(w, 64);
        while (world_mesh_step(w, 64)) { }
        world_cull(w, 4, 20, 4);
        for (i = 0; i < w->dim * w->dim; i++) if (w->cols[i].loaded) for (sy = 0; sy < WORLD_SECS_Y; sy++) b += WORLD_SEEN(w, w->cols[i].sec[sy]);
        w->cull_keep = 0;
        world_cull(w, 4, 20, 4);
        for (i = 0; i < w->dim * w->dim; i++) if (w->cols[i].loaded) for (sy = 0; sy < WORLD_SECS_Y; sy++) c2 += WORLD_SEEN(w, w->cols[i].sec[sy]);
        CHECK(b == c2 && b > seen, "after digging, the kept cull is the fresh one");
        for (y = 22; y < W_Y1(w); y++) world_set(w, 4, y, 4, B_STONE);
        while (world_mesh_step(w, 64)) { }
        printf("  kept cave culling: %d sections, %d after a shaft to the sky\n", a, b);
    }
    /* up in the open air everything around is seen */
    world_cull(w, 4, 120, 4);
    for (i = 0, seen = 0; i < w->dim * w->dim; i++) if (w->cols[i].loaded) seen += WORLD_SEEN(w, w->cols[i].sec[WORLD_SECS_Y - 1]);
    CHECK(seen == w->dim * w->dim, "open sky sees every top section");
}

static void test_world05(void)
{
    static bid_t s1[SEC_CELLS], s2[SEC_CELLS];
    static Sim s;
    World *w = new_world(3, 30000);
    SimIn in;
    int found[BIOME_COUNT] = { 0 }, i, x, z, sy, kinds = 0, diff = 0;
    long count[B_COUNT + 64];
    uint32_t h = 0;

    /* version 2 is a pure function too, and it is not version 1 */
    gen_section(99, 2, 3, 2, -5, s1);
    gen_section(99, 2, 3, 2, -5, s2);
    CHECK(!memcmp(s1, s2, sizeof(s1)), "gen 2 repeats");
    gen_section(99, 1, 3, 3, -5, s2);
    gen_section(99, 2, 3, 3, -5, s1);
    for (i = 0; i < SEC_CELLS; i++) diff += s1[i] != s2[i];
    CHECK(diff > 0, "gen 2 differs from gen 1");

    /* every biome shows up, and the new blocks are all there somewhere */
    for (z = -4096; z < 4096; z += 64) for (x = -4096; x < 4096; x += 64) {
        int b = gen_biome(1234, x, z);
        if (!found[b]++) kinds++;
    }
    CHECK(kinds == BIOME_COUNT, "every biome appears");
    memset(count, 0, sizeof(count));
    for (z = -6; z <= 6; z++) for (x = -6; x <= 6; x++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
        gen_section(1234, 2, x * 9, sy, z * 9, s1);
        for (i = 0; i < SEC_CELLS; i++) count[state_base(s1[i])]++;
        if (x == 0 && z == 0) h = ov_crc32_blocks(h, s1);
    }
    CHECK(count[B_GOLD_ORE] && count[B_DIAMOND_ORE] && count[B_LAVA] && count[B_GRAVEL], "gen 2 ores, gravel, lava");
    CHECK(count[B_TALL_GRASS] && count[B_DANDELION] + count[B_ROSE] && count[B_LEAVES], "gen 2 plants and trees");
    printf("  gen 2 hash: %08X  (gold %ld, diamond %ld, lava %ld, cactus %ld, ice %ld)\n", (unsigned)h,
           count[B_GOLD_ORE], count[B_DIAMOND_ORE], count[B_LAVA], count[B_CACTUS], count[B_ICE]);

    /* version 3 adds the rest of Beta's world on top of version 2 */
    memset(count, 0, sizeof(count));
    for (z = -6; z <= 6; z++) for (x = -6; x <= 6; x++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
        gen_section(1234, 3, x * 9, sy, z * 9, s1);
        for (i = 0; i < SEC_CELLS; i++) count[state_base(s1[i])]++;
    }
    CHECK(count[B_BIRCH_LOG] && count[B_SPRUCE_LOG] && count[B_SPRUCE_LEAVES] && count[B_LOG], "gen 3 trees");
    CHECK(count[B_SUGAR_CANE] && count[B_CLAY] && count[B_SNOW_LAYER] && count[B_PUMPKIN], "gen 3 cane, clay, snow, pumpkins");
    CHECK(count[B_LAPIS_ORE] && count[B_REDSTONE_ORE] && count[B_BROWN_MUSHROOM] + count[B_RED_MUSHROOM], "gen 3 ores, mushrooms");
    printf("  gen 3: birch %ld, spruce %ld, cane %ld, clay %ld, pumpkin %ld, lapis %ld, redstone %ld, mushrooms %ld\n",
           count[B_BIRCH_LOG], count[B_SPRUCE_LOG], count[B_SUGAR_CANE], count[B_CLAY], count[B_PUMPKIN],
           count[B_LAPIS_ORE], count[B_REDSTONE_ORE], count[B_BROWN_MUSHROOM] + count[B_RED_MUSHROOM]);

    /* the DSi view (radius 3, its own culling): each biome's spot, version 2 against classic terrain there */
    {
        World *w2 = new_world(2, 30000);
        int b2, xx, zz, worst2 = 0, worst3 = 0, worst1 = 0, worst_small = 0;
        ds_cull = 1;
        for (b2 = 0; b2 < BIOME_COUNT; b2++) {
            int got = 0;
            for (zz = -4096; zz < 4096 && !got; zz += 64) for (xx = -4096; xx < 4096 && !got; xx += 64) {
                int v1, v2, v2s, v3, v3s;
                if (gen_biome(1234, xx, zz) != b2 || gen_biome(1234, xx + 24, zz + 24) != b2 || gen_biome(1234, xx - 24, zz - 24) != b2)
                    continue;
                got = 1;
                v2 = busiest_view(w, 2, 1234, xx, zz);
                v1 = busiest_view(w, 1, 1234, xx, zz);
                v2s = busiest_view(w2, 2, 1234, xx, zz);
                v3 = busiest_view(w, 3, 1234, xx, zz);
                v3s = busiest_view(w2, 3, 1234, xx, zz);
                if (v3 > worst3) worst3 = v3;
                if (v3s > worst_small) worst_small = v3s;
                if (v2 > worst2) worst2 = v2;
                if (v1 > worst1) worst1 = v1;
                if (v2s > worst_small) worst_small = v2s;
            }
        }
        ds_cull = 0;
        printf("  DSi view, busiest spot: biomes %d (0.5 terrain %d), classic %d; at 24 blocks view, biomes %d\n",
               worst3, worst2, worst1, worst_small);
        test_cull_counts(w);
        /* until 0.7.5 these were held against classic worlds; 0.7.6's round view holds every kind to the hardware */
        CHECK(worst1 <= 1450 && worst2 <= 1450, "classic and 0.5 worlds fit the DSi too");
        CHECK(worst_small < 1700, "biome worlds under 1700 at the 24 block view");
        /* 0.7.6: quads take 4 of the hardware's 6,144 vertices, so about 1,536 fit; leave room for creatures */
        CHECK(worst3 <= 1450 && worst_small <= 1450, "the busiest DSi view fits the hardware");
    }

    /* a pool on a stone shelf in the sky: water spreads 7 blocks, lava meets water, sand falls, plants pop */
    world_reset(w, 1234, NULL);
    world_set_center(w, 0, 0);
    fill(w);
    sim_init(&s, 1);
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(115); s.who[0].pl.z = FXI(8) + 2048; s.who[0].pl.flying = 1;
    for (z = -12; z <= 28; z++) for (x = -12; x <= 28; x++) world_set(w, x, 100, z, B_STONE);
    world_set(w, 8, 101, 8, B_WATER);
    queue(&s, 8, 101, 8);
    memset(&in, 0, sizeof(in));
    in.pitch = 0;
    step_n(w, &s, &in, 200);
    CHECK(world_get(w, 8, 101, 8) == B_WATER, "the spring stays");
    CHECK(world_get(w, 9, 101, 8) == liquid_state(LIQ_WATER, 1), "water level 1 next to it");
    CHECK(world_get(w, 15, 101, 8) == liquid_state(LIQ_WATER, 7), "water level 7 seven blocks out");
    CHECK(world_get(w, 16, 101, 8) == B_AIR, "and no further");
    CHECK(world_get(w, 8, 101, 1) == liquid_state(LIQ_WATER, 7), "the same each way");
    world_set(w, 8, 101, 8, B_AIR);                   /* take the spring away: it all drains */
    queue(&s, 8, 101, 8); queue(&s, 9, 101, 8); queue(&s, 7, 101, 8); queue(&s, 8, 101, 9); queue(&s, 8, 101, 7);
    step_n(w, &s, &in, 300);
    CHECK(world_get(w, 9, 101, 8) == B_AIR && world_get(w, 12, 101, 8) == B_AIR && world_get(w, 8, 101, 3) == B_AIR, "drained");

    /* 0.5.1: near an edge, water runs only toward the drop, as in Beta */
    world_set(w, 26, 101, 8, B_WATER);
    queue(&s, 26, 101, 8);
    step_n(w, &s, &in, 40);
    CHECK(world_get(w, 27, 101, 8) == liquid_state(LIQ_WATER, 1) && world_get(w, 28, 101, 8) == liquid_state(LIQ_WATER, 2)
          && world_get(w, 29, 101, 8) == liquid_state(LIQ_WATER, 3) && world_get(w, 29, 100, 8) == liquid_state(LIQ_WATER, LIQ_FALLING),
          "water runs toward the edge, and over it");
    CHECK(world_get(w, 25, 101, 8) == B_AIR && world_get(w, 26, 101, 9) == B_AIR && world_get(w, 26, 101, 7) == B_AIR,
          "and not the other ways");
    world_set(w, 26, 101, 8, B_AIR);
    queue(&s, 26, 101, 8); queue(&s, 27, 101, 8);
    step_n(w, &s, &in, 60);

    world_set(w, 0, 101, 20, B_LAVA);
    world_set(w, 1, 101, 20, B_WATER);
    queue(&s, 0, 101, 20); queue(&s, 1, 101, 20);
    step_n(w, &s, &in, 80);
    CHECK(world_get(w, 0, 101, 20) == B_OBSIDIAN, "lava and water make obsidian");

    world_set(w, 20, 106, 4, B_SAND);
    world_set(w, 20, 107, 4, B_GRAVEL);
    queue(&s, 20, 106, 4);
    step_n(w, &s, &in, 6);
    {                                                   /* 0.6.1: on the way down it is a moving block */
        int k, moving = 0;
        for (k = 0; k < FALL_MAX; k++) if (s.fall[k].id == B_SAND && s.fall[k].y < FXI(106) && s.fall[k].y > FXI(101)) moving = 1;
        CHECK(moving && world_get(w, 20, 106, 4) == B_AIR, "sand falls as a moving block");
    }
    step_n(w, &s, &in, 34);
    CHECK(world_get(w, 20, 101, 4) == B_SAND && world_get(w, 20, 102, 4) == B_GRAVEL && world_get(w, 20, 106, 4) == B_AIR,
          "sand and gravel fall");

    world_set(w, 22, 101, 22, B_DIRT);
    world_set(w, 22, 102, 22, B_ROSE);
    world_set(w, 22, 101, 22, B_AIR);
    queue(&s, 22, 102, 22);
    step_n(w, &s, &in, 5);
    CHECK(world_get(w, 22, 102, 22) == B_AIR, "a rose with no ground goes");

    /* 0.5.1: sugar cane needs water beside its ground; take the water away and the stalk goes */
    world_set(w, 25, 99, 24, B_STONE);
    world_set(w, 25, 100, 24, B_WATER);                /* a one-block pool sunk in the shelf */
    world_set(w, 24, 100, 24, B_SAND);
    world_set(w, 24, 101, 24, B_SUGAR_CANE);
    world_set(w, 24, 102, 24, B_SUGAR_CANE);
    queue(&s, 24, 101, 24); queue(&s, 24, 102, 24);
    step_n(w, &s, &in, 5);
    CHECK(world_get(w, 24, 101, 24) == B_SUGAR_CANE && world_get(w, 24, 102, 24) == B_SUGAR_CANE, "cane by water stays");
    world_set(w, 25, 100, 24, B_STONE);
    queue(&s, 24, 101, 24);
    step_n(w, &s, &in, 10);
    CHECK(world_get(w, 24, 101, 24) == B_AIR && world_get(w, 24, 102, 24) == B_AIR, "cane with no water goes");
    {
        Inventory inv;
        int r;
        memset(&inv, 0, sizeof(inv));
        slots_add(inv.s, INV_N, B_SPRUCE_LOG, 1);
        for (r = 0; r < RECIPE_N; r++) if (RECIPES[r].in[0] == B_SPRUCE_LOG) break;
        CHECK(r < RECIPE_N && RECIPES[r].out == B_SPRUCE_PLANKS && can_craft(&inv, r), "spruce logs make spruce planks");   /* 0.7.3 */
    }

    /* buckets: fill one from a spring, pour it out again (survival, standing on the shelf) */
    sim_init(&s, 0);
    s.who[0].pl.x = FXI(-6) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(-6) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    s.who[0].inv.s[0].item = I_WATER_BUCKET; s.who[0].inv.s[0].count = 1;
    memset(&in, 0, sizeof(in));
    in.pitch = -PITCH_MAX; in.press = SIM_PLACE;
    CHECK(sim_step(w, &s, &in) & SIM_EV_BUCKET, "pour a water bucket");
    CHECK(world_get(w, -6, 101, -6) == B_WATER && s.who[0].inv.s[0].item == I_BUCKET, "a spring, and an empty bucket");
    in.press = 0;
    step_n(w, &s, &in, 4);
    in.press = SIM_PLACE;
    CHECK(sim_step(w, &s, &in) & SIM_EV_BUCKET, "fill the bucket");
    CHECK(s.who[0].inv.s[0].item == I_WATER_BUCKET && world_get(w, -6, 101, -6) != B_WATER, "the spring is in the bucket");

    /* the queue goes through the replay byte form */
    {
        static uint8_t buf[SIM_PACK_BYTES];
        static Sim t;
        queue(&s, 5, 6, 7);
        sim_pack(&s, buf);
        sim_unpack(&t, buf);
        CHECK(sim_digest(&t) == sim_digest(&s) && t.nticks == s.nticks, "block updates pack and unpack");
    }
    printf("  world 0.5: water, lava, sand, plants, cane and buckets ok\n");
}

/* ---- 0.6: creatures, the bow, dungeons ---- */
static int mob_count(const Sim *s, int hostile)
{
    int i, n = 0;
    for (i = 0; i < MOB_MAX; i++) if (s->mob[i].health && (s->mob[i].kind >= MOB_ZOMBIE) == hostile) n++;
    return n;
}

static void test_mobs06(void)
{
    static bid_t sec[SEC_CELLS];
    static Sim s;
    static uint8_t buf[SIM_PACK_BYTES];
    static Sim t;
    World *w = new_world(2, 6000);
    SimIn in;
    Dungeon d;
    int i, x, z, y, rooms = 0, old = 0, animals, monsters, killed, kinds[MOB_KINDS] = { 0 };
    long porkchop = 0;
    uint64_t seed = 4242;

    /* dungeons only in terrain version 4; each one's spawner is in the generated blocks */
    for (z = -32; z < 32; z++) for (x = -32; x < 32; x++) {
        old += gen_dungeon(seed, 3, x, z, &d);
        if (!gen_dungeon(seed, 4, x, z, &d)) continue;
        rooms++;
        kinds[d.kind]++;
        if (rooms <= 6) {
            gen_section(seed, 4, x, d.y >> 4, z, sec);
            CHECK(sec[CIDX(d.x & 15, d.y & 15, d.z & 15)] == B_SPAWNER, "the spawner is in the room");
            CHECK(gen_dungeon_chest(seed, 4, d.chest[0][0], d.chest[0][1], d.chest[0][2]), "the dungeon chest is known");
        }
    }
    CHECK(old == 0, "no dungeons in older terrain");
    CHECK(rooms > 300 && rooms < 750, "about one column in eight tries for a dungeon");
    CHECK(kinds[MOB_ZOMBIE] && kinds[MOB_SKELETON] && kinds[MOB_SPIDER], "all three spawner kinds");

    /* a night on new terrain: creatures appear and the run repeats exactly */
    world_reset(w, seed, NULL);
    w->gen = 4;
    fill(w);
    for (y = WORLD_H - 1; y > 0 && !BLOCKS[world_get(w, 8, y, 8)].solid; y--) { }
    sim_init(&s, 1);                                     /* creative: nothing attacks, the count is about spawning */
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(8) + 2048; s.who[0].pl.y = FXI(y + 1);
    s.time = DAY_TICKS / 2 + 1000;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 1200);
    animals = mob_count(&s, 0); monsters = mob_count(&s, 1);
    CHECK(monsters > 0, "monsters come out at night");
    sim_pack(&s, buf);
    sim_unpack(&t, buf);
    CHECK(sim_digest(&t) == sim_digest(&s), "creatures pack and unpack");
    step_n(w, &s, &in, 100);
    step_n(w, &t, &in, 100);
    CHECK(sim_digest(&t) == sim_digest(&s), "a run with creatures repeats from its packed state");

    /* hit a pig with a sword until it drops its meat */
    memset(s.mob, 0, sizeof(s.mob));
    memset(s.drop, 0, sizeof(s.drop));
    s.creative = 0;
    s.time = 1000;
    s.who[0].inv.s[0].item = I_IRON_SWORD; s.who[0].inv.s[0].count = 1; s.who[0].inv.s[0].used = 0; s.who[0].inv.sel = 0;
    in.yaw = 0; in.pitch = -6000;
    s.mob[0].kind = MOB_PIG; s.mob[0].health = 50; s.mob[0].wait = 400;
    s.mob[0].b.x = s.who[0].pl.x; s.mob[0].b.y = s.who[0].pl.y; s.mob[0].b.z = s.who[0].pl.z + FXI(1) + 2048;
    for (killed = 0, i = 0; i < 60 && !killed; i++) {
        s.mob[0].b.x = s.who[0].pl.x; s.mob[0].b.z = s.who[0].pl.z + FXI(1) + 2048; s.mob[0].b.vx = s.mob[0].b.vz = 0;
        in.press = SIM_BREAK;
        sim_step(w, &s, &in);
        in.press = 0;
        killed = !s.mob[0].health;
    }
    for (i = 0; i < DROP_MAX; i++) if (s.drop[i].k.item == I_PORKCHOP) porkchop += s.drop[i].k.count;
    CHECK(killed && s.who[0].inv.s[0].used >= 2, "the sword kills the pig in a few hits and wears");
    printf("  creatures 0.6: %d dungeon rooms in 64x64 columns, night %d animals %d monsters, pig gave %ld porkchop\n",
           rooms, animals, monsters, porkchop);
    free(w);
}

/* ---- 0.6.1: finding a way, new creatures, things to use on them ---- */
static void arena(World *w, int door)
{
    int x, y, z;
    for (z = -6; z < 24; z++) for (x = -6; x < 24; x++) {
        world_set(w, x, 100, z, B_STONE);
        for (y = 101; y < 106; y++) world_set(w, x, y, z, 0);
    }
    for (x = door ? -6 : 3; x < (door ? 24 : 14); x++)          /* a wall between the zombie and the player */
        for (y = 101; y < 104; y++) world_set(w, x, y, 11, B_STONE);
    if (door) {                                                  /* with an open door in it at x 8 */
        world_set(w, 8, 101, 11, state_from_name("oak_door[facing=south,half=lower,open=true]"));
        world_set(w, 8, 102, 11, state_from_name("oak_door[facing=south,half=upper,open=true]"));
    }
    while (world_stream(w, 1)) { }
}

static void put_mob(Sim *s, int i, int kind, int health, fx32 x, fx32 y, fx32 z)
{
    memset(&s->mob[i], 0, sizeof(s->mob[i]));
    s->mob[i].kind = (uint8_t)kind; s->mob[i].health = (uint8_t)health; s->mob[i].size = 1;
    s->mob[i].b.x = x; s->mob[i].b.y = y; s->mob[i].b.z = z;
}

static int zombie_reaches(World *w, Sim *s, SimIn *in, int door)
{
    int i;
    arena(w, door);
    memset(s->mob, 0, sizeof(s->mob));
    s->who[0].health = 100; s->time = DAY_TICKS / 2 + 2000;              /* night, so it does not burn */
    s->who[0].pl.x = FXI(8) + 2048; s->who[0].pl.y = FXI(101); s->who[0].pl.z = FXI(8) + 2048;
    put_mob(s, 0, MOB_ZOMBIE, 100, FXI(8) + 2048, FXI(101), FXI(14) + 2048);
    for (i = 0; i < 400; i++) {
        s->mob[0].health = 100; s->who[0].health = 100; s->who[0].food = 100;
        sim_step(w, s, in);
        if (s->mob[0].b.z < FXI(10) && s->mob[0].b.z > FXI(6)) return i;
    }
    return -1;
}

static void test_mobs061(void)
{
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    World *w = new_world(2, 6000);
    SimIn in;
    int i, round_t, door_t, wool = 0, tamed = 0, eggs = 0, died = 0, cause = 0;
    fx32 px, pz;

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    sim_init(&s, 0);
    memset(&in, 0, sizeof(in));

    /* a zombie gets round a wall, and through an open door in a wall it cannot get round */
    round_t = zombie_reaches(w, &s, &in, 0);
    CHECK(round_t > 0, "a zombie finds its way round a wall");
    door_t = zombie_reaches(w, &s, &in, 1);
    CHECK(door_t > 0, "a zombie finds its way through an open door");

    /* back to day on a plain floor; the player looks at whatever stands 1.5 blocks in front */
    arena(w, 0);
    for (i = 101; i < 104; i++) world_set(w, 8, i, 11, 0);
    while (world_stream(w, 1)) { }
    s.time = 1000; s.who[0].health = 100;
    s.who[0].pl.x = px = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = pz = FXI(4) + 2048;
    memset(s.mob, 0, sizeof(s.mob)); memset(s.drop, 0, sizeof(s.drop)); memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    in.yaw = 0; in.pitch = -6000; in.sel = 0; s.who[0].inv.sel = 0;
#define FRONT(k, kind, hp) do { put_mob(&s, 0, kind, hp, px, FXI(101), pz + FXI(1) + 2048); s.mob[0].wait = 400; } while (0)
#define USE() do { s.who[0].pl.x = px; s.who[0].pl.z = pz; in.press = SIM_PLACE; ev = sim_step(w, &s, &in); in.press = 0; } while (0)
    {
        uint32_t ev;
        /* shears on a sheep give wool; hitting a sheep no longer does */
        FRONT(0, MOB_SHEEP, 40);
        s.who[0].inv.s[0].item = I_SHEARS; s.who[0].inv.s[0].count = 1;
        USE();
        for (i = 0; i < DROP_MAX; i++) if (s.drop[i].k.item == B_WOOL) wool += s.drop[i].k.count;
        CHECK(wool >= 1 && wool <= 3 && (s.mob[0].flags & MF_SHEARED) && s.who[0].inv.s[0].used == 1, "shears on a sheep");
        /* a bucket on a cow */
        FRONT(0, MOB_COW, 50);
        s.who[0].inv.s[0].item = I_BUCKET; s.who[0].inv.s[0].count = 1; s.who[0].inv.s[0].used = 0;
        USE();
        CHECK(s.who[0].inv.s[0].item == I_MILK_BUCKET && (ev & SIM_EV_BUCKET), "milking a cow");
        /* a saddle on a pig, then riding it, then getting off */
        FRONT(0, MOB_PIG, 50);
        s.who[0].inv.s[0].item = I_SADDLE; s.who[0].inv.s[0].count = 1;
        USE();
        CHECK((s.mob[0].extra & MX_SADDLE) && !s.who[0].inv.s[0].count, "a saddle goes on a pig");
        USE();
        CHECK(s.who[0].riding == 1 && (ev & SIM_EV_RIDE), "riding a saddled pig");
        sim_step(w, &s, &in);
        CHECK(s.who[0].pl.y == s.mob[0].b.y + 2458, "the rider sits on the pig");
        sim_pack(&s, buf); sim_unpack(&t, buf);
        CHECK(sim_digest(&t) == sim_digest(&s) && t.who[0].riding == 1, "riding packs and unpacks");
        in.down = 1; sim_step(w, &s, &in); in.down = 0;
        CHECK(!s.who[0].riding, "sneak to get off");
        /* bones tame a wolf about one time in three */
        FRONT(0, MOB_WOLF, 40);
        s.who[0].inv.s[0].item = I_BONE; s.who[0].inv.s[0].count = 20;
        for (i = 0; i < 20 && !tamed; i++) { USE(); tamed = (s.mob[0].flags & MF_TAMED) != 0; s.mob[0].b.vx = s.mob[0].b.vz = 0; }
        CHECK(tamed && (s.mob[0].flags & MF_SIT) && s.mob[0].health == 100 && s.who[0].inv.s[0].count < 20, "taming a wolf with bones");
        USE();
        CHECK(!(s.mob[0].flags & MF_SIT), "using a tame wolf makes it stand");
        /* an egg flies when nothing is in front */
        memset(s.mob, 0, sizeof(s.mob));
        s.who[0].inv.s[0].item = I_EGG; s.who[0].inv.s[0].count = 4; in.pitch = 0;
        USE();
        for (i = 0; i < ARROW_MAX; i++) if (s.arrow[i].age && s.arrow[i].from == ARROW_EGG) eggs++;
        CHECK(eggs == 1 && s.who[0].inv.s[0].count == 3, "throwing an egg");
        /* squid out of water, a big slime that splits, packing all of them */
        put_mob(&s, 1, MOB_SQUID, 50, FXI(3), FXI(101), FXI(3));
        put_mob(&s, 2, MOB_SLIME, 80, FXI(14), FXI(101), FXI(3)); s.mob[2].size = 4;
        for (i = 0; i < 40; i++) sim_step(w, &s, &in);
        CHECK(s.mob[1].health > 0 && s.mob[1].health < 50, "a squid out of water dries up");
        CHECK(mob_width(&s.mob[2]) > mob_width(&s.mob[1]) / 2 && mob_height(&s.mob[2]) > FXI(1), "a big slime is big");
        sim_pack(&s, buf); sim_unpack(&t, buf);
        CHECK(sim_digest(&t) == sim_digest(&s) && t.mob[2].size == 4, "new creatures pack and unpack");
        {
            int small = 0, k;
            s.who[0].inv.s[0].item = I_IRON_SWORD; s.who[0].inv.s[0].count = 1; s.who[0].inv.s[0].used = 0; in.pitch = -6000;
            memset(s.mob, 0, sizeof(s.mob));
            FRONT(0, MOB_SLIME, 80); s.mob[0].size = 4;
            for (k = 0; k < 80 && s.mob[0].health; k++) {
                s.who[0].pl.x = px; s.who[0].pl.z = pz; s.who[0].health = 100;
                if (s.mob[0].size == 4) { s.mob[0].b.x = px; s.mob[0].b.z = pz + FXI(2) + 2048; s.mob[0].b.vx = s.mob[0].b.vz = 0; }
                in.press = SIM_BREAK; sim_step(w, &s, &in); in.press = 0;
                if (s.mob[0].size != 4) break;
            }
            for (k = 0; k < MOB_MAX; k++) if (s.mob[k].health && s.mob[k].kind == MOB_SLIME && s.mob[k].size == 2) small++;
            CHECK(small >= 2 && small <= 4, "a big slime splits in two to four");
        }
    }
    /* a long fall says what did it */
    memset(s.mob, 0, sizeof(s.mob));
    s.who[0].pl.y = FXI(140); s.who[0].pl.vy = 0; s.who[0].health = 30; in.pitch = 0;
    for (i = 0; i < 200 && !died; i++) died = (sim_step(w, &s, &in) & SIM_EV_DIED) != 0;
    cause = s.who[0].last_hurt;
    CHECK(died && cause == HURT_FALL && strcmp(sim_death_text(cause), "You fell too far") == 0, "a death message for a fall");
    CHECK(strstr(sim_death_text(HURT_MOB + MOB_ZOMBIE), "Zombie") != NULL, "a death message names the creature");
#undef FRONT
#undef USE
    printf("  creatures 0.6.1: round a wall in %d ticks, through a door in %d, %d wool, egg and riding ok\n",
           round_t, door_t, wool);
    free(w);
}

/* ---- 0.7: redstone and the Nether ---- */
static bid_t st(const char *n)
{
    int i = state_from_name(n);
    if (i <= 0) printf("FAIL: no state %s\n", n), fails++;
    return (bid_t)(i > 0 ? i : 0);
}
static int wire_at(World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    return state_base(id) == B_WIRE ? BLOCKS[id].level : -1;
}
static int has_prop(World *w, int32_t x, int32_t y, int32_t z, const char *p)
{
    char n[80];
    state_name(world_get(w, x, y, z), n, sizeof(n));
    return strstr(n, p) != NULL;
}
static void put(World *w, Sim *s, int32_t x, int32_t y, int32_t z, const char *n) { sim_set_block(w, s, x, y, z, st(n)); }

static void test_redstone07(void)
{
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    World *w = new_world(2, 6000);
    SimIn in;
    RayHit r;
    int i, x, y, z, rep_t = -1, travel_t = -1, home_t = -1, near = 0, rack = 0, lava = 0, roof = 0;
    int ghosts = 0, raiders = 0, wire_far;
    int32_t nx, nz;
    uint32_t ev;

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);

    /* a lever feeds a line of 14 wires: 15 at the start, one less each block, all off again after */
    put(w, &s, -2, 101, 2, "lever[facing=up,powered=false]");
    for (x = -1; x <= 12; x++) put(w, &s, x, 101, 2, "redstone_wire[power=0]");
    step_n(w, &s, &in, 3);
    CHECK(wire_at(w, -1, 101, 2) == 0, "wire starts off");
    CHECK(rs_use(w, &s, -2, 101, 2) == SIM_EV_CLICK, "the lever clicks");
    step_n(w, &s, &in, 4);
    wire_far = wire_at(w, 12, 101, 2);
    CHECK(wire_at(w, -1, 101, 2) == 15 && wire_at(w, 5, 101, 2) == 9 && wire_far == 2, "power drops by one a wire");
    rs_use(w, &s, -2, 101, 2);
    step_n(w, &s, &in, 4);
    CHECK(wire_at(w, -1, 101, 2) == 0 && wire_at(w, 12, 101, 2) == 0, "the line goes off with the lever");

    /* a torch on a block goes out while a lever on the block's side is on */
    put(w, &s, 0, 101, 5, "stone");
    put(w, &s, 0, 102, 5, "redstone_torch[facing=up,lit=true]");
    put(w, &s, 1, 101, 5, "lever[facing=east,powered=false]");
    step_n(w, &s, &in, 4);
    CHECK(rs_on(world_get(w, 0, 102, 5)), "the torch stays lit with nothing on");
    rs_use(w, &s, 1, 101, 5);
    step_n(w, &s, &in, 5);
    CHECK(state_base(world_get(w, 0, 102, 5)) == B_REDSTONE_TORCH && !rs_on(world_get(w, 0, 102, 5)), "a powered block puts the torch out");
    rs_use(w, &s, 1, 101, 5);
    step_n(w, &s, &in, 5);
    CHECK(rs_on(world_get(w, 0, 102, 5)), "and it lights again");

    /* a repeater set to 4 holds the signal back about 8 ticks */
    put(w, &s, 0, 101, -3, "lever[facing=up,powered=false]");
    put(w, &s, 1, 101, -3, "redstone_wire[power=0]");
    put(w, &s, 2, 101, -3, "repeater[facing=east,delay=4,powered=false]");
    put(w, &s, 3, 101, -3, "redstone_wire[power=0]");
    step_n(w, &s, &in, 12);                              /* let the placing updates finish first */
    rs_use(w, &s, 0, 101, -3);
    for (i = 0; i < 30 && rep_t < 0; i++) { sim_step(w, &s, &in); if (wire_at(w, 3, 101, -3) > 0) rep_t = i + 1; }
    CHECK(rep_t >= 8 && rep_t <= 12, "a repeater on 4 waits about 8 ticks");
    CHECK(wire_at(w, 3, 101, -3) == 15, "a repeater sends out full power");

    /* a sticky piston pushes a block and pulls it back */
    put(w, &s, 6, 101, -6, "sticky_piston[facing=east,extended=false]");
    put(w, &s, 7, 101, -6, "stone");
    put(w, &s, 5, 101, -6, "lever[facing=up,powered=false]");
    step_n(w, &s, &in, 3);
    rs_use(w, &s, 5, 101, -6);
    step_n(w, &s, &in, 4);
    CHECK(state_base(world_get(w, 7, 101, -6)) == B_PISTON_HEAD && world_get(w, 8, 101, -6) == B_STONE, "the piston pushes the block");
    rs_use(w, &s, 5, 101, -6);
    step_n(w, &s, &in, 4);
    CHECK(world_get(w, 7, 101, -6) == B_STONE && world_get(w, 8, 101, -6) == B_AIR && !rs_on(world_get(w, 6, 101, -6))
          && state_base(world_get(w, 6, 101, -6)) == B_STICKY_PISTON, "the sticky piston pulls it back");

    /* a stone plate is down while the player stands on it, and lets go a second after */
    put(w, &s, 8, 101, 8, "stone_pressure_plate[powered=false]");
    step_n(w, &s, &in, 3);
    CHECK(rs_on(world_get(w, 8, 101, 8)), "standing on a plate presses it");
    s.who[0].pl.x = FXI(10) + 2048;
    step_n(w, &s, &in, 30);
    CHECK(!rs_on(world_get(w, 8, 101, 8)), "the plate comes up again");

    /* a lever beside a door opens it, and the door shuts when the lever goes off */
    put(w, &s, 14, 101, 8, "oak_door[facing=south,half=lower,open=false]");
    put(w, &s, 14, 102, 8, "oak_door[facing=south,half=upper,open=false]");
    put(w, &s, 15, 101, 8, "lever[facing=up,powered=false]");
    step_n(w, &s, &in, 3);
    rs_use(w, &s, 15, 101, 8);
    step_n(w, &s, &in, 4);
    CHECK(has_prop(w, 14, 101, 8, "open=true") && has_prop(w, 14, 102, 8, "open=true"), "a powered door opens");
    rs_use(w, &s, 15, 101, 8);
    step_n(w, &s, &in, 4);
    CHECK(has_prop(w, 14, 101, 8, "open=false") && has_prop(w, 14, 102, 8, "open=false"), "and shuts when the power goes");

    /* an obsidian frame lights into a portal; standing in it 4 seconds takes the player to the Nether */
    for (x = 15; x <= 18; x++) { put(w, &s, x, 101, -4, "obsidian"); put(w, &s, x, 105, -4, "obsidian"); }
    for (y = 102; y <= 104; y++) { put(w, &s, 15, y, -4, "obsidian"); put(w, &s, 18, y, -4, "obsidian"); }
    memset(&r, 0, sizeof(r));
    r.x = 16; r.y = 101; r.z = -4; r.px = 16; r.py = 102; r.pz = -4;
    CHECK(portal_light(w, &s, &s.who[0], &r) & SIM_EV_LIT, "flint and steel lights the frame");
    CHECK(state_base(world_get(w, 17, 104, -4)) == B_PORTAL, "the portal fills the frame");
    s.who[0].pl.x = FXI(16) + 2048; s.who[0].pl.y = FXI(102); s.who[0].pl.z = FXI(-4) + 2048;
    for (i = 0; i < 120 && travel_t < 0; i++) {
        s.who[0].health = 100;
        if (sim_step(w, &s, &in) & SIM_EV_PORTAL) travel_t = i + 1;
    }
    CHECK(travel_t >= 75 && travel_t <= 85, "the portal takes about 4 seconds");
    CHECK(IN_NETHER(fx_floor(s.who[0].pl.x)) && fx_floor(s.who[0].pl.x) - NETHER_MID == 2, "one block in the Nether is eight outside");

    /* the Nether loads around the player and a portal is found or built on arrival */
    world_set_center(w, fx_floor(s.who[0].pl.x) >> 4, fx_floor(s.who[0].pl.z) >> 4);
    fill(w);
    for (i = 0; i < 20 && s.who[0].port_build; i++) { s.who[0].health = 100; sim_step(w, &s, &in); }
    CHECK(!s.who[0].port_build, "the arrival is worked out once the Nether is loaded");
    nx = fx_floor(s.who[0].pl.x); nz = fx_floor(s.who[0].pl.z);
    for (z = nz - 3; z <= nz + 3; z++) for (x = nx - 3; x <= nx + 3; x++) for (y = 1; y < 127; y++) {
        bid_t id = world_get(w, x, y, z);
        near += state_base(id) == B_PORTAL;
    }
    CHECK(near >= 6, "there is a portal beside the player in the Nether");
    for (z = nz - 8; z < nz + 8; z++) for (x = nx - 8; x < nx + 8; x++) {
        roof += world_get(w, x, 127, z) == B_BEDROCK && world_get(w, x, 0, z) == B_BEDROCK;
        for (y = 1; y < 127; y++) {
            bid_t id = world_get(w, x, y, z);
            rack += id == B_NETHERRACK;
            lava += state_base(id) == B_LAVA;
        }
    }
    CHECK(roof == 256, "bedrock floor and roof");
    CHECK(rack > 256 * 30, "the Nether is mostly netherrack");

    /* a run in the Nether brings Ghosts or Raiders, and repeats exactly from its packed state */
    s.creative = 1;
    for (i = 0; i < 1500; i++) sim_step(w, &s, &in);
    for (i = 0; i < MOB_MAX; i++) if (s.mob[i].health) { ghosts += s.mob[i].kind == MOB_GHAST; raiders += s.mob[i].kind == MOB_PIGMAN; }
    CHECK(ghosts + raiders > 0, "creatures of the Nether appear");
    sim_pack(&s, buf);
    sim_unpack(&t, buf);
    CHECK(sim_digest(&t) == sim_digest(&s), "the Nether run packs and unpacks");
    ev = step_n(w, &s, &in, 100);
    step_n(w, &t, &in, 100);
    CHECK(sim_digest(&t) == sim_digest(&s), "a Nether run repeats from its packed state");

    /* back through the portal: the player lands eight times further out, beside a portal */
    s.creative = 0;
    for (z = nz - 3; z <= nz + 3 && home_t < 0; z++) for (x = nx - 3; x <= nx + 3 && home_t < 0; x++) for (y = 1; y < 126; y++)
        if (state_base(world_get(w, x, y, z)) == B_PORTAL && state_base(world_get(w, x, y - 1, z)) != B_PORTAL) {
            s.who[0].pl.x = FXI(x) + 2048; s.who[0].pl.y = FXI(y); s.who[0].pl.z = FXI(z) + 2048; s.who[0].pl.vy = 0; home_t = 0; break;
        }
    s.who[0].port_cool = 0;
    for (i = 0, home_t = -1; i < 120 && home_t < 0; i++) { s.who[0].health = 100; if (sim_step(w, &s, &in) & SIM_EV_PORTAL) home_t = i + 1; }
    CHECK(home_t > 0 && !IN_NETHER(fx_floor(s.who[0].pl.x)), "the Nether portal leads home");
    world_set_center(w, fx_floor(s.who[0].pl.x) >> 4, fx_floor(s.who[0].pl.z) >> 4);
    fill(w);
    for (i = 0; i < 20 && s.who[0].port_build; i++) { s.who[0].health = 100; sim_step(w, &s, &in); }
    CHECK(!s.who[0].port_build && fx_floor(s.who[0].pl.x) > 0 && fx_floor(s.who[0].pl.x) < 40, "home again near the first portal");
    printf("  redstone 0.7: far wire %d, repeater %d ticks, portal %d ticks, Nether lava %d, %d Ghosts %d Raiders, home x %d\n",
           wire_far, rep_t, travel_t, lava, ghosts, raiders, (int)fx_floor(s.who[0].pl.x));
    (void)ev;
    free(w);
}

/* ---- 0.7.1: saplings and trees, leaves that wither, the iron door, new slabs, uses for old blocks, ore blocks, armor ---- */
static int recipe_for(item_t out, int nout)
{
    int i;
    for (i = 0; i < RECIPE_N; i++) if (RECIPES[i].out == out && RECIPES[i].nout == nout) return i;
    return -1;
}

static void test_gaps071(void)
{
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    World *w = new_world(2, 6000);
    SimIn in;
    int i, y, logs = 0, leaves = 0, tries = 0, gone, r, before;
    uint32_t ev;

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    for (i = -6; i < 24; i++) world_set(w, i, 100, 20, B_GRASS);
    for (y = 101; y < 118; y++) for (i = 0; i < 9; i++) for (r = 16; r < 25; r++) world_set(w, i, y, r, B_AIR);
    world_set(w, 4, 101, 24, B_GLOWSTONE);              /* light for the sapling, whatever the hour */
    fill(w);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);

    /* a sapling grows half way, then into an oak with its leaves */
    put(w, &s, 4, 101, 20, "oak_sapling");
    CHECK(state_base(world_get(w, 4, 101, 20)) == B_OAK_SAPLING, "a sapling stands on grass");
    while (state_base(world_get(w, 4, 101, 20)) == B_OAK_SAPLING && tries < 200) sim_grow(w, &s, 4, 101, 20, (uint32_t)tries++ * 2654435761u);
    for (y = 101; y < 112; y++) logs += world_get(w, 4, y, 20) == B_LOG;
    for (y = 101; y < 112; y++) for (i = 2; i <= 6; i++) leaves += world_get(w, i, y, 20) == B_LEAVES || world_get(w, i, y, 21) == B_LEAVES;
    CHECK(logs >= 3 && logs <= 5 && leaves > 8, "the sapling becomes an oak");
    CHECK(world_get(w, 4, 100, 20) == B_DIRT, "the grass under the tree turns to dirt");

    /* the leaves wither once the trunk is cut, and some leave saplings or apples */
    step_n(w, &s, &in, 20);
    for (y = 101; y < 112; y++) if (world_get(w, 4, y, 20) == B_LOG) sim_set_block(w, &s, 4, y, 20, B_AIR);
    step_n(w, &s, &in, 400);
    for (gone = 1, y = 101; y < 112; y++) for (i = 1; i <= 7; i++) for (r = 17; r <= 23; r++)
        if (IS_LEAVES(state_base(world_get(w, i, y, r)))) gone = 0;
    CHECK(gone, "leaves with no log near wither away");
    /* leaves the player puts down stay */
    s.who[0].inv.s[0].item = B_LEAVES; s.who[0].inv.s[0].count = 4;
    CHECK(strstr(BLOCKS[state_from_name("oak_leaves[persistent=true]")].props, "persistent") != NULL, "persistent leaves exist");
    put(w, &s, 10, 101, 20, "oak_leaves[persistent=true]");
    step_n(w, &s, &in, 60);
    CHECK(IS_LEAVES(state_base(world_get(w, 10, 101, 20))), "placed leaves never wither");

    /* an iron door: a lever opens it, a hand does not */
    put(w, &s, 2, 101, 14, "iron_door[facing=south,half=lower,open=false]");
    put(w, &s, 2, 102, 14, "iron_door[facing=south,half=upper,open=false]");
    put(w, &s, 3, 101, 14, "lever[facing=up,powered=false]");
    step_n(w, &s, &in, 4);
    CHECK(!has_prop(w, 2, 101, 14, "open=true"), "the iron door starts shut");
    rs_use(w, &s, 3, 101, 14);
    step_n(w, &s, &in, 4);
    CHECK(has_prop(w, 2, 101, 14, "open=true") && has_prop(w, 2, 102, 14, "open=true"), "power opens both halves");
    rs_use(w, &s, 3, 101, 14);
    step_n(w, &s, &in, 4);
    CHECK(!has_prop(w, 2, 101, 14, "open=true") && state_base(world_get(w, 2, 102, 14)) == B_IRON_DOOR, "and shuts them again");

    /* armor: cuts a creature's hit and wears; 0.9.7: and a fall, as in Beta */
    s.who[0].health = 100;
    s.who[0].armor[0].item = I_DIAMOND_HELMET; s.who[0].armor[0].count = 1;
    s.who[0].armor[1].item = I_DIAMOND_CHEST; s.who[0].armor[1].count = 1;
    s.who[0].armor[2].item = I_DIAMOND_LEGS; s.who[0].armor[2].count = 1;
    s.who[0].armor[3].item = I_DIAMOND_BOOTS; s.who[0].armor[3].count = 1;
    CHECK(sim_armor(&s.who[0]) == 100, "1.9.8: a full diamond set is 100 points");
    sim_hurt(&s, &s.who[0], 50, HURT_MOB + MOB_ZOMBIE);
    CHECK(s.who[0].health == 90 && s.who[0].armor[1].used == 2, "armor takes 80% of a hit and wears");
    before = s.who[0].health;
    sim_hurt(&s, &s.who[0], 25, HURT_FALL);
    CHECK(s.who[0].health == before - 5, "0.9.7: armor takes 80% of a fall too");
    s.who[0].armor[3].used = (uint16_t)(item_info(I_DIAMOND_BOOTS)->uses - 1);
    sim_hurt(&s, &s.who[0], 20, HURT_SHOT);
    CHECK(s.who[0].armor[3].count && s.who[0].armor[3].used == item_info(I_DIAMOND_BOOTS)->uses && sim_armor(&s.who[0]) == 85, "1.6.4: worn-out boots stay on and protect nothing");
    sim_hurt(&s, &s.who[0], 20, HURT_SHOT);
    CHECK(s.who[0].armor[3].used == item_info(I_DIAMOND_BOOTS)->uses, "and wear no further");
    memset(&s.who[0].armor[3], 0, sizeof(s.who[0].armor[3]));        /* taken off */
    CHECK(!item_info(I_LEATHER_HELMET)->uses && item_info(I_DIAMOND_CHEST)->uses == 448, "1.9.8: clothes don't wear out");
    /* only the right piece goes in each armor slot */
    s.who[0].inv.s[5].item = I_TUNGSTEN_BOOTS; s.who[0].inv.s[5].count = 1;
    s.who[0].inv.s[6].item = B_DIRT; s.who[0].inv.s[6].count = 3;
    memset(&in, 0, sizeof(in)); in.held = SIM_PAUSED;
    in.op = OP_MOVE; in.a = 6; in.b = SLOT_ARMOR + 3; sim_step(w, &s, &in);
    CHECK(!s.who[0].armor[3].count, "dirt is not boots");
    in.a = 5; sim_step(w, &s, &in);
    CHECK(s.who[0].armor[3].item == I_TUNGSTEN_BOOTS && !s.who[0].inv.s[5].count, "boots go on the feet");
    in.a = 5; in.b = SLOT_ARMOR; s.who[0].inv.s[5].item = I_TUNGSTEN_LEGS; s.who[0].inv.s[5].count = 1; sim_step(w, &s, &in);
    CHECK(s.who[0].armor[0].item == I_DIAMOND_HELMET, "leggings are not a helmet");
    memset(&in, 0, sizeof(in));
    /* the pack keeps it */
    sim_pack(&s, buf);
    sim_unpack(&t, buf);
    CHECK(sim_digest(&t) == sim_digest(&s) && t.who[0].armor[3].item == I_TUNGSTEN_BOOTS, "armor packs and unpacks");

    /* uses for old blocks, ore blocks, slabs, the iron door */
    CHECK(recipe_for(B_BRICK, 1) == 19 && RECIPES[19].in[0] == I_BRICK, "bricks come from fired clay, at the old number");
    CHECK(item_info(I_CLAY_BALL)->smelt == I_BRICK && BLOCKS[B_CLAY].drop == I_CLAY_BALL, "clay gives balls that fire to bricks");
    CHECK(recipe_for(I_PAPER, 3) >= 0 && recipe_for(I_SUGAR, 1) >= 0 && recipe_for(B_JACK_O_LANTERN, 1) >= 0
          && recipe_for(I_MUSHROOM_STEW, 1) >= 0 && recipe_for(B_SNOW, 1) >= 0, "cane, pumpkin, mushrooms and snow have uses");
    CHECK(recipe_for(B_IRON_BLOCK, 1) >= 0 && recipe_for(I_DIAMOND, 9) >= 0 && recipe_for(B_LAPIS_BLOCK, 1) >= 0, "ore blocks both ways");
    CHECK(recipe_for(B_STONE_SLAB, 6) >= 0 && recipe_for(B_IRON_DOOR, 1) >= 0 && recipe_for(I_IRON_CHEST, 1) >= 0, "slabs, iron door, armor");
    CHECK(BLOCKS[B_JACK_O_LANTERN].emit == 15, "a jack o'lantern gives light");
    /* stew leaves its bowl */
    s.who[0].food = 20; s.who[0].inv.sel = 1; s.who[0].inv.s[1].item = I_MUSHROOM_STEW; s.who[0].inv.s[1].count = 1;
    memset(&in, 0, sizeof(in)); in.held = SIM_PAUSED; in.op = OP_EAT; in.sel = 1;
    sim_step(w, &s, &in);
    CHECK(s.who[0].food == 50 && s.who[0].inv.s[1].item == I_BOWL && s.who[0].inv.s[1].count == 1, "stew fills 30 and leaves the bowl");
    memset(&in, 0, sizeof(in));
    /* two stone slabs make smooth stone (1.4.1: which now breaks into itself, and stone in a furnace makes it) */
    put(w, &s, 12, 101, 4, "stone_slab[type=bottom]");
    CHECK(BLOCKS[world_get(w, 12, 101, 4)].shape == SHAPE_SLAB_LOW && BLOCKS[st("stone_slab[type=top]")].shape == SHAPE_SLAB_HIGH, "stone slabs");
    CHECK(BLOCKS[B_SMOOTH_STONE].drop == B_SMOOTH_STONE && item_info(B_STONE)->smelt == B_SMOOTH_STONE, "smooth stone breaks into itself and comes from a furnace");
    /* a snowball flies and lands */
    s.who[0].inv.s[2].item = I_SNOWBALL; s.who[0].inv.s[2].count = 2; s.who[0].inv.sel = 2;
    ev = egg_throw(&s, &s.who[0]);
    CHECK(ev == SIM_EV_SHOT && s.who[0].inv.s[2].count == 1, "a snowball is thrown");
    for (i = 0; i < ARROW_MAX && s.arrow[i].from != ARROW_SNOWBALL; i++) { }
    CHECK(i < ARROW_MAX, "it flies as a snowball");
    printf("  gaps 0.7.1: oak %d logs %d leaves after %d turns, armor 20 points, %d recipes\n", logs, leaves, tries, RECIPE_N);
    free(w);
}

/* ---- 0.7.2: wall torches, wire that joins up, fireballs hit back, water in the Nether ---- */
static int wire_tex(World *w, int32_t x, int32_t y, int32_t z)
{
    Column *c;
    const MeshChunk *m;
    int i;
    world_mesh_step(w, 100000);
    c = world_column(w, x >> 4, z >> 4);
    for (m = c->sec[y >> 4]->mesh; m; m = m->next) for (i = 0; i < m->n; i++) {
        const Quad *q = &m->q[i];
        if ((q->face & QUAD_FINE) && QUAD_FACE(q) == 2 && q->x == (x & 15) * 4 && q->y == (y & 15) * 4 && q->z == (z & 15) * 4) return QUAD_TEX(q);
    }
    return -1;
}

static void test_fixes072(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    int i, back = -1, ghost_gone = 0, wet = 0;
    const BlockInfo *b;

    /* a torch on a wall leans out from it; one on the floor stands up */
    b = &BLOCKS[st("torch[facing=south]")];
    CHECK(b->shape == SHAPE_TORCH_S && b->tex[0] == T_TORCH_LEAN && b->tex[4] == T_TORCH, "a torch on a north wall leans south");
    b = &BLOCKS[st("redstone_torch[facing=west,lit=false]")];
    CHECK(b->shape == SHAPE_TORCH_W && b->tex[4] == T_RTORCH_OFF_LEAN_R && b->tex[0] == T_RTORCH_OFF, "redstone torches lean too");
    CHECK(BLOCKS[st("torch[facing=up]")].shape == SHAPE_CROSS, "a floor torch stands up");

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(-3) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);

    /* wire joins the wire beside it: a line runs straight, a corner turns, a lone wire is a cross */
    put(w, &s, 16, 101, 2, "redstone_wire[power=0]");
    put(w, &s, 17, 101, 2, "redstone_wire[power=0]");
    put(w, &s, 18, 101, 2, "redstone_wire[power=0]");
    put(w, &s, 18, 101, 3, "redstone_wire[power=0]");
    put(w, &s, 20, 101, 6, "redstone_wire[power=0]");
    CHECK(wire_tex(w, 17, 101, 2) == T_WIRE_J_OFF + 12, "wire in a line runs straight through");
    CHECK(wire_tex(w, 16, 101, 2) == T_WIRE_J_OFF + 12, "the end of a line runs on to the edge");
    CHECK(wire_tex(w, 18, 101, 2) == T_WIRE_J_OFF + 6, "a corner joins west and south");
    CHECK(wire_tex(w, 20, 101, 6) == T_WIRE_J_OFF + 15, "a lone wire shows a cross");

    /* a soul flame punched back flies the way the player looks and kills the Ghost it hits */
    put_mob(&s, 0, MOB_GHAST, 50, FXI(-3) + 2048, FXI(101), FXI(14));
    s.mob[0].cool = 250;
    s.arrow[0].x = FXI(-3) + 2048; s.arrow[0].y = s.who[0].pl.y + EYE_H; s.arrow[0].z = FXI(2) + 2048;
    s.arrow[0].vz = -3277; s.arrow[0].from = ARROW_FIREBALL; s.arrow[0].age = 1;
    in.press = SIM_BREAK;
    sim_step(w, &s, &in);
    in.press = 0;
    CHECK(s.arrow[0].age && s.arrow[0].from == ARROW_FIREBALL_BACK && s.arrow[0].vz > 3000, "a punched soul flame turns round");
    for (i = 0; i < 40 && !ghost_gone; i++) { sim_step(w, &s, &in); if (!s.mob[0].health) ghost_gone = 1, back = i; }
    CHECK(ghost_gone && s.who[0].health == 100, "it kills the Ghost and spares the player");

    /* water poured in the Nether dries up and leaves an empty bucket */
    world_set_center(w, (NETHER_MID + 8) >> 4, 0);
    fill(w);
    for (i = 0; i < 9 * 9 * 5; i++) world_set(w, NETHER_MID + 4 + i % 9, 60 + i / 81, 4 + (i / 9) % 9, i < 81 ? B_STONE : B_AIR);
    fill(w);
    sim_init(&s, 0);
    s.who[0].pl.x = FXI(NETHER_MID + 8) + 2048; s.who[0].pl.y = FXI(61); s.who[0].pl.z = FXI(8) + 2048;
    s.who[0].inv.s[0].item = I_WATER_BUCKET; s.who[0].inv.s[0].count = 1;
    step_n(w, &s, &in, 2);
    in.pitch = -16000; in.press = SIM_PLACE;
    sim_step(w, &s, &in);
    in.press = 0;
    step_n(w, &s, &in, 10);
    for (i = 0; i < 9 * 9 * 4; i++) wet += BLOCKS[world_get(w, NETHER_MID + 4 + i % 9, 61 + i / 81, 4 + (i / 9) % 9)].liquid != 0;
    CHECK(!wet && s.who[0].inv.s[0].item == I_BUCKET, "water in the Nether dries up");
    printf("  fixes 0.7.2: wire joins, fireball back in %d ticks, Nether water dries\n", back);
    free(w);
}

/* ---- 0.7.3: Mason's play notes. Cactus, sugar cane, ice, and every wood's own planks, slabs, stairs, doors, buttons, plates ---- */
static int recipe_of(item_t out) { int r; for (r = 0; r < RECIPE_N; r++) if (RECIPES[r].out == out) return r; return -1; }

static void test_polish073(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    Inventory inv;
    int i, k, grown = 0, cacti = 0, r;
    fx32 v_stone = 0, v_ice = 0;

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(-3) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);

    /* a cactus may not touch a solid block at its sides: one put beside it knocks it off */
    world_set(w, 12, 100, 8, B_SAND);
    put(w, &s, 12, 101, 8, "cactus");
    step_n(w, &s, &in, 3);
    CHECK(world_get(w, 12, 101, 8) == B_CACTUS, "a lone cactus on sand stays");
    put(w, &s, 12, 101, 9, "stone");
    step_n(w, &s, &in, 3);
    CHECK(world_get(w, 12, 101, 8) == B_AIR, "a block beside a cactus knocks it off");

    /* cactus and sugar cane grow by themselves, up to three tall */
    for (i = 0; i < 35; i++) {
        int32_t x = -5 + (i % 7) * 3, z = -5 + (i / 7) * 3;
        world_set(w, x, 100, z, B_SAND);
        world_set(w, x, 101, z, B_CACTUS);
    }
    for (k = 0; k < 6000; k++) {
        sim_step(w, &s, &in);
        s.who[0].pl.x = FXI(-3) + 2048; s.who[0].pl.z = FXI(0) + 2048; s.who[0].health = 100; s.who[0].food = 100;
    }
    for (i = 0; i < 35; i++) {
        int32_t x = -5 + (i % 7) * 3, z = -5 + (i / 7) * 3, h = 0;
        while (world_get(w, x, 101 + h, z) == B_CACTUS) h++;
        if (h) cacti++;
        if (h > 1) grown++;
        CHECK(h <= 3, "a cactus stops at three tall");
    }
    CHECK(cacti == 35 && grown > 0, "cactus grows");

    /* ice is slippery: speed builds up and dies away slowly */
    for (k = 0; k < 2; k++) {
        fx32 v;
        for (i = 0; i < 9 * 9; i++) {
            int32_t y;
            world_set(w, -6 + i % 9, 100, -6 + i / 9, k ? B_ICE : B_STONE);
            for (y = 101; y < 105; y++) world_set(w, -6 + i % 9, y, -6 + i / 9, B_AIR);   /* the cacti out of the way */
        }
        sim_init(&s, 0);
        s.who[0].pl.x = FXI(-2) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(-6) + 2048;
        memset(&in, 0, sizeof(in));
        step_n(w, &s, &in, 3);
        in.fwd = 1;
        step_n(w, &s, &in, 20);
        in.fwd = 0;
        step_n(w, &s, &in, 3);
        v = s.who[0].pl.vz < 0 ? -s.who[0].pl.vz : s.who[0].pl.vz;
        if (k) v_ice = v; else v_stone = v;
    }
    CHECK(v_ice > 4 * v_stone && v_ice > 0, "on ice the player slides on");
    {                                                   /* a jump keeps its speed in the air, as in Beta, and lands as high as Beta's */
        fx32 z0, top = 0;
        for (i = 0; i < 9 * 9; i++) world_set(w, -6 + i % 9, 100, -6 + i / 9, B_STONE);
        sim_init(&s, 0);
        s.who[0].pl.x = FXI(-2) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(-6) + 2048;
        memset(&in, 0, sizeof(in));
        step_n(w, &s, &in, 3);
        in.fwd = 1;
        step_n(w, &s, &in, 10);
        in.jump = 1;
        sim_step(w, &s, &in);
        in.jump = 0; in.fwd = 0;
        z0 = s.who[0].pl.z;
        for (i = 0; i < 12; i++) { sim_step(w, &s, &in); if (s.who[0].pl.y - FXI(101) > top) top = s.who[0].pl.y - FXI(101); }
        printf("  jump: %d forward, %d up\n", (int)(s.who[0].pl.z - z0), (int)top);
        CHECK(s.who[0].pl.z - z0 > 3277, "a jump carries on forward with the keys let go");
        CHECK(top > 4915 && top < 5325, "a jump goes about 1.25 blocks up");
    }

    /* each log makes its own planks; tools take any planks; slabs, stairs, doors, buttons and plates keep their wood */
    memset(&inv, 0, sizeof(inv));
    slots_add(inv.s, INV_N, B_BIRCH_LOG, 1);
    r = recipe_of(B_BIRCH_PLANKS);
    CHECK(r >= 0 && RECIPES[r].in[0] == B_BIRCH_LOG && can_craft(&inv, r), "birch logs make birch planks");
    memset(&inv, 0, sizeof(inv));
    slots_add(inv.s, INV_N, B_BIRCH_PLANKS, 6);
    CHECK(can_craft(&inv, recipe_of(I_STICK)) && can_craft(&inv, recipe_of(B_TABLE)), "birch planks make sticks and a table");
    CHECK(!can_craft(&inv, recipe_of(B_DOOR)) && can_craft(&inv, recipe_of(B_BIRCH_DOOR)), "birch planks make a birch door, not an oak one");
    CHECK(can_craft(&inv, recipe_of(B_BIRCH_SLAB)) && can_craft(&inv, recipe_of(B_BIRCH_STAIRS))
          && can_craft(&inv, recipe_of(B_BIRCH_BUTTON)) && can_craft(&inv, recipe_of(B_BIRCH_PLATE))
          && !can_craft(&inv, recipe_of(B_PLANK_SLAB)), "and birch slabs, stairs, buttons and plates");
    craft_take(&inv, recipe_of(I_STICK));
    CHECK(inv_count(&inv, B_BIRCH_PLANKS) == 4, "sticks take the birch planks");
    CHECK(BLOCKS[st("spruce_door[facing=east,half=upper,open=true,powered=true]")].shape
          && BLOCKS[st("birch_button[facing=west,powered=true]")].shape == SHAPE_KNOB_W, "the new doors and buttons have every state");

    /* a birch door opens as a birch door; a spruce button springs back; a birch plate goes down under the player */
    sim_init(&s, 0);
    s.who[0].pl.x = FXI(-3) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);
    put(w, &s, 10, 101, 8, "birch_door[facing=south,half=lower,open=false]");
    put(w, &s, 10, 102, 8, "birch_door[facing=south,half=upper,open=false]");
    rs_door_set(w, &s, 10, 101, 8, 1, 0);
    CHECK(world_get(w, 10, 101, 8) == st("birch_door[facing=south,half=lower,open=true]")
          && world_get(w, 10, 102, 8) == st("birch_door[facing=south,half=upper,open=true]"), "a birch door opens as birch");
    world_set(w, 8, 101, 3, B_STONE);
    put(w, &s, 8, 101, 2, "spruce_button[facing=north,powered=false]");
    CHECK(rs_use(w, &s, 8, 101, 2) && rs_on(world_get(w, 8, 101, 2)) && state_base(world_get(w, 8, 101, 2)) == B_SPRUCE_BUTTON,
          "a spruce button goes in");
    step_n(w, &s, &in, 40);
    CHECK(world_get(w, 8, 101, 2) == st("spruce_button[facing=north,powered=false]"), "and springs back");
    world_set(w, -3, 100, 0, B_STONE);                 /* a plate needs a solid block under it, and ice is not one */
    put(w, &s, -3, 101, 0, "birch_pressure_plate[powered=false]");
    step_n(w, &s, &in, 3);
    CHECK(world_get(w, -3, 101, 0) == st("birch_pressure_plate[powered=true]"), "a birch plate goes down under the player");
    {                                                   /* a cobweb holds the player, breaks a fall and gives string */
        fx32 z0;
        int hp;
        for (i = 0; i < 9; i++) { world_set(w, -2, 101, -6 + i, B_COBWEB); world_set(w, -2, 102, -6 + i, B_COBWEB); }
        sim_init(&s, 0);
        s.who[0].pl.x = FXI(-2) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(-6) + 2048;
        memset(&in, 0, sizeof(in));
        step_n(w, &s, &in, 3);
        z0 = s.who[0].pl.z;
        in.fwd = 1;
        step_n(w, &s, &in, 20);
        in.fwd = 0;
        printf("  cobweb: walked %d in 20 ticks\n", (int)(s.who[0].pl.z - z0));
        CHECK(s.who[0].pl.z - z0 > 0 && s.who[0].pl.z - z0 < 2048, "a cobweb slows walking to a crawl");
        for (i = 0; i < 9; i++) { world_set(w, -2, 101, -6 + i, B_AIR); world_set(w, -2, 102, -6 + i, B_AIR); }
        for (i = 101; i < WORLD_H; i++) world_set(w, -2, i, -2, B_AIR);   /* the ground stands higher here; clear a shaft */
        for (k = 0; k < 2; k++) {
            world_set(w, -2, 101, -2, k ? B_COBWEB : B_AIR);
            sim_init(&s, 0);
            s.who[0].pl.x = FXI(-2) + 2048; s.who[0].pl.y = FXI(112); s.who[0].pl.z = FXI(-2) + 2048;   /* eleven blocks: hurts, does not kill */
            s.who[0].fall_top = s.who[0].pl.y;
            hp = s.who[0].health;
            step_n(w, &s, &in, 300);
            CHECK(s.who[0].pl.on_ground && s.who[0].pl.y < FXI(102), "the faller lands");
            CHECK(k ? s.who[0].health == hp : s.who[0].health < hp, k ? "landing in a cobweb hurts nothing" : "the same fall onto stone hurts");
        }
        CHECK(BLOCKS[B_COBWEB].drop == I_STRING && !BLOCKS[B_COBWEB].solid && BLOCKS[B_SPONGE].solid, "a cobweb gives string; a sponge is a plain block");
    }
    {                                                   /* 0.7.3, Mason's change: spiders are bee sized and leave you be until hit */
        int low = 20, calm = 1;
        for (i = 0; i < 9 * 9; i++) world_set(w, -6 + i % 9, 101, -6 + i / 9, B_AIR);
        sim_init(&s, 0);
        s.time = DAY_TICKS / 2 + 1000;                 /* night */
        s.who[0].pl.x = FXI(-2) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(-6) + 2048;
        memset(&in, 0, sizeof(in));
        step_n(w, &s, &in, 3);
        memset(s.mob, 0, sizeof(s.mob));
        s.mob[0].kind = MOB_SPIDER; s.mob[0].health = 80; s.mob[0].wait = 400;
        s.mob[0].b.x = s.who[0].pl.x; s.mob[0].b.y = s.who[0].pl.y; s.mob[0].b.z = s.who[0].pl.z + FXI(1) + 2048;
        for (i = 0; i < 200; i++) { sim_step(w, &s, &in); if (s.who[0].health < 100) calm = 0; }
        CHECK(calm && !(s.mob[0].flags & MF_ANGRY), "a spider at night leaves the player be");
        CHECK(mob_width(&s.mob[0]) <= 1434 && mob_height(&s.mob[0]) <= 2048, "a spider is about a bee's size");
        s.who[0].inv.s[0].item = I_STICK; s.who[0].inv.s[0].count = 1; s.who[0].inv.sel = 0;
        in.yaw = 0; in.pitch = -9000;
        for (i = 0; i < 300 && low == 20; i++) {
            if (i < 40) { s.mob[0].b.x = s.who[0].pl.x; s.mob[0].b.z = s.who[0].pl.z + FXI(1) + 2048; s.mob[0].b.vx = s.mob[0].b.vz = 0; }
            in.press = i < 40 && !(s.mob[0].flags & MF_ANGRY) ? SIM_BREAK : 0;
            sim_step(w, &s, &in);
            s.who[0].pl.x = FXI(-2) + 2048; s.who[0].pl.z = FXI(-6) + 2048;
            if (s.who[0].health < low) low = s.who[0].health;
        }
        CHECK(s.mob[0].health && low < 20, "once hit, it bites back");
    }
    printf("  polish 0.7.3: %d of 35 cacti grew, ice %d vs stone %d after letting go, %d recipes\n", grown, (int)v_ice, (int)v_stone, RECIPE_N);
    free(w);
}

/* ---- 0.7.4: a column that leaves the view with edits is kept in memory, not saved on the spot ---- */
/* ---- 0.8: beds, ladders, fences, trapdoors, paintings and bookshelves ---- */
static int aim_at(World *w, Sim *s, SimIn *in, int32_t x, int32_t y, int32_t z)   /* turns the player until the ray hits x,y,z */
{
    int yaw, pitch;
    for (pitch = -15000; pitch <= 15000; pitch += 250)
        for (yaw = 0; yaw < 65536; yaw += 256) {
            RayHit r;
            s->who[0].pl.yaw = (uint16_t)yaw; s->who[0].pl.pitch = (int16_t)pitch;
            r = player_raycast(w, &s->who[0].pl);
            if (r.hit && r.x == x && r.y == y && r.z == z) { in->yaw = (uint16_t)yaw; in->pitch = (int16_t)pitch; return 1; }
        }
    return 0;
}
static int count_item(const Sim *s, item_t it)                  /* on the ground and in the pockets */
{
    int i, n = inv_count(&s->who[0].inv, it);
    for (i = 0; i < DROP_MAX; i++) if (s->drop[i].k.count && s->drop[i].k.item == it) n += s->drop[i].k.count;
    return n;
}
static int dig_out(World *w, Sim *s, SimIn *in, int32_t x, int32_t y, int32_t z)    /* holds the button until the block goes */
{
    int k;
    if (!aim_at(w, s, in, x, y, z)) return 0;
    in->held = SIM_BREAK;
    for (k = 0; k < 400 && world_get(w, x, y, z) != B_AIR; k++) sim_step(w, s, in);
    in->held = 0;
    step_n(w, s, in, 2);
    return world_get(w, x, y, z) == B_AIR;
}

static void test_home08(void)
{
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    World *w = new_world(2, 6000);
    SimIn in;
    RayHit r;
    uint32_t ev;
    int i, k, ok, n0, n1, n2, art0;
    int32_t fx, fy, fz;
    fx32 y0, top;
    uint16_t px[256];

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.spawn_x = 0; s.spawn_y = 101; s.spawn_z = 0;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(2) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);

    /* textures and icons: drawn, none left to the magenta fallback */
    {
        static const int T[] = { T_LADDER, T_TRAPDOOR, T_BOOKSHELF, T_PAINTING, T_PAINTING + 1, T_PAINTING + 2, T_PAINTING + 3,
                                  T_PAINTING_BACK, T_BED_SIDE, T_BED_FOOT, T_BED_HEAD };
        int clear = 0, magenta = 0, solid = 0;
        for (k = 0; k < (int)(sizeof(T) / sizeof(T[0])) + 8; k++) {
            tex_generate(k < (int)(sizeof(T) / sizeof(T[0])) ? T[k] : T_BED_TOP + k - (int)(sizeof(T) / sizeof(T[0])), px);
            for (i = 0; i < 256; i++) magenta += px[i] == (uint16_t)(0x8000 | (31 << 10) | 31);
        }
        tex_generate(T_LADDER, px);
        for (i = 0; i < 256; i++) clear += !(px[i] & 0x8000);
        item_icon(I_BOOK, px);
        for (i = 0; i < 256; i++) solid += (px[i] & 0x8000) != 0;
        CHECK(!magenta && clear > 64 && solid > 64, "home textures and the book's icon are drawn; a ladder is see-through");
    }

    /* a bed: the foot where aimed, the head one block the way the player looks */
    s.who[0].inv.s[0].item = B_BED; s.who[0].inv.s[0].count = 1;
    in.sel = 0; in.yaw = 0; in.pitch = -6000;
    s.who[0].pl.yaw = 0; s.who[0].pl.pitch = -6000;
    r = player_raycast(w, &s.who[0].pl);
    in.press = SIM_PLACE;
    ev = sim_step(w, &s, &in);
    in.press = 0;
    fx = r.px; fy = r.py; fz = r.pz;
    CHECK(r.hit && (ev & SIM_EV_PLACED) && !s.who[0].inv.s[0].count, "a bed is placed");
    CHECK(has_prop(w, fx, fy, fz, "facing=south,part=foot") && has_prop(w, fx, fy, fz + 1, "facing=south,part=head"),
          "the head goes one block the way the player looks");
    CHECK(BLOCKS[world_get(w, fx, fy, fz)].tex[2] != BLOCKS[world_get(w, fx, fy, fz + 1)].tex[2], "the head shows its pillow");
    s.who[0].inv.s[0].item = B_BED; s.who[0].inv.s[0].count = 1;
    {                                                   /* no room for a head against the wall: nothing happens */
        RayHit q = r;
        q.px = 8; q.py = 101; q.pz = 10; q.x = 8; q.y = 100; q.z = 10;
        s.who[0].pl.yaw = 0;
        CHECK(home_place(w, &s, &s.who[0], B_BED, &q, &ev) && !ev && world_get(w, 8, 101, 10) == B_AIR, "a bed needs room for both halves");
    }

    /* 1.8.2: the first use makes the bed the spawn point; sleep only at night, out in the open with no monster near;
     * 5 seconds asleep, then morning */
    ok = aim_at(w, &s, &in, fx, fy, fz);
    in.press = SIM_PLACE;
    ev = sim_step(w, &s, &in);
    in.press = 0;
    CHECK(ok && !(ev & SIM_EV_SLEPT) && s.who[0].has_bed && !s.who[0].spawn_fire && s.who[0].bed_x == fx && s.who[0].bed_z == fz && !s.who[0].sleeping,
          "1.8.2: the first use makes the bed the spawn point, by day too");
    in.press = SIM_PLACE;
    ev = sim_step(w, &s, &in);
    in.press = 0;
    CHECK((ev & SIM_EV_NO_SLEEP) && !s.who[0].sleeping, "no sleeping by day");
    s.time = 15000;
    put_mob(&s, 0, MOB_ZOMBIE, 100, FXI(fx) + 2048, FXI(101), FXI(fz + 5) + 2048);
    CHECK(home_sleep(w, &s, &s.who[0], fx, fy, fz) == SIM_EV_NO_SLEEP && !s.who[0].sleeping && s.time == 15000, "no sleeping out in the open with a monster near");
    s.mob[0].b.z = FXI(fz + 40);
    in.press = SIM_PLACE;
    ev = sim_step(w, &s, &in);
    in.press = 0;
    s.who[0].ambush = 0;
    {
        int k, slept = 0, before = s.who[0].sleeping;
        for (k = 0; k < SLEEP_TICKS + 5 && !slept; k++) slept = (sim_step(w, &s, &in) & SIM_EV_SLEPT) != 0;
        CHECK(before && slept && k >= SLEEP_TICKS - 2 && s.who[0].has_bed && s.who[0].bed_x == fx && s.who[0].bed_y == fy && s.who[0].bed_z == fz
              && s.time % DAY_TICKS < 5 && s.time >= DAY_TICKS, "1.8.2: 5 seconds asleep, then morning");
    }
    memset(&s.mob[0], 0, sizeof(s.mob[0]));
    s.time = DAY_TICKS + 14000;
    home_sleep(w, &s, &s.who[0], fx, fy, fz + 1);
    s.who[0].ambush = 0;
    step_n(w, &s, &in, SLEEP_TICKS + 2);
    CHECK(s.who[0].bed_z == fz && s.time / DAY_TICKS == 2 && s.time % DAY_TICKS < SLEEP_TICKS, "the head half works too");
    sim_pack(&s, buf);
    sim_unpack(&t, buf);
    CHECK(t.who[0].has_bed && t.who[0].bed_x == fx && t.who[0].bed_y == fy && t.who[0].bed_z == fz && sim_digest(&t) == sim_digest(&s), "the bed is in the packed state");
    /* dying brings the player back on the bed */
    s.who[0].pl.x = FXI(0) + 2048; s.who[0].pl.z = FXI(0) + 2048;
    s.who[0].health = 0;
    ev = sim_step(w, &s, &in);
    CHECK((ev & SIM_EV_DIED) && fx_floor(s.who[0].pl.x) == fx && fx_floor(s.who[0].pl.z) == fz && s.who[0].pl.y >= FXI(fy), "back to life on the bed");

    /* breaking either half takes both and gives one bed back; then home is the world's spawn again */
    s.who[0].pl.x = FXI(fx) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(fz - 2) + 2048;
    memset(s.drop, 0, sizeof(s.drop));
    memset(&s.who[0].inv, 0, sizeof(s.who[0].inv));
    step_n(w, &s, &in, 3);
    CHECK(dig_out(w, &s, &in, fx, fy, fz + 1) && world_get(w, fx, fy, fz) == B_AIR, "breaking the head takes the foot too");
    CHECK(count_item(&s, B_BED) == 1 && !s.who[0].has_bed, "one bed comes back, and it is no longer home");
    s.who[0].health = 0;
    step_n(w, &s, &in, 1);
    CHECK(fx_floor(s.who[0].pl.x) == 0 && fx_floor(s.who[0].pl.z) == 0, "with the bed gone, back at the world's spawn");
    put(w, &s, 2, 101, 2, "bed[facing=east,part=foot]");
    put(w, &s, 3, 101, 2, "bed[facing=east,part=head]");
    step_n(w, &s, &in, 3);
    CHECK(state_base(world_get(w, 2, 101, 2)) == B_BED, "a whole bed stays");
    sim_set_block(w, &s, 3, 101, 2, B_AIR);
    step_n(w, &s, &in, 3);
    CHECK(world_get(w, 2, 101, 2) == B_AIR, "half a bed alone goes");

    /* ladders: on the side of a wall, facing away from it; climbing, holding on, sliding down with no harm */
    for (k = 101; k <= 103; k++) {
        r.x = 8; r.y = k; r.z = 11; r.px = 8; r.py = k; r.pz = 10;
        CHECK(home_place(w, &s, &s.who[0], B_LADDER, &r, &ev) && (ev & SIM_EV_PLACED), "a ladder goes on a wall");
    }
    CHECK(has_prop(w, 8, 102, 10, "facing=north") && BLOCKS[world_get(w, 8, 102, 10)].shape == SHAPE_LADDER_N, "it faces away from its wall");
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(10) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);
    y0 = s.who[0].pl.y;
    in.fwd = 1; in.yaw = 0;                             /* into the wall */
    step_n(w, &s, &in, 10);
    CHECK(s.who[0].pl.y - y0 > FXI(1) * 8 / 10 && s.who[0].pl.y - y0 < FXI(1) * 3 / 2, "a ladder climbs at Beta's speed (about 0.12 a tick)");
    in.fwd = 0; in.down = 1;
    y0 = s.who[0].pl.y;
    step_n(w, &s, &in, 20);
    CHECK(s.who[0].pl.y >= y0 - 64 && s.who[0].pl.y <= y0 + FXI(1) / 4, "sneaking holds on");
    in.down = 0;
    step_n(w, &s, &in, 3);
    CHECK(s.who[0].pl.vy >= -614 && s.who[0].pl.vy < 0, "the slide down a ladder is slow");
    for (k = 106; k <= 122; k++) { int a, b; for (a = 2; a <= 6; a++) for (b = 2; b <= 7; b++) world_set(w, a, k, b, B_AIR); }
    for (k = 101; k <= 118; k++) {                      /* a tall ladder on a pillar: down from the top without a scratch */
        world_set(w, 4, k, 4, B_STONE);
        r.x = 4; r.y = k; r.z = 4; r.px = 4; r.py = k; r.pz = 5;
        home_place(w, &s, &s.who[0], B_LADDER, &r, &ev);
    }
    s.who[0].pl.x = FXI(4) + 2048; s.who[0].pl.y = FXI(118); s.who[0].pl.z = FXI(5) + 2048; s.who[0].pl.vy = 0;
    s.who[0].fall_top = s.who[0].pl.y; s.who[0].health = 100; s.who[0].food = 100;
    memset(&in, 0, sizeof(in));
    for (k = 0; k < 200 && !(s.who[0].pl.on_ground && s.who[0].pl.y < FXI(102)); k++) sim_step(w, &s, &in);
    CHECK(s.who[0].pl.on_ground && s.who[0].pl.y < FXI(102) && s.who[0].health == 100, "no fall damage coming down a ladder");
    sim_set_block(w, &s, 8, 102, 11, B_AIR);
    step_n(w, &s, &in, 3);
    CHECK(world_get(w, 8, 102, 10) == B_AIR && state_base(world_get(w, 8, 101, 10)) == B_LADDER, "a ladder pops off when its wall goes");

    /* fences: a post, rails toward fences and walls, and too tall to jump */
    n0 = fine_quads(w, 16, 101, 4);
    world_set(w, 16, 101, 4, B_FENCE);
    n1 = fine_quads(w, 16, 101, 4);
    world_set(w, 17, 101, 4, B_FENCE);
    n2 = fine_quads(w, 16, 101, 4);
    CHECK(n1 - n0 == 5 && n2 - n1 == 5 + 16, "a fence post alone, then rails between two fences");
    CHECK(fence_joins(B_FENCE) && fence_joins(B_STONE) && !fence_joins(B_GLASS) && !fence_joins(B_AIR), "what a fence joins");
    for (k = -6; k < 24; k++) world_set(w, k, 101, 7, B_FENCE);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(12) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(5) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);
    in.fwd = 1; in.jump = 1; in.yaw = 0;
    top = 0;
    for (k = 0; k < 60; k++) { sim_step(w, &s, &in); if (s.who[0].pl.y > top) top = s.who[0].pl.y; }
    CHECK(s.who[0].pl.z < FXI(7) && top < FXI(102) + 2048, "a fence cannot be jumped");
    CHECK(s.who[0].pl.on_ground && s.who[0].pl.y < FXI(101) + 256, "and the player stays down on this side");
    world_set(w, 12, 101, 7, B_STONE);
    world_set(w, 12, 102, 7, B_AIR);
    for (k = 0; k < 60; k++) { sim_step(w, &s, &in); if (s.who[0].pl.y > top) top = s.who[0].pl.y; }
    CHECK(top >= FXI(102), "a block in its place can be jumped onto");
    for (k = -6; k < 24; k++) world_set(w, k, 101, 7, B_AIR);
    world_set(w, 12, 102, 7, B_AIR);

    /* trapdoors: on a wall, opened by hand and by power, and gone with their wall */
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(4) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);
    r.x = 5; r.y = 101; r.z = 11; r.px = 5; r.py = 101; r.pz = 10;
    CHECK(home_place(w, &s, &s.who[0], B_TRAPDOOR, &r, &ev) && (ev & SIM_EV_PLACED) && has_prop(w, 5, 101, 10, "facing=north,open=false")
          && BLOCKS[world_get(w, 5, 101, 10)].shape == SHAPE_PLATE, "a trapdoor hangs on a wall, shut low in its cell");
    r.x = 5; r.y = 100; r.z = 9; r.px = 5; r.py = 101; r.pz = 9;
    CHECK(home_place(w, &s, &s.who[0], B_TRAPDOOR, &r, &ev) && !ev, "not on a floor (Beta's trapdoors hinge on a wall)");
    CHECK(rs_trapdoor_use(w, &s, 5, 101, 10) == SIM_EV_DOOR && has_prop(w, 5, 101, 10, "open=true")
          && BLOCKS[world_get(w, 5, 101, 10)].shape == SHAPE_PANEL_Z3, "opened by hand: up against its wall");
    ok = !BLOCKS[world_get(w, 5, 101, 10)].solid || BLOCKS[world_get(w, 5, 101, 10)].shape != SHAPE_PLATE;
    rs_trapdoor_use(w, &s, 5, 101, 10);
    CHECK(ok && has_prop(w, 5, 101, 10, "open=false"), "and shut again");
    put(w, &s, 4, 101, 10, "lever[facing=up,powered=false]");
    step_n(w, &s, &in, 2);
    rs_use(w, &s, 4, 101, 10);
    step_n(w, &s, &in, 4);
    CHECK(has_prop(w, 5, 101, 10, "open=true") && has_prop(w, 5, 101, 10, "powered=true"), "power opens it");
    rs_use(w, &s, 4, 101, 10);
    step_n(w, &s, &in, 4);
    CHECK(has_prop(w, 5, 101, 10, "open=false") && !has_prop(w, 5, 101, 10, "powered"), "and it shuts when the power goes");
    memset(s.drop, 0, sizeof(s.drop));
    sim_set_block(w, &s, 5, 101, 11, B_AIR);
    step_n(w, &s, &in, 3);
    CHECK(world_get(w, 5, 101, 10) == B_AIR && count_item(&s, B_TRAPDOOR) == 1, "a trapdoor drops when its wall goes");

    /* paintings: a picture chosen by the place, on a wall, gone with it */
    r.x = 10; r.y = 102; r.z = 11; r.px = 10; r.py = 102; r.pz = 10;
    CHECK(home_place(w, &s, &s.who[0], B_PAINTING, &r, &ev) && (ev & SIM_EV_PLACED) && state_base(world_get(w, 10, 102, 10)) == B_PAINTING
          && has_prop(w, 10, 102, 10, "facing=north"), "a painting hangs on a wall");
    art0 = BLOCKS[world_get(w, 10, 102, 10)].level;
    sim_set_block(w, &s, 10, 102, 10, B_AIR);
    home_place(w, &s, &s.who[0], B_PAINTING, &r, &ev);
    /* 0.9.7: the picture is the Sim's random pick among the largest that fit (as in Beta), so a replay still shows the same */
    CHECK(state_base(world_get(w, 10, 102, 10)) == B_PAINTING && art0 <= 4, "the same place takes a picture again");
    for (k = 0, n0 = 0; k < 16; k++) {                  /* along the wall, more than one picture */
        r.x = k - 4; r.px = k - 4;
        if (k - 4 >= 3 && k - 4 < 14) { home_place(w, &s, &s.who[0], B_PAINTING, &r, &ev); n0 |= 1 << BLOCKS[world_get(w, k - 4, 102, 10)].level; }
    }
    CHECK(n0 != 1 && n0 != 2 && n0 != 4 && n0 != 8, "the pictures vary along a wall");
    memset(s.drop, 0, sizeof(s.drop));
    sim_set_block(w, &s, 10, 102, 11, B_AIR);
    step_n(w, &s, &in, 3);
    CHECK(world_get(w, 10, 102, 10) == B_AIR && count_item(&s, B_PAINTING) == 1, "a painting drops when its wall goes");

    /* bookshelves give three books; the recipes */
    world_set(w, 8, 101, 7, B_BOOKSHELF);
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(5) + 2048;
    memset(s.drop, 0, sizeof(s.drop));
    memset(&s.who[0].inv, 0, sizeof(s.who[0].inv));
    step_n(w, &s, &in, 2);
    CHECK(dig_out(w, &s, &in, 8, 101, 7) && count_item(&s, I_BOOK) == 3 && !count_item(&s, B_BOOKSHELF), "a bookshelf gives three books");
    k = recipe_of(B_LADDER);  CHECK(k >= 0 && RECIPES[k].nout == 2 && RECIPES[k].in[0] == I_STICK && RECIPES[k].n[0] == 7, "ladder recipe");
    k = recipe_of(B_FENCE);   CHECK(k >= 0 && RECIPES[k].nout == 2 && RECIPES[k].n[0] == 6, "fence recipe");
    k = recipe_of(B_TRAPDOOR); CHECK(k >= 0 && RECIPES[k].nout == 2 && RECIPES[k].in[0] == B_PLANKS && RECIPES[k].n[0] == 6, "trapdoor recipe");
    k = recipe_of(I_BOOK);    CHECK(k >= 0 && RECIPES[k].in[0] == I_PAPER && RECIPES[k].n[0] == 3 && !RECIPES[k].table, "book recipe");
    k = recipe_of(B_BOOKSHELF); CHECK(k >= 0 && RECIPES[k].n[0] == 6 && RECIPES[k].in[1] == I_BOOK && RECIPES[k].n[1] == 3, "bookshelf recipe");
    k = recipe_of(B_BED);     CHECK(k >= 0 && RECIPES[k].in[0] == B_WOOL && RECIPES[k].n[0] == 3 && RECIPES[k].n[1] == 3, "bed recipe");
    k = recipe_of(B_PAINTING); CHECK(k >= 0 && RECIPES[k].n[0] == 8 && RECIPES[k].in[1] == B_WOOL, "painting recipe");
    {
        Inventory inv;
        memset(&inv, 0, sizeof(inv));
        slots_add(inv.s, INV_N, B_BIRCH_PLANKS, 6);
        slots_add(inv.s, INV_N, I_BOOK, 3);
        CHECK(can_craft(&inv, recipe_of(B_BOOKSHELF)), "a bookshelf of any planks");
    }
    printf("  home 0.8: bed at %d %d %d, picture %d, %d recipes\n", (int)fx, (int)fy, (int)fz, art0, RECIPE_N);
}

static int stash_ok, stash_full;
static Save *stash_save;
/* ---- 0.8: signs, fishing, compass, clock and map ---- */
static int sign_ent(const Sim *s, int32_t x, int32_t y, int32_t z)
{
    int i;
    for (i = 0; i < ENT_MAX; i++)
        if (s->ent[i].kind == ENT_SIGN && s->ent[i].x == x && s->ent[i].y == y && s->ent[i].z == z) return i;
    return -1;
}

static uint32_t click(World *w, Sim *s, SimIn *in)       /* one right click, then let go */
{
    uint32_t ev;
    in->press = SIM_PLACE; in->held = SIM_PLACE;
    ev = sim_step(w, s, in);
    in->press = 0; in->held = 0;
    return ev | sim_step(w, s, in);
}

static void type_text(World *w, Sim *s, const char *t)
{
    SimIn in;
    memset(&in, 0, sizeof(in));
    in.held = SIM_PAUSED; in.op = OP_TEXT;
    in.yaw = s->who[0].pl.yaw; in.pitch = s->who[0].pl.pitch;
    for (; *t; t++) { in.a = (uint8_t)*t; sim_step(w, s, &in); }
}

static int drops_of(const Sim *s, item_t it)
{
    int i, n = 0;
    for (i = 0; i < DROP_MAX; i++) if (s->drop[i].k.count && s->drop[i].k.item == it) n += s->drop[i].k.count;
    return n;
}

/* 0.8.1: what 0.8 left: bone meal on grass, natural sheep colours, wool growing back, creatures trampling
 * farmland, cocoa beans (brown dye) */
static int plants_on_grass(World *w, int *flowers, uint32_t *where)
{
    int32_t x, z;
    int n = 0;
    *flowers = 0; *where = 0;
    for (z = -6; z < 11; z++) for (x = -6; x < 24; x++) {
        bid_t id = world_get(w, x, 101, z);
        if (id != B_TALL_GRASS && id != B_DANDELION && id != B_ROSE) continue;
        if (world_get(w, x, 100, z) != B_GRASS) return -1;
        n++;
        *flowers += id != B_TALL_GRASS;
        *where = *where * 31u + (uint32_t)((x + 8) * 64 + (z + 8)) * 4u + (uint32_t)(id == B_ROSE) * 2u + (uint32_t)(id == B_DANDELION);
    }
    return n;
}

static void test_left081(void)
{
    static Sim s;
    static uint8_t buf[SIM_PACK_BYTES];
    World *w = new_world(2, 6000);
    SimIn in;
    uint32_t ev, where1, where2;
    int i, k, r, n1, n2, f1, f2, ok, tramples = 0, falls = 0, soft = 0, sheep = 0, grazed, cocoa = 0, odd = 0;
    int32_t x, z;
    int hist[16];
    Slot loot[CHEST_N];

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    memset(&in, 0, sizeof(in));
#define STAND(a, b) do { s.who[0].pl.x = FXI(a) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(b) + 2048; s.who[0].pl.vx = s.who[0].pl.vy = s.who[0].pl.vz = 0; } while (0)
#define CLICK(slot) do { memset(s.mob, 0, sizeof(s.mob)); in.sel = (uint8_t)(slot); in.press = SIM_PLACE; ev = sim_step(w, &s, &in); in.press = 0; } while (0)

    /* 1. bone meal on grass grows tall grass and flowers on the grass around, the same way every time */
    for (z = -6; z < 11; z++) for (x = -6; x < 24; x++) world_set(w, x, 100, z, B_GRASS);
    fill(w);
    STAND(8, 4);
    step_n(w, &s, &in, 2);
    in.pitch = -PITCH_MAX;
    s.who[0].inv.s[0].item = I_BONE_MEAL; s.who[0].inv.s[0].count = 5;
    sim_pack(&s, buf);
    CLICK(0);
    n1 = plants_on_grass(w, &f1, &where1);
    CHECK((ev & SIM_EV_PLACED) && s.who[0].inv.s[0].count == 4, "bone meal on grass is used up");
    CHECK(n1 >= 20 && n1 <= 128, "bone meal on grass grows plants around it, only on grass");
    for (z = -6; z < 11; z++) for (x = -6; x < 24; x++) {
        bid_t id = world_get(w, x, 101, z);
        if (id == B_TALL_GRASS || id == B_DANDELION || id == B_ROSE) {
            int32_t dx = x - 8, dz = z - 4;
            if (dx < -7 || dx > 7 || dz < -7 || dz > 7) odd++;
            world_set(w, x, 101, z, B_AIR);
        }
    }
    CHECK(!odd, "the plants stay within the walk's reach");
    sim_unpack(&s, buf);
    CLICK(0);
    n2 = plants_on_grass(w, &f2, &where2);
    CHECK(n1 == n2 && f1 == f2 && where1 == where2, "bone meal on grass repeats exactly from the same state");
    {                                                   /* flowers come up about 1 time in 10, over a few uses */
        int plants = n1, flowers = f1;
        for (k = 0; k < 6; k++) {
            int f, n;
            uint32_t wh;
            for (z = -6; z < 11; z++) for (x = -6; x < 24; x++) world_set(w, x, 101, z, B_AIR);
            s.who[0].inv.s[0].item = I_BONE_MEAL; s.who[0].inv.s[0].count = 5;
            CLICK(0);
            n = plants_on_grass(w, &f, &wh);
            plants += n; flowers += f;
        }
        printf("  0.8.1 bone meal: %d plants on first use, %d flowers in %d plants over 7 uses\n", n1, flowers, plants);
        CHECK(flowers > 0 && flowers * 4 < plants, "bone meal grows mostly tall grass, some flowers");
    }
    for (z = -6; z < 11; z++) for (x = -6; x < 24; x++) world_set(w, x, 101, z, B_AIR);
    world_set(w, 8, 100, 4, B_STONE);
    s.who[0].inv.s[0].count = 5;
    CLICK(0);
    n1 = plants_on_grass(w, &f1, &where1);
    CHECK(s.who[0].inv.s[0].count == 5 && n1 == 0, "bone meal on stone does nothing");
    world_set(w, 8, 100, 4, B_GRASS);

    /* 2. sheep born in the world wear Beta's natural colours */
    memset(hist, 0, sizeof(hist));
    for (i = 0; i < 20000; i++) {
        s.ticks = (uint32_t)i * 7u + 3u;
        hist[mob_sheep_colour(&s, i % 97 - 40, i / 97 - 100)]++;
    }
    for (k = 0, ok = 1; k < 16; k++) if (hist[k] && k != 0 && k != 6 && k != 7 && k != 8 && k != 12 && k != 15) ok = 0;
    printf("  0.8.1 sheep colours in 20000: white %d, black %d, gray %d, light gray %d, brown %d, pink %d\n",
           hist[0], hist[15], hist[7], hist[8], hist[12], hist[6]);
    CHECK(ok, "sheep come only in white, black, gray, light gray, brown and pink");
    CHECK(hist[15] > 800 && hist[15] < 1200 && hist[7] > 800 && hist[7] < 1200 && hist[8] > 800 && hist[8] < 1200,
          "black, gray and light gray sheep about 5 in 100 each");
    CHECK(hist[12] > 450 && hist[12] < 750 && hist[6] >= 10 && hist[6] <= 60 && hist[0] > 15000, "brown 3 in 100, pink rare, the rest white");
    s.ticks = 1000;
    {                                                   /* and the ones that spawn on their own get them: a grass plain */
        int col = 0, yy;
        for (z = -40; z < 48; z++) for (x = -40; x < 48; x++) {   /* 1.8.1: they come 24 or more away, behind you */
            world_set(w, x, 100, z, B_GRASS);
            for (yy = 101; yy < WORLD_H; yy++) if (world_get(w, x, yy, z) != B_AIR) world_set(w, x, yy, z, B_AIR);
        }
        fill(w);
        STAND(8, 4);
        for (i = 0; i < 40000 && sheep < 8; i++) {   /* 1.8.1: they come more seldom, and only out of sight */
            s.time = 1000; s.who[0].health = 100; s.who[0].food = 100;
            sim_step(w, &s, &in);
            for (k = 0; k < MOB_MAX; k++) {
                Mob *m = &s.mob[k];
                if (!m->health) continue;
                if (m->kind == MOB_SHEEP) {
                    int c = m->extra >> 4;
                    sheep++;
                    if (c) col++;
                    if (c != 0 && c != 6 && c != 7 && c != 8 && c != 12 && c != 15) odd++;
                    if (m->flags & MF_SHEARED) odd++;
                }
                memset(m, 0, sizeof(*m));
            }
        }
        printf("  0.8.1 sheep: %d spawned, %d not white\n", sheep, col);
        CHECK(sheep > 0 && !odd, "sheep that spawn are woolly, in a natural colour");
    }

    /* 3. a shorn sheep eats the grass under it and its wool grows back; on stone it stays shorn */
    arena(w, 0);
    for (z = 0; z <= 6; z++) for (x = 0; x <= 6; x++) {
        int edge = x == 0 || x == 6 || z == 0 || z == 6;
        world_set(w, x, 100, z, edge ? B_STONE : B_GRASS);
        world_set(w, x, 101, z, edge ? B_STONE : B_AIR);
        world_set(w, x, 102, z, edge ? B_STONE : B_AIR);
    }
    fill(w);
    STAND(10, 4);
    memset(s.mob, 0, sizeof(s.mob));
    put_mob(&s, 0, MOB_SHEEP, 40, FXI(3) + 2048, FXI(101), FXI(3) + 2048);
    s.mob[0].flags = MF_SHEARED; s.mob[0].extra = 12 << 4;
    for (i = 0; i < 8000 && (s.mob[0].flags & MF_SHEARED); i++) {
        s.time = 1000; s.who[0].health = 100; s.who[0].food = 100;
        memset(&s.mob[1], 0, sizeof(s.mob) - sizeof(s.mob[0]));
        sim_step(w, &s, &in);
    }
    for (grazed = 0, z = 1; z <= 5; z++) for (x = 1; x <= 5; x++) grazed += world_get(w, x, 100, z) == B_DIRT;
    printf("  0.8.1 a shorn sheep grew its wool back after %d ticks\n", i);
    CHECK(s.mob[0].health && !(s.mob[0].flags & MF_SHEARED) && grazed == 1 && (s.mob[0].extra >> 4) == 12,
          "a shorn sheep eats one grass block to dirt and grows its own colour back");
    for (i = 0; i < 3000; i++) {                        /* with its wool on, it leaves the grass alone */
        s.time = 1000; s.who[0].health = 100; s.who[0].food = 100;
        memset(&s.mob[1], 0, sizeof(s.mob) - sizeof(s.mob[0]));
        sim_step(w, &s, &in);
    }
    for (k = 0, z = 1; z <= 5; z++) for (x = 1; x <= 5; x++) k += world_get(w, x, 100, z) == B_DIRT;
    CHECK(k == 1, "a sheep with its wool eats no grass");
    for (z = 1; z <= 5; z++) for (x = 1; x <= 5; x++) world_set(w, x, 100, z, B_STONE);
    s.mob[0].flags |= MF_SHEARED;
    for (i = 0; i < 4000; i++) {
        s.time = 1000; s.who[0].health = 100; s.who[0].food = 100;
        memset(&s.mob[1], 0, sizeof(s.mob) - sizeof(s.mob[0]));
        sim_step(w, &s, &in);
    }
    CHECK(s.mob[0].health && (s.mob[0].flags & MF_SHEARED), "a shorn sheep on stone stays shorn");

    /* 4. creatures landing on farmland trample it by the player's rule; standing or a small drop does not */
    {
        bid_t wet = (bid_t)state_from_name("farmland[moisture=7]");
        world_set(w, 4, 100, 16, wet); world_set(w, 6, 100, 16, B_WATER);   /* wet, so it never dries on its own */
        fill(w);
        STAND(12, 16);
        for (i = 0; i < 40; i++) {                      /* a pig dropped from two blocks up */
            world_set(w, 4, 100, 16, wet);
            memset(s.mob, 0, sizeof(s.mob));
            put_mob(&s, 0, MOB_PIG, 50, FXI(4) + 2048, FXI(103), FXI(16) + 2048); s.mob[0].wait = 400;
            for (r = 0; r < 40 && !s.mob[0].b.on_ground; r++) { s.time = 1000; s.who[0].health = 100; memset(&s.mob[1], 0, sizeof(s.mob) - sizeof(s.mob[0])); sim_step(w, &s, &in); }
            step_n(w, &s, &in, 2);
            falls++;
            tramples += world_get(w, 4, 100, 16) == B_DIRT;
        }
        CHECK(tramples > 0 && tramples < falls, "a creature falling onto farmland tramples it about 1 time in 4");
        for (i = 0; i < 40; i++) {                      /* dropped from 0.4 of a block: too little */
            world_set(w, 4, 100, 16, wet);
            memset(s.mob, 0, sizeof(s.mob));
            put_mob(&s, 0, MOB_PIG, 50, FXI(4) + 2048, FXI(101) + 1638, FXI(16) + 2048); s.mob[0].wait = 400;
            for (r = 0; r < 40 && !s.mob[0].b.on_ground; r++) { s.time = 1000; s.who[0].health = 100; memset(&s.mob[1], 0, sizeof(s.mob) - sizeof(s.mob[0])); sim_step(w, &s, &in); }
            step_n(w, &s, &in, 2);
            soft += world_get(w, 4, 100, 16) == B_DIRT;
        }
        CHECK(!soft, "a small drop onto farmland does not trample it");
        world_set(w, 4, 100, 16, wet);
        memset(s.mob, 0, sizeof(s.mob));
        put_mob(&s, 0, MOB_COW, 50, FXI(4) + 2048, FXI(101), FXI(16) + 2048); s.mob[0].wait = 400;
        for (i = 0; i < 200; i++) { s.time = 1000; s.who[0].health = 100; memset(&s.mob[1], 0, sizeof(s.mob) - sizeof(s.mob[0])); sim_step(w, &s, &in); }
        CHECK(world_get(w, 4, 100, 16) == wet, "a creature standing on farmland leaves it be");
        printf("  0.8.1 creatures: %d of %d falls trampled farmland\n", tramples, falls);
    }

    /* 5. cocoa beans: Beta's brown dye, for wool and sheep, found in dungeon chests */
    CHECK(dye_color(I_COCOA_BEANS) == 12 && item_from_name("cocoa_beans") == I_COCOA_BEANS
          && !strcmp(item_info(I_COCOA_BEANS)->name, "Cocoa beans"), "cocoa beans are the brown dye");
    for (i = 0, ok = 0; CREATIVE_ITEMS[i]; i++) if (CREATIVE_ITEMS[i] == I_COCOA_BEANS) ok = 1;
    CHECK(ok, "cocoa beans are in the creative list");
    {
        static uint16_t px16[256];
        item_icon(I_COCOA_BEANS, px16);
        for (k = 0, i = 0; i < 256; i++) k += (px16[i] & 0x8000) != 0;
        CHECK(k >= 20, "cocoa beans have an icon");
    }
    {
        Inventory inv;
        r = recipe_for(B_BROWN_WOOL, 1);
        CHECK(r >= 0, "there is a brown wool recipe");
        memset(&inv, 0, sizeof(inv));
        slots_add(inv.s, INV_N, I_COCOA_BEANS, 1); slots_add(inv.s, INV_N, B_BROWN_WOOL, 2);
        CHECK(!can_craft(&inv, r), "brown wool cannot be dyed brown");
        slots_add(inv.s, INV_N, B_WOOL, 1);
        CHECK(can_craft(&inv, r), "cocoa beans dye white wool brown");
        craft_take(&inv, r); slots_add(inv.s, INV_N, B_BROWN_WOOL, 1);
        CHECK(inv_count(&inv, B_BROWN_WOOL) == 3 && !inv_count(&inv, B_WOOL) && !inv_count(&inv, I_COCOA_BEANS), "dyeing brown takes the beans and the wool");
        for (i = 1, ok = 1; i < 16; i++) if (recipe_for((item_t)WOOL_OF(i), 1) < 0) ok = 0;
        CHECK(ok, "every colour of wool can now be dyed");
    }
    arena(w, 0);
    STAND(8, 4);
    in.yaw = 0; in.pitch = -6000;
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s)); memset(s.drop, 0, sizeof(s.drop));
    s.who[0].inv.s[0].item = I_COCOA_BEANS; s.who[0].inv.s[0].count = 1;
    s.who[0].inv.s[1].item = I_SHEARS; s.who[0].inv.s[1].count = 1;
    put_mob(&s, 0, MOB_SHEEP, 40, FXI(8) + 2048, FXI(101), FXI(5) + 2048 + FXI(1)); s.mob[0].wait = 400;
    in.sel = 0; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0;
    CHECK((s.mob[0].extra >> 4) == 12 && !s.who[0].inv.s[0].count, "cocoa beans dye a sheep brown");
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(4) + 2048;
    in.sel = 1; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0;
    CHECK(drops_of(&s, B_BROWN_WOOL) >= 1, "a brown sheep gives brown wool");
    {                                                   /* in dungeon chests, only in slots left empty: the rest is as before */
        uint32_t h = 0;
        int chests = 0, with = 0, new15 = 0;
        for (i = 0; i < 400; i++) {
            int here = 0;
            sim_dungeon_loot(4242, i * 7 - 1300, 20 + i % 30, i * 13 - 2000, loot);
            for (k = 0; k < CHEST_N; k++) {
                if (!loot[k].count) continue;
                if (loot[k].item == I_COCOA_BEANS) { here++; if (loot[k].count != 1) odd++; continue; }
                if (loot[k].item == I_DISC_13 || loot[k].item == I_DISC_CAT) continue;   /* 0.9: likewise only in empty slots */
                if (loot[k].item == B_JUNGLE_SAPLING || loot[k].item == B_ACACIA_SAPLING || loot[k].item == B_DARK_OAK_SAPLING
                    || loot[k].item == B_LILY_PAD) { new15++; continue; }   /* 1.5: likewise */
                h = h * 31u + (uint32_t)(k * 65536 + (loot[k].item >= I_STICK ? loot[k].item - I_STICK + 256 : loot[k].item) * 64 + loot[k].count);   /* 1.4: items as numbered before */
            }
            chests++; cocoa += here; with += here > 0;
        }
        printf("  0.8.1 dungeon chests: %d cocoa beans in %d of %d chests, other loot %08X (1.5: %d new saplings and lily pads)\n", cocoa, with, chests, (unsigned)h, new15);
        CHECK(h == 0xF76EE917u,   /* 1.9.8: was FDA87517, nitre where gunpowder was and items numbered anew */ "dungeon chests hold all they held before 0.8.1");
        CHECK(!odd && with > chests / 4 && with < chests * 3 / 4, "about half of dungeon chests have a cocoa bean or two");
    }
#undef STAND
#undef CLICK
    free(w);
    printf("0.8.1 left pieces ok\n");
}

/* 0.8.1: whole cubes drawn as shapes (spruce and birch planks, ore blocks) take light from the cells they face */
/* 0.8.1 bug hunt: each check is a bug a player could see in 0.8 */
static int aim_pitch(World *w, Player *p, int32_t x, int32_t y, int32_t z)   /* pitch that aims at x,y,z, or 99999 */
{
    int pitch;
    for (pitch = -16000; pitch <= 6000; pitch += 100) {
        RayHit r;
        p->pitch = (int16_t)pitch;
        r = player_raycast(w, p);
        if (r.hit && r.x == x && r.y == y && r.z == z) return pitch;
    }
    return 99999;
}

static void test_bugs081(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    int it, bad = 0, pitch, i, n;
    uint32_t ev;

    /* every item's stored name reads back as the same item. The wheat crop and the wheat item share "wheat",
     * and a saved stack of wheat came back as the crop block (which makes no bread) */
    for (it = 1; it < I_END; it++) {
        const ItemInfo *t = item_info((item_t)it);
        if (!t || it == B_WHEAT || (it < B_COUNT && !t->stack)) continue;
        if (item_from_name(item_id_name((item_t)it)) != it) { bad++; printf("  name does not read back: %s\n", item_id_name((item_t)it)); }
    }
    CHECK(!bad && item_from_name("wheat") == I_WHEAT, "every item's saved name reads back as that item (wheat stays wheat)");

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(6) + 2048; s.who[0].pl.yaw = 32768; s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    in.yaw = 32768;
    step_n(w, &s, &in, 2);

    /* redstone wire can be aimed at, so breaking it takes the wire, not the floor under it */
    world_set(w, 8, 101, 4, B_WIRE);
    pitch = aim_pitch(w, &s.who[0].pl, 8, 101, 4);
    CHECK(pitch != 99999, "redstone wire can be aimed at");
    in.pitch = (int16_t)pitch; in.held = in.press = SIM_BREAK;
    for (i = 0, ev = 0; i < 40 && !(ev & SIM_EV_BROKE); i++) { ev = sim_step(w, &s, &in); in.press = 0; }
    in.held = 0;
    CHECK(world_get(w, 8, 101, 4) == B_AIR && world_get(w, 8, 100, 4) == B_STONE && count_item(&s, I_REDSTONE) == 1,
          "breaking wire gives its redstone back and leaves the floor");

    /* a torch or a lever aimed at tall grass or thin snow goes in its place, on the ground */
    for (i = 0; i < 4; i++) {
        bid_t cover = i & 1 ? B_SNOW_LAYER : B_TALL_GRASS;
        item_t hold = i < 2 ? B_TORCH : B_LEVER;
        world_set(w, 8, 101, 4, cover);
        memset(&s.who[0].inv.s[0], 0, sizeof(Slot));
        s.who[0].inv.s[0].item = hold; s.who[0].inv.s[0].count = 1;
        in.sel = 0;
        in.pitch = (int16_t)aim_pitch(w, &s.who[0].pl, 8, 101, 4);
        in.press = in.held = SIM_PLACE;
        ev = sim_step(w, &s, &in);
        in.press = in.held = 0;
        sim_step(w, &s, &in);
        CHECK((ev & SIM_EV_PLACED) && world_get(w, 8, 101, 4) == hold, "a torch or lever goes in place of tall grass or snow");
        world_set(w, 8, 101, 4, B_AIR);
    }

    /* a door with its floor dug out breaks, and gives one door back */
    memset(s.drop, 0, sizeof(s.drop));
    world_set(w, 12, 101, 4, (bid_t)state_from_name("oak_door[facing=south,half=lower,open=false]"));
    world_set(w, 12, 102, 4, (bid_t)state_from_name("oak_door[facing=south,half=upper,open=false]"));
    sim_set_block(w, &s, 12, 100, 4, B_AIR);
    step_n(w, &s, &in, 6);
    CHECK(world_get(w, 12, 101, 4) == B_AIR && world_get(w, 12, 102, 4) == B_AIR && count_item(&s, B_DOOR) == 1,
          "a door with no floor under it breaks into one door");

    /* water held back by a ladder, a sign and sugar cane, as in Beta; a torch still washes away */
    world_set(w, 18, 101, 3, B_STONE);
    world_set(w, 18, 101, 4, (bid_t)state_from_name("ladder[facing=south]"));
    world_set(w, 17, 101, 3, B_SIGN);
    world_set(w, 16, 101, 4, B_TORCH);
    world_set(w, 17, 100, 5, B_DIRT);
    world_set(w, 18, 100, 5, B_WATER);
    world_set(w, 17, 101, 5, B_SUGAR_CANE);
    sim_set_block(w, &s, 17, 101, 4, B_WATER);
    step_n(w, &s, &in, 120);
    CHECK(state_base(world_get(w, 18, 101, 4)) == B_LADDER && world_get(w, 17, 101, 3) == B_SIGN
          && world_get(w, 17, 101, 5) == B_SUGAR_CANE, "water does not wash away ladders, signs or sugar cane");
    CHECK(BLOCKS[world_get(w, 16, 101, 4)].liquid == LIQ_WATER, "water still washes a torch away");

    /* things that never stack, picked up as one drop of three (signs crafted with full pockets), take a slot each */
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    memset(s.drop, 0, sizeof(s.drop));
    s.drop[0].x = s.who[0].pl.x; s.drop[0].y = s.who[0].pl.y; s.drop[0].z = s.who[0].pl.z;
    s.drop[0].k.item = B_BED; s.drop[0].k.count = 3;   /* 1.5: signs stack to 64 now; beds still don't */
    step_n(w, &s, &in, 2);
    for (i = 0, n = 0; i < INV_N; i++) n += s.who[0].inv.s[i].item == B_BED && s.who[0].inv.s[i].count == 1;
    CHECK(n == 3 && !s.drop[0].k.count, "three beds picked up go one to a slot");

    /* a creature 65536 blocks away goes (its distance squared no longer wraps round to near zero) */
    memset(s.mob, 0, sizeof(s.mob));
    s.mob[0].kind = MOB_ZOMBIE; s.mob[0].health = 100; s.mob[0].size = 1;
    s.mob[0].b.x = s.who[0].pl.x + FXI(65536); s.mob[0].b.y = FXI(101); s.mob[0].b.z = s.who[0].pl.z;
    sim_step(w, &s, &in);
    CHECK(!s.mob[0].health, "a creature far away is let go");

    free(w);
    printf("0.8.1 bug hunt ok\n");
}

static void test_bugs082(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    int i, k, most, some;
    uint32_t ev;

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.rules[RULE_MONSTERS] = 0;                         /* 1.8.3: these checks are about blocks; a Vampire at night would get in the way */
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(6) + 2048; s.who[0].pl.yaw = 32768; s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    in.yaw = 32768;
    step_n(w, &s, &in, 2);

    /* 1. a torch or a redstone torch stands on a fence post, and comes off with it */
    for (i = 0; i < 2; i++) {
        item_t hold = i ? B_REDSTONE_TORCH : B_TORCH;
        world_set(w, 8, 101, 4, B_FENCE);
        memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
        memset(s.drop, 0, sizeof(s.drop));
        s.who[0].inv.s[0].item = hold; s.who[0].inv.s[0].count = 1; in.sel = 0;
        for (k = -16000; k <= 6000; k += 50) {          /* aimed at the post's top */
            RayHit r;
            s.who[0].pl.pitch = (int16_t)k;
            r = player_raycast(w, &s.who[0].pl);
            if (r.hit && r.x == 8 && r.y == 101 && r.z == 4 && r.py == 102) break;
        }
        in.pitch = (int16_t)k;
        in.press = in.held = SIM_PLACE;
        ev = sim_step(w, &s, &in);
        in.press = in.held = 0;
        step_n(w, &s, &in, 3);
        CHECK(k <= 6000 && (ev & SIM_EV_PLACED) && state_base(world_get(w, 8, 102, 4)) == hold, "a torch goes on top of a fence");
        sim_set_block(w, &s, 8, 101, 4, B_AIR);
        step_n(w, &s, &in, 4);
        CHECK(world_get(w, 8, 102, 4) == B_AIR && count_item(&s, hold) == 1, "and drops when the fence goes");
    }

    /* 2. a painting or a trapdoor aimed at tall grass or thin snow goes in its place, on the wall behind it */
    world_set(w, 8, 101, 3, B_STONE);
    for (i = 0; i < 4; i++) {
        bid_t cover = i & 1 ? B_SNOW_LAYER : B_TALL_GRASS;
        item_t hold = i < 2 ? B_PAINTING : B_TRAPDOOR;
        world_set(w, 8, 101, 4, cover);
        memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
        s.who[0].inv.s[0].item = hold; s.who[0].inv.s[0].count = 1; in.sel = 0;
        in.pitch = (int16_t)aim_pitch(w, &s.who[0].pl, 8, 101, 4);
        in.press = in.held = SIM_PLACE;
        ev = sim_step(w, &s, &in);
        in.press = in.held = 0;
        step_n(w, &s, &in, 3);
        CHECK((ev & SIM_EV_PLACED) && state_base(world_get(w, 8, 101, 4)) == hold && strstr(BLOCKS[world_get(w, 8, 101, 4)].props, "facing=south"),
              "a painting or trapdoor goes in place of tall grass or snow");
        world_set(w, 8, 101, 4, B_AIR);
    }
    world_set(w, 8, 101, 3, B_AIR);

    /* 3. water running past a painting leaves it hanging */
    world_set(w, 10, 101, 10, (bid_t)state_from_name("painting[facing=north,art=1]"));
    sim_set_block(w, &s, 9, 101, 10, B_WATER);
    sim_set_block(w, &s, 11, 102, 10, (bid_t)state_from_name("lava"));
    step_n(w, &s, &in, 200);
    CHECK(state_base(world_get(w, 10, 101, 10)) == B_PAINTING, "flowing water and lava leave a painting alone");
    for (k = 0; k < 2; k++) {
        sim_set_block(w, &s, 9 + 2 * k, 101 + k, 10, B_AIR);
    }
    step_n(w, &s, &in, 300);
    for (k = 0; k < 4; k++) for (i = 101; i < 104; i++) {   /* let the rest drain */
        if (BLOCKS[world_get(w, 7 + k, i, 10)].liquid) world_set(w, 7 + k, i, 10, B_AIR);
        if (BLOCKS[world_get(w, 7 + k, i, 9)].liquid) world_set(w, 7 + k, i, 9, B_AIR);
    }
    world_set(w, 10, 101, 10, B_AIR);
    for (k = 0; k < 24; k++) for (i = 101; i < 104; i++) { int z; for (z = 0; z < 11; z++) if (BLOCKS[world_get(w, k - 2, i, z)].liquid) world_set(w, k - 2, i, z, B_AIR); }
    step_n(w, &s, &in, 2);

    /* 4. sugar cane that loses its water, or its ground, pops off at once */
    memset(s.drop, 0, sizeof(s.drop)); memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    world_set(w, 16, 100, 6, B_DIRT);
    world_set(w, 17, 100, 6, B_WATER);
    world_set(w, 16, 101, 6, B_SUGAR_CANE);
    world_set(w, 16, 102, 6, B_SUGAR_CANE);
    sim_set_block(w, &s, 17, 100, 6, B_STONE);
    step_n(w, &s, &in, 4);
    CHECK(world_get(w, 16, 101, 6) == B_AIR && world_get(w, 16, 102, 6) == B_AIR && count_item(&s, B_SUGAR_CANE) == 2,
          "sugar cane whose water is gone breaks straight away");
    memset(s.drop, 0, sizeof(s.drop));
    world_set(w, 17, 100, 6, B_WATER);
    world_set(w, 16, 101, 6, B_SUGAR_CANE);
    world_set(w, 16, 102, 6, B_SUGAR_CANE);
    sim_set_block(w, &s, 16, 100, 6, B_AIR);
    step_n(w, &s, &in, 4);
    CHECK(world_get(w, 16, 101, 6) == B_AIR && world_get(w, 16, 102, 6) == B_AIR && count_item(&s, B_SUGAR_CANE) == 2,
          "sugar cane whose ground is gone breaks straight away");
    world_set(w, 16, 100, 6, B_STONE); world_set(w, 17, 100, 6, B_STONE);
    for (k = 0; k < 4; k++) for (i = 0; i < 4; i++) if (BLOCKS[world_get(w, 15 + k, 101, 4 + i)].liquid) world_set(w, 15 + k, 101, 4 + i, B_AIR);
    step_n(w, &s, &in, 2);

    /* 5. a door (or a bed) caught in an explosion gives at most one item back */
    for (i = 0, most = 0, some = 0; i < 64; i++) {
        int n;
        memset(s.drop, 0, sizeof(s.drop)); memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
        world_set(w, 12, 101, 4, (bid_t)state_from_name("oak_door[facing=south,half=lower,open=false]"));
        world_set(w, 12, 102, 4, (bid_t)state_from_name("oak_door[facing=south,half=upper,open=false]"));
        world_set(w, 14, 101, 4, (bid_t)state_from_name("bed[facing=south,part=foot]"));
        world_set(w, 14, 101, 5, (bid_t)state_from_name("bed[facing=south,part=head]"));
        if (i % 4 != 3) sim_blast_block(w, &s, 12, 102, 4);
        if (i % 4 != 2) sim_blast_block(w, &s, 12, 101, 4);
        if (i % 4 != 1) sim_blast_block(w, &s, 14, 101, 5);
        if (i % 4 != 0) sim_blast_block(w, &s, 14, 101, 4);
        step_n(w, &s, &in, 4);
        n = count_item(&s, B_DOOR);
        if (n > most) most = n;
        if (count_item(&s, B_BED) > most) most = count_item(&s, B_BED);
        some += n;
        if (i % 4 == 2) CHECK(n == 1, "a door whose top was blown off breaks into one door");
        if (i % 4 == 0) CHECK(count_item(&s, B_BED) == 1, "a bed whose head was blown off gives one bed");
        CHECK(world_get(w, 12, 101, 4) == B_AIR && world_get(w, 12, 102, 4) == B_AIR && world_get(w, 14, 101, 4) == B_AIR
              && world_get(w, 14, 101, 5) == B_AIR, "nothing of the door or bed is left");
    }
    CHECK(most == 1 && some > 16, "an explosion never gives two doors or two beds for one");

    /* the furnace's output can be taken, but nothing can be swapped into it */
    memset(s.ent, 0, sizeof(s.ent)); memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    world_set(w, 8, 101, 4, B_FURNACE);
    s.ent[0].kind = ENT_FURNACE; s.ent[0].x = 8; s.ent[0].y = 101; s.ent[0].z = 4;
    s.ent[0].s[FURN_OUT].item = B_GLASS; s.ent[0].s[FURN_OUT].count = 3;
    s.who[0].inv.s[5].item = B_DIRT; s.who[0].inv.s[5].count = 9;
    s.who[0].open = OPEN_FURNACE; s.who[0].open_x = 8; s.who[0].open_y = 101; s.who[0].open_z = 4;
    in.held = SIM_PAUSED; in.op = OP_MOVE; in.a = SLOT_C + FURN_OUT; in.b = 5;
    sim_step(w, &s, &in);
    CHECK(s.ent[0].s[FURN_OUT].item == B_GLASS && s.ent[0].s[FURN_OUT].count == 3 && s.who[0].inv.s[5].item == B_DIRT,
          "the furnace output does not swap with a different stack");
    in.b = 6;
    sim_step(w, &s, &in);
    in.op = 0; in.held = 0;
    CHECK(!s.ent[0].s[FURN_OUT].count && s.who[0].inv.s[6].item == B_GLASS && s.who[0].inv.s[6].count == 3, "but it can be taken");
    s.who[0].open = OPEN_NONE;
    world_set(w, 8, 101, 4, B_AIR);

    /* shears cut placed (kept) leaves and dyed wool as fast as wild leaves and white wool */
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    s.who[0].inv.s[0].item = I_SHEARS; s.who[0].inv.s[0].count = 1; in.sel = 0;
    world_set(w, 8, 101, 4, B_LEAVES);
    s.who[0].digging = 0;
    in.pitch = (int16_t)aim_pitch(w, &s.who[0].pl, 8, 101, 4);
    for (i = 0; i < 2; i++) {
        bid_t blk = i ? (bid_t)B_RED_WOOL : (bid_t)state_with(B_LEAVES, "persistent=true");
        int t1, t2;
        world_set(w, 8, 101, 4, i ? B_WOOL : B_LEAVES);
        in.held = SIM_BREAK; in.press = SIM_BREAK;
        for (t1 = 1; t1 < 200 && world_get(w, 8, 101, 4) != B_AIR; t1++) { sim_step(w, &s, &in); in.press = 0; }
        in.held = 0; sim_step(w, &s, &in);
        world_set(w, 8, 101, 4, blk);
        in.held = SIM_BREAK; in.press = SIM_BREAK;
        for (t2 = 1; t2 < 200 && world_get(w, 8, 101, 4) != B_AIR; t2++) { sim_step(w, &s, &in); in.press = 0; }
        in.held = 0; sim_step(w, &s, &in);
        CHECK(t1 == t2 && t1 < 200, "shears are as quick on placed leaves and dyed wool");
    }

    /* a save keeps every kind of thing, more than 64 kinds across the pockets and chests */
    {
        static Save sv;
        static Snap none;
        WorldMeta m;
        const char *dir = "build/t_names082";
        int kinds = 0, back = 0, e;
        memset(s.ent, 0, sizeof(s.ent)); memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s)); memset(s.drop, 0, sizeof(s.drop));
        for (i = 0; i < 4; i++) {
            s.ent[i].kind = ENT_CHEST; s.ent[i].x = 2 + i; s.ent[i].y = 101; s.ent[i].z = 2;
            world_set(w, 2 + i, 101, 2, B_CHEST);
        }
        for (k = I_STICK; k < I_END && kinds < 4 * CHEST_N; k++) {
            if (!item_info((item_t)k)) continue;
            s.ent[kinds / CHEST_N].s[kinds % CHEST_N].item = (item_t)k;
            s.ent[kinds / CHEST_N].s[kinds % CHEST_N].count = 1;
            kinds++;
        }
        memset(&m, 0, sizeof(m));
        m.seed = 4242; strcpy(m.name, "Names");
        mkdir(dir, 0777);
        snap_put(&none, dir);
        CHECK(save_create(&sv, dir, &m) && save_checkpoint(&sv, w, &s) && save_open(&sv, dir), "a world with many kinds of things saves and opens");
        for (e = 0; e < 4; e++) for (i = 0; i < CHEST_N; i++)
            back += sv.sim.ent[e].s[i].count && sv.sim.ent[e].s[i].item == s.ent[e].s[i].item;
        CHECK(kinds > 64 && back == kinds, "every kind of thing comes back from the save");
        for (i = 0; i < 4; i++) world_set(w, 2 + i, 101, 2, B_AIR);
        memset(s.ent, 0, sizeof(s.ent));
    }

    /* aimed right at an edge, the block goes against the face that was aimed at, never off to one side (the ray
     * used to step across two cell walls at once there) */
    {
        Player p = s.who[0].pl;
        int yaw, odd = 0, hits = 0;
        world_set(w, 8, 101, 3, B_STONE); world_set(w, 9, 102, 3, B_STONE); world_set(w, 7, 101, 4, B_STONE);
        for (yaw = 0; yaw < 65536; yaw += 1500) for (k = -16000; k <= 16000; k += 37) {
            RayHit r;
            p.yaw = (uint16_t)yaw; p.pitch = (int16_t)k;
            r = player_raycast(w, &p);
            if (!r.hit) continue;
            hits++;
            odd += (r.px != r.x) + (r.py != r.y) + (r.pz != r.z) != 1;
        }
        CHECK(hits > 1000 && !odd, "a block always goes against a face of the block aimed at");
        world_set(w, 8, 101, 3, B_AIR); world_set(w, 9, 102, 3, B_AIR); world_set(w, 7, 101, 4, B_AIR);
    }

    /* creative pick only gives things that are real items: a piston head (which never stacks) is refused */
    {
        SimIn in;
        Slot keep = s.who[0].inv.s[s.who[0].inv.sel % HOTBAR_N];
        int cr = s.creative;
        s.creative = 1;
        memset(&in, 0, sizeof(in));
        in.held = SIM_PAUSED; in.op = OP_PICK; in.a = B_PISTON_HEAD & 255; in.b = B_PISTON_HEAD >> 8;
        sim_step(w, &s, &in);
        CHECK(s.who[0].inv.s[s.who[0].inv.sel % HOTBAR_N].item != B_PISTON_HEAD, "creative pick refuses a piston head");
        in.a = B_STONE & 255; in.b = B_STONE >> 8;
        sim_step(w, &s, &in);
        CHECK(s.who[0].inv.s[s.who[0].inv.sel % HOTBAR_N].item == B_STONE, "creative pick still gives stone");
        s.who[0].inv.s[s.who[0].inv.sel % HOTBAR_N] = keep;
        s.creative = cr;
    }

    /* 6. brown mushrooms glow a little, as in Beta */
    CHECK(BLOCKS[B_BROWN_MUSHROOM].emit == 1 && BLOCKS[B_RED_MUSHROOM].emit == 0, "brown mushrooms give light 1");

    free(w);
    printf("0.8.2 bug hunt ok\n");
}

/* 0.8.2: speed work. The meshes, light and cave culling must come out exactly as before: these hashes were
 * taken from 0.8.1's code on the same areas (every quad in mesh order, each section's joins, all light). */
static uint32_t mesh_area_hash(World *w, int r)
{
    uint32_t h = 0;
    int dx, dz, sy;
    for (dz = -r; dz <= r; dz++) for (dx = -r; dx <= r; dx++) {
        Column *c = world_column(w, w->ccx + dx, w->ccz + dz);
        if (!c) return 0;
        for (sy = 0; sy < WORLD_SECS_Y; sy++) {
            const SecSlot *s = c->sec[sy];
            const MeshChunk *m;
            h = ow_crc32(h, s->conn, 6);
            h = ow_crc32(h, &s->quads, sizeof(s->quads));
            for (m = s->mesh; m; m = m->next) h = ow_crc32(h, m->q, (size_t)m->n * sizeof(Quad));
            h = ow_crc32(h, TL(&c->sec[sy]->s), SEC_CELLS);
        }
    }
    return h;
}

static void speed_edits(World *w, int n, uint32_t seed)
{
    static const bid_t IDS[] = { B_AIR, B_AIR, B_AIR, B_STONE, B_LAMP, B_GLASS, B_LEAVES, B_WATER, B_TORCH, B_SNOW_LAYER,
                                 B_FENCE, B_WIRE, B_PLANK_SLAB, B_TALL_GRASS, B_SPRUCE_PLANKS, B_GLOWSTONE, B_ICE, B_LAVA,
                                 B_COBBLE_STAIRS, B_CACTUS, B_BIRCH_LEAVES, B_SNOW, B_TRAPDOOR, B_LADDER };
    uint32_t r = seed;
    int i;
    for (i = 0; i < n; i++) {
        int32_t x, y, z;
        r = r * 1664525u + 1013904223u; x = w->ccx * 16 + (int)((r >> 8) % 40) - 20;
        r = r * 1664525u + 1013904223u; z = w->ccz * 16 + (int)((r >> 8) % 40) - 20;
        r = r * 1664525u + 1013904223u;
        for (y = WORLD_H - 1; y > 0 && world_get(w, x, y, z) == B_AIR; y--) { }
        y += (int)((r >> 8) % 12) - 8;
        r = r * 1664525u + 1013904223u;
        world_set(w, x, y, z, IDS[(r >> 8) % (sizeof(IDS) / sizeof(IDS[0]))]);
    }
}

static uint32_t cull_hash(World *w, int32_t ex, int32_t ey, int32_t ez)
{
    uint32_t h = 0;
    int i, sy;
    world_cull(w, ex, ey, ez);
    h = ow_crc32(h, &w->cull_off, 1);
    for (i = 0; i < w->dim * w->dim; i++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
        uint8_t v = (uint8_t)(w->cols[i].loaded && WORLD_SEEN(w, w->cols[i].sec[sy]));
        h = ow_crc32(h, &v, 1);
    }
    return h;
}

static void test_speed082(void)
{
    World *w = new_world(3, 6000);
    uint32_t all = 0, cull = 0;
    int gen, lean, k;
    for (gen = 1; gen <= 4; gen += 3) for (lean = 0; lean <= 1; lean++) for (k = 0; k < 2; k++) {
        uint32_t h;
        int32_t x, y, z;
        world_reset(w, 777 + (uint64_t)k * 1000, NULL);
        w->gen = (uint16_t)gen;
        w->lean_mesh = (uint8_t)lean;
        world_set_center(w, k * 40, -k * 25);
        fill(w);
        while (world_mesh_step(w, 1000)) { }
        h = mesh_area_hash(w, 2);
        all = ow_crc32(all, &h, 4);
        speed_edits(w, 400, 31 + gen * 7 + lean * 3 + k);
        while (world_mesh_step(w, 1000)) { }
        h = mesh_area_hash(w, 2);
        all = ow_crc32(all, &h, 4);
        /* the cave walk from spots in the air, on the ground and down in the rock: twice from the same place,
         * from cells beside it, then after a block change beside the eye, before and after it is meshed */
        for (y = 4; y < WORLD_H; y += 9) {
            x = w->ccx * 16 + (y * 5) % 16; z = w->ccz * 16 + (y * 3) % 16;
            h = cull_hash(w, x, y, z); cull = ow_crc32(cull, &h, 4);
            h = cull_hash(w, x, y, z); cull = ow_crc32(cull, &h, 4);
            h = cull_hash(w, x, y, z + 1); cull = ow_crc32(cull, &h, 4);      /* likely the same open region */
            h = cull_hash(w, x + 2, y + 1, z); cull = ow_crc32(cull, &h, 4);
            h = cull_hash(w, x, y, z); cull = ow_crc32(cull, &h, 4);
            world_set(w, x + 1, y, z, world_get(w, x + 1, y, z) == B_AIR ? B_STONE : B_AIR);
            h = cull_hash(w, x, y, z); cull = ow_crc32(cull, &h, 4);
            while (world_mesh_step(w, 1000)) { }
            h = cull_hash(w, x, y, z); cull = ow_crc32(cull, &h, 4);
        }
    }
    CHECK(w->lost_quads == 0 && w->lost_light == 0, "0.8.2 check areas fit the pools");
    w->lean_mesh = 0;
    printf("  0.8.2 mesh and light %08X, cave walk %08X\n", (unsigned)all, (unsigned)cull);
    /* 7FCBCB10 was 0.8.1's value. Brown mushrooms now give light 1 (0.8.2 bug hunt), which gives 96E08983;
     * with their light set back to 0 the faster code still gives 7FCBCB10. */
    /* 0.9.4: 52461166 (was 96E08983): thin snow no longer hangs where a cave opened the ground under it; with
     * 0.9.3's terrain code the same meshes and light still give 96E08983, so only those snow cells moved */
    /* 1.3.1: F823C3CA (was 52461166): spruce planks are a plain cube now, so their faces merge; with spruce planks drawn as a
     * shape again the same meshes and light give 52461166, so only their quads changed */
    /* 1.5: C17F01D8 (was F823C3CA): the DSi's lean mesh leaves out trunk sides inside leaves; without that, F823C3CA */
    /* 2.0: 99936740 (was C17F01D8): chests are smaller than a block; with chests as whole blocks again, C17F01D8 */
    CHECK(all == 0x99936740u, "meshes and light are the same as 0.8.1 made them, plus brown mushroom light, less floating snow");
    CHECK(cull == 0x6740A5BFu, "the cave walk sees the same sections as in 0.8.1");

    {   /* the tables say what BLOCKS says, and state_base gives what its old search gave */
        int id, bad = 0;
        for (id = 0; id < STATE_MAX + 8; id++) {
            int want = id < B_COUNT ? id : B_AIR, i;
            if (id >= B_COUNT && id < STATE_COUNT)
                for (i = 1; i < B_COUNT; i++) if (BLOCKS[i].id_name == BLOCKS[id].id_name) { want = i; break; }
            if (id >= STATE_COUNT) want = B_AIR;
            bad += state_base((bid_t)id) != want;
            if (id < STATE_MAX) {
                const BlockInfo *b = &BLOCKS[id];
                int leaves = IS_LEAVES(id);
                bad += !!(BLOCK_FL[id] & BFL_OPAQUE) != !!b->opaque || !!(BLOCK_FL[id] & BFL_SHAPE) != !!b->shape
                     || !!(BLOCK_FL[id] & BFL_AIR) != (id == B_AIR) || !!(BLOCK_FL[id] & BFL_LEAVES) != leaves
                     || !!(BLOCK_FL[id] & BFL_CUBE) != (b->opaque && !b->shape && !leaves);
                bad += LIGHT_COST[id] != (b->opaque || id == B_TINTED_GLASS ? 15 : (b->liquid == LIQ_WATER || leaves || id == B_ICE) ? 2 : 1);   /* 1.3 */
            }
        }
        CHECK(!bad, "block tables and state_base match the block list");
    }
    {   /* column slots without division: the same slot as before, near the centre and far from it */
        int32_t far[][2] = { {1000, -1000}, {-3, 4}, {(int32_t)1 << 27, -((int32_t)1 << 27)}, {-((int32_t)1 << 27) + 5, 77} };
        int k2, bad = 0, found = 0;
        for (k2 = 0; k2 < 4; k2++) {
            int32_t dx, dz;
            world_reset(w, 5, NULL);
            world_set_center(w, far[k2][0], far[k2][1]);
            fill(w);
            for (dz = -9; dz <= 9; dz++) for (dx = -9; dx <= 9; dx++) {
                int32_t cx = far[k2][0] + dx, cz = far[k2][1] + dz;
                int ix = (int)(cx % w->dim), iz = (int)(cz % w->dim);
                Column *c = world_column(w, cx, cz);
                if (ix < 0) ix += w->dim;
                if (iz < 0) iz += w->dim;
                if (dx >= -3 && dx <= 3 && dz >= -3 && dz <= 3) { bad += c != &w->cols[iz * w->dim + ix]; found += c != NULL; }
                else bad += c != NULL;
            }
            bad += world_column(w, far[k2][0] + 2 * w->dim, far[k2][1]) != NULL;
            bad += world_column(w, -far[k2][0] - 1000, far[k2][1] + 3 * w->dim) != NULL;
        }
        CHECK(!bad && found == 4 * 49, "column lookups find the same slots far from the start");
    }
    free(w);
    printf("0.8.2 speed ok\n");
}

/* 0.8.3: numbered held maps that remember what they saw, and up to ENT_MAX (1024) chests, furnaces and signs */
static int map_seen(const MapData *m)
{
    int i, n = 0;
    for (i = 0; i < MAP_W * MAP_W; i++) n += m->px[i] != 0;
    return n;
}
static int file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}
static void test_map083(void)
{
    static Sim s, t;
    static MapStore ms, ms2;
    static uint8_t buf[SIM_PACK_BYTES], keep[MAP_W * MAP_W];
    static Save sv;
    static Snap none;
    World *w = new_world(4, 12000);
    SimIn in;
    MapData *m;
    WorldMeta meta;
    const char *dir = "build/t_map083", *dir2 = "build/t_map083b", *sdir = "build/t_map083s";
    char path[256], path2[256];
    int i, k, seen, step, bad, n, ok;
    uint32_t ev;

    world_reset(w, 777, NULL);
    w->gen = 4;
    world_set_center(w, 0, 0);
    fill(w);
    sim_init(&s, 0);
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(8) + 2048;
    s.who[0].pl.y = FXI(gen_surface(w->seed, w->gen, 8, 8) + 2); s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));

    /* 1. a blank map gets the next number the first tick it is held in the overworld; each one its own */
    s.who[0].inv.s[0].item = I_MAP; s.who[0].inv.s[0].count = 1;
    s.who[0].inv.s[1].item = I_MAP; s.who[0].inv.s[1].count = 1;
    s.who[0].inv.s[2] = s.who[0].inv.s[1];
    in.sel = 2; in.held = SIM_PAUSED;
    s.who[0].pl.x += FXI(NETHER_MID);                        /* in the Nether it stays blank, as the held map shows nothing there */
    sim_step(w, &s, &in);
    CHECK(!s.who[0].inv.s[2].used && !s.map_next, "a blank map held in the Nether stays blank");
    s.who[0].pl.x -= FXI(NETHER_MID);
    in.held = 0; in.sel = 0;
    sim_step(w, &s, &in);
    in.sel = 1;
    sim_step(w, &s, &in);
    sim_step(w, &s, &in);
    CHECK(s.who[0].inv.s[0].used == 1 && s.who[0].inv.s[1].used == 2 && !s.who[0].inv.s[2].used && s.map_next == 2,
          "held blank maps get numbers 1, 2 (map_0, map_1) in turn, once each");
    CHECK(map_number(s.who[0].inv.s[0].used) == 0 && map_number(0) == -1, "map_N numbering");
    sim_pack(&s, buf);
    sim_unpack(&t, buf);
    CHECK(t.map_next == 2 && t.who[0].inv.s[1].used == 2 && sim_digest(&t) == sim_digest(&s), "the map count and numbers pack and unpack");
    s.who[0].inv.s[1].count = 0; s.who[0].inv.s[1].used = 0; s.who[0].inv.s[1].item = 0;

    /* 2. the map's area: Beta's grid of 128 around where it was first wanted; ground within 64 blocks fills in */
    mkdir(dir, 0777); snap_put(&none, dir);
    mkdir(dir2, 0777); snap_put(&none, dir2);
    map_store_init(&ms, dir);
    CHECK(map_get(&ms, 0, 0, 0) == NULL, "a blank map has no picture");
    m = map_get(&ms, 1, 8, 8);
    CHECK(m && m->x0 == -64 && m->z0 == -64 && m->dirty && !map_seen(m), "a new map around 8, 8 covers -64 .. 63");
    for (step = 0; step < 16; step++) map_explore(m, w, 8, 8, (uint32_t)step);
    seen = map_seen(m);
    for (i = 0, bad = 0; i < MAP_W * MAP_W; i++) {
        int32_t dx = m->x0 + (i % MAP_W) - 8, dz = m->z0 + (i / MAP_W) - 8;
        if (m->px[i] >= MAP_COLOURS * 4 || (m->px[i] && dx * dx + dz * dz >= MAP_REACH * MAP_REACH)) bad++;
    }
    CHECK(seen > 8000 && !bad, "the ground within 64 blocks fills in, nothing farther");
    {   /* a pixel's colour is the top block's map colour */
        int32_t y;
        int c = MC_NONE;
        for (y = WORLD_H - 1; y >= 0 && (c = map_colour_of(world_get(w, 8, y, 8))) == MC_NONE; y--) { }
        CHECK(m->px[(8 - m->z0) * MAP_W + 8 - m->x0] >> 2 == c && c != MC_NONE, "a pixel shows its top block's colour");
        world_set(w, 8, y + 1, 8, B_WOOL);              /* build on it: the map learns the next time it looks */
        world_set(w, 8, y + 2, 8, B_GLASS);             /* glass, like Beta, shows what is under it */
        n = 0;
        for (step = 0; step < 16; step++) n += map_explore(m, w, 8, 8, (uint32_t)step);
        CHECK(n >= 1 && m->px[(8 - m->z0) * MAP_W + 8 - m->x0] >> 2 == MC_CLOTH, "the map sees what was built");
        world_set(w, 8, y + 1, 8, B_AIR); world_set(w, 8, y + 2, 8, B_AIR);
        for (step = 0; step < 16; step++) map_explore(m, w, 8, 8, (uint32_t)step);
    }
    CHECK(map_colour_of(B_WATER) == MC_WATER && map_colour_of(B_GRASS) == MC_GRASS && map_colour_of(B_TORCH) == MC_NONE
          && map_colour_of((bid_t)state_with(B_LOG, "axis=x")) == MC_WOOD && map_colour_of(B_DANDELION) == MC_FOLIAGE
          && map_colour_of(B_LAVA) == MC_TNT && map_colour_of(B_STONE) == MC_STONE, "Beta's map colours");
    {
        uint8_t rgb[3];
        map_rgb(MC_GRASS * 4 + 2, rgb);
        CHECK(rgb[0] == 0x7F && rgb[1] == 0xB2 && rgb[2] == 0x38, "grass at full shade is Beta's 7FB238");
    }

    /* 3. walking away: the map keeps what it learned, and a place it never saw stays blank */
    memcpy(keep, m->px, sizeof(keep));
    world_set_center(w, 40, 40);
    fill(w);
    n = 0;
    for (step = 0; step < 16; step++) n += map_explore(m, w, 640, 640, (uint32_t)step);
    CHECK(!n && !memcmp(keep, m->px, sizeof(keep)), "far away, the map keeps what it saw");
    n = 0;
    for (step = 0; step < 16; step++) n += map_explore(m, w, 60, 60, (uint32_t)step);   /* near its corner, none of it loaded */
    CHECK(!n && !memcmp(keep, m->px, sizeof(keep)), "ground not loaded leaves the map as it was");
    m = map_get(&ms, 2, 640, 640);
    CHECK(m && m->x0 == 576 && m->z0 == 576, "a map first used at 640, 640 covers 576 .. 703");
    for (step = 0; step < 16; step++) map_explore(m, w, 640, 640, (uint32_t)step);
    CHECK(map_seen(m) > 8000, "the second map fills in where it is");

    /* 4. saved with the world and read back; the numbers on disk are never handed out again */
    CHECK(map_flush(&ms) && !ms.m[0].dirty && !ms.m[1].dirty, "maps write");
    snprintf(path, sizeof(path), "%s/map_0.dat", dir);
    snprintf(path2, sizeof(path2), "%s/map_1.dat", dir);
    CHECK(file_exists(path) && file_exists(path2) && file_size(dir, "map_0.dat") == 16 + MAP_W * MAP_W + 4,
          "map_0.dat and map_1.dat, 16404 bytes each");
    CHECK(save_is_world_file("map_0.dat") && save_is_world_file("map_12.tmp") && !save_is_world_file("map.txt"),
          "map files belong to the world folder");
    CHECK(map_store_next(&ms, 0) == 2 && map_store_next(&ms, 2) == 2 && map_store_next(&ms, 1) == 2,
          "the next number skips maps already on disk");
    map_store_init(&ms2, dir);
    m = map_get(&ms2, 1, 9999, 9999);
    CHECK(m && m->x0 == -64 && m->z0 == -64 && !memcmp(m->px, keep, sizeof(keep)) && !m->dirty, "a map comes back from its file");
    {   /* a damaged map_N.dat falls back to map_N.tmp, then to a new blank map */
        FILE *f;
        uint8_t b;
        snprintf(path2, sizeof(path2), "%s/map_0.tmp", dir);
        ok = system("cp build/t_map083/map_0.dat build/t_map083/map_0.tmp") == 0;
        f = fopen(path, "r+b");
        if (f) { fseek(f, 5000, SEEK_SET); b = (uint8_t)fgetc(f); fseek(f, 5000, SEEK_SET); fputc(b ^ 0x40, f); fclose(f); }
        map_store_init(&ms2, dir);
        m = map_get(&ms2, 1, 9999, 9999);
        CHECK(ok && m && m->x0 == -64 && !memcmp(m->px, keep, sizeof(keep)), "a damaged map file falls back to its .tmp");
        remove(path2);
        map_store_init(&ms2, dir);
        m = map_get(&ms2, 1, 9999, 9999);
        CHECK(m && m->x0 == 9920 && !map_seen(m), "with no good copy it starts again blank where it is wanted");
    }

    /* 5. only MAP_CACHE maps in memory: the least recently used is written and dropped, and comes back */
    map_store_init(&ms2, dir2);
    m = map_get(&ms2, 1, 8, 8);
    for (step = 0; step < 16; step++) map_explore(m, w, 8, 8, (uint32_t)step);   /* no ground here now: stays blank */
    world_set_center(w, 0, 0);
    fill(w);
    for (step = 0; step < 16; step++) map_explore(m, w, 8, 8, (uint32_t)step);
    memcpy(keep, m->px, sizeof(keep));
    for (i = 2; i <= MAP_CACHE + 1; i++) CHECK(map_get(&ms2, (uint16_t)i, i * 1000, 0) != NULL, "another map");
    for (i = 0, n = 0; i < MAP_CACHE; i++) n += ms2.m[i].id == 1;
    snprintf(path, sizeof(path), "%s/map_0.dat", dir2);
    CHECK(!n && file_exists(path), "the oldest map left memory and was written");
    m = map_get(&ms2, 1, 0, 0);
    CHECK(m && !memcmp(m->px, keep, sizeof(keep)) && m->x0 == -64, "and comes back as it was");
    CHECK(map_get(&ms2, 0xFFFF, 0, 0) != NULL, "the highest number is a map too");
    map_store_init(&ms2, NULL);
    m = map_get(&ms2, 3, 0, 0);
    CHECK(m && map_flush(&ms2), "a store with no folder keeps maps in memory only");

    /* 6. the map count rides in the save; more than 64 chests, furnaces and signs, placed and saved */
    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(6) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);
    for (i = 0; i < 100; i++) {                     /* 100 chests out of reach, then one more placed by hand */
        s.ent[i].kind = (uint8_t)(i % 3 == 2 ? ENT_FURNACE : ENT_CHEST);
        s.ent[i].x = -5 + i % 25; s.ent[i].y = 104; s.ent[i].z = 20 + i / 25;
        world_set(w, s.ent[i].x, 104, s.ent[i].z, i % 3 == 2 ? B_FURNACE : B_CHEST);
    }
    s.who[0].inv.s[0].item = B_CHEST; s.who[0].inv.s[0].count = 1; in.sel = 0;
    ok = aim_at(w, &s, &in, 8, 100, 9);
    in.press = in.held = SIM_PLACE;
    ev = sim_step(w, &s, &in);
    in.press = in.held = 0;
    for (i = 0, n = 0; i < ENT_MAX; i++) n += s.ent[i].kind != ENT_NONE;
    CHECK(ok && (ev & SIM_EV_PLACED) && !(ev & SIM_EV_FULL) && n == 101 && sim_ent(&s, 8, 101, 9),
          "a 101st chest goes down (the cap was 64)");
    for (i = 0; i < ENT_MAX; i++) {                  /* the most there can be, every chest full */
        BlockEnt *e = &s.ent[i];
        if (i >= 101) { e->kind = ENT_CHEST; e->x = -6 + i % 30; e->y = (uint8_t)(110 + i / 900); e->z = -6 + (i / 30) % 30; }
        if (e->kind != ENT_CHEST) continue;
        for (k = 0; k < CHEST_N; k++) {
            e->s[k].item = (item_t)(I_STICK + (i + k) % (I_END - I_STICK));
            e->s[k].count = (uint8_t)(1 + (i + k) % 9);
            if (!item_info(e->s[k].item)) e->s[k].item = I_STICK;
        }
    }
    s.who[0].inv.s[4].item = I_MAP; s.who[0].inv.s[4].count = 1; s.who[0].inv.s[4].used = 6;
    s.map_next = 7;
    memset(&meta, 0, sizeof(meta));
    meta.seed = 4242; strcpy(meta.name, "Maps");
    mkdir(sdir, 0777); snap_put(&none, sdir);
    ok = save_create(&sv, sdir, &meta) && save_checkpoint(&sv, w, &s) && save_open(&sv, sdir);
    CHECK(ok && sv.sim.map_next == 7 && sv.sim.who[0].inv.s[4].used == 6 && sv.meta.data_version >= 13,
          "the map count and a map's number come back from the save (data version 13 or later)");
    for (i = 0, n = 0; i < ENT_MAX; i++) n += !memcmp(&sv.sim.ent[i], &s.ent[i], sizeof(BlockEnt));
    CHECK(n == ENT_MAX, "1024 block entities, full chests too, come back from the save");
    for (i = 0, n = 0; i < ENT_MAX; i++) n += s.ent[i].kind != ENT_NONE;
    s.who[0].inv.s[0].item = B_CHEST; s.who[0].inv.s[0].count = 1;
    ok = aim_at(w, &s, &in, 9, 100, 9);
    in.press = in.held = SIM_PLACE;
    ev = sim_step(w, &s, &in);
    in.press = in.held = 0;
    CHECK(n == ENT_MAX && ok && (ev & SIM_EV_FULL) && world_get(w, 9, 101, 9) == B_AIR, "past 1024 a chest is still refused");
    printf("  maps 0.8.3: %d of %d pixels seen within %d blocks; Sim %u bytes, %d maps in memory %u bytes\n",
           seen, MAP_W * MAP_W, MAP_REACH, (unsigned)sizeof(Sim), MAP_CACHE, (unsigned)sizeof(MapStore));
    free(w);
}

/* ---- 0.8.3: the look over everything from 0.3 to 0.8.2 ---- */
static int spawner_mobs(const Sim *s)
{
    int i, n = 0;
    for (i = 0; i < MOB_MAX; i++) if (s->mob[i].health && (s->mob[i].flags & MF_SPAWNER)) n++;
    return n;
}

static void test_audit083(void)
{
    static Sim s, t;
    World *w = new_world(2, 6000);
    SimIn in;
    Dungeon d;
    int i, k, found;
    uint32_t ev;

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(6) + 2048; s.who[0].pl.yaw = 32768; s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    in.yaw = 32768;
    step_n(w, &s, &in, 2);

    /* 1. digging with a helmet or a bow in hand wears neither; a shovel still wears */
    for (i = 0; i < 3; i++) {
        item_t hold = i == 0 ? I_IRON_HELMET : i == 1 ? I_BOW : I_WOOD_SHOVEL;
        memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
        s.who[0].inv.s[0].item = hold; s.who[0].inv.s[0].count = 1; in.sel = 0;
        world_set(w, 8, 101, 4, B_DIRT);
        CHECK(dig_out(w, &s, &in, 8, 101, 4), "the dirt is dug");
        CHECK(s.who[0].inv.s[0].item == hold && s.who[0].inv.s[0].used == (i == 2), "digging wears tools only, not held armor or a bow");
    }

    /* 2. hitting a pig with a helmet: a bare-hand hit, and the helmet does not wear */
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    s.who[0].inv.s[0].item = I_IRON_HELMET; s.who[0].inv.s[0].count = 1; in.sel = 0;
    for (found = 0, k = -16000; k <= 16000 && !found; k += 250) {
        t = s;
        put_mob(&t, 0, MOB_PIG, 50, FXI(8) + 2048, FXI(101), FXI(4) + 2048);
        in.pitch = (int16_t)k; in.press = SIM_BREAK;
        sim_step(w, &t, &in);
        in.press = 0;
        if (t.mob[0].health != 50) found = 1;
    }
    CHECK(found && t.mob[0].health == 45 && t.who[0].inv.s[0].used == 0, "a helmet hits like a bare hand and does not wear");

    /* 3. a bow that wears out says so */
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    s.who[0].inv.s[0].item = I_BOW; s.who[0].inv.s[0].count = 1; s.who[0].inv.s[0].used = (uint16_t)(item_info(I_BOW)->uses - 1);
    s.who[0].inv.s[1].item = I_ARROW; s.who[0].inv.s[1].count = 4; in.sel = 0;
    s.who[0].bow_wait = 0;
    in.pitch = 12000; in.press = in.held = SIM_PLACE;
    ev = sim_step(w, &s, &in);
    in.press = in.held = 0; in.pitch = 0;
    CHECK((ev & SIM_EV_SHOT) && (ev & SIM_EV_TOOL_BROKE) && s.who[0].inv.s[0].count && SLOT_WORN(&s.who[0].inv.s[0]), "1.6.4: the last shot wears the bow out, with the tool-broke event, and it stays");
    step_n(w, &s, &in, 20);
    in.pitch = 12000; in.press = in.held = SIM_PLACE;
    ev = sim_step(w, &s, &in);
    in.press = in.held = 0; in.pitch = 0;
    CHECK(!(ev & SIM_EV_SHOT) && inv_count(&s.who[0].inv, I_ARROW) == 3, "a worn-out bow shoots nothing");
    memset(&s.who[0].inv.s[0], 0, sizeof(s.who[0].inv.s[0]));
    step_n(w, &s, &in, 60);
    memset(s.arrow, 0, sizeof(s.arrow));
    memset(s.drop, 0, sizeof(s.drop));

    /* 4. back to life at a bed under a low roof: beside it, free to walk, not stuck in the roof */
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    put(w, &s, 12, 101, 8, "bed[facing=south,part=foot]");
    put(w, &s, 12, 101, 9, "bed[facing=south,part=head]");
    world_set(w, 12, 103, 8, B_STONE); world_set(w, 12, 103, 9, B_STONE);
    s.who[0].has_bed = 1; s.who[0].bed_x = 12; s.who[0].bed_y = 101; s.who[0].bed_z = 8;
    s.who[0].health = 0;
    ev = sim_step(w, &s, &in);
    step_n(w, &s, &in, 2);
    CHECK((ev & SIM_EV_DIED) && s.who[0].has_bed && s.who[0].pl.y == FXI(101) && fx_floor(s.who[0].pl.x) >= 11 && fx_floor(s.who[0].pl.x) <= 13
          && fx_floor(s.who[0].pl.z) >= 7 && fx_floor(s.who[0].pl.z) <= 10 && !(fx_floor(s.who[0].pl.x) == 12 && (fx_floor(s.who[0].pl.z) == 8 || fx_floor(s.who[0].pl.z) == 9)),
          "back to life standing beside the bed");
    {
        fx32 x0 = s.who[0].pl.x, z0 = s.who[0].pl.z;
        SimIn q = in;
        q.fwd = 1;
        for (k = 0; k < 4; k++) { q.yaw = (uint16_t)(k * 16384); step_n(w, &s, &q, 10); }
        CHECK(s.who[0].pl.x != x0 || s.who[0].pl.z != z0, "and can walk away");
    }
    /* walled in on every side: the bed is forgotten and it is the world's spawn */
    for (k = 7; k <= 10; k++) for (i = 11; i <= 13; i++) if (!(i == 12 && (k == 8 || k == 9))) world_set(w, i, 101, k, B_STONE);
    s.who[0].health = 0;
    step_n(w, &s, &in, 3);
    CHECK(!s.who[0].has_bed && fx_floor(s.who[0].pl.x) == s.spawn_x && fx_floor(s.who[0].pl.z) == s.spawn_z, "a walled-in bed sends the player to the world's spawn");
    for (k = 7; k <= 10; k++) for (i = 11; i <= 13; i++) { world_set(w, i, 101, k, B_AIR); world_set(w, i, 103, k, B_AIR); }
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(6) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    step_n(w, &s, &in, 2);

    /* 5. grass: dies under stone, spreads to lit dirt by it; thin snow and ice melt by a torch (the arena is a cave) */
    world_set(w, 4, 100, 4, B_GRASS); world_set(w, 4, 101, 4, B_STONE);
    for (k = 0; k < 8 && world_get(w, 4, 100, 4) == B_GRASS; k++) sim_grow(w, &s, 4, 100, 4, (uint32_t)k);
    CHECK(world_get(w, 4, 100, 4) == B_DIRT, "grass under stone dies to dirt");
    world_set(w, 4, 101, 4, B_AIR); world_set(w, 5, 100, 4, B_GRASS);
    for (k = 0; k < 4096; k++) sim_grow(w, &s, 5, 100, 4, (uint32_t)k * 2654435761u);
    CHECK(world_get(w, 4, 100, 4) == B_DIRT && world_get(w, 5, 100, 4) == B_GRASS, "no spreading in the dark, and grass under air lives");
    world_set(w, 5, 101, 5, B_TORCH);
    for (k = 0; k < 4096 && world_get(w, 4, 100, 4) == B_DIRT; k++) sim_grow(w, &s, 5, 100, 4, (uint32_t)k * 2654435761u);
    CHECK(world_get(w, 4, 100, 4) == B_GRASS, "lit grass spreads to the dirt next to it");
    world_set(w, 5, 101, 5, B_AIR); world_set(w, 4, 100, 4, B_STONE); world_set(w, 5, 100, 4, B_STONE);
    world_set(w, 2, 101, 2, B_SNOW_LAYER); world_set(w, 2, 101, 6, B_ICE);
    CHECK(!sim_grow(w, &s, 2, 101, 2, 0) && !sim_grow(w, &s, 2, 101, 6, 0), "snow and ice stay in the dark");
    world_set(w, 3, 101, 2, B_TORCH); world_set(w, 3, 101, 6, B_TORCH);
    CHECK(sim_grow(w, &s, 2, 101, 2, 0) && world_get(w, 2, 101, 2) == B_AIR, "a torch melts thin snow");
    CHECK(sim_grow(w, &s, 2, 101, 6, 0) && world_get(w, 2, 101, 6) == B_WATER, "and turns ice to water");
    for (k = 0; k < 2; k++) { world_set(w, 3, 101, 2 + 4 * k, B_AIR); world_set(w, 2, 101, 2 + 4 * k, B_AIR); }

    /* 6. a spawner makes monsters in the dark, and none with a torch beside it */
    for (found = 0, k = -2; k <= 2 && !found; k++) for (i = -2; i <= 2 && !found; i++)
        if (gen_dungeon(4242, 4, i, k, &d) && world_get(w, d.x, d.y, d.z) == B_SPAWNER) found = 1;
    CHECK(found, "a spawner near the start");
    if (found) {
        int lit;
        world_set_center(w, floor_shift(d.x, 4), floor_shift(d.z, 4));
        fill(w);
        for (lit = 0; lit < 2; lit++) {
            sim_init(&t, 1);                            /* creative, so nothing attacks */
            t.time = 1000;
            t.who[0].pl.x = FXI(d.x) + 2048; t.who[0].pl.z = FXI(d.z + 2) + 2048; t.who[0].pl.y = FXI(d.y); t.who[0].fall_top = t.who[0].pl.y;
            if (lit) world_set(w, d.x, d.y + 1, d.z, B_TORCH);
            memset(&in, 0, sizeof(in));
            for (k = 0; k < 2000 && !spawner_mobs(&t); k++) sim_step(w, &t, &in);
            CHECK(lit ? !spawner_mobs(&t) : spawner_mobs(&t) > 0, lit ? "a torch on the spawner stops it" : "a spawner in the dark makes monsters");
        }
        world_set(w, d.x, d.y + 1, d.z, B_AIR);
    }
    printf("  audit 0.8.3: spawner at %d,%d,%d\n", (int)d.x, (int)d.y, (int)d.z);
}

/* ---- 0.9: terrain 5 (ferns, big oaks), big oaks from saplings, the cookie ---- */
static int oak_run(const bid_t *col, int x, int z)     /* the longest run of oak logs up a column (x, z in 0..15) */
{
    int y, run = 0, best = 0;
    for (y = 0; y < WORLD_H; y++) {
        run = col[(y >> 4) * SEC_CELLS + CIDX(x, y & 15, z)] == B_LOG ? run + 1 : 0;
        if (run > best) best = run;
    }
    return best;
}

static void test_gen09(void)
{
    static bid_t col[WORLD_SECS_Y * SEC_CELLS], s4[SEC_CELLS];
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    long count[B_COUNT];
    uint32_t h = 0;
    int x, z, sy, i, big = 0, small = 0, same = 1, bad = 0, r, logs, leaves, y;

    /* terrains 2 to 4 come out as 0.8.3 made them (this hash is 0.8.3's) */
    for (z = -5; z <= 5; z++) for (x = -5; x <= 5; x++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
        gen_section(4242, 4, x * 3, sy, z * 3 - 1, s4);
        h = ov_crc32_blocks(h, s4);
    }
    /* 1.3: was 9C7DF586; the new blocks moved non-default state ids (the same blocks by name) */
    /* 1.4: was 078B6D87; the 98 building blocks moved non-default state ids again (gens 1 to 7 checked by name) */
    CHECK(h == 0x13D9BD5Fu,   /* 1.9.8: was 208B3C6F, ruby and tungsten moved state ids (same by name). 1.8.4: was 6BBE7D4C, the grave moved state ids (same by name). 1.8.2: was FDD4FF0A, the campfire moved state ids (same by name). 1.7.6: was 72173DD4 (1.7.4), state ids moved again (same by name). 1.7.4: was EAAABA44, the new plants moved state ids (same by name). 1.7.3: was D9F83B74, mycelium and packed ice moved state ids (same by name). 1.6.3: was AAFDA4D0, the shale ores and bone moved state ids (same by name). 1.5: was 5E356FC2, state ids moved (same by name). 1.4.1: was 40F7ADB1, state ids moved again (same by name) */ "terrain 4 is the same as in 0.8.3, less floating snow");   /* 0.9.7: was 890733C8; the huge
                                                                      * mushroom blocks moved every non-default state id up three (the same blocks, checked by name) */   /* 0.9.4: was 489616D1; only the thin
                                                                      * snow over cave openings went (every other cell checked the same) */   /* 0.9.3: was 0807C9A7; the locked chest moved every
                                                                      * non-default state id up one (the same blocks, checked by name) */

    /* terrain 5: the same rock, caves, ores and dungeons as 4 under the ground; ferns, dead bushes and big oaks on it */
    memset(count, 0, sizeof(count));
    for (z = -6; z <= 6; z++) for (x = -6; x <= 6; x++) {
        for (sy = 0; sy < WORLD_SECS_Y; sy++) {
            gen_section(1234, 5, x * 9, sy, z * 9, col + sy * SEC_CELLS);
            for (i = 0; i < SEC_CELLS; i++) count[state_base(col[sy * SEC_CELLS + i])]++;
            if (sy < 3) {
                gen_section(1234, 4, x * 9, sy, z * 9, s4);
                if (memcmp(s4, col + sy * SEC_CELLS, sizeof(s4))) same = 0;
            }
        }
        for (i = 0; i < 256; i++) {
            int run = oak_run(col, i & 15, i >> 4);
            big += run >= 6;                            /* small oaks have 3 to 5 logs, big ones 6 to 9 */
            small += run >= 3 && run <= 5;
        }
    }
    CHECK(same, "terrain 5 keeps terrain 4's ground below y 48");
    CHECK(count[B_FERN] > 0 && count[B_DEAD_BUSH] > 0 && count[B_TALL_GRASS] > 0, "terrain 5 has ferns, dead bushes and grass");
    CHECK(big > 0 && small > big * 4, "about 1 oak in 10 is big");
    for (z = -3; z <= 3; z++) for (x = -3; x <= 3; x++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
        gen_section(1234, 4, x * 9, sy, z * 9, s4);
        for (i = 0; i < SEC_CELLS; i++) if (s4[i] == B_FERN) bad++;
    }
    CHECK(!bad, "no ferns before terrain 5");
    printf("  gen 5: ferns %ld, dead bushes %ld, tall grass %ld, big oaks %d, small oaks %d, oak logs %ld\n",
           count[B_FERN], count[B_DEAD_BUSH], count[B_TALL_GRASS], big, small, count[B_LOG]);

    /* every big oak shape stays within its reach (so no seams between columns), and every leaf is within 4 of a log */
    for (bad = 0, r = 0; r < 4096; r++) {
        BigOak o;
        int c, dy, a, b, k, bx, by, bz;
        big_oak_shape((uint32_t)r * 2654435761u, &o);
        if (o.trunk < 6 || o.trunk > 9 || o.n < 4 || o.n > 5) bad++;
        for (c = 0; c < o.n; c++) for (dy = -1; dy <= 2; dy++) for (b = -2; b <= 2; b++) for (a = -2; a <= 2; a++) {
            int ax = o.c[c][0] + a, az = o.c[c][2] + b;
            if (!big_oak_leaf(a, dy, b)) continue;
            if (ax > BIG_OAK_REACH || -ax > BIG_OAK_REACH || az > BIG_OAK_REACH || -az > BIG_OAK_REACH) bad++;
            if ((a < 0 ? -a : a) + (b < 0 ? -b : b) + (dy < 0 ? -dy : dy) > 4) bad++;
        }
        for (c = 1; c < o.n; c++) {
            for (k = 1; big_oak_branch(&o, c, k, &bx, &by, &bz); k++) { }
            if (k < 2 || bx != o.c[c][0] || by != o.c[c][1] || bz != o.c[c][2] || by >= o.trunk) bad++;   /* ends in its cluster */
        }
    }
    CHECK(!bad, "big oak shapes reach no further than the generator looks");

    /* an oak sapling: 1 turn in 10 grows a big oak (turn 0 here), the rest the small one; the leaves stay */
    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    for (z = 8; z < 33; z++) for (x = -8; x < 17; x++) {
        world_set(w, x, 100, z, B_GRASS);
        for (y = 101; y < 116; y++) world_set(w, x, y, z, B_AIR);
    }
    world_set(w, 4, 101, 26, B_GLOWSTONE); world_set(w, 4, 101, 14, B_GLOWSTONE);
    fill(w);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(4) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(4) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);
    put(w, &s, 4, 101, 20, "oak_sapling[stage=1]");
    CHECK(sim_grow(w, &s, 4, 101, 20, 0), "a sapling grows");
    for (logs = 0, y = 101; y < 116; y++) logs += world_get(w, 4, y, 20) == B_LOG;
    for (leaves = 0, y = 101; y < 116; y++) for (z = 14; z <= 26; z++) for (x = -2; x <= 10; x++) {
        leaves += world_get(w, x, y, z) == B_LEAVES;
        if (world_get(w, x, y, z) == B_LOG && (x != 4 || z != 20)) bad++;   /* branches */
    }
    CHECK(logs >= 6 && bad > 0 && leaves > 60, "turn 0 grows a big oak, with branches");
    step_n(w, &s, &in, 200);
    for (i = 0, y = 101; y < 116; y++) for (z = 14; z <= 26; z++) for (x = -2; x <= 10; x++) i += world_get(w, x, y, z) == B_LEAVES;
    CHECK(i == leaves, "a big oak's leaves never wither");
    put(w, &s, 4, 101, 9, "oak_sapling[stage=1]");
    CHECK(sim_grow(w, &s, 4, 101, 9, 1024), "another sapling grows");
    for (i = 0, y = 101; y < 116; y++) i += world_get(w, 4, y, 9) == B_LOG;
    CHECK(i >= 3 && i <= 5, "other turns grow the small oak");
    printf("  big oak from a sapling: %d logs up, %d off the trunk, %d leaves; small oak %d logs\n", logs, bad, leaves, i);

    /* the fern: drawn near the eye on the DSi like the other plants, broken by hand like tall grass */
    CHECK(IS_NEAR_PLANT_TEX(T_FERN) && IS_NEAR_PLANT_TEX(T_TALL_GRASS) && !IS_NEAR_PLANT_TEX(T_FIRE), "ferns are near-only plants");
    CHECK((BLOCKS[B_FERN].flags & (BF_PLANT | BF_REPLACE)) == (BF_PLANT | BF_REPLACE) && BLOCKS[B_FERN].drop == B_AIR
          && BLOCKS[B_FERN].hard == BLOCKS[B_TALL_GRASS].hard, "a fern is like tall grass");

    /* the cookie: 2 wheat and cocoa beans on a table make 8; each fills 1, as Beta's heals half a heart */
    {
        Inventory inv;
        static uint16_t px16[256];
        r = recipe_for(I_COOKIE, 8);
        CHECK(r == RECIPE_N - 1 || r > 147, "the cookie recipe comes after 0.8.3's");
        memset(&inv, 0, sizeof(inv));
        slots_add(inv.s, INV_N, I_WHEAT, 2); slots_add(inv.s, INV_N, I_COCOA_BEANS, 1);
        CHECK(r >= 0 && RECIPES[r].table && can_craft(&inv, r), "wheat and cocoa beans make cookies");
        craft_take(&inv, r);
        CHECK(!inv_count(&inv, I_WHEAT) && !inv_count(&inv, I_COCOA_BEANS), "making them takes the wheat and the beans");
        CHECK(item_info(I_COOKIE)->stack == 8 && item_info(I_COOKIE)->food == 5, "cookies stack to 8 and fill 5");
        item_icon(I_COOKIE, px16);
        for (i = 0, x = 0; x < 256; x++) i += (px16[x] & 0x8000) != 0;
        CHECK(i >= 60, "the cookie has an icon");
        s.who[0].food = 50;
        memset(&s.who[0].inv.s[0], 0, sizeof(Slot));
        s.who[0].inv.s[0].item = I_COOKIE; s.who[0].inv.s[0].count = 2;
        in.sel = 0; in.op = OP_EAT;
        sim_step(w, &s, &in);
        in.op = 0;
        CHECK(s.who[0].food == 55 && s.who[0].inv.s[0].count == 1, "a cookie fills 5");
    }
}

/* 0.9: fire, TNT, the Nether bed and chain armor's recipe */
static int fire_at(World *w, int32_t x, int32_t y, int32_t z) { return state_base(world_get(w, x, y, z)) == B_FIRE; }
static int fires_near(World *w, int32_t x, int32_t y, int32_t z, int r)
{
    int32_t i, j, k;
    int n = 0;
    for (j = -r; j <= r; j++) for (k = -r; k <= r; k++) for (i = -r; i <= r; i++) n += fire_at(w, x + i, y + j, z + k);
    return n;
}
static int primed(const Sim *s, int *fuse)
{
    int i, n = 0;
    for (i = 0; i < FALL_MAX; i++) if (s->fall[i].id == B_TNT) { n++; if (fuse) *fuse = s->fall[i].fuse; }
    return n;
}
static uint32_t calm_step(World *w, Sim *s, SimIn *in)   /* a tick, with no monsters in the dark arena to get in the way */
{
    int i;
    uint32_t ev = sim_step(w, s, in);
    for (i = 0; i < MOB_MAX; i++)
        if (s->mob[i].health && s->mob[i].kind != MOB_PIG && s->mob[i].kind != MOB_COW) { memset(&s->mob[i], 0, sizeof(Mob)); s->mob_burn[i] = 0; }
    return ev;
}
static uint32_t calm_n(World *w, Sim *s, SimIn *in, int n)
{
    uint32_t ev = 0;
    while (n-- > 0) ev |= calm_step(w, s, in);
    return ev;
}
static uint32_t until_no_tnt(World *w, Sim *s, SimIn *in, int max, int *ticks)
{
    uint32_t ev = 0;
    int i;
    for (i = 0; i < max && primed(s, NULL); i++) ev |= calm_step(w, s, in);
    if (ticks) *ticks = i;
    return ev;
}

static void test_fire09(void)
{
    static Sim s, t;
    static Save sv;
    static Snap none;
    static uint8_t buf[SIM_PACK_BYTES];
    World *w = new_world(2, 6000);
    SimIn in;
    WorldMeta m;
    uint32_t ev;
    int i, k, n, r, fuse = 0, first = -1, most = 0, planks;
    uint16_t px[256];

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(2) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    calm_n(w, &s, &in, 2);

    /* 1. fire has 16 ages and gives light; the new textures are drawn; the recipes */
    k = state_from_name("fire[age=9]");
    CHECK(k > 0 && state_base((bid_t)k) == B_FIRE && BLOCKS[k].level == 9 && BLOCKS[k].emit == 15 && !BLOCKS[k].solid,
          "fire has ages 0..15 and gives light 15");
    {
        static const int T[4] = { T_FIRE, T_TNT_SIDE, T_TNT_TOP, T_TNT_BOTTOM };
        int magenta = 0, clear[4] = { 0 };
        for (k = 0; k < 4; k++) {
            tex_generate(T[k], px);
            for (i = 0; i < 256; i++) { magenta += px[i] == (uint16_t)(0x8000 | (31 << 10) | 31); clear[k] += !(px[i] & 0x8000); }
        }
        CHECK(!magenta && clear[0] > 30 && clear[0] < 200 && !clear[1] && !clear[2] && !clear[3], "fire and TNT are drawn");
    }
    CHECK(recipe_of(B_TNT) < 0 && !item_info(B_TNT)->stack, "1.9.8: TNT can't be made or taken");
    for (k = 0, n = 0; CREATIVE_ITEMS[k]; k++) n += CREATIVE_ITEMS[k] == B_FIRE || CREATIVE_ITEMS[k] == B_TNT;
    CHECK(!n, "neither fire nor TNT is in the creative list");

    /* 2. flint and steel lights fire on the floor; on stone it burns out, on netherrack it never does */
    s.who[0].inv.s[0].item = I_FLINT_STEEL; s.who[0].inv.s[0].count = 1; in.sel = 0;
    CHECK(aim_at(w, &s, &in, 8, 100, 5), "aim at the floor");
    ev = click(w, &s, &in);
    CHECK(fire_at(w, 8, 101, 5) && s.who[0].inv.s[0].used == 1 && (ev & SIM_EV_PLACED), "flint and steel lights fire and wears");
    world_set(w, 10, 100, 5, B_NETHERRACK);
    CHECK(fire_place(w, &s, 10, 101, 5, 0), "fire on netherrack");
    CHECK(!fire_place(w, &s, 12, 103, 5, 0), "no fire in the air with nothing beside it");
    for (i = 0; i < 3000; i++) { calm_step(w, &s, &in); if (first < 0 && !fire_at(w, 8, 101, 5)) first = i; }
    printf("  0.9 fire on stone went out after %d ticks\n", first);
    CHECK(first > 0 && fire_at(w, 10, 101, 5), "fire burns out on stone, and burns on netherrack");
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(2) + 2048;
    CHECK(dig_out(w, &s, &in, 10, 101, 5) && world_get(w, 10, 100, 5) == B_NETHERRACK, "punching fire puts it out");

    /* 3. fire spreads through planks, eats them, and goes out */
    for (i = 0; i < 25; i++) world_set(w, 2 + i % 5, 101, 14 + i / 5, B_PLANKS);
    world_set(w, 7, 101, 16, B_WOOL); world_set(w, 7, 102, 16, B_LOG);
    CHECK(fire_place(w, &s, 4, 102, 16, 0), "fire on planks");
    for (i = 0; i < 4000; i++) {
        if (i % 50 == 0) { n = fires_near(w, 4, 102, 16, 4); if (n > most) most = n; }
        calm_step(w, &s, &in);
    }
    for (i = 0, planks = 0; i < 25; i++) planks += world_get(w, 2 + i % 5, 101, 14 + i / 5) == B_PLANKS;
    printf("  0.9 fire on 25 planks: up to %d fires at once, %d planks left, wool %s, log %s\n", most, planks,
           world_get(w, 7, 101, 16) == B_WOOL ? "kept" : "burned", world_get(w, 7, 102, 16) == B_LOG ? "kept" : "burned");
    CHECK(most >= 3 && planks < 20, "fire spreads through planks and burns them");

    /* 4. the player in fire is hurt and set alight; burning goes on, and water puts it out */
    s.who[0].health = 100; s.who[0].burn = 0;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(2) + 2048; s.who[0].pl.vx = s.who[0].pl.vz = 0;
    CHECK(fire_place(w, &s, 8, 101, 2, 0), "fire where the player stands");
    calm_n(w, &s, &in, 30);
    CHECK(s.who[0].health < 100 && s.who[0].burn >= 270 && s.who[0].last_hurt == HURT_FIRE, "fire hurts the player and sets them alight");
    sim_set_block(w, &s, 8, 101, 2, B_AIR);
    k = s.who[0].health;
    calm_n(w, &s, &in, 61);
    CHECK(s.who[0].burn > 0 && s.who[0].burn < 270 && s.who[0].health < k, "burning goes on hurting after the fire");
    world_set(w, 8, 101, 2, B_WATER);
    calm_n(w, &s, &in, 2);
    world_set(w, 8, 101, 2, B_AIR);
    CHECK(s.who[0].burn == 0, "water puts the player out");
    s.who[0].health = 100;

    /* 5. creatures burn too, and a pig that burns to death leaves cooked pork */
    put_mob(&s, 0, MOB_PIG, 50, FXI(4) + 2048, FXI(101), FXI(4) + 2048);
    fire_place(w, &s, 4, 101, 4, 0);
    calm_n(w, &s, &in, 12);
    CHECK(s.mob_burn[0] >= 280 && (s.mob[0].flags & MF_BURNING) && s.mob[0].health < 50, "a pig in fire burns");
    sim_set_block(w, &s, 4, 101, 4, B_AIR);
    for (k = 0, n = 0; k < 6 && !n; k++) {
        put_mob(&s, 0, MOB_PIG, 5, FXI(4) + 2048, FXI(101), FXI(4) + 2048);
        s.mob_burn[0] = 25;
        calm_n(w, &s, &in, 8);
        n = drops_of(&s, I_COOKED_PORKCHOP);
        CHECK(!s.mob[0].health && !s.mob_burn[0] && !drops_of(&s, I_PORKCHOP), "a burning pig dies in the flames");
    }
    CHECK(n > 0, "and leaves cooked pork");

    /* 6. lava lights the air beside planks near it */
    world_set(w, 16, 101, 4, B_LAVA); world_set(w, 17, 102, 4, B_PLANKS);
    for (r = 0, n = 0; r < 400 && !n; r++) { fire_lava_tick(w, &s, 16, 101, 4, (uint32_t)r * 2654435761u >> 8); n = fires_near(w, 16, 103, 4, 2); }
    CHECK(n > 0, "lava sets fire beside planks");
    world_set(w, 16, 101, 4, B_AIR);

    /* 7. fire in an obsidian frame lights the portal */
    for (i = 0; i < 4; i++) { world_set(w, i, 101, 20, B_OBSIDIAN); world_set(w, i, 105, 20, B_OBSIDIAN); }
    for (i = 102; i < 105; i++) { world_set(w, 0, i, 20, B_OBSIDIAN); world_set(w, 3, i, 20, B_OBSIDIAN); }
    CHECK(fire_place(w, &s, 1, 102, 20, 0) && state_base(world_get(w, 2, 104, 20)) == B_PORTAL, "fire in a frame lights the portal");

    /* 8. burning and primed TNT survive a replay's packing and a save */
    put_mob(&s, 3, MOB_COW, 50, FXI(1) + 2048, FXI(101), FXI(-4) + 2048);
    s.who[0].burn = 123; s.mob_burn[3] = 77;
    CHECK(tnt_prime(w, &s, 20, 101, -5, 42), "TNT primed");
    sim_pack(&s, buf);
    sim_unpack(&t, buf);
    CHECK(t.who[0].burn == 123 && t.mob_burn[3] == 77 && primed(&t, &fuse) == 1 && fuse == 42 && sim_digest(&t) == sim_digest(&s),
          "burning and fuses are packed");
    memset(&m, 0, sizeof(m));
    m.seed = 4242; strcpy(m.name, "Fire");
    mkdir(TS_DIR "_fire", 0777); snap_put(&none, TS_DIR "_fire");
    CHECK(save_create(&sv, TS_DIR "_fire", &m) && save_checkpoint(&sv, w, &s) && save_open(&sv, TS_DIR "_fire"), "save");
    for (i = 0, k = -1; i < MOB_MAX; i++) if (sv.sim.mob[i].kind == MOB_COW && sv.sim.mob[i].health) k = i;
    CHECK(sv.sim.who[0].burn == 123 && k >= 0 && sv.sim.mob_burn[k] == 77 && primed(&sv.sim, &fuse) == 1 && fuse == 42,
          "burning and fuses come back from the save");
    s.who[0].burn = 0; s.mob_burn[3] = 0; s.mob[3].health = 0;
    memset(s.fall, 0, sizeof(s.fall));

    /* 9. TNT hit with flint and steel is lit, hops, and goes off 4 seconds later */
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(2) + 2048;
    world_set(w, 11, 101, 2, B_TNT);
    CHECK(dig_out(w, &s, &in, 11, 101, 2) && primed(&s, &fuse) == 1 && fuse >= 75 && !drops_of(&s, B_TNT), "flint and steel lights TNT");
    s.who[0].pl.x = FXI(1) + 2048; s.who[0].pl.z = FXI(1) + 2048; s.who[0].health = 100;   /* out of reach of the blasts, in the same 3 x 3 columns */
    ev = until_no_tnt(w, &s, &in, 120, &k);
    CHECK((ev & SIM_EV_BOOM) && k > 70 && k <= 80 && world_get(w, 11, 100, 2) == B_AIR, "primed TNT goes off after 4 seconds, leaving a hole");
    CHECK(s.who[0].health == 100, "the player 10 blocks away is not hurt");

    /* 10. redstone power lights TNT; its blast lights TNT near it with a shorter fuse */
    put(w, &s, 16, 101, 13, "redstone_torch[facing=up,lit=true]");
    sim_set_block(w, &s, 18, 101, 15, B_TNT);
    sim_set_block(w, &s, 16, 101, 14, B_TNT);
    calm_n(w, &s, &in, 3);
    CHECK(world_get(w, 16, 101, 14) == B_AIR && primed(&s, NULL) == 1, "a lit redstone torch lights TNT beside it");
    for (i = 0; i < 100 && world_get(w, 18, 101, 15) == B_TNT; i++) calm_step(w, &s, &in);
    CHECK(world_get(w, 18, 101, 15) == B_AIR && primed(&s, &fuse) == 1 && fuse >= 8 && fuse <= 29, "a blast lights TNT near it, on a short fuse");
    until_no_tnt(w, &s, &in, 40, NULL);

    /* 11. fire lights TNT */
    sim_set_block(w, &s, 12, 101, 19, B_TNT);
    fire_place(w, &s, 13, 101, 19, 0);
    for (i = 0; i < 3000 && world_get(w, 12, 101, 19) == B_TNT; i++) calm_step(w, &s, &in);
    CHECK(world_get(w, 12, 101, 19) != B_TNT && primed(&s, NULL) == 1, "fire lights TNT");
    printf("  0.9 fire lit TNT after %d ticks\n", i);
    until_no_tnt(w, &s, &in, 100, NULL);
    CHECK(s.who[0].health == 100, "the player far from all three blasts is not hurt");

    /* 12. (a bed used in the Nether blew up until 1.9.8: see test_bars198) */
    printf("fire and TNT ok\n");
}

/* 0.9: weather. Spells timed by the seed, sky dimming, rain and snow per block, snow and ice building up, lightning
 * (fire, hurting), sleeping through a thunderstorm, no sun burning in the rain, packing */
static uint64_t biome_seed(int want)                            /* a seed whose block (8, 8) lies in that biome */
{
    uint64_t seed;
    for (seed = 1; seed < 5000; seed++) if (gen_biome(seed, 8, 8) == want && gen_biome(seed, 0, 0) == want) return seed;
    return 0;
}

static void test_weather09(void)
{
    static Sim s, t, u;
    static uint8_t buf[SIM_PACK_BYTES];
    static Save sv;
    World *w = new_world(2, 6000);
    SimIn in;
    uint64_t rain_seed = biome_seed(BIOME_PLAINS), snow_seed = biome_seed(BIOME_SNOWY);
    uint32_t first = 0, first_end = 0, ended = 0, ev, rng;
    int i, k, n, snow, ice, burnt[2];
    WorldMeta m;

    CHECK(rain_seed && snow_seed, "seeds with plains and snow at the arena");
    world_reset(w, rain_seed, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(2) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    s.area_cx = 0; s.area_cz = 0;
    memset(&in, 0, sizeof(in));

    /* 1. the spells: the first clear spell ends 12,000 to 180,000 ticks in, as the seed says; rain lasts 12,000 to
     * 24,000; nothing is kept (or hashed) before then, and the run's random numbers are never used */
    t = s;
    rng = t.rng;
    for (k = 0, t.time = 0; t.time < 400000 && !ended; t.time++) {
        weather_tick(w, &t);
        k |= (!t.rain_end && t.raining) || (!t.thunder_end && t.thundering);
        if (t.raining && !first) { first = t.time; first_end = t.rain_end; }
        if (first && !t.raining && !ended) ended = t.time;
        if (t.bolt) { t.bolt = 0; memset(t.mob, 0, sizeof(t.mob)); }
    }
    CHECK(!k, "no state while the first spell lasts");
    CHECK(first >= 12000 && first < 180000, "the first rain starts half a day to 7.5 days in");
    CHECK(ended - first >= 12000 && ended - first <= 24000, "rain lasts half a day to a day");
    CHECK(t.rng == rng, "weather never uses the run's random numbers");
    u = s;
    for (u.time = 0; u.time <= first; u.time++) weather_tick(w, &u);
    CHECK(u.raining && u.rain_end == first_end && first_end == ended, "the same seed rains at the same time, for as long");
    u = s;
    u.time = first - 1;                                          /* a world loaded just before then sees the same rain */
    weather_tick(w, &u); u.time++; weather_tick(w, &u);
    CHECK(u.raining, "the first rain comes at its time, whenever the world was loaded");
    u = s;
    u.time = first + 5;                                          /* loaded after it: that stretch stays clear */
    weather_tick(w, &u);
    CHECK(!u.raining && !u.rain_end, "a world loaded past its first rain waits for the next stretch");

    /* 2. the sky: 3 levels darker in rain by day, 5 in a thunderstorm; a bed works in a thunderstorm */
    u = s;
    u.time = 1000;
    CHECK(sim_sky_dark(&u) == 0 && !sim_bed_time(&u), "clear day");
    u.raining = 1;
    CHECK(sim_sky_dark(&u) == 3 && !sim_bed_time(&u), "rain dims the day by 3");
    u.thundering = 1;
    CHECK(sim_sky_dark(&u) == 5 && sim_bed_time(&u), "a thunderstorm dims it by 5, and the bed works");
    u.raining = 0;
    CHECK(sim_sky_dark(&u) == 0, "thunder without rain changes nothing");
    u.raining = 1; u.time = 15000;
    CHECK(sim_sky_dark(&u) == 11, "night stays night");

    /* 3. where rain falls: open sky only, never in the Nether, snow in snowy lands */
    u = s;
    weather_set(w, &u, 1, 0);
    CHECK(sim_rain_at(w, &u, 8, 101, 8) == 1, "rain on the open arena");
    world_set(w, 8, 104, 8, B_GLASS);
    CHECK(sim_rain_at(w, &u, 8, 101, 8) == 0 && sim_rain_at(w, &u, 8, 104, 8) == 1, "a roof keeps it off");
    world_set(w, 8, 104, 8, B_AIR);
    CHECK(sim_rain_at(w, &u, NETHER_X0 + 5, 101, 8) == 0, "no rain in the Nether");
    u.raining = 0;
    CHECK(sim_rain_at(w, &u, 8, 101, 8) == 0, "no rain when it is clear");

    /* 4. lightning: a thunderstorm strikes now and then, lights the struck block's top and hurts what is near */
    u = s;
    weather_set(w, &u, 1, 1);
    for (i = 0, n = 0; i < 30000 && !n; i++) {
        if (!u.raining || !u.thundering) weather_set(w, &u, 1, 1);
        weather_tick(w, &u);
        u.time++;
        if (u.bolt) n = i + 1;
    }
    CHECK(n && n < 30000, "a thunderstorm strikes");
    CHECK(u.bolt && sim_in_area(&u, u.bolt_x, u.bolt_z, 0) && sim_rain_at(w, &u, u.bolt_x, u.bolt_y - 1, u.bolt_z) == 1,
          "the strike is near the player, where it rains");
    CHECK(world_get(w, u.bolt_x, u.bolt_y, u.bolt_z) == B_FIRE || BLOCKS[world_get(w, u.bolt_x, u.bolt_y - 1, u.bolt_z)].liquid,
          "the struck block's top catches fire");
    k = u.bolt;
    weather_tick(w, &u);
    CHECK(u.bolt == k - 1, "the flash fades");
    u = s;
    u.who[0].health = 100;
    put_mob(&u, 1, MOB_PIG, 50, FXI(7), FXI(101), FXI(9));
    u.mob[1].extra = MX_SADDLE;
    put_mob(&u, 2, MOB_ZOMBIE, 100, FXI(10), FXI(101), FXI(10));
    put_mob(&u, 3, MOB_COW, 50, FXI(20), FXI(101), FXI(20));
    u.who[0].pl.x = FXI(8); u.who[0].pl.z = FXI(10);
    ev = mob_lightning(&u, FXI(8) + 2048, FXI(101), FXI(8) + 2048);
    CHECK((ev & SIM_EV_HURT) && u.who[0].health == 75 && u.who[0].last_hurt == HURT_LIGHTNING, "the player takes 25");
    CHECK(strcmp(sim_death_text(HURT_LIGHTNING), "You died") != 0, "lightning has its death message");
    CHECK(u.mob[1].kind == MOB_PIG && u.mob[1].health == 25 && (u.mob[1].flags & MF_BURNING) && (u.mob[1].extra & MX_SADDLE), "1.9.8: a pig is hurt and burns, and stays a pig");
    CHECK(u.mob[2].health == 75 && (u.mob[2].flags & MF_BURNING), "a zombie is hurt and burns");
    CHECK(u.mob[3].health == 50, "nothing far away is hurt");

    /* 5. (a charged creeper's bigger blast: gone with the Creeper in 1.8.3) */
    arena(w, 0);

    /* 6. no burning in the sun while it rains; a zombie in a dry clear day still burns */
    for (k = 0; k < 2; k++) {
        u = s;
        u.time = 1000;
        if (k) weather_set(w, &u, 1, 0);
        put_mob(&u, 0, MOB_ZOMBIE, 100, FXI(8) + 2048, FXI(101), FXI(18) + 2048);
        u.mob[0].age = 19;
        step_n(w, &u, &in, 2);
        burnt[k] = (u.mob[0].flags & MF_BURNING) != 0;
    }
    CHECK(burnt[0] && !burnt[1], "the sun burns a zombie, but not in the rain");

    /* 7. a bed by day in a thunderstorm: sleep, and the storm is over */
    u = s;
    u.time = 3000;
    weather_set(w, &u, 1, 1);
    world_set(w, 8, 101, 6, (bid_t)state_with(B_BED, "facing=south,part=foot"));
    world_set(w, 8, 101, 7, (bid_t)state_with(B_BED, "facing=south,part=head"));
    home_sleep(w, &u, &u.who[0], 8, 101, 6);                       /* 1.8.2: the first use sets the spawn, the next sleeps */
    home_sleep(w, &u, &u.who[0], 8, 101, 6);
    u.who[0].ambush = 0;
    step_n(w, &u, &in, SLEEP_TICKS + 2);
    CHECK(u.who[0].sleeping == 0 && u.time / DAY_TICKS == 1 && u.time % DAY_TICKS < SLEEP_TICKS && !u.raining && !u.thundering && (int32_t)(u.rain_end - u.time) >= 12000,
          "sleeping through a thunderstorm ends it");
    u = s;
    u.time = 3000;
    weather_set(w, &u, 1, 0);
    home_sleep(w, &u, &u.who[0], 8, 101, 6);
    CHECK(home_sleep(w, &u, &u.who[0], 8, 101, 6) == SIM_EV_NO_SLEEP, "plain rain by day is no time to sleep");
    world_set(w, 8, 101, 6, B_AIR); world_set(w, 8, 101, 7, B_AIR);

    /* 8. packing and saving keep the weather */
    u = s;
    weather_set(w, &u, 1, 1);
    u.bolt = 7; u.bolt_x = -3; u.bolt_y = 77; u.bolt_z = 12;
    sim_pack(&u, buf);
    sim_unpack(&t, buf);
    CHECK(t.raining && t.thundering && t.rain_end == u.rain_end && t.thunder_end == u.thunder_end && t.bolt == 7
          && t.bolt_x == -3 && t.bolt_y == 77 && t.bolt_z == 12 && sim_digest(&t) == sim_digest(&u), "the weather is in the packed state");
    t.raining = 0;
    CHECK(sim_digest(&t) != sim_digest(&u), "the weather is in the digest once it has changed");
    memset(&m, 0, sizeof(m));
    m.seed = rain_seed;
    strcpy(m.name, "Rain");
    mkdir("build/t_weather", 0777);
    {
        DIR *d = opendir("build/t_weather");
        struct dirent *e;
        char p[300];
        while (d && (e = readdir(d)) != NULL)
            if (e->d_name[0] != '.') { snprintf(p, sizeof(p), "build/t_weather/%s", e->d_name); remove(p); }
        if (d) closedir(d);
    }
    CHECK(save_create(&sv, "build/t_weather", &m) && save_checkpoint(&sv, NULL, &u), "a rainy world saves");
    CHECK(save_open(&sv, "build/t_weather") && sv.sim.raining && sv.sim.thundering && sv.sim.rain_end == u.rain_end
          && sv.sim.thunder_end == u.thunder_end, "the weather comes back with the world");

    /* 9. snow: in snowy lands it builds thin snow on the ground and freezes still water, a little at a time */
    world_reset(w, snow_seed, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    world_set(w, 0, 100, 0, B_WATER);
    u = s;
    u.time = 1000;
    weather_set(w, &u, 1, 0);
    CHECK(sim_rain_at(w, &u, 0, 101, 0) == 2, "snow falls in snowy lands");
    for (k = 0; k < 2; k++) {
        for (i = 0; i < (k ? 6000 : 200); i++) {
            if (!u.raining) weather_set(w, &u, 1, 0);
            weather_tick(w, &u);
            u.time++;
        }
        for (snow = ice = 0, n = -6; n < 24; n++) for (i = -6; i < 24; i++) {
            snow += world_get(w, i, 101, n) == B_SNOW_LAYER;
            ice += world_get(w, i, 100, n) == B_ICE;
        }
        burnt[k] = snow;
    }
    CHECK(burnt[0] > 0 && burnt[0] < 60 && burnt[1] > burnt[0] * 4, "thin snow builds up on the arena, a little at a time");
    CHECK(ice == 1 || world_get(w, 0, 101, 0) != B_SNOW_LAYER, "still water freezes rather than taking snow");
}

/* 0.9: rails join as they are laid, powered and detector rails, minecarts on rails (curves, slopes, brakes, boosts,
 * rail ends), riding, storage and powered carts, boats on water, and how a slope is drawn */
static void test_ride09(void)
{
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    World *w = new_world(2, 6000);
    SimIn in;
    RayHit r;
    Mob *m;
    int i, x, z, k, found, ci, curve_x = 0, slope_x = 0, boost_v = 0, off_end = 0, boat_y = 0, boat_dx = 0;
    uint32_t ev;

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);

    /* the states, textures and recipes */
    CHECK(BLOCKS[st("rail[shape=ascending_east]")].shape == SHAPE_RAIL_UP && BLOCKS[st("rail[shape=north_west]")].tex[2] == T_RAIL_CORNER
          && BLOCKS[st("powered_rail[shape=east_west,powered=true]")].tex[2] == T_POWERED_RAIL_ON
          && BLOCKS[st("detector_rail[shape=ascending_south,powered=true]")].level == 5, "rail states: 10 plain shapes, 6 powered and detector ones");
    CHECK(recipe_of(B_RAIL) >= 0 && RECIPES[recipe_of(B_RAIL)].nout == 16 && recipe_of(B_POWERED_RAIL) >= 0 && recipe_of(B_DETECTOR_RAIL) >= 0
          && recipe_of(I_MINECART) >= 0 && recipe_of(I_STORAGE_MINECART) >= 0 && recipe_of(I_POWERED_MINECART) >= 0
          && recipe_of(I_BOAT) >= 0 && RECIPES[recipe_of(I_BOAT)].n[0] == 5, "rail, cart and boat recipes");

    /* laid rails join: a corner, and a slope up onto a block */
#define LAY(it, X, Y, Z) do { memset(&r, 0, sizeof(r)); r.hit = 1; r.x = (X); r.y = (Y) - 1; r.z = (Z); r.px = (X); r.py = (Y); r.pz = (Z); \
        s.who[0].inv.s[0].item = (it); s.who[0].inv.s[0].count = 10; s.who[0].inv.sel = 0; in.press = SIM_PLACE; ev = 0; ride_place(w, &s, &s.who[0], &in, &r, &ev); in.press = 0; } while (0)
    LAY(B_RAIL, 0, 101, 0); LAY(B_RAIL, 1, 101, 0); LAY(B_RAIL, 0, 101, 1);
    CHECK(has_prop(w, 0, 101, 0, "south_east") && has_prop(w, 1, 101, 0, "east_west") && has_prop(w, 0, 101, 1, "north_south"), "rails join into a corner");
    world_set(w, 4, 101, 0, B_STONE);
    LAY(B_RAIL, 4, 102, 0); LAY(B_RAIL, 3, 101, 0);
    CHECK(has_prop(w, 3, 101, 0, "ascending_east") && has_prop(w, 4, 102, 0, "east_west"), "a rail climbs onto a block");
    sim_set_block(w, &s, 4, 101, 0, B_AIR);
    step_n(w, &s, &in, 4);
    CHECK(world_get(w, 4, 102, 0) == B_AIR && world_get(w, 3, 101, 0) == B_AIR && drops_of(&s, B_RAIL) == 2, "rails with nothing to lie or lean on pop off");

    /* a powered rail passes power along 8 more */
    put(w, &s, -1, 101, 3, "lever[facing=up,powered=false]");
    for (x = 0; x < 10; x++) put(w, &s, x, 101, 3, "powered_rail[shape=east_west,powered=false]");
    rs_use(w, &s, -1, 101, 3);
    step_n(w, &s, &in, 20);
    for (x = 0, k = 0; x < 10; x++) k += rs_on(world_get(w, x, 101, 3)) << x;
    CHECK(k == 0x1FF, "a lever powers 9 powered rails in a row, not the 10th");
    rs_use(w, &s, -1, 101, 3);
    step_n(w, &s, &in, 20);
    for (x = 0, k = 0; x < 10; x++) k += rs_on(world_get(w, x, 101, 3));
    CHECK(k == 0, "and they all go off with it");

    /* a cart on a straight run: an unpowered powered rail stops it, a powered one sends it off the end */
    for (x = 0; x < 15; x++) put(w, &s, x, 101, 6, x == 10 ? "powered_rail[shape=east_west,powered=false]" : "rail[shape=east_west]");
    m = mob_add(&s, MOB_MINECART, 8, 101, 6);
    ci = (int)(m - s.mob);
    m->b.vx = 600;
    step_n(w, &s, &in, 40);
    CHECK(fx_floor(m->b.x) == 10 && m->b.vx == 0 && m->b.z == FXI(6) + 2048 && m->b.y == FXI(101), "an unpowered powered rail stops the cart");
    put(w, &s, 10, 101, 7, "lever[facing=up,powered=false]");
    rs_use(w, &s, 10, 101, 7);
    step_n(w, &s, &in, 4);
    m->b.vx = 100;
    for (k = 0; k < 60; k++) {
        sim_step(w, &s, &in);
        if (m->b.vx > boost_v) boost_v = m->b.vx;
        if (fx_floor(m->b.x) >= 15) off_end = 1;
    }
    CHECK(boost_v > 300 && off_end, "a powered rail speeds it up, and it rolls off the end of the rails");
    mob_remove(&s, m);

    /* a curve turns it, and a slope rolls it down */
    for (z = 0; z < 7; z++) LAY(B_RAIL, 18, 101, z);
    for (x = 19; x < 23; x++) LAY(B_RAIL, x, 101, 6);
    CHECK(has_prop(w, 18, 101, 6, "north_east"), "the corner turns east");
    m = mob_add(&s, MOB_MINECART, 18, 101, 1);
    m->b.vz = 1200;
    step_n(w, &s, &in, 60);
    curve_x = m->b.x;
    CHECK(fx_floor(m->b.z) == 6 && curve_x > FXI(19) && m->b.z == FXI(6) + 2048, "the cart follows the curve");
    mob_remove(&s, m);
    world_set(w, -1, 101, 9, B_STONE);
    LAY(B_RAIL, -1, 102, 9); LAY(B_RAIL, -2, 101, 9); LAY(B_RAIL, -3, 101, 9); LAY(B_RAIL, -4, 101, 9);
    m = mob_add(&s, MOB_MINECART, -2, 101, 9);
    step_n(w, &s, &in, 40);
    slope_x = m->b.x;
    CHECK(has_prop(w, -2, 101, 9, "ascending_east") && slope_x < FXI(-2) && m->b.y == FXI(101), "a cart on a slope rolls down");
    mob_remove(&s, m);

    /* a detector rail gives power while a cart is on it */
    put(w, &s, 16, 101, 8, "detector_rail[shape=east_west,powered=false]");
    put(w, &s, 17, 101, 8, "rail[shape=east_west]");
    put(w, &s, 16, 101, 9, "redstone_wire[power=0]");
    m = mob_add(&s, MOB_MINECART, 16, 101, 8);
    step_n(w, &s, &in, 4);
    CHECK(rs_on(world_get(w, 16, 101, 8)) && BLOCKS[world_get(w, 16, 101, 9)].level > 0, "a cart on a detector rail powers it, and the wire beside it");
    m->b.x = FXI(17) + 2048;
    step_n(w, &s, &in, 25);
    CHECK(!rs_on(world_get(w, 16, 101, 8)) && BLOCKS[world_get(w, 16, 101, 9)].level == 0, "and it lets go once the cart has gone");
    mob_remove(&s, m);

    /* riding: the use button gets in, sneaking gets out; the seat sits low in the cart */
    m = mob_add(&s, MOB_MINECART, 5, 101, 6);
    ci = (int)(m - s.mob);
    s.who[0].pl.x = FXI(3) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(6) + 2048;
    for (found = 0, k = -15000; k <= 15000 && !found; k += 250) {
        s.who[0].pl.yaw = 16384; s.who[0].pl.pitch = (int16_t)k;
        if (mob_aimed(w, &s, &s.who[0]) == m) { found = 1; in.yaw = 16384; in.pitch = (int16_t)k; }
    }
    click(w, &s, &in);
    CHECK(found && s.who[0].riding == ci + 1 && s.who[0].pl.y == m->b.y + 410, "use gets into a minecart");
    in.down = 1;
    sim_step(w, &s, &in);
    in.down = 0;
    CHECK(!s.who[0].riding, "sneaking gets out");
    mob_remove(&s, m);

    /* a storage cart keeps 27 slots, saved with the world; broken it gives back the cart, the chest and its load */
    s.who[0].pl.x = FXI(3) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(6) + 2048;
    s.who[0].inv.s[0].item = I_STORAGE_MINECART; s.who[0].inv.s[0].count = 1; s.who[0].inv.sel = 0;
    CHECK(aim_at(w, &s, &in, 5, 101, 6), "aim at the rail");
    click(w, &s, &in);
    for (i = 0, m = NULL; i < MOB_MAX; i++) if (s.mob[i].health && s.mob[i].kind == MOB_MINECART) m = &s.mob[i];
    CHECK(m && CART_KIND(m) == CART_STORAGE && !s.who[0].inv.s[0].count, "a storage cart goes on the rail");
    if (m) {
        for (found = 0, k = -15000; k <= 15000 && !found; k += 250) {
            s.who[0].pl.yaw = 16384; s.who[0].pl.pitch = (int16_t)k;
            if (mob_aimed(w, &s, &s.who[0]) == m) { found = 1; in.yaw = 16384; in.pitch = (int16_t)k; }
        }
        ev = click(w, &s, &in);
        CHECK((ev & SIM_EV_OPEN_CHEST) && s.who[0].open == OPEN_CHEST && sim_slot(&s, &s.who[0], SLOT_C + 26) != NULL, "using it opens its 27 slots");
        if (sim_slot(&s, &s.who[0], SLOT_C + 3)) { sim_slot(&s, &s.who[0], SLOT_C + 3)->item = I_DIAMOND; sim_slot(&s, &s.who[0], SLOT_C + 3)->count = 3; }
        sim_pack(&s, buf);
        memset(&t, 0, sizeof(t));
        sim_unpack(&t, buf);
        CHECK(sim_digest(&t) == sim_digest(&s) && sim_slot(&t, &t.who[0], SLOT_C + 3) && sim_slot(&t, &t.who[0], SLOT_C + 3)->count == 3, "the cart and its load pack and unpack");
        in.press = 0;
        for (k = 0; k < 30 && m->health; k++) {
            in.press = SIM_BREAK; sim_step(w, &s, &in); in.press = 0; sim_step(w, &s, &in);
        }
        CHECK(!m->health && s.who[0].open == OPEN_NONE && drops_of(&s, I_MINECART) == 1 && drops_of(&s, B_CHEST) == 1 && drops_of(&s, I_DIAMOND) == 3 && k >= 5,
              "five punches break it into the cart, the chest and what it held");
    }

    /* a powered cart burns coal and pushes away from the player */
    s.who[0].inv.s[0].item = I_POWERED_MINECART; s.who[0].inv.s[0].count = 1;
    click(w, &s, &in);
    for (i = 0, m = NULL; i < MOB_MAX; i++) if (s.mob[i].health && s.mob[i].kind == MOB_MINECART) m = &s.mob[i];
    CHECK(m && CART_KIND(m) == CART_POWERED, "a powered cart goes on the rail");
    if (m) {
        fx32 x0 = m->b.x;
        s.who[0].inv.s[0].item = I_COAL; s.who[0].inv.s[0].count = 2;
        click(w, &s, &in);
        CHECK(m->timer > 0 && s.who[0].inv.s[0].count == 1, "coal goes in");
        step_n(w, &s, &in, 40);
        CHECK(m->b.x > x0 + FXI(1) && m->timer > 0, "and it drives itself along");
        mob_remove(&s, m);
    }

    /* a boat sits on water, is paddled the way the rider looks, and stops at a bank */
    for (z = 14; z < 23; z++) for (x = 16; x < 23; x++) { world_set(w, x, 99, z, B_STONE); world_set(w, x, 100, z, B_WATER); }
    while (world_stream(w, 1)) { }
    s.who[0].pl.x = FXI(19) + 2048; s.who[0].pl.y = FXI(102); s.who[0].pl.z = FXI(16) + 2048;
    m = mob_add(&s, MOB_BOAT, 19, 101, 18);
    ci = (int)(m - s.mob);
    step_n(w, &s, &in, 80);
    boat_y = m->b.y;
    CHECK(boat_y > FXI(100) + 2048 && boat_y < FXI(101), "a boat sits on the water");
    s.who[0].riding = (uint8_t)(ci + 1);
    in.fwd = 1; in.yaw = 16384; in.pitch = 0;
    step_n(w, &s, &in, 20);
    in.fwd = 0;
    boat_dx = m->b.x - (FXI(19) + 2048);
    CHECK(boat_dx > 2048 && s.who[0].pl.y == m->b.y + 205, "paddling moves it the way the rider looks");
    for (k = 0; k < 12; k++) { m->b.vx = k & 1 ? -3000 : 3000; m->b.vz = k & 2 ? -2000 : 1500; step_n(w, &s, &in, 20); }
    CHECK(m->health == MOBS_VEHICLE_HEALTH && s.who[0].riding == ci + 1 && !count_item(&s, B_PLANKS) && !count_item(&s, I_STICK),
          "1.9.8: however hard it runs into the banks it stops, whole, with you in it");
    s.who[0].riding = 0;
    mob_remove(&s, m);
    m = mob_add(&s, MOB_BOAT, 17, 101, 18);
    step_n(w, &s, &in, 20);
    s.who[0].pl.x = FXI(15) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(18) + 2048;
    for (found = 0, k = -15000; k <= 15000 && !found; k += 250) {
        s.who[0].pl.yaw = 16384; s.who[0].pl.pitch = (int16_t)k;
        if (mob_aimed(w, &s, &s.who[0]) == m) { found = 1; in.yaw = 16384; in.pitch = (int16_t)k; }
    }
    for (k = 0; k < 30 && m->health; k++) { in.press = SIM_BREAK; sim_step(w, &s, &in); in.press = 0; sim_step(w, &s, &in); }
    CHECK(found && !m->health && count_item(&s, I_BOAT) == 1, "punched, it gives the boat back");
    CHECK(!count_item(&s, B_PLANKS) && !count_item(&s, I_STICK), "and no planks or sticks");

    /* a slope is drawn tilted, a block high */
    while (world_mesh_near(w, 100)) { }
    {
        Column *c = world_column(w, floor_shift(-2, 4), floor_shift(9, 4));
        MeshChunk *mc;
        uint8_t pos[4][3], uv[4][2];
        int lo = 255, hi = 0;
        for (mc = c ? c->sec[101 >> 4]->mesh : NULL; mc; mc = mc->next) for (i = 0; i < mc->n; i++) {
            if (QUAD_TEX(&mc->q[i]) != T_RAIL || !(mc->q[i].face & QUAD_SLOPE)) continue;
            quad_corners(&mc->q[i], pos, uv);
            for (k = 0; k < 4; k++) { if (pos[k][1] < lo) lo = pos[k][1]; if (pos[k][1] > hi) hi = pos[k][1]; }
        }
        CHECK(hi - lo == 4, "an ascending rail is drawn as a slope");
    }
#undef LAY
    printf("  ride 0.9: curve to x %d, slope to x %d, boost %d, boat at y %d moved %d\n", curve_x, slope_x, boost_v, boat_y, boat_dx);
    free(w);
}

/* 0.9: note blocks, jukeboxes and discs, dispensers */
static int music_steps(World *w, Sim *s, SimIn *in, int n)   /* runs n ticks; returns the notes played in them */
{
    int notes = 0;
    while (n-- > 0) { sim_step(w, s, in); notes += s->note_n; }
    return notes;
}

static void test_music09(void)
{
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    static Save sv;
    static uint16_t px16[256];
    World *w = new_world(2, 6000);
    SimIn in;
    BlockEnt *e;
    Slot *k;
    WorldMeta m;
    char line[64];
    uint32_t ev;
    int i, n, r, ok, discs = 0, with = 0;
    Slot loot[CHEST_N];

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    memset(&in, 0, sizeof(in));
#define STAND(a, b) do { s.who[0].pl.x = FXI(a) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(b) + 2048; s.who[0].pl.vx = s.who[0].pl.vy = s.who[0].pl.vz = 0; } while (0)
#define CLICK(slot) do { memset(s.mob, 0, sizeof(s.mob)); in.sel = (uint8_t)(slot); in.press = SIM_PLACE; ev = sim_step(w, &s, &in); in.press = 0; } while (0)

    /* recipes, pictures and the instrument from the block below */
    r = recipe_for(B_NOTE_BLOCK, 1);
    CHECK(r >= 0 && RECIPES[r].table, "note blocks are made at a table");
    {
        Inventory inv;
        memset(&inv, 0, sizeof(inv));
        slots_add(inv.s, INV_N, B_BIRCH_PLANKS, 8); slots_add(inv.s, INV_N, I_REDSTONE, 1);
        CHECK(r >= 0 && can_craft(&inv, r), "8 planks of any wood and redstone make a note block");
        r = recipe_for(B_JUKEBOX, 1);
        CHECK(r >= 0 && !can_craft(&inv, r), "a jukebox needs a diamond");
        slots_add(inv.s, INV_N, I_DIAMOND, 1);
        CHECK(r >= 0 && can_craft(&inv, r), "8 planks and a diamond make a jukebox");
        r = recipe_for(B_DISPENSER, 1);
        memset(&inv, 0, sizeof(inv));
        slots_add(inv.s, INV_N, B_COBBLE, 7); slots_add(inv.s, INV_N, I_BOW, 1); slots_add(inv.s, INV_N, I_REDSTONE, 1);
        CHECK(r >= 0 && can_craft(&inv, r), "7 cobblestone, a bow and redstone make a dispenser");
    }
    for (i = 0, ok = 1; i < 4; i++) {
        static const int T[4] = { T_NOTE_BLOCK, T_JUKEBOX_TOP, T_JUKEBOX_SIDE, T_DISPENSER_FRONT };
        tex_generate(T[i], px16);
        for (n = 0; n < 256; n++) if (px16[n] == 0xFC1F) ok = 0;   /* the magenta of a texture nobody drew */
    }
    CHECK(ok, "the note block, jukebox and dispenser textures are drawn");
    for (i = 0, ok = 1; i < 2; i++) {
        item_icon((item_t)(I_DISC_13 + i), px16);
        for (n = 0, r = 0; n < 256; n++) r += (px16[n] & 0x8000) != 0;
        if (r < 100) ok = 0;
    }
    CHECK(ok && strcmp(disc_title(I_DISC_CAT), "Disc Lantern") == 0 && !disc_title(I_APPLE), "discs have pictures and titles");
    world_set(w, 0, 101, 0, B_GLASS); world_set(w, 1, 101, 0, B_SAND); world_set(w, 2, 101, 0, B_SPRUCE_PLANKS);
    world_set(w, 3, 101, 0, B_WOOL);
    CHECK(note_instrument(w, 0, 102, 0) == INSTR_CLICKS && note_instrument(w, 1, 102, 0) == INSTR_SNARE
          && note_instrument(w, 2, 102, 0) == INSTR_BASS && note_instrument(w, 3, 102, 0) == INSTR_HARP
          && note_instrument(w, 4, 101, 0) == INSTR_BASS_DRUM, "the block below picks the instrument");
    for (i = 0; i < 4; i++) world_set(w, i, 101, 0, B_AIR);

    /* 1. a note block: the use button tunes it up a step and plays it; round again after 24 */
    put(w, &s, 8, 101, 6, "note_block");
    STAND(8, 4);
    step_n(w, &s, &in, 2);
    in.pitch = (int16_t)aim_pitch(w, &s.who[0].pl, 8, 101, 6);
    CLICK(0);
    CHECK((ev & SIM_EV_CLICK) && s.note_n == 1 && s.note_fx[0].pitch == 1 && s.note_fx[0].x == 8 && s.note_fx[0].y == 101,
          "using a note block tunes it up and plays it");
    e = sim_ent(&s, 8, 101, 6);
    CHECK(e && e->kind == ENT_NOTE && note_pitch(&s, 8, 101, 6) == 1, "its pitch is kept in a block entity");
    CHECK(music_status(w, &s, 8, 101, 6, line, sizeof(line)) && !strcmp(line, "Bass drum: G (1)"), "tuning shows the instrument and pitch");
    for (i = 0; i < 24; i++) CLICK(0);
    CHECK(note_pitch(&s, 8, 101, 6) == 0 && s.note_fx[0].pitch == 0, "after 24 it comes round to the start");
    put(w, &s, 8, 102, 6, "stone");
    CLICK(0);
    CHECK(note_pitch(&s, 8, 101, 6) == 1 && s.note_n == 0, "with a block on top it tunes but plays nothing");
    sim_set_block(w, &s, 8, 102, 6, B_AIR);
    in.press = in.held = SIM_BREAK;
    n = music_steps(w, &s, &in, 1);
    in.press = 0;
    n += music_steps(w, &s, &in, 3);
    in.held = 0;
    step_n(w, &s, &in, 1);
    CHECK(n == 1 && state_base(world_get(w, 8, 101, 6)) == B_NOTE_BLOCK, "hitting it plays it once");
    /* a lever on its side: it plays on the rising edge only */
    put(w, &s, 9, 101, 6, "lever[facing=east,powered=false]");
    step_n(w, &s, &in, 3);
    rs_use(w, &s, 9, 101, 6);
    n = music_steps(w, &s, &in, 6);
    CHECK(n == 1 && has_prop(w, 8, 101, 6, "powered=true"), "power reaching it plays it once");
    rs_use(w, &s, 9, 101, 6);
    n = music_steps(w, &s, &in, 6);
    CHECK(n == 0 && world_get(w, 8, 101, 6) == B_NOTE_BLOCK, "power going away plays nothing");
    rs_use(w, &s, 9, 101, 6);
    CHECK(music_steps(w, &s, &in, 6) == 1, "and power coming back plays it again");
    rs_use(w, &s, 9, 101, 6);
    step_n(w, &s, &in, 4);

    /* 2. a jukebox: a disc goes in, comes out again, and comes out when it is broken */
    put(w, &s, 11, 101, 6, "jukebox");
    STAND(11, 4);
    step_n(w, &s, &in, 2);
    in.pitch = (int16_t)aim_pitch(w, &s.who[0].pl, 11, 101, 6);
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s)); memset(s.drop, 0, sizeof(s.drop));
    s.who[0].inv.s[1].item = I_DISC_13; s.who[0].inv.s[1].count = 1;
    CLICK(0);
    CHECK(!(ev & SIM_EV_CLICK) && !sim_ent(&s, 11, 101, 6), "an empty hand on an empty jukebox does nothing");
    CLICK(1);
    e = sim_ent(&s, 11, 101, 6);
    CHECK((ev & SIM_EV_CLICK) && !s.who[0].inv.s[1].count && e && e->kind == ENT_JUKEBOX && e->s[0].item == I_DISC_13, "a disc goes in");
    CHECK(music_status(w, &s, 11, 101, 6, line, sizeof(line)) && !strcmp(line, "Now playing: Disc Dusk"), "the jukebox says what it plays");
    CLICK(1);
    CHECK((ev & SIM_EV_CLICK) && drops_of(&s, I_DISC_13) == 1 && !sim_ent(&s, 11, 101, 6), "using it again throws the disc out");
    CHECK(music_status(w, &s, 11, 101, 6, line, sizeof(line)) && !strcmp(line, "Jukebox: empty"), "then it is empty");
    memset(s.drop, 0, sizeof(s.drop));
    s.who[0].inv.s[1].item = I_DISC_CAT; s.who[0].inv.s[1].count = 1;
    CLICK(1);
    sim_pack(&s, buf);
    memset(&t, 0, sizeof(t));
    sim_unpack(&t, buf);
    e = sim_ent(&t, 11, 101, 6);
    CHECK(e && e->kind == ENT_JUKEBOX && e->s[0].item == I_DISC_CAT && note_pitch(&t, 8, 101, 6) == 1, "jukebox and note block survive packing");
    in.press = in.held = SIM_BREAK;
    for (i = 0; i < 400 && world_get(w, 11, 101, 6) != B_AIR; i++) { sim_step(w, &s, &in); in.press = 0; }
    in.held = 0;
    CHECK(world_get(w, 11, 101, 6) == B_AIR && drops_of(&s, I_DISC_CAT) + inv_count(&s.who[0].inv, I_DISC_CAT) == 1
          && !sim_ent(&s, 11, 101, 6), "breaking a jukebox gives its disc back");

    /* 3. a dispenser faces the player, opens to 9 slots, and fires one thing on each rising edge */
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s)); memset(s.drop, 0, sizeof(s.drop)); memset(s.arrow, 0, sizeof(s.arrow));
    s.who[0].inv.s[0].item = B_DISPENSER; s.who[0].inv.s[0].count = 1;
    STAND(14, 4);
    step_n(w, &s, &in, 2);
    in.pitch = (int16_t)aim_pitch(w, &s.who[0].pl, 14, 100, 6);
    CLICK(0);
    CHECK((ev & SIM_EV_PLACED) && state_base(world_get(w, 14, 101, 6)) == B_DISPENSER && has_prop(w, 14, 101, 6, "facing=north")
          && BLOCKS[world_get(w, 14, 101, 6)].tex[5] == T_DISPENSER_FRONT, "a dispenser is placed facing the player");
    in.pitch = (int16_t)aim_pitch(w, &s.who[0].pl, 14, 101, 6);
    CLICK(0);
    CHECK(s.who[0].open == OPEN_DISPENSER && sim_slot(&s, &s.who[0], SLOT_C + 8) && !sim_slot(&s, &s.who[0], SLOT_C + 9), "it opens to 9 slots");
    k = sim_slot(&s, &s.who[0], SLOT_C + 4);
    k->item = I_ARROW; k->count = 2;
    in.op = OP_CLOSE; sim_step(w, &s, &in); in.op = 0;
    put(w, &s, 15, 101, 6, "lever[facing=east,powered=false]");
    step_n(w, &s, &in, 3);
    rs_use(w, &s, 15, 101, 6);
    for (i = 0, ok = 0; i < 8 && !ok; i++) {
        sim_step(w, &s, &in);
        for (n = 0; n < ARROW_MAX; n++) if (s.arrow[n].age && s.arrow[n].from == ARROW_PLAYER && s.arrow[n].vz < -3000) ok = i + 1;
    }
    e = sim_ent(&s, 14, 101, 6);
    CHECK(ok >= 3 && e && e->kind == ENT_DISPENSER && e->s[4].count == 1, "a powered dispenser shoots an arrow out of its front, after a moment");
    rs_use(w, &s, 15, 101, 6);
    step_n(w, &s, &in, 8);
    memset(s.arrow, 0, sizeof(s.arrow));
    memset(&e->s[4], 0, sizeof(Slot));
    e->s[7].item = B_COBBLE; e->s[7].count = 3;
    rs_use(w, &s, 15, 101, 6);
    step_n(w, &s, &in, 6);
    for (n = 0, ok = 0; n < DROP_MAX; n++) if (s.drop[n].k.count && s.drop[n].k.item == B_COBBLE && s.drop[n].z < FXI(6)) ok = 1;
    CHECK(ok && drops_of(&s, B_COBBLE) == 1 && e->s[7].count == 2, "anything else drops out of its front");
    step_n(w, &s, &in, 6);
    CHECK(e->s[7].count == 2, "it fires once while it stays powered");
    rs_use(w, &s, 15, 101, 6);
    step_n(w, &s, &in, 8);
    memset(&e->s[7], 0, sizeof(Slot));
    e->s[0].item = I_SNOWBALL; e->s[0].count = 1;
    rs_use(w, &s, 15, 101, 6);
    for (i = 0, ok = 0; i < 8 && !ok; i++) {
        sim_step(w, &s, &in);
        for (n = 0; n < ARROW_MAX; n++) if (s.arrow[n].age && s.arrow[n].from == ARROW_SNOWBALL) ok = 1;
    }
    CHECK(ok && !e->s[0].count, "a snowball is thrown");
    rs_use(w, &s, 15, 101, 6);
    step_n(w, &s, &in, 8);
    e->s[2].item = I_IRON_PICK; e->s[2].count = 1; e->s[2].used = 33;
    /* the new block entities come back from a saved world */
    memset(&m, 0, sizeof(m));
    m.seed = 4242;
    strcpy(m.name, "Music");
    mkdir("build/t_music", 0777);
    {
        static Snap none;
        World *w2 = new_world(2, 600);
        snap_put(&none, "build/t_music");
        CHECK(save_create(&sv, "build/t_music", &m), "music world created");
        world_reset(w2, m.seed, &sv);
        fill(w2);
        CHECK(save_checkpoint(&sv, w2, &s), "music world saved");
        memset(&sv, 0, sizeof(sv));
        CHECK(save_open(&sv, "build/t_music"), "music world opened");
        for (i = 0, n = 0; i < ENT_MAX; i++) {
            const BlockEnt *f = &sv.sim.ent[i];
            if (f->kind == ENT_NOTE && f->x == 8 && f->burn == 1) n |= 1;
            if (f->kind == ENT_DISPENSER && f->x == 14 && f->s[2].item == I_IRON_PICK && f->s[2].used == 33) n |= 2;
        }
        CHECK(n == 3, "note blocks and dispensers are saved");
        free(w2);
    }

    /* 4. a creeper killed by a skeleton's arrow leaves a music disc; 1.8.3: a Vampire now */
    memset(s.drop, 0, sizeof(s.drop)); memset(s.arrow, 0, sizeof(s.arrow)); memset(s.mob, 0, sizeof(s.mob));
    STAND(-4, 2);
    put_mob(&s, 0, MOB_VAMPIRE, 15, FXI(2) + 2048, FXI(101), FXI(9) + 2048);
    s.arrow[0].x = FXI(2) + 2048; s.arrow[0].y = FXI(101) + 3000; s.arrow[0].z = FXI(7);
    s.arrow[0].vz = 2400; s.arrow[0].from = ARROW_SKELETON; s.arrow[0].age = 5;
    for (i = 0; i < 6 && s.mob[0].health; i++) sim_step(w, &s, &in);
    CHECK(!s.mob[0].health && drops_of(&s, I_DISC_13) + drops_of(&s, I_DISC_CAT) == 1, "1.8.3: a Vampire shot dead by a skeleton drops a disc");
    /* 5. now and then a dungeon chest holds one */
    for (i = 0; i < 2000; i++) {
        int here = 0;
        sim_dungeon_loot(4242, i * 7 - 1300, 20 + i % 30, i * 13 - 2000, loot);
        for (n = 0; n < CHEST_N; n++) here += loot[n].count && (loot[n].item == I_DISC_13 || loot[n].item == I_DISC_CAT);
        discs += here; with += here > 0;
    }
    printf("  0.9 dungeon chests: %d music discs in %d of 2000 chests\n", discs, with);
    CHECK(with > 40 && with < 400, "now and then a dungeon chest has a disc");
#undef STAND
#undef CLICK
    free(w);
    printf("0.9 music ok\n");
}

/* 0.9.1: the bug pass before 1.0 */
static void test_bugs091(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    BlockEnt *e;
    uint32_t ev = 0;
    int i, n;

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.spawn_x = 8; s.spawn_y = 101; s.spawn_z = 2;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    calm_n(w, &s, &in, 2);

    /* 1. dying in a minecart: back at the spawn, not put back in the cart by the next tick */
    put_mob(&s, 0, MOB_MINECART, 25, FXI(8) + 2048, FXI(101), FXI(6) + 2048);
    s.who[0].riding = 1;
    s.who[0].health = 0;
    for (i = 0; i < 3; i++) sim_step(w, &s, &in);
    CHECK(s.who[0].riding == 0 && s.who[0].health == HEALTH_MAX && fx_floor(s.who[0].pl.z) <= 3 && s.mob[0].health,
          "dying while riding leaves the cart behind");
    memset(s.mob, 0, sizeof(s.mob));

    /* 2. a dispenser's arrow hits the player, as in Beta, with its own death message */
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(7) + 2048; s.who[0].pl.vx = s.who[0].pl.vz = 0; s.who[0].fall_top = s.who[0].pl.y;
    world_set(w, 8, 101, 5, (bid_t)state_with(B_DISPENSER, "facing=south"));
    CHECK(music_use(w, &s, &s.who[0], 8, 101, 5, &ev) && (e = sim_ent(&s, 8, 101, 5)) != NULL, "a dispenser's slots");
    s.who[0].open = OPEN_NONE;
    if (e) { e->s[0].item = I_ARROW; e->s[0].count = 3; }
    s.who[0].health = HEALTH_MAX;
    music_power(w, &s, 8, 101, 5, world_get(w, 8, 101, 5), 1);
    for (i = 0; i < 10 && s.who[0].health == HEALTH_MAX; i++) calm_step(w, &s, &in);
    CHECK(s.who[0].health < HEALTH_MAX && s.who[0].last_hurt == HURT_ARROW && !strcmp(sim_death_text(HURT_ARROW), "An arrow got you"),
          "a dispenser's arrow hurts the player");

    /* 3. fire that missed the update list (as when it is full) still gets turns, and burns out on stone */
    for (i = 0; i < 64; i++) world_set(w, 2 + i % 8, 101, 13 + i / 8, B_FIRE);
    calm_n(w, &s, &in, 3000);
    n = fires_near(w, 5, 101, 16, 4);
    printf("  0.9.1 64 fires left off the update list: %d still burn after 3000 ticks\n", n);
    CHECK(n < 32, "fire off the update list burns out");

    /* 4. the map colours of 0.9's blocks, as in Beta */
    CHECK(map_colour_of(B_TNT) == map_colour_of(B_LAVA) && map_colour_of(B_NOTE_BLOCK) == map_colour_of(B_PLANKS)
          && map_colour_of(B_JUKEBOX) == map_colour_of(B_PLANKS), "TNT maps red, note blocks and jukeboxes as wood");
    free(w);
}

/* ---- 0.9.1: how fast the core runs (host numbers; the DSi's are estimated from them in the report) ---- */
static uint64_t now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}
static int view_in_old(const Frustum *v, fx32 rx, fx32 ry, fx32 rz, fx32 R)   /* view_in as 0.9 wrote it */
{
    fx32 flat = fx_mul(rx, v->sy) + fx_mul(rz, v->cy);
    fx32 depth = fx_mul(flat, v->cp) + fx_mul(ry, v->sp);
    fx32 side = fx_mul(rz, v->sy) - fx_mul(rx, v->cy);
    fx32 up = fx_mul(ry, v->cp) - fx_mul(flat, v->sp);
    if (depth < -R) return 0;
    if (side < 0) side = -side;
    if (up < 0) up = -up;
    if (side > fx_mul(depth, v->tx) + R + fx_mul(R, v->tx)) return 0;
    if (up > fx_mul(depth, v->ty) + R + fx_mul(R, v->ty)) return 0;
    return 1;
}
/* fire on a wooden floor, rain and thunder, falling TNT, carts on rails, boats, note blocks, dispensers and creatures */
static void busy_scene(World *w, Sim *s, int busy)
{
    int x, z, k;
    world_reset(w, 4242, NULL);
    w->gen = 5;
    fill(w);
    arena(w, 0);
    sim_init(s, 1);
    s->time = 1000;
    s->who[0].pl.x = FXI(8) + 2048; s->who[0].pl.y = FXI(101); s->who[0].pl.z = FXI(2) + 2048; s->who[0].fall_top = s->who[0].pl.y;
    if (!busy) return;
    for (x = -5; x <= 24; x++) put(w, s, x, 101, 0, "rail[shape=east_west]");
    for (k = 0; k < 3; k++) { Mob *m = mob_add(s, MOB_MINECART, k * 7, 101, 0); if (m) m->b.vx = 500 + 100 * k; }
    for (z = 15; z <= 23; z++) for (x = 15; x <= 23; x++) { world_set(w, x, 99, z, B_STONE); world_set(w, x, 100, z, B_WATER); }
    for (k = 0; k < 2; k++) { Mob *m = mob_add(s, MOB_BOAT, 17 + 3 * k, 100, 17 + 2 * k); if (m) m->b.vz = k ? -300 : 300; }
    for (z = 13; z <= 23; z++) for (x = -5; x <= 3; x++) world_set(w, x, 101, z, B_PLANKS);
    for (k = 0; k < 5; k++) fire_place(w, s, -4 + 2 * k, 102, 14 + 2 * k, 0);
    for (k = 0; k < 4; k++) tnt_prime(w, s, 20 + (k & 1), 101, 4 + 2 * k, 30 + 50 * k);
    for (x = 4; x <= 9; x++) put(w, s, x, 101, 6, "note_block");
    sim_set_block(w, s, 12, 101, 6, B_DISPENSER); sim_set_block(w, s, 13, 101, 6, B_DISPENSER);
    for (k = 0; k < 6; k++) mob_add(s, k & 1 ? MOB_COW : MOB_ZOMBIE, 2 + 3 * k, 101, 8);
    weather_set(w, s, 1, 1);
}

static void test_speed091(void)
{
    static bid_t out[SEC_CELLS];
    static Sim s;
    World *w = new_world(3, 4500);
    SimIn in;
    uint64_t t0, d, gen_ns[2] = { 0 }, gen_max[2] = { 0 }, mesh_ns[2] = { 0 }, part_ns[2] = { 0 }, part_max[2] = { 0 };
    uint64_t mesh_max = 0, tick_ns[2] = { 0 }, tick_max[2] = { 0 }, step_max = 0;
    int gen, cx, cz, sy, i, n_mesh[2] = { 0 }, quads[2] = { 0 }, most_q = 0, parts[2] = { 0 }, n_step = 0, f, k, bad = 0;
    uint32_t gh[5] = { 0 };

    /* 1. terrain: every version exactly as 0.9 made it, and the time a section takes in versions 4 and 5 */
    for (gen = 1; gen <= 5; gen++) for (cz = -4; cz < 4; cz++) for (cx = -4; cx < 4; cx++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
        t0 = now_ns();
        gen_section(4242 + (uint64_t)gen, gen, cx * 7 + 3, sy, cz * 5 - 2, out);
        d = now_ns() - t0;
        if (gen >= 4) { gen_ns[gen - 4] += d; if (d > gen_max[gen - 4]) gen_max[gen - 4] = d; }
        gh[gen - 1] = ov_crc32_blocks(gh[gen - 1], out);
    }
    /* 0.9.4: 3 and 5 were A75ADFB8 and 81E004BF; thin snow over cave openings went, every other cell is the same */
    /* 0.9.7: 3 and 5 were 22C09510 and 6B1E382A; the huge mushroom blocks moved non-default state ids (checked by name) */
    /* 1.3: 3 and 5 were C77FB33A and CA17E9B5; the new blocks moved non-default state ids (checked by name against 1.2.5) */
    /* 1.4: 3 and 5 were 60719DE7 and D5ED94BC; the building blocks moved non-default state ids (checked by name against 1.3.2) */
    CHECK(gh[0] == 0xF774A0BAu && gh[1] == 0x460C46F8u && gh[2] == 0xEB5A3805u && gh[3] == 0x67D9B806u && gh[4] == 0x5F979453u,   /* 1.9.8: 3 and 5 were EB82B3BC and 5870D2FA (same by name). */   /* 1.8.4: 3 and 5 were 431673FD and 3E591F7E (same by name). 1.8.2: 3 and 5 were C94EF53E and F20A8476 (same by name). 1.7.6: 3 and 5 moved again */   /* 1.7.4: 3 and 5 were ACC9072E and C7A6EE55 (same by name). 1.7.3: 3 and 5 were AC118C97 and C041A8FC (same by name). 1.6.3: 3 and 5 were 2A70A6B6 and 7DA8D436 (same by name). 1.5: 3 and 5 were 879A9E62 and 3CC170F7 (same by name). 1.4.1: 3 and 5 moved ids again */   /* 0.9.3: 3 and 5 were
          * 62FB6DB8 and C95D999F; only non-default state ids moved (the locked chest), the blocks are the same */
          "terrain of versions 1 to 5 is what 0.9 made");

    /* 2. meshing (big screens and the DSi's lean meshes) and the loading parts while walking east across 40 sections */
    for (k = 0; k < 2; k++) {
        int32_t x = 37 * 16;
        world_reset(w, 4242, NULL);
        w->gen = 5;
        w->lean_mesh = (uint8_t)k;
        world_set_center(w, x >> 4, -11);
        fill(w);
        while (world_mesh_step(w, 1000)) { }
        for (i = 0; i < w->dim * w->dim; i++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
            Column *c = &w->cols[i];
            if (abs(c->cx - w->ccx) > 2 || abs(c->cz - w->ccz) > 2 || !c->sec[sy]->s.nonair) continue;
            t0 = now_ns();
            mesh_section(w, c, sy);
            d = now_ns() - t0;
            mesh_ns[k] += d; n_mesh[k]++; quads[k] += c->sec[sy]->quads;
            if (k && d > mesh_max) mesh_max = d;
            if (k && c->sec[sy]->quads > most_q) most_q = c->sec[sy]->quads;
        }
        if (!k) continue;
        for (f = 0; f < 60 * 150; f++) {                /* the DSi's loop: a part and a section a frame, walking 4.3 blocks a second */
            int light;
            x = 37 * 16 + f * 43 / 600;
            world_set_center(w, x >> 4, -11);
            light = w->part_on && w->part_sy >= WORLD_SECS_Y;
            t0 = now_ns();
            world_stream_part(w);
            d = now_ns() - t0;
            if (d > 3000) { parts[light]++; part_ns[light] += d; if (d > part_max[light]) part_max[light] = d; }
            t0 = now_ns();
            world_mesh_step(w, 1);
            d = now_ns() - t0;
            if (d > step_max) step_max = d;
            n_step += d > 3000;
        }
    }
    CHECK(w->lost_quads == 0 && w->lost_light == 0 && parts[0] > 200, "the walk loads new ground and fits the pools");

    /* 3. a sim tick: a calm arena, then a busy one (fire, weather, TNT, carts, boats, note blocks, dispensers) */
    memset(&in, 0, sizeof(in));
    for (k = 0; k < 2; k++) {
        World *b = new_world(2, 3000);
        int ticks = 300, played = 0;
        busy_scene(b, &s, k);
        for (i = 0; i < ticks; i++) {
            if (k && i % 4 == 0) for (cx = 4; cx <= 9; cx++) music_play(b, &s, cx, 101, 6);
            if (k && i % 10 == 0) { music_power(b, &s, 12, 101, 6, world_get(b, 12, 101, 6), (i / 10) & 1); played++; }
            t0 = now_ns();
            sim_step(b, &s, &in);
            d = now_ns() - t0;
            tick_ns[k] += d;
            if (d > tick_max[k]) tick_max[k] = d;
        }
        if (k) CHECK(played && s.raining && s.thundering, "the busy scene ran in a thunderstorm");
        free(b);
    }

    /* 4. the DSi's frustum test: 32-bit products where they fit, the same answers as the 64-bit ones */
    {
        uint32_t r = 91;
        for (i = 0; i < 300000; i++) {
            Frustum v;
            fx32 lim, p[4];
            int j;
            r = r * 1664525u + 1013904223u; lim = (r >> 30) == 0 ? 600000 : 300000;
            view_set(&v, (uint16_t)(r >> 8), (int16_t)((int)((r >> 4) & 0x7FFF) - 16384), (r & 0x700) ? 3824 : 1000 + (fx32)((r >> 12) % 8000), 2868);
            for (j = 0; j < 4; j++) { r = r * 1664525u + 1013904223u; p[j] = (fx32)((r >> 8) % (uint32_t)(2 * lim + 1)) - lim; }
            if (p[3] < 0) p[3] = -p[3];
            if (i % 40 == 0) { p[0] = p[1] = p[2] = (r & 1) ? 262143 : -262143; v.sy = v.cy = v.sp = v.cp = v.tx = (r & 2) ? 4096 : -4096; }
            bad += view_in(&v, p[0], p[1], p[2], p[3]) != view_in_old(&v, p[0], p[1], p[2], p[3]);
        }
        CHECK(!bad, "the frustum test gives the answers it gave in 0.9");
        for (i = 0, bad = 0; i < STATE_MAX; i++) bad += !!(BLOCK_FL[i] & BFL_EMIT) != !!BLOCKS[i].emit;
        CHECK(!bad, "the light table marks every block that gives light");
    }

    /* 5. the DSi's drawn quads (budget about 1,536) at busy spots of version 5, as plat/ds counts them */
    {
        static const int SPOT[3][2] = { {600, -180}, {-1500, 2200}, {64, 2600} };
        int most = 0;
        long tests = 0;
        ds_cull = ds_vis = 1;
        for (i = 0; i < 3; i++) {
            int q;
            ds_tests = 0;
            q = busiest_view(w, 5, 4242, SPOT[i][0], SPOT[i][1]);
            if (q > most) most = q;
            if (ds_tests / 8 > tests) tests = ds_tests / 8;
        }
        ds_cull = ds_vis = 0;
        printf("  speed 0.9.1: DSi view at 3 version-5 spots: busiest %d quads drawn of 1536, about %ld frustum tests a frame\n", most, tests);
        CHECK(most > 0 && most < 3000, "the DSi view draws a sane number of quads");
    }

    printf("  speed 0.9.1: section gen4 %.0f us (max %.0f), gen5 %.0f us (max %.0f); mesh %.0f us / %d quads, DSi lean %.0f us / %d quads (max %.0f us, %d quads)\n",
           gen_ns[0] / 512e3, gen_max[0] / 1e3, gen_ns[1] / 512e3, gen_max[1] / 1e3, mesh_ns[0] / 1e3 / n_mesh[0], quads[0] / n_mesh[0],
           mesh_ns[1] / 1e3 / n_mesh[1], quads[1] / n_mesh[1], mesh_max / 1e3, most_q);
    printf("  speed 0.9.1: walking: %d section parts %.0f us (max %.0f), %d light parts %.0f us (max %.0f), mesh steps max %.0f us\n",
           parts[0], part_ns[0] / 1e3 / (parts[0] ? parts[0] : 1), part_max[0] / 1e3,
           parts[1], part_ns[1] / 1e3 / (parts[1] ? parts[1] : 1), part_max[1] / 1e3, step_max / 1e3);
    printf("  speed 0.9.1: sim tick calm %.0f us (max %.0f), busy %.0f us (max %.0f); Sim %u bytes, world %u KB (radius 3, 4500 chunks)\n",
           tick_ns[0] / 300e3, tick_max[0] / 1e3, tick_ns[1] / 300e3, tick_max[1] / 1e3,
           (unsigned)sizeof(Sim), (unsigned)(world_mem_size(3, 4500) / 1024));
    /* generous limits, so a slow test machine passes but a step back of several times does not */
    CHECK(gen_ns[1] / 512 < 2000000 && mesh_ns[1] / n_mesh[1] < 3000000 && tick_ns[1] / 300 < 10000000, "nothing got several times slower");
    (void)n_step;
    free(w);
}

/* 0.9.3: the bug hunt through 0.3 to 0.8 */
static void test_bugs093(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    BlockEnt *e;
    Arrow a, b;
    uint8_t buf[32];
    uint32_t ev;
    int i, n, ok;

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    calm_n(w, &s, &in, 2);

    /* 1. a portal frame built on the far side over a chest: its contents spill, none left behind for a new chest */
    for (i = 6; i <= 11; i++) for (n = 101; n < WORLD_H; n++) for (ok = 6; ok <= 10; ok++) world_set(w, i, n, ok, B_AIR);
    world_set(w, 9, 102, 9, B_CHEST);
    e = &s.ent[0];
    memset(e, 0, sizeof(*e));
    e->kind = ENT_CHEST; e->x = 9; e->y = 102; e->z = 9;
    e->s[3].item = B_COBBLE; e->s[3].count = 5;
    memset(s.drop, 0, sizeof(s.drop));
    portal_arrive(w, &s, &s.who[0]);
    for (i = 0, n = 0; i < DROP_MAX; i++) n += s.drop[i].k.item == B_COBBLE ? s.drop[i].k.count : 0;
    CHECK(world_get(w, 9, 102, 9) == B_AIR && !sim_ent(&s, 9, 102, 9) && n == 5, "a portal frame built over a chest spills it");

    /* 2. a chest put where an old entry was left behind starts empty */
    memset(s.drop, 0, sizeof(s.drop));
    for (i = -2; i <= 3; i++) for (n = 99; n <= 106; n++) for (ok = 5; ok <= 11; ok++) world_set(w, i + 8, n, ok, n < 101 ? B_STONE : B_AIR);
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(6) + 2048; s.who[0].pl.vx = s.who[0].pl.vy = s.who[0].pl.vz = 0; s.who[0].fall_top = s.who[0].pl.y;
    memset(e, 0, sizeof(*e));
    e->kind = ENT_CHEST; e->x = 8; e->y = 101; e->z = 9;
    e->s[0].item = B_COBBLE; e->s[0].count = 64;
    s.who[0].inv.s[0].item = B_CHEST; s.who[0].inv.s[0].count = 1; in.sel = 0;
    ok = aim_at(w, &s, &in, 8, 100, 9);
    in.press = in.held = SIM_PLACE;
    ev = sim_step(w, &s, &in);
    in.press = in.held = 0;
    for (i = 0, n = 0; i < ENT_MAX; i++) n += s.ent[i].kind && s.ent[i].x == 8 && s.ent[i].y == 101 && s.ent[i].z == 9;
    e = sim_ent(&s, 8, 101, 9);
    CHECK(ok && (ev & SIM_EV_PLACED) && n == 1 && e && e->kind == ENT_CHEST && !e->s[0].count, "a new chest is empty");

    /* 3. a dispenser's arrow stays one through a save or a replay's start */
    memset(&a, 0, sizeof(a));
    a.from = ARROW_PLAYER; a.pad = ARROW_DISPENSED; a.age = 7;
    arrow_pack(&a, buf); arrow_unpack(&b, buf);
    CHECK(b.from == ARROW_PLAYER && b.pad == ARROW_DISPENSED && b.age == 7, "a dispensed arrow is packed as one");

    /* 4. armor guards against a dispenser's arrow as against a skeleton's */
    for (i = 0; i < ARMOR_N; i++) { s.who[0].armor[i].item = (item_t)(I_DIAMOND_HELMET + i); s.who[0].armor[i].count = 1; s.who[0].armor[i].used = 0; }
    s.who[0].health = HEALTH_MAX; s.who[0].armor_carry = 0;
    sim_hurt(&s, &s.who[0], 15, HURT_ARROW);
    CHECK(s.who[0].health == HEALTH_MAX - 3 && s.who[0].armor[1].used > 0, "armor takes a dispenser's arrow");
    memset(s.who[0].armor, 0, sizeof(s.who[0].armor));

    /* 5. a portal far out in the Nether comes out inside the overworld, not in the Nether */
    world_set_center(w, (NETHER_MID + 40000) >> 4, 0);
    fill(w);
    s.who[0].pl.x = FXI(NETHER_MID + 40000) + 2048; s.who[0].pl.y = FXI(70); s.who[0].pl.z = FXI(8) + 2048;
    world_set(w, NETHER_MID + 40000, 70, 8, B_PORTAL);
    s.who[0].portal = 200; s.who[0].port_cool = s.who[0].port_build = 0;
    ev = portal_tick(w, &s, &s.who[0]);
    CHECK((ev & SIM_EV_PORTAL) && !IN_NETHER(fx_floor(s.who[0].pl.x)) && fx_floor(s.who[0].pl.x) > 0 && fx_floor(s.who[0].pl.z) == 64,
          "a portal far out in the Nether leads into the overworld");
    free(w);
    printf("0.9.3 bug hunt ok\n");
}
/* 0.9.3 leftovers: liquids and rain put fire out, TNT hops and blasts push, thunderstorm spawning, lava by a bed,
 * trees at the edge of the 3 x 3 columns, getting off under a low roof, vehicles' own share of the creature slots */
static void encase(World *w, int32_t x, int32_t y, int32_t z)   /* stone on the 4 sides of a cell */
{
    world_set(w, x - 1, y, z, B_STONE); world_set(w, x + 1, y, z, B_STONE);
    world_set(w, x, y, z - 1, B_STONE); world_set(w, x, y, z + 1, B_STONE);
}
static void test_left093(void)
{
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    World *w = new_world(2, 6000);
    SimIn in;
    int i, k, n, fuse = 0;
    Mob *m;

    world_reset(w, biome_seed(BIOME_PLAINS), NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(2) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    calm_n(w, &s, &in, 2);

    /* 1. water and lava run into fire and put it out; a water bucket poured over fire does too */
    world_set(w, 2, 100, 5, B_NETHERRACK); encase(w, 1, 101, 5); world_set(w, 3, 101, 5, B_STONE);
    world_set(w, 2, 101, 4, B_STONE); world_set(w, 2, 101, 6, B_STONE);
    CHECK(fire_place(w, &s, 2, 101, 5, 0), "fire on netherrack by the water");
    world_set(w, 1, 101, 5, B_AIR);
    sim_set_block(w, &s, 1, 101, 5, B_WATER);
    calm_n(w, &s, &in, 20);
    CHECK(!fire_at(w, 2, 101, 5) && BLOCKS[world_get(w, 2, 101, 5)].liquid == LIQ_WATER, "water runs into fire and puts it out");
    world_set(w, 15, 100, 20, B_NETHERRACK); encase(w, 14, 101, 20); world_set(w, 16, 101, 20, B_STONE);
    world_set(w, 15, 101, 19, B_STONE); world_set(w, 15, 101, 21, B_STONE);
    CHECK(fire_place(w, &s, 15, 101, 20, 0), "fire on netherrack by the lava");
    world_set(w, 14, 101, 20, B_AIR);
    sim_set_block(w, &s, 14, 101, 20, B_LAVA);
    calm_n(w, &s, &in, 70);
    CHECK(!fire_at(w, 15, 101, 20) && BLOCKS[world_get(w, 15, 101, 20)].liquid == LIQ_LAVA, "lava runs into fire too");
    world_set(w, 18, 100, 14, B_NETHERRACK);
    CHECK(fire_place(w, &s, 18, 101, 14, 0), "fire to pour water on");
    s.who[0].pl.x = FXI(18) + 2048; s.who[0].pl.z = FXI(12) + 2048;
    memset(&s.who[0].inv.s[0], 0, sizeof(Slot));
    s.who[0].inv.s[0].item = I_WATER_BUCKET; s.who[0].inv.s[0].count = 1; in.sel = 0;
    CHECK(aim_at(w, &s, &in, 18, 100, 14) || aim_at(w, &s, &in, 18, 101, 14), "aim at the fire");
    click(w, &s, &in);
    CHECK(!fire_at(w, 18, 101, 14) && BLOCKS[world_get(w, 18, 101, 14)].liquid == LIQ_WATER && s.who[0].inv.s[0].item == I_BUCKET,
          "a water bucket poured over fire puts it out");
    sim_set_block(w, &s, 18, 101, 14, B_AIR);
    memset(&s.who[0].inv.s[0], 0, sizeof(Slot));
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(2) + 2048;
    calm_n(w, &s, &in, 10);

    /* 2. rain puts out a fire under a roof when rain falls beside it; a fire walled in on every side stays */
    weather_set(w, &s, 1, 0);
    CHECK(sim_rain_at(w, &s, 5, 100, 8) == 1 && sim_rain_at(w, &s, 10, 100, 8) == 1, "rain falls in the arena");
    world_set(w, 5, 102, 8, B_STONE);
    world_set(w, 10, 102, 8, B_STONE); encase(w, 10, 101, 8);
    CHECK(fire_place(w, &s, 5, 101, 8, 0) && fire_place(w, &s, 10, 101, 8, 0), "two fires under roofs");
    calm_n(w, &s, &in, 45);
    CHECK(!fire_at(w, 5, 101, 8), "rain beside a roofed fire puts it out");
    CHECK(fire_at(w, 10, 101, 8), "a fire walled in and roofed stays lit in the rain");
    weather_set(w, &s, 0, 0);
    sim_set_block(w, &s, 10, 101, 8, B_AIR); world_set(w, 5, 102, 8, B_AIR);

    /* 3. lava lights fire beside a bed (cloth burns in Beta); not beside stone */
    world_set(w, 2, 100, 20, B_LAVA); world_set(w, 4, 101, 20, B_BED);
    world_set(w, 2, 100, 22, B_LAVA); world_set(w, 4, 101, 22, B_STONE);
    fire_lava_tick(w, &s, 2, 100, 20, 16);              /* one step: x + 1, y + 1 */
    fire_lava_tick(w, &s, 2, 100, 22, 16);
    CHECK(fire_at(w, 3, 101, 20) && !fire_at(w, 3, 101, 22), "lava lights fire beside a bed, not beside stone");
    world_set(w, 3, 101, 20, B_AIR); world_set(w, 4, 101, 20, B_AIR); world_set(w, 4, 101, 22, B_AIR);
    world_set(w, 2, 100, 20, B_STONE); world_set(w, 2, 100, 22, B_STONE);

    /* 4. trees never reach past the 3 x 3 columns (x from -16 to 31 here): a sapling too near the edge waits */
    world_set(w, 31, 100, 5, B_GRASS); world_set(w, 28, 100, 9, B_GRASS); world_set(w, 27, 100, 13, B_GRASS);
    for (k = 0; k < 6; k++) world_set(w, 31, 101 + k, 5, B_AIR), world_set(w, 28, 101 + k, 9, B_AIR), world_set(w, 27, 101 + k, 13, B_AIR);
    put(w, &s, 31, 101, 5, "birch_sapling[stage=1]");
    put(w, &s, 28, 101, 9, "birch_sapling[stage=1]");
    put(w, &s, 27, 101, 13, "oak_sapling[stage=1]");
    put(w, &s, 8, 101, 16, "oak_sapling[stage=1]");
    for (i = 0, n = 0; i < 64; i++) n += sim_grow(w, &s, 31, 101, 5, (uint32_t)i * 2654435761u);
    CHECK(!n && state_base(world_get(w, 31, 101, 5)) == B_BIRCH_SAPLING, "a sapling 1 block from the edge does not grow");
    for (i = 0; i < 64 && state_base(world_get(w, 28, 101, 9)) == B_BIRCH_SAPLING; i++) sim_grow(w, &s, 28, 101, 9, (uint32_t)i * 2654435761u);
    CHECK(world_get(w, 28, 101, 9) == B_BIRCH_LOG, "a sapling 4 blocks from the edge grows");
    CHECK(!sim_grow(w, &s, 27, 101, 13, 0) && state_base(world_get(w, 27, 101, 13)) == B_OAK_SAPLING, "no big oak 5 blocks from the edge");
    CHECK(sim_grow(w, &s, 8, 101, 16, 0) && world_get(w, 8, 101, 16) == B_LOG && world_get(w, 8, 104, 16) == B_LOG,
          "a big oak grows well inside");

    /* 5. getting off a pig under a low roof leaves the player clear of blocks */
    memset(s.mob, 0, sizeof(s.mob));
    put_mob(&s, 0, MOB_PIG, 50, FXI(4) + 2048, FXI(101), FXI(7) + 2048);
    s.mob[0].extra = MX_SADDLE;
    for (i = 2; i <= 6; i++) for (k = 5; k <= 9; k++) world_set(w, i, 103, k, B_STONE);
    s.who[0].riding = 1;
    calm_step(w, &s, &in);
    CHECK(s.who[0].riding == 1 && !player_box_free(w, s.who[0].pl.x, s.who[0].pl.y, s.who[0].pl.z), "riding under the roof: the seat is in the roof");
    in.down = 1;
    calm_step(w, &s, &in);
    in.down = 0;
    CHECK(!s.who[0].riding && player_box_free(w, s.who[0].pl.x, s.who[0].pl.y, s.who[0].pl.z), "getting off: the player is clear of the roof");
    for (i = 2; i <= 6; i++) for (k = 5; k <= 9; k++) world_set(w, i, 103, k, B_AIR);
    memset(s.mob, 0, sizeof(s.mob));
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(2) + 2048; s.who[0].fall_top = s.who[0].pl.y;

    /* 6. vehicles have 8 slots of their own: 8 boats and still 24 creatures */
    for (i = 0, n = 0; i < 10; i++) n += mob_add(&s, MOB_BOAT, 1 + i, 101, 20) != NULL;
    for (i = 0, k = 0; i < 30; i++) k += mob_add(&s, MOB_PIG, i - 5, 101, 21) != NULL;
    CHECK(n == ow_dsi_vehicles && k == ow_dsi_creatures, "8 vehicles and 24 creatures fit, no more of either");
    memset(s.mob, 0, sizeof(s.mob));

    /* 7. primed TNT hops a little north; a blast pushes other primed TNT and creatures away */
    CHECK(tnt_prime(w, &s, 10, 101, 18, 5) && tnt_prime(w, &s, 12, 101, 18, 60), "two TNT primed");
    for (i = 0, n = 0; i < FALL_MAX; i++)
        if (s.fall[i].id == B_TNT) n += s.fall[i].vz <= -80 && s.fall[i].vz >= -82 && s.fall[i].vx <= 0 && s.fall[i].vx >= -10;
    CHECK(n == 2, "lit TNT hops 0.02 across, nearly due north as in Beta");
    sim_pack(&s, buf);
    sim_unpack(&t, buf);
    CHECK(sim_digest(&t) == sim_digest(&s) && t.fall[0].vz == s.fall[0].vz, "the hop is packed");
    put_mob(&s, 0, MOB_PIG, 50, FXI(16) + 2048, FXI(101), FXI(18) + 2048);
    for (i = 0; i < 10 && !(calm_step(w, &s, &in) & SIM_EV_BOOM); i++) { }
    for (i = 0, k = -1; i < FALL_MAX; i++) if (s.fall[i].id == B_TNT) k = i;
    CHECK(k >= 0 && s.fall[k].vx > 1000 && primed(&s, &fuse) == 1, "the blast throws the other TNT away from it");
    CHECK(s.mob[0].health && s.mob[0].b.vx > 400, "and pushes the pig away");
    until_no_tnt(w, &s, &in, 100, NULL);
    memset(s.mob, 0, sizeof(s.mob));

    /* 8. a thunderstorm by day is dark enough for monsters on open ground: the same 600 ticks, clear and stormy */
    {                                                   /* 1.8.4: open grass all round, since nothing comes nearer than 24 in the open */
        int32_t gx, gz, gy;
        for (gz = -40; gz < 40; gz++) for (gx = -40; gx < 40; gx++) {
            world_set(w, gx, 100, gz, B_GRASS);
            for (gy = 101; gy < 112; gy++) world_set(w, gx, gy, gz, B_AIR);
        }
        while (world_stream(w, 1)) { }
    }
    s.creative = 1; s.time = 1000;
    memset(s.mob, 0, sizeof(s.mob));
    s.who[0].pl.x = FXI(15) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(15) + 2048; s.who[0].pl.yaw = 0; in.yaw = 0;   /* at a column's corner, looking
                                                        * away from the far side of the 3 x 3: open ground 24 off is there */
    t = s;
    weather_set(w, &s, 1, 1);
    weather_set(w, &t, 0, 0);
    {
        int born[2] = { 0, 0 }, r;
        for (r = 0; r < 2; r++) {
            Sim *u = r ? &t : &s;
            for (i = 0; i < 3000; i++) {               /* 1.8.4: longer: nothing comes in view, or nearer than 24 in the open */
                uint8_t was[MOB_MAX];
                for (k = 0; k < MOB_MAX; k++) was[k] = u->mob[k].health;
                if (i % 200 == 199) memset(u->mob, 0, sizeof(u->mob));
                sim_step(w, u, &in);
                u->time = 1000;
                for (k = 0; k < MOB_MAX; k++) {
                    m = &u->mob[k];
                    born[r] += !was[k] && m->health && ((m->kind >= MOB_ZOMBIE && m->kind <= MOB_ZOMBIE + 3) || m->kind == MOB_VAMPIRE)   /* zombie, skeleton, spider, Vampire */
                        && world_light(w, fx_floor(m->b.x), fx_floor(m->b.y) + 1, fx_floor(m->b.z)) >> 4 == 15;   /* 1.8.3: under the open sky */
                }
            }
        }
        printf("  0.9.3 monsters born under the open sky in 3000 ticks by day: %d in a thunderstorm, %d in clear weather\n", born[0], born[1]);
        CHECK(born[0] >= born[1] + 2, "a daytime thunderstorm lets monsters spawn under the open sky");
    }
    free(w);
}
/* 0.9.3 parity: the locked chest, fuel, a powered repeater's light, suffocation, swords, shears on plants, the creative
 * list, redstone torch burnout and Beta's achievements */
static int got_ach(const Sim *s, int a)
{
    int i;
    for (i = 0; i < s->who[0].ach_n; i++) if (s->who[0].ach[i] == a) return 1;
    return 0;
}
static int dig_ticks(World *w, Sim *s, SimIn *in, int32_t x, int32_t y, int32_t z)   /* ticks to dig it out, 0 if it never goes */
{
    int k;
    if (!aim_at(w, s, in, x, y, z)) return 0;
    in->held = SIM_BREAK;
    for (k = 1; k < 400; k++) { calm_step(w, s, in); if (world_get(w, x, y, z) == B_AIR) break; }
    in->held = 0;
    return k < 400 ? k : 0;
}
static void test_parity093(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    int i, n, hand, sword, lit_n, seen;
    uint32_t got = 0;
    bid_t torch;

    /* 1. the tables: the locked chest, wooden fuel, the repeater's light, the creative list */
    registry_init();
    CHECK(!strcmp(BLOCKS[B_LOCKED_CHEST].id_name, "locked_chest") && BLOCKS[B_LOCKED_CHEST].emit == 15
          && BLOCKS[B_LOCKED_CHEST].hard == 0 && BLOCKS[B_LOCKED_CHEST].drop == B_LOCKED_CHEST, "a locked chest");
    i = state_from_name("locked_chest[facing=east]");
    CHECK(i > 0 && state_base((bid_t)i) == B_LOCKED_CHEST && BLOCKS[i].tex[0] == T_CHEST_FRONT, "a locked chest faces 4 ways");
    CHECK(item_info(B_NOTE_BLOCK)->burn == 300 && item_info(B_JUKEBOX)->burn == 300 && item_info(B_LOCKED_CHEST)->burn == 300,
          "note blocks and jukeboxes burn as wood");
    CHECK(BLOCKS[state_from_name("repeater[facing=east,delay=3,powered=true]")].emit == 9
          && BLOCKS[state_from_name("repeater[facing=east,delay=3,powered=false]")].emit == 0, "a powered repeater gives light 9");
    for (n = 0, i = I_STICK; i < I_END; i++) {
        int k, in_list = 0;
        for (k = 0; CREATIVE_ITEMS[k]; k++) in_list |= CREATIVE_ITEMS[k] == i;
        n += !in_list;
    }
    CHECK(n == 0, "creative offers every plain item");
    CHECK(!strcmp(sim_death_text(HURT_SUFFOCATE), "You suffocated in a wall"), "the suffocation death text");

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.spawn_x = 8; s.spawn_y = 101; s.spawn_z = 2;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    calm_n(w, &s, &in, 2);

    /* 2. locked chests go at their first random tick */
    for (i = 0; i < 128; i++) world_set(w, i % 16, 104, -4 + i / 16, B_LOCKED_CHEST);
    calm_n(w, &s, &in, 400);
    for (n = 0, i = 0; i < 128; i++) n += world_get(w, i % 16, 104, -4 + i / 16) == B_LOCKED_CHEST;
    printf("  0.9.3 locked chests left after 400 ticks: %d of 128\n", n);
    CHECK(n > 0 && n < 120, "locked chests vanish on random ticks");
    for (i = 0; i < 128; i++) world_set(w, i % 16, 104, -4 + i / 16, B_AIR);

    /* 3. a head inside stone chokes (not glass), half a heart every half second */
    s.who[0].health = HEALTH_MAX;
    world_set(w, 8, 102, 8, B_GLASS);
    calm_n(w, &s, &in, 20);
    CHECK(s.who[0].health == HEALTH_MAX, "glass at the eyes does not choke");
    world_set(w, 8, 102, 8, B_STONE);
    calm_n(w, &s, &in, 20);
    CHECK(s.who[0].health >= HEALTH_MAX - 10 && s.who[0].health <= HEALTH_MAX - 8 && s.who[0].last_hurt == HURT_SUFFOCATE, "stone at the eyes chokes");
    world_set(w, 8, 102, 8, B_AIR);
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    s.who[0].health = HEALTH_MAX;

    /* 4. a sword digs anything 1.5 times as fast as a hand */
    world_set(w, 10, 101, 8, B_PLANKS);
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    s.who[0].inv.sel = in.sel = 0;
    hand = dig_ticks(w, &s, &in, 10, 101, 8);
    world_set(w, 10, 101, 8, B_PLANKS);
    s.who[0].inv.s[0].item = I_WOOD_SWORD; s.who[0].inv.s[0].count = 1;
    sword = dig_ticks(w, &s, &in, 10, 101, 8);
    printf("  0.9.3 planks: %d ticks by hand, %d with a sword\n", hand, sword);
    CHECK(hand > 50 && sword > 30 && sword * 3 <= hand * 2 + 3, "a sword digs 1.5 times as fast");

    /* 5. shears keep tall grass, ferns and dead bushes (and no seeds) */
    memset(s.drop, 0, sizeof(s.drop));
    s.who[0].inv.s[0].item = I_SHEARS; s.who[0].inv.s[0].count = 1; s.who[0].inv.s[0].used = 0;
    {                                                   /* one at a time, each on ground it can stand on */
        static const bid_t PL[3] = { B_TALL_GRASS, B_FERN, B_DEAD_BUSH };
        for (n = 0, i = 0; i < 3; i++) {
            world_set(w, 10, 100, 8, PL[i] == B_DEAD_BUSH ? B_SAND : B_GRASS);
            world_set(w, 10, 101, 8, PL[i]);
            n += dig_ticks(w, &s, &in, 10, 101, 8) > 0;
        }
        world_set(w, 10, 100, 8, B_STONE);
        CHECK(n == 3, "plants cut");
    }
    calm_n(w, &s, &in, 30);
    CHECK(count_item(&s, B_TALL_GRASS) == 1 && count_item(&s, B_FERN) == 1 && count_item(&s, B_DEAD_BUSH) == 1
          && count_item(&s, I_SEEDS) == 0 && s.who[0].inv.s[0].used == 3, "shears keep the plants");

    /* 6. torch burnout: a lever on the block a torch hangs on, flipped fast. The 8th time off it fizzes and stays off */
    world_set(w, 12, 101, 4, B_STONE);
    world_set(w, 12, 102, 4, st("lever[facing=up,powered=false]"));
    world_set(w, 13, 101, 4, st("redstone_torch[facing=east,lit=true]"));
    torch = world_get(w, 13, 101, 4);
    for (i = 0, lit_n = 0, seen = 0; i < 9; i++) {
        rs_use(w, &s, 12, 102, 4);                      /* on: the torch goes out */
        calm_n(w, &s, &in, 4);
        seen += world_get(w, 13, 101, 4) != torch;
        rs_use(w, &s, 12, 102, 4);                      /* off: it lights again, until it burns out */
        calm_n(w, &s, &in, 4);
        lit_n += world_get(w, 13, 101, 4) == torch;
    }
    printf("  0.9.3 torch flipped 9 times: off %d, lit again %d\n", seen, lit_n);
    CHECK(seen == 9 && lit_n == 7, "a torch burns out at its 8th turn-off in 100 ticks");
    calm_n(w, &s, &in, 120);
    CHECK(world_get(w, 13, 101, 4) != torch, "a burnt out torch waits for an update");
    rs_use(w, &s, 12, 102, 4); calm_n(w, &s, &in, 4);
    rs_use(w, &s, 12, 102, 4); calm_n(w, &s, &in, 4);
    CHECK(world_get(w, 13, 101, 4) == torch && s.rs_burn_n == 0, "after 100 ticks it lights again");   /* it was already out, so the lever on wrote nothing */
    {                                                   /* the turn-offs come back from a packed Sim */
        static Sim t;
        static uint8_t buf[SIM_PACK_BYTES];
        sim_pack(&s, buf);
        memset(&t, 0, sizeof(t));
        sim_unpack(&t, buf);
        CHECK(t.rs_burn_n == s.rs_burn_n && !memcmp(&t.rs_burn[0], &s.rs_burn[0], sizeof(RsBurn) - 3), "burnout is packed");
    }

    /* 7. achievements: Beta's tree, and the Sim's reports */
    CHECK(!ach_earn(&got, ACH_WOOD) && ach_earn(&got, ACH_INVENTORY) && ach_earn(&got, ACH_WOOD) && !ach_earn(&got, ACH_WOOD)
          && got == 3, "an achievement waits for its parent");
    for (n = 0, i = 0; i < ACH_COUNT; i++) n += ach_parent(i) < i && ach_name(i)[0] && ach_text(i)[0];
    CHECK(n == ACH_COUNT && !strcmp(ach_name(ACH_PIG), "Flying Bacon"), "16 achievements, each after its parent");
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    s.who[0].inv.s[1].item = B_PLANKS; s.who[0].inv.s[1].count = 4;
    in.craft = (uint16_t)(recipe_of(B_TABLE) + 1);
    calm_step(w, &s, &in);
    in.craft = 0;
    CHECK(got_ach(&s, ACH_TABLE) && inv_count(&s.who[0].inv, B_TABLE) == 1, "crafting a table reports the table");
    calm_step(w, &s, &in);
    CHECK(s.who[0].ach_n == 0, "only that tick");
    sim_drop_item(&s, s.who[0].pl.x, s.who[0].pl.y, s.who[0].pl.z, B_BIRCH_LOG, 1);
    for (i = 0, n = 0; i < 40 && !n; i++) { calm_step(w, &s, &in); n = got_ach(&s, ACH_WOOD); }
    CHECK(n, "picking up a log reports the first log");
    s.who[0].inv.s[0].item = I_IRON_SWORD; s.who[0].inv.s[0].count = 1; s.who[0].inv.s[0].used = 0; s.who[0].inv.sel = in.sel = 0;
    in.yaw = 0; in.pitch = -6000;
    for (i = 0, n = 0; i < 40 && !n; i++) {
        if (!s.mob[0].health) put_mob(&s, 0, MOB_PIG, 50, s.who[0].pl.x, s.who[0].pl.y, s.who[0].pl.z + FXI(1) + 2048);
        s.mob[0].kind = MOB_ZOMBIE;
        s.mob[0].b.x = s.who[0].pl.x; s.mob[0].b.z = s.who[0].pl.z + FXI(1) + 2048; s.mob[0].b.vx = s.mob[0].b.vz = 0;
        in.press = SIM_BREAK; sim_step(w, &s, &in); in.press = 0;
        n = got_ach(&s, ACH_MONSTER);
    }
    CHECK(n && !s.mob[0].health, "killing a zombie reports the first monster");
    memset(s.mob, 0, sizeof(s.mob));
    put_mob(&s, 0, MOB_PIG, 50, FXI(8), FXI(120), FXI(8));
    s.who[0].riding = 1; s.who[0].ach_n = 0;
    ach_ride_tick(&s, &s.who[0]);
    s.mob[0].b.y = FXI(114); s.mob[0].b.on_ground = 1;
    ach_ride_tick(&s, &s.who[0]);
    CHECK(got_ach(&s, ACH_PIG), "a ridden pig landing from 6 blocks reports it");
    s.mob[0].kind = MOB_MINECART; s.who[0].ach_n = 0;
    ach_ride_tick(&s, &s.who[0]);
    s.mob[0].b.x += FXI(800); s.mob[0].b.z += FXI(599);
    ach_ride_tick(&s, &s.who[0]);
    CHECK(!got_ach(&s, ACH_RAIL), "999.6 blocks is not yet 1 km");
    s.mob[0].b.z += FXI(1);
    ach_ride_tick(&s, &s.who[0]);
    CHECK(got_ach(&s, ACH_RAIL), "a minecart 1 km from where it began reports On A Rail");
    s.who[0].riding = 0;
    memset(s.mob, 0, sizeof(s.mob));
    free(w);
    printf("0.9.3 parity ok\n");
}

/* ---- 0.9.4: a new column's light in steps (the DSi speed pass) ---- */
static Column *find_col(World *w, int32_t cx, int32_t cz)
{
    int i;
    for (i = 0; i < w->dim * w->dim; i++) if (w->cols[i].cx == cx && w->cols[i].cz == cz) return &w->cols[i];
    return NULL;
}

/* 0.9.3's loading: each column's sections, then its light in one go; returns 0 when nothing is left */
static int once_part(World *w)
{
    if (w->part_on && w->part_sy == WORLD_SECS_Y) {
        Column *c = find_col(w, w->part_cx, w->part_cz);
        int sy;
        for (sy = 0; sy < WORLD_SECS_Y; sy++) sec_light_fill(w, &c->sec[sy]->s, 0);
        c->loaded = 1;
        light_column_once(w, c);
        w->part_on = 0;
        return 1;
    }
    if (!w->part_on && !world_missing(w)) return 0;
    world_stream_part(w);
    return 1;
}
static void fill_once(World *w) { while (once_part(w)) { } }

static void fill_mode(World *w, int mode, uint32_t *r)
{
    if (mode == 0) { fill(w); return; }
    while (w->part_on || world_missing(w)) {
        if (mode == 1) world_stream_part(w);
        else { *r = *r * 1664525u + 1013904223u; world_stream_units(w, 100 + (int)((*r >> 8) % 4000)); }
    }
}

static long light_diff(World *a, World *b, long *cells)
{
    long bad = 0;
    int i, sy, k;
    for (i = 0; i < a->dim * a->dim; i++) {
        Column *c = &a->cols[i], *d = world_column(b, c->cx, c->cz);
        if (!c->loaded) continue;
        if (!d) { bad += 1000; continue; }
        for (sy = 0; sy < WORLD_SECS_Y; sy++) {
            { const uint8_t *l1 = TL(&c->sec[sy]->s), *l2 = TL(&d->sec[sy]->s); for (k = 0; k < SEC_CELLS; k++) bad += l1[k] != l2[k]; }
            { const bid_t *b1 = TB(&c->sec[sy]->s), *b2 = TB(&d->sec[sy]->s); bad += memcmp(b1, b2, SEC_CELLS * sizeof(bid_t)) != 0; }
            *cells += SEC_CELLS;
        }
    }
    return bad;
}

static void test_light094(void)
{
    static bid_t out[SEC_CELLS];
    /* places: version 1 to 5 ground with caves and lakes, a version 5 big oak, the Nether's lava sea and glowstone */
    struct { uint64_t seed; int gen; int32_t cx, cz, dx, dz; } P[7] = {
        { 500, 1, 0, 0, 1, 0 }, { 99, 2, 3, -5, 0, 1 }, { 1234, 3, 9, 9, 1, 1 }, { 4242, 4, 37, -11, 1, 0 },
        { 1234, 5, 0, 0, 1, 0 }, { 4242, 5, NETHER_X0 / 16 + 40, 3, 1, 0 }, { 77, 5, NETHER_X0 / 16 - 2, -7, 1, 0 } };
    World *a = new_world(2, 3000), *b = new_world(2, 3000);
    long bad = 0, cells = 0, lamps_missed = 0, lava = 0, leaves = 0, glow = 0, cave = 0;
    uint32_t r = 7;
    int p, mode, step, x, z, sy, i, oak = 0;

    /* a big oak for place 4: the first version 5 column of seed 1234 with a tall trunk above the ground */
    for (z = -6; z <= 6 && !oak; z++) for (x = -6; x <= 6 && !oak; x++) {
        int logs = 0;
        for (sy = 4; sy < WORLD_SECS_Y; sy++) {
            gen_section(1234, 5, x * 9, sy, z * 9, out);
            for (i = 0; i < SEC_CELLS; i++) logs += out[i] == B_LOG;
        }
        if (logs >= 12) { P[4].cx = x * 9; P[4].cz = z * 9; oak = 1; }
    }
    CHECK(oak, "0.9.4 found a big oak to light");

    for (p = 0; p < 7; p++) for (mode = 0; mode < 3; mode++) {
        world_reset(a, P[p].seed, NULL); world_reset(b, P[p].seed, NULL);
        a->gen = b->gen = (uint16_t)P[p].gen;
        for (step = 0; step < 4; step++) {           /* walk on, so new columns light beside old ones and slots are reused */
            world_set_center(a, P[p].cx + step * P[p].dx * 2, P[p].cz + step * P[p].dz);
            world_set_center(b, P[p].cx + step * P[p].dx * 2, P[p].cz + step * P[p].dz);
            fill_mode(a, mode, &r);
            fill_once(b);
            bad += light_diff(a, b, &cells);
        }
        if (mode) continue;
        for (i = 0; i < a->dim * a->dim; i++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
            const Section *s = &a->cols[i].sec[sy]->s;
            int k;
            for (k = 0; k < SEC_CELLS; k++) {
                int base = state_base(sec_get(s, k));
                lava += base == B_LAVA; glow += base == B_GLOWSTONE;
                leaves += base == B_LEAVES || base == B_BIRCH_LEAVES || base == B_SPRUCE_LEAVES;
                cave += sec_get(s, k) == B_AIR && (sec_light_get(s, k) >> 4) > 0 && (sec_light_get(s, k) >> 4) < 15 && sy < 4;
            }
        }
    }
    printf("  light 0.9.4: %ld cells compared (lava %ld, glowstone %ld, leaves %ld, dim cave air %ld): %ld differ\n",
           cells, lava, glow, leaves, cave, bad);
    CHECK(!bad && cells > 5000000 && lava && glow && leaves > 1000 && cave, "0.9.4 the stepped light is the one-go light, cell for cell");
    CHECK(a->lost_light == 0 && b->lost_light == 0, "0.9.4 light queues did not overflow");

    /* blocks changed beside a column while its light is in steps: the same light as the one-go pass lighting it after
     * the change (the column is not loaded until its last step, so the change cannot reach into it before) */
    {
        long ebad = 0, edits = 0;
        int round;
        for (round = 0; round < 16; round++) {
            int when = 1 + (round * 3) % 30, n;
            world_reset(a, 900 + (uint64_t)round, NULL); world_reset(b, 900 + (uint64_t)round, NULL);
            a->gen = b->gen = (uint16_t)(round & 1 ? 5 : 3);
            world_set_center(a, round * 3, 0); world_set_center(b, round * 3, 0);
            fill(a); fill_once(b);
            world_set_center(a, round * 3 + 1, 0); world_set_center(b, round * 3 + 1, 0);
            while (world_missing(a) || a->part_on) {
                world_stream_part(a);
                once_part(b);
                if (!(a->part_on && a->part_sy == WORLD_SECS_Y)) continue;
                for (n = 0; a->part_on; n++) {      /* the light in small steps, and the change at step when */
                    if (n == when || ((round & 1) && n == when + 18)) {
                        int32_t ex = (a->part_cx - 1) * 16 + 15 - (int32_t)(r % 2), ez = a->part_cz * 16 + (int32_t)((r >> 3) % 16), ey;
                        bid_t to;
                        r = r * 1664525u + 1013904223u;
                        for (ey = WORLD_H - 2; ey > 1 && world_get(a, ex, ey, ez) == B_AIR; ey--) { }
                        to = (r >> 20) % 3 == 0 ? B_TORCH : (r >> 20) % 3 == 1 ? B_AIR : B_STONE;
                        if (to == B_TORCH) ey++;
                        if (to == B_STONE) ey += 2;
                        world_set(a, ex, ey, ez, to); world_set(b, ex, ey, ez, to);
                        world_set(a, ex, ey - 1, ez - 1, B_AIR); world_set(b, ex, ey - 1, ez - 1, B_AIR);
                        edits++;
                    }
                    world_stream_units(a, 250);
                }
                once_part(b);                       /* b lights it in one go, after the change */
            }
            ebad += light_diff(a, b, &cells);
        }
        CHECK(!ebad && edits > 30, "0.9.4 changes beside a column being lit leave the one-go light");
    }

    /* the sections a new column's light looks for lamps in: every section that holds a light-giving block says so */
    for (p = 1; p <= 5; p++) for (z = -3; z <= 3; z++) for (x = -3; x <= 3; x++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
        int32_t cx = x * 11 + (p == 5 && (x & 1) ? NETHER_X0 / 16 : 0), cz = z * 7;
        if (gen_section(4242 + (uint64_t)p, p, cx, sy, cz, out)) continue;
        for (i = 0; i < SEC_CELLS; i++) lamps_missed += !!(BLOCK_FL[out[i]] & BFL_EMIT);
    }
    CHECK(!lamps_missed, "0.9.4 new ground says which sections may hold lamps");
    {   /* the Nether's terrain, made faster, is what 0.9.3 made */
        uint32_t nh = 0;
        for (z = -3; z < 3; z++) for (x = -3; x < 3; x++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
            gen_section(4242, 5, NETHER_X0 / 16 + x * 5 + 1, sy, z * 3 - 1, out);
            nh = ov_crc32_blocks(nh, out);
        }
            CHECK(nh == 0xE5FD7F0Au, "0.9.4 the Nether's terrain is unchanged");   /* 1.9.8: was 5C7D64B6 (same by name). 1.8.4: was F79DBA96 (same by name). 1.8.2: was 7B2D0097 (same by name). 1.7.4: was 313FF9FE (same by name). 1.7.3: was 88BFE242 (same by name). 1.6.3: was EFA0F375 (same by name). 1.5: was BA049CFD (same by name). 1.4.1: was 00156858; 1.4: was 4FCDABDE, state ids moved (same by name); 1.3: was ACA7F84F; 27 new blocks moved the
                                                 * state ids (the same by name: compared against 1.2.5, every terrain 1 to 6) */   /* 0.9.7: was 555AAD0F; state ids moved (same by name) */   /* was 2BF08D08 before the floating-snow fix: the
                                                                                 * area reaches overworld columns west of the Nether; with snow as before it is 2BF08D08 */
    }

    /* light_column (stepped, in one go) after edits agrees with the old pass too */
    {
        static uint8_t want[WORLD_SECS_Y][SEC_CELLS];
        Column *c;
        world_reset(a, 31, NULL);
        a->gen = 5;
        world_set_center(a, 0, 0);
        fill(a);
        random_edits(a, 300, 5);
        c = world_column(a, 0, 0);
        for (sy = 0; sy < WORLD_SECS_Y; sy++) sec_light_fill(a, &c->sec[sy]->s, 0);
        light_column_once(a, c);
        for (sy = 0; sy < WORLD_SECS_Y; sy++) memcpy(want[sy], TL(&c->sec[sy]->s), SEC_CELLS);
        for (sy = 0; sy < WORLD_SECS_Y; sy++) sec_light_fill(a, &c->sec[sy]->s, 0);
        light_column(a, c);
        for (sy = 0, bad = 0; sy < WORLD_SECS_Y; sy++) bad += memcmp(want[sy], TL(&c->sec[sy]->s), SEC_CELLS) != 0;
        CHECK(!bad, "0.9.4 light_column after edits is the old pass's light");
    }
    free(a);
    free(b);
}
/* 0.9.4: the DSi speed pass changed how meshes, cave links, light after a block change, TNT blasts and the
 * tick's hashing are worked out, never what comes out. Every value pinned here is what 0.9.3 (b1cc643) gave. */
static int dsi094_left;                      /* TNT still standing after the blasts */
static uint32_t dsi094_blast(World *w, Sim *s, int n, int32_t x0, int32_t z0, uint32_t *world_h)
{
    SimIn in;
    int i, x, y, z, y0;
    memset(&in, 0, sizeof(in));
    world_reset(w, 4242, NULL);
    w->gen = 5;
    w->lean_mesh = 1;
    world_set_center(w, x0 >> 4, z0 >> 4);
    fill(w);
    sim_init(s, 0);
    for (y0 = WORLD_H - 1; y0 > 0 && !BLOCKS[world_get(w, x0, y0, z0)].solid; y0--) { }
    y0 -= n;
    s->who[0].pl.x = FXI(x0 + 12) + 2048; s->who[0].pl.z = FXI(z0) + 2048; s->who[0].pl.y = FXI(y0 + n + 3); s->who[0].fall_top = s->who[0].pl.y;
    s->creative = 1;
    s->time = 1000;
    for (y = 0; y < n; y++) for (z = 0; z < n; z++) for (x = 0; x < n; x++) sim_set_block(w, s, x0 + x, y0 + y, z0 + z, B_TNT);
    sim_set_block(w, s, x0, y0 + n - 1, z0, B_AIR);
    tnt_prime(w, s, x0, y0 + n - 1, z0, 3);
    for (i = 0; i < 90; i++) sim_step(w, s, &in);
    for (y = 0; y < n; y++) for (z = 0; z < n; z++) for (x = 0; x < n; x++) dsi094_left += world_get(w, x0 + x, y0 + y, z0 + z) == B_TNT;
    while (world_mesh_step(w, 1000)) { }
    *world_h = mesh_area_hash(w, 2);
    return sim_digest(s);
}
static void test_dsi094(void)
{
    static Sim s;
    World *w = new_world(3, 4500);
    uint32_t mesh = 0, conn = 0, blast = 0, h, hw;
    int k, i, sy;

    /* 1. meshes and light at the DSi's costliest spots (the sea at 600,-180, the spruce forest at 64,2600),
     *    lean and full, before and after 400 block changes (water, lava, fences, lamps, torches among them) */
    for (k = 0; k < 4; k++) {
        static const int SPOT[2][2] = { {600, -180}, {64, 2600} };
        world_reset(w, 4242, NULL);
        w->gen = 5;
        w->lean_mesh = (uint8_t)(k & 1);
        world_set_center(w, SPOT[k >> 1][0] >> 4, SPOT[k >> 1][1] >> 4);
        fill(w);
        while (world_mesh_step(w, 1000)) { }
        h = mesh_area_hash(w, 2); mesh = ow_crc32(mesh, &h, 4);
        speed_edits(w, 400, 94 + k);
        while (world_mesh_step(w, 1000)) { }
        h = mesh_area_hash(w, 2); mesh = ow_crc32(mesh, &h, 4);
    }
    w->lean_mesh = 0;

    /* 2. the cave links of sections filled at random from nearly empty to nearly full, so the flood meets
     *    every case: under 256 solid cells, single open cells, long runs, sealed pockets and full sections */
    {
        uint32_t r = 2094;
        Column *c;
        world_reset(w, 9, NULL);
        w->gen = 5;
        world_set_center(w, 0, 0);
        fill(w);
        c = world_column(w, 0, 0);
        for (k = 0; k < 48; k++) {
            int x, y, z, pct = 40 + k * 60 / 48;
            int32_t by = 16 + (k % 6) * 16;
            for (y = 0; y < 16; y++) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
                r = r * 1664525u + 1013904223u;
                world_set(w, x, by + y, z, (int)((r >> 8) % 100) < pct ? B_STONE : (r >> 30) == 0 ? B_GLASS : B_AIR);
            }
            if (k % 8 == 7) for (i = 0; i < 16; i++) world_set(w, i, by + 8, i, B_AIR);   /* a thin open diagonal */
            sy = by >> 4;
            mesh_section(w, c, sy);
            conn = ow_crc32(conn, c->sec[sy]->conn, 6);
        }
        h = cull_hash(w, 5, 40, 5); conn = ow_crc32(conn, &h, 4);
    }

    /* 3. TNT: one block, then a 3 x 3 x 3 chain, on land and in the sea; and the busy tick for 300 ticks */
    {
        static const int BL[3][3] = { {1, 600, -180}, {3, 600, -180}, {3, 64, 2600} };
        for (k = 0; k < 3; k++) {
            h = dsi094_blast(w, &s, BL[k][0], BL[k][1], BL[k][2], &hw);
            blast = ow_crc32(blast, &h, 4); blast = ow_crc32(blast, &hw, 4);
        }
    }
    {
        World *b = new_world(2, 3000);
        SimIn in;
        memset(&in, 0, sizeof(in));
        busy_scene(b, &s, 1);
        for (i = 0; i < 300; i++) {
            if (i % 4 == 0) for (k = 4; k <= 9; k++) music_play(b, &s, k, 101, 6);
            sim_step(b, &s, &in);
        }
        h = sim_digest(&s); blast = ow_crc32(blast, &h, 4);
        free(b);
    }
    printf("  dsi 0.9.4: meshes %08X, cave links %08X, blasts and busy tick %08X\n", (unsigned)mesh, (unsigned)conn, (unsigned)blast);
    /* 0.9.3 gave 67A2995A and FB1A34F4; the 0.9.4 quality-of-life part (no floating snow, snow on leaves, sneaking) alone
     * gives FF52968E and 1FDA7426, and the speed changes on top of it give the same, so they still change nothing */
    /* 1.3.1: DEECE3CC (was FF52968E): the TNT, note blocks and dispensers there are plain cubes now (see 0.8.2's check) */
    /* 1.5: 80DAD36F (was DEECE3CC): trunk sides inside leaves left out of the lean mesh */
    /* 2.0: 15919DBF (was 80DAD36F): chests are smaller than a block, as in 0.8.2's check */
    CHECK(mesh == 0x15919DBFu, "0.9.4: meshes and light at the DSi's costliest spots are byte for byte what 0.9.3 made");
    CHECK(conn == 0x402CC54Cu, "0.9.4: cave links are what 0.9.3's flood found");
    printf("BLASTPIN %08X\n", (unsigned)blast);
    CHECK(blast == 0x91D23C67u,   /* 2.1: was A2F1F9FA, creatures come to other spots.  2.0: was F024DA1B, a chest near by is smaller than a block.  1.9.8: was 066BADDF, running water has a picture number of its own in the mesh. Before: was 09223070, plain items start at 1024, and room for 128 stacks on the ground, so a big blast keeps more of what it broke. Was 88D07A56, health and damage count to 100 and new ores moved state ids. 1.8.4: was 8A1F184C, state ids moved, and no monster comes in view or nearer than 24 in the open. 1.8.3: was C39B3884, the Vampire comes in the Creeper's place and monsters need full darkness. 1.8.2: was 9234A068, state ids moved. 1.8.1: was E14AFDD6, far animals wait and new land has herds. 1.7.4: was 56723458, state ids moved. 1.7.3: was A388D117, state ids moved. 1.6.3: was FC0CEDD4, state ids moved. 1.5: was 3580988E, state ids moved, and penned animals are checked. 1.4.1: was 36CA048C, state ids moved */ "0.9.4: TNT blasts and the busy tick end in the same state as in 0.9.3");   /* 1.4: was 8DD2B0F8; plain items
                                                     * start at 512 and the building blocks moved state ids, nothing else. 0.9.7: was 1FDA7426;
                                                     * the state ids the huge mushroom blocks moved, alone, give this (the rules change nothing here) */
    CHECK(w->lost_quads == 0 && w->lost_light == 0 && dsi094_left == 0, "0.9.4: the check areas fit the pools and every TNT went off");

    /* 4. the remembered column: a slot reused by a column far away is never taken for the old one */
    {
        int bad = 0;
        world_reset(w, 5, NULL);
        world_set_center(w, 0, 0);
        fill(w);
        world_set(w, 3, WORLD_H - 2, 3, B_GLOWSTONE);
        bad += world_get(w, 3, WORLD_H - 2, 3) != B_GLOWSTONE;
        world_set_center(w, w->dim, 0);                  /* the same slots now hold columns one width east */
        fill(w);
        bad += world_get(w, 3, WORLD_H - 2, 3) != B_BEDROCK || world_column(w, 0, 0) != NULL;   /* unloaded reads as solid */
        bad += world_get(w, w->dim * 16 + 3, WORLD_H - 2, 3) != B_AIR;
        world_set_center(w, 0, 0);
        fill(w);
        bad += world_column(w, 0, 0) == NULL || world_get(w, 3, WORLD_H - 2, 3) != B_AIR;   /* made again from the seed */
        CHECK(!bad, "0.9.4: block lookups never use a column that has left its slot");
    }
    free(w);
    printf("0.9.4 dsi ok\n");
}

/* 0.9.4: quality of life. Thin snow never hangs over air: generation leaves none where a cave opened the ground (every
 * terrain version that has snow), and in play snow with nothing to lie on goes on the next update or random tick,
 * leaving nothing behind, while snowfall only lands where it can lie. Sprinting: 1.3 times as fast, not when sneaking,
 * hungry or running into a wall, and it tires the player more. Beta's sneaking: slow, and never off an edge.
 * Auto-jump: up a one-block rise, never into a wall two high, nor while sneaking */
static fx32 qol_walk(World *w, Sim *s, SimIn *in, fx32 x, fx32 z, uint16_t yaw, int ticks, fx32 *top)
{
    int k;
    s->who[0].pl.x = x; s->who[0].pl.y = FXI(101); s->who[0].pl.z = z; s->who[0].pl.vx = s->who[0].pl.vy = s->who[0].pl.vz = 0; s->who[0].pl.on_ground = 1;
    in->yaw = yaw; in->fwd = 1;
    step_n(w, s, in, 1);                                /* settles on the floor */
    s->who[0].pl.x = x; s->who[0].pl.z = z;
    if (top) *top = s->who[0].pl.y;
    for (k = 0; k < ticks; k++) {
        sim_step(w, s, in);
        if (top && s->who[0].pl.y > *top) *top = s->who[0].pl.y;
    }
    in->fwd = 0;
    return yaw ? s->who[0].pl.x - x : s->who[0].pl.z - z;
}

static void test_qol094(void)
{
    static bid_t col[WORLD_SECS_Y * SEC_CELLS];
    static Sim s;
    static const uint64_t SEEDS[3] = { 1234, 4242, 987654321ull };
    World *w = new_world(2, 6000);
    SimIn in;
    long snow[6] = { 0 }, floating = 0;
    int g, si, cx, cz, sy, x, y, z, i, drops = 0;
    fx32 walk, run, d, top;
    uint16_t tired;

    /* generation: no floating snow in versions 3 to 5 (0.9.3 left about one snow cell in 13 over a cave opening) */
    for (g = 3; g <= 5; g++) for (si = 0; si < 3; si++) for (cz = -5; cz < 5; cz++) for (cx = -5; cx < 5; cx++) {
        for (sy = 0; sy < WORLD_SECS_Y; sy++) gen_section(SEEDS[si], g, cx * 9, sy, cz * 9, col + sy * SEC_CELLS);
        for (y = 1; y < WORLD_H; y++) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
            if (col[(y >> 4) * SEC_CELLS + CIDX(x, y & 15, z)] != B_SNOW_LAYER) continue;
            snow[g]++;
            if (!sim_snow_holds(col[((y - 1) >> 4) * SEC_CELLS + CIDX(x, (y - 1) & 15, z)])) floating++;
        }
    }
    printf("  0.9.4 thin snow: gen 3 %ld, gen 4 %ld, gen 5 %ld cells, %ld floating\n", snow[3], snow[4], snow[5], floating);
    CHECK(snow[3] > 1000 && snow[4] == snow[3] && snow[5] > 1000 && floating == 0, "generated thin snow always lies on something");
    CHECK(sim_snow_holds(B_STONE) && sim_snow_holds(B_LEAVES) && sim_snow_holds(B_SPRUCE_LEAVES) && sim_snow_holds(B_GRASS)
          && !sim_snow_holds(B_AIR) && !sim_snow_holds(B_GLASS) && !sim_snow_holds(B_ICE) && !sim_snow_holds(B_STONE_SLAB)
          && !sim_snow_holds(B_SNOW_LAYER) && !sim_snow_holds(B_WATER) && !sim_snow_holds(B_TALL_GRASS)
          && !sim_snow_holds(B_FENCE), "snow lies on full blocks and leaves only, as in Beta");

    /* in play: the block under snow goes, and so does the snow, with nothing dropped; a saved world's floating snow
     * goes on its random tick; snow on stone and on leaves stays */
    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(0) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);
    world_set(w, 5, 101, 5, B_DIRT); world_set(w, 5, 102, 5, B_SNOW_LAYER);
    world_set(w, 7, 101, 7, B_LEAVES); world_set(w, 7, 102, 7, B_SNOW_LAYER);   /* leaves away from logs would decay: */
    world_set(w, 7, 101, 7, (bid_t)state_from_name("oak_leaves[persistent=true]"));   /* placed ones stay */
    world_set(w, 9, 102, 9, B_SNOW_LAYER);              /* left over air by an old version */
    sim_set_block(w, &s, 5, 101, 5, B_AIR);
    step_n(w, &s, &in, 3);
    for (i = 0; i < DROP_MAX; i++) if (s.drop[i].k.count && s.drop[i].k.item == I_SNOWBALL) drops++;
    CHECK(world_get(w, 5, 102, 5) == B_AIR && !drops, "snow goes with what held it up, leaving nothing");
    CHECK(sim_grow(w, &s, 9, 102, 9, 0) && world_get(w, 9, 102, 9) == B_AIR, "floating snow goes on its random tick");
    CHECK(!sim_grow(w, &s, 7, 102, 7, 0) && world_get(w, 7, 102, 7) == B_SNOW_LAYER, "snow on leaves stays");
    sim_set_block(w, &s, 7, 103, 7, B_STONE); sim_set_block(w, &s, 7, 103, 7, B_AIR);   /* an update next to it */
    step_n(w, &s, &in, 3);
    CHECK(world_get(w, 7, 102, 7) == B_SNOW_LAYER, "an update keeps snow on leaves (0.9.3 popped it)");
    world_set(w, 7, 102, 7, B_AIR); world_set(w, 7, 101, 7, B_AIR);
    world_set(w, 9, 101, 9, B_STONE); world_set(w, 9, 102, 9, B_SNOW_LAYER);
    CHECK(!sim_grow(w, &s, 9, 102, 9, 0) && world_get(w, 9, 102, 9) == B_SNOW_LAYER, "snow on stone stays");
    world_set(w, 9, 102, 9, B_AIR); world_set(w, 9, 101, 9, B_AIR);

    /* sprinting: along open floor (x = 0.5 runs south past the wall), 30 ticks each */
    s.who[0].food = 100; s.who[0].tired = 0;
    walk = qol_walk(w, &s, &in, 2048, FXI(-5), 0, 30, NULL);
    tired = s.who[0].tired;
    s.who[0].tired = 0;
    in.held = SIM_SPRINT;
    run = qol_walk(w, &s, &in, 2048, FXI(-5), 0, 30, NULL);
    CHECK(s.who[0].sprinting && run > walk + walk / 5 && run < walk + walk / 2, "sprinting is about 1.3 times walking");
    s.who[0].tired = (uint16_t)(s.who[0].tired + (100 - s.who[0].food) * HUNGER_COST);   /* 1.9.8: a point of food goes every 200 */
    CHECK(s.who[0].tired > tired * 3, "sprinting tires the player more");
    printf("  0.9.4 30 ticks: walk %d, sprint %d (1/4096 blocks); tiredness %d and %d\n", (int)walk, (int)run, (int)tired, (int)s.who[0].tired);
    s.who[0].food = 30;
    d = qol_walk(w, &s, &in, 2048, FXI(-5), 0, 30, NULL);
    CHECK(!s.who[0].sprinting && d == walk, "no sprinting with 3 drumsticks or fewer");
    s.who[0].food = 100; in.down = 1;
    d = qol_walk(w, &s, &in, 2048, FXI(-5), 0, 30, NULL);
    CHECK(!s.who[0].sprinting && d < walk / 2, "no sprinting while sneaking, and sneaking is slow");
    in.down = 0;
    qol_walk(w, &s, &in, FXI(8) + 2048, FXI(8), 0, 20, NULL);   /* into the wall at z 11 */
    CHECK(!s.who[0].sprinting && s.who[0].pl.z < FXI(11), "a wall stops sprinting");
    in.held = 0;

    /* sneaking at the edge of a pit (from x 19 on): it stops there, where walking falls in */
    for (z = 2; z < 9; z++) for (x = 19; x < 24; x++) for (y = 97; y <= 100; y++) world_set(w, x, y, z, B_AIR);
    in.down = 1;
    qol_walk(w, &s, &in, FXI(16) + 2048, FXI(5), 16384, 60, NULL);
    CHECK(s.who[0].pl.y == FXI(101) && s.who[0].pl.x > FXI(18) + 2048 && s.who[0].pl.x < FXI(19) + 1229, "sneaking never walks off an edge");
    in.down = 0;
    qol_walk(w, &s, &in, FXI(16) + 2048, FXI(5), 16384, 30, NULL);
    CHECK(s.who[0].pl.y < FXI(100), "walking does");
    s.who[0].health = 100;

    /* auto-jump: up a step one block high; not with it off, not into two blocks, nor sneaking; never off an edge */
    for (z = 3; z < 9; z++) for (x = -6; x < 3; x++) world_set(w, x, 101, z, B_COBBLE);
    in.held = SIM_AUTOJUMP;
    qol_walk(w, &s, &in, 2048, 2048, 0, 30, &top);
    CHECK(s.who[0].pl.y >= FXI(102) && s.who[0].pl.y < FXI(102) + 256 && s.who[0].pl.z > FXI(4), "auto-jump goes up a one-block step");
    in.held = 0;
    qol_walk(w, &s, &in, 2048, 2048, 0, 30, &top);
    CHECK(top == FXI(101) && s.who[0].pl.z < FXI(3), "without it the step stops the player");
    in.held = SIM_AUTOJUMP; in.down = 1;
    qol_walk(w, &s, &in, 2048, 2048, 0, 30, &top);
    CHECK(top == FXI(101), "no auto-jump while sneaking");
    in.down = 0;
    for (x = -6; x < 3; x++) world_set(w, x, 102, 3, B_COBBLE);
    qol_walk(w, &s, &in, 2048, 2048, 0, 30, &top);
    CHECK(top == FXI(101) && s.who[0].pl.z < FXI(3), "no auto-jump into a wall two blocks high");
    for (z = 3; z < 9; z++) { world_set(w, 0, 101, z, B_STONE_SLAB); world_set(w, 0, 102, z, B_AIR); }
    qol_walk(w, &s, &in, 2048, 2048, 0, 30, &top);
    CHECK(top < FXI(101) + 2048 + 512 && s.who[0].pl.z > FXI(4), "a slab is stepped onto, not jumped");
    qol_walk(w, &s, &in, FXI(16) + 2048, FXI(5), 16384, 30, &top);
    CHECK(top == FXI(101) && s.who[0].pl.y < FXI(100), "auto-jump never jumps off an edge");
    in.held = 0;
    for (z = 3; z < 9; z++) for (x = -6; x < 3; x++) { world_set(w, x, 101, z, B_AIR); world_set(w, x, 102, z, B_AIR); }
    free(w);
    printf("0.9.4 quality of life ok\n");
}

/* 0.9.5: terrain 6 (the shape part): land, biomes, plants and trees, and nothing ever floats */
static void test_terrain095(void)
{
    enum { N = 8 };
    static const int32_t AT[2][2] = { { -30, 50 }, { -50, 12 } };   /* desert, savanna and a river; taiga, forest and sea */
    static bid_t area[N * N][WORLD_SECS_Y * SEC_CELLS];
    static bid_t a[SEC_CELLS], b[SEC_CELLS];
    const uint64_t seed = 12345;
    int seen[BIOME_ALL] = { 0 }, nb = 0, maxh = 0, i, k, cx, cz, sy, x, y, z, agree = 1;
    long ocean = 0, river = 0, trees = 0, cactus = 0, snow = 0, floating = 0, touching = 0;

    for (k = 0; k < 2; k++) {
        for (cz = 0; cz < N; cz++) for (cx = 0; cx < N; cx++) {
            int32_t X = AT[k][0] + cx, Z = AT[k][1] + cz;
            const G6Col *c;
            for (sy = 0; sy < WORLD_SECS_Y; sy++) gen_section(seed, 6, X, sy, Z, area[cz * N + cx] + sy * SEC_CELLS);
            c = g6_col(seed, X, Z);
            for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
                ocean += c->biome[z][x] == BIOME_OCEAN;
                river += c->biome[z][x] == BIOME_RIVER;
                if (c->h[z + 1][x + 1] > maxh) maxh = c->h[z + 1][x + 1];
                if (c->biome[z][x] != gen_biome_at(seed, 6, X * 16 + x, Z * 16 + z)) agree = 0;
            }
        }
        for (cz = 0; cz < N; cz++) for (cx = 0; cx < N; cx++) for (y = 1; y < WORLD_H; y++) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
            const bid_t *col = area[cz * N + cx];
            bid_t id = col[(y >> 4) * SEC_CELLS + CIDX(x, y & 15, z)], below = col[((y - 1) >> 4) * SEC_CELLS + CIDX(x, (y - 1) & 15, z)];
            int base = state_base(id), d;
            if (base == B_LOG || base == B_BIRCH_LOG || base == B_SPRUCE_LOG) trees += below == B_DIRT;
            if (id == B_SNOW_LAYER) { snow++; floating += !sim_snow_holds(below); continue; }
            if (!(BLOCKS[id].flags & BF_PLANT) && id != B_CACTUS && id != B_SUGAR_CANE) continue;
            if (id == B_CACTUS && below != id) cactus++;
            if (below != id && (!BLOCKS[below].solid || BLOCKS[below].liquid)) floating++;
            if (id != B_CACTUS) continue;
            for (d = 0; d < 4; d++) {                       /* its 4 sides, inside the area */
                int nx = cx * 16 + x + (d == 0) - (d == 1), nz = cz * 16 + z + (d == 2) - (d == 3);
                bid_t s;
                if (nx < 0 || nz < 0 || nx >= N * 16 || nz >= N * 16) continue;
                s = area[(nz >> 4) * N + (nx >> 4)][(y >> 4) * SEC_CELLS + CIDX(nx & 15, y & 15, nz & 15)];
                if (s == B_CACTUS || BLOCKS[s].solid) touching++;
            }
        }
    }
    for (z = -256; z < 256; z += 8) for (x = -256; x < 256; x += 8) seen[gen_biome_at(seed, 6, x, z)] = 1;
    for (i = 0; i < BIOME_ALL; i++)
        nb += seen[i] && i != BIOME_OCEAN && i != BIOME_RIVER && i != BIOME_BEACH && i != BIOME_SNOWY && i != BIOME_MOUNTAINS;
    printf("  terrain 6: biomes %d of 11, ocean %ld%%, river cells %ld, max height %d, trees %ld, cactus %ld, snow %ld, floating %ld,"
           " cactus touching %ld\n", nb, ocean * 100 / (2 * N * N * 256), river, maxh, trees, cactus, snow, floating, touching);
    CHECK(floating == 0 && touching == 0, "terrain 6: nothing floats and no cactus touches cactus or a solid block");
    CHECK(nb >= 8 && agree, "terrain 6: most of Beta's biomes, and g6_biome agrees with the column cache");
    CHECK(maxh > SEA_LEVEL && maxh < WORLD_H - 4 && trees > 0 && cactus > 0 && snow > 0, "terrain 6: land, trees, cactus and snow");

    /* order independence: the same section after other columns, from far off, in another order */
    for (i = 0; i < 3; i++) {
        int sx = i * 5 - 3, sz = 7 - i * 4, s2 = 3 + i;
        gen_section(seed, 6, sx, s2, sz, a);
        for (sy = WORLD_SECS_Y - 1; sy >= 0; sy--) { gen_section(seed, 6, sx + 1, sy, sz - 1, b); gen_section(seed, 6, sx - 40, sy, sz + 9, b); }
        gen_section(seed, 6, sx, s2, sz, b);
        CHECK(!memcmp(a, b, sizeof(a)), "terrain 6: a section does not depend on what was made before it");
    }
}

/* 0.9.5: terrain 6 under the ground: caves, lakes, ores, springs and dungeons, with nothing breaching water or hanging
 * over air, g6_open agreeing with the carving, the same sections in any order, and the Nether's fire and mushrooms */
int g6_open(uint64_t seed, int32_t x, int y, int32_t z);
int g6_lake_kind(uint64_t seed, int32_t cx, int32_t cz);
int g6_spring_spots(uint64_t seed, int32_t cx, int sy, int32_t cz, int32_t xyz[16][3], int lava[16]);
int g6_surface(uint64_t seed, int32_t x, int32_t z);
#define U95_N 6
typedef struct { long caves, lava, cnt[B_COUNT]; int lakes, springs, dungeons, breach, missed, kept; } U95;
static bid_t u95_w[U95_N * U95_N * WORLD_SECS_Y * SEC_CELLS];
static bid_t u95_at(int n, int x, int y, int z)          /* x, z: 0 to n * 16 - 1 across the n x n columns */
{
    return u95_w[(((z >> 4) * n + (x >> 4)) * WORLD_SECS_Y + (y >> 4)) * SEC_CELLS + CIDX(x & 15, y & 15, z & 15)];
}

static void u95_area(uint64_t seed, int32_t cx0, int32_t cz0, int n, U95 *u)
{
    static uint8_t spring[U95_N * 16][WORLD_H][U95_N * 2];
    static const int8_t D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    Dungeon dd[U95_N * U95_N];
    int nd = 0, x, y, z, i, k, sy;
    memset(spring, 0, sizeof(spring));
    for (z = 0; z < n; z++) for (x = 0; x < n; x++) {
        for (sy = 0; sy < WORLD_SECS_Y; sy++) {
            int32_t sp[16][3];
            int lv[16], ns;
            bid_t *o = u95_w + ((z * n + x) * WORLD_SECS_Y + sy) * SEC_CELLS;
            gen_section(seed, 6, cx0 + x, sy, cz0 + z, o);
            for (i = 0; i < SEC_CELLS; i++) u->cnt[state_base(o[i])]++;
            ns = g6_spring_spots(seed, cx0 + x, sy, cz0 + z, sp, lv);
            for (k = 0; k < ns; k++) {
                int lx = (int)(sp[k][0] - cx0 * 16), lz = (int)(sp[k][2] - cz0 * 16);
                bid_t id = o[CIDX(lx & 15, sp[k][1] & 15, lz & 15)];
                if (BLOCKS[id].liquid && !BLOCKS[id].level) { u->springs++; spring[lx][sp[k][1]][lz >> 3] |= (uint8_t)(1u << (lz & 7)); }
            }
        }
        if (!((cx0 + x) & 1) && !((cz0 + z) & 1)) u->lakes += g6_lake_kind(seed, cx0 + x, cz0 + z) != 0;
        if (gen_dungeon(seed, 6, cx0 + x, cz0 + z, &dd[nd])) { u->dungeons++; nd++; }
    }
    for (z = 1; z < n * 16 - 1; z++) for (x = 1; x < n * 16 - 1; x++) {
        int h = g6_surface(seed, cx0 * 16 + x, cz0 * 16 + z);
        for (y = 1; y < WORLD_H - 1; y++) {
            bid_t id = u95_at(n, x, y, z), dn = u95_at(n, x, y - 1, z);
            int sp = spring[x][y][z >> 3] >> (z & 7) & 1, side_open = 0, d, op, dun = 0;
            for (d = 0; d < 4; d++) {
                bid_t nb = u95_at(n, x + D[d][0], y, z + D[d][1]);
                side_open |= nb == B_AIR || BLOCKS[nb].liquid == LIQ_LAVA;
            }
            if (BLOCKS[id].liquid == LIQ_WATER && !sp && (side_open || dn == B_AIR || BLOCKS[dn].liquid == LIQ_LAVA)) u->breach++;
            if ((BLOCKS[id].flags & BF_FALLS) && (dn == B_AIR || BLOCKS[dn].liquid)) u->breach++;
            if (y > h) continue;                        /* the ground block and what lies under it */
            for (k = 0; k < nd; k++)
                if (abs((int)(cx0 * 16 + x - dd[k].x)) <= dd[k].hx && abs((int)(cz0 * 16 + z - dd[k].z)) <= dd[k].hz
                    && y >= dd[k].y - 1 && y <= dd[k].y + 4) dun = 1;
            if (dun || sp) continue;
            op = g6_open(seed, cx0 * 16 + x, y, cz0 * 16 + z);
            if (id == B_AIR || BLOCKS[id].liquid) {     /* under the ground: only the carving opens it */
                u->caves += id == B_AIR;
                u->lava += BLOCKS[id].liquid == LIQ_LAVA;
                if (!op) u->missed++;
            } else if (op) u->kept++;
        }
    }
}

static void test_under095(void)
{
    static U95 u;
    static bid_t s1[SEC_CELLS], a[SEC_CELLS], b[SEC_CELLS];
    const uint64_t seed = 12345;
    int same = 1, x, z, i, k, fire = 0, mush = 0, floating = 0, other = 0;
    memset(&u, 0, sizeof(u));
    u95_area(seed, -4, -13, 5, &u);                     /* a lava lake and a dungeon */
    u95_area(seed, 5, 1, U95_N, &u);                    /* water lakes; the area kept for the order check */
    printf("  terrain 6 under: caves %ld air cells, lava %ld, lakes %d, coal %ld, iron %ld, gold %ld, redstone %ld, diamond %ld,"
           " lapis %ld, springs %d, dungeons %d, breaches %d\n", u.caves, u.lava, u.lakes, u.cnt[B_COAL_ORE], u.cnt[B_IRON_ORE],
           u.cnt[B_GOLD_ORE], u.cnt[B_REDSTONE_ORE], u.cnt[B_DIAMOND_ORE], u.cnt[B_LAPIS_ORE], u.springs, u.dungeons, u.breach);
    printf("  terrain 6 g6_open: missed %d, kept by the water and sand rules %d\n", u.missed, u.kept);
    CHECK(u.breach == 0, "terrain 6: no cave or lake breaches water, nothing falls into one");
    CHECK(u.missed == 0, "terrain 6: g6_open says open wherever the carving opened the ground");
    CHECK(u.caves > 1000 && u.lakes > 0 && u.cnt[B_COAL_ORE] > u.cnt[B_IRON_ORE] && u.cnt[B_IRON_ORE] > u.cnt[B_GOLD_ORE]
          && u.cnt[B_DIAMOND_ORE] > 0 && u.cnt[B_LAPIS_ORE] > 0 && u.springs > 0 && u.dungeons > 0, "terrain 6 has caves, lakes, ores, springs and dungeons");
    for (k = 0; k < 6; k++) {                           /* the same sections again, in another order, after other land */
        int cx = (k * 5) % U95_N, cz = (k * 3 + 1) % U95_N, sy = 7 - k;
        gen_section(777, 6, 40 + k, 2, -9, s1);
        gen_section(seed, 6, 5 + cx, sy, 1 + cz, s1);
        if (memcmp(s1, u95_w + ((cz * U95_N + cx) * WORLD_SECS_Y + sy) * SEC_CELLS, sizeof(s1))) same = 0;
    }
    CHECK(same, "terrain 6: a section is the same whatever was made before it");
    /* the Nether: fire and mushrooms on netherrack (or soul sand), nothing else changed from terrain 5's */
    for (z = 0; z < 4; z++) for (x = 0; x < 4; x++) for (k = 0; k < WORLD_SECS_Y; k++) {
        gen_section(seed, 5, NETHER_X0 / 16 + 3 + x, k, z - 2, a);
        gen_section(seed, 6, NETHER_X0 / 16 + 3 + x, k, z - 2, b);
        for (i = 0; i < SEC_CELLS; i++) if (a[i] != b[i]) {
            int ok = a[i] == B_AIR && (i >> 8) > 0, g = ok ? b[i - 256] : 0;   /* CIDX: y is the high part */
            if (b[i] == B_FIRE) fire++;
            else if (b[i] == B_RED_MUSHROOM || b[i] == B_BROWN_MUSHROOM) mush++;
            else other++;
            if (!ok || (g != B_NETHERRACK && g != B_SOUL_SAND)) floating++;
        }
    }
    printf("  terrain 6 Nether: fire %d, mushrooms %d, floating %d\n", fire, mush, floating);
    CHECK(fire > 0 && mush > 0 && !floating && !other, "terrain 6's Nether: fire and mushrooms, on the ground");
}

/* 0.9.6: every texture and icon redrawn: none flat or missing, cut-outs still see-through, cubes solid, the tools told
 * apart, coal and charcoal different, the tinted ones pale grey-green; one checksum pins them all */
static void test_tex096(void)
{
    static uint16_t px[256], a[256], b[256];
    static const int CUT[] = { T_GLASS, T_LEAVES, T_BIRCH_LEAVES, T_SPRUCE_LEAVES, T_DOOR_TOP, T_BIRCH_DOOR_TOP, T_SPRUCE_DOOR_TOP,
                               T_IRON_DOOR_TOP, T_TALL_GRASS, T_DANDELION, T_ROSE, T_DEAD_BUSH, T_SUGAR_CANE, T_BROWN_MUSHROOM,
                               T_RED_MUSHROOM, T_FERN, T_OAK_SAPLING, T_BIRCH_SAPLING, T_SPRUCE_SAPLING, T_TORCH, T_RTORCH_ON,
                               T_RTORCH_OFF, T_TORCH_LEAN, T_LADDER, T_TRAPDOOR, T_COBWEB, T_SPAWNER, T_FIRE, T_BED_SIDE, T_WHEAT, T_IRON_BARS };
    static const int SOLID[] = { T_STONE, T_GRASS_TOP, T_GRASS_SIDE, T_DIRT, T_COBBLE, T_PLANKS, T_LOG_SIDE, T_LOG_TOP, T_SAND,
                                 T_WATER, T_BEDROCK, T_COAL_ORE, T_IRON_ORE, T_GOLD_ORE, T_DIAMOND_ORE, T_LAPIS_ORE, T_REDSTONE_ORE,
                                 T_GRAVEL, T_SANDSTONE_SIDE, T_LAVA, T_OBSIDIAN, T_ICE, T_SNOW, T_BRICK, T_WOOL, T_MOSSY_COBBLE,
                                 T_IRON_BLOCK, T_GOLD_BLOCK, T_DIAMOND_BLOCK, T_LAPIS_BLOCK, T_DOOR_LOW, T_IRON_DOOR_LOW, T_CAKE_SIDE,
                                 T_BOOKSHELF, T_TNT_SIDE, T_NOTE_BLOCK, T_STONE_BRICKS, T_CHISELED_STONE_BRICKS, T_TERRACOTTA,   /* 1.4 */
                                 T_DYED_TERRACOTTA + 15, T_CUT_SANDSTONE, T_CHISELED_RED_SANDSTONE, T_PODZOL_SIDE, T_ROOTED_DIRT,
                                 T_PATH_TOP, T_STRIPPED_SPRUCE, T_STRIPPED_OAK_TOP };
    static const item_t TOOLS[5][4] = {
        { I_WOOD_PICK, I_WOOD_SAW, I_WOOD_SHOVEL, I_WOOD_SWORD }, { I_COPPER_PICK, I_COPPER_SAW, I_COPPER_SHOVEL, I_COPPER_SWORD },
        { I_IRON_PICK, I_IRON_SAW, I_IRON_SHOVEL, I_IRON_SWORD }, { I_TUNGSTEN_PICK, I_TUNGSTEN_SAW, I_TUNGSTEN_SHOVEL, I_TUNGSTEN_SWORD },
        { I_DIAMOND_PICK, I_DIAMOND_SAW, I_DIAMOND_SHOVEL, I_DIAMOND_SWORD } };
    uint32_t sum = 0, sum13 = 0, sum14 = 0, sum15 = 0;   /* 1.3: the textures and icons from 1.3 on have a checksum of their own (1.4's too) */
    int t, i, j, k, m, flat = 0, magenta = 0, clear_ok = 1, solid_ok = 1, empty = 0, alike = 0, tint_ok = 1;
    for (t = 0; t < T_COUNT; t++) {                     /* some variety in every texture: at least 4 colours (3 for thin ones) */
        int n = 0;
        tex_generate(t, px);
        if (t < T_GRANITE) sum = ow_crc32(sum, px, sizeof(px));
        else if (t <= T_TINTED_GLASS) sum13 = ow_crc32(sum13, px, sizeof(px));
        else if (t < T_JUNGLE_SIDE) sum14 = ow_crc32(sum14, px, sizeof(px));
        else sum15 = ow_crc32(sum15, px, sizeof(px));   /* 1.5's own */
        for (i = 0; i < 256; i++) {
            magenta += px[i] == (uint16_t)(0x8000 | (31 << 10) | 31);
            if (!(px[i] & 0x8000)) continue;
            for (j = 0; j < i && px[j] != px[i]; j++) {}
            n += j == i;
        }
        if (n < ((t == T_GLASS || t == T_DEAD_BUSH || t == T_COBWEB) ? 3 : 4)) {   /* these three are plain on purpose */
            flat++;
            printf("  texture %d has only %d colours\n", t, n);
        }
    }
    for (k = 0; k < (int)(sizeof(CUT) / sizeof(CUT[0])); k++) {
        tex_generate(CUT[k], px);
        for (i = 0, m = 0; i < 256; i++) m += !(px[i] & 0x8000);
        if (m < 8) { clear_ok = 0; printf("  texture %d should be see-through in places\n", CUT[k]); }
    }
    for (k = 0; k < (int)(sizeof(SOLID) / sizeof(SOLID[0])); k++) {
        tex_generate(SOLID[k], px);
        for (i = 0; i < 256; i++) if (!(px[i] & 0x8000)) { solid_ok = 0; printf("  texture %d has a hole\n", SOLID[k]); break; }
    }
    for (t = I_STICK; t < I_END; t++) {                 /* every icon draws something with some shading */
        int n = 0, on = 0;
        item_icon((item_t)t, px);
        if (t < I_RAW_IRON) sum = ow_crc32(sum, px, sizeof(px)); else if (t < I_BIRCH_BOAT) sum13 = ow_crc32(sum13, px, sizeof(px)); else sum15 = ow_crc32(sum15, px, sizeof(px));
        for (i = 0; i < 256; i++) {
            if (!(px[i] & 0x8000)) continue;
            on++;
            for (j = 0; j < i && px[j] != px[i]; j++) {}
            n += j == i;
        }
        if (on < 8 || n < 2 || (n < 3 && t != I_STRING && t != I_STICK)) { empty++; printf("  icon %d: %d texels, %d colours\n", t, on, n); }
    }
    for (m = 0; m < 5; m++) for (i = 0; i < 4; i++) for (j = i + 1; j < 4; j++) {   /* each tool's shape differs from the others' */
        int d = 0;
        item_icon(TOOLS[m][i], a);
        item_icon(TOOLS[m][j], b);
        for (k = 0; k < 256; k++) d += (a[k] & 0x8000) != (b[k] & 0x8000);
        if (d < 12) { alike++; printf("  icons %d and %d differ in only %d texels\n", TOOLS[m][i], TOOLS[m][j], d); }
    }
    item_icon(I_COAL, a);
    item_icon(I_CHARCOAL, b);
    for (k = 0, m = 0; k < 256; k++) m += a[k] != b[k];
    for (t = 0, k = 0; t < T_COUNT; t++) {              /* the tinted ones: pale grey-green, so a tint can colour them */
        int r = 0, g = 0, bl = 0, n = 0;
        if (!tex_tinted(t)) continue;
        k++;
        tex_generate(t, px);
        for (i = 0; i < 256; i++) if (px[i] & 0x8000) { r += px[i] & 31; g += (px[i] >> 5) & 31; bl += (px[i] >> 10) & 31; n++; }
        r /= n; g /= n; bl /= n;
        if (!(g > r && g > bl && g - (r < bl ? r : bl) < 10 && g >= 18)) { tint_ok = 0; printf("  tinted texture %d is %d,%d,%d\n", t, r, g, bl); }
    }
    CHECK(!magenta && !flat, "every texture is drawn, none a flat colour");
    CHECK(clear_ok && solid_ok, "cut-out textures keep see-through texels; whole cubes have none");
    CHECK(!empty, "every item has an icon with some shading");
    CHECK(!alike && m > 40, "pickaxe, saw, shovel and sword icons differ; coal and charcoal differ");
    CHECK(tint_ok && k == 8 && tex_tinted(T_GRASS_TOP) == 1   /* 1.7.4: and long grass and large fern, both halves */ && tex_tinted(T_LEAVES) == 2 && !tex_tinted(T_BIRCH_LEAVES)
          && !tex_tinted(T_GRASS_SIDE), "grass top, tall grass, fern and oak leaves are the tinted ones, pale grey-green");
    tex_generate(T_DOOR_LOW, a);
    tex_generate(T_SPONGE, b);
    for (k = 0, m = 0; k < 256; k++) m += a[k] != b[k];
    CHECK(m > 200, "the oak door has its own texture (it wore the sponge's)");
    printf("  tex 0.9.6: %d textures, %d icons, checksum %08X (1.3's own: %08X, 1.4's: %08X)\n", T_COUNT, I_END - I_STICK, (unsigned)sum,
           (unsigned)sum13, (unsigned)sum14);
    /* 0.9.7: was 11E70927 with 204 textures; the four huge mushroom textures were added at the end.
     * 1.2: was 22E1A94E; the six wall torch textures stand upright now (the mesh leans them).
     * 1.3.2: was 98134CE9 (1.3's own 1C50D924); stone (and the ores on it), dirt, sand, clay, wool, farmland, obsidian
     * and Ashstone were redrawn clearer.
     * 1.4: was 88625BCF (1.3's own 1047D2C1); stone and dirt drawn finer, and the ores on stone with them */
    /* 1.9.8: was E669636C; the art: gear, ores, gems and the weak old blocks drawn again */
    /* 2.0: was 9A74BABB; chests drawn again */
    CHECK(sum == 0x0845513Eu, "the 0.9.6 textures and icons are the ones pinned (redraw one on purpose: pin the new checksum)");
    CHECK(sum13 == SUM13_PIN, "1.3's textures and icons are the ones pinned");
    CHECK(sum14 == SUM14_PIN, "1.4's textures are the ones pinned");
}

/* 0.9.7: difficulty, armour on every hurt, creatures' falls and drowning, mushrooms that spread, pop off and grow huge */
static int rules097_count(World *w, bid_t id, int32_t x0, int32_t y0, int32_t z0, int32_t x1, int32_t y1, int32_t z1)
{
    int32_t x, y, z;
    int n = 0;
    for (y = y0; y <= y1; y++) for (z = z0; z <= z1; z++) for (x = x0; x <= x1; x++) n += world_get(w, x, y, z) == id;
    return n;
}
static long rules097_quads(World *w, int lean)       /* every section meshed again, the DSi's lean way or the PC's */
{
    int dx, dz, sy;
    long n = 0;
    w->lean_mesh = (uint8_t)lean;
    for (dz = -2; dz <= 2; dz++) for (dx = -2; dx <= 2; dx++) {
        Column *c = world_column(w, dx, dz);
        if (c) for (sy = 0; sy < WORLD_SECS_Y; sy++) c->sec[sy]->dirty = 1;
    }
    while (world_mesh_step(w, 1000)) { }
    for (dz = -2; dz <= 2; dz++) for (dx = -2; dx <= 2; dx++) {
        Column *c = world_column(w, dx, dz);
        if (c) for (sy = 0; sy < WORLD_SECS_Y; sy++) n += c->sec[sy]->quads;
    }
    w->lean_mesh = 0;
    return n;
}
static void test_rules097(void)
{
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    static Save sv;
    World *w = new_world(2, 6000);
    SimIn in;
    WorldMeta m;
    Mob *mb;
    int d, i, k, x, z, lost[4], ok, died, pitch;
    int32_t y;
    long q0, q1, q2, lq0, lq1, lq2;
    RayHit r;
    static const int ZOMBIE_LOST[4] = { 0, 20, 30, 45 };

    /* the platform: stone 24 x 24 at y 100, high in the open sky, the player in the middle */
    world_reset(w, 4242, NULL);                       /* classic terrain: nothing here reaches past 70 */
    fill(w);
    for (z = -4; z < 32; z++) for (x = -4; x < 32; x++) world_set(w, x, 100, z, B_STONE);
    sim_init(&s, 0);
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    s.time = 1000;
    memset(&in, 0, sizeof(in));
    CHECK(sim_difficulty(&s) == DIFF_NORMAL && !strcmp(difficulty_name(DIFF_PEACEFUL), "Peaceful")
          && !strcmp(difficulty_name(DIFF_HARD), "Hard"), "0.9.7 a new Sim is Normal");

    /* 1. a monster's hit by difficulty (Beta: none, half and one, as is, half again); a wolf's and a fall's stay */
    for (d = 0, ok = 1; d < DIFF_COUNT; d++) {
        sim_set_difficulty(&s, d);
        s.who[0].health = 100; sim_hurt(&s, &s.who[0], 30, HURT_MOB + MOB_ZOMBIE); lost[d] = 100 - s.who[0].health;
        s.who[0].health = 100; sim_hurt(&s, &s.who[0], 20, HURT_MOB + MOB_WOLF); ok &= s.who[0].health == 80;
        s.who[0].health = 100; sim_hurt(&s, &s.who[0], 20, HURT_FALL); ok &= s.who[0].health == 80;
        s.who[0].health = 100; sim_hurt(&s, &s.who[0], 5, HURT_SHOT); ok &= s.who[0].health == (!d ? 100 : d == DIFF_HARD ? 93 : 95);
    }
    CHECK(!memcmp(lost, ZOMBIE_LOST, sizeof(lost)) && ok, "0.9.7 a zombie's 30 takes 0, 20, 30, 45 by difficulty; wolves and falls as they were");
    printf("  rules 0.9.7: a zombie's 30 takes %d, %d, %d, %d on Peaceful, Easy, Normal, Hard\n", lost[0], lost[1], lost[2], lost[3]);

    /* 2. armour: everything but starving, as in Beta */
    sim_set_difficulty(&s, DIFF_NORMAL);
    s.who[0].armor[0].item = I_DIAMOND_HELMET; s.who[0].armor[1].item = I_DIAMOND_CHEST; s.who[0].armor[2].item = I_DIAMOND_LEGS; s.who[0].armor[3].item = I_DIAMOND_BOOTS;
    for (i = 0; i < ARMOR_N; i++) { s.who[0].armor[i].count = 1; s.who[0].armor[i].used = 0; }
    s.who[0].armor_carry = 0;
    s.who[0].health = 100; sim_hurt(&s, &s.who[0], 50, HURT_LAVA);  ok = s.who[0].health == 90;
    s.who[0].health = 100; sim_hurt(&s, &s.who[0], 50, HURT_DROWN); ok &= s.who[0].health == 90;
    s.who[0].health = 100; sim_hurt(&s, &s.who[0], 50, HURT_FIRE);  ok &= s.who[0].health == 90;
    s.who[0].health = 100; sim_hurt(&s, &s.who[0], 50, HURT_FALL);  ok &= s.who[0].health == 90;
    s.who[0].health = 100; sim_hurt(&s, &s.who[0], 10, HURT_STARVE); ok &= s.who[0].health == 90;
    CHECK(ok && s.who[0].armor[1].used > 0, "0.9.7 armour cuts lava, drowning, fire and falls, not starving, and wears");
    memset(s.who[0].armor, 0, sizeof(s.who[0].armor));
    s.who[0].armor_carry = 0;

    /* 3. the pause menu's change goes through the Sim, kept in the packed state and the save */
    in.held = SIM_PAUSED; in.op = OP_DIFFICULTY; in.a = DIFF_HARD;
    sim_step(w, &s, &in);
    in.a = 9;
    sim_step(w, &s, &in);
    memset(&in, 0, sizeof(in));
    CHECK(sim_difficulty(&s) == DIFF_HARD, "0.9.7 OP_DIFFICULTY sets it, and a bad value is left alone");
    mb = mob_add(&s, MOB_PIG, 3, 101, 3);
    CHECK(mb != NULL, "a pig");
    s.mob_air[mb - s.mob] = 77; s.mob_fall[mb - s.mob] = FXI(2) + 5;
    sim_pack(&s, buf);
    sim_unpack(&t, buf);
    CHECK(sim_digest(&t) == sim_digest(&s) && t.difficulty == DIFF_HARD && t.mob_air[mb - s.mob] == 77
          && t.mob_fall[mb - s.mob] == FXI(2) + 5, "0.9.7 difficulty, breath and falls pack and unpack");
    {
        World *v = new_world(1, 3000);
        memset(&m, 0, sizeof(m));
        m.seed = 97;
        strcpy(m.name, "Rules");
        CHECK(system("rm -rf build/t_rules097") == 0, "clear");
        mkdir("build/t_rules097", 0777);
        CHECK(save_create(&sv, "build/t_rules097", &m), "create");
        world_reset(v, m.seed, &sv);
        fill(v);
        CHECK(save_checkpoint(&sv, v, &s), "checkpoint");
        CHECK(save_open(&sv, "build/t_rules097") && sv.sim.difficulty == DIFF_HARD && sv.sim.mob[0].kind == MOB_PIG
              && sv.sim.mob_air[0] == 77 && sv.sim.mob_fall[0] == FXI(2) + 5, "0.9.7 difficulty, breath and falls are saved");
        sim_set_difficulty(&s, DIFF_NORMAL);
        CHECK(save_checkpoint(&sv, v, &s) && save_open(&sv, "build/t_rules097") && sv.sim.difficulty == DIFF_NORMAL, "and changed");
        world_reset(v, 0, NULL);
        free(v);
    }
    memset(s.mob, 0, sizeof(s.mob));
    memset(s.mob_air, 0, sizeof(s.mob_air));
    memset(s.mob_fall, 0, sizeof(s.mob_fall));

    /* 4. starving: stops at 5 hearts on Easy, half a heart on Normal, kills on Hard */
    s.who[0].food = 0; s.who[0].tired = 0;
    sim_set_difficulty(&s, DIFF_EASY);   s.who[0].health = 65; step_n(w, &s, &in, 400); ok = s.who[0].health == 50;
    sim_set_difficulty(&s, DIFF_NORMAL); s.who[0].health = 15;  step_n(w, &s, &in, 400); ok &= s.who[0].health == 5;
    sim_set_difficulty(&s, DIFF_HARD);   s.who[0].health = 15;  died = (step_n(w, &s, &in, 400) & SIM_EV_DIED) != 0;
    CHECK(ok && died, "0.9.7 starving stops at 50 (Easy) and 5 (Normal), and kills on Hard");
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    s.who[0].pl.vx = s.who[0].pl.vy = s.who[0].pl.vz = 0;

    /* 5. Peaceful: monsters go (not wolves), none come, half a heart a second back and the food fills */
    sim_set_difficulty(&s, DIFF_PEACEFUL);
    CHECK(mob_add(&s, MOB_ZOMBIE, 5, 101, 5) && mob_add(&s, MOB_SLIME, 6, 101, 5) && mob_add(&s, MOB_WOLF, 7, 101, 5), "three creatures");
    s.who[0].health = 50; s.who[0].food = 20;
    step_n(w, &s, &in, 1);
    for (i = 0, k = 0, d = 0; i < MOB_MAX; i++) { k += s.mob[i].health && rules_monster(s.mob[i].kind); d += s.mob[i].health && s.mob[i].kind == MOB_WOLF; }
    CHECK(!k && d == 1, "0.9.7 Peaceful takes the monsters away, not the wolf");
    s.time = DAY_TICKS / 2 + 1000;
    for (i = 0, k = 0; i < 1200; i++) {
        sim_step(w, &s, &in);
        for (d = 0; d < MOB_MAX; d++) k += s.mob[d].health && rules_monster(s.mob[d].kind);
    }
    CHECK(!k && s.who[0].health == 100 && s.who[0].food == FOOD_MAX, "0.9.7 no monster all night on Peaceful; health and food back");
    memset(s.mob, 0, sizeof(s.mob));
    s.time = 1000;
    sim_init(&t, 1);                                    /* a creative Sim for the creatures: nothing goes for the player */
    t.who[0].pl = s.who[0].pl; t.who[0].fall_top = s.who[0].fall_top; t.time = 1000;
    sim_step(w, &t, &in);

    /* 6. creatures fall as the player does: 11 blocks take 8; a chicken flaps, a slime bounces; a spider stays calm */
    {
        static const int K[4] = { MOB_PIG, MOB_CHICKEN, MOB_SPIDER, MOB_SLIME };
        int hp0[4], idx[4];
        for (k = 0; k < 4; k++) {
            Mob *c = mob_add(&t, K[k], 3 + k * 5, 112, 20);
            c->size = 1; c->health = K[k] == MOB_SLIME ? 1 : c->health;
            c->b.yaw = 0; c->wait = 200; c->flags = 0;
            idx[k] = (int)(c - t.mob); hp0[k] = c->health;
        }
        step_n(w, &t, &in, 60);
        CHECK(t.mob[idx[0]].health == hp0[0] - 40, "0.9.7 a pig that falls 11 blocks loses 40");
        CHECK(t.mob[idx[1]].health == hp0[1] && t.mob[idx[3]].health == hp0[3], "0.9.7 a chicken and a slime take no fall");
        CHECK(t.mob[idx[2]].health == hp0[2] - 40 && !(t.mob[idx[2]].flags & MF_ANGRY), "0.9.7 a spider falls, and is not made angry");
        printf("  rules 0.9.7: from 11 blocks a pig %d -> %d, a chicken %d -> %d, a spider %d -> %d\n", hp0[0], t.mob[idx[0]].health,
               hp0[1], t.mob[idx[1]].health, hp0[2], t.mob[idx[2]].health);
    }
    memset(t.mob, 0, sizeof(t.mob));

    /* 7. drowning: a zombie held under by a roof runs out of breath after 15 seconds; a squid never does */
    for (k = 0; k < 2; k++) {
        int32_t cx = 22 + k * 4;
        for (y = 101; y <= 104; y++) for (z = 3; z <= 5; z++) for (x = cx - 1; x <= cx + 1; x++)
            world_set(w, x, y, z, (x == cx && z == 4 && y < 104) ? B_WATER : B_STONE);
    }
    {
        Mob *zb = mob_add(&t, MOB_ZOMBIE, 22, 101, 4), *sq = mob_add(&t, MOB_SQUID, 26, 101, 4);
        int zi = (int)(zb - t.mob), si = (int)(sq - t.mob), h20;
        step_n(w, &t, &in, 290);
        h20 = t.mob[zi].health;
        step_n(w, &t, &in, 110);
        CHECK(h20 == 100 && t.mob[zi].health > 0 && t.mob[zi].health <= 60 && t.mob[si].health == 50,
              "0.9.7 a zombie under water drowns slowly after its breath runs out; a squid is at home");
        printf("  rules 0.9.7: a zombie under a roof of water: %d after 290 ticks, %d after 400\n", h20, t.mob[zi].health);
    }
    memset(t.mob, 0, sizeof(t.mob));
    memset(t.mob_air, 0, sizeof(t.mob_air));

    /* 8. mushrooms: in the open (light 15) one pops off as an item; in a dark box one spreads till 5 are near */
    world_set(w, 4, 101, 4, B_BROWN_MUSHROOM);
    CHECK(sim_grow(w, &t, 4, 101, 4, 1) && world_get(w, 4, 101, 4) == B_AIR && drops_of(&t, B_BROWN_MUSHROOM) == 1,
          "0.9.7 a mushroom in bright light pops off");
    world_set(w, 8, 101, 8, B_BROWN_MUSHROOM);           /* under a leaf: the sky light is still 13 or more, but it stays */
    world_set(w, 8, 103, 8, B_LEAVES);
    ok = (world_light(w, 8, 101, 8) >> 4) >= 13;
    CHECK(ok && !sim_grow(w, &t, 8, 101, 8, 1) && world_get(w, 8, 101, 8) == B_BROWN_MUSHROOM,
          "0.9.7 a mushroom in a tree's shade stays, whatever the sky light");
    world_set(w, 8, 101, 8, B_AIR);
    world_set(w, 8, 103, 8, B_AIR);
    for (y = 100; y <= 104; y++) for (z = 23; z <= 29; z++) for (x = 23; x <= 29; x++)
        world_set(w, x, y, z, (y == 100 || y == 104 || x == 23 || x == 29 || z == 23 || z == 29) ? B_STONE : B_AIR);
    world_set(w, 26, 101, 26, B_RED_MUSHROOM);
    ok = (world_light(w, 25, 101, 25) & 0xFF) == 0;
    for (i = 0, k = 0; i < 400; i++) k += sim_grow(w, &t, 26, 101, 26, (uint32_t)i * 32);
    CHECK(ok && k == 4 && rules097_count(w, B_RED_MUSHROOM, 24, 101, 24, 28, 103, 28) == 5,
          "0.9.7 in the dark a mushroom spreads, and stops when 5 are near");
    for (i = 0, k = 0; i < 64; i++) k += sim_grow(w, &t, 26, 101, 26, (uint32_t)i * 32 + 1);
    CHECK(!k, "0.9.7 most turns it does nothing");
    world_set(w, 25, 101, 24, B_TORCH);
    world_set(w, 24, 101, 24, B_RED_MUSHROOM);
    CHECK(sim_grow(w, &t, 24, 101, 24, 32) && world_get(w, 24, 101, 24) == B_AIR, "0.9.7 a torch's light (13 beside it) pops one off too");

    /* 9. huge mushrooms from bone meal, on dirt or grass with room */
    q0 = rules097_quads(w, 0);
    lq0 = rules097_quads(w, 1);
    world_set(w, 4, 100, 14, B_GRASS);
    world_set(w, 4, 101, 14, B_BROWN_MUSHROOM);
    t.who[0].inv.s[0].item = I_BONE_MEAL; t.who[0].inv.s[0].count = 5;
    t.who[0].pl.x = FXI(4) + 2048; t.who[0].pl.y = FXI(101); t.who[0].pl.z = FXI(11) + 2048; t.who[0].pl.yaw = 0;
    for (pitch = -1000; pitch > -14000; pitch -= 250) {
        t.who[0].pl.pitch = (int16_t)pitch;
        r = player_raycast(w, &t.who[0].pl);
        if (r.hit && r.x == 4 && r.y == 101 && r.z == 14) break;
    }
    in.sel = 0; in.yaw = 0; in.pitch = (int16_t)pitch; in.press = SIM_PLACE;
    t.creative = 0; t.who[0].health = 100;
    sim_step(w, &t, &in);
    memset(&in, 0, sizeof(in));
    k = rules097_count(w, B_MUSHROOM_STEM, 4, 101, 14, 4, 107, 14);
    CHECK(k >= 4 && k <= 6 && rules097_count(w, B_BROWN_CAP, 1, 101 + k, 11, 7, 101 + k, 17) == 45 && t.who[0].inv.s[0].count == 4,
          "0.9.7 bone meal on a brown mushroom grows a flat cap of 45 on a stem of 4 to 6");
    q1 = rules097_quads(w, 0);
    lq1 = rules097_quads(w, 1);
    world_set(w, 14, 100, 4, B_DIRT);
    world_set(w, 14, 101, 4, B_RED_MUSHROOM);
    CHECK(rules_huge_mushroom(w, &t, 14, 101, 4, 2) && rules097_count(w, B_MUSHROOM_STEM, 14, 101, 4, 14, 106, 4) == 6
          && rules097_count(w, B_RED_CAP, 12, 104, 2, 16, 107, 6) == 9 + 36 && world_get(w, 14, 107, 4) == B_RED_CAP
          && world_get(w, 12, 105, 4) == B_RED_CAP && world_get(w, 12, 105, 2) == B_AIR && world_get(w, 13, 105, 4) == B_AIR,
          "0.9.7 a red one is a dome: a 3 x 3 top on three rings of 12 round a stem of 6");
    q2 = rules097_quads(w, 0);
    lq2 = rules097_quads(w, 1);
    printf("  rules 0.9.7: huge mushrooms (drawn as shapes, with the shade on the floor): brown +%ld quads, red +%ld; DSi lean +%ld, +%ld\n",
           q1 - q0, q2 - q1, lq1 - lq0, lq2 - lq1);
    CHECK(q1 - q0 < 200 && q2 - q1 < 200 && lq1 - lq0 < 200 && lq2 - lq1 < 200, "0.9.7 a huge mushroom costs under 200 quads");
    world_set(w, 20, 100, 14, B_DIRT);
    world_set(w, 20, 101, 14, B_BROWN_MUSHROOM);
    world_set(w, 22, 105, 14, B_STONE);
    world_set(w, 20, 107, 14, B_STONE);
    CHECK(!rules_huge_mushroom(w, &t, 20, 101, 14, 0) && world_get(w, 20, 101, 14) == B_BROWN_MUSHROOM
          && !rules097_count(w, B_MUSHROOM_STEM, 20, 101, 14, 20, 106, 14), "0.9.7 no room: nothing grows");
    world_set(w, 10, 101, 20, B_BROWN_MUSHROOM);
    CHECK(!rules_huge_mushroom(w, &t, 10, 101, 20, 0), "0.9.7 nor on stone");
    free(w);
    printf("0.9.7 rules ok\n");
}

static void test_fixes081(void)
{
    static const bid_t IDS[] = { B_SPRUCE_PLANKS, B_BIRCH_PLANKS, B_IRON_BLOCK, B_GOLD_BLOCK };
    World *w = new_world(2, 600);
    int k;
    world_reset(w, 7, NULL);
    fill(w);
    for (k = 0; k < (int)(sizeof(IDS) / sizeof(IDS[0])); k++) {
        int32_t x = 3 + 2 * k, z = 4, y = gen_height(w->seed, x, z) + 4;
        Column *c;
        MeshChunk *m;
        int i, lit = 0, n = 0;
        world_set(w, x, y, z, IDS[k]);
        while (world_mesh_near(w, 100)) { }
        c = world_column(w, floor_shift(x, 4), floor_shift(z, 4));
        for (m = c->sec[y >> 4]->mesh; m; m = m->next) for (i = 0; i < m->n; i++) {
            const Quad *q = &m->q[i];
            if (QUAD_TEX(q) != BLOCKS[IDS[k]].tex[0]) continue;   /* 1.3.1: plain cubes now, no longer fine quads */
            n++;
            lit += (q->light >> 4) > 0;
        }
        CHECK(n == 6 && lit == 6, "a whole cube (drawn as a shape until 1.3.1) is lit on every side, not black");
        world_set(w, x, y, z, B_AIR);
    }
    free(w);
    {   /* 0.8.1: loading a section at a time gives the same ground and light as whole columns, even when the
         * centre moves away from a part-loaded column */
        World *a = new_world(2, 600), *b = new_world(2, 600);
        int guard = 0;
        world_reset(a, 99, NULL); world_reset(b, 99, NULL);
        fill(a);
        while (world_stream_part(b) && guard < 100000) guard++;
        CHECK(area_hash(a, 2, 0) == area_hash(b, 2, 0) && area_hash(a, 2, 1) == area_hash(b, 2, 1),
              "part loading gives the same blocks and light");
        world_set_center(b, 5, 0);
        world_stream_part(b); world_stream_part(b);
        world_set_center(b, 0, 0);
        world_set_center(a, 5, 0); fill(a); world_set_center(a, 0, 0); fill(a);
        world_set_center(b, 5, 0); world_stream(b, 1); world_set_center(b, 0, 0);
        guard = 0;
        while (world_stream_part(b) && guard < 100000) guard++;
        CHECK(world_missing(b) == 0 && area_hash(a, 2, 0) == area_hash(b, 2, 0), "a part-loaded column left behind is dropped and reloaded");
        free(a); free(b);
    }
    printf("0.8.1 fixes ok\n");
}

static void test_signs08(void)
{
    static Sim s;
    static Save sv;
    static Snap none;
    World *w = new_world(2, 6000);
    WorldMeta m;
    SimIn in;
    char line[SIGN_COLS + 1];
    int e, wall = -1, r, k, b;
    uint32_t ev = 0;
    const char *dir = "build/t_sign";

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(0) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);

    /* a sign on the ground stands on a post and looks back at the player; it opens to be written on */
    s.who[0].inv.s[0].item = B_SIGN; s.who[0].inv.s[0].count = 1; s.who[0].inv.sel = 0;
    in.yaw = 0; in.pitch = -12000;                      /* looking south and down at the floor */
    ev = click(w, &s, &in);
    CHECK(state_base(world_get(w, 0, 101, 1)) == B_SIGN && (ev & SIM_EV_OPEN_SIGN) && s.who[0].open == OPEN_SIGN, "a standing sign goes down and opens");
    CHECK(sign_facing(world_get(w, 0, 101, 1), &wall) == 1 && !wall, "its front looks back at the player");
    CHECK(!s.who[0].inv.s[0].count, "the sign is used up");
    e = sign_ent(&s, 0, 101, 1);
    CHECK(e >= 0, "the sign has its text entity");
    type_text(w, &s, "Hello\nVoxel X!\b\n\nabcdefghijklmnopqrst");
    CHECK(sign_line(&s.ent[e], 0, line) == 5 && !strcmp(line, "Hello"), "the first line");
    CHECK(sign_line(&s.ent[e], 1, line) == 7 && !strcmp(line, "Voxel X"), "a typed line, rubbed out by one");
    CHECK(sign_line(&s.ent[e], 2, NULL) == 0, "an empty line");
    CHECK(sign_line(&s.ent[e], 3, line) == SIGN_COLS && !strcmp(line, "abcdefghijklmno"), "a line holds 15 letters at most");
    CHECK(sign_char(&s.ent[e], 0) == 'H' && sign_char(&s.ent[e], 2 * SIGN_COLS) == ' ', "letters by index");
    in.held = SIM_PAUSED; in.op = OP_CLOSE;
    sim_step(w, &s, &in);
    in.op = 0; in.held = 0;
    CHECK(s.who[0].open == OPEN_NONE, "done closes the sign");
    /* nothing can be written once it is shut */
    type_text(w, &s, "zz");
    CHECK(sign_line(&s.ent[e], 3, NULL) == SIGN_COLS, "a shut sign takes no letters");

    /* on a wall it hangs facing away from the wall */
    for (k = 101; k < 104; k++) world_set(w, 4, k, 3, B_STONE);
    fill(w);
    s.who[0].pl.x = FXI(4) + 2048; s.who[0].pl.z = FXI(0) + 2048;
    s.who[0].inv.s[0].item = B_SIGN; s.who[0].inv.s[0].count = 1;
    in.yaw = 0; in.pitch = 0;
    step_n(w, &s, &in, 1);
    ev = click(w, &s, &in);
    CHECK(state_base(world_get(w, 4, 102, 2)) == B_WALL_SIGN && sign_facing(world_get(w, 4, 102, 2), &wall) == 1 && wall,
          "a wall sign hangs on the wall's face");
    CHECK(s.who[0].open == OPEN_SIGN && s.who[0].open_x == 4 && s.who[0].open_y == 102 && s.who[0].open_z == 2, "and opens");
    type_text(w, &s, "Wall");
    in.held = SIM_PAUSED; in.op = OP_CLOSE; sim_step(w, &s, &in); in.op = 0; in.held = 0;
    /* a sign can be aimed at and broken although it is flat */
    {
        RayHit rh = player_raycast(w, &s.who[0].pl);
        CHECK(rh.hit && rh.x == 4 && rh.y == 102 && rh.z == 2, "a wall sign can be aimed at");
    }

    /* saved with the world and loaded again */
    memset(&m, 0, sizeof(m));
    m.seed = 4242; strcpy(m.name, "Signs");
    mkdir(dir, 0777);
    snap_put(&none, dir);
    CHECK(save_create(&sv, dir, &m) && save_checkpoint(&sv, w, &s), "a world with signs saves");
    CHECK(save_open(&sv, dir), "and opens");
    e = sign_ent(&sv.sim, 0, 101, 1);
    CHECK(e >= 0 && sign_line(&sv.sim.ent[e], 0, line) == 5 && !strcmp(line, "Hello") && sign_line(&sv.sim.ent[e], 3, NULL) == SIGN_COLS,
          "the sign's text comes back");
    e = sign_ent(&sv.sim, 4, 102, 2);
    CHECK(e >= 0 && sign_line(&sv.sim.ent[e], 0, line) == 4 && !strcmp(line, "Wall"), "the wall sign's text comes back");

    /* a sign whose support goes pops off, drops a sign and takes its text along */
    sim_set_block(w, &s, 4, 102, 3, B_AIR);
    step_n(w, &s, &in, 4);
    CHECK(world_get(w, 4, 102, 2) == B_AIR && sign_ent(&s, 4, 102, 2) < 0, "the wall sign pops off with its wall");
    sim_set_block(w, &s, 0, 100, 1, B_AIR);
    step_n(w, &s, &in, 4);
    CHECK(world_get(w, 0, 101, 1) == B_AIR && sign_ent(&s, 0, 101, 1) < 0, "the standing sign pops off with its ground");
    CHECK(drops_of(&s, B_SIGN) == 2, "each drops a sign");

    /* fishing: cast into water, wait for a bite, reel in a fish */
    for (k = 0; k < 6 * 6; k++) {
        world_set(w, 8 + k % 6, 99, 3 + k / 6, B_STONE);
        world_set(w, 8 + k % 6, 100, 3 + k / 6, (bid_t)liquid_state(LIQ_WATER, 0));
    }
    fill(w);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(10) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    s.who[0].inv.s[0].item = I_FISHING_ROD; s.who[0].inv.s[0].count = 1;
    memset(&in, 0, sizeof(in));
    in.yaw = 0; in.pitch = -2000;
    step_n(w, &s, &in, 2);
    ev = click(w, &s, &in);
    b = -1;
    for (k = 0; k < ARROW_MAX; k++) if (s.arrow[k].age && s.arrow[k].from == ARROW_BOBBER) b = k;
    CHECK(b >= 0 && (ev & SIM_EV_SHOT), "the rod casts a bobber");
    for (k = 0; k < 80 && b >= 0 && s.arrow[b].pad != BOB_WATER; k++) step_n(w, &s, &in, 1);
    CHECK(b >= 0 && s.arrow[b].pad == BOB_WATER && s.arrow[b].from == ARROW_BOBBER, "the bobber lands on the water and floats");
    for (k = 0; k < 900 && b >= 0 && !BOBBER_BITING(&s.arrow[b]); k++) step_n(w, &s, &in, 1);
    CHECK(b >= 0 && BOBBER_BITING(&s.arrow[b]), "a fish bites in time");
    printf("  signs 0.8: signs saved and popped off, a fish bit after %d ticks, %d recipes\n", k, RECIPE_N);
    ev = click(w, &s, &in);
    CHECK((ev & SIM_EV_CAUGHT) && inv_count(&s.who[0].inv, I_RAW_FISH) == 1 && s.who[0].inv.s[0].used == 1, "reeling in on a bite catches a fish and wears the rod");
    for (k = 0, b = 0; k < ARROW_MAX; k++) if (s.arrow[k].age && s.arrow[k].from == ARROW_BOBBER) b++;
    CHECK(b == 0, "the bobber comes back");
    ev = click(w, &s, &in);
    ev |= click(w, &s, &in);
    CHECK(!(ev & SIM_EV_CAUGHT) && inv_count(&s.who[0].inv, I_RAW_FISH) == 1 && s.who[0].inv.s[0].used == 2, "reeling in with no bite catches nothing");
    click(w, &s, &in);
    in.sel = 1;
    step_n(w, &s, &in, 2);
    for (k = 0, b = 0; k < ARROW_MAX; k++) if (s.arrow[k].age && s.arrow[k].from == ARROW_BOBBER) b++;
    CHECK(b == 0, "putting the rod away takes the bobber in");
    CHECK(item_info(I_RAW_FISH)->smelt == I_COOKED_FISH && item_info(I_COOKED_FISH)->food > item_info(I_RAW_FISH)->food, "fish cooks and feeds");

    /* the recipes, appended after the old ones */
    r = recipe_for(B_SIGN, 3);
    CHECK(r >= 0 && RECIPES[r].table && RECIPES[r].n[0] == 6 && RECIPES[r].in[1] == I_STICK, "6 planks and a stick make 3 signs");
    r = recipe_for(I_FISHING_ROD, 1);
    CHECK(r >= 0 && RECIPES[r].in[0] == I_STICK && RECIPES[r].n[0] == 3 && RECIPES[r].in[1] == I_STRING && RECIPES[r].n[1] == 2, "fishing rod recipe");
    r = recipe_for(I_COMPASS, 1);
    CHECK(r >= 0 && RECIPES[r].in[0] == I_IRON_INGOT && RECIPES[r].n[0] == 4 && RECIPES[r].in[1] == I_REDSTONE, "compass recipe");
    r = recipe_for(I_CLOCK, 1);
    CHECK(r >= 0 && RECIPES[r].in[0] == I_GOLD_INGOT && RECIPES[r].n[0] == 4 && RECIPES[r].in[1] == I_REDSTONE, "clock recipe");
    r = recipe_for(I_MAP, 1);
    CHECK(r >= 0 && RECIPES[r].in[0] == I_PAPER && RECIPES[r].n[0] == 8 && RECIPES[r].in[1] == I_COMPASS, "map recipe");
    {
        uint16_t ic[256];
        static const item_t NEW[6] = { I_FISHING_ROD, I_RAW_FISH, I_COOKED_FISH, I_COMPASS, I_CLOCK, I_MAP };
        int j, n, all = 1;
        for (j = 0; j < 6; j++) {
            item_icon(NEW[j], ic);
            for (n = 0, k = 0; k < 256; k++) n += ic[k] != 0;
            if (n < 20) all = 0;
        }
        CHECK(all, "the new items have icons");
    }
}

static int stash_ok, stash_full;
static Save *stash_save;
static void stash_cb(void *ctx, const Column *c)
{
    World *w = (World *)ctx;
    static Sim sim;
    if (save_stash_column(stash_save, c)) { stash_ok++; return; }
    stash_full++;
    sim_init(&sim, 0);
    save_checkpoint(stash_save, w, &sim);
}

static void test_stash(World *a, World *b)
{
    static Save s;
    static Snap s1;
    static Sim sim;
    WorldMeta m;
    int k, bad = 0, seen = 0;
    const int far = 80;                                  /* columns walked east: past two regions */
    memset(&m, 0, sizeof(m));
    m.seed = 4242;
    strcpy(m.name, "Stash");
    mkdir(TS_DIR, 0777);
    snap_free(&s1);
    snap_put(&s1, TS_DIR);
    CHECK(save_create(&s, TS_DIR, &m), "stash: create");
    world_reset(a, m.seed, &s);
    stash_save = &s; stash_ok = stash_full = 0;
    a->checkpoint = stash_cb; a->checkpoint_ctx = a;
    for (k = 0; k <= far; k++) {
        world_set_center(a, k, 0);
        fill(a);
        world_set(a, k * 16 + 8, 70, 8, B_GLASS);
    }
    for (k = far; k >= 0; k -= 7) {                      /* walk back: stashed columns must come back */
        world_set_center(a, k, 0);
        fill(a);
        seen++;
        if (world_get(a, k * 16 + 8, 70, 8) != B_GLASS) bad++;
    }
    CHECK(stash_ok > far / 2, "stash: most columns left the view with no save");
    CHECK(stash_full > 0, "stash: a full save still runs when the stash spans too many regions");
    CHECK(!bad, "stash: edits come back after walking away");
    sim_init(&sim, 0);
    CHECK(save_checkpoint(&s, a, &sim) && s.nstash == 0, "stash: emptied by a save");
    a->checkpoint = NULL;
    CHECK(save_open(&s, TS_DIR), "stash: reopen");
    world_reset(b, s.meta.seed, &s);
    bad = 0;
    for (k = 0; k <= far; k += 3) {
        world_set_center(b, k, 0);
        fill(b);
        if (world_get(b, k * 16 + 8, 70, 8) != B_GLASS) bad++;
    }
    CHECK(!bad, "stash: every edit is on disk after the save");
    printf("  stash 0.7.4: %d columns left the view without a save, %d full saves, %d of %d checked\n",
           stash_ok, stash_full, seen, seen);
}


/* ---- 0.8: farming, food and dyes ---- */
static int farmland_is_wet(World *w, int32_t x, int32_t y, int32_t z)
{
    return world_get(w, x, y, z) == (bid_t)state_from_name("farmland[moisture=7]");
}

static void test_farm08(void)
{
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    World *w = new_world(2, 6000);
    SimIn in;
    uint32_t ev;
    int i, y, r, ok, tramples = 0, falls = 0, logs = 0, seeds, bites = 0;
    const MobBox *bx;
    int scale;

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    for (y = 101; y < 118; y++) for (i = 12; i < 17; i++) for (r = 12; r < 17; r++) world_set(w, i, y, r, B_AIR);
    world_set(w, 6, 103, 6, B_GLOWSTONE);               /* light for the crops, whatever the hour */
    fill(w);
    sim_init(&s, 0);
    s.time = 1000;
    memset(&in, 0, sizeof(in));
#define STAND(a, b) do { s.who[0].pl.x = FXI(a) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(b) + 2048; s.who[0].pl.vx = s.who[0].pl.vy = s.who[0].pl.vz = 0; } while (0)
#define CLICK(slot) do { memset(s.mob, 0, sizeof(s.mob)); in.sel = (uint8_t)(slot); in.press = SIM_PLACE; ev = sim_step(w, &s, &in); in.press = 0; } while (0)
    STAND(8, 8);
    step_n(w, &s, &in, 2);
    in.pitch = -PITCH_MAX;
    s.who[0].inv.s[0].item = I_WOOD_SHOVEL; s.who[0].inv.s[0].count = 1;
    s.who[0].inv.s[1].item = I_SEEDS; s.who[0].inv.s[1].count = 10;
    s.who[0].inv.s[2].item = I_BONE_MEAL; s.who[0].inv.s[2].count = 5;

    /* a hoe tills grass or dirt with air over it, and wears */
    world_set(w, 8, 100, 8, B_GRASS);
    CLICK(0);
    CHECK(state_base(world_get(w, 8, 100, 8)) == B_FARMLAND && s.who[0].inv.s[0].used == 1 && (ev & SIM_EV_PLACED), "1.9.8: a shovel tills grass into farmland");
    CHECK(world_get(w, 8, 100, 8) == B_FARMLAND, "farmland far from water is dry");
    STAND(9, 8); world_set(w, 9, 100, 8, B_STONE);
    CLICK(0);
    CHECK(world_get(w, 9, 100, 8) == B_STONE && s.who[0].inv.s[0].used == 1, "a shovel does nothing to stone");
    world_set(w, 10, 100, 8, B_DIRT); world_set(w, 10, 101, 8, B_STONE);
    STAND(8, 8);
    CHECK(BLOCKS[B_FARMLAND].solid && SHAPES[BLOCKS[B_FARMLAND].shape].n == 1, "farmland is a whole block");

    /* seeds go on farmland only, and make wheat */
    CLICK(1);
    CHECK(world_get(w, 8, 101, 8) == B_WHEAT && s.who[0].inv.s[1].count == 9, "seeds planted on farmland");
    STAND(9, 8);
    CLICK(1);
    CHECK(world_get(w, 9, 101, 8) == B_AIR && s.who[0].inv.s[1].count == 9, "seeds do not go on stone");

    /* wheat grows stage by stage to 7 on its random turns (wet farmland: every other turn) */
    for (i = 0, ok = 1; i < 7; i++) {
        int before = BLOCKS[world_get(w, 8, 101, 8)].level;
        sim_grow(w, &s, 8, 101, 8, 1);                  /* odd turn: dry farmland needs 1 in 4 */
        if (BLOCKS[world_get(w, 8, 101, 8)].level != before) ok = 0;
        sim_grow(w, &s, 8, 101, 8, 0);
        if (BLOCKS[world_get(w, 8, 101, 8)].level != before + 1) ok = 0;
    }
    CHECK(ok && world_get(w, 8, 101, 8) == (bid_t)state_from_name("wheat[age=7]"), "wheat grows through its 8 stages");
    CHECK(!sim_grow(w, &s, 8, 101, 8, 0), "grown wheat stays grown");
    {                                                   /* and on its own, from the random turns of the tick: a wet field */
        int grew = 0, dried = 0;
        bid_t wet = (bid_t)state_from_name("farmland[moisture=7]"), young = (bid_t)state_from_name("wheat[age=0]");
        for (r = 0; r < 9; r++) for (i = 14; i < 23; i++) {
            world_set(w, i, 100, r, r == 4 && i == 18 ? B_WATER : wet);
            world_set(w, i, 101, r, r == 4 && i == 18 ? B_AIR : young);
        }
        fill(w);
        STAND(4, 4);
        for (i = 0; i < 1500; i++) { memset(s.mob, 0, sizeof(s.mob)); s.who[0].health = 100; s.who[0].food = 100; sim_step(w, &s, &in); }   /* no zombies from the caves */
        for (r = 0; r < 9; r++) for (i = 14; i < 23; i++) {
            if (state_base(world_get(w, i, 101, r)) == B_WHEAT && BLOCKS[world_get(w, i, 101, r)].level > 0) grew++;
            if (state_base(world_get(w, i, 100, r)) == B_FARMLAND && world_get(w, i, 100, r) != wet) dried++;
        }
        printf("  farming 0.8: %d of 80 plants grew in 1500 ticks\n", grew);
        CHECK(grew > 5 && grew < 80 && !dried, "a wet field grows by itself, deterministically");
        STAND(8, 8);
    }

    /* grown wheat gives wheat and up to 3 seeds; young wheat gives a seed */
    memset(s.drop, 0, sizeof(s.drop));
    STAND(8, 8); in.held = SIM_BREAK; in.press = SIM_BREAK; in.sel = 3;
    sim_step(w, &s, &in); in.held = in.press = 0;
    seeds = drops_of(&s, I_SEEDS);
    CHECK(world_get(w, 8, 101, 8) == B_AIR && drops_of(&s, I_WHEAT) == 1 && seeds >= 0 && seeds <= 3, "harvesting grown wheat");
    CLICK(1);
    memset(s.drop, 0, sizeof(s.drop));
    in.held = SIM_BREAK; in.press = SIM_BREAK; in.sel = 3;
    sim_step(w, &s, &in); in.held = in.press = 0;
    CHECK(drops_of(&s, I_SEEDS) == 1 && !drops_of(&s, I_WHEAT), "young wheat gives its seed back");

    /* wheat pops off when its farmland goes */
    CLICK(1);
    memset(s.drop, 0, sizeof(s.drop));
    STAND(4, 4);
    sim_set_block(w, &s, 8, 100, 8, B_DIRT);
    step_n(w, &s, &in, 3);
    CHECK(world_get(w, 8, 101, 8) == B_AIR && drops_of(&s, I_SEEDS) == 1, "wheat with no farmland under it pops off");

    /* bone meal ripens wheat at once, and grows a sapling into a tree */
    sim_set_block(w, &s, 8, 100, 8, B_FARMLAND);
    STAND(8, 8);
    CLICK(1);
    CLICK(2);
    CHECK(world_get(w, 8, 101, 8) == (bid_t)state_from_name("wheat[age=7]") && s.who[0].inv.s[2].count == 4, "bone meal ripens wheat");
    CLICK(2);
    CHECK(s.who[0].inv.s[2].count == 4, "bone meal is not spent on grown wheat");
    world_set(w, 14, 100, 14, B_GRASS); world_set(w, 14, 101, 14, B_OAK_SAPLING);
    STAND(14, 14);
    s.rng = 7919;                                       /* 2.1: the same dice whatever the night brought: some trees need more room */
    CLICK(2);
    for (y = 101; y < 112; y++) logs += world_get(w, 14, y, 14) == B_LOG;
    CHECK(logs >= 3 && s.who[0].inv.s[2].count == 3, "bone meal grows a sapling into a tree");

    /* farmland: wet near water, dries away from it, and goes back to dirt if dry with nothing planted */
    world_set(w, 2, 100, 2, B_GRASS); world_set(w, 5, 100, 2, B_WATER);
    STAND(2, 2);
    CLICK(0);
    CHECK(world_get(w, 2, 100, 2) == (bid_t)state_from_name("farmland[moisture=7]"), "farmland by water is wet");
    world_set(w, 5, 100, 2, B_STONE);
    CHECK(sim_grow(w, &s, 2, 100, 2, 0) && world_get(w, 2, 100, 2) == B_FARMLAND, "farmland dries with the water gone");
    CHECK(sim_grow(w, &s, 2, 100, 2, 0) && world_get(w, 2, 100, 2) == B_DIRT, "dry bare farmland turns to dirt");
    world_set(w, 2, 100, 2, B_FARMLAND); world_set(w, 2, 101, 2, B_WHEAT);
    CHECK(!sim_grow(w, &s, 2, 100, 2, 0) && world_get(w, 2, 100, 2) == B_FARMLAND, "planted farmland stays, even dry");
    world_set(w, 5, 101, 2, B_WATER);
    CHECK(sim_grow(w, &s, 2, 100, 2, 0) && farmland_is_wet(w, 2, 100, 2), "water one block up wets it again");
    world_set(w, 5, 101, 2, B_AIR);
    sim_set_block(w, &s, 2, 101, 2, B_STONE);
    step_n(w, &s, &in, 3);
    CHECK(world_get(w, 2, 100, 2) == B_DIRT, "a solid block on farmland turns it to dirt");

    /* standing on farmland is fine; jumping onto it tramples it now and then */
    STAND(4, 12);
    world_set(w, 4, 100, 12, B_FARMLAND);
    step_n(w, &s, &in, 100);
    CHECK(world_get(w, 4, 100, 12) == B_FARMLAND, "walking on farmland does not trample it");
    for (i = 0; i < 40; i++) {
        world_set(w, 4, 100, 12, B_FARMLAND);
        STAND(4, 12); s.who[0].pl.y = FXI(103); s.who[0].fall_top = s.who[0].pl.y; s.who[0].health = 100;
        for (r = 0; r < 30 && !s.who[0].pl.on_ground; r++) sim_step(w, &s, &in);
        step_n(w, &s, &in, 2);
        falls++;
        tramples += world_get(w, 4, 100, 12) == B_DIRT;
    }
    CHECK(tramples > 0 && tramples < falls, "falling onto farmland tramples it about 1 time in 4");

    /* cake: placed on the floor, six bites, a little food each; not when full; never picked back up */
    world_set(w, 4, 100, 4, B_STONE);
    STAND(4, 2); s.who[0].pl.x = FXI(4) + 3686;
    in.yaw = 0; in.pitch = -7100;
    s.who[0].inv.s[3].item = B_CAKE; s.who[0].inv.s[3].count = 1;
    CLICK(3);
    CHECK(world_get(w, 4, 101, 4) == B_CAKE && !s.who[0].inv.s[3].count, "a cake is placed");
    s.who[0].food = 100;
    CLICK(4);
    CHECK(world_get(w, 4, 101, 4) == B_CAKE && s.who[0].food == 100, "a full player leaves the cake alone");
    for (i = 0; i < 8 && world_get(w, 4, 101, 4) != B_AIR; i++) {
        s.who[0].food = 50;
        CLICK(4);
        if ((ev & SIM_EV_ATE) && s.who[0].food == 65) bites++;
    }
    CHECK(bites == 6 && world_get(w, 4, 101, 4) == B_AIR, "a cake lasts six bites of 15 food");
    CHECK(BLOCKS[B_CAKE].drop == B_AIR && BLOCKS[state_from_name("cake[bites=5]")].shape == SHAPE_CAKE_3, "a cake gives nothing back; slices go from the west");

    /* bread is eaten like other food; a golden apple fills food and health */
    s.who[0].inv.s[4].item = I_BREAD; s.who[0].inv.s[4].count = 2; s.who[0].food = 50;
    in.sel = 4; in.op = OP_EAT; sim_step(w, &s, &in); in.op = 0;
    CHECK(s.who[0].food == 75 && s.who[0].inv.s[4].count == 1, "eating bread");
    s.who[0].inv.s[4].item = I_GOLDEN_APPLE; s.who[0].inv.s[4].count = 1; s.who[0].food = 100; s.who[0].health = 20;
    in.op = OP_EAT; sim_step(w, &s, &in); in.op = 0;
    CHECK(s.who[0].food == 100 && s.who[0].health == 100 && !s.who[0].inv.s[4].count, "a golden apple heals fully even when fed");

    /* dyes: what they colour, where they come from, how they mix */
    CHECK(dye_color(I_INK_SAC) == 15 && dye_color(I_LAPIS) == 11 && dye_color(I_BONE_MEAL) == 0 && dye_color(I_ROSE_RED) == 14
          && dye_color(I_DANDELION_YELLOW) == 4 && dye_color(I_CACTUS_GREEN) == 13 && dye_color(I_BONE) == -1, "dye colours");
    CHECK(item_info(B_CACTUS)->smelt == I_CACTUS_GREEN, "cactus smelts to cactus green");
    for (i = I_ROSE_RED, ok = 1; i <= I_BONE_MEAL; i++) if (dye_color((item_t)i) < 0) ok = 0;
    CHECK(ok, "every dye has a colour");
    {
        Inventory inv;
        static const item_t OUT[][2] = { { I_ROSE_RED, 2 }, { I_DANDELION_YELLOW, 2 }, { I_BONE_MEAL, 3 }, { I_ORANGE_DYE, 2 }, { I_PINK_DYE, 2 },
            { I_LIME_DYE, 2 }, { I_GRAY_DYE, 2 }, { I_LIGHT_GRAY_DYE, 3 }, { I_LIGHT_BLUE_DYE, 2 }, { I_CYAN_DYE, 2 }, { I_PURPLE_DYE, 2 }, { I_MAGENTA_DYE, 2 },
            { I_BREAD, 1 }, { B_CAKE, 1 }, { I_GOLDEN_APPLE, 1 } };
        for (i = 0, ok = 1; i < (int)(sizeof(OUT) / sizeof(OUT[0])); i++) if (recipe_for(OUT[i][0], OUT[i][1]) < 0) { ok = 0; printf("  no recipe for %d\n", OUT[i][0]); }
        CHECK(ok, "the 0.8 recipes are there");
        r = recipe_for(I_ORANGE_DYE, 2);
        memset(&inv, 0, sizeof(inv));
        slots_add(inv.s, INV_N, I_ROSE_RED, 1); slots_add(inv.s, INV_N, I_DANDELION_YELLOW, 1);
        CHECK(can_craft(&inv, r), "red and yellow make orange");
        /* dyeing wool: any colour but the one made; white first */
        r = recipe_for(B_ORANGE_WOOL, 1);
        memset(&inv, 0, sizeof(inv));
        slots_add(inv.s, INV_N, I_ORANGE_DYE, 2); slots_add(inv.s, INV_N, B_ORANGE_WOOL, 3);
        CHECK(!can_craft(&inv, r), "orange wool cannot be dyed orange");
        slots_add(inv.s, INV_N, B_RED_WOOL, 1);
        CHECK(can_craft(&inv, r), "red wool can be dyed orange");
        craft_take(&inv, r); slots_add(inv.s, INV_N, B_ORANGE_WOOL, 1);
        CHECK(inv_count(&inv, B_ORANGE_WOOL) == 4 && !inv_count(&inv, B_RED_WOOL) && inv_count(&inv, I_ORANGE_DYE) == 1, "dyeing takes the other wool");
        r = recipe_for(B_WOOL, 1);
        while (r >= 0 && RECIPES[r].in[0] != I_BONE_MEAL) { do r++; while (r < RECIPE_N && RECIPES[r].out != B_WOOL); if (r >= RECIPE_N) r = -1; }
        memset(&inv, 0, sizeof(inv));
        slots_add(inv.s, INV_N, I_BONE_MEAL, 1); slots_add(inv.s, INV_N, B_WOOL, 5);
        CHECK(r >= 0 && !can_craft(&inv, r), "white wool is not bleached white");
        slots_add(inv.s, INV_N, B_BLACK_WOOL, 1);
        CHECK(can_craft(&inv, r), "bone meal bleaches black wool white");
        for (i = 1, ok = 1; i < 16; i++) if (i != 12 && recipe_for((item_t)WOOL_OF(i), 1) < 0) ok = 0;
        CHECK(ok, "every colour of wool but brown can be dyed");
    }

    /* crafting a cake gives the milk buckets back; it needs a table */
    world_set(w, 0, 101, 0, B_TABLE);
    STAND(1, 1);
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    slots_add(s.who[0].inv.s, INV_N, I_MILK_BUCKET, 3); slots_add(s.who[0].inv.s, INV_N, I_SUGAR, 2);
    slots_add(s.who[0].inv.s, INV_N, I_EGG, 1); slots_add(s.who[0].inv.s, INV_N, I_WHEAT, 3);
    in.craft = (uint8_t)(recipe_for(B_CAKE, 1) + 1);
    ev = sim_step(w, &s, &in);
    CHECK(ev & SIM_EV_CRAFT_FAIL, "a cake needs a table");
    s.who[0].open = OPEN_TABLE; s.who[0].open_x = 0; s.who[0].open_y = 101; s.who[0].open_z = 0;
    ev = sim_step(w, &s, &in); in.craft = 0;
    CHECK((ev & SIM_EV_CRAFTED) && inv_count(&s.who[0].inv, B_CAKE) == 1 && inv_count(&s.who[0].inv, I_BUCKET) == 3 && !inv_count(&s.who[0].inv, I_MILK_BUCKET)
          && !inv_count(&s.who[0].inv, I_WHEAT), "a cake, and the buckets back");
    s.who[0].open = OPEN_NONE;

    /* a dye on a sheep colours it; shearing it gives that colour; it looks that colour; it packs */
    arena(w, 0);
    STAND(8, 4);
    in.yaw = 0; in.pitch = -6000;
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s)); memset(s.drop, 0, sizeof(s.drop));
    s.who[0].inv.s[0].item = I_ROSE_RED; s.who[0].inv.s[0].count = 2;
    s.who[0].inv.s[1].item = I_SHEARS; s.who[0].inv.s[1].count = 1;
    put_mob(&s, 0, MOB_SHEEP, 40, FXI(8) + 2048, FXI(101), FXI(5) + 2048 + FXI(1)); s.mob[0].wait = 400;
    in.sel = 0; in.press = SIM_PLACE; ev = sim_step(w, &s, &in); in.press = 0;
    CHECK((s.mob[0].extra >> 4) == 14 && s.who[0].inv.s[0].count == 1, "rose red dyes a sheep red");
    in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0;
    CHECK(s.who[0].inv.s[0].count == 1, "a red sheep takes no more red");
    mob_model(&s.mob[0], &bx, &scale);
    CHECK(bx[0].r == WOOL_RGB[14][0] >> 3 && bx[0].g == WOOL_RGB[14][1] >> 3, "a red sheep is drawn red");
    sim_pack(&s, buf); sim_unpack(&t, buf);
    CHECK((t.mob[0].extra >> 4) == 14 && sim_digest(&t) == sim_digest(&s), "a dyed sheep packs and unpacks");
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(4) + 2048;
    in.sel = 1; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0;
    CHECK((s.mob[0].flags & MF_SHEARED) && drops_of(&s, B_RED_WOOL) >= 1 && !drops_of(&s, B_WOOL), "shearing a red sheep gives red wool");
    in.sel = 0; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0;
    CHECK(s.who[0].inv.s[0].count == 1, "a shorn sheep cannot be dyed");

    /* icons: every new item draws something */
    {
        static uint16_t px16[256];
        static const item_t NEW[] = { I_SEEDS, I_WHEAT, I_BREAD, I_GOLDEN_APPLE, I_BONE_MEAL,
                                      I_ROSE_RED, I_CACTUS_GREEN, I_ORANGE_DYE, I_MAGENTA_DYE };
        int k, n;
        for (k = 0, ok = 1; k < (int)(sizeof(NEW) / sizeof(NEW[0])); k++) {
            item_icon(NEW[k], px16);
            for (n = 0, i = 0; i < 256; i++) n += (px16[i] & 0x8000) != 0;
            if (n < 8) { ok = 0; printf("  icon of %d is empty\n", NEW[k]); }
        }
        CHECK(ok, "the 0.8 items have icons");
    }
    printf("  farming 0.8: %d of %d falls trampled farmland, harvest gave %d seeds\n", tramples, falls, seeds);
#undef STAND
#undef CLICK
    free(w);
}

/* 1.1: getting off with no room stays on; portals remember their partner; a tame wolf catches up only onto safe
 * ground; stews and saddles stack, and eating one stew of a stack keeps the rest; Sort for the player's own pockets */
static void test_fixes11(void)
{
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    World *w = new_world(2, 6000);
    SimIn in;
    int i, k, ok;
    uint32_t ev;
    int32_t wx, wz;

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    for (i = 3; i < 14; i++) for (k = 101; k < 104; k++) world_set(w, i, k, 11, B_AIR);   /* no wall */
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(18) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    calm_n(w, &s, &in, 2);

    /* stacks of 16, and a stew eaten from a stack */
    CHECK(item_info(I_MUSHROOM_STEW)->stack == 16 && item_info(I_SADDLE)->stack == 16, "stews and saddles stack to 16");
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    s.who[0].inv.s[0].item = I_MUSHROOM_STEW; s.who[0].inv.s[0].count = 3; s.who[0].food = 20;
    in.sel = 0; in.op = OP_EAT; sim_step(w, &s, &in); in.op = 0;
    for (i = 0, k = 0; i < INV_N; i++) k += s.who[0].inv.s[i].item == I_BOWL ? s.who[0].inv.s[i].count : 0;
    CHECK(s.who[0].inv.s[0].item == I_MUSHROOM_STEW && s.who[0].inv.s[0].count == 2 && k == 1 && s.who[0].food == 50, "one stew of 3 eaten: 2 left and a bowl");
    s.who[0].inv.s[0].count = 1; s.who[0].food = 20;
    in.op = OP_EAT; sim_step(w, &s, &in); in.op = 0;
    CHECK(s.who[0].inv.s[0].item == I_BOWL && s.who[0].inv.s[0].count == 1, "the last stew leaves its bowl in the slot");

    /* Sort the pockets: the hotbar stays */
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    s.who[0].inv.s[2].item = B_DIRT; s.who[0].inv.s[2].count = 5;
    s.who[0].inv.s[30].item = B_STONE; s.who[0].inv.s[30].count = 10;
    s.who[0].inv.s[12].item = B_DIRT; s.who[0].inv.s[12].count = 60;
    s.who[0].inv.s[20].item = B_DIRT; s.who[0].inv.s[20].count = 7;
    in.op = OP_SORT; in.a = 1; in.held = SIM_PAUSED; sim_step(w, &s, &in); in.op = in.a = 0; in.held = 0;
    ok = s.who[0].inv.s[2].item == B_DIRT && s.who[0].inv.s[2].count == 5;   /* the hotbar's stack stays */
    ok &= s.who[0].inv.s[HOTBAR_N].count && s.who[0].inv.s[HOTBAR_N + 1].count && s.who[0].inv.s[HOTBAR_N + 2].count && !s.who[0].inv.s[HOTBAR_N + 3].count;
    for (i = HOTBAR_N, k = 0; i < INV_N; i++) k += s.who[0].inv.s[i].item == B_DIRT ? s.who[0].inv.s[i].count : 0;
    CHECK(ok && k == 67, "Sort packs the pockets to the front, merged, and leaves the hotbar");

    /* off a pig with no room anywhere: stays on, not in a block */
    memset(s.mob, 0, sizeof(s.mob));
    put_mob(&s, 0, MOB_PIG, 50, FXI(4) + 2048, FXI(101), FXI(7) + 2048);
    s.mob[0].extra = MX_SADDLE;
    for (i = 3; i <= 5; i++) for (k = 6; k <= 8; k++) {
        world_set(w, i, 103, k, B_STONE);
        if (i != 4 || k != 7) { world_set(w, i, 101, k, B_STONE); world_set(w, i, 102, k, B_STONE); }
    }
    s.who[0].riding = 1;
    calm_step(w, &s, &in);
    in.down = 1;
    calm_step(w, &s, &in);
    in.down = 0;
    CHECK(s.who[0].riding == 1, "boxed in: sneaking leaves the player on the pig");
    world_set(w, 5, 101, 7, B_AIR); world_set(w, 5, 102, 7, B_AIR);
    in.down = 1;
    calm_step(w, &s, &in);
    in.down = 0;
    CHECK(!s.who[0].riding && fx_floor(s.who[0].pl.x) == 5 && fx_floor(s.who[0].pl.z) == 7 && player_box_free(w, s.who[0].pl.x, s.who[0].pl.y, s.who[0].pl.z),
          "with one open cell beside it, the player steps off into it");
    for (i = 3; i <= 5; i++) for (k = 6; k <= 8; k++) for (ok = 101; ok <= 103; ok++) world_set(w, i, ok, k, B_AIR);
    memset(s.mob, 0, sizeof(s.mob));

    /* a tame wolf left behind: never into fire; onto the nearest safe cell */
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(18) + 2048; s.who[0].pl.vx = s.who[0].pl.vy = s.who[0].pl.vz = 0; s.who[0].fall_top = s.who[0].pl.y;
    calm_n(w, &s, &in, 4);
    for (i = -2; i <= 2; i++) for (k = -2; k <= 2; k++) world_set(w, 8 + i, 101, 18 + k, B_FIRE);
    memset(s.mob, 0, sizeof(s.mob));
    put_mob(&s, 0, MOB_WOLF, 100, FXI(8) + 2048, FXI(101), FXI(4) + 2048);   /* 14 behind, inside the 3 x 3 columns */
    s.mob[0].flags = MF_TAMED;
    sim_step(w, &s, &in);
    wx = fx_floor(s.mob[0].b.x); wz = fx_floor(s.mob[0].b.z);
    CHECK(s.mob[0].health && wz < 8, "fire all round the player: the wolf does not jump into it");
    for (i = -2; i <= 2; i++) for (k = -2; k <= 2; k++) if (i != 2 || k != 2) world_set(w, 8 + i, 101, 18 + k, B_AIR);
    world_set(w, 8, 101, 18, B_FIRE);
    put_mob(&s, 0, MOB_WOLF, 100, FXI(8) + 2048, FXI(101), FXI(4) + 2048);
    s.mob[0].flags = MF_TAMED;
    sim_step(w, &s, &in);
    wx = fx_floor(s.mob[0].b.x); wz = fx_floor(s.mob[0].b.z);
    CHECK(s.mob[0].health && wz >= 16 && wz <= 20 && wx >= 6 && wx <= 10 && (wx != 8 || wz != 18)
          && state_base(world_get(w, wx, 101, wz)) != B_FIRE, "the wolf lands beside the player, off the fire");
    for (i = -2; i <= 2; i++) for (k = -2; k <= 2; k++) world_set(w, 8 + i, 101, 18 + k, B_AIR);
    memset(s.mob, 0, sizeof(s.mob));

    /* portals: a trip links the two, and the way back comes out at the first portal, not where an eighth leads */
    for (i = 0; i < 2; i++) for (k = 0; k < 3; k++) world_set(w, 13 + i, 101 + k, 4, B_PORTAL);
    s.who[0].pl.x = FXI(14) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(4) + 2048;
    s.who[0].portal = 200; s.who[0].port_cool = s.who[0].port_build = 0;
    ev = portal_tick(w, &s, &s.who[0]);
    CHECK((ev & SIM_EV_PORTAL) && s.who[0].port_has_from && s.who[0].port_from[0] == 13 && s.who[0].port_from[1] == 101 && s.who[0].port_from[2] == 4
          && IN_NETHER(fx_floor(s.who[0].pl.x)), "going through: the portal's own cell is kept");
    world_set_center(w, (NETHER_MID + 1) >> 4, 0);
    fill(w);
    portal_arrive(w, &s, &s.who[0]);
    CHECK(s.port_links == 2 && !s.who[0].port_has_from && s.port_link[0][0] == 13 && s.port_link[0][2] == 4
          && s.port_link[1][3] == 13 && s.port_link[1][5] == 4 && IN_NETHER(s.port_link[0][3]), "arriving links the two portals both ways");
    sim_pack(&s, buf);
    sim_unpack(&t, buf);
    CHECK(t.port_links == 2 && !memcmp(t.port_link, s.port_link, sizeof(s.port_link)), "the links are kept in the packed state");
    s.who[0].pl.x = FXI(s.port_link[0][3] + 1) + 2048; s.who[0].pl.y = FXI(s.port_link[0][4]); s.who[0].pl.z = FXI(s.port_link[0][5]) + 2048;
    s.who[0].portal = 200; s.who[0].port_cool = s.who[0].port_build = 0;
    ev = portal_tick(w, &s, &s.who[0]);
    CHECK((ev & SIM_EV_PORTAL) && fx_floor(s.who[0].pl.x) == 13 && fx_floor(s.who[0].pl.z) == 4,
          "back through: out at the first portal (an eighth's way would be x 16, z 8)");
    free(w);
    printf("1.1 fixes ok\n");
}

/* 1.2: names on screen, the portal ratio saved per world, more portal pairs, the players list */
static void test_names12(void)
{
    World *w = new_world(2, 6000);
    static Sim s, t;
    static Save sv;
    static uint8_t buf[SIM_PACK_BYTES];
    WorldMeta m;
    int i, k, ok;
    uint32_t ev;
    static const char *old[] = { "nether", "redstone", "glowstone", "soul sand" };
    char low[64];
    for (i = 0, ok = 1; i < STATE_COUNT; i++) {
        int j;
        for (j = 0; BLOCKS[i].name && BLOCKS[i].name[j] && j < 63; j++) low[j] = (char)(BLOCKS[i].name[j] | 32);
        low[j] = 0;
        for (k = 0; k < 4; k++) if (BLOCKS[i].name && strstr(low, old[k])) ok = 0;
    }
    for (i = 0; i < 65536; i++) {
        const ItemInfo *it = item_info((item_t)i);
        int j;
        if (!it || !it->name) continue;
        for (j = 0; it->name[j] && j < 63; j++) low[j] = (char)(it->name[j] | 32);
        low[j] = 0;
        for (k = 0; k < 4; k++) if (strstr(low, old[k])) ok = 0;
        if (strstr(low, "disc 13") || strstr(low, "disc cat")) ok = 0;
    }
    CHECK(ok, "no block or item shows the old names");
    CHECK(!strcmp(BLOCKS[B_NETHERRACK].name, "Ashstone") && !strcmp(BLOCKS[B_NETHERRACK].id_name, "netherrack")
          && !strcmp(BLOCKS[B_SOUL_SAND].name, "Wailing sand") && !strcmp(BLOCKS[B_SOUL_SAND].id_name, "soul_sand")
          && !strcmp(BLOCKS[B_GLOWSTONE].name, "Lanternstone") && !strcmp(item_info(I_REDSTONE)->name, "Spark dust")
          && !strcmp(item_info(I_REDSTONE)->id_name, "redstone") && !strcmp(disc_title(I_DISC_13), "Disc Dusk"),
          "new names on screen, the saved names unchanged");

    /* the portal ratio: 8:1 unless the world was made from 1.2 on */
    sim_init(&s, 0);
    CHECK(s.port_ratio == PORT_RATIO_OLD && s.nplayers == 1 && !strcmp(s.player_list[0].name, "Player"),
          "a world starts at 8:1 with one player in the list");
    t = s;
    world_set_center(w, 0, 0);
    fill(w);
    for (i = 0; i < 2; i++) for (k = 0; k < 3; k++) world_set(w, 24 + i, 101 + k, 8, B_PORTAL);
    s.port_ratio = PORT_RATIO_NEW;
    s.who[0].pl.x = FXI(24) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048;
    s.who[0].portal = 200; s.who[0].port_cool = s.who[0].port_build = 0;
    ev = portal_tick(w, &s, &s.who[0]);
    CHECK((ev & SIM_EV_PORTAL) && fx_floor(s.who[0].pl.x) == NETHER_MID + 6 && fx_floor(s.who[0].pl.z) == 2, "at 4:1, x 24 z 8 leads to a quarter");
    t.who[0].pl = s.who[0].pl; t.who[0].pl.x = FXI(24) + 2048; t.who[0].pl.z = FXI(8) + 2048;
    t.who[0].portal = 200; t.who[0].port_cool = t.who[0].port_build = 0;
    ev = portal_tick(w, &t, &t.who[0]);
    CHECK((ev & SIM_EV_PORTAL) && fx_floor(t.who[0].pl.x) == NETHER_MID + 3 && fx_floor(t.who[0].pl.z) == 1, "an older world keeps its eighth");
    s.who[0].port_has_from = 0; s.port_link_next = 0;
    s.who[0].pl.x = FXI(NETHER_MID + 6) + 2048; s.who[0].pl.z = FXI(2) + 2048; s.who[0].pl.y = FXI(101);
    world_set_center(w, (NETHER_MID + 6) >> 4, 0);
    fill(w);
    for (i = 0; i < 2; i++) for (k = 0; k < 3; k++) world_set(w, NETHER_MID + 6 + i, 101 + k, 2, B_PORTAL);
    s.port_links = 0;
    s.who[0].portal = 200; s.who[0].port_cool = s.who[0].port_build = 0;
    ev = portal_tick(w, &s, &s.who[0]);
    CHECK((ev & SIM_EV_PORTAL) && fx_floor(s.who[0].pl.x) == 24 && fx_floor(s.who[0].pl.z) == 8, "and back at 4:1 to four times as far");

    /* more than 16 portal pairs, the ratio and the players list: kept in the packed state and the save */
    s.port_links = 40; s.port_link_next = 0;
    for (i = 0; i < 40; i++) for (k = 0; k < 6; k++) s.port_link[i][k] = i * 10 + k;
    s.nplayers = 1;
    sim_pack(&s, buf);
    memset(&t, 0, sizeof(t));
    sim_unpack(&t, buf);
    CHECK(t.port_links == 40 && t.port_link[39][5] == 395 && t.port_ratio == PORT_RATIO_NEW && t.nplayers == 1
          && !strcmp(t.player_list[0].name, "Player") && t.player_list[0].id == 1, "40 pairs, 4:1 and the players list pack");
    CHECK(system("rm -rf build/t_save12") == 0, "clear");
    mkdir("build/t_save12", 0777);
    memset(&m, 0, sizeof(m)); m.seed = 12; strcpy(m.name, "Twelve");
    CHECK(save_create(&sv, "build/t_save12", &m) && save_checkpoint(&sv, NULL, &s), "a 1.2 world saves");
    CHECK(save_open(&sv, "build/t_save12") && sv.sim.port_ratio == PORT_RATIO_NEW && sv.sim.port_links == 40
          && sv.sim.port_link[39][5] == 395 && sv.sim.nplayers == 1 && !strcmp(sv.sim.player_list[0].name, "Player")
          && sv.meta.data_version == DATA_VERSION, "and reads back at 4:1 with its 40 pairs and its player");
    free(w);
    printf("1.2 names and portals ok\n");
}

/* 1.2: Mason's 1.1 reports. A torch on a wall showed two sticks (an upright one on the plane along the wall, a leaning one
 * on the plane across it); now both planes show the same stick and lean together. Paintings: placed by a real click
 * facing each way, the largest that fits goes up whole and stays up */
static void test_bugs12(void)
{
    World *w = new_world(2, 6000);
    static Sim s;
    SimIn in;
    int d, i, k, y, ok;
    static const int8_t OUTX[4] = { 0, 0, 1, -1 }, OUTZ[4] = { 1, -1, 0, 0 };
    static const char *const F[4] = { "south", "north", "east", "west" };
    world_set_center(w, 0, 0);
    fill(w);
    for (d = 0, ok = 1; d < 4; d++) {
        char nm[48];
        int n = 0, lean_ok = 1, in_cell = 1;
        int32_t cx = 5, cy = 101, cz = 5;
        MeshChunk *m;
        Column *c;
        for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) for (y = 0; y < 3; y++) world_set(w, cx - 1 + i, cy - 1 + y, cz - 1 + k, B_AIR);
        world_set(w, cx - OUTX[d], cy, cz - OUTZ[d], B_STONE);
        snprintf(nm, sizeof(nm), "torch[facing=%s]", F[d]);
        world_set(w, cx, cy, cz, (bid_t)state_from_name(nm));
        while (world_mesh_step(w, 64)) { }
        c = world_column(w, 0, 0);
        for (m = c->sec[cy >> 4]->mesh; m; m = m->next) for (i = 0; i < m->n; i++) {
            const Quad *q = &m->q[i];
            uint8_t pos[4][3], uv[4][2];
            int j, ax = OUTZ[d] ? 2 : 0, sg = OUTZ[d] + OUTX[d], tlo = 999, thi = -1, blo = 999, bhi = -1;
            if (QUAD_TEX(q) != T_TORCH && QUAD_TEX(q) != T_TORCH_LEAN && QUAD_TEX(q) != T_TORCH_LEAN_R) continue;
            n++;
            quad_corners(q, pos, uv);
            for (j = 0; j < 4; j++) {
                int v = pos[j][ax], top = pos[j][1] == (cy & 15) * 4 + 4;
                if (pos[j][0] < cx * 4 || pos[j][0] > cx * 4 + 4 || pos[j][2] < cz * 4 || pos[j][2] > cz * 4 + 4) in_cell = 0;
                if (top) { if (v < tlo) tlo = v; if (v > thi) thi = v; } else { if (v < blo) blo = v; if (v > bhi) bhi = v; }
            }
            if (tlo != blo + sg * QUAD_LEAN_Q || thi != bhi + sg * QUAD_LEAN_Q) lean_ok = 0;   /* the top QUAD_LEAN_Q further out */
        }
        if (n != 4 || !lean_ok || !in_cell) { ok = 0; printf("  wall torch facing %s: %d planes, lean %d, in its cell %d\n", F[d], n, lean_ok, in_cell); }
        world_set(w, cx, cy, cz, B_AIR);
        world_set(w, cx - OUTX[d], cy, cz - OUTZ[d], B_AIR);
    }
    CHECK(ok, "a wall torch: both planes lean out together, each way, inside its cell");
    {   /* the stick on the plane across sits where the plane along the wall stands */
        uint16_t a[256], b[256];
        int ca = -1, cb = -1;
        tex_generate(T_TORCH_LEAN, a); tex_generate(T_TORCH_LEAN_R, b);
        for (i = 0; i < 16; i++) { if (a[12 * 16 + i] & 0x8000) { if (ca < 0) ca = i; } if (b[12 * 16 + i] & 0x8000) { if (cb < 0) cb = i; } }
        CHECK(ca == 3 && cb == 11, "the stick stands a quarter block from either end, where the other plane crosses it");
    }

    /* paintings: a real click on a 6 x 6 wall facing each way puts up a 4 x 4 whole, and it stays */
    for (d = 0, ok = 1; d < 4; d++) {
        int32_t wx = d < 2 ? 0 : -3 * OUTX[d] + 20, wz = d < 2 ? -3 * OUTZ[d] + 20 : 20, px = 20, pz = 20;
        int cells = 0, ents = 0, yaw, pitch, aimed = 0;
        uint32_t ev;
        RayHit r;
        for (i = -4; i <= 4; i++) for (k = -4; k <= 4; k++) { for (y = 100; y < 108; y++) world_set(w, px + i, y, pz + k, B_AIR); world_set(w, px + i, 99, pz + k, B_STONE); }
        for (i = -3; i <= 3; i++) for (y = 100; y < 106; y++) world_set(w, d < 2 ? px + i : wx, y, d < 2 ? wz : pz + i, B_PLANKS);
        sim_init(&s, 0);
        s.who[0].pl.x = FXI(px) + 2048; s.who[0].pl.y = FXI(100); s.who[0].pl.z = FXI(pz) + 2048; s.who[0].fall_top = s.who[0].pl.y;
        s.who[0].inv.s[0].item = B_PAINTING; s.who[0].inv.s[0].count = 1;
        memset(&in, 0, sizeof(in));
        for (pitch = -15000; pitch <= 15000 && !aimed; pitch += 250) for (yaw = 0; yaw < 65536 && !aimed; yaw += 256) {
            s.who[0].pl.yaw = (uint16_t)yaw; s.who[0].pl.pitch = (int16_t)pitch;
            r = player_raycast(w, &s.who[0].pl);
            if (r.hit && r.y == 102 && r.x == (d < 2 ? px : wx) && r.z == (d < 2 ? wz : pz)) { in.yaw = (uint16_t)yaw; in.pitch = (int16_t)pitch; aimed = 1; }
        }
        in.press = SIM_PLACE; in.held = SIM_PLACE;
        ev = sim_step(w, &s, &in);
        in.press = in.held = 0;
        for (i = 0; i < 40; i++) sim_step(w, &s, &in);
        for (i = -4; i <= 4; i++) for (k = -4; k <= 4; k++) for (y = 100; y < 106; y++) cells += state_base(world_get(w, px + i, y, pz + k)) == B_PAINTING;
        for (i = 0; i < ENT_MAX; i++) ents += s.ent[i].kind == ENT_PAINTING && PAINT_W[s.ent[i].burn] == 4 && PAINT_H[s.ent[i].burn] == 4;
        if (!aimed || !(ev & SIM_EV_PLACED) || cells != 16 || ents != 1 || s.who[0].inv.s[0].count) {
            ok = 0; printf("  painting facing %s: aimed %d, placed %d, %d cells, %d entries\n", F[d], aimed, !!(ev & SIM_EV_PLACED), cells, ents);
        }
        for (i = -4; i <= 4; i++) for (k = -4; k <= 4; k++) for (y = 100; y < 108; y++) world_set(w, px + i, y, pz + k, B_AIR);
    }
    CHECK(ok, "a painting placed by a click, facing each way, goes up 4 x 4 and stays");

    /* 1.2.1: a world whose save can't hold another region says so (1.2.3: only out of memory; a test cap here) */
    {
        static Save sv;
        WorldMeta m;
        CHECK(system("rm -rf build/t_full121") == 0, "clear");
        mkdir("build/t_full121", 0777);
        memset(&m, 0, sizeof(m)); m.seed = 7; strcpy(m.name, "Full");
        CHECK(save_create(&sv, "build/t_full121", &m), "a world to fill");
        world_reset(w, 7, &sv);
        fill(w);
        world_set(w, 1, 100, 1, B_STONE);
        CHECK(save_checkpoint(&sv, w, &s) && sv.nlv == 1, "one region saved");
        save_test_region_cap = 1;
        world_set(w, -1, 100, 1, B_STONE);
        CHECK(!save_checkpoint(&sv, w, &s) && sv.full, "a new region past the limit fails the save, and says why");
        save_test_region_cap = 0;
        world_set(w, -2, 100, 1, B_STONE);
        CHECK(save_checkpoint(&sv, w, &s) && !sv.full && sv.nlv == 2, "with room, it saves again");
    }
    free(w);
    printf("1.2 wall torches and paintings ok\n");
}

/* 1.2.4: the table on-screen test gives quad_in_view's answer for every quad; the Auto view moves as it should */
static void test_speed124(void)
{
    static QuadView qv;
    Frustum v;
    QuadBase b;
    Quad q;
    ViewAuto va;
    uint32_t r = 12345;
    int i, same = 1, in = 0, out = 0, k;
    for (i = 0; i < 200000; i++) {
        int fine;
        r = r * 1103515245u + 12345u;
        if (i % 500 == 0) {
            view_set(&v, (uint16_t)(r >> 8), (int16_t)((int)((r >> 4) % 32001) - 16000), (r & 1) ? 3824 : 963, (r & 1) ? 2868 : 722);
            quad_view_set(&qv, &v);
        }
        r = r * 1103515245u + 12345u;
        quad_base_set(&qv, &b, FXI((int)(r % 80) - 40), FXI((int)((r >> 8) % 80) - 40), FXI((int)((r >> 16) % 80) - 40));
        r = r * 1103515245u + 12345u;
        fine = (r & 7) == 0;
        q.face = (uint8_t)((r >> 3) % 6 | (fine ? QUAD_FINE : 0));
        q.x = (uint8_t)((r >> 6) % (fine ? 64 : 16)); q.y = (uint8_t)((r >> 12) % (fine ? 64 : 16)); q.z = (uint8_t)((r >> 18) % (fine ? 64 : 16));
        q.w = (uint8_t)(1 + (r >> 24) % (fine ? 16 : 8)); q.h = (uint8_t)(1 + (r >> 28) % 4);
        k = quad_in_view(&v, &q, b.rx, b.ry, b.rz);
        if (quad_view_in(&qv, &b, &q) != k) same = 0;
        in += k; out += !k;
    }
    CHECK(same && in > 10000 && out > 10000, "the table on-screen test agrees with quad_in_view on 200,000 quads");
    view_auto_init(&va);
    CHECK(va.reach == 32, "the Auto view starts at 32 blocks");
    view_auto_step(&va, 50);
    CHECK(va.reach == 32, "one slow frame is not enough");
    view_auto_step(&va, 50);
    CHECK(va.reach == 30, "two in a row take it 2 blocks in");
    for (i = 0; i < 20; i++) view_auto_step(&va, 60);
    CHECK(va.reach == 24, "and it stops at 24");
    for (i = 0; i < VIEW_AUTO_CALM - 1; i++) view_auto_step(&va, 33);
    CHECK(va.reach == 24, "it waits 3 seconds before it reaches out");
    view_auto_step(&va, 33);
    CHECK(va.reach == 25, "then 1 block");
    for (i = 0; i < VIEW_AUTO_CALM * 20; i++) view_auto_step(&va, 16);
    CHECK(va.reach == 32, "and stops at 32");
    printf("1.2.4 on-screen tables and the Auto view ok\n");
}

/* 1.2.3: sections -4 to 19 saved and read back by a world whose height says so; a world naming far more than 1,024
 * regions (in a commit bigger than the old record buffer) saves and opens; Limited and Unlimited edges */
/* 1.3: new stones and ores. Terrain 7 is terrain 6 with stone swapped for the new stones and ores, and geodes cut
 * from rock; the new blocks dig, drop, smelt and craft as planned; whole cubes past texture 63 still merge */
static int quads_with(World *w, bid_t from, bid_t to)
{
    int i, sy, n = 0, k;
    for (i = 0; i < w->dim * w->dim; i++) for (sy = 0; sy < WORLD_SECS_Y; sy++) {
        Column *c = &w->cols[i];
        if (abs(c->cx - w->ccx) > 1 || abs(c->cz - w->ccz) > 1 || !c->sec[sy]->s.nonair) continue;
        for (k = 0; k < SEC_CELLS; k++) if (sec_get(&c->sec[sy]->s, k) == from) sec_set(w, &c->sec[sy]->s, k, to);
        mesh_section(w, c, sy);
        n += c->sec[sy]->quads;
    }
    return n;
}

static void test_stones13(void)
{
    enum { N = 8 };
    static bid_t a[SEC_CELLS], b[SEC_CELLS], c[SEC_CELLS];
    static const bid_t NEW[] = { B_GRANITE, B_DIORITE, B_ANDESITE, B_TUFF, B_COPPER_ORE, B_EMERALD_ORE, B_NITRE_ORE,
                                 B_CALCITE, B_AMETHYST_BLOCK, B_BUDDING_AMETHYST, B_AMETHYST_CLUSTER };
    static Sim s;
    long cnt[B_COUNT] = { 0 };
    const uint64_t seed = 12345;
    int cx, cz, sy, i, k, bad = 0, lonely = 0, unlit = 0, other = 0, geodes = 0, n_new = 0;
    World *w;
    SimIn in;

    for (cz = 0; cz < N; cz++) for (cx = 0; cx < N; cx++) {
        int X = cx * 3 - 20, Z = cz * 3 - 7, gl = 0;
        for (sy = 0; sy < WORLD_SECS_Y; sy++) {
            int l6 = gen_section(seed, 6, X, sy, Z, a), l7 = gen_section(seed, 7, X, sy, Z, b), cl = 0;
            for (i = 0; i < SEC_CELLS; i++) {
                int x = i & 15, z = (i >> 4) & 15, y = i >> 8;
                if (a[i] == b[i]) continue;
                for (k = 0; k < (int)(sizeof(NEW) / sizeof(NEW[0])) && NEW[k] != b[i]; k++) {}
                if (k == (int)(sizeof(NEW) / sizeof(NEW[0])) && b[i] != B_AIR) other++;
                if (k < 7 ? a[i] != B_STONE : (!BLOCKS[a[i]].solid || BLOCKS[a[i]].liquid)) bad++;   /* only rock is replaced */
                cnt[b[i]]++;
                if (b[i] == B_AIR || b[i] == B_AMETHYST_CLUSTER) gl = 1;
                if (b[i] == B_NITRE_ORE && !((x > 0 && b[i - 1] == B_AIR) || (x < 15 && b[i + 1] == B_AIR) || (z > 0 && b[i - 16] == B_AIR)
                    || (z < 15 && b[i + 16] == B_AIR) || (y > 0 && b[i - 256] == B_AIR) || (y < 15 && b[i + 256] == B_AIR))) lonely++;
                if (b[i] == B_AMETHYST_CLUSTER) { cl = 1; if (y > 0 && b[i - 256] != B_BUDDING_AMETHYST) lonely++; }
            }
            if (cl && !l7) unlit++;
            (void)l6;
        }
        geodes += gl;
    }
    for (k = 0; k < (int)(sizeof(NEW) / sizeof(NEW[0])); k++) n_new += cnt[NEW[k]] > 0;
    printf("  stones 1.3: terrain 7 over %d chunks: granite %ld, diorite %ld, andesite %ld, tuff %ld, copper %ld, emerald %ld,"
           " nitre %ld, %d geodes (calcite %ld, amethyst %ld, budding %ld, clusters %ld)\n", N * N, cnt[B_GRANITE], cnt[B_DIORITE],
           cnt[B_ANDESITE], cnt[B_TUFF], cnt[B_COPPER_ORE], cnt[B_EMERALD_ORE], cnt[B_NITRE_ORE], geodes, cnt[B_CALCITE],
           cnt[B_AMETHYST_BLOCK], cnt[B_BUDDING_AMETHYST], cnt[B_AMETHYST_CLUSTER]);
    CHECK(!bad && !other, "terrain 7 changes only rock, and only into the new stones, ores and geodes");
    CHECK(n_new == (int)(sizeof(NEW) / sizeof(NEW[0])) && cnt[B_GRANITE] > cnt[B_COPPER_ORE] && cnt[B_COPPER_ORE] > cnt[B_EMERALD_ORE],
          "terrain 7 holds every new stone and ore, granite most, emerald least");
    CHECK(!lonely && !unlit, "nitre crusts cave walls, clusters sit on budding amethyst, and their sections say they hold light");
    for (k = 0, i = 0; k < 3; k++) {                    /* the same section whatever was made before it */
        gen_section(seed, 7, 4, 2, -3, a);
        gen_section(seed + (uint64_t)k, 7, 40 - k * 9, 3, 11, c);
        gen_section(seed, 7, 3, 2, -3, c);
        gen_section(seed, 7, 4, 2, -3, b);
        i += memcmp(a, b, sizeof(a)) != 0;
    }
    CHECK(!i, "terrain 7 is the same in any order");

    /* digging, drops, the furnace and recipes */
    w = new_world(2, 6000);
    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(2) + 2048;
    memset(&in, 0, sizeof(in));
    s.who[0].inv.s[0].item = I_IRON_PICK; s.who[0].inv.s[0].count = 1; s.who[0].inv.sel = 0;
    step_n(w, &s, &in, 2);
    {
        static const bid_t DIG[6] = { B_IRON_ORE, B_GOLD_ORE, B_COPPER_ORE, B_NITRE_ORE, B_DEEPSLATE, B_EMERALD_ORE };
        static const item_t GOT[6] = { I_RAW_IRON, I_RAW_GOLD, I_RAW_COPPER, I_NITRE, B_COBBLED_DEEPSLATE, I_EMERALD };
        int lo[6] = { 1, 1, 2, 1, 1, 1 }, hi[6] = { 1, 1, 3, 3, 1, 1 }, ok = 1;
        for (k = 0; k < 6; k++) {
            int before = count_item(&s, GOT[k]), got;
            sim_set_block(w, &s, 8, 101, 4, DIG[k]);
            ok &= dig_out(w, &s, &in, 8, 101, 4);
            got = count_item(&s, GOT[k]) - before;
            if (got < lo[k] || got > hi[k]) { ok = 0; printf("  block %d gave %d of item %d\n", DIG[k], got, GOT[k]); }
        }
        CHECK(ok, "iron and gold ore give raw metal, copper 2 or 3, nitre 1 to 3, shale its cobbles, emerald ore an emerald");
    }
    CHECK(item_info(I_RAW_IRON)->smelt == I_IRON_INGOT && item_info(I_RAW_GOLD)->smelt == I_GOLD_INGOT
          && item_info(I_RAW_COPPER)->smelt == I_COPPER_INGOT && item_info(B_IRON_ORE)->smelt == I_IRON_INGOT
          && item_info(B_COBBLED_DEEPSLATE)->smelt == B_DEEPSLATE && item_info(B_COAL_BLOCK)->burn == 16000,
          "raw metal smelts to ingots, cobbled shale to shale, and a coal block burns as nine coal");
    {
        int r = recipe_for(I_FLARE, 2);
        CHECK(r >= 0 && RECIPES[r].in[0] == I_NITRE && RECIPES[r].in[2] == I_STICK && !RECIPES[r].table,
              "1.9.8: signal flares from nitre, by hand");
        CHECK(recipe_for(I_SPYGLASS, 1) >= 0 && recipe_for(B_TINTED_GLASS, 2) >= 0 && recipe_for(B_DEEPSLATE_TILES, 4) >= 0
              && recipe_for(B_POLISHED_GRANITE, 4) >= 0 && recipe_for(B_COPPER_BLOCK, 1) >= 0 && recipe_for(I_EMERALD, 9) >= 0,
              "spyglass, tinted glass, shale tiles, polished granite and the metal blocks have recipes");
    }
    CHECK(LIGHT_COST[B_TINTED_GLASS] == 15 && !BLOCKS[B_TINTED_GLASS].opaque && BLOCKS[B_AMETHYST_CLUSTER].emit == 5,
          "tinted glass is see-through but shuts out light; a cluster glows a little");
    for (i = 0; i < 200000 && world_get(w, 8, 102, 6) != B_AMETHYST_CLUSTER; i++) {   /* budding amethyst grows a cluster */
        if (!i) sim_set_block(w, &s, 8, 101, 6, B_BUDDING_AMETHYST);
        sim_step(w, &s, &in);
    }
    CHECK(world_get(w, 8, 102, 6) == B_AMETHYST_CLUSTER, "budding amethyst grows a cluster on top in time");
    printf("  stones 1.3: a cluster grew in %d ticks\n", i);

    /* the mesh: granite (texture 208 on) merges into quads exactly as stone does */
    world_reset(w, 4242, NULL);
    w->gen = 5;
    world_set_center(w, 0, 0);
    fill(w);
    while (world_mesh_step(w, 1000)) { }
    k = quads_with(w, B_STONE, B_STONE);
    i = quads_with(w, B_STONE, B_GRANITE);
    printf("  stones 1.3: quads near the middle, stone %d, all of it granite %d\n", k, i);
    CHECK(k > 1000 && i == k, "whole cubes with any texture merge as stone does");
    free(w);
    printf("1.3 stones and ores ok\n");
}

/* 1.3.1: speed, room for textures, plain cubes and walking legs */
/* 1.4: building shapes. Every new block is named, made and placed; stairs hang upside down; slabs make their stone;
 * walls, bars and fences join what they should; gates swing; axes strip logs, shovels make paths */
static uint32_t use_on(World *w, Sim *s, SimIn *in, item_t it, int32_t x, int32_t y, int32_t z)
{
    uint32_t ev;
    s->who[0].inv.s[0].item = it; s->who[0].inv.s[0].count = (uint8_t)(it ? 1 : 0); s->who[0].inv.s[0].used = 0; in->sel = 0;
    if (!aim_at(w, s, in, x, y, z)) return 0;
    in->press = in->held = SIM_PLACE;
    ev = sim_step(w, s, in);
    in->press = in->held = 0;
    step_n(w, s, in, 2);
    return ev;
}
static void test_shapes14(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    char nm[96];
    int b, i, k, bad_name = 0, no_recipe = 0, no_double = 0, bad_states = 0, round = 0, made = 0;
    bid_t g;
    registry_init();
    for (b = B_STONE_BRICKS; b < B_JUNGLE_LOG; b++) {   /* named, an item, and made somewhere (or offered in Create) */
        const ItemInfo *t = item_info((item_t)b);
        int r, n = 0, in_list = 0;
        if (!BLOCKS[b].name || !BLOCKS[b].id_name || !t || t->stack != 64) bad_name++;
        for (r = 0; r < RECIPE_N; r++) if (RECIPES[r].out == b) n++;
        for (r = 1; r < B_COUNT; r++) if (item_info((item_t)r) && item_info((item_t)r)->smelt == b) n++;   /* 1.4.1: or a furnace */
        for (k = 0; CREATIVE_ITEMS[k]; k++) in_list |= CREATIVE_ITEMS[k] == b;
        if (!in_list) bad_name++;
        if (n) made++;
        else if (b != B_MOSSY_STONE_BRICKS && b != B_RED_SAND && b != B_PODZOL && b != B_ROOTED_DIRT && b != B_DIRT_PATH
                 && !IS_STRIPPED_LOG(b) && !IS_BUD(b)) { no_recipe++; printf("  no recipe for %s\n", BLOCKS[b].name); }
    }
    for (b = 1; b < B_COUNT; b++) {
        int n = 0;
        if (IS_SLAB(b) && slab_double((bid_t)b) == B_AIR) no_double++;
        for (i = 0; i < STATE_COUNT; i++) n += state_base((bid_t)i) == b;
        if ((IS_STAIRS(b) && n != 8) || (IS_GATE(b) && n != 16) || (IS_SLAB(b) && n != 2) || (IS_WALL(b) && n != 1)) bad_states++;
    }
    for (i = 0; i < STATE_COUNT; i++) { state_name((bid_t)i, nm, sizeof(nm)); round += state_from_name(nm) == i; }
    printf("  shapes 1.4: %d blocks (%d made by a recipe or a furnace), %d states of %d, %d recipes\n", B_COUNT - B_STONE_BRICKS, made,
           STATE_COUNT, STATE_MAX, RECIPE_N);
    CHECK(B_CRACKED_DEEPSLATE_BRICKS - B_STONE_BRICKS == 98 && !bad_name && !no_recipe && round == STATE_COUNT && STATE_COUNT <= STATE_MAX,
          "1.4: 98 new blocks, each named, an item, offered in Create and made (but the few found or made in a furnace)");
    CHECK(!no_double && !bad_states, "1.4: every slab doubles into its stone; stairs eight states, gates sixteen (open, shut, powered), slabs two");
    g = (bid_t)state_with(B_STONE_BRICK_STAIRS, "facing=north,half=top");
    CHECK(BLOCKS[g].shape == SHAPE_STAIRS_N_TOP && BLOCKS[state_with(B_PLANK_STAIRS, "facing=west,half=top")].shape == SHAPE_STAIRS_W_TOP
          && slab_double(B_STONE_SLAB) == B_SMOOTH_STONE && slab_double(B_TUFF_SLAB) == B_TUFF, "1.4: upside-down stairs, old and new");
    CHECK(shape_joins(SHAPE_WALL, B_COBBLE_WALL, 0) && shape_joins(SHAPE_WALL, B_IRON_BARS, 1) && shape_joins(SHAPE_BARS, B_GRANITE_WALL, 2)
          && shape_joins(SHAPE_FENCE, B_SPRUCE_FENCE, 3) && !shape_joins(SHAPE_FENCE, B_COBBLE_WALL, 0) && !shape_joins(SHAPE_WALL, B_FENCE, 0)
          && shape_joins(SHAPE_BARS, B_STONE, 0) && shape_joins(SHAPE_BARS, B_GLASS, 0) && !shape_joins(SHAPE_FENCE, B_GLASS, 0)
          && shape_joins(SHAPE_FENCE, B_OAK_GATE, 0) && !shape_joins(SHAPE_FENCE, B_OAK_GATE, 2)
          && shape_joins(SHAPE_WALL, (bid_t)state_with(B_BIRCH_GATE, "facing=east,open=false"), 2), "1.4: what fences, walls and bars join");

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(2) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);
    {   /* a gate: placed across the way, opened away from the player, walked through, shut */
        uint32_t e1, e2, e3;
        e1 = use_on(w, &s, &in, B_OAK_GATE, 8, 100, 5);
        g = world_get(w, 8, 101, 5);
        e2 = use_on(w, &s, &in, 0, 8, 101, 5);
        k = world_get(w, 8, 101, 5);
        e3 = use_on(w, &s, &in, 0, 8, 101, 5);
        printf("  shapes 1.4: gate %s", BLOCKS[g].props); printf(", then %s", BLOCKS[k].props);
        printf(", then %s\n", BLOCKS[world_get(w, 8, 101, 5)].props);
        CHECK((e1 & SIM_EV_PLACED) && state_base(g) == B_OAK_GATE && BLOCKS[g].shape == SHAPE_GATE_X && BLOCKS[g].solid
              && (e2 & SIM_EV_DOOR) && BLOCKS[k].shape == SHAPE_GATE_OPEN_S && !BLOCKS[k].solid
              && (e3 & SIM_EV_DOOR) && world_get(w, 8, 101, 5) == g, "1.4: a gate goes across the path, swings away and shuts");
    }
    {   /* an axe strips a log lying along x; a shovel makes a path; a block on it turns it to dirt; a hoe loosens coarse dirt */
        bid_t lx = (bid_t)state_with(B_BIRCH_LOG, "axis=x");
        int stripped, path, back, loose;
        world_set(w, 10, 101, 5, lx);
        use_on(w, &s, &in, I_IRON_SAW, 10, 101, 5);
        stripped = world_get(w, 10, 101, 5) == state_with(B_STRIPPED_BIRCH_LOG, "axis=x");
        world_set(w, 6, 100, 4, B_GRASS);
        in.down = 1;
        use_on(w, &s, &in, I_IRON_SHOVEL, 6, 100, 4);
        in.down = 0;
        path = world_get(w, 6, 100, 4) == B_DIRT_PATH;
        sim_set_block(w, &s, 6, 101, 4, B_STONE);
        step_n(w, &s, &in, 4);
        back = world_get(w, 6, 100, 4) == B_DIRT;
        world_set(w, 7, 100, 6, B_COARSE_DIRT);
        use_on(w, &s, &in, I_IRON_SHOVEL, 7, 100, 6);
        loose = world_get(w, 7, 100, 6) == B_DIRT;
        CHECK(stripped && path && back && loose, "1.4: axe strips a log the way it lies, a sneaking shovel makes a path (covered: dirt), and loosens");
    }
    free(w);
}

/* 1.4.1: recipes past the 255th can be made; the stonecutter; gates on power; stairs that turn corners; the buds */
static int station_recipe(item_t out, int table)
{
    int r;
    for (r = 0; r < RECIPE_N; r++) if (RECIPES[r].out == out && RECIPES[r].table == table) return r;
    return -1;
}
static void test_fixes141(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    uint8_t q[3][6];
    bid_t nb[4];
    int r, n, ok_out, ok_in, ok_line, ok_cut, cut_fail, made_far;
    uint32_t ev;
    registry_init();
    /* corners: stairs climbing north (-z). Behind it (north) stairs climbing east: an outer corner, the step only at the
     * north-east quarter. In front of it (south) stairs climbing east: an inner corner, the step also on the south-east */
    nb[0] = nb[1] = nb[2] = nb[3] = B_AIR;
    n = stairs_boxes((bid_t)state_with(B_STONE_STAIRS, "facing=north"), nb, q);
    ok_line = n == 2 && !memcmp(q[1], SHAPES[SHAPE_STAIRS_N].box[1], 6);
    nb[3] = (bid_t)state_with(B_STONE_STAIRS, "facing=east");
    n = stairs_boxes((bid_t)state_with(B_STONE_STAIRS, "facing=north"), nb, q);
    ok_out = n == 2 && q[1][0] == 2 && q[1][3] == 4 && q[1][2] == 0 && q[1][5] == 2 && q[1][1] == 2;
    nb[3] = B_AIR; nb[2] = (bid_t)state_with(B_STONE_STAIRS, "facing=east");
    n = stairs_boxes((bid_t)state_with(B_STONE_STAIRS, "facing=north"), nb, q);
    ok_in = n == 3 && q[2][0] == 2 && q[2][3] == 4 && q[2][2] == 2 && q[2][5] == 4;
    nb[2] = (bid_t)state_with(B_STONE_STAIRS, "facing=east,half=top");   /* upside down beside right way up: no corner */
    n = stairs_boxes((bid_t)state_with(B_STONE_STAIRS, "facing=north"), nb, q);
    ok_line &= n == 2;
    CHECK(ok_line && ok_out && ok_in, "1.4.1: stairs turn outer and inner corners by the stairs beside them, alone they stay straight");

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(2) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);
    /* a recipe past the 255th, by hand: four tuff polished */
    r = station_recipe(B_POLISHED_TUFF, 0);
    memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
    slots_add(s.who[0].inv.s, INV_N, B_TUFF, 4);
    in.craft = (uint16_t)(r + 1);
    ev = sim_step(w, &s, &in); in.craft = 0;
    made_far = r > 255 && (ev & SIM_EV_CRAFTED) && inv_count(&s.who[0].inv, B_POLISHED_TUFF) == 4;
    /* the stonecutter: its recipes only at one */
    r = station_recipe(B_STONE_BRICK_STAIRS, 2);
    slots_add(s.who[0].inv.s, INV_N, B_STONE_BRICKS, 2);
    in.craft = (uint16_t)(r + 1);
    ev = sim_step(w, &s, &in);
    cut_fail = (ev & SIM_EV_CRAFT_FAIL) != 0;
    world_set(w, 9, 101, 3, B_STONECUTTER);
    s.who[0].open = OPEN_STONECUTTER; s.who[0].open_x = 9; s.who[0].open_y = 101; s.who[0].open_z = 3;
    ev = sim_step(w, &s, &in); in.craft = 0;
    ok_cut = r >= 0 && cut_fail && (ev & SIM_EV_CRAFTED) && inv_count(&s.who[0].inv, B_STONE_BRICK_STAIRS) == 1 && inv_count(&s.who[0].inv, B_STONE_BRICKS) == 1;
    s.who[0].open = OPEN_NONE;
    CHECK(made_far && ok_cut, "1.4.1: recipes past the 255th are made; a stonecutter's only at a stonecutter");
    {   /* a gate opens while a spark torch beside it is lit, and shuts when it goes */
        int opened, shut;
        sim_set_block(w, &s, 5, 101, 6, (bid_t)state_with(B_BIRCH_GATE, "facing=south,open=false"));
        step_n(w, &s, &in, 2);
        put(w, &s, 4, 101, 6, "redstone_torch[facing=up,lit=true]");
        step_n(w, &s, &in, 6);
        opened = strstr(BLOCKS[world_get(w, 5, 101, 6)].props, "open=true") != NULL && !BLOCKS[world_get(w, 5, 101, 6)].solid;
        sim_set_block(w, &s, 4, 101, 6, B_AIR);
        step_n(w, &s, &in, 6);
        shut = strstr(BLOCKS[world_get(w, 5, 101, 6)].props, "open=false") != NULL;
        CHECK(opened && shut, "1.4.1: a gate opens with spark power and shuts when it stops");
    }
    CHECK(BLOCKS[B_SMALL_AMETHYST_BUD].emit == 1 && BLOCKS[B_LARGE_AMETHYST_BUD].emit == 4 && BLOCKS[B_AMETHYST_CLUSTER].emit == 5
          && item_info(B_DEEPSLATE_BRICKS)->smelt == B_CRACKED_DEEPSLATE_BRICKS && slab_double(B_TUFF_BRICK_SLAB) == B_TUFF_BRICKS
          && BLOCKS[B_GLASS_PANE].shape == SHAPE_BARS, "1.4.1: buds glow as they grow; cracked shale; tuff bricks; panes");
    printf("1.4.1 fixes and extras ok\n");
    free(w);
}

/* 1.5: the new woods */
static int logs_in(World *w, int base, int32_t x0, int32_t z0, int32_t x1, int32_t z1)
{
    int32_t x, y, z;
    int n = 0;
    for (y = 100; y < 140; y++) for (z = z0; z <= z1; z++) for (x = x0; x <= x1; x++) n += state_base(world_get(w, x, y, z)) == base;
    return n;
}
/* 1.6.1: packed sections. Every kind of section reads back what was put in, grows when a new kind of block comes
 * in and gives its pages back; the DSi's 7 x 7 columns take a fraction of the 12 KB a section they took before */
static void test_packed161(void)
{
    World *w = new_world(3, 4500);
    static bid_t b[SEC_CELLS], back[SEC_CELLS];
    SecSlot t;
    int i, ok = 1, used0, spots, most = 0, sum = 0, n = 0, sy;
    memset(&t, 0, sizeof(t));
    used0 = sec_pool_used(w);
    for (i = 0; i < SEC_CELLS; i++) b[i] = B_STONE;
    sec_pack(w, &t.s, b);
    ok &= t.s.bpb == 0 && sec_get(&t.s, 77) == B_STONE && t.s.nonair == SEC_CELLS;
    for (i = 0; i < 300; i++) sec_set(w, &t.s, i * 13, (bid_t)(i < 15 ? B_DIRT + i : i % 280 + 1));   /* 4, then 8, then 16 bits */
    ok &= t.s.bpb == 16;
    sec_unpack(&t.s, back);
    for (i = 0; i < 300; i++) ok &= back[i * 13] == (bid_t)(i < 15 ? B_DIRT + i : i % 280 + 1);
    for (i = 0; i < SEC_CELLS; i++) b[i] = (bid_t)(i % 3 ? B_AIR : B_SAND);
    sec_pack(w, &t.s, b);
    ok &= t.s.bpb == 4 && t.s.nonair == (SEC_CELLS + 2) / 3;
    for (i = 0; i < SEC_CELLS; i++) ok &= sec_get(&t.s, i) == b[i];
    sec_light_mut(w, &t.s)[5] = 0x37;
    ok &= sec_light_get(&t.s, 5) == 0x37 && !sec_light_compact(w, &t.s);
    sec_light_mut(w, &t.s)[5] = 0;
    ok &= sec_light_compact(w, &t.s) && !t.s.light;
    sec_free(w, &t.s);
    CHECK(ok && sec_pool_used(w) == used0, "1.6.1: packed sections read back what was put in, grow a size at a time and give their pages back");
    for (spots = 0; spots < 8; spots++) {          /* the DSi's view at eight spots of terrain 8 */
        int u;
        world_reset(w, 7000 + (uint64_t)spots, NULL);
        w->gen = 8;
        world_set_center(w, spots * 400 - 1600, spots * 300);
        fill(w);
        u = sec_pool_used(w) * (SEC_PAGE / 2) / 1024;
        if (u > most) most = u;
        sum += u; n++;
    }
    for (i = 0; i < w->dim * w->dim; i++) for (sy = 0; sy < WORLD_SECS_Y; sy++) if (w->cols[i].loaded) ok &= w->pool.low == 0;
    printf("  packed 1.6.1: the DSi's 49 columns take %d KB of pages on average, %d KB at most (%d KB before)\n", sum / n, most,
           w->dim * w->dim * WORLD_SECS_Y * 12);
    CHECK(ok && most * 3 < w->dim * w->dim * WORLD_SECS_Y * 12, "1.6.1: loaded land takes under a third of what it took before");
}

/* 1.6.4: a worn-out tool stays as a stub that works as a bare hand, and is repaired at a crafting table */
static void test_tools164(void)
{
    World *w = new_world(1, 60);
    static Sim s;
    SimIn in;
    uint16_t a[256], b[256];
    int x, y, z, ok, hand, iron, c0;
    uint32_t ev;
    world_reset(w, 164, NULL);
    w->gen = 1;
    fill(w);
    for (y = 100; y < 108; y++) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) world_set(w, x, y, z, y == 100 ? B_STONE : B_AIR);
    sim_init(&s, 0);
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    world_set(w, 8, 101, 10, B_STONE);
    ok = aim_at(w, &s, &in, 8, 101, 10);
    /* how long stone takes: by hand, with a new pickaxe, with a worn-out one */
    s.who[0].inv.s[0].item = I_IRON_PICK; s.who[0].inv.s[0].count = 1; s.who[0].inv.s[0].used = (uint16_t)(item_info(I_IRON_PICK)->uses - 1); in.sel = 0;
    in.held = SIM_BREAK;
    for (iron = 0; iron < 400 && world_get(w, 8, 101, 10) == B_STONE; iron++) sim_step(w, &s, &in);
    in.held = 0;
    ok &= world_get(w, 8, 101, 10) == B_AIR && s.who[0].inv.s[0].count == 1 && SLOT_WORN(&s.who[0].inv.s[0]);
    CHECK(ok, "1.6.4: a pickaxe's last use wears it out, and it stays");
    world_set(w, 8, 101, 10, B_STONE);
    c0 = count_item(&s, B_COBBLE);
    in.held = SIM_BREAK;
    for (hand = 0; hand < 400 && world_get(w, 8, 101, 10) == B_STONE; hand++) sim_step(w, &s, &in);
    in.held = 0;
    printf("  tools 1.6.4: stone takes %d ticks with an iron pickaxe, %d with it worn out\n", iron, hand);
    step_n(w, &s, &in, 40);
    CHECK(hand > iron * 3 && s.who[0].inv.s[0].used == item_info(I_IRON_PICK)->uses && count_item(&s, B_COBBLE) == c0,
          "1.6.4: worn out, it digs as a bare hand (no cobblestone), and wears no further");
    item_icon(I_IRON_PICK, a); item_stub_icon(I_IRON_PICK, b);
    CHECK(memcmp(a, b, sizeof(a)) != 0, "1.6.4: a worn-out tool has its own picture");
    /* repair: at a table, 2 iron for a pickaxe, each giving back half */
    s.who[0].inv.s[1].item = I_IRON_INGOT; s.who[0].inv.s[1].count = 3;
    in.craft = (uint16_t)(RECIPE_N + 0 + 1);
    ev = sim_step(w, &s, &in);
    CHECK(!(ev & SIM_EV_CRAFTED) && s.who[0].inv.s[1].count == 3, "1.6.4: no repair away from a crafting table");
    world_set(w, 9, 101, 8, B_TABLE);
    s.who[0].open = OPEN_TABLE; s.who[0].open_x = 9; s.who[0].open_y = 101; s.who[0].open_z = 8; in.held = SIM_PAUSED;
    s.who[0].inv.s[1].count = 1;
    ev = sim_step(w, &s, &in);
    ok = (ev & SIM_EV_CRAFTED) && !s.who[0].inv.s[1].count && s.who[0].inv.s[0].used == item_info(I_IRON_PICK)->uses - (item_info(I_IRON_PICK)->uses + 1) / 2;
    CHECK(ok, "1.6.4: one iron mends half a pickaxe");
    s.who[0].inv.s[1].item = I_IRON_INGOT; s.who[0].inv.s[1].count = 3;
    ev = sim_step(w, &s, &in);
    CHECK((ev & SIM_EV_CRAFTED) && s.who[0].inv.s[0].used == 0 && s.who[0].inv.s[1].count == 2, "and one more the rest, taking no more than it needs");
    /* a sword, 1 diamond; a wooden one, planks of any wood; diamond chestplate half a new one's 8 */
    s.who[0].inv.s[0].item = I_DIAMOND_SWORD; s.who[0].inv.s[0].used = item_info(I_DIAMOND_SWORD)->uses;
    s.who[0].inv.s[1].item = I_DIAMOND; s.who[0].inv.s[1].count = 5;
    ev = sim_step(w, &s, &in);
    CHECK((ev & SIM_EV_CRAFTED) && !s.who[0].inv.s[0].used && s.who[0].inv.s[1].count == 4, "1.6.4: a diamond mends a sword");
    s.who[0].inv.s[0].item = I_WOOD_SAW; s.who[0].inv.s[0].used = item_info(I_WOOD_SAW)->uses;
    s.who[0].inv.s[1].item = B_BIRCH_PLANKS; s.who[0].inv.s[1].count = 5;
    ev = sim_step(w, &s, &in);
    CHECK((ev & SIM_EV_CRAFTED) && !s.who[0].inv.s[0].used && s.who[0].inv.s[1].count == 3, "1.6.4: 2 birch planks mend a wooden axe");
    memset(&s.who[0].inv.s[0], 0, sizeof(Slot));
    s.who[0].armor[1].item = I_DIAMOND_CHEST; s.who[0].armor[1].count = 1; s.who[0].armor[1].used = item_info(I_DIAMOND_CHEST)->uses;
    s.who[0].inv.s[1].item = I_DIAMOND; s.who[0].inv.s[1].count = 9;
    in.craft = (uint16_t)(RECIPE_N + INV_N + 1 + 1);
    ev = sim_step(w, &s, &in);
    CHECK((ev & SIM_EV_CRAFTED) && !s.who[0].armor[1].used && s.who[0].inv.s[1].count == 5, "1.6.4: 4 diamonds mend a worn diamond chestplate");
    in.craft = 0;
    s.who[0].inv.s[0].item = I_SHEARS; s.who[0].inv.s[0].count = 1; s.who[0].inv.s[0].used = 3;
    in.craft = (uint16_t)(RECIPE_N + 0 + 1);
    s.who[0].inv.s[1].item = I_IRON_INGOT; s.who[0].inv.s[1].count = 1;
    ev = sim_step(w, &s, &in);
    CHECK((ev & SIM_EV_CRAFTED) && !s.who[0].inv.s[0].used && !s.who[0].inv.s[1].count, "1.6.4: an iron mends shears");
    free(w);
}

/* 1.6.3: terrain 9. Level plains, peaks to 240, diamonds as common at -72 as at 8 in terrain 8, great caverns that
 * never leak, no floating land, homes deep down, and a tall world that saves and loads the same, over and over */
extern int g6_gen;
int g9_cavern(uint64_t seed, int32_t x, int32_t z, int *wl, int32_t box[6]);
int g9_cavern_cell(uint64_t seed, int32_t x, int y, int32_t z);
static int land_cell(bid_t id)
{
    bid_t b = state_base(id);
    return BLOCKS[id].solid && BLOCKS[id].opaque && !BLOCKS[id].liquid && WOOD_PART(b) == WP_NONE && b != B_ICE
        && b != B_BROWN_CAP && b != B_RED_CAP && b != B_MUSHROOM_STEM && b != B_PUMPKIN && b != B_CACTUS;
}
/* 1.6.5: deep land on demand: deep ground far under the eye waits as plain stone and is made as the eye comes near;
 * a run is the same with it waiting or made; items and monsters stay in the deep caves */
static int deep_count(const World *w)
{
    int i, n = 0;
    uint32_t m;
    for (i = 0; i < w->dim * w->dim; i++) if (w->cols[i].loaded) for (m = w->cols[i].deep; m; m >>= 1) n += (int)(m & 1);
    return n;
}

static void test_deep165(void)
{
    World *a = new_world(3, 4500), *b = new_world(3, 4500);
    static Sim sa, sb;
    SimIn in;
    int i, k, waited = 0, most = 0, stalls = 0, deep_mobs = 0, made_ok = 1, diffs = 0, ldiffs = 0, ok;
    int32_t X = 0, Z = 0, top = 0, floor_y = 0, x, y, z;
    int wl = 0;
    int32_t box[6];
    uint64_t seed = 0;
    for (i = 0; i < 60; i++) {                          /* a seed with a great cavern near the middle */
        seed = 900 + (uint64_t)i;
        g6_gen = 9;
        if (g9_cavern(seed, 64, 64, &wl, box)) break;
    }
    X = (box[0] + box[3]) / 2; Z = (box[2] + box[5]) / 2;
    for (k = 0; k < 2; k++) {
        World *w = k ? b : a;
        world_reset(w, seed, NULL);
        world_set_height(w, TALL_Y0, TALL_HEIGHT);
        w->gen = 9;
        world_set_center(w, floor_shift(X, 4), floor_shift(Z, 4));
    }
    top = gen_surface(seed, 9, X, Z);
    world_set_eye(b, top + 2);
    fill(a); fill(b);
    waited = deep_count(b);
    printf("  1.6.5: standing at %d, %d of 49 columns' 24 sections wait as plain stone (none when nothing says where the eye is: %d)\n",
           (int)top + 2, waited, deep_count(a));
    CHECK(waited >= 49 * 3 && !deep_count(a), "1.6.5: deep ground far under the eye waits to be made");
    /* the same run, made at once or as the eye comes down */
    for (y = box[4]; y > wl && !floor_y; y--)
        if (world_get(a, X, y, Z) == B_AIR && world_get(a, X, y - 1, Z) != B_AIR) floor_y = y;
    for (k = 0; k < 2; k++) {
        Sim *s = k ? &sb : &sa;
        sim_init(s, 0);
        s->time = DAY_TICKS / 2;                          /* night: monsters about */
        s->who[0].pl.x = FXI(X) + 2048; s->who[0].pl.y = FXI(top + 2); s->who[0].pl.z = FXI(Z) + 2048;
    }
    memset(&in, 0, sizeof(in));
    for (i = 0; i < 1600; i++) {
        int32_t py = top + 2 - (int32_t)((top + 2 - floor_y) * (i < 1200 ? i : 1200) / 1200);
        for (k = 0; k < 2; k++) {
            Sim *s = k ? &sb : &sa;
            if (i % 8 == 0 || i < 1200) { s->who[0].pl.x = FXI(X) + 2048; s->who[0].pl.y = FXI(py); s->who[0].pl.z = FXI(Z) + 2048; s->who[0].pl.vy = 0; }
        }
        world_set_eye(b, fx_floor(sb.who[0].pl.y));
        world_stream_units(b, 3000);                    /* a DSi frame's loading or so */
        while (!sim_ready(b, &sb)) { world_stream_units(b, 3000); stalls++; }
        sim_step(a, &sa, &in);
        sim_step(b, &sb, &in);
        if (deep_count(b) > most) most = deep_count(b);
        if (sim_digest(&sa) != sim_digest(&sb)) { made_ok = 0; break; }
    }
    for (k = 0; k < MOB_MAX; k++) deep_mobs += sa.mob[k].health && sa.mob[k].b.y < 0;
    printf("  1.6.5: walked down to %d over 1,600 ticks: the same run (%s), %d loading steps waited for\n",
           (int)floor_y, made_ok ? "same" : "differs", stalls);
    CHECK(made_ok && floor_y < 0, "1.6.5: a run is the same with deep ground made at once or as you come near");
    /* made, it's the same land and light as made at once */
    world_set_eye(b, TALL_Y0);
    fill(b);
    for (k = 0; k < 49; k++) {
        int32_t cx = floor_shift(X, 4) - 3 + k % 7, cz = floor_shift(Z, 4) - 3 + k / 7;
        const Column *ca = world_column(a, cx, cz), *cb = world_column(b, cx, cz);
        if (!ca || !cb || cb->deep) { diffs++; continue; }
        for (y = TALL_Y0; y < TALL_Y0 + TALL_HEIGHT; y++) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
            diffs += sec_get(&ca->sec[y >> 4]->s, CIDX(x, y & 15, z)) != sec_get(&cb->sec[y >> 4]->s, CIDX(x, y & 15, z));
            ldiffs += sec_light_get(&ca->sec[y >> 4]->s, CIDX(x, y & 15, z)) != sec_light_get(&cb->sec[y >> 4]->s, CIDX(x, y & 15, z));
        }
    }
    printf("  1.6.5: all made: %d blocks and %d lights differ from land made at once\n", diffs, ldiffs);
    CHECK(!diffs && !ldiffs, "1.6.5: deep ground made later is the same land, lit the same");
    /* a change in deep ground that waited makes it first */
    world_set_eye(b, top + 2);
    world_set_center(b, floor_shift(X, 4) + 9, floor_shift(Z, 4));
    fill(b);
    {
        Column *c = world_column(b, floor_shift(X, 4) + 12, floor_shift(Z, 4));
        int bit = -5 - W_SY0(b);
        ok = c && (c->deep >> bit & 1);
        world_set(b, (floor_shift(X, 4) + 12) * 16 + 3, -77, Z, B_GLASS);
        ok &= !(c->deep >> bit & 1) && world_get(b, (floor_shift(X, 4) + 12) * 16 + 3, -77, Z) == B_GLASS;
    }
    CHECK(ok, "1.6.5: changing deep ground that waited makes it first");
    /* monsters come in deep caves (before, never under 2) */
    {
        static Sim sc;
        int n = 0;
        sim_init(&sc, 0);
        sc.time = DAY_TICKS / 2;
        sc.who[0].pl.x = FXI(X) + 2048; sc.who[0].pl.y = FXI(floor_y); sc.who[0].pl.z = FXI(Z) + 2048;
        for (i = 0; i < 2400; i++) { sc.who[0].pl.x = FXI(X) + 2048; sc.who[0].pl.y = FXI(floor_y); sc.who[0].pl.z = FXI(Z) + 2048; sc.who[0].pl.vy = 0; sim_step(a, &sc, &in); }
        for (k = 0; k < MOB_MAX; k++) n += sc.mob[k].health && sc.mob[k].kind >= MOB_ZOMBIE && sc.mob[k].b.y < FXI(0);
        printf("  1.6.5: %d monsters about in a great cavern at %d after 2 minutes\n", n, (int)floor_y);
        CHECK(n > 0, "1.6.5: monsters come in deep caves");
    }
    /* items dropped deep stay */
    {
        Drop *d;
        int32_t dy = floor_y;
        sim_drop_item(&sa, FXI(X + 6) + 2048, FXI(dy) + 2048, FXI(Z) + 2048, B_COBBLE, 1);   /* out of reach */
        sa.who[0].pl.y = FXI(dy + 1);
        for (i = 0; i < 40; i++) sim_step(a, &sa, &in);
        for (d = NULL, k = 0; k < DROP_MAX; k++) if (sa.drop[k].k.count && sa.drop[k].k.item == B_COBBLE && fx_floor(sa.drop[k].y) < 0) d = &sa.drop[k];
        CHECK(d != NULL, "1.6.5: an item dropped in a deep cave stays (it fell out of the world under -16 before)");
    }
}

/* 1.7.2: terrain 10's lands: every one turns up within 6,000 blocks of the start in 9 of 10 seeds, and no hot land lies
 * within 64 blocks of a snowy one */
/* 1.9.8: which lands terrain 10 makes, and which terrain 12 */
static int made_by(int gen, int b)
{
    if (b == BIOME_SNOWY || b == BIOME_MOUNTAINS) return 0;   /* terrain 2's own */
    if (gen < 12) return b < LAND_GREEN_TAIGA;
    return b != BIOME_RAINFOREST && b != BIOME_SEASONAL_FOREST && b != BIOME_TAIGA && b != BIOME_ICE_DESERT && b != LAND_OLD_PINE && b != LAND_OLD_SPRUCE;
}
static int hot_land(int b) { int B = LANDS[b].base; return B == BIOME_DESERT || B == BIOME_SAVANNA || B == BIOME_RAINFOREST; }
static void test_lands172(void)
{
    static uint8_t seen[LAND_ALL];
    int s, i, j, b, bad = 0, missing = 0, kinds = 0, rows = 1;
    for (b = 0; b < LAND_ALL; b++) rows &= LANDS[b].name != NULL && LANDS[b].base < BIOME_ALL && LANDS[LANDS[b].base].base == LANDS[b].base;
    CHECK(rows, "1.7.2: every land has a row, following one of Beta's");
    for (s = 0; s < 10; s++) {
        static uint8_t here[LAND_ALL];
        memset(here, 0, sizeof(here));
        for (j = -93; j <= 93; j++) for (i = -93; i <= 93; i++) {
            int32_t x = i * 64, z = j * 64;
            b = gen_biome_at(1000 + (uint64_t)s * 7919, 10, x, z);
            here[b] = 1;
            if (hot_land(b) && !(i & 3) && !(j & 3)) {
                static const int8_t DX[8] = { 64, -64, 0, 0, 45, -45, 45, -45 }, DZ[8] = { 0, 0, 64, -64, 45, 45, -45, -45 };
                int d;
                for (d = 0; d < 8; d++) bad += (LANDS[gen_biome_at(1000 + (uint64_t)s * 7919, 10, x + DX[d], z + DZ[d])].flags & LF_SNOWY) != 0;
            }
        }
        for (b = 0; b < LAND_ALL; b++) seen[b] += here[b];
    }
    for (b = 0; b < LAND_ALL; b++) {
        if (!made_by(10, b)) continue;
        kinds++;
        if (seen[b] < 9) { printf("  %s in %d of 10 seeds\n", LANDS[b].name, seen[b]); missing++; }
    }
    printf("  1.7.2: terrain 10 has %d lands, each found within 6,000 blocks in 9 of 10 seeds but %d; %d hot spots beside snow\n", kinds, missing, bad);
    CHECK(kinds >= 40 && !missing, "1.7.2: every land turns up within 6,000 blocks of the start in 9 of 10 seeds");
    CHECK(!bad, "1.7.2: no hot land within 64 blocks of snow");
}

/* 1.7.3: terrain 10's ground: each land's top, the badlands' bands and spires, gold under the clay */
static int top_of(uint64_t seed, int32_t x, int32_t z, bid_t *col, int *h)
{
    static bid_t sec[SEC_CELLS];
    int sy, k, n = 0;
    *h = -999;
    for (sy = 17; sy >= -1; sy--) {
        gen_section(seed, 10, x >> 4, sy, z >> 4, sec);
        for (k = 15; k >= 0; k--) {
            bid_t b = state_base(sec[CIDX(x & 15, k, z & 15)]);
            if (*h == -999 && b && b != B_SNOW_LAYER && !(BLOCKS[b].flags & BF_PLANT) && b != B_TALL_GRASS && b != B_FERN
                && !IS_LEAVES(b) && WOOD_PART(b) == WP_NONE && b != B_VINE) *h = sy * 16 + k;
            if (*h != -999 && n < 64) col[n++] = b;
        }
        if (n >= 64) break;
    }
    return n;
}

static void test_ground173(void)
{
    static const int WANT[][3] = { { LAND_MUSHROOM_FIELDS, B_MYCELIUM, B_MYCELIUM }, { LAND_STONY_SHORE, B_STONE, B_STONE },
                                   { LAND_SNOWY_SLOPES, B_SNOW, B_SNOW }, { LAND_OLD_SPRUCE, B_PODZOL, B_COARSE_DIRT },
                                   { LAND_FROZEN_PEAKS, B_PACKED_ICE, B_SNOW }, { LAND_GRAVELLY_HILLS, B_GRAVEL, B_GRAVEL },
                                   { LAND_BADLANDS, B_RED_SAND, B_TERRACOTTA } };   /* the land's own ground, or its second */
    int got[7] = { 0 }, all[7] = { 0 }, s, i, j, w, kinds = 0, bands = 0, bcols = 0, gold = 0, spire = 0, old = 0;
    bid_t col[64];
    for (s = 0; s < 4; s++) for (j = -40; j <= 40; j++) for (i = -40; i <= 40; i++) {
        uint64_t seed = 1000 + (uint64_t)s * 7919;
        int32_t x = i * 48 + 5, z = j * 48 + 3;
        int b = gen_biome_at(seed, 10, x, z), h, n, k;
        for (w = 0; w < 7; w++) if (WANT[w][0] == b) break;
        if (w == 7 && b != LAND_ERODED_BADLANDS && b != LAND_WOODED_BADLANDS) continue;
        n = top_of(seed, x, z, col, &h);
        if (w < 7 && h >= SEA_LEVEL && n && col[0] != B_ICE && col[0] != B_WATER) {   /* dry land only: cold lakes freeze over */
            bid_t t = col[0] >= B_WHITE_TERRACOTTA && col[0] <= B_BLACK_TERRACOTTA ? B_TERRACOTTA : col[0];
            all[w]++; got[w] += t == WANT[w][1] || t == WANT[w][2];
        }
        if (b == LAND_BADLANDS || b == LAND_ERODED_BADLANDS || b == LAND_WOODED_BADLANDS) {
            int seen[16] = { 0 }, c = 0;
            for (k = 0; k < n && k < 40; k++) if (col[k] >= B_TERRACOTTA && col[k] <= B_BLACK_TERRACOTTA && !seen[col[k] - B_TERRACOTTA]++) c++;
            bcols++; bands += c >= 3;
        }
    }
    for (w = 0; w < 7; w++) {
        printf("  1.7.3: %s: %s%s%s on top at %d of %d dry columns\n", LANDS[WANT[w][0]].name, BLOCKS[WANT[w][1]].name, WANT[w][2] != WANT[w][1] ? " or " : "", WANT[w][2] != WANT[w][1] ? BLOCKS[WANT[w][2]].name : "", got[w], all[w]);
        kinds += all[w] && got[w] * 2 >= all[w];
    }
    CHECK(kinds == 7, "1.7.3: each of seven lands mostly shows its own ground on top");
    printf("  1.7.3: %d of %d badlands columns show 3 or more colours of clay\n", bands, bcols);
    CHECK(bcols && bands * 3 >= bcols * 2, "1.7.3: the badlands show bands of coloured clay");
    /* eroded badlands: spires rise up to 30 over the ground; gold lies from 32 to 80 in the badlands */
    for (s = 0; s < 10 && (!spire || !gold); s++) for (j = -60; j <= 60; j++) for (i = -60; i <= 60; i++) {
        uint64_t seed = 1000 + (uint64_t)s * 7919;
        int32_t x = i * 64, z = j * 64, a, b2;
        if (gen_biome_at(seed, 10, x, z) != LAND_ERODED_BADLANDS) continue;
        for (b2 = -16; b2 < 16 && !spire; b2++) for (a = -16; a < 16; a++) {
            int h = gen_surface(seed, 10, x + a, z + b2), lo = gen_surface(seed, 10, x + a + 12, z + b2);
            if (h - lo >= 15 && h - lo <= 32) { spire = h - lo; break; }
        }
        if (!gold) {
            static bid_t sec[SEC_CELLS];
            int sy, c;
            for (sy = 2; sy <= 4; sy++) {
                gen_section(seed, 10, x >> 4, sy, z >> 4, sec);
                for (c = 0; c < SEC_CELLS; c++) gold += sec[c] == B_GOLD_ORE;
            }
        }
        if (spire && gold) break;
    }
    printf("  1.7.3: a spire %d over the ground near it; %d gold ore from 32 to 79 in one chunk of eroded badlands\n", spire, gold);
    CHECK(spire >= 15, "1.7.3: eroded badlands stand spires 15 or more over the ground");
    CHECK(gold > 0, "1.7.3: gold well up in the badlands");
    old = BLOCKS[B_MYCELIUM].drop == B_DIRT && BLOCKS[B_PACKED_ICE].tool == TOOL_PICK && !BLOCKS[B_PACKED_ICE].liquid;
    CHECK(old, "1.7.3: mycelium drops dirt, packed ice wants a pickaxe");
}

/* 1.7.4: the new flowers and the tall plants: two blocks that come and go together, dyes, and where they grow */
static void test_plants174(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    uint32_t ev;
    int i, k, dyes = 0, seen[B_BAMBOO - B_POPPY + 1] = { 0 }, kinds = 0, old = 0, halves = 1, sx, sz, sd;
    static bid_t sec[SEC_CELLS];
    for (k = B_POPPY; k <= B_PEONY; k++) {             /* every flower gives a dye */
        for (i = 0; i < RECIPE_N; i++) if (RECIPES[i].in[0] == k && !RECIPES[i].in[1] && dye_color(RECIPES[i].out) >= 0) { dyes++; break; }
    }
    CHECK(dyes == B_PEONY - B_POPPY + 1, "1.7.4: every new flower makes a dye");
    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 1);
    for (k = 0; k < 6; k++) world_set(w, 8, 100, 6 + k, k & 1 ? B_PODZOL : B_GRASS);
    sim_init(&s, 0);
    s.time = 1000;
    memset(&in, 0, sizeof(in));
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(3) + 2048;
    step_n(w, &s, &in, 2);
    s.who[0].inv.s[0].item = B_SUNFLOWER; s.who[0].inv.s[0].count = 2;
    CHECK(aim_at(w, &s, &in, 8, 100, 6), "1.7.4: aim at the grass");
    in.sel = 0; in.press = SIM_PLACE; ev = sim_step(w, &s, &in); in.press = 0;
    CHECK((ev & SIM_EV_PLACED) && world_get(w, 8, 101, 6) == B_SUNFLOWER && world_get(w, 8, 102, 6) == tall_upper(B_SUNFLOWER)
          && s.who[0].inv.s[0].count == 1, "1.7.4: a sunflower stands two blocks tall from one item");
    s.who[0].inv.s[1].item = I_BONE_MEAL; s.who[0].inv.s[1].count = 1;
    CHECK(aim_at(w, &s, &in, 8, 101, 6), "1.7.4: aim at the sunflower");
    in.sel = 1; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0;
    step_n(w, &s, &in, 2);
    CHECK(count_item(&s, B_SUNFLOWER) == 2, "1.7.4: bone meal on a tall flower gives another");
    CHECK(dig_out(w, &s, &in, 8, 102, 6) && world_get(w, 8, 101, 6) == B_AIR, "1.7.4: breaking its top takes the whole plant");
    step_n(w, &s, &in, 40);
    CHECK(count_item(&s, B_SUNFLOWER) == 3, "1.7.4: and gives the one sunflower back");
    world_set(w, 8, 101, 7, B_PEONY); world_set(w, 8, 102, 7, tall_upper(B_PEONY));   /* on podzol */
    sim_set_block(w, &s, 8, 101, 7, B_AIR);
    step_n(w, &s, &in, 4);
    CHECK(world_get(w, 8, 102, 7) == B_AIR, "1.7.4: a top left with nothing under it falls");
    /* terrain 10 grows all of them; terrains 1 to 9 none */
    for (sd = 0; sd < 6; sd++) for (sz = -12; sz <= 12; sz++) for (sx = -12; sx <= 12; sx++) {
        int g = sd < 4 ? 10 : sd + 4, sy, c;   /* seeds 0 to 3 in terrain 10, then terrains 8 and 9 */
        uint64_t seed = 1000 + (uint64_t)sd * 7919;
        int32_t cx = sx * 23, cz = sz * 23;
        int b = gen_biome_at(seed, g, cx * 16 + 8, cz * 16 + 8), H = gen_surface(seed, g, cx * 16 + 8, cz * 16 + 8);
        if (g == 10 && (LANDS[b].flowers == 0 && LANDS[b].grass == 0)) continue;
        for (sy = (H >> 4) - 1; sy <= (H >> 4) + 1; sy++) {
            gen_section(seed, g, cx, sy, cz, sec);
            for (c = 0; c < SEC_CELLS; c++) {
                bid_t id = sec[c], base = state_base(id);
                if (base < B_POPPY || base > B_BAMBOO) continue;
                if (g != 10) { old++; continue; }
                if (!seen[base - B_POPPY]++) kinds++;
                if (IS_TALL_PLANT(base) && id == base) {     /* a lower half: its top is over it */
                    int y = (c >> 8) & 15;
                    if (y < 15 && sec[c + 256] != tall_upper(base)) halves = 0;
                }
            }
        }
    }
    for (k = 0; k <= B_BAMBOO - B_POPPY; k++) if (!seen[k]) printf("  1.7.4: no %s found\n", BLOCKS[B_POPPY + k].name);
    printf("  1.7.4: terrain 10 grows %d of the %d new plants in 2,500 chunks; terrains 8 and 9 grow %d\n", kinds, B_BAMBOO - B_POPPY + 1, old);
    CHECK(kinds == B_BAMBOO - B_POPPY + 1 && !old, "1.7.4: terrain 10 grows every new plant, the old terrains none");
    /* berries: planted, grown with bone meal, picked; the bush holds you back; bamboo grows; litter piles up */
    for (k = 0; k < 6; k++) world_set(w, 8, 101, 6 + k, B_AIR), world_set(w, 8, 102, 6 + k, B_AIR);
    s.who[0].inv.s[2].item = I_SWEET_BERRIES; s.who[0].inv.s[2].count = 1;
    s.who[0].inv.s[3].item = I_BONE_MEAL; s.who[0].inv.s[3].count = 9;
    CHECK(aim_at(w, &s, &in, 8, 100, 8), "1.7.4: aim at the ground");
    in.sel = 2; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0;
    CHECK(world_get(w, 8, 101, 8) == B_SWEET_BERRY_BUSH && !s.who[0].inv.s[2].count, "1.7.4: sweet berries plant a bush");
    CHECK(aim_at(w, &s, &in, 8, 101, 8), "1.7.4: aim at the bush");
    for (k = 0; k < 3; k++) { in.sel = 3; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0; }
    CHECK(BLOCKS[world_get(w, 8, 101, 8)].level == 3, "1.7.4: bone meal grows it to ripe");
    in.sel = 4; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0;
    step_n(w, &s, &in, 40);
    k = count_item(&s, I_SWEET_BERRIES);
    CHECK(k >= 2 && k <= 3 && BLOCKS[world_get(w, 8, 101, 8)].level == 1, "1.7.4: a ripe bush gives 2 or 3 berries and starts over");
    {
        fx32 z0;
        int hp = s.who[0].health, t;
        for (t = 0; t < 10; t++) world_set(w, 16, 101, t, (bid_t)state_with(B_SWEET_BERRY_BUSH, "age=3"));   /* a hedge along +z */
        s.who[0].pl.x = FXI(16) + 2048; s.who[0].pl.z = FXI(0) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.vx = s.who[0].pl.vz = 0;
        in.yaw = 0; in.pitch = 0; in.fwd = 1;       /* walk +z through the bush */
        z0 = s.who[0].pl.z;
        for (t = 0; t < 30; t++) sim_step(w, &s, &in);
        in.fwd = 0;
        CHECK(s.who[0].pl.z - z0 > 0 && s.who[0].health < hp, "1.7.4: walking through a berry bush scratches");
        printf("  1.7.4: 30 ticks walking into a berry bush went %d/16 of a block, health %d to %d\n", (int)((s.who[0].pl.z - z0) * 16 / FX_ONE), hp, s.who[0].health);
    }
    world_set(w, 9, 100, 9, B_GRASS); world_set(w, 10, 100, 9, B_GRASS);
    world_set(w, 9, 101, 9, B_BAMBOO);
    s.who[0].pl.x = FXI(9) + 2048; s.who[0].pl.z = FXI(5) + 2048; s.who[0].pl.y = FXI(101); step_n(w, &s, &in, 2);
    CHECK(aim_at(w, &s, &in, 9, 101, 9), "1.7.4: aim at the bamboo");
    for (k = 0; k < 3; k++) { in.sel = 3; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0; }
    CHECK(world_get(w, 9, 102, 9) == B_BAMBOO && world_get(w, 9, 104, 9) == B_BAMBOO, "1.7.4: bone meal grows bamboo");
    world_set(w, 10, 101, 9, B_LEAF_LITTER);
    s.who[0].inv.s[5].item = B_LEAF_LITTER; s.who[0].inv.s[5].count = 5;
    CHECK(aim_at(w, &s, &in, 10, 101, 9), "1.7.4: aim at the leaf litter");
    for (k = 0; k < 5; k++) { in.sel = 5; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0; }
    CHECK(BLOCKS[world_get(w, 10, 101, 9)].level == 4 && s.who[0].inv.s[5].count == 2, "1.7.4: leaf litter piles up to four clumps in a block");
    CHECK(halves, "1.7.4: every tall plant in new land has its top");
}

/* 1.7.5: giant spruces and pines, fallen trees, ice spikes and mossy boulders in terrain 10; four spruce saplings */
static void test_trees175(void)
{
    static Sim s;
    static bid_t sec[SEC_CELLS];
    World *w = new_world(2, 6000);
    SimIn in;
    int sd, sx, sz, giant = 0, fallen = 0, spike = 0, boulder = 0, tallest = 0, k, old = 0;
    bid_t sx_ = (bid_t)state_with(B_SPRUCE_LOG, "axis=x"), ox_ = (bid_t)state_with(B_LOG, "axis=x"), oz_ = (bid_t)state_with(B_LOG, "axis=z");
    for (sd = 0; sd < 6; sd++) for (sz = -14; sz <= 14; sz++) for (sx = -14; sx <= 14; sx++) {
        int g = sd < 4 ? 10 : 9, sy, c;
        uint64_t seed = 1000 + (uint64_t)(sd & 3) * 7919;
        int32_t cx = sx * 19, cz = sz * 19;
        int b = gen_biome_at(seed, g, cx * 16 + 8, cz * 16 + 8), H = gen_surface(seed, g, cx * 16 + 8, cz * 16 + 8);
        if (g == 10 && b != LAND_ICE_SPIKES && b != LAND_OLD_SPRUCE && b != LAND_OLD_PINE && LANDS[b].trees < 30) continue;
        for (sy = (H >> 4) - 1; sy <= (H >> 4) + 2; sy++) {
            int top = 0;
            gen_section(seed, g, cx, sy, cz, sec);
            for (c = 0; c < SEC_CELLS; c++) {
                bid_t id = sec[c];
                int x = c & 15, z = (c >> 4) & 15, y = c >> 8;
                if (sy * 16 + y < H - 6) continue;
                if (g == 9) { old += id == B_PACKED_ICE || (id == B_MOSSY_COBBLE && sy * 16 + y > 50) || id == sx_; continue; }
                if (id == B_SPRUCE_LOG && x < 15 && z < 15 && sec[c + 1] == B_SPRUCE_LOG && sec[c + 16] == B_SPRUCE_LOG && sec[c + 17] == B_SPRUCE_LOG) giant++;
                if (id == sx_ || id == ox_ || id == oz_ || id == (bid_t)state_with(B_SPRUCE_LOG, "axis=z")
                    || id == (bid_t)state_with(B_BIRCH_LOG, "axis=x") || id == (bid_t)state_with(B_BIRCH_LOG, "axis=z")) fallen++;
                if (id == B_PACKED_ICE && b == LAND_ICE_SPIKES) { spike++; if (sy * 16 + y > top) top = sy * 16 + y; }
                if (id == B_MOSSY_COBBLE && sy * 16 + y > 50) boulder++;
            }
            if (top - H > tallest) tallest = top - H;
        }
    }
    printf("  1.7.5: in terrain 10 %d giant trunk cells, %d fallen log cells, %d packed ice in spikes (the tallest %d over the ground), %d boulder cells; terrain 9 %d\n",
           giant, fallen, spike, tallest, boulder, old);
    CHECK(giant && fallen && spike && boulder && !old, "1.7.5: terrain 10 has giant spruces, fallen trees, ice spikes and mossy boulders; terrain 9 none");
    CHECK(tallest >= 10 && tallest <= 32, "1.7.5: ice spikes stand up to 30 over the snow");
    /* four spruce saplings grow a giant spruce */
    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 1);
    for (k = 0; k < 4; k++) { world_set(w, 4 + (k & 1), 100, 4 + (k >> 1), B_GRASS); world_set(w, 4 + (k & 1), 101, 4 + (k >> 1), B_SPRUCE_SAPLING); }
    for (k = 0; k < 40; k++) { int32_t y; for (y = 102; y < 140; y++) world_set(w, 4 + (k % 8) - 2, y, 4 + (k / 8) - 2, B_AIR); }
    sim_init(&s, 0);
    memset(&in, 0, sizeof(in));
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(4) + 2048;
    step_n(w, &s, &in, 2);
    s.who[0].inv.s[0].item = I_BONE_MEAL; s.who[0].inv.s[0].count = 9;
    CHECK(aim_at(w, &s, &in, 5, 101, 4), "1.7.5: aim at a sapling");
    for (k = 0; k < 9 && world_get(w, 5, 101, 4) != B_SPRUCE_LOG; k++) { in.sel = 0; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0; }
    CHECK(world_get(w, 4, 101, 4) == B_SPRUCE_LOG && world_get(w, 5, 101, 5) == B_SPRUCE_LOG && world_get(w, 4, 110, 5) == B_SPRUCE_LOG,
          "1.7.5: four spruce saplings in a square grow a giant spruce");
}

/* 1.7.6: powder snow (sinking, leather boots, the cold, buckets) and the new creatures */
static void test_snow176(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    uint32_t ev;
    int i, k, hp, shrooms = 0, venison = 0, coats[5] = { 0 }, pigs_snow = 0;
    fx32 y0;
    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    for (k = 0; k < 9; k++) { world_set(w, 7 + k % 3, 100, 7 + k / 3, B_POWDER_SNOW); world_set(w, 7 + k % 3, 99, 7 + k / 3, B_POWDER_SNOW); world_set(w, 7 + k % 3, 98, 7 + k / 3, B_STONE); }
    sim_init(&s, 0);
    s.time = 1000;
    memset(&in, 0, sizeof(in));
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048;
    y0 = s.who[0].pl.y;
    for (k = 0; k < 20; k++) sim_step(w, &s, &in);
    CHECK(s.who[0].pl.y < y0 && s.who[0].pl.y > y0 - FXI(2) - 2048, "1.7.6: you sink into powder snow, slowly");
    hp = s.who[0].health;
    for (k = 0; k < 260; k++) sim_step(w, &s, &in);
    printf("  1.7.6: 14 s in powder snow: frost %d, health %d to %d (y %d, at feet %d)\n", s.who[0].frost, hp, s.who[0].health, s.who[0].pl.y * 16 / FX_ONE, world_get(w, 8, fx_floor(s.who[0].pl.y), 8));
    CHECK(s.who[0].frost >= FROST_FULL && s.who[0].health < hp, "1.7.6: the cold builds, and after 7 seconds it hurts");
    s.who[0].armor[0].item = I_LEATHER_HELMET; s.who[0].armor[0].count = 1;
    for (k = 0; k < 100; k++) sim_step(w, &s, &in);
    CHECK(s.who[0].frost == 0, "1.7.6: any leather keeps the cold out");
    s.who[0].armor[0].count = 0; s.who[0].armor[0].item = 0;
    s.who[0].armor[3].item = I_LEATHER_BOOTS; s.who[0].armor[3].count = 1;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048; s.who[0].pl.vy = 0;
    for (k = 0; k < 40; k++) sim_step(w, &s, &in);
    CHECK(s.who[0].pl.y == FXI(101) && s.who[0].pl.on_ground, "1.7.6: leather boots walk on powder snow");
    s.who[0].armor[3].count = 0; s.who[0].armor[3].item = 0;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(4) + 2048;
    s.who[0].inv.s[0].item = I_BUCKET; s.who[0].inv.s[0].count = 1;
    CHECK(aim_at(w, &s, &in, 8, 100, 7), "1.7.6: aim at the powder snow");
    in.sel = 0; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0;
    CHECK(s.who[0].inv.s[0].item == I_POWDER_SNOW_BUCKET && world_get(w, 8, 100, 7) == B_AIR, "1.7.6: a bucket scoops up powder snow");
    world_set(w, 8, 100, 6, B_STONE);
    CHECK(aim_at(w, &s, &in, 8, 100, 6), "1.7.6: aim at the stone");
    in.sel = 0; in.press = SIM_PLACE; sim_step(w, &s, &in); in.press = 0;
    CHECK(s.who[0].inv.s[0].item == I_BUCKET && world_get(w, 8, 101, 6) == B_POWDER_SNOW, "1.7.6: and sets it down again");
    /* the Stag: shears give five mushrooms, its moss grows back when it grazes, it gives leather and venison */
    arena(w, 0);
    for (k = 0; k < 1600; k++) world_set(w, -12 + k % 40, 100, -12 + k / 40, B_MYCELIUM);   /* 2.1: wide enough to wander on */
    fill(w);
    memset(s.drop, 0, sizeof(s.drop)); memset(s.mob, 0, sizeof(s.mob));
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(4) + 2048;
    put_mob(&s, 0, MOB_STAG, 50, s.who[0].pl.x, FXI(101), s.who[0].pl.z + FXI(1) + 2048); s.mob[0].wait = 400;
    in.yaw = 0; in.pitch = -6000;
    s.who[0].inv.s[0].item = I_SHEARS; s.who[0].inv.s[0].count = 1; s.who[0].inv.s[0].used = 0;
    in.sel = 0; in.press = SIM_PLACE; ev = sim_step(w, &s, &in); in.press = 0;
    CHECK(ev & SIM_EV_PICKED, "1.7.6: the shears were used on the Stag");
    for (i = 0; i < DROP_MAX; i++) if (s.drop[i].k.item == B_RED_MUSHROOM || s.drop[i].k.item == B_BROWN_MUSHROOM) shrooms += s.drop[i].k.count;
    CHECK(shrooms == 5 && (s.mob[0].flags & MF_SHEARED), "1.7.6: shears on a Mossback Stag give 5 mushrooms");
    for (k = 0; k < 6000 && (s.mob[0].flags & MF_SHEARED); k++) { s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(-4); sim_step(w, &s, &in); }
    k = world_get(w, fx_floor(s.mob[0].b.x), fx_floor(s.mob[0].b.y) - 1, fx_floor(s.mob[0].b.z));
    CHECK(!(s.mob[0].flags & MF_SHEARED) && (k == B_MYCELIUM || k == B_GRASS),
          "1.7.6: its moss grows back as it grazes, and the ground stays");
    memset(s.drop, 0, sizeof(s.drop));
    s.mob[0].health = 5; s.mob[0].hurt = 0;
    mob_hurt_env(&s, &s.mob[0], 5);
    for (i = 0; i < DROP_MAX; i++) if (s.drop[i].k.item == I_VENISON) venison += s.drop[i].k.count;
    CHECK(venison >= 1, "1.7.6: a Stag gives venison");
    /* spawns in terrain 10: Stags on the islands and no monsters there; coats; striped spiders; swamp slimes; no pigs on snow */
    {
        int b, kind, r;
        for (r = 0; r < 64; r++) {
            if (land_animal_test(LAND_SNOWY_SLOPES, MOB_PIG, (uint32_t)r) == MOB_PIG) pigs_snow++;
        }
        for (b = 0; b < LAND_ALL; b++) coats[wolf_coat_test(b)]++;
        kind = land_animal_test(LAND_JUNGLE, MOB_PIG, 0);
        CHECK(kind == MOB_CHICKEN, "1.7.6: chickens in the jungles");
    }
    CHECK(!pigs_snow, "1.7.6: no pigs on snowy slopes");
    CHECK(coats[1] && coats[2] && coats[3] && coats[4], "1.7.6: wolves wear pale, black, brown and sandy coats by their land");
}

/* 1.8.2: a campfire sets the spawn and keeps it when water puts it out; a closed, lit room is safe to sleep in; out in the
 * open, about one night in ten something wakes you, and its first hit costs half a heart and can't kill */
/* 1.8.3: the Vampire in the Creeper's place; monsters only in full darkness, never out of thin air in your own closed
 * room; desert and snow kinds and what their hits do; and the World settings rules */
static void test_night183(void)
{
    World *w = new_world(3, 4500);
    static Sim s, t;
    static Save sv;
    static Snap none;
    WorldMeta m;
    SimIn in;
    int x, y, z, i, k, r, born[2][MOB_KINDS], lit = 0, owned, nodoor, open, keep, full, ruled, spoiled = 0, walked[2], kept;
    uint32_t h0;
    memset(&in, 0, sizeof(in));
    world_reset(w, 9, NULL);
    world_set_center(w, 0, 0);
    fill(w);
    for (z = -40; z < 40; z++) for (x = -40; x < 40; x++) { world_set(w, x, 100, z, B_GRASS); for (y = 101; y < 110; y++) world_set(w, x, y, z, B_AIR); }
    fill(w);
    /* 1. a night on open grass, with and without monsters in the World settings */
    memset(born, 0, sizeof(born));
    for (r = 0; r < 2; r++) {
        sim_init(&s, 0);
        sim_set_difficulty(&s, DIFF_NORMAL);
        s.rules[RULE_MONSTERS] = (uint8_t)!r;
        s.creative = 1; s.time = 15000 + 3 * DAY_TICKS;
        s.who[0].pl.x = FXI(0) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
        sim_step(w, &s, &in);
        for (i = 0; i < 3000; i++) {
            uint8_t was[MOB_MAX];
            for (k = 0; k < MOB_MAX; k++) was[k] = s.mob[k].health;
            sim_step(w, &s, &in);
            for (k = 0; k < MOB_MAX; k++) if (!was[k] && s.mob[k].health && s.mob[k].kind < MOB_KINDS) born[r][s.mob[k].kind]++;
            if (i % 200 == 199) memset(s.mob, 0, sizeof(s.mob));
            s.time = 15000 + 3 * DAY_TICKS;
        }
    }
    printf("  1.8.3: a night's monsters: %d zombies, %d skeletons, %d spiders, %d Vampires, %d Creepers; with monsters off %d\n",
           born[0][MOB_ZOMBIE], born[0][MOB_SKELETON], born[0][MOB_SPIDER], born[0][MOB_VAMPIRE], born[0][MOB_CREEPER],
           born[1][MOB_ZOMBIE] + born[1][MOB_SKELETON] + born[1][MOB_SPIDER] + born[1][MOB_VAMPIRE] + born[1][MOB_CREEPER]);
    CHECK(born[0][MOB_VAMPIRE] > 0 && born[0][MOB_ZOMBIE] > 0 && !born[0][MOB_CREEPER], "1.8.3: the Vampire comes in the Creeper's place");
    CHECK(!(born[1][MOB_ZOMBIE] + born[1][MOB_SKELETON] + born[1][MOB_SPIDER] + born[1][MOB_VAMPIRE]), "1.8.3: World settings: no monsters at all");
    /* 2. a torch holds a Vampire back: it never steps into light of 8 or more */
    sim_init(&s, 0);
    s.time = 15000; s.who[0].health = 100; s.who[0].food = 100;
    s.who[0].pl.x = FXI(14) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    world_set(w, 6, 101, 0, B_TORCH);
    fill(w);
    put_mob(&s, 0, MOB_VAMPIRE, 100, FXI(-4) + 2048, FXI(101), FXI(0) + 2048);
    for (i = 0; i < 300; i++) {
        sim_step(w, &s, &in);
        s.time = 15000; s.who[0].health = 100;
        if (s.mob[0].health && (world_light(w, fx_floor(s.mob[0].b.x), fx_floor(s.mob[0].b.y), fx_floor(s.mob[0].b.z)) & 15) >= 8) lit++;
    }
    printf("  1.8.3: a Vampire 300 ticks beside a torch: %d ticks in its light, alive %d\n", lit, s.mob[0].health > 0);
    CHECK(!lit && s.mob[0].health, "1.8.3: a torch holds a Vampire back");
    world_set(w, 6, 101, 0, B_AIR);
    fill(w);
    /* 3. your own closed room: walls, a roof and a door; or a bed or a campfire */
    for (z = 20; z <= 24; z++) for (x = 20; x <= 24; x++) for (y = 101; y <= 104; y++)
        world_set(w, x, y, z, (x == 20 || x == 24 || z == 20 || z == 24 || y == 104) ? B_STONE : B_AIR);
    nodoor = !home_room_owned(w, 22, 101, 22) && home_room_closed(w, 22, 101, 22);
    world_set(w, 22, 101, 24, (bid_t)state_with(B_DOOR, "facing=south,half=lower,open=false"));
    world_set(w, 22, 102, 24, (bid_t)state_with(B_DOOR, "facing=south,half=upper,open=false"));
    owned = home_room_owned(w, 22, 101, 22);
    world_set(w, 22, 101, 24, B_AIR); world_set(w, 22, 102, 24, B_AIR);
    open = !home_room_owned(w, 22, 101, 22);
    world_set(w, 21, 101, 21, B_CAMPFIRE);
    owned = owned && !home_room_owned(w, 22, 101, 22);   /* open to the field again: nobody's room, campfire or not */
    world_set(w, 22, 101, 24, B_STONE); world_set(w, 22, 102, 24, B_STONE);
    owned = owned && home_room_owned(w, 22, 101, 22);    /* closed, with a campfire */
    printf("  1.8.3: rooms: walls only %d, with a door %d, open %d\n", nodoor, owned, open);
    CHECK(nodoor && owned && open, "1.8.3: a closed room with a door, a bed or a campfire is someone's");
    /* 4. a desert zombie's hit leaves you hungry; a snow skeleton's arrow slows you */
    sim_init(&s, 0);
    sim_set_difficulty(&s, DIFF_NORMAL);
    s.rules[RULE_MONSTERS] = 0;
    s.time = 15000; s.who[0].health = 100; s.who[0].food = 100;
    s.who[0].pl.x = FXI(0) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    put_mob(&s, 0, MOB_ZOMBIE, 100, FXI(1) + 2048, FXI(101), FXI(0) + 2048);
    s.mob[0].extra = (uint8_t)(MK_DESERT << 4);
    for (i = 0; i < 200 && s.who[0].health == 100; i++) { sim_step(w, &s, &in); s.time = 15000; }
    k = s.who[0].health < 100 && s.who[0].fx_hunger > 0;
    for (r = 0; r < 2; r++) {
        sim_init(&t, 0);
        t.rules[RULE_MONSTERS] = 0;
        t.time = 1000; t.who[0].health = 100; t.who[0].food = 100;
        t.who[0].pl.x = FXI(-30) + 2048; t.who[0].pl.y = FXI(101); t.who[0].pl.z = FXI(-30) + 2048; t.who[0].pl.yaw = 0;
        sim_step(w, &t, &in);
        t.who[0].fx_slow = r ? 200 : 0;
        in.fwd = 1;
        for (i = 0; i < 40; i++) sim_step(w, &t, &in);
        in.fwd = 0;
        walked[r] = abs(t.who[0].pl.z - (FXI(-30) + 2048)) + abs(t.who[0].pl.x - (FXI(-30) + 2048));
    }
    printf("  1.8.3: a desert zombie's hit: hungry %d; walked in 2 s %d, slowed %d (1/4096 blocks)\n", k, walked[0], walked[1]);
    CHECK(k, "1.8.3: a desert zombie's hit makes you hungry");
    CHECK(walked[0] > FXI(4) && walked[1] * 10 > walked[0] * 5 && walked[1] * 10 < walked[0] * 7, "1.8.3: a snow skeleton's arrow slows you to about 0.6");
    for (i = 0; i < 60; i++) {
        s.who[0].food = 50; s.who[0].fx_hunger = 0;
        s.who[0].inv.sel = 0; s.who[0].inv.s[0].item = I_SPOILED_MEAT; s.who[0].inv.s[0].count = 1;
        in.op = OP_EAT; sim_step(w, &s, &in); in.op = 0;
        spoiled += s.who[0].fx_hunger > 0;
    }
    printf("  1.8.3: spoiled meat: hungry after %d of 60 bites\n", spoiled);
    CHECK(spoiled >= 10 && spoiled <= 32, "1.8.3: spoiled meat leaves you hungry one bite in three");
    /* 5. World settings: keep your things, no hunger, changed in play through the Sim */
    sim_init(&s, 0);
    s.time = 1000; s.who[0].health = 100; s.who[0].food = 100;
    s.who[0].pl.x = FXI(0) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    sim_step(w, &s, &in);
    h0 = sim_digest(&s);
    in.op = OP_RULE; in.a = RULE_KEEP; in.b = 1; sim_step(w, &s, &in);
    in.a = RULE_HUNGER; in.b = 0; sim_step(w, &s, &in);
    in.a = RULE_N; in.b = 1; sim_step(w, &s, &in);       /* no such rule: nothing */
    in.op = 0; in.a = in.b = 0;
    ruled = s.rules[RULE_KEEP] == 1 && s.rules[RULE_HUNGER] == 0 && sim_digest(&s) != h0;
    s.who[0].inv.s[3].item = B_DIRT; s.who[0].inv.s[3].count = 5;
    s.who[0].health = 0;
    step_n(w, &s, &in, 3);
    keep = s.who[0].health > 0 && s.who[0].inv.s[3].item == B_DIRT && s.who[0].inv.s[3].count == 5 && !drops_of(&s, B_DIRT);
    s.who[0].food = 15;
    step_n(w, &s, &in, 2);
    full = s.who[0].food == FOOD_MAX;
    printf("  1.8.3: World settings: changed in play %d, things kept on death %d, never hungry %d\n", ruled, keep, full);
    CHECK(ruled && keep && full, "1.8.3: World settings change in play and do what they say");
    /* 6. the World settings and the effects are saved */
    s.who[0].fx_slow = 77; s.who[0].fx_noheal = 33; s.who[0].fx_hunger = 11;
    memset(&m, 0, sizeof(m));
    m.seed = 9; strcpy(m.name, "Rules");
    mkdir(TS_DIR "_rules", 0777); snap_put(&none, TS_DIR "_rules");
    kept = save_create(&sv, TS_DIR "_rules", &m) && save_checkpoint(&sv, w, &s) && save_open(&sv, TS_DIR "_rules")
        && !memcmp(sv.sim.rules, s.rules, RULE_N) && sv.sim.who[0].fx_slow == 77 && sv.sim.who[0].fx_noheal == 33 && sv.sim.who[0].fx_hunger == 11;
    CHECK(kept, "1.8.3: World settings and effects come back from the save");
    free(w);
}

/* 1.8.4: graves (in lava, in the sky, a full pocket), the compass, bats at dusk, the Frost Construct, igloos, and nothing
 * appearing where you look */
static void test_night184(void)
{
    World *w = new_world(3, 4500);
    static Sim s;
    static Save sv;
    static Snap none;
    WorldMeta m;
    SimIn in;
    int x, y, z, i, k, n, ok, lava_ok, sky_ok, pocket_ok, kept_ok, hard_ok, slots_ok, full_ok, saved_ok, bats = 0, gone, built, threw, trail, melt;
    int seen = 0, near_open = 0, born = 0;
    int32_t tx, tz;
    memset(&in, 0, sizeof(in));
    world_reset(w, 11, NULL);
    world_set_center(w, 0, 0);
    fill(w);
    for (z = -40; z < 40; z++) for (x = -40; x < 40; x++) { world_set(w, x, 100, z, B_GRASS); for (y = 101; y < 112; y++) world_set(w, x, y, z, B_AIR); }
    fill(w);
    /* 1. a grave beside a lava pool, on dry ground */
    sim_init(&s, 0);
    s.time = 1000; s.who[0].health = 100; s.who[0].food = 100;
    for (z = -4; z <= 4; z++) for (x = -4; x <= 4; x++) world_set(w, x, 100, z, B_LAVA);
    fill(w);
    s.who[0].pl.x = FXI(0) + 2048; s.who[0].pl.y = FXI(100) + 2048; s.who[0].pl.z = FXI(0) + 2048;
    s.who[0].inv.s[0].item = B_DIRT; s.who[0].inv.s[0].count = 7; s.who[0].inv.s[30].item = I_IRON_PICK; s.who[0].inv.s[30].count = 1; s.who[0].inv.s[30].used = 40;
    s.who[0].armor[0].item = I_LEATHER_HELMET; s.who[0].armor[0].count = 1;
    s.who[0].health = 0;
    sim_step(w, &s, &in);
    lava_ok = s.who[0].has_grave && world_get(w, s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z) == B_GRAVE && !BLOCKS[world_get(w, s.who[0].grave_x, s.who[0].grave_y - 1, s.who[0].grave_z)].liquid
           && (abs(s.who[0].grave_x) == 5 || abs(s.who[0].grave_z) == 5) && !s.who[0].inv.s[0].count && !s.who[0].armor[0].count;
    /* its pieces go back to their own slots; it can't be dug or blown up */
    k = dig_out(w, &s, &in, s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z);
    sim_blast_block(w, &s, s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z);
    hard_ok = !k && world_get(w, s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z) == B_GRAVE;
    for (i = 0; i < INV_N; i++) memset(&s.who[0].inv.s[i], 0, sizeof(Slot));
    grave_use(w, &s, &s.who[0], s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z);
    slots_ok = s.who[0].inv.s[0].item == B_DIRT && s.who[0].inv.s[0].count == 7 && s.who[0].inv.s[30].item == I_IRON_PICK && s.who[0].inv.s[30].used == 40
            && s.who[0].armor[0].item == I_LEATHER_HELMET && !s.who[0].has_grave && world_get(w, s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z) == B_AIR;
    for (z = -4; z <= 4; z++) for (x = -4; x <= 4; x++) world_set(w, x, 100, z, B_GRASS);
    fill(w);
    /* 2. high in the sky, nothing within reach: where they last stood */
    s.who[0].pl.x = FXI(10) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(10) + 2048; s.who[0].health = 100;
    step_n(w, &s, &in, 3);
    s.who[0].pl.y = FXI(200); s.who[0].pl.on_ground = 0;
    s.who[0].inv.s[1].item = B_COBBLE; s.who[0].inv.s[1].count = 3;
    s.who[0].health = 0;
    sim_step(w, &s, &in);
    sky_ok = s.who[0].has_grave && s.who[0].grave_x == 10 && s.who[0].grave_y == 101 && s.who[0].grave_z == 10 && world_get(w, 10, 101, 10) == B_GRAVE;
    /* a full pocket: no room to take it all, so the rest stays */
    for (i = 0; i < INV_N; i++) { s.who[0].inv.s[i].item = B_SAND; s.who[0].inv.s[i].count = 64; s.who[0].inv.s[i].used = 0; }
    grave_use(w, &s, &s.who[0], 10, 101, 10);
    full_ok = s.who[0].say == SAY_GRAVE_FULL && world_get(w, 10, 101, 10) == B_GRAVE && s.who[0].has_grave;
    /* saved with the world */
    memset(&m, 0, sizeof(m));
    m.seed = 11; strcpy(m.name, "Grave");
    mkdir(TS_DIR "_grave", 0777); snap_put(&none, TS_DIR "_grave");
    saved_ok = save_create(&sv, TS_DIR "_grave", &m) && save_checkpoint(&sv, w, &s) && save_open(&sv, TS_DIR "_grave") && sv.sim.who[0].has_grave
            && sv.sim.who[0].grave_x == 10 && sv.sim.who[0].grave_y == 101;
    for (i = 0, n = 0; i < ENT_MAX; i++) n += (sv.sim.ent[i].kind == ENT_GRAVE || sv.sim.ent[i].kind == ENT_GRAVE2) && sv.sim.ent[i].x == 10;
    saved_ok = saved_ok && n == 2;
    for (i = 0; i < INV_N; i++) memset(&s.who[0].inv.s[i], 0, sizeof(Slot));
    grave_use(w, &s, &s.who[0], 10, 101, 10);
    /* 3. a pocket of water in solid stone: out to the nearest dry ground */
    for (z = 16; z <= 24; z++) for (x = 16; x <= 24; x++) for (y = 101; y <= 106; y++) world_set(w, x, y, z, B_STONE);
    world_set(w, 20, 102, 20, B_WATER); world_set(w, 20, 103, 20, B_WATER);
    fill(w);
    s.who[0].pl.x = FXI(20) + 2048; s.who[0].pl.y = FXI(102); s.who[0].pl.z = FXI(20) + 2048; s.who[0].stood_x = s.who[0].stood_y = s.who[0].stood_z = 0;
    s.who[0].inv.s[2].item = B_GLASS; s.who[0].inv.s[2].count = 2;
    s.who[0].health = 0;
    sim_step(w, &s, &in);
    pocket_ok = s.who[0].has_grave && world_get(w, s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z) == B_GRAVE && (s.who[0].grave_y == 107 || s.who[0].grave_x < 16 || s.who[0].grave_x > 24 || s.who[0].grave_z < 16 || s.who[0].grave_z > 24);
    for (i = 0; i < INV_N; i++) memset(&s.who[0].inv.s[i], 0, sizeof(Slot));
    grave_use(w, &s, &s.who[0], s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z);
    for (z = 16; z <= 24; z++) for (x = 16; x <= 24; x++) for (y = 101; y <= 106; y++) world_set(w, x, y, z, B_AIR);
    /* World settings: keep things on death, so no grave */
    s.rules[RULE_KEEP] = 1;
    s.who[0].pl.x = FXI(0) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    s.who[0].inv.s[3].item = B_DIRT; s.who[0].inv.s[3].count = 4;
    s.who[0].health = 0;
    sim_step(w, &s, &in);
    kept_ok = !s.who[0].has_grave && s.who[0].inv.s[3].count == 4;
    s.rules[RULE_KEEP] = 0;
    printf("  1.8.4 graves: by lava %d, in the sky %d, a water pocket %d, unbreakable %d, back to their slots %d, full pockets %d, saved %d, none with Keep %d\n",
           lava_ok, sky_ok, pocket_ok, hard_ok, slots_ok, full_ok, saved_ok, kept_ok);
    CHECK(lava_ok && sky_ok && pocket_ok && hard_ok && slots_ok && full_ok && saved_ok && kept_ok, "1.8.4: graves");
    /* 4. the compass: the start, then your bed or campfire; in the Ashlands the nearest portal you know */
    ok = sim_compass(&s, &s.who[0], &tx, &tz) && tx == s.spawn_x && tz == s.spawn_z;
    s.who[0].has_bed = 1; s.who[0].bed_x = 30; s.who[0].bed_z = -12;
    ok = ok && sim_compass(&s, &s.who[0], &tx, &tz) && tx == 30 && tz == -12;
    s.who[0].pl.x = FXI(NETHER_X0 + 100);
    s.port_links = 0;
    ok = ok && !sim_compass(&s, &s.who[0], &tx, &tz);
    s.port_links = 2;
    s.port_link[0][0] = 5; s.port_link[0][3] = NETHER_X0 + 900; s.port_link[0][5] = 0;
    s.port_link[1][0] = NETHER_X0 + 120; s.port_link[1][2] = 7; s.port_link[1][3] = 5;
    ok = ok && sim_compass(&s, &s.who[0], &tx, &tz) && tx == NETHER_X0 + 120 && tz == 7;
    s.who[0].has_bed = 0; s.port_links = 0;
    CHECK(ok, "1.8.4: the compass points to your bed or campfire, else the start; in the Ashlands to a portal");
    /* 5. bats come out of a cave mouth at dusk, and go back in by day */
    sim_init(&s, 0);
    s.creative = 1; s.who[0].health = 100;
    for (z = -16; z <= -4; z++) for (x = -16; x <= -4; x++) for (y = 94; y <= 96; y++) world_set(w, x, y, z, B_AIR);
    for (y = 97; y <= 100; y++) world_set(w, -10, y, -10, B_AIR);   /* its mouth */
    fill(w);
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048; s.who[0].pl.yaw = 0; in.yaw = 0;
    for (i = 0; i < 2400; i++) {
        uint8_t was[MOB_MAX];
        for (k = 0; k < MOB_MAX; k++) was[k] = s.mob[k].health;
        s.time = 12200 + (uint32_t)(i % 2000);
        sim_step(w, &s, &in);
        for (k = 0; k < MOB_MAX; k++) bats += !was[k] && s.mob[k].health && s.mob[k].kind == MOB_BAT;
    }
    put_mob(&s, 0, MOB_BAT, 30, FXI(0) + 2048, FXI(104), FXI(0) + 2048);
    s.time = 1000;
    step_n(w, &s, &in, 3);
    gone = !s.mob[0].health || s.mob[0].kind != MOB_BAT;
    printf("  1.8.4: bats out of the cave at dusk %d; one in the open by day goes %d\n", bats, gone);
    CHECK(bats > 0 && gone, "1.8.4: bats come out at dusk and go by day");
    memset(s.mob, 0, sizeof(s.mob));
    /* 6. the Frost Construct: built, throws at a monster, leaves snow; melts in hot land */
    sim_init(&s, 0);
    s.creative = 1; s.time = 1000; s.who[0].health = 100; s.rules[RULE_MONSTERS] = 0;
    s.who[0].pl.x = FXI(0) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(-6) + 2048;
    world_set(w, 0, 101, 0, B_SNOW); world_set(w, 0, 102, 0, B_SNOW); world_set(w, 0, 103, 0, B_PUMPKIN);
    built = mob_frost_build(w, &s, &s.who[0], 0, 103, 0) && world_get(w, 0, 101, 0) == B_AIR && world_get(w, 0, 103, 0) == B_AIR;
    for (i = 0, k = -1; i < MOB_MAX; i++) if (s.mob[i].health && s.mob[i].kind == MOB_FROST) k = i;
    built = built && k >= 0;
    put_mob(&s, 5, MOB_ZOMBIE, 100, FXI(6) + 2048, FXI(101), FXI(0) + 2048);
    for (i = 0, threw = 0; i < 60 && !threw; i++) {
        int a;
        sim_step(w, &s, &in);
        s.time = 1000;
        for (a = 0; a < ARROW_MAX; a++) threw |= s.arrow[a].age && s.arrow[a].from == ARROW_SNOWBALL && s.arrow[a].pad == ARROW_FROST;
    }
    memset(&s.mob[5], 0, sizeof(Mob));
    for (i = 0; i < 600; i++) { sim_step(w, &s, &in); s.time = 1000; }
    for (z = -12, trail = 0; z <= 12; z++) for (x = -12; x <= 12; x++) trail += world_get(w, x, 101, z) == B_SNOW_LAYER;
    melt = 0;
    {                                                   /* a desert near: the same construct there wastes away */
        int32_t dx = 0, dz = 0, found = 0;
        for (z = -60; z <= 60 && !found; z++) for (x = -60; x <= 60 && !found; x++) {
            int b = gen_biome_at(11, GEN_VERSION, x * 64, z * 64);
            if (land_of(b)->base == BIOME_DESERT && gen_surface(11, GEN_VERSION, x * 64, z * 64) < 90   /* well inside one, on low land */
                && land_of(gen_biome_at(11, GEN_VERSION, x * 64 + 24, z * 64 + 24))->base == BIOME_DESERT
                && land_of(gen_biome_at(11, GEN_VERSION, x * 64 - 24, z * 64 - 24))->base == BIOME_DESERT) { dx = x * 64; dz = z * 64; found = 1; }
        }
        if (found) {
            World *w2 = new_world(2, 3000);
            Sim d;
            world_reset(w2, 11, NULL);
            w2->gen = GEN_VERSION;
            world_set_center(w2, floor_shift(dx, 4), floor_shift(dz, 4));
            fill(w2);
            for (z = -6; z < 6; z++) for (x = -6; x < 6; x++) { world_set(w2, dx + x, 100, dz + z, B_SAND); for (y = 101; y < 106; y++) world_set(w2, dx + x, y, dz + z, B_AIR); }
            fill(w2);
            sim_init(&d, 0);
            d.creative = 1; d.time = 1000; d.rules[RULE_MONSTERS] = 0;
            d.who[0].pl.x = FXI(dx) + 2048; d.who[0].pl.y = FXI(101); d.who[0].pl.z = FXI(dz - 4) + 2048;
            put_mob(&d, 0, MOB_FROST, 40, FXI(dx) + 2048, FXI(101), FXI(dz) + 2048);
            for (i = 0; i < 400 && d.mob[0].health; i++) { sim_step(w2, &d, &in); d.time = 1000; }
            melt = !d.mob[0].health || d.mob[0].kind != MOB_FROST;
            free(w2);
        } else melt = -1;
    }
    printf("  1.8.4: a Frost Construct: built %d, threw at a zombie %d, snow left behind %d cells, melts in the desert %d\n", built, threw, trail, melt);
    CHECK(built && threw && trail > 0 && melt == 1, "1.8.4: the Frost Construct");
    /* 7. nothing appears where you look, or nearer than 24 in the open: a night turning round */
    sim_init(&s, 0);
    sim_set_difficulty(&s, DIFF_NORMAL);
    s.creative = 1;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048;
    for (i = 0; i < 8000; i++) {
        uint8_t was[MOB_MAX];
        in.yaw = (uint16_t)(i / 100 * 9000);
        s.time = 15000 + 3 * DAY_TICKS;
        for (k = 0; k < MOB_MAX; k++) was[k] = s.mob[k].health;
        sim_step(w, &s, &in);
        for (k = 0; k < MOB_MAX; k++) {
            const Mob *q = &s.mob[k];
            int64_t ddx, ddz, d2, dot;
            if (was[k] || !q->health || q->kind == MOB_BAT) continue;
            born++;
            ddx = fx_floor(q->b.x) - fx_floor(s.who[0].pl.x); ddz = fx_floor(q->b.z) - fx_floor(s.who[0].pl.z); d2 = ddx * ddx + ddz * ddz;
            dot = (int64_t)fx_sin(s.who[0].pl.yaw) * ddx + (int64_t)fx_cos(s.who[0].pl.yaw) * ddz;
            if (rules_monster(q->kind) && dot > 0 && dot * dot * 4 > (int64_t)FX_ONE * FX_ONE * d2 && d2 < 26 * 26) seen++;   /* 2.1: past the DSi's view it may be ahead */
            if (rules_monster(q->kind) && (world_light(w, fx_floor(q->b.x), fx_floor(q->b.y) + 2, fx_floor(q->b.z)) >> 4) == 15 && d2 < NIGHT_NEAR * NIGHT_NEAR) near_open++;
        }
        if (i % 200 == 199) memset(s.mob, 0, sizeof(s.mob));
    }
    in.yaw = 0;
    printf("  1.8.4: a night turning round: %d monsters came, %d where you looked, %d nearer than 20 in the open\n", born, seen, near_open);
    CHECK(born > 10 && !seen && !near_open, "1.8.4: nothing appears where you see it, or near you in the open");
    free(w);
    /* 8. igloos: terrain 11 only, half with a cellar whose chest has loot; other columns as terrain 10 */
    {
        static bid_t a[SEC_CELLS], b[SEC_CELLS];
        Igloo g, gc;
        int32_t cx, cz, fx = 0, fz = 0, ccx = 0, ccz = 0, have = 0, havec = 0, same = 1, shape = 0, cellar = 0, n10 = 0, sy;
        Slot loot[CHEST_N];
        for (cz = -200; cz <= 200 && !(have && havec); cz++) for (cx = -200; cx <= 200 && !(have && havec); cx++) {
            if (!gen_igloo(7, 11, cx, cz, &g)) continue;
            n10 += gen_igloo(7, 10, cx, cz, &gc);
            if (!g.cellar && !have) { fx = cx; fz = cz; have = 1; }
            if (g.cellar && !havec) { ccx = cx; ccz = cz; havec = 1; }
        }
        if (have) {
            gen_igloo(7, 11, fx, fz, &g);
            for (sy = 0; sy < WORLD_SECS_Y; sy++) {
                gen_section(7, 11, fx, sy, fz, a);
                if (g.y + 3 >= sy * 16 && g.y + 3 < sy * 16 + 16) shape += a[CIDX(8, g.y + 3 - sy * 16, 8)] == B_SNOW;
                if (g.y >= sy * 16 && g.y < sy * 16 + 16)       /* inside, and the doorway to the south */
                    shape += a[CIDX(8, g.y - sy * 16, 8)] == B_AIR && a[CIDX(8, g.y - sy * 16, 11)] == B_AIR && a[CIDX(5, g.y - sy * 16, 8)] == B_SNOW
                          && state_base(a[CIDX(9, g.y - sy * 16, 8)]) == B_BED && state_base(a[CIDX(10, g.y - sy * 16, 8)]) == B_BED;   /* 1.8.5: and a bed */
            }
        }
        if (havec) {
            gen_igloo(7, 11, ccx, ccz, &gc);
            for (sy = 0; sy < WORLD_SECS_Y; sy++) {
                int ly = gc.y - 9 - sy * 16;
                if (ly < 0 || ly >= 16) continue;
                gen_section(7, 11, ccx, sy, ccz, a);
                cellar = state_base(a[CIDX(10, ly, 4)]) == B_CHEST && a[CIDX(6, ly, 4)] == B_SPAWNER;
            }
            memset(loot, 0, sizeof(loot));
            sim_dungeon_loot(7, gc.x + 2, gc.y - 9, gc.z - 4, loot);
            for (i = 0, k = 0; i < CHEST_N; i++) k += loot[i].count;
            cellar = cellar && gen_igloo_chest(7, 11, gc.x + 2, gc.y - 9, gc.z - 4) && k > 0;
        }
        for (cz = 3; cz < 6; cz++) for (cx = 3; cx < 6; cx++) {   /* a column with no igloo is terrain 10's, cell for cell */
            if (gen_igloo(7, 11, cx, cz, &g)) continue;
            for (sy = 3; sy < 7; sy++) { gen_section(7, 10, cx, sy, cz, a); gen_section(7, 11, cx, sy, cz, b); same &= !memcmp(a, b, sizeof(a)); }
        }
        printf("  1.8.4 igloos: found %d, with a cellar %d; dome and room %d of 2, cellar chest and cage with loot %d; in terrain 10 %d; the rest as terrain 10 %d\n",
               have, havec, shape, cellar, n10, same);
        CHECK(have && havec && shape == 2 && cellar && !n10 && same, "1.8.4: igloos in terrain 11's snowy land, half with a cellar");
    }
}

/* 1.8.4: the game goes on from a save exactly as it would have without one: a checkpoint read back, with the land as it
 * is in memory (as Studio-X's tape does), plays on as the game's own */
static World *goon_land(void)
{
    World *w = new_world(3, 4500);
    int x, y, z;
    world_reset(w, 13, NULL);
    w->gen = GEN_VERSION;
    world_set_center(w, 0, 0);
    fill(w);
    (void)x; (void)y; (void)z;
    return w;
}
static void goon_in(SimIn *in, int t)
{
    memset(in, 0, sizeof(*in));
    in->yaw = (uint16_t)(t * 131); in->pitch = (int16_t)((t / 200) % 2 ? 9000 : -3000);
    in->fwd = (t / 40) % 3 != 0; in->jump = t % 90 == 0;
    if ((t / 60) % 4 == 1) in->held = in->press = SIM_BREAK;
    if (t % 150 == 7) in->press = SIM_PLACE;
}
/* 1.9: chests, furnaces and signs far away wait in the world's own list and come back as they were; a furnace that
 * waited gives exactly what one burning near you gives; 5,000 of them in one world save and load */
/* 1.9: leaf litter and wildflowers show the ground between their leaves, so the ground's top is drawn under them
 * (from 1.7.4 to 1.8 it was left out and the block looked see-through); wire and rails cover theirs, so it isn't */
static void test_cover19(void)
{
    static const bid_t ON[] = { B_GRASS, B_DIRT, B_STONE, B_SAND };
    World *w = new_world(2, 600);
    int k, lean, flat;
    world_reset(w, 7, NULL);
    fill(w);
    for (lean = 0; lean < 2; lean++) for (k = 0; k < 4; k++) for (flat = 0; flat < 4; flat++) {
        static const char *const COVER[4] = { "leaf_litter[amount=1]", "wildflowers[amount=4]", "rail[shape=north_south]", "redstone_wire[power=0]" };
        int32_t x = 3 + 2 * k, z = 4 + 2 * flat, y = gen_height(w->seed, x, z) + 6;
        int cover = state_from_name(COVER[flat]), i, ground = 0, top = 0;
        Column *c;
        MeshChunk *m;
        w->lean_mesh = (uint8_t)lean;
        CHECK(cover > 0, "the covers are blocks");
        world_set(w, x, y, z, ON[k]);
        world_set(w, x, y + 1, z, (bid_t)cover);
        while (world_mesh_near(w, 100)) { }
        c = world_column(w, floor_shift(x, 4), floor_shift(z, 4));
        for (m = c->sec[y >> 4]->mesh; m; m = m->next) for (i = 0; i < m->n; i++) {
            const Quad *q = &m->q[i];
            uint8_t pos[4][3], uv[4][2];
            int j, in = 1;
            if (QUAD_FACE(q) != 2) continue;
            quad_corners(q, pos, uv);
            for (j = 0; j < 4; j++) if (pos[j][1] != ((y & 15) + 1) * 4) in = 0;
            if (!in) continue;
            if (QUAD_TEX(q) == BLOCKS[ON[k]].tex[2]) ground++;
            if (QUAD_TEX(q) == BLOCKS[cover].tex[2]) top += quad_cover(q) == (flat < 2);
        }
        if (((y + 1) >> 4) != (y >> 4)) { world_set(w, x, y + 1, z, B_AIR); world_set(w, x, y, z, B_AIR); continue; }
        CHECK(flat < 2 ? ground >= 1 : ground == 0, "the ground's top shows under leaf litter and wildflowers, not under wire and rails");
        CHECK(top == 1 || flat == 3, "the cover is drawn once, lifted only when the ground shows under it");   /* wire draws as its joins */
        world_set(w, x, y + 1, z, B_AIR);
        world_set(w, x, y, z, B_AIR);
    }
    w->lean_mesh = 0;
    free(w);
    printf("ground under leaf litter ok\n");
}

/* 1.9: a section made a step at a time, with other land made and looked up between the steps (as the DSi does over
 * several frames), has the same blocks as one made in one go */
static void test_steps19(void)
{
    static bid_t a[SEC_CELLS], b[SEC_CELLS], other[SEC_CELLS];
    static const int GENS[3] = { 6, 9, GEN_VERSION };
    int g, cx, sy, bad = 0, n = 0, steps = 0;
    for (g = 0; g < 3; g++) for (cx = -3; cx < 40; cx += 7) for (sy = -6; sy < 18; sy += 3) {
        GenStep st;
        int la = gen_section(4242, GENS[g], cx, sy, cx * 2 - 5, a), k = 0;
        st.step = 0; st.lamps = 0;
        while (gen_section_step(4242, GENS[g], cx, sy, cx * 2 - 5, b, &st)) {
            gen_section(4242, GENS[g], cx + 50 + k, sy - 1, -cx, other);   /* other land, pushing columns out of the cache */
            gen_section(4242, GENS[g], cx - 60 - k, sy + 2, cx, other);
            (void)gen_biome_at(4242, GENS[g], cx * 16 + 999, k * 77);
            k++;
        }
        steps += k + 1;
        n++;
        if (memcmp(a, b, sizeof(a)) || la != st.lamps) bad++;
    }
    CHECK(!bad, "a section made in steps is the same as one made in one go");
    CHECK(steps > n * 3, "terrain 6 and on is made in several steps");
    printf("sections in steps ok (%d sections, %d steps)\n", n, steps);
}

/* 1.9: quad_corners' quick way for whole-block faces gives the corners of the general way (as it was to 1.8), and
 * view_holds never says a ball is all in view when a point of it is out */
static void test_corners19(void)
{
    static const uint8_t AX[6][3] = { {0,2,1}, {0,2,1}, {1,0,2}, {1,0,2}, {2,0,1}, {2,0,1} };
    static const int8_t SG[6] = { 1, -1, 1, -1, 1, -1 };
    static const uint8_t FL[6] = { 1, 0, 1, 0, 0, 1 };
    int f, w, h, x, bad = 0, n = 0, holds = 0, wrong = 0;
    for (f = 0; f < 6; f++) for (w = 1; w <= 16; w += 3) for (h = 1; h <= 16; h += 5) for (x = 0; x < 16; x += 7) {
        Quad q;
        uint8_t pos[4][3], uv[4][2];
        int base[3], i;
        memset(&q, 0, sizeof(q));
        q.x = (uint8_t)x; q.y = (uint8_t)(15 - x); q.z = (uint8_t)(x / 2); q.w = (uint8_t)w; q.h = (uint8_t)h; q.face = (uint8_t)f;
        quad_tex_set(&q, 300);
        quad_corners(&q, pos, uv);
        base[0] = q.x * 4; base[1] = q.y * 4; base[2] = q.z * 4;
        if (SG[f] > 0) base[AX[f][0]] += 4;
        for (i = 0; i < 4; i++) {
            int k = FL[f] ? (4 - i) & 3 : i, u = (k == 1 || k == 2) ? w * 4 : 0, v = k >= 2 ? h * 4 : 0, p[3];
            p[0] = base[0]; p[1] = base[1]; p[2] = base[2];
            p[AX[f][1]] += u; p[AX[f][2]] += v;
            if (pos[i][0] != (uint8_t)p[0] || pos[i][1] != (uint8_t)p[1] || pos[i][2] != (uint8_t)p[2] || uv[i][0] != u
                || uv[i][1] != ((f == 2 || f == 3) ? v : h * 4 - v)) bad++;
        }
        n++;
    }
    CHECK(!bad, "quad_corners' quick way gives the same corners");
    for (f = 0; f < 4000; f++) {
        Frustum v;
        fx32 cx = (fx32)((unsigned)f * 7919u % 120u) * FX_ONE - FXI(60), cy = (fx32)((unsigned)f * 104729u % 60u) * FX_ONE - FXI(30), cz = (fx32)((unsigned)f * 1299709u % 120u) * FX_ONE - FXI(60);
        view_set(&v, (uint16_t)(f * 977), (int16_t)((f * 31) % 8000 - 4000), 3824, 2868);
        if (view_holds(&v, cx, cy, cz, FXI(14))) {
            int k;
            holds++;
            for (k = 0; k < 26; k++) {
                fx32 dx = (k % 3 - 1) * FXI(8), dy = (k / 3 % 3 - 1) * FXI(8), dz = (k / 9 - 1) * FXI(8);   /* inside the ball of 14 */
                if (!view_in(&v, cx + dx, cy + dy, cz + dz, 0)) wrong++;
            }
        }
    }
    CHECK(holds > 50 && !wrong, "a ball all in view has every point of it in view");
    printf("quick corners and whole sections in view ok (%d quads, %d balls)\n", n, holds);
}

static void test_ents19(void)
{
    World *wa = goon_land(), *wb = goon_land();
    static Sim a, b;
    static Save sv;
    static Snap none;
    static uint8_t want[5000 * PARK_ENT_BYTES];
    WorldMeta m;
    SimIn in;
    int t, k, i, parked, fa = -1, fb = -1, ca = -1, cb = -1, furn_same, chest_same, n5000;
    int32_t y = gen_surface(13, GEN_VERSION, 0, 0) + 1;
    memset(&in, 0, sizeof(in));
    sim_init(&a, 1);
    a.time = 1000;
    a.who[0].pl.x = FXI(0) + 2048; a.who[0].pl.y = FXI(y); a.who[0].pl.z = FXI(0) + 2048;
    a.ent[0].kind = ENT_FURNACE; a.ent[0].x = 3; a.ent[0].y = (int16_t)y; a.ent[0].z = 3;
    a.ent[0].s[FURN_IN].item = B_IRON_ORE; a.ent[0].s[FURN_IN].count = 20;
    a.ent[0].s[FURN_FUEL].item = I_COAL; a.ent[0].s[FURN_FUEL].count = 2;
    a.ent[1].kind = ENT_CHEST; a.ent[1].x = 5; a.ent[1].y = (int16_t)y; a.ent[1].z = 5;
    a.ent[1].s[4].item = I_APPLE; a.ent[1].s[4].count = 7;
    b = a;
    b.ent[0].x += 400; b.ent[1].x += 400;               /* the same two, far off */
    for (t = 0; t < 3500; t++) { sim_step(wa, &a, &in); sim_step(wb, &b, &in); }
    parked = wb->park.ent_n == 2 && !b.ent[0].kind && !b.ent[1].kind && wa->park.ent_n == 0 && a.ent[0].kind == ENT_FURNACE;
    for (k = 0; k < (int)wb->park.ent_n; k++) {          /* and now the player is near them */
        uint8_t *r = wb->park.ent + (size_t)k * PARK_ENT_BYTES;
        ow_w32(r, (uint32_t)((int32_t)ow_r32(r) - 400));
    }
    for (t = 0; t < 30; t++) { sim_step(wa, &a, &in); sim_step(wb, &b, &in); }
    for (i = 0; i < ENT_MAX; i++) {
        if (a.ent[i].kind == ENT_FURNACE) fa = i;
        if (b.ent[i].kind == ENT_FURNACE) fb = i;
        if (a.ent[i].kind == ENT_CHEST) ca = i;
        if (b.ent[i].kind == ENT_CHEST) cb = i;
    }
    furn_same = fa >= 0 && fb >= 0 && !memcmp(&a.ent[fa], &b.ent[fb], sizeof(BlockEnt)) && a.ent[fa].s[FURN_OUT].count == 16;
    chest_same = ca >= 0 && cb >= 0 && !memcmp(&a.ent[ca], &b.ent[cb], sizeof(BlockEnt)) && wb->park.ent_n == 0;
    printf("  1.9 far block entities: waited %d, furnace the same %d (%d made), chest the same %d\n", parked, furn_same,
           fa >= 0 ? a.ent[fa].s[FURN_OUT].count : -1, chest_same);
    CHECK(parked && furn_same && chest_same, "1.9: far chests and furnaces wait and come back as they would have been");
    memset(&m, 0, sizeof(m));                           /* 5,000 waiting chests, saved and read back */
    m.seed = 13; strcpy(m.name, "Chests");
    mkdir(TS_DIR "_ents", 0777); snap_put(&none, TS_DIR "_ents");
    CHECK(save_create(&sv, TS_DIR "_ents", &m), "1.9: a world for 5,000 chests");
    park_clear(&sv.park);
    for (i = 0; i < 5000; i++) {
        uint8_t *r = want + (size_t)i * PARK_ENT_BYTES;
        memset(r, 0, PARK_ENT_BYTES);
        ow_w32(r, (uint32_t)(1000 + i * 3)); ow_w32(r + 4, (uint32_t)(-2000 - i)); r[8] = 70; r[9] = ENT_CHEST;
        ow_w16(r + 16, I_APPLE); r[18] = (uint8_t)(i % 64 + 1);
        ow_w32(r + PARK_ENT_BYTES - 4, (uint32_t)i);
        park_add_ent(&sv.park, r);
    }
    CHECK(save_checkpoint(&sv, wb, &b) && save_open(&sv, TS_DIR "_ents"), "1.9: saved and read back");
    n5000 = sv.park.ent_n == 5000 && !memcmp(sv.park.ent, want, sizeof(want));
    printf("  1.9 5,000 chests far away: saved and read back %d\n", n5000);
    CHECK(n5000, "1.9: 5,000 chests waiting far away save and load");
    park_free(&sv.park);
    free(wa); free(wb);
}

static void test_goon184(void)
{
    World *wa = goon_land(), *wb = goon_land();
    static Sim a, b;
    static Save sv;
    static Snap none;
    WorldMeta m;
    SimIn in;
    int t, first = -1, na = 0, nb = 0, k;
    sim_init(&a, 0);
    sim_set_difficulty(&a, DIFF_NORMAL);
    a.time = 13000; a.who[0].health = 100; a.who[0].food = 100;
    a.who[0].pl.x = FXI(0) + 2048; a.who[0].pl.y = FXI(gen_surface(13, GEN_VERSION, 0, 0) + 1); a.who[0].pl.z = FXI(0) + 2048;
    a.who[0].inv.s[0].item = B_DIRT; a.who[0].inv.s[0].count = 64; a.who[0].inv.s[1].item = I_IRON_PICK; a.who[0].inv.s[1].count = 1;
    b = a;
    for (t = 0; t < 600; t++) { goon_in(&in, t); sim_step(wa, &a, &in); sim_step(wb, &b, &in); }
    for (k = 0, na = 0; k < MOB_MAX; k++) if (a.mob[k].health && ++na == 2) break;   /* a gap among the creatures' slots, as one gone leaves */
    if (k < MOB_MAX) { memset(&a.mob[k], 0, sizeof(Mob)); memset(&b.mob[k], 0, sizeof(Mob)); }
    na = 0;
    memset(&m, 0, sizeof(m));
    m.seed = 13; strcpy(m.name, "Go on");
    mkdir(TS_DIR "_goon", 0777); snap_put(&none, TS_DIR "_goon");
    CHECK(save_create(&sv, TS_DIR "_goon", &m) && save_checkpoint(&sv, wb, &b) && save_open(&sv, TS_DIR "_goon"), "1.8.4: saved and read back");
    {                                                   /* each creature comes back in its own slot */
        int same = 1;
        for (k = 0; k < MOB_MAX; k++) same &= (a.mob[k].health != 0) == (sv.sim.mob[k].health != 0) && (!a.mob[k].health || a.mob[k].b.x == sv.sim.mob[k].b.x);
        CHECK(same, "1.8.4: a save keeps each creature in its own slot, so new ones take the same free slots after it");
    }
    b = sv.sim;                                         /* what Studio-X's tape keeps for itself: */
    b.ticks = a.ticks; b.who[0].pl.vx = a.who[0].pl.vx; b.who[0].pl.vy = a.who[0].pl.vy; b.who[0].pl.vz = a.who[0].pl.vz; b.who[0].pl.on_ground = a.who[0].pl.on_ground; b.who[0].pl.flying = a.who[0].pl.flying;
    b.who[0].pl.in_water = a.who[0].pl.in_water; b.who[0].break_wait = a.who[0].break_wait; b.who[0].place_wait = a.who[0].place_wait; b.who[0].sprinting = a.who[0].sprinting;
    for (t = 600; t < 3600 && first < 0; t++) {
        goon_in(&in, t);
        if (t % 600 == 0 && t > 600) {                  /* and again every half minute */
            CHECK(save_checkpoint(&sv, wb, &b) && save_open(&sv, TS_DIR "_goon"), "1.8.4: saved again");
            {
                Sim c = sv.sim;
                c.ticks = b.ticks; c.who[0].pl.vx = b.who[0].pl.vx; c.who[0].pl.vy = b.who[0].pl.vy; c.who[0].pl.vz = b.who[0].pl.vz; c.who[0].pl.on_ground = b.who[0].pl.on_ground; c.who[0].pl.flying = b.who[0].pl.flying;
                c.who[0].pl.in_water = b.who[0].pl.in_water; c.who[0].break_wait = b.who[0].break_wait; c.who[0].place_wait = b.who[0].place_wait; c.who[0].sprinting = b.who[0].sprinting;
                b = c;
            }
        }
        sim_step(wa, &a, &in); sim_step(wb, &b, &in);
        if (a.who[0].pl.x != b.who[0].pl.x || a.who[0].pl.y != b.who[0].pl.y || a.who[0].pl.z != b.who[0].pl.z || a.who[0].health != b.who[0].health || a.who[0].food != b.who[0].food || a.who[0].tired != b.who[0].tired || a.rng != b.rng) first = t;
        {                                               /* and every creature, wherever its slot */
            int p, q, same = 1;
            for (p = 0; p < MOB_MAX; p++) if (a.mob[p].health) {
                static uint8_t ma[MOB_BYTES], mb[MOB_BYTES], xa[MOBX_BYTES], xb[MOBX_BYTES];
                int found = 0;
                mob_pack(&a.mob[p], ma); mobx_pack(&a.mob[p], xa);
                for (q = 0; q < MOB_MAX && !found; q++) if (b.mob[q].health) {
                    mob_pack(&b.mob[q], mb); mobx_pack(&b.mob[q], xb);
                    found = !memcmp(ma, mb, MOB_BYTES) && !memcmp(xa, xb, MOBX_BYTES) && a.mob_burn[p] == b.mob_burn[q] && a.mob_fall[p] == b.mob_fall[q];
                }
                if (!found) {
                    if (first < 0) printf("TMP tick %d mob %d kind %d differs\n", t, p, a.mob[p].kind);
                    same = 0;
                }
            }
            if (!same && first < 0) first = t;
        }
    }
    for (k = 0; k < MOB_MAX; k++) { na += a.mob[k].health != 0; nb += b.mob[k].health != 0; }
    if (first >= 0) printf("  1.8.4: from a save, the game first went another way at tick %d: rng %08X %08X, health %d %d, food %d %d, tired %d %d, creatures %d %d\n",
                           first, (unsigned)a.rng, (unsigned)b.rng, a.who[0].health, b.who[0].health, a.who[0].food, b.who[0].food, a.who[0].tired, b.who[0].tired, na, nb);
    CHECK(first < 0, "1.8.4: the game goes on from a save as it would have without one");
    free(wa); free(wb);
}

static void test_rest182(void)
{
    World *w = new_world(3, 4500);
    Sim s;
    SimIn in;
    int x, y, z, k, amb = 0, safe, set, out, back, soft;
    sim_init(&s, 0);
    memset(&in, 0, sizeof(in));
    world_reset(w, 5, NULL);
    world_set_center(w, 0, 0);
    fill(w);
    for (z = -12; z < 12; z++) for (x = -12; x < 12; x++) { world_set(w, x, 100, z, B_GRASS); for (y = 101; y < 110; y++) world_set(w, x, y, z, B_AIR); }
    fill(w);
    s.who[0].pl.x = FXI(0) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048; s.who[0].health = 100; s.who[0].food = 100; s.time = 1000;
    sim_step(w, &s, &in);
    world_set(w, 3, 101, 3, B_CAMPFIRE);
    home_campfire(w, &s, &s.who[0], 3, 101, 3, 0);
    set = s.who[0].has_bed && s.who[0].spawn_fire && s.who[0].bed_x == 3 && s.who[0].say == SAY_SPAWN_SET;
    world_set(w, 4, 101, 3, (bid_t)liquid_state(LIQ_WATER, 1));
    sim_set_block(w, &s, 4, 102, 3, B_WATER);          /* a spring above it runs down beside the fire */
    step_n(w, &s, &in, 40);
    out = world_get(w, 3, 101, 3) == B_CAMPFIRE_OUT && s.who[0].has_bed && s.who[0].spawn_fire;
    world_set(w, 4, 102, 3, B_AIR);
    for (y = 101; y < 103; y++) world_set(w, 4, y, 3, B_AIR);
    s.who[0].health = 0;
    step_n(w, &s, &in, 3);
    back = s.who[0].health && fx_floor(s.who[0].pl.x) >= 2 && fx_floor(s.who[0].pl.x) <= 4 && fx_floor(s.who[0].pl.z) >= 2 && fx_floor(s.who[0].pl.z) <= 4;
    printf("  1.8.2: campfire spawn %d, put out by water and still the spawn %d, back to life beside it %d\n", set, out, back);
    CHECK(set && out && back, "1.8.2: a campfire is the spawn, and stays it when water puts it out");
    /* a stone room, a torch, a door: safe */
    for (z = -8; z <= -4; z++) for (x = -8; x <= -4; x++) for (y = 101; y <= 104; y++)
        world_set(w, x, y, z, (x == -8 || x == -4 || z == -8 || z == -4 || y == 104) ? B_STONE : B_AIR);
    world_set(w, -6, 101, -4, (bid_t)state_with(B_DOOR, "facing=south,half=lower,open=false"));
    world_set(w, -6, 102, -4, (bid_t)state_with(B_DOOR, "facing=south,half=upper,open=false"));
    world_set(w, -7, 102, -7, B_TORCH);
    world_set(w, -6, 101, -7, (bid_t)state_with(B_BED, "facing=south,part=foot"));
    world_set(w, -6, 101, -6, (bid_t)state_with(B_BED, "facing=south,part=head"));
    fill(w);
    s.who[0].pl.x = FXI(-6) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(-5) + 2048; s.time = 15000;
    home_sleep(w, &s, &s.who[0], -6, 101, -7);
    home_sleep(w, &s, &s.who[0], -6, 101, -7);
    safe = s.who[0].sleeping && s.who[0].say == SAY_SLEEP_SAFE && !s.who[0].ambush && home_room_closed(w, -6, 102, -7);
    s.who[0].sleeping = 0;
    world_set(w, -6, 101, -4, B_AIR); world_set(w, -6, 102, -4, B_AIR);   /* the doorway open to the field: not closed */
    safe = safe && !home_room_closed(w, -6, 102, -7);
    /* out in the open: one in ten */
    world_set(w, 6, 101, -6, (bid_t)state_with(B_BED, "facing=south,part=foot"));
    world_set(w, 6, 101, -5, (bid_t)state_with(B_BED, "facing=south,part=head"));
    s.time = 15000;
    home_sleep(w, &s, &s.who[0], 6, 101, -6);
    for (k = 0; k < 400; k++) {
        s.time = 15000; s.who[0].sleeping = 0; s.who[0].ambush = 0;
        home_sleep(w, &s, &s.who[0], 6, 101, -6);
        amb += s.who[0].ambush;
    }
    s.who[0].sleeping = 0; s.who[0].ambush = 1; s.time = 15000; s.who[0].health = 5; s.who[0].food = 50;   /* too hungry to heal */
    home_sleep(w, &s, &s.who[0], 6, 101, -6);
    s.who[0].ambush = 1;
    memset(s.mob, 0, sizeof(s.mob));
    step_n(w, &s, &in, SLEEP_TICKS + 2);
    soft = s.who[0].soft_hit > 0 && s.who[0].health == 5;
    for (k = 0; k < MOB_MAX; k++) if (s.mob[k].health) s.mob[k].b.x = s.who[0].pl.x + 1024, s.mob[k].b.z = s.who[0].pl.z;
    for (k = 0; k < 200 && s.who[0].soft_hit; k++) sim_step(w, &s, &in);   /* until its first hit lands */
    soft = soft && s.who[0].health == 5;
    printf("  1.8.2: a closed lit room sleeps safe %d; out in the open %d of 400 nights woke to something; its hit can't kill %d\n", safe, amb, soft);
    CHECK(safe && amb > 20 && amb < 70 && soft, "1.8.2: safe inside, one night in ten outside, and the wake-up hit can't kill");
    free(w);
}

/* 1.8.2: a field of berry bushes left for a day grows as much as one watched for a day */
static void test_catchup182(void)
{
    World *w = new_world(8, 4500);
    Sim s;
    SimIn in;
    int run, x, z, y;
    long sum[2] = { 0, 0 };
    for (run = 0; run < 2; run++) {
        sim_init(&s, 0);
        memset(&in, 0, sizeof(in));
        world_reset(w, 77, NULL);
        world_set_center(w, 3, 0);
        fill(w);
        for (z = 0; z < 16; z++) for (x = 48; x < 64; x++) {
            world_set(w, x, 100, z, B_GRASS);
            for (y = 101; y < 116; y++) world_set(w, x, y, z, B_AIR);
            if (!((x + z) & 1)) world_set(w, x, 101, z, (bid_t)state_with(B_SWEET_BERRY_BUSH, "age=0"));
        }
        for (z = 0; z < 16; z++) for (x = 136; x < 152; x++) { world_set(w, x, 100, z, B_GRASS); for (y = 101; y < 116; y++) world_set(w, x, y, z, B_AIR); }
        fill(w);
        s.who[0].pl.x = FXI(56) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048; s.time = 0; s.who[0].health = 100; s.who[0].food = 100;
        sim_step(w, &s, &in);
        if (run == 0) { int k; for (k = 0; k < DAY_TICKS; k++) { s.who[0].pl.x = FXI(56) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.vy = 0; s.who[0].food = 100; sim_step(w, &s, &in); } }
        else {
            s.who[0].pl.x = FXI(144) + 2048; s.who[0].pl.z = FXI(8) + 2048;   /* away, nine columns east */
            sim_step(w, &s, &in);
            s.time += DAY_TICKS;
            s.who[0].pl.x = FXI(56) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.vy = 0;
            sim_step(w, &s, &in);
        }
        for (z = 0; z < 16; z++) for (x = 48; x < 64; x++) if (!((x + z) & 1)) {
            bid_t id = world_get(w, x, 101, z);
            if (state_base(id) == B_SWEET_BERRY_BUSH) sum[run] += BLOCKS[id].level;
        }
    }
    printf("  1.8.2: 128 berry bushes after a day: watched %ld stages, away %ld\n", sum[0], sum[1]);
    CHECK(sum[0] > 50 && sum[1] * 100 >= sum[0] * 90 && sum[1] * 100 <= sum[0] * 110, "1.8.2: a field left for a day grows as one watched");
    free(w);
}

/* 1.8.1: new land comes with herds: walking east across terrain 10, a herd now and then, none nearer than 24 blocks
 * when it comes, the same every time */
static void test_herds181(void)
{
    World *w = new_world(2, 4500);
    Sim s;
    SimIn in;
    int k, i, run, herds[2] = { 0, 0 }, animals[2] = { 0, 0 }, near = 0;
    uint32_t dig[2];
    for (run = 0; run < 2; run++) {
        sim_init(&s, 0);
        memset(&in, 0, sizeof(in));
        world_reset(w, 4242, NULL);
        world_set_height(w, TALL_Y0, TALL_HEIGHT);
        w->gen = 10;
        for (k = 0; k < 40; k++) {
            int32_t x = k * 16 + 8, z = 8;
            world_set_center(w, floor_shift(x, 4), floor_shift(z, 4));
            world_set_eye(w, gen_surface(4242, 10, x, z));
            fill(w);
            s.who[0].pl.x = FXI(x) + 2048; s.who[0].pl.z = FXI(z) + 2048; s.who[0].pl.y = FXI(gen_surface(4242, 10, x, z) + 1);
            s.who[0].pl.vx = s.who[0].pl.vy = s.who[0].pl.vz = 0; s.who[0].pl.yaw = 16384;   /* looking east, the way it walks */
            s.who[0].health = 100; s.who[0].food = 100; s.time = 1000;
            for (i = 0; i < 20; i++) {
                int before[MOB_MAX], m;
                for (m = 0; m < MOB_MAX; m++) before[m] = s.mob[m].health != 0;
                sim_step(w, &s, &in);
                for (m = 0; m < MOB_MAX; m++) if (!before[m] && s.mob[m].health) {
                    int64_t dx = fx_floor(s.mob[m].b.x) - fx_floor(s.who[0].pl.x), dz = fx_floor(s.mob[m].b.z) - fx_floor(s.who[0].pl.z);
                    animals[run]++;
                    if (dx * dx + dz * dz < 20 * 20) near++;
                }
            }
        }
        herds[run] = (int)w->park.herd_n;
        dig[run] = sim_digest(&s);
    }
    printf("  1.8.1: walking 640 blocks east, %d herds, %d animals came (%d nearer than 20), the same twice %d\n",
           herds[0], animals[0], near, dig[0] == dig[1] && herds[0] == herds[1] && animals[0] == animals[1]);
    CHECK(herds[0] >= 2 && animals[0] >= 4 && !near && dig[0] == dig[1], "1.8.1: new land has herds, found, never next to you, the same every time");
    free(w);
}

/* 1.7: the DSi's busiest view standing in each of terrain 10's lands, as plat/ds draws it, under its 1,386 faces */
static void test_lands_dsi17(void)
{
    World *w = new_world(2, 4500);                      /* Near: 24 blocks */
    int b, worst = 0, worst_b = 0, over = 0, done = 0, g, bamboo = 0, most_of[2] = { 0 };
    ds_cull = 1;
    for (g = 10; g <= 12; g += 2)                       /* 1.9.8: and terrain 12's */
    for (b = 0; b < LAND_ALL; b++) {
        int s, i, j, found = 0, yaw, most = 0;
        int32_t X = 0, Z = 0;
        int off = g == 12 && b == LAND_STONY_SHORE ? 6 : 16;   /* 1.9.8: a narrow strip under the cliffs */
        int wet = b == BIOME_OCEAN || b == BIOME_RIVER || b == LAND_FROZEN_RIVER;   /* 1.7.7: stand on the water's top */
        if (!made_by(g, b)) continue;
        for (s = 0; s < 4 && !found; s++) for (j = -30; j <= 30 && !found; j++) for (i = -30; i <= 30 && !found; i++) {
            int32_t x = i * 96, z = j * 96;
            if (gen_biome_at(1000 + (uint64_t)s * 7919, g, x, z) == b && gen_biome_at(1000 + (uint64_t)s * 7919, g, x + off, z + off) == b
                && gen_biome_at(1000 + (uint64_t)s * 7919, g, x - off, z - off) == b
                && (gen_surface(1000 + (uint64_t)s * 7919, g, x, z) < SEA_OF(g)) == wet) { X = x; Z = z; found = 1 + s; }
        }
        if (!found) { printf("  1.7: no %s found for the DSi check in terrain %d\n", LANDS[b].name, g); continue; }
        world_reset(w, 1000 + (uint64_t)(found - 1) * 7919, NULL);
        world_set_height(w, TALL_Y0, HEIGHT_OF(g));
        w->gen = (uint16_t)g; w->lean_mesh = 1;
        world_set_center(w, floor_shift(X, 4), floor_shift(Z, 4));
        world_set_eye(w, gen_surface(1000 + (uint64_t)(found - 1) * 7919, g, X, Z));
        fill(w);
        while (world_mesh_step(w, 64)) { }
        {
            int top = W_Y1(w) - 1;
            fx32 ey;
            while (top > W_Y0(w) && (wet ? world_get(w, X, top, Z) == B_AIR : !BLOCKS[world_get(w, X, top, Z)].solid)) top--;
            ey = FXI(top + 1) + 6554;
            for (yaw = 0; yaw < 65536; yaw += 8192) {
                int n = ds_view_quads(w, FXI(X) + 2048, ey, FXI(Z) + 2048, (uint16_t)yaw);
                if (n > most) most = n;
            }
        }
        done++;
        if (most > worst) { worst = most; worst_b = b; }
        if (b == LAND_BAMBOO_JUNGLE) bamboo = most;
        most_of[g > 10] += most;
        if (most >= 1386) { over++; printf("  1.7: %s's busiest DSi view is %d faces\n", LANDS[b].name, most); }
    }
    ds_cull = 0;
    w->lean_mesh = 0;
    printf("  1.7: the DSi's busiest Near view (24 blocks) in %d lands, terrain 10's and 12's: %d faces at most (%s; room for 1386); the bamboo jungle %d\n", done, worst, LANDS[worst_b].name, bamboo);
    printf("  1.9.8: the busiest view averages %d faces over terrain 10's lands, %d over terrain 12's\n", most_of[0] / 44, most_of[1] / 42);
    CHECK(done == 86 && !over, "1.7: every land's busiest DSi view fits");
    {                                                   /* 1.7.7: a stem of 12 bamboo is one face a side, not 12 */
        int y, q = 0, k;
        const MeshChunk *m;
        world_reset(w, 77, NULL);
        w->gen = 10;
        world_set_center(w, 0, 0);
        fill(w);
        for (y = 48; y < 96; y++) { int32_t xx, zz; for (xx = 0; xx < 16; xx++) for (zz = 0; zz < 16; zz++) world_set(w, xx, y, zz, B_AIR); }
        for (y = 64; y < 76; y++) world_set(w, 5, y, 5, B_BAMBOO);
        while (world_mesh_step(w, 64)) { }
        k = (64 - W_Y0(w)) / 16;
        for (m = world_column(w, 0, 0)->sec[k]->mesh; m; m = m->next) q += m->n;
        printf("  1.7.7: a stem of 12 bamboo (y 64 to 75) draws %d faces\n", q);
        CHECK(q > 0 && q <= 8, "1.7.7: a bamboo stem draws one face a side");
    }
    free(w);
}

/* 1.9.8: terrain 12's ores lie as the blueprint has them: within their depths, most at their best; ruby and tungsten in
 * shale alone; emeralds only under Mountain Peaks; copper near the grass; and what they give */
static void test_ores198(void)
{
    static const struct { bid_t id; int16_t lo, best, hi; } W[] = {
        { B_COAL_ORE, 0, 88, 190 }, { B_COPPER_ORE, -24, 48, 120 }, { B_LAPIS_ORE, -72, -16, 40 }, { B_RUBY_ORE, -92, -68, -24 },
        { B_TUNGSTEN_ORE, -92, -56, -32 }, { B_DIAMOND_ORE, -92, -72, -16 }, { B_EMERALD_ORE, 88, 164, 240 } };
    static bid_t o[SEC_CELLS];
    static int n[7][400];
    int cx, cz, sy, k, q, y, ok = 1, near = 0, chunks = 0, bad_em = 0;
    memset(n, 0, sizeof(n));
    for (cz = 0; cz < 14; cz++) for (cx = 0; cx < 14; cx++) {
        int32_t X = cx * 9, Z = cz * 9;
        int top = gen_surface(1000, 12, X * 16 + 8, Z * 16 + 8), cu = 0, peak = 0;
        for (k = 0; k < 256; k += 5) peak |= land_home(gen_biome_at(1000, 12, X * 16 + (k & 15), Z * 16 + (k >> 4))) == LAND_STONY_PEAKS;
        for (sy = -6; sy < 15; sy++) {
            gen_section(1000, 12, X, sy, Z, o);
            for (y = 0; y < 16; y++) for (k = 0; k < 256; k++) {
                bid_t b = o[CIDX(k & 15, y, k >> 4)];
                if (b < B_COUNT && ore_of_shale(b)) b = ore_of_shale(b);
                for (q = 0; q < 7; q++) if (W[q].id == b) { n[q][sy * 16 + y + 96]++; bad_em += q == 6 && !peak; cu += q == 1 && sy * 16 + y > top - 16; }
            }
        }
        chunks++; near += cu > 0;
    }
    for (q = 0; q < 7; q++) {
        int all = 0, out = 0, best = 0, off = 0;
        for (y = 0; y < 400; y++) { all += n[q][y]; if (y - 96 < W[q].lo - 5 || y - 96 > W[q].hi + 5) out += n[q][y]; }
        for (y = 0; y + 24 < 400; y++) { int s = 0; for (k = 0; k < 24; k++) s += n[q][y + k]; if (s > best) { best = s; off = y + 12 - 96; } }
        printf("  1.9.8: %s: %d.%d a chunk, most round y %d (wants %d), %d outside its depths\n", BLOCKS[W[q].id].name, all / chunks, all * 10 / chunks % 10, off, W[q].best, out);
        if (q < 6) ok &= all > 0 && out * 50 <= all && (q < 2 || (off - W[q].best < 20 && W[q].best - off < 20));   /* coal and copper lose their tops to the air */
    }
    CHECK(ok, "1.9.8: each ore within the blueprint's depths, and most where it says");
    CHECK(!bad_em, "1.9.8: emeralds only under Mountain Peaks");
    printf("  1.9.8: copper within 16 of the ground in %d of %d chunks\n", near, chunks);
    CHECK(near * 10 >= chunks * 4, "1.9.8: copper near the grass");
    CHECK(BLOCKS[B_RUBY_ORE].drop == I_RUBY && BLOCKS[B_TUNGSTEN_ORE].drop == I_RAW_TUNGSTEN && item_info(I_RAW_TUNGSTEN)->smelt == I_TUNGSTEN_INGOT
          && BLOCKS[B_RUBY_ORE].tier == 3 && BLOCKS[B_TUNGSTEN_ORE].tier == 3 && BLOCKS[B_RUBY_ORE].emit == 3, "1.9.8: what ruby and tungsten give, for an iron pickaxe");
}

/* 1.9.8: terrain 12's small places and its six kinds of dungeon (core/place.c): how often, whole inside their column,
 * nothing in them that makes a room somebody's, a chest that opens on sensible things, cages that work, and what the DSi draws */
static int places_opens(World *w, Sim *s, int32_t x, int y, int32_t z)   /* stands in front of a chest (or on it) and uses it */
{
    static const int8_t AX[5] = { 0, 0, 2, -2, 0 }, AZ[5] = { 2, -2, 0, 0, 0 };
    int i, n = 0, dy;
    for (i = 0; i < 5; i++) for (dy = 0; dy < 3; dy++) {
        SimIn in;
        uint32_t ev;
        memset(&in, 0, sizeof(in));
        s->creative = 1; s->who[0].pl.flying = 1; s->who[0].open = OPEN_NONE;
        s->who[0].pl.x = FXI(x + AX[i]) + 2048; s->who[0].pl.z = FXI(z + AZ[i]) + 2048; s->who[0].pl.y = FXI(y + dy - 1);
        s->who[0].pl.vx = s->who[0].pl.vy = s->who[0].pl.vz = 0; s->who[0].fall_top = s->who[0].pl.y;
        if (!aim_at(w, s, &in, x, y, z)) continue;
        in.press = SIM_PLACE;
        ev = sim_step(w, s, &in);
        if (!(ev & SIM_EV_OPEN_CHEST)) continue;
        for (i = 0; i < CHEST_N; i++) n += sim_slot(s, s->who, SLOT_C + i)->count > 0;
        s->who[0].open = OPEN_NONE;
        return n;
    }
    return -1;
}

static void test_places198(void)
{
    static const char *const NAME[16] = { "cabins", "huts", "stilt huts", "cap huts", "lookouts", "towers", "wells", "dry wells", "bridges", "rowboats",
                                          "fireplaces", "carts", "fallen logs", "rings", "cairns", "sea arches" };
    static bid_t a[SEC_CELLS], b[SEC_CELLS];
    static Sim s;
    int kind[16] = { 0 }, style[DUN_STYLES] = { 0 }, cols = 0, loot = 0, quiet = 0, out = 0, owned = 0, lost = 0, empty = 0, unlike = 0, wrong = 0, state[3] = { 0 };
    int seedn, i, k, y, best[LOOT_KINDS] = { 0 }, gear = 0;
    int32_t cx, cz;
    for (seedn = 0; seedn < 2; seedn++) for (cz = -110; cz < 110; cz++) for (cx = -110; cx < 110; cx++) {
        uint64_t seed = 1000 + (uint64_t)seedn * 7919;
        int32_t c[2][3];
        int nc = 0, y0 = 0, y1 = -1, lk[2] = { 0 }, had;
        Place p;
        Dungeon d;
        Igloo g;
        cols++;
        wrong += gen_place(seed, 11, cx, cz, &p);
        if (gen_igloo(seed, 12, cx, cz, &g)) state[g.state]++;
        if (gen_place(seed, 12, cx, cz, &p)) {
            had = kind[p.kind]++;
            if (p.kind < 10) loot++; else quiet++;
            out += floor_shift(p.x, 4) != cx || floor_shift(p.x + p.w - 1, 4) != cx || floor_shift(p.z, 4) != cz || floor_shift(p.z + p.d - 1, 4) != cz;
            if (p.loot) { memcpy(c[nc], p.chest, sizeof(c[0])); lk[nc++] = p.loot; }
            if (had < 6) { y0 = p.y0; y1 = p.y1; }
        } else if (gen_dungeon(seed, 12, cx, cz, &d)) {
            had = style[d.style]++;
            out += floor_shift(d.b[0], 4) != cx || floor_shift(d.b[3], 4) != cx || floor_shift(d.b[2], 4) != cz || floor_shift(d.b[5], 4) != cz;
            for (i = 0; i < d.nchest; i++) { memcpy(c[nc], d.chest[i], sizeof(c[0])); lk[nc++] = d.loot[i]; }
            if (had < 6) { y0 = d.b[1]; y1 = d.b[4]; }
        }
        for (i = 0; i < nc; i++) {                      /* what the chests hold */
            Slot sl[CHEST_N];
            int n = 0, used = 0;
            if (gen_loot_at(seed, 12, c[i][0], c[i][1], c[i][2]) != lk[i] || gen_loot_at(seed, 12, c[i][0], c[i][1] + 1, c[i][2])) wrong++;
            place_loot(lk[i], seed, c[i][0], c[i][1], c[i][2], sl);
            for (k = 0; k < CHEST_N; k++) if (sl[k].count) {
                const ItemInfo *t = item_info(sl[k].item);
                n++;
                if (!t || sl[k].count > t->stack || (t->uses && (!sl[k].used || sl[k].used >= t->uses))) wrong++;
                used += t && t->uses > 0;
            }
            if (n < 4) empty++;
            gear += used; best[lk[i]]++;
        }
        for (k = floor_shift(y0, 4); y1 >= y0 && k <= floor_shift(y1, 4); k++) {   /* what stands there, and the same whatever was asked for before */
            gen_section(seed, 12, cx, k, cz, a);
            gen_section(seed + 1, 12, cx + 3, k, cz, b); gen_section(seed, 12, cx + 4, k, cz, b); gen_section(seed, 12, cx, k, cz + 4, b); gen_section(seed, 12, cx + 1, k, cz, b);
            gen_section(seed, 12, cx, k, cz, b);
            unlike += memcmp(a, b, sizeof(a)) != 0;
            for (i = 0; i < SEC_CELLS; i++) { int q = state_base(a[i]); owned += IS_DOOR(q) || IS_TRAPDOOR(q) || IS_GATE(q) || q == B_BED || q == B_CAMPFIRE || q == B_CAMPFIRE_OUT; }
            for (i = 0; i < nc; i++) if (floor_shift(c[i][1], 4) == k) lost += state_base(a[CIDX(c[i][0] & 15, c[i][1] & 15, c[i][2] & 15)]) != B_CHEST;
        }
    }
    printf("  1.9.8 places in %d columns:", cols);
    for (i = 0; i < 16; i++) printf(" %d %s%s", kind[i], NAME[i], i < 15 ? "," : "\n");
    printf("  1.9.8: something to find in 1 column of %d, something quiet in 1 of %d; igloos %d, worn %d, snowed in %d; dungeons: %d plain, %d flooded, %d fallen in, %d libraries, %d cells, %d double\n",
           cols / (loot ? loot : 1), cols / (quiet ? quiet : 1), state[0], state[1], state[2], style[0], style[1], style[2], style[3], style[4], style[5]);
    printf("  1.9.8: %d out of their column, %d chests missing, %d nearly empty, %d wrong, %d sections unlike, %d used tools and armor in the chests\n", out, lost, empty, wrong, unlike, gear);
    for (i = 0, k = 0; i < 16; i++) k += kind[i] > 0;
    CHECK(k >= 15 && kind[15] > 40 && cols / loot >= 60 && cols / loot <= 130 && cols / quiet >= 60 && cols / quiet <= 200 && state[0] && state[1] && state[2], "1.9.8: every kind of small place, about as often as planned");
    for (i = 0, k = 0; i < DUN_STYLES; i++) k += style[i] > 20;
    CHECK(k == DUN_STYLES && !out && !lost && !empty && !wrong && !unlike, "1.9.8: six kinds of dungeon, whole in their column, chests with things in them");
    CHECK(!owned, "1.9.8: no door, bed or campfire in a place: in a cave near one, monsters would cost the DSi a long look");

    {   /* sea arches: a whole rib from the cliff to a pillar that stands on the sea's floor, room for a boat under it, a way over
         * it, and few enough faces for the DSi from the water on either side */
        World *w = new_world(2, 4500);
        int arches = 0, broken = 0, low = 0, floating = 0, looked = 0, most = 0, yaw;
        ds_cull = 1;
        for (cz = -110; cz < 110; cz++) for (cx = -110; cx < 110; cx++) {
            Place p;
            int mid, wet, gap, u, step = 0, last = 0, v, view;
            if (!gen_place(1000, 12, cx, cz, &p) || p.kind != 15) continue;
            arches++;
            mid = p.age & 15; wet = p.chest[0]; gap = wet > 6 ? 12 - wet : 6; view = looked < 4;
            for (u = wet; u < wet + gap + 3; u++) {
                static bid_t col[6][SEC_CELLS];
                int x = p.turn == 0 ? mid : p.turn == 1 ? 15 - u : p.turn == 2 ? 15 - mid : u, z = p.turn == 0 ? u : p.turn == 1 ? mid : p.turn == 2 ? 15 - u : 15 - mid, h;
                if (u == wet) for (k = 0; k < 6; k++) gen_section(1000, 12, cx, k + 2, cz, col[k]);   /* y 32 to 127 */
#define ARCH_AT(y) col[((y) - 32) >> 4][CIDX(x, (y) & 15, z)]
                for (h = 110; h > 74 && (ARCH_AT(h) == B_AIR || BLOCKS[ARCH_AT(h)].flags & BF_PLANT || ARCH_AT(h) == B_SNOW_LAYER); h--) { }
                if (h < 79) broken++;
                if (last && (h - last > 1 || last - h > 1)) step++;
                last = h;
                if (u == wet + gap / 2) for (v = 76; v < 79; v++) low += ARCH_AT(v) != B_AIR;
                if (u >= wet + gap) {
                    int floor = gen_surface(1000, 12, cx * 16 + x, cz * 16 + z);
                    for (v = h; v > floor && v > 34 && BLOCKS[ARCH_AT(v)].solid; v--) { }
                    floating += v > floor && v > 34;
                }
            }
            broken += step;
            if (!view) continue;
            looked++;
            world_reset(w, 1000, NULL);
            world_set_height(w, TALL_Y0, HEIGHT_OF(12));
            w->gen = 12; w->lean_mesh = 1;
            world_set_center(w, cx, cz);
            world_set_eye(w, 78);
            fill(w);
            while (world_mesh_step(w, 64)) { }
            for (yaw = 0; yaw < 65536; yaw += 8192) {
                int n = ds_view_quads(w, FXI(p.x + 8) - fx_sin((uint16_t)yaw) * 14, FXI(77), FXI(p.z + 8) - fx_cos((uint16_t)yaw) * 14, (uint16_t)yaw);
                if (n > most) most = n;
            }
        }
        ds_cull = 0;
        free(w);
        printf("  1.9.8: %d sea arches: %d broken, %d blocks of ice in their way, %d pillars that float; %d faces at most from the water\n", arches, broken, low, floating, most);
        CHECK(arches > 40 && !broken && low <= arches / 10 && !floating && most < 1386, "1.9.8: sea arches stand, and boats go under");
    }
    {   /* the first of each: the chest opens, the cage works, and the DSi's view of it fits */
        World *w = new_world(2, 4500);
        int seen[16] = { 0 }, dun[DUN_STYLES] = { 0 }, most = 0, mostd = 0, opened = 0, chests = 0, cages = 0, in_dun[DUN_STYLES] = { 0 };
        ds_cull = 1;
        for (cz = -60; cz < 60; cz++) for (cx = -60; cx < 60; cx++) {
            Place p;
            Dungeon d;
            int pl = gen_place(1000, 12, cx, cz, &p) && !seen[p.kind], dn = !pl && gen_dungeon(1000, 12, cx, cz, &d) && !dun[d.style], yaw, n;
            if (!pl && !dn) continue;
            world_reset(w, 1000, NULL);
            world_set_height(w, TALL_Y0, HEIGHT_OF(12));
            w->gen = 12; w->lean_mesh = 1;
            world_set_center(w, cx, cz);
            world_set_eye(w, pl ? p.y : d.y);
            fill(w);
            while (world_mesh_step(w, 64)) { }
            sim_init(&s, 1); s.time = 1000;
            if (pl) {
                seen[p.kind] = 1;
                for (yaw = 0; yaw < 65536; yaw += 8192) {   /* from 10 blocks off, all round it */
                    n = ds_view_quads(w, FXI(p.x + p.w / 2) - fx_sin((uint16_t)yaw) * 10, FXI(p.y + 3), FXI(p.z + p.d / 2) - fx_cos((uint16_t)yaw) * 10, (uint16_t)yaw);
                    if (n > most) most = n;
                }
                if (p.loot) { chests++; opened += places_opens(w, &s, p.chest[0], (int)p.chest[1], p.chest[2]) > 3; }
            } else {
                SimIn in;
                dun[d.style] = 1;
                for (yaw = 0; yaw < 65536; yaw += 8192) {
                    n = ds_view_quads(w, FXI(d.x) + 2048, FXI(d.y + 1) + 2048, FXI(d.z) + 2048, (uint16_t)yaw);
                    if (n > mostd) mostd = n;
                    if (n > in_dun[d.style]) in_dun[d.style] = n;
                }
                for (i = 0; i < d.nchest; i++) { chests++; opened += places_opens(w, &s, d.chest[i][0], (int)d.chest[i][1], d.chest[i][2]) > 3; }
                s.who[0].pl.x = FXI(d.x) + 2048; s.who[0].pl.z = FXI(d.z) + 2048; s.who[0].pl.y = FXI(d.y + 1); s.who[0].pl.flying = 1; s.who[0].pl.vx = s.who[0].pl.vy = s.who[0].pl.vz = 0;
                memset(&in, 0, sizeof(in));
                for (k = 0; k < 2000 && !spawner_mobs(&s); k++) sim_step(w, &s, &in);
                cages += spawner_mobs(&s) > 0;
            }
        }
        for (i = 0, k = 0; i < DUN_STYLES; i++) k += dun[i];
        for (i = 0, y = 0; i < 16; i++) y += seen[i];
        printf("  1.9.8: %d places and %d dungeons walked up to: %d of %d chests open, %d cages work; the DSi draws %d faces at most by a place, inside a dungeon %d (plain %d, flooded %d, fallen in %d, library %d, cell %d, double %d; room for 1386)\n",
               y, k, opened, chests, cages, most, mostd, in_dun[0], in_dun[1], in_dun[2], in_dun[3], in_dun[4], in_dun[5]);
        CHECK(y >= 13 && k == DUN_STYLES && opened == chests && cages == DUN_STYLES && most < 1386 && mostd < 1386, "1.9.8: their chests open, their cages work and the DSi can draw them");
        ds_cull = 0;
        free(w);
    }
}

/* 1.9.8: terrain 12: mountain ranges, low far islands, frozen seas, slopes, and what the DSi draws there */
int g6_sea_ice(uint64_t seed, int32_t x, int32_t z);
static void test_terrain12(void)
{
    static uint8_t seen[LAND_ALL];
    static int h[2501];
    static bid_t out[SEC_CELLS], lone[SEC_CELLS], two[2][SEC_CELLS];
    int s, i, j, k, missing = 0, islands = 0, high = 0, sea_rise = 0, land_rise = 0, longest = 0, ice = 0, dull = 0;
    int steep[2] = { 0 }, land[2] = { 0 }, up[2] = { 0 }, plots = 0, level = 0, all = 0, flat = 0, pflat = 0, x, z, ok;
    for (s = 0; s < 6; s++) {
        uint64_t seed = 1000 + (uint64_t)s * 7919;
        memset(seen, 0, sizeof(seen));
        for (z = -5000; z < 5000; z += 40) for (x = -5000; x < 5000; x += 40) {
            int b = gen_biome_at(seed, 12, x, z), g;
            seen[b] = 1;
            if (b == LAND_MUSHROOM_FIELDS) { int H = gen_surface(seed, 12, x, z); islands++; if (H > high) high = H; }
            if ((x + z) % 400) continue;
            for (g = 0; g < 2; g++) {                    /* how much is too steep to walk up, and how much stands high */
                int H = gen_surface(seed, g ? 12 : 11, x, z), d = gen_surface(seed, g ? 12 : 11, x + 1, z) - H, e = gen_surface(seed, g ? 12 : 11, x, z + 1) - H;
                if (H < SEA_OF(g ? 12 : 11)) continue;
                land[g]++; steep[g] += d > 1 || d < -1 || e > 1 || e < -1; up[g] += H > SEA_OF(g ? 12 : 11) + 47;
            }
            if (gen_surface(seed, 12, x, z) >= SEA_OF(12)) {
                int lo = 999, hi = -999;
                for (j = -4; j <= 4; j++) for (i = -4; i <= 4; i++) { int H = gen_surface(seed, 12, x + i, z + j); if (H < lo) lo = H; if (H > hi) hi = H; }
                all++; flat += hi - lo <= 1;
                if (b == BIOME_PLAINS) { plots++; level += hi - lo <= 2; pflat += hi - lo <= 1; }
            }
        }
        for (i = 0; i < LAND_ALL; i++) if (!seen[i] != !made_by(12, i)) { missing++; printf("  terrain 12: world %d %s %s within 5,000\n", s, seen[i] ? "has" : "has no", LANDS[i].name); }
        for (j = 0; j < 4; j++) {                       /* straight flights, 10 km each: how suddenly land rises */
            int32_t Z = (j - 2) * 2311 + 77;
            int cool = 0;
            for (i = 0; i <= 2500; i++) h[i] = gen_surface(seed, 12, (i - 1250) * 4, Z);
            for (i = 9; i <= 2500; i++) {
                int lo = 999;
                if (cool) { cool--; continue; }
                for (k = 1; k <= 9; k++) if (h[i - k] < lo) lo = h[i - k];
                if ((lo < SEA_OF(12) ? SEA_OF(12) : lo) + 100 > h[i]) continue;
                if (lo < SEA_OF(12)) sea_rise++; else land_rise++;
                cool = 40;
            }
        }
        for (j = 0; j < 12; j++) {                      /* and bare flat ice in a line */
            int run = 0;
            for (x = -4000; x < 4000; x++) {
                if (!run && (x & 15)) continue;
                run = g6_sea_ice(seed, x, (j - 6) * 611 + 31) == 1 ? run + 1 : 0;
                if (run > longest) longest = run;
            }
        }
        for (z = -4000; z < 4000; z += 251) for (x = -4000; x < 4000; x += 251) {   /* something to see within 32 on every frozen sea */
            int near = 0;
            if (g6_sea_ice(seed, x, z) != 1) continue;
            ice++;
            for (j = -32; j <= 32 && !near; j += 4) for (i = -32; i <= 32 && !near; i += 4)
                near = i * i + j * j <= 1024 && g6_sea_ice(seed, x + i, z + j) != 1;
            dull += !near;
        }
    }
    printf("  terrain 12: far islands reach y %d (%d spots); 240 km flown: %d rises of 100 out of the sea, %d inland; bare ice at most %d in a line, %d of %d spots with nothing within 32\n",
           high, islands, sea_rise, land_rise, longest, dull, ice);
    printf("  terrain 12: too steep to walk up %d.%d%% (terrain 11: %d.%d%%), over 47 above the sea %d.%d%% (%d.%d%%); %d of %d Plains plots close to level\n",
           steep[1] * 100 / land[1], steep[1] * 1000 / land[1] % 10, steep[0] * 100 / land[0], steep[0] * 1000 / land[0] % 10,
           up[1] * 100 / land[1], up[1] * 1000 / land[1] % 10, up[0] * 100 / land[0], up[0] * 1000 / land[0] % 10, level, plots);
    printf("  terrain 12: %d%% of all land is level ground, %d%% of the Plains\n", flat * 100 / all, pflat * 100 / plots);
    CHECK(flat * 100 >= all * 25 && flat * 100 <= all * 35 && pflat * all > flat * plots, "1.9.8: about 30% level ground, and the Plains the flattest");
    CHECK(!missing, "1.9.8: every land within 5,000 blocks in 6 worlds, and none that it leaves out");
    for (i = k = 0; i < LAND_ALL; i++) if (made_by(12, i)) {
        int home = land_home(i);
        k += home == i;
        ok = made_by(12, home) && land_home(home) == home && land_name(i) == land_name(home);
        if (!ok) break;
    }
    CHECK(ok && k == 19, "1.9.8: the patches belong to the blueprint's 18 lands and the open sea");
    test_ores198();
    CHECK(islands > 100 && high < SEA_OF(12) + 27, "1.9.8: far islands stay low");
    CHECK(!sea_rise && land_rise * 100 <= 240 / 2 * 1, "1.9.8: nothing rises 100 out of the sea, and seldom inland");
    CHECK(longest > 8 && longest <= 300 && ice > 50 && dull * 100 <= ice, "1.9.8: no endless bare ice");
    CHECK(steep[1] * land[0] < steep[0] * land[1] && level * 2 > plots, "1.9.8: easier to walk than terrain 11, and Plains as level");
    /* the maps' and the made land's answers are the same: the ground, the ice and the icebergs' tops */
    ok = 1; k = 0;
    for (s = 0; s < 2500 && k < 60; s++) {
        int32_t cx = (s % 50) * 9 - 225, cz = (s / 50) * 9 - 225;
        int bergs = 0, v[256];
        if (gen_surface(2000, 12, cx * 16 + 8, cz * 16 + 8) >= SEA_OF(12) || !g6_sea_ice(2000, cx * 16 + 8, cz * 16 + 8)) continue;
        k++;
        for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) bergs |= (v[z * 16 + x] = g6_sea_ice(2000, cx * 16 + x, cz * 16 + z)) > 3;
#define AT12(y) two[((y) - 64) >> 4][CIDX(x, (y) & 15, z)]
        for (i = 0; i < 2; i++) gen_section(2000, 12, cx, 4 + i, cz, two[i]);   /* 64 to 95 */
        for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
            int w = v[z * 16 + x], flag, top = gen_top(2000, 12, cx * 16 + x, cz * 16 + z, &flag);
            if (top < SEA_OF(12) || gen_surface(2000, 12, cx * 16 + x, cz * 16 + z) >= SEA_OF(12)) continue;
            if (w > 3 && (AT12(top) != B_SNOW || AT12(top + 1) != B_AIR)) ok = 0;
            if (w == 2 && AT12(SEA_OF(12) + 1) != B_SNOW_LAYER) ok = 0;
            if (w <= 1 && AT12(SEA_OF(12) + 1) != B_AIR && AT12(SEA_OF(12) + 1) != B_LILY_PAD) ok = 0;
        }
        for (i = 3; i <= 5; i++) {                      /* and a section comes out the same whatever was made before it */
            gen_section(2000, 12, cx, i, cz, out);
            gen_section(2000, 12, cx + 40, i, cz, lone); gen_section(2000, 12, cx + 41, i, cz + 1, lone); gen_section(2000, 12, cx + 42, i, cz + 2, lone); gen_section(9, 12, cx, 7 - i, cz, lone);
            gen_section(2000, 12, cx, i, cz, lone);
            if (memcmp(out, lone, sizeof(out))) ok = 0;
        }
    }
    CHECK(k == 60 && ok, "1.9.8: maps and land agree about what lies on a frozen sea");
    /* squid and boats in the narrow cracks */
    {
        World *w = new_world(3, 4500);
        static Sim v;
        SimIn in;
        int spots = 0, squid = 0, boats = 0;
        memset(&in, 0, sizeof(in));
        for (s = 0; s < 4000 && spots < 10; s++) {
            int32_t X = (s % 80) * 67 - 2600, Z = (s / 80) * 67 - 2600;
            Mob *q, *b;
            for (k = 0; k < 24 && (g6_sea_ice(4242, X, Z) || gen_surface(4242, 12, X, Z) >= SEA_OF(12) - 4 || !g6_sea_ice(4242, X + 2, Z) || !g6_sea_ice(4242, X - 2, Z)); k++) X++;
            if (k == 24) continue;
            spots++;
            world_reset(w, 4242, NULL);
            world_set_height(w, TALL_Y0, HEIGHT_OF(12));
            w->gen = 12;
            world_set_center(w, floor_shift(X, 4), floor_shift(Z, 4));
            world_set_eye(w, SEA_OF(12));
            fill(w);
            sim_init(&v, 1);
            v.who[0].pl.x = FXI(X) + FXI(12); v.who[0].pl.y = FXI(SEA_OF(12) + 20); v.who[0].pl.z = FXI(Z) + 2048; v.who[0].pl.flying = 1; v.creative = 1;
            q = mob_add(&v, MOB_SQUID, X, SEA_OF(12) - 3, Z); b = mob_add(&v, MOB_BOAT, X, SEA_OF(12), Z);
            for (k = 0; k < 600; k++) sim_step(w, &v, &in);
            squid += q->health > 0 && q->kind == MOB_SQUID && q->b.in_water == LIQ_WATER;
            boats += b->health > 0 && b->kind == MOB_BOAT && b->b.y > FXI(SEA_OF(12) - 1) && b->b.y < FXI(SEA_OF(12) + 1);
            if (!(squid == spots && boats == spots)) printf("  crack %d %d: squid h %d y %d water %d; boat h %d y %d\n", (int)X, (int)Z, q->health, fx_floor(q->b.y), q->b.in_water, b->health, fx_floor(b->b.y));
        }
        printf("  terrain 12: in %d cracks under 4 wide, %d squid still swim and %d boats still float after 30 seconds\n", spots, squid, boats);
        CHECK(spots == 10 && squid == 10 && boats == 10, "1.9.8: squid and boats get by in narrow cracks");
        free(w);
    }
    /* the DSi over ice and on a mountain pass, 24 blocks */
    {
        World *w = new_world(2, 4500);
        int most[2] = { 0 }, n[2] = { 0 }, yaw;
        ds_cull = 1;
        for (s = 0; s < 1600 && (n[0] < 8 || n[1] < 8); s++) {
            int32_t X = (s % 40) * 131 - 2600, Z = (s / 40) * 131 - 2600;
            int f = g6_sea_ice(4242, X, Z), H = gen_surface(4242, 12, X, Z), what = f ? 0 : 1, top;
            if (f ? n[0] >= 8 : n[1] >= 8 || H < 125 || H > 160) continue;
            world_reset(w, 4242, NULL);
            world_set_height(w, TALL_Y0, HEIGHT_OF(12));
            w->gen = 12; w->lean_mesh = 1;
            world_set_center(w, floor_shift(X, 4), floor_shift(Z, 4));
            world_set_eye(w, H);
            fill(w);
            while (world_mesh_step(w, 64)) { }
            for (top = W_Y1(w) - 1; top > 0 && !BLOCKS[world_get(w, X, top, Z)].solid; top--) { }
            for (yaw = 0; yaw < 65536; yaw += 8192) {
                int q = ds_view_quads(w, FXI(X) + 2048, FXI(top + 1) + 6554, FXI(Z) + 2048, (uint16_t)yaw);
                if (q > most[what]) most[what] = q;
            }
            n[what]++;
        }
        ds_cull = 0; w->lean_mesh = 0;
        printf("  terrain 12: the DSi's busiest view on %d frozen seas %d faces, on %d mountainsides %d (room for 1386)\n", n[0], most[0], n[1], most[1]);
        CHECK(n[0] == 8 && n[1] == 8 && most[0] <= 1000 && most[1] < 1386, "1.9.8: frozen seas and mountainsides fit the DSi");
        free(w);
    }
}

static void test_terrain163(void)
{
    static bid_t out[SEC_CELLS];
    static bid_t *reg;
    static uint32_t *q;
    int g, i, j, x, z, y, sy, plots[2] = { 0 }, level[2] = { 0 }, top[2] = { 0 }, dia[2] = { 0 }, caverns = 0, leaks = 0, open = 0;
    int floating = 0, biggest = 0, spots = 0, ok;
    /* level plains: a 9 x 9 plot is close to level when its ground rises no more than 2 across it */
    for (g = 0; g < 2; g++) for (j = 0; j < 40; j++) for (i = 0; i < 40; i++) {
        int gen = g ? 9 : 8, lo = 999, hi = -999;
        int32_t X = i * 173 - 3400, Z = j * 173 - 3400;
        int h = gen_surface(31 + (uint64_t)j, gen, X, Z);
        if (h > top[g]) top[g] = h;
        if (gen_biome_at(31 + (uint64_t)j, gen, X, Z) != BIOME_PLAINS || h < SEA_LEVEL) continue;
        for (z = -4; z <= 4; z++) for (x = -4; x <= 4; x++) {
            int k = gen_surface(31 + (uint64_t)j, gen, X + x, Z + z);
            if (k < lo) lo = k;
            if (k > hi) hi = k;
        }
        plots[g]++;
        level[g] += hi - lo <= 2;
    }
    printf("  terrain 9: %d of %d Plains plots close to level (terrain 8: %d of %d); highest ground %d (terrain 8: %d)\n",
           level[1], plots[1], level[0], plots[0], top[1], top[0]);
    CHECK(plots[1] > 40 && level[1] * 2 > plots[1] && level[1] * plots[0] > level[0] * plots[1], "1.6.3: more than half of the Plains is close to level");
    CHECK(top[1] > 170 && top[1] <= 240 && top[0] < 128, "1.6.3: peaks rise far higher, never past 240");
    /* diamonds: around -72 in terrain 9 as around 8 in terrain 8 */
    for (g = 0; g < 2; g++) for (j = 0; j < 12; j++) for (i = 0; i < 12; i++) {
        int gen = g ? 9 : 8;
        gen_section(500 + (uint64_t)(i % 3), gen, i * 7 - 40, g ? -5 : 0, j * 7 - 40, out);
        for (y = 0; y < 16; y++) {
            int wy = (g ? -80 : 0) + y;
            if (wy < (g ? -76 : 4) || wy > (g ? -68 : 12)) continue;
            for (x = 0; x < 256; x++) { bid_t b = out[y << 8 | x]; dia[g] += b == B_DIAMOND_ORE || b == B_SHALE_DIAMOND_ORE; }
        }
    }
    printf("  terrain 9: %d diamond ore in 9 layers about -72 of 144 chunks (terrain 8 about 8: %d)\n", dia[1], dia[0]);
    CHECK(dia[1] * 4 >= dia[0] * 3 && dia[1] * 3 <= dia[0] * 4, "1.6.3: diamonds are as common at -72 as at 8 today");
    /* great caverns: in 200 seeds, no water beside open air at or under its line */
    reg = (bid_t *)malloc(sizeof(bid_t) * 112 * 112 * 64);
    for (i = 0; i < 200; i++) {
        int wl, nx, nz, ny, y0, cx0, cz0, ccx, ccz, csy;
        int32_t box[6];
        uint64_t seed = 900 + (uint64_t)i;
        g6_gen = 9;
        if (!g9_cavern(seed, 64, 64, &wl, box)) continue;
        caverns++;
        cx0 = floor_shift(box[0], 4); cz0 = floor_shift(box[2], 4);
        nx = floor_shift(box[3], 4) - cx0 + 1; nz = floor_shift(box[5], 4) - cz0 + 1;
        y0 = floor_shift(box[1], 4); ny = floor_shift(wl + 1, 4) - y0 + 1;
        if (nx > 7 || nz > 7 || ny > 4) { leaks++; continue; }
        for (ccz = 0; ccz < nz; ccz++) for (ccx = 0; ccx < nx; ccx++) for (csy = 0; csy < ny; csy++) {
            gen_section(seed, 9, cx0 + ccx, y0 + csy, cz0 + ccz, out);
            for (y = 0; y < 16; y++) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++)
                reg[((csy * 16 + y) * 112 + ccz * 16 + z) * 112 + ccx * 16 + x] = out[CIDX(x, y, z)];
        }
        for (y = 1; y < ny * 16 - 1; y++) for (z = 1; z < nz * 16 - 1; z++) for (x = 1; x < nx * 16 - 1; x++) {
            int at = (y * 112 + z) * 112 + x, wy = y0 * 16 + y;
            if (reg[at] == B_AIR && wy > wl && wy < wl + 4) open++;
            if (wy > wl || BLOCKS[reg[at]].liquid != LIQ_WATER || !g9_cavern_cell(seed, cx0 * 16 + x, wy, cz0 * 16 + z)) continue;
            if (reg[at - 1] == B_AIR || reg[at + 1] == B_AIR || reg[at - 112] == B_AIR || reg[at + 112] == B_AIR
                || reg[at - 112 * 112] == B_AIR) {
                if (leaks < 6) printf("  leak: seed %d at %d %d %d (line %d)\n", (int)seed, cx0 * 16 + x, wy, cz0 * 16 + z, wl);
                leaks++;
            }
        }
    }
    free(reg);
    printf("  terrain 9: %d great caverns in 200 seeds, %d water cells beside air under their lines, %d open cells over them\n", caverns, leaks, open);
    CHECK(caverns >= 50 && caverns <= 110 && !leaks && open > caverns * 200, "1.6.3: great caverns in about 4 areas of 10, and none leaks");
    /* no floating land bigger than 8 blocks, in 8 mountain spots, 48 x 48 and every height */
    reg = (bid_t *)malloc(sizeof(bid_t) * 48 * 48 * TALL_HEIGHT);
    q = (uint32_t *)malloc(sizeof(uint32_t) * 48 * 48 * TALL_HEIGHT);
    for (i = 0; i < 800 && spots < 16; i++) {           /* 1.9.8: 8 in terrain 9, then 8 in terrain 12 */
        int gen = spots < 8 ? 9 : 12;
        uint64_t seed = 70 + (uint64_t)spots;
        int32_t X = (i % 20) * 300 - 3000, Z = (i / 20) * 300 - 3000;
        int n, k, h;
        if (gen_surface(seed, gen, X, Z) < 150) continue;
        spots++;
        for (j = 0; j < 9; j++) for (sy = -6; sy < 18; sy++) {
            gen_section(seed, gen, floor_shift(X, 4) - 1 + j % 3, sy, floor_shift(Z, 4) - 1 + j / 3, out);
            for (k = 0; k < SEC_CELLS; k++) {
                int lx = (j % 3) * 16 + (k & 15), lz = (j / 3) * 16 + ((k >> 4) & 15), ly = (sy + 6) * 16 + (k >> 8);
                reg[(ly * 48 + lz) * 48 + lx] = land_cell(out[k]) ? 1 : 0;
            }
        }
        for (k = 0; k < 48 * 48 * TALL_HEIGHT; k++) {   /* each piece of land not touching the box's sides or floor */
            int edge = 0;
            if (reg[k] != 1) continue;
            n = 0; q[n++] = (uint32_t)k; reg[k] = 2;
            for (h = 0; h < n; h++) {
                uint32_t c = q[h];
                int cx = (int)(c % 48), cz = (int)(c / 48 % 48), cy = (int)(c / (48 * 48)), d;
                if (cx == 0 || cx == 47 || cz == 0 || cz == 47 || cy == 0) edge = 1;
                for (d = 0; d < 6; d++) {
                    int ax = cx + (d == 0) - (d == 1), az = cz + (d == 2) - (d == 3), ay = cy + (d == 4) - (d == 5);
                    uint32_t e;
                    if (ax < 0 || ax > 47 || az < 0 || az > 47 || ay < 0 || ay >= TALL_HEIGHT) continue;
                    e = (uint32_t)((ay * 48 + az) * 48 + ax);
                    if (reg[e] == 1) { reg[e] = 2; q[n++] = e; }
                }
            }
            if (!edge && n > 8) {
                int cx = (int)(q[0] % 48), cz = (int)(q[0] / 48 % 48), cy = (int)(q[0] / (48 * 48));
                printf("  floating: %d blocks from %d %d %d (spot %d at %d %d)\n", n, cx, cy - 96, cz, spots, (int)X, (int)Z);
                floating++;
            }
            if (!edge && n > biggest) biggest = n;
        }
    }
    free(reg); free(q);
    printf("  terrains 9 and 12: %d mountain spots, %d floating pieces of land over 8 blocks, the biggest loose piece %d\n", spots, floating, biggest);
    CHECK(spots == 16 && !floating, "1.6.3: no floating land bigger than 8 blocks");
    /* the DSi's busiest view standing in 10 great caverns, a few torches about, unlit walls past 12 blocks left out */
    {
        World *w = new_world(3, 4500);
        int most = 0, n = 0, k;
        ds_cull = 1;
        for (i = 0; i < 60 && n < 10; i++) {
            int wl, yaw;
            int32_t box[6], X, Z;
            uint64_t seed = 900 + (uint64_t)i;
            fx32 ey = 0;
            g6_gen = 9;
            if (!g9_cavern(seed, 64, 64, &wl, box)) continue;
            X = (box[0] + box[3]) / 2; Z = (box[2] + box[5]) / 2;
            world_reset(w, seed, NULL);
            world_set_height(w, TALL_Y0, TALL_HEIGHT);
            w->gen = 9; w->lean_mesh = 1;
            world_set_center(w, floor_shift(X, 4), floor_shift(Z, 4));
            fill(w);
            for (k = 0; k < 9 && !ey; k++) {           /* the middle, or near it: open air over water or a floor */
                int32_t x = X + (k % 3 - 1) * 6, zz = Z + (k / 3 - 1) * 6;
                for (y = box[4]; y > wl && !ey; y--)
                    if (world_get(w, x, y, zz) == B_AIR && world_get(w, x, y + 1, zz) == B_AIR && world_get(w, x, y - 1, zz) != B_AIR) {
                        X = x; Z = zz; ey = FXI(y) + 6554;
                    }
            }
            if (!ey) continue;
            for (k = 0; k < 4; k++) {                   /* four torches about 5 blocks off, on whatever floor is there */
                int32_t x = X + (k == 0 ? 5 : k == 1 ? -5 : 0), zz = Z + (k == 2 ? 5 : k == 3 ? -5 : 0);
                for (y = fx_floor(ey) + 3; y > fx_floor(ey) - 8; y--)
                    if (world_get(w, x, y, zz) == B_AIR && BLOCKS[world_get(w, x, y - 1, zz)].opaque) { world_set(w, x, y, zz, B_TORCH); break; }
            }
            while (world_mesh_step(w, 64)) { }
            sky_open = 0;
            for (yaw = 0; yaw < 65536; yaw += 8192) {
                int q2 = ds_view_quads(w, FXI(X) + 2048, ey, FXI(Z) + 2048, (uint16_t)yaw);
                if (q2 > most) most = q2;
            }
            n++;
        }
        ds_cull = 0;
        w->lean_mesh = 0;
        printf("  terrain 9: the DSi's busiest view in %d great caverns: %d faces (room for 1386)\n", n, most);
        CHECK(n == 10 && most < 1386, "1.6.3: the DSi's busiest view in a great cavern fits");
        free(w);
    }
    /* homes at y 0, -1 and -90; a tall world saves and loads the same 100 times */
    {
        World *w = new_world(1, 1500);
        static Sim s, t;
        static uint8_t buf[SIM_PACK_BYTES];
        Save sv;
        WorldMeta m;
        static const int HY[3] = { 0, -1, -90 };
        uint32_t h0 = 0, h1;
        int rounds;
        CHECK(system("rm -rf build/t_t163") == 0, "clear");
        mkdir("build/t_t163", 0777);
        memset(&m, 0, sizeof(m)); m.seed = 163; m.gen_version = GEN_VERSION; strcpy(m.name, "Deep");
        CHECK(save_create(&sv, "build/t_t163", &m) && sv.sec_lo == -6, "a new terrain 9 world is tall");
        world_set_center(w, 0, 0);
        world_reset(w, 163, &sv);
        fill(w);
        sim_init(&s, 0);
        ok = W_Y0(w) == TALL_Y0 && w->gen == GEN_VERSION;
        for (i = 0; i < 3; i++) {
            int Y = HY[i], X = 4 + i * 4;
            for (y = Y - 1; y <= Y + 2; y++) for (z = 2; z <= 7; z++) for (x = X - 1; x <= X + 1; x++)
                world_set(w, x, y, z, y == Y - 1 ? B_STONE : B_AIR);
            world_set(w, X, Y, 4, (bid_t)state_with(B_BED, "facing=south,part=foot"));
            world_set(w, X, Y, 5, (bid_t)state_with(B_BED, "facing=south,part=head"));
            s.who[0].has_bed = 1; s.who[0].bed_x = X; s.who[0].bed_y = Y; s.who[0].bed_z = 4;
            home_wake(w, &s, &s.who[0]);
            ok &= s.who[0].has_bed && s.who[0].pl.y == FXI(Y);
            sim_pack(&s, buf); sim_unpack(&t, buf);
            ok &= t.who[0].bed_y == Y;
        }
        CHECK(ok, "1.6.3: a home at y 0, -1 and -90 works, and is kept");
        world_set(w, 1, -95, 1, B_GLASS); world_set(w, 1, 287, 1, B_GLASS);
        for (rounds = 0; rounds <= 100; rounds++) {
            h1 = 0;
            for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) {
                Column *c = world_column(w, i, j);
                if (!c) { h1 = 1; break; }
                for (sy = W_SY0(w); sy < W_SY1(w); sy++) h1 = ov_crc32_blocks(h1, TB(&c->sec[sy]->s));
            }
            if (!rounds) h0 = h1;
            else if (h1 != h0) break;
            if (!save_checkpoint(&sv, w, &s) || !save_open(&sv, "build/t_t163")) break;
            world_reset(w, 163, &sv);
            fill(w);
        }
        CHECK(rounds == 101 && world_get(w, 1, -95, 1) == B_GLASS && world_get(w, 1, 287, 1) == B_GLASS,
              "1.6.3: a tall world saves and loads 100 times and nothing changes");
        free(w);
    }
}

/* 1.6.2: tall worlds. A world plays from -96 to 287; light, meshes and loading work over all 24 sections, the
 * stepped light agrees with the one-go pass cell for cell, and the DSi's 49 columns fit its pool */
static void test_tall162(void)
{
    World *a = new_world(3, 4500), *b = new_world(2, 6000);
    static uint8_t want[SECS_TALL][SEC_CELLS];
    Column *c;
    int sy, bad = 0, ok = 1, y, most = 0, spots;
    world_reset(a, 77, NULL);
    world_set_height(a, TALL_Y0, TALL_HEIGHT);
    a->gen = GEN_VERSION;
    world_set_center(a, 0, 0);
    fill(a);
    c = world_column(a, 0, 0);
    ok &= c && world_get(a, 5, -96, 5) == B_BEDROCK && world_get(a, 5, 2, 5) != B_BEDROCK
          && world_get(a, 5, 280, 5) == B_AIR && world_get(a, 5, -97, 5) == B_BEDROCK && world_get(a, 5, 288, 5) == B_AIR;
    for (y = -90; y < -8; y++) ok &= world_get(a, 5, y, 5) != B_STONE && world_get(a, 5, y, 5) != B_BEDROCK;   /* 1.6.3: shale (or caves) */
    CHECK(ok, "1.6.2: a tall world has bedrock at -96, shale over it and open sky up to 287");
    ok = (world_light(a, 5, 287, 5) >> 4) == 15 && world_light(a, 5, -40, 5) == 0;
    CHECK(ok, "1.6.2: full sun at the top and dark deep down");
    for (y = -60; y <= -50; y++) world_set(a, 6, y, 6, B_AIR);   /* a shaft deep down with a torch in it */
    world_set(a, 6, -60, 6, B_TORCH);
    ok = (world_light(a, 6, -59, 6) & 15) == 13 && (world_light(a, 6, -55, 6) & 15) == 9;
    CHECK(ok, "1.6.2: a torch at -60 lights the shaft above it");
    world_mesh_step(a, 1000);
    CHECK(c->sec[-4]->quads > 0, "1.6.2: a section below 0 has a mesh");
    random_edits(a, 300, 5);
    for (y = -90; y < -80; y++) world_set(a, 3, y, 3, y & 1 ? B_LAVA : B_AIR);
    for (sy = W_SY0(a); sy < W_SY1(a); sy++) sec_light_fill(a, &c->sec[sy]->s, 0);
    light_column_once(a, c);
    for (sy = W_SY0(a); sy < W_SY1(a); sy++) memcpy(want[sy + SEC_BELOW], TL(&c->sec[sy]->s), SEC_CELLS);
    for (sy = W_SY0(a); sy < W_SY1(a); sy++) sec_light_fill(a, &c->sec[sy]->s, 0);
    light_column(a, c);
    for (sy = W_SY0(a); sy < W_SY1(a); sy++) bad += memcmp(want[sy + SEC_BELOW], TL(&c->sec[sy]->s), SEC_CELLS) != 0;
    CHECK(!bad, "1.6.2: in a tall column the stepped light is the one-go pass's, cell for cell");
    world_reset(b, 77, NULL);
    world_set_height(b, TALL_Y0, TALL_HEIGHT);
    b->gen = GEN_VERSION;
    world_set_center(b, 3, -2);
    fill(b);
    world_set_center(b, 0, 0);
    fill(b);
    world_reset(a, 77, NULL);                           /* the same land, loaded the other way */
    world_set_height(a, TALL_Y0, TALL_HEIGHT);
    a->gen = GEN_VERSION;
    world_set_center(a, 0, 0);
    fill(a);
    {
        int dx, dz;
        for (dz = -1; dz <= 1; dz++) for (dx = -1; dx <= 1; dx++) {
            Column *p = world_column(a, dx, dz), *q = world_column(b, dx, dz);
            if (!p || !q) { bad++; continue; }
            for (sy = W_SY0(a); sy < W_SY1(a); sy++) {
                bad += memcmp(TB(&p->sec[sy]->s), TB(&q->sec[sy]->s), SEC_CELLS * sizeof(bid_t)) != 0;
                if (!dx && !dz) bad += memcmp(TL(&p->sec[sy]->s), TL(&q->sec[sy]->s), SEC_CELLS) != 0;
            }
        }
    }
    CHECK(!bad, "1.6.2: a tall world's blocks and light are the same whatever order it loads in");
    bad = 0;
    for (spots = 0; spots < 6; spots++) {               /* the DSi's view of tall land */
        int u;
        world_reset(a, 9000 + (uint64_t)spots, NULL);
        world_set_height(a, TALL_Y0, TALL_HEIGHT);
        a->gen = GEN_VERSION;
        world_set_center(a, spots * 500 - 1500, spots * 300);
        fill(a);
        u = sec_pool_used(a) * (SEC_PAGE / 2) / 1024;
        if (u > most) most = u;
        bad += a->pool_short || a->pool.low;
    }
    printf("  tall 1.6.2: the DSi's 49 tall columns take %d KB at most, of a pool of %d KB\n", most, a->pool.n * SEC_PAGE / 1024);
    CHECK(!bad, "1.6.2: tall land at six spots fits the DSi's pool");
    free(a); free(b);
}

static void test_woods15(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    int wd, p, r, bad = 0, i, n, small, giant, kept, felled, kept_placed, vine_ok, boat_ok;
    registry_init();
    for (wd = 0; wd < WOOD_N; wd++) for (p = 0; p < WP_N; p++) {   /* every wood has every part, named, and made if it should be */
        bid_t b = WOOD_BLOCK(wd, p);
        int made = 0;
        if (!b || !BLOCKS[b].name || !BLOCKS[b].id_name || WOOD_OF(b) != wd || WOOD_PART(b) != p) { bad++; continue; }
        for (r = 0; r < RECIPE_N; r++) made |= RECIPES[r].out == b;
        if (!made && p != WP_LOG && p != WP_STRIPPED && p != WP_LEAVES && p != WP_SAPLING && p != WP_WALL_SIGN) { bad++; printf("  no recipe: %s\n", BLOCKS[b].name); }
    }
    for (wd = 0; wd < WOOD_N; wd++) {
        int made = 0;
        for (r = 0; r < RECIPE_N; r++) made += RECIPES[r].out == BOAT_OF(wd) || RECIPES[r].out == CHEST_BOAT_OF(wd);
        if (made != 2 || BOAT_WOOD(BOAT_OF(wd)) != wd || BOAT_WOOD(CHEST_BOAT_OF(wd)) != wd) bad++;
    }
    CHECK(!bad && slab_double(B_JUNGLE_SLAB) == B_JUNGLE_PLANKS && item_info(B_DARK_OAK_DOOR)->stack == 64 && item_info(B_SIGN)->stack == 64
          && item_info(B_BED)->stack == 1, "1.5: six woods, each with every part, named and made, a boat and a chest boat; doors and signs stack");

    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    for (i = 0; i < 2; i++) { int32_t x, y, z; for (z = -6; z < 24; z++) for (x = -6; x < 24; x++) for (y = 106; y < 140; y++) world_set(w, x, y, z, 0); }
    sim_init(&s, 0);
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(2) + 2048;
    memset(&in, 0, sizeof(in));
    step_n(w, &s, &in, 2);
    /* a jungle sapling alone: a small tree; four in a square: the giant; four with no room: nothing, the saplings stay */
    world_set(w, 0, 100, 0, B_DIRT);
    sim_set_block(w, &s, 0, 101, 0, B_JUNGLE_SAPLING);
    s.who[0].pl.x = FXI(2) + 2048; s.who[0].pl.z = FXI(2) + 2048;
    use_on(w, &s, &in, I_BONE_MEAL, 0, 101, 0);
    small = logs_in(w, B_JUNGLE_LOG, -2, -2, 2, 2);
    for (i = 0; i < 4; i++) { world_set(w, 14 + (i & 1), 100, 18 + (i >> 1), B_DIRT); sim_set_block(w, &s, 14 + (i & 1), 101, 18 + (i >> 1), B_JUNGLE_SAPLING); }
    s.who[0].pl.x = FXI(14) + 2048; s.who[0].pl.z = FXI(14) + 2048;
    use_on(w, &s, &in, I_BONE_MEAL, 14, 101, 18);
    giant = logs_in(w, B_JUNGLE_LOG, 9, 13, 20, 23);
    for (i = 0; i < 4; i++) { world_set(w, 2 + (i & 1), 100, 16 + (i >> 1), B_DIRT); sim_set_block(w, &s, 2 + (i & 1), 101, 16 + (i >> 1), B_DARK_OAK_SAPLING);
                              world_set(w, 2 + (i & 1), 104, 16 + (i >> 1), B_STONE); }
    s.who[0].pl.x = FXI(4) + 2048; s.who[0].pl.z = FXI(13) + 2048;
    use_on(w, &s, &in, I_BONE_MEAL, 2, 101, 16);
    for (i = 0, kept = 0; i < 4; i++) kept += world_get(w, 2 + (i & 1), 101, 16 + (i >> 1)) == B_DARK_OAK_SAPLING;
    printf("  woods 1.5: small jungle %d logs, giant %d, saplings kept under a roof %d of 4\n", small, giant, kept);
    CHECK(small >= 5 && small <= 10 && giant >= 4 * 17 && kept == 4, "1.5: a jungle sapling grows a small tree, four the giant; with no room nothing grows and the saplings stay");

    /* an axe through a wild tree's bottom log fells it, every log at the stump; logs the player put down are never taken */
    s.who[0].pl.x = FXI(2) + 2048; s.who[0].pl.z = FXI(2) + 2048;
    n = small;
    memset(s.drop, 0, sizeof(s.drop));
    s.who[0].inv.s[0].item = I_IRON_SAW; s.who[0].inv.s[0].count = 1; s.who[0].inv.s[0].used = 0; in.sel = 0;
    dig_out(w, &s, &in, 0, 101, 0);
    step_n(w, &s, &in, 4);
    felled = n - logs_in(w, B_JUNGLE_LOG, -2, -2, 2, 2);
    sim_set_block(w, &s, 6, 101, 6, (bid_t)state_with(B_LOG, "axis=y,placed=true"));
    sim_set_block(w, &s, 6, 102, 6, (bid_t)state_with(B_LOG, "axis=y,placed=true"));
    for (i = 0; i < 9; i++) sim_set_block(w, &s, 5 + i % 3, 103, 5 + i / 3, B_LEAVES);
    s.who[0].inv.s[0].item = I_IRON_SAW; s.who[0].inv.s[0].count = 1; in.sel = 0;
    dig_out(w, &s, &in, 6, 101, 6);
    kept_placed = state_base(world_get(w, 6, 102, 6)) == B_LOG;
    printf("  woods 1.5: felled %d of %d logs, %d jungle logs picked up or lying, the axe used %d\n", felled, n, count_item(&s, B_JUNGLE_LOG), s.who[0].inv.s[0].used);
    CHECK(felled == n && count_item(&s, B_JUNGLE_LOG) == n && kept_placed, "1.5: an axe fells a wild tree whole, the logs at the stump; placed logs come down one by one");

    /* a vine only grows straight down, 12 at most */
    for (i = 0; i < 16; i++) world_set(w, 18, 101 + i, 2, B_STONE);
    for (i = 0; i < 11; i++) sim_set_block(w, &s, 18, 118 - i, 3, (bid_t)state_with(B_VINE, "facing=south"));   /* one short of the most */
    for (i = 0; i < 18; i++) world_set(w, 18, 100 - i, 3, B_AIR);
    s.who[0].pl.x = FXI(14) + 2048; s.who[0].pl.z = FXI(4) + 2048;
    for (i = 0, n = 0; i < 200; i++) { step_n(w, &s, &in, 500); for (n = 0, r = 80; r < 130; r++) n += state_base(world_get(w, 18, r, 3)) == B_VINE; if (n > 12) break; }
    for (r = 90, vine_ok = n <= 12; r < 130; r++) {
        vine_ok &= state_base(world_get(w, 17, r, 3)) != B_VINE && state_base(world_get(w, 19, r, 3)) != B_VINE && state_base(world_get(w, 18, r, 4)) != B_VINE;
    }
    printf("  woods 1.5: the vine is %d long after %d ticks\n", n, i * 500);
    CHECK(vine_ok && n == 12, "1.5: a vine grows straight down to 12 and never sideways");

    /* a chest boat keeps its things, and leaves boat, chest and things when broken */
    for (i = 0; i < 9; i++) world_set(w, 4 + i % 3, 100, 6 + i / 3, B_WATER);
    s.who[0].pl.x = FXI(5) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(3) + 2048;
    use_on(w, &s, &in, I_JUNGLE_CHEST_BOAT, 5, 99, 7);
    boat_ok = 0;
    for (i = 0; i < MOB_MAX; i++) if (s.mob[i].health && s.mob[i].kind == MOB_BOAT && s.mob[i].extra == (8 | WOOD_JUNGLE)) {
        int k;
        for (k = 0; k < ENT_MAX; k++) if (s.ent[k].kind == ENT_CART && s.ent[k].x == s.mob[i].wx) { s.ent[k].s[0].item = B_COBBLE; s.ent[k].s[0].count = 5; }
        memset(s.drop, 0, sizeof(s.drop));
        ride_broken(&s, &s.mob[i]);
        boat_ok = count_item(&s, B_COBBLE) >= 5 && count_item(&s, B_CHEST) >= 1 && count_item(&s, I_JUNGLE_BOAT) >= 1;
        break;
    }
    CHECK(boat_ok, "1.5: a chest boat of jungle wood holds things, and breaks into its boat, its chest and what it held");

    {   /* 1.8.1: an animal far from you waits where it was, and comes back when you're near; a monster just goes */
        Mob *cow, *zom;
        int parked, back = 0, gone;
        uint32_t k0 = w->park.n, k;
        memset(s.mob, 0, sizeof(s.mob));
        s.who[0].pl.x = FXI(4) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(4) + 2048;
        cow = mob_add(&s, MOB_COW, 11, 101, 15);
        zom = mob_add(&s, MOB_ZOMBIE, 2, 101, 20);
        step_n(w, &s, &in, 5);
        cow->b.x += FXI(200); zom->b.x += FXI(200);    /* as good as a trip far away */
        step_n(w, &s, &in, 3);
        parked = !cow->health && w->park.n == k0 + 1 && w->park.rec[(size_t)k0 * PARK_BYTES + 29] == MOB_COW;
        gone = !zom->health && w->park.n == k0 + 1;
        if (parked) ow_w32(w->park.rec + (size_t)k0 * PARK_BYTES, (uint32_t)(FXI(11) + 2048));   /* and back near you */
        step_n(w, &s, &in, 20);
        for (k = 0; k < MOB_MAX; k++) back += s.mob[k].health && s.mob[k].kind == MOB_COW;
        printf("  1.8.1: a far cow waits %d and comes back %d, a far zombie is gone %d\n", parked, back, gone);
        CHECK(parked && gone && back == 1 && w->park.n == k0, "1.8.1: a far animal waits, comes back, and a monster goes");
    }
    printf("1.5 woods ok\n");
    free(w);
}

static void test_speed131(void)
{
    Mob m;
    Quad q;
    const MobBox *a, *b;
    int sc, n0, n1, k, moved = 0, same = 1, t;
    for (t = 0; t < TEX_MAX; t += 7) {                  /* any texture beside any w and h (1.9.8: 10 bits) */
        memset(&q, 0, sizeof(q));
        q.h = (uint8_t)(t % 65); q.w = (uint8_t)(64 - t % 65);
        quad_tex_set(&q, t);
        same &= QUAD_TEX(&q) == t && QUAD_H(&q) == t % 65 && QUAD_W(&q) == 64 - t % 65;
        quad_tex_set(&q, 3);                            /* and back to a low one */
        same &= QUAD_TEX(&q) == 3 && QUAD_H(&q) == t % 65 && QUAD_W(&q) == 64 - t % 65;
    }
    CHECK(same, "a quad keeps a 10-bit texture, its width and its height side by side");
    CHECK(!BLOCKS[B_BIRCH_PLANKS].shape && !BLOCKS[B_IRON_BLOCK].shape && !BLOCKS[B_ORANGE_WOOL].shape && !BLOCKS[B_TNT].shape
          && BLOCKS[B_PISTON].shape == SHAPE_BLOCK, "the older whole cubes are plain cubes (pistons keep their shape)");
    memset(&m, 0, sizeof(m));
    m.kind = MOB_PIG; m.health = 50; m.b.on_ground = 1;
    n0 = mob_model_still(&m, &a, &sc);
    n1 = mob_model(&m, &b, &sc);
    CHECK(n0 == n1 && !memcmp(a, b, sizeof(MobBox) * (size_t)n0), "a pig standing still is drawn as it was");
    m.b.vz = 800;
    for (k = 0; k < 16; k++) {
        m.b.z = k * 512;
        n1 = mob_model(&m, &b, &sc);
        moved += b[2].z0 != a[2].z0;
        same &= n1 == n0 && b[0].z0 == a[0].z0 && b[2].z0 - a[2].z0 == b[5].z0 - a[5].z0 && b[2].z0 - a[2].z0 == a[3].z0 - b[3].z0;
    }
    CHECK(moved >= 8 && same, "a walking pig steps its legs in diagonal pairs, its body still");
    m.kind = MOB_ZOMBIE; m.health = 100; m.b.vz = 0;
    n0 = mob_model_still(&m, &a, &sc);
    n1 = mob_model(&m, &b, &sc);
    CHECK(n1 == n0 && a[0].x1 <= a[1].x0 && !memcmp(a, b, sizeof(MobBox) * (size_t)n0), "a zombie has two legs, still when it stands");
    m.b.vz = 800;
    for (k = moved = 0, same = 1; k < 16; k++) {        /* 1.9.8: the left leg was cut in two and the right one never moved */
        m.b.z = k * 512;
        n1 = mob_model(&m, &b, &sc);
        moved += b[0].z0 != a[0].z0 && b[1].z0 != a[1].z0;
        same &= n1 == n0 && b[0].z0 - a[0].z0 == a[1].z0 - b[1].z0 && b[2].z0 == a[2].z0;
    }
    CHECK(moved >= 8 && same, "a walking zombie steps with both legs, one forward as the other goes back");
    printf("1.3.1 speed, textures and legs ok\n");
}

static void test_tall123(void)
{
    World *w = new_world(2, 6000);
    static Sim s, t;
    static Save sv;
    static bid_t lob[SEC_CELLS], hib[SEC_CELLS];
    static bid_t got[SEC_CELLS];
    static uint8_t buf[SIM_PACK_BYTES];
    WorldMeta m, mm;
    SimIn in;
    Column *c;
    int i, ok, n;
    uint32_t ev;
    CHECK(system("rm -rf build/t_t123 build/t_r123 build/t_t198") == 0, "clear");
    mkdir("build/t_t198", 0777);
    mkdir("build/t_t123", 0777);
    mkdir("build/t_r123", 0777);
    /* tall storage. 1.6.2: a tall world plays from -96 to 287, sections -6 to 17, and saves and opens as one */
    memset(&m, 0, sizeof(m)); m.seed = 9; m.height = TALL_HEIGHT; m.min_y = TALL_Y0; strcpy(m.name, "Tall");
    CHECK(save_create(&sv, "build/t_t123", &m) && sv.sec_lo == -6 && sv.sec_rows == 24, "a 384-tall world's save holds sections -6 to 17");
    world_set_center(w, 0, 0);
    world_reset(w, 9, &sv);
    fill(w);
    c = world_column(w, 0, 0);
    CHECK(c && c->sec[-6] && c->sec[17] && W_Y0(w) == -96 && W_Y1(w) == 288 && w->win_n == 24,
          "1.6.2: a tall world's column holds -96 to 287");
    for (i = 0; i < SEC_CELLS; i++) { lob[i] = (bid_t)(i % 7 ? B_COBBLE : B_STONE); hib[i] = (bid_t)(i % 5 ? B_AIR : B_GLASS); }
    for (i = 0; i < SEC_CELLS; i++) {
        world_set(w, i & 15, -96 + (i >> 8), (i >> 4) & 15, lob[i]);
        world_set(w, i & 15, 272 + (i >> 8), (i >> 4) & 15, hib[i]);
    }
    ok = world_get(w, 3, -96, 0) == lob[3] && world_get(w, 0, 287, 0) == hib[15 << 8] && world_get(w, 0, -97, 0) == B_BEDROCK
         && world_get(w, 0, 288, 0) == B_AIR;
    CHECK(ok, "1.6.2: the lowest and highest blocks, -96 and 287, can be reached and set");
    CHECK(save_checkpoint(&sv, w, &s), "sections at y -96 and y 272 saved");
    CHECK(save_open(&sv, "build/t_t123") && !sv.readonly && sv.meta.height == 384 && sv.meta.min_y == -96, "reopened, not read-only");
    ok = save_load_section(&sv, 0, -6, 0, got) == SAVE_OK && !memcmp(got, lob, sizeof(got));
    CHECK(ok, "the lowest section reads back the same");
    ok = save_load_section(&sv, 0, 17, 0, got) == SAVE_OK && !memcmp(got, hib, sizeof(got));
    CHECK(ok, "the highest section reads back the same");
    ok = save_load_section(&sv, 0, 3, 0, got) != SAVE_DAMAGED;
    CHECK(ok, "and one in between that was never changed reads back as not saved, or the same");
    world_reset(w, 9, &sv);
    fill(w);
    CHECK(world_get(w, 3, -96, 0) == lob[3] && world_get(w, 0, 287, 0) == hib[15 << 8], "and load back into a tall world");
    /* 1.9.8: a terrain 12 world is 400 tall, to 303, and says so in its save */
    memset(&m, 0, sizeof(m)); m.seed = 9; m.gen_version = 12; strcpy(m.name, "Taller");
    CHECK(save_create(&sv, "build/t_t198", &m) && sv.meta.height == 400 && sv.meta.min_y == -96 && sv.sec_rows == 25, "a new world plays from -96 to 303");
    world_reset(w, 9, &sv);
    fill(w);
    world_set(w, 1, 303, 1, B_GLASS); world_set(w, 1, -95, 1, B_GLASS); world_set(w, 2, 304, 1, B_GLASS);
    ok = W_Y1(w) == 304 && world_get(w, 1, 303, 1) == B_GLASS && world_get(w, 2, 304, 1) == B_AIR && (world_light(w, 5, 303, 5) >> 4) == 15;
    CHECK(ok && save_checkpoint(&sv, w, &s) && save_open(&sv, "build/t_t198") && !sv.readonly, "its highest block is set and saved");
    world_reset(w, 9, &sv);
    fill(w);
    CHECK(world_get(w, 1, 303, 1) == B_GLASS && world_get(w, 1, -95, 1) == B_GLASS, "and is there when it opens again");
    /* a world's regions: no fixed most */
    memset(&m, 0, sizeof(m)); m.seed = 9; strcpy(m.name, "Wide");
    CHECK(save_create(&sv, "build/t_r123", &m) && sv.sec_lo == 0 && sv.sec_rows == WORLD_SECS_Y, "a 128-tall world's save as before");
    world_reset(w, 9, &sv);
    fill(w);
    world_set(w, 3, 100, 3, B_GLASS);
    CHECK(save_checkpoint(&sv, w, &s) && sv.nlv == 1, "one region");
    n = 25000;                                          /* 300 KB of regions: past 1,024 and past the 240 KB record buffer */
    sv.lv = (LevelRegion *)realloc(sv.lv, sizeof(LevelRegion) * (size_t)(n + 8)); sv.lv_cap = n + 8;
    for (i = 1; i < n; i++) { sv.lv[i].rx = 1000 + i % 500; sv.lv[i].rz = 1000 + i / 500; sv.lv[i].end = 0; }
    sv.nlv = n;
    world_set(w, -3, 100, 3, B_GLASS);
    CHECK(save_checkpoint(&sv, w, &s) && !sv.full && sv.nlv == n + 1, "a world naming 25,001 regions saves");
    CHECK(save_open(&sv, "build/t_r123") && sv.nlv == n + 1 && !sv.readonly, "and opens with all of them");
    world_reset(w, 9, &sv);
    fill(w);
    CHECK(world_get(w, 3, 100, 3) == B_GLASS && world_get(w, -3, 100, 3) == B_GLASS, "its edits are there");
    CHECK(save_compact(&sv, 1) && save_open(&sv, "build/t_r123") && sv.nlv == n + 1, "compacted, still all of them");
    /* Limited or Unlimited, kept in world.meta; a Limited world can be opened up */
    memset(&m, 0, sizeof(m)); m.seed = 9; m.limited = 1; strcpy(m.name, "Small");
    CHECK(save_create(&sv, "build/t_r123", &m) && sv.meta.limited, "a Limited world says so");
    CHECK(save_set_unlimited("build/t_r123") && save_read_meta("build/t_r123", &mm) && !mm.limited && !strcmp(mm.name, "Small"), "and becomes Unlimited, its name kept");
    /* the edge */
    sim_init(&s, 0);
    CHECK(sim_edge(&s, 0) == EDGE_UNLIMITED && sim_edge(&s, 1) == EDGE_UNLIMITED / 8, "a world from before: Unlimited, 8:1");
    s.limited = 1; s.port_ratio = PORT_RATIO_NEW;
    CHECK(sim_edge(&s, 0) == 1500 && sim_edge(&s, 1) == 375, "a new Limited world: 3,000 across, its Ashlands 750");
    t = s; t.limited = 0;
    CHECK(sim_digest(&s) != sim_digest(&t), "Limited changes the game state's hash; Unlimited leaves it as it was");
    sim_pack(&s, buf); sim_unpack(&t, buf);
    CHECK(t.limited == 1, "and is kept in packed state");
    memset(&in, 0, sizeof(in));
    world_reset(w, 9, NULL);
    world_set_center(w, 100, 0);
    fill(w);
    s.who[0].pl.x = FXI(1600); s.who[0].pl.y = FXI(110); s.who[0].pl.z = FXI(8); s.who[0].pl.vx = FXI(1);
    ev = sim_step(w, &s, &in);
    CHECK((ev & SIM_EV_EDGE) && fx_floor(s.who[0].pl.x) == 1499 && s.who[0].pl.vx <= 0, "past a Limited world's edge, the player is held inside it");
    s.who[0].pl.x = FXI(1400);
    CHECK(!(sim_step(w, &s, &in) & SIM_EV_EDGE), "and inside it, free");
    world_set_center(w, (NETHER_MID + 500) >> 4, 0);
    fill(w);
    for (i = 360; i <= 510; i++) { int y; world_set(w, NETHER_MID + i, 59, -8, B_STONE); for (y = 60; y < 63; y++) world_set(w, NETHER_MID + i, y, -8, B_AIR); }
    s.who[0].health = 100;
    s.who[0].pl.x = FXI(NETHER_MID + 500); s.who[0].pl.y = FXI(60); s.who[0].pl.z = FXI(-8) + 2048;
    s.who[0].fall_top = s.who[0].pl.y;
    ev = sim_step(w, &s, &in);
    if (!(ev & SIM_EV_EDGE) || fx_floor(s.who[0].pl.x) != NETHER_MID + 374) printf("  ashlands: ev %08X x %d\n", (unsigned)ev, (int)(fx_floor(s.who[0].pl.x) - NETHER_MID));
    CHECK((ev & SIM_EV_EDGE) && fx_floor(s.who[0].pl.x) == NETHER_MID + 374, "in its Ashlands, at a quarter of it");
    s.limited = 0;
    s.who[0].pl.x = FXI(NETHER_MID + 500);
    CHECK(!(sim_step(w, &s, &in) & SIM_EV_EDGE), "an Unlimited world's Ashlands go on");
    free(w);
    printf("1.2.3 tall storage, regions and edges ok\n");
}

/* 1.2.2: heights of block entities, block updates, torch burnouts and lightning have room below 0 and above 255 */
static void test_heights122(void)
{
    static Sim s, t;
    static Save sv;
    static uint8_t buf[SIM_PACK_BYTES];
    WorldMeta m;
    sim_init(&s, 0);
    s.ent[0].kind = ENT_CHEST; s.ent[0].x = 3; s.ent[0].y = -40; s.ent[0].z = 4;
    s.ent[1].kind = ENT_SIGN; s.ent[1].x = 5; s.ent[1].y = 300; s.ent[1].z = 6;
    s.ent[2].kind = ENT_FURNACE; s.ent[2].x = 7; s.ent[2].y = 100; s.ent[2].z = 8;
    s.nticks = 2;
    s.tick[0].x = 1; s.tick[0].y = -5; s.tick[0].z = 2; s.tick[0].wait = 3;
    s.tick[1].x = 1; s.tick[1].y = 319; s.tick[1].z = 2; s.tick[1].wait = 4;
    s.rs_burn_n = 1; s.rs_burn[0].x = 9; s.rs_burn[0].y = -64; s.rs_burn[0].z = 9;
    s.bolt_y = 260;
    sim_pack(&s, buf);
    memset(&t, 0, sizeof(t));
    sim_unpack(&t, buf);
    CHECK(t.ent[0].y == -40 && t.ent[1].y == 300 && t.ent[2].y == 100 && t.tick[0].y == -5 && t.tick[1].y == 319
          && t.rs_burn[0].y == -64 && t.bolt_y == 260, "heights below 0 and above 255 pack and unpack");
    CHECK(sim_digest(&s) == sim_digest(&t), "and the digest agrees");
    t.ent[1].y = 300 - 256;
    CHECK(sim_digest(&s) != sim_digest(&t), "a height 256 lower is a different state");
    CHECK(system("rm -rf build/t_h122") == 0, "clear");
    mkdir("build/t_h122", 0777);
    memset(&m, 0, sizeof(m)); m.seed = 122; strcpy(m.name, "Heights");
    CHECK(save_create(&sv, "build/t_h122", &m) && save_checkpoint(&sv, NULL, &s), "a world with them saves");
    CHECK(save_open(&sv, "build/t_h122") && sv.sim.ent[0].y == -40 && sv.sim.ent[1].y == 300 && sv.sim.ent[2].y == 100
          && sv.sim.tick[0].y == -5 && sv.sim.tick[1].y == 319 && sv.meta.data_version == DATA_VERSION, "and reads them back");
    printf("1.2.2 heights ok\n");
}

/* 1.9.8: health, food and armor from 0 to 100, beds in the Molten Realm, the night racing past, the realms' names, and an
 * Elder Vampire that keeps its health in a save */
static void test_bars198(void)
{
    World *w = new_world(2, 6000);
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    static Save sv;
    WorldMeta m;
    SimIn in;
    int i, k, up, even, most, ticks, was, ok, foot;
    uint32_t ev, t0, last, step_lo, step_hi;
    static const struct { int quarters, hurt; } FALL[] = { { 12, 0 }, { 14, 3 }, { 16, 5 }, { 22, 13 }, { 28, 20 }, { 92, 100 } };
    memset(&in, 0, sizeof(in));
    world_reset(w, 4242, NULL);
    fill(w);
    for (i = 0; i < 24 * 24; i++) world_set(w, i % 24 - 4, 100, i / 24 - 4, B_STONE);
    sim_init(&s, 0);
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(8) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    s.time = 1000;
    step_n(w, &s, &in, 2);

    /* healing: a point at a time and evenly, as fast as half a heart every 4 seconds was */
    s.who[0].health = 40; s.who[0].food = 100; s.who[0].tired = 0;
    for (i = 0, up = 0, most = 0; i < 320; i++) { was = s.who[0].health; sim_step(w, &s, &in); if (s.who[0].health - was > most) most = s.who[0].health - was; }
    up = s.who[0].health - 40;
    even = most == 1;
    s.who[0].health = 50; s.who[0].food = 80;
    step_n(w, &s, &in, 200);
    CHECK(up == 20 && even && s.who[0].health == 50, "1.9.8: 16 seconds heal 20, a point at a time; too hungry, nothing");
    /* a fall, by its height in quarters of a block: 5 a block past 3 */
    for (i = 0, ok = 1; i < (int)(sizeof(FALL) / sizeof(FALL[0])); i++) ok &= rules_fall(FALL[i].quarters * 1024) == FALL[i].hurt;
    CHECK(ok, "1.9.8: a fall hurts 5 a block past 3, and smoothly in between");
    /* a hit through armor half worn: the bar goes down with the wear, and the cut with it */
    s.who[0].armor[1].item = I_DIAMOND_CHEST; s.who[0].armor[1].count = 1; s.who[0].armor[1].used = (uint16_t)(item_info(I_DIAMOND_CHEST)->uses / 2);
    k = sim_armor(&s.who[0]); s.who[0].armor_carry = 0; s.who[0].health = 100; sim_hurt(&s, &s.who[0], 50, HURT_MOB + MOB_ZOMBIE);
    CHECK(k == 20 && s.who[0].health == 58, "1.9.8: a chestplate at half its wear guards 20 of 100");   /* 50 x 105 / 125 */
    memset(s.who[0].armor, 0, sizeof(s.who[0].armor));
    /* what a zombie, a skeleton's arrow and a Vampire take */
    {
        static const struct { const char *name; int health, hit; } R[] = {
#define M(name, health, hw, h, speed, hostile, dmg, drop, most) { name, health, dmg },
            MOB_NUMBERS(M)
#undef M
        };
        CHECK(R[MOB_ZOMBIE].health == 100 && R[MOB_ZOMBIE].hit == 15 && R[MOB_SKELETON].health == 100 && SKELETON_HURT == 15
              && R[MOB_VAMPIRE].health == 100 && R[MOB_VAMPIRE].hit == 20 && ELDER_HEALTH == 200
              && R[MOB_BOAT].health == MOBS_VEHICLE_HEALTH && R[MOB_MINECART].health == MOBS_VEHICLE_HEALTH, "1.9.8: what the monsters take and hold");
    }

    /* an Elder Vampire keeps its 200 through a save */
    s.creative = 1;                                     /* so nothing goes for the player */
    put_mob(&s, 0, MOB_VAMPIRE, 200, FXI(3) + 2048, FXI(101), FXI(3) + 2048);
    s.mob[0].extra = MK_ELDER << 4;
    memset(&m, 0, sizeof(m)); m.seed = 4242; strcpy(m.name, "Elder");
    CHECK(system("rm -rf build/t_elder198") == 0, "clear");
    mkdir("build/t_elder198", 0777);
    CHECK(save_create(&sv, "build/t_elder198", &m) && save_checkpoint(&sv, w, &s) && save_open(&sv, "build/t_elder198")
          && sv.sim.mob[0].kind == MOB_VAMPIRE && sv.sim.mob[0].health == 200, "1.9.8: an Elder Vampire comes back from a save whole");
    memset(s.mob, 0, sizeof(s.mob));
    s.creative = 0;

    /* the night races past: evenly over the 5 seconds, ending at sunrise; packed half way it goes on the same */
    world_set(w, 8, 101, 4, (bid_t)state_with(B_BED, "facing=south,part=foot"));
    world_set(w, 8, 101, 5, (bid_t)state_with(B_BED, "facing=south,part=head"));
    s.time = 13000; s.who[0].health = s.who[0].food = 100;
    memset(s.mob, 0, sizeof(s.mob));
    home_sleep(w, &s, &s.who[0], 8, 101, 4);
    home_sleep(w, &s, &s.who[0], 8, 101, 4);
    s.who[0].ambush = 0;
    t0 = s.time;
    for (ticks = 0, step_lo = ~0u, step_hi = 0, ev = 0, ok = s.who[0].sleeping; ticks < SLEEP_TICKS + 5 && !(ev & SIM_EV_SLEPT); ticks++) {
        last = s.time;
        memset(s.mob, 0, sizeof(s.mob));
        ev = sim_step(w, &s, &in);
        if (s.time - last < step_lo) step_lo = s.time - last;
        if (s.time - last > step_hi) step_hi = s.time - last;
        if (ticks == 40) { sim_pack(&s, buf); sim_unpack(&t, buf); ok &= t.who[0].sleep_from == t0 && sim_digest(&t) == sim_digest(&s); }
    }
    printf("  1.9.8 sleep: %d ticks from %u, %u to %u of the night a tick, up at %u\n", ticks, (unsigned)t0, (unsigned)step_lo, (unsigned)step_hi, (unsigned)s.time);
    CHECK(ok && (ev & SIM_EV_SLEPT) && ticks <= SLEEP_TICKS && s.time / DAY_TICKS == 1 && s.time % DAY_TICKS < 3
          && step_hi - step_lo <= 2 && step_lo > 100, "1.9.8: the night races past evenly, and ends at sunrise");
    /* hurt half way: awake, and the time that passed stays passed */
    s.time = DAY_TICKS + 13000;
    memset(s.mob, 0, sizeof(s.mob));
    home_sleep(w, &s, &s.who[0], 8, 101, 4);
    s.who[0].ambush = 0;
    for (i = 0; i < 50; i++) { memset(s.mob, 0, sizeof(s.mob)); sim_step(w, &s, &in); }
    s.who[0].sleep_from = DAY_TICKS + 13000;
    foot = s.who[0].sleeping;
    world_set(w, 8, 101, 3, B_AIR);
    s.who[0].burn = 20;                                        /* it hurts on the next whole second alight */
    for (i = 0; i < 25 && s.who[0].sleeping; i++) { memset(s.mob, 0, sizeof(s.mob)); sim_step(w, &s, &in); }
    CHECK(foot && !s.who[0].sleeping && s.time > DAY_TICKS + 17000 && s.time < 2 * DAY_TICKS - 1000, "1.9.8: woken half way, it is the middle of the night");
    s.who[0].burn = 0;

    /* the Molten Realm: a bed is a bed there too. It sets the spawn, sleeps, and you come back to life beside it */
    world_set_center(w, (NETHER_MID + 8) >> 4, 0);
    fill(w);
    for (i = 0; i < 15 * 15 * 6; i++) world_set(w, NETHER_MID + 1 + i % 15, 60 + i / 225, 1 + (i / 15) % 15, i < 225 ? B_NETHERRACK : B_AIR);
    fill(w);
    sim_init(&t, 0);
    t.who[0].pl.x = FXI(NETHER_MID + 8) + 2048; t.who[0].pl.y = FXI(61); t.who[0].pl.z = FXI(4) + 2048; t.who[0].fall_top = t.who[0].pl.y;
    t.time = 15000;
    step_n(w, &t, &in, 2);
    sim_set_block(w, &t, NETHER_MID + 8, 61, 8, (bid_t)state_with(B_BED, "facing=south,part=foot"));
    sim_set_block(w, &t, NETHER_MID + 8, 61, 9, (bid_t)state_with(B_BED, "facing=south,part=head"));
    memset(t.mob, 0, sizeof(t.mob));
    ev = home_sleep(w, &t, &t.who[0], NETHER_MID + 8, 61, 9);
    ok = !ev && t.who[0].has_bed && t.who[0].bed_x == NETHER_MID + 8 && t.who[0].bed_z == 8 && t.who[0].health == 100;
    for (i = 0, k = 0; i < 60; i++) { t.who[0].sleeping = 0; t.who[0].ambush = 0; home_sleep(w, &t, &t.who[0], NETHER_MID + 8, 61, 9); k += t.who[0].ambush; }
    ok &= t.who[0].sleeping && !k;
    for (i = 0; i < SLEEP_TICKS + 2; i++) { memset(t.mob, 0, sizeof(t.mob)); sim_step(w, &t, &in); }
    ok &= !t.who[0].sleeping && t.time / DAY_TICKS == 1;
    CHECK(ok && state_base(world_get(w, NETHER_MID + 8, 61, 8)) == B_BED, "1.9.8: a bed in the Molten Realm sets the spawn and sleeps, and doesn't blow up");
    t.who[0].health = 0;
    ev = sim_step(w, &t, &in);
    step_n(w, &t, &in, 2);
    CHECK((ev & SIM_EV_DIED) && t.who[0].has_bed && IN_NETHER(fx_floor(t.who[0].pl.x)) && fx_floor(t.who[0].pl.x) >= NETHER_MID + 7 && fx_floor(t.who[0].pl.x) <= NETHER_MID + 9,
          "1.9.8: and you come back to life beside it");
    {
        int32_t cx = 0, cz = 0;                         /* a compass on the surface never points at a home in another realm */
        t.who[0].pl.x = FXI(8); t.spawn_x = 5; t.spawn_z = 6;
        CHECK(sim_compass(&t, &t.who[0], &cx, &cz) && cx == 5 && cz == 6, "1.9.8: a compass keeps to its own realm");
    }
    CHECK(!strcmp(realm_name(realm_of(0)), "Surface Realm") && !strcmp(realm_name(realm_of(NETHER_MID)), "Molten Realm")
          && !strcmp(realm_name(REALM_OUTER), "Outer Realm"), "1.9.8: the three realms' names");
    world_reset(w, 0, NULL);
    free(w);
    printf("1.9.8 bars, beds and the night ok\n");
}

/* the list of numbers (core/numbers.h): every value inside its own range, every number named and in a group */
static void test_numbers(void)
{
#define N(name, value, lowest, highest, unit, group, what) { #name, name, value, lowest, highest, group, what },
    static const struct { const char *name; int now, value, lo, hi; const char *group, *what; } T[] = { GAME_NUMBERS(N) };
#undef N
    int i, k, n = (int)(sizeof(T) / sizeof(T[0]));
    for (i = 0; i < n; i++) {
        CHECK(T[i].now == T[i].value && T[i].lo <= T[i].value && T[i].value <= T[i].hi, T[i].name);
        CHECK(T[i].group[0] && T[i].what[0], T[i].name);
        for (k = 0; k < i; k++) CHECK(strcmp(T[i].what, T[k].what), "two numbers say the same");
    }
    CHECK(GRAVITY == 328 && PL_JUMP == 1720 && PL_WALK == 883 && FALL_SAFE == 3 && AIR_MAX == 300, "the numbers as they were before the list");
    printf("  numbers: %d in the list, all in range\n", n);
}

/* 1.9.8: painted creatures: every face painted once and inside the picture, the same body as the plain boxes have, and every leg
 * steps. The faces of each are counted beside the plain boxes' */
/* 1.9.8: you and the armor on you: every set drawn, within the DSi's 60 faces; grass on steps; the solid blocks told apart */
static int you_faces(const uint8_t wear[4])
{
    SkinLook l;
    int what, i, f, n = 0;
    for (what = 0; what < 5; what++) if (skin_you(wear, what, &l)) {
        CHECK(l.kind < skin_kinds(l.skin) && l.n && l.n <= SKIN_PARTS, "a piece is drawn");
        for (i = 0; i < l.n; i++) for (f = 0; f < 6; f++) n += l.p[i].faces >> f & 1;
    }
    return n;
}
static int step_faces(World *w, int tex)                  /* the sides that wear tex, in blocks, in the middle of a small patch */
{
    int i, sy, n = 0;
    unsigned k;
    while (world_mesh_step(w, 64)) { }
    for (i = 0; i < w->dim * w->dim; i++) for (sy = W_SY0(w); sy < W_SY1(w); sy++) if (w->cols[i].loaded && w->cols[i].sec[sy]) {
        const MeshChunk *c;
        for (c = w->cols[i].sec[sy]->mesh; c; c = c->next) for (k = 0; k < c->n; k++) {
            const Quad *q = &c->q[k];
            if (QUAD_TEX(q) == tex && (q->face & 7) != 2 && sy * 16 + q->y >= 60) n += QUAD_W(q) * QUAD_H(q);
        }
    }
    return n;
}
static void test_grass198(void)
{
    World *w = goon_land();
    int x, y, z, top, side;
    for (x = 1; x < 15; x++) for (z = 1; z < 15; z++) for (y = 60; y < 80; y++) world_set(w, x, y, z, B_AIR);
    for (x = 4; x < 9; x++) for (z = 4; z < 9; z++) { world_set(w, x, 65, z, B_GRASS); if (x < 6) { world_set(w, x, 66, z, B_GRASS); world_set(w, x, 65, z, B_DIRT); } }
    w->grass_steps = 0;
    for (x = 0; x < w->dim * w->dim; x++) for (y = W_SY0(w); y < W_SY1(w); y++) if (w->cols[x].loaded) w->cols[x].sec[y]->dirty = 1;
    top = step_faces(w, T_GRASS_TOP); side = step_faces(w, T_GRASS_SIDE);
    w->grass_steps = 1;
    for (x = 0; x < w->dim * w->dim; x++) for (y = W_SY0(w); y < W_SY1(w); y++) if (w->cols[x].loaded) w->cols[x].sec[y]->dirty = 1;
    x = step_faces(w, T_GRASS_TOP); y = step_faces(w, T_GRASS_SIDE);
    CHECK(!top && x >= 5 && x + y == side, "a grass side over grass one lower wears its top, no other does");
    world_set(w, 6, 65, 6, B_STONE);                       /* what lies a step lower changes: so does the side above it */
    CHECK(step_faces(w, T_GRASS_TOP) == x - 1, "and it follows the block in front");
    printf("  1.9.8 grass on steps ok: %d of %d sides\n", x, side);
}
static void test_you198(void)
{
    static const uint8_t none[4] = { 0, 0, 0, 0 };
    int m, i, most = 0, bare = you_faces(none);
    for (m = 0; m < 6; m++) {
        uint8_t wear[4];
        for (i = 0; i < 4; i++) wear[i] = (uint8_t)(skin_gear((item_t)(I_LEATHER_HELMET + m * 4 + i), 0) + 1);
        CHECK(wear[0] == m + 1 && wear[3] == m + 1, "each set its own colours");
        i = you_faces(wear);
        if (i > most) most = i;
    }
    CHECK(skin_gear(I_GOLD_CROWN, 0) == 6 && skin_gear(I_COPPER_CHEST, 1) == 7 && skin_gear(I_COPPER_CHEST, 3) == 9 && skin_gear(I_IRON_CHEST, 3) == 3, "the crown and the greens");
    CHECK(bare <= 36 && most <= 60, "you and a full set: 60 faces at most");
    CHECK(sim_can_mine(B_STONE, I_WOOD_PICK) && !sim_can_mine(B_STONE, 0) && !sim_can_mine(B_STONE, I_WOOD_SHOVEL) && sim_can_mine(B_DIRT, 0), "what a tool can mine");
    printf("  1.9.8 you ok: %d faces, %d in full armor\n", bare, most);
}

static void test_skin198(void)
{
    static uint8_t px[SKIN_W * SKIN_H], at[SKIN_PARTS][6][2];
    /* legs, and same: 1 if every plain body box is still there (the others have cut-outs in place of some) */
    static const struct { uint8_t skin, kind, flags, extra, legs, same; } LOOK[] = {
        { SKIN_COW, MOB_COW, 0, 0, 4, 1 }, { SKIN_ZOMBIE, MOB_ZOMBIE, 0, 0, 2, 1 }, { SKIN_PIG, MOB_PIG, 0, 0, 4, 1 }, { SKIN_PIG, MOB_PIG, 0, MX_SADDLE, 4, 1 },
        { SKIN_SHEEP, MOB_SHEEP, 0, 0, 4, 1 }, { SKIN_SHORN, MOB_SHEEP, MF_SHEARED, 0, 4, 1 }, { SKIN_CHICKEN, MOB_CHICKEN, 0, 0, 2, 1 },
        { SKIN_SKELETON, MOB_SKELETON, 0, 0, 2, 1 }, { SKIN_VAMPIRE, MOB_VAMPIRE, 0, 0, 2, 1 }, { SKIN_SPIDER, MOB_SPIDER, 0, 0, 0, 0 },
        { SKIN_SPIDER, MOB_SPIDER, 0, MX_STRIPED, 0, 0 }, { SKIN_BAT, MOB_BAT, 0, 0, 0, 0 }, { SKIN_FROST, MOB_FROST, 0, 0, 0, 1 },
        { SKIN_STAG, MOB_STAG, 0, 0, 4, 1 }, { SKIN_STAG, MOB_STAG, MF_SHEARED, 0, 4, 1 }, { SKIN_SQUID, MOB_SQUID, 0, 0, 0, 1 },
        { SKIN_WOLF, MOB_WOLF, 0, 0, 4, 1 }, { SKIN_WOLF, MOB_WOLF, MF_TAMED, 0, 4, 1 }, { SKIN_SITTING, MOB_WOLF, MF_TAMED | MF_SIT, 0, 0, 1 },
        { SKIN_SLIME, MOB_SLIME, 0, 0, 0, 0 }, { SKIN_GHOST, MOB_GHAST, 0, 0, 0, 0 }, { SKIN_RAIDER, MOB_PIGMAN, 0, 0, 2, 0 },
        { SKIN_RAIDER, MOB_PIGMAN, MF_ANGRY, 0, 2, 0 } };
    uint32_t sum = 2166136261u;
    int k, i, j, f, v, n, faces, plain, scale, was = 0, now = 0, sets = 0;
    for (k = 0; k < SKIN_N; k++) {
        uint16_t pal[SKIN_KINDS][16];
        uint16_t used = 0;
        CHECK(skin_place(k, at), "a skin's faces fit its picture");
        CHECK(skin_pixels(k, px) == 0, "every face of a skin is painted, once, to its size, in colours it has");
        for (i = 0; i < SKIN_W * SKIN_H; i++) { CHECK(px[i] < 16, "at most 15 colours"); used |= (uint16_t)(1 << px[i]); sum = (sum ^ px[i]) * 16777619u; }
        for (j = 0; j < skin_kinds(k); j++) {
            skin_colours(k, j, pal[j]);
            for (i = 0; i < 16; i++) sum = (sum ^ pal[j][i]) * 16777619u;
            if (j) CHECK(memcmp(pal[0], pal[j], sizeof(pal[0])) != 0, "each kind of it has its own colours");
        }
        for (i = 1; i < 16; i++) for (j = 1; j < i; j++) if ((used >> i & 1) && (used >> j & 1)) CHECK(pal[0][i] != pal[0][j], "no colour twice");
        CHECK(skin_kinds(skin_set(k)) == skin_kinds(k), "shared colours have as many kinds");
        if (skin_set(k) == k) sets += skin_kinds(k);
    }
    for (k = 0; k < (int)(sizeof(LOOK) / sizeof(LOOK[0])); k++) {
        const MobBox *bx;
        SkinLook l, w;
        Mob m;
        memset(&m, 0, sizeof(m));
        m.kind = LOOK[k].kind; m.flags = LOOK[k].flags; m.extra = LOOK[k].extra; m.size = 1; m.health = 10; m.b.on_ground = 1;
        CHECK(skin_look(&m, &l) && l.skin == LOOK[k].skin && !l.flash && l.n <= SKIN_PARTS, "it has a skin");
        skin_pixels(l.skin, px);
        plain = mob_model_still(&m, &bx, &scale);
        if (LOOK[k].same) for (i = 0; i < plain; i++) if (!bx[i].pad) {
            for (j = 0; j < l.n && memcmp(&bx[i], &l.p[j].b, 6); j++) { }
            CHECK(j < l.n && !l.p[j].b.pad, "every plain body box is still there");
        }
        for (j = faces = 0; j < l.n; j++) {
            const MobBox *b = &l.p[j].b;
            int flat = b->x0 == b->x1 || b->y0 == b->y1 || b->z0 == b->z1;
            for (f = 0; f < 6; f++) if (l.p[j].faces >> f & 1) {
                int8_t pos[4][3];
                int16_t uv[4][2];
                int u0 = 9999, u1 = -1, v0 = 9999, v1 = -1, x, y, paint = 0;
                faces++;
                skin_face(&l.p[j], f, pos, uv);
                for (v = 0; v < 4; v++) {
                    if (uv[v][0] < u0) u0 = uv[v][0];
                    if (uv[v][0] > u1) u1 = uv[v][0];
                    if (uv[v][1] < v0) v0 = uv[v][1];
                    if (uv[v][1] > v1) v1 = uv[v][1];
                }
                CHECK(u0 >= 0 && v0 >= 0 && u1 < SKIN_W * 16 && v1 < SKIN_H * 16 && u1 > u0 && v1 > v0, "a face lies on the picture");
                for (n = 0, y = v0 / 16; y <= v1 / 16; y++) for (x = u0 / 16; x <= u1 / 16; x++) { n++; paint += px[y * SKIN_W + x] != 0; }
                CHECK(flat ? paint > 0 : paint == n || (l.skin == SKIN_VAMPIRE && j == 3) || l.skin == SKIN_STAG || l.skin == SKIN_GHOST, "and on paint");   /* a cloak, moss and a worn hem have gaps */
            }
        }
        CHECK(faces <= plain * 6, "never more faces than before");
        was += plain * 6; now += faces;
        printf("  %-10s %2d boxes %3d faces -> %2d parts %2d faces\n", mob_name(m.kind), plain, plain * 6, l.n, faces);
        m.b.vz = 900; m.b.z = 1000;                          /* a quarter of a stride */
        skin_look(&m, &w);
        for (n = j = 0; j < l.n; j++) n += w.p[j].b.z0 != l.p[j].b.z0;
        CHECK(n == LOOK[k].legs, "all its legs step");
        if (LOOK[k].legs == 2) {                             /* and the plain boxes' too, with no leg cut in two */
            const MobBox *go;
            MobBox still[24];
            memcpy(still, bx, sizeof(MobBox) * (size_t)plain);
            CHECK(mob_model(&m, &go, &scale) == plain, "as many boxes walking");
            for (n = j = 0; j < plain; j++) n += go[j].z0 != still[j].z0;
            CHECK(n == 2, "both legs of the plain one step");
        }
        m.hurt = 5;
        skin_look(&m, &w);
        CHECK(w.flash == 1, "a hit shows");
    }
    {
        Mob m;
        SkinLook l;
        memset(&m, 0, sizeof(m));
        m.kind = MOB_WOLF;
        for (i = 0; i < 8; i++) { m.extra = (uint8_t)(i << 4); skin_look(&m, &l); CHECK(l.kind < skin_kinds(l.skin), "any coat number has colours"); }
        m.kind = MOB_SHEEP; m.extra = 11 << 4;
        skin_look(&m, &l);
        CHECK(l.dye != 0x7FFF && l.p[0].wool && !l.p[1].wool, "a dyed sheep's wool takes the dye, its face doesn't");
        m.kind = MOB_BOAT;
        CHECK(!skin_look(&m, &l), "boats stay as they are");
    }
    CHECK(sum == SKIN_PIN, "the painted pictures");
    printf("  1.9.8 painted creatures ok: %d pictures, %d sets of colours, faces %d -> %d, checksum %08X\n", SKIN_N, sets, was, now, (unsigned)sum);
}

/* 1.9.8, build 4: the five materials, what each mines, the saw, the shovel, shears on crops, armor, clothes, the crown and flares */
static void test_gear198(void)
{
    static const item_t TOOL[5][4] = {
        { I_WOOD_PICK, I_WOOD_SAW, I_WOOD_SHOVEL, I_WOOD_SWORD }, { I_COPPER_PICK, I_COPPER_SAW, I_COPPER_SHOVEL, I_COPPER_SWORD },
        { I_IRON_PICK, I_IRON_SAW, I_IRON_SHOVEL, I_IRON_SWORD }, { I_TUNGSTEN_PICK, I_TUNGSTEN_SAW, I_TUNGSTEN_SHOVEL, I_TUNGSTEN_SWORD },
        { I_DIAMOND_PICK, I_DIAMOND_SAW, I_DIAMOND_SHOVEL, I_DIAMOND_SWORD } };
    static const item_t MAT[5] = { B_PLANKS, I_COPPER_INGOT, I_IRON_INGOT, I_TUNGSTEN_INGOT, I_DIAMOND };
    static const struct { bid_t b; uint8_t tier; } GATE[] = {
        { B_STONE, 1 }, { B_COAL_ORE, 1 }, { B_COPPER_ORE, 1 }, { B_IRON_ORE, 2 }, { B_LAPIS_ORE, 2 }, { B_AMETHYST_BLOCK, 2 }, { B_DEEPSLATE, 2 },
        { B_SHALE_COAL_ORE, 2 }, { B_SHALE_COPPER_ORE, 2 }, { B_SHALE_IRON_ORE, 2 }, { B_GOLD_ORE, 3 }, { B_SHALE_GOLD_ORE, 3 }, { B_EMERALD_ORE, 3 },
        { B_RUBY_ORE, 3 }, { B_TUNGSTEN_ORE, 3 }, { B_DIAMOND_ORE, 4 }, { B_SHALE_DIAMOND_ORE, 4 }, { B_OBSIDIAN, 4 } };
    World *w = new_world(2, 6000);
    Sim s;
    SimIn in;
    int i, k, m, n, ok, ev, stages = 0;
    world_reset(w, 4242, NULL);
    fill(w);
    for (i = 0; i < 24 * 24; i++) for (k = 100; k < 140; k++) world_set(w, i % 24 - 4, k, i / 24 - 4, k == 100 ? B_STONE : B_AIR);
    for (n = 0, ok = 1; n < (int)(sizeof(GATE) / sizeof(GATE[0])); n++) {
        if (BLOCKS[GATE[n].b].tool != TOOL_PICK || BLOCKS[GATE[n].b].tier != GATE[n].tier) { ok = 0; printf("  %s is tier %d\n", BLOCKS[GATE[n].b].name, BLOCKS[GATE[n].b].tier); }
    }
    CHECK(ok, "1.9.8: wood, copper, iron, tungsten, diamond: each ore needs the step before it");
    for (m = 0, ok = 1; m < 5; m++) for (k = 0; k < 4; k++) {
        const ItemInfo *t = item_info(TOOL[m][k]);
        int r = recipe_of(TOOL[m][k]);
        item_t mat = 0;
        ok &= t->tier == m + 1 && r >= 0 && RECIPES[r].in[0] == MAT[m] && RECIPES[r].in[1] == I_STICK && repair_info(TOOL[m][k], &mat) == (k < 2 ? 2 : 1) && mat == MAT[m];
        if (m && k < 3) ok &= t->speed > item_info(TOOL[m - 1][k])->speed;
    }
    CHECK(ok && item_info(I_WOOD_PICK)->burn && !item_info(I_COPPER_PICK)->burn, "1.9.8: twenty tools, each faster than the last material's, made and mended with their own");
    CHECK(item_from_name("stone_pickaxe") < 0 && item_from_name("golden_sword") < 0 && item_from_name("iron_hoe") < 0 && item_from_name("iron_axe") < 0
          && item_from_name("chainmail_helmet") < 0 && item_from_name("golden_chestplate") < 0 && item_from_name("gunpowder") < 0, "1.9.8: stone and gold tools, hoes, axes, chain and gold armor are gone");
    for (i = I_STICK, ok = 1; i < I_END; i++) for (k = i + 1; k < I_END; k++) ok &= strcmp(item_id_name((item_t)i), item_id_name((item_t)k)) != 0;
    CHECK(ok, "1.9.8: no two items share a saved name");

    /* a wooden pickaxe gets copper, not iron; copper gets iron; tungsten gets diamond */
    sim_init(&s, 0); s.time = 1000; memset(&in, 0, sizeof(in));
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(5) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    {
        static const struct { item_t tool; bid_t ore; item_t gives; int got; } DIG[] = {
            { I_WOOD_PICK, B_COPPER_ORE, I_RAW_COPPER, 1 }, { I_WOOD_PICK, B_IRON_ORE, I_RAW_IRON, 0 }, { I_COPPER_PICK, B_IRON_ORE, I_RAW_IRON, 1 },
            { I_COPPER_PICK, B_TUNGSTEN_ORE, I_RAW_TUNGSTEN, 0 }, { I_IRON_PICK, B_TUNGSTEN_ORE, I_RAW_TUNGSTEN, 1 }, { I_IRON_PICK, B_DIAMOND_ORE, I_DIAMOND, 0 },
            { I_TUNGSTEN_PICK, B_DIAMOND_ORE, I_DIAMOND, 1 }, { I_IRON_PICK, B_RUBY_ORE, I_RUBY, 1 } };
        for (n = 0, ok = 1; n < 8; n++) {
            memset(s.drop, 0, sizeof(s.drop)); memset(&s.who[0].inv, 0, sizeof(s.who[0].inv)); memset(s.mob, 0, sizeof(s.mob));
            s.who[0].inv.s[0].item = DIG[n].tool; s.who[0].inv.s[0].count = 1;
            s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(5) + 2048;
            world_set(w, 8, 101, 7, DIG[n].ore);
            for (i = 0; i < 1500 && world_get(w, 8, 101, 7) != B_AIR; i++) dig_out(w, &s, &in, 8, 101, 7);
            k = count_item(&s, DIG[n].gives);
            if ((k > 0) != DIG[n].got) { ok = 0; printf("  dig %d gave %d\n", n, k); }
        }
        CHECK(ok, "1.9.8: the mining order holds in play");
    }

    /* swords 20 to 40; the saw hits no harder than the other tools */
    CHECK(SWORD_HURT + SWORD_STEP * TIER_WOOD == 20 && SWORD_HURT + SWORD_STEP * TIER_DIAMOND == 40, "1.9.8: swords hit for 20 to 40");

    /* the shovel: rough ground, tilling, a path, and a campfire put out */
    memset(s.drop, 0, sizeof(s.drop)); memset(&s.who[0].inv, 0, sizeof(s.who[0].inv));
    s.who[0].ach_n = 0;
    world_set(w, 7, 100, 6, B_COARSE_DIRT);
    use_on(w, &s, &in, I_WOOD_SHOVEL, 7, 100, 6); ok = world_get(w, 7, 100, 6) == B_DIRT;
    use_on(w, &s, &in, I_WOOD_SHOVEL, 7, 100, 6); ok &= state_base(world_get(w, 7, 100, 6)) == B_FARMLAND;
    in.down = 1; world_set(w, 7, 100, 6, B_GRASS);
    use_on(w, &s, &in, I_WOOD_SHOVEL, 7, 100, 6); ok &= world_get(w, 7, 100, 6) == B_DIRT_PATH;
    in.down = 0;
    CHECK(ok, "1.9.8: a shovel loosens, tills, and sneaking makes a path");
    world_set(w, 7, 100, 6, B_STONE); world_set(w, 7, 101, 6, B_CAMPFIRE);
    s.who[0].has_bed = 0;
    use_on(w, &s, &in, I_COPPER_SHOVEL, 7, 101, 6);
    CHECK(world_get(w, 7, 101, 6) == B_CAMPFIRE_OUT && !s.who[0].has_bed, "1.9.8: a shovel puts a campfire out");
    world_set(w, 7, 101, 6, B_AIR);

    /* shears cut ripe wheat and cocoa and leave them planted; unripe wheat is left alone */
    memset(s.drop, 0, sizeof(s.drop));
    world_set(w, 7, 100, 6, B_FARMLAND); world_set(w, 7, 101, 6, (bid_t)state_with(B_WHEAT, "age=7"));
    use_on(w, &s, &in, I_SHEARS, 7, 101, 6);
    ok = state_base(world_get(w, 7, 101, 6)) == B_WHEAT && !BLOCKS[world_get(w, 7, 101, 6)].level && count_item(&s, I_WHEAT) == 1;
    world_set(w, 7, 101, 6, (bid_t)state_with(B_WHEAT, "age=3"));
    use_on(w, &s, &in, I_SHEARS, 7, 101, 6);
    ok &= BLOCKS[world_get(w, 7, 101, 6)].level >= 3;
    CHECK(ok, "1.9.8: shears harvest ripe wheat and replant it");
    world_set(w, 7, 101, 6, B_AIR); world_set(w, 7, 100, 6, B_STONE);

    /* armor: 20 a material, clothes and the crown */
    for (m = 0, ok = 1; m < 6; m++) {
        for (i = 0; i < ARMOR_N; i++) { s.who[0].armor[i].item = (item_t)(I_LEATHER_HELMET + m * 4 + i); s.who[0].armor[i].count = 1; s.who[0].armor[i].used = 0; ok &= recipe_of(s.who[0].armor[i].item) >= 0; }
        if (sim_armor(&s.who[0]) != m * 20) { ok = 0; printf("  set %d guards %d\n", m, sim_armor(&s.who[0])); }
        s.who[0].health = 100; s.who[0].armor_carry = 0; sim_hurt(&s, &s.who[0], 50, HURT_MOB + MOB_ZOMBIE);
        ok &= s.who[0].health == 100 - 50 * (125 - m * 20) / 125 && (m ? s.who[0].armor[1].used > 0 : !s.who[0].armor[1].used);
    }
    CHECK(ok, "1.9.8: leather guards nothing and never wears; wood to diamond guard 20 to 100");
    memset(s.who[0].armor, 0, sizeof(s.who[0].armor));
    s.who[0].armor[0].item = I_GOLD_CROWN; s.who[0].armor[0].count = 1;
    CHECK(sim_armor(&s.who[0]) == 3 && recipe_of(I_GOLD_CROWN) >= 0, "1.9.8: a gold crown guards as a wooden helmet does");
    for (i = 0; i < item_info(I_COPPER_CHEST)->uses; i++) {
        Slot c;
        c.item = I_COPPER_CHEST; c.count = 1; c.pad = 0; c.used = (uint16_t)i;
        if (copper_stage(&c) != stages) { stages++; ok &= copper_stage(&c) == stages; }
    }
    CHECK(ok && stages == 3, "1.9.8: copper armor turns green in three steps as it wears");
    memset(s.who[0].armor, 0, sizeof(s.who[0].armor));

    /* a flare goes up, hangs, burns out, and takes one from the stack */
    memset(&s.who[0].inv, 0, sizeof(s.who[0].inv)); memset(s.arrow, 0, sizeof(s.arrow));
    s.who[0].inv.s[0].item = I_FLARE; s.who[0].inv.s[0].count = 2;
    s.who[0].pl.pitch = 0; in.pitch = 0; in.sel = 0; in.press = SIM_PLACE;
    ev = (int)sim_step(w, &s, &in); in.press = 0;
    for (i = 0, k = -1; i < ARROW_MAX; i++) if (s.arrow[i].age && s.arrow[i].from == ARROW_FLARE) k = i;
    ok = (ev & SIM_EV_SHOT) && k >= 0 && s.who[0].inv.s[0].count == 1;
    if (k >= 0) {
        for (i = 0; i < 100; i++) { memset(s.mob, 0, sizeof(s.mob)); sim_step(w, &s, &in); }
        n = fx_floor(s.arrow[k].y) - 101;
        ok &= s.arrow[k].pad == 1 && n >= 16 && n <= 36;
        for (i = 0; i < FLARE_TICKS; i++) { memset(s.mob, 0, sizeof(s.mob)); sim_step(w, &s, &in); }
        ok &= !s.arrow[k].age;
        printf("  1.9.8 flare: hangs %d blocks up, burns out\n", n);
    }
    CHECK(ok, "1.9.8: a signal flare rises, hangs and burns out");
    for (k = 1, n = 0; k < B_COUNT; k++) n += BLOCKS[k].id_name != NULL;
    printf("  1.9.8 gear: %d items, %d block kinds, %d of %d states\n", I_END - I_STICK, n, STATE_COUNT, STATE_MAX);
    free(w);
}

/* 1.9.8: room for more kinds: states found by name and by their properties, the numbers left, every item in a save at
 * once, and statistics for every block and item, kept by name */
static void test_room198(void)
{
    static Stats a, b;
    static Sim s, t;
    static Save sv;
    WorldMeta m;
    World *w = new_world(2, 6000);
    int i, bad = 0, n = 0, k = 0;
    FILE *f;
    registry_init();
    for (i = 0; i < STATE_COUNT; i++)
        if (BLOCKS[i].props) bad += state_with((bid_t)state_base((bid_t)i), BLOCKS[i].props) != i;
    CHECK(!bad, "each state is found from its block and its properties");
    CHECK(state_with(B_LOG, "axis=q") == B_LOG && state_with(B_STONE, "axis=x") == B_STONE, "properties a block hasn't give the block");
    CHECK(state_from_name("oak_log") == -1 && state_from_name("oak_log[axis=x") == -1 && state_from_name("oak_log[]") == -1
          && state_from_name("") == -1 && state_from_name("[") == -1 && state_from_name("stone[axis=x]") == -1
          && state_from_name("oak_logs[axis=x]") == -1 && state_from_name("air") == B_AIR && state_from_name("stone") == B_STONE,
          "only whole names are known");
    {   /* the highest pictures there can be, on merged ground, thin snow, stairs and grass: the same faces, corners and view
         * tests as with the usual ones, and only the picture's number differs */
        static const bid_t B[4] = { B_STONE, B_SNOW_LAYER, B_COBBLE_STAIRS, B_TALL_GRASS };
        static Quad was[4096], now[4096];
        BlockInfo keep[4];
        int nq[2] = { 0, 0 }, pass, wrong = 0, high = 0, x, z, f2;
        World *v = new_world(2, 6000);
        Frustum fr;
        for (i = 0; i < 4; i++) keep[i] = BLOCKS[B[i]];
        for (pass = 0; pass < 2; pass++) {
            const MeshChunk *c;
            Column *col;
            if (pass) for (i = 0; i < 4; i++) for (f2 = 0; f2 < 6; f2++) BLOCKS[B[i]].tex[f2] = (uint16_t)(TEX_MAX - 1 - i);
            world_reset(v, 5, NULL);
            fill(v);
            for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
                world_set(v, x, 112, z, B_STONE);
                world_set(v, x, 113, z, x < 8 ? B_SNOW_LAYER : x < 10 ? B_COBBLE_STAIRS : x < 12 ? B_TALL_GRASS : B_AIR);
            }
            col = world_column(v, 0, 0);
            mesh_section(v, col, 7);
            for (c = col->sec[7]->mesh; c; c = c->next) for (i = 0; i < c->n && nq[pass] < 4096; i++) (pass ? now : was)[nq[pass]++] = c->q[i];
        }
        view_set(&fr, 3000, -2000, 4096, 3072);
        for (i = 0; i < nq[0]; i++) {
            uint8_t p0[4][3], p1[4][3], u0[4][2], u1[4][2];
            const Quad *a0 = &was[i], *a1 = &now[i];
            quad_corners(a0, p0, u0); quad_corners(a1, p1, u1);
            wrong += memcmp(p0, p1, sizeof(p0)) || memcmp(u0, u1, sizeof(u0)) || a0->light != a1->light || a0->face != a1->face
                  || quad_within(a0, FXI(-9), FXI(-3), FXI(5), 12) != quad_within(a1, FXI(-9), FXI(-3), FXI(5), 12)
                  || quad_in_view(&fr, a0, FXI(-9), FXI(-3), FXI(5)) != quad_in_view(&fr, a1, FXI(-9), FXI(-3), FXI(5));
            high += QUAD_TEX(a1) >= TEX_MAX - 4;
        }
        for (i = 0; i < 4; i++) BLOCKS[B[i]] = keep[i];
        printf("  room: %d faces with pictures up to %d\n", high, TEX_MAX - 1);
        CHECK(nq[0] == nq[1] && nq[0] > 40 && high == nq[1] && !wrong, "pictures up to the last number are meshed and drawn as the low ones are");
        free(v);
    }
    CHECK(STATE_MAX - STATE_COUNT >= 256 && I_STICK - B_COUNT >= 64, "room left for kinds (raise STATE_MAX, or I_STICK, in core.h)");
    CHECK(TEX_MAX - T_COUNT >= 64, "room left for pictures (an 11th bit fits in x, y or z of a Quad)");
    printf("  room: %d states of %d, %d blocks of %d, %d pictures of %d, %d kinds of item\n", STATE_COUNT, STATE_MAX, B_COUNT,
           I_STICK, T_COUNT, TEX_MAX, STAT_ITEMS - 1);

    /* every item there is, in chests, saved and opened again */
    CHECK(system("rm -rf build/t_room198") == 0, "clear");
    mkdir("build/t_room198", 0777);
    memset(&m, 0, sizeof(m)); m.seed = 5; strcpy(m.name, "Room");
    CHECK(save_create(&sv, "build/t_room198", &m), "a world for the items");
    world_reset(w, 5, &sv);
    fill(w);
    sim_init(&s, 0);
    for (i = 1; i < STAT_ITEMS; i++) {
        BlockEnt *e = &s.ent[k];
        if (!n) { memset(e, 0, sizeof(*e)); e->kind = ENT_CHEST; e->x = k & 7; e->y = 100; e->z = k >> 3; }
        e->s[n].item = STAT_ITEM(i); e->s[n].count = 1;
        if (++n == CHEST_N) { n = 0; k++; }
    }
    CHECK(save_checkpoint(&sv, w, &s) && save_open(&sv, "build/t_room198"), "saved and opened");
    t = sv.sim;
    for (i = 0, bad = 0; i <= k; i++) for (n = 0; n < CHEST_N; n++) {
        item_t was = s.ent[i].s[n].item, now = t.ent[i].s[n].item;
        bad += was != now && strcmp(item_id_name(was), item_id_name(now));   /* the crop comes back as the item wheat */
    }
    CHECK(!bad, "every kind of item at once comes back from a save");

    /* statistics: every slot there and back, in a file that names things */
    for (i = 1, bad = 0; i < STAT_ITEMS; i++) bad += STAT_SLOT(STAT_ITEM(i)) != i;
    CHECK(!bad && !STAT_SLOT(I_END) && !STAT_SLOT(I_STICK - 1), "statistics have a place for each item");
    memset(&a, 0, sizeof(a));
    for (i = 1; i < STAT_BLOCKS; i++) a.mined[i] = (uint32_t)i;
    for (i = 1; i < STAT_ITEMS; i++) if (item_from_name(item_id_name(STAT_ITEM(i))) == STAT_ITEM(i)) a.crafted[i] = a.used[i] = a.broken[i] = (uint32_t)i * 3;
    a.kills[MOB_PIG] = 4;
    CHECK(stats_save(&a, "build/t_room198/s.txt") && stats_load(&b, "build/t_room198/s.txt"), "statistics written and read");
    CHECK(!memcmp(a.mined, b.mined, sizeof(a.mined)) && !memcmp(a.crafted, b.crafted, sizeof(a.crafted)) && !memcmp(a.used, b.used, sizeof(a.used))
          && !memcmp(a.broken, b.broken, sizeof(a.broken)) && b.kills[MOB_PIG] == 4, "every block and item keeps its count");
    f = fopen("build/t_room198/old.txt", "w");
    CHECK(f != NULL, "an older file");
    if (f) { fputs("voxel-x stats 1\nmined.1=7\nmined.99999=1\ncrafted.5=2\nmined.no_such=3\nused.no_such=3\n", f); fclose(f); }
    CHECK(stats_load(&b, "build/t_room198/old.txt") && b.mined[B_STONE] == 7 && b.crafted[B_PLANKS] == 2 && !b.mined[0] && !b.used[0],
          "an older file's block numbers still count; unknown names are skipped");
}


/* 1.9.8: the Ghost and the Revenant Raider: what warns you, and each way out of it */
static void test_own198(void)
{
    static Sim s;
    static uint8_t px[SKIN_W * SKIN_H];
    World *w = new_world(2, 6000);
    SimIn in;
    SkinLook l;
    int i, k, wail = -1, flame = -1, hit = -1, high = 0, calm = -1, up = -1, miss = -1;
    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    memset(&in, 0, sizeof(in));

    /* the Ghost: a second's wail, one slow flame that hurts once and breaks nothing */
    sim_init(&s, 0);
    s.time = 1000; s.rules[RULE_MONSTERS] = 0;
    s.who[0].pl.x = FXI(-3) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    put_mob(&s, 0, MOB_GHAST, 50, FXI(-3) + 2048, FXI(104), FXI(12));
    CHECK(mob_width(&s.mob[0]) * 2 < FX_ONE && mob_height(&s.mob[0]) == FXI(2), "a Ghost is 1 x 2");
    for (i = -8; i < 8; i++) for (k = -8; k < 8; k++) high += world_get(w, i, 100, k) == B_AIR;
    for (i = 0; i < 400 && hit < 0; i++) {
        sim_step(w, &s, &in);
        if (wail < 0 && GHOST_WAILS(&s.mob[0])) { wail = i; skin_look(&s.mob[0], &l); skin_pixels(l.skin, px); CHECK(l.p[l.n - 1].b.pad == 3, "the flame shows in its hands as it wails"); }
        for (k = 0; k < ARROW_MAX; k++) if (flame < 0 && s.arrow[k].age) flame = i;
        if (s.who[0].health < 100) hit = i;
    }
    CHECK(wail >= 0 && flame - wail == GHOST_WAIL && hit > flame + 10, "it wails a second, and its flame is slow");
    CHECK(s.who[0].health == 100 - FLAME_HURT && !s.who[0].burn && s.who[0].last_hurt == HURT_MOB + MOB_GHAST, "a soul flame hurts once and sets nobody alight");
    for (i = -8; i < 8; i++) for (k = -8; k < 8; k++) high -= world_get(w, i, 100, k) == B_AIR;
    CHECK(!high, "and breaks no blocks");
    CHECK(!strcmp(sim_death_text(HURT_MOB + MOB_GHAST), "A Ghost's soul flame got you") && !strcmp(mob_name(MOB_PIGMAN), "Revenant Raider"), "their names");
    s.who[0].health = 100;
    for (i = 0; i < 400; i++) { s.who[0].health = 100; sim_step(w, &s, &in); }
    CHECK(s.mob[0].health && s.mob[0].b.y < s.who[0].pl.y + FXI(2) && s.mob[0].b.z - s.who[0].pl.z < FXI(GHOST_NEAR + 2), "it comes near and low enough for a sword");
    /* a hit breaks the wail */
    s.mob[0].cool = 0; s.mob[0].hurt = 0;
    for (i = 0; i < 300 && !(s.mob[0].timer == 10); i++) { s.who[0].health = 100; sim_step(w, &s, &in); }
    s.mob[0].b.x = s.who[0].pl.x; s.mob[0].b.y = s.who[0].pl.y; s.mob[0].b.z = s.who[0].pl.z + FXI(2);
    memset(s.arrow, 0, sizeof(s.arrow));
    in.press = SIM_BREAK; sim_step(w, &s, &in); in.press = 0;
    CHECK(s.mob[0].health == 50 - HAND_HURT && !GHOST_WAILS(&s.mob[0]) && s.mob[0].cool, "a hit breaks its wail");
    for (i = 0; i < 20; i++) { sim_step(w, &s, &in); for (k = 0; k < ARROW_MAX; k++) CHECK(!s.arrow[k].age, "and no flame comes of it"); }
    /* behind a wall you are safe */
    sim_init(&s, 0);
    s.time = 1000; s.rules[RULE_MONSTERS] = 0;
    s.who[0].pl.x = FXI(-3) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    put_mob(&s, 0, MOB_GHAST, 50, FXI(-3) + 2048, FXI(101), FXI(6));
    for (i = 0; i < 100 && !GHOST_WAILS(&s.mob[0]); i++) sim_step(w, &s, &in);
    for (i = -9; i < 4; i++) for (k = 101; k < 108; k++) world_set(w, i, k, 3, B_STONE);
    for (i = 0; i < 40; i++) { sim_step(w, &s, &in); for (k = 0; k < ARROW_MAX; k++) CHECK(!s.arrow[k].age, "a wall between you: it lets nothing go"); }
    arena(w, 0);

    /* the Raider: lets you be, lifts its arm before a blow, and misses if you step back */
    sim_init(&s, 0);
    s.time = 1000; s.rules[RULE_MONSTERS] = 0;
    s.who[0].pl.x = FXI(-3) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(0) + 2048;
    put_mob(&s, 0, MOB_PIGMAN, 100, FXI(-3) + 2048, FXI(101), FXI(2));
    put_mob(&s, 1, MOB_PIGMAN, 100, FXI(3), FXI(101), FXI(6));
    put_mob(&s, 2, MOB_PIGMAN, 100, FXI(3), FXI(101), FXI(6 + RAIDER_CALL));
    for (i = 0; i < 100; i++) { s.mob[0].b.x = s.who[0].pl.x; s.mob[0].b.z = s.who[0].pl.z + FXI(2); s.mob[1].b.z = FXI(6); s.mob[2].b.z = FXI(6 + RAIDER_CALL); sim_step(w, &s, &in); }
    CHECK(s.who[0].health == 100 && !(s.mob[0].flags & MF_ANGRY), "a Raider lets you be");
    in.press = SIM_BREAK; sim_step(w, &s, &in); in.press = 0;
    CHECK((s.mob[0].flags & MF_ANGRY) && (s.mob[1].flags & MF_ANGRY) && !(s.mob[2].flags & MF_ANGRY), "hit one and those near join in, not the far one");
    memset(&s.mob[1], 0, sizeof(Mob) * 2);
    for (i = 0; i < 200 && s.who[0].health == 100; i++) { sim_step(w, &s, &in); if (up < 0 && RAIDER_LIFTS(&s.mob[0])) { up = i; skin_look(&s.mob[0], &l); } }
    CHECK(up >= 0 && i - 1 - up == RAIDER_SWING && s.who[0].health == 100 - 20, "its arm is up half a second before the blow");
    s.who[0].health = 100; s.who[0].pl.vx = s.who[0].pl.vz = 0;
    for (i = 0; i < 200 && miss < 0; i++) {
        sim_step(w, &s, &in);
        if (RAIDER_LIFTS(&s.mob[0])) s.who[0].pl.z = s.mob[0].b.z - FXI(2) - 1024;   /* a step back */
        if (RAIDER_OPEN(&s.mob[0])) miss = i;
    }
    CHECK(miss >= 0 && s.who[0].health == 100, "step back and it misses");
    s.mob[0].health = 100; s.mob[0].hurt = 0;
    CHECK(mob_attack(w, &s, &s.who[0], &(uint32_t){ 0 }) && s.mob[0].health == 100 - 2 * HAND_HURT, "off balance, a hit counts double");
    s.who[0].pl.z = FXI(-6); s.who[0].pl.x = FXI(-6);
    for (i = -14; i < 8; i++) for (k = 101; k < 105; k++) world_set(w, i, k, -3, B_STONE);
    for (i = 0; i < RAIDER_FORGET + 40 && calm < 0; i++) {
        s.mob[0].b.x = FXI(-3); s.mob[0].b.z = FXI(5); s.who[0].health = 100;
        sim_step(w, &s, &in);
        if (!(s.mob[0].flags & MF_ANGRY)) calm = i;
    }
    CHECK(calm >= RAIDER_FORGET - 20, "out of its sight for 15 seconds, it forgets");
    printf("  1.9.8 the Ghost and the Raider ok: wail %d ticks, flame lands after %d, arm up %d, forgets after %d\n", flame - wail, hit - flame, RAIDER_SWING, calm);
    free(w);
}

/* ---- 1.9.8: faults that block games of this kind are known for, each made to happen here and then mended ---- */
static void known_floor(World *w, Sim *s, SimIn *in)     /* a stone floor at y 100 with 39 of air over it, the player in its middle */
{
    int i, k;
    for (i = 0; i < 24 * 24; i++) for (k = 100; k < 140; k++) world_set(w, i % 24 - 4, k, i / 24 - 4, k == 100 ? B_STONE : B_AIR);
    sim_init(s, 0);
    s->time = 1000;
    memset(in, 0, sizeof(*in));
    s->who[0].pl.x = FXI(8) + 2048; s->who[0].pl.y = FXI(101); s->who[0].pl.z = FXI(8) + 2048; s->who[0].fall_top = s->who[0].pl.y;
}
static uint32_t known_step(World *w, Sim *s, const SimIn *in, int n)   /* with no creatures about */
{
    uint32_t ev = 0;
    while (n-- > 0) { memset(s->mob, 0, sizeof(s->mob)); ev |= sim_step(w, s, in); }
    return ev;
}

static void test_known198(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    int i, k, n, ok;
    world_reset(w, 4242, NULL);
    fill(w);

    /* a fast fall into a pool a block deep: it reached the floor in one tick and hurt as stone does */
    for (n = 0, ok = 1; n < 30; n++) {
        for (k = 0; k < 2; k++) {
            known_floor(w, &s, &in);
            world_set(w, 8, 101, 8, k ? B_POWDER_SNOW : B_WATER);
            s.who[0].pl.y = FXI(108 + n) + 137 * n; s.who[0].fall_top = s.who[0].pl.y;
            for (i = 0; i < 90; i++) { s.nticks = 0; known_step(w, &s, &in, 1); if (s.who[0].health < 100) ok = 0; }
            if (s.who[0].pl.y >= FXI(102)) ok = 0;
        }
        known_floor(w, &s, &in);
        world_set(w, 12, 101, 12, B_WATER);
        put_mob(&s, 0, MOB_COW, 100, FXI(12) + 2048, FXI(108 + n) + 137 * n, FXI(12) + 2048);
        for (i = 0; i < 60; i++) { s.nticks = 0; sim_step(w, &s, &in); }
        if (s.mob[0].kind != MOB_COW || s.mob[0].health < 100) ok = 0;
    }
    CHECK(ok, "1.9.8: a fall into water or powder snow a block deep never hurts, from any height");
    known_floor(w, &s, &in);
    s.who[0].pl.y = FXI(111); s.who[0].fall_top = s.who[0].pl.y;
    known_step(w, &s, &in, 60);
    CHECK(s.who[0].health < 100, "1.9.8: the same fall onto stone does");

    /* a door shut on you, or a tree or sand come down on you: you can walk out of it, though not on into the next wall */
    for (n = 0, ok = 1; n < 12; n++) {
        static const int8_t D[4][2] = { { 0, 1 }, { 1, 0 }, { 0, -1 }, { -1, 0 } };
        int d = n % 4, what = n / 4, wall = n % 2;
        fx32 far;
        known_floor(w, &s, &in);
        if (wall) for (i = 0; i < 25; i++) if (i % 5 == 0 || i % 5 == 4 || i < 5 || i >= 20) for (k = 101; k < 104; k++) world_set(w, 6 + i % 5, k, 6 + i / 5, B_STONE);
        if (what == 0) for (k = 0; k < 2; k++) world_set(w, 8, 101 + k, 8, (bid_t)state_with(B_DOOR, k ? "facing=south,half=upper,open=true" : "facing=south,half=lower,open=true"));
        s.who[0].pl.x = FXI(8) + 2300; s.who[0].pl.z = FXI(8) + 1300;
        known_step(w, &s, &in, 2);
        if (!player_box_free(w, s.who[0].pl.x, s.who[0].pl.y, s.who[0].pl.z)) ok = 0;
        if (what == 0) rs_door_set(w, &s, 8, 101, 8, 0, 0);
        else for (k = 0; k < 2; k++) world_set(w, 8, 101 + k, 8, what == 1 ? B_LOG : B_SAND);
        if (player_box_free(w, s.who[0].pl.x, s.who[0].pl.y, s.who[0].pl.z)) ok = 0;
        in.yaw = (uint16_t)(d * 16384); in.fwd = 1;
        known_step(w, &s, &in, 30);
        far = D[d][0] ? (s.who[0].pl.x - FXI(8) - 2300) * D[d][0] : (s.who[0].pl.z - FXI(8) - 1300) * D[d][1];
        if (far < FX_ONE || !player_box_free(w, s.who[0].pl.x, s.who[0].pl.y, s.who[0].pl.z) || s.who[0].pl.y != FXI(101)) ok = 0;
        if (wall && (s.who[0].pl.x < FXI(7) || s.who[0].pl.x > FXI(10) || s.who[0].pl.z < FXI(7) || s.who[0].pl.z > FXI(10))) ok = 0;
        if (!ok) { printf("  shut in: case %d went %d, at %d %d %d\n", n, (int)far, (int)s.who[0].pl.x, (int)s.who[0].pl.y, (int)s.who[0].pl.z); break; }
    }
    CHECK(ok, "1.9.8: a door, a tree or sand that lands on you lets you walk out");

    /* a door aimed past a slab, a torch or a sign went into their cell and they were gone; over grass and snow it still goes */
    {
        static const struct { bid_t in; int up, goes; } R[] = { { B_STONE_SLAB, 0, 0 }, { B_TORCH, 0, 0 }, { B_SIGN, 0, 0 }, { B_TORCH, 1, 0 }, { B_ROSE, 1, 0 },
                                                               { B_TALL_GRASS, 0, 1 }, { B_SNOW_LAYER, 0, 1 }, { B_AIR, 0, 1 } };
        for (n = 0, ok = 1; n < (int)(sizeof(R) / sizeof(R[0])); n++) {
            RayHit r;
            known_floor(w, &s, &in);
            for (i = 0; i < 3; i++) for (k = 101; k < 104; k++) world_set(w, 7 + i, k, 11, B_STONE);
            world_set(w, 8, 101 + R[n].up, 10, R[n].in);
            s.who[0].inv.s[0].item = B_DOOR; s.who[0].inv.s[0].count = 1; in.sel = 0;
            for (i = -14000, k = 0; i < 4000 && !k; i += 50) {       /* aim at the lower part of the wall behind */
                s.who[0].pl.yaw = 0; s.who[0].pl.pitch = (int16_t)i;
                r = player_raycast(w, &s.who[0].pl);
                k = r.hit && r.z == 11 && r.py == 101 && r.pz == 10;
                in.pitch = (int16_t)i;
            }
            if (!k) { printf("  door case %d: no aim\n", n); ok = 0; continue; }
            in.press = SIM_PLACE; known_step(w, &s, &in, 1); in.press = 0;
            k = state_base(world_get(w, 8, 101, 10)) == B_DOOR && state_base(world_get(w, 8, 102, 10)) == B_DOOR;
            if (k != R[n].goes || s.who[0].inv.s[0].count != !k || (!k && world_get(w, 8, 101 + R[n].up, 10) != R[n].in)) { printf("  door case %d: %d\n", n, k); ok = 0; }
        }
        CHECK(ok, "1.9.8: a door never takes the place of a slab, a torch, a sign or a flower");
    }

    /* what three full chests held stays on the ground, kept through a save; what you left far off waits, unaged; with no
     * room left the far one goes, not the one at your feet */
    known_floor(w, &s, &in);
    s.who[0].pl.x = FXI(-3) + 2048; s.who[0].pl.z = FXI(-3) + 2048;
    known_step(w, &s, &in, 1);
    sim_drop_item(&s, FXI(300), FXI(80), FXI(300), I_DIAMOND, 1);
    for (i = 0; i < 81; i++) {
        Slot q;
        memset(&q, 0, sizeof(q));
        q.item = I_WOOD_PICK; q.count = 1; q.used = (uint16_t)(i + 1);
        sim_drop_slot(&s, FXI(2 + i % 9) + 2048, FXI(101), FXI(2 + i / 9) + 2048, &q);
    }
    known_step(w, &s, &in, 200);
    for (i = 0, k = 0, n = -1; i < DROP_MAX; i++) { k += s.drop[i].k.count && s.drop[i].k.item == I_WOOD_PICK; if (s.drop[i].k.count && s.drop[i].k.item == I_DIAMOND) n = i; }
    CHECK(k == 81 && n >= 0 && !s.drop[n].age, "1.9.8: 81 stacks lie on the ground, and a thing far away does not grow old");
    {
        static Save sv;
        WorldMeta m;
        memset(&m, 0, sizeof(m)); m.seed = 4242; strcpy(m.name, "Drops");
        CHECK(system("rm -rf build/t_drops198") == 0, "clear");
        mkdir("build/t_drops198", 0777);
        ok = save_create(&sv, "build/t_drops198", &m) && save_checkpoint(&sv, w, &s) && save_open(&sv, "build/t_drops198");
        for (i = 0, k = 0; i < DROP_MAX; i++) k += sv.sim.drop[i].k.count != 0;
        CHECK(ok && k == 82, "1.9.8: and all of them are in the save");
    }
    for (i = 0; i < ow_dsi_drops - 82; i++) sim_drop_item(&s, FXI(2 + i % 12) + 2048, FXI(110 + 2 * (i / 12)), FXI(14), I_STICK, 64);
    for (i = 0, k = 0; i < DROP_MAX; i++) k += s.drop[i].k.count != 0;
    ok = k == ow_dsi_drops;
    sim_drop_item(&s, FXI(12), FXI(101), FXI(3), I_GOLD_INGOT, 1);
    CHECK(ok && !count_item(&s, I_DIAMOND) && count_item(&s, I_GOLD_INGOT) == 1 && count_item(&s, I_WOOD_PICK) == 81, "1.9.8: with no room left, the one far away goes first");

    /* an item buried by a block under a thick ceiling comes out beside it, not on the roof */
    known_floor(w, &s, &in);
    s.who[0].pl.x = FXI(1) + 2048; s.who[0].pl.z = FXI(1) + 2048;
    for (i = 0; i < 6; i++) for (k = 0; k < 9; k++) world_set(w, 7 + k % 3, 102 + i, 11 + k / 3, B_STONE);
    sim_drop_item(&s, FXI(8) + 3000, FXI(101), FXI(12) + 2048, I_STICK, 1);
    known_step(w, &s, &in, 15);
    world_set(w, 8, 101, 12, B_STONE);
    known_step(w, &s, &in, 40);
    CHECK(s.drop[0].k.count && s.drop[0].y == FXI(101) && fx_floor(s.drop[0].x) == 9 && fx_floor(s.drop[0].z) == 12, "1.9.8: a buried item comes out at the open side");
    world_set(w, 9, 101, 12, B_STONE); world_set(w, 9, 102, 12, B_AIR);
    known_step(w, &s, &in, 5);
    CHECK(s.drop[0].k.count && s.drop[0].y == FXI(102) && fx_floor(s.drop[0].x) == 9, "1.9.8: with room above, on top as before");

    /* 512 updates left waiting in far places: sand still falls and water still runs where you are */
    known_floor(w, &s, &in);
    known_step(w, &s, &in, 1);
    s.nticks = 0;
    for (i = 0; i < TICK_MAX; i++) { s.tick[i].x = 1000 + i; s.tick[i].y = 50; s.tick[i].z = 0; s.tick[i].wait = 0; }
    s.nticks = TICK_MAX;
    world_set(w, 12, 105, 12, B_SAND); world_set(w, 12, 104, 12, B_STONE);
    sim_set_block(w, &s, 12, 104, 12, B_AIR);
    sim_set_block(w, &s, 4, 101, 12, B_WATER);
    known_step(w, &s, &in, 60);
    CHECK(world_get(w, 12, 101, 12) == B_SAND && BLOCKS[world_get(w, 6, 101, 12)].liquid == LIQ_WATER && s.nticks <= TICK_MAX && s.nticks > TICK_MAX / 2,
          "1.9.8: updates waiting far away never stop the ones near you");

    /* another tool half way through a block: it starts over at its own speed */
    known_floor(w, &s, &in);
    world_set(w, 8, 102, 10, B_STONE);
    s.who[0].inv.s[0].item = I_DIAMOND_PICK; s.who[0].inv.s[0].count = 1;
    in.held = SIM_BREAK;
    known_step(w, &s, &in, 2);
    in.sel = 1;
    known_step(w, &s, &in, 20);
    CHECK(world_get(w, 8, 102, 10) == B_STONE && s.who[0].dig_need > 30 && s.who[0].dig == 20, "1.9.8: a pickaxe's speed doesn't stay with an empty hand");
    in.held = 0;

    /* a house built over the world's spawn: back to life on top of what stands there, not inside it */
    known_floor(w, &s, &in);
    s.spawn_x = 8; s.spawn_y = 101; s.spawn_z = 8;
    for (k = 101; k < 106; k++) for (i = 0; i < 9; i++) world_set(w, 7 + i % 3, k, 7 + i / 3, B_STONE);
    s.who[0].pl.x = FXI(2); s.who[0].pl.z = FXI(2);
    s.who[0].health = 0;
    known_step(w, &s, &in, 30);
    CHECK(s.who[0].health == 100 && s.who[0].pl.y == FXI(106) && player_box_free(w, s.who[0].pl.x, s.who[0].pl.y, s.who[0].pl.z), "1.9.8: the spawn built over, you come back on top");

    /* sugar cane below y 0 stops at three as well */
    {
        World *t = new_world(2, 6000);
        world_set_height(t, TALL_Y0, TALL_HEIGHT);
        fill(t);
        sim_init(&s, 0);
        s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(-40); s.who[0].pl.z = FXI(8) + 2048; s.who[0].fall_top = s.who[0].pl.y;
        memset(&in, 0, sizeof(in));
        world_set(t, 8, -41, 8, B_STONE);
        for (k = 0; k < 8; k++) for (i = 0; i < 9; i++) world_set(t, 7 + i % 3, -40 + k, 7 + i / 3, B_AIR);
        for (k = 0; k < 24; k++) world_set(t, 10, -40 + k, 8, k ? B_AIR : B_SAND);
        world_set(t, 11, -40, 8, B_WATER); world_set(t, 10, -41, 8, B_STONE); world_set(t, 11, -41, 8, B_STONE);
        for (k = 1; k < 4; k++) world_set(t, 10, -40 + k, 8, B_SUGAR_CANE);
        for (i = 0; i < 40000 && world_get(t, 10, -36, 8) == B_AIR; i++) { s.nticks = 0; s.who[0].pl.y = FXI(-40); s.who[0].health = 100; s.who[0].food = 100; known_step(t, &s, &in, 1); }
        CHECK(world_get(t, 10, -36, 8) == B_AIR && world_get(t, 10, -37, 8) == B_SUGAR_CANE, "1.9.8: cane below y 0 stops at three");
        world_reset(t, 0, NULL);
        free(t);
    }

    /* a piston pushes you clear of the block it moves, and against a wall no farther than the wall */
    for (n = 0, ok = 1; n < 3; n++) {                    /* open ground, a wall two blocks on, and lifted straight up */
        known_floor(w, &s, &in);
        world_set(w, n == 2 ? 8 : 7, n == 2 ? 101 : 102, 8, B_STONE);
        world_set(w, n == 2 ? 8 : 6, n == 2 ? 100 : 102, 8, (bid_t)state_with(B_PISTON, n == 2 ? "facing=up,extended=false" : "facing=east,extended=false"));
        if (n == 1) for (k = 101; k < 104; k++) for (i = 0; i < 9; i++) world_set(w, 9 + i / 3, k, 7 + i % 3, B_STONE);
        s.who[0].pl.x = n == 2 ? FXI(8) + 2048 : FXI(8) + 1300; if (n == 2) s.who[0].pl.y = FXI(102);
        known_step(w, &s, &in, 2);
        world_set(w, n == 2 ? 7 : 5, n == 2 ? 99 : 101, 8, B_STONE);
        sim_set_block(w, &s, n == 2 ? 7 : 5, n == 2 ? 100 : 102, 8, (bid_t)state_with(B_REDSTONE_TORCH, "facing=up,lit=true"));
        known_step(w, &s, &in, 6);
        k = n == 2 ? s.who[0].pl.y == FXI(103) && world_get(w, 8, 102, 8) == B_STONE
                   : world_get(w, 8, 102, 8) == B_STONE && (n ? s.who[0].pl.x <= FXI(9) - 1229 && s.who[0].pl.x > FXI(8) : s.who[0].pl.x == FXI(9) + 1229 && player_box_free(w, s.who[0].pl.x, s.who[0].pl.y, s.who[0].pl.z));
        if (!k) { printf("  piston case %d: at %d %d, block %d\n", n, (int)s.who[0].pl.x, (int)s.who[0].pl.y, world_get(w, 8, 102, 8)); ok = 0; }
    }
    CHECK(ok, "1.9.8: a piston moves you out of its way, never into a wall");

    /* a portal that opens on a grave: everything in it lies on the ground, the armor too */
    known_floor(w, &s, &in);
    s.who[0].inv.s[0].item = I_DIAMOND; s.who[0].inv.s[0].count = 5;
    s.who[0].inv.s[INV_N - 1].item = I_GOLD_INGOT; s.who[0].inv.s[INV_N - 1].count = 7;
    s.who[0].armor[1].item = I_IRON_CHEST; s.who[0].armor[1].count = 1;
    ok = grave_make(w, &s, &s.who[0]) && s.who[0].has_grave;
    sim_drop_ent(w, &s, s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z);
    CHECK(ok && !s.who[0].has_grave && !sim_ent(&s, s.who[0].grave_x, s.who[0].grave_y, s.who[0].grave_z) && count_item(&s, I_DIAMOND) == 5 && count_item(&s, I_GOLD_INGOT) == 7
          && count_item(&s, I_IRON_CHEST) == 1, "1.9.8: a grave in the way of a new portal gives up all it held");

    /* a button pressed just after something beside it changed stays in as long as any other */
    {
        int len[2];
        for (k = 0; k < 2; k++) {
            bid_t up = (bid_t)state_with(B_BUTTON, "facing=south,powered=false");
            known_floor(w, &s, &in);
            world_set(w, 12, 102, 11, B_STONE); world_set(w, 12, 102, 12, up);
            known_step(w, &s, &in, 3);
            s.nticks = 0;
            if (k) sim_set_block(w, &s, 13, 102, 12, B_STONE);
            rs_use(w, &s, 12, 102, 12);
            for (i = 0; i < 60 && world_get(w, 12, 102, 12) != up; i++) known_step(w, &s, &in, 1);
            len[k] = i;
        }
        ok = len[0] > 5 && len[0] == len[1];
        if (!ok) printf("  button: %d and %d ticks\n", len[0], len[1]);
    }
    CHECK(ok, "1.9.8: a button never springs back early");

    /* back to life far from where you fell: the chest there has its things from the first tick */
    known_floor(w, &s, &in);
    s.spawn_x = 8; s.spawn_y = 101; s.spawn_z = 8;
    world_set(w, 10, 101, 8, B_CHEST);
    s.ent[0].kind = ENT_CHEST; s.ent[0].x = 10; s.ent[0].y = 101; s.ent[0].z = 8; s.ent[0].s[3].item = I_APPLE; s.ent[0].s[3].count = 4;
    s.who[0].pl.x = FXI(600); s.who[0].pl.y = FXI(110);
    world_set_center(w, 600 >> 4, 0);
    fill(w);
    s.creative = 1; s.who[0].pl.flying = 1;
    known_step(w, &s, &in, 12);
    ok = !sim_ent(&s, 10, 101, 8) && w->park.ent_n == 1;
    s.creative = 0;
    while (s.ticks % 10 != 9) known_step(w, &s, &in, 1);
    s.who[0].health = 0;
    known_step(w, &s, &in, 1);
    CHECK(ok && fx_floor(s.who[0].pl.x) == 8 && sim_ent(&s, 10, 101, 8) && sim_ent(&s, 10, 101, 8)->s[3].count == 4, "1.9.8: a chest where you come back is never empty");
    world_set_center(w, 0, 0);
    fill(w);

    /* a boat aimed at the foot of a wall stays in the hand */
    known_floor(w, &s, &in);
    for (i = 0; i < 9; i++) world_set(w, 7 + i % 3, 101 + i / 3, 10, B_STONE);
    in.pitch = -6000;
    s.who[0].pl.pitch = in.pitch;
    {
        RayHit r = player_raycast(w, &s.who[0].pl);
        s.who[0].inv.s[0].item = I_BOAT; s.who[0].inv.s[0].count = 1;
        in.press = SIM_PLACE;
        memset(s.mob, 0, sizeof(s.mob));
        sim_step(w, &s, &in);
        in.press = 0;
        for (i = 0, k = 0; i < MOB_MAX; i++) k += s.mob[i].health && s.mob[i].kind == MOB_BOAT;
        CHECK(r.hit && r.z == 10 && r.y == 101 && !k && s.who[0].inv.s[0].count == 1, "1.9.8: a boat never goes into a wall");
    }

    world_reset(w, 0, NULL);
    free(w);
    printf("1.9.8 known faults ok\n");
}

/* 1.9.8: statistics are the first thing the game reads, before any world. Called first of all, so nothing has set up the
 * blocks yet: together-4 stopped here on Mason's DSi, on a line its last run wrote ("mined.stone=157"). Then every number,
 * with a name or none, and lines of every other kind */
static void test_first198(void)
{
    static const char *const KEY[5] = { "mined", "crafted", "used", "broken", "kill" };
    static Stats st, back;
    FILE *f;
    int i, k;
    CHECK(!item_from_name("no_such_thing") || item_from_name("no_such_thing") == -1, "an unknown name, before anything");
    f = fopen("build/first198.txt", "w");
    CHECK(f != NULL, "a file");
    if (!f) return;
    fputs("voxel-x stats 1\nplayed=5\nmined.stone=157\nmined.dirt=9\nmined.stone_pickaxe=4\nmined.=2\nmined.no_such=3\ncrafted.oak_planks=2\ncrafted.stone_pickaxe=4\nused.torch=6\nbroken.gone_thing=1\n.=1\n=\n", f);
    fclose(f);
    CHECK(stats_load(&st, "build/first198.txt") && st.mined[B_STONE] == 157 && st.mined[B_DIRT] == 9 && !st.mined[0]
          && st.crafted[B_PLANKS] == 2 && st.used[B_TORCH] == 6, "named statistics read before the blocks are set up");
    CHECK(stats_save(&st, "build/first198.txt") && stats_load(&back, "build/first198.txt") && !memcmp(&st, &back, sizeof(st)), "and the same again");
    f = fopen("build/first198.txt", "w");
    if (!f) return;
    for (k = 0; k < 5; k++) for (i = -2; i < 5000; i++) fprintf(f, "%s.%d=%d\n", KEY[k], i, i + 3);
    fclose(f);
    CHECK(stats_load(&st, "build/first198.txt") && st.mined[B_STONE] == 4 && stats_save(&st, "build/first198.txt") && stats_load(&back, "build/first198.txt"),
          "every number there could be, with a name or none");
    for (i = 1; i < B_COUNT; i++) if (st.mined[i] != back.mined[i]) break;
    CHECK(i == B_COUNT, "and every block's count kept");
    for (i = 1; i < B_COUNT; i++) if (!BLOCKS[i].id_name || !BLOCKS[i].name || block_from_name(BLOCKS[i].id_name) != i) { printf("  block %d\n", i); break; }
    CHECK(i == B_COUNT, "every block has a name of its own");
    remove("build/first198.txt");
}

/* 1.9.9: the tutorial island: its land, signs and chests agree, it is the same whichever order it loads in, the cart runs to
 * the dock, one zombie comes in the cellar and nothing else, you are held near it, and it saves and opens */
static void isle_words(int n, char out[SIGN_LINES][SIGN_COLS + 1]) { snprintf(out[0], SIGN_COLS + 1, "says %d", n); }
static int isle_aim(World *w, Sim *s, int32_t x, int32_t y, int32_t z)      /* look at a block, or at least try */
{
    int yaw, pitch;
    for (pitch = -14000; pitch <= 14000; pitch += 400) for (yaw = 0; yaw < 65536; yaw += 512) {
        RayHit r;
        s->who[0].pl.yaw = (uint16_t)yaw; s->who[0].pl.pitch = (int16_t)pitch;
        r = player_raycast(w, &s->who[0].pl);
        if (r.hit && r.x == x && r.y == y && r.z == z) return 1;
    }
    return 0;
}
static void isle_at(World *w, Sim *s, int x, int y, int z)                 /* stand there: the map's own x and z */
{
    s->who[0].pl.x = FXI(x - 48) + 2048; s->who[0].pl.y = FXI(y); s->who[0].pl.z = FXI(z - 48) + 2048;
    s->who[0].pl.vx = s->who[0].pl.vy = s->who[0].pl.vz = 0; s->who[0].fall_top = s->who[0].pl.y;
    world_set_center(w, floor_shift(x - 48, 4), floor_shift(z - 48, 4));
    world_set_eye(w, y);
    fill(w);
}
static int isle_walk(World *w, Sim *s, const uint8_t (*to)[3], int n)       /* walk to each place in turn, jumping when it helps */
{
    SimIn in;
    int i, t;
    for (i = 0; i < n; i++) {
        int32_t tx = FXI(to[i][0] - 48) + 2048, tz = FXI(to[i][1] - 48) + 2048;
        for (t = 0; t < 400; t++) {
            int32_t dx = tx - s->who[0].pl.x, dz = tz - s->who[0].pl.z, ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz, x, z;
            int yaw, best = 0;
            int64_t top = INT64_MIN;
            if (ax < 1000 && az < 1000 && s->who[0].pl.on_ground && (to[i][2] == fx_floor(s->who[0].pl.y + 100) || to[i][2] == fx_floor(s->who[0].pl.y + 2100))) break;
            for (yaw = 0; yaw < 65536; yaw += 1024) {   /* the way there: of 64, the one nearest to it */
                int64_t d = (int64_t)dx * fx_sin((uint16_t)yaw) + (int64_t)dz * fx_cos((uint16_t)yaw);
                if (d > top) { top = d; best = yaw; }
            }
            memset(&in, 0, sizeof(in));
            in.yaw = (uint16_t)best; in.fwd = (ax > 600 || az > 600) ? 1 : 0;
            x = fx_floor(s->who[0].pl.x + (int32_t)((int64_t)fx_sin((uint16_t)best) * 700 / FX_ONE)); z = fx_floor(s->who[0].pl.z + (int32_t)((int64_t)fx_cos((uint16_t)best) * 700 / FX_ONE));
            in.jump = s->who[0].pl.in_water || (s->who[0].pl.on_ground && (BLOCKS[world_get(w, fx_floor(s->who[0].pl.x + (int32_t)((int64_t)fx_sin((uint16_t)best) * 1900 / FX_ONE)), fx_floor(s->who[0].pl.y + 100), fx_floor(s->who[0].pl.z + (int32_t)((int64_t)fx_cos((uint16_t)best) * 1900 / FX_ONE)))].solid || !BLOCKS[world_get(w, x, fx_floor(s->who[0].pl.y + 100) - 1, z)].solid));
            world_set_center(w, floor_shift(fx_floor(s->who[0].pl.x), 4), floor_shift(fx_floor(s->who[0].pl.z), 4)); fill(w);
            sim_step(w, s, &in);
        }
        if (t == 400) { printf("  stuck before %d, %d at %d.%02d, %d.%02d, %d.%02d\n", to[i][0], to[i][1], (int)fx_floor(s->who[0].pl.x) + 48, (int)(s->who[0].pl.x & 4095) * 100 / 4096, (int)fx_floor(s->who[0].pl.y), (int)(s->who[0].pl.y & 4095) * 100 / 4096, (int)fx_floor(s->who[0].pl.z) + 48, (int)(s->who[0].pl.z & 4095) * 100 / 4096); return 0; }
    }
    return 1;
}
static int isle_sign_at(Sim *s, int x, int y, int z) { return sign_numbered(sim_ent(s, x - 48, y, z - 48)); }
static void isle_ticks(World *w, Sim *s, int n) { SimIn in; memset(&in, 0, sizeof(in)); in.yaw = s->who[0].pl.yaw; in.pitch = s->who[0].pl.pitch; while (n--) sim_step(w, s, &in); }
static void isle_give(Sim *s, int at, item_t it, int n) { s->who[0].inv.s[at].item = it; s->who[0].inv.s[at].count = (uint8_t)n; s->who[0].inv.s[at].used = 0; }
/* put a block of slot `at` against the face of a block you look at; 1 if it is at x, y, z then */
static int isle_place(World *w, Sim *s, int at, int x, int y, int z)
{
    SimIn in;
    int yaw, pitch;
    memset(&in, 0, sizeof(in));
    for (pitch = -14000; pitch <= 14000; pitch += 400) for (yaw = 0; yaw < 65536; yaw += 512) {
        RayHit r;
        s->who[0].pl.yaw = (uint16_t)yaw; s->who[0].pl.pitch = (int16_t)pitch;
        r = player_raycast(w, &s->who[0].pl);
        if (!r.hit || r.px != x - 48 || r.py != y || r.pz != z - 48) continue;
        in.yaw = s->who[0].pl.yaw; in.pitch = s->who[0].pl.pitch; in.sel = (uint8_t)at; in.press = in.held = SIM_PLACE;
        sim_step(w, s, &in);
        in.press = in.held = 0; sim_step(w, s, &in);
        return world_get(w, x - 48, y, z - 48) != B_AIR;
    }
    return 0;
}
/* do stop k, starting anywhere, the way a player's own acts would: 1 if its tick came */
static int isle_do(World *w, Sim *s, int k)
{
    SimIn in;
    int i, x, y;
    memset(&in, 0, sizeof(in));
    switch (k) {
    case 0: isle_at(w, s, 56, 81, 58); isle_ticks(w, s, 5); isle_at(w, s, 56, 81, 60); isle_ticks(w, s, 12); break;
    case 1: isle_at(w, s, 25, 79, 70); isle_give(s, 0, B_LOG, 2); sim_drop_item(s, s->who[0].pl.x, s->who[0].pl.y, s->who[0].pl.z, B_LOG, 1); isle_ticks(w, s, 60); break;
    case 2: isle_at(w, s, 45, 81, 64); isle_give(s, 1, B_PLANKS, 3); isle_give(s, 2, I_STICK, 2);
        s->who[0].open = OPEN_TABLE; s->who[0].open_x = 44 - 48; s->who[0].open_y = 81; s->who[0].open_z = 64 - 48;
        in.craft = (uint16_t)(recipe_of(I_WOOD_PICK) + 1);
        sim_step(w, s, &in); s->who[0].open = 0; isle_ticks(w, s, 11); break;
    case 3: isle_give(s, 3, I_COAL, 1); isle_give(s, 4, I_RAW_COPPER, 5); isle_ticks(w, s, 11); break;
    case 4: isle_at(w, s, 28, 80, 28); isle_give(s, 5, B_TORCH, 2);
        for (x = 24; x < 33 && !(sim_island_done(s) >> 4 & 1); x++) for (y = 79; y < 83; y++) if (isle_place(w, s, 5, x, y, 28)) break;
        break;
    case 5: { BlockEnt *e = sim_ent(s, 36 - 48, 81, 36 - 48);
        isle_at(w, s, 36, 81, 38); isle_ticks(w, s, 3);
        if (!e || !isle_aim(w, s, 36 - 48, 81, 36 - 48)) return 0;
        in.yaw = s->who[0].pl.yaw; in.pitch = s->who[0].pl.pitch; in.sel = 8; in.press = in.held = SIM_PLACE; sim_step(w, s, &in);
        if (s->who[0].open != OPEN_FURNACE) return 0;
        e->s[FURN_IN].item = I_RAW_COPPER; e->s[FURN_IN].count = 1; e->s[FURN_FUEL].item = I_COAL; e->s[FURN_FUEL].count = 1;
        in.press = in.held = 0; for (i = 0; i < 260; i++) sim_step(w, s, &in);
        in.op = OP_MOVE; in.a = SLOT_C + FURN_OUT; in.b = 20; sim_step(w, s, &in); s->who[0].open = 0;
        break; }
    case 6: isle_give(s, 6, I_COPPER_SAW, 1); isle_ticks(w, s, 11); break;
    case 7: isle_give(s, 7, I_WHEAT, 3); s->who[0].open = OPEN_TABLE; s->who[0].open_x = 61 - 48; s->who[0].open_y = 79; s->who[0].open_z = 92 - 48; isle_at(w, s, 60, 79, 91);
        in.craft = (uint16_t)(recipe_of(I_BREAD) + 1);
        sim_step(w, s, &in); s->who[0].open = 0; memset(&in, 0, sizeof(in));
        for (i = 0; i < INV_N && s->who[0].inv.s[i].item != I_BREAD; i++) { }
        if (i == INV_N) return 0;
        memset(&s->who[0].inv.s[i], 0, sizeof(Slot)); isle_give(s, 7, I_BREAD, 1);
        s->who[0].food = 20; in.sel = 7; in.press = in.held = SIM_PLACE; in.pitch = 15000; isle_at(w, s, 80, 79, 85); s->who[0].open = 0; sim_step(w, s, &in); break;
    case 8: isle_at(w, s, 59, 79, 91); isle_give(s, 8, B_PLANKS, 40); isle_ticks(w, s, 3);
        for (y = 79; y < 81; y++) for (x = 57; x <= 61; x++) if (x != 59) CHECK(isle_place(w, s, 8, x, y, 89), "the shed's wall goes in");
        CHECK(!(sim_island_done(s) >> 8 & 1), "not a room yet");
        isle_give(s, 8, B_DOOR, 1); CHECK(isle_place(w, s, 8, 59, 79, 89), "and its door"); break;
    case 9: isle_at(w, s, 59, 79, 92); isle_ticks(w, s, 3); s->time = 13500; if (!isle_aim(w, s, 58 - 48, 79, 93 - 48)) return 0;
        for (i = 0; i < 2; i++) { in.yaw = s->who[0].pl.yaw; in.pitch = s->who[0].pl.pitch; in.sel = 8; in.press = in.held = SIM_PLACE; sim_step(w, s, &in); in.press = in.held = 0; sim_step(w, s, &in); }
        for (i = 0; i < 200; i++) sim_step(w, s, &in);
        break;
    case 10: for (i = 0; i < MOB_MAX && !(s->mob[i].health && s->mob[i].kind == MOB_BOAT); i++) { }
        if (i == MOB_MAX) return 0;
        isle_at(w, s, 56, 75, 20); s->mob[i].b.x = s->who[0].pl.x; s->mob[i].b.y = s->who[0].pl.y; s->mob[i].b.z = s->who[0].pl.z; s->who[0].riding = (uint8_t)(i + 1);
        isle_ticks(w, s, 12); s->who[0].riding = 0; isle_at(w, s, 56, 77, 26); isle_ticks(w, s, 20); break;
    }
    return (int)(sim_island_done(s) >> k & 1);
}
static void isle_new(World *w, Sim *s)
{
    world_reset(w, ISLAND_SEED, NULL); w->gen = GEN_VERSION;
    sim_init(s, 0); s->limited = EDGE_KIND_ISLAND; sim_island_start(s, s->who);
    isle_at(w, s, 56, 80, 54); s->who[0].pl.y = FXI(80);
}
/* the stops: each can be done first; all of them in any order; the signs, the big doors and the ring answer */
static void test_isle_stops199(void)
{
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    static const uint8_t SECRET[5][3] = { { 42, 85, 50 }, { 63, 81, 51 }, { 59, 77, 85 }, { 43, 79, 89 }, { 37, 89, 36 } };
    World *w = new_world(3, 24000);
    int i, k, n;
    uint32_t bits;
    isle_new(w, &s);
    isle_ticks(w, &s, 60);
    CHECK(!sim_island_done(&s) && !sim_island_found(&s), "nothing is done at the start");
    CHECK(isle_sign_at(&s, 55, 82, 38) == 48 && isle_sign_at(&s, 56, 82, 42) == 46 && isle_sign_at(&s, 56, 80, 56) == 0, "the stone waits, the doors are shut, the first sign says what to do");
    for (k = 0; k < ISLE_STOPS; k++) {
        isle_new(w, &s);
        n = isle_do(w, &s, k);
        bits = sim_island_done(&s);
        if (!n) printf("  stop %d: %x\n", k + 1, bits);
        CHECK(n, "any stop can be done first");
        for (i = 0; i < ISLE_STOPS; i++) if (i != k && i != 0 && (bits >> i & 1)) { printf("  stop %d also ticked %d\n", k + 1, i + 1); CHECK(0, "and ticks no other"); }
    }
    /* stuck two minutes in the hall: the second hint, in turn with the first; another stop's sign keeps its own */
    isle_new(w, &s);
    for (i = n = k = 0; i < 2900; i++) { isle_ticks(w, &s, 1); if (i < 2300) k |= isle_sign_at(&s, 56, 80, 56); else n |= 1 << isle_sign_at(&s, 56, 80, 56); }
    CHECK(!k && n == 3 && isle_sign_at(&s, 28, 80, 72) == 3, "stuck for two minutes, the sign says more");
    /* backwards, saved and opened half way: the signs follow, the doors open at the last and only then */
    isle_new(w, &s);
    for (k = ISLE_STOPS - 1; k >= 0; k--) {
        n = isle_do(w, &s, k);
        if (!n) printf("  backwards, stop %d: say %d time %d sleeping %d at %d %d %d bed %d riding %d health %d\n", k + 1, s.who[0].say, (int)s.time, s.who[0].sleeping, (int)fx_floor(s.who[0].pl.x) + 48, (int)fx_floor(s.who[0].pl.y), (int)fx_floor(s.who[0].pl.z) + 48, s.who[0].has_bed, s.who[0].riding, s.who[0].health);
        CHECK(n, "in any order");
        if (k == 5) { sim_pack(&s, buf); memset(&t, 0, sizeof(t)); sim_unpack(&t, buf); CHECK(sim_island_done(&t) == sim_island_done(&s) && sim_digest(&t) == sim_digest(&s), "a replay's start keeps them"); }
        isle_at(w, &s, 56, 81, 45); isle_ticks(w, &s, 30);
        CHECK(!strstr(BLOCKS[world_get(w, 55 - 48, 81, 43 - 48)].props, "open=true") == ((sim_island_done(&s) & 0x7FF) != 0x7FF), "the big doors wait for the last one");
    }
    for (i = 54; i <= 58; i++) for (k = 81; k <= 82; k++) if (i != 56) CHECK(strstr(BLOCKS[world_get(w, i - 48, k, 43 - 48)].props, "open=true") != NULL, "all four, both halves");
    CHECK(isle_sign_at(&s, 55, 82, 38) == 44 && isle_sign_at(&s, 56, 82, 42) == 47 && isle_sign_at(&s, 28, 80, 72) == 50, "your name on the stone, and every sign knows");
    isle_ticks(w, &s, 200);
    CHECK(strstr(BLOCKS[world_get(w, 57 - 48, 81, 43 - 48)].props, "open=true") != NULL, "and they stay open");
    /* the button by your name */
    isle_at(w, &s, 57, 81, 40); isle_ticks(w, &s, 3);
    CHECK(!sim_island_button(w) && isle_aim(w, &s, 57 - 48, 81, 38 - 48), "the button can be reached");
    { SimIn in; memset(&in, 0, sizeof(in)); in.yaw = s.who[0].pl.yaw; in.pitch = s.who[0].pl.pitch; in.sel = 8; in.press = in.held = SIM_PLACE; sim_step(w, &s, &in); CHECK(sim_island_button(w), "and pressed"); }
    /* the secrets: opened, or broken; then the ring lights while you stand by */
    { BlockEnt *c = sim_ent(&s, 1, CART_ENT_Y, CART_ENT_Z); CHECK(c && c->kind == ENT_CART && c->s[14].item == I_DIAMOND, "the sunken cart's chest"); }
    { int32_t id = 0; for (i = 0; i < MOB_MAX; i++) if (s.mob[i].health && s.mob[i].kind == MOB_MINECART && s.mob[i].wx == 1) { id = 1; isle_at(w, &s, fx_floor(s.mob[i].b.x) + 48, fx_floor(s.mob[i].b.y), fx_floor(s.mob[i].b.z) + 48); }
      CHECK(id, "the sunken cart is there"); }
    for (i = 0; i < 11; i++) { s.who[0].open = OPEN_CHEST; s.who[0].open_x = 1; s.who[0].open_y = CART_ENT_Y; s.who[0].open_z = CART_ENT_Z; isle_ticks(w, &s, 1); }
    s.who[0].open = 0;
    for (i = 0; i < 5; i++) {
        isle_at(w, &s, SECRET[i][0], SECRET[i][1] + (i == 4), SECRET[i][2]); s.who[0].pl.flying = 1;
        if (i == 1) sim_set_block(w, &s, SECRET[i][0] - 48, SECRET[i][1], SECRET[i][2] - 48, B_AIR);
        else if (i < 4) { s.who[0].open = OPEN_CHEST; s.who[0].open_x = SECRET[i][0] - 48; s.who[0].open_y = SECRET[i][1]; s.who[0].open_z = SECRET[i][2] - 48; }
        k = (int)sim_island_found(&s);
        for (n = 0; n < 11; n++) { SimIn in; memset(&in, 0, sizeof(in)); if (i < 4 && i != 1) s.who[0].open = OPEN_CHEST; sim_step(w, &s, &in); }
        s.who[0].open = 0; s.who[0].pl.flying = 0;
        if ((int)sim_island_found(&s) == k) { printf("  secret %d: %x\n", i, k); CHECK(0, "each secret counts when it is found"); }
    }
    CHECK(sim_island_found(&s) == 0x3F, "all six");
    CHECK(world_get(w, 56 - 48, 79, 48 - 48) == state_from_name("tinted_glass"), "the ring is dark");
    isle_at(w, &s, 56, 80, 52); isle_ticks(w, &s, 200);
    for (i = n = k = 0; i < 81; i++) { int dx = i % 9 - 4, dz = i / 9 - 4, r = dx * dx + dz * dz; if (r > 10 && r <= 20) { n++; k += world_get(w, 56 + dx - 48, 79, 52 + dz - 48) == B_LAMP; } }
    printf("  %d of %d lamps in the ring\n", k, n);
    CHECK(n > 20 && k == n, "all of it lights");
    free(w);
    printf("1.9.9 the island's stops ok\n");
}
static void test_island199(void)
{
    static Sim s, t;
    static Save sv;
    WorldMeta m;
    World *w = new_world(3, 24000), *w2 = new_world(2, 12000);
    SimIn in;
    const char *nm;
    char line[SIGN_COLS + 1];
    int i, k, signs = 0, chests = 0, furnaces = 0, animals = 0, zombies = 0, other = 0, most = 0, id, cart = -1;
    uint32_t h;
    bid_t cage;
    CHECK(gen_island(ISLAND_SEED) && !gen_island(ISLAND_SEED + 1) && !gen_island(0), "one seed is the island");
    for (i = 0; gen_island_names(i, &nm); i++) if ((id = state_from_name(nm)) < 0 || (id == B_AIR && strcmp(nm, "air"))) { printf("  no block called %s\n", nm); CHECK(0, "every block of it exists"); }
    world_reset(w, ISLAND_SEED, NULL); w->gen = GEN_VERSION;
    world_reset(w2, ISLAND_SEED, NULL); w2->gen = GEN_VERSION;
    fill(w);
    world_set_center(w2, 2, -2); fill(w2); world_set_center(w2, 0, 0); fill(w2);
    CHECK(area_hash(w, 1, 0) && area_hash(w, 1, 0) == area_hash(w2, 1, 0) && area_hash(w, 0, 1) == area_hash(w2, 0, 1), "the same whichever way it loads");
    h = area_hash(w, 1, 0);
    sim_init(&s, 0);
    s.limited = EDGE_KIND_ISLAND;
    sim_island_start(&s, &s.who[0]);
    isle_at(w, &s, 56, 80, 54);
    CHECK(s.spawn_x == 8 && s.spawn_y == 80 && s.spawn_z == 6 && BLOCKS[world_get(w, 8, 79, 6)].solid && !BLOCKS[world_get(w, 8, 80, 6)].solid && !BLOCKS[world_get(w, 8, 81, 6)].solid, "you start standing on the hall's floor");
    for (i = 0; i < ENT_MAX; i++) {
        const BlockEnt *e = &s.ent[i];
        bid_t b;
        if (!e->kind || e->kind == ENT_CART) continue;
        world_set_center(w, floor_shift(e->x, 4), floor_shift(e->z, 4)); fill(w);
        b = world_get(w, e->x, e->y, e->z);
        if (e->kind == ENT_SIGN) { signs++; CHECK(IS_SIGN(state_base(b)) && sign_numbered(e) >= 0, "every sign's words hang on a sign"); }
        if (e->kind == ENT_FURNACE) { furnaces++; CHECK(state_base(b) == B_FURNACE, "every furnace's slots belong to a furnace"); }
        if (e->kind == ENT_CHEST) { chests++; CHECK(state_base(b) == B_CHEST, "every chest's things lie in a chest"); }
    }
    CHECK(signs == 25 && chests == 9 && furnaces == 3, "25 signs, 9 chests and 3 furnaces");
    for (i = 0; i < ENT_MAX && s.ent[i].kind != ENT_SIGN; i++) { }
    k = sign_numbered(&s.ent[i]);
    CHECK(sign_line(&s.ent[i], 0, line) == 3 && line[0] == '#', "with no app a sign shows its number");
    sign_words = isle_words;
    CHECK(sign_line(&s.ent[i], 0, line) >= 6 && !strncmp(line, "says ", 5) && atoi(line + 5) == k && !sign_line(&s.ent[i], 3, line), "with one it says its words");
    sign_words = NULL;
    memset(&in, 0, sizeof(in));

    /* a minute in the hall: the animals stay as many, nothing else comes by day */
    isle_at(w, &s, 56, 80, 52);
    for (i = 0; i < 1200; i++) sim_step(w, &s, &in);
    CHECK(s.who[0].health == 100 && fx_floor(s.who[0].pl.y) == 80 && !(s.time < ISLAND_MORNING), "a quiet minute in the hall");

    /* the cart: in, the lever, and it runs to the dock with you in it */
    isle_at(w, &s, 74, 83, 63); s.who[0].pl.y = FXI(82) + 2048;
    for (i = 0; i < 40; i++) sim_step(w, &s, &in);
    for (i = 0; i < MOB_MAX; i++) if (s.mob[i].health && s.mob[i].kind == MOB_MINECART && fx_floor(s.mob[i].b.x) == 73 - 48) cart = i;
    CHECK(cart >= 0, "a cart waits on the track");
    if (cart >= 0) {
        s.who[0].riding = (uint8_t)(cart + 1);
        sim_step(w, &s, &in);
        CHECK(isle_aim(w, &s, 73 - 48, 83, 63 - 48), "the lever can be reached from the cart");
        in.yaw = s.who[0].pl.yaw; in.pitch = s.who[0].pl.pitch;
        in.press = SIM_PLACE; in.held = SIM_PLACE;
        sim_step(w, &s, &in);
        in.press = in.held = 0;
        CHECK(s.who[0].riding == cart + 1 && rs_on(world_get(w, 73 - 48, 83, 63 - 48)), "it pulls the lever and you stay in");
        for (i = 0; i < 400; i++) { world_set_center(w, floor_shift(fx_floor(s.who[0].pl.x), 4), floor_shift(fx_floor(s.who[0].pl.z), 4)); fill(w); sim_step(w, &s, &in); }
        printf("  the cart stops at %d, %d\n", (int)fx_floor(s.mob[cart].b.x) + 48, (int)fx_floor(s.mob[cart].b.z) + 48);
        CHECK(fx_floor(s.mob[cart].b.x) + 48 >= 100 && s.who[0].health == 100 && s.who[0].riding, "to the dock, unhurt");
        s.who[0].riding = 0;
    }
    for (i = k = 0; i < MOB_MAX; i++) k += s.mob[i].health && s.mob[i].kind == MOB_BOAT;
    CHECK(k == 1, "a boat lies at the dock");

    /* across the pond on the stones, and up the cliff to the lookout, on foot the way a player would */
    {
        static const uint8_t HOP[][3] = { { 46, 87, 77 }, { 46, 88, 77 }, { 46, 91, 77 }, { 46, 92, 77 }, { 43, 93, 77 }, { 40, 93, 77 }, { 40, 92, 77 }, { 40, 90, 78 }, { 40, 89, 78 }, { 42, 89, 79 } };
        static const uint8_t UP[][3] = { { 26, 43, 81 }, { 21, 43, 82 }, { 20, 43, 82 }, { 20, 38, 85 }, { 23, 38, 88 }, { 23, 35, 91 }, { 24, 26, 94 } };
        isle_at(w, &s, 49, 77, 87);
        for (i = 0; i < 20; i++) sim_step(w, &s, &in);
        CHECK(isle_walk(w, &s, HOP, 10), "every stone in the pond can be jumped to");
        isle_at(w, &s, 46, 75, 90); s.who[0].pl.y = FXI(74);
        { static const uint8_t OUT[][3] = { { 49, 90, 76 }, { 52, 90, 79 } }; CHECK(isle_walk(w, &s, OUT, 2), "fallen in, you walk out on the beach"); }
        isle_at(w, &s, 29, 81, 43);
        CHECK(isle_walk(w, &s, UP, 7) && s.who[0].health == 100, "the trail goes up to the lookout");
        memset(&in, 0, sizeof(in));
    }

    /* a night by the shed: the cellar's zombie, one at a time, and nothing else */
    isle_at(w, &s, 59, 79, 91);
    s.time = 14000;
    for (i = 0; i < 6000; i++) {
        int z = 0, a = 0, j;
        s.who[0].health = 100;
        sim_step(w, &s, &in);
        for (j = 0; j < MOB_MAX; j++) if (s.mob[j].health) {
            int kd = s.mob[j].kind;
            if (kd == MOB_ZOMBIE) z++;
            else if (kd <= MOB_CHICKEN) a++;
            else if (kd != MOB_MINECART && kd != MOB_BOAT && kd != MOB_SQUID) other++;
        }
        if (z > most) most = z;
        zombies += z; if (a > animals) animals = a;
    }
    printf("  a night by the shed: %d at most, there %d ticks of 6000, animals %d\n", most, zombies, animals);
    CHECK(most == 1 && !other && animals <= 7, "one zombie at a time, no other monsters, no new animals");

    /* the DSi's view, 24 blocks of it, from every fourth place you can stand on: room for 1,386 faces */
    {
        int cx, cz, x, y, z, yaw, worst = 0, n = 0;
        ds_cull = 1; w2->lean_mesh = 1;
        for (cz = -3; cz <= 3; cz++) for (cx = -3; cx <= 3; cx++) {
            world_set_center(w2, cx, cz); fill(w2);
            while (world_mesh_step(w2, 64)) { }
            for (z = cz * 16 + 1; z < cz * 16 + 16; z += 4) for (x = cx * 16 + 1; x < cx * 16 + 16; x += 4) for (y = 74; y < 96; y++) {
                if (!BLOCKS[world_get(w2, x, y, z)].solid || BLOCKS[world_get(w2, x, y + 1, z)].solid || BLOCKS[world_get(w2, x, y + 1, z)].liquid || BLOCKS[world_get(w2, x, y + 2, z)].solid) continue;
                for (yaw = 0; yaw < 65536; yaw += 8192) {
                    int q = ds_view_quads(w2, FXI(x) + 2048, FXI(y + 1) + 6554, FXI(z) + 2048, (uint16_t)yaw);
                    if (q > worst) worst = q;
                }
                n++;
            }
        }
        ds_cull = 0; w2->lean_mesh = 0;
        printf("  the DSi's busiest view on the island: %d faces, of %d places\n", worst, n);
        CHECK(n > 400 && worst <= 1200, "within its budget");
    }

    /* the edge */
    isle_at(w, &s, 111, 90, 60); s.who[0].pl.x = FXI(ISLAND_MID + ISLAND_EDGE + 1);
    CHECK((sim_step(w, &s, &in) & SIM_EV_EDGE) && fx_floor(s.who[0].pl.x) == ISLAND_MID + ISLAND_EDGE - 1, "the sea ends 72 from the middle");
    isle_at(w, &s, 0, 90, 60); s.who[0].pl.x = FXI(ISLAND_MID - ISLAND_EDGE - 1);
    CHECK((sim_step(w, &s, &in) & SIM_EV_EDGE) && fx_floor(s.who[0].pl.x) == ISLAND_MID - ISLAND_EDGE, "on both sides");
    { static uint8_t buf[SIM_PACK_BYTES]; sim_pack(&s, buf); sim_unpack(&t, buf); CHECK(t.limited == EDGE_KIND_ISLAND && t.port_ratio == s.port_ratio, "and that is kept"); }

    /* saved and opened again */
    (void)!system("rm -rf build/t_isle"); mkdir("build/t_isle", 0777);
    memset(&m, 0, sizeof(m)); m.seed = ISLAND_SEED; m.gen_version = GEN_VERSION; m.limited = 1; strcpy(m.name, "Ostie Works Tutorial 99");
    CHECK(save_create(&sv, "build/t_isle", &m), "a map of its own in the list");
    world_reset(w, sv.meta.seed, &sv);
    fill(w);
    CHECK(w->gen == GEN_VERSION && area_hash(w, 1, 0) == h, "an opened map is the same island");
    isle_at(w, &s, 64, 79, 90); cage = world_get(w, 71 - 48, 74, 98 - 48);
    CHECK(cage == B_SPAWNER, "the cage stands in the cellar");
    free(w); free(w2);
    printf("1.9.9 tutorial island ok\n");
}

/* 1.9.8: a furnace that came with the land keeps things like one you put down: it had nothing kept for it, so its screen flickered
 * open and shut. A cabin's own, made by the land; a chest with nothing in it either; one you placed; and no room for one more */
static void test_found198(void)
{
    const uint64_t seed = 1000;
    const char *dir = "build/t_found198";
    World *w = new_world(2, 6000);
    static Sim s, back;
    static Save sv, sv2;
    WorldMeta m;
    SimIn in;
    BlockEnt *e = NULL;
    int32_t fx = 0, fy = 0, fz = 0;
    int cx, cz, x, y, z, n, k, made = 0, found = 0, saved = 0;
    uint32_t ev;
    memset(&m, 0, sizeof(m)); memset(&in, 0, sizeof(in));
    m.seed = seed; m.gen_version = 12; strcpy(m.name, "Found");
    mkdir(dir, 0777);
    CHECK(!system("rm -f build/t_found198/*") && save_create(&sv, dir, &m), "a world to look in");
    for (n = 0; n < 8000 && !found; n++) {            /* the nearest place with a furnace in it */
        Place p;
        cx = n % 90 - 45; cz = n / 90 - 45;
        if (!gen_place(seed, 12, cx, cz, &p)) continue;
        world_reset(w, seed, &sv);
        w->gen = 12;
        world_set_center(w, cx, cz);
        while (world_stream(w, 8)) { }
        for (x = cx * 16 - 16; x < cx * 16 + 32 && !found; x++) for (z = cz * 16 - 16; z < cz * 16 + 32 && !found; z++)
            for (y = 76; y < 200; y++) if (state_base(world_get(w, x, y, z)) == B_FURNACE) { fx = x; fy = y; fz = z; found = 1; break; }
    }
    CHECK(found, "a cabin with a furnace");
    if (!found) return;
    sim_init(&s, 1);
    for (k = 1; k < 4; k++) { world_set(w, fx, fy + k, fz, B_AIR); }
    s.who[0].pl.x = FXI(fx) + 2048; s.who[0].pl.y = FXI(fy + 1); s.who[0].pl.z = FXI(fz) + 2048; s.who[0].pl.on_ground = 1;
    in.pitch = -16000;
    CHECK(!sim_ent(&s, fx, fy, fz), "the land keeps nothing for it");
    for (n = 0; n < 3; n++) {                          /* used, used again, and with a chest in its place */
        if (n == 2) { e = sim_ent(&s, fx, fy, fz); memset(e, 0, sizeof(*e)); world_set(w, fx, fy, fz, B_CHEST); }
        ev = click(w, &s, &in);
        e = sim_ent(&s, fx, fy, fz);
        made += (ev & (n == 2 ? SIM_EV_OPEN_CHEST : SIM_EV_OPEN_FURNACE)) && e && e->kind == (n == 2 ? ENT_CHEST : ENT_FURNACE) && sim_slot(&s, &s.who[0], SLOT_C) == &e->s[0];
        for (k = 0, x = 0; k < ENT_MAX; k++) x += s.ent[k].kind != 0;
        made += x == 1;
        s.who[0].open = OPEN_NONE;
        step_n(w, &s, &in, 8);
    }
    CHECK(made == 6, "it opens, with one place kept for it, however often");
    memset(e, 0, sizeof(*e));
    world_set(w, fx, fy, fz, B_FURNACE);
    for (k = 0; k < ENT_MAX; k++) { s.ent[k].kind = ENT_SIGN; s.ent[k].x = 100000 + k; s.ent[k].y = 1; s.ent[k].z = 100000; }
    ev = click(w, &s, &in);
    CHECK((ev & SIM_EV_FULL) && s.who[0].open == OPEN_NONE, "no room for one more: it says so and stays shut");
    memset(s.ent, 0, sizeof(s.ent));
    step_n(w, &s, &in, 8);
    click(w, &s, &in);
    e = sim_ent(&s, fx, fy, fz);
    if (e) {
        e->s[FURN_IN].item = B_COBBLE; e->s[FURN_IN].count = 3; e->s[FURN_FUEL].item = I_COAL; e->s[FURN_FUEL].count = 1;
        s.who[0].open = OPEN_NONE;
        step_n(w, &s, &in, 230);
        CHECK(e->s[FURN_OUT].item == B_STONE && e->s[FURN_OUT].count == 1 && BLOCKS[world_get(w, fx, fy, fz)].emit, "it cooks, and its front is lit");
        CHECK(save_checkpoint(&sv, w, &s), "saved");
        if (save_open(&sv2, dir)) {
            BlockEnt *b;
            int id = -1;
            back = sv2.sim;
            b = sim_ent(&back, fx, fy, fz);
            id = b != NULL;
            saved = id && !memcmp(b, e, sizeof(*b));
        }
        CHECK(saved, "and it's there with its things when the world opens again");
    }
    printf("  1.9.8: a cabin's furnace at %d %d %d opens, cooks and is kept\n", (int)fx, (int)fy, (int)fz);
}

/* 1.9.8: the power goes while a small file is being saved: a second process is stopped at each byte. Statistics, and a world's meta */
static void test_cut198(void)
{
    Stats a, b, r;
    WorldMeta m, g;
    const char *dir = "build/t_cut198";
    int at, bad = 0, n, len = 0, killed = 0;
    FILE *f;
    struct rlimit none = { 0, 0 };
    mkdir(dir, 0777);
    memset(&a, 0, sizeof(a));
    a.mined[B_STONE] = 157; a.gen[0] = 9; a.life = 33;
    b = a; b.mined[B_STONE] = 158; b.life = 34;
    CHECK(stats_save(&a, "build/t_cut198/stats.txt"), "statistics saved");
    if ((f = fopen("build/t_cut198/stats.txt", "r")) != NULL) { fseek(f, 0, SEEK_END); len = (int)ftell(f); fclose(f); }
    fflush(stdout);
    for (at = 0; at <= len; at++) {
        int st = 0;
        pid_t pid = fork();
        if (!pid) {
            struct rlimit l = { (rlim_t)at, (rlim_t)at };
            setrlimit(RLIMIT_CORE, &none); setrlimit(RLIMIT_FSIZE, &l);
            stats_save(&b, "build/t_cut198/stats.txt");
            _exit(0);
        }
        waitpid(pid, &st, 0);
        killed += WIFSIGNALED(st) != 0;
        if (!stats_load(&r, "build/t_cut198/stats.txt") || memcmp(&r, at < len ? &a : &b, sizeof(r))) bad++;
    }
    CHECK(len > 60 && !bad && killed == len, "statistics cut short anywhere are the old ones, whole");
    rename("build/t_cut198/stats.txt", "build/t_cut198/stats.txt.tmp");
    CHECK(stats_load(&r, "build/t_cut198/stats.txt") && !memcmp(&r, &b, sizeof(r)), "and cut between the two, the new ones");
    memset(&m, 0, sizeof(m));
    m.seed = 77; m.gen_version = 12; strcpy(m.name, "Cut");
    {
        static Save s;
        CHECK(save_create(&s, dir, &m), "a world to cut");
    }
    for (n = 0; n < 3; n++) {                        /* world.meta gone, emptied or cut short, with the new one whole beside it */
        char buf[64];
        size_t got = 0;
        if ((f = fopen("build/t_cut198/world.meta", "rb")) != NULL) { got = fread(buf, 1, 64, f); fclose(f); }
        if ((f = fopen("build/t_cut198/world.tmp", "wb")) != NULL) { fwrite(buf, 1, got, f); fclose(f); }
        remove("build/t_cut198/world.meta");
        if (n && (f = fopen("build/t_cut198/world.meta", "wb")) != NULL) { fwrite(buf, 1, n == 1 ? 0 : 30, f); fclose(f); }
        CHECK(got == 64 && save_read_meta(dir, &g) && g.seed == 77 && !strcmp(g.name, "Cut"), "a world's name and seed after a cut");
        rename("build/t_cut198/world.tmp", "build/t_cut198/world.meta");
    }
    printf("1.9.8: statistics cut short at each of %d bytes, and world.meta: %d lost\n", len, bad);
}

/* 2.0: a chest is 14 sixteenths each way, a large one one long box; what you bump into, stand on and aim at agree, light goes by it */
static void test_chest20(void)
{
    World *w = new_world(2, 3000);
    static Sim s;
    SimIn in;
    RayHit r;
    uint8_t b[6];
    int x, y, z, i, n = 0;
    const MeshChunk *m;
    memset(&in, 0, sizeof(in));
    world_reset(w, 4242, NULL);
    fill(w);
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) for (y = 100; y < 110; y++) world_set(w, x, y, z, y == 100 ? B_STONE : B_AIR);
    world_set(w, 4, 101, 4, B_CHEST);
    world_set(w, 8, 101, 8, B_CHEST); world_set(w, 9, 101, 8, B_CHEST);
    CHECK(block_top16(B_CHEST) == 14 && block_top16(B_STONE) == 16 && block_top16(B_PLANK_SLAB) == 8 && !block_top16(B_AIR), "a chest is 14 sixteenths high");
    chest_box(chest_pair(w, 4, 101, 4), b); CHECK(b[0] == 1 && b[3] == 15 && b[2] == 1 && b[5] == 15, "a chest alone");
    chest_box(chest_pair(w, 8, 101, 8), b); CHECK(b[0] == 1 && b[3] == 16, "a large chest's west half reaches its other half");
    chest_box(chest_pair(w, 9, 101, 8), b); CHECK(b[0] == 0 && b[3] == 15, "and its east half");
    sim_init(&s, 0); s.time = 6000;
    s.who[0].pl.x = FXI(4) + 2048; s.who[0].pl.z = FXI(4) + 2048; s.who[0].pl.y = FXI(104); s.who[0].fall_top = s.who[0].pl.y;
    for (i = 0; i < 60; i++) sim_step(w, &s, &in);
    CHECK(s.who[0].pl.on_ground && s.who[0].pl.y >= FXI(101) + 3584 && s.who[0].pl.y < FXI(101) + 3584 + 64, "you stand on its lid");
    s.who[0].pl.x = FXI(9); s.who[0].pl.z = FXI(8) + 2048; s.who[0].pl.y = FXI(104); s.who[0].fall_top = s.who[0].pl.y;
    for (i = 0; i < 60; i++) sim_step(w, &s, &in);
    CHECK(s.who[0].pl.on_ground && s.who[0].pl.y >= FXI(101) + 3584 && s.who[0].pl.y < FXI(101) + 3584 + 64, "and where a large one's halves meet");
    s.who[0].pl.y = FXI(101); s.who[0].pl.x = FXI(4) + 2048; s.who[0].pl.z = FXI(2); s.who[0].pl.yaw = 0;       /* walked into from the north: past the cell's edge, up to the chest */
    in.fwd = 1;
    for (i = 0; i < 40; i++) sim_step(w, &s, &in);
    CHECK(s.who[0].pl.z + 1228 > FXI(4) + 64 && s.who[0].pl.z + 1228 <= FXI(4) + 256 + 64, "you walk up to its side, a sixteenth in");
    in.fwd = 0;
    s.who[0].pl.x = FXI(4) + 128; s.who[0].pl.z = FXI(2); s.who[0].pl.yaw = 0; s.who[0].pl.pitch = -5000;       /* aimed along the gap beside it */
    r = player_raycast(w, &s.who[0].pl); CHECK(!r.hit || !(r.x == 4 && r.y == 101 && r.z == 4), "the gap beside it isn't the chest");
    s.who[0].pl.x = FXI(4) + 400;
    r = player_raycast(w, &s.who[0].pl); CHECK(r.hit && r.x == 4 && r.y == 101 && r.z == 4 && r.pz == 3, "a sixteenth on it is, by the side it was hit from");
    while (world_mesh_step(w, 1000)) { }
    CHECK(world_light(w, 4, 101, 4) >> 4 >= 14 && world_light(w, 8, 101, 8) >> 4 >= 14, "daylight reaches round it");
    for (m = world_column(w, 0, 0)->sec[6]->mesh; m; m = m->next) for (i = 0; i < m->n; i++) if (IS_CHEST_TEX(QUAD_TEX(&m->q[i]))) {
        uint16_t p[4][3];
        uint8_t uv[4][2];
        int k, v, out = 0, ex = m->q[i].x >> 2;
        chest_corners(&m->q[i], p, uv);
        for (v = 0; v < 4; v++) {
            for (k = 0; k < 3; k += 2) out |= ex < 7 ? p[v][k] < 64 || p[v][k] > 80 : p[v][k] < 128 || p[v][k] > 160;
            out |= p[v][1] < 80 || p[v][1] > 94 || uv[v][0] > 16 || uv[v][1] > 16;
        }
        CHECK(!out, "every face is where the chest is");
        n++;
    }
    /* one alone: 4 sides, a top, a latch of 5 faces. A large one: 2 long sides and a top of 4 parts, 2 ends, a latch of 2 fronts, 2 tops, 2 bottoms and 2 ends */
    CHECK(n == 10 + 12 + 2 + 8, "their faces: none where a large one's halves meet, none on the ground");
    printf("  2.0 chests: %d faces, 14 sixteenths each way\n", n);
    free(w);
}

/* ---- 2.0: small fixes: every grave on the map, the compass to the portal you came through, a cornered spider, a cocoa pod */
static void test_small20(void)
{
    static Sim s;
    World *w = new_world(2, 6000);
    SimIn in;
    int32_t at[8][3], tx, tz;
    int i, k, n, ok, hp, bites, low, hiss, pops;
    fx32 far = 0;
    world_reset(w, 4242, NULL);
    fill(w);

    known_floor(w, &s, &in);
    CHECK(graves_known(w, &s, &s.who[0], at, 8) == 0, "2.0: no graves yet");
    for (i = 0, ok = 1; i < 3; i++) {
        memset(&s.who[0].inv, 0, sizeof(s.who[0].inv));
        s.who[0].inv.s[0].item = B_COBBLE; s.who[0].inv.s[0].count = (uint8_t)(i + 1);
        s.who[0].pl.x = FXI(2 + i * 5) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(4) + 2048; s.who[0].fall_top = s.who[0].pl.y;
        known_step(w, &s, &in, 2);
        ok &= grave_make(w, &s, &s.who[0]);
    }
    n = graves_known(w, &s, &s.who[0], at, 8);
    CHECK(ok && n == 3 && at[0][0] == s.who[0].grave_x && at[0][1] == s.who[0].grave_y && at[0][2] == s.who[0].grave_z, "2.0: all three graves known, the newest first");
    for (i = 0; i < 3; i++) for (k = 0; k < i; k++) ok &= at[i][0] != at[k][0] || at[i][2] != at[k][2];
    CHECK(ok, "2.0: each grave once");
    CHECK(graves_known(w, &s, &s.who[0], at, 2) == 2, "2.0: no more than asked for");
    s.who[0].pl.x = FXI(500) + 2048;                          /* far off: they are put away with their land (ents_tick) */
    world_set_center(w, 500 >> 4, 0); fill(w);
    s.creative = 1; known_step(w, &s, &in, 40); s.creative = 0;
    for (i = 0, k = 0; i < ENT_MAX; i++) k += s.ent[i].kind == ENT_GRAVE;
    CHECK(!k && graves_known(w, &s, &s.who[0], at, 8) == 3, "2.0: and known when they are far away");
    s.who[0].pl.x = FXI(NETHER_X0 + 100);
    CHECK(graves_known(w, &s, &s.who[0], at, 8) == 0, "2.0: but not in the other realm");

    /* the compass: the near portal is not the one you came by */
    s.port_links = 2; memset(s.port_link, 0, sizeof(s.port_link));
    s.port_link[0][0] = 5; s.port_link[0][1] = 80; s.port_link[0][2] = 9; s.port_link[0][3] = NETHER_X0 + 900; s.port_link[0][5] = 33;
    s.port_link[1][0] = 70; s.port_link[1][1] = 80; s.port_link[1][3] = NETHER_X0 + 120; s.port_link[1][5] = 7;
    s.who[0].port_from[0] = 5; s.who[0].port_from[1] = 80; s.who[0].port_from[2] = 9;
    ok = sim_compass(&s, &s.who[0], &tx, &tz) && tx == NETHER_X0 + 900 && tz == 33;
    s.who[0].port_from[2] = 10;
    ok = ok && sim_compass(&s, &s.who[0], &tx, &tz) && tx == NETHER_X0 + 120 && tz == 7;
    CHECK(ok, "2.0: in the Molten Realm the compass points to the portal you came through, else the nearest");

    /* a spider in the open runs from you and never bites; in a closed corner it warns, nips once, and lets you be */
    world_set_center(w, 0, 0); fill(w);
    for (n = 0; n < 2; n++) {
        known_floor(w, &s, &in);
        s.rules[RULE_MONSTERS] = 0; s.time = DAY_TICKS / 2 + 1000;
        s.who[0].pl.z = FXI(n ? 11 : 9) - (n ? 400 : 0);
        if (n) for (k = 101; k < 104; k++) for (i = 0; i < 15; i++) if (k == 103 || i % 3 != 1 || i < 3) world_set(w, 7 + i % 3, k, 8 + i / 3, B_STONE);   /* a dead end, one wide, with a lid */
        fill(w);
        put_mob(&s, 0, MOB_SPIDER, 80, FXI(8) + 2048, FXI(101), n ? FXI(9) + 2048 : FXI(8));
        for (i = 0, hp = s.who[0].health, bites = low = hiss = 0; i < 300; i++) {
            fx32 d;
            sim_step(w, &s, &in);
            for (k = 0; k < s.snd_n; k++) hiss += !bites && s.snd[k].id == SND_MOB_IDLE && s.snd[k].arg == MOB_SPIDER;
            if (s.who[0].health < hp) { bites++; low = hp - s.who[0].health; }
            hp = s.who[0].health;
            d = s.mob[0].b.z - s.who[0].pl.z; if (d < 0) d = -d;
            if (d > far) far = d;
        }
        if (!n) CHECK(!bites && far > FXI(2), "2.0: with room, a spider keeps away and never bites");
        else {
            printf("  2.0: a cornered spider: %d bite of %d, %d hiss before it\n", bites, low, hiss);
            CHECK(bites == 1 && low == SPIDER_NIP && hiss >= 1 && !(s.mob[0].flags & MF_ANGRY), "2.0: cornered, it hisses, nips once, lightly, and stays calm");
        }
    }
    s.who[0].health = SPIDER_NIP; s.mob[0].timer = 0; s.who[0].food = 50;
    known_step(w, &s, &in, 0);
    for (i = 0; i < 60; i++) sim_step(w, &s, &in);
    CHECK(s.who[0].health >= SPIDER_NIP, "2.0: its nip never kills");

    /* rock with ores in it, closed in by more of it, is passed over: the faces and the ways through are the same as looked for */
    {
        uint32_t h[2] = { 0, 0 };
        int pass, sy, q = 0, secs = 0, bare = 0, x, z;
        const MeshChunk *m;
        world_reset(w, 1000, NULL); w->gen = 12; world_set_height(w, TALL_Y0, HEIGHT_OF(12));
        world_set_center(w, 40, 40); fill(w);
        for (pass = 0; pass < 2; pass++) {
            w->out_n = pass;                           /* one block drawn moving, far away: no short way */
            if (pass) { w->out[0].x = 900000; w->out[0].y = 0; w->out[0].z = 0; }
            for (z = 39; z <= 41; z++) for (x = 39; x <= 41; x++) for (sy = W_SY0(w); sy < W_SY1(w); sy++) {
                Column *c = world_column(w, x, z);
                mesh_section(w, c, sy);
                h[pass] = ow_crc32(h[pass], c->sec[sy]->conn, 6);
                for (k = 0, m = c->sec[sy]->mesh; m; m = m->next) { h[pass] = ow_crc32(h[pass], m->q, (size_t)m->n * sizeof(m->q[0])); k += m->n; }
                if (!pass) { q += k; secs++; bare += !k; }
            }
        }
        w->out_n = 0;
        printf("  2.0: %d sections, %d with no face, %d faces, the same either way %d\n", secs, bare, q, h[0] == h[1]);
        CHECK(h[0] == h[1] && bare > 20 && q > 1000, "2.0: rock passed over quickly draws the same");
    }
    /* no memory to read the player back: the world doesn't open, rather than open as if new and be written over */
    {
        static Save sv, sv2;
        WorldMeta m;
        memset(&m, 0, sizeof(m)); m.seed = 5; m.gen_version = 12; strcpy(m.name, "Short");
        mkdir("build/t_short20", 0777);
        CHECK(!system("rm -f build/t_short20/*") && save_create(&sv, "build/t_short20", &m), "2.0: a world");
        known_floor(w, &s, &in);
        s.who[0].inv.s[0].item = I_BREAD; s.who[0].inv.s[0].count = 3;
        CHECK(save_checkpoint(&sv, NULL, &s), "2.0: saved");
        save_test_fail_alloc = 1;
        ok = !save_open(&sv2, "build/t_short20") && save_nomem;
        save_test_fail_alloc = 0;
        CHECK(ok, "2.0: short of memory it stays shut");
        CHECK(save_open(&sv2, "build/t_short20") && sv2.has_player && sv2.sim.who[0].inv.s[0].count == 3, "2.0: and opens whole after");
    }
    /* cocoa: a pop, and the leafy rustle under it */
    known_floor(w, &s, &in);
    s.snd_n = 0;
    sim_sound_block(&s, SND_BREAK, B_COCOA, 8, 101, 9);
    for (i = pops = 0; i < s.snd_n; i++) pops += s.snd[i].id == SND_POP && s.snd[i].arg == 1;
    CHECK(pops == 1 && s.snd_n == 2, "2.0: a cocoa pod pops");
    s.snd_n = 0;
    sim_sound_block(&s, SND_BREAK, B_LEAVES, 8, 101, 9);
    CHECK(s.snd_n == 1, "2.0: leaves don't");
    free(w);
}

/* ---- 2.0: from the first tree to a diamond pickaxe in a new world of terrain 12, by the game's own rules: every block is dug
 * by holding the button with what is in hand, every drop picked up, every recipe made at the table, every ingot smelted in the
 * furnace. Only the walking and tunnelling between are skipped: the player is set down in a small pocket beside each block */
typedef struct { World *w; Sim s; SimIn in; Save sv; int32_t cx, cy, cz; int digs; uint32_t ticks; } Run20;
static Run20 R20;
static void run_step(int n) { while (n-- > 0) { memset(R20.s.mob, 0, sizeof(R20.s.mob)); sim_step(R20.w, &R20.s, &R20.in); R20.ticks++; } }
static int have20(item_t it) { return inv_count(&R20.s.who[0].inv, it); }
static void goto20(int32_t x, int32_t y, int32_t z)
{
    world_set_center(R20.w, floor_shift(x, 4), floor_shift(z, 4));
    world_set_eye(R20.w, y);
    fill(R20.w);
    R20.s.who[0].pl.x = FXI(x) + 2048; R20.s.who[0].pl.y = FXI(y); R20.s.who[0].pl.z = FXI(z) + 2048;
    R20.s.who[0].pl.vx = R20.s.who[0].pl.vy = R20.s.who[0].pl.vz = 0; R20.s.who[0].fall_top = R20.s.who[0].pl.y;
}
static int slot20(item_t it) { int i; for (i = 0; i < INV_N; i++) if (R20.s.who[0].inv.s[i].count && R20.s.who[0].inv.s[i].item == it) return i; return -1; }
static void move20(int a, int b) { R20.in.op = OP_MOVE; R20.in.a = (uint8_t)a; R20.in.b = (uint8_t)b; run_step(1); R20.in.op = 0; }
static int hold20(item_t it)                           /* into the hand: the hotbar slot it lies in, else the first */
{
    int k = it ? slot20(it) : -1;
    if (!it) { for (k = 0; k < HOTBAR_N && R20.s.who[0].inv.s[k].count; k++) { } if (k == HOTBAR_N) return 0; }
    if (k < 0) return 0;
    if (k >= HOTBAR_N) { move20(k, 0); k = 0; }
    R20.in.sel = (uint8_t)k;
    run_step(1);
    return R20.s.who[0].inv.sel == k && (it ? R20.s.who[0].inv.s[k].item == it : !R20.s.who[0].inv.s[k].count);
}
static int dig20(int32_t x, int32_t y, int32_t z)      /* 1 dug, 0 not a place to stand */
{
    static const int8_t DX[4] = { 1, -1, 0, 0 }, DZ[4] = { 0, 0, 1, -1 };
    World *w = R20.w;
    int d, k, j, wet;
    goto20(x, y + 1, z);
    for (d = 0; d < 4; d++) {
        int32_t px = x + DX[d], pz = z + DZ[d];
        for (k = wet = 0; k < 2; k++) for (j = 0; j < 4; j++) wet |= BLOCKS[world_get(w, px + DX[j], y + k, pz + DZ[j])].liquid;
        wet |= BLOCKS[world_get(w, px, y, pz)].liquid | BLOCKS[world_get(w, px, y + 1, pz)].liquid | BLOCKS[world_get(w, px, y + 2, pz)].liquid | BLOCKS[world_get(w, px, y - 1, pz)].liquid;
        if (wet) continue;
        world_set(w, px, y, pz, B_AIR); world_set(w, px, y + 1, pz, B_AIR);
        if (!BLOCKS[world_get(w, px, y - 1, pz)].solid) world_set(w, px, y - 1, pz, B_DIRT);
        if (!BLOCKS[world_get(w, x, y - 1, z)].solid) world_set(w, x, y - 1, z, B_DIRT);   /* so what falls out stays in reach */
        goto20(px, y, pz);
        run_step(2);
        for (k = 0; k < 4 && world_get(w, x, y, z) != B_AIR; k++) if (!dig_out(w, &R20.s, &R20.in, x, y, z) && !k && !aim_at(w, &R20.s, &R20.in, x, y, z)) break;
        if (world_get(w, x, y, z) != B_AIR) continue;
        R20.digs++;
        R20.in.yaw = (uint16_t)(DX[d] == 1 ? 49152 : DX[d] == -1 ? 16384 : DZ[d] == 1 ? 32768 : 0); R20.in.pitch = 0;
        run_step(12); R20.in.fwd = 1; run_step(12); R20.in.fwd = 0; run_step(6);   /* a step forward picks it up */
        return 1;
    }
    return 0;
}
static int wants20(bid_t b, item_t it, int tier)       /* a block that gives this item to that tier of pickaxe */
{
    if (b >= B_COUNT) return 0;
    if (it == B_LOG) return b == B_LOG;                /* an oak */
    return BLOCKS[b].drop == it && BLOCKS[b].tool == TOOL_PICK && BLOCKS[b].tier <= tier;
}
static int gather20(uint64_t seed, item_t it, int tier, int need)   /* the nearest land first, ring by ring */
{
    static bid_t o[SEC_CELLS];
    int r, cx, cz, sy, k, got = have20(it) + need, tries = 0;
    for (r = 0; r < 40; r++) for (cz = -r; cz <= r; cz++) for (cx = -r; cx <= r; cx++) {
        if ((cz != -r && cz != r) && (cx != -r && cx != r)) continue;
        for (sy = 14; sy >= -6; sy--) {
            int32_t X = floor_shift(R20.cx, 4) + cx, Z = floor_shift(R20.cz, 4) + cz;
            gen_section(seed, 12, X, sy, Z, o);
            for (k = 0; k < SEC_CELLS; k++) {
                int x, y, z;
                if (!wants20(o[k], it, tier)) continue;
                for (y = 0; y < 16; y++) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
                    if (!wants20(o[CIDX(x, y, z)], it, tier)) continue;
                    if (++tries > 60) return 0;
                    goto20(X * 16 + x, sy * 16 + y + 1, Z * 16 + z);
                    if (!wants20(world_get(R20.w, X * 16 + x, sy * 16 + y, Z * 16 + z), it, tier)) continue;   /* a cave or a place took it */
                    dig20(X * 16 + x, sy * 16 + y, Z * 16 + z);
                    if (have20(it) >= got) return 1;
                }
                break;
            }
        }
    }
    return 0;
}
static int home20(void) { goto20(R20.cx, R20.cy, R20.cz); run_step(2); return 1; }
static int make20(item_t it, int times)                /* at the table, two blocks south of the camp's middle */
{
    int k = have20(it), r = recipe_of(it);
    home20();
    if (r < 0 || !aim_at(R20.w, &R20.s, &R20.in, R20.cx, R20.cy, R20.cz + 2) || !(click(R20.w, &R20.s, &R20.in) & SIM_EV_OPEN_TABLE)) return 0;
    while (times-- > 0) { R20.in.craft = (uint16_t)(r + 1); run_step(1); R20.in.craft = 0; run_step(1); }
    move20(0, 0); R20.in.op = OP_CLOSE; run_step(1); R20.in.op = 0; run_step(1);
    return have20(it) > k;
}
static int smelt20(item_t raw, item_t out, int n)      /* in the furnace, two blocks north */
{
    int k, i, was = have20(out);
    home20();
    if (!aim_at(R20.w, &R20.s, &R20.in, R20.cx, R20.cy, R20.cz - 2) || !(click(R20.w, &R20.s, &R20.in) & SIM_EV_OPEN_FURNACE)) return 0;
    k = slot20(raw); if (k < 0) return 0;
    move20(k, SLOT_C + FURN_IN);
    k = slot20(I_COAL); if (k < 0) return 0;
    move20(k, SLOT_C + FURN_FUEL);
    run_step(n * 210);
    for (i = 0; i < INV_N && R20.s.who[0].inv.s[i].count; i++) { }
    move20(SLOT_C + FURN_OUT, i);
    for (i = 0; i < INV_N && R20.s.who[0].inv.s[i].count; i++) { }
    move20(SLOT_C + FURN_FUEL, i);
    R20.in.op = OP_CLOSE; run_step(1); R20.in.op = 0; run_step(1);
    return have20(out) == was + n;
}
static int refused20(uint64_t seed, item_t it, item_t tool)   /* the same ore with the pickaxe before: it breaks, and gives nothing */
{
    int was = have20(it), digs = R20.digs;
    static bid_t o[SEC_CELLS];
    int r, cx, cz, sy, x, y, z;
    if (!hold20(tool)) return 0;
    for (r = 0; r < 12; r++) for (cz = -r; cz <= r; cz++) for (cx = -r; cx <= r; cx++) for (sy = 14; sy >= -6; sy--) {
        int32_t X = floor_shift(R20.cx, 4) + cx, Z = floor_shift(R20.cz, 4) + cz;
        if ((cz != -r && cz != r) && (cx != -r && cx != r)) continue;
        gen_section(seed, 12, X, sy, Z, o);
        for (y = 0; y < 16; y++) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
            if (!wants20(o[CIDX(x, y, z)], it, 9)) continue;
            goto20(X * 16 + x, sy * 16 + y + 1, Z * 16 + z);
            if (!wants20(world_get(R20.w, X * 16 + x, sy * 16 + y, Z * 16 + z), it, 9)) continue;
            if (dig20(X * 16 + x, sy * 16 + y, Z * 16 + z)) return R20.digs == digs + 1 && have20(it) == was && count_item(&R20.s, it) == was;
        }
    }
    return 0;
}
static void test_tree_to_diamond20(void)
{
    static const struct { item_t raw, bar, tool, before; } STEP[4] = {
        { I_RAW_COPPER, I_COPPER_INGOT, I_COPPER_PICK, 0 }, { I_RAW_IRON, I_IRON_INGOT, I_IRON_PICK, I_WOOD_PICK },
        { I_RAW_TUNGSTEN, I_TUNGSTEN_INGOT, I_TUNGSTEN_PICK, I_COPPER_PICK }, { I_DIAMOND, 0, I_DIAMOND_PICK, I_IRON_PICK } };
    const uint64_t seed = 1000;
    const char *dir = "build/t_run20";
    WorldMeta m;
    item_t pick = I_WOOD_PICK;
    int x, y, z, k, ok, r;
    memset(&R20, 0, sizeof(R20)); memset(&m, 0, sizeof(m));
    R20.w = new_world(2, 6000);
    m.seed = seed; m.gen_version = 12; strcpy(m.name, "Tree to diamond");
    mkdir(dir, 0777);
    CHECK(!system("rm -f build/t_run20/*") && save_create(&R20.sv, dir, &m), "2.0: a new world");
    world_reset(R20.w, seed, &R20.sv);
    R20.w->gen = 12;
    world_set_height(R20.w, TALL_Y0, HEIGHT_OF(12));
    sim_init(&R20.s, 0);
    R20.s.time = 1000;
    for (k = 0; k < INV_N; k++) CHECK(!R20.s.who[0].inv.s[k].count, "2.0: with empty pockets");

    /* the first tree, by hand; planks, sticks and a table by hand */
    ok = gather20(seed, B_LOG, 0, 7);
    CHECK(ok, "2.0: seven logs from the nearest trees, by hand");
    if (!ok) return;
    r = recipe_of(B_PLANKS);
    for (k = 0; k < 7; k++) { R20.in.craft = (uint16_t)(r + 1); run_step(1); R20.in.craft = 0; run_step(1); }
    CHECK(have20(B_PLANKS) == 28 && !have20(B_LOG), "2.0: 28 planks");
    R20.in.craft = (uint16_t)(recipe_of(I_WOOD_PICK) + 1); run_step(1); R20.in.craft = 0;
    CHECK(!have20(I_WOOD_PICK), "2.0: no pickaxe without a table");
    for (k = 0; k < 3; k++) { R20.in.craft = (uint16_t)(recipe_of(I_STICK) + 1); run_step(1); R20.in.craft = 0; run_step(1); }
    R20.in.craft = (uint16_t)(recipe_of(B_TABLE) + 1); run_step(1); R20.in.craft = 0; run_step(1);
    CHECK(have20(I_STICK) == 12 && have20(B_TABLE) == 1, "2.0: twelve sticks and a crafting table");
    /* the camp: a level spot by the tree */
    R20.cx = fx_floor(R20.s.who[0].pl.x); R20.cz = fx_floor(R20.s.who[0].pl.z); R20.cy = gen_surface(seed, 12, R20.cx, R20.cz) + 1;
    goto20(R20.cx, R20.cy, R20.cz);
    for (z = -3; z <= 3; z++) for (x = -3; x <= 3; x++) for (y = -1; y < 5; y++) world_set(R20.w, R20.cx + x, R20.cy + y, R20.cz + z, y < 0 ? B_GRASS : B_AIR);
    home20();
    ok = hold20(B_TABLE) && aim_at(R20.w, &R20.s, &R20.in, R20.cx, R20.cy - 1, R20.cz + 2);
    click(R20.w, &R20.s, &R20.in);
    CHECK(ok && world_get(R20.w, R20.cx, R20.cy, R20.cz + 2) == B_TABLE, "2.0: the table put down");
    CHECK(make20(I_WOOD_PICK, 1), "2.0: a wooden pickaxe at the table");

    CHECK(hold20(I_WOOD_PICK) && gather20(seed, B_COBBLE, 1, 12), "2.0: cobble with it");
    CHECK(hold20(I_WOOD_PICK) && gather20(seed, I_COAL, 1, 5), "2.0: coal with it");
    CHECK(make20(B_FURNACE, 1), "2.0: a furnace");
    home20();
    ok = hold20(B_FURNACE) && aim_at(R20.w, &R20.s, &R20.in, R20.cx, R20.cy - 1, R20.cz - 2);
    click(R20.w, &R20.s, &R20.in);
    CHECK(ok && state_base(world_get(R20.w, R20.cx, R20.cy, R20.cz - 2)) == B_FURNACE, "2.0: put down too");

    for (k = 0; k < 4; k++) {
        char what[96];
        snprintf(what, sizeof(what), "2.0: %s is too hard for a %s", item_info(STEP[k].raw)->name, STEP[k].before ? item_info(STEP[k].before)->name : "");
        if (STEP[k].before) CHECK(refused20(seed, STEP[k].raw, STEP[k].before), what);
        snprintf(what, sizeof(what), "2.0: three %s with the %s", item_info(STEP[k].raw)->name, item_info(pick)->name);
        CHECK(hold20(pick) && gather20(seed, STEP[k].raw, item_info(pick)->tier, 3), what);
        snprintf(what, sizeof(what), "2.0: three %s smelted", STEP[k].bar ? item_info(STEP[k].bar)->name : "");
        if (STEP[k].bar) { CHECK(have20(STEP[k].raw) >= 3 && smelt20(STEP[k].raw, STEP[k].bar, 3), what); }
        snprintf(what, sizeof(what), "2.0: the %s", item_info(STEP[k].tool)->name);
        CHECK(make20(STEP[k].tool, 1), what);
        if (!have20(STEP[k].tool)) break;
        pick = STEP[k].tool;
    }
    CHECK(have20(I_DIAMOND_PICK) == 1, "2.0: from the first tree to a diamond pickaxe");
    CHECK(R20.s.who[0].health > 0 && !R20.s.who[0].has_grave, "2.0: and alive");
    printf("  2.0: tree to diamond: %d blocks dug, %u ticks, home at %d %d %d\n", R20.digs, (unsigned)R20.ticks, (int)R20.cx, (int)R20.cy, (int)R20.cz);
    free(R20.w);
}

/* ---- 2.0.1: the lists of limits, and more than one player ---- */
static void test_limits201(void)
{
    /* written out: a number moved by accident shows here. The DSi's are 2.0's (2.1 gave the PC more living land) */
    static const struct { const char *name; int dsi, pc; } WAS[] = {
        { "land", 1, 4 }, { "creatures", 24, 100 }, { "vehicles", 8, 24 }, { "arrows", 16, 64 }, { "falling", 32, 128 }, { "drops", 128, 512 },
        { "ents", 1024, 1024 }, { "updates", 512, 2048 }, { "updates_tick", 64, 256 }, { "far_groups", 0, 3 }, { "wires", 256, 256 }, { "burnouts", 24, 24 },
        { "view", 3, 11 }, { "mesh", 4500, 60000 }, { "light_queue", 8192, 16384 }, { "particles", 36, 400 }, { "shadows", 6, 32 }, { "stars", 24, 320 } };
    int i, k, n = 0;
    for (i = 0; i < ow_limit_count; i++) {
        const OwLimitRow *r = &ow_limit_rows[i];
        CHECK(r->of[OW_DSI] <= r->of[OW_MIDDLE] && r->of[OW_MIDDLE] <= r->of[OW_PC], "a bigger machine never has less");
        for (k = 0; k < (int)(sizeof(WAS) / sizeof(WAS[0])); k++)
            if (!strcmp(r->name, WAS[k].name)) { n++; CHECK(r->of[OW_DSI] == WAS[k].dsi && r->of[OW_PC] == WAS[k].pc, "a limit as written here"); }
    }
    CHECK(n == (int)(sizeof(WAS) / sizeof(WAS[0])), "every limit is in the list");
    CHECK(ow_same_rules(OW_PC, OW_PC) && !ow_same_rules(OW_DSI, OW_PC) && !ow_same_rules(OW_MIDDLE, OW_DSI), "2.1: a replay says by whose list it was made");
}

/* 2.1: a PC's living land: how far it reaches, a world with more in it than a DSi holds, there and back, and replays */
static int count21(const Sim *s, const Park *p, int what)   /* 0 dropped items, 1 animals and vehicles, 2 falling blocks, 3 waiting changes */
{
    int i, n = 0;
    uint32_t k;
#define MINE21(it) ((it) == B_DIRT || (it) == I_IRON_PICK)   /* falling sand can land as an item of its own */
    if (what == 0) for (i = 0; i < DROP_MAX; i++) n += MINE21(s->drop[i].k.item) ? s->drop[i].k.count : 0;
    if (what == 1) for (i = 0; i < MOB_MAX; i++) n += s->mob[i].health && !rules_monster(s->mob[i].kind);
    if (what == 2) for (i = 0; i < FALL_MAX; i++) n += s->fall[i].id != 0;
    if (what == 3) n = s->nticks;
    if (what == 1) for (k = 0; k < p->n; k++) n += !rules_monster(p->rec[k * PARK_BYTES + 29]);
    else for (k = 0; k < p->over_n; k++) {
        const uint8_t *r = p->over + k * OVER_BYTES;
        n += what == 0 && r[0] == OVER_DROP && MINE21(ow_r16(r + 17)) ? r[19] : what == 2 ? r[0] == OVER_FALL : what == 3 && r[0] == OVER_UPDATE;
    }
    return n;
}
static void test_living21(void)
{
    World *w = new_world(5, 30000), *b = new_world(5, 30000);
    static Sim s, t;
    static Save sv, sv2;
    static uint8_t buf[SIM_PACK_BYTES];
    WorldMeta m;
    SimIn in;
    uint32_t r = 5, dg, tk;
    int i, k, full, had[4], ok;
    int32_t x0, y;
    memset(&in, 0, sizeof(in));
    memset(&m, 0, sizeof(m));
    m.seed = 4242; m.gen_version = GEN_VERSION; m.height = HEIGHT_OF(GEN_VERSION); m.min_y = Y0_OF(GEN_VERSION);
    for (k = 0; k < 2; k++) {                           /* the same spot by both lists: a pig and a dropped block 60 blocks off */
        sim_machine = k ? OW_PC : OW_DSI;
        world_reset(w, m.seed, NULL); world_set_height(w, Y0_OF(GEN_VERSION), HEIGHT_OF(GEN_VERSION)); w->gen = GEN_VERSION;
        sim_init(&s, 1);
        y = 200;
        s.who[0].pl.x = FXI(8); s.who[0].pl.z = FXI(8); s.who[0].pl.y = FXI(y); s.who[0].pl.flying = 1;
        world_set_center(w, 0, 0); fill(w);
        s.mob[0].kind = MOB_PIG; s.mob[0].health = 50; s.mob[0].size = 1;
        s.mob[0].b.x = FXI(68); s.mob[0].b.z = FXI(8); s.mob[0].b.y = FXI(y);
        s.drop[0].k.item = B_DIRT; s.drop[0].k.count = 1; s.drop[0].x = FXI(8); s.drop[0].z = FXI(-50); s.drop[0].y = FXI(y);
        for (i = 0; i < 10; i++) sim_step(w, &s, &in);
        CHECK((s.mob[0].b.y < FXI(y)) == k && (s.drop[0].y < FXI(y)) == k, k ? "2.1: on a PC the land 60 blocks away is alive" : "2.1: on a DSi it waits, as before");
    }
    /* a busy PC world: saved, opened on a PC and on a DSi */
    CHECK(system("rm -rf build/w21; mkdir -p build/w21") == 0 && save_create(&sv, "build/w21", &m), "2.1: a world");
    world_reset(w, m.seed, &sv); sv.live = &w->park;
    sim_init(&s, 1);
    s.who[0].pl.x = FXI(8); s.who[0].pl.z = FXI(8); s.who[0].pl.y = FXI(y); s.who[0].pl.flying = 1;
    world_set_center(w, 0, 0); fill(w);
    for (i = 0; i < 2000; i++) sim_step(w, &s, &in);
    for (i = k = 0; i < MOB_MAX; i++) k += s.mob[i].health != 0;
    CHECK(k > 24, "2.1: a PC's land fills with more creatures than a DSi has room for");
    for (i = 0; i < 90; i++) {                          /* more of everything than the DSi's list */
        Mob *q = &s.mob[i % MOB_MAX];
        if (q->health) continue;
        r = r * 1664525u + 1013904223u;
        q->kind = i % 9 == 0 ? MOB_MINECART : i % 9 == 1 ? MOB_WOLF : MOB_COW; q->health = 20; q->size = 1; if (q->kind == MOB_WOLF) q->flags = MF_TAMED;
        q->b.x = FXI((int32_t)(r >> 8) % 120 - 50); q->b.z = FXI((int32_t)(r >> 16) % 120 - 50); q->b.y = FXI(y);
    }
    for (i = 0; i < 400; i++) {
        r = r * 1664525u + 1013904223u;
        s.drop[i].k.item = i % 2 ? B_DIRT : I_IRON_PICK; s.drop[i].k.count = 1; s.drop[i].k.used = (uint16_t)(i % 2 ? 0 : i % 100); s.drop[i].age = (uint16_t)i;
        s.drop[i].x = FXI((int32_t)(r >> 8) % 120 - 50); s.drop[i].z = FXI((int32_t)(r >> 16) % 120 - 50); s.drop[i].y = FXI(y);
    }
    for (i = 0; i < 100; i++) { s.fall[i].id = B_SAND; s.fall[i].x = FXI(i - 50) + 2048; s.fall[i].z = FXI(i % 7) + 2048; s.fall[i].y = FXI(y + 20); s.fall[i].vx = i; }
    for (i = 0; i < 1500; i++) { BlockTick *u = &s.tick[s.nticks++]; u->x = i % 120 - 50; u->z = i / 120 - 5; u->y = (int16_t)(i % 2 ? 60 : -20); u->wait = (uint16_t)(1 + i % 9); if (s.nticks >= 2000) break; }
    for (i = 0; i < 4; i++) had[i] = count21(&s, &w->park, i);
    CHECK(save_checkpoint(&sv, w, &s), "2.1: a busy PC world saves");
    sim_machine = OW_PC;
    CHECK(save_open(&sv2, "build/w21") && sim_digest(&sv2.sim) != 0, "2.1: and opens");
    for (ok = 1, i = 0; i < 4; i++) ok &= count21(&sv2.sim, &sv2.park, i) == had[i];
    for (i = 0; i < MOB_MAX; i++) ok &= !memcmp(&s.mob[i].b.x, &sv2.sim.mob[i].b.x, 24) && s.mob[i].kind == sv2.sim.mob[i].kind && s.mob[i].ride == sv2.sim.mob[i].ride && s.mob[i].foe == sv2.sim.mob[i].foe;
    for (i = 0; i < 400; i++) ok &= !memcmp(&s.drop[i].k, &sv2.sim.drop[i].k, sizeof(Slot)) && s.drop[i].x == sv2.sim.drop[i].x && s.drop[i].age == sv2.sim.drop[i].age;
    for (i = 0; i < s.nticks; i++) ok &= s.tick[i].x == sv2.sim.tick[i].x && s.tick[i].y == sv2.sim.tick[i].y && s.tick[i].wait == sv2.sim.tick[i].wait;
    for (i = 0; i < 100; i++) ok &= s.fall[i].x == sv2.sim.fall[i].x && s.fall[i].vx == sv2.sim.fall[i].vx;
    CHECK(ok && !sv2.park.over_n, "2.1: on a PC everything is back in its own place");
    sim_machine = OW_DSI;
    CHECK(save_open(&sv2, "build/w21"), "2.1: a DSi opens it too");
    for (ok = 1, i = 0; i < 4; i++) ok &= count21(&sv2.sim, &sv2.park, i) == had[i];
    for (k = i = 0; i < MOB_MAX; i++) k += sv2.sim.mob[i].health != 0;
    CHECK(ok && k <= 32 && sv2.sim.nticks <= 512 && sv2.park.over_n > 1000, "2.1: with nothing lost: what is too much waits");
    for (i = k = 0; i < MOB_MAX; i++) k += sv2.sim.mob[i].health && rules_monster(sv2.sim.mob[i].kind);
    CHECK(k <= MONSTERS_MAX, "2.1: and no more monsters than a DSi's night has");
    t = sv2.sim;
    world_reset(b, m.seed, &sv2); sv2.live = &b->park;   /* the DSi plays on, saves, and the PC gets the rest back */
    world_set_center(b, 0, 0); fill(b);
    x0 = count21(&t, &b->park, 0);
    for (full = 0, i = 0; i < 300; i++) { sim_step(b, &t, &in); for (k = 0, ok = 0; k < MOB_MAX; k++) ok += t.mob[k].health != 0; if (ok > full) full = ok; }
    /* (the herd fell out of the sky: what it leaves behind pushes a few things out of a full list, as it always did) */
    CHECK(full <= 32 && count21(&t, &b->park, 0) >= x0 - 8, "2.1: played on a DSi, its slots hold and the items stay");
    x0 = count21(&t, &b->park, 0);
    CHECK(save_checkpoint(&sv2, b, &t), "2.1: saved there");
    sim_machine = OW_PC;
    CHECK(save_open(&sv, "build/w21") && count21(&sv.sim, &sv.park, 0) == x0, "2.1: and the PC finds every item again");
    t = sv.sim;
    world_reset(w, m.seed, &sv); sv.live = &w->park; world_set_center(w, 0, 0); fill(w);
    for (i = 0; i < 40; i++) sim_step(w, &t, &in);
    for (i = k = 0; i < (int)w->park.over_n; i++) k += w->park.over[i * OVER_BYTES] == OVER_DROP;   /* (changes deep under you wait until you go down) */
    CHECK(k < 40 && count21(&t, &w->park, 0) == x0, "2.1: and has room for them, but for a quarter of its list kept free");
    /* the packed form, and a replay by each list */
    for (k = 0; k < 2; k++) {
        Recorder rec;
        int whole;
        sim_machine = k ? OW_PC : OW_DSI;
        world_reset(b, 99, NULL); b->gen = 5;
        sim_init(&s, 0);
        s.who[0].pl.x = FXI(8); s.who[0].pl.z = FXI(8); s.who[0].pl.y = FXI(gen_surface(99, 5, 8, 8) + 1); s.time = 13000;
        world_set_center(b, 0, 0); fill(b);
        CHECK(rec_start(&rec, "build/t21.orp", 99, 5, &s, &b->park), "2.1: a replay starts");
        for (i = 0; i < 600; i++) {
            in.fwd = i / 100 % 2; in.yaw = (uint16_t)(i * 50);
            world_set_center(b, fx_floor(s.who[0].pl.x) >> 4, fx_floor(s.who[0].pl.z) >> 4); fill(b);
            rec_tick(&rec, &in); sim_step(b, &s, &in);
        }
        CHECK(rec_finish(&rec, &s), "2.1: and ends");
        sim_pack(&s, buf); sim_unpack(&t, buf);
        CHECK(sim_digest(&t) == sim_digest(&s) && sim_pack_bytes(k ? OW_PC : OW_DSI) <= sizeof(buf), "2.1: packed and back");
        sim_machine = k ? OW_DSI : OW_PC;               /* the other machine's list is the one in use: the file says its own */
        CHECK(replay_run(w, "build/t21.orp", &dg, &tk, &whole) == 1 && whole && tk == 600, k ? "2.1: a PC's replay plays" : "2.1: a DSi's replay plays on a PC");
    }
    CHECK(sim_pack_bytes(OW_DSI) < sim_pack_bytes(OW_PC), "2.1: a DSi's start state is no longer than it was");
    sim_machine = OW_DSI;
    world_reset(w, 1, NULL); world_reset(b, 1, NULL);
    free(w); free(b);
}

/* a signal flare saved while it burned came back as an arrow, and fell */
static void test_flare201(void)
{
    static Sim s, t;
    static uint8_t buf[SIM_PACK_BYTES];
    sim_init(&s, 0);
    s.who[0].inv.s[0].item = I_FLARE; s.who[0].inv.s[0].count = 2;
    CHECK(flare_fire(&s, &s.who[0]) == SIM_EV_SHOT && s.arrow[0].from == ARROW_FLARE && s.who[0].inv.s[0].count == 1, "a flare goes up");
    s.arrow[0].pad = 1;                                 /* hanging in the air */
    sim_pack(&s, buf); sim_unpack(&t, buf);
    CHECK(t.arrow[0].from == ARROW_FLARE && t.arrow[0].pad == 1 && t.arrow[0].age == s.arrow[0].age, "and is still a flare after it's saved and opened");
}

static int apart201(const Sim *s) { return (fx_floor(s->who[1].pl.x) - fx_floor(s->who[0].pl.x)); }
static uint32_t pair201(World *w, Sim *s, const SimIn in[2], int n)   /* ticks for both; what happened to who[1] */
{
    uint32_t ev = 0;
    while (n--) { sim_step(w, s, in); ev |= s->who[1].ev; }
    return ev;
}
static void test_two201(void)
{
    static Sim s, t;
    World *w = new_world(2, 6000);
    Person *a = &s.who[0], *b = &s.who[1];
    SimIn in[2];
    Mob *m;
    uint32_t ev, dg[2];
    int i, run, far0, far1;
    world_reset(w, 4242, NULL);
    w->gen = 4;
    fill(w);
    arena(w, 0);
    sim_init(&s, 0);
    s.time = 1000;
    s.spawn_x = 4; s.spawn_y = 101; s.spawn_z = 8;
    a->pl.x = FXI(8) + 2048; a->pl.y = FXI(101); a->pl.z = FXI(8) + 2048; a->fall_top = a->pl.y;
    CHECK(s.people == 1 && sim_join(&s) == b && s.people == 2 && !sim_join(&s), "a second player joins, and no third");
    CHECK(b->health == HEALTH_MAX && b->food == FOOD_MAX && fx_floor(b->pl.x) == 4 && fx_floor(b->pl.y) == 101, "well, fed, and where the world begins");
    memset(in, 0, sizeof(in));
    pair201(w, &s, in, 5);

    /* each walks their own way */
    i = apart201(&s);
    in[1].fwd = 1; in[1].yaw = 49152;                   /* toward -x */
    pair201(w, &s, in, 10);
    CHECK(fx_floor(a->pl.x) == 8 && apart201(&s) < i, "one walks, the other stands still");
    in[1].fwd = 0;

    /* each has their own bag, hand and health */
    b->inv.s[0].item = I_BREAD; b->inv.s[0].count = 2; b->food = 40;
    in[1].press = SIM_PLACE; in[1].held = SIM_PLACE; in[1].pitch = 0;
    ev = pair201(w, &s, in, 1);
    in[1].press = 0; in[1].held = 0;
    CHECK((ev & SIM_EV_ATE) && b->inv.s[0].count == 1 && b->food > 40 && a->food == FOOD_MAX && !a->inv.s[0].count, "one eats their own bread");
    i = sim_hurt(&s, b, 30, HURT_FALL) != 0;
    CHECK(!i && (b->ev & SIM_EV_HURT) && b->health == HEALTH_MAX - 30 && a->health == HEALTH_MAX, "one is hurt, not the other");

    /* what lies on the ground goes to whoever stands by it */
    sim_drop_item(&s, b->pl.x, b->pl.y + 1024, b->pl.z, I_DIAMOND, 1);
    ev = pair201(w, &s, in, 40);
    CHECK((ev & SIM_EV_PICKED) && count_item(&s, I_DIAMOND) == 0 && inv_count(&b->inv, I_DIAMOND) == 1, "picked up by the one it fell beside");

    /* a monster goes for the nearest */
    a->pl.x = FXI(13) + 2048; b->pl.x = FXI(0) + 2048; a->pl.z = b->pl.z = FXI(8) + 2048;
    s.time = 18000;
    memset(s.mob, 0, sizeof(s.mob));
    m = mob_add(&s, MOB_ZOMBIE, 4, 101, 8);
    CHECK(m != NULL, "a zombie");
    for (ev = 0, i = 0; i < 200 && !(ev & SIM_EV_HURT); i++) {
        int k;
        for (k = 1; k < MOB_MAX; k++) s.mob[k].health = 0;
        ev |= pair201(w, &s, in, 1);
    }
    CHECK((ev & SIM_EV_HURT) && a->health == HEALTH_MAX, "the zombie goes for whoever is nearer");
    memset(s.mob, 0, sizeof(s.mob));

    /* one dies: their things in their own grave, back where the world began; the other goes on */
    far0 = inv_count(&b->inv, I_BREAD);
    a->inv.s[3].item = I_COAL; a->inv.s[3].count = 5;
    s.time = 1000;
    b->pl.x = FXI(0) + 2048; b->pl.y = FXI(101); b->fall_top = b->pl.y; b->pl.vx = b->pl.vy = b->pl.vz = 0;
    pair201(w, &s, in, 2);
    sim_hurt(&s, b, 1000, HURT_FALL);
    ev = pair201(w, &s, in, 1);
    CHECK((ev & SIM_EV_DIED) && b->health == HEALTH_MAX && fx_floor(b->pl.x) == 4 && !inv_count(&b->inv, I_BREAD) && far0 == 1, "one dies and comes back with nothing");
    CHECK(b->has_grave && !a->has_grave && inv_count(&a->inv, I_COAL) == 5 && a->health > HEALTH_MAX / 2, "the other keeps everything");

    /* a bed is one player's; the night waits until both sleep */
    s.time = 14000;
    memset(s.mob, 0, sizeof(s.mob));
    s.rules[RULE_MONSTERS] = 0;
    a->sleeping = 1; a->sleep_from = s.time; a->has_bed = 1; a->bed_x = 8; a->bed_y = 101; a->bed_z = 8;
    far1 = (int)s.time;
    pair201(w, &s, in, 50);
    CHECK(a->sleeping && (int)s.time == far1 + 50, "asleep alone, the night goes at its own pace");
    b->sleeping = 1; b->sleep_from = s.time; b->has_bed = 1; b->bed_x = 4; b->bed_y = 101; b->bed_z = 8;
    for (i = 0; i < SLEEP_TICKS + 5 && (a->sleeping || b->sleeping); i++) pair201(w, &s, in, 1);
    CHECK(!a->sleeping && !b->sleeping && s.time % DAY_TICKS < 1000, "both asleep: morning for both");

    /* and the same twice: nothing about two players is left to chance */
    for (run = 0; run < 2; run++) {
        uint32_t r = 77;
        world_reset(w, 4242, NULL); w->gen = 4; fill(w); arena(w, 0);
        sim_init(&t, 0);
        t.spawn_x = 4; t.spawn_y = 101; t.spawn_z = 8; t.time = 15000;
        t.who[0].pl.x = FXI(8) + 2048; t.who[0].pl.y = FXI(101); t.who[0].pl.z = FXI(8) + 2048;
        sim_join(&t);
        for (i = 0; i < INV_N; i++) { t.who[i & 1].inv.s[i].item = i & 2 ? I_BOW : I_ARROW; t.who[i & 1].inv.s[i].count = 1; }
        for (i = 0; i < 2000; i++) {
            int k;
            for (k = 0; k < 2; k++) {
                r = r * 1103515245u + 12345u;
                in[k].fwd = (int8_t)(r >> 16 & 1); in[k].yaw = (uint16_t)((r >> 20) * 16); in[k].pitch = -3000;
                in[k].held = (uint8_t)(r >> 17 & 1 ? SIM_BREAK : SIM_PLACE); in[k].press = (uint8_t)(r >> 24 & 7 ? 0 : in[k].held); in[k].sel = (uint8_t)((r >> 27) % 9);
            }
            world_set_center(w, floor_shift(fx_floor(t.who[0].pl.x), 4), floor_shift(fx_floor(t.who[0].pl.z), 4));
            while (world_stream(w, 1)) { }
            sim_step(w, &t, in);
        }
        dg[run] = sim_digest(&t);
    }
    CHECK(dg[0] == dg[1], "two players, twice the same");
    printf("  two players 2.0.1: each walks, eats, carries, is hurt, dies and sleeps alone; digest %08lX\n", (unsigned long)dg[0]);
    free(w);
}

int main(int argc, char **argv)
{
    World *a, *b;
    uint32_t h1, h2;
    (void)argv;
    mkdir("build", 0777);
    sim_machine = OW_DSI;                               /* 2.1: what follows was written for the DSi's list; test_living21 is a PC's */
    test_limits201();
    test_living21();
    if (argc > 1) { printf("%s\n", fails ? "FAILED" : "ok"); return fails != 0; }   /* just the newest tests */
    test_flare201();
    test_two201();
    test_first198();
    test_cut198();
    test_found198();
    a = new_world(2, 6000); b = new_world(2, 6000);
    test_math();
    test_load_order(a, b);
    test_light(a);
    test_mesh(a);
    test_save(a, b);
    test_stash(a, b);
    test_states(a);
    test_sim(a);
    test_survival(a);
    test_shapes(a);
    test_world05();
    test_mobs06();
    test_mobs061();
    test_redstone07();
    test_gaps071();
    test_fixes072();
    test_polish073();
    test_farm08();
    test_home08();
    test_signs08();
    test_bugs093();
    test_left093();
    test_qol094();
    test_terrain095();
    test_fixes081();
    test_left081();
    test_speed082();
    test_bugs081();
    test_bugs082();
    test_map083();
    test_audit083();
    test_gen09();
    test_fire09();
    test_weather09();
    test_ride09();
    test_music09();
    test_bugs091();
    test_speed091();
    test_light094();
    test_parity093();
    test_dsi094();
    test_under095();
    test_tex096();
    test_rules097();
    test_fixes11();
    test_names12();
    test_bugs12();
    test_heights122();
    test_tall123();
    test_speed124();
    test_stones13();
    test_speed131();
    test_shapes14();
    test_fixes141();
    test_woods15();
    test_packed161();
    test_tall162();
    test_terrain163();
    test_terrain12();
    test_places198();
    test_tools164();
    test_deep165();
    test_lands172();
    test_ground173();
    test_plants174();
    test_trees175();
    test_snow176();
    test_lands_dsi17();
    test_herds181();
    test_catchup182();
    test_rest182();
    test_night183();
    test_night184();
    test_goon184();
    test_ents19();
    test_cover19();
    test_skin198();
    test_you198();
    test_grass198();
    test_own198();
    test_steps19();
    test_corners19();
    test_bars198();
    test_gear198();
    test_known198();
    test_small20();
    test_tree_to_diamond20();
    test_numbers();
    test_room198();
    test_chest20();
    test_island199();
    test_isle_stops199();
    h1 = core_check(a);
    h2 = core_check(new_world(4, 100));
    CHECK(h1 == h2, "self-check depends on view radius");
    printf("  self-check hash: %08X\n", (unsigned)h1);
    printf(fails ? "%d FAILURES\n" : "all core tests passed\n", fails);
    return fails != 0;
}
