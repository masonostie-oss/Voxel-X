/* 1.9.8: how the hand moves when it hits, digs or places: each tool its own way. Drawing only: nothing here is seen by the
 * Sim, it only follows it. SPDX-License-Identifier: MIT */
#ifndef OV_SWING_H
#define OV_SWING_H
#include "app.h"

enum { SWING_PLAIN, SWING_CHOP, SWING_SCOOP, SWING_SAW, SWING_SWEEP };   /* the bare hand and things; pickaxe, shovel, saw, sword */
int  swing_kind(item_t it);
int  swing_ms(int kind);                  /* how long one lasts */
void swing_reset(void);
void swing_press(void);                   /* a hit or a place was pressed */
void swing_tick(const Sim *s, uint32_t ev);          /* after a tick: what has landed */
void swing_frame(const Sim *s, int ms, int since, int digging);   /* each frame; since: ms since the last tick */
int  swing_quiet(const Sim *s);           /* a slow swing lands every other knock: this one makes no sound */
void swing_scene(Scene *s);               /* fills Scene.swing and Scene.pose; Scene.held first */
#endif
