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
/* extra attenuation; 15 means light does not enter */
static int cost(bid_t b)
{
    if (BLOCKS[b].opaque) return 15;
    return (BLOCKS[b].liquid == LIQ_WATER || IS_LEAVES(b) || b == B_ICE) ? 2 : 1;
}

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

static void spread(World *w, int ch)
{
    LightNode n;
    while (q_pop(w->q_add, &n)) {
        Column *home;
        uint8_t *l = cell(w, n.x, n.y, n.z, NULL, &home);
        int level, d, lx = n.x & 15, lz = n.z & 15;
        if (!l) continue;
        level = get(l, ch);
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
            if (nv > get(m, ch)) {
                set(m, ch, nv);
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
    int i, y;
    for (y = 0; y < WORLD_H; y++) for (i = 0; i < 16; i++) {
        int fx = dx ? (dx > 0 ? 15 : 0) : i, fz = dz ? (dz > 0 ? 15 : 0) : i;
        int tx = dx ? (dx > 0 ? 0 : 15) : i, tz = dz ? (dz > 0 ? 0 : 15) : i;
        int k = cost(to->sec[y >> 4].s.blocks[CIDX(tx, y & 15, tz)]), v;
        if (k >= 15) continue;
        v = get(&from->sec[y >> 4].s.light[CIDX(fx, y & 15, fz)], ch);
        if (v - k > get(&to->sec[y >> 4].s.light[CIDX(tx, y & 15, tz)], ch))
            q_push(w, w->q_add, from->cx * 16 + fx, y, from->cz * 16 + fz, v);
    }
}

void light_column(World *w, Column *c)
{
    static const int nb[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    uint8_t top[16][16];          /* lowest y still in full sunlight */
    int x, y, z, ch, i;

    for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        for (y = WORLD_H - 1; y >= 0; y--) {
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
                for (k = 0; k < SEC_CELLS; k++) {
                    int e = BLOCKS[c->sec[i].s.blocks[k]].emit;
                    if (!e) continue;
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
