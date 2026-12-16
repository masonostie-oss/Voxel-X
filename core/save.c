/* .oww world saves. SPDX-License-Identifier: MIT
 *
 * A world is a folder holding:
 *   world.meta   seed, generator version, mode, name (written once)
 *   save.oww     append-only log: SECTION and PLAYER records closed by a COMMIT
 *
 * Everything after the last COMMIT is ignored, so a cut-off write can only lose the
 * checkpoint being written. All integers are little-endian, field by field.
 */
#include "core.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define REC_MAGIC 0x3152564Fu          /* "OVR1" */
#define HDR_LEN   20
#define PAY_MAX   8200
enum { R_SECTION = 1, R_PLAYER = 2, R_COMMIT = 3 };

long save_fail_after = -1;
static uint8_t recbuf[HDR_LEN + PAY_MAX + 4];

uint32_t ov_crc32(uint32_t crc, const void *data, size_t n)
{
    static uint32_t t[256];
    const uint8_t *p = (const uint8_t *)data;
    if (!t[1]) {
        uint32_t i, k, c;
        for (i = 0; i < 256; i++) {
            for (c = i, k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
    }
    crc = ~crc;
    while (n--) crc = t[(crc ^ *p++) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

static void w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { w16(p, v); w16(p + 2, v >> 16); }
static uint32_t r16(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return r16(p) | (r16(p + 2) << 16); }

static void join(char *out, const char *dir, const char *name)
{
    snprintf(out, SAVE_PATH_MAX + 32, "%s/%s", dir, name);
}

static int put(FILE *f, const void *data, size_t n)
{
    if (save_fail_after >= 0) {                       /* simulated power cut */
        if ((long)n > save_fail_after) {
            if (save_fail_after) fwrite(data, 1, (size_t)save_fail_after, f);
            save_fail_after = 0;
            return 0;
        }
        save_fail_after -= (long)n;
    }
    return fwrite(data, 1, n, f) == n;
}

static int flush_close(FILE *f)
{
    int ok = fflush(f) == 0;
#ifndef _WIN32
    if (ok) fsync(fileno(f));
#else
    if (ok) _commit(fileno(f));
#endif
    return (fclose(f) == 0) && ok;
}

/* payload must already sit at recbuf + HDR_LEN */
static int put_record(FILE *f, int type, int32_t sx, int sy, int32_t sz, uint32_t len, uint32_t *off)
{
    uint32_t total = HDR_LEN + len + 4;
    w32(recbuf, REC_MAGIC);
    recbuf[4] = (uint8_t)type;
    recbuf[5] = (uint8_t)sy;
    w16(recbuf + 6, 0);
    w32(recbuf + 8, (uint32_t)sx);
    w32(recbuf + 12, (uint32_t)sz);
    w32(recbuf + 16, len);
    w32(recbuf + HDR_LEN + len, ov_crc32(0, recbuf, HDR_LEN + len));
    if (!put(f, recbuf, total)) return 0;
    *off += total;
    return 1;
}

/* reads one record into recbuf; returns its total size, 0 if damaged or absent */
static uint32_t get_record(FILE *f, uint32_t off)
{
    uint32_t len;
    if (fseek(f, (long)off, SEEK_SET)) return 0;
    if (fread(recbuf, 1, HDR_LEN, f) != HDR_LEN) return 0;
    if (r32(recbuf) != REC_MAGIC) return 0;
    len = r32(recbuf + 16);
    if (len > PAY_MAX) return 0;
    if (fread(recbuf + HDR_LEN, 1, len + 4, f) != len + 4) return 0;
    if (r32(recbuf + HDR_LEN + len) != ov_crc32(0, recbuf, HDR_LEN + len)) return 0;
    return HDR_LEN + len + 4;
}

static uint32_t rle_pack(const bid_t in[SEC_CELLS], uint8_t *out)
{
    uint32_t n = 0;
    int i = 0;
    while (i < SEC_CELLS) {
        int run = 1;
        while (i + run < SEC_CELLS && run < 255 && in[i + run] == in[i]) run++;
        out[n++] = (uint8_t)run;
        out[n++] = (uint8_t)in[i];
        i += run;
    }
    return n;
}

/* 1 = ok, 0 = damaged, -1 = well formed but holds block ids this build does not know */
static int rle_unpack(const uint8_t *in, uint32_t len, bid_t out[SEC_CELLS])
{
    uint32_t p;
    int n = 0, unknown = 0;
    if (len & 1) return 0;
    for (p = 0; p < len; p += 2) {
        int run = in[p];
        if (!run || n + run > SEC_CELLS) return 0;
        if (in[p + 1] >= B_COUNT) unknown = 1;
        { int k; for (k = 0; k < run; k++) out[n + k] = unknown ? B_AIR : in[p + 1]; }
        n += run;
    }
    if (n != SEC_CELLS) return 0;
    return unknown ? -1 : 1;
}

uint32_t ov_crc32_blocks(uint32_t crc, const bid_t b[SEC_CELLS])
{
    uint8_t lo[SEC_CELLS], hi[SEC_CELLS];
    int i, any = 0;
    for (i = 0; i < SEC_CELLS; i++) { lo[i] = (uint8_t)b[i]; hi[i] = (uint8_t)(b[i] >> 8); any |= hi[i]; }
    crc = ov_crc32(crc, lo, SEC_CELLS);
    return any ? ov_crc32(crc, hi, SEC_CELLS) : crc;
}

/* ---- world.meta ---- */
#define META_LEN 48

int save_read_meta(const char *dir, WorldMeta *m)
{
    char path[SAVE_PATH_MAX + 32];
    uint8_t b[META_LEN];
    FILE *f;
    size_t got;
    join(path, dir, "world.meta");
    f = fopen(path, "rb");
    if (!f) return 0;
    got = fread(b, 1, META_LEN, f);
    fclose(f);
    if (got != META_LEN || memcmp(b, "OVW1", 4) || r32(b + 44) != ov_crc32(0, b, 44)) return 0;
    m->gen_version = (uint16_t)r16(b + 6);
    m->seed = (uint64_t)r32(b + 8) | ((uint64_t)r32(b + 12) << 32);
    m->creative = b[16];
    memcpy(m->name, b + 17, 23);
    m->name[23] = 0;
    return r16(b + 4) == 1 && m->gen_version == GEN_VERSION;
}

int save_create(Save *s, const char *dir, const WorldMeta *m)
{
    char path[SAVE_PATH_MAX + 32], tmp[SAVE_PATH_MAX + 32];
    uint8_t b[META_LEN];
    FILE *f;
    memset(b, 0, sizeof(b));
    memcpy(b, "OVW1", 4);
    w16(b + 4, 1);
    w16(b + 6, GEN_VERSION);
    w32(b + 8, (uint32_t)m->seed);
    w32(b + 12, (uint32_t)(m->seed >> 32));
    b[16] = m->creative;
    { int i; for (i = 0; i < 23 && m->name[i]; i++) b[17 + i] = (uint8_t)m->name[i]; }
    w32(b + 44, ov_crc32(0, b, 44));

    join(path, dir, "save.oww");
    remove(path);
    join(tmp, dir, "world.tmp");
    f = fopen(tmp, "wb");
    if (!f) return 0;
    if (!put(f, b, META_LEN)) { fclose(f); return 0; }
    if (!flush_close(f)) return 0;
    join(path, dir, "world.meta");
    remove(path);
    if (rename(tmp, path)) return 0;

    memset(s, 0, sizeof(*s));
    snprintf(s->dir, sizeof(s->dir), "%s", dir);
    s->meta = *m;
    s->meta.gen_version = GEN_VERSION;
    return 1;
}

/* ---- the log ---- */
static SaveEntry *find(Save *s, int32_t sx, int sy, int32_t sz)
{
    int i;
    for (i = 0; i < s->n; i++)
        if (s->e[i].sx == sx && s->e[i].sz == sz && s->e[i].sy == sy) return &s->e[i];
    return NULL;
}

static int index_put(Save *s, int32_t sx, int sy, int32_t sz, uint32_t off, uint32_t len)
{
    SaveEntry *e = find(s, sx, sy, sz);
    if (!e) {
        if (s->n >= SAVE_INDEX_MAX) return 0;
        e = &s->e[s->n++];
    }
    e->sx = sx; e->sy = (uint8_t)sy; e->sz = sz; e->off = off; e->len = len;
    return 1;
}

static int read_player(Save *s, const uint8_t *p, uint32_t len)
{
    int i, n;
    if (len < 17) return 0;
    n = p[16];
    if (len != 17u + 2u * (uint32_t)n) return 0;
    memset(&s->player, 0, sizeof(s->player));
    memset(&s->inv, 0, sizeof(s->inv));
    s->player.x = (fx32)r32(p);
    s->player.y = (fx32)r32(p + 4);
    s->player.z = (fx32)r32(p + 8);
    s->player.yaw = (uint16_t)r16(p + 12);
    {
        int32_t pitch = (int32_t)r16(p + 14);
        if (pitch > 32767) pitch -= 65536;
        s->player.pitch = (int16_t)pitch;
    }
    for (i = 0; i < n && i < B_COUNT; i++) s->inv.count[i] = (uint16_t)r16(p + 17 + 2 * i);
    s->has_player = 1;
    return 1;
}

/* index everything up to the last commit in the file */
static void scan(Save *s, FILE *f)
{
    uint32_t off = 0, end = 0, n;
    s->n = 0;
    s->has_player = 0;
    while ((n = get_record(f, off)) != 0) {
        off += n;
        if (recbuf[4] == R_COMMIT) end = off;
    }
    s->end = end;
    for (off = 0; off < end; off += n) {
        n = get_record(f, off);
        if (!n) break;
        if (recbuf[4] == R_SECTION)
            index_put(s, (int32_t)r32(recbuf + 8), recbuf[5], (int32_t)r32(recbuf + 12), off, n);
        else if (recbuf[4] == R_PLAYER)
            read_player(s, recbuf + HDR_LEN, r32(recbuf + 16));
    }
}

static int has_commit(const char *path)
{
    FILE *f = fopen(path, "rb");
    uint32_t off = 0, n;
    int ok = 0;
    if (!f) return 0;
    while ((n = get_record(f, off)) != 0) {
        off += n;
        if (recbuf[4] == R_COMMIT) ok = 1;
    }
    fclose(f);
    return ok;
}

int save_open(Save *s, const char *dir)
{
    char log[SAVE_PATH_MAX + 32], tmp[SAVE_PATH_MAX + 32], bak[SAVE_PATH_MAX + 32];
    FILE *f;
    memset(s, 0, sizeof(*s));
    snprintf(s->dir, sizeof(s->dir), "%s", dir);
    if (!save_read_meta(dir, &s->meta)) return 0;
    join(log, dir, "save.oww");
    join(tmp, dir, "save.tmp");
    join(bak, dir, "save.bak");
    /* finish or undo a compaction that was interrupted */
    f = fopen(log, "rb");
    if (!f) {
        if (has_commit(tmp)) rename(tmp, log);
        else rename(bak, log);
        f = fopen(log, "rb");
    }
    remove(tmp);
    if (f) {
        remove(bak);
        scan(s, f);
        fclose(f);
    }
    return 1;
}

int save_load_section(Save *s, int32_t sx, int sy, int32_t sz, bid_t blocks[SEC_CELLS])
{
    char path[SAVE_PATH_MAX + 32];
    SaveEntry *e = find(s, sx, sy, sz);
    FILE *f;
    int ok = SAVE_DAMAGED;
    if (!e) return SAVE_ABSENT;
    join(path, s->dir, "save.oww");
    f = fopen(path, "rb");
    if (!f) return SAVE_DAMAGED;
    if (get_record(f, e->off) == e->len) {
        int r = rle_unpack(recbuf + HDR_LEN, r32(recbuf + 16), blocks);
        ok = r > 0 ? SAVE_OK : r < 0 ? SAVE_NEWER : SAVE_DAMAGED;
    }
    fclose(f);
    return ok;
}

static uint32_t pack_player(const Player *p, const Inventory *inv)
{
    uint8_t *o = recbuf + HDR_LEN;
    int i;
    w32(o, (uint32_t)p->x);
    w32(o + 4, (uint32_t)p->y);
    w32(o + 8, (uint32_t)p->z);
    w16(o + 12, p->yaw);
    w16(o + 14, (uint16_t)p->pitch);
    o[16] = B_COUNT;
    for (i = 0; i < B_COUNT; i++) w16(o + 17 + 2 * i, inv->count[i]);
    return 17 + 2 * B_COUNT;
}

int save_checkpoint(Save *s, World *w, const Player *p, const Inventory *inv)
{
    char path[SAVE_PATH_MAX + 32];
    static struct { int32_t sx, sz; uint8_t sy; uint32_t off, len; } done[SAVE_INDEX_MAX];
    int nd = 0, i, sy, fresh = 0, ncol = w ? w->dim * w->dim : 0;
    uint32_t off = s->end;
    FILE *f;

    join(path, s->dir, "save.oww");
    f = fopen(path, "r+b");
    if (!f) f = fopen(path, "w+b");
    if (!f) return 0;
    if (fseek(f, (long)off, SEEK_SET)) { fclose(f); return 0; }

    for (i = 0; i < ncol; i++) {
        Column *c = &w->cols[i];
        if (!c->loaded || !c->unsaved) continue;
        for (sy = 0; sy < WORLD_SECS_Y; sy++) {
            uint32_t start = off, len;
            if (!(c->unsaved & (1u << sy))) continue;
            if (!find(s, c->cx, sy, c->cz)) fresh++;
            if (nd >= SAVE_INDEX_MAX || s->n + fresh > SAVE_INDEX_MAX) goto fail;
            len = rle_pack(c->sec[sy].s.blocks, recbuf + HDR_LEN);
            if (!put_record(f, R_SECTION, c->cx, sy, c->cz, len, &off)) goto fail;
            done[nd].sx = c->cx; done[nd].sy = (uint8_t)sy; done[nd].sz = c->cz;
            done[nd].off = start; done[nd].len = off - start;
            nd++;
        }
    }
    if (!put_record(f, R_PLAYER, 0, 0, 0, pack_player(p, inv), &off)) goto fail;
    if (!put_record(f, R_COMMIT, 0, 0, 0, 0, &off)) goto fail;
    {   /* a zeroed magic after the commit, so leftovers of an earlier failed write can never read as records */
        static const uint8_t end_mark[4] = { 0, 0, 0, 0 };
        if (!put(f, end_mark, sizeof(end_mark))) goto fail;
    }
    if (!flush_close(f)) return 0;

    /* only now does the in-memory state change */
    for (i = 0; i < nd; i++) index_put(s, done[i].sx, done[i].sy, done[i].sz, done[i].off, done[i].len);
    for (i = 0; i < ncol; i++) w->cols[i].unsaved = 0;
    s->end = off;
    s->player = *p;
    s->inv = *inv;
    s->has_player = 1;
    return 1;
fail:
    fclose(f);
    return 0;
}

/* drop superseded records. The old log stays on disk until the new one is in place */
int save_compact(Save *s, int force)
{
    char log[SAVE_PATH_MAX + 32], tmp[SAVE_PATH_MAX + 32], bak[SAVE_PATH_MAX + 32];
    static uint32_t newoff[SAVE_INDEX_MAX];
    uint32_t live = 0, off = 0;
    FILE *in, *out;
    int i;

    for (i = 0; i < s->n; i++) live += s->e[i].len;
    if (!s->has_player || (!force && (s->end < 65536 || s->end < 2 * live))) return 1;
    join(log, s->dir, "save.oww");
    join(tmp, s->dir, "save.tmp");
    join(bak, s->dir, "save.bak");
    in = fopen(log, "rb");
    if (!in) return 0;
    out = fopen(tmp, "wb");
    if (!out) { fclose(in); return 0; }
    for (i = 0; i < s->n; i++) {
        if (get_record(in, s->e[i].off) != s->e[i].len || !put(out, recbuf, s->e[i].len)) goto fail;
        newoff[i] = off;
        off += s->e[i].len;
    }
    if (!put_record(out, R_PLAYER, 0, 0, 0, pack_player(&s->player, &s->inv), &off)) goto fail;
    if (!put_record(out, R_COMMIT, 0, 0, 0, 0, &off)) goto fail;
    fclose(in);
    if (!flush_close(out)) return 0;
    remove(bak);
    if (rename(log, bak)) return 0;
    if (rename(tmp, log)) { rename(bak, log); return 0; }
    remove(bak);
    for (i = 0; i < s->n; i++) s->e[i].off = newoff[i];
    s->end = off;
    return 1;
fail:
    fclose(in);
    fclose(out);
    return 0;
}
