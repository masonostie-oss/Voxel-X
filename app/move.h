/* 1.9.8: things that move: water, lava, fire and portals, doors and lids, the bow and the hand. Drawing only: nothing
 * here is seen by the World's blocks or the Sim, so a replay plays the same, and you can walk through a door at once.
 * SPDX-License-Identifier: MIT */
#ifndef OV_MOVE_H
#define OV_MOVE_H
#include "app.h"
#include "../core/skin.h"

/* ---- moving pictures. A step of one is its still picture with the texels in other places, worked out here, so any
 * picture moves, a texture pack's too, at any size, and its colours stay the same (on the DSi only the 128 or 512 bytes
 * of colour numbers change, never the palette). The steps go round: after the last comes the first */
enum { FLOW_WATER, FLOW_LAVA, FLOW_FIRE, FLOW_PORTAL, FLOW_FURNACE, FLOW_WATER_RUN, FLOW_LAVA_RUN, FLOW_KINDS };   /* 1.9.8: still
                                           * water and lava sway where they lie, running ones slide along */
#define FLOW_MOST 32                      /* steps at most */
typedef struct { int tex, steps, ms; } Flow;   /* the block picture, its steps, and how long each shows */
extern const Flow FLOWS[FLOW_KINDS];
int flow_step(int kind, uint32_t ms);     /* the step to show at that time */
int flow_from(int kind, int step, int n, int x, int y);   /* for an n x n picture: the still texel (row * n + column) that
                                           * shows at x, y in this step, or -1 for nothing (fire's edges) */
void flow_pixels(int kind, int step, const uint16_t still[256], uint16_t out[256]);   /* a 16 x 16 one, whole */

/* ---- doors, trapdoors, gates and chest lids. While one moves, the mesh leaves its block out (World.out) and it is
 * drawn as a few turned boxes; then its faces go back into the mesh. At most MOVE_MOST at once, the rest just change */
#define MOVE_MOST 6
#define MOVE_QUADS 96                     /* faces at most a frame, all of them together */
typedef struct {
    fx32 q[4][3];                         /* corners from the eye, 1/4096 blocks */
    uint8_t uv[4][2];                     /* texels, 0..16 */
    uint16_t tex;                         /* T_... */
    uint8_t light, face, dim;             /* light as the mesh keeps it (QUAD_LIGHT), 0..5 for its shade, dim 0..16 of 16 */
} MoveQuad;
void move_reset(void);                    /* a world opened */
void move_sounds(World *w, const Sim *s); /* after a tick: what its sounds say has opened or shut */
void move_frame(World *w, const Sim *s, int ms);   /* each frame, before the meshes are made */
int  move_lid_opening(void);              /* a chest's lid is on its way up: its screen waits */
int  move_count(void);                    /* for the tests: how many move now */
void move_box_face(int f, const int lo[3], const int hi[3], int mirror, int pos[4][3], uint8_t uv[4][2]);   /* one face of a box in 1/16 blocks */
int  move_quads(const Scene *s, const Frustum *view, int most, MoveQuad out[]);   /* view may be NULL */

/* ---- the hand: the bow's string, food to the mouth, changing what it holds, and the dip on landing */
#define BOW_PULLS 4                       /* a held bow's pictures: slack, and its string drawn back one to three steps */
void bow_pixels(const uint16_t still[256], int step, uint16_t out[256]);   /* step 0..3, from the bow's own picture */
void hand_reset(void);
void hand_tick(const World *w, const Sim *s, int fx);   /* after a tick (fx: the particles' level, for crumbs) */
void hand_frame(const Sim *s, int ms, int moves);   /* moves: the View bobbing setting */
void hand_scene(Scene *s);                /* fills Scene.held, held_worn, pull, hand and lowers the eye on landing */

/* ---- creatures (pose.c): the head looks at you, arms hang, rise and strike, tails and ears move */
void pose_reset(void);
void pose_tick(const World *w, const Sim *s);        /* after a tick: what each one is about */
void pose_frame(const Sim *s, int ms);               /* each frame: it moves there */
const MobPose *pose_all(void);                       /* MOB_MAX of them, for Scene.mobs */
#endif
