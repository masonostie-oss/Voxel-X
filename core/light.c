/* Sky and block light by breadth-first flood fill over the loaded columns.
 * SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

enum { CH_BLOCK = 0, CH_SKY = 1 };
static const int DIRS[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };

/* 1.6.1: the cell's light to change (a section of one light value gets its page here) */
static uint8_t *cell(World *w, int32_t x, int y, int32_t z, bid_t *block, Column **col)
{
    Column *c = world_column(w, floor_shift(x, 4), floor_shift(z, 4));
    int i = CIDX(x & 15, y & 15, z & 15);
    if (!c) return NULL;
    if (block) *block = sec_get(&c->sec[y >> 4]->s, i);
    if (col) *col = c;
    return &sec_light_mut(w, &c->sec[y >> 4]->s)[i];
}
/* the same cell's light, only to look at: -1 if its column isn't loaded */
static int cell_light(World *w, int32_t x, int y, int32_t z, Column **col)
{
    Column *c = world_column(w, floor_shift(x, 4), floor_shift(z, 4));
    if (!c) return -1;
    *col = c;
    return sec_light_get(&c->sec[y >> 4]->s, CIDX(x & 15, y & 15, z & 15));
}
static int get(const uint8_t *l, int ch) { return ch == CH_SKY ? *l >> 4 : *l & 15; }
static void set(uint8_t *l, int ch, int v)
{
    *l = (uint8_t)(ch == CH_SKY ? (*l & 0x0F) | (v << 4) : (*l & 0xF0) | v);
}
/* extra attenuation; 15 means light does not enter (0.8.2: from a table, see block_tables) */
#define cost(b) ((int)LIGHT_COST[b])

static void q_clear(LightQueue *q) { q->head = q->tail = 0; }
static void q_push(World *w, LightQueue *q, int32_t x, int y, int32_t z, int level)
{
    LightNode *n;
    if (q->tail - q->head >= LIGHT_Q) { w->lost_light++; return; }
    n = &q->n[q->tail++ % LIGHT_Q];
    n->x = x; n->z = z; n->y = (int16_t)y; n->level = (uint8_t)level;
}
static int q_pop(LightQueue *q, LightNode *out)
{
    if (q->head == q->tail) return 0;
    *out = q->n[q->head++ % LIGHT_Q];
    return 1;
}

static void touch(Column *c, int y) { c->sec[y >> 4]->dirty = 1; }

/* 0.8.2: the channel as a shift (sky in the high 4 bits), so the inner loops need no branch on it */
#define GET_SH(l, sh) ((*(l) >> (sh)) & 15)
#define SET_SH(l, sh, v) (*(l) = (uint8_t)((*(l) & ~(15 << (sh))) | ((v) << (sh))))

static uint32_t spread_pops;   /* 0.9.4: the stepped light counts its work by these */

/* 0.9.4: the same steps in the same order as before, a third quicker: the cell is found by its index in its column,
 * the four columns beside the one it is in are looked up once each (not once per step across), and a cell at light 1
 * or less, which can raise nothing, is passed over */
VX_HOT static void spread(World *w, int ch)
{
    LightNode n;
    Column *home = NULL, *side[4] = { NULL, NULL, NULL, NULL };
    int32_t hcx = 0, hcz = 0;
    int have = 0, sh = ch == CH_SKY ? 4 : 0, got = 0;
#define SP_TRY(d, c_, i_, ny_, nx_, nz_) {                                                                    \
        Column *c = (c_);                                                                                     \
        if (c) {                                                                                              \
            int ii = (i_), yy = (ny_), k;                                                                     \
            SecSlot *s = c->sec[yy >> 4];                                                                    \
            bid_t b = sec_get(&s->s, ii);                                                                     \
            k = cost(b);                                                                                      \
            if (k < 15) {                                                                                     \
                uint8_t lv = sec_light_get(&s->s, ii);                                                        \
                int nv = (ch == CH_SKY && (d) == 3 && level == 15 && (b == B_AIR || b == B_GLASS)) ? 15 : level - k; \
                if (nv > GET_SH(&lv, sh)) {                                                                   \
                    uint8_t *m = &sec_light_mut(w, &s->s)[ii];                                                \
                    SET_SH(m, sh, nv);                                                                        \
                    s->dirty = 1;                                                                             \
                    q_push(w, w->q_add, (nx_), yy, (nz_), nv);                                                \
                }                                                                                             \
            }                                                                                                 \
        } }
#define SIDE(k, dx, dz) ((got & (1 << (k))) ? side[k] : (got |= 1 << (k), side[k] = world_column(w, hcx + (dx), hcz + (dz))))
    while (q_pop(w->q_add, &n)) {
        int level, lx = n.x & 15, lz = n.z & 15, y = n.y, i;
        int32_t cx = floor_shift(n.x, 4), cz = floor_shift(n.z, 4);
        spread_pops++;
        if (!have || cx != hcx || cz != hcz) {     /* 0.8.2: most nodes are in the column the last one was in */
            home = world_column(w, cx, cz);
            hcx = cx; hcz = cz; have = 1; got = 0;
        }
        if (!home) continue;
        i = (y & 15) << 8 | lz << 4 | lx;
        { uint8_t lv = sec_light_get(&home->sec[y >> 4]->s, i); level = GET_SH(&lv, sh); }
        if (level <= 1) continue;                  /* every block costs at least 1: nothing could change */
        if (lx < 15) SP_TRY(0, home, i + 1, y, n.x + 1, n.z) else SP_TRY(0, SIDE(0, 1, 0), i - 15, y, n.x + 1, n.z)
        if (lx > 0) SP_TRY(1, home, i - 1, y, n.x - 1, n.z) else SP_TRY(1, SIDE(1, -1, 0), i + 15, y, n.x - 1, n.z)
        if (y < W_Y1(w) - 1) SP_TRY(2, home, (i + 256) & 4095, y + 1, n.x, n.z)
        if (y > W_Y0(w)) SP_TRY(3, home, (i - 256) & 4095, y - 1, n.x, n.z)
        if (lz < 15) SP_TRY(4, home, i + 16, y, n.x, n.z + 1) else SP_TRY(4, SIDE(2, 0, 1), i - 240, y, n.x, n.z + 1)
        if (lz > 0) SP_TRY(5, home, i - 16, y, n.x, n.z - 1) else SP_TRY(5, SIDE(3, 0, -1), i + 240, y, n.x, n.z - 1)
    }
#undef SIDE
#undef SP_TRY
}

static void unspread(World *w, int ch)
{
    LightNode n;
    while (q_pop(w->q_del, &n)) {
        int d;
        for (d = 0; d < 6; d++) {
            int32_t x = n.x + DIRS[d][0], z = n.z + DIRS[d][2];
            int y = n.y + DIRS[d][1], v, lv;
            uint8_t l8;
            Column *c;
            if (y < W_Y0(w) || y >= W_Y1(w)) continue;
            lv = cell_light(w, x, y, z, &c);
            if (lv < 0) continue;
            l8 = (uint8_t)lv;
            v = get(&l8, ch);
            if (v && (v < n.level || (ch == CH_SKY && d == 3 && n.level == 15 && v == 15))) {
                set(cell(w, x, y, z, NULL, NULL), ch, 0);
                touch(c, y);
                q_push(w, w->q_del, x, y, z, v);
            } else if (v >= n.level && v > 0) {
                q_push(w, w->q_add, x, y, z, v);
            }
        }
    }
}

/* queue the lit side of a column border so light crosses into the other side */
static void seed_border(World *w, int ch, const Column *from, const Column *to, int dx, int dz)
{
    /* 0.8.2: the same cells in the same order, walked by index: the border runs along z (dx set) or x (dz set) */
    int fx = dx > 0 ? 15 : 0, fz = dz > 0 ? 15 : 0, tx = dx < 0 ? 15 : 0, tz = dz < 0 ? 15 : 0;
    int step = dx ? 16 : 1, sh = ch == CH_SKY ? 4 : 0, i, y;
    for (y = W_Y0(w); y < W_Y1(w); y++) {
        const Section *fs = &from->sec[y >> 4]->s, *ts = &to->sec[y >> 4]->s;
        int fi = CIDX(fx, y & 15, fz), ti = CIDX(tx, y & 15, tz);
        for (i = 0; i < 16; i++) {
            uint8_t fl = sec_light_get(fs, fi + i * step), tl;
            int v = GET_SH(&fl, sh), k;
            if (v <= 1) continue;                 /* every block costs at least 1, so nothing could cross */
            k = cost(sec_get(ts, ti + i * step));
            if (k >= 15) continue;
            tl = sec_light_get(ts, ti + i * step);
            if (v - k > GET_SH(&tl, sh))
                q_push(w, w->q_add, from->cx * 16 + (dx ? fx : i), y, from->cz * 16 + (dz ? fz : i), v);
        }
    }
}

/* 1.6.1: a section of open air gets full sunlight whole, its block light kept (fresh: all cleared first); a section of
 * one light value stays one value */
static void sky_whole(World *w, Section *s, int fresh)
{
    int i;
    if (fresh || !s->light) { sec_light_fill(w, s, (uint8_t)(fresh ? 0xF0 : (s->light_one & 0x0F) | 0xF0)); return; }
    for (i = 0; i < SEC_CELLS; i++) s->light[i] = (uint8_t)((s->light[i] & 0x0F) | 0xF0);
}

/* 0.9.4: the one-go pass of 0.9.3, kept so the tests can check the stepped one below against it */
void light_column_once(World *w, Column *c)
{
    static const int nb[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    int16_t top[16][16];          /* lowest y still in full sunlight */
    int x, y, z, ch, i, hi = W_SY1(w) - 1;

    /* 0.9.1: sections of open air above all the ground get full sunlight whole, and the walk down each x, z starts
     * under them: the same light, without a step per block through the empty sky */
    for (; hi >= W_SY0(w) && !c->sec[hi]->s.nonair; hi--) sky_whole(w, &c->sec[hi]->s, 0);
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        for (y = hi * 16 + 15; y >= W_Y0(w); y--) {
            bid_t b = sec_get(&c->sec[y >> 4]->s, CIDX(x, y & 15, z));
            if (b != B_AIR && b != B_GLASS) break;
            set(&sec_light_mut(w, &c->sec[y >> 4]->s)[CIDX(x, y & 15, z)], CH_SKY, 15);
        }
        top[z][x] = (int16_t)(y + 1);
    }

    for (ch = CH_BLOCK; ch <= CH_SKY; ch++) {
        q_clear(w->q_add);
        if (ch == CH_SKY) {
            for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
                int hi = top[z][x];
                if (x > 0 && top[z][x - 1] > hi) hi = top[z][x - 1];
                if (x < 15 && top[z][x + 1] > hi) hi = top[z][x + 1];
                if (z > 0 && top[z - 1][x] > hi) hi = top[z - 1][x];
                if (z < 15 && top[z + 1][x] > hi) hi = top[z + 1][x];
                /* cells beside a taller neighbour, plus the lowest lit cell */
                for (y = top[z][x]; y <= hi && y < W_Y1(w); y++)
                    q_push(w, w->q_add, c->cx * 16 + x, y, c->cz * 16 + z, 15);
            }
        } else {
            for (i = W_SY0(w); i < W_SY1(w); i++) {
                int k;
                if (!c->sec[i]->s.nonair) continue;    /* 0.8.2: open air holds no lamps */
                for (k = 0; k < SEC_CELLS; k++) {
                    int e;
                    bid_t b = sec_get(&c->sec[i]->s, k);
                    if (!(BLOCK_FL[b] & BFL_EMIT)) continue;   /* 0.9.1: a byte table, not the block list */
                    e = BLOCKS[b].emit;
                    set(&sec_light_mut(w, &c->sec[i]->s)[k], CH_BLOCK, e);
                    q_push(w, w->q_add, c->cx * 16 + (k & 15), i * 16 + (k >> 8),
                           c->cz * 16 + ((k >> 4) & 15), e);
                }
            }
        }
        spread(w, ch);
        for (i = 0; i < 4; i++) {
            Column *n = world_column(w, c->cx + nb[i][0], c->cz + nb[i][1]);
            if (!n) continue;
            seed_border(w, ch, n, c, -nb[i][0], -nb[i][1]);
            spread(w, ch);
            seed_border(w, ch, c, n, nb[i][0], nb[i][1]);
            spread(w, ch);
        }
    }
}

/* 0.9.4: lighting a new column in steps. The column first lights itself on its own (sky, then lamps), with a queue
 * of its own cells, so no step looks up another column; then the cells where light can cross its four borders are
 * listed, a border at a time; then, in one go, those cells spread their light across, as the one-go pass did. Light
 * only ever rises to the brightest a source can reach, so this ends with the same values as the one-go pass
 * (test_light094 checks it cell for cell). Until that last step the column is not loaded, so nothing draws or plays
 * on it with its light half made, and nothing but the job touches it. If a block changes beside it meanwhile, the
 * borders are listed again. */
#define LJ_N (SECS_TALL * SEC_CELLS)         /* the column's cells, numbered (y - W_Y0) << 8 | z << 4 | x (1.6.2: up to 24 sections) */
#define LJ_Q 32768                           /* 1.6.2: the queue, a ring; a tall column can hold more cells than it, and then the column
                                              * is walked again for what was left out (light only rises, so the end is the same) */
#define LJ_SEEDS 8192
enum { LJ_IDLE, LJ_PREP, LJ_SKY_SEED, LJ_SKY, LJ_LAMP_SEED, LJ_LAMP, LJ_SCAN_IN, LJ_IMPORT, LJ_IMPORT_SPREAD, LJ_SCAN_OUT, LJ_BORDER };
struct LightJob {
    Column  *c;
    uint8_t  stage, sh, over;               /* over: the border list ran out of room (then the old border pass runs) */
    int      lamps;                         /* 1.6.2: a bit a section from the lowest (24) */
    uint8_t  blk;                           /* the column may have block light (a lamp, or light set before) */
    uint8_t  restarts, whole;               /* begun again after a change beside it; whole: finish in one go */
    int      flags;                         /* light_begin's lamps and LIGHT_FRESH */
    uint32_t head, tail;
    int      scan, nseed;                   /* how far a stage's walk has got; border cells listed */
    uint32_t touch, touch0;                 /* blocks changed beside the column: now, and when the listing began */
    uint16_t top[16][16];                   /* lowest row (y - W_Y0) still in full sunlight */
    uint16_t gend[16];                      /* where each border's list ends: channel, side and way, in the old order */
    int      sy0, nsec, ncells;             /* 1.6.2: the world's lowest section, its sections and cells */
    int      skip;                          /* 1.9: a new column's deep stone at the bottom, left out of the job */
    uint8_t  qfull;                         /* 1.6.2: a cell was left out of a full queue */
    uint32_t inq[LJ_N / 32];                /* cells waiting in q, so none waits twice */
    uint32_t q[LJ_Q];
    uint32_t seed[LJ_SEEDS];                /* a border cell: its index in the column it is in << 4 | its list */
    bid_t    cb[LJ_N];                      /* 1.6.1: the column's blocks, unpacked once (nothing changes them while it lights) */
};
static const int NB[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
#ifndef NUMBERS_LIVE                         /* core/numbers.h */
static
#endif
uint8_t EMIT_LV[STATE_MAX];          /* each block's own light, for the lamps' walk (filled once) */
size_t light_job_size(void) { return sizeof(LightJob); }
int light_busy(const World *w) { return w->lj && w->lj->stage != LJ_IDLE; }
void light_cancel(World *w) { if (w->lj) w->lj->stage = LJ_IDLE; }

static inline void lj_push(LightJob *j, int i)
{
    uint32_t m = 1u << (i & 31), *b = &j->inq[i >> 5];
    if (*b & m) return;
    if (j->tail - j->head >= LJ_Q) { j->qfull = 1; return; }
    *b |= m;
    j->q[j->tail++ & (LJ_Q - 1)] = (uint32_t)i;
}
#define LJ_L(j, c, i) (sec_light_get(&(c)->sec[(int)((i) >> 12) + (j)->sy0]->s, (i) & 4095))   /* 1.6.1: to look at */
#define LJ_LW(w, j, c, i) (&sec_light_mut((w), &(c)->sec[(int)((i) >> 12) + (j)->sy0]->s)[(i) & 4095])   /* to change */
#define LJ_B(j, i) ((j)->cb[i])                /* the job's own column */

static int lj_gives(const LightJob *j, int i, int v, int sh, int lamps);
#define LJ_EMPTY(j) ((j)->head == (j)->tail && !(j)->qfull)   /* 1.6.2: nothing waits, in the queue or left out of it */

/* the column's own flood fill on one channel, up to units cells; the same rule as spread() */
/* 1.9: a section whose light is one value is read through a page of that value, shared and never written: it gets a
 * page of its own (sec_light_mut) only when the spread raises a cell in it. Giving every section of a new column a
 * page, and taking most back after, was a quarter of its light's work on the DSi (writing to memory is slow there) */
#define LJ_VPAGES 8
static uint8_t lj_vpage[LJ_VPAGES][SEC_CELLS];
static int16_t lj_vval[LJ_VPAGES] = { -1, -1, -1, -1, -1, -1, -1, -1 };
static const uint8_t *lj_read_page(World *w, Section *q)
{
    int k;
    if (q->light) return q->light;
    for (k = 0; k < LJ_VPAGES && lj_vval[k] != q->light_one; k++) { }
    if (k < LJ_VPAGES) return lj_vpage[k];
    for (k = 0; k < LJ_VPAGES && lj_vval[k] >= 0; k++) { }
    if (k == LJ_VPAGES) return sec_light_mut(w, q);   /* more values than shared pages: a page of its own */
    memset(lj_vpage[k], q->light_one, SEC_CELLS);
    lj_vval[k] = q->light_one;
    return lj_vpage[k];
}
#define LJ_SHARED(p) ((const uint8_t *)(p) >= lj_vpage[0] && (const uint8_t *)(p) < lj_vpage[LJ_VPAGES - 1] + SEC_CELLS)

VX_HOT static int lj_spread(World *w, LightJob *j, int units)
{
    Column *c = j->c;
    uint8_t *L[SECS_TALL];
    const bid_t *B = j->cb;
    int sh = j->sh, sky = sh == 4, s, most = units - units / 5, done = 0;   /* a cell is about 1.25 units */
    for (s = 0; s < j->nsec; s++) L[s] = (uint8_t *)(uintptr_t)lj_read_page(w, &c->sec[s + j->sy0]->s);   /* 1.6.1; 1.9: shared until written */
#define LJ_TRY(ok, at, down) if (ok) {                                                                   \
        int n_ = (at), k_;                                                                                \
        bid_t b_ = B[n_];                                                                                 \
        k_ = LIGHT_COST[b_];                                                                              \
        if (k_ < 15) {                                                                                    \
            uint8_t *m_ = &L[n_ >> 12][n_ & 4095];                                                        \
            int v_ = ((down) && sky && level == 15 && (b_ == B_AIR || b_ == B_GLASS)) ? 15 : level - k_;  \
            if (v_ > ((*m_ >> sh) & 15)) {                                                                \
                if (LJ_SHARED(m_)) { L[n_ >> 12] = sec_light_mut(w, &c->sec[(n_ >> 12) + j->sy0]->s); m_ = &L[n_ >> 12][n_ & 4095]; } \
                *m_ = (uint8_t)((*m_ & ~(15 << sh)) | (v_ << sh)); lj_push(j, n_); }                     \
        } }
    for (;;) {
        while (j->head != j->tail && done < most) {
            int i = (int)j->q[j->head++ & (LJ_Q - 1)], level;
            j->inq[i >> 5] &= ~(1u << (i & 31));
            done++;
            level = (L[i >> 12][i & 4095] >> sh) & 15;
            if (level <= 1) continue;              /* every block costs at least 1 */
            LJ_TRY((i & 15) != 15, i + 1, 0)
            LJ_TRY(i & 15, i - 1, 0)
            LJ_TRY(i < j->ncells - 256, i + 256, 0)
            LJ_TRY(i >= 256, i - 256, 1)
            LJ_TRY((i & 0xF0) != 0xF0, i + 16, 0)
            LJ_TRY(i & 0xF0, i - 16, 0)
        }
        if (j->head != j->tail || !j->qfull || done >= most) break;
        {                                          /* 1.6.2: the queue was full: walk the column for what was left out */
            int i;
            j->qfull = 0;
            for (i = 0; i < j->ncells; i++) {
                int level = (L[i >> 12][i & 4095] >> sh) & 15;
                if (level > 1 && lj_gives(j, i, level, sh, 0)) lj_push(j, i);
            }
            done += j->ncells / 8;
        }
    }
#undef LJ_TRY
    return units - done - done / 4;
}

/* would cell i, at level v on this channel, raise a neighbour in its column now? If not, it never will (light only
 * rises), so it need not wait in the queue. lamps: on the lamp walk a lamp beside it already counts at its own light */
static int lj_gives(const LightJob *j, int i, int v, int sh, int lamps)
{
    int d;
    for (d = 0; d < 6; d++) {
        int n, k, have;
        bid_t b;
        switch (d) {
        case 0: if ((i & 15) == 15) continue; n = i + 1; break;
        case 1: if (!(i & 15)) continue; n = i - 1; break;
        case 2: if ((i & 0xF0) == 0xF0) continue; n = i + 16; break;
        case 3: if (!(i & 0xF0)) continue; n = i - 16; break;
        case 4: if (i >= j->ncells - 256) continue; n = i + 256; break;
        default: if (i < 256) continue; n = i - 256; break;
        }
        b = LJ_B(j, n);
        k = LIGHT_COST[b];
        if (k >= 15) continue;
        have = lamps && (BLOCK_FL[b] & BFL_EMIT) ? EMIT_LV[b] : (LJ_L(j, j->c, n) >> sh) & 15;
        if (v - k > have) return 1;
    }
    return 0;
}

static int lj_setup(World *w, Column *c, int lamps, int unpack);
static int lj_begin(World *w, Column *c, int lamps) { return lj_setup(w, c, lamps, 1); }
static int lj_setup(World *w, Column *c, int lamps, int unpack)
{
    LightJob *j = w->lj;
    int x, y, z, i, hi, walked = 0;
    if (!EMIT_LV[B_LAVA]) for (i = 0; i < STATE_MAX; i++) EMIT_LV[i] = BLOCKS[i].emit;
    j->c = c;
    j->flags = lamps;
    if (unpack) j->skip = 0;                     /* 1.9: kept from light_begin when its steps unpacked the sections */
    j->lamps = (lamps & LIGHT_ALL) >> j->skip;
    j->blk = !(lamps & LIGHT_FRESH);
    j->head = j->tail = 0;
    j->qfull = 0;
    j->sy0 = W_SY0(w) + j->skip; j->nsec = w->win_n - j->skip; j->ncells = j->nsec * SEC_CELLS;   /* 1.6.2: sections counted from the lowest */
    hi = j->nsec - 1;
    memset(j->inq, 0, (size_t)(j->ncells / 32) * sizeof(uint32_t));
    /* sections of open air above all the ground get full sunlight whole, and the walk down each x, z starts under them */
    if (unpack) for (i = 0; i < j->nsec; i++) sec_unpack(&c->sec[i + j->sy0]->s, &j->cb[i * SEC_CELLS]);   /* 1.6.1; 1.9: or done in LJ_PREP's steps */
    for (; hi >= 0 && !c->sec[hi + j->sy0]->s.nonair; hi--) sky_whole(w, &c->sec[hi + j->sy0]->s, lamps & LIGHT_FRESH);
    if (lamps & LIGHT_FRESH) for (i = 0; i <= hi; i++) sec_light_fill(w, &c->sec[i + j->sy0]->s, 0);
    {   /* 1.9: each section's light page looked up once, not once a cell (mountains have long walks down) */
        uint8_t *L[SECS_TALL];
        for (i = 0; i <= hi; i++) L[i] = NULL;
        for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
            for (y = hi * 16 + 15; y >= 0; y--) {
                int k = y << 8 | z << 4 | x;
                bid_t b = LJ_B(j, k);
                uint8_t *l;
                if (b != B_AIR && b != B_GLASS) break;
                walked++;
                if (!L[y >> 4]) L[y >> 4] = sec_light_mut(w, &c->sec[(y >> 4) + j->sy0]->s);
                l = &L[y >> 4][k & 4095];
                *l = (uint8_t)(*l | 0xF0);
            }
            j->top[z][x] = (uint16_t)(y + 1);
        }
    }
    j->stage = LJ_SKY_SEED;
    j->sh = 4;
    j->scan = 0;
    return 250 + walked / 8;                     /* work units */
}

/* 1.9: a new column's 24 sections are unpacked for the job one a step (LJ_PREP), not all in the first piece: that piece
 * was 20 to 25 ms on the DSi. Nothing else touches the column until its light is done */
int light_begin(World *w, Column *c, int lamps)
{
    LightJob *j = w->lj;
    j->restarts = j->whole = 0;
    if (c->loaded) return lj_begin(w, c, lamps);  /* deep ground in a column in play: at once, as before (it changes meanwhile) */
    j->c = c;
    j->flags = lamps;
    /* 1.9: deep stone waiting at the bottom of a new column (plain stone, dark, closed) takes no light and gives none:
     * the job starts above it. When it is made, its own job lights it with the column in play (lj_begin, the whole) */
    for (j->skip = 0; j->skip < w->win_n - 1 && (c->deep >> j->skip & 1); j->skip++) { }
    j->sy0 = W_SY0(w) + j->skip; j->nsec = w->win_n - j->skip; j->ncells = j->nsec * SEC_CELLS;
    j->scan = 0;
    j->stage = LJ_PREP;
    return 100;
}

/* the cells that can light anything: the lowest sunlit cell over a block that lets some light in, and sunlit cells
 * beside a lower sunlit neighbour whose block at that height lets some in (the old pass queued every cell beside a
 * taller neighbour and the lowest lit cell; the ones left out could raise nothing) */
static int lj_sky_seed(LightJob *j, int units)
{
    while (j->scan < 256 && units > 0) {
        int x = j->scan & 15, z = j->scan >> 4, t = j->top[z][x], y, hi = t;
        j->scan++;
        units--;
        if (x > 0 && j->top[z][x - 1] > hi) hi = j->top[z][x - 1];
        if (x < 15 && j->top[z][x + 1] > hi) hi = j->top[z][x + 1];
        if (z > 0 && j->top[z - 1][x] > hi) hi = j->top[z - 1][x];
        if (z < 15 && j->top[z + 1][x] > hi) hi = j->top[z + 1][x];
        for (y = t; y <= hi && y < j->nsec * 16; y++) {
            int i = y << 8 | z << 4 | x;
            units -= 2;
            if (lj_gives(j, i, 15, 4, 0)) lj_push(j, i);
        }
    }
    return units;
}

/* lamps: every light-giving block gets its own light (as the old pass did, before any spreading), and the ones that
 * can raise a neighbour wait in the queue. Lava beside lava raises nothing, so most of a lava sea never waits */
static int lj_lamps(World *w, LightJob *j, int units)
{
    Column *c = j->c;
    while (j->scan < j->nsec && units > 0) {
        int s = j->scan++, k;
        const bid_t *b = &j->cb[s * SEC_CELLS];
        uint8_t *l;
        if (!(j->lamps & (1 << s)) || !c->sec[s + j->sy0]->s.nonair) continue;
        l = sec_light_mut(w, &c->sec[s + j->sy0]->s);
        units -= 300;
        for (k = 0; k < SEC_CELLS; k++) {
            int e;
            if (!(BLOCK_FL[b[k]] & BFL_EMIT)) continue;
            e = EMIT_LV[b[k]];
            l[k] = (uint8_t)((l[k] & 0xF0) | e);
            j->blk = 1;
            units -= 3;
            if (e > 1 && lj_gives(j, s << 12 | k, e, 0, 1)) lj_push(j, s << 12 | k);
        }
    }
    return units;
}

/* list one border's cells whose light can cross (seed_border's test, without queueing): list g is channel g >> 3,
 * side (g >> 1) & 3, from the neighbour into the column when g is even, out of it when odd. Two kinds of cell are
 * passed over, as they can never take light in or give any: the column's own cells in full sunlight (sunlight can
 * only come in below them), and, when a new column found no lamps, its block light, which is all dark */
VX_HOT static void lj_scan(World *w, LightJob *j, int g)
{
    int ch = g >> 3, side = (g >> 1) & 3, out = g & 1, sh = ch == CH_SKY ? 4 : 0, i, y;
    Column *c = j->c, *n = world_column(w, c->cx + NB[side][0], c->cz + NB[side][1]);
    const Column *from = out ? c : n, *to = out ? n : c;
    int dx = out ? NB[side][0] : -NB[side][0], dz = out ? NB[side][1] : -NB[side][1];
    int fx = dx > 0 ? 15 : 0, fz = dz > 0 ? 15 : 0, tx = dx < 0 ? 15 : 0, tz = dz < 0 ? 15 : 0;
    if (n && !(ch == CH_BLOCK && out && !j->blk)) for (i = 0; i < 16; i++) {
        int f = (dz ? fz : i) << 4 | (dx ? fx : i), o = (dz ? tz : i) << 4 | (dx ? tx : i);
        int y1 = j->nsec * 16;
        if (ch == CH_SKY && !out) y1 = j->top[o >> 4][o & 15];
        for (y = 0; y < y1; y++) {                 /* 1.6.2: rows from the world's lowest */
            int sy = (y >> 4) + j->sy0;
            const Section *fs = &from->sec[sy]->s, *ts = &to->sec[sy]->s;
            if (!fs->light && (((fs->light_one >> sh) & 15) <= 1
                               || (!ts->light && ((fs->light_one >> sh) & 15) - 1 <= ((ts->light_one >> sh) & 15)))) {
                y |= 15;                               /* 1.9: a section all one light on this channel that can raise */
                continue;                              /* nothing across (deep rock, open sky): its 16 rows are passed over */
            }
            const uint8_t fl = sec_light_get(fs, (y & 15) << 8 | f), tl = sec_light_get(ts, (y & 15) << 8 | o);
            int v = (fl >> sh) & 15, have = (tl >> sh) & 15, k;
            if (v <= 1 || v <= have) continue;     /* every block costs at least 1 */
            k = LIGHT_COST[to == c ? j->cb[y << 8 | o] : sec_get(&to->sec[sy]->s, (y & 15) << 8 | o)];
            if (k >= 15 || v - k <= have) continue;
            if (j->nseed >= LJ_SEEDS) { j->over = 1; continue; }
            j->seed[j->nseed++] = (uint32_t)(y << 8 | f) << 4 | (uint32_t)g;
        }
    }
    j->gend[g] = (uint16_t)j->nseed;
}

/* the listed light coming in over the borders on the channel j->sh, into the column's own queue */
static int lj_import(World *w, LightJob *j, int units)
{
    Column *c = j->c;
    int ch = j->sh ? CH_SKY : CH_BLOCK, end = j->gend[ch * 8 + 6], sh = j->sh;
    while (j->scan < end && units > 0) {
        uint32_t s = j->seed[j->scan++];
        int side = (s >> 1) & 3, f = (int)(s >> 4), y = f >> 8, x = f & 15, z = (f >> 4) & 15, i, v, k;
        const Column *n = world_column(w, c->cx + NB[side][0], c->cz + NB[side][1]);
        uint8_t *m;
        units -= 2;
        if (NB[side][0]) x = 15 - x;               /* the cell across the border, in this column */
        else z = 15 - z;
        i = y << 8 | z << 4 | x;
        v = (LJ_L(j, n, f) >> sh) & 15;
        k = LIGHT_COST[LJ_B(j, i)];
        m = LJ_LW(w, j, c, i);
        if (k < 15 && v - k > ((*m >> sh) & 15)) { *m = (uint8_t)((*m & ~(15 << sh)) | ((v - k) << sh)); lj_push(j, i); }
    }
    return units;
}

static void border_pass(World *w, Column *c);

/* the units the job's next step needs at least: the last step goes in one go */
int light_next_units(const World *w)
{
    const LightJob *j = w->lj;
    if (j->stage == LJ_IDLE) return 0;
    if (j->stage == LJ_PREP) return j->scan + 1 >= j->nsec ? 2500 : 1000;   /* 1.9: a section, and the last one starts the light */
    if (j->stage != LJ_BORDER || j->touch != j->touch0) return 100;
    return j->over ? LIGHT_BORDER_UNITS : 150 + j->nseed * 12;
}

int light_step(World *w, int units)
{
    LightJob *j = w->lj;
    int start = units, extra = 0;
    while (j->stage != LJ_IDLE && units > 0) {
        if (j->stage >= LJ_SCAN_IN && j->touch != j->touch0 && (j->flags & LIGHT_FRESH)) {
            /* a block changed beside the column after light began to come in over its borders: what came in may be gone,
             * so it begins again; the second time it finishes in one go, so changes nearby cannot hold it back */
            Column *c = j->c;
            int whole = ++j->restarts >= 2, r = j->restarts;
            units -= lj_begin(w, c, j->flags);
            j->restarts = (uint8_t)r;
            j->whole = (uint8_t)whole;
            if (whole && units < 1 << 24) { extra += (1 << 24) - units; units = 1 << 24; }
            continue;
        }
        switch (j->stage) {
        case LJ_PREP: {                          /* 1.9: a section unpacked, and when all are, the light begins */
            const Section *q = &j->c->sec[j->scan + j->sy0]->s;
            sec_unpack(q, &j->cb[j->scan * SEC_CELLS]);
            units -= q->bpb ? 1000 : 300;
            if (++j->scan >= j->nsec) units -= lj_setup(w, j->c, j->flags, 0);
            break;
        }
        case LJ_SKY_SEED:
            units = lj_sky_seed(j, units);
            if (j->scan >= 256) j->stage = LJ_SKY;
            break;
        case LJ_SKY:
            units = lj_spread(w, j, units);
            if (LJ_EMPTY(j)) { j->stage = LJ_LAMP_SEED; j->sh = 0; j->scan = 0; }
            break;
        case LJ_LAMP_SEED:
            units = lj_lamps(w, j, units);
            if (j->scan >= j->nsec) j->stage = LJ_LAMP;
            break;
        case LJ_LAMP:
            units = lj_spread(w, j, units);
            if (LJ_EMPTY(j)) { j->stage = LJ_SCAN_IN; j->scan = 0; j->nseed = 0; j->over = 0; j->touch0 = j->touch; }
            break;
        case LJ_SCAN_IN:                            /* the light that can come in, both channels */
            lj_scan(w, j, j->scan);
            j->gend[j->scan + 1] = (uint16_t)j->nseed;
            j->scan += 2;
            units -= 100;
            if (j->scan >= 16) { j->stage = j->over ? LJ_BORDER : LJ_IMPORT; j->scan = 0; j->sh = 0; }
            break;
        case LJ_IMPORT:
            units = lj_import(w, j, units);
            if (j->scan >= j->gend[(j->sh ? 8 : 0) + 6]) j->stage = LJ_IMPORT_SPREAD;
            break;
        case LJ_IMPORT_SPREAD:
            units = lj_spread(w, j, units);
            if (!LJ_EMPTY(j)) break;
            if (!j->sh) { j->sh = 4; j->stage = LJ_IMPORT; }
            else { j->stage = LJ_SCAN_OUT; j->scan = 1; j->nseed = 0; }
            break;
        case LJ_SCAN_OUT:                           /* the light that can go out, now the column has what came in */
            lj_scan(w, j, j->scan);
            j->scan += 2;
            units -= 100;
            if (j->scan >= 16) j->stage = LJ_BORDER;
            break;
        default: {                                  /* out over the borders, in one go: other columns change here */
            int g, k = 0;
            if (units < start && units < light_next_units(w) && !j->whole) return units;   /* not enough left this time */
            j->c->loaded = 1; world_topo++;
            spread_pops = 0;
            if (j->over) border_pass(w, j->c);
            else for (g = 1; g < 16; g += 2) {
                int ch = g >> 3;
                if (g == 1 || g == 9) q_clear(w->q_add);
                for (; k < j->gend[g]; k++) {
                    uint32_t s = j->seed[k] >> 4;
                    q_push(w, w->q_add, j->c->cx * 16 + (int32_t)(s & 15), (int)(s >> 8) + j->sy0 * 16, j->c->cz * 16 + (int32_t)((s >> 4) & 15),
                           (LJ_L(j, j->c, s) >> (ch == CH_SKY ? 4 : 0)) & 15);
                }
                spread(w, ch);
            }
            units -= 150 + (int)(spread_pops + spread_pops / 2);
            j->stage = LJ_IDLE;
            break;
        }
        }
    }
    return units - extra;
}

/* light crosses the four borders both ways, on each channel, exactly as the one-go pass did */
static void border_pass(World *w, Column *c)
{
    int ch, i;
    for (ch = CH_BLOCK; ch <= CH_SKY; ch++) {
        q_clear(w->q_add);
        for (i = 0; i < 4; i++) {
            Column *n = world_column(w, c->cx + NB[i][0], c->cz + NB[i][1]);
            if (!n) continue;
            seed_border(w, ch, n, c, -NB[i][0], -NB[i][1]);
            spread(w, ch);
            seed_border(w, ch, c, n, NB[i][0], NB[i][1]);
            spread(w, ch);
        }
    }
}

void light_column(World *w, Column *c)
{
    light_begin(w, c, LIGHT_ALL);
    while (light_busy(w)) light_step(w, 1 << 20);
}

void light_block_changed(World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t b;
    uint8_t *l = cell(w, x, y, z, &b, NULL);
    int ch, d;
    if (!l) return;
    if (w->lj && w->lj->stage != LJ_IDLE) {     /* 0.9.4: beside the column being lit: its borders are listed again */
        int32_t dx = floor_shift(x, 4) - w->lj->c->cx, dz = floor_shift(z, 4) - w->lj->c->cz;
        if (dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1) w->lj->touch++;
    }
    for (ch = CH_BLOCK; ch <= CH_SKY; ch++) {
        int old = get(l, ch);
        q_clear(w->q_add);
        q_clear(w->q_del);
        set(l, ch, 0);
        if (old) q_push(w, w->q_del, x, y, z, old);
        unspread(w, ch);
        if (ch == CH_BLOCK && BLOCKS[b].emit) {
            set(l, ch, BLOCKS[b].emit);
            q_push(w, w->q_add, x, y, z, BLOCKS[b].emit);
        }
        if (ch == CH_SKY && y == W_Y1(w) - 1 && !BLOCKS[b].opaque) {
            set(l, ch, 15);
            q_push(w, w->q_add, x, y, z, 15);
        }
        for (d = 0; d < 6; d++) {
            int ny = y + DIRS[d][1];
            if (ny >= W_Y0(w) && ny < W_Y1(w))
                q_push(w, w->q_add, x + DIRS[d][0], ny, z + DIRS[d][2], 0);
        }
        spread(w, ch);
    }
}
