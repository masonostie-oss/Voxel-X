/* 0.8.3: held maps, Beta style: numbered, each tied to its own 128 x 128 block area, filled in as the holder
 * walks about, kept in map_N.dat files in the world folder. SPDX-License-Identifier: MIT
 *
 * map_N.dat (little-endian):
 *   0 "OVM1" | 4 u16 version (1) | 6 u8 scale (0: a block a pixel) | 7 u8 world (0: the overworld)
 *   8 i32 x0 | 12 i32 z0 (the north-west corner block) | 16 MAP_W * MAP_W pixels | u32 crc32 of all before it
 * A write goes to map_N.tmp first, then takes the place of map_N.dat; a reader takes the .tmp when the .dat is
 * missing or damaged. Pixels and files are drawing only: nothing in the Sim reads them, so no check number
 * depends on them. */
#include "core.h"
#include <string.h>

#define MAP_HDR 16
#define MAP_FILE (MAP_HDR + MAP_W * MAP_W + 4)

/* Beta's map colours (MapColor), 0xRRGGBB, and its four shades out of 255 */
static const uint32_t MAP_RGB[MAP_COLOURS] = {
    0x000000, 0x7FB238, 0xF7E9A3, 0xA7A7A7, 0xFF0000, 0xA0A0FF, 0xA7A7A7, 0x007C00,
    0xFFFFFF, 0xA4A8B8, 0xB76A2F, 0x707070, 0x4040FF, 0x685332
};
static const uint8_t MAP_SHADE[4] = { 180, 220, 255, 135 };

static uint8_t mapc[STATE_MAX];
static int mapc_ready;

static int colour_of_base(int b)
{
    const BlockInfo *bi = &BLOCKS[b];
    if (bi->liquid == LIQ_WATER) return MC_WATER;
    if (bi->liquid == LIQ_LAVA || b == B_TNT) return MC_TNT;   /* 0.9.1: TNT too, as in Beta */
    if (b == B_GRASS) return MC_GRASS;
    if (b == B_SAND || b == B_GRAVEL || b == B_SOUL_SAND) return MC_SAND;
    if (IS_WOOL(b) || b == B_BED || b == B_COBWEB || b == B_SPONGE) return MC_CLOTH;
    if (b == B_ICE || b == B_PACKED_ICE) return MC_ICE;   /* 1.7.3: packed ice */
    if (b == B_IRON_BLOCK || b == B_GOLD_BLOCK || b == B_DIAMOND_BLOCK || b == B_IRON_DOOR || b == B_COPPER_BLOCK
        || b == B_EMERALD_BLOCK) return MC_IRON;                 /* 1.3: copper and emerald blocks too */
    if (IS_LEAVES(b) || b == B_CACTUS || b == B_PUMPKIN || b == B_JACK_O_LANTERN || b == B_WHEAT) return MC_FOLIAGE;
    if (b == B_SNOW || b == B_SNOW_LAYER) return MC_SNOW;
    if (b == B_CLAY) return MC_CLAY;
    if (b == B_DIRT || b == B_FARMLAND || b == B_BROWN_CAP) return MC_DIRT;   /* 0.9.7: huge mushrooms */
    if (b == B_PODZOL || b == B_MYCELIUM || b == B_COARSE_DIRT || b == B_ROOTED_DIRT || b == B_DIRT_PATH || b == B_RED_SAND
        || (b >= B_RED_SANDSTONE && b <= B_BLACK_TERRACOTTA)) return MC_DIRT;   /* 1.4: earth, red sandstone, terracotta */
    if (b == B_RED_SANDSTONE_STAIRS || b == B_SMOOTH_RED_SANDSTONE_STAIRS || b == B_RED_SANDSTONE_SLAB || b == B_SMOOTH_RED_SANDSTONE_SLAB
        || b == B_CUT_RED_SANDSTONE_SLAB || b == B_RED_SANDSTONE_WALL) return MC_DIRT;
    if (b == B_IRON_BARS) return MC_IRON;
    if (b == B_RED_CAP) return MC_TNT;
    if (b == B_MUSHROOM_STEM) return MC_CLOTH;
    if ((WOOD_PART(b) != WP_NONE && WOOD_PART(b) != WP_LEAVES && WOOD_PART(b) != WP_SAPLING && WOOD_PART(b) != WP_BUTTON)   /* 1.5: by the wood table */
        || b == B_TABLE || b == B_CHEST || b == B_BOOKSHELF
        || b == B_NOTE_BLOCK || b == B_JUKEBOX || b == B_LOCKED_CHEST)   /* 0.9.1: wooden, as in Beta (0.9.3: the locked chest) */
        return MC_WOOD;
    /* Beta draws nothing for glass, glowstone, cake, portals, ladders and the little redstone parts */
    if (b == B_AIR || b == B_GLASS || b == B_GLOWSTONE || b == B_CAKE || b == B_PORTAL || b == B_LADDER
        || b == B_PAINTING || b == B_TINTED_GLASS || b == B_AMETHYST_CLUSTER || IS_BUD(b) || b == B_GLASS_PANE) return MC_NONE;   /* 1.3: glass and crystal */
    if (bi->flags & BF_PLANT) return MC_FOLIAGE;        /* flowers, grass, saplings, mushrooms, sugar cane */
    if (bi->solid || bi->opaque) return MC_STONE;       /* stone, ores, bricks, furnaces, pistons, the Nether ... */
    return MC_NONE;                                     /* torches, wire, levers, buttons, repeaters */
}

int map_colour_of(bid_t id)
{
    if (!mapc_ready) {
        int i;
        registry_init();
        for (i = 0; i < STATE_MAX; i++) mapc[i] = (uint8_t)(i < STATE_COUNT ? colour_of_base(state_base((bid_t)i)) : MC_NONE);
        mapc_ready = 1;
    }
    return id < STATE_MAX ? mapc[id] : MC_NONE;
}

void map_rgb(int px, uint8_t rgb[3])
{
    uint32_t c, m;
    if (px <= 0 || px >= MAP_COLOURS * 4) { rgb[0] = 214; rgb[1] = 190; rgb[2] = 140; return; }   /* paper */
    c = MAP_RGB[px >> 2];
    m = MAP_SHADE[px & 3];
    rgb[0] = (uint8_t)(((c >> 16) & 255) * m / 255);
    rgb[1] = (uint8_t)(((c >> 8) & 255) * m / 255);
    rgb[2] = (uint8_t)((c & 255) * m / 255);
}

int map_number(uint16_t used) { return used ? (int)used - 1 : -1; }

void map_store_init(MapStore *ms, const char *dir)
{
    memset(ms, 0, sizeof(*ms));
    if (dir) snprintf(ms->dir, sizeof(ms->dir), "%s", dir);
    (void)map_colour_of(B_AIR);
}

static void map_path(char *out, size_t n, const MapStore *ms, uint16_t id, const char *ext)
{
    snprintf(out, n, "%s/map_%d.%s", ms->dir, map_number(id), ext);
}

static int file_there(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

uint16_t map_store_next(const MapStore *ms, uint16_t next)
{
    char a[SAVE_PATH_MAX + 32], b[SAVE_PATH_MAX + 32];
    if (!ms->dir[0]) return next;
    while (next < 65534) {
        map_path(a, sizeof(a), ms, (uint16_t)(next + 1), "dat");
        map_path(b, sizeof(b), ms, (uint16_t)(next + 1), "tmp");
        if (!file_there(a) && !file_there(b)) break;
        next++;
    }
    return next;
}

static int read_file(const char *path, MapData *m)
{
    uint8_t h[MAP_HDR], t[4];
    FILE *f = fopen(path, "rb");
    uint32_t crc;
    int ok;
    if (!f) return 0;
    ok = fread(h, 1, MAP_HDR, f) == MAP_HDR && fread(m->px, 1, sizeof(m->px), f) == sizeof(m->px)
         && fread(t, 1, 4, f) == 4;
    fclose(f);
    if (!ok || memcmp(h, "OVM1", 4) || ow_r16(h + 4) != 1 || h[6] != 0 || h[7] != 0) return 0;
    crc = ow_crc32(ow_crc32(0, h, MAP_HDR), m->px, sizeof(m->px));
    if (crc != ow_r32(t)) return 0;
    m->x0 = (int32_t)ow_r32(h + 8);
    m->z0 = (int32_t)ow_r32(h + 12);
    return 1;
}

static int write_map(const MapStore *ms, MapData *m)
{
    char path[SAVE_PATH_MAX + 32], tmp[SAVE_PATH_MAX + 32];
    uint8_t h[MAP_HDR], t[4];
    FILE *f;
    if (!ms->dir[0] || ms->readonly) { m->dirty = 0; return 1; }   /* kept in memory only */
    memset(h, 0, sizeof(h));
    memcpy(h, "OVM1", 4);
    ow_w16(h + 4, 1);
    ow_w32(h + 8, (uint32_t)m->x0);
    ow_w32(h + 12, (uint32_t)m->z0);
    ow_w32(t, ow_crc32(ow_crc32(0, h, MAP_HDR), m->px, sizeof(m->px)));
    map_path(tmp, sizeof(tmp), ms, m->id, "tmp");
    map_path(path, sizeof(path), ms, m->id, "dat");
    f = fopen(tmp, "wb");
    if (!f) return 0;
    if (!ow_put(f, h, MAP_HDR) || !ow_put(f, m->px, sizeof(m->px)) || !ow_put(f, t, 4)) { fclose(f); return 0; }
    if (!ow_flush_close(f)) return 0;
    if (rename(tmp, path)) {                            /* Windows will not rename over a file */
        remove(path);
        if (rename(tmp, path)) return 0;
    }
    m->dirty = 0;
    return 1;
}

int map_flush(MapStore *ms)
{
    int i, ok = 1;
    for (i = 0; i < MAP_CACHE; i++)
        if (ms->m[i].id && ms->m[i].dirty && !write_map(ms, &ms->m[i])) { ok = 0; ms->failed++; }
    return ok;
}

/* Beta's grid for a map one block a pixel: areas of 128 with corners at -64, 64, 192 ... */
static int32_t grid_corner(int32_t v) { return floor_shift(v + MAP_W / 2, 7) * MAP_W - MAP_W / 2; }

MapData *map_get(MapStore *ms, uint16_t id, int32_t x, int32_t z)
{
    char path[SAVE_PATH_MAX + 32];
    MapData *m = NULL;
    int i;
    if (!id) return NULL;
    for (i = 0; i < MAP_CACHE; i++)
        if (ms->m[i].id == id) { ms->m[i].stamp = ++ms->stamp; return &ms->m[i]; }
    /* a free entry, else the least recently used: written first if it changed */
    for (i = 0; i < MAP_CACHE && !m; i++) if (!ms->m[i].id) m = &ms->m[i];
    if (!m) {
        m = &ms->m[0];
        for (i = 1; i < MAP_CACHE; i++) if (ms->m[i].stamp < m->stamp) m = &ms->m[i];
        if (m->dirty && !write_map(ms, m)) ms->failed++;
    }
    memset(m, 0, sizeof(*m));
    m->id = id;
    m->stamp = ++ms->stamp;
    m->rev = ms->stamp;                                 /* a fresh number, so a screen showing another map redraws */
    if (ms->dir[0]) {
        map_path(path, sizeof(path), ms, id, "dat");
        if (read_file(path, m)) return m;
        map_path(path, sizeof(path), ms, id, "tmp");
        if (read_file(path, m)) return m;
        memset(m->px, 0, sizeof(m->px));
    }
    m->x0 = grid_corner(x);
    m->z0 = grid_corner(z);
    m->dirty = 1;                                       /* its area is fixed now: keep it even if nothing is seen yet */
    return m;
}

/* the top block Beta's map shows at (x, z): its height, colour and, for water, how deep it is. -1 if not loaded */
#define TOP_NONE (-32768)                         /* 1.6.2: not loaded (heights below 0 are real now) */
static int top_at(const World *w, int32_t x, int32_t z, int *colour, int *depth)
{
    const Column *c = world_column(w, floor_shift(x, 4), floor_shift(z, 4));
    int sy, y, lx = x & 15, lz = z & 15;
    if (!c) return TOP_NONE;
    for (sy = W_SY1(w) - 1; sy >= W_SY0(w); sy--) {
        const Section *s = &c->sec[sy]->s;
        if (!s->nonair) continue;
        for (y = 15; y >= 0; y--) {
            int k = map_colour_of(sec_get(s, CIDX(lx, y, lz))), h = sy * 16 + y, d = 1, yy;
            if (k == MC_NONE) continue;
            if (k == MC_WATER)
                for (yy = h - 1; yy >= W_Y0(w) && d < 16
                     && map_colour_of(sec_get(&c->sec[yy >> 4]->s, CIDX(lx, yy & 15, lz))) == MC_WATER; yy--) d++;
            *colour = k;
            *depth = d;
            return h;
        }
    }
    *colour = MC_NONE;
    *depth = 0;
    return W_Y0(w);
}

int map_explore(MapData *m, const World *w, int32_t x, int32_t z, uint32_t step)
{
    int changed = 0, i, j;
    if (!m || IN_NETHER(x)) return 0;
    for (i = (int)(step & 15); i < MAP_W; i += 16) {
        int32_t bx = m->x0 + i, dx = bx - x;
        int prev = TOP_NONE, colour, depth;
        if (dx <= -MAP_REACH || dx >= MAP_REACH) continue;
        for (j = 0; j < MAP_W; j++) {
            int32_t bz = m->z0 + j, dz = bz - z;
            int h, shade, px;
            if (dx * dx + dz * dz >= MAP_REACH * MAP_REACH) { prev = TOP_NONE; continue; }
            if (prev == TOP_NONE) prev = top_at(w, bx, bz - 1, &colour, &depth);   /* the ground just north of it shades it */
            h = top_at(w, bx, bz, &colour, &depth);
            if (h == TOP_NONE) { prev = TOP_NONE; continue; }   /* not loaded: keep what the map had */
            if (prev == TOP_NONE) prev = h;
            if (colour == MC_WATER) {                   /* Beta: shallow water lighter, deep darker */
                int d = depth + ((bx + bz) & 1) * 2;
                shade = d < 5 ? 2 : d > 9 ? 0 : 1;
            } else {                                    /* Beta: lit from the north, a checker of half a step */
                int d = (h - prev) * 8 + (((bx + bz) & 1) ? 2 : -2);
                shade = d > 6 ? 2 : d < -6 ? 0 : 1;
            }
            px = colour ? colour * 4 + shade : 0;
            prev = h;
            if (!px || m->px[j * MAP_W + i] == px) continue;   /* nothing there (the void) stays as it was */
            m->px[j * MAP_W + i] = (uint8_t)px;
            changed++;
        }
    }
    if (changed) { m->dirty = 1; m->rev++; }
    return changed;
}
