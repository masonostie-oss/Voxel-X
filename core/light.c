/* Sky and block light by breadth-first flood fill over the loaded columns.
 * SPDX-License-Identifier: MIT */
#include "core.h"

enum { CH_BLOCK = 0, CH_SKY = 1 };
static const int DIRS[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };

static uint8_t *cell(World *w, int32_t x, int y, int32_t z, bid_t *block, Column **col)
{
    Column *c = world_column(w, floor_shift(x, 4), floor_shift(z, 4));
    int i = CIDX(x & 15, y & 15, z & 15);
    if (!c) return NULL;
    if (block) *block = c->sec[y >> 4].s.blocks[i];
    if (col) *col = c;
    return &c->sec[y >> 4].s.light[i];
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
    n->x = x; n->z = z; n->y = (uint8_t)y; n->level = (uint8_t)level;
}
static int q_pop(LightQueue *q, LightNode *out)
{
    if (q->head == q->tail) return 0;
    *out = q->n[q->head++ % LIGHT_Q];
    return 1;
}

static void touch(Column *c, int y) { c->sec[y >> 4].dirty = 1; }

/* 0.8.2: the channel as a shift (sky in the high 4 bits), so the inner loops need no branch on it */
#define GET_SH(l, sh) ((*(l) >> (sh)) & 15)
#define SET_SH(l, sh, v) (*(l) = (uint8_t)((*(l) & ~(15 << (sh))) | ((v) << (sh))))

static void spread(World *w, int ch)
{
    LightNode n;
    Column *home = NULL;
    int32_t hcx = 0, hcz = 0;
    int have = 0, sh = ch == CH_SKY ? 4 : 0;
    while (q_pop(w->q_add, &n)) {
        uint8_t *l;
        int level, d, lx = n.x & 15, lz = n.z & 15;
        int32_t cx = floor_shift(n.x, 4), cz = floor_shift(n.z, 4);
        if (!have || cx != hcx || cz != hcz) {     /* 0.8.2: most nodes are in the column the last one was in */
            home = world_column(w, cx, cz);
            hcx = cx; hcz = cz; have = 1;
        }
        if (!home) continue;
        l = &home->sec[n.y >> 4].s.light[CIDX(lx, n.y & 15, lz)];
        level = GET_SH(l, sh);
        for (d = 0; d < 6; d++) {
            int32_t x = n.x + DIRS[d][0], z = n.z + DIRS[d][2];
            int y = n.y + DIRS[d][1], k, nv, ix = lx + DIRS[d][0], iz = lz + DIRS[d][2];
            bid_t b;
            uint8_t *m;
            Column *c;
            if (y < 0 || y >= WORLD_H) continue;
            if (ix >= 0 && ix < 16 && iz >= 0 && iz < 16) {    /* 0.7.4: same column, no search */
                int i = CIDX(ix, y & 15, iz);
                c = home;
                b = c->sec[y >> 4].s.blocks[i];
                m = &c->sec[y >> 4].s.light[i];
            } else {
                m = cell(w, x, y, z, &b, &c);
                if (!m) continue;
            }
            k = cost(b);
            if (k >= 15) continue;
            /* full sunlight falls straight down through air and glass without fading */
            nv = (ch == CH_SKY && d == 3 && level == 15 && (b == B_AIR || b == B_GLASS)) ? 15 : level - k;
            if (nv > GET_SH(m, sh)) {
                SET_SH(m, sh, nv);
                touch(c, y);
                q_push(w, w->q_add, x, y, z, nv);
            }
        }
    }
}

static void unspread(World *w, int ch)
{
    LightNode n;
    while (q_pop(w->q_del, &n)) {
        int d;
        for (d = 0; d < 6; d++) {
            int32_t x = n.x + DIRS[d][0], z = n.z + DIRS[d][2];
            int y = n.y + DIRS[d][1], v;
            uint8_t *m;
            Column *c;
            if (y < 0 || y >= WORLD_H) continue;
            m = cell(w, x, y, z, NULL, &c);
            if (!m) continue;
            v = get(m, ch);
            if (v && (v < n.level || (ch == CH_SKY && d == 3 && n.level == 15 && v == 15))) {
                set(m, ch, 0);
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
    for (y = 0; y < WORLD_H; y++) {
        const uint8_t *fl = &from->sec[y >> 4].s.light[CIDX(fx, y & 15, fz)];
        const uint8_t *tl = &to->sec[y >> 4].s.light[CIDX(tx, y & 15, tz)];
        const bid_t *tb = &to->sec[y >> 4].s.blocks[CIDX(tx, y & 15, tz)];
        for (i = 0; i < 16; i++) {
            int v = GET_SH(&fl[i * step], sh), k;
            if (v <= 1) continue;                 /* every block costs at least 1, so nothing could cross */
            k = cost(tb[i * step]);
            if (k >= 15) continue;
            if (v - k > GET_SH(&tl[i * step], sh))
                q_push(w, w->q_add, from->cx * 16 + (dx ? fx : i), y, from->cz * 16 + (dz ? fz : i), v);
        }
    }
}

void light_column(World *w, Column *c)
{
    static const int nb[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    uint8_t top[16][16];          /* lowest y still in full sunlight */
    int x, y, z, ch, i, hi = WORLD_SECS_Y - 1;

    /* 0.9.1: sections of open air above all the ground get full sunlight whole, and the walk down each x, z starts
     * under them: the same light, without a step per block through the empty sky */
    for (; hi >= 0 && !c->sec[hi].s.nonair; hi--) {
        uint8_t *l = c->sec[hi].s.light;
        for (i = 0; i < SEC_CELLS; i++) l[i] = (uint8_t)((l[i] & 0x0F) | 0xF0);
    }
    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        for (y = hi * 16 + 15; y >= 0; y--) {
            bid_t b = c->sec[y >> 4].s.blocks[CIDX(x, y & 15, z)];
            if (b != B_AIR && b != B_GLASS) break;
            set(&c->sec[y >> 4].s.light[CIDX(x, y & 15, z)], CH_SKY, 15);
        }
        top[z][x] = (uint8_t)(y + 1);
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
                for (y = top[z][x]; y <= hi && y < WORLD_H; y++)
                    q_push(w, w->q_add, c->cx * 16 + x, y, c->cz * 16 + z, 15);
            }
        } else {
            for (i = 0; i < WORLD_SECS_Y; i++) {
                int k;
                if (!c->sec[i].s.nonair) continue;    /* 0.8.2: open air holds no lamps */
                for (k = 0; k < SEC_CELLS; k++) {
                    int e;
                    if (!(BLOCK_FL[c->sec[i].s.blocks[k]] & BFL_EMIT)) continue;   /* 0.9.1: a byte table, not the block list */
                    e = BLOCKS[c->sec[i].s.blocks[k]].emit;
                    set(&c->sec[i].s.light[k], CH_BLOCK, e);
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

void light_block_changed(World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t b;
    uint8_t *l = cell(w, x, y, z, &b, NULL);
    int ch, d;
    if (!l) return;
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
        if (ch == CH_SKY && y == WORLD_H - 1 && !BLOCKS[b].opaque) {
            set(l, ch, 15);
            q_push(w, w->q_add, x, y, z, 15);
        }
        for (d = 0; d < 6; d++) {
            int ny = y + DIRS[d][1];
            if (ny >= 0 && ny < WORLD_H)
                q_push(w, w->q_add, x + DIRS[d][0], ny, z + DIRS[d][2], 0);
        }
        spread(w, ch);
    }
}
