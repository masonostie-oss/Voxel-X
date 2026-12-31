/* 2.0: what a hand holds, the same on both machines: which way each kind of thing is turned, where the hand closes on it, and
 * its faces, in your own hand, in your hand seen from outside, and lying on the ground. Drawing only.
 * SPDX-License-Identifier: MIT */
#ifndef OV_HELD_H
#define OV_HELD_H
#include "app.h"

/* kinds of things, by how they're held */
enum { HOLD_NONE, HOLD_PICK, HOLD_SHOVEL, HOLD_SAW, HOLD_SWORD, HOLD_BOW, HOLD_ROD, HOLD_SHEARS, HOLD_UPRIGHT, HOLD_THING, HOLD_BLOCK, HOLD_KINDS };
int  hold_kind(item_t it);

/* The hand's own directions: x right, y up along a handle, z back toward you: what leads (a pick's point, a saw's teeth, a
 * bow's arrow) is at -z. HELD_EYE and HELD_DROP give corners in 1/4096 blocks from the hand; HELD_BODY in 1/4096 of a
 * sixteenth of a block, where the right arm of you, seen from outside, has them (core/skin.h, skin_turned); HELD_DRAWN too,
 * a drawn bow: it stands across that arm, which points where you aim */
enum { HELD_EYE, HELD_BODY, HELD_DROP, HELD_DRAWN, HELD_PLACES };
typedef struct { fx32 q[4][3]; uint8_t uv[4][2]; int16_t tex; uint8_t face; } HeldQuad;   /* uv: dots, 0..16; tex: T_..., or -1: the item's own picture */
#define HELD_QUADS 24
typedef struct {
    int kind, n;
    int flat;                             /* a picture: one face; the PC makes it as thick as a dot, */
    fx32 thick[3];                        /* this far (a dot) from its near side to its far side */
    HeldQuad q[HELD_QUADS];
} Held;
const Held *held_shape(item_t it, int place);        /* kept until another thing is asked for at that place; never NULL, n 0: nothing */

/* where the hand is at rest with it, from the eye: 1/4096 blocks and 65536 a turn, as HandPose takes them */
void held_rest(item_t it, fx32 at[3], int32_t turn[3]);
int  held_arm(item_t it);                 /* and how far your arm is raised, seen from outside: degrees */
#endif
