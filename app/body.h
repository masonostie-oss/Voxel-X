/* 1.9.8: you, seen from outside: how your body holds itself, and the camera behind or before you. Drawing only: it reads the
 * Sim and never changes it, and you aim from your own eyes wherever the camera is. SPDX-License-Identifier: MIT */
#ifndef OV_BODY_H
#define OV_BODY_H
#include "app.h"

void body_reset(void);
void body_tick(const Sim *s, uint32_t ev);           /* after a tick: a hit shows red */
void body_frame(const Sim *s, int ms);               /* the body turns after the head */
/* puts Scene.body where you are and the eye behind (or before) it, short of a wall. s: its eye still at yours, with Scene.held
 * and Scene.swing; walk, amp: the ground walked and how much you walk (4096), as for the view's bobbing */
void body_scene(Scene *s, const Sim *sim, fx32 walk, int amp);

/* what you hold, in your right hand: corners in 1/4096 of a block from your feet, before Body.yaw. The way of a hand's picture:
 * kind 0 nothing, 1 a flat picture (one quad; layer 0.. of its thickness), 2 a small block (6 faces, in the renderers' order) */
typedef struct { int kind, n; fx32 q[6][4][3]; uint8_t uv[4][2]; } BodyHeld;    /* uv: 0 or 1 */
void body_held(const Scene *s, int layer, BodyHeld *h);
#endif
