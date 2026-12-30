/* Voxel X 1.5: the new woods' trees, one place for their shapes. The terrain and saplings both draw them through
 * tree_shape, which calls put for each block; the older kinds keep their own code in gen6.c and sim.c, so terrains 1
 * to 7 and old replays stay the same to the bit. SPDX-License-Identifier: MIT */
#include "core.h"

static int r_at(uint32_t r, int shift, int n) { return (int)((r >> shift) % (uint32_t)n); }

/* a layer of leaves round (x, z) or, for a 2 by 2 trunk, round its middle; d2 is the radius doubled, squared */
static void leaf_layer(TreePut put, void *ctx, int x, int y, int z, int big, int d2, bid_t leaves, uint32_t r)
{
    int a, b, reach = 6;
    for (b = -reach; b <= reach + big; b++) for (a = -reach; a <= reach + big; a++) {
        int ax = 2 * a - big, bz = 2 * b - big, d = ax * ax + bz * bz;
        uint32_t h = (r ^ (uint32_t)(a * 73 + b * 151 + y * 31)) * 2654435761u;
        if (d > d2 || (d > d2 - 12 && (h >> 28) < 5)) continue;   /* a ragged rim */
        put(ctx, x + a, y, z + b, leaves, TP_LEAF);
    }
}

static void log_at(TreePut put, void *ctx, int x, int y, int z, bid_t log, int how) { put(ctx, x, y, z, log, how); }

int tree_height(int kind, uint32_t r)
{
    switch (kind) {
    case TS_JUNGLE: return 5 + r_at(r, 0, 6) + 3;
    case TS_JUNGLE_BIG: return 17 + r_at(r, 0, 10) + 3;
    case TS_ACACIA: return 5 + r_at(r, 0, 3) + 3;
    case TS_DARK_OAK: return 5 + r_at(r, 0, 2) + 3;
    case TS_GIANT_SPRUCE: case TS_GIANT_PINE: case TS_TALL_SPRUCE: case TS_TALL_PINE: return 14 + r_at(r, 0, 11) + 3;   /* 1.7.5 */
    case TS_FALLEN_OAK: case TS_FALLEN_BIRCH: case TS_FALLEN_SPRUCE: case TS_FALLEN_JUNGLE: return 2;
    case TS_ICE_SPIKE: return r_at(r, 20, 12) == 0 ? 24 + r_at(r, 0, 7) : 6 + r_at(r, 0, 8);   /* now and then a huge one, 30 at most */
    case TS_BOULDER: return 3;
    default: return 6 + r_at(r, 0, 3) + 3;
    }
}

int tree_reach(int kind)
{
    if (kind >= TS_FALLEN_OAK && kind <= TS_FALLEN_JUNGLE) return 7;   /* 1.7.5 */
    return kind == TS_JUNGLE_BIG ? 7 : kind == TS_DARK_OAK_BIG || kind == TS_GIANT_SPRUCE || kind == TS_TALL_SPRUCE ? 5 : kind == TS_ACACIA ? 6 : 3;
}

void tree_shape(int kind, uint32_t r, int x, int h, int z, TreePut put, void *ctx)
{
    static const int8_t DX[4] = { 1, -1, 0, 0 }, DZ[4] = { 0, 0, 1, -1 };
    int dy, i, j, T;
    switch (kind) {
    case TS_JUNGLE: {                                   /* 5 to 10 logs and a round top */
        bid_t log = B_JUNGLE_LOG, lv = B_JUNGLE_LEAVES;
        T = 5 + r_at(r, 0, 6);
        leaf_layer(put, ctx, x, h + T - 1, z, 0, 20, lv, r);
        leaf_layer(put, ctx, x, h + T, z, 0, 20, lv, r >> 3);
        leaf_layer(put, ctx, x, h + T + 1, z, 0, 9, lv, r >> 6);
        leaf_layer(put, ctx, x, h + T + 2, z, 0, 4, lv, r >> 9);
        for (dy = 1; dy <= T; dy++) log_at(put, ctx, x, h + dy, z, log, TP_LOG);
        if (r_at(r, 14, 3) == 0) {                      /* cocoa on the trunk now and then */
            static const char *const POD[4] = { "facing=east,age=2", "facing=west,age=1", "facing=south,age=2", "facing=north,age=0" };
            static const int8_t PX[4] = { 1, -1, 0, 0 }, PZ[4] = { 0, 0, 1, -1 };
            int d = r_at(r, 16, 4);
            put(ctx, x + PX[d], h + T - 2, z + PZ[d], (bid_t)state_with(B_COCOA, POD[d]), TP_LEAF);
        }
    } break;
    case TS_JUNGLE_BIG: {                               /* 17 to 26 tall on a 2 by 2 trunk, with side branches */
        bid_t log = B_JUNGLE_LOG, lv = B_JUNGLE_LEAVES;
        int y;
        T = 17 + r_at(r, 0, 10);
        leaf_layer(put, ctx, x, h + T - 1, z, 1, 100, lv, r);
        leaf_layer(put, ctx, x, h + T, z, 1, 122, lv, r >> 3);
        leaf_layer(put, ctx, x, h + T + 1, z, 1, 80, lv, r >> 6);
        leaf_layer(put, ctx, x, h + T + 2, z, 1, 34, lv, r >> 9);
        for (y = h + T / 2, i = 0; y < h + T - 4; y += 3 + r_at(r, 12 + i, 2), i++) {   /* branches, each with a small top */
            int d = r_at(r * 2654435761u, 4 + 2 * i, 4), len = 2 + r_at(r, 20 + i, 2);
            int bx = x + (DX[d] > 0) + DX[d] * len, bz = z + (DZ[d] > 0) + DZ[d] * len;
            leaf_layer(put, ctx, bx, y + 1, bz, 0, 12, lv, r >> i);
            leaf_layer(put, ctx, bx, y + 2, bz, 0, 6, lv, r >> (i + 2));
            for (j = 1; j <= len; j++)
                log_at(put, ctx, x + (DX[d] > 0) + DX[d] * j, y + (j == len), z + (DZ[d] > 0) + DZ[d] * j, log, TP_BRANCH);
        }
        for (dy = 0; dy <= T; dy++) for (j = 0; j < 4; j++) log_at(put, ctx, x + (j & 1), h + dy, z + (j >> 1), log, dy ? TP_LOG : TP_ROOT);
        for (j = 0; j < 8; j++) {                       /* vines down the trunk's sides, from under the top */
            static const int8_t VX[8] = { -1, -1, 2, 2, 0, 1, 0, 1 }, VZ[8] = { 0, 1, 0, 1, -1, -1, 2, 2 };
            static const char *const FACE[4] = { "facing=west", "facing=east", "facing=north", "facing=south" };
            bid_t v = (bid_t)state_with(B_VINE, FACE[j >> 1]);
            int len = 4 + r_at(r * 2246822519u, j * 3, 7);
            if (r_at(r * 3266489917u, j, 3) == 0) continue;
            for (dy = 0; dy < len; dy++) put(ctx, x + VX[j], h + T - 3 - dy, z + VZ[j], v, TP_LEAF);
        }
    } break;
    case TS_ACACIA: {                                   /* a bent trunk and one or two flat tops */
        bid_t log = B_ACACIA_LOG, lv = B_ACACIA_LEAVES;
        int S = 2 + r_at(r, 3, 2), d = r_at(r, 5, 4), tx = x, tz = z;
        T = 5 + r_at(r, 0, 3);
        for (dy = 1; dy <= T; dy++) {
            if (dy > S) { tx += DX[d]; tz += DZ[d]; }
            log_at(put, ctx, tx, h + dy, tz, log, dy > S ? TP_BRANCH : TP_LOG);
        }
        leaf_layer(put, ctx, tx, h + T + 1, tz, 0, 64, lv, r);
        leaf_layer(put, ctx, tx, h + T + 2, tz, 0, 22, lv, r >> 4);
        if (r_at(r, 8, 3) == 0) {                       /* a second, lower top the other way */
            int e = d ^ 1, ex = x, ez = z, k;
            for (k = 1; k <= 2; k++) { ex += DX[e]; ez += DZ[e]; log_at(put, ctx, ex, h + S + k, ez, log, TP_BRANCH); }
            leaf_layer(put, ctx, ex, h + S + 3, ez, 0, 20, lv, r >> 7);
        }
    } break;
    case TS_DARK_OAK: {                                 /* 1.5's own: one sapling's dark oak, 5 or 6 logs and a wide low top */
        bid_t log = B_DARK_OAK_LOG, lv = B_DARK_OAK_LEAVES;
        T = 5 + r_at(r, 0, 2);
        leaf_layer(put, ctx, x, h + T - 1, z, 0, 40, lv, r);
        leaf_layer(put, ctx, x, h + T, z, 0, 36, lv, r >> 3);
        leaf_layer(put, ctx, x, h + T + 1, z, 0, 18, lv, r >> 6);
        leaf_layer(put, ctx, x, h + T + 2, z, 0, 5, lv, r >> 9);
        for (dy = 1; dy <= T; dy++) log_at(put, ctx, x, h + dy, z, log, TP_LOG);
    } break;
    case TS_GIANT_SPRUCE: case TS_GIANT_PINE: {        /* 1.7.5: 14 to 24 tall on 2 by 2; the spruce a long cone, the pine a small top */
        bid_t log = B_SPRUCE_LOG, lv = B_SPRUCE_LEAVES;
        int L, k;
        T = 14 + r_at(r, 0, 11);
        L = kind == TS_GIANT_SPRUCE ? T * 2 / 3 : 3 + r_at(r, 6, 3);
        leaf_layer(put, ctx, x, h + T + 1, z, 1, 2, lv, r);
        for (k = 0; k <= L; k++) {                      /* wider toward the bottom, in steps, a narrow ring between */
            int rad = 1 + k * (kind == TS_GIANT_SPRUCE ? 5 : 3) / (L ? L : 1), d2;
            if (k % 3 == 2 && rad > 1) rad--;
            d2 = 2 * (2 * rad - 1) * (2 * rad - 1) + 2;
            leaf_layer(put, ctx, x, h + T - k, z, 1, d2, lv, r >> (k & 7));
        }
        for (dy = 0; dy <= T; dy++) for (j = 0; j < 4; j++) log_at(put, ctx, x + (j & 1), h + dy, z + (j >> 1), log, dy ? TP_LOG : TP_ROOT);
    } break;
    case TS_TALL_SPRUCE: case TS_TALL_PINE: {          /* 1.9.8: as above, but leaves close over the trunk's top */
        int L, k;
        T = 14 + r_at(r, 0, 11);
        L = kind == TS_TALL_SPRUCE ? T * 2 / 3 : 4 + r_at(r, 6, 3);
        leaf_layer(put, ctx, x, h + T + 2, z, 1, 4, B_SPRUCE_LEAVES, r);
        leaf_layer(put, ctx, x, h + T + 1, z, 1, 14, B_SPRUCE_LEAVES, r >> 2);
        for (k = 0; k <= L; k++) {
            int rad = 2 + k * (kind == TS_TALL_SPRUCE ? 4 : 2) / L;
            if (k % 3 == 2) rad--;
            leaf_layer(put, ctx, x, h + T - k, z, 1, rad > 1 ? 2 * (2 * rad - 1) * (2 * rad - 1) + 2 : 14, B_SPRUCE_LEAVES, r >> (k & 7));
        }
        for (dy = 0; dy <= T; dy++) for (i = 0; i < 4; i++) log_at(put, ctx, x + (i & 1), h + dy, z + (i >> 1), B_SPRUCE_LOG, dy ? TP_LOG : TP_ROOT);
    } break;
    case TS_FALLEN_OAK: case TS_FALLEN_BIRCH: case TS_FALLEN_SPRUCE: case TS_FALLEN_JUNGLE: {   /* 1.7.5: a stump, a gap, the log */
        static const int8_t WOOD[4] = { WOOD_OAK, WOOD_BIRCH, WOOD_SPRUCE, WOOD_JUNGLE };
        bid_t log = WOOD_BLOCK(WOOD[kind - TS_FALLEN_OAK], WP_LOG);
        int d = r_at(r, 2, 4), len = 4 + r_at(r, 4, 3), gap = 1 + r_at(r, 7, 2);
        bid_t lying = (bid_t)state_with(log, d < 2 ? "axis=x" : "axis=z");
        log_at(put, ctx, x, h + 1, z, log, TP_LOG);
        for (j = 0; j < len; j++) {
            int k = gap + 1 + j;
            log_at(put, ctx, x + DX[d] * k, h + 1, z + DZ[d] * k, lying, TP_BRANCH);
            if (r_at(r * 2654435761u, j * 2, 4) == 0)   /* a mushroom on it now and then */
                put(ctx, x + DX[d] * k, h + 2, z + DZ[d] * k, (r >> (j + 9)) & 1 ? B_BROWN_MUSHROOM : B_RED_MUSHROOM, TP_LEAF);
            else if (kind != TS_FALLEN_SPRUCE && r_at(r * 3266489917u, j * 2, 3) == 0) {   /* or a vine down its side */
                static const char *const FACE[4] = { "facing=east", "facing=west", "facing=south", "facing=north" };
                int e = d < 2 ? 2 + (j & 1) : (j & 1);      /* the side across the log */
                put(ctx, x + DX[d] * k + DX[e], h + 1, z + DZ[d] * k + DZ[e], (bid_t)state_with(B_VINE, FACE[e]), TP_LEAF);
            }
        }
    } break;
    case TS_ICE_SPIKE: {                                /* 1.7.5: packed ice tapering up from the snow */
        int base;
        T = tree_height(kind, r);
        base = T >= 24 ? 3 : 1 + r_at(r, 8, 2);
        for (dy = 0; dy <= T; dy++) {
            int rad = base * (T - dy) / T, a, b;
            for (b = -rad; b <= rad; b++) for (a = -rad; a <= rad; a++)
                if (a * a + b * b <= rad * rad + (rad > 1)) log_at(put, ctx, x + a, h + dy, z + b, B_PACKED_ICE, dy ? TP_LOG : TP_ROOT);
        }
    } break;
    case TS_BOULDER: {                                  /* 1.7.5: a mossy boulder sunk a little into the forest floor */
        int a, b, c;
        for (c = 0; c <= 2; c++) for (b = -2; b <= 2; b++) for (a = -2; a <= 2; a++) {
            int d = a * a + b * b + (c - 1) * (c - 1) * 2;
            if (d > 4 + (int)((r >> ((a + 2) * 5 + b + 2)) & 1)) continue;
            log_at(put, ctx, x + a, h + c, z + b, r_at(r * 2246822519u, (a + 2) * 5 + b + 2 + c, 3) ? B_MOSSY_COBBLE : B_COBBLE, c ? TP_LOG : TP_ROOT);
        }
    } break;
    default: {                                          /* the big dark oak: 6 to 8 tall on 2 by 2, a very wide top */
        bid_t log = B_DARK_OAK_LOG, lv = B_DARK_OAK_LEAVES;
        T = 6 + r_at(r, 0, 3);
        leaf_layer(put, ctx, x, h + T - 1, z, 1, 90, lv, r);
        leaf_layer(put, ctx, x, h + T, z, 1, 82, lv, r >> 3);
        leaf_layer(put, ctx, x, h + T + 1, z, 1, 50, lv, r >> 6);
        leaf_layer(put, ctx, x, h + T + 2, z, 1, 18, lv, r >> 9);
        for (dy = 0; dy <= T; dy++) for (j = 0; j < 4; j++) log_at(put, ctx, x + (j & 1), h + dy, z + (j >> 1), log, dy ? TP_LOG : TP_ROOT);
        for (j = 0; j < 4; j++) if (r_at(r, 12 + j, 3) == 0)   /* a few logs standing up into the top */
            log_at(put, ctx, x + (j & 1 ? 2 : -1), h + T, z + (j & 2 ? 1 : 0), log, TP_BRANCH);
    } break;
    }
}
