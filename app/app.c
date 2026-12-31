/* Menus, HUD, game loop and world management. SPDX-License-Identifier: MIT */
#include "app.h"
#include "audio.h"
#include "move.h"
#include "swing.h"
#include "body.h"
#include "font.h"
#include "pano.h"
#include "pack.h"
#include "../core/prof.h"
#include <time.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0777)
#endif

#define TITLE "VOXEL X"
#define VERSION "1.9.9"

enum { ST_TITLE, ST_PLAY, ST_NEW, ST_WORLDS, ST_IMPORT, ST_SETTINGS, ST_MESSAGE,
       ST_LOADING, ST_GAME, ST_PAUSE, ST_CRAFT, ST_REPLAYS, ST_REPLAYING, ST_SIGN,
       ST_WORLD, ST_RENAME, ST_DELETE, ST_WINFO,        /* 0.9: the world picker */
       ST_ACH,                                           /* 0.9.3: achievements */
       ST_STATS,
       ST_PROFILE, ST_TYPE,
       ST_UNLIMIT,
       ST_RULES,
       ST_SPEEDTEST,
       ST_PACKS, ST_DEAD };                              /* 1.9.7: texture packs; 2.0: the death screen */                                 /* 1.9: the speed test's results */                                     /* 1.2.3: make a Limited world Unlimited */                            /* 1.2.x: your profile; the DSi's keyboard for a name or a seed */                                       /* 0.9.7: statistics */

#define MAX_ENTRIES 96
#define PACK_FILE_MOST 96               /* 1.9.7: a pack's file name, at most */
#define FOCUS_MAX 160                   /* 0.9.2: focusable areas a screen keeps for the d-pad */
#define SLOT_RECS 96                    /* 0.9.2: inventory slots a screen keeps for drags */
typedef struct { char name[64]; uint8_t is_world, creative, old; char title[24]; uint32_t played; } Entry;   /* 0.9: title, the name in world.meta */

static struct {
    Platform p;
    World w;
    Save save;
    Sim sim;                          /* the game state: player, inventory, tick counters */
    Recorder rec;
    int recording;
    int bed_wait;                       /* 0.8.3: died with a bed: is it still there on the next tick? */
    uint8_t latch;                    /* SIM_* presses waiting for the next tick */
    int state, settings_back, msg_back;
    int frame, ms_total;
    int dirty, shown_state;           /* which canvases changed this frame (1 top, 2 bottom; 1.9: 8, only its map) */
    int readonly;                     /* world holds data from a newer build: never overwrite it */
    uint32_t seen_damaged;
    uint32_t top_sig, bot_sig, map_sig;

    /* input / widgets */
    const Input *in;
    int was_down, press_x, press_y, last_x, last_y, released;
    int focus, nbtn, prev_nbtn;
    /* 0.9.2: the d-pad finds the nearest area that way from last frame's areas; slots for drags */
    int16_t frect[FOCUS_MAX][4], pfrect[FOCUS_MAX][4];
    int focus_slot, focus_want;         /* the slot with focus this frame; a slot to focus when a screen opens, -1 none */
    int slot_n;
    struct { int16_t x, y; uint8_t n; } slot_rec[SLOT_RECS];
    int drag_owned;                     /* a slider has this press, so it is no swipe */
    Input min;                          /* the frame's input with the controller merged in */
    uint32_t pad_prev;                  /* the controller's buttons, triggers and stick directions last frame */
    int pad_on, pad_map;
    int look_rx, look_ry;               /* stick look not yet turned, in 1/1024 steps */
    uint32_t nav_dirs;                  /* a menu direction held, and for how long, for repeats */
    int nav_ms;
    int rumble_ms, rumble_lvl;
    uint8_t drop_latch;                 /* throw the held stack on the next tick */
    uint32_t pad_press;                 /* K_ bits the controller pressed this frame */

    /* menus */
    Entry ent[MAX_ENTRIES];
    int n_ent, page;
    char path[SAVE_PATH_MAX];
    char msg[3][64];
    uint32_t new_seed;
    int new_creative, new_terrain, typing_seed;     /* new_terrain: 0 = the newest, then as in terrain_list */
    int new_limited;                                /* 1.2.3: the new world is Limited (3,000 x 3,000) */
    int at_edge;                                    /* 1.2.3: held at the world's edge last tick (one toast per visit) */
    char new_name[24], new_seed_txt[12]; /* the new world's name, and its seed as typed */
    int new_field;                    /* PC: the field that takes the keys: 1 name, 2 seed, 0 none */
    char user[PLAYER_NAME_MAX];       /* the username, kept in settings.txt; "" = never set, shown as Player */
    char tbuf[24]; int type_what;     /* ST_TYPE and the profile: what is being typed */
    int pano, pano_ms, pano_fade;     /* 1.2: the scene behind the menus: how far it is (PANO_*), its clock, its fade in */
    int moving;                       /* 1.2: it moves (a setting) */
    int new_diff;                     /* 0.9.7: the New World screen's difficulty (DIFF_*) */
    uint8_t new_rules[8];             /* 1.8.3: and its World settings (RULE_*) */
    int rules_back;                   /* 1.8.3: the screen World settings goes back to */

    /* game */
    int playing, tick_acc, since_save, load_total;
    int still_ms;                                       /* 1.9: how long the player has stood still, for the DSi's autosave */
    uint32_t stalls;                                    /* 1.9: ticks the game waited for the land (the speed test counts them) */
    int stalled;                                        /* 1.9: this frame's tick waited for the land */
    uint32_t stream_us, stream_budget;                  /* 1.9: the DSi's last loading time, and the next one's budget */
    int lid_ms;                       /* 1.9.8: how long the chest's screen has waited for its lid */
    fx32 px, py, pz;                  /* position one tick ago */
    int dragging, drag_x, drag_y;
    char toast[48];
    int toast_ms, fps, quads;
    int pick, mode;                   /* items screen: slot picked up (-1 none), move mode */
    int rb_sel;                       /* the recipe picked with Other way, -1 none */
#define SEARCH_MAX 15
    char search[SEARCH_MAX + 1];      /* 0.7.6 (PC): search text, lower case; typing = the field has focus */
    int typing;

    /* settings */
    int look, invert, show_fps, view;
    int ds_view;                        /* DSi view distance in blocks: 24 or 32 (0.7.6: drawn round, was 16 or 32); 1.2.4: 0 Auto */
    int fov, bright, hand, vsync, fullscreen;   /* 0.7.4 */
    int set_tab;                        /* 0.7.6: the settings category shown */
    int worst_run, worst;               /* 0.7.4: the slowest frame in this and the last FPS count, in ms */
    int map;                            /* 0.7.5: the minimap: 0 small, 1 large, 2 off */
    int vol_master, vol_music, vol_fx;  /* 0.9.1: 0..100 each */
    int vol_amb;                        /* 1.7.6: the surroundings, 0..100 */
    uint32_t ach;                       /* 0.9.3: achievements earned (bit per ACH_*), kept in settings.txt for every world */
    Stats stats, stats_all;             /* 0.9.7: this world's statistics (stats.txt in its folder) and every world's (data folder) */
    int stat_tab, stat_all, stat_page;  /* 0.9.7: the Statistics screen's tab, which set it shows, its page */
    int pad_look, pad_invert, pad_rumble;   /* 0.9.2 (PC): stick look speed 1..5, invert it, vibration */
    int sign_caps;                      /* 0.8: the DSi sign keyboard shows capitals */
    int cam;                            /* 1.9.8: VIEW_*: where the camera is */
    int zoom_on, zoomed;                /* 0.7.5: the DSi's Zoom button is on; zoomed this frame (PC: C held) */
    int spy;                            /* 1.3: looking through a spyglass this frame (use held with one in hand) */
    char rp_name[64];                   /* 0.7.5: the world whose replay is being checked */
    char wfolder[64];                   /* 0.9: the world picked in the worlds list */
    WorldInfo winfo;
    int keys[KA_COUNT];                 /* 0.9 (PC): the key bound to each action */
    int autojump, toggle_sneak, bobbing;   /* 0.9.4: settings */
    int toggle_sprint, sprint_on;       /* 1.1: toggle sprint (a setting), and whether it is toggled on now */
    int load_map;                       /* 0.9.5: the loading map (setting) */
    int particles;                      /* 0.9.6 (PC): FX_ALL, FX_FEWER or FX_OFF (setting); the DSi has its own few */
    int clouds;                         /* 0.9.6: 0 off, 1 flat, 2 3D (setting, PC) */
    int smooth;                         /* 0.9.7: smooth lighting (setting, PC; the DSi draws flat) */
    int grass_steps;                    /* 1.9.8: grass that carries on down a step (setting) */
    int mipmaps;                        /* 1.3.2: smooth far textures (setting, PC): mipmaps, so far land doesn't shimmer */
    int plants_near;                    /* 1.9.2: Small plants (setting): 0 Far, 1 Near */
    int steady;                         /* 1.9.3: Frame pace (setting, DSi): 0 Free, 1 Steady */
    int most_fps;                       /* 1.9.4: Most frames (setting, PC): 60, 120, 144 or Free */
    int calm;                           /* 1.9.5: Far pictures (setting, DSi): 0 Sharp, 1 Calm */
    char pack_file[PACK_FILE_MOST];     /* 1.9.7: the texture pack in use, its file or folder in packs/; "" for the game's own looks */
    int old_way;                        /* 1.9: the speed test's second run: the DSi as 1.8 did it, to compare */
    int sneak_on;                       /* 0.9.4: sneaking, with toggle sneak on */
    int sprint_latch, up_ms;            /* 0.9.4: sprinting asked for (kept while going forward); ms since forward was last pressed */
    int sel_was, sel_combo;             /* 0.9.4 (DSi): SELECT is held; it was used with the d-pad's up to sprint, so no fly */
    struct {                            /* 2.0: the death screen: what got you, where it was, and where your things are */
        int on, ms, how;                /* on: it comes at this frame's end; how: DEAD_* */
        fx32 x, y, z;                   /* your feet, where you fell */
        int32_t gx, gy, gz;             /* the grave, or where the things fell */
        int land;                       /* the DSi: columns home still lacked when the screen came */
        char what[32];
    } dead;
    int frame_ms, away;                 /* 2.0: this frame's length; Input.away (PC) */
    int see_cake;                       /* 2.0: a cake is aimed at: the food bar shows what a slice adds */
    int bar[4], bar_trail, bars_on;     /* 1.9.8 (PC): the bars as shown, 256ths of a point, easing to what they are; the hit's pale trail */
    int asleep, wake_ms;                /* 1.9.8: the night passing: this frame shows it; and the eyes opening after it */
    int32_t sky_y;                      /* 1.9.8: how high the sleeper's view of the sky is taken from */
    int fov_kick;                       /* 0.9.4 (PC): 0..100, the field of view widening while sprinting */
    item_t pick_item;                   /* 0.9.4 (creative): put this in the hotbar on the next tick */
    fx32 bob_walk, bob_was;             /* 0.9.4: distance walked on the ground for view bobbing, now and a tick ago */
    int bob_amp;                        /* 0..4096, how much it bobs (it fades in and out) */
    int sneak_now;                      /* 0.9.4: the last tick sneaked on the ground or a ladder: the eye dips */
    int bind_wait, swallow;             /* 0.9: waiting for a key for action bind_wait - 1; a click bound it, so its release is no tap */
    char bind_note[48];
    int rain_lvl, thunder_lvl;          /* 0.9: 0..100, following the weather a step a tick, so it fades over 5 s as in Beta */
    /* 0.9: notes floating up from note blocks and jukeboxes: where, which pitch, and the tick each began (0 = none) */
    NotePlay note_from[NOTE_SHOW];
    uint32_t note_tick[NOTE_SHOW];
    int note_next;
} A;
static ReplayRun *rp_run;               /* 0.7.5: Check replay, a few ticks a frame (1.2.4: from malloc while it runs) */
static MapStore maps;                   /* 0.8.3: held maps, about 66 KB: MAP_CACHE in memory, the rest on the card */
static void held_map_tick(void);

/* 1.3: the pictures the menus draw from, in one block from malloc (about 270 KB, and more with every block): as fixed
 * arrays they sat in the DSi program, which has a size limit (see the guide) */
static uint16_t (*tex_px)[256], (*item_px)[256];

/* ---------------------------------------------------------------- drawing */
static void fill(Canvas *c, int x, int y, int w, int h, uint16_t col)
{
    int i, j;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > c->w) w = c->w - x;
    if (y + h > c->h) h = c->h - y;
    if (w <= 0) return;
    for (j = 0; j < h; j++) {
        uint16_t *p = c->px + (y + j) * c->w + x;
        int n = w;
        if (n >= 8) {                                 /* 1.9: two pixels a store, which the DSi does in one go */
            uint32_t two = col | (uint32_t)col << 16, *q;
            if ((uintptr_t)p & 2) { *p++ = col; n--; }
            for (q = (uint32_t *)(void *)p, i = n >> 1; i > 0; i--) *q++ = two;
            p += n & ~1;
            n &= 1;
        }
        for (i = 0; i < n; i++) p[i] = col;
    }
}

static void glyph(Canvas *c, int x, int y, int ch, uint16_t col, int s)
{
    int r, b;
    if (ch < 32 || ch > 126) ch = '?';
    if (s == 1 && x >= 0 && y >= 0 && x + 6 <= c->w && y + 10 <= c->h) {   /* 1.2.4: the usual case, written straight in
                                                         * (it was a fill() call for each pixel: a third of a HUD redraw) */
        uint16_t *p = c->px + y * c->w + x;
        for (r = 0; r < 10; r++, p += c->w) {
            unsigned m = FONT6X10[ch - 32][r];
            if (!m) continue;
            if (m & 0x20) p[0] = col;
            if (m & 0x10) p[1] = col;
            if (m & 0x08) p[2] = col;
            if (m & 0x04) p[3] = col;
            if (m & 0x02) p[4] = col;
            if (m & 0x01) p[5] = col;
        }
        return;
    }
    for (r = 0; r < 10; r++) for (b = 0; b < 6; b++)
        if (FONT6X10[ch - 32][r] & (0x20 >> b)) fill(c, x + b * s, y + r * s, s, s, col);
}

static int text_w(const char *t, int s) { return (int)strlen(t) * 6 * s; }

/* 0.9.4: for the tests: text that ran off its screen (the DSi's screens are 256 x 192), counted, and the last one */
static int clip_n;
static char clip_last[64];
static void text(Canvas *c, int x, int y, const char *t, uint16_t col, int s)
{
    if (x < 0 || y < 0 || x + text_w(t, s) > c->w || y + 10 * s > c->h) { clip_n++; snprintf(clip_last, sizeof(clip_last), "%s", t); }
    for (; *t; t++, x += 6 * s) {
        glyph(c, x + s, y + s, (unsigned char)*t, COL(3, 3, 3), s);
        glyph(c, x, y, (unsigned char)*t, col, s);
    }
}
static void centred(Canvas *c, int y, const char *t, uint16_t col, int s)
{
    text(c, (c->w - text_w(t, s)) / 2, y, t, col, s);
}

static void icon(Canvas *c, int x, int y, int tex, int dim)
{
    int i, j;
    for (j = 0; j < 16; j++) for (i = 0; i < 16; i++) {
        uint16_t p = tex_px[tex][j * 16 + i];
        if (!(p & 0x8000) || x + i < 0 || y + j < 0 || x + i >= c->w || y + j >= c->h) continue;
        if (dim) p = (uint16_t)(0x8000 | ((p >> 1) & 0x3DEF));
        c->px[(y + j) * c->w + x + i] = p;
    }
}

static const char *item_name(item_t it)
{
    const ItemInfo *t = it ? item_info(it) : NULL;
    return t ? t->name : "Empty hand";
}

/* ---- 0.7.3: blocks drawn as small 3D shapes, as in Beta's inventory. Each pixel looks along the
 * view (1,1,1) into the block's boxes; the first face it meets gives the texel, shaded per side.
 * Slabs and stairs keep their shape; a door is both halves side by side in a door's outline;
 * plants, torches, wire, levers and buttons stay flat pictures. Built once per block. */
static uint16_t (*blk_px)[256];                     /* 1.3: in the same block as tex_px */
static uint8_t blk_kind[B_COUNT];                  /* 0 not built yet, 1 flat picture, 2 drawn here */
static uint8_t blk_sharp[B_COUNT];                 /* 1.3.2: the PC can draw it sharp (app_icon_geom gives its shape) */

static uint16_t shade_px(uint16_t p, int k)        /* k in 32nds */
{
    int r = (p & 31) * k / 32, g = ((p >> 5) & 31) * k / 32, b = ((p >> 10) & 31) * k / 32;
    return (uint16_t)(0x8000 | (b << 10) | (g << 5) | r);
}

/* 1.3.2: what build_block_icon draws, for the PC's sharp icons too */
int app_icon_geom(int b, IconGeom *g)
{
    const BlockInfo *bi = &BLOCKS[b];
    int shape = bi->shape;
    memset(g, 0, sizeof(*g));
    if (b <= B_AIR || b >= B_COUNT || b == B_REPEATER || bi->liquid) return ICON_FLAT;
    g->tex_top = bi->tex[2]; g->tex_x = bi->tex[0]; g->tex_z = bi->tex[4]; g->unit = 4;
    if (IS_DOOR(b)) {                              /* a door: its lower and upper halves, one above the other */
        int s;
        g->tex_top = bi->tex[4]; g->tex2 = bi->tex[4];
        for (s = B_COUNT; s < STATE_COUNT; s++)
            if (state_base((bid_t)s) == b && BLOCKS[s].tex[4] != bi->tex[4]) { g->tex_top = BLOCKS[s].tex[4]; break; }
        return g->kind = ICON_DOOR;
    }
    if (IS_SIGN_POST(b)) return g->kind = ICON_SIGN;
    if (b == B_LEVER) return ICON_FLAT;            /* drawn by hand in build_block_icon: a picture */
    if (IS_BUTTON(b)) {                            /* a small button, not its whole texture */
        static const uint8_t SMALL[1][6] = { { 1, 1, 1, 3, 2, 3 } };
        g->n = 1; g->box = SMALL;
        return g->kind = ICON_BOXES;
    }
    if (shape == SHAPE_CHEST) {                    /* 2.0: smaller than a block, its latch in the picture */
        static const uint8_t CHEST[1][6] = { { 1, 0, 1, 15, 14, 15 } };
        g->n = 1; g->box = CHEST; g->unit = 16;
        return g->kind = ICON_BOXES;
    }
    if (shape == SHAPE_FENCE) {                    /* 0.8: a post with its rails running left and right */
        static const uint8_t FENCE[3][6] = { { 1, 0, 1, 3, 4, 3 }, { 0, 1, 1, 4, 2, 3 }, { 0, 3, 1, 4, 4, 3 } };
        g->n = 3; g->box = FENCE;
        return g->kind = ICON_BOXES;
    }
    if (shape == SHAPE_WALL) {                     /* 1.4: a post with its arm running left and right */
        static const uint8_t WALL[2][6] = { { 1, 0, 1, 3, 4, 3 }, { 0, 0, 1, 4, 3, 3 } };
        g->n = 2; g->box = WALL;
        return g->kind = ICON_BOXES;
    }
    if (shape == SHAPE_GATE_X) {                   /* 1.4: a gate's frame, shut */
        static const uint8_t GATE[4][6] = { { 0, 1, 1, 1, 4, 3 }, { 3, 1, 1, 4, 4, 3 }, { 1, 1, 1, 3, 2, 3 }, { 1, 3, 1, 3, 4, 3 } };
        g->n = 4; g->box = GATE;
        return g->kind = ICON_BOXES;
    }
    if (shape >= SHAPE_STAIRS_N && shape <= SHAPE_STAIRS_W) shape = SHAPE_STAIRS_N;   /* steps toward the viewer */
    else if (shape == SHAPE_SLAB_HIGH) shape = SHAPE_SLAB_LOW;
    else if (shape != SHAPE_CUBE && shape != SHAPE_SLAB_LOW && shape != SHAPE_LAYER
             && shape != SHAPE_PLATE && shape != SHAPE_BLOCK) return ICON_FLAT;
    g->n = SHAPES[shape].n; g->box = SHAPES[shape].box;
    return g->kind = ICON_BOXES;
}

static void build_block_icon(int b)
{
    const BlockInfo *bi = &BLOCKS[b];
    int sx, sy, k, nbox = 0;
    const uint8_t (*boxes)[6] = NULL;
    uint16_t *out = blk_px[b];
    IconGeom g;
    blk_kind[b] = 1;
    if (b == B_REPEATER || bi->liquid) return;
    memset(out, 0, sizeof(blk_px[b]));
    blk_sharp[b] = (uint8_t)(app_icon_geom(b, &g) != ICON_FLAT);
    if (g.kind == ICON_DOOR) {
        for (sy = 0; sy < 16; sy++) for (sx = 0; sx < 8; sx++) {
            uint16_t p = tex_px[sy < 8 ? g.tex_top : g.tex2][(sy & 7) * 2 * 16 + sx * 2];
            out[sy * 16 + 4 + sx] = p;
        }
        blk_kind[b] = 2;
        return;
    }
    if (IS_SIGN_POST(b)) {                         /* 0.8: a board on a post */
        int ts = BLOCKS[b].tex[4];
        for (sy = 1; sy < 16; sy++) for (sx = 1; sx < 15; sx++) {
            uint16_t p = tex_px[ts][sy * 16 + sx];
            if (sy <= 9) out[sy * 16 + sx] = (sy == 1 || sy == 9 || sx == 1 || sx == 14) ? shade_px(p, 22) : p;
            else if (sx == 7 || sx == 8) out[sy * 16 + sx] = shade_px(tex_px[T_LOG_SIDE][sy * 16 + sx], sx == 8 ? 20 : 26);
        }
        for (sx = 4; sx < 12; sx += 1) if (sx != 7 && sx != 11) {   /* a few lines of writing */
            out[4 * 16 + sx] = shade_px(tex_px[ts][4 * 16 + sx], 10);
            if (sx < 10) out[6 * 16 + sx] = shade_px(tex_px[ts][6 * 16 + sx], 10);
        }
        blk_kind[b] = 2;
        return;
    }
    if (b == B_LEVER) {                            /* a stick leaning out of a cobble foot */
        for (sy = 2; sy < 12; sy++) for (sx = 0; sx < 2; sx++)
            out[sy * 16 + 12 - (sy + 1) / 2 + sx] = shade_px(tex_px[T_LOG_SIDE][sy * 16 + 4 + sx], sy < 4 ? 32 : sx ? 22 : 28);
        for (sy = 11; sy < 15; sy++) for (sx = 3; sx < 12; sx++) out[sy * 16 + sx] = shade_px(tex_px[BLOCKS[B_COBBLE].tex[0]][sy * 16 + sx], sy == 11 ? 32 : sy == 14 ? 18 : 25);
        blk_kind[b] = 2;
        return;
    }
    if (g.kind != ICON_BOXES) return;
    nbox = g.n; boxes = g.box;
    for (sy = 0; sy < 16; sy++) for (sx = 0; sx < 16; sx++) {
        /* where this pixel's ray crosses y = 0, in 1024ths of a block */
        int a = (2 * sx + 1 - 16) * 64, c = (2 * sy + 1 - 16) * 128;
        int p0[3], best_t = -(1 << 30), best_f = -1, best_box = 0;
        p0[0] = (a + c) / 2; p0[1] = 0; p0[2] = (c - a) / 2;
        for (k = 0; k < nbox; k++) {
            const uint8_t *bx = boxes[k];
            int tmin = -(1 << 30), tmax = 1 << 30, f = 0, ax;
            for (ax = 0; ax < 3; ax++) {
                int lo = bx[ax] * (1024 / g.unit) - p0[ax], hi = bx[ax + 3] * (1024 / g.unit) - p0[ax];
                if (lo > tmin) tmin = lo;
                if (hi < tmax) { tmax = hi; f = ax; }
            }
            if (tmin < tmax && tmax > best_t) { best_t = tmax; best_f = f; best_box = k; }
        }
        (void)best_box;
        if (best_f >= 0) {
            int hx = p0[0] + best_t, hy = best_t, hz = p0[2] + best_t, u, v, t;
            uint16_t p;
            if (best_f == 1) { u = hx; v = hz; t = bi->tex[2]; }                 /* top */
            else if (best_f == 0) { u = 1024 - hz; v = 1024 - hy; t = bi->tex[0]; }   /* +x: the right side */
            else { u = hx; v = 1024 - hy; t = bi->tex[4]; }                     /* +z: the left side */
            u = u * 16 / 1024; v = v * 16 / 1024;
            u = u < 0 ? 0 : u > 15 ? 15 : u;
            v = v < 0 ? 0 : v > 15 ? 15 : v;
            if (bi->shape == SHAPE_CHEST) {              /* 2.0: its corner irons are only specks this small: plain boards */
                if (u == 2 || u == 3) u = 4; else if (u == 12 || u == 13) u = 11;
                if (best_f == 1) { if (v == 2 || v == 3) v = 4; else if (v == 12 || v == 13) v = 11; }
            }
            p = tex_px[t][v * 16 + u];
            if (p & 0x8000) out[sy * 16 + sx] = shade_px(p, best_f == 1 ? 32 : best_f == 2 ? 26 : 20);
        }
    }
    blk_kind[b] = 2;
}

/* 1.3.2: the sharp icons drawn this frame (PC) */
#define SHARP_MAX 320
static AppIcon *sharp;
static uint16_t (*sharp_under)[256];
static int n_sharp, sharp_on;
void app_sharp_icons(int on)
{
    if (on && !sharp) {
        sharp = (AppIcon *)malloc(sizeof(AppIcon) * SHARP_MAX);
        sharp_under = (uint16_t (*)[256])malloc(sizeof(*sharp_under) * SHARP_MAX);
        if (!sharp || !sharp_under) { free(sharp); free(sharp_under); sharp = NULL; sharp_under = NULL; on = 0; }
    }
    sharp_on = on;
    n_sharp = 0;
}
int app_icons(const AppIcon **list, const uint16_t (**under)[256])
{
    *list = sharp;
    *under = (const uint16_t (*)[256])sharp_under;
    return sharp_on ? n_sharp : 0;
}

static void item_icon_at(Canvas *c, int x, int y, item_t it, int dim)
{
    int t = item_icon_tex(it), i, j;
    if (it > B_AIR && it < B_COUNT) {
        if (!blk_kind[it]) build_block_icon(it);
        if (blk_kind[it] == 2 && sharp_on && n_sharp < SHARP_MAX && blk_sharp[it]) {   /* 1.3.2: the screen draws it */
            AppIcon *e = &sharp[n_sharp];
            uint16_t *u = sharp_under[n_sharp++];
            e->x = (int16_t)x; e->y = (int16_t)y; e->item = (uint16_t)it; e->dim = (uint8_t)dim;
            for (j = 0; j < 16; j++) for (i = 0; i < 16; i++)
                u[j * 16 + i] = x + i < 0 || y + j < 0 || x + i >= c->w || y + j >= c->h ? 0 : c->px[(y + j) * c->w + x + i];
            return;
        }
        if (blk_kind[it] == 2) {
            for (j = 0; j < 16; j++) for (i = 0; i < 16; i++) {
                uint16_t p = blk_px[it][j * 16 + i];
                if (!(p & 0x8000) || x + i < 0 || y + j < 0 || x + i >= c->w || y + j >= c->h) continue;
                if (dim) p = (uint16_t)(0x8000 | ((p >> 1) & 0x3DEF));
                c->px[(y + j) * c->w + x + i] = p;
            }
            return;
        }
    }
    if (t >= 0) { icon(c, x, y, t, dim); return; }
    if (it < I_STICK || it >= I_END) return;
    for (j = 0; j < 16; j++) for (i = 0; i < 16; i++) {
        uint16_t p = item_px[it - I_STICK][j * 16 + i];
        if (!(p & 0x8000) || x + i < 0 || y + j < 0 || x + i >= c->w || y + j >= c->h) continue;
        if (dim) p = (uint16_t)(0x8000 | ((p >> 1) & 0x3DEF));
        c->px[(y + j) * c->w + x + i] = p;
    }
}

/* 1.6.4: a slot's picture: a worn-out tool shows as its stub */
static void slot_icon_at(Canvas *c, int x, int y, const Slot *k)
{
    static item_t last;
    static uint32_t rev;
    static uint16_t px[256];
    int i, j;
    int st = copper_stage(k);                           /* 1.9.8: copper armor part way green */
    static int last_st;
    if (!SLOT_WORN(k) && !st) { item_icon_at(c, x, y, k->item, 0); return; }
    if (SLOT_WORN(k)) st = -1;
    if (k->item != last || st != last_st || rev != pack_rev()) {
        if (st < 0) pack_stub(k->item, px); else pack_armor(k->item, st, px);
        last = k->item; last_st = st; rev = pack_rev();
    }
    for (j = 0; j < 16; j++) for (i = 0; i < 16; i++) {
        uint16_t p = px[j * 16 + i];
        if ((p & 0x8000) && x + i >= 0 && y + j >= 0 && x + i < c->w && y + j < c->h) c->px[(y + j) * c->w + x + i] = p;
    }
}

/* an item stack in a box of size sz (18 or 20), with its count and, for a worn tool, how much is left */
static void draw_slot(Canvas *c, int x, int y, int sz, const Slot *k, int hi, int counts)
{
    fill(c, x, y, sz, sz, hi ? COL(31, 31, 31) : COL(4, 4, 4));
    fill(c, x + 1 + hi, y + 1 + hi, sz - 2 - 2 * hi, sz - 2 - 2 * hi, COL(10, 10, 11));
    if (!k || !k->count) return;
    slot_icon_at(c, x + (sz - 16) / 2, y + (sz - 16) / 2, k);
    if (counts && k->count > 1) {
        char n[8];
        snprintf(n, sizeof(n), "%d", k->count);
        text(c, x + sz - 1 - text_w(n, 1), y + sz - 10, n, COL(31, 31, 31), 1);
    }
    if (k->used) {
        const ItemInfo *t = item_info(k->item);
        if (t && t->uses) {
            int left = (t->uses - k->used) * (sz - 4) / t->uses;
            fill(c, x + 2, y + sz - 3, sz - 4, 2, COL(2, 2, 2));
            fill(c, x + 2, y + sz - 3, left, 2, left * 3 > sz ? COL(8, 28, 8) : COL(30, 8, 4));
        }
    }
}

/* 1.2: behind menus with no scene: one quiet colour */
static void backdrop_plain(Canvas *c) { fill(c, 0, 0, c->w, c->h, MENU_SLATE); }

/* 1.2: words that lie straight on the scene get a dark plate, so they read over anything */
static void label_at(Canvas *c, int x, int y, const char *t, uint16_t col)
{
    if (!t[0]) return;
    fill(c, x - 4, y - 2, text_w(t, 1) + 8, 14, COL(4, 4, 5));
    text(c, x, y, t, col, 1);
}
static void label(Canvas *c, int y, const char *t, uint16_t col) { label_at(c, (c->w - text_w(t, 1)) / 2, y, t, col); }
static void pano_drop(void);
#define NO_TOP (-32768)                     /* 1.6.2: no block in the column (heights below 0 are real now) */
#define WAKE_MS 500                         /* 1.9.8: the eyes open on the morning */
#define MENU_VEIL 88                    /* how dark the scene behind a PC menu is, of 256 */

/* ---------------------------------------------------------------- widgets */
static void set_state(int s)
{
    A.state = s;
    A.focus = 0;
    A.prev_nbtn = 0;
    A.released = 0;
}

static int inside(int px, int py, int x, int y, int w, int h)
{
    return px >= x && px < x + w && py >= y && py < y + h;
}

/* 0.9.2: a tap on an area: pressed in it and let go in it, or let go within 5 pixels of where it went down (a
 * stylus often slips a little as it lifts, which near an edge landed in the next slot or on nothing) */
static int tapped(int x, int y, int w, int h)
{
    int dx = A.last_x - A.press_x, dy = A.last_y - A.press_y;
    if (!inside(A.press_x, A.press_y, x, y, w, h)) return 0;
    return inside(A.last_x, A.last_y, x, y, w, h) || dx * dx + dy * dy <= 25;
}

/* 0.7.6: one tappable or focusable area. d-pad focus and taps work as for every button: it counts
 * when it is tapped, or OK is pressed while it has focus. 0.9.2: kept for the d-pad's next move */
static int hit_area(int x, int y, int w, int h, int *focused)
{
    int id = A.nbtn++;
    if (id < FOCUS_MAX) {
        A.frect[id][0] = (int16_t)x; A.frect[id][1] = (int16_t)y;
        A.frect[id][2] = (int16_t)w; A.frect[id][3] = (int16_t)h;
    }
    if (A.in->ptr_moved && inside(A.in->ptr_x, A.in->ptr_y, x, y, w, h)) A.focus = id;
    *focused = A.focus == id;
    if (A.released && tapped(x, y, w, h)) {
        A.released = 0;
        return 1;
    }
    if (*focused && (A.in->pressed & K_OK)) return 1;
    return 0;
}

/* 0.9.2: how far apart two spans are, 0 when they overlap or touch */
static int span_gap(int a, int aw, int b, int bw)
{
    int lo = a > b ? a : b, hi = a + aw < b + bw ? a + aw : b + bw;
    return lo > hi ? lo - hi : 0;
}

/* 0.9.2: the d-pad (and a controller's, and the DSi's): the nearest area that way from area from, among last
 * frame's, lined up with it if one is; with nothing that way, round to the far side (the top for down) */
static int focus_step(int from, int dx, int dy)
{
    const int16_t *c = A.pfrect[from];
    int n = A.prev_nbtn < FOCUS_MAX ? A.prev_nbtn : FOCUS_MAX, i, best = -1, bs = 0, wrap;
    int ccx = c[0] + c[2] / 2, ccy = c[1] + c[3] / 2;
    for (wrap = 0; wrap < 2 && best < 0; wrap++)
        for (i = 0; i < n; i++) {
            const int16_t *r = A.pfrect[i];
            int cx = r[0] + r[2] / 2, cy = r[1] + r[3] / 2, s;
            int along = dx ? (cx - ccx) * dx : (cy - ccy) * dy;
            int gap = dx ? span_gap(r[1], r[3], c[1], c[3]) : span_gap(r[0], r[2], c[0], c[2]);
            int off = dx ? cy - ccy : cx - ccx;
            if (i == from || r[2] <= 0 || r[3] <= 0) continue;
            if (off < 0) off = -off;
            if (!wrap) {
                if (along <= 2) continue;
                s = along * 2 + gap * 8 + off / 4;
            } else s = gap * 4096 + along;
            if (best < 0 || s < bs) { best = i; bs = s; }
        }
    return best < 0 ? from : best;
}

/* 0.7.6: flat buttons, as on Bedrock: a solid face with a darker bottom edge and a thin dark outline.
 * Focus lightens the face and turns the outline white; lit (a chosen tab or value) is green */
static void button_face(Canvas *c, int x, int y, int w, int h, const char *label, int on, int lit)
{
    uint16_t face = lit ? (on ? COL(12, 24, 10) : COL(9, 20, 8)) : (on ? COL(18, 18, 19) : COL(13, 13, 14));
    uint16_t edge = lit ? (on ? COL(6, 14, 5) : COL(4, 11, 4)) : (on ? COL(10, 10, 11) : COL(7, 7, 8));
    uint16_t ink = on ? COL(31, 31, 22) : COL(30, 30, 30);
    int fh = h - 3;                                    /* the face, above the bottom edge */
    fill(c, x, y, w, h, on ? COL(31, 31, 31) : COL(1, 1, 1));
    fill(c, x + 1, y + 1, w - 2, h - 2, edge);
    fill(c, x + 1, y + 1, w - 2, fh - 1, face);
    if (text_w(label, 1) > w - 4 && h >= 20 && strlen(label) < 128) {   /* 0.7: too wide, so two lines, split at a space */
        char a[128];
        size_t len = strlen(label), cut = 0, k;
        for (k = 1; k < len; k++)
            if (label[k] == ' ' && (int)k * 6 <= w - 4 && (!cut || label[k + 1] == '+' || label[cut + 1] != '+')) cut = k;
        if (cut) {
            memcpy(a, label, cut); a[cut] = 0;
            text(c, x + (w - text_w(a, 1)) / 2, y + 1, a, ink, 1);
            text(c, x + (w - text_w(label + cut + 1, 1)) / 2, y + h / 2, label + cut + 1, ink, 1);
        }
    } else
    text(c, x + (w - text_w(label, 1)) / 2, y + (fh - 10 + 1) / 2, label, ink, 1);
}

static int button_lit(Canvas *c, int x, int y, int w, int h, const char *label, int lit)
{
    int on, hit = hit_area(x, y, w, h, &on);
    button_face(c, x, y, w, h, label, on, lit);
    if (hit) sound_click();                         /* 0.9.1 */
    return hit;
}

static int button(Canvas *c, int x, int y, int w, int h, const char *label)
{
    return button_lit(c, x, y, w, h, label, 0);
}

/* 1.9: a button that is already on the screen as it should be: only its tap */
static int button_hit(int x, int y, int w, int h)
{
    int on, hit = hit_area(x, y, w, h, &on);
    if (hit) sound_click();
    return hit;
}

/* 0.9.2: a small button whose tap area is bigger than its face (w by h around it), for the stylus */
static int small_button(Canvas *c, int x, int y, int w, int h, int hx, int hy, int hw, int hh, const char *label)
{
    int on, hit = hit_area(hx, hy, hw, hh, &on);
    button_face(c, x, y, w, h, label, on, 0);
    if (hit) sound_click();
    return hit;
}

/* 0.9.2: a drag across an area, let go: 1 for up (or left, if across counts), on to what follows; -1 for down or
 * right; else 0. Lists page with it, so a stylus can scroll them */
static int swipe(int x, int y, int w, int h, int across)
{
    int dx = A.last_x - A.press_x, dy = A.last_y - A.press_y, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, d;
    if (!A.released || A.drag_owned || A.swallow || !inside(A.press_x, A.press_y, x, y, w, h)) return 0;
    if (ay >= 20 && ay > ax) d = dy;
    else if (across && ax >= 20 && ax > ay) d = dx;
    else return 0;
    A.released = 0;
    return d < 0 ? 1 : -1;
}

static void message(int back, const char *a, const char *b, const char *c)
{
    snprintf(A.msg[0], sizeof(A.msg[0]), "%s", a);
    snprintf(A.msg[1], sizeof(A.msg[1]), "%s", b);
    snprintf(A.msg[2], sizeof(A.msg[2]), "%s", c);
    A.msg_back = back;
    set_state(ST_MESSAGE);
}

/* any block changed in this world, saved or not yet saved? */
static int world_has_edits(void)
{
    int i;
    for (i = 0; i < A.save.nlv; i++) if (A.save.lv[i].end) return 1;
    for (i = 0; i < A.w.dim * A.w.dim; i++) if (A.w.cols[i].loaded && A.w.cols[i].unsaved) return 1;
    return 0;
}

static void toast(const char *t)
{
    snprintf(A.toast, sizeof(A.toast), "%s", t);
    A.toast_ms = 2000;
}

/* ---------------------------------------------------------------- files */
static void path_join(char *out, size_t n, const char *a, const char *b)
{
    size_t l = strlen(a);
    snprintf(out, n, "%s%s%s", a, (l && a[l - 1] == '/') ? "" : "/", b);
}
static void saves_dir(char *out, size_t n) { path_join(out, n, A.p.data_dir, "saves"); }

static int is_dir(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static int cmp_entry(const void *a, const void *b)
{
    const Entry *x = (const Entry *)a, *y = (const Entry *)b;
    if (x->is_world != y->is_world) return y->is_world - x->is_world;
    if (x->played != y->played) return x->played < y->played ? 1 : -1;   /* newest first */
    return strcmp(x->name, y->name);
}

/* fill the entry list from a folder. worlds_only hides ordinary folders */
static void list_dir(const char *dir, int worlds_only)
{
    DIR *d;
    struct dirent *e;
    A.n_ent = 0;
    A.page = 0;
    if (!dir[0]) {                                        /* Windows drive list */
        unsigned m = A.p.drives ? A.p.drives() : 0;
        int i;
        for (i = 0; i < 26; i++) if (m & (1u << i)) {
            Entry *t = &A.ent[A.n_ent++];
            memset(t, 0, sizeof(*t));
            snprintf(t->name, sizeof(t->name), "%c:", 'A' + i);
        }
        return;
    }
    d = opendir(dir);
    if (!d) return;
    while (A.n_ent < MAX_ENTRIES && (e = readdir(d)) != NULL) {
        char full[SAVE_PATH_MAX];
        WorldMeta m;
        Entry *t = &A.ent[A.n_ent];
        if (e->d_name[0] == '.' || strlen(e->d_name) >= sizeof(t->name)) continue;
        path_join(full, sizeof(full), dir, e->d_name);
        if (!is_dir(full)) continue;
        memset(t, 0, sizeof(*t));
        memcpy(t->name, e->d_name, strlen(e->d_name));   /* length checked above */
        if (save_read_meta(full, &m)) {
            t->is_world = 1; t->creative = m.creative; t->old = m.data_version < DATA_OLDEST;
            {
                char lv[SAVE_PATH_MAX];
                struct stat st;
                path_join(lv, sizeof(lv), full, "level.oww");
                if (!stat(lv, &st)) t->played = (uint32_t)st.st_mtime;
            }
            snprintf(t->title, sizeof(t->title), "%s", m.name[0] ? m.name : t->name);   /* 0.9 */
        }
        if (worlds_only && !t->is_world) continue;
        A.n_ent++;
    }
    closedir(d);
    qsort(A.ent, (size_t)A.n_ent, sizeof(Entry), cmp_entry);
}

static int copy_file(const char *from, const char *to)
{
    static uint8_t buf[2048];
    FILE *in = fopen(from, "rb"), *out;
    size_t n;
    int ok = 1;
    if (!in) return -1;                                   /* absent */
    out = fopen(to, "wb");
    if (!out) { fclose(in); return 0; }
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
        if (fwrite(buf, 1, n, out) != n) { ok = 0; break; }
    if (ferror(in)) ok = 0;
    fclose(in);
    if (fclose(out)) ok = 0;
    return ok;
}

/* removes the files of a world folder that this build knows, then the folder if it is empty */
static void remove_world_files(const char *dir)
{
    char path[SAVE_PATH_MAX];
    DIR *d = opendir(dir);
    struct dirent *e;
    while (d && (e = readdir(d)) != NULL) {
        if (!save_is_world_file(e->d_name)) continue;
        path_join(path, sizeof(path), dir, e->d_name);
        remove(path);
    }
    if (d) closedir(d);
    rmdir(dir);
}

static void import_world(const char *src)
{
    char root[SAVE_PATH_MAX], dst[SAVE_PATH_MAX], a[SAVE_PATH_MAX], b[SAVE_PATH_MAX], name[40];
    const char *base = src, *p;
    WorldMeta m;
    DIR *d;
    struct dirent *e;
    int i, n = 1, ok = 1, copied = 0;
    if (!save_read_meta(src, &m)) {
        message(ST_PLAY, "That folder is not a world", "this version can open.", "");
        return;
    }
    for (p = src; *p; p++) if ((*p == '/' || *p == '\\') && p[1]) base = p + 1;
    saves_dir(root, sizeof(root));
    MKDIR(root);
    snprintf(name, sizeof(name), "%.24s", base);
    for (i = 0; name[i]; i++) if (strchr("/\\:*?\"<>|", name[i])) name[i] = 0;
    if (!name[0]) strcpy(name, "imported");
    path_join(dst, sizeof(dst), root, name);
    while (is_dir(dst) && n < 100) {
        char alt[64];
        snprintf(alt, sizeof(alt), "%s-%d", name, ++n);
        path_join(dst, sizeof(dst), root, alt);
    }
    if (MKDIR(dst)) { message(ST_PLAY, "Could not create the folder", "Is the card full?", ""); return; }
    /* a world is world.meta, level.oww and one r.<x>.<z>.orr per region, plus any .tmp/.bak
     * left by an interrupted compaction (save_open settles those in the copy) */
    for (i = 0; ok && i < 2; i++) {                     /* 1.9.8: world.meta last, so a copy cut short isn't in the list as a whole world */
        d = opendir(src);
        if (!d) ok = 0;
        while (ok && (e = readdir(d)) != NULL) {
            if (!save_is_world_file(e->d_name) || (strncmp(e->d_name, "world.", 6) == 0) != (i == 1)) continue;
            path_join(a, sizeof(a), src, e->d_name);
            path_join(b, sizeof(b), dst, e->d_name);
            if (copy_file(a, b) <= 0) ok = 0;
            else copied++;
        }
        if (d) closedir(d);
    }
    if (!ok || !copied) {
        remove_world_files(dst);
        message(ST_PLAY, "Copy failed.", "Is the card full?", "");
        return;
    }
    message(ST_PLAY, "World imported:", m.name, "It is now in your worlds.");
}

/* ---- 0.9: the world picker: info, rename and delete, on any saves folder (the tests use their own) */
int app_world_folder_ok(const char *f)
{
    return f[0] && f[0] != '.' && strlen(f) < 64 && !strstr(f, "..") && !strpbrk(f, "/\\:");
}

static int world_dir(char *out, size_t n, const char *saves, const char *folder)
{
    if (!app_world_folder_ok(folder)) return 0;
    path_join(out, n, saves, folder);
    return is_dir(out);
}

static int world_own_file(const char *n) { return save_is_world_file(n) || !strcmp(n, "replay.orp"); }

int app_world_info(const char *saves, const char *folder, WorldInfo *wi)
{
    char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX];
    DIR *d;
    struct dirent *e;
    memset(wi, 0, sizeof(*wi));
    if (!world_dir(dir, sizeof(dir), saves, folder) || !save_read_meta(dir, &wi->m)) return 0;
    d = opendir(dir);
    while (d && (e = readdir(d)) != NULL) {
        struct stat st;
        if (!world_own_file(e->d_name)) continue;
        path_join(path, sizeof(path), dir, e->d_name);
        if (stat(path, &st)) continue;
        wi->bytes += (uint32_t)st.st_size;
        wi->files++;
        if (!strcmp(e->d_name, "replay.orp")) wi->replay = 1;
    }
    if (d) closedir(d);
    return 1;
}

static int name_ok(const char *name)
{
    int i, seen = 0;
    for (i = 0; name[i]; i++) {
        if (name[i] < 32 || name[i] > 126 || name[i] == '/' || name[i] == '\\') return 0;
        if (name[i] != ' ') seen = 1;
    }
    return seen && i <= 23;
}

int app_world_rename(const char *saves, const char *folder, const char *name)
{
    char dir[SAVE_PATH_MAX];
    if (!name_ok(name) || !world_dir(dir, sizeof(dir), saves, folder)) return 0;
    return save_set_name(dir, name);
}

int app_world_delete(const char *saves, const char *folder)
{
    char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX];
    WorldMeta m;
    DIR *d;
    struct dirent *e;
    int pass, left = 0;
    if (!world_dir(dir, sizeof(dir), saves, folder) || !save_read_meta(dir, &m)) return 0;   /* only ever a world */
    /* world.meta first, so a delete cut short never leaves half a world in the list */
    path_join(path, sizeof(path), dir, "world.meta");
    remove(path);
    path_join(path, sizeof(path), dir, "world.tmp");
    remove(path);
    if (save_read_meta(dir, &m)) return 0;               /* locked or read-only: nothing else is touched */
    for (pass = 0; pass < 2; pass++) {                 /* a second look: some systems skip names removed while listing */
        d = opendir(dir);
        left = 0;
        while (d && (e = readdir(d)) != NULL) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            if (!world_own_file(e->d_name)) { left = 1; continue; }
            path_join(path, sizeof(path), dir, e->d_name);
            remove(path);
        }
        if (d) closedir(d);
    }
    if (!rmdir(dir)) return 1;
    return left ? 2 : 0;
}

/* ---------------------------------------------------------------- settings */
static void settings_path(char *o, size_t n) { path_join(o, n, A.p.data_dir, "settings.txt"); }

/* ---- 0.9 (PC): key bindings, kept in settings.txt as key_<action>=<key code> */
static const char *const KA_NAME[KA_COUNT] = { "Forward", "Back", "Left", "Right", "Jump", "Sneak", "Break", "Place",
                                               "Items", "Fly", "Zoom", "Sprint", "Camera" };   /* 0.9.4: Sprint */
static const char *const KA_FILE[KA_COUNT] = { "forward", "back", "left", "right", "jump", "sneak", "break", "place",
                                               "items", "fly", "zoom", "sprint", "view" };
static const uint32_t KA_BITS[KA_COUNT] = { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_JUMP, K_SNEAK, K_BREAK, K_PLACE,
                                            K_CRAFT, K_FLY, K_ZOOM, K_SPRINT, K_VIEW };
static const int KA_DEFAULT[KA_COUNT] = { 'W', 'S', 'A', 'D', 0x20, 0x10, 0x01, 0x02, 'E', 'F', 'C', 0x11, 'V' };
enum { KC_BACKSPACE = 0x08, KC_TAB = 0x09, KC_ENTER = 0x0D, KC_ESC = 0x1B,
       KC_LEFT = 0x25, KC_UP = 0x26, KC_RIGHT = 0x27, KC_DOWN = 0x28 };

/* keys that keep their own job: Backspace, Tab, Enter, Esc, the arrows, 0-9 - = (the hotbar), F11 (full screen),
 * the Windows keys */
static int key_fixed(int k)
{
    return k <= 0 || k > 255 || k == 0x03 || k == KC_BACKSPACE || k == KC_TAB || k == KC_ENTER || k == KC_ESC
        || (k >= KC_LEFT && k <= KC_DOWN) || (k >= '0' && k <= '9') || k == 0xBB || k == 0xBD || k == 0x7A
        || k == 0x5B || k == 0x5C;
}

uint32_t app_key_bits(int k)
{
    uint32_t b = 0;
    int a;
    switch (k) {
    case KC_UP:        b = K_UP | K_MUP; break;
    case KC_DOWN:      b = K_DOWN | K_MDOWN; break;
    case KC_LEFT:      b = K_LEFT | K_MLEFT; break;     /* 0.9.2: and focus left and right in menus */
    case KC_RIGHT:     b = K_RIGHT | K_MRIGHT; break;
    case KC_ESC:       b = K_PAUSE | K_BACK; break;
    case KC_BACKSPACE: b = K_BACK; break;
    case KC_ENTER:     b = K_OK; break;
    case KC_TAB:       b = K_MDOWN; break;
    default: break;
    }
    if (k > 0) for (a = 0; a < KA_COUNT; a++) if (A.keys[a] == k) b |= KA_BITS[a];
    if (k == 0x04 && !b) b = K_PICK;   /* 0.9.4: the middle button picks a block, unless it is bound */
    return b;
}

int app_key_of(int a) { return a >= 0 && a < KA_COUNT ? A.keys[a] : 0; }

void app_keys_default(void) { memcpy(A.keys, KA_DEFAULT, sizeof(A.keys)); }

int app_bind_key(int a, int k)
{
    int b;
    if (a < 0 || a >= KA_COUNT || key_fixed(k)) return 0;
    for (b = 0; b < KA_COUNT && A.keys[b] != k; b++) {}
    if (b == a) return 1;
    if (b < KA_COUNT) { A.keys[b] = A.keys[a]; A.keys[a] = k; return 2; }   /* the other action takes this one's old key */
    A.keys[a] = k;
    return 1;
}

const char *app_key_name(int k)
{
    static char buf[8];
    static const struct { uint8_t k; char n[8]; } NAMES[] = {
        { 0x01, "LMB" }, { 0x02, "RMB" }, { 0x04, "MMB" }, { 0x10, "Shift" }, { 0x11, "Ctrl" }, { 0x12, "Alt" },
        { 0x13, "Pause" }, { 0x14, "Caps" }, { 0x20, "Space" }, { 0x21, "PgUp" }, { 0x22, "PgDn" }, { 0x23, "End" },
        { 0x24, "Home" }, { 0x2D, "Insert" }, { 0x2E, "Delete" }, { 0x6A, "Num *" }, { 0x6B, "Num +" },
        { 0x6D, "Num -" }, { 0x6E, "Num ." }, { 0x6F, "Num /" }, { 0xA0, "LShift" }, { 0xA1, "RShift" },
        { 0xA2, "LCtrl" }, { 0xA3, "RCtrl" }, { 0xBA, ";" }, { 0xBC, "," }, { 0xBE, "." }, { 0xBF, "/" }, { 0xC0, "`" },
        { 0xDB, "[" }, { 0xDC, "\\" }, { 0xDD, "]" }, { 0xDE, "'" }
    };
    size_t i;
    for (i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++) if (NAMES[i].k == k) return NAMES[i].n;
    if ((k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9')) snprintf(buf, sizeof(buf), "%c", k);
    else if (k >= 0x60 && k <= 0x69) snprintf(buf, sizeof(buf), "Num %d", k - 0x60);
    else if (k >= 0x70 && k <= 0x87) snprintf(buf, sizeof(buf), "F%d", k - 0x6F);
    else snprintf(buf, sizeof(buf), "Key %d", k & 255);
    return buf;
}

#define DS_VIEW_CHOICE 0     /* 1.9: the DSi draws 24 blocks only (32 and Auto stay in the code, off the screen) */
/* 1.9.7: every picture the menus draw from, in the look in use: at the start, and again when it changes */
static void map_init(void);
static void pictures_load(void)
{
    int i;
    for (i = 0; i < T_COUNT; i++) {
        pack_tex(i, tex_px[i]);
        if (tex_tinted(i)) {                            /* 0.9.6: grass and oak leaves are drawn pale for the biome tint; */
            const uint8_t *k = TEX_TINT_PLAINS[tex_tinted(i)];   /* menus and the map show them in a plains green */
            tex_tint(tex_px[i], k[0], k[1], k[2]);
        }
    }
    for (i = I_STICK; i < I_END; i++) pack_icon((item_t)i, item_px[i - I_STICK]);
    memset(blk_kind, 0, sizeof(blk_kind));
    map_init();
}

const uint16_t *app_picture(int pic)
{
    if (!tex_px || pic < 0 || pic >= PIC_SUN) return NULL;
    if (pic >= PIC_ITEM) return item_px[pic - PIC_ITEM];
    return tex_tinted(pic) ? NULL : tex_px[pic];        /* the menus' grass and leaves are green already */
}

/* gives the look to start with (LOOK_*; for LOOK_PACK its file is in A.pack_file) */
static int load_settings(void)
{
    char path[SAVE_PATH_MAX], line[PACK_FILE_MOST + 16];
    int look = LOOK_MAIN;
    FILE *f;
    A.look = 3; A.invert = 0; A.show_fps = 1; A.view = 6; A.ds_view = DS_VIEW_CHOICE ? 32 : 24;   /* 1.9: 24 */
    A.fov = 70; A.bright = 1; A.hand = 1; A.vsync = 1; A.fullscreen = 0; A.map = 0;
    A.vol_master = 100; A.vol_music = 70; A.vol_fx = 100;   /* 0.9.1 */
    A.vol_amb = 80;                                     /* 1.7.6 */
    A.pad_look = 3; A.pad_invert = 0; A.pad_rumble = 1;     /* 0.9.2 */
    A.autojump = A.p.is_ds; A.toggle_sneak = 0; A.bobbing = 0; A.toggle_sprint = 0;   /* 1.1 */   /* 0.9.4: the DSi's thumb on the d-pad can't reach A */
    A.load_map = 1;                                     /* 0.9.5 */
    A.particles = FX_ALL;                               /* 0.9.6 */
    A.clouds = 2;                                       /* 0.9.6 */
    A.smooth = 1;                                       /* 0.9.7 */
    A.grass_steps = 1;                                  /* 1.9.8 */
    A.mipmaps = 1;                                      /* 1.3.2 */
    A.plants_near = 0;                                  /* 1.9.2 */
    A.steady = 0;                                       /* 1.9.3 */
    A.most_fps = 1;                                     /* 1.9.4: 120, as before */
    A.calm = 0;                                         /* 1.9.5 */
    A.moving = 1; A.user[0] = 0;                        /* 1.2 */
    sound_set_volume(A.vol_master, A.vol_music, A.vol_fx);
    sound_set_surroundings(A.vol_amb);                  /* 1.7.6 */
    app_keys_default();
    settings_path(path, sizeof(path));
    f = text_open(path);                                /* 1.9.8: or the new one, if a save was cut short */
    if (!f) return look;
    while (fgets(line, sizeof(line), f)) {
        int v;
        if (!strncmp(line, "pack=", 5)) {               /* 1.9.7 */
            line[strcspn(line, "\r\n")] = 0;
            if (!strcmp(line + 5, "classic")) look = LOOK_CLASSIC;
            else if (!strcmp(line + 5, "retro")) look = LOOK_RETRO;
            else if (!strncmp(line + 5, "file:", 5) && line[10] && line[10] != '.' && !strpbrk(line + 10, "/\\:")) {
                look = A.p.is_ds ? LOOK_SAVED : LOOK_PACK;
                snprintf(A.pack_file, sizeof(A.pack_file), "%.95s", line + 10);
            }
            continue;
        }
        if (sscanf(line, "look=%d", &v) == 1 && v >= 1 && v <= 5) A.look = v;
        if (sscanf(line, "invert=%d", &v) == 1) A.invert = !!v;
        if (sscanf(line, "fps=%d", &v) == 1) A.show_fps = !!v;
        if (sscanf(line, "view=%d", &v) == 1 && v >= 4 && v <= 10) A.view = v;
        if (sscanf(line, "dsview=%d", &v) == 1 && (v == 0 || v == 16 || v == 24 || v == 32)) A.ds_view = v == 32 ? 32 : v ? 24 : 0;   /* 1.2.4: 0 Auto */
        if (!DS_VIEW_CHOICE) A.ds_view = 24;            /* 1.9: 24 only, until 24 holds 30 frames a second */
        if (sscanf(line, "fov=%d", &v) == 1 && v >= 50 && v <= 110) A.fov = v / 10 * 10;
        if (sscanf(line, "bright=%d", &v) == 1 && v >= 0 && v <= 2) A.bright = v;
        if (sscanf(line, "hand=%d", &v) == 1) A.hand = !!v;
        if (sscanf(line, "vsync=%d", &v) == 1) A.vsync = !!v;
        if (sscanf(line, "fullscreen=%d", &v) == 1) A.fullscreen = !!v;
        if (sscanf(line, "map=%d", &v) == 1 && v >= 0 && v <= 2) A.map = v;
        if (sscanf(line, "master=%d", &v) == 1 && v >= 0 && v <= 100) A.vol_master = v;   /* 0.9.1 */
        if (sscanf(line, "music=%d", &v) == 1 && v >= 0 && v <= 100) A.vol_music = v;
        if (sscanf(line, "effects=%d", &v) == 1 && v >= 0 && v <= 100) A.vol_fx = v;
        if (sscanf(line, "surroundings=%d", &v) == 1 && v >= 0 && v <= 100) A.vol_amb = v;   /* 1.7.6 */
        {                                               /* 0.9.3 */
            unsigned u;
            if (sscanf(line, "achievements=%x", &u) == 1) A.ach = u & ((1u << ACH_COUNT) - 1);
        }
        if (sscanf(line, "pad_look=%d", &v) == 1 && v >= 1 && v <= 5) A.pad_look = v;   /* 0.9.2 */
        if (sscanf(line, "pad_invert=%d", &v) == 1) A.pad_invert = !!v;
        if (sscanf(line, "rumble=%d", &v) == 1) A.pad_rumble = !!v;
        if (sscanf(line, "autojump=%d", &v) == 1) A.autojump = !!v;   /* 0.9.4 */
        if (sscanf(line, "togglesneak=%d", &v) == 1) A.toggle_sneak = !!v;
        if (sscanf(line, "togglesprint=%d", &v) == 1) A.toggle_sprint = !!v;   /* 1.1 */
        if (sscanf(line, "bobbing=%d", &v) == 1) A.bobbing = !!v;
        if (sscanf(line, "loadmap=%d", &v) == 1) A.load_map = !!v;   /* 0.9.5 */
        if (sscanf(line, "particles=%d", &v) == 1 && v >= FX_OFF && v <= FX_ALL) A.particles = v;   /* 0.9.6 */
        if (sscanf(line, "clouds=%d", &v) == 1 && v >= 0 && v <= 2) A.clouds = v;   /* 0.9.6 */
        if (sscanf(line, "smooth=%d", &v) == 1) A.smooth = !!v;   /* 0.9.7 */
        if (sscanf(line, "grass_steps=%d", &v) == 1) A.grass_steps = !!v;   /* 1.9.8 */
        if (sscanf(line, "mipmaps=%d", &v) == 1) A.mipmaps = !!v;   /* 1.3.2 */
        if (sscanf(line, "plants=%d", &v) == 1) A.plants_near = !!v;   /* 1.9.2 */
        if (sscanf(line, "pace=%d", &v) == 1) A.steady = !!v;   /* 1.9.3 */
        if (sscanf(line, "mostfps=%d", &v) == 1 && v >= 0 && v <= 3) A.most_fps = v;   /* 1.9.4 */
        if (sscanf(line, "farpictures=%d", &v) == 1) A.calm = !!v;   /* 1.9.5 */
        if (sscanf(line, "movingmenu=%d", &v) == 1) A.moving = !!v;   /* 1.2 */
        if (!strncmp(line, "username=", 9)) {
            int i;
            snprintf(A.user, sizeof(A.user), "%.15s", line + 9);
            A.user[strcspn(A.user, "\r\n")] = 0;
            for (i = 0; A.user[i]; i++) if (A.user[i] < 32 || A.user[i] > 126) A.user[i] = '?';
        }
        if (!strncmp(line, "key_", 4)) {                /* 0.9 */
            int a;
            for (a = 0; a < KA_COUNT; a++) {
                size_t n = strlen(KA_FILE[a]);
                if (!strncmp(line + 4, KA_FILE[a], n) && line[4 + n] == '=') A.keys[a] = atoi(line + 5 + n);
            }
        }
    }
    fclose(f);
    sound_set_volume(A.vol_master, A.vol_music, A.vol_fx);
    sound_set_surroundings(A.vol_amb);                  /* 1.7.6 */
    {   /* 0.9.2: a fixed key in the file goes back to its default, and two actions on one key both do; the rest
         * stay (0.9 reset them all). A default that lands on a kept key sends that one back too; it settles in
         * a few rounds, and should it not, every key goes back */
        int a, b, round, clash = 1;
        for (a = 0; a < KA_COUNT; a++) if (key_fixed(A.keys[a])) A.keys[a] = KA_DEFAULT[a];
        for (round = 0; round <= KA_COUNT && clash; round++) {
            clash = 0;
            for (a = 0; a < KA_COUNT; a++) for (b = 0; b < a; b++)
                if (A.keys[a] == A.keys[b] && (A.keys[a] != KA_DEFAULT[a] || A.keys[b] != KA_DEFAULT[b])) {
                    A.keys[a] = KA_DEFAULT[a];
                    A.keys[b] = KA_DEFAULT[b];
                    clash = 1;
                }
        }
        if (clash) app_keys_default();
    }
    return look;
}

static void store_settings(void)
{
    char path[SAVE_PATH_MAX];
    FILE *f;
    settings_path(path, sizeof(path));
    f = text_begin(path);                               /* 1.9.8: beside the old one, so a power cut leaves one of them whole */
    if (!f) return;
    if (A.p.is_fullscreen) A.fullscreen = A.p.is_fullscreen();   /* F11 changes it too */
    fprintf(f, "look=%d\ninvert=%d\nfps=%d\nview=%d\ndsview=%d\n", A.look, A.invert, A.show_fps, A.view, A.ds_view);
    fprintf(f, "fov=%d\nbright=%d\nhand=%d\nvsync=%d\nfullscreen=%d\nmap=%d\n", A.fov, A.bright, A.hand, A.vsync, A.fullscreen, A.map);
    fprintf(f, "master=%d\nmusic=%d\neffects=%d\n", A.vol_master, A.vol_music, A.vol_fx);   /* 0.9.1 */
    fprintf(f, "surroundings=%d\n", A.vol_amb);        /* 1.7.6 */
    fprintf(f, "achievements=%x\n", (unsigned)A.ach);  /* 0.9.3 */
    fprintf(f, "autojump=%d\ntogglesneak=%d\nbobbing=%d\n", A.autojump, A.toggle_sneak, A.bobbing);   /* 0.9.4 */
    fprintf(f, "togglesprint=%d\n", A.toggle_sprint);   /* 1.1 */
    fprintf(f, "loadmap=%d\n", A.load_map);          /* 0.9.5 */
    fprintf(f, "particles=%d\n", A.particles);        /* 0.9.6; 1.8: the DSi's too */
    fprintf(f, "clouds=%d\n", A.clouds);              /* 0.9.6 */
    fprintf(f, "grass_steps=%d\n", A.grass_steps);      /* 1.9.8 */
    if (!A.p.is_ds) fprintf(f, "smooth=%d\nmipmaps=%d\n", A.smooth, A.mipmaps);   /* 0.9.7; 1.3.2 */
    fprintf(f, "plants=%d\n", A.plants_near);         /* 1.9.2 */
    if (A.p.is_ds) fprintf(f, "pace=%d\nfarpictures=%d\n", A.steady, A.calm);   /* 1.9.3; 1.9.5 */
    else fprintf(f, "mostfps=%d\n", A.most_fps);       /* 1.9.4 */
    if (!A.p.is_ds) fprintf(f, "pad_look=%d\npad_invert=%d\nrumble=%d\n", A.pad_look, A.pad_invert, A.pad_rumble);   /* 0.9.2 */
    if (!A.p.is_ds) {                                   /* 0.9: the DSi's buttons are fixed */
        int a;
        for (a = 0; a < KA_COUNT; a++) fprintf(f, "key_%s=%d\n", KA_FILE[a], A.keys[a]);
    }
    fprintf(f, "movingmenu=%d\n", A.moving);          /* 1.2 */
    if (pack_look() >= LOOK_PACK) fprintf(f, "pack=file:%s\n", A.pack_file);   /* 1.9.7 */
    else if (pack_look()) fprintf(f, "pack=%s\n", pack_look() == LOOK_RETRO ? "retro" : "classic");
    if (A.user[0]) fprintf(f, "username=%s\n", A.user);   /* 1.2 */
    text_done(f, path);
}

/* 0.7.4: one list of settings for every build. Each says which builds show it: the PC gets them all, the DSi a
 * smaller set that suits its screen and speed, and a later port adds its own bit and picks what makes sense. */
enum { ON_PC = 1, ON_DSI = 2 };
enum { S_LOOK, S_INVERT, S_VIEW, S_FOV, S_BRIGHT, S_HAND, S_FPS, S_MAP, S_FULL, S_VSYNC, S_RECORD, S_PARITY,
       S_MASTER, S_MUSIC, S_EFFECTS,                /* 0.9.1: volumes */
       S_PAD_LOOK, S_PAD_INVERT, S_RUMBLE,          /* 0.9.2: the controller */
       S_AUTOJUMP, S_TOGGLE_SNEAK, S_TOGGLE_SPRINT, S_BOBBING,   /* 0.9.4; 1.1 toggle sprint */
       S_LOADMAP,                                   /* 0.9.5: the loading map */
       S_PARTICLES,                      /* 0.9.6 (PC): particles all, fewer or off */
       S_CLOUDS,                                    /* 0.9.6: clouds off, flat or 3D (PC) */
       S_SMOOTH,
       S_MOVING,                                    /* 0.9.7: smooth lighting (PC) */
       S_MIPMAPS,                                   /* 1.3.2: smooth far textures (PC) */
       S_SURROUND,                                  /* 1.7.6: the surroundings' volume */
       S_PLANTS,                                    /* 1.9.2: small plants far or near only */
       S_PACE,                                      /* 1.9.3: the DSi's frame pace */
       S_MOSTFPS,                                   /* 1.9.4: the PC's most frames a second */
       S_FARPIC,                                    /* 1.9.5: the DSi's far pictures */
       S_SPEEDTEST,                                 /* 1.9: the speed test (from the title) */
       S_GRASS,                                     /* 1.9.8: grass that carries on down a step */
       S_COUNT };
static const uint8_t SETTING_ON[S_COUNT] = {
    ON_PC | ON_DSI,     /* look speed */
    ON_PC | ON_DSI,     /* invert up and down */
    ON_PC | ON_DSI,     /* view distance: chunks on PC, 24 or 32 blocks on DSi */
    ON_PC,              /* field of view: wider draws more, so the DSi keeps 70 */
    ON_PC | ON_DSI,     /* brightness */
    ON_PC | ON_DSI,     /* show the hand */
    ON_PC | ON_DSI,     /* FPS and frame time */
    ON_PC | ON_DSI,     /* 0.7.5: minimap small, large or off (tapping the map on the DSi does the same) */
    ON_PC,              /* full screen (F11 too) */
    ON_PC,              /* vsync: the DSi always waits for the screen */
    ON_PC | ON_DSI,     /* record a replay (in a world) */
    ON_PC | ON_DSI,     /* parity check (from the title) */
    ON_PC | ON_DSI,     /* 0.9.1: master volume */
    ON_PC | ON_DSI,     /* music volume */
    ON_PC | ON_DSI,     /* sound effects volume */
    ON_PC,              /* 0.9.2: stick look speed */
    ON_PC,              /* invert the stick's up and down */
    ON_PC,              /* vibration */
    ON_PC | ON_DSI,     /* 0.9.4: auto-jump */
    ON_PC | ON_DSI,     /* toggle sneak */
    ON_PC | ON_DSI,     /* 1.1: toggle sprint */
    ON_PC | ON_DSI,     /* view bobbing */
    ON_PC | ON_DSI,     /* 0.9.5: the loading map */
    ON_PC | ON_DSI,     /* 0.9.6: particles; 1.8: the DSi's few, or off */
    ON_PC | ON_DSI,     /* 0.9.6: clouds; 1.8: the DSi's few flat ones, or off */
    ON_PC,              /* 0.9.7: smooth lighting (the DSi draws flat: more quads than it can send, see the guide) */
    ON_PC | ON_DSI,     /* 1.2: the scene behind the menus moves */
    ON_PC,              /* 1.3.2: smooth far textures (the DSi has no mipmaps) */
    ON_PC | ON_DSI,     /* 1.7.6: the surroundings' volume */
    ON_PC,              /* 1.9.2: small plants (1.9: the DSi's thin out in the fog) */
    ON_DSI,             /* 1.9.3: frame pace (the PC has vsync) */
    ON_PC,              /* 1.9.4: most frames a second (the DSi has its frame pace) */
    ON_DSI,             /* 1.9.5: far pictures (the PC has smooth far textures) */
    ON_DSI,             /* 1.9: the speed test (from the title) */
    ON_PC | ON_DSI,     /* 1.9.8: grass on steps */
};
static const char *const BRIGHT_NAME[3] = { "Moody", "Normal", "Bright" };
static const char *const MAP_NAME[3] = { "Small", "Large", "Off" };
static const char *const PART_NAME[3] = { "All", "Fewer", "Off" };   /* 0.9.6: FX_ALL, FX_FEWER, FX_OFF */
static const char *const CLOUDS_NAME[3] = { "Off", "Flat", "3D" };   /* 0.9.6 */
static const char *const PLANTS_NAME[2] = { "Far", "Near" };        /* 1.9.2 */
static const char *const PACE_NAME[2] = { "Free", "Steady" };       /* 1.9.3 */
static const char *const FPS_NAME[4] = { "60", "120", "144", "Free" };   /* 1.9.4 */
static const uint8_t FPS_MS[4] = { 16, 8, 7, 1 };
static const char *const FARPIC_NAME[2] = { "Sharp", "Calm" };      /* 1.9.5 */
static const char *const ONOFF_NAME[2] = { "On", "Off" };          /* 1.8: the DSi's particles */

static int setting_shown(int k)
{
    if (!(SETTING_ON[k] & (A.p.is_ds ? ON_DSI : ON_PC))) return 0;
    if (k == S_FULL && !A.p.set_fullscreen) return 0;
    if (k == S_VSYNC && !A.p.set_vsync) return 0;
    if (k == S_RECORD) return A.settings_back == ST_PAUSE;
    if (k == S_PARITY || k == S_SPEEDTEST) return A.settings_back == ST_TITLE;
    return 1;
}

/* ---------------------------------------------------------------- game */
/* 0.9.7: statistics files: the world's in its folder, every world's beside settings.txt */
static void stats_paths(char *world, char *all, size_t n)
{
    if (world) path_join(world, n, A.save.dir, "stats.txt");
    if (all) path_join(all, n, A.p.data_dir, "stats.txt");
}

/* 1.9: the DSi's autosave writes the world in its frame, and its maps, the world's statistics and every world's
 * statistics one a frame after it, so no one frame waits on all of the card's syncs (up to 600 ms). A save that must
 * be whole now (pausing, leaving, the lid) does all of them at once, the waiting ones too */
static int save_tail;                       /* 1: the maps next, 2: this world's statistics, 3: every world's */
static void save_tail_step(int all)
{
    char w[SAVE_PATH_MAX], a[SAVE_PATH_MAX];
    while (save_tail) {
        if (save_tail == 1) { if (!map_flush(&maps)) toast("A map was not saved"); }
        else {
            stats_paths(w, a, sizeof(w));
            if (save_tail == 2) { if (!A.readonly) stats_save(&A.stats, w); }
            else stats_save(&A.stats_all, a);
        }
        save_tail = save_tail == 3 ? 0 : save_tail + 1;
        if (!all) break;
    }
}
static int checkpoint_by(int whole)
{
    if (!A.playing || A.readonly) return 1;
    A.since_save = 0;
    if (save_checkpoint(&A.save, &A.w, &A.sim)) {
        save_tail = 1;                                  /* 0.8.3: maps after the save, so a map never runs ahead of it */
        if (whole) save_tail_step(1);                   /* 0.9.7: and the statistics */
        return 1;
    }
    if (save_nomem) toast("SAVE FAILED: out of memory, try again");   /* 1.9: not the card's fault either */
    else if (A.save.full) toast("SAVE FAILED: world size limit");   /* 1.2.1: was blamed on the card */
    else if (A.save.unsafe) toast("SAVE FAILED: reopen this world");
    else toast("SAVE FAILED: card full or locked?");
    return 0;
}
static int checkpoint(void) { return checkpoint_by(1); }
/* 0.7.4: a column with edits is leaving the view. Keep its edits in memory for the next save rather
 * than saving now, which stalled the game; save now only when that memory is full */
static void checkpoint_cb(void *ctx, const Column *c)
{
    (void)ctx;
    if (A.readonly || !A.playing || !save_stash_column(&A.save, c)) checkpoint();
}

#define DS_FRAME_US 30500     /* 1.9: a frame that shows at two refreshes, with room to spare */
#define DS_STREAM_LEAST 6000
#define DS_STREAM_MOST 24000
#define DS_HELD_US 25000     /* 1.9: and while the game waits for the land */
#define DS_STREAM_US 15000   /* 1.9: a DSi frame's loading and meshing together, by the clock */
#define DS_LOAD_UNITS 6000   /* 0.9.4: a DSi frame's loading, in the core's work units (about 5 ms) */
/* 0.7.3: load and mesh within a time budget, not a fixed count, so a slow machine loads less per
 * frame and a fast one more. Without a clock, the old fixed counts. At least one of each always runs. */
/* 1.9: the DSi's loading by its clock and the core's estimates together: the clock says how much of the frame's
 * loading time is left (read before the first part and after it, so one part that ran long ends the frame's
 * loading), then parts go by their estimates (world_part_units) while they fit in what is left. first: the first
 * part runs even if it does not fit, or nothing would ever load */
static void ds_load(uint32_t t0, uint32_t until_us, int first)
{
    uint32_t used = A.p.usec() - t0;
    int n, need, left;
    if (A.old_way) {                                    /* as 1.8: by the estimates alone */
        if (first ? used < 5000 : used < until_us) {
            left = (int)((first ? 5000 : until_us) - used); need = world_part_units(&A.w);
            if (first || (need && need <= left)) world_stream_units(&A.w, left);
        }
        return;
    }
    /* 1.9: the clock before every part: light steps and the land plan cost two or three times their estimates, so
     * going by estimates after the first part ran a 12 ms budget to 25 to 43 ms. The first part goes if it must */
    for (n = 0; n < 400 && (need = world_part_units(&A.w)) != 0; n++) {
        used = A.p.usec() - t0;
        if (used >= until_us || ((!first || n) && (uint32_t)need > until_us - used)) break;
        world_stream_units(&A.w, need);
    }
    (void)left;
}

static uint32_t mesh_avg_us = 8000;                   /* 1.9: the DSi's last few meshes, by the clock */
static int near_two;                                   /* 1.9: a block dug or set: two near sections mesh (both sides of an edge) */
static void stream_and_mesh(void)
{
    uint32_t t0, col_us = 4000, all_us = A.p.is_ds ? 6000 : 8000;
    int cols = 0, secs = 0;
    static int mesh_owed;
    if (!A.p.usec) {
        world_mesh_near(&A.w, A.p.is_ds ? 2 : 16);
        if (A.p.is_ds) world_stream_units(&A.w, DS_LOAD_UNITS);   /* 0.9.4: a frame's worth of work units */
        else world_stream(&A.w, 2);
        world_mesh_step(&A.w, A.p.is_ds ? 1 : 24);
        return;
    }
    t0 = A.p.usec();
    /* 0.7.5: your own digging and building shows first. 1.9: on the DSi one near section a frame (two took up to 25 ms
     * before the budget), except the frames just after a dig or a build, when both sides of a section's edge mesh */
    world_mesh_near(&A.w, !A.p.is_ds ? 16 : near_two ? 2 : 1);
    if (near_two) near_two--;
    if (A.p.is_ds) {
        /* 0.9.4: new ground loads by the work units the core counts for each part (a microsecond of the DSi's time
         * each): a part that would not fit in what is left of the frame's loading time waits for the next frame, so
         * no frame takes a section of new ground on top of a full frame of loading. A column's light now comes in
         * steps too (light_step), so the parts are all small. 0.9.1: on the DSi a loading part and a mesh are each
         * several ms, and both in one frame were the drop when crossing into new ground. When the loading used up
         * the frame's time, this frame meshes nothing and the next one meshes first, before any loading. */
        A.w.one_go = (uint8_t)A.old_way;           /* 1.9: the speed test's run as 1.8 loaded */
        if (A.old_way) {                           /* as 1.8 */
            if (mesh_owed) {
                mesh_owed = 0;
                while (secs < 4 && (!secs || A.p.usec() - t0 < all_us)) {
                    secs++;
                    if (!world_mesh_step(&A.w, 1)) break;
                }
                ds_load(t0, all_us, 0);
                return;
            }
            ds_load(t0, DS_LOAD_UNITS, 1);
            if (A.p.usec() - t0 >= col_us && world_missing(&A.w)) { mesh_owed = 1; return; }
            while (secs < 4 && (!secs || A.p.usec() - t0 < all_us)) {
                secs++;
                if (!world_mesh_step(&A.w, 1)) break;
            }
            return;
        }
        {
            /* 1.9: the frame's loading and meshing get what the rest of the last frame left of 30.5 ms (two refreshes),
             * 6 to 24 ms: walking, where drawing is dear, less; flying, where it is cheap, more. While the game waits for
             * the land the frame is held anyway, so at least 25 ms. Land first (half, at least 6 ms), then meshes while
             * the last few meshes' average fits; one that doesn't goes first next frame */
            uint32_t budget = A.stream_budget ? A.stream_budget : DS_STREAM_US, used;
            if (A.stalled && budget < DS_HELD_US) budget = DS_HELD_US;
            if (mesh_owed) {
                mesh_owed = 0;
                while (secs < 4 && (!secs || A.p.usec() - t0 + mesh_avg_us < budget)) {
                    uint32_t t1 = A.p.usec();
                    int left;
                    secs++;
                    left = world_mesh_step(&A.w, 1);
                    mesh_avg_us = (mesh_avg_us * 3 + (A.p.usec() - t1)) / 4;
                    if (!left) break;
                }
                ds_load(t0, budget, 0);           /* load with what is left, only parts that fit */
            } else {
                ds_load(t0, budget / 2 > DS_LOAD_UNITS ? budget / 2 : DS_LOAD_UNITS, 1);
                while (secs < 4) {
                    uint32_t t1;
                    int left;
                    used = A.p.usec() - t0;
                    if (used + mesh_avg_us > budget && (secs || used > 1000)) {
                        if (world_mesh_step(&A.w, 0)) mesh_owed = 1;
                        break;
                    }
                    t1 = A.p.usec();
                    secs++;
                    left = world_mesh_step(&A.w, 1);
                    mesh_avg_us = (mesh_avg_us * 3 + (A.p.usec() - t1)) / 4;
                    if (!left) break;
                }
            }
            A.stream_us = A.p.usec() - t0;
        }
        return;
    }
    /* 0.8.1: new ground loads a section at a time, so crossing into it never stalls a frame on a whole column */
    while (cols < 64 && (!cols || A.p.usec() - t0 < col_us)) {
        cols++;
        if (!world_stream_part(&A.w)) break;
    }
    while (secs < 64 && (!secs || A.p.usec() - t0 < all_us)) {
        secs++;
        if (!world_mesh_step(&A.w, 1)) break;
    }
}

/* 1.9: the DSi's wait for the screen: a frame that took 35 ms shows at 50, so the 15 ms between were lost. The platform
 * hands them here, us_left before the picture must be ready: land parts and meshes go while their estimates fit, with
 * room to spare, and the frame's own timings are left as they were. Returns how many ran */
int app_idle(uint32_t us_left)
{
    uint32_t t0, keep[P_N], used;
    int n = 0, need;
    if (!A.p.usec || !A.p.is_ds || A.old_way || !A.playing || A.state != ST_GAME || us_left < 3000) return 0;
    memcpy(keep, prof_us, sizeof(keep));
    t0 = A.p.usec();
    for (; n < 400; n++) {                             /* 1.9: a light job is many small parts */
        used = A.p.usec() - t0;
        if (used + 1500 >= us_left) break;
        need = world_part_units(&A.w);
        if (need && (uint32_t)need + used + 1500 < us_left) { world_stream_units(&A.w, need); continue; }
        if (mesh_avg_us + used + 1500 < us_left && world_mesh_step(&A.w, 0)) {
            uint32_t t1 = A.p.usec();
            world_mesh_step(&A.w, 1);
            mesh_avg_us = (mesh_avg_us * 3 + (A.p.usec() - t1)) / 4;
            continue;
        }
        break;
    }
    memcpy(prof_us, keep, sizeof(keep));
    return n;
}

void app_suspend(void) { if (A.playing && A.state != ST_LOADING) checkpoint(); }

static void init_world_mem(void)
{
    int radius = A.p.is_ds ? (A.ds_view ? A.ds_view / 16 + 1 : 3) : A.view + 1;   /* DS: 24 blocks is radius 2, 32 (and Auto) 3 */
    if (radius > A.p.max_radius) radius = A.p.max_radius;
    world_init(&A.w, A.p.world_mem, radius, A.p.chunks);
    A.w.lean_mesh = (uint8_t)A.p.is_ds;
    A.w.cull_keep = (uint8_t)(A.p.is_ds && !A.old_way);   /* 1.9 */
    A.w.smooth = (uint8_t)(!A.p.is_ds && A.smooth);     /* 0.9.7 */
    A.w.grass_steps = (uint8_t)A.grass_steps;           /* 1.9.8 */
}

/* 0.9.7: smooth lighting (1.9.8: or grass on steps) turned on or off: every loaded section is meshed again (nearest first, as ever) */
static void smooth_apply(void)
{
    int i, sy;
    A.w.smooth = (uint8_t)(!A.p.is_ds && A.smooth);
    A.w.grass_steps = (uint8_t)A.grass_steps;
    if (!A.w.cols) return;
    for (i = 0; i < A.w.dim * A.w.dim; i++) if (A.w.cols[i].loaded)
        for (sy = W_SY0(&A.w); sy < W_SY1(&A.w); sy++) A.w.cols[i].sec[sy]->dirty = 1;
}

/* where a new world begins: the first dry land east of the middle. 1.9.8: in terrain 12 it is fairly level and not up
 * a mountain, so nobody starts out on a cliff */
static int32_t start_x(uint64_t seed, int gen)
{
    int32_t x = 8, dry = -1;
    int i, k;
    for (i = 0; i < 200; i++, x += 16) {
        int h = gen_surface(seed, gen, x, 8), lo = h, hi = h;
        if (h <= SEA_OF(gen)) continue;
        if (gen < 12) return x;
        if (dry < 0) dry = x;
        for (k = 0; k < 4; k++) {
            int q = gen_surface(seed, gen, x + (k == 0) * 6 - (k == 1) * 6, 8 + (k == 2) * 6 - (k == 3) * 6);
            if (q < lo) lo = q;
            if (q > hi) hi = q;
        }
        if (h < SEA_OF(gen) + 37 && hi - lo <= 4 && lo >= SEA_OF(gen)) return x;
    }
    return dry >= 0 ? dry : x;
}

static void spawn(uint64_t seed, int gen, Player *p)
{
    int32_t x = start_x(seed, gen), z = 8;
    memset(p, 0, sizeof(*p));
    p->x = FXI(x) + 2048;
    p->z = FXI(z) + 2048;
    p->y = 0;                                           /* placed after loading */
}

static void stop_recording(void);
static void lmap_reset(void);                       /* 0.9.5 */


static void start_game(void)
{
    save_tail = 0;                                      /* 1.9: nothing of another world's save waits */
    pano_drop();                                        /* 1.2: the menus' scene used this memory */
    init_world_mem();
    world_reset(&A.w, A.save.meta.seed, &A.save);
    A.w.checkpoint = checkpoint_cb;
    stop_recording();
    A.zoom_on = A.cam = 0;
    A.bars_on = A.asleep = A.wake_ms = 0; A.sky_y = NO_TOP;   /* 1.9.8 */
    A.sneak_on = A.sprint_on = A.sprint_latch = A.sel_was = A.sel_combo = A.fov_kick = A.bob_amp = A.sneak_now = 0;   /* 0.9.4 */
    A.up_ms = 10000; A.pick_item = 0;
    sim_init(&A.sim, A.save.meta.creative);
    fx_reset();                                         /* 0.9.6 */
    move_reset(); hand_reset(); swing_reset(); body_reset(); pose_reset();                         /* 1.9.8 */
    A.latch = 0;
    A.bed_wait = 0;
    A.pick = -1;
    if (A.save.has_player) A.sim = A.save.sim;
    else spawn(A.save.meta.seed, A.w.gen, &A.sim.pl);
    A.sim.limited = gen_island(A.save.meta.seed) ? EDGE_KIND_ISLAND : A.save.meta.limited;                /* 1.2.3: world.meta says; older worlds are Unlimited */
    A.at_edge = 0;
    {                                                   /* 0.9.7: this world's statistics; a world from before has none yet */
        char sp[SAVE_PATH_MAX];
        stats_paths(sp, NULL, sizeof(sp));
        stats_load(&A.stats, sp);
        stats_count(&A.stats, &A.stats_all, SG_OPENED, 1);
        if (!A.save.has_player) stats_count(&A.stats, &A.stats_all, SG_CREATED, 1);
    }
    A.sim.creative = A.save.meta.creative;
    if (A.user[0]) snprintf(A.sim.player_list[0].name, PLAYER_NAME_MAX, "%s", A.user);   /* 1.2: your username goes with you; never set, the world's stays */
    A.sim.open = OPEN_NONE;
    map_store_init(&maps, A.save.dir);                 /* 0.8.3: this world's maps */
    maps.readonly = (uint8_t)A.save.readonly;
    A.sim.map_next = map_store_next(&maps, A.sim.map_next);   /* never hand out a number a map file already has */
    A.sim.pl.flying = 0;
    A.readonly = A.save.readonly;    /* a newer build's world: play it, never write it */
    if (A.readonly) toast("Made by a newer version: NOT saving");
    A.seen_damaged = 0;
    world_set_center(&A.w, floor_shift(fx_floor(A.sim.pl.x), 4), floor_shift(fx_floor(A.sim.pl.z), 4));
    world_set_eye(&A.w, fx_floor(A.sim.pl.y));       /* 1.6.5: deep ground far under you waits to be made */
    A.load_total = world_missing(&A.w);
    lmap_reset();                                       /* 0.9.5 */
    A.playing = 1;
    set_state(ST_LOADING);
}

static void isle_reset(void);
static void isle_after(void);                           /* 1.9.9: hints_page.h */
static int isle_leave(void);
static void new_world_begin(void);
static void finish_loading(void)
{
    int32_t x = fx_floor(A.sim.pl.x), z = fx_floor(A.sim.pl.z);
    if (!A.save.has_player && gen_island(A.w.seed)) checkpoint();   /* 1.9.9: sim_island_start has put you in the hall */
    else if (!A.save.has_player) {
        int y, k;
        for (k = 0; k < 16; k++, x += 2) {              /* 1.6.3: not on a tree's top: a few steps on to open ground */
            bid_t b;
            for (y = W_Y1(&A.w) - 1; y > W_Y0(&A.w); y--)   /* 1.6.2 */
                if (BLOCKS[world_get(&A.w, x, y, z)].solid) break;
            b = state_base(world_get(&A.w, x, y, z));
            if (!IS_LEAVES(b) && WOOD_PART(b) == WP_NONE) break;
        }
        if (k == 16) {                                  /* all trees: the first spot, as before */
            x -= 32;
            for (y = W_Y1(&A.w) - 1; y > W_Y0(&A.w); y--) if (BLOCKS[world_get(&A.w, x, y, z)].solid) break;
        }
        A.sim.pl.x = FXI(x) + 2048;
        A.sim.pl.y = FXI(y + 1);
        A.sim.fall_top = A.sim.pl.y;
        A.sim.spawn_x = x; A.sim.spawn_y = y + 1; A.sim.spawn_z = z;
        checkpoint();
    }
    isle_reset();                                       /* 1.9.9 */
    A.px = A.sim.pl.x; A.py = A.sim.pl.y; A.pz = A.sim.pl.z;
    A.tick_acc = 0;
    A.rain_lvl = A.sim.raining && !IN_NETHER(x) ? 100 : 0;   /* 0.9: a world saved in the rain opens in it */
    A.thunder_lvl = A.rain_lvl && A.sim.thundering ? 100 : 0;
    set_state(ST_GAME);
}

static void leave_game(void)
{
    if (!checkpoint()) return;        /* stay in the world rather than lose work */
    stop_recording();
    save_compact(&A.save, 0);
    A.playing = 0;
    world_reset(&A.w, 0, NULL);
    set_state(ST_TITLE);
}

/* the first world folder not in use: its path, and its number */
static int free_folder(char *dir, size_t n, const char *root)
{
    char name[32];
    int k;
    for (k = 1; k < 1000; k++) {
        snprintf(name, sizeof(name), "world%d", k);
        path_join(dir, n, root, name);
        if (!is_dir(dir)) break;
    }
    return k;
}

/* the terrains a new world can have. Default is always the newest and changes with updates; Classic is 1.0's (6), held
 * as it was, and only shows once there is a newer one to tell it from; Beta is the first (1). Names on screen only: a
 * world keeps the number it was made with. 1.9.8: both are off the list for now, as neither has copper: they come back
 * with flat and other world types once the new land and its structures are finished (set OLD_LANDS to 1). */
#ifndef OLD_LANDS
#define OLD_LANDS 0
#endif
#define TERRAIN_BETA    1
#define TERRAIN_CLASSIC 6
static int terrain_list(const char **name, int *gen)
{
    int n = 0;
    if (gen) gen[n] = GEN_VERSION;
    name[n++] = "Default";
    if (!OLD_LANDS) return n;
    if (GEN_VERSION > TERRAIN_CLASSIC) { if (gen) gen[n] = TERRAIN_CLASSIC; name[n++] = "Classic"; }
    if (gen) gen[n] = TERRAIN_BETA;
    name[n++] = "Beta";
    return n;
}

static int new_gen(void)
{
    const char *name[3];
    int gen[3], n = terrain_list(name, gen);
    return gen[A.new_terrain < n ? A.new_terrain : 0];
}

static const char *terrain_name(int gen) { return gen <= TERRAIN_BETA ? "Beta" : gen >= 7 ? "Default" : "Classic"; }   /* 1.5: 7 and 8 both */

static void create_world(void)
{
    char root[SAVE_PATH_MAX], dir[SAVE_PATH_MAX];
    WorldMeta m;
    saves_dir(root, sizeof(root));
    MKDIR(A.p.data_dir);
    MKDIR(root);
    free_folder(dir, sizeof(dir), root);
    memset(&m, 0, sizeof(m));
    m.seed = A.new_seed;
    m.creative = (uint8_t)A.new_creative;
    m.gen_version = (uint16_t)new_gen();
    m.limited = (uint8_t)A.new_limited;                 /* 1.2.3 */
    snprintf(m.name, sizeof(m.name), "%s", A.new_name);
    if (MKDIR(dir) || !save_create(&A.save, dir, &m)) {
        message(ST_PLAY, "Could not create the world.",
                A.p.is_ds ? "Check the SD card." : "Is the folder writable?", "");
        return;
    }
    start_game();
    if (!A.save.has_player) {                           /* a new world: saved with the first checkpoint */
        sim_set_difficulty(&A.sim, A.new_diff);         /* 0.9.7 */
        memcpy(A.sim.rules, A.new_rules, RULE_N);       /* 1.8.3 */
        A.sim.port_ratio = PORT_RATIO_NEW;              /* 1.2: new worlds travel 4:1 to the Ashlands; older ones keep 8:1 */
    }
}

static void screen_tick(int op, int a, int b, int craft);
static void bench_start(void);
static void open_world(const char *folder)
{
    char root[SAVE_PATH_MAX], dir[SAVE_PATH_MAX];
    saves_dir(root, sizeof(root));
    path_join(dir, sizeof(dir), root, folder);
    if (!save_open(&A.save, dir)) {
        if (A.save.too_new) message(ST_PLAY, "This world needs a newer", "version of " TITLE ".", "");
        else if (A.save.too_old) message(ST_PLAY, "This world is from an older", "version, from before 1.9.8.", "It stays here, untouched.");   /* 1.9.8 */
        else if (save_nomem) message(ST_PLAY, "Not enough memory to open", "that world just now. Nothing", "in it is changed: try again.");   /* 2.0 */
        else message(ST_PLAY, "Could not open that world.", "", "");
        return;
    }
    start_game();
}


/* ---- 0.9: a note played shows as a note floating up, in its pitch's colour (as in Beta); 0.9.1: and is heard */
#define NOTE_TICKS 20
static void note_add(int32_t x, int y, int32_t z, int pitch)
{
    int i = A.note_next;
    A.note_next = (i + 1) % NOTE_SHOW;
    A.note_from[i].x = x; A.note_from[i].y = (int16_t)y; A.note_from[i].z = z; A.note_from[i].pitch = (uint8_t)pitch;
    A.note_tick[i] = A.sim.ticks;
}

static void notes_after_tick(void)
{
    int i, n = 0;
    for (i = 0; i < A.sim.note_n; i++) note_add(A.sim.note_fx[i].x, A.sim.note_fx[i].y, A.sim.note_fx[i].z, A.sim.note_fx[i].pitch);
    if (A.sim.ticks % 20) return;
    {                                               /* 0.9.1: a disc playing from a jukebox that is gone, or empty, stops */
        int32_t jx, jy, jz;
        const BlockEnt *e;
        if (sound_disc(&jx, &jy, &jz) && (!(e = sim_ent(&A.sim, jx, jy, jz)) || e->kind != ENT_JUKEBOX || !e->s[0].count))
            sound_disc_stop();
    }
    for (i = 0; i < ENT_MAX && n < 2; i++) {          /* a playing jukebox sends up a note a second; the nearest two show */
        const BlockEnt *e = &A.sim.ent[i];
        int32_t dx, dz;
        if (e->kind != ENT_JUKEBOX || !e->s[0].count) continue;
        dx = e->x - fx_floor(A.sim.pl.x); dz = e->z - fx_floor(A.sim.pl.z);
        if (dx < -16 || dx > 16 || dz < -16 || dz > 16) continue;
        note_add(e->x, e->y, e->z, (int)((A.sim.ticks / 20 * 7 + (uint32_t)(e->x + e->z)) % NOTE_PITCHES));
        n++;
    }
}

static int note_channel(int pitch, int third)      /* Beta: sin(2 pi (pitch / 24 + third / 3)) * 0.65 + 0.35, as 0..31 */
{
    fx32 v = fx_mul(fx_sin((uint16_t)(pitch * 65536 / 24 + third * 21845)), 2662) + 1434;
    if (v < 0) v = 0;
    if (v > FX_ONE) v = FX_ONE;
    return v * 31 / FX_ONE;
}

static int notes_shown(NoteFx out[NOTE_SHOW])
{
    int i, n = 0;
    for (i = 0; i < NOTE_SHOW; i++) {
        uint32_t t0 = A.note_tick[i];
        int ms, p;
        if (!t0) continue;
        if (A.sim.ticks < t0 || A.sim.ticks - t0 >= NOTE_TICKS) { A.note_tick[i] = 0; continue; }
        ms = (int)(A.sim.ticks - t0) * 50 + A.tick_acc;
        p = A.note_from[i].pitch;
        out[n].x = FXI(A.note_from[i].x) + FX_ONE / 2;
        out[n].y = FXI(A.note_from[i].y) + FX_ONE + FX_ONE / 5 + ms * (FX_ONE / 2) / 1000;   /* half a block a second */
        out[n].z = FXI(A.note_from[i].z) + FX_ONE / 2;
        out[n].r = (uint8_t)note_channel(p, 0); out[n].g = (uint8_t)note_channel(p, 1); out[n].b = (uint8_t)note_channel(p, 2);
        out[n].pad = 0;
        n++;
    }
    return n;
}


/* 0.9.3: an achievement happened; it counts once its parent is earned, never in creative, and is kept at once */
static void earn(int a)
{
    char t[sizeof(A.toast)];
    if (A.sim.creative || gen_island(A.w.seed) || !ach_earn(&A.ach, a)) return;   /* 1.9.9: none in the tutorial */
    snprintf(t, sizeof(t), "Achievement: %s", ach_name(a));
    toast(t);
    store_settings();
}

/* runs one simulation tick and records it; 0 = the terrain is not loaded yet, nothing happened */
/* 0.9.2: shake the controller at level (0..100) for ms, unless it is shaking harder already */
static void rumble(int level, int ms)
{
    if (level > 100) level = 100;
    if (A.rumble_ms <= 0 || level >= A.rumble_lvl) { A.rumble_lvl = level; A.rumble_ms = ms; }
}

/* 0.9.6: how many particles: the PC's setting, the DSi's own few */
static int fx_level(void) { return A.p.is_ds ? (A.particles == FX_OFF ? FX_OFF : FX_DSI) : A.particles; }   /* 1.8: or none */

/* 1.9: the signs and paintings among the 1,024 block entities. Looking through all of them, three times a frame, was
 * some 2.5 ms on the DSi (each is a chest's size): now once, when a block is placed or broken, or every half second
 * (a sign or painting gone in some other way is passed over, as each use checks its kind) */
#define GRAVE_SHOW 32                       /* 2.0: every grave of yours in this realm, the newest first: looked for with the signs */
#define GRAVE_NEW COL(28, 28, 30)
#define GRAVE_OLD COL(17, 17, 19)
static int32_t grave_at[GRAVE_SHOW][3];
static int grave_n;
#define DECOR_MAX 256
#define DECOR_EVERY 15
static int16_t decor_idx[DECOR_MAX];
static int decor_n, decor_age = DECOR_EVERY, decor_full;
static void decor_find(void)
{
    int i;
    grave_n = graves_known(&A.w, &A.sim, grave_at, GRAVE_SHOW);   /* 2.0 */
    decor_n = 0; decor_full = 0;
    for (i = 0; i < ENT_MAX; i++) if (A.sim.ent[i].kind == ENT_SIGN || A.sim.ent[i].kind == ENT_PAINTING) {
        if (decor_n == DECOR_MAX) { decor_full = 1; break; }
        decor_idx[decor_n++] = (int16_t)i;
    }
    decor_age = 0;
}

/* 2.0: the player has died, and the Sim has already put them where they wake, with full health: the screen is the app's
 * own pause between the two, so a world saved on it opens at home, and a replay runs on the same */
enum { DEAD_GRAVE, DEAD_DROPPED, DEAD_KEPT, DEAD_BARE };
static void dead_begin(void)
{
    int i;
    memset(&A.dead, 0, sizeof(A.dead));
    A.dead.on = 1;
    A.dead.x = A.px; A.dead.y = A.py; A.dead.z = A.pz;
    A.dead.gx = fx_floor(A.px); A.dead.gy = fx_floor(A.py); A.dead.gz = fx_floor(A.pz);
    snprintf(A.dead.what, sizeof(A.dead.what), "%s", sim_death_text(A.sim.last_hurt));
    A.dead.how = A.sim.rules[RULE_KEEP] ? DEAD_KEPT : DEAD_BARE;
    if (A.sim.say == SAY_GRAVE_MADE) {                  /* 1.8.4: where your things wait */
        A.dead.how = DEAD_GRAVE;
        A.dead.gx = A.sim.grave_x; A.dead.gy = A.sim.grave_y; A.dead.gz = A.sim.grave_z;
    } else for (i = 0; i < DROP_MAX && A.dead.how == DEAD_BARE; i++) {   /* no room for one: they lie where you fell */
        const Drop *d = &A.sim.drop[i];
        if (d->k.count && !d->age && d->x > A.px - FXI(2) && d->x < A.px + FXI(2) && d->z > A.pz - FXI(2) && d->z < A.pz + FXI(2)) A.dead.how = DEAD_DROPPED;
    }
    A.bed_wait = A.sim.has_bed;
    A.toast_ms = 0;
    decor_age = DECOR_EVERY;                            /* the new grave is on the map at once */
}

static int step_sim(const SimIn *in)
{
    uint32_t ev;
    int hp = A.sim.health, i;
    A.px = A.sim.pl.x; A.py = A.sim.pl.y; A.pz = A.sim.pl.z;
    PROF(P_SIM, ev = sim_step_stats(&A.w, &A.sim, in, &A.stats, gen_island(A.w.seed) ? NULL : &A.stats_all));   /* 0.9.7: counts, changes nothing */
    if (ev & (SIM_EV_BROKE | SIM_EV_PLACED | SIM_EV_BOOM)) { decor_age = DECOR_EVERY; near_two = 2; }   /* 1.9: signs and paintings looked for again */
    if (ev & SIM_EV_STALL) { A.stalls++; A.stalled = 1; return 0; }
    if (A.sim.health < hp) rumble(50 + hp - A.sim.health, 200);   /* 0.9.2: a short shake when hurt */
    for (i = 0; i < A.sim.snd_n; i++) if (A.sim.snd[i].id == SND_EXPLODE) {   /* and a harder one for a blast nearby */
        int32_t dx = A.sim.snd[i].x - fx_floor(A.sim.pl.x), dy = A.sim.snd[i].y - fx_floor(A.sim.pl.y);
        int32_t dz = A.sim.snd[i].z - fx_floor(A.sim.pl.z), d;
        dx = dx < 0 ? -dx : dx; dy = dy < 0 ? -dy : dy; dz = dz < 0 ? -dz : dz;
        d = dx > dy ? (dx > dz ? dx : dz) : (dy > dz ? dy : dz);
        if (d < 16) rumble(100 - (int)d * 4, 400);
    }
    sound_listen(A.sim.pl.x, A.sim.pl.y + EYE_H, A.sim.pl.z);   /* 0.9.1: this tick's sounds, heard from the eye */
    {                                                /* 1.9.8: a slow tool's quiet knock, and the clink of one that can't mine this */
        SoundEv snd[SND_MAX];
        int n = 0, wrong = A.sim.digging && !sim_can_mine(world_get(&A.w, A.sim.dig_x, A.sim.dig_y, A.sim.dig_z), sim_held(&A.sim));
        for (i = 0; i < A.sim.snd_n && i < SND_MAX; i++) {
            const SoundEv *e = &A.sim.snd[i];
            int mine = e->id == SND_DIG && A.sim.digging && e->x == A.sim.dig_x && e->y == A.sim.dig_y && e->z == A.sim.dig_z;
            if (mine && swing_quiet(&A.sim)) continue;
            snd[n] = *e;
            if (mine && wrong) snd[n].arg = SND_DIG_WRONG;
            n++;
        }
        sound_events(snd, n);
    }
    swing_tick(&A.sim, ev); body_tick(&A.sim, ev);
    fx_tick(&A.w, &A.sim, fx_level());               /* 0.9.6: particles from what happened, read only */
    move_sounds(&A.w, &A.sim);                       /* 1.9.8: what opened or shut */
    hand_tick(&A.w, &A.sim, fx_level());
    pose_tick(&A.w, &A.sim);
    {                                                   /* 0.9: the rain fades in and out */
        int wet = A.sim.raining && !IN_NETHER(fx_floor(A.sim.pl.x)), storm = wet && A.sim.thundering;
        A.rain_lvl += wet ? (A.rain_lvl < 100) : -(A.rain_lvl > 0);
        A.thunder_lvl += storm ? (A.thunder_lvl < 100) : -(A.thunder_lvl > 0);
    }
    if (A.recording) rec_tick(&A.rec, in);
    if (ev & SIM_EV_NO_ITEM) toast(sim_held(&A.sim) == I_BOW ? "No arrows" : "Nothing to place");
    if (ev & SIM_EV_FLY_ON) toast("Flying");
    if (ev & SIM_EV_FLY_OFF) toast("Walking");
    if (ev & SIM_EV_CRAFT_FAIL) toast(A.sim.creative ? "Creative: take items instead" : "Not enough materials");
    if (ev & SIM_EV_FULL) toast("Too many chests, furnaces and signs");
    if (ev & SIM_EV_CAUGHT) toast("Caught a fish");   /* 0.8 */
    if (ev & SIM_EV_CLICK) {                        /* 0.9: a note block tuned, a disc in or out */
        RayHit r = player_raycast(&A.w, &A.sim.pl);
        char t[sizeof(A.toast)];
        if (r.hit && music_status(&A.w, &A.sim, r.x, r.y, r.z, t, sizeof(t))) toast(t);
        else if (r.hit && painting_kind(&A.w, &A.sim, r.x, r.y, r.z) >= 0)   /* 0.9.7: stepped to another picture: its name */
            toast(painting_title(painting_kind(&A.w, &A.sim, r.x, r.y, r.z)));
    }
    notes_after_tick();
    if (ev & SIM_EV_ATE) toast("Ate");
    if (ev & SIM_EV_TOOL_BROKE) toast("Worn out: repair it at a crafting table");   /* 1.6.4: it stays, as a stub */
    if (ev & SIM_EV_TAMED) toast("Tamed! Use it again to make it sit or follow");
    if ((ev & SIM_EV_RIDE) && A.sim.riding) toast("Riding - sneak to get off");   /* 0.9.1: not on getting out */
    if (ev & SIM_EV_LIT) toast("The portal is lit");
    if (ev & SIM_EV_PORTAL) {   /* 1.9.8: the realm by its name */
        char rn[32];
        snprintf(rn, sizeof(rn), "The %s", realm_name(realm_of(fx_floor(A.sim.pl.x))));
        toast(rn);
    }
    if ((ev & SIM_EV_EDGE) && !A.at_edge) toast(A.sim.limited == EDGE_KIND_ISLAND ? "The sea goes on, but this map ends here" : A.sim.limited ? "The edge of this Limited world" : "The edge of the world");   /* 1.2.3 */
    A.at_edge = (ev & SIM_EV_EDGE) != 0;
    if (ev & SIM_EV_SLEPT) toast("Good morning!");   /* 0.8; 1.8.2: the bed was home already */
    switch (A.sim.say) {                            /* 1.8.2 */
    case SAY_SPAWN_SET: toast("Spawn point set!"); break;
    case SAY_SPAWN_RISK: toast("Spawn point set! Out here, sleep is a risk"); break;
    case SAY_FIRE_OUT: toast("It's out: light it with flint and steel"); break;
    case SAY_SLEEP_RISK: toast("Sleeping out in the open..."); break;
    case SAY_AMBUSH: toast("Something woke you!"); break;
    case SAY_GRAVE_BACK: toast("Everything is back"); break;   /* 1.8.4 */
    case SAY_GRAVE_FULL: toast("No room for all of it: the rest stays"); break;
    case SAY_FROST: toast("A Frost Construct! It guards against monsters"); break;
    default: break;
    }
    if (ev & SIM_EV_NO_SLEEP)
        toast(sim_bed_time(&A.sim) ? "You may not rest now, there are monsters nearby" : "You can only sleep at night");
    if (A.bed_wait && !(ev & SIM_EV_DIED)) {       /* 0.8.3: the first tick back, the bed was looked for */
        if (!A.sim.has_bed) toast("Your home bed was missing or blocked");
        A.bed_wait = 0;
    }
    if (ev & SIM_EV_DIED) dead_begin();             /* 0.6.1: what did it; 2.0: on a screen of its own */
    for (i = 0; i < A.sim.ach_n; i++) earn(A.sim.ach[i]);   /* 0.9.3: last, so its toast shows */
    if (A.sim.limited == EDGE_KIND_ISLAND) isle_after();   /* 1.9.9 */
    return 1;
}

static void stop_recording(void)
{
    if (!A.recording) return;
    A.recording = 0;
    toast(rec_finish(&A.rec, &A.sim) ? "Replay saved" : "Replay failed");
}

/* 0.9.4: is the player sneaking? Held, or with toggle sneak on, toggled (but held while flying or riding: B sinks,
 * and sneaking gets off a pig) */
static int sneaking(uint32_t held)
{
    if (A.toggle_sneak && !A.sim.pl.flying && !A.sim.riding) return A.sneak_on;
    return (held & K_SNEAK) != 0;
}

/* 0.9.4: the item to pick for a block: the one that places it */
static item_t pick_of(bid_t b)
{
    switch (state_base(b)) {
    case B_WALL_SIGN: return B_SIGN;
    case B_COCOA: return I_COCOA_BEANS;                 /* 1.5 */
    case B_BIRCH_WALL_SIGN: case B_SPRUCE_WALL_SIGN: case B_JUNGLE_WALL_SIGN: case B_ACACIA_WALL_SIGN: case B_DARK_OAK_WALL_SIGN:
        return WOOD_BLOCK(WOOD_OF(state_base(b)), WP_SIGN);   /* 1.5 */
    case B_WIRE: return I_REDSTONE;
    case B_WHEAT: return I_SEEDS;
    case B_FARMLAND: return B_DIRT;
    case B_PISTON_HEAD: case B_FIRE: case B_PORTAL: case B_LOCKED_CHEST: return 0;
    default: return (item_t)state_base(b);
    }
}

/* 0.9.4: sprinting, toggle sneak and pick block, once a frame. Sprinting is asked for by double-tapping forward
 * (within 0.3 s), by the Sprint key or the left stick's click while going forward, or on the DSi by SELECT with the
 * d-pad's up; it stays asked for until forward is let go or the Sim stops it (a wall, hunger, sneaking) */
static void move_extras(const Input *in, int ms)
{
    int up = (in->held & K_UP) != 0;
    if (in->pressed & K_UP) {
        if (A.up_ms < 300) A.sprint_latch = 1;
        A.up_ms = 0;
    } else if (A.up_ms < 10000) A.up_ms += ms;
    if (A.toggle_sprint) {                              /* 1.1: the Sprint key (DSi: SELECT with up) turns it on and off; */
        if ((in->pressed & K_SPRINT) || (A.p.is_ds && up && (in->pressed & K_FLY))) A.sprint_on = !A.sprint_on;   /* on, */
        if (A.sprint_on && up) A.sprint_latch = 1;      /* going forward sprints whenever the Sim lets it */
    } else if (up && ((in->held & K_SPRINT) || (A.p.is_ds && (in->held & K_FLY)))) A.sprint_latch = 1;
    if (!up) A.sprint_latch = 0;
    A.fov_kick += A.sim.sprinting ? ms / 2 : -(ms / 2);
    A.fov_kick = A.fov_kick < 0 ? 0 : A.fov_kick > 100 ? 100 : A.fov_kick;
    if (!A.toggle_sneak || A.sim.riding) A.sneak_on = 0;
    else if (in->pressed & K_SNEAK) A.sneak_on = !A.sneak_on;
    if (in->pressed & K_PICK) {                         /* the hotbar's slot with it, or in creative, it put there */
        RayHit r = player_raycast(&A.w, &A.sim.pl);
        item_t it = r.hit ? pick_of(world_get(&A.w, r.x, r.y, r.z)) : 0;
        int i, to = -1;
        if (!it) return;
        for (i = 0; i < HOTBAR_N; i++) if (A.sim.inv.s[i].count && A.sim.inv.s[i].item == it) { A.sim.inv.sel = (uint8_t)i; return; }
        if (!A.sim.creative) return;
        if (!A.sim.inv.s[A.sim.inv.sel].count) to = A.sim.inv.sel;
        for (i = 0; i < HOTBAR_N && to < 0; i++) if (!A.sim.inv.s[i].count) to = i;
        A.sim.inv.sel = (uint8_t)(to < 0 ? A.sim.inv.sel : to);
        A.pick_item = it;
    }
}

static int tick(uint32_t held)
{
    SimIn t;
    fx32 x0 = A.sim.pl.x, z0 = A.sim.pl.z, dx, dz, d;
    memset(&t, 0, sizeof(t));
    t.fwd = (int8_t)(!!(held & K_UP) - !!(held & K_DOWN));
    t.strafe = (int8_t)(!!(held & K_RIGHT) - !!(held & K_LEFT));
    t.jump = !!(held & K_JUMP);
    t.down = (uint8_t)sneaking(held);                   /* 0.9.4: or toggled */
    t.held = (uint8_t)((held & K_BREAK ? SIM_BREAK : 0) | (held & K_PLACE ? SIM_PLACE : 0)
                       | (A.sprint_latch ? SIM_SPRINT : 0) | (A.autojump ? SIM_AUTOJUMP : 0));   /* 0.9.4 */
    t.press = A.latch;
    t.sel = A.sim.inv.sel;
    t.yaw = A.sim.pl.yaw;
    t.pitch = A.sim.pl.pitch;
    if (A.drop_latch) { t.op = OP_DROP; t.a = A.sim.inv.sel; }   /* 0.9.2: a controller's X throws the held stack */
    else if (A.pick_item) { t.op = OP_PICK; t.a = (uint8_t)(A.pick_item & 255); t.b = (uint8_t)(A.pick_item >> 8); }   /* 0.9.4 */
    if (!step_sim(&t)) return 0;
    if (!A.drop_latch) A.pick_item = 0;
    if ((t.held & SIM_SPRINT) && !A.sim.sprinting) A.sprint_latch = 0;   /* 0.9.4: stopped (or could not start) */
    A.bob_was = A.bob_walk;                             /* 0.9.4: view bobbing follows the ground walked */
    A.sneak_now = t.down && !A.sim.pl.flying && !A.sim.riding;
    dx = A.sim.pl.x - x0; dz = A.sim.pl.z - z0;
    dx = dx < 0 ? -dx : dx; dz = dz < 0 ? -dz : dz;
    d = dx > dz ? dx + dz / 2 : dz + dx / 2;            /* about the distance */
    if (A.sim.pl.on_ground && !A.sim.pl.flying && !A.sim.riding && d < FX_ONE) {
        A.bob_walk += d;
        A.bob_amp += d > 300 ? 1024 : -1024;
    } else A.bob_amp -= 1024;
    A.bob_amp = A.bob_amp < 0 ? 0 : A.bob_amp > 4096 ? 4096 : A.bob_amp;
    A.latch = 0;
    A.drop_latch = 0;
    held_map_tick();                                    /* 0.8.3 */
    return 1;
}

/* a screen action: one paused tick, so the world does not move while a screen is open */
static void screen_tick(int op, int a, int b, int craft)
{
    SimIn t;
    memset(&t, 0, sizeof(t));
    t.held = SIM_PAUSED;
    t.op = (uint8_t)op; t.a = (uint8_t)a; t.b = (uint8_t)b; t.craft = (uint16_t)craft;   /* 1.4.1: past 255 recipes */
    t.sel = A.sim.inv.sel; t.yaw = A.sim.pl.yaw; t.pitch = A.sim.pl.pitch;
    step_sim(&t);
}

static void turn(int dx, int dy)
{
    int pitch, sp = 20 + 14 * A.look;
    if (A.zoomed) sp /= 4;                              /* 0.7.5: slower while zoomed, so aiming stays steady */
    A.sim.pl.yaw = (uint16_t)(A.sim.pl.yaw - dx * sp);
    pitch = A.sim.pl.pitch - (A.invert ? -dy : dy) * sp;
    if (pitch > PITCH_MAX) pitch = PITCH_MAX;
    if (pitch < -PITCH_MAX) pitch = -PITCH_MAX;
    A.sim.pl.pitch = (int16_t)pitch;
}

/* ---------------------------------------------------------------- 0.9.2: a game controller
 * The platform passes the controller as it is; here it becomes the same K_ bits as keys and buttons (so a tick's
 * SimIn is made just as before and replays match), stick look, and menu focus. Gamepad settings are the PC's */
#define PAD_LT 0x00400u                                 /* the triggers and the left stick's directions as more */
#define PAD_RT 0x00800u                                 /* bits, in places XInput leaves free */
#define PAD_SU 0x10000u
#define PAD_SD 0x20000u
#define PAD_SL 0x40000u
#define PAD_SR 0x80000u

static uint32_t pad_bits(const Pad *p)
{
    uint32_t b = p->buttons, was = A.pad_prev;
    const int on = 13000, off = 9000;                   /* past 40% to start, back under 27% to stop: no flicker */
    if (p->lt > ((was & PAD_LT) ? 20 : 40)) b |= PAD_LT;
    if (p->rt > ((was & PAD_RT) ? 20 : 40)) b |= PAD_RT;
    if (p->ly > ((was & PAD_SU) ? off : on)) b |= PAD_SU;
    if (p->ly < -((was & PAD_SD) ? off : on)) b |= PAD_SD;
    if (p->lx < -((was & PAD_SL) ? off : on)) b |= PAD_SL;
    if (p->lx > ((was & PAD_SR) ? off : on)) b |= PAD_SR;
    return b;
}

typedef struct { uint32_t pad, k; } PadMap;
static const PadMap PAD_GAME[] = {
    { PAD_SU, K_UP }, { PAD_SD, K_DOWN }, { PAD_SL, K_LEFT }, { PAD_SR, K_RIGHT },
    { PAD_A, K_JUMP }, { PAD_B, K_SNEAK }, { PAD_RT, K_BREAK }, { PAD_LT, K_PLACE }, { PAD_Y, K_CRAFT },
    { PAD_X, K_DROP }, { PAD_START, K_PAUSE }, { PAD_BACK, K_FLY },
    { PAD_LS, K_SPRINT }, { PAD_RS, K_ZOOM }, { PAD_DOWN, K_PICK },   /* 0.9.4: left click sprints (zoom went to the right) */
    { PAD_RB | PAD_RIGHT, K_NEXT }, { PAD_LB | PAD_LEFT, K_PREV } };
static const PadMap PAD_MENU[] = {
    { PAD_UP | PAD_SU, K_MUP }, { PAD_DOWN | PAD_SD, K_MDOWN }, { PAD_LEFT | PAD_SL, K_MLEFT },
    { PAD_RIGHT | PAD_SR, K_MRIGHT }, { PAD_A, K_OK }, { PAD_B, K_BACK }, { PAD_Y, K_CRAFT }, { PAD_X, K_DROP },
    { PAD_START, K_PAUSE }, { PAD_RB, K_NEXT }, { PAD_LB, K_PREV } };

/* this frame's input with the controller's buttons added to the keys' */
static void pad_merge(const Input *in)
{
    const PadMap *t = A.state == ST_GAME ? PAD_GAME : PAD_MENU;
    int i, n = A.state == ST_GAME ? (int)(sizeof(PAD_GAME) / sizeof(PAD_GAME[0])) : (int)(sizeof(PAD_MENU) / sizeof(PAD_MENU[0]));
    uint32_t b, pr;
    A.min = *in;
    A.pad_press = 0;
    A.pad_on = in->pad.on;
    if (!in->pad.on) { A.pad_prev = 0; A.look_rx = A.look_ry = 0; return; }
    b = pad_bits(&in->pad);
    pr = b & ~A.pad_prev;
    A.pad_prev = b;
    for (i = 0; i < n; i++) {
        if (b & t[i].pad) A.min.held |= t[i].k;
        if (pr & t[i].pad) A.pad_press |= t[i].k;
    }
    A.min.pressed |= A.pad_press;
    if (A.state == ST_GAME && (pr & PAD_UP)) A.pad_map = 1;   /* the d-pad's up changes the map */
}

/* a stick from -32768..32767 to -1024..1024: nothing in the middle 21%, then a curve between straight and
 * squared, so small moves aim finely and a full push turns fast */
static int stick_curve(int v)
{
    const int dz = 7000;
    int a = v < 0 ? -v : v, s;
    if (a <= dz) return 0;
    if (a > 32767) a = 32767;
    s = (a - dz) * 1024 / (32767 - dz);
    s = (s * s + s * 1024) / 2048;
    return v < 0 ? -s : s;
}

/* the right stick looks: right turns right, up looks up (unless inverted) */
static void pad_look(const Pad *p, int ms)
{
    int rate = 12 + 12 * A.pad_look, dyaw, dpitch, pitch;   /* yaw steps a ms at full tilt: 1 about 130, 5 about 400 degrees a second */
    if (A.zoomed) rate /= 4;
    if (ms > 100) ms = 100;
    A.look_rx += stick_curve(p->rx) * rate * ms;
    A.look_ry += stick_curve(p->ry) * rate * ms * 3 / 4;
    dyaw = A.look_rx / 1024; A.look_rx -= dyaw * 1024;
    dpitch = A.look_ry / 1024; A.look_ry -= dpitch * 1024;
    A.sim.pl.yaw = (uint16_t)(A.sim.pl.yaw - dyaw);
    pitch = A.sim.pl.pitch + (A.pad_invert ? -dpitch : dpitch);
    if (pitch > PITCH_MAX) pitch = PITCH_MAX;
    if (pitch < -PITCH_MAX) pitch = -PITCH_MAX;
    A.sim.pl.pitch = (int16_t)pitch;
}

/* a menu direction held: again after 0.4 s, then 8 times a second */
static void nav_repeat(int ms)
{
    uint32_t d = A.min.held & (K_MUP | K_MDOWN | K_MLEFT | K_MRIGHT);
    if (A.state == ST_GAME || !d || d != A.nav_dirs) { A.nav_dirs = d; A.nav_ms = 0; return; }
    A.nav_ms += ms;
    if (A.nav_ms >= 400) { A.min.pressed |= d; A.nav_ms -= 120; }
}

/* ---------------------------------------------------------------- hotbar */
static int hot_x(const Canvas *c) { return (c->w - HOTBAR_N * 20) / 2; }
#define HOT_Y 170

static void draw_hotbar(Canvas *c)
{
    int i, x0 = hot_x(c);
    for (i = 0; i < HOTBAR_N; i++)
        draw_slot(c, x0 + i * 20, HOT_Y, 20, &A.sim.inv.s[i], i == A.sim.inv.sel, !A.sim.creative);
}

static uint16_t tone(uint16_t c, int d)             /* lighter (d > 0) or darker, per channel */
{
    int r = (c & 31) + d, g = ((c >> 5) & 31) + d, b = ((c >> 10) & 31) + d;
    r = r < 0 ? 0 : r > 31 ? 31 : r; g = g < 0 ? 0 : g > 31 ? 31 : g; b = b < 0 ? 0 : b > 31 ? 31 : b;
    return COL(r, g, b);
}

/* 1.9.8: health, food, armor and air as bars of 100 points with a mark at every ten, each with its own picture, so
 * nobody has to tell them by colour alone. Our own drawings, 7 x 7, a bit a pixel */
enum { BAR_HEALTH, BAR_FOOD, BAR_ARMOR, BAR_AIR, BAR_N };
#define BAR_LEN 80                                      /* pixels for the 100 points: a mark every 8 */
#define BAR_W (BAR_LEN + 8)                             /* with the picture */
static const uint8_t BAR_ICON[BAR_N][7] = {
    { 0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08, 0x00 },       /* a heart */
    { 0x0C, 0x10, 0x36, 0x7F, 0x7F, 0x3E, 0x14 },       /* an apple */
    { 0x63, 0x7F, 0x7F, 0x3E, 0x3E, 0x3E, 0x1C },       /* a chestplate */
    { 0x1C, 0x22, 0x51, 0x41, 0x41, 0x22, 0x1C },       /* a bubble */
};
static const uint16_t BAR_COL[BAR_N] = { COL(29, 5, 5), COL(28, 15, 4), COL(24, 24, 26), COL(13, 22, 31) };

/* the colour of a worn piece of armor (1.9.8: copper goes green as it wears) */
static uint16_t armor_col(const Slot *k)
{
    uint8_t c[3];
    armor_rgb(k->item, copper_stage(k), c);
    return COL(c[0] >> 3, c[1] >> 3, c[2] >> 3);
}

/* v and trail in 256ths of a point; right: the picture at the right end and the bar filling from there (the PC's food) */
/* 2.0: for food the trail is what the held food would add */
static void bar_draw(Canvas *c, int x, int y, int kind, int v, int trail, int right)
{
    int bx = right ? x : x + 8, ix = right ? x + BAR_LEN + 1 : x, n, m, i, j;
    uint16_t back = COL(3, 3, 4), lit = BAR_COL[kind];
    n = (v * BAR_LEN + 25599) / 25600; m = (trail * BAR_LEN + 25599) / 25600;   /* a last point always shows */
    n = n < 0 ? 0 : n > BAR_LEN ? BAR_LEN : n;
    m = m < n ? n : m > BAR_LEN ? BAR_LEN : m;
    fill(c, x, y, BAR_W, 7, back);
    for (j = 0; j < 7; j++) for (i = 0; i < 7; i++)
        if (BAR_ICON[kind][j] & (0x40 >> i)) fill(c, ix + i, y + j, 1, 1, lit);
    if (kind == BAR_ARMOR) {                            /* each piece worn, as long as what it guards, helmet first */
        int k, at = 0, sum = 0, all = sim_armor(&A.sim);
        for (k = 0; k < ARMOR_N && all; k++) {
            int to;
            sum += sim_armor_piece(&A.sim, k);
            to = sum * n / all;
            if (to > n) to = n;
            if (to > at) fill(c, bx + at, y + 1, to - at, 5, armor_col(&A.sim.armor[k]));
            at = to > at ? to : at;
        }
    } else fill(c, right ? bx + BAR_LEN - n : bx, y + 1, n, 5, lit);
    if (m > n) fill(c, right ? bx + BAR_LEN - m : bx + n, y + 1, m - n, 5, kind == BAR_FOOD ? COL(31, 27, 17) : COL(31, 25, 22));
    for (i = 0; i < BAR_LEN; i++) {                     /* lighter along the top, darker below; and the marks */
        uint16_t *px;
        if (bx + i < 0 || bx + i >= c->w || y < 0 || y + 6 >= c->h) continue;
        px = c->px + (y + 1) * c->w + bx + i;
        if ((right ? BAR_LEN - 1 - i : i) < m) { px[0] = tone(px[0], 4); px[4 * c->w] = tone(px[4 * c->w], -5); }
        if (i && i % 8 == 0) for (j = 0; j < 5; j++) px[j * c->w] = tone(px[j * c->w], px[j * c->w] == back ? 5 : -7);
    }
}

/* 2.0: how much a food fills, of 100, and what eating the held one (or a slice of the cake you look at) would add now */
static int food_of(item_t it) { const ItemInfo *t = it ? item_info(it) : NULL; return t ? t->food : 0; }
static int food_gain(void)
{
    int f = A.see_cake ? CAKE_FOOD : food_of(sim_held(&A.sim));
    return A.sim.creative || !A.sim.rules[RULE_HUNGER] ? 0 : A.sim.food + f > FOOD_MAX ? FOOD_MAX - A.sim.food : f;
}
/* and the same beside a food's name: the bar's apple and the number, if there is room up to right */
static void food_tag(Canvas *c, int x, int y, int right, item_t it)
{
    char b[8];
    int i, j;
    if (!food_of(it)) return;
    snprintf(b, sizeof(b), "+%d", food_of(it));
    if (x + 9 + text_w(b, 1) > right) return;
    for (j = 0; j < 7; j++) for (i = 0; i < 7; i++)
        if (BAR_ICON[BAR_FOOD][j] & (0x40 >> i)) fill(c, x + i, y + 1 + j, 1, 1, BAR_COL[BAR_FOOD]);
    text(c, x + 9, y, b, COL(31, 27, 17), 1);
}

/* the DSi draws a bar in steps of two pixels, so a slow change redraws its top screen no more often than it shows */
#define DS_BAR(v) (((v) * (BAR_LEN / 2) + 99) / 100)
static int air_pct(void) { return (A.sim.air * 100 + AIR_MAX - 1) / AIR_MAX; }

/* 1.9.8: the PC's bars glide to where they should be, and a hit leaves a pale trail for a moment */
static void bars_step(int ms)
{
    int want[BAR_N], i;
    want[BAR_HEALTH] = A.sim.health * 256; want[BAR_FOOD] = A.sim.food * 256;
    want[BAR_ARMOR] = sim_armor(&A.sim) * 256; want[BAR_AIR] = air_pct() * 256;
    for (i = 0; i < BAR_N; i++) {
        int d = want[i] - A.bar[i], go = d * (ms > 120 ? 120 : ms) / 120;
        if (!A.bars_on || (d > -64 && d < 64)) A.bar[i] = want[i];
        else A.bar[i] += go ? go : d > 0 ? 1 : -1;
    }
    if (!A.bars_on || A.bar_trail < A.bar[BAR_HEALTH]) A.bar_trail = A.bar[BAR_HEALTH];
    else A.bar_trail -= 256 * 45 * (ms > 100 ? 100 : ms) / 1000;   /* 45 points a second */
    A.bars_on = 1;
}

/* the bars and digging progress on the 3D screen. The DSi keeps them at the top right;
 * 0.7.6: the PC has them just above the hotbar, health and armor on the left, food and air on the right */
static void draw_status(Canvas *top)
{
    if (!A.sim.creative) {
        int ds = A.p.is_ds, lx = ds ? top->w - BAR_W - 3 : hot_x(top), rx = ds ? lx : hot_x(top) + HOTBAR_N * 20 - BAR_W, i;
        int ar = sim_armor(&A.sim), hy = ds ? 3 : HOT_Y - 9, fy = ds ? 12 : HOT_Y - 9;
        int ay = ds ? 21 : HOT_Y - 18, by = ds ? (ar ? 30 : 21) : HOT_Y - 18, v[BAR_N], trail = 0, more = food_gain();
        if (ds) {
            v[BAR_HEALTH] = A.sim.health; v[BAR_FOOD] = A.sim.food; v[BAR_ARMOR] = ar; v[BAR_AIR] = air_pct();
            for (i = 0; i < BAR_N; i++) v[i] = DS_BAR(v[i]) * 25600 / (BAR_LEN / 2);
        } else {
            for (i = 0; i < BAR_N; i++) v[i] = A.bar[i];
            trail = A.bar_trail;
        }
        bar_draw(top, lx, hy, BAR_HEALTH, v[BAR_HEALTH], trail, 0);
        bar_draw(top, rx, fy, BAR_FOOD, v[BAR_FOOD], !more ? 0 : ds ? DS_BAR(A.sim.food + more) * 25600 / (BAR_LEN / 2) : (A.sim.food + more) * 256, !ds);   /* 2.0 */
        if (ar) bar_draw(top, lx, ay, BAR_ARMOR, v[BAR_ARMOR], 0, 0);
        if (A.sim.air < AIR_MAX) bar_draw(top, rx, by, BAR_AIR, v[BAR_AIR], 0, !ds);
    }
    if (A.sim.dig && A.sim.dig_need && A.p.is_ds) {     /* 0.9.6: the block shows its cracks now; the DSi's small screen keeps the bar too */
        int w = 24 * A.sim.dig / A.sim.dig_need;
        fill(top, top->w / 2 - 12, top->h / 2 + 8, 24, 3, COL(2, 2, 2));
        fill(top, top->w / 2 - 12, top->h / 2 + 8, w > 24 ? 24 : w, 3, COL(31, 31, 31));
    }
}

/* ---------------------------------------------------------------- 0.7.5 minimap, coordinates and wear
 * The map shows the top block of each spot from above, north up, one pixel a block (two on the DSi's large
 * map). Each column's 256 top colours are kept and redone only when that column changes, a few a frame. */
#define MAP_C 9                             /* columns kept each way: covers the largest map */
typedef struct { int32_t cx, cz; uint32_t serial, sum; uint8_t ok; int16_t h[256]; uint16_t c[256];
                 uint8_t px_ok; uint32_t px_key; uint16_t px[256]; } MapCol;   /* 1.6.2: h 16-bit; 1.9: px, shaded */
static MapCol map_cols[MAP_C * MAP_C];
static uint16_t tex_avg[T_COUNT];           /* each texture's average colour, from its opaque pixels */
static uint32_t map_gen;                    /* goes up whenever a column's colours are redone */

static void map_init(void)
{
    int t, i;
    for (t = 0; t < T_COUNT; t++) {
        int r = 0, g = 0, b = 0, n = 0;
        for (i = 0; i < 256; i++) {
            uint16_t p = tex_px[t][i];
            if (!(p & 0x8000)) continue;
            r += p & 31; g += (p >> 5) & 31; b += (p >> 10) & 31; n++;
        }
        tex_avg[t] = n ? COL(r / n, g / n, b / n) : COL(0, 0, 0);
    }
    memset(map_cols, 0, sizeof(map_cols));
}

static uint32_t col_sum(const Column *c)
{
    /* 0.8.1: block changes only; a column redrawn for its neighbour's sake (its rev moves) looks the same */
    return c->serial * 2654435761u + c->edits;
}

static MapCol *map_slot(int32_t cx, int32_t cz)
{
    int ix = (int)(((cx % MAP_C) + MAP_C) % MAP_C), iz = (int)(((cz % MAP_C) + MAP_C) % MAP_C);
    return &map_cols[iz * MAP_C + ix];
}

static void map_build(MapCol *m, const Column *c)
{
    int i;
    for (i = 0; i < 256; i++) {
        int sy, y = NO_TOP;
        bid_t id = B_AIR;
        for (sy = W_SY1(&A.w) - 1; sy >= W_SY0(&A.w) && y == NO_TOP; sy--) {
            const Section *blk = &c->sec[sy]->s;
            int k;
            if (!c->sec[sy]->s.nonair) continue;
            for (k = 15; k >= 0; k--) {             /* 0.8.1: read the section straight, not a world lookup a cell */
                id = sec_get(blk, CIDX(i & 15, k, i >> 4));
                if (id != B_AIR) { y = sy * 16 + k; break; }
            }
        }
        m->h[i] = (int16_t)(y == NO_TOP ? W_Y0(&A.w) : y);
        m->c[i] = y == NO_TOP ? COL(1, 1, 2) : tex_avg[BLOCKS[id].tex[2]];
    }
    m->cx = c->cx; m->cz = c->cz; m->serial = c->serial; m->sum = col_sum(c); m->ok = 1;
    m->px_ok = 0;
    map_gen++;
}

/* redo up to max stale columns within r columns of the player, nearest first */
static void map_update(int r, int max)
{
    int32_t pcx = floor_shift(fx_floor(A.sim.pl.x), 4), pcz = floor_shift(fx_floor(A.sim.pl.z), 4);
    int ring, dx, dz;
    if (r > MAP_C / 2) r = MAP_C / 2;
    for (ring = 0; ring <= r && max > 0; ring++)
        for (dz = -ring; dz <= ring && max > 0; dz++)
            for (dx = -ring; dx <= ring && max > 0; dx++) {
                const Column *c;
                MapCol *m;
                if (dx != -ring && dx != ring && dz != -ring && dz != ring) continue;
                c = world_column(&A.w, pcx + dx, pcz + dz);
                if (!c) continue;
                m = map_slot(c->cx, c->cz);
                if (m->ok && m->cx == c->cx && m->cz == c->cz && m->serial == c->serial && m->sum == col_sum(c)) continue;
                map_build(m, c);
                max--;
            }
}

/* 0.8.2: the kept column for cx, cz, or NULL when it is not loaded yet */
static const MapCol *map_col_at(int32_t cx, int32_t cz)
{
    const MapCol *m = map_slot(cx, cz);
    return m->ok && m->cx == cx && m->cz == cz ? m : NULL;
}

static const char *const FACING[8] = { "S", "SE", "E", "NE", "N", "NW", "W", "SW" };   /* yaw 0 faces +z: south */
static const char *facing(void) { return FACING[((A.sim.pl.yaw + 4096) >> 13) & 7]; }

/* 1.9: a kept column's 256 spots as the map shows them, sunlit from the north (its row 0 by the column north of it, mn),
 * made once and kept until the column or its north neighbour changes: the map redraws when you move a block, and on
 * the DSi shading every spot each time was some 9 ms */
static uint32_t map_px_key(const MapCol *mn) { return mn ? (mn->sum ^ mn->serial * 2654435761u) | 1u : 0; }
static const uint16_t *map_px(MapCol *m, const MapCol *mn)
{
    uint32_t key = map_px_key(mn);
    int i;
    if (m->px_ok && m->px_key == key) return m->px;
    for (i = 0; i < 256; i++) {
        uint16_t col = m->c[i];
        int hn = i >= 16 ? m->h[i - 16] : mn ? mn->h[240 + i] : m->h[i];
        if (m->h[i] != hn) col = tone(col, m->h[i] > hn ? 3 : -3);
        m->px[i] = col;
    }
    m->px_ok = 1; m->px_key = key;
    return m->px;
}

/* a cross on the map, held at the edge when its place is off it: your grave (1.8.4), a flare (1.9.8) */
static void map_cross(Canvas *c, int x0, int y0, int nw, int nh, int scale, int32_t gx, int32_t gz, uint16_t col)
{
    int px, py;
    gx = gx < 1 ? 1 : gx > nw - 2 ? nw - 2 : gx;
    gz = gz < 1 ? 1 : gz > nh - 2 ? nh - 2 : gz;
    px = x0 + (int)gx * scale + scale / 2; py = y0 + (int)gz * scale + scale / 2;
    fill(c, px - 1, py - 3, 3, 7, COL(0, 0, 0)); fill(c, px - 3, py - 2, 7, 3, COL(0, 0, 0));
    fill(c, px, py - 2, 1, 5, col); fill(c, px - 2, py - 1, 5, 1, col);
}

static int isle_at_beam(int32_t *x, int32_t *z);
static void draw_map(Canvas *c, int x0, int y0, int w, int h, int scale)
{
    int32_t gx, gz;
    int32_t bx = fx_floor(A.sim.pl.x), bz = fx_floor(A.sim.pl.z);
    int nw = w / scale, nh = h / scale, i, j, t;
    int direct = x0 >= 0 && y0 >= 0 && x0 + nw * scale <= c->w && y0 + nh * scale <= c->h && !IN_NETHER(bx);
    if (!direct) fill(c, x0 - 1, y0 - 1, w + 2, h + 2, COL(20, 20, 22));
    else {                                  /* 0.8.2: the frame and any strip the spots leave, not under the spots too */
        fill(c, x0 - 1, y0 - 1, w + 2, 1, COL(20, 20, 22));
        fill(c, x0 - 1, y0 + nh * scale, w + 2, h + 1 - nh * scale, COL(20, 20, 22));
        fill(c, x0 - 1, y0, 1, nh * scale, COL(20, 20, 22));
        fill(c, x0 + nw * scale, y0, w + 1 - nw * scale, nh * scale, COL(20, 20, 22));
    }
    if (IN_NETHER(bx)) {
        fill(c, x0, y0, w, h, COL(6, 2, 2));
        text(c, x0 + (w - text_w("No map here", 1)) / 2, y0 + h / 2 - 4, "No map here", COL(28, 20, 18), 1);
        return;
    }
    /* 0.8.2: a row at a time, looking each column up once per run of up to 16 spots (it was two lookups, each
     * with four divisions, per spot, which the DSi does in software), and writing pixels straight in when the
     * whole map is on the canvas. Same pixels as before. */
    for (j = 0; j < nh; j++) {
        int32_t z = bz - nh / 2 + j;
        int row = (int)((z & 15) * 16), row_n = (int)(((z - 1) & 15) * 16);
        uint16_t *px = direct ? c->px + (y0 + j * scale) * c->w + x0 : NULL;
        i = 0;
        while (i < nw) {
            int32_t x = bx - nw / 2 + i;
            int run = 16 - (int)(x & 15), lx = (int)(x & 15), k;
            const MapCol *m = map_col_at(floor_shift(x, 4), floor_shift(z, 4));
            const MapCol *mn = m ? map_col_at(floor_shift(x, 4), floor_shift(z, 4) - 1) : NULL;   /* the column north of it */
            const uint16_t *src = m ? map_px((MapCol *)m, mn) + row + lx : NULL;   /* sunlit from the north, like a paper map */
            (void)row_n;
            if (run > nw - i) run = nw - i;
            if (src && direct && scale == 1) { memcpy(&px[i], src, (size_t)run * 2); i += run; continue; }
            for (k = 0; k < run; k++, i++, lx++) {
                uint16_t col = src ? src[k] : COL(2, 2, 3);
                if (!direct) fill(c, x0 + i * scale, y0 + j * scale, scale, scale, col);
                else if (scale == 1) px[i] = col;
                else {
                    int a, b;
                    for (b = 0; b < scale; b++) for (a = 0; a < scale; a++) px[b * c->w + i * scale + a] = col;
                }
            }
        }
    }
    for (i = grave_n - 1; i >= 0; i--)                  /* 1.8.4: your grave; 2.0: all of them, the newest last and brightest */
        map_cross(c, x0, y0, nw, nh, scale, grave_at[i][0] - (bx - nw / 2), grave_at[i][2] - (bz - nh / 2), i || !A.sim.has_grave ? GRAVE_OLD : GRAVE_NEW);
    for (i = 0; i < ARROW_MAX; i++) if (A.sim.arrow[i].age && A.sim.arrow[i].from == ARROW_FLARE)   /* 1.9.8: a burning flare, in red */
        map_cross(c, x0, y0, nw, nh, scale, fx_floor(A.sim.arrow[i].x) - (bx - nw / 2), fx_floor(A.sim.arrow[i].z) - (bz - nh / 2), COL(31, 8, 5));
    if (isle_at_beam(&gx, &gz)) map_cross(c, x0, y0, nw, nh, scale, gx - (bx - nw / 2), gz - (bz - nh / 2), COL(31, 28, 8));   /* 1.9.9: the stop picked on the tutorial's list */
    {   /* you: a white dot with a line the way you face */
        int cx = x0 + (nw / 2) * scale + scale / 2, cy = y0 + (nh / 2) * scale + scale / 2;
        fx32 sx = fx_sin(A.sim.pl.yaw), sz = fx_cos(A.sim.pl.yaw);
        for (t = 2; t <= 6; t++) {
            int px = cx + (int)((sx * t) >> 12), py = cy + (int)((sz * t) >> 12);
            if (px >= x0 && px < x0 + w && py >= y0 && py < y0 + h) fill(c, px, py, 1, 1, COL(31, 6, 4));
        }
        fill(c, cx - 2, cy - 2, 5, 5, COL(0, 0, 0));
        fill(c, cx - 1, cy - 1, 3, 3, COL(31, 31, 31));
    }
    text(c, x0 + w / 2 - 2, y0 + 1, "N", COL(31, 28, 8), 1);
}

/* ---------------------------------------------------------------- 0.9.5 the loading map
 * While a world is built, the area being loaded shows as a square, a cell a column, filling in from the middle as
 * the columns load (nearest first): dark while still to come, then its ground in the minimap's colours, 4 x 4 spots
 * a column, each lit from the north as on the minimap. A column's spots are worked out once, when it has loaded;
 * a frame only copies them out, a row of pixels built once for each row of spots. A setting (Map tab), on by default. */
#define LMAP_DIM 23                                 /* the largest area: radius 11 */
#define LMAP_N 4                                    /* spots a column each way */
#define LMAP_SIDE 120                               /* the square's most pixels each way */
static struct {
    int32_t cx, cz;                                 /* the area's middle column */
    int dim, left;                                  /* columns each way (0: no map); columns still dark */
    uint8_t done[LMAP_DIM * LMAP_DIM];
    uint16_t c[LMAP_DIM * LMAP_DIM][LMAP_N * LMAP_N];
} lmap;

/* the height of the column's top block at lx, lz (NO_TOP when it is all air), and the block */
static int col_top(const Column *c, int lx, int lz, bid_t *id)
{
    int sy, k;
    for (sy = W_SY1(&A.w) - 1; sy >= W_SY0(&A.w); sy--) {
        const Section *blk = &c->sec[sy]->s;
        if (!c->sec[sy]->s.nonair) continue;
        for (k = 15; k >= 0; k--) {
            bid_t b = sec_get(blk, CIDX(lx, k, lz));
            if (b != B_AIR) { *id = b; return sy * 16 + k; }
        }
    }
    *id = B_AIR;
    return NO_TOP;
}

static void lmap_reset(void)
{
    memset(&lmap, 0, sizeof(lmap));
    lmap.cx = A.w.ccx; lmap.cz = A.w.ccz;
    lmap.dim = A.w.dim <= LMAP_DIM ? A.w.dim : 0;
    lmap.left = lmap.dim * lmap.dim;
}

/* colours each column that has loaded since the last call (missing: the area's columns not loaded yet) */
static void lmap_update(int missing)
{
    int r = lmap.dim / 2, n = 0, i, j, a, b;
    if (lmap.left <= missing) return;               /* no column has loaded since the last call */
    for (j = 0; j < lmap.dim; j++)
        for (i = 0; i < lmap.dim; i++, n++) {
            const Column *c;
            if (lmap.done[n] || !(c = world_column(&A.w, lmap.cx + i - r, lmap.cz + j - r))) continue;
            if (IN_NETHER(c->cx * 16))              /* under the Nether's roof: no map, as on the minimap; a red cell */
                for (a = 0; a < LMAP_N * LMAP_N; a++) lmap.c[n][a] = (a ^ a >> 2) & 1 ? COL(12, 3, 3) : COL(10, 2, 2);
            else for (b = 0; b < LMAP_N; b++)
                for (a = 0; a < LMAP_N; a++) {
                    int lx = a * (16 / LMAP_N) + 2, lz = b * (16 / LMAP_N) + 2, y, yn;
                    bid_t id, idn;
                    uint16_t col;
                    y = col_top(c, lx, lz, &id);
                    yn = col_top(c, lx, lz - 1, &idn);
                    col = y == NO_TOP ? COL(1, 1, 2) : tex_avg[BLOCKS[id].tex[2]];
                    if (y != yn) col = tone(col, y > yn ? 3 : -3);   /* sunlit from the north, like the minimap */
                    lmap.c[n][b * LMAP_N + a] = col;
                }
            lmap.done[n] = 1;
            lmap.left--;
        }
}

/* where the square goes on the loading screen: gives the pixels a column (0: no square) and its top left */
static int lmap_box(const Canvas *c, int *x0, int *y0)
{
    int cs, side;
    if (!A.load_map || !lmap.dim) return 0;
    cs = LMAP_SIDE / lmap.dim;
    if (cs * lmap.dim > c->h - 64) cs = (c->h - 64) / lmap.dim;
    side = cs * lmap.dim;
    *x0 = (c->w - side) / 2;
    *y0 = (c->h - side - 34) / 2;
    return cs >= LMAP_N && *x0 >= 1 && *y0 >= 1 ? cs : 0;
}

/* the square, cs pixels a column, its top left at x0, y0; it must fit on the canvas */
static void lmap_draw(Canvas *c, int x0, int y0, int cs)
{
    static const uint16_t DARK[2][LMAP_N * LMAP_N] = {
        { COL(3, 3, 4), COL(3, 3, 4), COL(3, 3, 4), COL(3, 3, 4), COL(3, 3, 4), COL(3, 3, 4), COL(3, 3, 4), COL(3, 3, 4),
          COL(3, 3, 4), COL(3, 3, 4), COL(3, 3, 4), COL(3, 3, 4), COL(3, 3, 4), COL(3, 3, 4), COL(3, 3, 4), COL(3, 3, 4) },
        { COL(5, 5, 6), COL(5, 5, 6), COL(5, 5, 6), COL(5, 5, 6), COL(5, 5, 6), COL(5, 5, 6), COL(5, 5, 6), COL(5, 5, 6),
          COL(5, 5, 6), COL(5, 5, 6), COL(5, 5, 6), COL(5, 5, 6), COL(5, 5, 6), COL(5, 5, 6), COL(5, 5, 6), COL(5, 5, 6) } };
    uint8_t spot[LMAP_SIDE];                        /* the spot under each pixel of a cell, across or down */
    int side = cs * lmap.dim, i, j, p, sr;
    if (!lmap.dim || cs < LMAP_N || cs > LMAP_SIDE || x0 < 1 || y0 < 1 || x0 + side + 1 > c->w || y0 + side + 1 > c->h) return;
    for (p = 0; p < cs; p++) spot[p] = (uint8_t)(p * LMAP_N / cs);
    fill(c, x0 - 1, y0 - 1, side + 2, 1, COL(20, 20, 22));   /* the frame only: the cells cover the rest */
    fill(c, x0 - 1, y0 + side, side + 2, 1, COL(20, 20, 22));
    fill(c, x0 - 1, y0, 1, side, COL(20, 20, 22));
    fill(c, x0 + side, y0, 1, side, COL(20, 20, 22));
    for (j = 0; j < lmap.dim; j++) {
        uint16_t *row0 = c->px + (y0 + j * cs) * c->w + x0;
        for (sr = 0, p = 0; sr < LMAP_N; sr++) {
            uint16_t *line = row0 + p * c->w;
            uint16_t *o = line;
            for (i = 0; i < lmap.dim; i++) {
                int n = j * lmap.dim + i, q;
                const uint16_t *cc = (lmap.done[n] ? lmap.c[n] : DARK[(i + j) & 1]) + sr * LMAP_N;
                for (q = 0; q < cs; q++) *o++ = cc[spot[q]];
            }
            for (p++; p < cs && spot[p] == sr; p++)  /* the other pixel rows of this row of spots */
                memcpy(row0 + p * c->w, line, (size_t)side * 2);
        }
    }
    if (lmap.done[(lmap.dim / 2) * (lmap.dim + 1)]) {   /* where you start: the middle column */
        int m = x0 + side / 2, n = y0 + side / 2;
        fill(c, m - 2, n - 2, 5, 5, COL(0, 0, 0));
        fill(c, m - 1, n - 1, 3, 3, COL(31, 31, 31));
    }
}

static void coords_text(char *buf, size_t n)
{
    snprintf(buf, n, "%d %d %d  %s", (int)fx_floor(A.sim.pl.x), (int)fx_floor(A.sim.pl.y), (int)fx_floor(A.sim.pl.z), facing());
}

/* uses left on the held tool, as "uses 120/250", how much a held food fills (2.0), or empty for anything else */
static void uses_text(char *buf, size_t n)
{
    const Slot *k = &A.sim.inv.s[A.sim.inv.sel];
    const ItemInfo *t = k->count ? item_info(k->item) : NULL;
    buf[0] = 0;
    if (t && t->uses && k->used >= t->uses) snprintf(buf, n, "Uses left: 0 (worn out)");   /* 1.6.4: repaired at a table */
    else if (t && t->uses) snprintf(buf, n, "Uses left: %d/%d", t->uses - k->used, t->uses);
    else if (t && t->food && !A.sim.creative) snprintf(buf, n, "Food: +%d", t->food);   /* 2.0 */
}

/* 1.3: the DSi's shorter line beside the small map, "Uses: 120/250" or "Worn out" (1.9.8: it said "left: 120/250") */
int app_uses_line(char *buf, size_t n)
{
    const Slot *k = &A.sim.inv.s[A.sim.inv.sel];
    const ItemInfo *t = k->count ? item_info(k->item) : NULL;
    buf[0] = 0;
    if (t && t->food && !A.sim.creative) { snprintf(buf, n, "Food: +%d", t->food); return 1; }   /* 2.0 */
    if (!t || !t->uses) return 0;
    if (k->used >= t->uses) snprintf(buf, n, "Worn out");
    else snprintf(buf, n, "Uses: %d/%d", t->uses - k->used, t->uses);
    return 1;
}

/* worn armor, one short bar a piece: what is left of each */
/* 1.7.6: frost creeping in from the screen's edges as the cold of powder snow builds, thicker toward the edge */
static void draw_frost(Canvas *c, int frost)
{
    int x, y, reach = (c->h / 3) * (frost > FROST_FULL ? FROST_FULL : frost) / FROST_FULL;
    if (reach < 1) return;
    for (y = 0; y < c->h; y++) {
        int dy = y < c->h - 1 - y ? y : c->h - 1 - y;
        for (x = 0; x < c->w; x++) {
            int dx = x < c->w - 1 - x ? x : c->w - 1 - x, d = dx < dy ? dx : dy;
            uint32_t hsh;
            if (d >= reach) { if (x < reach || x >= c->w - reach) continue; x = c->w - reach - 1; continue; }
            hsh = ((uint32_t)x * 73856093u) ^ ((uint32_t)y * 19349663u);
            hsh ^= hsh >> 13;
            if ((int)(hsh % (uint32_t)reach) >= d) c->px[y * c->w + x] = (hsh & 16) ? COL(28, 30, 31) : COL(22, 26, 31);
        }
    }
}

static void draw_wear(Canvas *c, int x, int y)
{
    static const char *const PIECE[ARMOR_N] = { "Helmet", "Chest", "Legs", "Boots" };
    int i;
    for (i = 0; i < ARMOR_N; i++) {
        const Slot *k = &A.sim.armor[i];
        const ItemInfo *t = k->count ? item_info(k->item) : NULL;
        int left;
        if (!t || !t->uses) continue;
        left = (t->uses - k->used) * 40 / t->uses;
        text(c, x, y, PIECE[i], COL(22, 22, 24), 1);
        fill(c, x + 40, y + 2, 40, 4, COL(2, 2, 2));
        fill(c, x + 40, y + 2, left, 4, left * 3 > 40 ? COL(8, 28, 8) : COL(30, 8, 4));
        y += 10;
    }
}

/* the DSi's map area; a tap there (not a drag) changes small, large, off */
#define DS_MAP_X 6
#define DS_MAP_Y 34
/* 0.8: holding a map shows the large map, whatever the setting (outside the Nether) */
static int holding_map(void) { return sim_held(&A.sim) == I_MAP && !IN_NETHER(fx_floor(A.sim.pl.x)); }
static int map_mode(void) { return holding_map() ? 1 : A.map; }
static int ds_map_w(void) { return map_mode() == 1 ? 244 : 112; }
static int ds_map_h(void) { return map_mode() == 1 ? 130 : 112; }

/* ---------------------------------------------------------------- 0.8.3 the held map, Beta style
 * Each map has its number on its stack and its own 128 x 128 block area (see core/map.c). While held it fills in
 * within 64 blocks, a sixteenth of its pixel columns a tick, and keeps what it saw; it is saved with the world. */
static uint32_t map_step;
static uint16_t map_pal[MAP_COLOURS * 4];

static uint16_t held_map_id(void)
{
    const Slot *k = &A.sim.inv.s[A.sim.inv.sel];
    return k->count && k->item == I_MAP ? k->used : 0;
}

static MapData *held_map(void)
{
    uint16_t id = held_map_id();
    return id && holding_map() ? map_get(&maps, id, fx_floor(A.sim.pl.x), fx_floor(A.sim.pl.z)) : NULL;
}

static void held_map_tick(void)
{
    MapData *m = held_map();
    if (m) map_explore(m, &A.w, fx_floor(A.sim.pl.x), fx_floor(A.sim.pl.z), map_step++);
}

static void draw_held_map(Canvas *c, int x0, int y0)
{
    const MapData *m = held_map();
    char buf[24];
    int i, j;
    if (!map_pal[1])
        for (i = 0; i < MAP_COLOURS * 4; i++) {
            uint8_t rgb[3];
            map_rgb(i, rgb);
            map_pal[i] = COL(rgb[0] >> 3, rgb[1] >> 3, rgb[2] >> 3);
        }
    fill(c, x0 - 5, y0 - 5, MAP_W + 10, MAP_W + 10, COL(19, 16, 11));   /* the sheet's edge */
    fill(c, x0 - 4, y0 - 4, MAP_W + 8, MAP_W + 8, map_pal[0]);
    for (j = 0; j < MAP_W; j++) {
        uint16_t *px = c->px + (y0 + j) * c->w + x0;
        if (y0 + j < 0 || y0 + j >= c->h || x0 < 0 || x0 + MAP_W > c->w) continue;
        if (!m) { for (i = 0; i < MAP_W; i++) px[i] = map_pal[0]; continue; }
        for (i = 0; i < MAP_W; i++) px[i] = map_pal[m->px[j * MAP_W + i]];
    }
    for (i = m ? grave_n - 1 : -1; i >= 0; i--) {     /* 2.0: the graves on it */
        int32_t gx = grave_at[i][0] - m->x0, gz = grave_at[i][2] - m->z0;
        if (gx < 3 || gz < 3 || gx > MAP_W - 4 || gz > MAP_W - 4) continue;
        map_cross(c, x0, y0, MAP_W, MAP_W, 1, gx, gz, i || !A.sim.has_grave ? GRAVE_OLD : GRAVE_NEW);
    }
    if (m) {   /* you: an arrow the way you face; at the edge, a dot, when you are off the map */
        int32_t mx = fx_floor(A.sim.pl.x) - m->x0, mz = fx_floor(A.sim.pl.z) - m->z0;
        int off = mx < 0 || mx >= MAP_W || mz < 0 || mz >= MAP_W, t;
        if (mx < 0) mx = 0;
        if (mx >= MAP_W) mx = MAP_W - 1;
        if (mz < 0) mz = 0;
        if (mz >= MAP_W) mz = MAP_W - 1;
        if (off) fill(c, x0 + mx - 1, y0 + mz - 1, 3, 3, COL(31, 31, 31));
        else {
            fx32 sx = fx_sin(A.sim.pl.yaw), sz = fx_cos(A.sim.pl.yaw);
            fill(c, x0 + mx - 2, y0 + mz - 2, 5, 5, COL(0, 0, 0));
            fill(c, x0 + mx - 1, y0 + mz - 1, 3, 3, COL(31, 31, 31));
            for (t = 3; t <= 6; t++) {
                int px = x0 + mx + (int)((sx * t) >> 12), py = y0 + mz + (int)((sz * t) >> 12);
                if (px >= x0 && px < x0 + MAP_W && py >= y0 && py < y0 + MAP_W) fill(c, px, py, 1, 1, COL(31, 6, 4));
            }
        }
        snprintf(buf, sizeof(buf), "Map %d", map_number(m->id));
    } else snprintf(buf, sizeof(buf), "Blank map");
    text(c, x0 + 2, y0 + 2, buf, COL(9, 7, 4), 1);    /* its number, in the corner */
}

/* 0.8: where the compass needle or the clock hand points on its dial, as an angle (65536 a turn, 0 up,
 * clockwise). The compass points at the world spawn, up being the way you face; the clock's hand is up
 * at noon. Both spin in the Nether, as in Beta */
static int dial_angle(item_t it)
{
    int32_t dx, dz, fwd, side;
    fx32 sn, cs;
    int64_t bd = -((int64_t)1 << 62);
    int best = 0, i;
    int32_t tx, tz;
    if (it == I_CLOCK && IN_NETHER(fx_floor(A.sim.pl.x))) return (int)((A.frame * 2731u) & 0xFFFF);
    if (it == I_CLOCK) return (int)((((A.sim.time % DAY_TICKS) + DAY_TICKS - 6000) % DAY_TICKS) * 65536u / DAY_TICKS);
    if (!sim_compass(&A.sim, &tx, &tz)) return (int)((A.frame * 2731u) & 0xFFFF);   /* 1.8.4: bed or campfire, else the start;
                                                        * in the Ashlands the nearest portal you know, else it spins */
    dx = tx - fx_floor(A.sim.pl.x); dz = tz - fx_floor(A.sim.pl.z);
    sn = fx_sin(A.sim.pl.yaw); cs = fx_cos(A.sim.pl.yaw);
    while (dx > 30000 || dx < -30000 || dz > 30000 || dz < -30000) { dx /= 2; dz /= 2; }
    fwd = (dx * sn + dz * cs) >> 12;                    /* toward spawn: ahead of you */
    side = (dz * sn - dx * cs) >> 12;                   /* and to your right */
    if (!fwd && !side) return 0;
    for (i = 0; i < 64; i++) {                          /* the nearest of 64 directions */
        uint16_t t = (uint16_t)(i * 1024);
        int64_t d = (int64_t)side * fx_sin(t) + (int64_t)fwd * fx_cos(t);
        if (d > bd) { bd = d; best = i * 1024; }
    }
    return best;
}

static void draw_dial(Canvas *c, int x, int y, item_t it)
{
    int i, j, a = dial_angle(it), cx = x + 8, cy = y + 8;
    fx32 sn = fx_sin((uint16_t)a), cs = fx_cos((uint16_t)a);
    for (j = 0; j < 17; j++) for (i = 0; i < 17; i++) {
        int d = (i - 8) * (i - 8) + (j - 8) * (j - 8);
        if (d > 72) continue;
        fill(c, x + i, y + j, 1, 1, d > 50 ? (it == I_CLOCK ? COL(26, 21, 4) : COL(17, 17, 18))
             : it == I_CLOCK ? (j < 8 ? COL(14, 22, 31) : COL(4, 5, 14)) : COL(27, 27, 25));
    }
    if (it == I_CLOCK) { fill(c, cx - 1, y + 3, 3, 3, COL(31, 29, 8)); fill(c, cx, y + 12, 2, 2, COL(28, 28, 30)); }
    for (i = 1; i <= 6; i++) {
        int px = cx + (int)((sn * i) >> 12), py = cy - (int)((cs * i) >> 12);
        fill(c, px, py, 1, 1, it == I_CLOCK ? COL(4, 4, 4) : COL(30, 4, 4));
        px = cx - (int)((sn * (i / 2)) >> 12); py = cy + (int)((cs * (i / 2)) >> 12);
        if (it == I_COMPASS) fill(c, px, py, 1, 1, COL(8, 8, 10));
    }
    fill(c, cx, cy, 1, 1, COL(2, 2, 2));
}

static uint32_t mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static uint32_t prof_screens0;                  /* 1.9: when this frame's screens began (speed test) */


/* The DS keeps its canvases between frames and only redraws what changed. */
static void game_redraw(Canvas *top, Canvas *bot, int fresh)
{
    uint32_t t = 2166136261u, b = 2166136261u, m = 2166136261u;
    const char *s;
    int i;
    if (A.show_fps) t = mix(mix(mix(mix(mix(t, (uint32_t)A.fps), (uint32_t)A.quads), A.w.lost_light), A.w.lost_quads), (uint32_t)A.worst);
    t = mix(t, (uint32_t)A.readonly);
    if (A.toast_ms > 0) for (s = A.toast; *s; s++) t = mix(t, (uint8_t)*s);
    t = mix(mix(mix(t, DS_BAR(A.sim.health)), DS_BAR(A.sim.food)), A.sim.air < AIR_MAX ? 1u + DS_BAR(air_pct()) : 0);   /* 1.9.8: in the steps they are drawn in */
    t = mix(mix(t, A.sim.dig_need ? A.sim.dig * 24u / A.sim.dig_need : 0), (uint32_t)A.asleep);
    t = mix(mix(t, (uint32_t)sim_armor(&A.sim)), (uint32_t)food_gain());   /* 2.0 */
    b = mix(mix(b, A.sim.inv.sel), A.save.meta.creative);
    for (i = 0; i < HOTBAR_N; i++)
        b = mix(mix(mix(b, A.sim.inv.s[i].item), A.sim.inv.s[i].count), A.sim.inv.s[i].used);
    b = mix(b, (uint32_t)(A.in->ptr_down | (A.was_down << 1)));
    /* 0.7.5: map, coordinates, facing and wear; the map redraws when you move a block or a column changes. 1.9: on the
     * DSi those (in m) redraw only the map and the coordinates, not the whole bottom screen */
    b = mix(mix(b, (uint32_t)map_mode()), (uint32_t)A.zoom_on);
    m = mix(mix(m, map_gen), ((A.sim.pl.yaw + 1024) >> 11));
    for (i = 0; i < grave_n; i++) m = mix(m, (uint32_t)(grave_at[i][0] * 31 + grave_at[i][2]));   /* 2.0 */
    if (sim_held(&A.sim) == I_COMPASS || sim_held(&A.sim) == I_CLOCK) b = mix(b, (uint32_t)dial_angle(sim_held(&A.sim)) >> 10);   /* 0.8 */
    if (holding_map()) {                                /* 0.8.3: the held map redraws when it learns something */
        const MapData *hm = held_map();
        b = mix(mix(b, held_map_id()), hm ? hm->rev : 0);
    }
    m = mix(mix(mix(m, (uint32_t)fx_floor(A.sim.pl.x)), (uint32_t)fx_floor(A.sim.pl.y)), (uint32_t)fx_floor(A.sim.pl.z));
    for (i = 0; i < ARMOR_N; i++) b = mix(mix(b, A.sim.armor[i].item), A.sim.armor[i].used);
    if (!A.p.is_ds || holding_map() || A.old_way) b = mix(b, m);   /* a held map shows where you are on it */
    A.dirty = (fresh || !A.p.is_ds || t != A.top_sig ? 1 : 0) | (fresh || !A.p.is_ds || b != A.bot_sig ? 2 : 0);
    if (!(A.dirty & 2) && m != A.map_sig) A.dirty |= 2 | 8;     /* 8: only the map and the coordinates changed */
    A.top_sig = t;
    A.bot_sig = b;
    A.map_sig = m;
    if (A.p.is_ds) {
        if (A.dirty & 1) memset(top->px, 0, (size_t)top->w * top->h * 2);
        if (A.dirty & 8) {
            fill(bot, 112, 7, 82, 21, COL(4, 5, 6));    /* the coordinates; draw_map fills its own frame */
        } else if (A.dirty & 2) fill(bot, 0, 0, bot->w, bot->h, COL(4, 5, 6));
    }
}

/* 0.9.4: a toast wider than the screen (two of them were: taming a wolf, and no sleep with monsters near) goes on two
 * lines, broken at a space, the second where the one line goes; shorter ones are drawn as before */
static void toast_draw(Canvas *c, int y)
{
    char a[sizeof(A.toast)];
    int cut;
    if (text_w(A.toast, 1) <= c->w - 4) { centred(c, y, A.toast, COL(31, 31, 22), 1); return; }
    for (cut = (c->w - 4) / 6; cut > 0 && A.toast[cut] != ' '; cut--) { }
    if (!cut) cut = (c->w - 4) / 6;
    snprintf(a, sizeof(a), "%.*s", cut, A.toast);
    centred(c, y - 11, a, COL(31, 31, 22), 1);
    centred(c, y, A.toast + cut + (A.toast[cut] == ' '), COL(31, 31, 22), 1);
}

static void draw_face(Canvas *c, int x, int y, int s);
static void game_frame(const Input *in, int ms, Canvas *top, Canvas *bot)
{
    int old_sel = A.sim.inv.sel, cx, cz, open_menu = 0, open_craft = 0, fresh = A.shown_state != ST_GAME;
    char buf[64];

    A.ms_total = (int)(((unsigned)A.ms_total + (unsigned)ms) & 0x3FFFFFFFu);   /* 0.9: the falling rain's clock */
    A.zoomed = A.p.is_ds ? A.zoom_on : (in->held & K_ZOOM) != 0;   /* 0.7.5: hold C on the PC; a button on the DSi */
    A.spy = A.sim.inv.s[A.sim.inv.sel].item == I_SPYGLASS && (in->held & K_PLACE) != 0;   /* 1.3: twice the Zoom button's reach */
    if (A.spy) A.zoomed = 1;
    if (A.p.is_ds) {                                    /* bottom screen */
        /* stylus: tap a slot, or drag anywhere above the hotbar to look */
        if (in->ptr_down) {
            if (!A.was_down) {
                A.dragging = in->ptr_y > 28 && in->ptr_y < HOT_Y;   /* 0.9.2: from just under the buttons (was 32) */
                if (in->ptr_y >= HOT_Y && in->ptr_x >= hot_x(bot)
                    && in->ptr_x < hot_x(bot) + HOTBAR_N * 20)
                    A.sim.inv.sel = (uint8_t)((in->ptr_x - hot_x(bot)) / 20);
            } else if (A.dragging) {
                turn((in->ptr_x - A.drag_x) * 3, (in->ptr_y - A.drag_y) * 3);
            }
            A.drag_x = in->ptr_x;
            A.drag_y = in->ptr_y;
        }
        /* 0.7.5: a tap on the map (not a drag to look) changes it: small, large, off */
        if (A.released && A.map != 2 && !holding_map() && !IN_NETHER(fx_floor(A.sim.pl.x))
            && inside(A.press_x, A.press_y, DS_MAP_X, DS_MAP_Y, ds_map_w(), ds_map_h())
            && A.last_x - A.press_x < 4 && A.press_x - A.last_x < 4 && A.last_y - A.press_y < 4 && A.press_y - A.last_y < 4) {
            A.map = (A.map + 1) % 3;
            store_settings();
        }
    } else {
        turn(in->look_dx, in->look_dy);
    }
    if (in->pad.on) pad_look(&in->pad, ms);           /* 0.9.2 */
    if (A.pad_map) {                                    /* 0.9.2: the d-pad's up: the map small, large, off */
        A.pad_map = 0;
        if (!holding_map()) { A.map = (A.map + 1) % 3; store_settings(); }
    }
    if (in->pressed & K_DROP) A.drop_latch = 1;          /* 0.9.2: thrown on the next tick */

    if (in->pressed & K_NEXT) A.sim.inv.sel = (uint8_t)((A.sim.inv.sel + 1) % HOTBAR_N);
    if (in->pressed & K_PREV) A.sim.inv.sel = (uint8_t)((A.sim.inv.sel + HOTBAR_N - 1) % HOTBAR_N);
    if (in->wheel) A.sim.inv.sel = (uint8_t)((A.sim.inv.sel + HOTBAR_N - (in->wheel > 0 ? 1 : -1)) % HOTBAR_N);
    if (in->slot >= 1 && in->slot <= HOTBAR_N) A.sim.inv.sel = (uint8_t)(in->slot - 1);
    if (old_sel != A.sim.inv.sel && !A.p.is_ds) toast(item_name(sim_held(&A.sim)));
    /* presses are kept until the next tick, so a quick click is never lost between two ticks */
    if (A.p.is_ds) {                                    /* 0.9.4: SELECT with the d-pad's up sprints; SELECT alone, let go, flies */
        if (in->held & K_FLY) { if (in->held & K_UP) A.sel_combo = 1; }
        else { if (A.sel_was && !A.sel_combo && A.save.meta.creative) A.latch |= SIM_FLY; A.sel_combo = 0; }
        A.sel_was = (in->held & K_FLY) != 0;
    } else if ((in->pressed & K_FLY) && A.save.meta.creative) A.latch |= SIM_FLY;
    move_extras(in, ms);                                /* 0.9.4: sprint, toggle sneak, pick block */
    if (in->pressed & K_BREAK) A.latch |= SIM_BREAK;
    if (in->pressed & K_PLACE) A.latch |= SIM_PLACE;
    if (in->pressed & (K_BREAK | K_PLACE)) swing_press();   /* 0.7.3: the hand swings on a hit or a place, and on and on while digging */

    A.stalled = 0;                                      /* 1.9: set again if a tick waits; the next frame loads harder */
    A.tick_acc += ms > 250 ? 250 : ms;
    while (A.tick_acc >= 50) {
        int ok;
        PROF_REST(P_TICK, ok = tick(in->held));
        if (!ok) { if (A.tick_acc > 50) A.tick_acc = 50; break; }
        A.tick_acc -= 50;
        if (A.dead.on) { A.dead.on = 0; A.tick_acc = 0; set_state(ST_DEAD); return; }   /* 2.0: the land and the view stay where you fell */
    }
    fx_move(&A.w, ms);                                  /* 0.9.6 */
    move_frame(&A.w, &A.sim, ms);                       /* 1.9.8 */
    hand_frame(&A.sim, ms, A.bobbing);
    swing_frame(&A.sim, ms, A.tick_acc, (in->held & K_BREAK) != 0);
    if (in->pressed & K_VIEW) A.cam = (A.cam + 1) % VIEW_N;
    body_frame(&A.sim, ms);
    pose_frame(&A.sim, ms);

    cx = floor_shift(fx_floor(A.sim.pl.x), 4);
    cz = floor_shift(fx_floor(A.sim.pl.z), 4);
    {   /* 1.9: flying fast on the DSi, the land loads a column further ahead (and keeps one less behind), so a hilly
         * stretch has twice the time to be made before the game needs it. Back to the middle a second and a half after */
        static fx32 lx, lz;
        static int32_t svx, svz;
        static int ahead_ms;
        static int8_t ax, az;
        int32_t dx = A.sim.pl.x - lx, dz = A.sim.pl.z - lz, sp;
        lx = A.sim.pl.x; lz = A.sim.pl.z;
        if (dx > FXI(4) || dx < -FXI(4) || dz > FXI(4) || dz < -FXI(4) || ms <= 0) dx = dz = 0;   /* a jump to a new place */
        else { svx = (svx * 3 + dx * 1000 / ms) / 4; svz = (svz * 3 + dz * 1000 / ms) / 4; }   /* blocks a second */
        sp = (svx < 0 ? -svx : svx) + (svz < 0 ? -svz : svz);
        if (A.p.is_ds && !A.old_way && A.sim.pl.flying && sp >= FXI(7)) {
            ax = (int8_t)((svx < 0 ? -svx : svx) * 5 >= sp * 2 ? (svx > 0 ? 1 : -1) : 0);
            az = (int8_t)((svz < 0 ? -svz : svz) * 5 >= sp * 2 ? (svz > 0 ? 1 : -1) : 0);
            ahead_ms = 1500;
        } else if (ahead_ms > ms) ahead_ms -= ms;
        else { ahead_ms = 0; ax = az = 0; }
        if (!A.p.is_ds) ax = az = 0;
        cx += ax; cz += az;
    }
    world_set_center(&A.w, cx, cz);
    world_set_eye(&A.w, fx_floor(A.sim.pl.y));       /* 1.6.5 */
    PROF_REST(P_KEEP, stream_and_mesh());
    if (map_mode() != 2 && !holding_map()) PROF(P_SCREENS, map_update(A.p.is_ds ? 4 : 4, A.p.is_ds ? 1 : 6));   /* 0.7.5; 0.8.3: a held map keeps its own picture */

    if (A.w.newer && !A.readonly) {
        A.readonly = 1;
        maps.readonly = 1;                              /* 0.8.3 */
        toast("Made by a newer version: NOT saving");
    } else if (A.w.damaged != A.seen_damaged) {
        A.seen_damaged = A.w.damaged;
        toast("Some saved blocks were unreadable");
    }
    A.since_save += ms;
    {   /* 1.9: on the DSi a save syncs the card some ten times (about 6 KB in all) and can hold a frame for half a second,
         * so after a minute it waits until you have stood still for a second, and at most three minutes. As 1.8: a minute */
        static int32_t lx, ly, lz;
        static uint16_t lyaw;
        const Player *pl = &A.sim.pl;
        if (pl->x == lx && pl->y == ly && pl->z == lz && pl->yaw == lyaw) A.still_ms += ms;
        else A.still_ms = 0;
        lx = pl->x; ly = pl->y; lz = pl->z; lyaw = pl->yaw;
    }
    if (save_tail) PROF(P_SAVE, save_tail_step(0));    /* 1.9: the autosave's maps and statistics, one a frame */
    else if (A.since_save > 60000 && (!A.p.is_ds || A.old_way || A.still_ms >= 1000 || A.since_save > 180000)) {
        int saved; PROF(P_SAVE, saved = checkpoint_by(!A.p.is_ds || A.old_way)); if (saved) toast("Saved");
    }

    A.asleep = A.sim.sleeping != 0;                     /* 1.9.8 */
    if (A.asleep) A.wake_ms = WAKE_MS;
    else { A.sky_y = NO_TOP; if (A.wake_ms > 0) A.wake_ms -= ms; }
    prof_screens0 = prof_clock ? prof_clock() : 0;
    game_redraw(top, bot, fresh);
    if (A.p.is_ds) {
        int whole = ((A.dirty & 2) && !(A.dirty & 8)) || A.old_way;   /* 1.9: the buttons and the rest only when they change */
        A.focus = -1;                                   /* no d-pad focus in game */
        if (whole ? button(bot, 6, 6, 40, 22, "Menu") : button_hit(6, 6, 40, 22)) open_menu = 1;
        if (whole ? button(bot, 48, 6, 40, 22, A.zoom_on ? "Zoom*" : "Zoom") : button_hit(48, 6, 40, 22)) A.zoom_on = !A.zoom_on;   /* 0.7.5 */
        if (whole ? button(bot, 90, 6, 20, 22, "") : button_hit(90, 6, 20, 22)) { A.cam = (A.cam + 1) % VIEW_N; A.dirty |= 2; }   /* 1.9.8: your face: see yourself */
        if (whole) draw_face(bot, 92, 9, 2);
        if (whole ? button(bot, 194, 6, 56, 22, "Items") : button_hit(194, 6, 56, 22)) open_craft = 1;
        A.focus = -1;
        if (A.dirty & 2) {
            snprintf(buf, sizeof(buf), "%d %d", (int)fx_floor(A.sim.pl.x), (int)fx_floor(A.sim.pl.z));
            text(bot, 113, 8, buf, COL(26, 28, 30), 1);          /* where you are, x and z, */
            snprintf(buf, sizeof(buf), "Y %d  %s", (int)fx_floor(A.sim.pl.y), facing());
            text(bot, 113, 18, buf, COL(26, 28, 30), 1);         /* then height and facing */
            if (!whole) {                               /* 1.9: only the map, and the coordinates above */
                if (map_mode() != 2) draw_map(bot, DS_MAP_X, DS_MAP_Y, ds_map_w(), ds_map_h(), map_mode() == 1 ? 2 : 1);
            } else if (map_mode() == 2) {                      /* map off: the old hints */
                centred(bot, 62, "Drag here to look", COL(20, 22, 24), 1);
                centred(bot, 82, A.sim.creative ? "R break   L place   A jump" : "Hold R dig   L place/use", COL(16, 18, 20), 1);
                centred(bot, 96, "X / Y change slot", COL(16, 18, 20), 1);
                centred(bot, 110, A.save.meta.creative ? "SELECT fly   B sink" : "A jump   START pause", COL(16, 18, 20), 1);
                centred(bot, 120, "Up twice or SELECT+Up: sprint", COL(16, 18, 20), 1);   /* 0.9.4 */
                centred(bot, 130, item_name(sim_held(&A.sim)), COL(31, 31, 22), 1);
                uses_text(buf, sizeof(buf));
                if (buf[0]) centred(bot, 146, buf, COL(22, 26, 22), 1);
            } else {
                if (holding_map()) draw_held_map(bot, (bot->w - MAP_W) / 2, 40);   /* 0.8.3 */
                else draw_map(bot, DS_MAP_X, DS_MAP_Y, ds_map_w(), ds_map_h(), map_mode() == 1 ? 2 : 1);
                if (map_mode() == 0) {                       /* beside the small map: what you hold and what you wear */
                    snprintf(buf, sizeof(buf), "%.21s", item_name(sim_held(&A.sim)));
                    text(bot, 124, 36, buf, COL(31, 31, 22), 1);
                    if (app_uses_line(buf, sizeof(buf))) text(bot, 124, 48, buf, COL(22, 26, 22), 1);   /* "left: 120/250" */
                    if (!A.sim.creative) {
                        snprintf(buf, sizeof(buf), "Armor: %d", sim_armor(&A.sim));
                        if (sim_armor(&A.sim)) text(bot, 124, 66, buf, COL(24, 24, 26), 1);
                        draw_wear(bot, 124, 78);
                    }
                    text(bot, 124, 134, "Tap map: bigger", COL(14, 16, 18), 1);
                }
            }
        }
    } else {                                            /* 0.7.5 PC: the map and its lines at the top right */
        int cy = A.show_fps ? 14 : 4, mw = A.map == 1 ? 96 : 64, mx = top->w - mw - 4, my = cy + 10;   /* 0.7.6: up top, the hearts moved */
        coords_text(buf, sizeof(buf));
        text(top, top->w - 4 - text_w(buf, 1), cy, buf, COL(31, 31, 31), 1);
        if (holding_map()) draw_held_map(top, (top->w - MAP_W) / 2, 14);   /* 0.8.3: the sheet in the middle */
        else if (A.map != 2) draw_map(top, mx, my, mw, mw, 1);
        if (!A.sim.creative) draw_wear(top, (A.map != 2 ? mx : top->w - 4) - 86, my);
        uses_text(buf, sizeof(buf));
        if (buf[0]) centred(top, A.sim.creative ? HOT_Y - 12 : HOT_Y - 29, buf, COL(26, 30, 26), 1);   /* 0.7.6: above the hearts */
    }

    if (A.sim.frost) draw_frost(top, A.sim.frost);      /* 1.7.6 */
    if (A.asleep && !A.p.is_ds) memset(top->px, 0, (size_t)top->w * top->h * 2);   /* 1.9.8: only the sky (app_scene) */
    /* crosshair and status */
    if (!A.asleep && A.cam != VIEW_FRONT) {
        fill(top, top->w / 2 - 4, top->h / 2, 9, 1, COL(31, 31, 31));
        fill(top, top->w / 2, top->h / 2 - 4, 1, 9, COL(31, 31, 31));
    }
    if (A.show_fps) {
        /* 0.7.4: frame time too: the average, and the slowest frame (a hitch shows there, not in the average) */
        int n = snprintf(buf, sizeof(buf), "%d fps  %d ms (worst %d)", A.fps, A.fps ? 1000 / A.fps : 0, A.worst);
        if (!A.p.is_ds) snprintf(buf + n, sizeof(buf) - (size_t)n, "  %d quads", A.quads);
        text(top, 3, 3, buf, COL(31, 31, 31), 1);
        if (A.p.is_ds) {                                /* 1.9.8: on two lines, clear of the bars at the right */
            snprintf(buf, sizeof(buf), "%d quads", A.quads);
            text(top, 3, 12, buf, COL(31, 31, 31), 1);
        }
        if (A.w.lost_light || A.w.lost_quads) {      /* overflows: lighting or the quad pool ran out of room */
            snprintf(buf, sizeof(buf), "lost: %u light, %u quads", (unsigned)A.w.lost_light, (unsigned)A.w.lost_quads);
            text(top, 3, A.p.is_ds ? 21 : 25, buf, COL(31, 20, 8), 1);
        }
    }
    if (A.readonly && (A.dirty & 1)) text(top, 3, A.p.is_ds ? 180 : 14, "READ-ONLY: changes are not saved", COL(31, 12, 8), 1);
    if (A.toast_ms > 0) {
        A.toast_ms -= ms;
        toast_draw(top, A.p.is_ds ? 168 : A.sim.creative ? HOT_Y - 25 : HOT_Y - 42);
    }
    if (!A.p.is_ds) bars_step(ms);
    if ((A.dirty & 1) && !A.asleep) draw_status(top);
    if ((A.dirty & 2) && !(A.dirty & 8) && (!A.asleep || A.p.is_ds)) draw_hotbar(bot);
    if ((A.dirty & 2) && !(A.dirty & 8) && (!A.asleep || A.p.is_ds) && (sim_held(&A.sim) == I_COMPASS || sim_held(&A.sim) == I_CLOCK))   /* 0.8: its dial, beside the hotbar */
        draw_dial(bot, hot_x(bot) + HOTBAR_N * 20 + 4, HOT_Y + 1, sim_held(&A.sim));
    if (prof_clock) prof_us[P_SCREENS] += prof_clock() - prof_screens0;

    if (in->pressed & K_PAUSE) open_menu = 1;
    if (in->pressed & K_CRAFT) open_craft = 1;
    if (A.sim.open != OPEN_NONE) open_craft = 1;          /* placed on a table, chest or furnace */
    if (A.sim.open == OPEN_CHEST && !open_menu && !(in->pressed & K_CRAFT) && move_lid_opening() && (A.lid_ms += ms) < 400)
        return;                                         /* 1.9.8: the lid goes up first */
    A.lid_ms = 0;
    if (isle_leave()) return;                           /* 1.9.9 */
    if (A.sim.open == OPEN_SIGN) { open_craft = 0; open_menu = 0; set_state(ST_SIGN); return; }   /* 0.8: a sign to write on */
    if (open_menu) { checkpoint(); set_state(ST_PAUSE); }
    else if (open_craft) {
        if (A.sim.open == OPEN_NONE) earn(ACH_INVENTORY);   /* 0.9.3: the inventory itself, as in Beta */
        A.pick = -1; A.rb_sel = -1; A.page = 0; set_state(ST_CRAFT); A.focus_want = A.sim.inv.sel;
    }
}

/* ---------------------------------------------------------------- items screen
 * Tap a stack to pick it up, then tap where it goes. The move mode says how much goes:
 * all (different things swap), half, or one. Each move is one paused tick, so it replays. */
#define YELLOW COL(31, 31, 22)
#define GREY COL(19, 20, 22)

static int page_w(const Canvas *c);
static int field(Canvas *c, int x, int y, int w, int h, const char *t, int lit);
static int choose(Canvas *c, int x, int x2, int y, int h, const char *const *names, int n, int cur);

static int slot_size = 20;                 /* the slots' size on this screen */
/* 0.9.2: the slot under a point this frame, for drags; -1 none */
static int slot_at(int px, int py)
{
    int i;
    for (i = 0; i < A.slot_n; i++)
        if (inside(px, py, A.slot_rec[i].x, A.slot_rec[i].y, slot_size, slot_size)) return A.slot_rec[i].n;
    return -1;
}

static const uint8_t MODE_OP[3] = { OP_MOVE, OP_HALF, OP_MOVE1 };   /* the move mode's screen action */

/* can this recipe be used here: by hand, or anything at a table */
static int rb_here(int r)
{
    int t = RECIPES[r].table;                       /* 1.4.1: 2 is a stonecutter's, and only there */
    return !t || (t == 1 ? A.sim.open == OPEN_TABLE : A.sim.open == OPEN_STONECUTTER);
}
#define AT_BENCH() (A.sim.open == OPEN_TABLE || A.sim.open == OPEN_STONECUTTER)   /* 1.4.1: both show the crafting screen */

/* does the item's name hold the search text (already lower case)? */
static int name_has(item_t it, const char *q)
{
    const char *n = item_name(it);
    size_t i, k, ql = strlen(q);
    for (i = 0; n[i]; i++) {
        for (k = 0; k < ql && n[i + k] && tolower((unsigned char)n[i + k]) == q[k]; k++) ;
        if (k == ql) return 1;
    }
    return !ql;
}

static void outline(Canvas *c, int x, int y, int w, int h, uint16_t col)
{
    fill(c, x, y, w, 1, col); fill(c, x, y + h - 1, w, 1, col);
    fill(c, x, y, 1, h, col); fill(c, x + w - 1, y, 1, h, col);
}

/* text wrapped at spaces to w pixels, 11 px a line; returns the y under it */
static int para(Canvas *c, int x, int y, int w, const char *t, uint16_t col)
{
    char line[64];
    int per = w / 6;
    if (per > 63) per = 63;
    while (*t) {
        int n = (int)strlen(t), cut = n;
        if (n > per) {
            cut = per;
            while (cut > 0 && t[cut] != ' ') cut--;
            if (!cut) cut = per;
        }
        memcpy(line, t, (size_t)cut);
        line[cut] = 0;
        text(c, x, y, line, col, 1);
        t += cut;
        while (*t == ' ') t++;
        y += 11;
    }
    return y;
}

/* 1.9.8: a painted part of you, or of the armor on you, from the front, s pixels to a texel: the same pictures as the camera shows */
static void doll(Canvas *c, int x, int y, int s, const uint8_t wear[4], int what, int parts)
{
    static uint16_t art[5][SKIN_W * SKIN_H];              /* you, and the piece in each place */
    static uint32_t rev[5];
    static uint8_t kind[5];
    SkinLook l;
    int i, u, v;
    if (!skin_you(wear, what, &l)) return;
    if (rev[what] != pack_rev() || kind[what] != l.kind) { pack_coat(l.skin, l.kind, art[what]); rev[what] = pack_rev(); kind[what] = l.kind; }
    for (i = 0; i < l.n; i++) {
        const SkinPart *p = &l.p[i];
        const MobBox *b = &p->b;
        if (!(p->faces & 2) || !(parts >> p->id & 1)) continue;      /* 2: its front */
        for (v = 0; v < b->y1 - b->y0; v++) for (u = 0; u < b->x1 - b->x0; u++) {
            uint16_t k = art[what][(p->uv[1][1] + v) * SKIN_W + p->uv[1][0] + u];
            if (k) fill(c, x + (8 + b->x0 + u) * s, y + (32 - b->y1 + v) * s, s, s, k);   /* bit 15 is in it: seen on the DSi */
        }
    }
}

static void worn(uint8_t wear[4])
{
    int i;
    for (i = 0; i < ARMOR_N; i++) {
        const Slot *k = &A.sim.armor[i];
        wear[i] = (uint8_t)(k->count ? skin_gear(k->item, copper_stage(k)) + 1 : 0);
    }
}

/* the player, seen from the front: 16 x 32 units of s pixels, and one more all round for armor */
static void draw_player(Canvas *c, int x, int y, int s)
{
    static const uint8_t ORDER[4] = { 3, 4, 2, 1 };          /* leggings, boots, chestplate, helmet */
    uint8_t wear[4];
    int i;
    worn(wear);
    doll(c, x, y, s, wear, 0, 511);
    for (i = 0; i < 4; i++) doll(c, x, y, s, wear, ORDER[i], 511);
}

/* make as many as possible: up to 64 times, stopping when the bag is full */
static void craft_all(int r)
{
    const Recipe *k = &RECIPES[r];
    int i;
    for (i = 0; i < 64 && can_craft(&A.sim.inv, r); i++) {
        Inventory t = A.sim.inv;
        craft_take(&t, r);
        if (i && slots_add(t.s, INV_N, k->out, k->nout)) break;
        screen_tick(0, 0, 0, r + 1);
    }
}

/* where a stack goes: a stack of the same thing with room first, else an empty slot; -1 for nowhere */
static int move_target(const Slot *a, const int *to, int nto)
{
    const ItemInfo *t = item_info(a->item);
    int i;
    for (i = 0; i < nto; i++) {
        const Slot *b = sim_slot(&A.sim, to[i]);
        if (b && b->count && b->item == a->item && b->count < t->stack) return to[i];
    }
    for (i = 0; i < nto; i++) {
        const Slot *b = sim_slot(&A.sim, to[i]);
        if (b && !b->count) return to[i];
    }
    return -1;
}

/* Take all / Put all: each stack moved with OP_MOVE, a tick at a time */
static void move_all(const int *from, int nfrom, const int *to, int nto)
{
    int i, k;
    for (i = 0; i < nfrom; i++)
        for (k = 0; k < 4; k++) {
            Slot *a = sim_slot(&A.sim, from[i]);
            int before, dst;
            if (!a || !a->count || !item_info(a->item)) break;
            if ((dst = move_target(a, to, nto)) < 0) break;
            before = a->count;
            screen_tick(OP_MOVE, from[i], dst, 0);
            if (a->count == before) break;
        }
    A.pick = -1;
}

/* ---- 1.2.5: the item screens. Two tabs: Craft (creative: Items) and Bag. One list, ITEM_ROWS, gives the order of
 * everything everywhere: groups down the left, and in each group a row to a material or a family, so the same shape
 * of thing stands in the same column. Laid out from 252 wide (the DSi, a 4:3 window) to 332 on a wide PC canvas.
 * Every change to a slot is still one paused tick, so it replays. */
enum { G_READY, G_BUILD, G_HOME, G_COLOR, G_NATURE, G_SPARK, G_TOOLS, G_FOOD, G_ITEMS, G_COUNT };
static const char *const G_NAME[G_COUNT] = { "Ready", "Build", "Home", "Color", "Nature", "Spark", "Tools", "Food", "Items" };
#define ROW 0
#define GROUP(g) (0xF000 + (g))
#define ROWS_END 0xFFFF
static const item_t ITEM_ROWS[] = {
    GROUP(G_BUILD),
    B_LOG, B_PLANKS, B_PLANK_SLAB, B_PLANK_STAIRS, B_FENCE,
    B_OAK_GATE, B_DOOR, B_TRAPDOOR, B_STRIPPED_OAK_LOG, B_OAK_BARK, ROW,
    B_BIRCH_LOG, B_BIRCH_PLANKS, B_BIRCH_SLAB, B_BIRCH_STAIRS, B_BIRCH_FENCE,
    B_BIRCH_GATE, B_BIRCH_DOOR, B_BIRCH_TRAPDOOR, B_STRIPPED_BIRCH_LOG, B_BIRCH_BARK, ROW,
    B_SPRUCE_LOG, B_SPRUCE_PLANKS, B_SPRUCE_SLAB, B_SPRUCE_STAIRS, B_SPRUCE_FENCE,
    B_SPRUCE_GATE, B_SPRUCE_DOOR, B_SPRUCE_TRAPDOOR, B_STRIPPED_SPRUCE_LOG, B_SPRUCE_BARK, ROW,
    B_JUNGLE_LOG, B_JUNGLE_PLANKS, B_JUNGLE_SLAB, B_JUNGLE_STAIRS, B_JUNGLE_FENCE,
    B_JUNGLE_GATE, B_JUNGLE_DOOR, B_JUNGLE_TRAPDOOR, B_STRIPPED_JUNGLE_LOG, B_JUNGLE_BARK, ROW,
    B_ACACIA_LOG, B_ACACIA_PLANKS, B_ACACIA_SLAB, B_ACACIA_STAIRS, B_ACACIA_FENCE,
    B_ACACIA_GATE, B_ACACIA_DOOR, B_ACACIA_TRAPDOOR, B_STRIPPED_ACACIA_LOG, B_ACACIA_BARK, ROW,
    B_DARK_OAK_LOG, B_DARK_OAK_PLANKS, B_DARK_OAK_SLAB, B_DARK_OAK_STAIRS, B_DARK_OAK_FENCE,
    B_DARK_OAK_GATE, B_DARK_OAK_DOOR, B_DARK_OAK_TRAPDOOR, B_STRIPPED_DARK_OAK_LOG, B_DARK_OAK_BARK, ROW,
    B_STRIPPED_OAK_BARK, B_STRIPPED_BIRCH_BARK, B_STRIPPED_SPRUCE_BARK, B_STRIPPED_JUNGLE_BARK, B_STRIPPED_ACACIA_BARK, B_STRIPPED_DARK_OAK_BARK, ROW,
    B_WOOD_PLATE, B_BIRCH_PLATE, B_SPRUCE_PLATE, B_JUNGLE_PLATE, B_ACACIA_PLATE, B_DARK_OAK_PLATE, ROW,   /* 1.5: a row to a wood, then a row to a part */
    B_OAK_BUTTON, B_BIRCH_BUTTON, B_SPRUCE_BUTTON, B_JUNGLE_BUTTON, B_ACACIA_BUTTON, B_DARK_OAK_BUTTON, ROW,
    B_SIGN, B_BIRCH_SIGN, B_SPRUCE_SIGN, B_JUNGLE_SIGN, B_ACACIA_SIGN, B_DARK_OAK_SIGN, ROW,
    B_COBBLE, B_COBBLE_SLAB, B_COBBLE_STAIRS, B_COBBLE_WALL, B_MOSSY_COBBLE, B_MOSSY_COBBLE_SLAB, B_MOSSY_COBBLE_STAIRS, B_MOSSY_COBBLE_WALL, ROW,
    B_STONE, B_STONE_PLAIN_SLAB, B_STONE_STAIRS, B_STONE_PLATE, B_BUTTON, B_SMOOTH_STONE, B_STONE_SLAB, ROW,   /* 1.4: a row to a stone */
    B_STONE_BRICKS, B_STONE_BRICK_SLAB, B_STONE_BRICK_STAIRS, B_STONE_BRICK_WALL, B_MOSSY_STONE_BRICKS, B_MOSSY_STONE_BRICK_SLAB,
    B_MOSSY_STONE_BRICK_STAIRS, B_MOSSY_STONE_BRICK_WALL, B_CRACKED_STONE_BRICKS, B_CHISELED_STONE_BRICKS, ROW,
    B_BRICK, B_BRICK_SLAB, B_BRICK_STAIRS, B_BRICK_WALL, B_GLASS, B_GLASS_PANE, B_IRON_BARS, B_BOOKSHELF, B_IRON_DOOR, ROW,
    B_SANDSTONE, B_SANDSTONE_SLAB, B_SANDSTONE_STAIRS, B_SANDSTONE_WALL, B_SMOOTH_SANDSTONE, B_SMOOTH_SANDSTONE_SLAB,
    B_SMOOTH_SANDSTONE_STAIRS, B_CUT_SANDSTONE, B_CUT_SANDSTONE_SLAB, B_CHISELED_SANDSTONE, ROW,
    B_RED_SANDSTONE, B_RED_SANDSTONE_SLAB, B_RED_SANDSTONE_STAIRS, B_RED_SANDSTONE_WALL, B_SMOOTH_RED_SANDSTONE, B_SMOOTH_RED_SANDSTONE_SLAB,
    B_SMOOTH_RED_SANDSTONE_STAIRS, B_CUT_RED_SANDSTONE, B_CUT_RED_SANDSTONE_SLAB, B_CHISELED_RED_SANDSTONE, ROW,
    B_GRANITE, B_GRANITE_SLAB, B_GRANITE_STAIRS, B_GRANITE_WALL, B_POLISHED_GRANITE, B_POLISHED_GRANITE_SLAB, B_POLISHED_GRANITE_STAIRS, ROW,
    B_DIORITE, B_DIORITE_SLAB, B_DIORITE_STAIRS, B_DIORITE_WALL, B_POLISHED_DIORITE, B_POLISHED_DIORITE_SLAB, B_POLISHED_DIORITE_STAIRS, ROW,
    B_ANDESITE, B_ANDESITE_SLAB, B_ANDESITE_STAIRS, B_ANDESITE_WALL, B_POLISHED_ANDESITE, B_POLISHED_ANDESITE_SLAB,
    B_POLISHED_ANDESITE_STAIRS, ROW,
    B_TUFF, B_TUFF_SLAB, B_TUFF_STAIRS, B_TUFF_WALL, B_POLISHED_TUFF, B_POLISHED_TUFF_SLAB, B_POLISHED_TUFF_STAIRS, B_POLISHED_TUFF_WALL,
    B_CHISELED_TUFF, B_CALCITE, ROW,
    B_TUFF_BRICKS, B_TUFF_BRICK_SLAB, B_TUFF_BRICK_STAIRS, B_TUFF_BRICK_WALL, B_CHISELED_TUFF_BRICKS, ROW,   /* 1.4.1 */
    B_DEEPSLATE, B_COBBLED_DEEPSLATE, B_COBBLED_SHALE_SLAB, B_COBBLED_SHALE_STAIRS, B_COBBLED_SHALE_WALL, B_POLISHED_DEEPSLATE,
    B_POLISHED_SHALE_SLAB, B_POLISHED_SHALE_STAIRS, B_POLISHED_SHALE_WALL, B_CHISELED_DEEPSLATE, ROW,
    B_DEEPSLATE_BRICKS, B_SHALE_BRICK_SLAB, B_SHALE_BRICK_STAIRS, B_SHALE_BRICK_WALL, B_DEEPSLATE_TILES, B_SHALE_TILE_SLAB,
    B_SHALE_TILE_STAIRS, B_SHALE_TILE_WALL, B_CRACKED_DEEPSLATE_BRICKS, B_CRACKED_DEEPSLATE_TILES, ROW,
    B_TINTED_GLASS, B_AMETHYST_BLOCK, ROW,
    B_IRON_BLOCK, B_GOLD_BLOCK, B_DIAMOND_BLOCK, B_LAPIS_BLOCK, B_COPPER_BLOCK, B_EMERALD_BLOCK, B_COAL_BLOCK, ROW,
    B_RAW_IRON_BLOCK, B_RAW_GOLD_BLOCK, B_RAW_COPPER_BLOCK,
    GROUP(G_HOME),
    B_TABLE, B_FURNACE, B_STONECUTTER, B_CHEST, B_BED, B_JUKEBOX, B_NOTE_BLOCK, ROW,
    B_TORCH, B_LAMP, B_JACK_O_LANTERN, B_CAMPFIRE, ROW,
    B_LADDER, B_PAINTING, ROW,
    I_DISC_13, I_DISC_CAT,
    GROUP(G_COLOR),
    B_WOOL, B_LIGHT_GRAY_WOOL, B_GRAY_WOOL, B_BLACK_WOOL, B_BROWN_WOOL, B_RED_WOOL, B_ORANGE_WOOL, B_YELLOW_WOOL, ROW,
    I_BONE_MEAL, I_LIGHT_GRAY_DYE, I_GRAY_DYE, I_INK_SAC, I_COCOA_BEANS, I_ROSE_RED, I_ORANGE_DYE, I_DANDELION_YELLOW, ROW,
    B_LIME_WOOL, B_GREEN_WOOL, B_CYAN_WOOL, B_LIGHT_BLUE_WOOL, B_BLUE_WOOL, B_PURPLE_WOOL, B_MAGENTA_WOOL, B_PINK_WOOL, ROW,
    I_LIME_DYE, I_CACTUS_GREEN, I_CYAN_DYE, I_LIGHT_BLUE_DYE, I_LAPIS, I_PURPLE_DYE, I_MAGENTA_DYE, I_PINK_DYE, ROW,
    B_WHITE_TERRACOTTA, B_LIGHT_GRAY_TERRACOTTA, B_GRAY_TERRACOTTA, B_BLACK_TERRACOTTA, B_BROWN_TERRACOTTA, B_RED_TERRACOTTA,   /* 1.4 */
    B_ORANGE_TERRACOTTA, B_YELLOW_TERRACOTTA, ROW,
    B_LIME_TERRACOTTA, B_GREEN_TERRACOTTA, B_CYAN_TERRACOTTA, B_LIGHT_BLUE_TERRACOTTA, B_BLUE_TERRACOTTA, B_PURPLE_TERRACOTTA,
    B_MAGENTA_TERRACOTTA, B_PINK_TERRACOTTA, ROW,
    B_TERRACOTTA,
    GROUP(G_NATURE),
    B_GRASS, B_DIRT, B_SAND, B_GRAVEL, B_CLAY, B_SNOW, B_SNOW_LAYER, B_ICE, B_OBSIDIAN, B_BEDROCK, ROW,
    B_DIRT_PATH, B_COARSE_DIRT, B_PODZOL, B_ROOTED_DIRT, B_RED_SAND, B_MYCELIUM, B_PACKED_ICE, B_POWDER_SNOW, ROW,   /* 1.7.3: the last three (1.7.6) */                                   /* 1.4 */
    B_LEAVES, B_BIRCH_LEAVES, B_SPRUCE_LEAVES, B_JUNGLE_LEAVES, B_ACACIA_LEAVES, B_DARK_OAK_LEAVES, ROW,
    B_OAK_SAPLING, B_BIRCH_SAPLING, B_SPRUCE_SAPLING, B_JUNGLE_SAPLING, B_ACACIA_SAPLING, B_DARK_OAK_SAPLING, ROW,
    B_VINE, B_LILY_PAD, ROW,                                                                       /* 1.5 */
    B_TALL_GRASS, B_FERN, B_DEAD_BUSH, B_DANDELION, B_ROSE, B_SUGAR_CANE, B_CACTUS, B_PUMPKIN, B_BROWN_MUSHROOM, B_RED_MUSHROOM, ROW,
    B_POPPY, B_BLUE_ORCHID, B_ALLIUM, B_AZURE_BLUET, B_RED_TULIP, B_ORANGE_TULIP, B_WHITE_TULIP, B_PINK_TULIP, ROW,   /* 1.7.4 */
    B_OXEYE_DAISY, B_CORNFLOWER, B_LILY_OF_THE_VALLEY, B_SUNFLOWER, B_LILAC, B_ROSE_BUSH, B_PEONY, B_LONG_GRASS, B_LARGE_FERN, ROW,
    B_LEAF_LITTER, B_WILDFLOWERS, B_BUSH, B_FIREFLY_BUSH, B_CACTUS_FLOWER, B_SHORT_DRY_GRASS, B_TALL_DRY_GRASS, B_BAMBOO, ROW,
    B_COAL_ORE, B_IRON_ORE, B_GOLD_ORE, B_DIAMOND_ORE, B_LAPIS_ORE, B_REDSTONE_ORE, B_COPPER_ORE, B_EMERALD_ORE, B_NITRE_ORE, ROW,
    B_SHALE_COAL_ORE, B_SHALE_IRON_ORE, B_SHALE_GOLD_ORE, B_SHALE_DIAMOND_ORE, B_SHALE_LAPIS_ORE, B_SHALE_SPARK_ORE,   /* 1.6.3 */
    B_SHALE_COPPER_ORE, B_SHALE_EMERALD_ORE, B_SHALE_NITRE_ORE, B_RUBY_ORE, B_TUNGSTEN_ORE, B_BONE_BLOCK, ROW,   /* 1.9.8: ruby and tungsten */
    B_GRANITE, B_DIORITE, B_ANDESITE, B_TUFF, B_CALCITE, B_DEEPSLATE, B_BUDDING_AMETHYST, B_SMALL_AMETHYST_BUD, B_MEDIUM_AMETHYST_BUD,
    B_LARGE_AMETHYST_BUD, B_AMETHYST_CLUSTER, ROW,   /* 1.3; 1.4.1: the buds */
    B_NETHERRACK, B_SOUL_SAND, B_GLOWSTONE, B_BROWN_CAP, B_RED_CAP, B_MUSHROOM_STEM, ROW,
    B_WATER, I_WATER_BUCKET, I_LAVA_BUCKET, I_POWDER_SNOW_BUCKET, B_SPONGE, B_COBWEB, B_SPAWNER, B_LOCKED_CHEST,
    GROUP(G_SPARK),
    I_REDSTONE, B_REDSTONE_TORCH, B_REPEATER, B_LEVER, B_BUTTON, B_STONE_PLATE, B_WOOD_PLATE, ROW,
    B_PISTON, B_STICKY_PISTON, B_DISPENSER, B_NOTE_BLOCK, ROW,
    B_RAIL, B_POWERED_RAIL, B_DETECTOR_RAIL, ROW,
    I_MINECART, I_STORAGE_MINECART, I_POWERED_MINECART, I_BOAT, I_SADDLE, ROW,
    I_BIRCH_BOAT, I_SPRUCE_BOAT, I_JUNGLE_BOAT, I_ACACIA_BOAT, I_DARK_OAK_BOAT, ROW,   /* 1.5 */
    I_OAK_CHEST_BOAT, I_BIRCH_CHEST_BOAT, I_SPRUCE_CHEST_BOAT, I_JUNGLE_CHEST_BOAT, I_ACACIA_CHEST_BOAT, I_DARK_OAK_CHEST_BOAT,
    GROUP(G_TOOLS),
    I_WOOD_PICK, I_WOOD_SAW, I_WOOD_SHOVEL, I_WOOD_SWORD, I_WOOD_HELMET, I_WOOD_CHEST, I_WOOD_LEGS, I_WOOD_BOOTS, ROW,
    I_COPPER_PICK, I_COPPER_SAW, I_COPPER_SHOVEL, I_COPPER_SWORD, I_COPPER_HELMET, I_COPPER_CHEST, I_COPPER_LEGS, I_COPPER_BOOTS, ROW,
    I_IRON_PICK, I_IRON_SAW, I_IRON_SHOVEL, I_IRON_SWORD, I_IRON_HELMET, I_IRON_CHEST, I_IRON_LEGS, I_IRON_BOOTS, ROW,
    I_TUNGSTEN_PICK, I_TUNGSTEN_SAW, I_TUNGSTEN_SHOVEL, I_TUNGSTEN_SWORD, I_TUNGSTEN_HELMET, I_TUNGSTEN_CHEST, I_TUNGSTEN_LEGS, I_TUNGSTEN_BOOTS, ROW,
    I_DIAMOND_PICK, I_DIAMOND_SAW, I_DIAMOND_SHOVEL, I_DIAMOND_SWORD, I_DIAMOND_HELMET, I_DIAMOND_CHEST, I_DIAMOND_LEGS, I_DIAMOND_BOOTS, ROW,
    I_LEATHER_HELMET, I_LEATHER_CHEST, I_LEATHER_LEGS, I_LEATHER_BOOTS, I_GOLD_CROWN, ROW,
    I_BOW, I_ARROW, I_FISHING_ROD, I_SHEARS, I_FLINT_STEEL, I_BUCKET, I_COMPASS, I_CLOCK, I_MAP, I_SPYGLASS, I_FLARE,
    GROUP(G_FOOD),
    I_APPLE, I_GOLDEN_APPLE, I_BREAD, I_COOKIE, B_CAKE, I_MUSHROOM_STEW, I_SWEET_BERRIES, I_VENISON, I_COOKED_VENISON, I_SPOILED_MEAT, ROW,
    I_PORKCHOP, I_COOKED_PORKCHOP, I_RAW_FISH, I_COOKED_FISH, ROW,
    I_SEEDS, I_WHEAT, I_SUGAR, I_EGG, I_MILK_BUCKET, I_BOWL,
    GROUP(G_ITEMS),
    I_STICK, I_COAL, I_CHARCOAL, I_FLINT, I_BRICK, I_CLAY_BALL, I_SNOWBALL, ROW,
    I_IRON_INGOT, I_GOLD_INGOT, I_DIAMOND, I_LAPIS, I_REDSTONE, I_GLOWSTONE_DUST, I_COPPER_INGOT, I_EMERALD, I_RUBY, ROW,
    I_RAW_IRON, I_RAW_GOLD, I_RAW_COPPER, I_RAW_TUNGSTEN, I_TUNGSTEN_INGOT, I_NITRE, I_AMETHYST_SHARD, I_GOLD_NUGGET, ROW,                               /* 1.3; 1.8.3 the nugget */
    I_LEATHER, I_FEATHER, I_STRING, I_BONE, I_BONE_MEAL, I_INK_SAC, I_SLIMEBALL, I_FANG, I_ECTOPLASM, ROW,
    I_PAPER, I_BOOK,
    ROWS_END
};

static struct { int bag, bag_table, grp, scroll, fresh, at; item_t shown, at_press; int over; int wood; } V;   /* the item screens' own state; wood: 1.5 sweep, the wood Craft shows */

/* 1.5 sweep: the wood of a wooden thing (a part of a wood or a boat), or -1 */
static int wood_of_item(item_t it)
{
    if (it < B_COUNT && WOOD_OF(it) < WOOD_N) return WOOD_OF(it);
    return IS_BOAT_ITEM(it) ? BOAT_WOOD(it) : -1;
}
/* in Craft's Build group, the first row is one log a wood: the wood picker */
static int wood_pick_cell(item_t it) { return !A.sim.creative && it < B_COUNT && WOOD_PART(it) == WP_LOG; }
#define PANEL COL(4, 4, 5)
#define TILE  COL(9, 9, 11)
#define TILE_OFF COL(6, 6, 7)
#define INK   COL(30, 30, 30)
#define SOFT  COL(20, 22, 24)
#define GOOD  COL(14, 28, 12)
#define BAD   COL(31, 12, 9)

/* the recipe to show for each thing: one that can be made now, else one that could be made here (by hand, or anything at
 * a table), else any; worked out again only when what you carry changes. Things to make now are also kept in the order
 * they turned up, so nothing moves under the pointer while you make things; opening the screen or a tab starts it again */
static struct { uint32_t sig; uint16_t best[I_END]; uint8_t can[I_END]; } rcp;   /* 1.4.1: best 16 bits (more than 255 recipes) */     /* best: recipe + 1, 0 none; can: 2 make it, 1 here, 0 needs a table */
static struct { item_t it[256]; int n; } ready;

static void recipes_look(void)
{
    uint32_t h = 2166136261u ^ (uint32_t)(A.sim.open == OPEN_TABLE) ^ (uint32_t)(A.sim.open == OPEN_STONECUTTER) << 1;
    int i, k, r;
    for (i = 0; i < INV_N; i++) h = (h ^ (A.sim.inv.s[i].count ? (uint32_t)A.sim.inv.s[i].item << 8 | A.sim.inv.s[i].count : 0)) * 16777619u;
    if (!h) h = 1;
    if (h != rcp.sig) {
        memset(&rcp, 0, sizeof(rcp));
        rcp.sig = h;
        for (r = 0; r < RECIPE_N; r++) {
            item_t o = RECIPES[r].out;
            int can = !rb_here(r) ? 0 : can_craft(&A.sim.inv, r) ? 2 : 1;
            if (RECIPES[r].in[0] == B_FIRE) continue;    /* chain armor: fire can't be held */
            if (!rcp.best[o] || can > rcp.can[o]) { rcp.best[o] = (uint16_t)(r + 1); rcp.can[o] = (uint8_t)can; }
        }
    } else if (ready.n) return;
    for (i = 0; ITEM_ROWS[i] != ROWS_END; i++) {
        item_t it = ITEM_ROWS[i];
        if (it >= GROUP(0) || it == ROW || rcp.can[it] != 2) continue;
        for (k = 0; k < ready.n && ready.it[k] != it; k++) ;
        if (k == ready.n && k < 256) ready.it[ready.n++] = it;
    }
}
static void ready_again(void) { ready.n = 0; recipes_look(); }
static int recipe_for(item_t out) { return (int)rcp.best[out] - 1; }
/* the same, unless Other way picked another */
static int shown_recipe(item_t out)
{
    return A.rb_sel >= 0 && A.rb_sel < RECIPE_N && RECIPES[A.rb_sel].out == out ? A.rb_sel : recipe_for(out);
}
static int makeable(item_t out) { return rcp.can[out] == 2; }

/* the cells of a group (or of a search), cols to a row: an item, or 0 for an empty cell; returns the rows */
#define CELLS 512
static item_t cell[CELLS + 16];
static int cells_of(item_t *out, int most, int cols)
{
    int i, n = 0, g = 0, craft = !A.sim.creative, flow = A.search[0] != 0, k;
    if (V.grp == G_READY && !flow) {
        for (; n < ready.n; n++) out[n] = ready.it[n];
        while (n % cols) out[n++] = 0;
        return n / cols;
    }
    if (craft && !flow && V.grp == G_BUILD) {            /* 1.5 sweep: the wood picker, then that wood's things only */
        for (k = 0; k < WOOD_N && n < most; k++) out[n++] = WOOD_BLOCK(k, WP_LOG);
        while (n % cols && n < most) out[n++] = 0;
    }
    for (i = 0; ITEM_ROWS[i] != ROWS_END; i++) {
        item_t it = ITEM_ROWS[i];
        if (it >= GROUP(0) || it == ROW) {
            if (!flow) while (n % cols && n < most) out[n++] = 0;
            if (it) g = it - GROUP(0);
            continue;
        }
        if (A.search[0]) { if (!name_has(it, A.search)) continue; }
        else if (g != V.grp && !(craft && V.grp == G_BUILD && g == G_NATURE)) continue;
        if (craft) {
            if (!flow && wood_of_item(it) >= 0 && wood_of_item(it) != V.wood) continue;   /* 1.5 sweep: another wood's */
            if (recipe_for(it) < 0) {                       /* nothing makes it: left out, but the colors keep their columns */
                if (V.grp == G_COLOR && !flow && n < most) out[n++] = 0;
                continue;
            }
        }
        if (flow) { for (k = 0; k < n && out[k] != it; k++) ; if (k < n) continue; }
        if (n < most) out[n++] = it;
    }
    while (n % cols && n < most) out[n++] = 0;
    return n / cols;
}

static void tile(Canvas *c, int x, int y, int sz, uint16_t col, int ring)
{
    if (ring) { fill(c, x - 1, y - 1, sz + 1, sz + 1, COL(31, 31, 31)); }
    fill(c, x, y, sz - 1, sz - 1, col);
    fill(c, x, y + sz - 2, sz - 1, 1, shade_px(col, 22));
}

static void slot_look(Canvas *c, int x, int y, int sz, const Slot *k, uint16_t col, int ring, int counts)
{
    tile(c, x, y, sz, col, ring);
    if (!k || !k->count) return;
    slot_icon_at(c, x + (sz - 17) / 2, y + (sz - 17) / 2, k);
    if (counts && k->count > 1) {
        char n[8];
        snprintf(n, sizeof(n), "%d", k->count);
        text(c, x + sz - 1 - text_w(n, 1), y + sz - 11, n, COL(31, 31, 31), 1);
    }
    if (k->used) {
        const ItemInfo *t = item_info(k->item);
        if (t && t->uses) {
            int left = (t->uses - k->used) * (sz - 5) / t->uses;
            fill(c, x + 2, y + sz - 4, sz - 5, 2, COL(2, 2, 2));
            fill(c, x + 2, y + sz - 4, left, 2, left * 3 > sz ? COL(8, 28, 8) : COL(30, 8, 4));
        }
    }
}

/* one of your slots: tap a stack, then where it goes; or drag it */
static void bag_slot(Canvas *c, int x, int y, int sz, int n)
{
    Slot *k = sim_slot(&A.sim, n);
    int on, hit;
    slot_size = sz;
    if (A.slot_n < SLOT_RECS) {
        A.slot_rec[A.slot_n].x = (int16_t)x; A.slot_rec[A.slot_n].y = (int16_t)y; A.slot_rec[A.slot_n].n = (uint8_t)n;
        A.slot_n++;
    }
    if (A.focus_want == n) { A.focus = A.nbtn; A.focus_want = -1; }
    if (A.focus == A.nbtn) { A.focus_slot = n; if (k && k->count) V.over = k->item; }
    hit = hit_area(x, y, sz, sz, &on);
    slot_look(c, x, y, sz, k, A.pick == n ? COL(9, 20, 8) : on ? COL(14, 14, 16) : TILE, on || A.pick == n, !A.sim.creative);
    if (!k || !k->count) {                              /* an empty armor slot says what it takes */
        static const char *const P[4] = { "Head", "Body", "Legs", "Feet" };
        if (n >= SLOT_ARMOR && n < SLOT_ARMOR + ARMOR_N) text(c, x + (sz - 6) / 2, y + (sz - 11) / 2, (char[2]){ P[n - SLOT_ARMOR][0], 0 }, COL(14, 14, 16), 1);
    }
    if (!hit || !k) return;
    if (A.pick < 0) { if (k->count) A.pick = n; return; }
    if (A.pick != n) screen_tick(MODE_OP[A.mode], A.pick, n, 0);
    A.pick = -1;
}

/* the next recipe for the same thing */
static int other_way(int r)
{
    int k = r;
    do k = (k + 1) % RECIPE_N; while (RECIPES[k].out != RECIPES[r].out);
    return k;
}

/* 1.6.4: the most worn one of a thing you carry or wear that a repair can mend (slot, INV_N up for armour), or -1 */
static int repair_slot(item_t it)
{
    item_t mat;
    int i, best = -1, most = 0;
    if (!repair_info(it, &mat)) return -1;
    for (i = 0; i < INV_N + ARMOR_N; i++) {
        const Slot *k = i < INV_N ? &A.sim.inv.s[i] : &A.sim.armor[i - INV_N];
        if (k->count && k->item == it && k->used > most) { most = k->used; best = i; }
    }
    return best;
}
static void repair_button(Canvas *c, int x, int y, int w, int h, item_t it)
{
    item_t mat = 0;
    int n = repair_slot(it), cost = repair_info(it, &mat), have = repair_count(&A.sim.inv, mat);
    char b[40];
    if (n < 0) return;
    snprintf(b, sizeof(b), w > 60 ? "Repair (%d %.9s)" : "Repair", cost, item_name(mat));
    if (button_lit(c, x, y, w, h, b, have > 0 && A.sim.open == OPEN_TABLE) && have > 0 && A.sim.open == OPEN_TABLE)
        screen_tick(0, 0, 0, RECIPE_N + n + 1);
}

/* what the shown thing needs. In the wide layout a column with names, else a strip: then the buttons that make it */
static void craft_panel(Canvas *c, int x, int y, int w, int h)
{
    int r = V.shown ? shown_recipe(V.shown) : -1, i, nin = 0, ok, most, alts = 0, here, wide = h > 100;
    const Recipe *k;
    char b[40];
    fill(c, x, y, w, h, PANEL);
    if (r < 0) {
        para(c, x + 6, y + 6, w - 10, V.grp == G_READY ? "What you can make with what you carry. Pick one." : "Pick something to see what it needs.", SOFT);
        return;
    }
    k = &RECIPES[r];
    here = rb_here(r); ok = here && can_craft(&A.sim.inv, r);
    for (i = 0; i < RECIPE_N; i++) alts += RECIPES[i].out == k->out && RECIPES[i].in[0] != B_FIRE;
    while (nin < RECIPE_IN && k->n[nin]) nin++;
    for (most = 99, i = 0; i < nin; i++) { int m = craft_count(&A.sim.inv, r, i) / k->n[i]; if (m < most) most = m; }
    if (wide) {
        int yy, bh = 20;
        slot_look(c, x + 5, y + 5, 21, &(Slot){ .item = k->out, .count = 1 }, TILE, 0, 0);
        yy = para(c, x + 29, y + 4, w - 31, item_name(k->out), INK);
        food_tag(c, x + 29 + (k->nout > 1 ? 54 : 0), yy, x + w, k->out);   /* 2.0 */
        if (k->nout > 1) { snprintf(b, sizeof(b), "Makes %d", k->nout); text(c, x + 29, yy, b, SOFT, 1); }
        for (i = 0; i < nin; i++) {
            int have = craft_count(&A.sim.inv, r, i), on, iy = y + 36 + i * 22;
            if (hit_area(x + 4, iy, w - 8, 21, &on) && recipe_for(k->in[i]) >= 0) V.shown = k->in[i];
            fill(c, x + 4, iy, w - 8, 21, on ? COL(12, 12, 14) : COL(7, 7, 9));
            item_icon_at(c, x + 6, iy + 2, k->in[i], 0);
            snprintf(b, sizeof(b), "%.11s", item_name(k->in[i]));
            text(c, x + 25, iy, b, INK, 1);
            snprintf(b, sizeof(b), "%d (have %d)", k->n[i], have > 99 ? 99 : have);
            text(c, x + 25, iy + 10, b, have >= k->n[i] ? GOOD : BAD, 1);
        }
        if (alts > 1 && nin < 4 && button(c, x + 4, y + h - 2 * bh - 24, w - 8, 18, "Other way")) A.rb_sel = other_way(r);
        if (A.sim.open == OPEN_TABLE) repair_button(c, x + 4, y + h - 2 * bh - (alts > 1 && nin < 4 ? 44 : 24), w - 8, 18, k->out);   /* 1.6.4 */
        if (!here) para(c, x + 6, y + h - 26, w - 8, RECIPES[r].table == 2 ? "Needs a stonecutter" : "Needs a crafting table", COL(31, 24, 10));
        else {
            if (button_lit(c, x + 4, y + h - 2 * bh - 4, w - 8, bh, ok ? "Make 1" : "Need more", ok) && ok) screen_tick(0, 0, 0, r + 1);
            snprintf(b, sizeof(b), most > 1 ? "Make all %d" : "Make all", most * k->nout);
            if (button(c, x + 4, y + h - bh - 2, w - 8, bh, b) && ok) craft_all(r);
        }
    } else {
        int bx = x + w - 66;
        snprintf(b, sizeof(b), k->nout > 1 ? "%s x%d" : "%s", item_name(k->out), k->nout);
        text(c, x + 5, y + 3, b, INK, 1);
        food_tag(c, x + 11 + text_w(b, 1), y + 3, bx, k->out);   /* 2.0 */
        for (i = 0; i < nin; i++) {
            int have = craft_count(&A.sim.inv, r, i), on, ix = x + 5 + i * 34;
            if (hit_area(ix - 1, y + 14, 33, h - 14, &on) && recipe_for(k->in[i]) >= 0) V.shown = k->in[i];
            if (on) fill(c, ix - 1, y + 14, 33, h - 15, COL(9, 9, 11));
            item_icon_at(c, ix + 7, y + 15, k->in[i], 0);
            snprintf(b, sizeof(b), "%d/%d", have > 99 ? 99 : have, k->n[i]);
            text(c, ix + 15 - text_w(b, 1) / 2, y + 32, b, have >= k->n[i] ? GOOD : BAD, 1);
        }
        if (alts > 1 && nin < 4 && button(c, x + 108, y + 18, 30, 20, "Swap")) A.rb_sel = other_way(r);
        if (!here) para(c, bx + 2, y + 6, 64, RECIPES[r].table == 2 ? "Needs a stonecutter" : "Needs a crafting table", COL(31, 24, 10));
        else {
            if (button_lit(c, bx, y + 2, 64, 20, ok ? "Make 1" : "Need more", ok) && ok) screen_tick(0, 0, 0, r + 1);
            snprintf(b, sizeof(b), most > 1 ? "All %d" : "All", most * k->nout);
            if (A.sim.open == OPEN_TABLE && repair_slot(k->out) >= 0) repair_button(c, bx, y + 23, 64, 20, k->out);   /* 1.6.4: in the place of All */
            else if (button(c, bx, y + 23, 64, 20, b) && ok) craft_all(r);
        }
    }
}

/* the big grid of a group: tiles sz across, cols by vis rows, scrolled a row at a time */
static void item_grid(const Input *in, Canvas *c, int x, int y, int cols, int vis, int sz)
{
    int rows = cells_of(cell, CELLS, cols), i, k, on, hit, top_most = rows > vis ? rows - vis : 0, creative = A.sim.creative, sw;
    item_t was = V.shown;
    int keep = -1;                                      /* the d-pad at the edge of what shows scrolls a row and stays in its column */
    if ((in->pressed & K_MDOWN) && V.at / cols == vis - 1 && V.scroll < top_most) { V.scroll++; keep = V.at; }
    else if ((in->pressed & K_MUP) && V.at >= 0 && V.at < cols && V.scroll > 0) { V.scroll--; keep = V.at; }
    V.at = -1;
    if (in->wheel) V.scroll -= in->wheel > 0 ? 1 : -1;
    if (V.scroll > top_most) V.scroll = top_most;
    if (V.scroll < 0) V.scroll = 0;
    fill(c, x - 2, y - 2, cols * sz + 3, vis * sz + 3, PANEL);
    if (!creative && !V.shown && rows) for (i = 0; i < rows * cols && !V.shown; i++) if (cell[i] && !wood_pick_cell(cell[i])) V.shown = cell[i];
    for (k = 0; k < 2; k++) for (i = 0; i < cols * vis; i++) {      /* the taps first, so what is drawn is what is picked now */
        int tx = x + i % cols * sz, ty = y + i / cols * sz, r, ok, at = V.scroll * cols + i;
        item_t it = at < rows * cols ? cell[at] : 0;
        if (!it) continue;
        r = creative ? -1 : shown_recipe(it);
        if (k) {
            on = V.over == it;
            ok = creative || makeable(it);
            if (wood_pick_cell(it)) {                    /* 1.5 sweep: the picked wood is lit */
                tile(c, tx, ty, sz, WOOD_OF(it) == V.wood ? COL(9, 20, 8) : on ? COL(14, 14, 16) : TILE, on || WOOD_OF(it) == V.wood);
                item_icon_at(c, tx + (sz - 17) / 2, ty + (sz - 17) / 2, it, 0);
                continue;
            }
            tile(c, tx, ty, sz, V.shown == it && !creative ? COL(9, 20, 8) : on ? COL(14, 14, 16) : ok ? TILE : TILE_OFF, on);
            item_icon_at(c, tx + (sz - 17) / 2, ty + (sz - 17) / 2, it, !ok);
            continue;
        }
        if (V.fresh) { A.focus = A.nbtn; V.fresh = 0; }      /* a new screen starts on the first thing */
        if (keep >= 0 && i <= keep && i / cols == keep / cols) A.focus = A.nbtn;   /* the last thing in the row up to that column */
        hit = hit_area(tx, ty, sz, sz, &on);
        if (wood_pick_cell(it)) {                        /* 1.5 sweep: picking a wood shows its things */
            if (on) { V.at = i; V.over = it; }
            if (hit) { sound_click(); if (V.wood != WOOD_OF(it)) { V.wood = WOOD_OF(it); V.shown = 0; } }
            continue;
        }
        if (on) { V.at = i; V.over = it; if (!creative) V.shown = it; }
        if (!hit) continue;
        sound_click();
        if (creative) { screen_tick(OP_PICK, it & 255, it >> 8, 0); A.pick = -1; }
        else if ((A.in->pressed & K_OK ? was : V.at_press) == it && rb_here(r) && can_craft(&A.sim.inv, r)) {
            if (A.in->held & K_SNEAK) craft_all(r); else screen_tick(0, 0, 0, r + 1);   /* its needs were showing: make one, or all with Shift */
        }
    }
    if (!rows) para(c, x + 6, y + 6, cols * sz - 12, A.search[0] ? "Nothing by that name." : "Nothing yet. The other groups show what each thing needs.", SOFT);
    sw = swipe(x, y, cols * sz, vis * sz, 0);
    if (sw) V.scroll += sw * (vis - 1);
    if (top_most) {
        int h = vis * sz, bh = h * vis / rows;
        fill(c, x + cols * sz + 1, y, 3, h - 1, PANEL);
        fill(c, x + cols * sz + 1, y + (h - bh) * V.scroll / top_most, 3, bh - 1, COL(16, 16, 18));
    }
}

static void bag_rows(Canvas *c, int x, int y, int sz)
{
    int i;
    for (i = HOTBAR_N; i < INV_N; i++) bag_slot(c, x + i % 9 * sz, y + (i / 9 - 1) * sz, sz, i);
    for (i = 0; i < HOTBAR_N; i++) bag_slot(c, x + i * sz, y + 3 * sz + 4, sz, i);
}

/* 0 = close the screen */
static int inv_screen(const Input *in, Canvas *bot)
{
    static const char *const MODES[3] = { "All", "Half", "One" };
    char buf[96];
    int w = page_w(bot), x, i, close = 0, creative = A.sim.creative, y = 25, wide, r;
    int chest = A.sim.open == OPEN_CHEST, furnace = A.sim.open == OPEN_FURNACE, disp = A.sim.open == OPEN_DISPENSER;
    int box = chest || furnace || disp, has_search;
    int cart = chest && A.sim.open_y == CART_ENT_Y && A.sim.open_z == CART_ENT_Z;
    int *tab = AT_BENCH() ? &V.bag_table : &V.bag;   /* a table opens on Craft; your own items on the tab you left */
    if (box) w = 252;
    x = (bot->w - w) / 2; r = x + w; wide = w >= 320;
    if (!A.prev_nbtn) {                                   /* just opened: Craft shows the wood you carry (1.5 sweep) */
        V.at = -1; V.bag_table = 0; V.fresh = 1; ready.n = 0; V.shown = V.at_press = 0;
        if (wood_of_item(sim_held(&A.sim)) >= 0) V.wood = wood_of_item(sim_held(&A.sim));
    }
    recipes_look();
    if (in->ptr_down && !A.was_down) V.at_press = V.shown;
    if (creative && V.grp == G_READY) V.grp = G_BUILD;
    if (!creative && V.grp == G_NATURE) V.grp = G_BUILD;
    if (V.shown && !creative && recipe_for(V.shown) < 0) V.shown = 0;
    has_search = !A.p.is_ds && !box && !*tab;
    if (!has_search) A.typing = 0;
    A.slot_n = 0; V.over = 0;
    if (!box && *tab && (in->pressed & (K_NEXT | K_PREV))) { *tab = 0; V.fresh = 1; }   /* shoulder buttons (DSi X, Y): back to the groups, */
    else if (!box && !A.typing && (in->pressed & (K_NEXT | K_PREV))) {              /* and on to the next one */
        do V.grp = (V.grp + ((in->pressed & K_NEXT) ? 1 : G_COUNT - 1)) % G_COUNT; while (V.grp == (creative ? G_READY : G_NATURE));
        V.scroll = 0; A.search[0] = 0; V.shown = 0; V.fresh = 1;
        if (V.grp == G_READY) ready_again();
    }
    if (chest && A.sim.open_pair && (in->pressed & (K_NEXT | K_PREV))) A.page = !A.page;
    if (A.typing) {
        size_t len = strlen(A.search);
        if (in->pressed & K_PAUSE) A.typing = 0;
        else if (in->pressed & K_BACK) { if (len) A.search[len - 1] = 0; V.scroll = 0; }
        else if (in->ch >= 32 && in->ch < 127 && len < SEARCH_MAX) {
            A.search[len] = (char)tolower((unsigned char)in->ch);
            A.search[len + 1] = 0;
            V.scroll = 0;
        }
    } else if (in->pressed & (K_BACK | K_CRAFT)) close = 1;

    /* the top line: the two tabs, the search field, close */
    if (!box) {
        if (button_lit(bot, x, 3, 48, 18, creative ? "Create" : "Craft", !*tab)) { *tab = 0; ready_again(); V.fresh = 1; }
        if (button_lit(bot, x + 50, 3, 36, 18, "Bag", *tab)) { *tab = 1; ready_again(); A.focus_want = A.sim.inv.sel; }
        if (has_search && !*tab && field(bot, x + 90, 3, w - 114, 18, A.typing || A.search[0] ? A.search : "Search", A.typing)) A.typing = 1;
        if (A.toast_ms > 0 && !A.p.is_ds && !A.typing) {  /* a message (an achievement) lies over the field for a moment */
            snprintf(buf, sizeof(buf), "%.*s", (w - 124) / 6, A.toast);
            label_at(bot, x + 96, 7, buf, COL(31, 31, 22));
        }
    } else label_at(bot, x + 5, 7, cart ? "Minecart with Chest" : chest && A.sim.open_pair ? "Large chest" : chest ? "Chest" : furnace ? "Furnace" : "Dispenser", INK);
    if (button(bot, r - 22, 3, 22, 18, "X")) close = 1;

    if (!box && !*tab) {
        int gx = x + 48, sz = 20, cols, vis, n = 0;
        for (i = 0; i < G_COUNT; i++) {
            if (i == (creative ? G_READY : G_NATURE)) continue;
            if (button_lit(bot, x, y - 1 + n * 21, 44, 20, G_NAME[i], V.grp == i && !A.search[0])) { V.grp = i; V.scroll = 0; V.shown = 0; A.search[0] = 0; A.typing = 0; if (i == G_READY) ready_again(); }
            n++;
        }
        if (creative) {
            const char *nm;
            int hx, hs = 20, sy = wide ? 160 : 148, hy = wide ? 171 : 167;
            if (wide) { sz = 22; cols = 12; } else cols = 10;
            vis = 6;
            fill(bot, gx - 2, y - 2, r - gx + 2, vis * sz + 3, PANEL);
            item_grid(in, bot, gx, y, cols, vis, sz);
            fill(bot, gx - 2, sy, r - gx + 2, 192 - sy, PANEL);
            nm = V.over ? item_name((item_t)V.over) : item_name(sim_held(&A.sim));
            text(bot, gx + 3, sy + (wide ? 0 : 4), nm, V.over ? INK : SOFT, 1);
            food_tag(bot, gx + 9 + text_w(nm, 1), sy + (wide ? 0 : 4), r, V.over ? (item_t)V.over : sim_held(&A.sim));
            hx = gx + 3 + (r - gx - 5 - 9 * hs) / 2;
            for (i = 0; i < HOTBAR_N; i++) {
                int on, hit = hit_area(hx + i * hs, hy - 1, hs, 21, &on), sel = i == A.sim.inv.sel;
                if (hit) A.sim.inv.sel = (uint8_t)i;
                slot_look(bot, hx + i * hs, hy, hs, &A.sim.inv.s[i], sel ? COL(9, 20, 8) : on ? COL(14, 14, 16) : TILE, sel, 0);
            }
        } else if (wide) {
            item_grid(in, bot, gx, y, 9, 8, sz);
            craft_panel(bot, gx + 9 * sz + 6, y - 2, r - gx - 9 * sz - 6, 163 + 5);
        } else {
            item_grid(in, bot, gx, y, 10, 6, sz);
            craft_panel(bot, gx - 2, 147, r - gx + 2, 44);
        }
    } else if (!box) {
        int sz = wide ? 22 : 24, sx = x + 2, ax = sx + 9 * sz + 4, by = y + 4 * sz + 8, k, cols;
        fill(bot, x, y - 2, 9 * sz + (creative ? 4 : sz + 8), 4 * sz + 8, PANEL);
        bag_rows(bot, sx, y, sz);
        if (!creative) for (i = 0; i < ARMOR_N; i++) bag_slot(bot, ax, y + i * sz + (i == 3 ? 4 : 0), sz, SLOT_ARMOR + i);
        if (wide) {
            int px = ax + sz + 6;
            fill(bot, px, y - 2, r - px, 4 * sz + 8, PANEL);
            draw_player(bot, px + (r - px) / 2 - 16, y + 4, 2);
            if (!creative) { snprintf(buf, sizeof(buf), "Armor %d", sim_armor(&A.sim)); text(bot, px + (r - px - text_w(buf, 1)) / 2, y + 76, buf, SOFT, 1); }
        }
        label_at(bot, x + 4, by + 4, "Move", SOFT);
        A.mode = choose(bot, x + 36, x + 36 + (wide ? 120 : 102), by, 18, MODES, 3, A.mode);
        if (button(bot, r - 92, by, 44, 18, "Sort")) { screen_tick(OP_SORT, 1, 0, 0); A.pick = -1; }
        if (button(bot, r - 46, by, 46, 18, "Throw") && A.pick >= 0) { screen_tick(OP_DROP, A.pick, 0, 0); A.pick = -1; }
        if (!creative) {                                  /* a row of what can be made right now */
            int ry = by + 21, ts = 20, room = 191 - ry;
            cols = (w - 52) / ts;
            fill(bot, x, ry, w, room, PANEL);
            text(bot, x + 5, ry + (room - 21) / 2, "Quick", SOFT, 1);
            text(bot, x + 5, ry + (room - 21) / 2 + 11, "make", SOFT, 1);
            for (k = 0; k < cols; k++) {
                int on, tx = x + 40 + k * ts, ty = ry + (room - ts) / 2 + 1, hit;
                if (k >= ready.n) break;
                if (k == cols - 1 && ready.n > cols) {
                    if (button(bot, tx, ty - 1, 32 < r - tx ? 32 : r - tx, 20, "...")) { *tab = 0; V.grp = G_READY; V.scroll = 0; }
                    break;
                }
                if (A.focus == A.nbtn) V.over = V.shown = ready.it[k];
                hit = hit_area(tx, ty, ts, ts, &on);
                tile(bot, tx, ty, ts, on ? COL(14, 14, 16) : makeable(ready.it[k]) ? TILE : TILE_OFF, on);
                item_icon_at(bot, tx + 1, ty + 1, ready.it[k], !makeable(ready.it[k]));
                if (hit) { sound_click(); if (((in->pressed & K_OK) || V.at_press == ready.it[k]) && makeable(ready.it[k])) screen_tick(0, 0, 0, recipe_for(ready.it[k]) + 1); }
            }
        }
        /* the name of what the pointer or the stylus is on */
        {
            Slot *pk = A.pick >= 0 ? sim_slot(&A.sim, A.pick) : NULL;
            const char *nm = pk && pk->count ? item_name(pk->item) : V.over ? item_name((item_t)V.over) : "";
            if (A.toast_ms <= 0 || A.p.is_ds) {
                item_t fd = pk && pk->count ? pk->item : (item_t)V.over;
                if (food_of(fd)) fill(bot, x + 96 + text_w(nm, 1), 5, 40, 14, COL(4, 4, 5));
                label_at(bot, x + 96, 7, nm, INK);
                food_tag(bot, x + 102 + text_w(nm, 1), 7, r - 24, fd);
            }
        }
    } else {                                              /* a chest, a furnace or a dispenser over your bag */
        int sz = 19, bw = w - 9 * sz - 8, bx = x + 9 * sz + 8, inv[INV_N], in_box[2 * CHEST_N], nbox = 0, h = chest ? 3 * sz + 3 : 61, half = 0;
        for (i = 0; i < INV_N; i++) inv[i] = i < INV_N - HOTBAR_N ? HOTBAR_N + i : i - (INV_N - HOTBAR_N);
        fill(bot, x, y - 2, 9 * sz + 4, h, PANEL);
        if (chest) {
            nbox = A.sim.open_pair ? 2 * CHEST_N : CHEST_N;
            if (nbox == CHEST_N || A.page > 1) A.page = 0;
            half = A.page * CHEST_N;
            for (i = 0; i < CHEST_N; i++) bag_slot(bot, x + 2 + i % 9 * sz, y + i / 9 * sz, sz, SLOT_C + half + i);
        } else if (disp) {
            nbox = DISPENSER_N;
            for (i = 0; i < nbox; i++) bag_slot(bot, x + 62 + i % 3 * sz, y + i / 3 * sz, sz, SLOT_C + i);
        } else {
            BlockEnt *e = sim_ent(&A.sim, A.sim.open_x, A.sim.open_y, A.sim.open_z);
            int f = e && e->burn_max ? 14 * e->burn / e->burn_max : 0, a = e ? 48 * e->cook / COOK_TICKS : 0, k;
            text(bot, x + 14, y + 5, "Cook", SOFT, 1); text(bot, x + 14, y + 44, "Fuel", SOFT, 1);
            bag_slot(bot, x + 44, y, sz, SLOT_C + FURN_IN);
            bag_slot(bot, x + 44, y + 39, sz, SLOT_C + FURN_FUEL);
            bag_slot(bot, x + 134, y + 19, sz, SLOT_C + FURN_OUT);
            fill(bot, x + 48, y + 22, 11, 14, TILE_OFF);
            if (f) fill(bot, x + 48, y + 36 - f, 11, f, COL(31, 16, 2));
            for (k = 0; k < 48; k++) { int hh = k < 38 ? 3 : 48 - k; fill(bot, x + 76 + k, y + 28 - hh, 1, 2 * hh, k < a ? COL(9, 20, 8) : TILE_OFF); }
        }
        for (i = 0; i < nbox; i++) in_box[i] = SLOT_C + i;
        fill(bot, x, y + h + 1, 9 * sz + 4, 4 * sz + 8, PANEL);
        bag_rows(bot, x + 2, y + h + 3, sz);
        if (nbox) {
            if (button_lit(bot, bx, y - 2, bw, 20, "Take all", 1)) move_all(in_box, nbox, inv, INV_N);
            if (button(bot, bx, y + 20, bw, 20, "Put all")) move_all(inv, INV_N - HOTBAR_N, in_box, nbox);
            if (chest && button(bot, bx, y + 42, bw, 20, "Put same")) { screen_tick(OP_MATCH, 0, 0, 0); A.pick = -1; }
            if (chest && button(bot, bx, y + 68, bw, 20, "Sort")) { screen_tick(OP_SORT, 0, 0, 0); A.pick = -1; }
        }
        A.mode = choose(bot, bx, r, y + 112, 18, MODES, 3, A.mode);
        if (button(bot, bx, y + 132, bw, 18, "Throw") && A.pick >= 0) { screen_tick(OP_DROP, A.pick, 0, 0); A.pick = -1; }
        if (nbox > CHEST_N && button(bot, bx, y + 90, bw, 18, A.page ? "2 of 2" : "1 of 2")) A.page = !A.page;
        { Slot *pk = A.pick >= 0 ? sim_slot(&A.sim, A.pick) : NULL;
          const char *nm = pk && pk->count ? item_name(pk->item) : V.over ? item_name((item_t)V.over) : "";
          label_at(bot, x + 132, 7, nm, INK); }
    }

    if (*tab || box) {   /* a stack dragged from one slot to another; X throws */
        int from = A.pick < 0 ? slot_at(A.press_x, A.press_y) : -1, mx = A.last_x - A.press_x, my = A.last_y - A.press_y;
        Slot *k = from >= 0 ? sim_slot(&A.sim, from) : NULL;
        if (k && k->count && mx * mx + my * my > 25) {
            int to = slot_at(A.last_x, A.last_y);
            if (A.released && to >= 0 && to != from) { screen_tick(MODE_OP[A.mode], from, to, 0); A.released = 0; }
            else if (in->ptr_down) item_icon_at(bot, A.last_x - 8, A.last_y - 8, k->item, 0);
        }
        if (in->pressed & K_DROP) {
            int s = A.pick >= 0 ? A.pick : A.focus_slot;
            Slot *d = s >= 0 ? sim_slot(&A.sim, s) : NULL;
            if (d && d->count) { screen_tick(OP_DROP, s, 0, 0); A.pick = -1; }
        }
    }
    if (A.toast_ms > 0) A.toast_ms -= 16;
    if (close) {
        if (A.sim.open != OPEN_NONE) screen_tick(OP_CLOSE, 0, 0, 0);
        A.pick = -1;
        A.typing = 0;
        A.search[0] = 0;
        return 0;
    }
    if (A.sim.open != OPEN_NONE && !AT_BENCH() && !sim_ent(&A.sim, A.sim.open_x, A.sim.open_y, A.sim.open_z)) {
        screen_tick(OP_CLOSE, 0, 0, 0);                  /* 1.9.8: shut for good: left open, the screen came back at every other frame */
        return 0;
    }
    return 1;
}

/* the DSi's top screen while the items are open: the map, the player and how they are doing; and, while the lower
 * screen shows the grid, what you carry */
static void draw_sheet(Canvas *top)
{
    char buf[64];
    int bag = A.sim.open == OPEN_NONE || AT_BENCH() ? !(AT_BENCH() ? V.bag_table : V.bag) && !A.sim.creative : 0, m = bag ? 100 : 124, i, tx, ty = 8;
    fill(top, 0, 0, top->w, top->h, MENU_SLATE);
    fill(top, 2, 2, m + 4, m + 4, PANEL);
    draw_map(top, 4, 4, m, m, 1);
    tx = m + 8;
    fill(top, tx, 2, 254 - tx, m + 4, PANEL);
    if (bag) {
        draw_player(top, tx + 6, 24, 2);
        tx += 48;
    } else { draw_player(top, tx + 37, 14, 3); tx += 6; ty = 0; }
    if (!A.sim.creative && bag) {
        snprintf(buf, sizeof(buf), "Health %d/%d", A.sim.health, HEALTH_MAX);
        text(top, tx, ty, buf, COL(31, 16, 14), 1);
        snprintf(buf, sizeof(buf), "Food %d/%d", A.sim.food, FOOD_MAX);
        text(top, tx, ty + 12, buf, COL(30, 22, 10), 1);
        snprintf(buf, sizeof(buf), "Armor %d/100", sim_armor(&A.sim));
        text(top, tx, ty + 24, buf, COL(24, 24, 26), 1);
    }
    if (bag) {
        snprintf(buf, sizeof(buf), "X %d", (int)fx_floor(A.sim.pl.x)); text(top, tx, ty + 44, buf, SOFT, 1);
        snprintf(buf, sizeof(buf), "Y %d", (int)fx_floor(A.sim.pl.y)); text(top, tx, ty + 56, buf, SOFT, 1);
        snprintf(buf, sizeof(buf), "Z %d", (int)fx_floor(A.sim.pl.z)); text(top, tx, ty + 68, buf, SOFT, 1);
        fill(top, 2, 108, 252, 82, PANEL);
        for (i = 0; i < INV_N; i++) {
            int row = i < HOTBAR_N ? 3 : i / 9 - 1;
            slot_look(top, 4 + i % 9 * 20, 110 + row * 20 - (row == 3 ? 0 : 0), 20, &A.sim.inv.s[i], TILE, 0, 1);
        }
        for (i = 0; i < ARMOR_N; i++) slot_look(top, 192, 110 + i * 20, 20, &A.sim.armor[i], TILE, 0, 1);
        text(top, 219, 114, "Your", SOFT, 1); text(top, 219, 126, "bag", SOFT, 1);
    } else {
        fill(top, 2, 134, 252, 56, PANEL);
        snprintf(buf, sizeof(buf), "At %d %d %d", (int)fx_floor(A.sim.pl.x), (int)fx_floor(A.sim.pl.y), (int)fx_floor(A.sim.pl.z));
        text(top, 8, 139, buf, INK, 1);
        snprintf(buf, sizeof(buf), "Facing %s", facing()); text(top, 8, 151, buf, SOFT, 1);
        if (!A.sim.creative) {
            snprintf(buf, sizeof(buf), "Health %d/%d", A.sim.health, HEALTH_MAX); text(top, 144, 139, buf, COL(31, 16, 14), 1);
            snprintf(buf, sizeof(buf), "Food %d/%d", A.sim.food, FOOD_MAX); text(top, 144, 151, buf, COL(30, 22, 10), 1);
            snprintf(buf, sizeof(buf), "Armor %d/100", sim_armor(&A.sim)); text(top, 144, 163, buf, COL(24, 24, 26), 1);
        } else text(top, 144, 139, "Creative", SOFT, 1);
    }
    if (A.toast_ms > 0) {
        snprintf(buf, sizeof(buf), "%.40s", A.toast);
        if (bag) label_at(top, 250 - text_w(buf, 1), 93, buf, COL(31, 31, 22)); else text(top, 8, 178, buf, COL(31, 31, 22), 1);
    }
}

int app_item_listed(item_t it)
{
    int i;
    for (i = 0; ITEM_ROWS[i] != ROWS_END; i++) if (ITEM_ROWS[i] == it) return 1;
    return 0;
}
int app_item_shown(void) { return A.state == ST_CRAFT ? V.shown : 0; }

/* ---------------------------------------------------------------- menus */
static void title_art(Canvas *top)
{
    static const signed char ROUND[8][2] = { { -2, 0 }, { 2, 0 }, { 0, -2 }, { 0, 2 }, { 3, 3 }, { -2, 2 }, { 2, -2 }, { -2, -2 } };
    int y = A.p.is_ds ? 34 : 12, x = (top->w - text_w(TITLE, 3)) / 2, k, i;
    for (k = 0; k < 8; k++) for (i = 0; TITLE[i]; i++)      /* 1.2: a dark edge all round, to stand out from the scene */
        glyph(top, x + i * 18 + ROUND[k][0], y + ROUND[k][1], TITLE[i], COL(2, 3, 3), 3);
    for (i = 0; TITLE[i]; i++) glyph(top, x + i * 18, y, TITLE[i], COL(20, 29, 14), 3);
    if (A.p.is_ds) label(top, y + 38, "Ostie Works  v" VERSION, COL(24, 24, 24));
}

/* ---- 0.7.6 settings: category tabs down the left, the chosen category's settings on the right.
 * Two-state settings are switches, numbers are sliders, short lists of named values are segmented
 * buttons. Which settings a build shows is still SETTING_ON[] and setting_shown(); a tab with nothing
 * shown is left out. Laid out on 256x192 and centred on a wider PC canvas. */
enum { CAT_VIDEO, CAT_GRAPHICS, CAT_CONTROLS, CAT_MAP, CAT_WORLD, CAT_AUDIO, CAT_PAD, CAT_KEYS, CAT_TUTORIAL /* 1.9.9 */, CAT_COUNT };   /* 0.9.1: Audio; 0.9.2: Gamepad;
                                                                                    * 0.9.4: Keys (PC), out of Controls */
static const char *const CAT_NAME[CAT_COUNT] = { "Video", "Graphics", "Controls", "Map", "World", "Audio", "Gamepad", "Keys", "Tutorial" };
static const uint8_t SETTING_CAT[S_COUNT] = {
    CAT_CONTROLS, CAT_CONTROLS,                         /* look speed, invert */
    CAT_VIDEO, CAT_VIDEO, CAT_VIDEO, CAT_VIDEO, CAT_VIDEO,   /* view, field of view, brightness, hand, FPS */
    CAT_MAP,                                            /* map */
    CAT_VIDEO, CAT_VIDEO,                               /* full screen, vsync */
    CAT_WORLD, CAT_WORLD,                               /* record a replay, parity check */
    CAT_AUDIO, CAT_AUDIO, CAT_AUDIO,                    /* 0.9.1: master, music, effects */
    CAT_PAD, CAT_PAD, CAT_PAD,                          /* 0.9.2: stick look, invert, vibration */
    CAT_CONTROLS, CAT_CONTROLS, CAT_CONTROLS, CAT_VIDEO,   /* 0.9.4: auto-jump, toggle sneak; 1.1 toggle sprint; view bobbing */
    CAT_MAP,                                            /* 0.9.5: the loading map */
    CAT_GRAPHICS,                                       /* 0.9.6: particles; 1.8: Graphics on the DSi too */
    CAT_GRAPHICS,                                       /* 0.9.6: clouds; 1.8: Graphics on the DSi too */
    CAT_WORLD,                                          /* 0.9.7: smooth lighting (Video is full) */
    CAT_WORLD,                                          /* 1.2: moving menus (Video is full) */
    CAT_GRAPHICS,                                       /* 1.3.2: smooth far textures */
    CAT_AUDIO,                                          /* 1.7.6: surroundings */
    CAT_GRAPHICS,                                       /* 1.9.2: small plants */
    CAT_GRAPHICS,                                       /* 1.9.3: frame pace */
    CAT_VIDEO,                                          /* 1.9.4: most frames, beside vsync */
    CAT_GRAPHICS,                                       /* 1.9.5: far pictures */
    CAT_WORLD,                                          /* 1.9: the speed test */
    CAT_WORLD,                                          /* 1.9.8: grass on steps (Graphics is full) */
};
/* 1.3.2: on the PC, Graphics holds the view and how the world is drawn, with Low, Medium and High at its top */
static int setting_cat(int k)
{
    if (!A.p.is_ds && (k == S_VIEW || k == S_SMOOTH)) return CAT_GRAPHICS;
    return SETTING_CAT[k];
}
enum { PRESET_LOW, PRESET_MEDIUM, PRESET_HIGH, PRESET_CUSTOM };
static const char *const PRESET_NAME[4] = { "Low", "Medium", "High", "Custom" };
/* view, particles, clouds, smooth lighting, smooth far textures; Medium is how a new game starts */
static const uint8_t PRESET[3][6] = { { 4, FX_FEWER, 1, 0, 0, 1 }, { 6, FX_ALL, 2, 1, 1, 0 }, { 10, FX_ALL, 2, 1, 1, 0 } };   /* 1.9.2: and small plants */
static int preset_now(void)
{
    int i;
    for (i = 0; i < 3; i++)
        if (A.view == PRESET[i][0] && A.particles == PRESET[i][1] && A.clouds == PRESET[i][2] && A.smooth == PRESET[i][3]
            && A.mipmaps == PRESET[i][4] && A.plants_near == PRESET[i][5]) return i;
    return PRESET_CUSTOM;
}
/* 1.9.6: the DSi's Speed or looks, at the top of its Graphics: particles, clouds, small plants Near, Frame pace Steady,
 * Far pictures Calm */
static const char *const DSPRESET_NAME[3] = { "Speed", "Balanced", "Looks" };   /* none lit: custom (no room for a fourth) */
static const uint8_t DSPRESET[3][5] = { { FX_OFF, 0, 1, 1, 0 }, { FX_ALL, 1, 1, 1, 0 }, { FX_ALL, 1, 0, 0, 1 } };
static int ds_preset_now(void)
{
    int i;
    for (i = 0; i < 3; i++)
        if ((A.particles == FX_OFF) == (DSPRESET[i][0] == FX_OFF) && (A.clouds != 0) == DSPRESET[i][1]
            && A.plants_near == DSPRESET[i][2] && A.steady == DSPRESET[i][3] && A.calm == DSPRESET[i][4]) return i;
    return PRESET_CUSTOM;
}
static const char *const DSVIEW_NAME[3] = { "24", "32", "Auto" };   /* 1.2.4: Auto keeps 30 frames a second */

#define SET_TAB_X 2                                     /* from the layout's left edge */
#define SET_TAB_W 54
#define SET_PX 60                                       /* the settings panel */
#define SET_PW 194
#define SET_ROW_Y(r) (24 + (r) * 21)
#define SET_ROW_H 18

static void draw_switch(Canvas *c, int x, int y, int on, int focused)
{
    fill(c, x, y, 26, 14, focused ? COL(31, 31, 31) : COL(1, 1, 1));
    fill(c, x + 1, y + 1, 24, 12, on ? COL(9, 20, 8) : COL(6, 6, 7));
    fill(c, x + 1, y + 11, 24, 2, on ? COL(4, 11, 4) : COL(3, 3, 4));
    fill(c, x + (on ? 14 : 2), y + 2, 10, 10, on ? COL(30, 30, 30) : COL(19, 19, 20));
}

/* a bar with a knob from lo to hi in steps of st: tap or drag along it; - and + at its ends for the
 * d-pad and keys. 78 px wide. Gives the value it now shows */
static int slider(Canvas *c, int x, int y, int v, int lo, int hi, int st)
{
    int n = (hi - lo) / st, bx = x + 16, bw = 46, kw = 6, pos;
    /* 0.9.2: - and + take taps 16 wide and the row's height, up to the bar */
    if (small_button(c, x, y + 2, 14, 14, x - 2, y, 16, SET_ROW_H, "-") && v > lo) v -= st;
    if (A.in->ptr_down && !A.swallow && inside(A.press_x, A.press_y, bx - 1, y, bw + 2, SET_ROW_H)) {
        int i = ((A.last_x - bx - kw / 2) * n + (bw - kw) / 2) / (bw - kw);
        if (A.last_x - bx - kw / 2 < 0) i = 0;
        if (i > n) i = n;
        v = lo + i * st;
        A.drag_owned = 1;                               /* 0.9.2: no swipe */
    }
    if (small_button(c, bx + bw + 2, y + 2, 14, 14, bx + bw + 1, y, 16, SET_ROW_H, "+") && v < hi) v += st;
    pos = (v - lo) / st * (bw - kw) / n;
    fill(c, bx, y + 7, bw, 4, COL(2, 2, 2));
    fill(c, bx, y + 7, pos + kw / 2, 4, COL(9, 20, 8));
    fill(c, bx + pos, y + 2, kw, 14, COL(1, 1, 1));
    fill(c, bx + pos + 1, y + 3, kw - 2, 12, COL(27, 27, 28));
    return v;
}

/* one small button per value, ending at x_end, the current one lit. Gives the chosen value */
static int segments(Canvas *c, int x_end, int y, const char *const *names, int n, int cur)
{
    int i, x = x_end + 2;
    for (i = 0; i < n; i++) x -= text_w(names[i], 1) + 8;
    for (i = 0; i < n; i++) {
        int w = text_w(names[i], 1) + 6;
        if (button_lit(c, x, y + 1, w, 16, names[i], i == cur)) cur = i;
        x += w + 2;
    }
    return cur;
}

static int setting_value(int k)
{
    switch (k) {
    case S_LOOK:   return A.look;
    case S_INVERT: return A.invert;
    case S_VIEW:   return A.p.is_ds ? A.ds_view : A.view;
    case S_FOV:    return A.fov;
    case S_BRIGHT: return A.bright;
    case S_HAND:   return A.hand;
    case S_FPS:    return A.show_fps;
    case S_MAP:    return A.map;
    case S_FULL:
        if (A.p.is_fullscreen) A.fullscreen = A.p.is_fullscreen();   /* F11 changes it too */
        return A.fullscreen;
    case S_VSYNC:  return A.vsync;
    case S_RECORD: return A.recording;
    case S_MASTER: return A.vol_master;             /* 0.9.1 */
    case S_MUSIC:  return A.vol_music;
    case S_EFFECTS: return A.vol_fx;
    case S_SURROUND: return A.vol_amb;            /* 1.7.6 */
    case S_PAD_LOOK: return A.pad_look;             /* 0.9.2 */
    case S_PAD_INVERT: return A.pad_invert;
    case S_RUMBLE: return A.pad_rumble;
    case S_AUTOJUMP: return A.autojump;             /* 0.9.4 */
    case S_TOGGLE_SNEAK: return A.toggle_sneak;
    case S_TOGGLE_SPRINT: return A.toggle_sprint;   /* 1.1 */
    case S_BOBBING: return A.bobbing;
    case S_LOADMAP: return A.load_map;              /* 0.9.5 */
    case S_PARTICLES: return A.particles;           /* 0.9.6 */
    case S_CLOUDS: return A.clouds;                 /* 0.9.6 */
    case S_SMOOTH: return A.smooth;                 /* 0.9.7 */
    case S_MOVING: return A.moving;                 /* 1.2 */
    case S_MIPMAPS: return A.mipmaps;               /* 1.3.2 */
    case S_PLANTS: return A.plants_near;            /* 1.9.2 */
    case S_PACE: return A.steady;                   /* 1.9.3 */
    case S_MOSTFPS: return A.most_fps;              /* 1.9.4 */
    case S_FARPIC: return A.calm;                   /* 1.9.5 */
    case S_GRASS: return A.grass_steps;             /* 1.9.8 */
    default:       return 0;
    }
}

/* draws one setting's row; gives its new value (the same when untouched), or 1 for the parity check */
static int setting_row(Canvas *c, int ox, int k, int y)
{
    char buf[48];
    int px = ox + SET_PX, r = px + SET_PW - 2, v = setting_value(k), on;
    const char *name = NULL;
    switch (k) {
    case S_INVERT: name = "Invert Y"; break;
    case S_HAND:   name = "Show hand"; break;
    case S_FPS:    name = "FPS and frame time"; break;
    case S_FULL:   name = "Full screen"; break;
    case S_VSYNC:  name = "VSync"; break;
    case S_RECORD: name = "Record replay"; break;
    case S_PAD_INVERT: name = "Invert stick Y"; break;   /* 0.9.2 */
    case S_RUMBLE: name = "Vibration"; break;
    case S_AUTOJUMP: name = "Auto-jump"; break;     /* 0.9.4 */
    case S_TOGGLE_SNEAK: name = "Toggle sneak"; break;
    case S_TOGGLE_SPRINT: name = "Toggle sprint"; break;   /* 1.1 */
    case S_BOBBING: name = "View bobbing"; break;
    case S_LOADMAP: name = "Map while loading"; break;   /* 0.9.5 */
    case S_SMOOTH: name = "Smooth lighting"; break;  /* 0.9.7 */
    case S_MOVING: name = "Moving menu background"; break;   /* 1.2 */
    case S_MIPMAPS: name = "Smooth far textures"; break;   /* 1.3.2 */
    case S_GRASS: name = "Grass on steps"; break;   /* 1.9.8 */
    default: break;
    }
    if (name) {                                         /* a switch: the whole row is the target */
        int hit = hit_area(px, y, SET_PW, SET_ROW_H, &on);
        fill(c, px, y, SET_PW, SET_ROW_H, on ? COL(9, 9, 10) : COL(4, 4, 5));
        text(c, px + 3, y + 4, name, COL(30, 30, 30), 1);
        draw_switch(c, r - 26, y + 2, v, on);
        return hit ? !v : v;
    }
    fill(c, px, y, SET_PW, SET_ROW_H, COL(4, 4, 5));
    switch (k) {
    case S_LOOK: case S_PAD_LOOK:
        snprintf(buf, sizeof(buf), "%s: %d", k == S_LOOK ? "Look speed" : "Stick look", v);
        text(c, px + 3, y + 4, buf, COL(30, 30, 30), 1);
        return slider(c, r - 78, y, v, 1, 5, 1);
    case S_FOV:
        snprintf(buf, sizeof(buf), "Field of view: %d", v);
        text(c, px + 3, y + 4, buf, COL(30, 30, 30), 1);
        return slider(c, r - 78, y, v, 50, 110, 10);
    case S_VIEW:
        if (!A.p.is_ds) {
            snprintf(buf, sizeof(buf), "View: %d chunks", v);
            text(c, px + 3, y + 4, buf, COL(30, 30, 30), 1);
            return slider(c, r - 78, y, v, 4, 10, 1);
        }
        if (A.p.max_radius < 3 || !DS_VIEW_CHOICE) {    /* not enough memory for 32; 1.9: the DSi's one setup is 24 */
            text(c, px + 3, y + 4, "View: 24 blocks (fixed)", COL(22, 22, 22), 1);
            return v;
        }
        text(c, px + 3, y + 4, "View (blocks)", COL(30, 30, 30), 1);
        {
            int pick = segments(c, r, y, DSVIEW_NAME, 3, v == 32 ? 1 : v ? 0 : 2);
            return pick == 1 ? 32 : pick == 0 ? 24 : 0;
        }
    case S_BRIGHT:
        text(c, px + 3, y + 4, "Brightness", COL(30, 30, 30), 1);
        return segments(c, r, y, BRIGHT_NAME, 3, v);
    case S_MAP:
        text(c, px + 3, y + 4, "Map", COL(30, 30, 30), 1);
        return segments(c, r, y, MAP_NAME, 3, v);
    case S_PARTICLES:                                   /* 0.9.6 */
        text(c, px + 3, y + 4, "Particles", COL(30, 30, 30), 1);
        if (A.p.is_ds) return segments(c, r, y, ONOFF_NAME, 2, v == FX_OFF) ? FX_OFF : FX_ALL;   /* 1.8 */
        return FX_ALL - segments(c, r, y, PART_NAME, 3, FX_ALL - v);
    case S_FARPIC:                                      /* 1.9.5 */
        text(c, px + 3, y + 4, "Far pictures", COL(30, 30, 30), 1);
        return segments(c, r, y, FARPIC_NAME, 2, v);
    case S_MOSTFPS:                                     /* 1.9.4 */
        text(c, px + 3, y + 4, "Most frames", COL(30, 30, 30), 1);
        return segments(c, r, y, FPS_NAME, 4, v);
    case S_PACE:                                        /* 1.9.3 */
        text(c, px + 3, y + 4, "Frame pace", COL(30, 30, 30), 1);
        return segments(c, r, y, PACE_NAME, 2, v);
    case S_PLANTS:                                      /* 1.9.2 */
        text(c, px + 3, y + 4, "Small plants", COL(30, 30, 30), 1);
        return segments(c, r, y, PLANTS_NAME, 2, v);
    case S_CLOUDS:                                      /* 0.9.6 */
        text(c, px + 3, y + 4, "Clouds", COL(30, 30, 30), 1);
        if (A.p.is_ds) return segments(c, r, y, CLOUDS_NAME, 2, v != 0);   /* 1.8: flat or off */
        return segments(c, r, y, CLOUDS_NAME, 3, v);
    case S_MASTER: case S_MUSIC: case S_EFFECTS: case S_SURROUND:   /* 0.9.1; 1.7.6 surroundings */
        snprintf(buf, sizeof(buf), "%s: %d%%", k == S_MASTER ? "Master" : k == S_MUSIC ? "Music" : k == S_SURROUND ? "Surroundings" : "Effects", v);
        text(c, px + 3, y + 4, buf, COL(30, 30, 30), 1);
        return slider(c, r - 78, y, v, 0, 100, 10);
    default:                                            /* parity check, speed test: an action */
        text(c, px + 3, y + 4, k == S_SPEEDTEST ? "Speed test" : "Parity check", COL(30, 30, 30), 1);
        return button(c, r - 40, y + 1, 40, 16, "Run");
    }
}

/* 0.9 (PC): the keys, two columns: each action and its key, and Reset. 0.9.4: on a Keys tab of their own, seven rows
 * to a column (Sprint made 13), which leaves Controls room for its settings.
 * Pick one, then press a key or mouse button for it; Esc keeps the old one. A key another action has swaps */
static void keys_panel(Canvas *c, int ox, int row)
{
    char buf[32];
    int a;
    for (a = 0; a <= KA_COUNT; a++) {
        int x = ox + SET_PX + (a / 7) * 98, y = SET_ROW_Y(row) + (a % 7) * 20;
        if (a == KA_COUNT) {
            if (button(c, x, y, 96, 18, "Reset keys")) {
                app_keys_default();
                store_settings();
                A.bind_wait = 0;
                snprintf(A.bind_note, sizeof(A.bind_note), "Keys back to the defaults");
            }
            break;
        }
        snprintf(buf, sizeof(buf), "%s: %s", KA_NAME[a], A.bind_wait == a + 1 ? "?" : app_key_name(A.keys[a]));
        if (button_lit(c, x, y, 96, 18, buf, A.bind_wait == a + 1)) {
            A.bind_wait = a + 1;
            snprintf(A.bind_note, sizeof(A.bind_note), "Press a key for %s (Esc: keep)", KA_NAME[a]);
        }
    }
}

/* 0.9: a key (or click) for the action being bound, if one came this frame */
static void bind_take(int key)
{
    int a = A.bind_wait - 1, old = A.keys[a], r, b;
    if (!key) return;
    A.bind_wait = 0;
    A.bind_note[0] = 0;
    if (key == 1) A.swallow = 1;                        /* the click that bound it is no tap on what lies under it */
    if (key == KC_ESC) return;
    r = app_bind_key(a, key);
    if (!r) { snprintf(A.bind_note, sizeof(A.bind_note), "%s is fixed: pick another", app_key_name(key)); return; }
    store_settings();
    for (b = 0; r == 2 && b < KA_COUNT; b++)
        if (b != a && A.keys[b] == old) snprintf(A.bind_note, sizeof(A.bind_note), "Swapped: %s is now %s", KA_NAME[b], app_key_name(old));
}

/* 0.9.2 (PC): the Gamepad tab's picture of the controller under its settings */
static void pad_panel(Canvas *c, int ox, int row)
{
    static const char *const LINES[8] = {
        "L stick  move     R stick  look", "RT  break, hit    LT  use, place", "A  jump   B  sneak   X  throw",
        "Y  items          Start  pause", "RB LB  hotbar     View  fly", "L click sprint  R click zoom",
        "D-pad: map, pick, < > hotbar", "Menus: d-pad, A ok, B back" };   /* 0.9.4 */
    int i, x = ox + SET_PX + 3, y = SET_ROW_Y(row) + 2;
    text(c, x, y, A.pad_on ? "Controller connected" : "No controller (plug one in)", A.pad_on ? COL(12, 30, 12) : COL(26, 26, 18), 1);
    for (i = 0; i < 8; i++) text(c, x, y + 14 + i * 11, LINES[i], COL(24, 24, 26), 1);
}

#include "hints_page.h"
static void packs_open(void);                          /* 1.9.7: pack_page.h */
static const char *pack_label(void);
static void settings_screen(Canvas *bot, int back)
{
    char buf[64];
    int ox = (bot->w - 256) / 2, has[CAT_COUNT] = { 0 }, k, cat, j = 0, row = 0;
    int pressed = -1, nv = 0;
    for (k = 0; k < S_COUNT; k++) if (setting_shown(k)) has[setting_cat(k)] = 1;
    has[CAT_TUTORIAL] = 1;                              /* 1.9.9 */
    has[CAT_KEYS] = !A.p.is_ds;                         /* 0.9.4: the DSi's buttons are fixed */
    if (A.set_tab < 0 || A.set_tab >= CAT_COUNT || !has[A.set_tab])
        for (A.set_tab = 0; A.set_tab < CAT_COUNT - 1 && !has[A.set_tab]; A.set_tab++) {}
    if (A.set_tab != CAT_KEYS || A.p.is_ds) { A.bind_wait = 0; A.bind_note[0] = 0; }
    if (A.bind_wait && A.pad_press && !A.in->key) {   /* 0.9.2: a controller's button binds nothing */
        A.bind_wait = 0;
        A.min.pressed &= ~A.pad_press;
        back = 0;
        snprintf(A.bind_note, sizeof(A.bind_note), "Keys only: the controller is fixed");
    }
    if (A.bind_wait) { back = 0; bind_take(A.in->key); }   /* 0.9: Esc while waiting keeps the key, and stays here */
    label(bot, 7, A.bind_note[0] ? A.bind_note : "Settings", A.bind_note[0] ? COL(31, 31, 18) : COL(31, 31, 31));
    {
        int ntab = 0, step, h;
        for (cat = 0; cat < CAT_COUNT; cat++) ntab += has[cat];
        step = ntab > 8 ? 16 : ntab > 7 ? 18 : 20; h = ntab > 8 ? 15 : ntab > 7 ? 16 : 18;   /* 1.9.9: nine at 16 */   /* 1.3.2: eight fit 18 apart (the PC's Graphics) */
        for (cat = 0; cat < CAT_COUNT; cat++) {
            if (!has[cat]) continue;
            if (button_lit(bot, ox + SET_TAB_X, 24 + j * step, SET_TAB_W, h, CAT_NAME[cat], cat == A.set_tab)) { A.set_tab = cat; hint_topic = -1; hint_ask = 0; }   /* 0.9.4: 20 apart (was 24): seven fit */
            j++;
        }
    }
    if (A.set_tab == CAT_GRAPHICS && !A.p.is_ds) {      /* 1.3.2: Low, Medium, High, or Custom when anything else is picked */
        int y = SET_ROW_Y(row), was = preset_now(), pick;
        fill(bot, ox + SET_PX, y, SET_PW, SET_ROW_H, COL(4, 4, 5));
        text(bot, ox + SET_PX + 3, y + 4, "Preset", COL(30, 30, 30), 1);
        pick = segments(bot, ox + SET_PX + SET_PW - 2, y, PRESET_NAME, 4, was);
        if (pick != was && pick != PRESET_CUSTOM) {
            const uint8_t *p = PRESET[pick];
            int view = A.view;
            A.view = p[0]; A.particles = p[1]; A.clouds = p[2]; A.mipmaps = p[4]; A.plants_near = p[5];
            if (A.smooth != p[3]) { A.smooth = p[3]; smooth_apply(); }
            if (view != A.view && A.settings_back == ST_PAUSE) toast("View changes when you next open a world");
            store_settings();
        }
        row++;
    }
    if (0 && A.set_tab == CAT_GRAPHICS && A.p.is_ds) {  /* 1.9.6: Speed, Balanced, Looks, or Custom when anything else is picked.
                                                         * 1.9: gone, with the DSi's one tuned setup */
        int y = SET_ROW_Y(row), was = ds_preset_now(), pick;
        fill(bot, ox + SET_PX, y, SET_PW, SET_ROW_H, COL(4, 4, 5));
        pick = segments(bot, ox + SET_PX + SET_PW - 2, y, DSPRESET_NAME, 3, was);
        if (pick != was && pick != PRESET_CUSTOM) {
            const uint8_t *p = DSPRESET[pick];
            A.particles = p[0]; A.clouds = p[1]; A.plants_near = p[2]; A.steady = p[3]; A.calm = p[4];
            store_settings();
        }
        row++;
    }
    for (k = 0; k < S_COUNT; k++) {
        int v;
        if (!setting_shown(k) || setting_cat(k) != A.set_tab) continue;
        v = setting_row(bot, ox, k, SET_ROW_Y(row));
        if (k == S_PARITY || k == S_SPEEDTEST ? v : v != setting_value(k)) { pressed = k; nv = v; }
        row++;
        if (k == S_PARITY || k == S_RECORD || k == S_SPEEDTEST) {   /* a line on what it does */
            label_at(bot, ox + SET_PX + 4, SET_ROW_Y(row) + 4,
                 k == S_PARITY ? "Runs the PC and DSi match check" : k == S_SPEEDTEST ? "Plays itself, about 3 minutes"
                 : "Keeps replay.orp in this world",
                 COL(22, 22, 23));
            row++;                                      /* 0.9.6: the next row goes below it (Particles) */
        }
    }
    if (A.set_tab == CAT_GRAPHICS && A.p.packs) {      /* 1.9.7: the look, on a page of its own */
        int y = SET_ROW_Y(row), bw = 104;
        snprintf(buf, sizeof(buf), "%.14s >", pack_label());
        fill(bot, ox + SET_PX, y, SET_PW, SET_ROW_H, COL(4, 4, 5));
        text(bot, ox + SET_PX + 3, y + 4, "Texture pack", COL(30, 30, 30), 1);
        if (button(bot, ox + SET_PX + SET_PW - 2 - bw, y + 1, bw, 16, buf)) { packs_open(); return; }
        row++;
    }
    if (A.set_tab == CAT_KEYS && !A.p.is_ds) keys_panel(bot, ox, row);   /* 0.9; 0.9.4: its own tab */
    if (A.set_tab == CAT_PAD) pad_panel(bot, ox, row);    /* 0.9.2 */
    if (A.set_tab == CAT_TUTORIAL) {                    /* 1.9.9 */
        int page = hint_topic >= 0;
        if (hints_panel(bot, ox, back)) return;
        if (page) back = 0;                             /* Back closes the page first */
    }
    {                                                   /* 0.9.2: a swipe up or down the panel: the next or last tab */
        int sw = swipe(ox + SET_PX, 20, SET_PW, 146, 0), t = A.set_tab;
        while (sw && (t = (t + sw + CAT_COUNT) % CAT_COUNT) != A.set_tab && !has[t]) {}
        if (sw) { A.set_tab = t; A.bind_wait = 0; A.bind_note[0] = 0; }
    }
    switch (pressed) {
    case S_LOOK:   A.look = nv; break;
    case S_INVERT: A.invert = nv; break;
    case S_VIEW:
        if (!A.p.is_ds) A.view = nv;
        else if (A.p.max_radius >= 3) A.ds_view = nv;   /* 24 draws about half as much: smoother in busy biomes */
        /* 0.7.5: the PC said nothing here before; on both, a new view distance needs the world loaded again */
        if (A.settings_back == ST_PAUSE && (!A.p.is_ds || A.p.max_radius >= 3)) toast("View changes when you next open a world");
        break;
    case S_FOV:    A.fov = nv; break;
    case S_BRIGHT: A.bright = nv; break;
    case S_HAND:   A.hand = nv; break;
    case S_FPS:    A.show_fps = nv; break;
    case S_MAP:    A.map = nv; break;
    case S_MASTER: A.vol_master = nv; sound_set_volume(A.vol_master, A.vol_music, A.vol_fx); break;   /* 0.9.1 */
    case S_MUSIC:  A.vol_music = nv; sound_set_volume(A.vol_master, A.vol_music, A.vol_fx); break;
    case S_EFFECTS: A.vol_fx = nv; sound_set_volume(A.vol_master, A.vol_music, A.vol_fx); break;
    case S_SURROUND: A.vol_amb = nv; sound_set_surroundings(A.vol_amb); break;   /* 1.7.6 */
    case S_PAD_LOOK: A.pad_look = nv; break;        /* 0.9.2 */
    case S_PAD_INVERT: A.pad_invert = nv; break;
    case S_RUMBLE: A.pad_rumble = nv; break;
    case S_AUTOJUMP: A.autojump = nv; break;        /* 0.9.4 */
    case S_TOGGLE_SNEAK: A.toggle_sneak = nv; A.sneak_on = 0; break;
    case S_TOGGLE_SPRINT: A.toggle_sprint = nv; A.sprint_on = 0; break;   /* 1.1 */
    case S_BOBBING: A.bobbing = nv; break;
    case S_LOADMAP: A.load_map = nv; break;         /* 0.9.5 */
    case S_PARTICLES: A.particles = nv; break;      /* 0.9.6 */
    case S_CLOUDS: A.clouds = nv; break;            /* 0.9.6 */
    case S_SMOOTH: A.smooth = nv; smooth_apply(); break;   /* 0.9.7 */
    case S_MOVING: A.moving = nv; break;            /* 1.2 */
    case S_MIPMAPS: A.mipmaps = nv; break;          /* 1.3.2 */
    case S_PLANTS: A.plants_near = nv; break;       /* 1.9.2 */
    case S_PACE: A.steady = nv; break;              /* 1.9.3 */
    case S_MOSTFPS: A.most_fps = nv; break;         /* 1.9.4 */
    case S_FARPIC: A.calm = nv; break;              /* 1.9.5 */
    case S_GRASS: A.grass_steps = nv; smooth_apply(); break;   /* 1.9.8 */
    case S_FULL:   A.fullscreen = nv; A.p.set_fullscreen(A.fullscreen); break;
    case S_VSYNC:  A.vsync = nv; A.p.set_vsync(A.vsync); break;
    case S_RECORD: {
        if (A.recording) stop_recording();
        else {
            char rp[SAVE_PATH_MAX + 16];
            snprintf(rp, sizeof(rp), "%s/replay.orp", A.save.dir);
            A.recording = rec_start(&A.rec, rp, A.save.meta.seed, A.w.gen, &A.sim, &A.w.park);
            /* a replay starts from the seed's own terrain, so earlier edits make it play back differently */
            toast(!A.recording ? "Could not start recording"
                  : world_has_edits() ? "Recording: edited world, may not replay"
                  : "Recording (replay.orp)");
        }
        break;
    }
    case S_PARITY: {
        uint32_t h, h2;
        pano_drop();
        init_world_mem();
        h = core_check(&A.w);
        h2 = sim_selftest(&A.w);
        world_reset(&A.w, 0, NULL);
        snprintf(buf, sizeof(buf), "Result: %08X  sim %08X", (unsigned)h, (unsigned)h2);
        message(ST_SETTINGS, "Simulation check finished.", buf, "PC and DSi should match.");
        break;
    }
    default: break;
    }
    /* 0.7.5: kept at once, not only on Back, so closing the window or turning the DSi off keeps the change */
    if (pressed == S_SPEEDTEST) bench_start();
    if (pressed >= 0 && pressed != S_RECORD && pressed != S_PARITY && pressed != S_SPEEDTEST) store_settings();
    if (A.state != ST_SETTINGS) return;
    if (button(bot, ox + SET_TAB_X, 168, SET_TAB_W, 20, "Back") || back) {
        store_settings();
        A.bind_wait = 0; A.bind_note[0] = 0;
        set_state(A.settings_back);
    }
}

#define BW 180
#define BX ((bot->w - BW) / 2)

/* ---------------------------------------------------------------- 0.8: writing on a sign
 * Four lines of up to 15 letters, as in Beta. Each letter is a paused tick (OP_TEXT), so a replay writes the
 * same. PC: type; Backspace rubs out, Enter or Down goes to the next line, Up to the one before, Esc is Done.
 * DSi: the sign up top and a keyboard on the touch screen; B rubs out, A or Down next line, START is Done */
static void sign_board(Canvas *c, int y, int sc)
{
    const BlockEnt *e = A.sim.open == OPEN_SIGN ? sim_ent(&A.sim, A.sim.open_x, A.sim.open_y, A.sim.open_z) : NULL;
    int w = SIGN_COLS * 6 * sc + 12 * sc, lh = 11 * sc, h = SIGN_LINES * lh + 6 * sc, x = (c->w - w) / 2, i, j;
    char line[SIGN_COLS + 2];
    for (j = 0; j < h; j += 4 * sc) for (i = 0; i < w; i += 16 * sc) {   /* planks, in big squares of the sign's wood */
        int k, m;
        for (m = 0; m < 4 * sc && j + m < h; m++) for (k = 0; k < 16 * sc && i + k < w; k++)
            c->px[(y + j + m) * c->w + x + i + k] = tex_px[T_SIGN][((j + m) / sc % 16) * 16 + (k / sc) % 16];
    }
    fill(c, x - 2, y - 2, w + 4, 2, COL(8, 5, 2)); fill(c, x - 2, y + h, w + 4, 2, COL(8, 5, 2));
    fill(c, x - 2, y, 2, h, COL(8, 5, 2)); fill(c, x + w, y, 2, h, COL(8, 5, 2));
    fill(c, c->w / 2 - 3 * sc, y + h + 2, 6 * sc, 8 * sc, COL(12, 8, 4));   /* the post */
    for (i = 0; i < SIGN_LINES; i++) {
        int n = sign_line(e, i, line), cur = e && e->burn % SIGN_LINES == i, ly = y + 3 * sc + i * lh;
        if (cur) {                                      /* the line being written: > text < and a cursor */
            line[n] = '_'; line[n + 1] = 0;
            text(c, x + 2 * sc, ly, ">", COL(2, 2, 2), sc);
            text(c, x + w - 8 * sc, ly, "<", COL(2, 2, 2), sc);
        }
        if (line[0]) {
            int lx = x + (w - (int)strlen(line) * 6 * sc) / 2, k;
            for (k = 0; line[k]; k++)                   /* 0.9.7: in the dye's colour */
                glyph(c, lx + k * 6 * sc, ly, (unsigned char)line[k], e && (e->cook & 31) ? (uint16_t)(0x8000 | sign_ink(e)) : COL(1, 1, 1), sc);
        }
    }
}

/* the DSi's touch keyboard: four rows of keys from y, then Caps, Space, Del and a last key named last.
 * Gives the letter tapped, 8 for Del, 10 for the last key, or -1 (0.9: shared by the sign and Rename) */
static int key_grid(Canvas *bot, int y, const char *last)
{
    static const char *const ROWS[4] = { "1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm,.?" };
    int i, j, got = -1;
    for (j = 0; j < 4; j++) for (i = 0; i < 10; i++) {
        char k[2];
        k[0] = A.sign_caps && ROWS[j][i] >= 'a' && ROWS[j][i] <= 'z' ? (char)(ROWS[j][i] - 32) : ROWS[j][i];
        k[1] = 0;
        if (button(bot, 8 + i * 24, y + j * 26, 22, 24, k)) got = (unsigned char)k[0];
    }
    if (button(bot, 8, y + 104, 44, 24, A.sign_caps ? "abc" : "ABC")) A.sign_caps = !A.sign_caps;
    if (button(bot, 54, y + 104, 94, 24, "Space")) got = ' ';
    if (button(bot, 150, y + 104, 44, 24, "Del")) got = 8;
    if (button(bot, 196, y + 104, 52, 24, last)) got = 10;
    return got;
}

static void sign_screen(const Input *in, Canvas *top, Canvas *bot)
{
    int done = 0, k;
    if (A.sim.open != OPEN_SIGN) { set_state(ST_GAME); return; }
    A.focus = -1;                                       /* keys here type; they do not move a focus */
    label(top, A.p.is_ds ? 10 : 8, "Edit sign message", COL(31, 31, 31));
    sign_board(top, A.p.is_ds ? 30 : 22, 2);
    if (in->ch >= 32 && in->ch < 127) screen_tick(OP_TEXT, (unsigned char)in->ch, 0, 0);
    if ((in->pressed & K_BACK) && !(in->pressed & K_PAUSE)) screen_tick(OP_TEXT, 8, 0, 0);
    if (in->pressed & (K_OK | K_MDOWN)) screen_tick(OP_TEXT, 10, 0, 0);
    if (in->pressed & K_MUP) screen_tick(OP_TEXT, 11, 0, 0);
    if (in->pressed & K_PAUSE) done = 1;
    if (A.p.is_ds) {
        label(top, 156, "B rub out   A next line", COL(20, 22, 24));
        label(top, 170, "START or Done when finished", COL(20, 22, 24));
        label_at(bot, 8, 12, "Write on the sign", COL(31, 31, 31));
        if (button(bot, 194, 6, 56, 22, "Done")) done = 1;
        if ((k = key_grid(bot, 36, "Line")) >= 0) screen_tick(OP_TEXT, k, 0, 0);
        label_at(bot, 8, 172, "Lines hold 15 letters", COL(16, 18, 20));
    } else {
        label(top, 142, "Enter: next line   Up: line before", COL(20, 22, 24));
        label(top, 153, "Backspace rubs out   Esc: done", COL(20, 22, 24));
        if (button(top, (top->w - 100) / 2, 166, 100, 22, "Done")) done = 1;
    }
    A.focus = -1;
    if (done) { screen_tick(OP_CLOSE, 0, 0, 0); set_state(ST_GAME); }
}

/* 0.9: a number of any size in decimal (a world's seed) */
static void u64_text(char out[24], uint64_t v)
{
    char t[24];
    int n = 0, i;
    do { t[n++] = (char)('0' + (int)(v % 10)); v /= 10; } while (v && n < 21);
    for (i = 0; i < n; i++) out[i] = t[n - 1 - i];
    out[n] = 0;
}

/* ---- 0.9.7: the Statistics screen: Beta's general, blocks, items and creatures pages, and past Beta a Records page, for
 * this world or for every world. Ten rows a page, on the PC and the DSi's bottom screen alike */
enum { STAB_GENERAL, STAB_BLOCKS, STAB_ITEMS, STAB_MOBS, STAB_RECORDS, STAB_N };
static const char *const STAB_NAME[STAB_N] = { "General", "Blocks", "Items", "Creatures", "Records" };
#define STAT_ROWS 10

static void stat_time(char *o, size_t n, uint32_t ticks)   /* 20 ticks a second */
{
    uint32_t sec = ticks / 20, m = sec / 60, h = m / 60, d = h / 24;
    if (d) snprintf(o, n, "%lu d %lu h", (unsigned long)d, (unsigned long)(h % 24));
    else if (h) snprintf(o, n, "%lu h %lu min", (unsigned long)h, (unsigned long)(m % 60));
    else if (m) snprintf(o, n, "%lu min %lu s", (unsigned long)m, (unsigned long)(sec % 60));
    else snprintf(o, n, "%lu s", (unsigned long)sec);
}
static void stat_dist(char *o, size_t n, uint32_t cm)
{
    if (cm >= 100000) snprintf(o, n, "%lu.%02lu km", (unsigned long)(cm / 100000), (unsigned long)(cm / 1000 % 100));
    else if (cm >= 100) snprintf(o, n, "%lu.%lu m", (unsigned long)(cm / 100), (unsigned long)(cm / 10 % 10));
    else snprintf(o, n, "%lu cm", (unsigned long)cm);
}
static const char *stat_block_name(int id)
{
    const ItemInfo *t = item_info((item_t)id);
    return t ? t->name : BLOCKS[id].name;
}

/* row k of a tab: its name and up to three numbers as text; returns how many rows the tab has (k < 0 only counts) */
static int stat_row(const Stats *st, int tab, int k, char *name, char val[3][20])
{
    int i, n = 0;
    if (tab == STAB_GENERAL) {
        static const int ORDER[] = { SG_TICKS, SG_OPENED, SG_CREATED, SG_WALK, SG_SWIM, SG_DIVE, SG_FALL, SG_CLIMB, SG_FLY,
                                     SG_CART, SG_BOAT, SG_PIG, SG_JUMPS, SG_DROPPED, SG_MINED, SG_CRAFTED, SG_DEALT, SG_TAKEN,
                                     SG_DEATHS, SG_KILLS, SG_FISH };
        int g;
        n = (int)(sizeof(ORDER) / sizeof(ORDER[0]));
        if (k < 0 || k >= n) return n;
        g = ORDER[k];
        snprintf(name, 24, "%s", stats_name(g));
        if (g == SG_TICKS) stat_time(val[0], 20, st->gen[g]);
        else if (stats_is_dist(g)) stat_dist(val[0], 20, st->gen[g]);
        else snprintf(val[0], 20, "%lu", (unsigned long)st->gen[g]);
        return n;
    }
    if (tab == STAB_RECORDS) {
        n = st == &A.stats ? 5 : 4;
        if (k < 0 || k >= n) return n;
        if (k == 0) {
            snprintf(name, 24, "Deepest dig");
            if (st->has_deepest) snprintf(val[0], 20, "y %ld", (long)st->deepest);
            else snprintf(val[0], 20, "-");
        } else if (k == 1) { snprintf(name, 24, "Longest life"); stat_time(val[0], 20, st->best_life); }
        else if (k == 2) { snprintf(name, 24, "Nights survived"); snprintf(val[0], 20, "%lu", (unsigned long)st->nights); }
        else if (k == 3) { snprintf(name, 24, "Most mined in a day"); snprintf(val[0], 20, "%lu", (unsigned long)st->best_day); }
        else { snprintf(name, 24, "This life so far"); stat_time(val[0], 20, st->life); }
        return n;
    }
    if (tab == STAB_BLOCKS) {
        for (i = 1; i < B_COUNT && i < STAT_BLOCKS; i++) {
            if (!st->mined[i]) continue;
            if (n++ != k) continue;
            snprintf(name, 24, "%.20s", stat_block_name(i));
            snprintf(val[0], 20, "%lu", (unsigned long)st->mined[i]);
        }
        return n;
    }
    if (tab == STAB_MOBS) {
        for (i = 0; i < MOB_KINDS && i < STAT_MOBS; i++) {
            if (!st->kills[i]) continue;
            if (n++ != k) continue;
            snprintf(name, 24, "%.20s", mob_name(i));
            snprintf(val[0], 20, "%lu", (unsigned long)st->kills[i]);
        }
        return n;
    }
    for (i = 1; i < STAT_ITEMS; i++) {                      /* items: made, used, broken */
        if (!st->crafted[i] && !st->used[i] && !st->broken[i]) continue;
        if (n++ != k) continue;
        snprintf(name, 24, "%.17s", item_name(STAT_ITEM(i)));
        snprintf(val[0], 20, "%lu", (unsigned long)st->crafted[i]);
        snprintf(val[1], 20, "%lu", (unsigned long)st->used[i]);
        snprintf(val[2], 20, "%lu", (unsigned long)st->broken[i]);
    }
    return n;
}

static void stats_screen(Canvas *bot, int back)
{
    const Stats *st = A.stat_all ? &A.stats_all : &A.stats;
    char buf[48], name[24], val[3][20];
    int x0 = (bot->w - 252) / 2, i, tx, n, pages;
    static const int TW[STAB_N] = { 48, 42, 36, 60, 48 };
    if (A.in->pressed & (K_NEXT | K_PREV)) {           /* shoulder buttons (DSi X, Y): the next tab */
        A.stat_tab = (A.stat_tab + ((A.in->pressed & K_NEXT) ? 1 : STAB_N - 1)) % STAB_N;
        A.stat_page = 0;
    }
    label(bot, 4, A.stat_all ? "Statistics: all worlds" : "Statistics: this world", COL(31, 31, 31));
    for (i = 0, tx = x0; i < STAB_N; tx += TW[i] + 3, i++) {
        if (button(bot, tx, 16, TW[i], 16, STAB_NAME[i])) { A.stat_tab = i; A.stat_page = 0; }
        if (A.stat_tab == i) outline(bot, tx, 16, TW[i], 16, YELLOW);
    }
    if (A.stat_tab < 0 || A.stat_tab >= STAB_N) A.stat_tab = 0;
    n = stat_row(st, A.stat_tab, -1, name, val);
    pages = n ? (n + STAT_ROWS - 1) / STAT_ROWS : 1;
    if (A.stat_page >= pages) A.stat_page = pages - 1;
    if (A.stat_page < 0) A.stat_page = 0;
    fill(bot, x0, 35, 252, STAT_ROWS * 12 + 12, COL(4, 4, 5));
    if (A.stat_tab == STAB_ITEMS) {
        text(bot, x0 + 132, 37, "Made", GREY, 1);
        text(bot, x0 + 172, 37, "Used", GREY, 1);
        text(bot, x0 + 208, 37, "Broke", GREY, 1);
    }
    for (i = 0; i < STAT_ROWS; i++) {
        int k = A.stat_page * STAT_ROWS + i, y = (A.stat_tab == STAB_ITEMS ? 48 : 42) + i * 12;
        if (k >= n) break;
        name[0] = 0; val[0][0] = val[1][0] = val[2][0] = 0;
        stat_row(st, A.stat_tab, k, name, val);
        if (i & 1) fill(bot, x0, y - 2, 252, 12, COL(5, 5, 6));
        text(bot, x0 + 3, y, name, COL(28, 28, 28), 1);
        if (A.stat_tab == STAB_ITEMS) {
            text(bot, x0 + 156 - text_w(val[0], 1), y, val[0], COL(31, 31, 20), 1);
            text(bot, x0 + 196 - text_w(val[1], 1), y, val[1], COL(31, 31, 20), 1);
            text(bot, x0 + 238 - text_w(val[2], 1), y, val[2], COL(31, 31, 20), 1);
        } else text(bot, x0 + 249 - text_w(val[0], 1), y, val[0], COL(31, 31, 20), 1);
    }
    if (!n) centred(bot, 80, A.stat_tab == STAB_ITEMS ? "Nothing made or used yet"
                    : A.stat_tab == STAB_MOBS ? "No creatures killed yet" : "Nothing mined yet", COL(20, 22, 24), 1);
    {                                                   /* a swipe over the list turns the page, as other lists do */
        int sw = swipe(x0, 35, 252, STAT_ROWS * 12 + 12, 1);
        if (sw > 0 && A.stat_page + 1 < pages) A.stat_page++;
        if (sw < 0 && A.stat_page > 0) A.stat_page--;
    }
    if (button(bot, x0, 168, 24, 20, "<") && A.stat_page > 0) A.stat_page--;
    snprintf(buf, sizeof(buf), "%d/%d", A.stat_page + 1, pages);
    label_at(bot, x0 + 44 - text_w(buf, 1) / 2, 173, buf, COL(24, 24, 24));
    if (button(bot, x0 + 64, 168, 24, 20, ">") && A.stat_page + 1 < pages) A.stat_page++;
    if (button(bot, x0 + 94, 168, 84, 20, A.stat_all ? "This world" : "All worlds")) { A.stat_all = !A.stat_all; A.stat_page = 0; }
    if (button(bot, x0 + 184, 168, 68, 20, "Back") || back) set_state(ST_PAUSE);
}

/* 0.9: My Worlds again, on the page it showed */
static void worlds_again(int state)
{
    char full[SAVE_PATH_MAX];
    int pg = A.page;
    saves_dir(full, sizeof(full));
    list_dir(full, 1);
    if (pg * 4 < A.n_ent) A.page = pg;
    set_state(state);
}

/* 0.9: the world screen for one folder in saves/ */
static void pick_world(const char *folder)
{
    char full[SAVE_PATH_MAX];
    saves_dir(full, sizeof(full));
    if (folder != A.wfolder) snprintf(A.wfolder, sizeof(A.wfolder), "%s", folder);
    if (app_world_info(full, folder, &A.winfo)) set_state(ST_WORLD);
    else worlds_again(ST_WORLDS);
}

/* ---------------------------------------------------------------- 1.2: the scene behind the menus (the place itself is
 * in pano.c)
 * PC: the World the menus leave idle holds the place, loaded a little each frame, and app_scene shows it with the
 * camera turning. Whatever needs the World calls pano_drop first. Until there is a scene, the plain backdrop shows and
 * the menus work as ever. DSi: a picture of the place is part of its program, so it is there from the start; the
 * platform puts it in video memory and moves it as app_still_view says */
enum { PANO_NONE, PANO_LOAD, PANO_READY };

static void pano_drop(void)
{
    if (A.p.is_ds) return;
    A.pano = PANO_NONE;
    A.pano_fade = 0;
}

static void pano_frame(int ms)
{
    if (A.p.is_ds) A.pano = PANO_READY;
    if (A.pano == PANO_READY) {
        if (ms > 100) ms = 100;
        if (A.pano_fade < 1000) A.pano_fade += ms;
        if (A.moving) A.pano_ms = (int)(((unsigned)A.pano_ms + (unsigned)ms) % 3840000u);   /* the camera, the still and the clouds all come round */
        return;
    }
    if (A.pano == PANO_NONE) {
        A.w.checkpoint = NULL;
        init_world_mem();
        world_reset(&A.w, PANO_SEED, NULL);
        A.w.gen = PANO_GEN;
        if (PANO_GEN >= GEN_TALL) world_set_height(&A.w, TALL_Y0, HEIGHT_OF(PANO_GEN));   /* 1.6.4 */
        world_set_center(&A.w, floor_shift(PANO_X, 4), floor_shift(PANO_Z, 4));
        A.pano = PANO_LOAD;
    }
    {
        uint32_t t0 = A.p.usec ? A.p.usec() : 0;
        int i, left = 1;
        for (i = 0; left && (A.p.usec ? A.p.usec() - t0 < 6000 : i < 4); i++) {
            left = world_missing(&A.w) ? (world_stream(&A.w, 1), 1) : world_mesh_step(&A.w, 8);
        }
        if (!left) { A.pano = PANO_READY; A.pano_fade = 0; }
    }
}

/* what lies behind this frame's menu: 1 a scene (leave the canvas see-through), 0 nothing (fill it) */
static int menu_scene(void)
{
    if (A.p.is_ds) return 1;                               /* a layer of its own under the canvas */
    if (A.playing) return A.state != ST_LOADING;
    return A.pano == PANO_READY && A.state != ST_REPLAYING;
}

void app_still_view(StillView *v)
{
    memset(v, 0, sizeof(*v));
    if (!A.p.is_ds || (A.playing && A.state != ST_LOADING)) return;
    still_view((uint32_t)A.pano_ms, v);
    v->on = 1;
}

int app_backdrop(void) { return A.pano == PANO_READY ? 2 : A.pano != PANO_NONE; }
const char *app_username(void) { return A.user[0] ? A.user : "Player"; }

/* 1.9.4: the shortest a PC frame may be, from Most frames. 2.0: with the window in the background 15 frames a second, and 5
 * minimised, unless a world is loading or something runs by itself (a replay, the speed test) */
static int frame_least(void)
{
    if (A.away && A.state != ST_LOADING && A.state != ST_REPLAYING && A.state != ST_SPEEDTEST && (A.playing || A.pano != PANO_LOAD)) return A.away > 1 ? 200 : 66;
    return FPS_MS[A.most_fps & 3];
}

/* the scene behind a PC menu: the place turning by, or, in a world, the world as it stood */
static int pano_app_scene(Scene *s)
{
    if (A.p.is_ds) {
        static uint32_t rev;                            /* 1.9.7: another look: the world behind the menu is drawn once more in it */
        s->hold = A.playing && A.state != ST_LOADING;
        if (rev != pack_rev()) { rev = pack_rev(); if (s->hold) { s->hold = 0; return 0; } }
        return 1;
    }
    if (A.playing || !menu_scene()) return !A.playing || A.state == ST_LOADING;
    pano_scene(s, (uint16_t)(PANO_STILL_YAW + (uint32_t)((uint64_t)(A.pano_ms % PANO_TURN) * 65536u / PANO_TURN)));
    s->draw3d = 1;
    s->w = &A.w;
    s->pitch = -500;
    s->clouds = A.clouds;
    s->mipmaps = !A.p.is_ds && A.mipmaps;               /* 1.3.2 */
    s->plant_reach = A.p.is_ds ? 0 : A.plants_near ? 10 : 0;   /* 1.9.2; 1.9: the DSi's thin out in the fog */
    s->steady = A.p.is_ds && A.steady;                  /* 1.9.3 */
    s->frame_ms = frame_least();                        /* 1.9.4 */
    s->calm = A.p.is_ds && A.calm;                      /* 1.9.5 */
    s->bright = A.bright;
    s->cloud_add = (uint32_t)A.pano_ms / 50;
    s->ms = (uint32_t)A.pano_ms;                        /* 1.9.8: the water moves there too */
    s->tick_part = (A.pano_ms % 50) * FX_ONE / 50;
    s->veil = 256 - (A.pano_fade > 1000 ? 1000 : A.pano_fade) * (256 - MENU_VEIL) / 1000;
    world_cull(&A.w, PANO_X, PANO_Y, PANO_Z);
    return 1;
}

/* ---- the menus around worlds, in the settings screen's style: a line of title, dark rows with their control on the
 * right, green for what is chosen, Back at the bottom left. Laid out from 256 wide (the DSi, a 4:3 window) up to
 * 332 on a wide PC canvas, centred beyond that */
static int page_w(const Canvas *c) { return c->w < 300 ? 252 : c->w < 344 ? c->w - 12 : 332; }
static const char *user_name(void) { return A.user[0] ? A.user : "Player"; }

static void row_bg(Canvas *c, int x, int y, int w, int h) { fill(c, x, y, w, h, COL(4, 4, 5)); }

/* the player's face, s pixels to a texel (8 x 8) */
static void draw_face(Canvas *c, int x, int y, int s)
{
    static const uint8_t none[4] = { 0, 0, 0, 0 };
    doll(c, x - 4 * s, y, s, none, 0, 8);
}

/* a field that takes typing: lit = it has the keys now, so it shows a cursor */
static int field(Canvas *c, int x, int y, int w, int h, const char *t, int lit)
{
    char b[40];
    int on, hit = hit_area(x, y, w, h, &on);
    fill(c, x, y, w, h, on || lit ? COL(31, 31, 31) : COL(1, 1, 1));
    fill(c, x + 1, y + 1, w - 2, h - 2, COL(7, 7, 9));
    fill(c, x + 1, y + 1, w - 2, 1, COL(3, 3, 4));
    snprintf(b, sizeof(b), lit ? "%s_" : "%s", t);
    text(c, x + 5, y + (h - 10) / 2, b, lit || on ? COL(31, 31, 31) : COL(27, 27, 28), 1);
    if (hit) sound_click();
    return hit;
}

/* one button per value from x to x2, sharing the width by how long their names are; the current one lit */
static int choose(Canvas *c, int x, int x2, int y, int h, const char *const *names, int n, int cur)
{
    int i, sum = 0, room = x2 - x - (n - 1) * 2;
    for (i = 0; i < n; i++) sum += text_w(names[i], 1) + 6;
    for (i = 0; i < n; i++) {
        int w = i == n - 1 ? x2 - x : (text_w(names[i], 1) + 6) * room / sum;
        if (button_lit(c, x, y, w, h, names[i], i == cur)) cur = i;
        x += w + 2;
    }
    return cur;
}

static void button_red(Canvas *c, int x, int y, int w, int h, const char *label, int on)
{
    fill(c, x, y, w, h, on ? COL(31, 31, 31) : COL(1, 1, 1));
    fill(c, x + 1, y + 1, w - 2, h - 2, COL(11, 3, 3));
    fill(c, x + 1, y + 1, w - 2, h - 4, on ? COL(25, 8, 7) : COL(20, 6, 5));
    text(c, x + (w - text_w(label, 1)) / 2, y + (h - 12) / 2, label, on ? COL(31, 31, 22) : COL(30, 30, 30), 1);
}

/* a key typed into a name: n most letters */
static void buf_key(char *b, int most, int k)
{
    int n = (int)strlen(b);
    if (k == 8 && n > 0) b[n - 1] = 0;
    else if (k >= 32 && k < 127 && k != '/' && k != '\\' && n < most) { b[n] = (char)k; b[n + 1] = 0; }
}
static void seed_key(int k)
{
    if (k == 8 || (k >= '0' && k <= '9')) buf_key(A.new_seed_txt, 9, k);
    A.new_seed = (uint32_t)strtoul(A.new_seed_txt, NULL, 10);
}
static void seed_random(void)
{
    A.new_seed = (uint32_t)(A.p.entropy() % 1000000000u);
    snprintf(A.new_seed_txt, sizeof(A.new_seed_txt), "%lu", (unsigned long)A.new_seed);
}

/* ---- the land a seed makes, from above: SMAP_N cells each way, SMAP_STEP blocks a cell, around where you'd start.
 * Worked out a few rows a frame, so the menu never waits */
#define SMAP_N 66
#define SMAP_STEP 8
typedef struct { uint32_t seed; int gen, row, sx; uint8_t h[SMAP_N]; uint16_t c[SMAP_N * SMAP_N]; } SeedMap;
static SeedMap *smap;                                   /* about 9 KB, only once the Create screen has been open */

static uint16_t biome_col(int b)
{
    switch (b) {
    case BIOME_DESERT: case BIOME_BEACH: return COL(27, 25, 18);
    case BIOME_SNOWY: case BIOME_TUNDRA: case BIOME_ICE_DESERT: return COL(28, 29, 30);
    case BIOME_TAIGA: return COL(14, 20, 16);
    case BIOME_FOREST: case BIOME_SEASONAL_FOREST: return COL(7, 15, 5);
    case LAND_GREEN_TAIGA: return COL(8, 15, 9);        /* 1.9.8: terrain 12's own */
    case LAND_SEASONAL: return COL(18, 15, 5);
    case BIOME_RAINFOREST: return COL(5, 17, 4);
    case BIOME_SWAMP: return COL(10, 13, 7);
    case BIOME_SAVANNA: return COL(20, 20, 9);
    case BIOME_SHRUBLAND: return COL(15, 18, 9);
    case BIOME_MOUNTAINS: return COL(16, 17, 15);
    /* 1.7.7: terrain 10's lands, each in the colour of its ground or its trees */
    case LAND_MEADOW: return COL(14, 23, 10);
    case LAND_SUNFLOWER_PLAINS: return COL(18, 22, 7);
    case LAND_FLOWER_FOREST: return COL(13, 18, 9);
    case LAND_BIRCH_FOREST: return COL(11, 19, 8);
    case LAND_TALL_BIRCH: return COL(10, 18, 9);
    case LAND_DARK_FOREST: return COL(5, 11, 3);
    case LAND_JUNGLE: return COL(4, 19, 3);
    case LAND_SPARSE_JUNGLE: return COL(9, 20, 6);
    case LAND_BAMBOO_JUNGLE: return COL(12, 22, 4);
    case LAND_SAVANNA_PLATEAU: case LAND_WINDSWEPT_SAVANNA: return COL(19, 18, 8);
    case LAND_BADLANDS: case LAND_ERODED_BADLANDS: return COL(24, 13, 6);
    case LAND_WOODED_BADLANDS: return COL(20, 14, 7);
    case LAND_SNOWY_TAIGA: return COL(20, 24, 23);
    case LAND_OLD_PINE: case LAND_OLD_SPRUCE: case LAND_GIANT_TAIGA: return COL(11, 15, 9);
    case LAND_ICE_SPIKES: case LAND_GLACIER: return COL(22, 27, 30);
    case LAND_GROVE: return COL(24, 27, 26);
    case LAND_SNOWY_SLOPES: case LAND_JAGGED_PEAKS: return COL(29, 30, 31);
    case LAND_FROZEN_PEAKS: return COL(23, 26, 30);
    case LAND_STONY_PEAKS: case LAND_STONY_SHORE: return COL(18, 18, 17);
    case LAND_WINDSWEPT_HILLS: case LAND_WINDSWEPT_FOREST: return COL(12, 17, 11);
    case LAND_GRAVELLY_HILLS: return COL(17, 16, 15);
    case LAND_SNOWY_BEACH: return COL(27, 27, 25);
    case LAND_MUSHROOM_FIELDS: return COL(18, 13, 19);
    default: return COL(12, 21, 8);
    }
}

static void smap_step(int rows)
{
    int gen = new_gen(), i, k;
    if (!smap) {
        if (!(smap = (SeedMap *)malloc(sizeof(*smap)))) return;
        smap->gen = -1;
    }
    if (smap->gen != gen || smap->seed != A.new_seed) {
        smap->gen = gen; smap->seed = A.new_seed; smap->row = 0; smap->sx = start_x(A.new_seed, gen);
    }
    for (k = 0; k < rows && smap->row < SMAP_N; k++, smap->row++)
        for (i = 0; i < SMAP_N; i++) {
            int32_t x = smap->sx + (i - SMAP_N / 2) * SMAP_STEP, z = 8 + (smap->row - SMAP_N / 2) * SMAP_STEP;
            int h = gen_surface(A.new_seed, gen, x, z), up = smap->row ? smap->h[i] : h;
            uint16_t c;
            if (h <= SEA_OF(gen)) {
                int ice = 0;
                if (gen >= 12) gen_top(A.new_seed, gen, x, z, &ice);   /* 1.9.8: frozen seas, and what lies on them */
                c = ice ? ice > 1 ? COL(29, 30, 31) : COL(18, 23, 30)
                    : tone(COL(6, 11, 25), h < SEA_OF(gen) - 8 ? -3 : h < SEA_OF(gen) - 3 ? 0 : 3);
            }
            else {
                c = biome_col(gen_biome_at(A.new_seed, gen, x, z));
                if (h > SEA_OF(gen) + 33) c = tone(c, 3);
                c = tone(c, h > up + 1 ? 2 : h < up - 1 ? -3 : 0);     /* lit from the north, as the map is */
            }
            smap->h[i] = (uint8_t)h;
            smap->c[smap->row * SMAP_N + i] = c;
        }
}

static void smap_draw(Canvas *c, int x, int y, int s)
{
    int i, j, k, m = SMAP_N / 2 * s;
    if (!smap) return;
    fill(c, x - 1, y - 1, SMAP_N * s + 2, SMAP_N * s + 2, COL(20, 20, 22));
    for (j = 0; j < SMAP_N; j++) {
        uint16_t *o = c->px + (y + j * s) * c->w + x, *q = o;
        const uint16_t *in = smap->c + j * SMAP_N;
        for (i = 0; i < SMAP_N; i++) for (k = 0; k < s; k++) *q++ = j < smap->row ? in[i] : COL(4, 4, 5);
        for (k = 1; k < s; k++) memcpy(o + k * c->w, o, (size_t)(SMAP_N * s) * 2);
    }
    fill(c, x + m - 2 * s, y + m - 2 * s, 5 * s, 5 * s, COL(1, 1, 1));   /* where you start */
    fill(c, x + m - s, y + m - s, 3 * s, 3 * s, COL(31, 31, 31));
    fill(c, x + m, y + m, s, s, COL(28, 6, 4));
}

static void open_worlds(void)
{
    char full[SAVE_PATH_MAX];
    saves_dir(full, sizeof(full));
    list_dir(full, 1);
    set_state(ST_WORLDS);
    if (A.n_ent) A.focus = 2;                           /* the world played last, so Play, Play goes on with it */
}

static void new_world_begin(void)
{
    char root[SAVE_PATH_MAX], dir[SAVE_PATH_MAX];
    int n;
    saves_dir(root, sizeof(root));
    n = free_folder(dir, sizeof(dir), root);
    snprintf(A.new_name, sizeof(A.new_name), "World %d", n);
    seed_random();
    A.new_creative = A.new_terrain = A.new_limited = 0;
    A.new_diff = DIFF_NORMAL;
    memcpy(A.new_rules, RULE_START, RULE_N);            /* 1.8.3 */
    A.new_field = A.p.is_ds ? 0 : 1;
    set_state(ST_NEW);
}

/* ---- title */
static int title_screen(Canvas *top, Canvas *bot)
{
    int ds = A.p.is_ds, y = ds ? 38 : 54, bh = ds ? 26 : 24, step = bh + 4, x, w, on, hit;
    (void)top;
    if (button(bot, BX, y, BW, bh, "Play")) { open_worlds(); return 1; }
    if (button(bot, BX, y + step, BW, bh, "Settings")) { A.settings_back = ST_TITLE; set_state(ST_SETTINGS); return 1; }
    if (button(bot, BX, y + 2 * step, BW, bh, "Check replay")) {
        char full[SAVE_PATH_MAX];
        int j, k = 0;
        saves_dir(full, sizeof(full));
        list_dir(full, 1);
        for (j = 0; j < A.n_ent; j++) {
            char rp[SAVE_PATH_MAX + 80];
            FILE *f;
            snprintf(rp, sizeof(rp), "%s/%s/replay.orp", full, A.ent[j].name);
            if ((f = fopen(rp, "rb")) != NULL) { fclose(f); A.ent[k++] = A.ent[j]; }
        }
        A.n_ent = k;
        set_state(ST_REPLAYS);
        return 1;
    }
    if (!ds && button(bot, BX, y + 3 * step, BW, bh, "Quit")) return 0;
    /* the profile: your face and username, bottom left */
    w = 26 + text_w(user_name(), 1) + 6; x = 4;
    hit = hit_area(x, 166, w, 22, &on);
    button_face(bot, x, 166, w, 22, "", on, 0);
    draw_face(bot, x + 3, 168, 2);
    text(bot, x + 24, 171, user_name(), on ? COL(31, 31, 22) : COL(30, 30, 30), 1);
    if (hit) {
        sound_click();
        snprintf(A.tbuf, sizeof(A.tbuf), "%s", A.user);
        set_state(ST_PROFILE);
        return 1;
    }
    if (!ds) label_at(bot, bot->w - 8 - text_w("Ostie Works v" VERSION, 1), 174, "Ostie Works v" VERSION, COL(24, 24, 24));
    return 1;
}

/* ---- profile: the username. PC: typed here. DSi: the touch keyboard, with you and the name up top */
static void figure(Canvas *c, int x, int y, int s)      /* the player without this world's armour, name over the head */
{
    Slot keep[4];
    int w = text_w(A.tbuf[0] ? A.tbuf : "Player", 1) + 8, cx = x + 8 * s;
    memcpy(keep, A.sim.armor, sizeof(keep));
    memset(A.sim.armor, 0, sizeof(keep));
    fill(c, cx - w / 2, y - 18, w, 13, COL(3, 3, 4));
    text(c, cx - w / 2 + 4, y - 16, A.tbuf[0] ? A.tbuf : "Player", COL(31, 31, 31), 1);
    draw_player(c, x, y, s);
    memcpy(A.sim.armor, keep, sizeof(keep));
}

static void profile_screen(const Input *in, Canvas *top, Canvas *bot)
{
    int k, save = 0, cancel = 0, w = page_w(bot), x = (bot->w - w) / 2;
    A.focus = A.p.is_ds ? -1 : A.focus;
    if (in->ch >= 32 && in->ch < 127) { buf_key(A.tbuf, PLAYER_NAME_MAX - 1, (unsigned char)in->ch); if (!A.p.is_ds) A.focus = 0; }
    if ((in->pressed & K_BACK) && !(in->pressed & K_PAUSE)) buf_key(A.tbuf, 15, 8);
    if (in->pressed & K_PAUSE) { if (A.p.is_ds) save = 1; else cancel = 1; }
    if (A.p.is_ds) {
        label(top, 8, "Your profile", COL(31, 31, 31));
        figure(top, 104, 46, 3);
        label(top, 150, "Your name in every world you play", COL(20, 22, 24));
        label(top, 168, "START: save   B: rub out", COL(20, 22, 24));
        fill(bot, 8, 8, 128, 20, COL(31, 31, 31));
        fill(bot, 9, 9, 126, 18, COL(7, 7, 9));
        { char b[32]; snprintf(b, sizeof(b), "%s_", A.tbuf); text(bot, 14, 13, b, COL(31, 31, 31), 1); }
        if (button_lit(bot, 194, 6, 56, 24, "Save", 1)) save = 1;
        k = key_grid(bot, 38, "Cancel");
        if (k == 10) cancel = 1;
        else buf_key(A.tbuf, PLAYER_NAME_MAX - 1, k);
        label(bot, 174, "Up to 15 letters", COL(16, 18, 20));
        A.focus = -1;
    } else {
        int fx = x + 106, fw = w - 106;
        label(bot, 7, "Your profile", COL(31, 31, 31));
        row_bg(bot, x, 24, 100, 134);
        figure(bot, x + 26, 50, 3);
        row_bg(bot, fx, 24, fw, 134);
        text(bot, fx + 8, 34, "Username", COL(31, 31, 31), 1);
        field(bot, fx + 8, 48, fw - 16, 20, A.tbuf, 1);
        text(bot, fx + 8, 76, "Up to 15 letters", COL(20, 22, 24), 1);
        text(bot, fx + 8, 100, "Your name in every", COL(20, 22, 24), 1);
        text(bot, fx + 8, 112, "world you play.", COL(20, 22, 24), 1);
        if (button(bot, x, 166, 72, 22, "Cancel")) cancel = 1;
        if (button_lit(bot, fx, 166, fw, 22, "Save", 1) || (in->pressed & K_OK)) save = 1;
    }
    if (cancel) set_state(ST_TITLE);
    else if (save) { snprintf(A.user, sizeof(A.user), "%.15s", A.tbuf); store_settings(); set_state(ST_TITLE); }
}

/* ---- typing a name or a seed on its own screen: the DSi always, the PC to rename a world */
enum { TYPE_RENAME, TYPE_NAME, TYPE_SEED };
static void type_open(int what, const char *t)
{
    snprintf(A.tbuf, sizeof(A.tbuf), "%s", t);
    A.type_what = what;
    set_state(ST_TYPE);
    A.focus = 1;                                        /* PC: Enter saves, also after the mouse went past Cancel */
}
static void type_put(int k)
{
    if (A.type_what == TYPE_SEED) { if (k == 8 || (k >= '0' && k <= '9')) buf_key(A.tbuf, 9, k); }
    else buf_key(A.tbuf, 23, k);
}
static void type_screen(const Input *in, Canvas *top, Canvas *bot)
{
    static const char *const HEAD[3] = { "Rename world", "World name", "World seed" };
    int k = -1, save = 0, cancel = 0, back = A.type_what == TYPE_RENAME ? ST_WORLD : ST_NEW, ds = A.p.is_ds;
    char b[32], full[SAVE_PATH_MAX];
    int fw = 180, fx = (top->w - fw) / 2, fy = ds ? 86 : 62;
    A.focus = ds ? -1 : A.focus;
    if (in->ch >= 32 && in->ch < 127) { type_put((unsigned char)in->ch); if (!ds) A.focus = 1; }
    if ((in->pressed & K_BACK) && !(in->pressed & K_PAUSE)) type_put(8);
    if (in->pressed & K_OK) save = 1;
    if (in->pressed & K_PAUSE) { if (ds) save = 1; else cancel = 1; }
    label(top, fy - 18, HEAD[A.type_what], COL(31, 31, 31));
    fill(top, fx, fy, fw, 20, COL(31, 31, 31));
    fill(top, fx + 1, fy + 1, fw - 2, 18, COL(7, 7, 9));
    snprintf(b, sizeof(b), "%s_", A.tbuf);
    text(top, fx + 6, fy + 5, b, COL(31, 31, 31), 1);
    if (ds) {
        label(top, fy + 30, A.type_what == TYPE_SEED ? "Up to 9 numbers" : "Up to 23 letters", COL(20, 22, 24));
        label(top, 168, "A or START: save   B: rub out", COL(20, 22, 24));
        if (button_lit(bot, 194, 6, 56, 24, "Save", 1)) save = 1;
        label_at(bot, 12, 13, HEAD[A.type_what], COL(31, 31, 31));
        if (A.type_what == TYPE_SEED) {                     /* numbers only: a pad of big keys */
            static const char *const PAD[12] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "Del", "0", "Cancel" };
            int i;
            for (i = 0; i < 12; i++)
                if (button(bot, 29 + i % 3 * 67, 38 + i / 3 * 36, 64, 33, PAD[i])) k = i == 9 ? 8 : i == 11 ? 10 : PAD[i][0];
        } else k = key_grid(bot, 38, "Cancel");
        if (k == 10) cancel = 1; else type_put(k);
        A.focus = -1;
    } else {
        label(top, fy + 26, "Enter: save   Esc: cancel", COL(20, 22, 24));
        if (button(bot, fx, 108, 72, 22, "Cancel")) cancel = 1;
        if (button_lit(bot, fx + 76, 108, fw - 76, 22, "Save", 1)) save = 1;
    }
    if (cancel) { set_state(back); return; }
    if (!save) return;
    if (A.type_what == TYPE_NAME) { if (name_ok(A.tbuf)) snprintf(A.new_name, sizeof(A.new_name), "%s", A.tbuf); set_state(back); }
    else if (A.type_what == TYPE_SEED) {
        snprintf(A.new_seed_txt, sizeof(A.new_seed_txt), "%.9s", A.tbuf[0] ? A.tbuf : "0");
        A.new_seed = (uint32_t)strtoul(A.new_seed_txt, NULL, 10);
        set_state(back);
    } else {
        saves_dir(full, sizeof(full));
        if (app_world_rename(full, A.wfolder, A.tbuf)) pick_world(A.wfolder);
        else message(ST_WORLD, "Could not rename that world.", A.tbuf[0] ? "Is the card locked?" : "Type a name first.", "");
    }
}

/* ---- create a world */
static void new_screen(const Input *in, Canvas *top, Canvas *bot, int back)
{
    static const char *const MODES2[2] = { "Survival", "Creative" };
    static const char *const SIZES[2] = { "Unlimited", "Limited" };   /* 1.2.3 */
    const char *terr[3];
    const char *diff[4];
    int ds = A.p.is_ds, w = page_w(bot), x = (bot->w - w) / 2, r = x + w, cx = x + 70, i, v, h = 21, p = 23, y = 24;   /* 1.2.3: six rows (the DSi's were 24 at 27) */
    int full = r - 3, mapx = r - SMAP_N - 1, side = ds ? full : mapx - 5;
    for (i = 0; i < 4; i++) diff[i] = difficulty_name(i);
    smap_step(ds ? 1 : 8);
    if (in->ch && A.new_field == 1) buf_key(A.new_name, 23, (unsigned char)in->ch);
    if (in->ch && A.new_field == 2) seed_key((unsigned char)in->ch);
    if (A.new_field && (in->pressed & K_BACK) && !(in->pressed & K_PAUSE)) {
        if (A.new_field == 1) buf_key(A.new_name, 23, 8); else seed_key(8);
        back = 0;
    }
    label_at(bot, x + 4, 7, "Create a world", COL(31, 31, 31));
    if (button(bot, r - 92, 3, 92, 18, "World settings")) { A.rules_back = ST_NEW; set_state(ST_RULES); return; }   /* 1.8.3: up top, out of the
                                                        * way of the d-pad's road down to Create */
    row_bg(bot, x, y, w, h);
    text(bot, x + 5, y + (h - 10) / 2, "Name", COL(30, 30, 30), 1);
    if (field(bot, cx, y + 1, full - cx, h - 2, A.new_name, A.new_field == 1)) { if (ds) { type_open(TYPE_NAME, A.new_name); return; } A.new_field = 1; }
    y += p;
    row_bg(bot, x, y, w, h);
    text(bot, x + 5, y + (h - 10) / 2, "Mode", COL(30, 30, 30), 1);
    A.new_creative = choose(bot, cx, full, y + 1, h - 2, MODES2, 2, A.new_creative);
    y += p;
    row_bg(bot, x, y, w, h);
    text(bot, x + 5, y + (h - 10) / 2, "Difficulty", COL(30, 30, 30), 1);
    A.new_diff = choose(bot, cx, full, y + 1, h - 2, diff, 4, A.new_diff);
    y += p;
    v = terrain_list(terr, NULL);                       /* three names need the room beside the map in the narrow window */
    if (v > 1) {                                        /* 1.9.8: no row while there is nothing to choose */
        row_bg(bot, x, y, ds ? w : side - x + 2, h);
        text(bot, x + 5, y + (h - 10) / 2, "Terrain", COL(30, 30, 30), 1);
        A.new_terrain = choose(bot, v > 2 && side - cx < 130 ? x + 50 : cx, side, y + 1, h - 2, terr, v, A.new_terrain);
        y += p;
    }
    row_bg(bot, x, y, ds ? w : side - x + 2, h);
    text(bot, x + 5, y + (h - 10) / 2, "Seed", COL(30, 30, 30), 1);
    if (field(bot, cx, y + 1, side - cx - 30, h - 2, A.new_seed_txt, A.new_field == 2)) { if (ds) { type_open(TYPE_SEED, A.new_seed_txt); return; } A.new_field = 2; }
    if (button(bot, side - 28, y + 1, 28, h - 2, "New")) seed_random();
    y += p;
    row_bg(bot, x, y, ds ? w : side - x + 2, h);          /* 1.2.3: Limited is 3,000 x 3,000; Unlimited goes on */
    text(bot, x + 5, y + (h - 10) / 2, "World", COL(30, 30, 30), 1);
    A.new_limited = choose(bot, side - cx < 130 ? x + 50 : cx, side, y + 1, h - 2, SIZES, 2, A.new_limited);
    y += p;
    if (!ds) smap_draw(bot, mapx, 94, 1);
    else {
        label(top, 8, A.new_name, COL(31, 31, 31));
        smap_draw(top, (256 - SMAP_N * 2) / 2, 26, 2);
        label(top, 166, "The land around your start", COL(20, 22, 24));
    }
    if (button(bot, x, 166, 72, 22, "Back") || (back && !in->ch)) { open_worlds(); return; }
    if (button_lit(bot, x + 76, 166, w - 76, 22, "Create world", 1)) {
        if (!name_ok(A.new_name)) snprintf(A.new_name, sizeof(A.new_name), "New world");
        create_world();
    }
}

/* ---- your worlds: newest first, four to a page, each with its mode and when it was last played */
static void played_text(char *o, size_t n, uint32_t t)
{
    static const char *const M[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    time_t v = (time_t)t, now = time(NULL);
    struct tm a, b;
    o[0] = 0;
    if (!t) return;
    a = *localtime(&v); b = *localtime(&now);
    if (a.tm_year == b.tm_year && a.tm_yday == b.tm_yday) snprintf(o, n, "played today");
    else snprintf(o, n, "played %s %d, %d", M[a.tm_mon], a.tm_mday, a.tm_year + 1900);
}

static void worlds_screen(Canvas *bot, int back)
{
    int w = page_w(bot), x = (bot->w - w) / 2, i, per = 4, pages = (A.n_ent + 3) / 4, on;
    char b[64], d[32];
    if (pages < 1) pages = 1;
    label(bot, 7, "Your worlds", COL(31, 31, 31));
    if (button_lit(bot, x, 22, w - 80, 22, "Create a world", 1)) { new_world_begin(); return; }
    if (button(bot, x + w - 76, 22, 76, 22, "Import")) {
        snprintf(A.path, sizeof(A.path), "%s", A.p.browse_start);
        list_dir(A.path, 0);
        set_state(ST_IMPORT);
        return;
    }
    if (!A.n_ent) {
        label(bot, 92, "No worlds yet", COL(26, 26, 26));
        label(bot, 108, "Create one to start playing.", COL(20, 22, 24));
        label(bot, 128, "New here? See Settings, Tutorial.", COL(20, 22, 24));   /* 1.9.9 */
    }
    for (i = 0; i < per && A.page * per + i < A.n_ent; i++) {
        Entry *e = &A.ent[A.page * per + i];
        int y = 48 + i * 29, hit = hit_area(x, y, w - 36, 27, &on);
        button_face(bot, x, y, w - 36, 27, "", on, 0);
        item_icon_at(bot, x + 5, y + 4, e->creative ? B_BRICK : I_IRON_PICK, 0);
        text(bot, x + 27, y + 2, e->title, on ? COL(31, 31, 22) : COL(31, 31, 31), 1);
        played_text(d, sizeof(d), e->played);
        snprintf(b, sizeof(b), "%s%s%s", e->old ? "Older version" : e->creative ? "Creative" : "Survival", d[0] ? ", " : "", d);   /* 1.9.8 */
        text(bot, x + 27, y + 13, b, on ? COL(28, 28, 28) : COL(24, 25, 26), 1);
        if (hit) { sound_click(); open_world(e->name); return; }
        if (button(bot, x + w - 34, y, 34, 27, "...")) { pick_world(e->name); return; }
    }
    if ((i = swipe(x, 48, w, 116, 0)) != 0 && A.page + i >= 0 && A.page + i < pages) A.page += i;
    if (button(bot, x, 166, 72, 22, "Back") || back) { set_state(ST_TITLE); return; }
    if (pages > 1) {
        snprintf(b, sizeof(b), "%d of %d", A.page + 1, pages);
        if (button(bot, x + w - 130, 166, 34, 22, "<") && A.page > 0) A.page--;
        label_at(bot, x + w - 65 - text_w(b, 1) / 2, 172, b, COL(26, 26, 26));
        if (button(bot, x + w - 34, 166, 34, 22, ">") && A.page + 1 < pages) A.page++;
    }
}

#include "pack_page.h"

/* ---- one world: its facts on the left, what to do with it on the right */
static void world_screen(Canvas *bot, int back)
{
    const WorldMeta *m = &A.winfo.m;
    int w = page_w(bot), x = (bot->w - w) / 2, lw = w - 92, bx = x + lw + 4, i;
    char seed[24], row[7][2][40];
    uint32_t b = A.winfo.bytes;
    const char *note = m->min_reader > SAVE_FORMAT || m->gen_version > GEN_VERSION ? "Made by a newer version: can't open"
        : m->format > SAVE_FORMAT || m->data_version > DATA_VERSION ? "Saved by a newer version: read-only"
        : m->data_version < DATA_OLDEST ? "From an older version: can't open" : NULL;   /* 1.9.8: kept as it is, not converted */
    label(bot, 7, m->name[0] ? m->name : A.wfolder, COL(31, 31, 31));
    u64_text(seed, m->seed);
    snprintf(row[0][0], 40, "Mode"); snprintf(row[0][1], 40, "%s", m->creative ? "Creative" : "Survival");
    snprintf(row[1][0], 40, "Terrain"); snprintf(row[1][1], 40, "%s", gen_island(m->seed) ? "Tutorial island" : terrain_name(m->gen_version));
    snprintf(row[2][0], 40, "Seed"); snprintf(row[2][1], 40, "%.16s", gen_island(m->seed) ? "None" : seed);
    snprintf(row[3][0], 40, "Size");
    if (b < 1024u * 1024u) snprintf(row[3][1], 40, "%u KB", (unsigned)((b + 1023) / 1024));
    else snprintf(row[3][1], 40, "%u.%u MB", (unsigned)(b >> 20), (unsigned)(((b & 0xFFFFFu) * 10u) >> 20));
    snprintf(row[4][0], 40, "Folder"); snprintf(row[4][1], 40, "%.16s", A.wfolder);
    snprintf(row[5][0], 40, "Replay"); snprintf(row[5][1], 40, "%s", A.winfo.replay ? "Recorded" : "None");
    snprintf(row[6][0], 40, "World"); snprintf(row[6][1], 40, "%s", m->limited ? "Limited" : "Unlimited");   /* 1.2.3 */
    for (i = 0; i < 7; i++) {                           /* 1.2.3: seven rows of 17 at 19 (were six of 19 at 21) */
        row_bg(bot, x, 24 + i * 19, lw, 17);
        text(bot, x + 5, 27 + i * 19, row[i][0], COL(20, 22, 24), 1);
        text(bot, x + lw - 5 - text_w(row[i][1], 1), 27 + i * 19, row[i][1], COL(30, 30, 30), 1);
    }
    if (note) label(bot, 156, note, COL(31, 28, 12));
    if (m->data_version >= DATA_OLDEST && button_lit(bot, bx, 24, 88, 40, "Play", 1)) { open_world(A.wfolder); return; }
    if (button(bot, bx, 68, 88, 28, "Rename")) { type_open(TYPE_RENAME, m->name); return; }
    if (button(bot, bx, 100, 88, 28, "Delete")) { set_state(ST_DELETE); return; }
    if (m->limited && !gen_island(m->seed) && !note && button(bot, bx, 132, 88, 22, "Unlimited")) { set_state(ST_UNLIMIT); return; }   /* 1.2.3 */
    if (button(bot, x, 166, 72, 22, "Back") || back) worlds_again(ST_WORLDS);
}

/* 1.2.3: a Limited world opened up to Unlimited, for good */
/* 1.8.3: World settings: the difficulty and the world's rules, all as the game always was until you change them.
 * Made with the New World screen, or changed in play from the pause menu (through the Sim, so a replay keeps it).
 * The DSi leaves out fire and weather: they stay as they are there */
static void rules_screen(Canvas *bot, int back)
{
    static const char *const ONOFF[2] = { "Off", "On" };
    static const struct { uint8_t rule, ds; const char *name; } ROWS[RULE_N] = {
        { RULE_MONSTERS, 1, "Monsters" }, { RULE_KEEP, 1, "Keep things on death" }, { RULE_AMBUSH, 1, "Ambush in the open" },
        { RULE_GRIEF, 1, "Zombies break doors" }, { RULE_HUNGER, 1, "Hunger" }, { RULE_FIRE, 0, "Fire spreads" },
        { RULE_WEATHER, 0, "Weather" } };
    const char *diff[4];
    int w = page_w(bot), x = (bot->w - w) / 2, r = x + w - 3, cx = x + w - 104, y = 22, h = A.p.is_ds ? 16 : 14, i, v, play = A.rules_back == ST_PAUSE;   /* h: 1.9.8: the PC's eight rows end over Back */
    uint8_t *rules = play ? A.sim.rules : A.new_rules;
    for (i = 0; i < 4; i++) diff[i] = difficulty_name(i);
    label(bot, 6, "World settings", COL(31, 31, 31));
    row_bg(bot, x, y, w, h + 2);
    text(bot, x + 5, y + (h + 2 - 10) / 2, "Difficulty", COL(30, 30, 30), 1);
    v = choose(bot, x + 70, r, y + 1, h, diff, 4, play ? sim_difficulty(&A.sim) : A.new_diff);
    if (play) { if (v != sim_difficulty(&A.sim)) screen_tick(OP_DIFFICULTY, v, 0, 0); }
    else A.new_diff = v;
    y += h + 4;
    for (i = 0; i < RULE_N; i++) {
        if (A.p.is_ds && !ROWS[i].ds) continue;
        row_bg(bot, x, y, w, h + 2);
        text(bot, x + 5, y + (h + 2 - 10) / 2, ROWS[i].name, COL(30, 30, 30), 1);
        v = choose(bot, cx, r, y + 1, h, ONOFF, 2, rules[ROWS[i].rule] ? 1 : 0);
        if (v != (rules[ROWS[i].rule] ? 1 : 0)) {
            if (play) screen_tick(OP_RULE, ROWS[i].rule, v, 0);
            else rules[ROWS[i].rule] = (uint8_t)v;
        }
        y += h + 4;
    }
    if (button(bot, x, 168, w, 20, "Back") || back) set_state(A.rules_back);
}

static void unlimit_screen(Canvas *bot, int back)
{
    char full[SAVE_PATH_MAX], dir[SAVE_PATH_MAX + 32];
    int w = 212, x = (bot->w - w) / 2;
    row_bg(bot, x, 34, w, 116);
    label(bot, 44, "Make this world Unlimited?", COL(31, 31, 31));
    label(bot, 64, A.winfo.m.name[0] ? A.winfo.m.name : A.wfolder, COL(31, 28, 12));
    label(bot, 84, "Its edge moves out 250,000 blocks.", COL(22, 24, 26));
    if (button(bot, x + 8, 112, 96, 28, "Keep it") || back) { set_state(ST_WORLD); return; }
    if (!button_lit(bot, x + 108, 112, 96, 28, "Unlimited", 1)) return;
    saves_dir(full, sizeof(full));
    snprintf(dir, sizeof(dir), "%s/%s", full, A.wfolder);
    if (save_set_unlimited(dir)) { A.winfo.m.limited = 0; set_state(ST_WORLD); }
    else message(ST_WORLD, "Could not change that world.", A.p.is_ds ? "Is the card locked?" : "Is the folder writable?", "");
}

static void delete_screen(Canvas *bot, int back)
{
    char full[SAVE_PATH_MAX];
    int r, w = 212, x = (bot->w - w) / 2, on, hit;
    row_bg(bot, x, 34, w, 116);
    label(bot, 44, "Delete this world?", COL(31, 31, 31));
    label(bot, 64, A.winfo.m.name[0] ? A.winfo.m.name : A.wfolder, COL(31, 28, 12));
    label(bot, 84, "It can't be brought back.", COL(22, 24, 26));
    if (button(bot, x + 8, 112, 96, 28, "Keep it") || back) { set_state(ST_WORLD); return; }
    hit = hit_area(x + 108, 112, 96, 28, &on);
    button_red(bot, x + 108, 112, 96, 28, "Delete", on);
    if (!hit) return;
    saves_dir(full, sizeof(full));
    r = app_world_delete(full, A.wfolder);
    worlds_again(ST_WORLDS);
    if (!r) message(ST_WORLDS, "Could not delete that world.", "Is the card locked?", "");
    else if (r == 2) message(ST_WORLDS, "World deleted. Other files", "in its folder were kept.", "");
}


/* ---------------------------------------------------------------- 1.9: the speed test (DSi, Settings > World, from the title)
 * It plays by itself in a world of its own (the data folder's speedtest, never in the worlds list, deleted after): the
 * same seed, start and route every time, timed by the game's ticks so a slow frame does not change where it goes. Walk
 * 15 s, run 15 s, fly 20 s over new land, then 20 s back. Then it all again the way 1.8 did it (old_way), from a new
 * world, to compare. Each frame adds into a few totals; nothing is written until the end: speedtest.txt beside
 * settings.txt, and one still results screen until a button is pressed */
#ifdef NO_LISTS                                     /* 1.9: the build without draw lists keeps its own results */
#define BENCH_FILE "speedtest-nolists.txt"
#define BENCH_BUILD ", no lists"
#else
#define BENCH_FILE "speedtest.txt"
#define BENCH_BUILD ""
#endif
#define BENCH_SEED 20261226u
#define BENCH_PARTS 5
static const char *const BENCH_PART[BENCH_PARTS] = { "Walk", "Run", "Fly new", "Fly back", "Fly land" };   /* 1.9: the
                                                     * last over land and hills found by the test, as the first four are mostly sea */
static const uint16_t BENCH_TICKS[BENCH_PARTS] = { 300, 300, 400, 400, 400 };
#define BENCH_LAND_PART 4
typedef struct {
    uint32_t frames, ms, worst, over33, over50;
    uint32_t part[P_N];                    /* microseconds in each part, all frames */
    uint32_t slow[P_N], slow_n;            /* and in the frames over 33 ms */
    uint32_t worst_part[P_N];              /* the worst frame's */
    int32_t x0, z0, x1, y1, z1;            /* where the part began and ended */
    uint32_t stalls;                       /* ticks the game waited for the land */
    uint32_t missing;                      /* frames with land near the player not yet made */
} BenchRes;
static struct {
    int on, pass, part, done, stopped, frames_in, stuck;
    fx32 last_z;
    uint32_t part_tick, settle_ms;
    uint32_t pend[P_N];                    /* the last frame's parts, until its length is known */
    int have_pend;
    BenchRes r[2][BENCH_PARTS];
    Stats keep_all;
    int keep_steady;                       /* the player's Frame pace: the test runs on Free, so runs compare */
    uint32_t stalls0;
    int32_t lx, lz;                        /* 1.9: where the flight over land starts, heading east */
    int settling;                          /* and the wait there for the land around to be made */
    char file[SAVE_PATH_MAX];
} B;

/* 1.9: a stretch of 200 blocks heading east with the least sea and the most up and down, from 25 places a few hundred
 * blocks apart, by the ground's height alone (a column's plan each: about 2 s on the DSi, before the test begins) */
static void bench_land_route(uint64_t seed, int gen)
{
#ifdef SEA_OF
    int sea = SEA_OF(gen);
#else
    int sea = SEA_LEVEL;
#endif
    int i, j, k, best = 1 << 30;
    B.lx = 24; B.lz = 8;
    for (j = -2; j <= 2; j++) for (i = -2; i <= 2; i++) {
        int32_t x0 = i * 512 + 24, z0 = j * 512 + 8;
        int water = 0, rough = 0, last = gen_surface(seed, gen, x0, z0), score;
        for (k = 1; k <= 13; k++) {
            int h = gen_surface(seed, gen, x0 + k * 16, z0);
            water += h < sea;
            rough += h > last ? h - last : last - h;
            last = h;
        }
        score = water * 1000 - (rough > 150 ? 150 : rough);   /* hills, not the steepest peaks */
        if (score < best) { best = score; B.lx = x0; B.lz = z0; }
    }
}

static void bench_world(void)
{
    char dir[SAVE_PATH_MAX];
    WorldMeta m;
    app_world_delete(A.p.data_dir, "speedtest");          /* a test cut short last time */
    path_join(dir, sizeof(dir), A.p.data_dir, "speedtest");
    memset(&m, 0, sizeof(m));
    m.seed = BENCH_SEED; m.creative = 1; m.gen_version = GEN_VERSION;
    if (B.pass == 0) bench_land_route(m.seed, m.gen_version);
    snprintf(m.name, sizeof(m.name), "Speed test");
    if (MKDIR(dir) || !save_create(&A.save, dir, &m)) {
        B.on = 0;
        prof_clock = NULL;
        message(ST_SETTINGS, "Could not make the test world.", "Check the SD card.", "");
        return;
    }
    start_game();
    B.part = -1; B.settle_ms = 0; B.have_pend = 0; B.frames_in = 0;
}

static void bench_start(void)
{
    memset(&B, 0, sizeof(B));
    B.on = 1;
    B.keep_all = A.stats_all;                            /* the test's walking and flying don't count in your statistics */
    B.keep_steady = A.steady; A.steady = 0;
    prof_clock = A.p.usec;
    A.old_way = 0;
    bench_world();
}

static void bench_write(void)
{
    FILE *f;
    char all[SAVE_PATH_MAX];
    int pass, k, j;
    static const char *const PN[P_N] = { "land", "light", "colours", "faces", "game", "saving", "screens", "scene",
                                         "drawing", "loading upkeep", "ticks", "the rest" };
    path_join(B.file, sizeof(B.file), A.p.data_dir, BENCH_FILE);
    if ((f = fopen(B.file, "a")) == NULL) return;
    fprintf(f, "Voxel X %s%s speed test%s\n", VERSION, BENCH_BUILD, B.stopped ? " (stopped early)" : "");
    if (A.ds_view) fprintf(f, "view %d, ", A.ds_view); else fprintf(f, "view Auto, ");
    fprintf(f, "particles %s, clouds %s, small plants %s, frame pace Free for the test (yours %s), far pictures %s, brightness %s\n",
            A.particles == FX_OFF ? "off" : "on", A.clouds ? "on" : "off", A.p.is_ds ? "thin in the fog" : PLANTS_NAME[A.plants_near],
            PACE_NAME[B.keep_steady], FARPIC_NAME[A.calm], BRIGHT_NAME[A.bright]);
    for (pass = 0; pass < 2; pass++) for (k = 0; k < BENCH_PARTS; k++) {
        const BenchRes *r = &B.r[pass][k];
        if (!r->frames) continue;
        fprintf(f, "%s, %s: %u frames, %u.%u fps, %u ms a frame, worst %u ms, %u over 36 ms, %u over 53 ms\n",
                pass ? "as 1.8" : "now", BENCH_PART[k], (unsigned)r->frames, (unsigned)(r->frames * 1000u / (r->ms ? r->ms : 1)),
                (unsigned)(r->frames * 10000u / (r->ms ? r->ms : 1) % 10), (unsigned)(r->ms / r->frames), (unsigned)r->worst,
                (unsigned)r->over33, (unsigned)r->over50);
        fprintf(f, "  took %u.%u s for %u.%u s of play; the game waited %u ticks (a twentieth of a second each) for the land; %u frames with land still to load in view\n", (unsigned)(r->ms / 1000), (unsigned)(r->ms / 100 % 10),
                (unsigned)(BENCH_TICKS[k] / 20), (unsigned)(BENCH_TICKS[k] % 20 / 2), (unsigned)r->stalls, (unsigned)r->missing);
        fprintf(f, "  from %d %d to %d %d %d\n", (int)r->x0, (int)r->z0, (int)r->x1, (int)r->y1, (int)r->z1);
        fprintf(f, "  ms a frame in each part (all frames / frames over 36 ms / the worst frame):");
        for (j = 0; j < P_N; j++)
            fprintf(f, " %s %u.%u/%u.%u/%u.%u", PN[j], (unsigned)(r->part[j] / r->frames / 1000), (unsigned)(r->part[j] / r->frames / 100 % 10),
                    (unsigned)(r->slow_n ? r->slow[j] / r->slow_n / 1000 : 0), (unsigned)(r->slow_n ? r->slow[j] / r->slow_n / 100 % 10 : 0),
                    (unsigned)(r->worst_part[j] / 1000), (unsigned)(r->worst_part[j] / 100 % 10));
        fprintf(f, "\n");
    }
    for (pass = 0; pass < 2; pass++) {                  /* 1.9: the time the game waited for the land, its own line */
        if (!B.r[pass][0].frames) continue;
        fprintf(f, "%s, held for land:", pass ? "as 1.8" : "now");
        for (k = 0; k < BENCH_PARTS; k++)
            fprintf(f, "%s %s %u.%u s", k ? "," : "", BENCH_PART[k], (unsigned)(B.r[pass][k].stalls / 20), (unsigned)(B.r[pass][k].stalls % 20 / 2));
        fprintf(f, "\n");
    }
    fprintf(f, "\n");
    fclose(f);
    A.stats_all = B.keep_all;                            /* as it was before the test */
    stats_paths(NULL, all, sizeof(all));
    stats_save(&A.stats_all, all);
}

static void bench_end_world(void)
{
    leave_game();
    if (A.playing) { A.playing = 0; world_reset(&A.w, 0, NULL); set_state(ST_TITLE); }   /* not saved: it goes anyway */
    app_world_delete(A.p.data_dir, "speedtest");
}

static void bench_finish(int stopped)
{
    B.stopped = stopped;
    bench_end_world();
    A.old_way = 0;
    prof_clock = NULL;
    B.on = 0;
    B.done = 1;
    A.steady = B.keep_steady;
    bench_write();
    set_state(ST_SPEEDTEST);
}

/* the frame before this one took ms: its parts go into the part of the route it was in */
static void bench_record(int ms)
{
    BenchRes *r;
    int k;
    if (!B.have_pend) memset(B.pend, 0, sizeof(B.pend));   /* a platform that doesn't time its frames */
    if (B.part < 0 || B.part >= BENCH_PARTS || B.frames_in < 2) { B.have_pend = 0; return; }
    r = &B.r[B.pass][B.part];
    if (!r->frames) { r->x0 = fx_floor(A.sim.pl.x); r->z0 = fx_floor(A.sim.pl.z); }
    r->x1 = fx_floor(A.sim.pl.x); r->y1 = fx_floor(A.sim.pl.y); r->z1 = fx_floor(A.sim.pl.z);
    r->frames++;
    r->ms += (uint32_t)ms;
    r->stalls = A.stalls - B.stalls0;
    if (world_missing(&A.w)) r->missing++;
    for (k = 0; k < P_N; k++) if (B.pend[k] > (uint32_t)ms * 1000u + 100000u) B.pend[k] = 0;   /* a clock that stepped back: no sample */
    for (k = 0; k < P_N; k++) r->part[k] += B.pend[k];
    if ((uint32_t)ms > r->worst) { r->worst = (uint32_t)ms; memcpy(r->worst_part, B.pend, sizeof(r->worst_part)); }
    if (ms > 36) { r->over33++; r->slow_n++; for (k = 0; k < P_N; k++) r->slow[k] += B.pend[k]; }   /* 1.9: late: past 2 refreshes (33.4 ms) */
    if (ms > 53) r->over50++;
    B.have_pend = 0;
}

void app_prof_frame(uint32_t frame_us)
{
    {   /* 1.9: the next frame's loading gets what the rest of this one left of two refreshes */
        uint32_t other = frame_us > A.stream_us ? frame_us - A.stream_us : 0;
        A.stream_budget = other + DS_STREAM_LEAST < DS_FRAME_US ? DS_FRAME_US - other : DS_STREAM_LEAST;
        if (A.stream_budget > DS_STREAM_MOST) A.stream_budget = DS_STREAM_MOST;
        A.stream_us = 0;
    }
    uint32_t parts = 0;
    int k;
    for (k = 0; k < P_N; k++) if (k != P_OTHER) parts += prof_us[k];
    prof_us[P_OTHER] = frame_us > parts ? frame_us - parts : 0;
    if (B.on) { memcpy(B.pend, prof_us, sizeof(B.pend)); B.have_pend = 1; }
    memset(prof_us, 0, sizeof(prof_us));
}

/* this frame's buttons, as the route says; any button or touch of yours stops it */
static void bench_input(Input *in, int ms)
{
    Sim *s = &A.sim;
    uint32_t t;
    int stop = (in->pressed || (in->ptr_down && !A.was_down)) && (A.state == ST_GAME || A.state == ST_LOADING) && B.part >= 0;
    bench_record(ms);
    memset(in, 0, sizeof(*in));
    if (stop) { bench_finish(1); return; }
    if (A.state != ST_GAME) return;
    B.frames_in++;
    if (B.part < 0) {                                    /* the start: all the land around made and drawn first */
        B.settle_ms += (uint32_t)ms;
        s->pl.flying = 0;
        if ((world_missing(&A.w) || B.settle_ms < 5000) && B.settle_ms < 30000) return;
        B.part = 0; B.part_tick = s->ticks; B.frames_in = 0;
        A.since_save = 0;
        B.stalls0 = A.stalls;
    }
    if (B.settling) {                                    /* 1.9: like the start: nothing counted until the land is made */
        B.settle_ms += (uint32_t)ms;
        s->pl.flying = 1; s->pl.vy = 0;
        B.part_tick = s->ticks; B.frames_in = 0;
        if ((world_missing(&A.w) || B.settle_ms < 3000) && B.settle_ms < 30000) return;
        B.settling = 0; B.stalls0 = A.stalls;
    }
    t = s->ticks - B.part_tick;
    if (t >= BENCH_TICKS[B.part]) {
        if (++B.part == BENCH_PARTS) {                   /* this run is done */
            if (B.pass == 0) { bench_end_world(); B.pass = 1; A.old_way = 1; bench_world(); }
            else bench_finish(0);
            return;
        }
        B.part_tick = s->ticks; t = 0; B.frames_in = 0;
        B.stalls0 = A.stalls;
        if (B.part == 2) s->pl.flying = 1;
        if (B.part == BENCH_LAND_PART) {                /* 1.9: to the land route, and the land around it made first */
            s->pl.x = FXI(B.lx) + FX_ONE / 2; s->pl.z = FXI(B.lz) + FX_ONE / 2;
            s->pl.y = FXI(gen_surface(A.w.seed, A.w.gen, B.lx, B.lz) + 12); s->pl.vy = 0;
            s->pl.flying = 1; B.settling = 1; B.settle_ms = 0;
        }

    }
    in->held = K_UP;
    if (B.part >= 1) in->held |= K_SPRINT;
    if (B.part <= 1) {                                   /* along the ground, jumping up steps; a wall or a tree: up over it */
        s->pl.flying = 0; s->pl.yaw = 0;
        if (t % 20 == 10) in->pressed = in->held |= K_JUMP;
        if (s->pl.z - B.last_z < FX_ONE / 64) B.stuck++; else B.stuck = 0;
        if (B.stuck >= 20 && s->pl.vy == 0) { s->pl.y += FXI(4); s->pl.z += FX_ONE / 2; B.stuck = 0; }
        B.last_z = s->pl.z;
    }
    else {                                               /* flying 12 over the ground, looking a little down, as you would */
        int32_t x = fx_floor(s->pl.x), z = fx_floor(s->pl.z), y;
        y = fx_floor(s->pl.y) + 24;                       /* 1.9: from a little above, not the sky's top (384 looks a frame) */
        if (y > W_Y1(&A.w) - 1) y = W_Y1(&A.w) - 1;
        for (; y > W_Y0(&A.w) && !BLOCKS[world_get(&A.w, x, y, z)].solid && !BLOCKS[world_get(&A.w, x, y, z)].liquid; y--) { }
        s->pl.flying = 1; s->pl.yaw = (uint16_t)(B.part == 3 ? 49152 : 16384); s->pl.vy = 0;
        if (y > W_Y0(&A.w)) s->pl.y += (FXI(y + 12) - s->pl.y) / 8;   /* eased, so a hill lifts it over a few frames */
        s->pl.pitch = -1800;
        return;
    }
    s->pl.pitch = 0;
}

static void speedtest_screen(Canvas *bot)
{
    char buf[96];
    int pass, k, y = 6;
    label(bot, y, B.stopped ? "Speed test (stopped early)" : "Speed test results", COL(31, 31, 22)); y += 12;
    if (A.ds_view) snprintf(buf, sizeof(buf), "Voxel X %s%s, view %d, Free", VERSION, BENCH_BUILD, A.ds_view);
    else snprintf(buf, sizeof(buf), "Voxel X %s, view Auto, pace Free", VERSION);
    label(bot, y, buf, COL(24, 24, 26)); y += 12;
    for (pass = 0; pass < 2; pass++) {                   /* 1.9: each run's name on its heading line, to fit five parts */
        text(bot, 4, y, "          fps s/of worst >36 >53 most", COL(22, 26, 30), 1);
        text(bot, 4, y, pass ? "As 1.8" : "Now", COL(31, 28, 12), 1); y += 10;
        for (k = 0; k < BENCH_PARTS; k++) {
            static const char *const SHORT[P_N] = { "land", "light", "colour", "faces", "game", "save", "screen", "scene", "draw", "upkeep", "ticks", "rest" };
            const BenchRes *r = &B.r[pass][k];
            uint32_t most = 0, j, *from = r->slow_n ? (uint32_t *)r->slow : (uint32_t *)r->part;
            for (j = 1; j < P_N; j++) if (from[j] > from[most]) most = j;
            if (!r->frames) snprintf(buf, sizeof(buf), "%-9s  -", BENCH_PART[k]);
            else snprintf(buf, sizeof(buf), "%-8s %3u %2u/%-2u %4u %4u %3u %s", BENCH_PART[k], (unsigned)(r->frames * 1000u / (r->ms ? r->ms : 1)),
                          (unsigned)((r->ms + 500) / 1000), (unsigned)(BENCH_TICKS[k] / 20), (unsigned)r->worst, (unsigned)r->over33,
                          (unsigned)r->over50, SHORT[most]);
            text(bot, 4, y, buf, COL(30, 30, 30), 1); y += 10;
        }
        {
            int n = snprintf(buf, sizeof(buf), "held for land, s:");
            for (k = 0; k < BENCH_PARTS && n < (int)sizeof(buf) - 8; k++)
                n += snprintf(buf + n, sizeof(buf) - (size_t)n, " %u.%u", (unsigned)B.r[pass][k].stalls / 20, (unsigned)B.r[pass][k].stalls % 20 / 2);
        }
        text(bot, 4, y, buf, COL(20, 24, 28), 1); y += 10;
    }
    label(bot, 179, "Saved: " BENCH_FILE "; press a button", COL(31, 31, 22));
}

/* ---------------------------------------------------------------- 2.0: the death screen
 * What got you in large letters over the place it happened, then where your things are, how far that is from where you'll
 * wake, and Respawn. The buttons wait DEAD_WAIT ms, so a button you were already pressing doesn't press one. The DSi's top
 * screen keeps its last picture, so home loads meanwhile */
#define DEAD_WAIT 700
static void big_words(Canvas *c, int y, const char *t, uint16_t col)   /* twice the size, on two lines if it must */
{
    char a[40];
    int n = (int)strlen(t), cut = n, k, w;
    if (text_w(t, 2) > c->w - 12) for (cut = 0, k = 1; k < n; k++) if (t[k] == ' ' && (!cut || abs(2 * k - n) < abs(2 * cut - n))) cut = k;
    for (k = 0; k < 2 && t[0]; k++) {
        snprintf(a, sizeof(a), "%.*s", cut, t);
        w = text_w(a, 2);
        fill(c, (c->w - w) / 2 - 6, y - 2, w + 12, 23, COL(4, 4, 5));
        text(c, (c->w - w) / 2, y, a, col, 2);
        t += cut; if (*t == ' ') t++;
        cut = (int)strlen(t); y += 23;
    }
}

static const char *home_name(void) { return !A.sim.has_bed ? "where you began" : A.sim.spawn_fire ? "your campfire" : "your bed"; }

/* how far and which way the grave is from where you wake: "84 blocks north-east of your bed" */
static void dead_way(char *o, size_t n)
{
    static const char *const WAY[8] = { "north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west" };
    int32_t hx = fx_floor(A.sim.pl.x), hz = fx_floor(A.sim.pl.z), dx = A.dead.gx - hx, dz = A.dead.gz - hz, ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz;
    uint32_t d2, d = 0, b;
    int w;
    if (realm_of(A.dead.gx) != realm_of(hx)) { snprintf(o, n, "in the %s", realm_name(realm_of(A.dead.gx))); return; }
    if (ax > 30000 || az > 30000) { snprintf(o, n, "a very long way from %s", home_name()); return; }
    d2 = (uint32_t)(ax * ax) + (uint32_t)(az * az);
    for (b = 1u << 15; b; b >>= 1) if ((d + b) * (d + b) <= d2) d += b;
    if (d < 4) { snprintf(o, n, "right by %s", home_name()); return; }
    if (ax * 5 < az * 2) w = dz < 0 ? 0 : 4;            /* within about 22 degrees of an axis: that way */
    else if (az * 5 < ax * 2) w = dx > 0 ? 2 : 6;
    else w = dx > 0 ? (dz < 0 ? 1 : 3) : (dz < 0 ? 7 : 5);
    snprintf(o, n, "%u blocks %s of %s", (unsigned)d, WAY[w], home_name());
}

static void dead_screen(Canvas *top, Canvas *bot)
{
    static const char *const HOW[4] = { "Your things are safe in a grave", "Your things lie where you fell", "You still have all your things", "You had nothing with you" };
    char b[64];
    int ds = A.p.is_ds, y = ds ? 24 : 54, wide = 236, x = (bot->w - wide) / 2, bx = (bot->w - 180) / 2, go;
    if (!A.dead.ms) {                                   /* the first frame: the world is kept, as on a pause */
        A.dead.land = 0;
        checkpoint();
    } else if (ds) {                                    /* the top screen holds its picture: home can load */
        world_set_center(&A.w, floor_shift(fx_floor(A.sim.pl.x), 4), floor_shift(fx_floor(A.sim.pl.z), 4));
        world_set_eye(&A.w, fx_floor(A.sim.pl.y));
        A.stalled = world_missing(&A.w) != 0;           /* and has the frame to itself */
        if (!A.dead.land) A.dead.land = world_missing(&A.w) + 1;
        stream_and_mesh();
    }
    A.dead.ms += A.frame_ms > 100 ? 100 : A.frame_ms < 1 ? 1 : A.frame_ms;
    big_words(top, ds ? 60 : 12, A.dead.what, COL(31, 15, 12));
    fill(bot, x, y, wide, A.dead.how <= DEAD_DROPPED ? 52 : 20, COL(4, 4, 5));
    centred(bot, y + 5, HOW[A.dead.how & 3], COL(31, 31, 31), 1);
    if (A.dead.how <= DEAD_DROPPED) {
        snprintf(b, sizeof(b), "at %d, %d, %d", (int)A.dead.gx, (int)A.dead.gy, (int)A.dead.gz);
        centred(bot, y + 20, b, COL(31, 31, 22), 1);
        dead_way(b, sizeof(b));
        if (text_w(b, 1) > wide - 4) b[0] = 0;
        centred(bot, y + 35, b, COL(24, 24, 26), 1);
    }
    y = ds ? 96 : 112;
    if (A.dead.ms < DEAD_WAIT) {
        button_face(bot, bx, y, 180, 26, "Respawn", 0, 0);
        button_face(bot, bx, y + 34, 180, 20, "Save and Quit", 0, 0);
        A.focus = 0;
        return;
    }
    go = button_lit(bot, bx, y, 180, 26, "Respawn", 1);
    if (!go && button(bot, bx, y + 34, 180, 20, "Save and Quit")) { leave_game(); return; }
    if (ds && A.dead.land > 1 && world_missing(&A.w)) {
        snprintf(b, sizeof(b), "Getting home ready: %d%%", 100 - world_missing(&A.w) * 100 / A.dead.land);
        label(bot, 166, b, COL(20, 22, 24));
    } else {
        snprintf(b, sizeof(b), "You'll wake at %s", home_name());
        if (!A.sim.has_bed) snprintf(b, sizeof(b), "You'll wake where you began");
        label(bot, ds ? 166 : 172, b, COL(20, 22, 24));
    }
    if (go) {
        A.px = A.sim.pl.x; A.py = A.sim.pl.y; A.pz = A.sim.pl.z;
        A.bars_on = 0; A.latch = 0;
        set_state(ST_GAME);
    }
}

static int menu_frame(const Input *in, Canvas *top, Canvas *bot)
{
    char buf[96], full[SAVE_PATH_MAX];
    int i, per = 5, pages, back = (in->pressed & K_BACK) != 0, lcs, lx = 0, ly = 0;

    if (A.state == ST_PLAY) open_worlds();                 /* 1.2: the worlds, listed again */
    lcs = A.state == ST_LOADING ? lmap_box(bot, &lx, &ly) : 0;   /* 0.9.5 */
    if (!menu_scene()) backdrop_plain(top);              /* 1.2: the PC's canvas is both */
    if ((A.p.is_ds && (!A.playing || A.state == ST_LOADING) && A.state != ST_SIGN && A.state != ST_NEW && A.state != ST_PROFILE && A.state != ST_TYPE) || A.state == ST_TITLE) title_art(top);

    switch (A.state) {
    case ST_TITLE:
        if (!title_screen(top, bot)) return 0;
        break;

    case ST_REPLAYS:                                   /* 0.7.5: pick a world whose replay to check */
        label(bot, 32, "Check replay", COL(31, 31, 31));
        pages = (A.n_ent + per - 1) / per;
        if (pages < 1) pages = 1;
        if (!A.n_ent) {
            label(bot, 80, "No replays yet.", COL(22, 22, 22));
            label(bot, 96, "In a world: pause, Settings,", COL(18, 18, 18));
            label(bot, 108, "Record replay. Play, then quit.", COL(18, 18, 18));
        }
        for (i = 0; i < per && A.page * per + i < A.n_ent; i++) {
            Entry *e = &A.ent[A.page * per + i];
            snprintf(buf, sizeof(buf), "%.34s", e->name);
            if (button(bot, (bot->w - 236) / 2, 52 + i * 22, 236, 20, buf)) {
                char rp[SAVE_PATH_MAX + 80];
                saves_dir(full, sizeof(full));
                snprintf(rp, sizeof(rp), "%s/%s/replay.orp", full, e->name);
                snprintf(A.rp_name, sizeof(A.rp_name), "%s", e->name);
                pano_drop();
                init_world_mem();
                if ((rp_run || (rp_run = (ReplayRun *)malloc(sizeof(ReplayRun))) != NULL) && replay_begin(rp_run, &A.w, rp)) set_state(ST_REPLAYING);
                else {
                    world_reset(&A.w, 0, NULL);
                    message(ST_REPLAYS, "Can't play this replay.", "It was made by another version,", "or the file is damaged.");
                }
                break;
            }
        }
        if (A.state != ST_REPLAYS) break;
        if ((i = swipe((bot->w - 236) / 2, 52, 236, per * 22, 0)) != 0 && A.page + i >= 0 && A.page + i < pages) A.page += i;   /* 0.9.2 */
        i = (bot->w - 244) / 2;
        if (button(bot, i, 166, 58, 20, "Back") || back) { set_state(ST_TITLE); break; }
        if (button(bot, i + 124, 166, 58, 20, "Prev") && A.page > 0) A.page--;
        if (button(bot, i + 186, 166, 58, 20, "Next") && A.page + 1 < pages) A.page++;
        break;

    case ST_REPLAYING: {                               /* 0.7.5: plays it again here, a little each frame */
        uint32_t t0 = A.p.usec ? A.p.usec() : 0, dg, tk;
        int going = 1, j, done, stop;
        for (j = 0; going && j < 64; j++) {
            going = replay_step(rp_run, &A.w, A.p.is_ds ? 2 : 10);
            if (A.p.usec && A.p.usec() - t0 > (A.p.is_ds ? 12000u : 14000u)) break;
            if (!A.p.usec && j >= 3) break;
        }
        snprintf(buf, sizeof(buf), "Checking %.24s", A.rp_name);
        label(bot, 60, buf, COL(31, 31, 31));
        snprintf(buf, sizeof(buf), "%u seconds of play so far", (unsigned)((rp_run->s.ticks - rp_run->t0) / 20));
        label(bot, 84, buf, COL(22, 24, 26));
        label(bot, 100, "Plays it again, tick by tick,", COL(16, 18, 20));
        label(bot, 112, "and checks it ends the same way.", COL(16, 18, 20));
        stop = button(bot, BX, 166, BW, 20, "Stop") || back;
        if (going && !stop) break;
        done = replay_end(rp_run, &dg, &tk, &j);
        free(rp_run); rp_run = NULL;
        world_reset(&A.w, 0, NULL);
        snprintf(buf, sizeof(buf), "%u seconds played (%08X)", (unsigned)(tk / 20), (unsigned)dg);
        if (stop) message(ST_REPLAYS, "Stopped.", buf, "Nothing was checked yet.");
        else if (done > 0 && j) message(ST_REPLAYS, "Replay matches.", buf, "Same ending as when recorded.");
        else if (done > 0) message(ST_REPLAYS, "Replay ran, but it was cut off.", buf, "No ending was saved to check.");
        else if (done < 0) message(ST_REPLAYS, "Replay does NOT match.", buf, "This build ends differently.");
        else message(ST_REPLAYS, "Replay got stuck partway.", buf, "It could not finish.");
        break;
    }

    case ST_NEW: new_screen(in, top, bot, back); break;
    case ST_PROFILE: profile_screen(in, top, bot); break;
    case ST_TYPE: type_screen(in, top, bot); break;
    case ST_WORLDS: worlds_screen(bot, back); break;

    case ST_IMPORT: {
        const char *p = A.path[0] ? A.path : "Drives";
        int max = (bot->w - 16) / 6, len = (int)strlen(p);
        label(bot, 7, "Pick a world folder", COL(31, 31, 31));
        label_at(bot, 8, 26, len > max ? p + len - max : p, COL(20, 24, 28));
        pages = (A.n_ent + per - 1) / per;
        if (pages < 1) pages = 1;
        if (!A.n_ent) label(bot, 90, "No folders here", COL(22, 22, 22));
        for (i = 0; i < per && A.page * per + i < A.n_ent; i++) {
            Entry *e = &A.ent[A.page * per + i];
            snprintf(buf, sizeof(buf), e->is_world ? "[WORLD] %.28s" : "%.34s/", e->name);
            if (!button(bot, (bot->w - 236) / 2, 48 + i * 22, 236, 20, buf)) continue;
            if (A.path[0]) path_join(full, sizeof(full), A.path, e->name);
            else snprintf(full, sizeof(full), "%s/", e->name);
            if (e->is_world) import_world(full);
            else { snprintf(A.path, sizeof(A.path), "%s", full); list_dir(A.path, 0); A.focus = 0; }
            break;
        }
        if (A.state != ST_IMPORT) break;
        if ((i = swipe((bot->w - 236) / 2, 48, 236, per * 22, 0)) != 0 && A.page + i >= 0 && A.page + i < pages) A.page += i;   /* 0.9.2 */
        i = (bot->w - 244) / 2;
        if (button(bot, i, 166, 58, 20, "Back") || back) { open_worlds(); break; }
        if (button(bot, i + 62, 166, 58, 20, "Up")) {
            char *s;
            size_t l = strlen(A.path);
            if (l > 1 && A.path[l - 1] == '/' && A.path[l - 2] != ':') A.path[l - 1] = 0;   /* not "C:/", "sd:/" */
            s = strrchr(A.path, '/');
            if (s && s[1]) s[1] = 0;                      /* keep the trailing slash of a root */
            else if (A.p.drives) A.path[0] = 0;
            list_dir(A.path, 0);
        }
        if (button(bot, i + 124, 166, 58, 20, "Prev") && A.page > 0) A.page--;
        if (button(bot, i + 186, 166, 58, 20, "Next") && A.page + 1 < pages) A.page++;
        break;
    }

    case ST_SETTINGS:
        hint_top = A.playing ? NULL : top;              /* 1.9.9: in a world the top screen shows the game */
        settings_screen(bot, back);
        break;

    case ST_PACKS: packs_screen(bot, back); break;      /* 1.9.7 */

    case ST_WORLD: world_screen(bot, back); break;

    case ST_DELETE: delete_screen(bot, back); break;
    case ST_UNLIMIT: unlimit_screen(bot, back); break;
    case ST_RULES: rules_screen(bot, back); break;     /* 1.8.3 */
    case ST_SPEEDTEST:                                 /* 1.9: until a button or a tap */
        speedtest_screen(bot);
        if (in->pressed || A.released) { set_state(ST_SETTINGS); A.settings_back = ST_TITLE; }
        break;

    case ST_MESSAGE:
        for (i = 0; i < 3; i++) label(bot, 70 + i * 16, A.msg[i], COL(31, 31, 31));
        if (button(bot, BX, 140, BW, 24, "OK") || back) set_state(A.msg_back);
        break;

    case ST_LOADING: {
        int left = world_stream(&A.w, A.p.is_ds ? 1 : 12), pct, miss;
        if (!left) left = world_mesh_step(&A.w, A.p.is_ds ? 6 : 200);
        else left = A.load_total;
        miss = world_missing(&A.w);                 /* 0.9.5: once a frame (it was twice) */
        pct = A.load_total ? 100 - miss * 100 / A.load_total : 100;
        snprintf(buf, sizeof(buf), "Building world... %d%%", pct);
        if (lcs) {                                  /* 0.9.5: the square fills in above the words and the bar */
            int side = lcs * lmap.dim, y0 = ly;
            lmap_update(miss);
            lmap_draw(bot, lx, ly, lcs);
            label(bot, y0 + side + 12, buf, COL(31, 31, 31));
            fill(bot, BX, y0 + side + 28, BW, 6, COL(3, 3, 3));
            fill(bot, BX, y0 + side + 28, BW * pct / 100, 6, COL(14, 26, 10));
        } else {
            label(bot, 90, buf, COL(31, 31, 31));
            fill(bot, BX, 106, BW, 6, COL(3, 3, 3));
            fill(bot, BX, 106, BW * pct / 100, 6, COL(14, 26, 10));
        }
        if (!left && !miss) finish_loading();
        break;
    }

    case ST_DEAD: dead_screen(top, bot); break;         /* 2.0 */

    case ST_PAUSE:
        snprintf(buf, sizeof(buf), "Paused in the %s - saved", realm_name(realm_of(fx_floor(A.sim.pl.x))));   /* 1.9.8 */
        label(bot, 14, buf, COL(31, 31, 31));
        if (button(bot, BX, 30, BW, 24, "Resume") || back || (in->pressed & K_PAUSE)) set_state(ST_GAME);   /* 2.0: first */
        else if (button(bot, BX, 58, BW, 24, "Items")) { A.pick = -1; A.rb_sel = -1; A.page = 0; set_state(ST_CRAFT); A.focus_want = A.sim.inv.sel; }
        else if (button(bot, BX, 86, BW, 24, "World settings")) { A.rules_back = ST_PAUSE; set_state(ST_RULES); }   /* 1.8.3: the difficulty is there now */
        else if (button(bot, BX, 114, BW, 24, "Settings")) { A.settings_back = ST_PAUSE; set_state(ST_SETTINGS); }
        else if (button(bot, BX, 142, BW, 24, "Save and Quit")) leave_game();
        else if (button(bot, BX, 170, BW / 2, 18, gen_island(A.w.seed) ? "Things to do" : "Achievements")) set_state(ST_ACH);   /* 0.9.3; 1.9.9: the tutorial's list */
        else if (button(bot, BX + BW / 2 + 4, 170, BW / 2 - 4, 18, "Statistics")) { A.stat_page = 0; set_state(ST_STATS); }   /* 0.9.7 */
        break;

    case ST_ACH: {                                     /* 0.9.3: Beta's 16, two columns: earned bright, open grey, locked dark */
        int n = 0, cw = (bot->w - 8) / 2;
        if (gen_island(A.w.seed)) { isle_list(bot, back); break; }   /* 1.9.9 */
        for (i = 0; i < ACH_COUNT; i++) n += (int)(A.ach >> i & 1);
        snprintf(buf, sizeof(buf), "Achievements %d / %d", n, ACH_COUNT);
        label(bot, 6, buf, COL(31, 31, 31));
        for (i = 0; i < ACH_COUNT; i++) {
            int got = (int)(A.ach >> i & 1), p = ach_parent(i), open = p < 0 || (A.ach >> p & 1);
            int x = 4 + (i / 8) * cw, y = 22 + (i % 8) * 17;
            fill(bot, x, y, cw - 4, 15, got ? COL(6, 14, 6) : COL(4, 4, 5));
            text(bot, x + 3, y + 3, ach_name(i), got ? COL(31, 31, 20) : open ? COL(22, 22, 22) : COL(11, 11, 12), 1);
        }
        if (button(bot, BX, 162, BW, 24, "Back") || back) set_state(ST_PAUSE);
        break;
    }

    case ST_STATS:                                     /* 0.9.7 */
        stats_screen(bot, back);
        break;

    case ST_SIGN:
        sign_screen(in, top, bot);
        break;

    case ST_CRAFT:
        if (A.p.is_ds) draw_sheet(top);               /* 0.7.6: the map and the player up top */
        if (!inv_screen(in, bot)) set_state(ST_GAME);
        break;
    }
    return 1;
}

/* ---------------------------------------------------------------- entry points */
void app_init(const Platform *p)
{
    int look;
    char root[SAVE_PATH_MAX];
    memset(&A, 0, sizeof(A));
    A.p = *p;
    registry_init();                                    /* 1.9.8: before anything asks for a block by its name */
    if (!tex_px) {                                      /* 1.3: made once, kept for good; the first thing the game asks for */
        uint16_t (*all)[256] = (uint16_t (*)[256])calloc((size_t)(T_COUNT + (I_END - I_STICK) + B_COUNT), sizeof(*all));
        if (!all) exit(1);                              /* no memory at all before the game has begun: nothing to show */
        tex_px = all;
        item_px = all + T_COUNT;
        blk_px = all + T_COUNT + (I_END - I_STICK);
    }
    MKDIR(A.p.data_dir);
    saves_dir(root, sizeof(root));
    MKDIR(root);
    if (A.p.is_ds) {                                    /* 1.2 to 1.2.3 drew the menus' picture here and kept it on the card */
        char pic[SAVE_PATH_MAX];
        path_join(pic, sizeof(pic), A.p.data_dir, "title.pic");
        remove(pic);
    }
    look = load_settings();
    {                                                   /* 0.9.7: every world's statistics */
        char sp[SAVE_PATH_MAX];
        stats_paths(NULL, sp, sizeof(sp));
        stats_load(&A.stats_all, sp);
    }
    A.focus_want = -1;                                  /* 0.9.2 */
    if (A.p.set_vsync) A.p.set_vsync(A.vsync);
    if (A.p.set_fullscreen && A.fullscreen) A.p.set_fullscreen(1);
    set_state(ST_TITLE);
    packs_start(A.p.packs ? look : LOOK_MAIN);          /* 1.9.7 */
    sign_words = hint_sign;                             /* 1.9.9 */
}

/* 0.9.1: what the music and the rain do this frame: the title's song out of a world; in one, its songs (night ones at
 * night or underground) and the rain, softer under a roof */
/* 1.6.4: the caves' own sounds, out of sight of the sky: now and then a drip where water lies near a ceiling, and a
 * low rumble while a lava lake is near. A few cells are looked at a frame, from the app's own numbers, so the game's
 * state never sees it */
static void cave_sounds(int32_t x, int32_t y, int32_t z, int sky)
{
    static uint32_t r = 0x51C0FFEEu;
    static int last_lava = -100000;
    static int32_t lx, ly, lz;
    int k;
    if (sky >= 12 || IN_NETHER(x)) return;
    for (k = 0; k < 4; k++) {
        int32_t cx, cy, cz, d;
        bid_t id;
        r = r * 1103515245u + 12345u;
        cx = x + (int32_t)((r >> 8) % 25) - 12; cy = y + (int32_t)((r >> 16) % 17) - 8; cz = z + (int32_t)((r >> 24) % 25) - 12;
        id = world_get(&A.w, cx, cy, cz);
        if (BLOCKS[id].liquid == LIQ_LAVA && !BLOCKS[id].level) { lx = cx; ly = cy; lz = cz; last_lava = A.frame; }
        if (id != B_AIR || !BLOCKS[world_get(&A.w, cx, cy + 1, cz)].opaque || (r & 63)) continue;
        for (d = 1; d <= 4; d++) {                     /* a drop falls to water within 4 below, or beside the ceiling */
            bid_t b = world_get(&A.w, cx, cy - d, cz);
            if (BLOCKS[b].liquid == LIQ_WATER || BLOCKS[world_get(&A.w, cx + (d & 1 ? 1 : -1), cy + 1, cz)].liquid == LIQ_WATER) {
                sound_cave(0, cx, cy - d, cz);
                break;
            }
            if (b != B_AIR) break;
        }
    }
    if (A.frame - last_lava < 120 && A.frame % 150 == 0) sound_cave(1, lx, ly, lz);
}

/* 1.7.6: the surroundings: each land's own mix of wind, birds by day, crickets by night, frogs, waves and cave air,
 * from the lands at the player and 12 blocks round, so it fades as you walk from one to the next. Under the ground
 * there is cave air alone, louder where the sky's light gets in: near an opening */
static void surroundings_frame(int32_t x, int32_t y, int32_t z, int sky, int nether)
{
    static int tick;
    static uint8_t lvl[6];
    static const int8_t DX[5] = { 0, 12, -12, 0, 0 }, DZ[5] = { 0, 0, 0, 12, -12 };
    int k, add[6] = { 0 }, night = sky_dark(A.sim.time) >= 6, wet = 100 - A.rain_lvl, sea = SEA_OF(A.w.gen);
    if (tick++ % 10) { sound_surroundings(lvl); return; }
    if (nether) { memset(lvl, 0, sizeof(lvl)); sound_surroundings(lvl); return; }
    if (sky <= 3 && y < sea + 8) {                /* under the ground */
        memset(lvl, 0, sizeof(lvl));
        lvl[5] = (uint8_t)(35 + sky * 18);
        sound_surroundings(lvl);
        return;
    }
    for (k = 0; k < 5; k++) {
        int b = gen_biome_at(A.w.seed, A.w.gen, x + DX[k], z + DZ[k]);
        const Land *l = land_of(b);
        int base = l->base;
        add[0] += 10 + ((l->flags & LF_SNOWY) || base == BIOME_MOUNTAINS || base == BIOME_DESERT || base == BIOME_BEACH ? 30 : 0);
        if ((l->flags & LF_GRASSY) && !(l->flags & LF_SNOWY)) {
            if (!night) add[1] += l->trees >= 10 ? 60 : 25;
            else add[2] += base == BIOME_PLAINS || base == BIOME_SAVANNA ? 70 : 50;
        }
        if (base == BIOME_SWAMP) add[3] += night ? 70 : 30;
        else if (base == BIOME_RIVER) add[3] += night ? 20 : 0;
        if ((base == BIOME_OCEAN || base == BIOME_BEACH) && y < sea + 20) add[4] += 70;
    }
    add[0] += y > sea + 27 ? (y - sea - 27) * 2 * 5 : 0;
    for (k = 0; k < 6; k++) {
        int v = add[k] / 5;
        if (k == 1 || k == 2 || k == 3) v = v * wet / 100;   /* rain hushes the creatures */
        lvl[k] = (uint8_t)(v > 100 ? 100 : v);
    }
    lvl[5] = 0;
    for (k = 0; k < MOB_MAX; k++) {                     /* 1.8.3: fair warning: the crickets go quiet when a Vampire is near */
        const Mob *m = &A.sim.mob[k];
        int32_t dx = fx_floor(m->b.x) - x, dz = fx_floor(m->b.z) - z;
        if (m->health && m->kind == MOB_VAMPIRE && dx * dx + dz * dz < 20 * 20) lvl[2] = 0;
    }
    sound_surroundings(lvl);
}

static void sound_frame(void)
{
    if (A.playing) {
        int32_t x = fx_floor(A.sim.pl.x), y = fx_floor(A.sim.pl.y + EYE_H), z = fx_floor(A.sim.pl.z);
        int sky = world_light(&A.w, x, y, z) >> 4, nether = IN_NETHER(x);
        cave_sounds(x, y, z, sky);
        sound_music(SM_WORLD, nether, !nether && (sky_dark(A.sim.time) >= 6 || !sky), A.sim.creative);
        sound_rain(nether ? 0 : A.rain_lvl * (30 + sky * 70 / 15) / 100);
        surroundings_frame(x, y, z, sky, nether);       /* 1.7.6 */
    } else {
        static const uint8_t NONE[6] = { 0 };
        sound_music(SM_TITLE, 0, 0, 0);
        sound_rain(0);
        sound_surroundings(NONE);
    }
}

int app_frame(const Input *in, int ms, Canvas *top, Canvas *bot)
{
    int alive = 1, state0 = A.state;
    pad_merge(in);                                      /* 0.9.2: the controller, as keys */
    nav_repeat(ms);
    in = &A.min;
    if (B.on) bench_input(&A.min, ms);                  /* 1.9: the speed test plays by itself */
    A.in = in;
    A.frame++;
    A.frame_ms = ms; A.away = in->away;                 /* 2.0 */
    n_sharp = 0;                                        /* 1.3.2 */
    if (ms > A.worst_run) A.worst_run = ms;
    if (in->ptr_down) {
        if (!A.was_down) { A.press_x = in->ptr_x; A.press_y = in->ptr_y; A.drag_owned = 0; }
        A.last_x = in->ptr_x;
        A.last_y = in->ptr_y;
    }
    A.released = A.was_down && !in->ptr_down;
    if (A.swallow) { A.released = 0; if (!in->ptr_down) A.swallow = 0; }   /* 0.9 */
    if (A.prev_nbtn > 0) {                              /* 0.9.2: the d-pad goes to the nearest area that way */
        int dx = 0, dy = 0;
        if (in->pressed & K_MDOWN) dy = 1;
        else if (in->pressed & K_MUP) dy = -1;
        else if (in->pressed & K_MRIGHT) dx = 1;
        else if (in->pressed & K_MLEFT) dx = -1;
        if (dx || dy) A.focus = A.focus < 0 || A.focus >= A.prev_nbtn || A.focus >= FOCUS_MAX ? 0 : focus_step(A.focus, dx, dy);
    }
    A.nbtn = 0;
    A.focus_slot = -1;
    if (A.rumble_ms > 0) A.rumble_ms -= ms;
    if (A.state != ST_GAME) A.rumble_ms = 0;

    if (in->dropped && A.p.packs && (A.state == ST_PACKS || !A.playing) && is_zip(in->dropped)) pack_dropped(in->dropped);   /* 1.9.7 */
    else if (in->dropped && !A.playing) import_world(in->dropped);

    A.dirty = 3;
    if (A.state != ST_GAME || !A.p.is_ds) {
        memset(top->px, 0, (size_t)top->w * top->h * 2);
        if (bot != top) memset(bot->px, 0, (size_t)bot->w * bot->h * 2);
    }
    {
        int state = A.state;                       /* what this frame shows */
        if (state == ST_GAME) game_frame(in, ms, top, bot);
        else {
            if (!A.playing && state != ST_REPLAYING) pano_frame(ms);   /* 1.2 */
            alive = menu_frame(in, top, bot);
        }
        A.shown_state = state;
    }

    sound_frame();                                  /* 0.9.1 */
    A.prev_nbtn = A.state == state0 ? A.nbtn : 0;   /* 0.9.2: a new screen's areas come next frame */
    memcpy(A.pfrect, A.frect, sizeof(A.pfrect));
    A.was_down = in->ptr_down;
    return alive;
}

/* 1.9.8: asleep. The eyes close on the room, open on the sky from above the land, where the moon, the stars and the
 * clouds race past until the sun comes up, close again and open on the morning. In the Molten Realm there is no sky:
 * they stay shut. The view is up and to the east, where the sun rises */
#define EYES_MS 600
static int sleep_scene(Scene *s, fx32 t)
{
    int at = A.sim.sleeping * 50 + (int)(t * 50 / FX_ONE), end = SLEEP_TICKS * 50, d;
    if (at < EYES_MS || IN_NETHER(fx_floor(A.sim.pl.x))) { s->veil = at >= EYES_MS ? 256 : at * 256 / EYES_MS; return 0; }
    if (A.sky_y == NO_TOP) {                            /* once a night: over the highest land there is around */
        int sy;
        int32_t top = fx_floor(A.sim.pl.y), px = floor_shift(fx_floor(A.sim.pl.x), 4), pz = floor_shift(fx_floor(A.sim.pl.z), 4), dx, dz;
        for (dz = -A.w.radius; dz <= A.w.radius; dz++) for (dx = -A.w.radius; dx <= A.w.radius; dx++) {
            const Column *c = world_column(&A.w, px + dx, pz + dz);
            for (sy = c ? W_SY1(&A.w) - 1 : -1; c && sy >= W_SY0(&A.w) && sy * 16 + 16 > top; sy--)
                if (c->sec[sy]->s.nonair) { top = sy * 16 + 16; break; }
        }
        A.sky_y = top + 4 < CLOUD_Y_OF(&A.w) - 34 ? CLOUD_Y_OF(&A.w) - 34 : top + 4;
    }
    s->ey = FXI(A.sky_y);
    s->yaw = 0x4000; s->pitch = 4600;                   /* east, some 25 degrees up */
    d = at - EYES_MS < end - at ? at - EYES_MS : end - at;
    s->veil = d >= EYES_MS / 2 ? 0 : 256 - d * 256 / (EYES_MS / 2);
    if (s->veil < 0) s->veil = 0;
    return 1;
}

void app_scene(Scene *s)
{
    fx32 t;
    int sky = 0;
    uint32_t now = A.sim.time;
    memset(s, 0, sizeof(*s));
    if (A.state != ST_GAME && pano_app_scene(s)) return;
    t = A.tick_acc * FX_ONE / 50;
    s->draw3d = 1;
    s->w = &A.w;
    s->auto_view = A.p.is_ds && !A.ds_view && A.p.max_radius >= 3;   /* 1.2.4 */
    s->ex = A.px + fx_mul(A.sim.pl.x - A.px, t);
    s->ey = A.py + fx_mul(A.sim.pl.y - A.py, t) + EYE_H;
    s->ez = A.pz + fx_mul(A.sim.pl.z - A.pz, t);
    s->yaw = A.sim.pl.yaw;
    s->pitch = A.sim.pl.pitch;
    if (A.state == ST_DEAD) {                           /* 2.0: where you fell, the eye sinking to the ground */
        int left = A.dead.ms < 600 ? 600 - A.dead.ms : 0;
        s->ex = A.dead.x; s->ez = A.dead.z;
        s->ey = A.dead.y + 1200 + (EYE_H - 1200) * (left * left / 600) / 600;
    }
    if (A.asleep) {                                     /* 1.9.8: the hours glide by between the ticks too */
        uint32_t to = sim_sleep_end(&A.sim);
        int left = SLEEP_TICKS + 1 - A.sim.sleeping;
        sky = sleep_scene(s, t);
        if (to > now && left > 0) now += (uint32_t)((uint64_t)((to - now) / (uint32_t)left) * (uint32_t)t / FX_ONE);
    } else if (A.wake_ms > 0) s->veil = A.wake_ms * 256 / WAKE_MS;
    {
        RayHit r = player_raycast(&A.w, &A.sim.pl);
        s->has_target = r.hit;
        s->tx = r.x; s->ty = r.y; s->tz = r.z;
        memset(s->tbox, 0, 3); memset(s->tbox + 3, 16, 3);
        if (r.hit && BLOCKS[world_get(&A.w, r.x, r.y, r.z)].shape == SHAPE_CHEST) chest_box(chest_pair(&A.w, r.x, r.y, r.z), s->tbox);
        if (r.hit) fx_aim(&A.w, r.x, r.y, r.z);         /* 0.9.6: its bits, if it breaks */
        A.see_cake = r.hit && state_base(world_get(&A.w, r.x, r.y, r.z)) == B_CAKE;   /* 2.0 */
    }
    s->fx = fx_level();                                 /* 0.9.6: the dug block's crack, and the particles */
    if (A.sim.digging && A.sim.dig && A.sim.dig_need) {
        int st = A.sim.dig * CRACK_STAGES / A.sim.dig_need;
        s->crack = 1 + (st >= CRACK_STAGES ? CRACK_STAGES - 1 : st);
        s->crack_x = A.sim.dig_x; s->crack_y = A.sim.dig_y; s->crack_z = A.sim.dig_z;
    }
    if (A.state == ST_DEAD) s->has_target = s->crack = 0;   /* 2.0: those are at home */
    s->ms = (uint32_t)A.ms_total;
    hand_scene(s);                                      /* 1.9.8: what it holds, and where it is */
    swing_scene(s);
    s->view = A.asleep || A.state != ST_GAME || A.spy ? VIEW_OWN : A.cam;
    if (s->view) body_scene(s, &A.sim, A.bob_was + fx_mul(A.bob_walk - A.bob_was, t), A.bob_amp);
    s->underground = !(world_light(&A.w, fx_floor(s->ex), fx_floor(s->ey), fx_floor(s->ez)) >> 4);
    s->in_water = BLOCKS[world_get(&A.w, fx_floor(s->ex), fx_floor(s->ey), fx_floor(s->ez))].liquid;   /* 1 water, 2 lava */
    if (sky) s->underground = s->in_water = 0;
    s->nether = IN_NETHER(fx_floor(s->ex));
    s->dark = s->nether ? -5 : sky_dark(now);    /* 0.7: no sky there, but never pitch black */
    s->rain = s->nether ? 0 : A.rain_lvl;             /* 0.9: the weather, faded */
    s->thunder = s->nether ? 0 : (A.thunder_lvl < s->rain ? A.thunder_lvl : s->rain);
    if (s->rain) {                                      /* as sim_sky_dark, part way while it fades */
        int lit = (11 - s->dark) * 256;
        int b = gen_biome_at(A.w.seed, A.w.gen, fx_floor(s->ex), fx_floor(s->ez));   /* 0.9.5 */
        lit = lit * (1600 - 5 * s->rain) / 1600;
        lit = lit * (1600 - 5 * s->thunder) / 1600;
        s->dark = 11 - (lit + 255) / 256;
        s->fall = biome_dry(b) ? 0 : biome_snowy(b) ? 2 : 1;
    }
    s->bolt = s->nether ? 0 : A.sim.bolt;
    s->bolt_x = A.sim.bolt_x; s->bolt_y = A.sim.bolt_y; s->bolt_z = A.sim.bolt_z;
    s->time = now;                                      /* 0.9.6: the sky */
    s->tick_part = t > FX_ONE - 1 ? FX_ONE - 1 : t < 0 ? 0 : t;
    s->clouds = A.p.is_ds ? A.clouds != 0 : A.clouds;   /* 1.8: the DSi's can be off */
    s->mipmaps = !A.p.is_ds && A.mipmaps;               /* 1.3.2 */
    s->plant_reach = A.p.is_ds ? 0 : A.plants_near ? 10 : 0;   /* 1.9.2; 1.9: the DSi's thin out in the fog */
    s->steady = A.p.is_ds && A.steady;                  /* 1.9.3 */
    s->frame_ms = frame_least();                        /* 1.9.4 */
    s->calm = A.p.is_ds && A.calm;                      /* 1.9.5 */
    s->drops = A.sim.drop;
    s->mobs = A.sim.mob;
    s->poses = pose_all();                              /* 1.9.8 */
    s->arrows = A.sim.arrow;
    s->falls = A.sim.fall;
    s->ents = A.sim.ent;
    if (++decor_age >= DECOR_EVERY) decor_find();     /* 1.9 */
    s->decor = decor_full ? NULL : decor_idx; s->ndecor = decor_n;
    {
        static NoteFx notes[NOTE_SHOW];             /* 0.9 */
        s->nnotes = notes_shown(notes);
        s->notes = notes;
    }
    s->fov = A.p.is_ds ? (A.spy ? 10 : A.zoom_on ? 20 : 70) : A.zoomed ? (A.fov / 4 < 10 ? 10 : A.fov / 4) : A.fov;   /* 0.7.5: zoom */
    if (A.spy && !A.p.is_ds) s->fov = 10;              /* 1.3: a spyglass (the Zoom key gives a quarter of the view) */
    if (!A.p.is_ds && !A.zoomed) s->fov += s->fov * A.fov_kick / 1000;   /* 0.9.4: up to a tenth wider while sprinting */
    if (A.sneak_now && !s->view) s->ey -= 328;   /* 0.9.4: the eye dips 0.08 while sneaking, as in Beta */
    if (A.bobbing && A.bob_amp && !A.asleep && !s->view) {                       /* 0.9.4: view bobbing, Beta's: a step's dip and a sway side to side */
        fx32 walk = A.bob_was + fx_mul(A.bob_walk - A.bob_was, t), amp = A.bob_amp;
        uint16_t ph = (uint16_t)(fx_mul(walk, 2458) * 8);   /* 0.6 of the way walked; half a turn a block */
        fx32 sw = fx_mul(fx_mul(fx_sin(ph), 205), amp), dip = fx_mul(fx_mul(fx_cos(ph), 410), amp);
        s->ex -= fx_mul(sw, fx_cos(s->yaw));             /* along the right hand: (-cos, sin) */
        s->ez += fx_mul(sw, fx_sin(s->yaw));
        s->ey -= dip < 0 ? -dip : dip;
    }
    s->bright = A.bright;
    s->show_hand = A.hand && !A.asleep && !s->view;
    if (A.asleep) { s->has_target = 0; s->crack = 0; }
    if (A.state != ST_GAME) { s->show_hand = s->has_target = 0; s->veil = MENU_VEIL; }   /* 1.2: a menu lies over the world */
    if (A.state == ST_DEAD) s->veil = A.dead.ms > 900 ? 120 : A.dead.ms * 120 / 900;   /* 2.0: and darkens */
    world_cull(&A.w, fx_floor(s->ex), fx_floor(s->ey), fx_floor(s->ez));   /* 0.7.5: skip what solid ground hides */
}

int app_wants_mouse(void) { return A.state == ST_GAME; }
int app_rumble(void) { return A.pad_rumble && A.rumble_ms > 0 && A.state == ST_GAME ? A.rumble_lvl : 0; }
int app_focus(void) { return A.focus; }
int app_focus_slot(void) { return A.focus_slot; }
int app_dirty(void) { return A.dirty; }
Sim *app_sim(void) { return &A.sim; }
const Stats *app_stats(int all) { return all ? &A.stats_all : &A.stats; }   /* 0.9.7 */
const MapData *app_held_map(void) { return held_map(); }
const char *app_message(void) { return A.state == ST_MESSAGE ? A.msg[0] : NULL; }
const char *app_toast(void) { return A.toast_ms > 0 ? A.toast : NULL; }
int app_text_clipped(const char **last) { if (last) *last = clip_last; return clip_n; }

void app_set_fps(int fps, int quads)
{
    A.fps = fps; A.quads = quads; A.worst = A.worst_run; A.worst_run = 0;
}

/* ---------------------------------------------------------------- 0.8.3: sign writing and the fishing line for the DSi */
void sign_font(uint16_t px[SIGN_FONT_W * SIGN_FONT_H])
{
    int g, r, b;
    memset(px, 0, SIGN_FONT_W * SIGN_FONT_H * sizeof(px[0]));
    for (g = 0; g < 95; g++) for (r = 0; r < 10; r++) for (b = 0; b < 6; b++)
        if (FONT6X10[g][r] & (0x20 >> b)) px[((g / 16) * 10 + r) * SIGN_FONT_W + (g % 16) * 8 + b] = COL(31, 31, 31);
}

void sign_font_uv(int g, int *u, int *v)
{
    if (g < 0 || g >= 95) g = 0;
    *u = (g % 16) * 8;
    *v = (g / 16) * 10;
}

static int sign_written(const BlockEnt *e)
{
    int ln;
    for (ln = 0; ln < SIGN_LINES; ln++) if (sign_line(e, ln, NULL)) return 1;
    return 0;
}

int sign_nearest(const Scene *s, const Frustum *view, int range, int most, int out[])
{
    int32_t dist[16], lim;
    int k, j, n = 0;
    if (!s->ents || !s->w || most <= 0 || range <= 0) return 0;
    if (most > 16) most = 16;
    if (range > 30) range = 30;
    lim = (FXI(range) >> 6) * (FXI(range) >> 6);
    for (k = 0; k < (s->decor ? s->ndecor : ENT_MAX); k++) {
        int i = s->decor ? s->decor[k] : k;
        const BlockEnt *e = &s->ents[i];
        fx32 dx, dy, dz;
        int32_t ax, ay, az, d;
        if (e->kind != ENT_SIGN || !sign_written(e)) continue;
        dx = FXI(e->x) + FX_ONE / 2 - s->ex;
        dy = FXI(e->y) + FX_ONE / 2 - s->ey;
        dz = FXI(e->z) + FX_ONE / 2 - s->ez;
        ax = dx < 0 ? -dx : dx; ay = dy < 0 ? -dy : dy; az = dz < 0 ? -dz : dz;
        if (ax > FXI(range) || ay > FXI(range) || az > FXI(range)) continue;
        d = (ax >> 6) * (ax >> 6) + (ay >> 6) * (ay >> 6) + (az >> 6) * (az >> 6);
        if (d > lim) continue;
        if (sign_facing(world_get(s->w, e->x, e->y, e->z), NULL) < 0) continue;   /* its block is gone or not loaded */
        if (!world_point_seen(s->w, e->x, e->y, e->z)) continue;
        if (view && !view_in(view, dx, dy, dz, FX_ONE)) continue;
        if (n == most && d >= dist[n - 1]) continue;
        j = n < most ? n++ : n - 1;
        for (; j > 0 && dist[j - 1] > d; j--) { dist[j] = dist[j - 1]; out[j] = out[j - 1]; }
        dist[j] = d;
        out[j] = i;
    }
    return n;
}

int sign_face(bid_t id, const BlockEnt *e, fx32 lift, SignFace *f)
{
    static const signed char F[4][2] = { { 0, 1 }, { 0, -1 }, { 1, 0 }, { -1, 0 } };   /* x, z: south, north, east, west */
    int wall = 0, d = sign_facing(id, &wall), rot = sign_rot16(id);
    fx32 out, fx_ = F[d < 0 ? 0 : d][0] * FX_ONE, fz_ = F[d < 0 ? 0 : d][1] * FX_ONE;
    if (d < 0 || !e || !f) return 0;
    if (!wall && (rot & 3)) { fx_ = -fx_sin((uint16_t)(rot * 4096)); fz_ = fx_cos((uint16_t)(rot * 4096)); }   /* 0.9.7: turned */
    out = lift - (wall ? FX_ONE / 4 : 0);            /* a wall sign's board sits a quarter block out from the wall */
    f->x = FXI(e->x) + FX_ONE / 2 + fx_mul(fx_, out);
    f->y = FXI(e->y) + (wall ? FX_ONE / 2 : FX_ONE * 3 / 4);
    f->z = FXI(e->z) + FX_ONE / 2 + fx_mul(fz_, out);
    f->rx = F[d][1];                                 /* to the right, for someone reading it (as on PC) */
    f->rz = -F[d][0];
    f->ux = fz_; f->uz = -fx_;                       /* 0.9.7: the same, exactly, for a sign turned between the four */
    return 1;
}

int sign_glyphs(const BlockEnt *e, SignGlyph out[SIGN_CHARS])
{
    int ln, k, n = 0;
    for (ln = 0; ln < SIGN_LINES; ln++) {
        char t[SIGN_COLS + 1];
        int len = sign_line(e, ln, t);
        for (k = 0; k < len; k++) {
            int g = (unsigned char)t[k] - 32;
            if (g <= 0 || g >= 95) continue;
            out[n].x = (int16_t)(-len * SIGN_GLYPH_W / 2 + k * SIGN_GLYPH_W);
            out[n].y = (int16_t)((1 - ln) * SIGN_GLYPH_H);   /* four lines, centred on the middle of the board */
            out[n].g = (uint8_t)g;
            n++;
        }
    }
    return n;
}

int rod_line(const Scene *s, const Arrow *a, const fx32 tip[3], fx32 q[4][3])
{
    const fx32 NEAR = 700, FAR = FXI(30);            /* in front of the DSi's near plane (0.15 block); in v16 range */
    const int hw = s->fov < 70 ? 6 : 22;             /* 0.75 pixel, per block of depth over 4096: 192 rows over 70 (or 20) degrees */
    fx32 sy, cy, sp, cp, rx, ry, rz, flat, b[3], da, db, wa, wb;
    int64_t dx, dy, ax, ay, len, px, py;
    int k;
    if (!a || !a->age || a->from != ARROW_BOBBER) return 0;
    rx = a->x - s->ex;
    ry = a->y - s->ey + 492 - (BOBBER_BITING(a) ? 480 : 0);   /* the bobber's top; it ducks on a bite */
    rz = a->z - s->ez;
    if (rx > FAR || -rx > FAR || ry > FAR || -ry > FAR || rz > FAR || -rz > FAR) return 0;
    sy = fx_sin(s->yaw); cy = fx_cos(s->yaw);
    sp = fx_sin((uint16_t)s->pitch); cp = fx_cos((uint16_t)s->pitch);
    flat = fx_mul(rx, sy) + fx_mul(rz, cy);          /* the same axes as view_in */
    b[0] = fx_mul(rz, sy) - fx_mul(rx, cy);
    b[1] = fx_mul(ry, cp) - fx_mul(flat, sp);
    b[2] = -(fx_mul(flat, cp) + fx_mul(ry, sp));
    da = -tip[2];
    db = -b[2];
    if (da < NEAR) return 0;
    if (db < NEAR) {                                 /* the bobber is behind the eye: cut the line short */
        int64_t t = (int64_t)(da - NEAR) * FX_ONE / (da - db);
        for (k = 0; k < 3; k++) b[k] = tip[k] + (fx32)((int64_t)(b[k] - tip[k]) * t / FX_ONE);
        db = -b[2];
        if (db < NEAR) db = NEAR;
    }
    for (k = 0; k < 3; k++) if (b[k] > FAR || -b[k] > FAR) return 0;
    /* across the line on screen, so it shows as a strip whatever way it runs */
    dx = (int64_t)b[0] * FX_ONE / db - (int64_t)tip[0] * FX_ONE / da;
    dy = (int64_t)b[1] * FX_ONE / db - (int64_t)tip[1] * FX_ONE / da;
    ax = dx < 0 ? -dx : dx;
    ay = dy < 0 ? -dy : dy;
    len = ax > ay ? ax + ay * 3 / 8 : ay + ax * 3 / 8;   /* near enough the length, without a square root */
    if (len == 0) { px = FX_ONE; py = 0; }
    else { px = -dy * FX_ONE / len; py = dx * FX_ONE / len; }
    wa = (fx32)((int64_t)hw * da / FX_ONE);
    wb = (fx32)((int64_t)hw * db / FX_ONE);
    if (wa < 1) wa = 1;
    if (wb < 1) wb = 1;
    for (k = 0; k < 2; k++) {
        int64_t p = k ? py : px;
        fx32 oa = (fx32)(p * wa / FX_ONE), ob = (fx32)(p * wb / FX_ONE);
        q[0][k] = tip[k] - oa;
        q[1][k] = tip[k] + oa;
        q[2][k] = b[k] + ob;
        q[3][k] = b[k] - ob;
    }
    q[0][2] = q[1][2] = tip[2];
    q[2][2] = q[3][2] = b[2];
    return 1;
}

/* ---------------------------------------------------------------- 0.9: weather looks for both platforms */
static uint32_t wmix(uint32_t h) { h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15; return h; }

/* each drop keeps its own place in the world, repeating every 18 blocks, so they stay put as the player walks */
int weather_quads(const Scene *s, int most, fx32 q[][4][3])
{
    const fx32 SPAN = FXI(18), R = FXI(9);
    fx32 rx = -fx_cos(s->yaw), rz = fx_sin(s->yaw);   /* the viewer's right, along the ground */
    fx32 hw = s->fall == 2 ? 200 : 64, hh = s->fall == 2 ? 200 : 2048;   /* a flake 0.1 block, a streak 1/32 by 1 */
    uint32_t speed = s->fall == 2 ? 8 : 49;          /* 1/4096 blocks a ms: snow 2 blocks a second, rain 12 */
    int i, n = 0, count = most * s->rain / 100;
    if (!s->w || !s->fall || s->nether || s->underground) return 0;
    for (i = 0; i < count; i++) {
        uint32_t h = wmix((uint32_t)i * 0x9E3779B1u + 0x5A17u), g = wmix(h ^ 0x68E31DA4u);
        fx32 x = (fx32)(((int64_t)(h & 0xFFFF) * SPAN >> 16) - s->ex % SPAN), z = (fx32)(((int64_t)(g & 0xFFFF) * SPAN >> 16) - s->ez % SPAN);
        fx32 y = R - (fx32)((s->ms * speed + (h >> 16) * 97u) % (uint32_t)SPAN);
        int k;
        x = ((x % SPAN) + SPAN) % SPAN - R;
        z = ((z % SPAN) + SPAN) % SPAN - R;
        if (s->fall == 2) {                              /* snow drifts a little from side to side */
            x += fx_sin((uint16_t)(s->ms * 9 + (g >> 16))) / 4;
            z += fx_cos((uint16_t)(s->ms * 7 + (g & 0xFFFF))) / 4;
        }
        if ((world_light(s->w, fx_floor(s->ex + x), fx_floor(s->ey + y), fx_floor(s->ez + z)) >> 4) < 15) continue;   /* a roof over it */
        for (k = 0; k < 4; k++) {
            fx32 side = (k == 0 || k == 3) ? -hw : hw, up = k < 2 ? -hh : hh;
            q[n][k][0] = x + fx_mul(rx, side);
            q[n][k][1] = y + up;
            q[n][k][2] = z + fx_mul(rz, side);
        }
        n++;
    }
    return n;
}

int bolt_quads(const Scene *s, fx32 q[BOLT_SEGS][4][3])
{
    fx32 rx = -fx_cos(s->yaw), rz = fx_sin(s->yaw), hw = 300, x = 0, z = 0, y = 0;
    uint32_t h = wmix((uint32_t)s->bolt_x * 0x9E3779B1u ^ (uint32_t)s->bolt_z * 0x85EBCA77u ^ (uint32_t)s->bolt_y);
    int k;
    if (s->bolt < 6 || s->nether) return 0;          /* the bolt shows for the first 0.35 s, the flash a little longer */
    for (k = 0; k < BOLT_SEGS; k++) {
        fx32 nx = k == BOLT_SEGS - 1 ? x : x + (fx32)((h >> (k * 5)) & 15) * 300 - 2250;
        fx32 nz = k == BOLT_SEGS - 1 ? z : z + (fx32)((h >> (k * 5 + 2)) & 15) * 300 - 2250, ny = y + FXI(8);
        q[k][0][0] = x - fx_mul(rx, hw); q[k][0][1] = y;  q[k][0][2] = z - fx_mul(rz, hw);
        q[k][1][0] = x + fx_mul(rx, hw); q[k][1][1] = y;  q[k][1][2] = z + fx_mul(rz, hw);
        q[k][2][0] = nx + fx_mul(rx, hw); q[k][2][1] = ny; q[k][2][2] = nz + fx_mul(rz, hw);
        q[k][3][0] = nx - fx_mul(rx, hw); q[k][3][1] = ny; q[k][3][2] = nz - fx_mul(rz, hw);
        x = nx; y = ny; z = nz;
    }
    return BOLT_SEGS;
}

int weather_flash(const Scene *s)
{
    static const uint8_t FLASH[13] = { 0, 5, 10, 20, 35, 20, 10, 30, 60, 40, 70, 90, 100 };   /* a flicker, brightest first */
    return s->nether || s->bolt <= 0 ? 0 : FLASH[s->bolt > 12 ? 12 : s->bolt];
}

/* as Beta: rain greys the sky toward 60% of its brightness, a storm toward 20%; a strike lights it */
void weather_sky(const Scene *s, int c[3], int max)
{
    int k, lum = (c[0] * 30 + c[1] * 59 + c[2] * 11) / 100, f;
    if (s->rain) for (k = 0, f = 75 * s->rain / 100; k < 3; k++) c[k] = (c[k] * (100 - f) + lum * 6 / 10 * f) / 100;
    lum = (c[0] * 30 + c[1] * 59 + c[2] * 11) / 100;
    if (s->thunder) for (k = 0, f = 75 * s->thunder / 100; k < 3; k++) c[k] = (c[k] * (100 - f) + lum * 2 / 10 * f) / 100;
    if ((f = weather_flash(s)) != 0) for (k = 0; k < 3; k++) c[k] += (max - c[k]) * f * 7 / 1000;   /* up to 70% of the way to white */
}

/* ---------------------------------------------------------------- 0.9.6: the sky
 * Our own colours and shapes: a deep blue overhead fading to a pale horizon by day, near black at night; a band of
 * sunrise or sunset colour low toward the sun, yellow while it is up, orange as it touches the horizon, red after;
 * a square sun and moon; a few hundred stars; a layer of white clouds 12 blocks a cell, drifting east */
static int sky_mix(int a, int b, int f) { return a + (((b - a) * f) >> 8); }   /* f 0..256 */

/* how lit the sky is, 0 night .. 256 day: sky_dark's curve, without its steps */
static int sky_light(int32_t t16)
{
    if (t16 < 12000 * 16) return 256;
    if (t16 < 13800 * 16) return 256 - (t16 - 12000 * 16) * 256 / (1800 * 16);
    if (t16 < 22200 * 16) return 0;
    return (t16 - 22200 * 16) * 256 / (1800 * 16);
}

void sky_look(const Scene *s, SkyLook *k)
{
    static const int ZEN[2][3] = { { 4, 6, 16 }, { 104, 150, 238 } }, HOR[2][3] = { { 10, 13, 28 }, { 162, 196, 244 } };
    static const int CLOUD[2][3] = { { 30, 34, 48 }, { 255, 255, 255 } };
    int32_t t16;
    int L, e, d, i, clear, fade, look;
    memset(k, 0, sizeof(*k));
    if (s->nether || s->underground || s->in_water) return;
    k->show = 1;
    t16 = (int32_t)(s->time % DAY_TICKS) * 16 + ((s->tick_part >> 8) & 15);   /* 16ths of a tick */
    k->angle = (uint16_t)(((uint32_t)t16 * 699u) >> 12);            /* 65536 a day (699 / 4096 is 65536 / 384000) */
    k->sun[0] = fx_cos(k->angle); k->sun[1] = fx_sin(k->angle); k->sun[2] = 0;
    L = sky_light(t16);
    for (i = 0; i < 3; i++) {
        k->zenith[i] = sky_mix(ZEN[0][i], ZEN[1][i], L);
        k->horizon[i] = sky_mix(HOR[0][i], HOR[1][i], L);
        k->cloud[i] = sky_mix(CLOUD[0][i], CLOUD[1][i], L);
    }
    clear = 100 - (s->rain < 0 ? 0 : s->rain > 100 ? 100 : s->rain);
    /* the glow: strongest as the sun touches the horizon, gone 0.4 above or below it */
    e = k->sun[1];
    d = e + 82;
    if (d > -1638 && d < 1638) {
        int f = d * 256 / 1638, one = 256 - f * f / 256;
        static const int UP[3] = { 255, 198, 108 }, MID[3] = { 250, 128, 58 }, LOW[3] = { 190, 66, 84 };
        k->glow_a = one * one / 256 * clear / 100;
        if (k->glow_a > 255) k->glow_a = 255;
        f = e * 256 / 1638;
        for (i = 0; i < 3; i++) k->glow[i] = f >= 0 ? sky_mix(MID[i], UP[i], f > 256 ? 256 : f) : sky_mix(MID[i], LOW[i], -f > 256 ? 256 : -f);
    }
    k->glow_x = k->sun[0] >= 0 ? 1 : -1;
    weather_sky(s, k->zenith, 255);
    weather_sky(s, k->horizon, 255);
    for (i = 0; i < 3; i++) k->cloud[i] = sky_mix(k->cloud[i], k->glow[i], k->glow_a * 90 / 256);   /* lit from below at dusk */
    weather_sky(s, k->cloud, 255);
    k->cloud_a = 204;
    /* the fog takes the glow when you look toward it, as the horizon behind it does */
    look = fx_sin(s->yaw) * k->glow_x;                  /* the eye's way along x: forward is (sin yaw, cos yaw) */
    look = look > 0 ? look * look / 4096 : 0;
    fade = k->glow_a * (look >> 4) / 256 * 150 / 256;
    for (i = 0; i < 3; i++) k->fog[i] = sky_mix(k->horizon[i], k->glow[i], fade);
    /* the sun and moon sink out of sight just under the horizon; stars come out once the sun is well down */
    fade = (e + 490) * 255 / 490;
    k->sun_a = (fade < 0 ? 0 : fade > 255 ? 255 : fade) * clear / 100;
    fade = (490 - e) * 255 / 490;
    k->moon_a = (fade < 0 ? 0 : fade > 255 ? 255 : fade) * clear / 100;
    fade = (-e - 400) * 255 / 1200;
    k->star_a = (fade < 0 ? 0 : fade > 255 ? 255 : fade) * clear / 100 * clear / 100;
}

/* the dome's rings: sine and cosine of -12, 0, 10, 25, 50 and 90 degrees, how far toward the zenith colour, how much glow */
#define SKY_RINGS 6
static const int16_t RING_S[SKY_RINGS] = { -852, 0, 711, 1731, 3138, 4096 }, RING_C[SKY_RINGS] = { 4006, 4096, 4034, 3712, 2633, 0 };
static const int16_t RING_ZEN[SKY_RINGS] = { 0, 0, 96, 176, 236, 256 }, RING_GLOW[SKY_RINGS] = { 0, 256, 150, 0, 0, 0 };

int sky_dome(const SkyLook *k, int segs, int band_only, fx32 r, int most, SkyVert q[][4])
{
    int n = 0, sg, rg, top = band_only ? 3 : SKY_RINGS - 1;
    if (!k->show || segs < 4 || (band_only && !k->glow_a)) return 0;
    for (sg = 0; sg < segs; sg++) {
        uint16_t az[2];
        fx32 ca[2], sa[2];
        int aw[2], j;
        az[0] = (uint16_t)(sg * 65536 / segs); az[1] = (uint16_t)((sg + 1) * 65536 / segs);
        for (j = 0; j < 2; j++) {
            fx32 c;
            ca[j] = fx_cos(az[j]); sa[j] = fx_sin(az[j]);
            c = ca[j] * k->glow_x;                      /* how much this way faces the glow's side */
            aw[j] = c > 0 ? (int)(c * c / 4096) : 0;
        }
        if (band_only && !aw[0] && !aw[1]) continue;
        for (rg = 0; rg < top && n < most; rg++) {
            int v;
            for (v = 0; v < 4; v++) {
                int a = v == 1 || v == 2, ring = rg + (v >= 2), ch;
                int w = k->glow_a * (aw[a] >> 4) / 256 * RING_GLOW[ring] / 256;   /* 0..255 */
                SkyVert *o = &q[n][v];
                o->p[0] = ((ca[a] * RING_C[ring] >> 12) * (r >> 4)) >> 8;   /* 32 bits, for r up to 128 blocks */
                o->p[1] = (RING_S[ring] * (r >> 4)) >> 8;
                o->p[2] = ((sa[a] * RING_C[ring] >> 12) * (r >> 4)) >> 8;
                for (ch = 0; ch < 3; ch++) {            /* the lowest ring and the DSi's band sit on the clear colour */
                    int base = band_only || !ring ? k->fog[ch] : sky_mix(k->horizon[ch], k->zenith[ch], RING_ZEN[ring]);
                    o->c[ch] = (uint8_t)sky_mix(base, k->glow[ch], w);
                }
            }
            n++;
        }
    }
    return n;
}

int sky_body(const SkyLook *k, int moon, fx32 r, fx32 q[4][3])
{
    fx32 c[3], v[3], h = r * (moon ? 26 : 36) / 256;   /* about 16 degrees across for the sun, 12 for the moon */
    int i, sx = moon ? -1 : 1;
    if (!k->show || !(moon ? k->moon_a : k->sun_a)) return 0;
    for (i = 0; i < 3; i++) c[i] = fx_mul(k->sun[i] * sx, r);
    v[0] = -k->sun[1] * sx; v[1] = k->sun[0] * sx; v[2] = 0;   /* up the sky along its path; z is across it */
    for (i = 0; i < 4; i++) {
        fx32 a = (i == 1 || i == 2) ? h : -h, b = i >= 2 ? h : -h;
        q[i][0] = c[0] + fx_mul(v[0], b);
        q[i][1] = c[1] + fx_mul(v[1], b);
        q[i][2] = c[2] + a;
    }
    return 1;
}

/* the stars' places, made once: a direction and two sideways directions each (1/4096), and a size 0..15 */
#define STAR_TABLE 800
static int16_t star_v[STAR_TABLE][3][3];
static uint8_t star_size[STAR_TABLE];
static int star_ready;

static uint32_t sky_hash(uint32_t a)
{
    a ^= a >> 16; a *= 0x7FEB352Du; a ^= a >> 15; a *= 0x846CA68Bu; a ^= a >> 16;
    return a;
}

static int32_t sky_isqrt(int32_t v)
{
    int32_t r = 0, b = 1 << 30;
    if (v <= 0) return 0;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return r;
}

static void stars_make(void)
{
    int i;
    for (i = 0; i < STAR_TABLE; i++) {
        uint32_t h = sky_hash(0x57A20000u + (uint32_t)i);
        int32_t z = (int32_t)(h & 8191) - 4096, rxy = sky_isqrt(4096 * 4096 - z * z), xy;
        uint16_t ph = (uint16_t)(h >> 13);
        int32_t x = (int32_t)(fx_cos(ph) * rxy / 4096), y = (int32_t)(fx_sin(ph) * rxy / 4096);
        int32_t t[3], u[3];
        star_v[i][0][0] = (int16_t)x; star_v[i][0][1] = (int16_t)y; star_v[i][0][2] = (int16_t)z;
        /* sideways: along the sky's turning (-y, x, 0), and across it, d x t */
        xy = sky_isqrt(x * x + y * y);
        if (xy < 64) { t[0] = 4096; t[1] = 0; t[2] = 0; }
        else { t[0] = -y * 4096 / xy; t[1] = x * 4096 / xy; t[2] = 0; }
        u[0] = (y * t[2] - z * t[1]) / 4096; u[1] = (z * t[0] - x * t[2]) / 4096; u[2] = (x * t[1] - y * t[0]) / 4096;
        star_v[i][1][0] = (int16_t)t[0]; star_v[i][1][1] = (int16_t)t[1]; star_v[i][1][2] = (int16_t)t[2];
        star_v[i][2][0] = (int16_t)u[0]; star_v[i][2][1] = (int16_t)u[1]; star_v[i][2][2] = (int16_t)u[2];
        star_size[i] = (uint8_t)((h >> 29) * 2 + (h & 1));
    }
    star_ready = 1;
}

int sky_stars(const SkyLook *k, int most, fx32 r, fx32 half, fx32 q[][4][3])
{
    fx32 ca, sa;
    int i, n = 0;
    if (!k->show || !k->star_a || most <= 0) return 0;
    if (!star_ready) stars_make();
    ca = fx_cos(k->angle); sa = fx_sin(k->angle);
    for (i = 0; i < STAR_TABLE && n < most; i++) {
        int32_t d[3][3], j, x = star_v[i][0][0], y = star_v[i][0][1], c;
        fx32 hs;
        if (((x * sa + y * ca) >> 12) < 200) continue;  /* under or right on the horizon */
        hs = half + half * star_size[i] / 15;
        for (j = 0; j < 3; j++) {                       /* turned with the sun, about the z axis */
            x = star_v[i][j][0]; y = star_v[i][j][1];
            d[j][0] = (x * ca - y * sa) >> 12;
            d[j][1] = (x * sa + y * ca) >> 12;
            d[j][2] = star_v[i][j][2];
        }
        /* in 32 bits (the DSi's fx_mul is a library call): |d| <= 4096 and r up to 128 blocks fit as d * (r / 16) */
        for (c = 0; c < 3; c++) {
            fx32 mid = (d[0][c] * (r >> 4)) >> 8, s1 = (d[1][c] * hs) >> 12, s2 = (d[2][c] * hs) >> 12;
            q[n][0][c] = mid - s1 - s2; q[n][1][c] = mid + s1 - s2;
            q[n][2][c] = mid + s1 + s2; q[n][3][c] = mid - s1 + s2;
        }
        n++;
    }
    return n;
}

void sky_texture(int moon, uint16_t px[256])
{
    int x, y;
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        int ex = x < 8 ? 7 - x : x - 8, ey = y < 8 ? 7 - y : y - 8, rim = ex > ey ? ex : ey, r, g, b;
        uint32_t h = sky_hash((uint32_t)(moon * 256 + y * 16 + x) + 0x5C0D0000u);
        if (!moon) {                                    /* a hot white middle, yellow toward its square edge */
            static const uint8_t R[8][3] = { { 255, 255, 236 }, { 255, 254, 226 }, { 255, 250, 210 }, { 255, 244, 186 },
                                             { 255, 236, 160 }, { 255, 224, 128 }, { 254, 208, 98 }, { 246, 186, 72 } };
            r = R[rim][0]; g = R[rim][1]; b = R[rim][2];
            if (rim >= 3 && rim <= 5 && (h & 7) == 0) { g = g + 12 > 255 ? 255 : g + 12; b = b + 20 > 255 ? 255 : b + 20; }
        } else {                                        /* pale grey, darker seas and a few pits, a dim edge */
            int sea = ((x - 5) * (x - 5) + (y - 6) * (y - 6) < 9) || ((x - 10) * (x - 10) + (y - 10) * (y - 10) < 6)
                   || ((x - 11) * (x - 11) + (y - 4) * (y - 4) < 3);
            int v = rim == 7 ? 168 : sea ? 172 : 214;
            if ((h & 15) == 0 && rim < 7) v -= 26;
            else if ((h & 15) == 1 && !sea) v += 14;
            r = v; g = v + 2; b = v + 14 > 255 ? 255 : v + 14;
        }
        px[y * 16 + x] = (uint16_t)(0x8000 | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3));
    }
}

/* the cloud map: 64 x 64 cells, wrapping, made once from smoothed value noise (ours) */
static uint8_t cloud_map[64][64];
static int cloud_ready;

static int cloud_noise(int x, int z, int step, uint32_t salt)
{
    int x0 = x / step, z0 = z / step, fx = (x % step) * 256 / step, fz = (z % step) * 256 / step, n = 64 / step;
    int a = sky_hash(salt + (uint32_t)((x0 % n) + (z0 % n) * 64)) & 255, b = sky_hash(salt + (uint32_t)(((x0 + 1) % n) + (z0 % n) * 64)) & 255;
    int c = sky_hash(salt + (uint32_t)((x0 % n) + ((z0 + 1) % n) * 64)) & 255, d = sky_hash(salt + (uint32_t)(((x0 + 1) % n) + ((z0 + 1) % n) * 64)) & 255;
    fx = fx * fx * (768 - 2 * fx) >> 16;                /* smoothstep */
    fz = fz * fz * (768 - 2 * fz) >> 16;
    return sky_mix(sky_mix(a, b, fx), sky_mix(c, d, fx), fz);
}

static void clouds_make(void)
{
    int x, z;
    for (z = 0; z < 64; z++) for (x = 0; x < 64; x++) {
        int v = cloud_noise(x, z, 16, 0xC10D0000u) * 5 + cloud_noise(x, z, 8, 0xC10E0000u) * 3 + cloud_noise(x, z, 4, 0xC10F0000u) * 2
              + cloud_noise(x, z, 2, 0xC1100000u) * 2;  /* the last for ragged edges */
        cloud_map[z][x] = (uint8_t)(v / 12 > 133);
    }
    cloud_ready = 1;
}

static int32_t floor_div(int32_t a, int32_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

int cloud_at(fx32 x, fx32 z, uint32_t time)
{
    if (!cloud_ready) clouds_make();
    return cloud_map[floor_div(z, CLOUD_CELL * FX_ONE) & 63][floor_div(x - (fx32)((time % 25600u) * 12288u / 100u), CLOUD_CELL * FX_ONE) & 63];
}

int cloud_boxes(const Scene *s, int range, int merge, int most, CloudBox out[])
{
    const int32_t CELL = CLOUD_CELL * FX_ONE;
    fx32 drift, pu, ru, rz, y0;
    int32_t bi, bj, i, j, lo, hi;
    int n = 0;
    if (s->nether || range <= 0 || most <= 0) return 0;
    if (!cloud_ready) clouds_make();
    /* 0.03 blocks a tick, as Beta's: 768 blocks (the map once round) every 25,600 ticks */
    drift = (fx32)(((s->time + s->cloud_add) % 25600u) * 12288u / 100u) + (fx32)((s->tick_part & 4095) * 123 >> 12);
    pu = s->ex - drift;
    bi = floor_div(pu, CELL); bj = floor_div(s->ez, CELL);
    ru = pu - bi * CELL; rz = s->ez - bj * CELL;            /* the eye inside its cell */
    lo = -(range / CLOUD_CELL) - 1; hi = range / CLOUD_CELL + 1;
    y0 = FXI(CLOUD_Y_OF(s->w)) - s->ey;
    for (j = lo; j <= hi && n < most; j++) {
        int32_t dz = (j * CLOUD_CELL + CLOUD_CELL / 2) - fx_floor(rz), run = -1000;
        for (i = lo; i <= hi + 1 && n < most; i++) {
            int32_t dx = (i * CLOUD_CELL + CLOUD_CELL / 2) - fx_floor(ru);
            int on = i <= hi && dx * dx + dz * dz <= range * range && cloud_map[(bj + j) & 63][(bi + i) & 63];
            if (merge) {
                if (on && run == -1000) run = i;
                if ((!on || i == hi) && run != -1000) {
                    int32_t end = on ? i + 1 : i;
                    CloudBox *b = &out[n++];
                    b->x0 = run * CELL - ru; b->x1 = end * CELL - ru;
                    b->z0 = j * CELL - rz; b->z1 = b->z0 + CELL;
                    b->y0 = y0; b->y1 = y0 + FXI(CLOUD_H);
                    b->open = 15;
                    run = -1000;
                }
            } else if (on) {
                CloudBox *b = &out[n++];
                int32_t gi = bi + i, gj = bj + j;
                b->x0 = i * CELL - ru; b->x1 = b->x0 + CELL;
                b->z0 = j * CELL - rz; b->z1 = b->z0 + CELL;
                b->y0 = y0; b->y1 = y0 + FXI(CLOUD_H);
                b->open = (uint8_t)((cloud_map[gj & 63][(gi - 1) & 63] ? 0 : 1) | (cloud_map[gj & 63][(gi + 1) & 63] ? 0 : 2)
                                    | (cloud_map[(gj - 1) & 63][gi & 63] ? 0 : 4) | (cloud_map[(gj + 1) & 63][gi & 63] ? 0 : 8));
            }
        }
    }
    return n;
}
