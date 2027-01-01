/* .oww world saves, format 2. SPDX-License-Identifier: MIT
 *
 * A world is a folder holding:
 *   world.meta       format and reader versions, generator, seed, mode, name, height (written once)
 *   r.<x>.<z>.orr    one file per 32 x 32 columns: an append-only log of records
 *   level.oww        append-only log of COMMIT records; each lists the committed length of every
 *                    region file plus the player, inventory, health, time, chests and furnaces
 *
 * A checkpoint appends its records to the region files, syncs them, and only then appends one
 * COMMIT to level.oww. Region files are read only up to the length the last valid COMMIT names, so
 * a power cut at any point leaves either the whole old checkpoint or the whole new one, across all
 * files. Block ids are never stored: every section carries a palette of block names with
 * properties ("oak_log[axis=x]"), so adding or reordering blocks never breaks old worlds.
 * Records of kinds this build does not know are indexed and copied untouched by compaction.
 * All integers are little-endian, field by field.
 */
#include "core.h"
#include "sim_int.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REC_MAGIC 0x3252564Fu          /* "OVR2" */
#define HDR_LEN   OW_REC_HDR
/* 2.1: a PC's world can hold more than the DSi's list, for which 240,000 is enough */
#define PAY_MAX   (240000 + (MOB_MAX - 32) * 72 + (DROP_MAX - 128) * 24 + (TICK_MAX - 512) * 12 + (FALL_MAX - 32) * 27)               /* 0.8.3: was 42000; a commit with 1024 full chests is about 215 KB */
#define MAX_POS   0xFFFFFFFFu
#define META_LEN  64
enum { R_SECTION = 1, R_COMMIT = 3, R_COMMIT2 = 4 };   /* COMMIT: format 2 (0.3), COMMIT2: format 3 (0.4) */  /* 16..254 are for records of other kinds */

static bid_t secbuf[SEC_CELLS];          /* 1.6.1: a packed section unpacked, to write */
static uint8_t *recbuf;                /* 1.2.3: from malloc, PAY_MAX at first and more for a commit naming many regions */
static int stash_find(const Save *s, int32_t cx, int sy, int32_t cz);

uint32_t ov_crc32_blocks(uint32_t crc, const bid_t b[SEC_CELLS])
{
    uint8_t lo[SEC_CELLS], hi[SEC_CELLS];
    int i, any = 0;
    for (i = 0; i < SEC_CELLS; i++) { lo[i] = (uint8_t)b[i]; hi[i] = (uint8_t)(b[i] >> 8); any |= hi[i]; }
    crc = ow_crc32(crc, lo, SEC_CELLS);
    return any ? ow_crc32(crc, hi, SEC_CELLS) : crc;
}

static void join(char *out, const char *dir, const char *name)
{
    snprintf(out, SAVE_PATH_MAX + 32, "%s/%s", dir, name);
}

static void region_path(char *out, const Save *s, int32_t rx, int32_t rz, const char *ext)
{
    snprintf(out, SAVE_PATH_MAX + 32, "%s/r.%d.%d.%s", s->dir, (int)rx, (int)rz, ext);
}

/* every file of a world is a log of ow-core records with this magic; the payload sits at
 * recbuf + HDR_LEN, and the header's sub byte holds the section y, keys a and b the column */
static OwLog LOG = { REC_MAGIC, NULL, 0 };
int save_test_region_cap;

/* 1.2.3: room in recbuf for a payload of pay bytes; 0 = out of memory */
void (*save_low_memory)(void);          /* 1.9: set by a platform with memory it can give back (the DSi's draw lists) */
int save_nomem;                         /* 1.9: the last save found no memory for its buffer; 2.0: or the last open */
int save_test_fail_alloc;               /* tests: the next n tries to make the buffer fail, as if memory were short */
static int rec_room(uint32_t pay)
{
    uint8_t *b;
    if (pay <= LOG.pay_max && recbuf && !save_test_fail_alloc) return 1;
    if (pay < PAY_MAX) pay = PAY_MAX;
    if (pay > 0x4000000u) { save_nomem = 1; return 0; }
    b = save_test_fail_alloc > 0 ? (save_test_fail_alloc--, NULL) : (uint8_t *)realloc(recbuf, (size_t)HDR_LEN + pay + 4);
    if (!b && save_low_memory) {                /* 1.9: what can be made again is given back, then once more */
        save_low_memory();
        b = save_test_fail_alloc > 0 ? (save_test_fail_alloc--, NULL) : (uint8_t *)realloc(recbuf, (size_t)HDR_LEN + pay + 4);
    }
    if (!b) { save_nomem = 1; return 0; }
    recbuf = LOG.buf = b;
    LOG.pay_max = pay;
    return 1;
}

/* 1.2.3: the world's list of regions holds n */
static int lv_room(Save *s, int n)
{
    LevelRegion *l;
    int cap;
    if (n <= s->lv_cap && s->lv) return 1;
    if (save_test_region_cap && n > save_test_region_cap) return 0;
    cap = n < 64 ? 64 : n + n / 2;
    if (!(l = (LevelRegion *)realloc(s->lv, sizeof(LevelRegion) * (size_t)cap))) return 0;
    s->lv = l; s->lv_cap = cap;
    return 1;
}

/* 1.2.3: a working copy of a list of regions (one at a time) */
static LevelRegion *scratch_lv(int n)
{
    static LevelRegion *b;
    static int cap;
    LevelRegion *l;
    if (n <= cap && b) return b;
    if (!(l = (LevelRegion *)realloc(b, sizeof(LevelRegion) * (size_t)(n + 64)))) return NULL;
    b = l; cap = n + 64;
    return b;
}

/* 1.2.3: memset a Save but keep what it has taken from malloc */
static void save_clear(Save *s)
{
    LevelRegion *lv = s->lv;
    SecLoc *secs = s->secs;
    int cap = s->lv_cap, rows = s->secs_rows;
    Park pk = s->park;                                  /* 1.8.1: its memory is kept, emptied */
    memset(s, 0, sizeof(*s));
    s->lv = lv; s->lv_cap = cap; s->secs = secs; s->secs_rows = rows;
    s->park = pk; park_clear(&s->park);
}

/* 1.2.3: the regions' section tables, sized by the world's height in world.meta (-96 to 287 at most since 1.6; 0 to 127 for
 * worlds made before it). Sections outside it are kept as other records, as before */
static int secs_setup(Save *s)
{
    int lo = 0, rows = WORLD_SECS_Y, i;
    const WorldMeta *m = &s->meta;
    if (m->height && !(m->height & 15) && !(m->min_y & 15) && m->min_y >= TALL_MIN_Y && m->min_y + m->height <= TALL_MIN_Y + TALL_H) {
        lo = m->min_y / SEC_N; rows = m->height / SEC_N;
    }
    if (rows > s->secs_rows || !s->secs) {
        SecLoc *t = (SecLoc *)realloc(s->secs, sizeof(SecLoc) * (size_t)REGION_CACHE * REGION_COLS * rows);
        if (!t) return 0;
        s->secs = t; s->secs_rows = rows;
    }
    s->sec_lo = lo; s->sec_rows = rows;
    for (i = 0; i < REGION_CACHE; i++) s->reg[i].sec = s->secs + (size_t)i * REGION_COLS * rows;
    return rec_room(PAY_MAX);
}

static int put_record(FILE *f, int type, int32_t cx, int sy, int32_t cz, uint32_t len, uint32_t *off)
{
    return ow_rec_put(f, &LOG, type, sy, cx, cz, len, off);
}

/* reads the record at off into recbuf. 1 = ok, 0 = clean end of file (or limit), -1 = damaged */
static int get_record(FILE *f, uint32_t off, uint32_t limit, uint32_t *total)
{
    return ow_rec_get(f, &LOG, off, limit, total);
}

/* ---- sections: a palette of names, then runs of palette indexes ----
 *   u8 1 | u16 npal | npal x (u8 len, name) | u8 index width | runs of (u16 length, index) */
static uint32_t pack_section(const bid_t in[SEC_CELLS], uint8_t *out)
{
    static int16_t map[STATE_MAX];
    static bid_t pal[STATE_MAX];                        /* 0.9: static, as STATE_MAX grew to 1024 */
    int npal = 0, i, wide;
    uint32_t n = 3;
    for (i = 0; i < STATE_MAX; i++) map[i] = -1;
    for (i = 0; i < SEC_CELLS; i++) {
        bid_t b = in[i] < STATE_MAX ? in[i] : B_AIR;
        if (map[b] < 0) { map[b] = (int16_t)npal; pal[npal++] = b; }
    }
    out[0] = 1;
    ow_w16(out + 1, (uint32_t)npal);
    for (i = 0; i < npal; i++) {
        char name[64];
        int len = state_name(pal[i], name, sizeof(name));
        if (len <= 0) { name[0] = 'a'; name[1] = 'i'; name[2] = 'r'; name[3] = 0; len = 3; }
        out[n++] = (uint8_t)len;
        memcpy(out + n, name, (size_t)len);
        n += (uint32_t)len;
    }
    wide = npal > 256;
    out[n++] = (uint8_t)(wide ? 2 : 1);
    i = 0;
    while (i < SEC_CELLS) {
        int run = 1, idx;
        bid_t b = in[i] < STATE_MAX ? in[i] : B_AIR;
        while (i + run < SEC_CELLS && run < 65535 && in[i + run] == in[i]) run++;
        idx = map[b];
        ow_w16(out + n, (uint32_t)run);
        n += 2;
        if (wide) { ow_w16(out + n, (uint32_t)idx); n += 2; }
        else out[n++] = (uint8_t)idx;
        i += run;
    }
    return n;
}

/* 1 = ok, 0 = damaged, -1 = well formed but holds blocks (or a layout) this build does not know */
static int unpack_section(const uint8_t *p, uint32_t len, bid_t out[SEC_CELLS])
{
    static int16_t map[4096];
    uint32_t o = 3, rw;
    int npal, i, n = 0, unknown = 0, wide;
    if (len < 4) return 0;
    if (p[0] > 1) return -1;
    if (p[0] != 1) return 0;
    npal = (int)ow_r16(p + 1);
    if (npal > 4096) return 0;
    for (i = 0; i < npal; i++) {
        char name[64];
        uint32_t nl;
        if (o >= len) return 0;
        nl = p[o++];
        if (!nl || nl >= sizeof(name) || o + nl > len) return 0;
        memcpy(name, p + o, nl);
        name[nl] = 0;
        o += nl;
        map[i] = (int16_t)state_from_name(name);
    }
    if (o >= len) return 0;
    wide = p[o++];
    if (wide != 1 && wide != 2) return 0;
    rw = 2u + (uint32_t)wide;
    while (o + rw <= len) {
        int run = (int)ow_r16(p + o), idx = wide == 1 ? p[o + 2] : (int)ow_r16(p + o + 2), id, k;
        o += rw;
        if (!run || n + run > SEC_CELLS || idx >= npal) return 0;
        id = map[idx];
        if (id < 0) { unknown = 1; id = B_AIR; }
        for (k = 0; k < run; k++) out[n + k] = (bid_t)id;
        n += run;
    }
    if (o != len || n != SEC_CELLS) return 0;
    return unknown ? -1 : 1;
}

/* ---- small text files ---- */
#define TEXT_END "end=1"
static void text_tmp(char *o, size_t n, const char *path) { snprintf(o, n, "%s.tmp", path); }
FILE *text_begin(const char *path)
{
    char tmp[SAVE_PATH_MAX + 8];
    text_tmp(tmp, sizeof(tmp), path);
    return fopen(tmp, "w");
}
int text_done(FILE *f, const char *path)
{
    char tmp[SAVE_PATH_MAX + 8];
    int ok = fprintf(f, TEXT_END "\n") > 0 && !ferror(f);
    text_tmp(tmp, sizeof(tmp), path);
    if (!ow_flush_close(f) || !ok) { remove(tmp); return 0; }
    if (!rename(tmp, path)) return 1;
    remove(path);                                       /* Windows and the DSi will not rename over a file */
    return !rename(tmp, path);
}
static int text_whole(FILE *f)                          /* does it have its last line? */
{
    char end[sizeof(TEXT_END) + 2] = { 0 };
    if (fseek(f, -(long)(sizeof(TEXT_END) + 1), SEEK_END)) { rewind(f); return 0; }   /* room for a \r */
    if (!fread(end, 1, sizeof(TEXT_END) + 1, f)) end[0] = 0;
    rewind(f);
    return strstr(end, TEXT_END "\n") || strstr(end, TEXT_END "\r");
}
FILE *text_open(const char *path)
{
    char tmp[SAVE_PATH_MAX + 8];
    FILE *f = fopen(path, "r"), *t;
    if (f && text_whole(f)) return f;
    text_tmp(tmp, sizeof(tmp), path);                   /* gone, cut short, or from before 1.9.8 */
    t = fopen(tmp, "r");
    if (t && f && !text_whole(t)) { fclose(t); return f; }
    if (t && f) fclose(f);
    return t ? t : f;
}

/* ---- world.meta ----
 *  0 "OVW2" | 4 format u16 | 6 oldest reader u16 | 8 generator u16 | 10 data version u16
 * 12 seed u64 | 20 creative u8 | 21 name[23] | 44 min y i16 | 46 height u16 | 60 crc32 of 0..59 */
static int read_meta_bytes(const char *dir, uint8_t b[META_LEN])
{
    char path[SAVE_PATH_MAX + 32];
    int k;
    for (k = 0; k < 2; k++) {                    /* world.tmp: cut off while world.meta was being replaced (1.9.8: or world.meta is damaged) */
        FILE *f;
        size_t got;
        join(path, dir, k ? "world.tmp" : "world.meta");
        if (!(f = fopen(path, "rb"))) continue;
        got = fread(b, 1, META_LEN, f);
        fclose(f);
        if (got == META_LEN && !memcmp(b, "OVW2", 4) && ow_r32(b + 60) == ow_crc32(0, b, 60)) return 1;
    }
    return 0;
}

int save_read_meta(const char *dir, WorldMeta *m)
{
    uint8_t b[META_LEN];
    if (!read_meta_bytes(dir, b)) return 0;
    memset(m, 0, sizeof(*m));
    m->format = (uint16_t)ow_r16(b + 4);
    m->min_reader = (uint16_t)ow_r16(b + 6);
    m->gen_version = (uint16_t)ow_r16(b + 8);
    m->data_version = (uint16_t)ow_r16(b + 10);
    m->seed = (uint64_t)ow_r32(b + 12) | ((uint64_t)ow_r32(b + 16) << 32);
    m->creative = b[20];
    memcpy(m->name, b + 21, 23);
    m->name[23] = 0;
    m->min_y = (int16_t)ow_r16(b + 44);
    m->height = (uint16_t)ow_r16(b + 46);
    m->limited = b[48] == 1;                            /* 1.2.3 */
    return 1;
}

int save_is_world_file(const char *n)
{
    size_t l = strlen(n);
    if (!strcmp(n, "world.meta") || !strcmp(n, "world.tmp")) return 1;
    if (!strcmp(n, "stats.txt") || !strcmp(n, "stats.txt.tmp")) return 1;   /* 0.9.7: the world's statistics */
    if (!strncmp(n, "map_", 4) && l > 8) {               /* 0.8.3: map_N.dat, and map_N.tmp while one is written */
        const char *e = n + l - 4;
        return !strcmp(e, ".dat") || !strcmp(e, ".tmp");
    }
    if (!strncmp(n, "level.", 6)) return !strcmp(n + 6, "oww") || !strcmp(n + 6, "tmp") || !strcmp(n + 6, "bak");
    if (!strncmp(n, "r.", 2) && l > 6) {
        const char *e = n + l - 4;
        return !strcmp(e, ".orr") || !strcmp(e, ".tmp") || !strcmp(e, ".bak");
    }
    return 0;
}

static int write_meta_bytes(const char *dir, uint8_t b[META_LEN]);
static int write_meta(const char *dir, const WorldMeta *m)
{
    uint8_t b[META_LEN];
    memset(b, 0, sizeof(b));
    memcpy(b, "OVW2", 4);
    ow_w16(b + 4, SAVE_FORMAT);
    ow_w16(b + 6, SAVE_FORMAT);
    ow_w16(b + 8, m->gen_version ? m->gen_version : GEN_VERSION);   /* 0 = the newest terrain */
    ow_w16(b + 10, DATA_VERSION);
    ow_w32(b + 12, (uint32_t)m->seed);
    ow_w32(b + 16, (uint32_t)(m->seed >> 32));
    b[20] = m->creative;
    { int i; for (i = 0; i < 23 && m->name[i]; i++) b[21 + i] = (uint8_t)m->name[i]; }
    if (m->height) { ow_w16(b + 44, (uint16_t)m->min_y); ow_w16(b + 46, m->height); }   /* 1.2.3: kept as found */
    else { ow_w16(b + 44, 0); ow_w16(b + 46, WORLD_H); }
    b[48] = m->limited ? 1 : 0;                         /* 1.2.3 */
    return write_meta_bytes(dir, b);
}

/* 0.9: a new name for a world, its other bytes kept as they are (the title screen's Rename) */
int save_set_name(const char *dir, const char *name)
{
    uint8_t b[META_LEN];
    int i;
    if (!read_meta_bytes(dir, b) || ow_r16(b + 6) > SAVE_FORMAT) return 0;
    memset(b + 21, 0, 23);
    for (i = 0; i < 23 && name[i]; i++) b[21 + i] = (uint8_t)name[i];
    return write_meta_bytes(dir, b);
}

/* 1.2.3: a Limited world becomes Unlimited (its world screen); its other bytes kept */
int save_set_unlimited(const char *dir)
{
    uint8_t b[META_LEN];
    if (!read_meta_bytes(dir, b) || ow_r16(b + 6) > SAVE_FORMAT || ow_r16(b + 10) > DATA_VERSION) return 0;
    b[48] = 0;
    return write_meta_bytes(dir, b);
}

/* writes world.meta through world.tmp; a cut between the two leaves world.tmp, which save_read_meta accepts */
static int write_meta_bytes(const char *dir, uint8_t b[META_LEN])
{
    char path[SAVE_PATH_MAX + 32], tmp[SAVE_PATH_MAX + 32];
    FILE *f;
    ow_w32(b + 60, ow_crc32(0, b, 60));
    join(tmp, dir, "world.tmp");
    f = fopen(tmp, "wb");
    if (!f) return 0;
    if (!ow_put(f, b, META_LEN)) { fclose(f); return 0; }
    if (!ow_flush_close(f)) return 0;
    join(path, dir, "world.meta");
    if (rename(tmp, path)) {                     /* Windows will not rename over a file */
        remove(path);
        if (rename(tmp, path)) return 0;
    }
    return 1;
}

int save_create(Save *s, const char *dir, const WorldMeta *m)
{
    char path[SAVE_PATH_MAX + 32];
    WorldMeta t = *m;
    join(path, dir, "level.oww");
    remove(path);
    /* 1.6.2: a new world on the newest terrain is tall, y -96 to 287; older terrains keep 0 to 127 */
    if (!t.height && t.gen_version >= GEN_TALL) { t.min_y = Y0_OF(t.gen_version); t.height = HEIGHT_OF(t.gen_version); }   /* 1.9.8: by its terrain */
    if (!write_meta(dir, &t)) return 0;
    save_clear(s);
    snprintf(s->dir, sizeof(s->dir), "%s", dir);
    if (!save_read_meta(dir, &s->meta)) return 0;
    return secs_setup(s);
}

/* ---- level.oww ----
 * COMMIT2 (format 3):
 *  u32 checkpoint id | u32 n | n x (i32 rx, i32 rz, u32 committed length)
 *  player: i32 x y z, u16 yaw, i16 pitch
 *  u8 selected, u8 health, u16 air, u32 time, i32 spawn x y z, u32 rng, i32 fall top
 *  item names: u16 n, n x (u8 len, name)           (slots below refer to these by index)
 *  inventory: u8 n, n x slot
 *  block entities: u16 n, n x (i32 x, u8 y, i32 z, u8 kind, u16 burn, u16 burn max, u16 cook, u8 n, n x slot)
 *                  (0.8: kind 3 is a sign; its letters ride in its slots as item "sign", see SIGN_* in core.h; older
 *                   builds drop it, its block stays)
 *  then, from 0.4.1 (older builds stop reading before it; worlds without it get full food and no drops):
 *  u8 food, u16 tiredness, u16 n, n x (i32 x y z, i32 fall speed, u16 name, u8 count, u16 wear, u16 age, u8 wait)
 *  then, from 0.5: u16 n, n x (i32 x, u8 y, i32 z, u16 wait)   blocks waiting to update (liquids, sand, plants)
 *  slot: u8 index, u16 name, u8 count, u16 wear
 * COMMIT (format 2, read only): the same up to pitch, then u8 selected, u16 n, n x (u8 len, name, u16 count) */
#define NAMES_MAX 1024                  /* 0.8.2: was 64, and a 65th kind of thing (chests full of different things) was left out of the save.
                                         * 1.9.8: was 512, and there are 522 kinds of thing now */
typedef char names_fit_all[STAT_ITEMS <= NAMES_MAX ? 1 : -1];
typedef struct { int n; item_t it[NAMES_MAX]; } NameTab;

static int name_ix(NameTab *t, item_t it)
{
    int i;
    for (i = 0; i < t->n; i++) if (t->it[i] == it) return i;
    if (t->n == NAMES_MAX) return -1;
    t->it[t->n] = it;
    return t->n++;
}

static uint32_t pack_slots(uint8_t *o, uint32_t n, const Slot *k, int count, NameTab *t, int write)
{
    uint32_t start = n;
    int i, used = 0;
    n++;
    for (i = 0; i < count; i++) {
        int ix;
        if (!k[i].count || (ix = name_ix(t, k[i].item)) < 0) continue;
        if (write) { o[n] = (uint8_t)i; ow_w16(o + n + 1, (uint32_t)ix); o[n + 3] = k[i].count; ow_w16(o + n + 4, k[i].used); }
        n += 6;
        used++;
    }
    if (write) o[start] = (uint8_t)used;
    return n;
}

/* 2.1: a world file's first part holds no more than the DSi's list, so any machine reads it: of the creatures the one being
 * ridden, then the nearest. The rest follow at the end ("MO"), where a PC picks them up again. Fills kept (by slot) and says
 * whether anything was left out */
static int pick_kept(const Sim *sim, uint8_t kept[MOB_MAX])
{
    const Person *me = &sim->who[0];
    int i, v, left = 0, n[2] = { 0, 0 }, hostile = 0;
    for (i = 0; i < MOB_MAX; i++) { kept[i] = sim->mob[i].health != 0; if (kept[i]) n[IS_VEHICLE(sim->mob[i].kind)]++; }
    for (v = 0; v < 2; v++) {
        int room = v ? ow_dsi_vehicles : ow_dsi_creatures;
        if (n[v] <= room) continue;
        left = 1;
        for (i = 0; i < MOB_MAX; i++) if (kept[i] && IS_VEHICLE(sim->mob[i].kind) == v) kept[i] = 2;   /* 2: not picked yet */
        while (room > 0) {
            int at = -1;
            int64_t bd = 0;
            for (i = 0; i < MOB_MAX; i++) if (kept[i] == 2) {
                const Mob *m = &sim->mob[i];
                int64_t dx = (m->b.x - (int64_t)me->pl.x) >> 8, dz = (m->b.z - (int64_t)me->pl.z) >> 8, d = me->riding == i + 1 ? -1 : dx * dx + dz * dz;
                if (rules_monster(m->kind) && hostile >= MONSTERS_MAX) continue;
                if (at < 0 || d < bd) { at = i; bd = d; }
            }
            if (at < 0) break;
            kept[at] = 1; room--;
            hostile += rules_monster(sim->mob[at].kind);
        }
        for (i = 0; i < MOB_MAX; i++) if (kept[i] == 2) kept[i] = 0;
    }
    return left;
}

static uint32_t pack_commit(const Save *s, const LevelRegion *lv, int nlv, const Sim *sim)
{
    uint8_t *o;
    uint32_t n, body;
    const Person *me = &sim->who[0];                    /* a world file holds one player, as it always has */
    const Player *p = &me->pl;
    static NameTab t;                                   /* 1.9.8: 2 KB, off the stack */
    uint8_t kept[MOB_MAX];                              /* 2.1 */
    int i, pass, nent = 0, more = pick_kept(sim, kept), ndrop = 0, nfall = 0, nupd = sim->nticks > ow_dsi_updates ? ow_dsi_updates : sim->nticks;
    const Park *pk = s->live ? s->live : &s->park;     /* 1.8.1: the world's, or as opened */
    if (!rec_room(12u * (uint32_t)nlv + PAY_MAX + park_write(pk, NULL))) return 0;   /* 1.2.3: 0 = no room, and no commit */
    o = recbuf + HDR_LEN;
    ow_w32(o, s->seq);
    ow_w32(o + 4, (uint32_t)nlv);
    n = 8;
    for (i = 0; i < nlv; i++) {
        ow_w32(o + n, (uint32_t)lv[i].rx); ow_w32(o + n + 4, (uint32_t)lv[i].rz); ow_w32(o + n + 8, lv[i].end);
        n += 12;
    }
    ow_w32(o + n, (uint32_t)p->x); ow_w32(o + n + 4, (uint32_t)p->y); ow_w32(o + n + 8, (uint32_t)p->z);
    ow_w16(o + n + 12, p->yaw); ow_w16(o + n + 14, (uint16_t)p->pitch);
    n += 16;
    o[n] = me->inv.sel; o[n + 1] = me->health; ow_w16(o + n + 2, me->air); ow_w32(o + n + 4, sim->time);
    ow_w32(o + n + 8, (uint32_t)sim->spawn_x); ow_w32(o + n + 12, (uint32_t)sim->spawn_y); ow_w32(o + n + 16, (uint32_t)sim->spawn_z);
    ow_w32(o + n + 20, sim->rng); ow_w32(o + n + 24, (uint32_t)me->fall_top);
    n += 28;
    for (i = 0; i < ENT_MAX; i++) nent += sim->ent[i].kind != ENT_NONE;
    /* pass 0 collects the names and sizes the body, pass 1 writes the name table and then the body */
    t.n = 0;
    body = pack_slots(o, 0, me->inv.s, INV_N, &t, 0);
    for (i = 0; i < ENT_MAX; i++) if (sim->ent[i].kind) body = pack_slots(o, body, sim->ent[i].s, CHEST_N, &t, 0);
    for (i = 0; i < DROP_MAX; i++) if (sim->drop[i].k.count) name_ix(&t, sim->drop[i].k.item);
    pack_slots(o, 0, me->armor, ARMOR_N, &t, 0);      /* 0.7.1: names only, the armor goes at the end */
    ow_w16(o + n, (uint32_t)t.n);
    n += 2;
    for (i = 0; i < t.n; i++) {
        const char *nm = item_id_name(t.it[i]);
        size_t l = strlen(nm);
        o[n++] = (uint8_t)l;
        memcpy(o + n, nm, l);
        n += (uint32_t)l;
    }
    for (pass = 1; pass < 2; pass++) {
        n = pack_slots(o, n, me->inv.s, INV_N, &t, 1);
        ow_w16(o + n, (uint32_t)nent);
        n += 2;
        for (i = 0; i < ENT_MAX; i++) {
            const BlockEnt *e = &sim->ent[i];
            if (!e->kind) continue;
            ow_w32(o + n, (uint32_t)e->x); o[n + 4] = (uint8_t)e->y; ow_w32(o + n + 5, (uint32_t)e->z); o[n + 9] = e->kind;
            ow_w16(o + n + 10, e->burn); ow_w16(o + n + 12, e->burn_max); ow_w16(o + n + 14, e->cook);
            n = pack_slots(o, n + 16, e->s, CHEST_N, &t, 1);
        }
    }
    o[n] = me->food; ow_w16(o + n + 1, me->tired);
    n += 5;
    for (i = 0; i < DROP_MAX; i++) ndrop += sim->drop[i].k.count != 0;
    ndrop = ndrop > ow_dsi_drops ? ow_dsi_drops * 3 / 4 : ow_dsi_drops;   /* 2.1: with too many, a DSi still gets room for what drops next */
    for (i = 0, nent = 0; i < DROP_MAX && nent < ndrop; i++) {
        const Drop *d = &sim->drop[i];
        int ix;
        if (!d->k.count || (ix = name_ix(&t, d->k.item)) < 0) continue;
        ow_w32(o + n, (uint32_t)d->x); ow_w32(o + n + 4, (uint32_t)d->y); ow_w32(o + n + 8, (uint32_t)d->z);
        ow_w32(o + n + 12, (uint32_t)d->vy);
        ow_w16(o + n + 16, (uint32_t)ix); o[n + 18] = d->k.count; ow_w16(o + n + 19, d->k.used);
        ow_w16(o + n + 21, d->age); o[n + 23] = d->wait;
        n += 24;
        nent++;
    }
    ow_w16(o + n - 24 * nent - 2, (uint32_t)nent);
    ndrop = i;                                          /* 2.1: the ones from here on come at the end */
    ow_w16(o + n, (uint32_t)nupd);                      /* 0.5: blocks waiting to update */
    n += 2;
    for (i = 0; i < nupd; i++, n += 11) {
        const BlockTick *t = &sim->tick[i];
        ow_w32(o + n, (uint32_t)t->x); o[n + 4] = (uint8_t)t->y; ow_w32(o + n + 5, (uint32_t)t->z); ow_w16(o + n + 9, t->wait);
    }
    o[n] = me->bow_wait; ow_w16(o + n + 1, sim->spawner_wait);   /* 0.6: creatures and arrows in flight */
    n += 4;
    for (i = 0, nent = 0; i < MOB_MAX; i++) if (kept[i]) { mob_pack(&sim->mob[i], o + n); n += MOB_BYTES; nent++; }
    o[n - MOB_BYTES * nent - 1] = (uint8_t)nent;
    n++;
    for (i = 0, nent = 0; i < ARROW_MAX && nent < ow_dsi_arrows; i++) if (sim->arrow[i].age) { arrow_pack(&sim->arrow[i], o + n); n += ARROW_BYTES; nent++; }
    o[n - ARROW_BYTES * nent - 1] = (uint8_t)nent;
    {                                                   /* 0.6.1: the kept creatures' extras in the same order, renumbered */
        uint8_t re[MOB_MAX];
        int k = 0;
        for (i = 0; i < MOB_MAX; i++) re[i] = kept[i] ? (uint8_t)++k : 0;
        o[n++] = (uint8_t)k;
        for (i = 0; i < MOB_MAX; i++) {
            Mob t = sim->mob[i];
            if (!kept[i]) continue;
            t.ride = t.ride ? re[t.ride - 1] : 0;
            t.foe = t.foe ? re[t.foe - 1] : 0;
            mobx_pack(&t, o + n);
            n += MOBX_BYTES;
        }
        o[n] = me->riding ? re[me->riding - 1] : 0; o[n + 1] = me->last_hurt;   /* the pig being ridden; what last hurt */
        n += 3;
        for (i = 0, nent = 0; i < FALL_MAX && nent < ow_dsi_falling; i++) if (sim->fall[i].id) { fall_pack(&sim->fall[i], o + n); n += FALL_BYTES; nent++; }
        nfall = i;                                      /* 2.1: the ones from here on come at the end */
        o[n - FALL_BYTES * nent - 1] = (uint8_t)nent;
        o[n] = me->portal; o[n + 1] = me->port_cool; o[n + 2] = me->port_build;   /* 0.7: a trip through a portal */
        n += 3;
        n = pack_slots(o, n, me->armor, ARMOR_N, &t, 1);   /* 0.7.1: what the player wears */
        o[n++] = me->armor_carry;
        o[n] = me->has_bed;                            /* 0.8: the bed the player comes back to */
        ow_w32(o + n + 1, (uint32_t)me->bed_x); ow_w32(o + n + 5, (uint32_t)me->bed_y); ow_w32(o + n + 9, (uint32_t)me->bed_z);
        n += 13;
        ow_w16(o + n, sim->map_next);                   /* 0.8.3: maps handed out so far */
        n += 2;
        ow_w16(o + n, me->burn);                       /* 0.9: the player burning; then the kept creatures' burning and */
        n += 2;                                         /* the kept primed TNT's fuses, in the orders written above */
        for (i = 0; i < MOB_MAX; i++) if (kept[i]) { ow_w16(o + n, sim->mob_burn[i]); n += 2; }
        for (i = 0; i < nfall; i++) if (sim->fall[i].id) o[n++] = sim->fall[i].fuse;
        ow_w32(o + n, sim->rain_end); ow_w32(o + n + 4, sim->thunder_end);   /* 0.9: the weather's spells */
        o[n + 8] = sim->raining; o[n + 9] = sim->thundering;
        n += 10;
        for (i = 0; i < nfall; i++)                     /* 0.9.3: the kept falling blocks' sideways speed, in the order above */
            if (sim->fall[i].id) { ow_w32(o + n, (uint32_t)sim->fall[i].vx); ow_w32(o + n + 4, (uint32_t)sim->fall[i].vz); n += 8; }
        o[n++] = sim->difficulty;                       /* 0.9.7: the difficulty, then the kept creatures' breath and falls */
        for (i = 0; i < MOB_MAX; i++)
            if (kept[i]) { ow_w16(o + n, sim->mob_air[i]); ow_w32(o + n + 2, (uint32_t)sim->mob_fall[i]); n += 6; }
        o[n] = sim->port_links; o[n + 1] = sim->port_link_next;   /* 1.1: portal pairs, then a trip under way */
        n += 2;
        for (i = 0; i < sim->port_links * 6; i++, n += 4) ow_w32(o + n, (uint32_t)sim->port_link[i / 6][i % 6]);
        o[n++] = me->port_has_from;
        for (i = 0; i < 3; i++, n += 4) ow_w32(o + n, (uint32_t)me->port_from[i]);
        o[n++] = sim->port_ratio;                       /* 1.2: the portal ratio, then the players list (id, name length, name) */
        o[n++] = sim->nplayers;
        for (i = 0; i < sim->nplayers; i++) {
            uint32_t k = (uint32_t)strlen(sim->player_list[i].name);
            ow_w32(o + n, sim->player_list[i].id); o[n + 4] = (uint8_t)k; memcpy(o + n + 5, sim->player_list[i].name, k); n += 5 + k;
        }
        {                                               /* 1.2.2: the high bytes of the block entities' and updates' heights, */
            uint32_t ne = 0, at = n;                    /* in the orders written above */
            n += 2;
            for (i = 0; i < ENT_MAX; i++) if (sim->ent[i].kind) { o[n++] = (uint8_t)(sim->ent[i].y >> 8); ne++; }
            ow_w16(o + at, ne);
            ow_w16(o + n, (uint32_t)nupd);
            n += 2;
            for (i = 0; i < nupd; i++) o[n++] = (uint8_t)(sim->tick[i].y >> 8);
        }
        n += park_write(pk, o + n);                     /* 1.8.1: the creatures waiting far away */
        int nk = 0;
        for (i = 0; i < MOB_MAX; i++) nk += kept[i];
        o[n] = 'S'; o[n + 1] = 'L'; o[n + 2] = (uint8_t)(49 + nk);   /* 1.8.2: sleep, the campfire, the ambush; 1.8.3: effects, World settings;
                                                        * 1.8.4: the grave, then each kept creature's own slot */
        o[n + 3] = me->sleeping; o[n + 4] = me->spawn_fire; o[n + 5] = me->ambush;
        ow_w16(o + n + 6, me->soft_hit);
        ow_w16(o + n + 8, me->fx_hunger); ow_w16(o + n + 10, me->fx_slow); ow_w16(o + n + 12, me->fx_noheal);
        memcpy(o + n + 14, sim->rules, 8);
        o[n + 22] = me->has_grave;
        ow_w32(o + n + 23, (uint32_t)me->grave_x); ow_w32(o + n + 27, (uint32_t)me->grave_y); ow_w32(o + n + 31, (uint32_t)me->grave_z);
        ow_w32(o + n + 35, (uint32_t)me->stood_x); ow_w32(o + n + 39, (uint32_t)me->stood_y); ow_w32(o + n + 43, (uint32_t)me->stood_z);
        o[n + 47] = (uint8_t)nk;
        for (i = 0, nk = 0; i < MOB_MAX; i++) if (kept[i]) o[n + 48 + nk++] = (uint8_t)i;
        n += 48 + nk;
        ow_w32(o + n, me->sleep_from);                 /* 1.9.8 */
        n += 4;
        {                                               /* 2.1: what the DSi's list has no room for */
            uint32_t c = 0, at;
            int j;
            for (i = ndrop; i < DROP_MAX; i++) c += sim->drop[i].k.count != 0;
            for (i = nfall; i < FALL_MAX; i++) c += sim->fall[i].id != 0;
            if (more || c || nupd < sim->nticks) {
                o[n] = 'M'; o[n + 1] = 'O';
                n += 2;
                at = n++;                               /* creatures: each with its slot, in the form they wait in */
                for (i = 0, c = 0; i < MOB_MAX; i++) if (sim->mob[i].health && !kept[i]) {
                    o[n] = (uint8_t)i;
                    mob_park_pack(&sim->mob[i], sim->mob_burn[i], sim->mob_air[i], sim->mob_fall[i], sim->time, o + n + 1);
                    n += 1 + PARK_BYTES; c++;
                }
                o[at] = (uint8_t)c;
                at = n++;                               /* and who sits on and follows whom, by slot */
                for (i = 0, c = 0; i < MOB_MAX; i++) if (sim->mob[i].health) {
                    o[n] = (uint8_t)i; o[n + 1] = sim->mob[i].ride; o[n + 2] = sim->mob[i].foe;
                    n += 3; c++;
                }
                o[at] = (uint8_t)c; o[n++] = me->riding;
                at = n; n += 2;
                for (i = ndrop, c = 0; i < DROP_MAX; i++) {
                    const Drop *d = &sim->drop[i];
                    if (!d->k.count || (j = name_ix(&t, d->k.item)) < 0) continue;
                    ow_w32(o + n, (uint32_t)d->x); ow_w32(o + n + 4, (uint32_t)d->y); ow_w32(o + n + 8, (uint32_t)d->z); ow_w32(o + n + 12, (uint32_t)d->vy);
                    ow_w16(o + n + 16, (uint32_t)j); o[n + 18] = d->k.count; ow_w16(o + n + 19, d->k.used); ow_w16(o + n + 21, d->age); o[n + 23] = d->wait;
                    n += 24; c++;
                }
                ow_w16(o + at, c);
                ow_w16(o + n, (uint32_t)(sim->nticks - nupd)); n += 2;
                for (i = nupd; i < sim->nticks; i++, n += 12) {
                    const BlockTick *u = &sim->tick[i];
                    ow_w32(o + n, (uint32_t)u->x); ow_w32(o + n + 4, (uint32_t)u->z); ow_w16(o + n + 8, (uint16_t)u->y); ow_w16(o + n + 10, u->wait);
                }
                at = n++;
                for (i = nfall, c = 0; i < FALL_MAX; i++) if (sim->fall[i].id) {
                    fall_pack(&sim->fall[i], o + n); o[n + FALL_BYTES] = sim->fall[i].fuse;
                    ow_w32(o + n + FALL_BYTES + 1, (uint32_t)sim->fall[i].vx); ow_w32(o + n + FALL_BYTES + 5, (uint32_t)sim->fall[i].vz);
                    n += FALL_BYTES + 9; c++;
                }
                o[at] = (uint8_t)c;
            }
        }
    }
    return n;
}

/* 1.8.4: the kept creatures back in their own slots (they are read packed together, in slot order), so creatures that
 * come later take the same free slots as they would have, and the game goes on as if never saved. Riders and foes
 * (kept as packed numbers) follow them. Nothing is moved if the list doesn't fit what was read */
static void mob_slots(Sim *sim, const uint8_t *slot, int n)
{
    static Mob m[MOB_MAX];
    uint16_t burn[MOB_MAX], air[MOB_MAX];
    fx32 fall[MOB_MAX];
    uint8_t used[MOB_MAX] = { 0 };                      /* 2.1: was a bit each, for 32 */
    Person *me = &sim->who[0];
    int i, k = 0;
    for (i = 0; i < MOB_MAX && sim->mob[i].health; i++) k++;
    if (k != n || n > MOB_MAX) return;
    for (i = 0; i < n; i++) {
        if (slot[i] >= MOB_MAX || used[slot[i]] || (i && slot[i] <= slot[i - 1])) return;
        used[slot[i]] = 1;
    }
    memcpy(m, sim->mob, sizeof(m)); memcpy(burn, sim->mob_burn, sizeof(burn)); memcpy(air, sim->mob_air, sizeof(air)); memcpy(fall, sim->mob_fall, sizeof(fall));
    memset(sim->mob, 0, sizeof(sim->mob)); memset(sim->mob_burn, 0, sizeof(sim->mob_burn));
    memset(sim->mob_air, 0, sizeof(sim->mob_air)); memset(sim->mob_fall, 0, sizeof(sim->mob_fall));
    for (i = 0; i < n; i++) {
        Mob *d = &sim->mob[slot[i]];
        *d = m[i];
        d->ride = d->ride && d->ride <= n ? (uint8_t)(slot[d->ride - 1] + 1) : 0;
        d->foe = d->foe && d->foe <= n ? (uint8_t)(slot[d->foe - 1] + 1) : 0;
        sim->mob_burn[slot[i]] = burn[i]; sim->mob_air[slot[i]] = air[i]; sim->mob_fall[slot[i]] = fall[i];
    }
    me->riding = me->riding && me->riding <= n ? (uint8_t)(slot[me->riding - 1] + 1) : 0;
}

/* 2.1: what pack_commit put past the DSi's list ("MO"): back in its own place where this machine has the room. Where it
 * hasn't, animals and vehicles wait as if you had walked away from them, other things in Park.over, and a far monster is
 * gone, as it would be if you left. A damaged end is left out; what was read before it stands */
static void more_read(Save *s, Sim *sim, const uint8_t *q, const uint8_t *end, const int16_t *names, int nn)
{
    uint8_t rec[OVER_BYTES];
    uint32_t i, n, k;
    int slots = 1, fits = LIM(sim, creatures) + LIM(sim, vehicles) >= MOB_MAX;
    if (end - q < 4 || q[0] != 'M' || q[1] != 'O') return;
    n = q[2]; q += 3;
    if ((uint32_t)(end - q) < n * (1 + PARK_BYTES) + 1) return;
    for (i = 0; i < n; i++, q += 1 + PARK_BYTES) {
        const uint8_t *b = q + 1;
        if (b[29] >= MOB_KINDS || !b[30]) { slots = 0; continue; }
        if (fits && q[0] < MOB_MAX && !sim->mob[q[0]].health) {
            mob_park_unpack(&sim->mob[q[0]], &sim->mob_burn[q[0]], &sim->mob_air[q[0]], &sim->mob_fall[q[0]], b);
        } else {
            slots = 0;
            if (!rules_monster(b[29])) park_add_bytes(&s->park, b);
        }
    }
    n = *q++;
    if ((uint32_t)(end - q) < n * 3 + 3) return;
    if (slots && fits) {
        for (i = 0; i < n; i++) if (q[i * 3] < MOB_MAX && sim->mob[q[i * 3]].health) {
            Mob *m = &sim->mob[q[i * 3]];
            m->ride = q[i * 3 + 1] <= MOB_MAX ? q[i * 3 + 1] : 0; m->foe = q[i * 3 + 2] <= MOB_MAX ? q[i * 3 + 2] : 0;
        }
        sim->who[0].riding = q[n * 3] <= MOB_MAX ? q[n * 3] : 0;
    }
    q += n * 3 + 1;
    n = ow_r16(q); q += 2;
    if ((uint32_t)(end - q) < n * 24 + 2) return;
    for (i = 0, k = 0; i < n; i++, q += 24) {
        int ix = (int)ow_r16(q + 16);
        while (k < (uint32_t)LIM(sim, drops) && sim->drop[k].k.count) k++;
        if (ix >= nn || names[ix] < 0 || !q[18]) continue;
        if (k < (uint32_t)LIM(sim, drops)) {
            Drop *d = &sim->drop[k];
            d->x = (fx32)ow_r32(q); d->y = (fx32)ow_r32(q + 4); d->z = (fx32)ow_r32(q + 8); d->vy = (fx32)ow_r32(q + 12);
            d->k.item = (item_t)names[ix]; d->k.count = q[18]; d->k.used = (uint16_t)ow_r16(q + 19);
            d->age = (uint16_t)ow_r16(q + 21); d->wait = q[23];
        } else {
            memset(rec, 0, sizeof(rec));
            rec[0] = OVER_DROP; memcpy(rec + 1, q, 16);
            ow_w16(rec + 17, (uint32_t)names[ix]); rec[19] = q[18]; ow_w16(rec + 21, ow_r16(q + 19)); rec[23] = q[23]; ow_w16(rec + 24, ow_r16(q + 21));
            park_add_over(&s->park, rec);
        }
    }
    n = ow_r16(q); q += 2;
    if ((uint32_t)(end - q) < n * 12 + 1) return;
    for (i = 0; i < n; i++, q += 12) {
        if (sim->nticks < LIM(sim, updates)) {
            BlockTick *u = &sim->tick[sim->nticks++];
            u->x = (int32_t)ow_r32(q); u->z = (int32_t)ow_r32(q + 4); u->y = (int16_t)ow_r16(q + 8); u->wait = (uint16_t)ow_r16(q + 10);
        } else {
            memset(rec, 0, sizeof(rec));
            rec[0] = OVER_UPDATE; memcpy(rec + 1, q, 10);
            park_add_over(&s->park, rec);
        }
    }
    n = *q++;
    if ((uint32_t)(end - q) < n * (FALL_BYTES + 9)) return;
    for (i = 0, k = 0; i < n; i++, q += FALL_BYTES + 9) {
        while (k < (uint32_t)LIM(sim, falling) && sim->fall[k].id) k++;
        if (k < (uint32_t)LIM(sim, falling)) {
            fall_unpack(&sim->fall[k], q);
            sim->fall[k].fuse = q[FALL_BYTES]; sim->fall[k].vx = (fx32)ow_r32(q + FALL_BYTES + 1); sim->fall[k].vz = (fx32)ow_r32(q + FALL_BYTES + 5);
        } else {
            memset(rec, 0, sizeof(rec));
            rec[0] = OVER_FALL; memcpy(rec + 1, q, FALL_BYTES + 9);
            park_add_over(&s->park, rec);
        }
    }
}

/* reads slots into k (count entries); 0 = damaged */
static int parse_slots(const uint8_t *p, uint32_t len, uint32_t *o, Slot *k, int count, const int16_t *names, int nnames)
{
    uint32_t i, n;
    if (*o >= len) return 0;
    n = p[(*o)++];
    if (*o + 6 * n > len) return 0;
    for (i = 0; i < n; i++, *o += 6) {
        int slot = p[*o], ix = (int)ow_r16(p + *o + 1);
        if (slot >= count || ix >= nnames || names[ix] < 0 || !p[*o + 3]) continue;   /* an item this build does not know: dropped */
        k[slot].item = (item_t)names[ix];
        k[slot].count = p[*o + 3];
        k[slot].used = (uint16_t)ow_r16(p + *o + 4);
    }
    return 1;
}

static int parse_commit(Save *s, const uint8_t *p, uint32_t len, int v2)
{
    Person *me;
    static Sim *sim;                                    /* 1.2.4: from malloc (about 200 KB), not in the program */
    uint32_t n, o, i, items, seq;
    int32_t pitch;
    if (len < 8) return 0;
    if (!sim) sim = (Sim *)malloc(sizeof(Sim));
    if (!sim && save_low_memory) { save_low_memory(); sim = (Sim *)malloc(sizeof(Sim)); }   /* 2.0: as rec_room */
    if (!sim || save_test_fail_alloc > 0) { if (save_test_fail_alloc > 0) save_test_fail_alloc--; save_nomem = 1; return 0; }
    seq = ow_r32(p);
    n = ow_r32(p + 4);
    if (n > len / 12 || 8 + 12 * n + 16 + (v2 ? 30 : 3) > len || !lv_room(s, (int)n)) return 0;   /* 1.2.3: no fixed most */
    sim_init(sim, s->meta.creative);
    me = &sim->who[0];
    park_clear(&s->park);                               /* 1.8.1: this commit's own, if it has them */
    o = 8 + 12 * n;
    me->pl.x = (fx32)ow_r32(p + o); me->pl.y = (fx32)ow_r32(p + o + 4); me->pl.z = (fx32)ow_r32(p + o + 8);
    me->pl.yaw = (uint16_t)ow_r16(p + o + 12);
    pitch = (int32_t)ow_r16(p + o + 14);
    if (pitch > 32767) pitch -= 65536;
    me->pl.pitch = (int16_t)pitch;
    o += 16;
    me->inv.sel = (uint8_t)(p[o] % HOTBAR_N);
    if (!v2) {
        Slot got[INV_N];
        o++;
        items = ow_r16(p + o);
        o += 2;
        memset(got, 0, sizeof(got));
        for (i = 0; i < items; i++) {                   /* block counts from 0.3 become stacks */
            char name[64];
            uint32_t nl;
            int id;
            if (o >= len) return 0;
            nl = p[o++];
            if (o + nl + 2 > len) return 0;
            if (nl && nl < sizeof(name)) {
                memcpy(name, p + o, nl);
                name[nl] = 0;
                id = state_from_name(name);
                if (id > 0) slots_add(got, INV_N, (item_t)state_base((bid_t)id), (int)ow_r16(p + o + nl));
            }
            o += nl + 2;
        }
        if (!s->meta.creative) memcpy(me->inv.s, got, sizeof(got));
        me->fall_top = me->pl.y;
    } else {
        static int16_t names[NAMES_MAX];
        uint32_t nn, ne;
        me->health = p[o + 1];
        if (me->health > HEALTH_MAX) me->health = HEALTH_MAX;
        me->air = (uint16_t)ow_r16(p + o + 2);
        sim->time = ow_r32(p + o + 4);
        sim->spawn_x = (int32_t)ow_r32(p + o + 8); sim->spawn_y = (int32_t)ow_r32(p + o + 12); sim->spawn_z = (int32_t)ow_r32(p + o + 16);
        sim->rng = ow_r32(p + o + 20);
        me->fall_top = (fx32)ow_r32(p + o + 24);
        o += 28;
        if (o + 2 > len) return 0;
        nn = ow_r16(p + o);
        o += 2;
        if (nn > NAMES_MAX) return 0;
        for (i = 0; i < nn; i++) {
            char name[64];
            uint32_t nl;
            if (o >= len) return 0;
            nl = p[o++];
            if (o + nl > len) return 0;
            names[i] = -1;
            if (nl < sizeof(name)) { memcpy(name, p + o, nl); name[nl] = 0; names[i] = (int16_t)item_from_name(name); }
            o += nl;
        }
        memset(me->inv.s, 0, sizeof(me->inv.s));
        if (!parse_slots(p, len, &o, me->inv.s, INV_N, names, (int)nn)) return 0;
        if (o + 2 > len) return 0;
        ne = ow_r16(p + o);
        o += 2;
        if (ne > ENT_MAX) return 0;
        for (i = 0; i < ne; i++) {
            BlockEnt *e = &sim->ent[i];
            if (o + 16 > len) return 0;
            e->x = (int32_t)ow_r32(p + o); e->y = p[o + 4]; e->z = (int32_t)ow_r32(p + o + 5); e->kind = p[o + 9];
            e->burn = (uint16_t)ow_r16(p + o + 10); e->burn_max = (uint16_t)ow_r16(p + o + 12); e->cook = (uint16_t)ow_r16(p + o + 14);
            o += 16;
            if (!parse_slots(p, len, &o, e->s, CHEST_N, names, (int)nn)) return 0;
            if (e->kind != ENT_CHEST && e->kind != ENT_FURNACE && e->kind != ENT_SIGN && e->kind != ENT_CART && e->kind != ENT_NOTE
                && e->kind != ENT_JUKEBOX && e->kind != ENT_DISPENSER && e->kind != ENT_PAINTING   /* 0.9.7: paintings */
                && e->kind != ENT_GRAVE && e->kind != ENT_GRAVE2)   /* 1.8.4 */
                memset(e, 0, sizeof(*e));                /* 0.9: storage carts, music */
        }
        if (o + 5 <= len) {                             /* 0.4.1: hunger and items on the ground */
            uint32_t nd, k = 0;
            me->food = p[o] > FOOD_MAX ? FOOD_MAX : p[o];
            me->tired = (uint16_t)ow_r16(p + o + 1);
            nd = ow_r16(p + o + 3);
            o += 5;
            if (nd > DROP_MAX || o + 24 * nd > len) return 0;
            for (i = 0; i < nd; i++, o += 24) {
                Drop *d = &sim->drop[k];
                int ix = (int)ow_r16(p + o + 16);
                if (ix >= (int)nn || names[ix] < 0 || !p[o + 18]) continue;   /* unknown item: gone */
                d->x = (fx32)ow_r32(p + o); d->y = (fx32)ow_r32(p + o + 4); d->z = (fx32)ow_r32(p + o + 8);
                d->vy = (fx32)ow_r32(p + o + 12);
                d->k.item = (item_t)names[ix]; d->k.count = p[o + 18]; d->k.used = (uint16_t)ow_r16(p + o + 19);
                d->age = (uint16_t)ow_r16(p + o + 21); d->wait = p[o + 23];
                k++;
            }
            if (o + 2 <= len) {                         /* 0.5: blocks waiting to update */
                uint32_t nt = ow_r16(p + o);
                o += 2;
                if (nt > TICK_MAX || o + 11 * nt > len) return 0;
                for (i = 0; i < nt; i++, o += 11) {
                    BlockTick *t = &sim->tick[i];
                    t->x = (int32_t)ow_r32(p + o); t->y = p[o + 4]; t->z = (int32_t)ow_r32(p + o + 5);
                    t->wait = (uint16_t)ow_r16(p + o + 9);
                }
                sim->nticks = (uint16_t)nt;
                if (o + 4 <= len) {                     /* 0.6: creatures and arrows */
                    uint32_t nm, na;
                    me->bow_wait = p[o]; sim->spawner_wait = (uint16_t)ow_r16(p + o + 1);
                    nm = p[o + 3];
                    o += 4;
                    if (nm > MOB_MAX || o + MOB_BYTES * nm + 1 > len) return 0;
                    for (i = 0; i < nm; i++, o += MOB_BYTES) mob_unpack(&sim->mob[i], p + o);
                    na = p[o++];
                    if (na > ARROW_MAX || o + ARROW_BYTES * na > len) return 0;
                    for (i = 0; i < na; i++, o += ARROW_BYTES) arrow_unpack(&sim->arrow[i], p + o);
                    if (o + 1 <= len) {                 /* 0.6.1: their extras, riding, falling blocks */
                        uint32_t nx = p[o++], nf;
                        if (nx != nm || o + MOBX_BYTES * nx + 3 > len) return 0;
                        for (i = 0; i < nx; i++, o += MOBX_BYTES) mobx_unpack(&sim->mob[i], p + o);
                        me->riding = p[o] <= nm ? p[o] : 0; me->last_hurt = p[o + 1];
                        nf = p[o + 2];
                        o += 3;
                        if (nf > FALL_MAX || o + FALL_BYTES * nf > len) return 0;
                        for (i = 0; i < nf; i++, o += FALL_BYTES) fall_unpack(&sim->fall[i], p + o);
                        if (o + 3 <= len) {             /* 0.7 */
                            me->portal = p[o]; me->port_cool = p[o + 1] ? 1 : 0; me->port_build = p[o + 2] ? 1 : 0;
                            o += 3;
                            if (o + 1 <= len) {         /* 0.7.1: armor */
                                if (!parse_slots(p, len, &o, me->armor, ARMOR_N, names, (int)nn) || o + 1 > len) return 0;
                                me->armor_carry = (uint8_t)(p[o++] % 125);
                                if (o + 13 <= len) {    /* 0.8: the bed */
                                    me->has_bed = p[o] ? 1 : 0;
                                    me->bed_x = (int32_t)ow_r32(p + o + 1); me->bed_y = (int32_t)ow_r32(p + o + 5);
                                    me->bed_z = (int32_t)ow_r32(p + o + 9);
                                    o += 13;
                                    if (o + 2 <= len) { sim->map_next = (uint16_t)ow_r16(p + o); o += 2; }   /* 0.8.3 */
                                    if (o + 2 + 2 * nm + nf <= len) {   /* 0.9: burning and fuses */
                                        me->burn = (uint16_t)ow_r16(p + o);
                                        o += 2;
                                        for (i = 0; i < nm; i++, o += 2) sim->mob_burn[i] = sim->mob[i].health ? (uint16_t)ow_r16(p + o) : 0;
                                        for (i = 0; i < nf; i++, o++) sim->fall[i].fuse = sim->fall[i].id == B_TNT ? p[o] : 0;
                                        if (o + 10 <= len) {            /* 0.9: the weather */
                                            sim->rain_end = ow_r32(p + o); sim->thunder_end = ow_r32(p + o + 4);
                                            sim->raining = p[o + 8] ? 1 : 0; sim->thundering = p[o + 9] ? 1 : 0;
                                            o += 10;
                                            if (o + 8 * nf <= len) {    /* 0.9.3: sideways speed */
                                                for (i = 0; i < nf; i++, o += 8) {
                                                    sim->fall[i].vx = (fx32)ow_r32(p + o); sim->fall[i].vz = (fx32)ow_r32(p + o + 4);
                                                }
                                                if (o + 1 + 6 * nm <= len) {   /* 0.9.7: difficulty (older worlds: Normal), breath, falls */
                                                    sim->difficulty = p[o] < DIFF_COUNT ? p[o] : DIFF_NORMAL;
                                                    for (o++, i = 0; i < nm; i++, o += 6) {
                                                        sim->mob_air[i] = (uint16_t)ow_r16(p + o); sim->mob_fall[i] = (fx32)ow_r32(p + o + 2);
                                                    }
                                                    if (o + 2 <= len && p[o] <= PORT_LINK_MAX && o + 2 + 24u * p[o] + 13 <= len) {   /* 1.1: portal pairs */
                                                        sim->port_links = p[o]; sim->port_link_next = (uint8_t)(p[o + 1] % PORT_LINK_MAX);
                                                        for (o += 2, i = 0; i < sim->port_links * 6u; i++, o += 4)
                                                            sim->port_link[i / 6][i % 6] = (int32_t)ow_r32(p + o);
                                                        me->port_has_from = p[o] ? 1 : 0;
                                                        for (o++, i = 0; i < 3; i++, o += 4) me->port_from[i] = (int32_t)ow_r32(p + o);
                                                        if (o + 2 <= len && p[o + 1] >= 1 && p[o + 1] <= PLAYERS_MAX) {   /* 1.2: ratio, players (older worlds: 8:1, one player) */
                                                            uint32_t np = p[o + 1], q = o + 2, ok = 1;
                                                            for (i = 0; i < np && ok; i++) {
                                                                if (q + 5 > len || p[q + 4] >= PLAYER_NAME_MAX || q + 5 + p[q + 4] > len) ok = 0;
                                                                else q += 5u + p[q + 4];
                                                            }
                                                            if (ok) {
                                                                sim->port_ratio = p[o] == PORT_RATIO_NEW ? PORT_RATIO_NEW : PORT_RATIO_OLD;
                                                                sim->nplayers = (uint8_t)np;
                                                                memset(sim->player_list, 0, sizeof(sim->player_list));
                                                                for (q = o + 2, i = 0; i < np; i++) {
                                                                    sim->player_list[i].id = ow_r32(p + q);
                                                                    memcpy(sim->player_list[i].name, p + q + 5, p[q + 4]);
                                                                    q += 5u + p[q + 4];
                                                                }
                                                                if (q + 2 <= len) {     /* 1.2.2: heights' high bytes (older worlds: none, all below 256) */
                                                                    uint32_t ne = ow_r16(p + q), k2, nt2;
                                                                    if (q + 2 + ne + 2 <= len && (nt2 = ow_r16(p + q + 2 + ne)) == sim->nticks && q + 4 + ne + nt2 <= len) {
                                                                        const uint8_t *hb = p + q + 2;
                                                                        for (k2 = 0; k2 < ne && k2 < ENT_MAX; k2++)   /* read into ent[0..] in the same order */
                                                                            sim->ent[k2].y = (int16_t)((sim->ent[k2].y & 0xFF) | (int8_t)hb[k2] * 256);
                                                                        for (hb += ne + 2, i = 0; i < nt2; i++)
                                                                            sim->tick[i].y = (int16_t)((sim->tick[i].y & 0xFF) | (int8_t)hb[i] * 256);
                                                                        uint32_t pq = q + 4 + ne + nt2, pn;
                                                                        if ((pn = (uint32_t)park_read(&s->park, p + pq, len - pq)) != 0 && pq + pn + 3 <= len
                                                                            && p[pq + pn] == 'S' && p[pq + pn + 1] == 'L' && p[pq + pn + 2] >= 19
                                                                            && pq + pn + 3 + p[pq + pn + 2] <= len) {   /* 1.8.2, 1.8.3 */
                                                                            const uint8_t *q3 = p + pq + pn + 3;
                                                                            int r;
                                                                            me->sleeping = q3[0] < SLEEP_TICKS ? q3[0] : 0;
                                                                            me->spawn_fire = q3[1] ? 1 : 0; me->ambush = q3[2] ? 1 : 0;
                                                                            me->soft_hit = (uint16_t)ow_r16(q3 + 3);
                                                                            me->fx_hunger = (uint16_t)ow_r16(q3 + 5); me->fx_slow = (uint16_t)ow_r16(q3 + 7); me->fx_noheal = (uint16_t)ow_r16(q3 + 9);
                                                                            for (r = 0; r < RULE_N; r++) sim->rules[r] = q3[11 + r] ? 1 : 0;
                                                                            if (p[pq + pn + 2] >= 44) {   /* 1.8.4 */
                                                                                me->has_grave = q3[19] ? 1 : 0;
                                                                                me->grave_x = (int32_t)ow_r32(q3 + 20); me->grave_y = (int32_t)ow_r32(q3 + 24); me->grave_z = (int32_t)ow_r32(q3 + 28);
                                                                                me->stood_x = (int32_t)ow_r32(q3 + 32); me->stood_y = (int32_t)ow_r32(q3 + 36); me->stood_z = (int32_t)ow_r32(q3 + 40);
                                                                            }
                                                                            if (p[pq + pn + 2] >= 45 && p[pq + pn + 2] >= 45 + q3[44]) mob_slots(sim, q3 + 45, q3[44]);   /* 1.8.4 */
                                                                            if (p[pq + pn + 2] >= 49 && p[pq + pn + 2] == 49 + q3[44]) {
                                                                                me->sleep_from = ow_r32(q3 + 45 + q3[44]);   /* 1.9.8 */
                                                                                more_read(s, sim, q3 + 49 + q3[44], p + len, names, (int)nn);   /* 2.1 */
                                                                            }
                                                                        }
                                                                    }
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    s->seq = seq;
    s->nlv = (int)n;
    for (i = 0; i < n; i++) {
        s->lv[i].rx = (int32_t)ow_r32(p + 8 + 12 * i);
        s->lv[i].rz = (int32_t)ow_r32(p + 12 + 12 * i);
        s->lv[i].end = ow_r32(p + 16 + 12 * i);
    }
    s->sim = *sim;
    s->has_player = 1;
    return 1;
}

/* 1.2.3: a level record, with recbuf grown first for a commit longer than it */
static int level_get(FILE *f, uint32_t off, uint32_t *total)
{
    uint8_t h[HDR_LEN];
    if (!fseek(f, (long)off, SEEK_SET) && fread(h, 1, HDR_LEN, f) == HDR_LEN && ow_r32(h) == REC_MAGIC && ow_r32(h + 16) > LOG.pay_max)
        if (!rec_room(ow_r32(h + 16))) return -1;
    return get_record(f, off, MAX_POS, total);
}

static int level_has_commit(const char *path)
{
    FILE *f = fopen(path, "rb");
    uint32_t off = 0, n;
    int ok = 0;
    if (!f) return 0;
    while (level_get(f, off, &n) == 1) {
        off += n;
        if (ow_rec_type(&LOG) == R_COMMIT || ow_rec_type(&LOG) == R_COMMIT2) ok = 1;
    }
    fclose(f);
    return ok;
}

static void level_scan(Save *s, FILE *f)
{
    uint32_t off = 0, n;
    s->nlv = 0;
    s->has_player = 0;
    s->level_end = 0;
    while (level_get(f, off, &n) == 1) {
        if (ow_rec_type(&LOG) == R_COMMIT || ow_rec_type(&LOG) == R_COMMIT2) {
            if (!parse_commit(s, recbuf + HDR_LEN, ow_rec_len(&LOG), ow_rec_type(&LOG) == R_COMMIT2)) break;
            s->level_end = off + n;
        }
        off += n;
    }
}

int save_open(Save *s, const char *dir)
{
    char level[SAVE_PATH_MAX + 32], tmp[SAVE_PATH_MAX + 32], bak[SAVE_PATH_MAX + 32];
    FILE *f;
    WorldMeta *m;
    save_clear(s);
    snprintf(s->dir, sizeof(s->dir), "%s", dir);
    if (!save_read_meta(dir, &s->meta) || !secs_setup(s)) return 0;
    m = &s->meta;
    if (m->min_reader > SAVE_FORMAT || m->gen_version > GEN_VERSION) { s->too_new = 1; return 0; }
    if (m->data_version < DATA_OLDEST) { s->too_old = 1; return 0; }   /* 1.9.8: nothing of it is changed */
    if (m->gen_version < 1) return 0;
    if (m->format > SAVE_FORMAT || m->data_version > DATA_VERSION
        || !((m->height == WORLD_H && m->min_y == 0) || ((m->height == TALL_HEIGHT || m->height == HEIGHT_OF(12)) && m->min_y == TALL_Y0)))   /* 1.6.2: tall worlds */
        s->readonly = 1;                                /* readable, but never overwrite what we do not fully understand */

    join(level, dir, "level.oww");
    join(tmp, dir, "level.tmp");
    join(bak, dir, "level.bak");
    /* finish or undo a level compaction that was interrupted */
    f = fopen(level, "rb");
    if (!f) {
        if (level_has_commit(tmp)) rename(tmp, level);
        else rename(bak, level);
        f = fopen(level, "rb");
    }
    remove(tmp);
    if (f) {
        remove(bak);
        save_nomem = 0;
        level_scan(s, f);
        fclose(f);
        if (save_nomem) return 0;                       /* 2.0: no memory to read it: it isn't opened as if it were new, and written over */
    }
    /* a 0.3 world: from now on it holds 0.4 commits, so older builds must refuse it */
    if (!s->readonly && (m->format < SAVE_FORMAT || m->data_version < DATA_VERSION)) {
        if (!write_meta(dir, m) || !save_read_meta(dir, &s->meta)) s->readonly = 1;
    }
    return 1;
}

/* ---- regions ---- */
static uint32_t sec_slot(const Save *s, int32_t cx, int32_t cz, int sy)   /* 1.2.3: by the world's height */
{
    return ((((uint32_t)cz & 31u) << REGION_SHIFT) | ((uint32_t)cx & 31u)) * (uint32_t)s->sec_rows + (uint32_t)(sy - s->sec_lo);
}
static int sec_held(const Save *s, int sy) { return sy >= s->sec_lo && sy < s->sec_lo + s->sec_rows; }

static uint32_t committed_end(const Save *s, int32_t rx, int32_t rz)
{
    int i;
    for (i = 0; i < s->nlv; i++) if (s->lv[i].rx == rx && s->lv[i].rz == rz) return s->lv[i].end;
    return 0;
}

static int extra_put(Save *s, Region *r, int type, int sy, int32_t cx, int32_t cz, uint32_t off, uint32_t len)
{
    int i;
    for (i = 0; i < r->nextra; i++) {
        ExtraLoc *e = &r->extra[i];
        if (e->type == type && e->sy == sy && e->cx == cx && e->cz == cz) { e->off = off; e->len = len; return 1; }
    }
    if (r->nextra >= REGION_EXTRA_MAX) { s->readonly = 1; return 0; }
    r->extra[r->nextra].type = (uint8_t)type; r->extra[r->nextra].sy = (uint8_t)sy;
    r->extra[r->nextra].cx = cx; r->extra[r->nextra].cz = cz;
    r->extra[r->nextra].off = off; r->extra[r->nextra].len = len;
    r->nextra++;
    return 1;
}

/* index the record that get_record just read into recbuf */
static void index_record(Save *s, Region *r, uint32_t off, uint32_t total)
{
    int type = ow_rec_type(&LOG), sy = (int8_t)ow_rec_sub(&LOG);   /* 1.2.3: the section's y as a signed byte, -4 to 19 */
    int32_t cx = ow_rec_a(&LOG), cz = ow_rec_b(&LOG);
    if (floor_shift(cx, REGION_SHIFT) != r->rx || floor_shift(cz, REGION_SHIFT) != r->rz) return;
    if (type == R_SECTION && sec_held(s, sy)) {
        SecLoc *l = &r->sec[sec_slot(s, cx, cz, sy)];
        l->off = off; l->len = total;
    } else if (type >= 16 || type == R_SECTION) {
        extra_put(s, r, type, sy, cx, cz, off, total);
    }
}

static void region_scan(Save *s, Region *r)
{
    char path[SAVE_PATH_MAX + 32], tmp[SAVE_PATH_MAX + 32], bak[SAVE_PATH_MAX + 32];
    uint32_t off = 0, n, limit = committed_end(s, r->rx, r->rz);
    FILE *f;
    int st;
    region_path(tmp, s, r->rx, r->rz, "tmp");
    region_path(bak, s, r->rx, r->rz, "bak");
    region_path(path, s, r->rx, r->rz, "orr");
    remove(tmp);                                         /* a compaction that never finished */
    f = fopen(path, "rb");
    if (!f) { rename(bak, path); f = fopen(path, "rb"); }
    if (f) remove(bak);
    if (!limit) { if (f) fclose(f); return; }
    if (!f) { r->truncated = 1; return; }                /* committed data is gone */
    while ((st = get_record(f, off, limit, &n)) == 1) {
        index_record(s, r, off, n);
        off += n;
    }
    if (st < 0) r->truncated = 1;
    r->end = off;
    fclose(f);
}

static void touch(Save *s, Region *r) { r->stamp = ++s->stamp; }

static Region *region_find(Save *s, int32_t rx, int32_t rz)
{
    int i;
    for (i = 0; i < REGION_CACHE; i++)
        if (s->reg[i].used && s->reg[i].rx == rx && s->reg[i].rz == rz) return &s->reg[i];
    return NULL;
}

static Region *region_get(Save *s, int32_t rx, int32_t rz)
{
    Region *r = region_find(s, rx, rz), *pick = NULL;
    int i;
    if (r) { touch(s, r); return r; }
    for (i = 0; i < REGION_CACHE; i++) {
        if (!s->reg[i].used) { pick = &s->reg[i]; break; }
        if (!pick || s->reg[i].stamp < pick->stamp) pick = &s->reg[i];
    }
    { SecLoc *t = pick->sec; memset(pick, 0, sizeof(*pick)); pick->sec = t; }   /* 1.2.3: the table is in Save.secs */
    memset(pick->sec, 0, sizeof(SecLoc) * REGION_COLS * (size_t)s->sec_rows);
    pick->used = 1;
    pick->rx = rx; pick->rz = rz;
    touch(s, pick);
    region_scan(s, pick);
    return pick;
}

int save_load_section(Save *s, int32_t cx, int sy, int32_t cz, bid_t blocks[SEC_CELLS])
{
    char path[SAVE_PATH_MAX + 32];
    Region *r;
    SecLoc *loc;
    FILE *f;
    uint32_t total = 0;
    int ok = SAVE_DAMAGED;
    if (!sec_held(s, sy)) return SAVE_ABSENT;
    {                                                   /* 0.7.4: edits waiting in memory are newer than the files */
        int k = stash_find(s, cx, sy, cz);
        if (k >= 0) {
            int u = unpack_section(s->stash_data + s->stash[k].off, s->stash[k].len, blocks);
            return u > 0 ? SAVE_OK : SAVE_DAMAGED;
        }
    }
    r = region_get(s, floor_shift(cx, REGION_SHIFT), floor_shift(cz, REGION_SHIFT));
    loc = &r->sec[sec_slot(s, cx, cz, sy)];
    if (!loc->len) return r->truncated ? SAVE_DAMAGED : SAVE_ABSENT;   /* a cut-short region may have lost it */
    region_path(path, s, r->rx, r->rz, "orr");
    f = fopen(path, "rb");
    if (!f) return SAVE_DAMAGED;
    if (get_record(f, loc->off, MAX_POS, &total) == 1 && total == loc->len && ow_rec_type(&LOG) == R_SECTION) {
        int u = unpack_section(recbuf + HDR_LEN, ow_rec_len(&LOG), blocks);
        ok = u > 0 ? SAVE_OK : u < 0 ? SAVE_NEWER : SAVE_DAMAGED;
    }
    fclose(f);
    return ok;
}

int save_put_extra(Save *s, int type, int32_t cx, int sy, int32_t cz, const void *data, uint32_t len)
{
    int i;
    if (type < 16 || type > 254 || sy < 0 || sy > 255 || len > SAVE_XTRA_LEN) return 0;
    for (i = 0; i < s->nxtra; i++)
        if (s->xtra[i].type == type && s->xtra[i].sy == sy && s->xtra[i].cx == cx && s->xtra[i].cz == cz) break;
    if (i == s->nxtra) {
        if (i >= SAVE_XTRA_MAX) return 0;
        s->nxtra++;
    }
    s->xtra[i].type = type; s->xtra[i].sy = sy; s->xtra[i].cx = cx; s->xtra[i].cz = cz;
    s->xtra[i].len = len;
    memcpy(s->xtra[i].data, data, len);
    return 1;
}

int save_get_extra(Save *s, int type, int32_t cx, int sy, int32_t cz, void *out, uint32_t max)
{
    char path[SAVE_PATH_MAX + 32];
    Region *r;
    FILE *f;
    uint32_t total, len, i;
    int res = -1;
    for (i = 0; i < (uint32_t)s->nxtra; i++)
        if (s->xtra[i].type == type && s->xtra[i].sy == sy && s->xtra[i].cx == cx && s->xtra[i].cz == cz) {
            len = s->xtra[i].len < max ? s->xtra[i].len : max;
            memcpy(out, s->xtra[i].data, len);
            return (int)s->xtra[i].len;
        }
    r = region_get(s, floor_shift(cx, REGION_SHIFT), floor_shift(cz, REGION_SHIFT));
    for (i = 0; i < (uint32_t)r->nextra; i++) {
        const ExtraLoc *e = &r->extra[i];
        if (e->type != type || e->sy != sy || e->cx != cx || e->cz != cz) continue;
        region_path(path, s, r->rx, r->rz, "orr");
        f = fopen(path, "rb");
        if (!f) return -1;
        if (get_record(f, e->off, MAX_POS, &total) == 1 && total == e->len) {
            len = ow_rec_len(&LOG);
            memcpy(out, recbuf + HDR_LEN, len < max ? len : max);
            res = (int)len;
        }
        fclose(f);
        break;
    }
    return res;
}

/* ---- checkpoint ---- */
static void evict_all(Save *s)
{
    int i;
    for (i = 0; i < REGION_CACHE; i++) s->reg[i].used = 0;   /* they are rebuilt from the committed state when next needed */
}

static int need_add(int32_t *rx, int32_t *rz, int *n, int32_t x, int32_t z)
{
    int i;
    for (i = 0; i < *n; i++) if (rx[i] == x && rz[i] == z) return 1;
    if (*n >= REGION_CACHE) return 0;
    rx[*n] = x; rz[*n] = z;
    (*n)++;
    return 1;
}

/* appends one COMMIT naming nlv; on success it is the state of the world */
static int write_commit(Save *s, const LevelRegion *nlv, int n, const Sim *sim)
{
    char path[SAVE_PATH_MAX + 32];
    uint32_t len = pack_commit(s, nlv, n, sim), lvoff = s->level_end;
    FILE *f;
    if (!len || !lv_room(s, n)) { s->full = 1; return 0; }   /* 1.2.3: out of memory for the list */
    join(path, s->dir, "level.oww");
    f = fopen(path, "r+b");
    if (!f) f = fopen(path, "w+b");
    if (!f) return 0;
    if (fseek(f, (long)lvoff, SEEK_SET)) { fclose(f); return 0; }
    if (!put_record(f, R_COMMIT2, 0, 0, 0, len, &lvoff)) { fclose(f); return 0; }
    if (!ow_flush_close(f)) return 0;
    if (nlv != s->lv) memcpy(s->lv, nlv, sizeof(LevelRegion) * (size_t)n);
    s->nlv = n;
    s->level_end = lvoff;
    s->seq++;
    return 1;
}

/* A region file can end before the length its last commit names: a compaction rewrote it but was
 * cut off before its own commit, or the file was damaged. New records would land inside that stale
 * length and count as committed before their checkpoint's commit, so first commit the true lengths. */
static int settle_lengths(Save *s, const int32_t *rx, const int32_t *rz, int n)
{
    LevelRegion *nlv = scratch_lv(s->nlv);
    int i, k, stale = 0;
    if (!nlv) return 0;
    memcpy(nlv, s->lv, sizeof(LevelRegion) * (size_t)s->nlv);
    for (k = 0; k < n; k++) {
        const Region *r = region_find(s, rx[k], rz[k]);
        if (!r) return 0;
        for (i = 0; i < s->nlv; i++)
            if (nlv[i].rx == r->rx && nlv[i].rz == r->rz && nlv[i].end > r->end) { nlv[i].end = r->end; stale = 1; }
    }
    return !stale || write_commit(s, nlv, s->nlv, &s->sim);
}

static int stash_find(const Save *s, int32_t cx, int sy, int32_t cz)
{
    int i;
    for (i = s->nstash - 1; i >= 0; i--)
        if (s->stash[i].cx == cx && s->stash[i].cz == cz && s->stash[i].sy == sy) return i;
    return -1;
}

static int region_count(const Save *s, int32_t extra_rx, int32_t extra_rz)
{
    int32_t rx[SAVE_STASH_MAX + 1], rz[SAVE_STASH_MAX + 1];
    int n = 0, i, k;
    rx[n] = extra_rx; rz[n] = extra_rz; n++;
    for (i = 0; i < s->nstash; i++) {
        int32_t x = floor_shift(s->stash[i].cx, REGION_SHIFT), z = floor_shift(s->stash[i].cz, REGION_SHIFT);
        for (k = 0; k < n && !(rx[k] == x && rz[k] == z); k++) { }
        if (k == n) { rx[n] = x; rz[n] = z; n++; }
    }
    return n;
}

int save_stash_column(Save *s, const Column *c)
{
    int sy, n0 = s->nstash;
    uint32_t u0 = s->stash_used;
    if (s->readonly) return 1;
    if (s->unsafe) return 0;
    if (region_count(s, floor_shift(c->cx, REGION_SHIFT), floor_shift(c->cz, REGION_SHIFT)) > 2) return 0;   /* the checkpoint can hold 4 */
    for (sy = s->sec_lo; sy < s->sec_lo + s->sec_rows; sy++) {   /* 1.2.3: every section the world's height holds */
        uint32_t len;
        if (!(c->unsaved & SEC_BIT(sy)) || !c->sec[sy]) continue;
        sec_unpack(&c->sec[sy]->s, secbuf);        /* 1.6.1 */
        len = pack_section(secbuf, recbuf + HDR_LEN);
        if (s->nstash >= SAVE_STASH_MAX || s->stash_used + len > SAVE_STASH_BYTES) { s->nstash = n0; s->stash_used = u0; return 0; }
        memcpy(s->stash_data + s->stash_used, recbuf + HDR_LEN, len);
        s->stash[s->nstash].cx = c->cx; s->stash[s->nstash].cz = c->cz; s->stash[s->nstash].sy = sy;
        s->stash[s->nstash].off = s->stash_used; s->stash[s->nstash].len = len;
        s->nstash++;
        s->stash_used += len;
    }
    return 1;
}

static int checkpoint_once(Save *s, World *w, const Sim *sim);
int save_checkpoint(Save *s, World *w, const Sim *sim)
{
    s->full = 0;
    save_nomem = 0;
    /* 0.7.4: with stashed sections the regions to write can outnumber the cache. Then the stash goes
     * first, under the last committed player state (an older, whole state), then the rest */
    if (s->nstash && !s->readonly && !s->unsafe) {
        int32_t rx[REGION_CACHE], rz[REGION_CACHE];
        int n = 0, i, over = 0, ncol = w ? w->dim * w->dim : 0;
        for (i = 0; i < s->nstash && !over; i++)
            over = !need_add(rx, rz, &n, floor_shift(s->stash[i].cx, REGION_SHIFT), floor_shift(s->stash[i].cz, REGION_SHIFT));
        for (i = 0; i < ncol && !over; i++)
            if (w->cols[i].loaded && w->cols[i].unsaved)
                over = !need_add(rx, rz, &n, floor_shift(w->cols[i].cx, REGION_SHIFT), floor_shift(w->cols[i].cz, REGION_SHIFT));
        for (i = 0; i < s->nxtra && !over; i++)
            over = !need_add(rx, rz, &n, floor_shift(s->xtra[i].cx, REGION_SHIFT), floor_shift(s->xtra[i].cz, REGION_SHIFT));
        if (over) {
            int nx = s->nxtra;
            s->nxtra = 0;                                /* extra records wait for the full checkpoint */
            i = checkpoint_once(s, NULL, &s->sim);       /* 0.8.3: no copy of the Sim (about 200 KB now) */
            s->nxtra = nx;
            if (!i) return 0;
        }
    }
    return checkpoint_once(s, w, sim);
}

static int checkpoint_once(Save *s, World *w, const Sim *sim)
{
    LevelRegion *nlv;
    char path[SAVE_PATH_MAX + 32];
    int32_t nrx[REGION_CACHE], nrz[REGION_CACHE];
    int nneed = 0, i, k, sy, ncol = w ? w->dim * w->dim : 0, n_new;
    uint32_t off;
    FILE *f;

    if (s->readonly) return 1;
    if (s->unsafe) return 0;

    for (i = 0; i < ncol; i++) {
        const Column *c = &w->cols[i];
        if (c->loaded && c->unsaved &&
            !need_add(nrx, nrz, &nneed, floor_shift(c->cx, REGION_SHIFT), floor_shift(c->cz, REGION_SHIFT))) return 0;
    }
    for (i = 0; i < s->nxtra; i++)
        if (!need_add(nrx, nrz, &nneed, floor_shift(s->xtra[i].cx, REGION_SHIFT), floor_shift(s->xtra[i].cz, REGION_SHIFT)))
            return 0;
    for (i = 0; i < s->nstash; i++)
        if (!need_add(nrx, nrz, &nneed, floor_shift(s->stash[i].cx, REGION_SHIFT), floor_shift(s->stash[i].cz, REGION_SHIFT)))
            return 0;
    for (k = 0; k < nneed; k++) { Region *r = region_find(s, nrx[k], nrz[k]); if (r) touch(s, r); }
    for (k = 0; k < nneed; k++) if (!region_get(s, nrx[k], nrz[k])) return 0;
    if (!settle_lengths(s, nrx, nrz, nneed)) goto fail;

    if (!(nlv = scratch_lv(s->nlv + REGION_CACHE))) { s->full = 1; goto fail; }   /* 1.2.3: room for this checkpoint's new ones */
    memcpy(nlv, s->lv, sizeof(LevelRegion) * (size_t)s->nlv);
    n_new = s->nlv;

    for (k = 0; k < nneed; k++) {
        Region *r = region_find(s, nrx[k], nrz[k]);
        if (!r) goto fail;
        region_path(path, s, r->rx, r->rz, "orr");
        f = fopen(path, "r+b");
        if (!f) f = fopen(path, "w+b");
        if (!f) goto fail;
        off = r->end;
        if (fseek(f, (long)off, SEEK_SET)) { fclose(f); goto fail; }
        for (i = 0; i < s->nstash; i++) {                /* 0.7.4: stashed first, so a loaded column's newer edits win */
            uint32_t start = off;
            int32_t cx = s->stash[i].cx, cz = s->stash[i].cz;
            if (floor_shift(cx, REGION_SHIFT) != r->rx || floor_shift(cz, REGION_SHIFT) != r->rz) continue;
            memcpy(recbuf + HDR_LEN, s->stash_data + s->stash[i].off, s->stash[i].len);
            if (!put_record(f, R_SECTION, cx, s->stash[i].sy, cz, s->stash[i].len, &off)) { fclose(f); goto fail; }
            r->sec[sec_slot(s, cx, cz, s->stash[i].sy)].off = start;
            r->sec[sec_slot(s, cx, cz, s->stash[i].sy)].len = off - start;
        }
        for (i = 0; i < ncol; i++) {
            Column *c = &w->cols[i];
            if (!c->loaded || !c->unsaved) continue;
            if (floor_shift(c->cx, REGION_SHIFT) != r->rx || floor_shift(c->cz, REGION_SHIFT) != r->rz) continue;
            for (sy = s->sec_lo; sy < s->sec_lo + s->sec_rows; sy++) {   /* 1.2.3 */
                uint32_t start = off, len;
                if (!(c->unsaved & SEC_BIT(sy)) || !c->sec[sy]) continue;
                sec_unpack(&c->sec[sy]->s, secbuf);   /* 1.6.1 */
                len = pack_section(secbuf, recbuf + HDR_LEN);
                if (!put_record(f, R_SECTION, c->cx, sy, c->cz, len, &off)) { fclose(f); goto fail; }
                r->sec[sec_slot(s, c->cx, c->cz, sy)].off = start;
                r->sec[sec_slot(s, c->cx, c->cz, sy)].len = off - start;
            }
        }
        for (i = 0; i < s->nxtra; i++) {
            uint32_t start = off;
            if (floor_shift(s->xtra[i].cx, REGION_SHIFT) != r->rx || floor_shift(s->xtra[i].cz, REGION_SHIFT) != r->rz) continue;
            memcpy(recbuf + HDR_LEN, s->xtra[i].data, s->xtra[i].len);
            if (!put_record(f, s->xtra[i].type, s->xtra[i].cx, s->xtra[i].sy, s->xtra[i].cz, s->xtra[i].len, &off)) {
                fclose(f); goto fail;
            }
            if (!extra_put(s, r, s->xtra[i].type, s->xtra[i].sy, s->xtra[i].cx, s->xtra[i].cz, start, off - start)) {
                fclose(f); goto fail;
            }
        }
        if (!ow_flush_close(f)) goto fail;
        r->end = off;
        for (i = 0; i < n_new && !(nlv[i].rx == r->rx && nlv[i].rz == r->rz); i++) { }
        if (i == n_new) {
            if (save_test_region_cap && n_new >= save_test_region_cap) { s->full = 1; goto fail; }   /* 1.2.1: say so */
            nlv[n_new].rx = r->rx; nlv[n_new].rz = r->rz;
            n_new++;
        }
        nlv[i].end = off;
    }

    /* the commit: only now do the new records become part of the world */
    if (!write_commit(s, nlv, n_new, sim)) goto fail;
    s->full = 0;
    for (i = 0; i < ncol; i++) w->cols[i].unsaved = 0;
    s->nxtra = 0;
    s->nstash = 0; s->stash_used = 0;
    if (sim != &s->sim) s->sim = *sim;
    s->has_player = 1;
    return 1;
fail:
    evict_all(s);
    return 0;
}

/* ---- compaction: drop superseded records. The old file stays on disk until the new one is in place ---- */
static uint32_t live_bytes(const Save *s, const Region *r)
{
    uint32_t live = 0;
    int i;
    for (i = 0; i < REGION_COLS * s->sec_rows; i++) live += r->sec[i].len;
    for (i = 0; i < r->nextra; i++) live += r->extra[i].len;
    return live;
}

static int compact_region(Save *s, Region *r)
{
    char log[SAVE_PATH_MAX + 32], tmp[SAVE_PATH_MAX + 32], bak[SAVE_PATH_MAX + 32];
    static SecLoc *newsec;                              /* 1.2.3: from malloc, by the world's height */
    static int newrows;
    static uint32_t newextra[REGION_EXTRA_MAX];
    uint32_t off = 0;
    FILE *in, *out;
    int i, nsec = REGION_COLS * s->sec_rows;
    if (s->sec_rows > newrows || !newsec) {
        SecLoc *t = (SecLoc *)realloc(newsec, sizeof(SecLoc) * (size_t)nsec);
        if (!t) return 0;
        newsec = t; newrows = s->sec_rows;
    }
    region_path(log, s, r->rx, r->rz, "orr");
    region_path(tmp, s, r->rx, r->rz, "tmp");
    region_path(bak, s, r->rx, r->rz, "bak");
    in = fopen(log, "rb");
    if (!in) return 0;
    out = fopen(tmp, "wb");
    if (!out) { fclose(in); return 0; }
    for (i = 0; i < nsec; i++) {
        uint32_t total;
        newsec[i].len = 0;
        if (!r->sec[i].len) continue;
        if (get_record(in, r->sec[i].off, MAX_POS, &total) != 1 || total != r->sec[i].len || !ow_put(out, recbuf, total)) goto fail;
        newsec[i].off = off; newsec[i].len = total;
        off += total;
    }
    for (i = 0; i < r->nextra; i++) {
        uint32_t total;
        if (get_record(in, r->extra[i].off, MAX_POS, &total) != 1 || total != r->extra[i].len || !ow_put(out, recbuf, total)) goto fail;
        newextra[i] = off;
        off += total;
    }
    fclose(in);
    if (!ow_flush_close(out)) return 0;
    remove(bak);
    if (rename(log, bak)) return 0;
    if (rename(tmp, log)) { rename(bak, log); return 0; }
    remove(bak);
    memcpy(r->sec, newsec, sizeof(SecLoc) * (size_t)nsec);
    for (i = 0; i < r->nextra; i++) r->extra[i].off = newextra[i];
    r->end = off;
    return 1;
fail:
    fclose(in);
    fclose(out);
    return 0;
}

/* writes the level log again with just the newest commit */
static int level_rewrite(Save *s)
{
    char level[SAVE_PATH_MAX + 32], tmp[SAVE_PATH_MAX + 32], bak[SAVE_PATH_MAX + 32];
    uint32_t off = 0, len;
    FILE *f;
    join(level, s->dir, "level.oww");
    join(tmp, s->dir, "level.tmp");
    join(bak, s->dir, "level.bak");
    f = fopen(tmp, "wb");
    if (!f) return 0;
    len = pack_commit(s, s->lv, s->nlv, &s->sim);
    if (!len) { fclose(f); return 0; }
    if (!put_record(f, R_COMMIT2, 0, 0, 0, len, &off)) { fclose(f); return 0; }
    if (!ow_flush_close(f)) return 0;
    remove(bak);
    if (rename(level, bak)) return 0;
    if (rename(tmp, level)) { rename(bak, level); return 0; }
    remove(bak);
    s->level_end = off;
    return 1;
}

int save_compact(Save *s, int force)
{
    int i, changed = 0;
    if (s->readonly || !s->has_player) return 1;
    if (s->unsafe) return 0;
    for (i = 0; i < REGION_CACHE; i++) {
        Region *r = &s->reg[i];
        uint32_t live;
        int j;
        if (!r->used || r->truncated || !r->end) continue;
        live = live_bytes(s, r);
        if (!(force ? r->end > live : (r->end >= 65536 && r->end >= 2 * live))) continue;
        if (!compact_region(s, r)) return 0;
        for (j = 0; j < s->nlv; j++) if (s->lv[j].rx == r->rx && s->lv[j].rz == r->rz) s->lv[j].end = r->end;
        changed = 1;
    }
    if (changed || force || s->level_end >= 65536) {
        if (!level_rewrite(s)) {
            if (changed) s->unsafe = 1;                     /* files and level log disagree until a reopen settles it */
            return 0;
        }
    }
    return 1;
}
