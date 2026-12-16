/* Voxel PCDS core (OstieCraft): pure C99, integer only, no OS or GPU headers. SPDX-License-Identifier: MIT */
#ifndef OV_CORE_H
#define OV_CORE_H

#include <stdint.h>
#include <stdio.h>
#include <stddef.h>

typedef int32_t fx32;                 /* 20.12 fixed point */
#define FX_ONE   4096
#define FXI(i)   ((fx32)(i) * FX_ONE)

#define SEC_N        16
#define SEC_CELLS    4096
#define WORLD_SECS_Y 8
#define WORLD_H      128
#define SEA_LEVEL    63
#define GEN_VERSION  1
#define CIDX(x, y, z) (((y) << 8) | ((z) << 4) | (x))

/* floor(a / 2^s) for any sign, without right-shifting a negative value */
static inline int32_t floor_shift(int32_t a, int s)
{
    return a >= 0 ? (a >> s) : -(int32_t)((((uint32_t)(-(a + 1))) >> s) + 1u);
}
static inline int32_t fx_floor(fx32 a) { return floor_shift(a, 12); }
static inline fx32 fx_mul(fx32 a, fx32 b) { return (fx32)(((int64_t)a * b) / FX_ONE); }
static inline fx32 fx_div(fx32 a, fx32 b) { return (fx32)(((int64_t)a * FX_ONE) / b); }
fx32 fx_sin(uint16_t angle);          /* 65536 = one turn */
fx32 fx_cos(uint16_t angle);

/* ---- blocks: IDs are permanent, never renumber ---- */
enum {
    B_AIR = 0, B_STONE, B_GRASS, B_DIRT, B_COBBLE, B_PLANKS, B_LOG, B_LEAVES,
    B_SAND, B_WATER, B_GLASS, B_BEDROCK, B_COAL_ORE, B_IRON_ORE, B_LAMP, B_BRICK,
    B_COUNT
};
enum {
    T_STONE = 0, T_GRASS_TOP, T_GRASS_SIDE, T_DIRT, T_COBBLE, T_PLANKS, T_LOG_SIDE,
    T_LOG_TOP, T_LEAVES, T_SAND, T_WATER, T_GLASS, T_BEDROCK, T_COAL_ORE, T_IRON_ORE,
    T_LAMP, T_BRICK, T_COUNT
};
/* A block STATE is a block plus its properties (for example a log lying along x).
 * Every state has a 16-bit id used in memory; files store names, never ids.
 * Ids below B_COUNT are the default state of each block, and never change. */
typedef uint16_t bid_t;
#define STATE_MAX 512
typedef struct {
    const char *name;     /* display name */
    const char *id_name;  /* stable name stored in files, e.g. "oak_log" */
    const char *props;    /* "axis=y", or NULL when the block has no properties */
    uint8_t solid;        /* collides */
    uint8_t opaque;       /* hides faces behind it, blocks light */
    uint8_t emit;         /* block light 0..15 */
    uint8_t tex[6];       /* per face: +x -x +y -y +z -z */
    bid_t   drop;         /* block given when broken in survival */
} BlockInfo;
extern BlockInfo BLOCKS[STATE_MAX];
extern int STATE_COUNT;
void registry_init(void);                         /* idempotent; world_init calls it */
int  state_from_name(const char *name);           /* "oak_log[axis=x]" -> id, -1 if unknown */
int  state_name(bid_t id, char *out, size_t n);   /* writes the stored name, returns its length */
/* 16x16 RGB555 texels, bit 15 = opaque */
void tex_generate(int tex, uint16_t out[256]);

/* ---- world ---- */
typedef struct {
    bid_t    blocks[SEC_CELLS];
    uint8_t  light[SEC_CELLS];        /* high 4 bits sky, low 4 bits block */
    uint16_t nonair;
} Section;

/* One merged rectangle of faces. Coordinates are local to the section. */
typedef struct { uint8_t x, y, z, w, h, face, tex, light; } Quad;
#define QUADS_PER_CHUNK 32
typedef struct MeshChunk {
    struct MeshChunk *next;
    uint16_t n;
    Quad q[QUADS_PER_CHUNK];
} MeshChunk;

typedef struct {
    Section   s;
    MeshChunk *mesh;
    uint16_t  quads;
    uint8_t   dirty;                  /* mesh out of date */
    uint32_t  rev;                    /* unique per remesh, for renderer caches */
} SecSlot;

typedef struct {
    int32_t cx, cz;
    uint8_t loaded;
    uint8_t unsaved;                  /* bit per section: edited since last checkpoint */
    SecSlot sec[WORLD_SECS_Y];
} Column;

typedef struct { int32_t x, z; uint8_t y, level; } LightNode;
#ifndef LIGHT_Q
#define LIGHT_Q 16384
#endif
typedef struct { LightNode n[LIGHT_Q]; uint32_t head, tail; } LightQueue;

typedef struct Save Save;
typedef struct World {
    int      radius, dim;             /* dim = 2*radius+1 columns each way */
    Column  *cols;
    MeshChunk *free_chunks;
    int      chunks_total, chunks_free;
    LightQueue *q_add, *q_del;
    uint64_t seed;
    int32_t  ccx, ccz;                /* centre column */
    Save    *save;                    /* may be NULL (tests) */
    void   (*checkpoint)(void *);     /* called before an edited column is evicted */
    void    *checkpoint_ctx;
    uint32_t lost_quads, lost_light;  /* pool overflow counters */
    uint8_t  lean_mesh;               /* small screens: fewer light steps, plain leaves */
    uint32_t damaged, newer;          /* saved sections that were unreadable / from a newer build */
} World;

size_t world_mem_size(int radius, int chunks);
void   world_init(World *w, void *mem, int radius, int chunks); /* mem: world_mem_size bytes */
void   world_reset(World *w, uint64_t seed, Save *save);
void   world_set_center(World *w, int32_t cx, int32_t cz);
int    world_stream(World *w, int max_columns);  /* returns columns still missing */
int    world_missing(const World *w);
Column *world_column(const World *w, int32_t cx, int32_t cz);
bid_t   world_get(const World *w, int32_t x, int32_t y, int32_t z);
uint8_t world_light(const World *w, int32_t x, int32_t y, int32_t z); /* sky<<4 | block */
int     world_set(World *w, int32_t x, int32_t y, int32_t z, bid_t id);
int     world_mesh_step(World *w, int max_sections); /* returns sections still dirty */

/* ---- terrain: a pure function of seed and position ---- */
void gen_section(uint64_t seed, int32_t cx, int sy, int32_t cz, bid_t out[SEC_CELLS]);
int  gen_height(uint64_t seed, int32_t x, int32_t z);

/* ---- light ---- */
void light_column(World *w, Column *c);
void light_block_changed(World *w, int32_t x, int32_t y, int32_t z);

/* ---- meshing ---- */
void mesh_section(World *w, Column *c, int sy);
void mesh_free(World *w, SecSlot *s);
/* expands a quad into 4 corners (section-local blocks) and texture coords (in blocks) */
void quad_corners(const Quad *q, uint8_t pos[4][3], uint8_t uv[4][2]);
/* integer frustum test for a section; rel = section centre minus eye, fx */
int  view_visible(fx32 rx, fx32 ry, fx32 rz, uint16_t yaw, int16_t pitch, fx32 tan_x, fx32 tan_y);

/* ---- player ---- */
typedef struct {
    fx32 x, y, z;                     /* feet centre */
    fx32 vx, vy, vz;
    uint16_t yaw;                     /* 0 looks +z, turning right decreases */
    int16_t  pitch;                   /* positive looks up, clamped near +/-90 deg */
    uint8_t  on_ground, in_water, flying;
} Player;
typedef struct { int8_t fwd, strafe; uint8_t jump, down; } TickInput;
#define EYE_H 6636                    /* 1.62 blocks */
#define PITCH_MAX 16000
void player_tick(World *w, Player *p, const TickInput *in);
typedef struct { int hit; int32_t x, y, z; int32_t px, py, pz; } RayHit;
RayHit player_raycast(const World *w, const Player *p);
int  player_overlaps_block(const Player *p, int32_t x, int32_t y, int32_t z);

/* ---- inventory ---- */
#define HOTBAR_N 12
extern const uint8_t HOTBAR[HOTBAR_N];
typedef struct { uint16_t count[B_COUNT]; uint8_t sel; } Inventory;
typedef struct { const char *label; uint8_t in1, n1, in2, n2, out, nout; } Recipe;
#define RECIPE_N 5
extern const Recipe RECIPES[RECIPE_N];
int craft(Inventory *inv, int recipe);

/* ---- simulation (core/sim.c): one 50 ms tick; the only code that changes game state ----
 * Everything a tick needs comes in through SimIn, so a recording of the SimIn stream
 * plus the start state replays the game exactly, on any platform and any view radius. */
enum { SIM_BREAK = 1, SIM_PLACE = 2, SIM_FLY = 4, SIM_PAUSED = 8 };   /* PAUSED: menus only, the world does not move */
typedef struct {
    int8_t   fwd, strafe;
    uint8_t  jump, down;
    uint8_t  held;                    /* SIM_* buttons held now */
    uint8_t  press;                   /* SIM_* buttons that went down since the previous tick */
    uint8_t  sel;                     /* hotbar slot */
    uint8_t  craft;                   /* recipe index + 1, 0 = none */
    uint16_t yaw;
    int16_t  pitch;
} SimIn;
#define SIMIN_BYTES 12
enum { SIM_EV_BROKE = 1, SIM_EV_PLACED = 2, SIM_EV_NO_ITEM = 4, SIM_EV_FLY_ON = 8, SIM_EV_FLY_OFF = 16,
       SIM_EV_CRAFTED = 32, SIM_EV_CRAFT_FAIL = 64, SIM_EV_STALL = 128 };
typedef struct {
    Player    pl;
    Inventory inv;
    uint8_t   creative;
    int8_t    break_wait, place_wait;
    uint32_t  ticks;
    uint32_t  hash;                   /* running hash of positions and edits, independent of view radius */
} Sim;
void     sim_init(Sim *s, int creative);
/* a tick needs the terrain around the player; false means "stream more first" */
int      sim_ready(const World *w, const Sim *s);
/* returns SIM_EV_* bits; SIM_EV_STALL (nothing changed) if the terrain is not there yet */
uint32_t sim_step(World *w, Sim *s, const SimIn *in);
uint32_t sim_digest(const Sim *s);    /* hash + player + inventory */
uint32_t sim_selftest(World *w);      /* scripted run, same number on every platform */
uint32_t sim_scripted(World *w, const char *record_to);   /* the same run, optionally recorded to a file */

/* replay files: start state + SimIn stream (core/replay.c) */
typedef struct { FILE *f; uint8_t buf[1 + 64 * SIMIN_BYTES]; int n; uint32_t ticks, crc; int ok; } Recorder;
int  rec_start(Recorder *r, const char *path, uint64_t seed, uint16_t gen_version, const Sim *start);
void rec_tick(Recorder *r, const SimIn *in);
int  rec_finish(Recorder *r, const Sim *end);       /* 1 = file complete */
/* replays a file into a fresh world; *complete = trailer found and checked.
 * returns 1 ok, 0 unreadable, -1 digest differs from the one recorded */
int  replay_run(World *w, const char *path, uint32_t *digest, uint32_t *ticks, int *complete);

/* ---- save files (see core/save.c) ---- */
#define SAVE_PATH_MAX   512
#define SAVE_FORMAT     2             /* the newest format this build writes */
#define DATA_VERSION    1             /* the block/item set this build knows */
#define REGION_SHIFT    5             /* a region is 32 x 32 columns */
#define REGION_CACHE    4             /* regions whose index is in memory; a view window of up to 32 columns never needs more */
#define REGION_COLS     (1 << (2 * REGION_SHIFT))
#define REGION_EXTRA_MAX 1024         /* records this build does not interpret, per region */
#define SAVE_REGION_MAX 1024          /* regions per world */
#define SAVE_XTRA_MAX   8             /* extra records waiting for the next checkpoint */
#define SAVE_XTRA_LEN   256
typedef struct {
    uint64_t seed;
    uint16_t gen_version;
    uint8_t  creative;
    char     name[24];
    uint16_t format, min_reader, data_version, height;   /* as found in world.meta */
    int16_t  min_y;
} WorldMeta;
typedef struct { uint32_t off, len; } SecLoc;                 /* len 0 = not saved */
typedef struct { int32_t cx, cz; uint8_t type, sy; uint32_t off, len; } ExtraLoc;
typedef struct {
    int       used;
    int32_t   rx, rz;
    uint32_t  stamp;                  /* least recently used goes first */
    uint32_t  end;                    /* where the next record is appended */
    int       truncated;              /* a damaged record cut the scan short */
    int       nextra;
    SecLoc    sec[REGION_COLS * WORLD_SECS_Y];
    ExtraLoc  extra[REGION_EXTRA_MAX];
} Region;
typedef struct { int32_t rx, rz; uint32_t end; } LevelRegion;  /* committed length of one region file */
struct Save {
    char      dir[SAVE_PATH_MAX];
    WorldMeta meta;
    int       readonly;               /* made by a newer build: never write */
    int       too_new;                /* set when save_open refused for that reason */
    int       unsafe;                 /* a compaction could not be committed: reopen before saving */
    uint32_t  seq;                    /* id of the next checkpoint */
    uint32_t  level_end;              /* offset just past the last valid commit in level.oww */
    int       nlv;
    LevelRegion lv[SAVE_REGION_MAX];  /* the committed state of every region */
    Region    reg[REGION_CACHE];
    uint32_t  stamp;
    Player    player;
    Inventory inv;
    int       has_player;
    int       nxtra;                  /* extra records for the next checkpoint */
    struct { int type, sy; int32_t cx, cz; uint32_t len; uint8_t data[SAVE_XTRA_LEN]; } xtra[SAVE_XTRA_MAX];
};
int  save_read_meta(const char *dir, WorldMeta *m);   /* 1 = a world.meta this build can parse */
int  save_create(Save *s, const char *dir, const WorldMeta *m);
int  save_open(Save *s, const char *dir);             /* 0 = cannot open; s->too_new says if a newer build is needed */
int  save_is_world_file(const char *name);            /* files that belong to a world folder (for copying) */
enum { SAVE_ABSENT = 0, SAVE_OK = 1, SAVE_DAMAGED = -1, SAVE_NEWER = -2 };
int  save_load_section(Save *s, int32_t cx, int sy, int32_t cz, bid_t blocks[SEC_CELLS]);
int  save_checkpoint(Save *s, World *w, const Player *p, const Inventory *inv);
/* Compaction rewrites files; call it when no further checkpoint follows in this session. */
int  save_compact(Save *s, int force);
/* records of other kinds (entities, block data, things from newer builds): type 16..254,
 * keyed by column and section; stored at the next checkpoint, kept untouched by compaction */
int  save_put_extra(Save *s, int type, int32_t cx, int sy, int32_t cz, const void *data, uint32_t len);
int  save_get_extra(Save *s, int type, int32_t cx, int sy, int32_t cz, void *out, uint32_t max);   /* length or -1 */
uint32_t ov_crc32(uint32_t crc, const void *data, size_t n);
/* hashes the low bytes of every state id, then the high bytes only if any is non-zero
 * (so worlds that use only ids < 256 keep the hash they had when blocks were one byte) */
uint32_t ov_crc32_blocks(uint32_t crc, const bid_t b[SEC_CELLS]);
/* test hook: when >= 0, file writes fail after this many bytes */
extern long save_fail_after;

/* ---- determinism self-check ---- */
uint32_t core_check(World *w);
#endif
