/* Voxel-X. Everything both platforms share above the core: menus, HUD, game loop, world
 * management. Platforms supply input and two canvases, and draw the 3D scene.
 * SPDX-License-Identifier: MIT */
#ifndef OV_APP_H
#define OV_APP_H
#include "../core/core.h"
#include "../core/skin.h"

#define YOU_IN(s) ((s)->who[0])           /* 2.0.1: of the players in a world, the one at this screen */

#define COL(r, g, b) ((uint16_t)(0x8000 | ((b) << 10) | ((g) << 5) | (r)))   /* 0..31 */

/* RGB555 pixels, bit 15 = opaque */
typedef struct { uint16_t *px; int w, h; } Canvas;

enum {
    K_UP = 1 << 0, K_DOWN = 1 << 1, K_LEFT = 1 << 2, K_RIGHT = 1 << 3,
    K_JUMP = 1 << 4, K_SNEAK = 1 << 5, K_BREAK = 1 << 6, K_PLACE = 1 << 7,
    K_PAUSE = 1 << 8, K_NEXT = 1 << 9, K_PREV = 1 << 10, K_FLY = 1 << 11,
    K_CRAFT = 1 << 12, K_OK = 1 << 13, K_BACK = 1 << 14,
    K_MUP = 1 << 15, K_MDOWN = 1 << 16,
    K_ZOOM = 1 << 17,                 /* 0.7.5: held to zoom (PC: C) */
    K_MLEFT = 1 << 18, K_MRIGHT = 1 << 19,   /* 0.9.2: menu focus left and right (arrows, the d-pad) */
    K_DROP = 1 << 20,                 /* 0.9.2: throw the held stack (a controller's X) */
    K_PICK = 1 << 21,                 /* 0.9.4: pick the aimed block (PC: the middle button while it is bound to nothing) */
    K_VIEW = 1 << 23,                 /* 1.9.8: the camera behind you, before you, and back (PC: V) */
    K_SPRINT = 1 << 22                /* 0.9.4: sprint (PC: Ctrl; a controller's left stick click) */
};

/* 0.9.2: a game controller as the platform reads it (PC: XInput). The button bits are XInput's own; sticks are
 * -32768..32767 with up and right positive, triggers 0..255. The app turns it into K_ bits, look and menu focus,
 * so a controller never reaches the key bindings */
enum { PAD_UP = 0x0001, PAD_DOWN = 0x0002, PAD_LEFT = 0x0004, PAD_RIGHT = 0x0008, PAD_START = 0x0010,
       PAD_BACK = 0x0020, PAD_LS = 0x0040, PAD_RS = 0x0080, PAD_LB = 0x0100, PAD_RB = 0x0200,
       PAD_A = 0x1000, PAD_B = 0x2000, PAD_X = 0x4000, PAD_Y = 0x8000 };
typedef struct {
    int on;                           /* a controller is connected */
    uint16_t buttons;
    uint8_t lt, rt;
    int16_t lx, ly, rx, ry;
} Pad;

typedef struct {
    uint32_t held, pressed;
    int look_dx, look_dy;             /* mouse movement this frame (PC) */
    int ptr_down, ptr_x, ptr_y;       /* mouse or stylus on the bottom canvas */
    int ptr_moved;
    int wheel;
    int slot;                         /* number key 1..12, else 0 */
    char ch;                          /* typed character, else 0 */
    const char *dropped;              /* folder dragged onto the window (PC) */
    int key;                          /* 0.9 (PC): a key or mouse button that went down this frame, as a key code, else 0 */
    Pad pad;                          /* 0.9.2: the first connected controller, if any */
    int away;                         /* 2.0 (PC): the window is in the background: 1 behind another, 2 minimised */
} Input;

/* 0.9 (PC): rebindable keys. Key codes are Windows virtual-key numbers (1 left mouse, 2 right mouse, 'A'..'Z',
 * 0x20 space, ...); a later port with a keyboard maps its keys to these. The DSi's buttons stay fixed. */
enum { KA_FORWARD, KA_BACK, KA_LEFT, KA_RIGHT, KA_JUMP, KA_SNEAK, KA_BREAK, KA_PLACE, KA_ITEMS, KA_FLY, KA_ZOOM,
       KA_SPRINT,                     /* 0.9.4 */
       KA_VIEW,                       /* 1.9.8 */
       KA_COUNT };
uint32_t app_key_bits(int key);       /* the K_ bits a key gives, with the bindings in use */
int  app_key_of(int action);          /* the key bound to an action */
int  app_bind_key(int action, int key);   /* 0 refused (a fixed key: Esc, Enter, arrows, 0-9 ...), 1 bound,
                                         2 swapped with the action that had the key. Not stored by itself */
void app_keys_default(void);
const char *app_key_name(int key);    /* a short name, at most 7 letters */

/* 0.9: the world picker's work on a saves folder; folder is one world's folder name in it */
typedef struct { WorldMeta m; uint32_t bytes; int files, replay; } WorldInfo;
int  app_world_folder_ok(const char *folder);   /* 0 for "", ".", "..", or a name with '/', '\\' or ':' in it */
int  app_world_info(const char *saves, const char *folder, WorldInfo *wi);   /* 1 = a world */
int  app_world_rename(const char *saves, const char *folder, const char *name);   /* the name shown, not the folder */
/* removes the world's own files (world.meta, level, regions, maps, replay.orp, any .tmp/.bak) and then its folder;
 * 0 refused or failed, 1 gone, 2 its files gone but the folder kept for other files in it */
int  app_world_delete(const char *saves, const char *folder);

typedef struct {
    int is_ds;
    char data_dir[256];               /* saves/ and settings live here */
    char browse_start[256];           /* where Import Save opens */
    void *world_mem;
    int max_radius, chunks;
    unsigned (*drives)(void);         /* Windows drive mask, else NULL */
    unsigned (*entropy)(void);
    uint32_t (*usec)(void);           /* 0.7.3: a microsecond clock for the per-frame work budget, or NULL */
    /* 0.7.4: window settings, where the platform has them (NULL otherwise) */
    void (*set_fullscreen)(int on);
    int  (*is_fullscreen)(void);
    void (*set_vsync)(int on);
    int packs;                        /* 1.9.7: it loads its pictures again when pack_rev() moves: texture packs can be picked */
    void (*open_folder)(const char *path);   /* 1.9.7: shows a folder in the system's file window, or NULL */
} Platform;

/* 0.9: a note floating up from a note block or a playing jukebox, in its pitch's colour (0..31 a channel) */
#define NOTE_SHOW 8
typedef struct { fx32 x, y, z; uint8_t r, g, b, pad; } NoteFx;

/* 1.9.8: the hand's place from the eye (right, up, back; 1/4096 blocks) and its turns about those, x first (65536 a turn).
 * what it holds, and how that sits in it: held.h */
typedef struct { fx32 at[3]; int32_t turn[3]; } HandPose;
/* 1.9.8: you, drawn when the camera isn't in your eyes (body.h) */
enum { VIEW_OWN, VIEW_BEHIND, VIEW_FRONT, VIEW_N };
typedef struct {
    uint8_t on, flash, wear[ARMOR_N];     /* flash: 1 hurt, 2 burning; wear: as skin_you's */
    fx32 x, y, z;                         /* your feet */
    uint16_t yaw;
    int16_t wrist;                        /* 2.0: how far what you hold is laid forward about your fist, 65536 a turn */
    MobPose pose;
} Body;

typedef struct {
    int draw3d;
    World *w;
    fx32 ex, ey, ez;                  /* interpolated eye position */
    uint16_t yaw;
    int16_t pitch;
    int has_target;
    int32_t tx, ty, tz;
    uint8_t tbox[6];                      /* 2.0: the part of its cell to outline, in sixteenths (a chest is smaller) */
    int underground;                  /* eye sees no sky */
    int in_water;                     /* the eye is in a liquid: 1 water, 2 lava */
    int dark;                         /* 0 day .. 11 night: how far sky light is dimmed; -5 in the Nether, a floor of dim light */
    int nether;                       /* 0.7: the eye is in the Nether: red haze, no sky */
    const Drop *drops;                /* DROP_MAX items on the ground; count 0 = empty */
    const Mob *mobs;                  /* MOB_MAX creatures; health 0 = empty (0.6) */
    const struct MobPose *poses;      /* 1.9.8: and how each holds itself (core/skin.h); NULL: as they're made */
    const Arrow *arrows;              /* ARROW_MAX arrows in flight; age 0 = empty */
    const Fall *falls;                /* FALL_MAX falling sand and gravel; id 0 = empty (0.6.1) */
    item_t held;                      /* 0.7.3: what the hand holds, 0 = the bare hand */
    int held_worn;                    /* 1.6.5: and it is worn out: the hand holds its stub */
    int pull;                         /* 1.9.8: a held bow: 1 its string slack, 2..4 drawn (bow_pixels); 0 anything else */
    fx32 hand[3];                     /* 1.9.8: the hand moved from its place: right, up, back, in 1/4096 blocks */
    HandPose pose;                    /* 1.9.8: where the hand is and how it's turned: swings, each tool its own */
    int swing;                        /* 0.7.3: how far through a swing the hand is, 0..4095; 0 = at rest */
    int fov;                          /* 0.7.4: field of view top to bottom, in degrees (the DSi keeps 70; 0.7.5: 20 zoomed) */
    int bright;                       /* 0.7.4: brightness, 0 moody, 1 normal, 2 bright */
    int show_hand;                    /* 0.7.4: draw the hand */
    int view;                         /* 1.9.8: VIEW_*: where the camera is; */
    Body body;                        /* and you, to draw when its on is set */
    const BlockEnt *ents;             /* 0.8: ENT_MAX block entities (kind 0 = empty); signs carry their text */
    const int16_t *decor; int ndecor; /* 1.9: which of them were signs and paintings (lately: check kind); NULL: look at all */
    int rain, thunder;                /* 0.9: 0..100, how hard it rains and storms now (they fade in and out over 5 s) */
    int fall;                         /* 0.9: what falls around the eye: 0 nothing (a desert), 1 rain, 2 snow */
    int bolt;                         /* 0.9: ticks left of a lightning strike's flash, 0 = none; it struck at bolt_x, bolt_y, bolt_z */
    int32_t bolt_x, bolt_y, bolt_z;
    uint32_t ms;                      /* 0.9: a clock for the falling rain, in ms */
    const NoteFx *notes;              /* 0.9: floating notes over note blocks and jukebox (drawn full bright, facing the eye) */
    int nnotes;
    int crack;                        /* 0.9.6: the dug block's crack, 1..CRACK_STAGES, 0 = none; it is at crack_x, y, z */
    int32_t crack_x, crack_y, crack_z;
    int fx;                           /* 0.9.6: particles: FX_OFF, FX_FEWER, FX_ALL or FX_DSI */
    uint32_t time;                    /* 0.9.6: the world's time in ticks (DAY_TICKS a day, 0 = sunrise), */
    int tick_part;                    /* how far into the next tick, 0..4095, so the sky moves smoothly, */
    int clouds;                       /* and the clouds: 0 none, 1 flat, 2 blocky (a PC setting; the DSi draws flat) */
    uint32_t cloud_add;               /* 1.2: ticks more for the clouds alone, so they drift under a sun that stays put */
    int veil;                         /* 1.2: a dark veil over the scene, 0 none .. 256 nothing else to see: a menu lies on it */
    int hold;                         /* 1.2 (DSi, with draw3d 0): keep showing the last 3D frame, do not draw a new one */
    int auto_view;                    /* 1.2.4 (DSi): the view's reach is the Auto view's (ViewAuto), not Near's or Far's */
    int mipmaps;                      /* 1.3.2 (PC): smooth far textures */
    int plant_reach;                  /* 1.9.2: small plants are drawn this many blocks out; 0 all of them (PC, Far) */
    int steady;                       /* 1.9.3 (DSi): Frame pace Steady: an even 30 or 20 frames a second */
    int frame_ms;                     /* 1.9.4 (PC): Most frames: a frame takes at least this long (16, 8, 7 or 1; 2.0: 66 or 200 in the background) */
    int calm;                         /* 1.9.5 (DSi): Far pictures Calm: half-size block pictures past 9 blocks */
} Scene;

void app_init(const Platform *p);
const uint16_t *app_picture(int pic);      /* 1.9.7: a picture of the look in use as the menus hold it (pack.h's numbers), or NULL: ask pack_pixels */
const uint8_t *app_look_still(const uint8_t **pal);   /* 1.9.7 (DSi): the menus' scene of a pack saved for it (pack_vxp.c), or NULL */
int  app_frame(const Input *in, int ms, Canvas *top, Canvas *bottom); /* 0 = quit */
void app_scene(Scene *s);
int  app_wants_mouse(void);
/* 1.3.2: sharp block icons on the PC. With app_sharp_icons(1), the 3D block icons (cubes, slabs, stairs, fences,
 * buttons, doors, signs) are not drawn into the canvas: each one drawn this frame is listed instead, where it goes on
 * the canvas, with the 16 x 16 of canvas under it as it was then. The screen draws them at its own size over the
 * canvas, then puts back over them every pixel of the canvas that changed later (counts, wear bars, tooltips). */
typedef struct { int16_t x, y; uint16_t item; uint8_t dim; } AppIcon;
void app_sharp_icons(int on);
int  app_icons(const AppIcon **list, const uint16_t (**under)[256]);   /* how many this frame */
/* how a block's icon is made: ICON_BOXES (n boxes in 4ths of a block, x0 y0 z0 x1 y1 z1, seen from +x +y +z, the top
 * lit fully, +z 26 32nds, +x 20 32nds, with tex top, +x and +z), ICON_DOOR (tex top half, tex2 bottom half, in x 4..12 of
 * 16), ICON_SIGN, or 0 (a flat picture) */
enum { ICON_FLAT, ICON_BOXES, ICON_DOOR, ICON_SIGN };
typedef struct { int kind, n, tex_top, tex_x, tex_z, tex2, unit; const uint8_t (*box)[6]; } IconGeom;   /* unit: 4, or 16 for boxes in sixteenths (a chest) */
int  app_icon_geom(int b, IconGeom *g);
/* 1.2: the DSi's still scene behind the menus (plat/ds/title_pic.h, made by tools/title_pic.c): one 256-colour
 * picture in two parts, the top screen's 256 x 256 and the bottom one's 256 x 128 with rows two pixels tall */
#define STILL_W   256
#define STILL_TOP 256
#define STILL_BOT 128
typedef struct { int on, step, x, top_y, bot_y; } StillView;   /* on: show it; the rest: pano.h, still_view */
void app_still_view(StillView *v);
int  app_backdrop(void);              /* 1.2: for the tests: 0 plain, 1 loading, 2 a scene shows behind the menus */
const char *app_username(void);       /* 1.2 */
int  app_dirty(void);                 /* bit 0 top, bit 1 bottom changed (DS) */
void app_suspend(void);               /* save now: lid close, focus loss, exit */
void app_set_fps(int fps, int quads);
int  app_idle(uint32_t us_left);          /* 1.9: the DSi's wait for the screen, used for loading; returns parts run */
void app_prof_frame(uint32_t frame_us);   /* 1.9: the speed test: a frame's time, before the wait for the screen */
Sim *app_sim(void);                   /* 0.7.3: for the tests */
const Stats *app_stats(int all);      /* 0.9.7: for the tests: this world's statistics, or (all) every world's */
const MapData *app_held_map(void);    /* 0.8.3: for the tests: the map in the hand, NULL if none (or blank) */
const char *app_message(void);        /* 0.7.5: for the tests: the message box's first line, or NULL */
const char *app_toast(void);          /* 0.8: for the tests: the short message showing, or NULL */
int  app_rumble(void);                /* 0.9.2: how hard the controller should shake now, 0..100 (0 off) */
int  app_focus(void);                 /* 0.9.2: for the tests: the focused widget's number this frame, -1 none */
int  app_focus_slot(void);            /* 0.9.2: for the tests: the inventory slot that has focus, -1 none */
int  app_item_listed(item_t it);      /* 1.2.5: for the tests: the item screens' list holds it */
int  app_item_shown(void);            /* 1.2.5: for the tests: the thing whose needs the Craft tab shows, 0 none */
int  app_news(int page, int line, char *out, size_t max);   /* 2.0: a line of What's new; 0: none, -1: its picture is no item */
int  app_uses_line(char *buf, size_t n);          /* 1.3: the held tool's "left: 120/250" beside the DSi's small map, 0 if none */
int  app_text_clipped(const char **last);   /* 0.9.4: for the tests: text drawn past a screen's edge so far, and the last one */

/* 0.8.3: what the DSi needs to write on signs and draw the fishing line, worked out here so the tests can check it.
 * The sign font: the 6x10 glyphs in 8x10 cells, 16 to a row, in a 128x64 RGB555 texture (bit 15 = opaque). */
#define SIGN_FONT_W 128
#define SIGN_FONT_H 64
#define SIGN_GLYPH_W 246                  /* a letter on the board: 0.06 by 0.1 block, in 1/4096 blocks */
#define SIGN_GLYPH_H 410
void sign_font(uint16_t px[SIGN_FONT_W * SIGN_FONT_H]);
void sign_font_uv(int g, int *u, int *v); /* glyph g (a letter minus 32) starts at texel (u, v); it is 6 by 10 */
/* up to most signs with writing within range blocks of the eye, seen through the cave culling and, given a
 * frustum, on screen; nearest first. Their indexes in s->ents go in out; returns how many */
int sign_nearest(const Scene *s, const Frustum *view, int range, int most, int out[]);
/* the middle of a sign's writing, lift (1/4096 blocks) in front of the board, and the reader's right (rx, rz) */
typedef struct { fx32 x, y, z; int rx, rz; fx32 ux, uz; } SignFace;   /* 0.9.7: ux, uz the reader's right in 1/4096 (turned signs) */
int sign_face(bid_t id, const BlockEnt *e, fx32 lift, SignFace *f);   /* 0 if id is not a sign */
/* each letter's bottom left corner from the middle of the writing (x along the reader's right, y up; 1/4096 blocks),
 * and its glyph; spaces are left out. Returns how many letters */
typedef struct { int16_t x, y; uint8_t g; } SignGlyph;
int sign_glyphs(const BlockEnt *e, SignGlyph out[SIGN_CHARS]);
/* 0.9.7 (app/looks.c): paintings and the boards of signs turned between the four ways. The nearest most paintings
 * (ENT_PAINTING) or turned signs within range blocks, seen through the cave culling and on screen given a frustum,
 * nearest first, their indexes in s->ents in out; the board of a turned sign as one quad (corners top left, top
 * right, bottom right, bottom left, the world's, 1/4096 blocks; 0 if e is not one); a picture at half size (8 texels
 * a block) for the DSi: *w by *h texels, at most 32 x 32 */
#define PAINT_MOST_DS 10
int  painting_nearest(const Scene *s, const Frustum *view, int range, int most, int out[]);
int  sign_turned_nearest(const Scene *s, const Frustum *view, int range, int most, int out[]);
int  sign_board_quad(const World *w, const BlockEnt *e, fx32 q[4][3]);
void paint_small(int kind, uint16_t *px, int *w, int *h);
/* the fishing line from the rod's tip (eye space: x right, y up, -z ahead; 1/4096 blocks) to the top of the bobber,
 * as a strip about 1.5 pixels wide at any distance, its 4 corners in eye space. 0 if there is nothing to draw */
int rod_line(const Scene *s, const Arrow *a, const fx32 tip[3], fx32 q[4][3]);

/* 0.9: weather looks, worked out here for both platforms (and the tests).
 * Rain streaks or snowflakes around the eye: up to most small quads (fewer as the rain eases), corners relative to
 * the eye in 1/4096 blocks along the world's axes, each within 9 blocks of it and only where the sky is open above */
#define WEATHER_PC 160
#define WEATHER_DS 24
int weather_quads(const Scene *s, int most, fx32 q[][4][3]);
/* a lightning bolt as BOLT_SEGS thin quads from where it struck up into the sky, facing the eye; corners relative to
 * the strike's foot (bolt_x + 0.5, bolt_y, bolt_z + 0.5) in 1/4096 blocks, up to 48 blocks high. 0 = nothing to draw */
#define BOLT_SEGS 6
int bolt_quads(const Scene *s, fx32 q[BOLT_SEGS][4][3]);
int weather_flash(const Scene *s);    /* how bright a strike lights the sky now, 0..100 */
/* the sky colour c (0..max a channel) greyed by rain, darker in a storm, and whiter in a lightning flash */
void weather_sky(const Scene *s, int c[3], int max);

/* 0.9.6: the sky, worked out here for both platforms (and the tests). Colours are 0..255 a channel, alphas 0..255.
 * The sun crosses from the east (+x) at sunrise (time 0) to the west at time 12000, the moon opposite; stars fade
 * in at night; a band of sunrise or sunset colour sits low on the horizon toward the sun at dawn and dusk and tints
 * the fog when you look that way. Rain and thunder grey the sky and hide the sun, moon and stars. Nothing in the
 * Nether, underground or under water */
typedef struct {
    int show;                         /* 0: none of it (the clear colour and fog are the platform's as before) */
    int zenith[3], horizon[3];        /* the sky overhead and at the horizon */
    int fog[3];                       /* the fog and clear colour: the horizon, tinted by the glow when looking at it */
    int glow[3], glow_a, glow_x;      /* the band's colour and strength; glow_x 1 east (dawn), -1 west (dusk) */
    fx32 sun[3];                      /* unit direction of the sun (x east, y up); the moon's is -sun */
    uint16_t angle;                   /* the sun's angle up from the east, 65536 a turn (the stars turn with it) */
    int sun_a, moon_a, star_a;        /* how much each shows */
    int cloud[3], cloud_a;            /* the clouds' colour and how solid they look */
} SkyLook;
void sky_look(const Scene *s, SkyLook *k);
/* the sky as a dome of quads around the eye (rings from 12 degrees under the horizon up to the top), corners r
 * (1/4096 blocks, at most 128 blocks) from the eye, each with its colour; band_only: just the quads the glow touches,
 * over a plain horizon colour (the DSi, which clears to k->fog). Returns how many, at most most */
typedef struct { fx32 p[3]; uint8_t c[3]; } SkyVert;
#define SKY_SEGS_PC 16
#define SKY_SEGS_DS 8
int  sky_dome(const SkyLook *k, int segs, int band_only, fx32 r, int most, SkyVert q[][4]);
/* the sun (moon 0) or moon (1) as one quad facing the eye, r from it; corners go with texture corners (0,0), (1,0),
 * (1,1), (0,1). 0 if it is hidden (below the horizon, or no alpha) */
int  sky_body(const SkyLook *k, int moon, fx32 r, fx32 q[4][3]);
/* stars above the horizon as small quads r (at most 128 blocks) from the eye, up to most (fixed places in the sky,
 * turning with it), half to twice half (1/4096 blocks) across from the middle */
#define SKY_STARS_PC ow_pc_stars             /* 2.0.1: from the lists in core/limits.h */
#define SKY_STARS_DS ow_dsi_stars
int  sky_stars(const SkyLook *k, int most, fx32 r, fx32 half, fx32 q[][4][3]);
void sky_texture(int moon, uint16_t px[256]);   /* original 16x16 pixel art, every pixel opaque */
/* the cloud layer: cells 12 blocks across at y CLOUD_Y..CLOUD_Y + CLOUD_H, drifting east with the time; boxes within
 * range blocks (around the eye's x, z), corners relative to the eye (1/4096 blocks). merge: runs along x in one box
 * (flat clouds), else a box a cell with open[]: which sides have no cloud beside them (bit 0 -x, 1 +x, 2 -z, 3 +z) */
#define CLOUD_Y 108
#define CLOUD_Y_OF(w) ((w) && (w)->gen >= 12 ? 225 : (w) && W_TALL(w) ? 192 : CLOUD_Y)   /* 1.6.4: a tall world's are higher, so peaks don't always stick through */
#define CLOUD_H 4
#define CLOUD_CELL 12
typedef struct { fx32 x0, z0, x1, z1, y0, y1; uint8_t open; } CloudBox;
int  cloud_boxes(const Scene *s, int range, int merge, int most, CloudBox out[]);

/* 0.9.1: the mixer's side for the game (app/sound.c); app/audio.h has the platform's side (sound_init, sound_mix,
 * sound_set_volume). These may be called before sound_init, and do nothing much until it is */
enum { SM_QUIET, SM_TITLE, SM_WORLD };       /* what the music is for */
void sound_listen(fx32 x, fx32 y, fx32 z);   /* where the ears are */
void sound_events(const SoundEv *e, int n);  /* a tick's sounds from the Sim */
void sound_music(int where, int nether, int night, int creative);
void sound_rain(int level);                  /* 0..100: how loud the rain is here */
int  sound_disc(int32_t *x, int32_t *y, int32_t *z);   /* 1 while a jukebox's disc plays, and where */
void sound_disc_stop(void);
void sound_click(void);                      /* a button pressed */
void sound_cave(int deep, int32_t x, int32_t y, int32_t z);   /* 1.6.4: a drip (0) or the deep rumble (1) there */
/* for the tests */
int  sound_fx_count(void);
int  sound_fx_of(int id, int arg);           /* the effect a sound event plays, -1 none */
const char *sound_fx_name(int f);
const int16_t *sound_fx_pcm(int f, uint32_t *len, uint32_t *rate);
uint32_t sound_fx_bytes(void);               /* the memory the effects take */
int  sound_voices(void);                     /* voices playing */

/* 0.9.6: digging cracks, particles and creature shadows (app/fx.c). Drawing only: they read the World and the Sim
 * (its sound events, creatures and drops) and never write them, and their random numbers are their own.
 * Quads come as corners relative to the eye in 1/4096 blocks along the world's axes, like weather_quads */
enum { FX_OFF, FX_FEWER, FX_ALL, FX_DSI };          /* the Particles setting; the DSi has its own few, or none (1.8) */
#define FX_PART_PC ow_pc_particles                    /* particles at most: PC (All; Fewer keeps a third), */
#define FX_PART_DS ow_dsi_particles                     /* the DSi */
#define FX_SHADOW_PC ow_pc_shadows                   /* shadows at most, nearest first */
#define FX_SHADOW_DS ow_dsi_shadows
#define CRACK_STAGES 10
typedef struct { fx32 q[4][3]; uint16_t col; uint8_t alpha, light; } FxQuad;   /* col RGB555 unlit; alpha 0..31; light 0..15 */
typedef struct { fx32 q[4][3]; uint8_t alpha, pad[3]; } FxShadow;   /* texture corners (0,0) (16,0) (16,16) (0,16) */
void fx_reset(void);                      /* a world opened: no particles left from the last */
void fx_aim(const World *w, int32_t x, int32_t y, int32_t z);   /* the block the eye looks at (its bits when it breaks) */
void fx_tick(const World *w, const Sim *s, int level);   /* after a Sim tick: its sound events and what moves */
void fx_sound(const World *w, const SoundEv *e, int n, fx32 ex, fx32 ey, fx32 ez, int level);   /* the events alone */
void fx_crumbs(const World *w, const Sim *s, item_t it, int level);   /* 1.9.8: bits of what is being eaten, by the mouth */
void fx_move(const World *w, int ms);    /* each frame: the particles fly, fall and fade */
int  fx_count(void);                      /* particles alive */
void fx_beam(int on, fx32 x, fx32 y, fx32 z);   /* 1.9.9: a soft light standing there (the tutorial's list), up to 4 of the quads below */
int  fx_particle_quads(const Scene *s, int most, FxQuad out[]);
int  fx_shadow_quads(const Scene *s, int most, FxShadow out[]);
/* the dug block's faces that face the eye (at most 3), a little out from it, and their texels (0..16) */
int  crack_quads(const Scene *s, fx32 q[3][4][3], uint8_t uv[3][4][2]);
void crack_tex(int stage, uint16_t px[256]);   /* stage 0..CRACK_STAGES-1: bit 15 = drawn; dark lines, light chips */
/* a round shadow: black, alpha (PC) soft to the edge; px bit 15 is the DSi's one-bit disc with a dithered rim */
void shadow_tex(uint16_t px[256], uint8_t alpha[256]);
#endif
