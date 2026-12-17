/* Voxel-X. Everything both platforms share above the core: menus, HUD, game loop, world
 * management. Platforms supply input and two canvases, and draw the 3D scene.
 * SPDX-License-Identifier: MIT */
#ifndef OV_APP_H
#define OV_APP_H
#include "../core/core.h"

#define COL(r, g, b) ((uint16_t)(0x8000 | ((b) << 10) | ((g) << 5) | (r)))   /* 0..31 */

/* RGB555 pixels, bit 15 = opaque */
typedef struct { uint16_t *px; int w, h; } Canvas;

enum {
    K_UP = 1 << 0, K_DOWN = 1 << 1, K_LEFT = 1 << 2, K_RIGHT = 1 << 3,
    K_JUMP = 1 << 4, K_SNEAK = 1 << 5, K_BREAK = 1 << 6, K_PLACE = 1 << 7,
    K_PAUSE = 1 << 8, K_NEXT = 1 << 9, K_PREV = 1 << 10, K_FLY = 1 << 11,
    K_CRAFT = 1 << 12, K_OK = 1 << 13, K_BACK = 1 << 14,
    K_MUP = 1 << 15, K_MDOWN = 1 << 16,
    K_ZOOM = 1 << 17                  /* 0.7.5: held to zoom (PC: C) */
};

typedef struct {
    uint32_t held, pressed;
    int look_dx, look_dy;             /* mouse movement this frame (PC) */
    int ptr_down, ptr_x, ptr_y;       /* mouse or stylus on the bottom canvas */
    int ptr_moved;
    int wheel;
    int slot;                         /* number key 1..12, else 0 */
    char ch;                          /* typed character, else 0 */
    const char *dropped;              /* folder dragged onto the window (PC) */
} Input;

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
} Platform;

typedef struct {
    int draw3d;
    World *w;
    fx32 ex, ey, ez;                  /* interpolated eye position */
    uint16_t yaw;
    int16_t pitch;
    int has_target;
    int32_t tx, ty, tz;
    int underground;                  /* eye sees no sky */
    int in_water;                     /* the eye is in a liquid: 1 water, 2 lava */
    int dark;                         /* 0 day .. 11 night: how far sky light is dimmed; -5 in the Nether, a floor of dim light */
    int nether;                       /* 0.7: the eye is in the Nether: red haze, no sky */
    const Drop *drops;                /* DROP_MAX items on the ground; count 0 = empty */
    const Mob *mobs;                  /* MOB_MAX creatures; health 0 = empty (0.6) */
    const Arrow *arrows;              /* ARROW_MAX arrows in flight; age 0 = empty */
    const Fall *falls;                /* FALL_MAX falling sand and gravel; id 0 = empty (0.6.1) */
    item_t held;                      /* 0.7.3: what the hand holds, 0 = the bare hand */
    int swing;                        /* 0.7.3: how far through a swing the hand is, 0..4095; 0 = at rest */
    int fov;                          /* 0.7.4: field of view top to bottom, in degrees (the DSi keeps 70; 0.7.5: 20 zoomed) */
    int bright;                       /* 0.7.4: brightness, 0 moody, 1 normal, 2 bright */
    int show_hand;                    /* 0.7.4: draw the hand */
    const BlockEnt *ents;             /* 0.8: ENT_MAX block entities (kind 0 = empty); signs carry their text */
} Scene;

void app_init(const Platform *p);
int  app_frame(const Input *in, int ms, Canvas *top, Canvas *bottom); /* 0 = quit */
void app_scene(Scene *s);
int  app_wants_mouse(void);
int  app_dirty(void);                 /* bit 0 top, bit 1 bottom changed (DS) */
void app_suspend(void);               /* save now: lid close, focus loss, exit */
void app_set_fps(int fps, int quads);
Sim *app_sim(void);                   /* 0.7.3: for the tests */
const MapData *app_held_map(void);    /* 0.8.3: for the tests: the map in the hand, NULL if none (or blank) */
const char *app_message(void);        /* 0.7.5: for the tests: the message box's first line, or NULL */
const char *app_toast(void);          /* 0.8: for the tests: the short message showing, or NULL */
#endif
