/* Column pool and streaming. All memory comes from one block handed to world_init.
 * SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

#include "prof.h"
uint32_t (*prof_clock)(void);
uint32_t prof_us[P_N];
static int gen_section_t(uint64_t seed, int gen, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{ int r; PROF(P_LAND, r = gen_section(seed, gen, cx, sy, cz, out)); return r; }
/* 1.9: light's own work units run about 2 times fast against DSi microseconds (measured): the loading counts them
 * twice over, so a frame's loading time holds what it says. A whole job (1 << 20 units) runs as before */
#define LIGHT_SCALE(w) ((w)->one_go ? 1 : 2)
static int light_begin_t(World *w, Column *c, int lamps) { int r; PROF(P_LIGHT, r = light_begin(w, c, lamps)); return r * LIGHT_SCALE(w); }
static int light_step_t(World *w, int units)
{
    int r, u = units >= 1 << 20 ? units : units / LIGHT_SCALE(w);
    PROF(P_LIGHT, r = light_step(w, u));
    return units >= 1 << 20 ? r : units - (u - r) * LIGHT_SCALE(w);
}
static int light_next_units_t(const World *w) { return light_next_units(w) * LIGHT_SCALE(w); }
static void tint_column_t(const World *w, Column *c) { PROF(P_TINT, tint_column(w, c)); }
uint32_t world_topo;
static void mesh_section_t(World *w, Column *c, int sy)
{
    SecSlot *s = c->sec[sy];
    uint8_t was[6];
    memcpy(was, s->conn, 6);
    PROF(P_MESH, mesh_section(w, c, sy));
    if (memcmp(was, s->conn, 6)) world_topo++;
}
#define gen_section gen_section_t
#define light_begin light_begin_t
#define light_step light_step_t
#define light_next_units light_next_units_t
#define tint_column tint_column_t
#define mesh_section mesh_section_t
#include <string.h>

size_t world_mem_size(int radius, int chunks)
{
    int dim = 2 * radius + 1;
    return (size_t)dim * dim * sizeof(Column) + (size_t)dim * dim * SECS_TALL * sizeof(SecSlot) + (size_t)chunks * sizeof(MeshChunk)
           + 2 * sizeof(LightQueue) + light_job_size() + 64   /* 0.9.4: the stepped light's queue */
           + sec_pool_size(SEC_POOL_PAGES(dim * dim)) + 8;   /* 1.6.1: the pages of packed sections (1.6.2: by columns) */
}

void world_init(World *w, void *mem, int radius, int chunks)
{
    OwArena a;
    MeshChunk *c;
    int i;
    registry_init();
    memset(w, 0, sizeof(*w));
    w->radius = radius;
    w->dim = 2 * radius + 1;
    ow_arena_init(&a, mem, world_mem_size(radius, chunks));
    w->cols = (Column *)ow_arena_take(&a, (size_t)w->dim * w->dim * sizeof(Column), 8);
    w->nslots = w->dim * w->dim * SECS_TALL;           /* 1.2.1; 1.6.2: room for a tall world's 24 */
    w->slots = (SecSlot *)ow_arena_take(&a, (size_t)w->nslots * sizeof(SecSlot), 8);
    c = (MeshChunk *)ow_arena_take(&a, (size_t)chunks * sizeof(MeshChunk), 8);
    w->q_add = (LightQueue *)ow_arena_take(&a, sizeof(LightQueue), 8);
    w->q_del = (LightQueue *)ow_arena_take(&a, sizeof(LightQueue), 8);
    w->lj = (LightJob *)ow_arena_take(&a, light_job_size(), 8);
    sec_pool_init(&w->pool, ow_arena_take(&a, sec_pool_size(SEC_POOL_PAGES(w->dim * w->dim)), 8), SEC_POOL_PAGES(w->dim * w->dim));
    light_cancel(w);
    for (i = 0; i < chunks; i++) c[i].next = (i + 1 < chunks) ? &c[i + 1] : NULL;
    w->free_chunks = c;
    w->chunks_total = w->chunks_free = chunks;
    memset(w->slots, 0, (size_t)w->nslots * sizeof(SecSlot));
    for (i = 0; i < w->dim * w->dim; i++) {
        memset(&w->cols[i], 0, sizeof(Column));
        w->cols[i].sec = w->cols[i].sec_tab + SEC_BELOW;   /* 1.2.3 */
    }
    w->y0 = 0; w->y1 = 0;
    world_set_height(w, 0, WORLD_H);
}

/* 1.6.2: the sections each column holds, W_SY0 to W_SY1 - 1, from its own run of slots; the rest are absent */
void world_set_height(World *w, int y0, int height)
{
    int i, s;
    if (y0 < TALL_MIN_Y || (y0 & 15) || (height & 15) || height <= 0 || y0 + height > TALL_MIN_Y + TALL_H) { y0 = 0; height = WORLD_H; }
    for (i = 0; i < w->dim * w->dim; i++) {
        Column *c = &w->cols[i];
        for (s = 0; s < SECS_TALL; s++) {
            SecSlot *k = &w->slots[i * SECS_TALL + s];
            if (w->y1 > w->y0) { mesh_free(w, k); sec_free(w, &k->s); }
            c->sec_tab[s] = NULL;
        }
        c->loaded = 0; world_topo++;
        c->unsaved = 0;
    }
    w->y0 = y0; w->y1 = y0 + height;
    w->win_lo = W_SY0(w); w->win_n = W_SY1(w) - W_SY0(w);   /* 1.2.3: the window is the whole height played */
    for (i = 0; i < w->dim * w->dim; i++)
        for (s = 0; s < w->win_n; s++) w->cols[i].sec[w->win_lo + s] = &w->slots[i * SECS_TALL + s];
    w->part_on = 0; w->gs_on = 0;
    w->pool_short = 0;
    w->deep_on = 0;
    light_cancel(w);
}

void world_reset(World *w, uint64_t seed, Save *save)
{
    int i, s, y0 = 0, h = WORLD_H;
    for (i = 0; i < w->dim * w->dim; i++) {
        for (s = W_SY0(w); s < W_SY1(w); s++) { mesh_free(w, w->cols[i].sec[s]); sec_free(w, &w->cols[i].sec[s]->s); }
        w->cols[i].loaded = 0; world_topo++;
        w->cols[i].unsaved = 0;
    }
    if (save && (save->meta.height == TALL_HEIGHT || save->meta.height == HEIGHT_OF(12)) && save->meta.min_y == TALL_Y0) { y0 = TALL_Y0; h = save->meta.height; }   /* 1.6.2 */
    if (y0 != w->y0 || y0 + h != w->y1) world_set_height(w, y0, h);
    w->seed = seed;
    w->save = save;
    /* a saved world keeps the terrain version it was made with; without a save it is classic (tests) */
    w->gen = (uint16_t)(save && save->meta.gen_version >= 1 && save->meta.gen_version <= GEN_VERSION ? save->meta.gen_version : 1);
    w->ccx = w->ccz = 0;
    w->wrap_x = w->wrap_z = 0;
    w->lost_quads = w->lost_light = 0;
    w->damaged = w->newer = 0;
    w->part_on = 0; w->gs_on = 0;
    w->out_n = 0;                                      /* 1.9.8 */
    w->pool_short = 0;
    w->deep_on = 0;
    w->eye_on = 0;                                     /* 1.6.5: set again by whoever plays it */
    park_clear(&w->park);                              /* 1.8.1: the creatures waiting far away, as the save last had them */
    if (save) { park_swap(&w->park, &save->park); park_clear(&save->park); save->live = &w->park; }
    light_cancel(w);
}

static int wrap(int32_t a, int m) { int r = (int)(a % m); return r < 0 ? r + m : r; }

/* 0.8.2: the same slot as wrap(a, m), measured from base, a multiple of m near the centre. Nearly every lookup is
 * within a view of the centre, so this is a subtraction and a compare; the DSi has no divide instruction, and
 * each % was a call into a software divide, two per column lookup. */
static inline int wrap_near(int32_t a, int32_t base, int m)
{
    /* 0.9.1: in 32 bits, which the DSi's Thumb code does in a few steps (the 64-bit compares took dozens). With base
     * under 2^30 either way, a - base is far from +-2^32, so the difference mod 2^32 says which case it is exactly */
    if ((uint32_t)base + 0x40000000u < 0x80000000u) {
        uint32_t d = (uint32_t)a - (uint32_t)base;
        if (d < (uint32_t)m) return (int)d;
        if (d + (uint32_t)m < (uint32_t)m) return (int)(d + (uint32_t)m);   /* -m <= a - base < 0 */
        if (d - (uint32_t)m < (uint32_t)m) return (int)(d - (uint32_t)m);   /* m <= a - base < 2m */
        return wrap(a, m);
    } else {
        int64_t d = (int64_t)a - base;
        if (d >= 0 && d < m) return (int)d;
        if (d < 0 && d >= -m) return (int)(d + m);
        if (d >= m && d < 2 * m) return (int)(d - m);
        return wrap(a, m);
    }
}

static inline Column *slot_for(const World *w, int32_t cx, int32_t cz)
{
    return &w->cols[wrap_near(cz, w->wrap_z, w->dim) * w->dim + wrap_near(cx, w->wrap_x, w->dim)];
}

/* 0.9.4: most lookups land in the column the last one did (a creature's cells, a blast, light spreading), so that
 * column is tried first. A column always sits in the same slot (its place mod dim), so a loaded slot holding cx, cz
 * is the one slot_for finds: the same answer, without the slot sums (about 30 Thumb instructions a lookup) */
static inline Column *col_at(const World *w, int32_t cx, int32_t cz)
{
    Column *c = w->hint;
    if (c && c->cx == cx && c->cz == cz && c->loaded) return c;
    c = slot_for(w, cx, cz);
    if (!(c->loaded && c->cx == cx && c->cz == cz)) return NULL;
    ((World *)w)->hint = c;                             /* the World is never const memory; only its blocks are read */
    return c;
}

Column *world_column(const World *w, int32_t cx, int32_t cz)
{
    return col_at(w, cx, cz);
}

void world_set_center(World *w, int32_t cx, int32_t cz)
{
    if (cx != w->ccx || cz != w->ccz) w->pool_short = 0;   /* 1.6.2: try again for room */
    w->ccx = cx; w->ccz = cz;
    w->wrap_x = cx - wrap(cx, w->dim);
    w->wrap_z = cz - wrap(cz, w->dim);
}

/* 0.8.1: a column loads in parts (start, each section, then light), so the DSi can spread one column over
 * several frames instead of stalling on it when you cross into new ground. The result is the same. */
static void col_start(World *w, Column *c, int32_t cx, int32_t cz)
{
    int sy;
    if (c->loaded && c->unsaved && w->checkpoint) w->checkpoint(w->checkpoint_ctx, c);
    c->loaded = 0; world_topo++;
    c->cx = cx;
    c->cz = cz;
    c->unsaved = 0;
    c->lamps = 0;
    c->deep = 0;
    for (sy = W_SY0(w); sy < W_SY1(w); sy++) { mesh_free(w, c->sec[sy]); sec_free(w, &c->sec[sy]->s); }   /* 1.6.2: its pages back first */
    tint_column(w, c);                        /* 0.9.6: its grass and leaf colours */
}

/* 1.6.2: room in the pool for a column at its worst; if there isn't, it waits (counted as loaded, so loading ends)
 * and the slot stays empty until the centre moves */
static int col_room(World *w)
{
    if (w->pool.nfree >= COL_PAGES(w)) return 1;
    w->pool_short = 1;
    return 0;
}

void world_set_eye(World *w, int32_t y) { w->eye_y = y; w->eye_on = 1; }

/* 1.6.5: a new section of a tall world's deep ground waits when it lies more than a section under what a tick there
 * needs (DEEP_LOW): the streaming makes that next section ahead of time, so walking down seldom waits for it */
static int deep_waits(const World *w, const Column *c, int sy)
{
    return w->eye_on && W_DEEP(w, c->cx) && sy < DEEP_LOW(w->eye_y) - 1;
}

static void col_section(World *w, Column *c, int sy)
{
    SecSlot *s = c->sec[sy];
    static bid_t b[SEC_CELLS];               /* 1.6.1: read or made here, then packed */
    int r;
    if (w->gs_on && w->gs_cx == c->cx && w->gs_cz == c->cz && w->gs_sy == sy) w->gs_on = 0;   /* 1.9: made whole after all */
    mesh_free(w, s);
    r = w->save ? save_load_section(w->save, c->cx, sy, c->cz, b) : SAVE_ABSENT;
    if (r == SAVE_DAMAGED) w->damaged++;
    if (r == SAVE_NEWER) w->newer++;
    if (r != SAVE_OK && deep_waits(w, c, sy)) {   /* 1.6.5: far under the eye: plain stone in the dark until it's near */
        sec_one(w, &s->s, B_STONE);            /* 1.9: as one kind, never written out cell by cell */
        sec_light_fill(w, &s->s, 0);
        memset(s->conn, 0, 6);                /* closed: nothing is seen through it */
        s->dirty = 1;
        c->deep |= 1u << (sy - W_SY0(w));
        return;
    }
    /* 0.9.4: a saved section may hold torches anywhere; a new one says where it may hold lamps. Its light is cleared
     * when the column's light begins (LIGHT_FRESH) */
    if (r != SAVE_OK ? gen_section(w->seed, w->gen, c->cx, sy, c->cz, b) : 1) c->lamps |= 1u << (sy - W_SY0(w));
    if (r != SAVE_OK && sy == 0 && W_TALL(w) && !IN_NETHER(c->cx * 16)) {   /* 1.6.2: a tall world's ground goes on down */
        int i;
        for (i = 0; i < 5 * 256; i++) if (b[i] == B_BEDROCK) b[i] = B_STONE;
    }
    sec_pack(w, &s->s, b);                    /* counts nonair too */
    sec_light_fill(w, &s->s, 0);              /* cleared again when the column's light begins */
    memset(s->conn, 0x3F, 6); if (c->loaded) world_topo++;   /* 0.7.5: open until its first mesh says otherwise; 1.9: the cull sees loaded columns only */
    s->dirty = 1;
}

/* 1.9: col_section a step at a time, for loading in parts: 1 while more steps follow. A saved section, or one that
 * waits deep down, is a single step as before; a new one is made in gen_section_step's steps into a buffer of its
 * own, and packed after the last. w->gs says where it is; any other way of loading the section starts it again */
static int col_section_step(World *w, Column *c, int sy)
{
    static bid_t b[SEC_CELLS];
    SecSlot *s = c->sec[sy];
    if (w->one_go) { w->gs_on = 0; col_section(w, c, sy); return 0; }
    if (!w->gs_on || w->gs_cx != c->cx || w->gs_cz != c->cz || w->gs_sy != sy) {
        int r = w->save ? save_load_section(w->save, c->cx, sy, c->cz, b) : SAVE_ABSENT;
        if (r == SAVE_OK || deep_waits(w, c, sy)) { w->gs_on = 0; col_section(w, c, sy); return 0; }   /* reads it again: rare */
        w->gs_on = 1; w->gs_cx = c->cx; w->gs_cz = c->cz; w->gs_sy = (int8_t)sy;
        w->gs.step = 0; w->gs.lamps = 0;
        if (r == SAVE_DAMAGED) w->damaged++;
        if (r == SAVE_NEWER) w->newer++;
        return 1;
    }
    {   /* 1.9: the speed test counts the steps as land (they were in "the rest") */
        int more;
        PROF(P_LAND, more = gen_section_step(w->seed, w->gen, c->cx, sy, c->cz, b, &w->gs));
        if (more) return 1;
    }
    w->gs_on = 0;
    mesh_free(w, s);
    if (w->gs.lamps) c->lamps |= 1u << (sy - W_SY0(w));
    if (sy == 0 && W_TALL(w) && !IN_NETHER(c->cx * 16)) {   /* 1.6.2: a tall world's ground goes on down */
        int i;
        for (i = 0; i < 5 * 256; i++) if (b[i] == B_BEDROCK) b[i] = B_STONE;
    }
    sec_pack(w, &s->s, b);
    sec_light_fill(w, &s->s, 0);
    memset(s->conn, 0x3F, 6); if (c->loaded) world_topo++;
    s->dirty = 1;
    return 0;
}

/* 0.9.4: the column's light is done (and light_step has loaded it) */
static void col_lit(World *w, Column *c)
{
    static uint32_t serial;
    int32_t cx = c->cx, cz = c->cz;
    int sy, i;
    c->serial = ++serial; world_topo++;
    /* neighbours can now mesh their shared border */
    for (i = 0; i < 4; i++) {
        static const int d[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
        Column *n = world_column(w, cx + d[i][0], cz + d[i][1]);
        if (n) for (sy = W_SY0(w); sy < W_SY1(w); sy++) { n->sec[sy]->dirty = 1; sec_light_compact(w, &n->sec[sy]->s); }
    }
    for (sy = W_SY0(w); sy < W_SY1(w); sy++) sec_light_compact(w, &c->sec[sy]->s);   /* 1.6.1: one light value takes no page */
}

static void col_finish(World *w, Column *c)
{
    light_begin(w, c, (int)(c->lamps | LIGHT_FRESH));
    while (light_busy(w)) light_step(w, 1 << 20);
    col_lit(w, c);
}

/* ---- 1.6.5: deep land on demand ----
 * A section that waited is made where it is: its blocks as a new one gets them, then its column's light again, adding
 * to what is there (it was all dark stone, so nothing goes out). The light job is shared with the loading in parts, so
 * one waits for the other. Made, it meshes again with what it touches */
static int deep_gen(World *w, Column *c, int sy)
{
    static const int8_t D4[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
    static bid_t b[SEC_CELLS];
    SecSlot *s = c->sec[sy];
    int bit = sy - W_SY0(w), lamp = 0, i;
    if (gen_section(w->seed, w->gen, c->cx, sy, c->cz, b)) lamp = 1 << bit;
    if (sy == 0) for (i = 0; i < 5 * 256; i++) if (b[i] == B_BEDROCK) b[i] = B_STONE;   /* as col_section */
    sec_pack(w, &s->s, b);
    c->deep &= ~(1u << bit);
    c->lamps |= (uint32_t)lamp;
    memset(s->conn, 0x3F, 6); world_topo++;
    s->dirty = 1;
    if (sy + 1 < W_SY1(w)) c->sec[sy + 1]->dirty = 1;
    if (sy > W_SY0(w)) c->sec[sy - 1]->dirty = 1;
    for (i = 0; i < 4; i++) {
        Column *n = world_column(w, c->cx + D4[i][0], c->cz + D4[i][1]);
        if (n) { n->sec[sy]->dirty = 1; if (sy + 1 < W_SY1(w)) n->sec[sy + 1]->dirty = 1; }
    }
    return lamp;
}

static void deep_lit(World *w, Column *c, int sy)
{
    static const int8_t D4[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
    int k, i;
    (void)sy;
    for (k = W_SY0(w); k < W_SY1(w); k++) sec_light_compact(w, &c->sec[k]->s);   /* the light walked over takes no page */
    for (i = 0; i < 4; i++) {
        Column *n = world_column(w, c->cx + D4[i][0], c->cz + D4[i][1]);
        if (n) for (k = W_SY0(w); k < W_SY1(w); k++) sec_light_compact(w, &n->sec[k]->s);
    }
    w->deep_on = 0;
}

/* the next section to make: the nearest column first, then its highest. need: only what a tick needs, in the 3 x 3
 * around the centre from DEEP_LOW up; else what the eye wants, a section more */
static Column *deep_next(const World *w, int need, int *osy)
{
    Column *best = NULL;
    int bd = 1 << 30, dx, dz, r = need ? 1 : w->radius, lo;
    if (!w->eye_on || w->pool.nfree < 4) return NULL;  /* room for the worst section, as a column has */
    lo = DEEP_LOW(w->eye_y) - (need ? 0 : 1) - W_SY0(w);
    if (lo < 0) lo = 0;
    if (lo >= 32) return NULL;
    for (dz = -r; dz <= r; dz++) for (dx = -r; dx <= r; dx++) {
        Column *c = world_column(w, w->ccx + dx, w->ccz + dz);
        uint32_t m;
        int d = dx * dx + dz * dz, top = lo;
        if (!c || d >= bd || !(m = c->deep >> lo)) continue;
        while (m >>= 1) top++;
        bd = d; best = c; *osy = W_SY0(w) + top;
    }
    return best;
}

/* made and lit in one go (the light job must be free) */
static void deep_now(World *w, Column *c, int sy)
{
    int lamp = deep_gen(w, c, sy);
    light_begin(w, c, lamp);
    while (light_busy(w)) light_step(w, 1 << 20);
    deep_lit(w, c, sy);
}

int world_deep_ready(const World *w, int32_t cx, int32_t cz, int32_t y)
{
    const Column *c = world_column(w, cx, cz);
    int lo;
    if (!c) return 0;
    if (!c->deep && !w->deep_on) return 1;
    lo = DEEP_LOW(y) - W_SY0(w);
    if (lo < 0) lo = 0;
    if (lo < 32 && (c->deep >> lo)) return 0;
    if (w->deep_on && w->deep_cx == cx && w->deep_cz == cz && w->deep_sy >= DEEP_LOW(y)) return 0;   /* still being lit */
    return 1;
}

static void load_column(World *w, Column *c, int32_t cx, int32_t cz)
{
    int sy;
    col_start(w, c, cx, cz);
    if (!col_room(w)) return;
    for (sy = W_SY0(w); sy < W_SY1(w); sy++) col_section(w, c, sy);
    col_finish(w, c);
}

/* nearest missing column, or 0 when the area is complete */
static int next_missing(const World *w, int32_t *ox, int32_t *oz)
{
    int best = 1 << 30, dx, dz;
    if (w->pool_short) return 0;                        /* 1.6.2: no room: the rest wait */
    for (dz = -w->radius; dz <= w->radius; dz++)
        for (dx = -w->radius; dx <= w->radius; dx++) {
            int d = dx * dx + dz * dz;
            if (d < best && !world_column(w, w->ccx + dx, w->ccz + dz)) {
                best = d;
                *ox = w->ccx + dx;
                *oz = w->ccz + dz;
            }
        }
    return best != (1 << 30);
}

int world_missing(const World *w)
{
    int n = 0, dx, dz, sy;
    if (w->pool_short) return 0;                        /* 1.6.2: the rest wait for room */
    for (dz = -w->radius; dz <= w->radius; dz++)
        for (dx = -w->radius; dx <= w->radius; dx++)
            n += !world_column(w, w->ccx + dx, w->ccz + dz);
    return n + (deep_next(w, 1, &sy) != NULL);           /* 1.6.5: and deep ground a tick here needs */
}

/* a part-loaded column that has left the view is dropped; its slot stays unloaded */
static void drop_far_part(World *w)
{
    int32_t dx = w->part_cx - w->ccx, dz = w->part_cz - w->ccz;
    if (w->part_on && (dx < -w->radius || dx > w->radius || dz < -w->radius || dz > w->radius)) { w->part_on = 0; w->gs_on = 0; light_cancel(w); }
}

/* finish the column begun in parts, or the deep section being lit; 1 if there was one */
static int jobs_finish(World *w)
{
    if (w->part_on) {
        Column *c = slot_for(w, w->part_cx, w->part_cz);
        while (w->part_sy < w->win_n) col_section(w, c, W_SY0(w) + w->part_sy++);   /* 1.6.2: part_sy counts from the lowest */
        if (w->part_sy == w->win_n) col_finish(w, c);     /* 0.9.4: or its light, already begun, runs to the end */
        else { while (light_busy(w)) light_step(w, 1 << 20); col_lit(w, c); }
        w->part_on = 0;
        return 1;
    }
    if (w->deep_on) {                               /* 1.6.5 */
        while (light_busy(w)) light_step(w, 1 << 20);
        deep_lit(w, slot_for(w, w->deep_cx, w->deep_cz), w->deep_sy);
        return 1;
    }
    return 0;
}

int world_stream(World *w, int max_columns)
{
    int32_t cx = 0, cz = 0;
    drop_far_part(w);
    if (max_columns > 0 && jobs_finish(w)) max_columns--;   /* the column already begun */
    while (max_columns-- > 0) {
        int sy;
        Column *d = deep_next(w, 1, &sy);           /* 1.6.5: deep ground a tick needs, then new columns, then the rest */
        if (d) deep_now(w, d, sy);
        else if (next_missing(w, &cx, &cz)) load_column(w, slot_for(w, cx, cz), cx, cz);
        else if ((d = deep_next(w, 0, &sy)) != NULL) deep_now(w, d, sy);
        else break;
    }
    return world_missing(w);
}

/* 0.9.4: about how many work units (a microsecond of the DSi's time each) a section of new ground takes: a section
 * costs about its solid blocks, which its neighbour toward the centre, already loaded, shows well. The Nether's
 * caverns cost the same full or empty */
#define SECTION_UNITS_MAX 5600
#define TINT_UNITS(w) ((w)->gen >= 2 ? 1200 : 0)   /* 0.9.6: a column's grass colours on the DSi, about 0.4 to 2.3 ms */
#define SECTION_UNITS(nonair) (400 + ((nonair) ? 600 : 0) + (nonair) + (nonair) / 10)
static int section_units(const World *w, int32_t cx, int sy, int32_t cz)
{
    int32_t nx = cx + (cx < w->ccx) - (cx > w->ccx), nz = cz + (cz < w->ccz) - (cz > w->ccz);
    const Column *n = world_column(w, nx, nz);
    if (IN_NETHER(cx * 16)) return SECTION_UNITS_MAX - 600;
    if (!n || (nx == cx && nz == cz)) return SECTION_UNITS_MAX;
    return SECTION_UNITS(n->sec[sy]->s.nonair);
}

/* 1.9: a new section is made in steps (col_section_step). Key 0 is its start (reading the card), then 1 to 5 are
 * gen_section_step's steps for terrain 6 and on: the column's plan (once a column; less for its later sections, whose
 * plan is kept), the land, the ores and caves, the carving and the rest. Older terrains, the Ashlands and the
 * world's far top and bottom are made whole in their first step. In DSi microseconds, measured (see the guide) */
static const uint16_t GS_UNITS[5] = { 6000, 1000, 1200, 800, 1300 };   /* about the average of each; the plan when not made yet */
static int gs_key(const World *w, int sy)
{
    return w->gs_on && w->gs_cx == w->part_cx && w->gs_cz == w->part_cz && w->gs_sy == sy ? w->gs.step + 1 : 0;
}
static int step_units(const World *w, int32_t cx, int sy, int k)
{
    if (w->one_go) return section_units(w, cx, sy, w->part_cz);   /* as 1.8 counted a section */
    if (!k) return 400;
    if (w->gen < 6 || IN_NETHER(cx * 16) || ((sy < 0 || sy >= WORLD_SECS_Y) && w->gen < 9)) return SECTION_UNITS_MAX;
    if (k == 1 && gen_plan_ready(w->seed, w->gen, cx, w->part_cz)) return 100;
    return GS_UNITS[k - 1 < 4 ? k - 1 : 4];
}

/* the units the next part takes; 0 when nothing is left to load */
#define DEEP_UNITS (SECTION_UNITS_MAX + 600)        /* 1.6.5: a deep section and its light's start */
#define DEEP_WAIT_UNITS 200                         /* and one that waits: 4,096 cells of stone packed */
int world_part_units(World *w)
{
    int32_t cx = 0, cz = 0;
    int sy;
    drop_far_part(w);
    if (w->deep_on) return light_next_units(w);
    if (!w->part_on) {
        if (deep_next(w, 1, &sy)) return DEEP_UNITS;
        if (next_missing(w, &cx, &cz)) return section_units(w, cx, W_SY0(w), cz) + 300 + TINT_UNITS(w);
        return deep_next(w, 0, &sy) ? DEEP_UNITS : 0;
    }
    if (w->part_sy < w->win_n) {
        const Column *c = slot_for(w, w->part_cx, w->part_cz);
        if (deep_waits(w, c, W_SY0(w) + w->part_sy)) return DEEP_WAIT_UNITS;   /* 1.6.5 */
        return step_units(w, w->part_cx, W_SY0(w) + w->part_sy, gs_key(w, W_SY0(w) + w->part_sy));   /* 1.9 */
    }
    if (w->part_sy == w->win_n) return 600;        /* the light's start */
    return light_next_units(w);
}

/* one part (a section, the start of the light, or up to units of its steps); returns the units it took */
/* 1.6.5: a deep section made, then its light in steps */
static int deep_start(World *w, Column *c, int sy)
{
    int u, lamp = deep_gen(w, c, sy);
    u = SECTION_UNITS(c->sec[sy]->s.nonair);
    w->deep_on = 1; w->deep_cx = c->cx; w->deep_cz = c->cz; w->deep_sy = (int8_t)sy;
    return u + light_begin(w, c, lamp);
}

static int part_run(World *w, int units)
{
    Column *c;
    int start = 0;
    if (w->deep_on) {                                 /* 1.6.5 */
        units -= light_step(w, units);
        if (!light_busy(w)) deep_lit(w, slot_for(w, w->deep_cx, w->deep_cz), w->deep_sy);
        return units;
    }
    if (!w->part_on) {
        int32_t cx = 0, cz = 0;
        int sy;
        Column *d = deep_next(w, 1, &sy);
        if (d) return deep_start(w, d, sy);
        if (!next_missing(w, &cx, &cz)) return (d = deep_next(w, 0, &sy)) != NULL ? deep_start(w, d, sy) : 0;
        col_start(w, slot_for(w, cx, cz), cx, cz);
        if (!col_room(w)) return 0;
        w->part_on = 1;
        w->part_cx = cx;
        w->part_cz = cz;
        w->part_sy = 0;
        start = TINT_UNITS(w);
    }
    c = slot_for(w, w->part_cx, w->part_cz);
    if (w->part_sy < w->win_n) {
        int sy = W_SY0(w) + w->part_sy, k = gs_key(w, sy), u = step_units(w, c->cx, sy, k);
        if (col_section_step(w, c, sy)) return u + start;   /* 1.9: more steps of it to come */
        w->part_sy++;
        if (!k) {                                     /* read from the card, or plain stone deep down: done in one */
            u = SECTION_UNITS(c->sec[sy]->s.nonair);
            if (c->deep >> (sy - W_SY0(w)) & 1) u = DEEP_WAIT_UNITS;   /* 1.6.5: plain stone, nothing made */
        }
        return u + start;
    }
    if (w->part_sy == w->win_n) { w->part_sy++; return light_begin(w, c, (int)(c->lamps | LIGHT_FRESH)); }
    units -= light_step(w, units);
    if (!light_busy(w)) { col_lit(w, c); w->part_on = 0; }
    return units;
}

int world_stream_part(World *w)
{
    drop_far_part(w);
    part_run(w, LIGHT_PART_UNITS);
    return world_missing(w);
}

/* 0.9.4: parts until units are spent; a part that would not fit waits for the next call, unless it is the first */
int world_stream_units(World *w, int units)
{
    int first = 1;
    while (units > 0) {
        int need = world_part_units(w);
        if (!need || (!first && need > units)) break;
        units -= part_run(w, units);
        first = 0;
    }
    return world_missing(w);
}

bid_t world_get(const World *w, int32_t x, int32_t y, int32_t z)
{
    Column *c;
    if (y < W_Y0(w)) return B_BEDROCK;  /* 1.6.2: the world's own floor and top */
    if (y >= W_Y1(w)) return B_AIR;
    c = col_at(w, floor_shift(x, 4), floor_shift(z, 4));
    if (!c) return B_BEDROCK;           /* unloaded counts as solid */
    return sec_get(&c->sec[y >> 4]->s, CIDX(x & 15, y & 15, z & 15));
}

uint8_t world_light(const World *w, int32_t x, int32_t y, int32_t z)
{
    Column *c;
    if (y >= W_Y1(w)) return 0xF0;
    if (y < W_Y0(w)) return 0;
    c = col_at(w, floor_shift(x, 4), floor_shift(z, 4));
    if (!c) return 0xF0;
    return sec_light_get(&c->sec[y >> 4]->s, CIDX(x & 15, y & 15, z & 15));
}

/* 0.9.4: the sections of the 27 cells around: each column looked up once (not once per cell), and only the
 * columns the 3 x 3 actually reaches; the same sections are marked */
static void dirty_around(World *w, Column *home, int32_t x, int32_t y, int32_t z)
{
    int dx, dz, lx = x & 15, lz = z & 15;
    int y0 = (y > W_Y0(w) ? y - 1 : W_Y0(w)) >> 4, y1 = (y + 1 < W_Y1(w) ? y + 1 : W_Y1(w) - 1) >> 4;
    for (dz = lz == 0 ? -1 : 0; dz <= (lz == 15 ? 1 : 0); dz++)
        for (dx = lx == 0 ? -1 : 0; dx <= (lx == 15 ? 1 : 0); dx++) {
            Column *c = dx || dz ? world_column(w, floor_shift(x + dx, 4), floor_shift(z + dz, 4)) : home;
            if (c) { c->sec[y0]->dirty = 1; c->sec[y1]->dirty = 1; }
        }
}

/* 0.9.4: a change in the dark: no light in the cell or beside it, and the new block gives none. Relighting would
 * take nothing away and spread nothing (every neighbour it looks from has level 0), so it is skipped: the same light.
 * Deep cells of a blast or a mine are this case */
static int light_unchanged(const World *w, const Column *c, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int lx = x & 15, lz = z & 15, i = CIDX(lx, y & 15, lz);
    const Section *s = &c->sec[y >> 4]->s;
    if (sec_light_get(s, i) || BLOCKS[id].emit || y == W_Y1(w) - 1) return 0;
    if (y > W_Y0(w) && sec_light_get(&c->sec[(y - 1) >> 4]->s, CIDX(lx, (y - 1) & 15, lz))) return 0;
    if (y + 1 < W_Y1(w) && sec_light_get(&c->sec[(y + 1) >> 4]->s, CIDX(lx, (y + 1) & 15, lz))) return 0;
    if (lx > 0 ? sec_light_get(s, i - 1) : world_light(w, x - 1, y, z)) return 0;
    if (lx < 15 ? sec_light_get(s, i + 1) : world_light(w, x + 1, y, z)) return 0;
    if (lz > 0 ? sec_light_get(s, i - 16) : world_light(w, x, y, z - 1)) return 0;
    if (lz < 15 ? sec_light_get(s, i + 16) : world_light(w, x, y, z + 1)) return 0;
    return 1;
}

int world_set(World *w, int32_t x, int32_t y, int32_t z, bid_t id)
{
    Column *c;
    SecSlot *s;
    bid_t was;
    int i;
    if (y < W_Y0(w) || y >= W_Y1(w) || id >= STATE_COUNT) return 0;
    c = world_column(w, floor_shift(x, 4), floor_shift(z, 4));
    if (!c) return 0;
    if (c->deep & (1u << ((y >> 4) - W_SY0(w)))) {    /* 1.6.5: a change in deep ground that waited: made first */
        jobs_finish(w);
        if (c->deep & (1u << ((y >> 4) - W_SY0(w)))) deep_now(w, c, y >> 4);
    }
    s = c->sec[y >> 4];
    i = CIDX(x & 15, y & 15, z & 15);
    was = sec_get(&s->s, i);
    if (was == id) return 0;
    if (!sec_set(w, &s->s, i, id)) return 0;   /* 1.6.1: packed (0 only if the pool ran out) */
    c->unsaved |= SEC_BIT(y >> 4);
    c->edits++;
    if (state_base(id) == B_FIRE && state_base(was) == B_FIRE) return 1;   /* 0.9: fire ageing looks and lights the same: no remesh, no relight */
    dirty_around(w, c, x, y, z);
    if (!light_unchanged(w, c, x, y, z, id)) light_block_changed(w, x, y, z);
    return 1;
}

/* 1.9.8: things drawn moving */
int world_leave_out(World *w, int32_t x, int32_t y, int32_t z, int on)
{
    int i;
    for (i = 0; i < w->out_n; i++) if (w->out[i].x == x && w->out[i].y == y && w->out[i].z == z) {
        if (!on) w->out[i] = w->out[--w->out_n];
        return 1;
    }
    if (!on) return 1;
    if (w->out_n >= MESH_OUT) return 0;
    w->out[i].x = x; w->out[i].y = y; w->out[i].z = z;
    w->out_n++;
    return 1;
}

void world_remesh(World *w, int32_t x, int32_t y, int32_t z)
{
    Column *c = world_column(w, floor_shift(x, 4), floor_shift(z, 4));
    if (c && y >= W_Y0(w) && y < W_Y1(w)) dirty_around(w, c, x, y, z);
}

int world_mesh_clean(const World *w, int32_t x, int32_t y, int32_t z)
{
    const Column *c = world_column(w, floor_shift(x, 4), floor_shift(z, 4));
    return c && y >= W_Y0(w) && y < W_Y1(w) && !c->sec[y >> 4]->dirty;
}

/* a column can be meshed once all four neighbours exist */
static int meshable(const World *w, const Column *c)
{
    return world_column(w, c->cx + 1, c->cz) && world_column(w, c->cx - 1, c->cz)
        && world_column(w, c->cx, c->cz + 1) && world_column(w, c->cx, c->cz - 1);
}

int world_mesh_step(World *w, int max_sections)
{
    int left = 0, ring, dx, dz, sy;
    for (ring = 0; ring <= w->radius; ring++)
        for (dz = -ring; dz <= ring; dz++) for (dx = -ring; dx <= ring; dx++) {
            Column *c;
            if (dx != -ring && dx != ring && dz != -ring && dz != ring) continue;
            c = world_column(w, w->ccx + dx, w->ccz + dz);
            if (!c || !meshable(w, c)) continue;
            for (sy = W_SY1(w) - 1; sy >= W_SY0(w); sy--) {
                SecSlot *s = c->sec[sy];
                if (!s->dirty) continue;
                if (!s->s.nonair) { mesh_free(w, s); memset(s->conn, 0x3F, 6); world_topo++; s->dirty = 0; s->rev++; continue; }
                if (max_sections > 0) { mesh_section(w, c, sy); max_sections--; }
                else left++;
            }
        }
    return left;
}

/* 0.7.5: the player's own digging and building first: the 3 x 3 columns around the centre, before any new
 * ground loads or farther sections mesh */
int world_mesh_near(World *w, int max_sections)
{
    int done = 0, dx, dz, sy;
    for (dz = -1; dz <= 1; dz++) for (dx = -1; dx <= 1; dx++) {
        Column *c = world_column(w, w->ccx + dx, w->ccz + dz);
        if (!c || !meshable(w, c)) continue;
        for (sy = W_SY1(w) - 1; sy >= W_SY0(w) && done < max_sections; sy--) {
            SecSlot *s = c->sec[sy];
            if (!s->dirty) continue;
            if (!s->s.nonair) { mesh_free(w, s); memset(s->conn, 0x3F, 6); world_topo++; s->dirty = 0; s->rev++; continue; }
            mesh_section(w, c, sy);
            done++;
        }
    }
    return done;
}

/* 0.7.5: cave culling. A walk outward from the eye's section: into a neighbour only through a face that the
 * section it is in joins to the face it came in by, and never back toward the eye (no step opposite to one
 * already taken). Sections the walk reaches are marked seen; the rest are hidden behind solid ground. */
#define VIS_Q (23 * 23 * SECS_TALL)           /* 1.6.2: a tall world's 24 */
void world_cull(World *w, int32_t ex, int32_t ey, int32_t ez)
{
    static struct { Column *c; int8_t sy; uint8_t from, dirs; } q[VIS_Q];
    static const int8_t D[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
    int head = 0, tail = 0, sy = ey >> 4, reach = 0x3F;
    Column *c = world_column(w, floor_shift(ex, 4), floor_shift(ez, 4));
    /* 1.9: the walk was a sixth of a DSi frame's work, and its answer changes only when the eye's section or open region
     * does, a column comes or goes, or a section's openings change (world_topo): until then, with cull_keep, it stands.
     * A block dug is meshed before the picture (world_mesh_near), so the view it opens shows the same frame */
    if (w->cull_keep && c && ey >= W_Y0(w) && ey < W_Y1(w)) {
        int r = column_reach(c, sy, CIDX(ex & 15, ey & 15, ez & 15));
        if (!w->cull_off && w->cull_c == (const void *)c && w->cull_serial == c->serial && w->cull_topo == world_topo
            && w->cull_sy == sy && w->cull_reach == r) return;
        w->cull_c = c; w->cull_serial = c->serial; w->cull_topo = world_topo; w->cull_sy = (int16_t)sy; w->cull_reach = (uint8_t)r;
    } else w->cull_c = NULL;
    w->vis_frame++;
    w->cull_off = 1;
    if (!c || w->dim * w->dim * w->win_n > VIS_Q) return;
    if (ey < W_Y0(w)) sy = W_SY0(w);
    if (sy >= W_SY1(w)) sy = W_SY1(w) - 1;
    w->cull_off = 0;
    if (ey >= W_Y0(w) && ey < W_Y1(w)) reach = column_reach(c, sy, CIDX(ex & 15, ey & 15, ez & 15));   /* only out the eye's own open region */
    c->sec[sy]->seen = w->vis_frame;
    q[tail].c = c; q[tail].sy = (int8_t)sy; q[tail].from = 6; q[tail].dirs = 0; tail++;
    while (head < tail) {
        Column *k = q[head].c;
        int ksy = q[head].sy, from = q[head].from, dirs = q[head].dirs, d;
        head++;
        for (d = 0; d < 6; d++) {
            int opp = d ^ 1, nsy = ksy + D[d][1];
            Column *n;
            SecSlot *s;
            if (dirs & (1 << opp)) continue;
            if (from == 6 && !(reach & (1 << d))) continue;
            if (from < 6 && !(k->sec[ksy]->conn[from] & (1 << d))) continue;
            if (nsy < W_SY0(w) || nsy >= W_SY1(w)) continue;
            n = D[d][1] ? k : world_column(w, k->cx + D[d][0], k->cz + D[d][2]);
            if (!n) continue;
            s = n->sec[nsy];
            if (s->seen == w->vis_frame) continue;
            s->seen = w->vis_frame;
            if (tail >= VIS_Q) continue;
            q[tail].c = n; q[tail].sy = (int8_t)nsy; q[tail].from = (uint8_t)opp; q[tail].dirs = (uint8_t)(dirs | (1 << d));
            tail++;
        }
    }
}

int world_point_seen(const World *w, int32_t x, int32_t y, int32_t z)
{
    const Column *c;
    if (w->cull_off) return 1;
    if (y < W_Y0(w)) y = W_Y0(w);
    if (y >= W_Y1(w)) y = W_Y1(w) - 1;
    c = world_column(w, floor_shift(x, 4), floor_shift(z, 4));
    return !c || c->sec[y >> 4]->seen == w->vis_frame;
}
