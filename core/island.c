/* 1.9.9: the tutorial island: one fixed piece of land, 112 x 112 blocks, with the Ostie Works building on it. Its world has
 * a seed of its own (ISLAND_SEED, the island's number in the low byte), so everything made from a seed (land, chests, the
 * cage, a replay) finds it without a new kind of terrain or save. SPDX-License-Identifier: MIT */
#include "core.h"
#include "sim_int.h"
#include "island_data.h"
#include <string.h>
#include <stdlib.h>

#define ISLE_OFF 48                   /* the script's X and Z less this are the world's */
#define ISLE_SEA 75
#define COL_CELLS (16 * 16 * ISLE_YN)

int gen_island(uint64_t seed) { return seed == ISLAND_SEED; }

/* the column of 16 x 16 last unpacked, as numbers into the palette: its sections are asked for one after the other */
static uint8_t *isle_col;            /* 12 KB, from malloc the first time a tutorial map is open: other worlds never pay for it */
static int isle_at = -1;
static bid_t isle_pal[ISLE_PAL_N];
static int isle_ready;

static int isle_open(int k)
{
    const uint8_t *p = ISLE_DATA + ISLE_AT[k], *e = ISLE_DATA + ISLE_AT[k + 1];
    uint32_t n = 0;
    int i;
    if (!isle_ready) {
        for (i = 0; i < ISLE_PAL_N; i++) { int id = state_from_name(ISLE_PAL[i]); isle_pal[i] = (bid_t)(id < 0 ? B_STONE : id); }
        isle_ready = 1;
    }
    if (isle_at == k) return 1;
    if (!isle_col && !(isle_col = (uint8_t *)malloc(COL_CELLS))) return 0;
    while (p < e && n < COL_CELLS) {
        int c = *p++, len, back;
        if (c < 128) { for (c++; c-- && n < COL_CELLS; ) isle_col[n++] = *p++; continue; }
        len = c - 128 + 3;
        back = *p++;
        if (back & 128) back = (back & 127) << 8 | *p++;
        for (; len-- && n < COL_CELLS; n++) isle_col[n] = isle_col[n - (uint32_t)back];
    }
    isle_at = k;
    return 1;
}

/* for the tests */
int gen_island_names(int i, const char **name) { if (i < 0 || i >= ISLE_PAL_N) return 0; *name = ISLE_PAL[i]; return 1; }

int gen_island_section(int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS])
{
    int32_t kx = cx + ISLE_OFF / 16, kz = cz + ISLE_OFF / 16;
    int in = kx >= 0 && kx < 7 && kz >= 0 && kz < 7, x, y, z, oy = sy * SEC_N;
    if (in && oy + 15 >= ISLE_Y0 && oy < ISLE_Y0 + ISLE_YN) in = isle_open(kz * 7 + kx);
    for (y = 0; y < SEC_N; y++) {
        int wy = oy + y, ly = wy - ISLE_Y0;
        bid_t b = (bid_t)(wy == TALL_MIN_Y ? B_BEDROCK : wy < ISLE_Y0 ? B_STONE : wy <= 62 ? B_SAND : wy <= ISLE_SEA ? B_WATER : B_AIR);
        if (in && ly >= 0 && ly < ISLE_YN)
            for (z = 0; z < SEC_N; z++) for (x = 0; x < SEC_N; x++) out[CIDX(x, y, z)] = isle_pal[isle_col[(z * 16 + x) * ISLE_YN + ly]];
        else for (x = 0; x < SEC_N * SEC_N; x++) out[CIDX(0, y, 0) + x] = b;
    }
    return in;                                          /* lamps, torches, fire and lava about: let the light look */
}

/* the cage in the old cellar: one zombie at a time */
int gen_island_cage(int32_t cx, int32_t cz, Dungeon *d)
{
    int32_t x = ISLE_CAGE_X - ISLE_OFF, z = ISLE_CAGE_Z - ISLE_OFF;
    if (floor_shift(x, 4) != cx || floor_shift(z, 4) != cz) return 0;
    memset(d, 0, sizeof(*d));
    d->x = x; d->y = ISLE_CAGE_Y; d->z = z; d->hx = d->hz = 3; d->kind = MOB_ZOMBIE;
    return 1;
}

/* ---- what is there when the map is made */
static void isle_put(BlockEnt *e, int at, item_t it, int n)
{
    const ItemInfo *t = item_info(it);
    e->s[at].item = it; e->s[at].count = (uint8_t)n;
    if (it == I_COPPER_SAW && t) e->s[at].used = t->uses;   /* the worn-out saw */
}

static const struct { uint8_t chest, at; item_t it; uint8_t n; } ISLE_HOLDS[] = {
    { ISLE_CH_HALL, 10, B_LOG, 4 }, { ISLE_CH_HALL, 12, I_BREAD, 2 }, { ISLE_CH_HALL, 14, B_TORCH, 4 }, { ISLE_CH_HALL, 16, I_COAL, 2 },
    { ISLE_CH_BENCH, 11, B_OAK_SAPLING, 2 }, { ISLE_CH_BENCH, 13, I_SEEDS, 4 }, { ISLE_CH_BENCH, 15, I_PAPER, 3 },
    { ISLE_CH_FORGE, 13, I_COPPER_SAW, 1 },
    { ISLE_CH_SHED, 11, B_TORCH, 4 }, { ISLE_CH_SHED, 15, I_FLARE, 2 },
    { ISLE_CH_MOBILITY, 10, I_BOAT, 1 }, { ISLE_CH_MOBILITY, 12, I_MINECART, 1 }, { ISLE_CH_MOBILITY, 14, B_RAIL, 16 }, { ISLE_CH_MOBILITY, 16, I_COMPASS, 1 },
    { ISLE_CH_CAT, 12, I_COOKED_FISH, 3 }, { ISLE_CH_CAT, 14, I_STRING, 2 },
    { ISLE_CH_PAINTING, 13, I_DISC_CAT, 1 },
    { ISLE_CH_POND, 13, I_SPYGLASS, 1 },
    { ISLE_CH_CAMPFIRE, 13, I_GOLDEN_APPLE, 1 } };

static BlockEnt *isle_ent(Sim *s, int kind, const uint8_t at[4])
{
    int i;
    for (i = 0; i < ENT_MAX && s->ent[i].kind; i++) { }
    if (i == ENT_MAX) return NULL;
    memset(&s->ent[i], 0, sizeof(s->ent[i]));
    s->ent[i].kind = (uint8_t)kind;
    s->ent[i].x = at[0] - ISLE_OFF; s->ent[i].y = at[1]; s->ent[i].z = at[2] - ISLE_OFF;
    return &s->ent[i];
}

void sim_island_start(Sim *s)
{
    size_t i, k;
    s->pl.x = FXI(ISLE_START_X - ISLE_OFF) + 2048; s->pl.y = FXI(ISLE_START_Y); s->pl.z = FXI(ISLE_START_Z - ISLE_OFF) + 2048;
    s->pl.yaw = 0; s->pl.pitch = 0;                     /* south: the front door ahead */
    s->fall_top = s->pl.y;
    s->spawn_x = ISLE_START_X - ISLE_OFF; s->spawn_y = ISLE_START_Y; s->spawn_z = ISLE_START_Z - ISLE_OFF;
    s->time = ISLAND_MORNING;
    for (i = 0; i < sizeof(ISLE_SIGN) / sizeof(ISLE_SIGN[0]); i++) {
        BlockEnt *e = isle_ent(s, ENT_SIGN, ISLE_SIGN[i]);
        if (e) sign_number(e, ISLE_SIGN[i][3]);
    }
    for (i = 0; i < sizeof(ISLE_CHEST) / sizeof(ISLE_CHEST[0]); i++) {
        BlockEnt *e = isle_ent(s, ENT_CHEST, ISLE_CHEST[i]);
        for (k = 0; e && k < sizeof(ISLE_HOLDS) / sizeof(ISLE_HOLDS[0]); k++)
            if (ISLE_HOLDS[k].chest == ISLE_CHEST[i][3]) isle_put(e, ISLE_HOLDS[k].at, ISLE_HOLDS[k].it, ISLE_HOLDS[k].n);
    }
    for (i = 0; i < sizeof(ISLE_FURNACE) / sizeof(ISLE_FURNACE[0]); i++) isle_ent(s, ENT_FURNACE, ISLE_FURNACE[i]);
    for (i = 0; i < sizeof(ISLE_MOB) / sizeof(ISLE_MOB[0]); i++) {
        const uint8_t *m = ISLE_MOB[i];
        sim_island_mob(s, m[0], m[1] - ISLE_OFF, m[2], m[3] - ISLE_OFF, m[0] == MOB_MINECART && i + 2 < sizeof(ISLE_MOB) / sizeof(ISLE_MOB[0]));
    }
}
