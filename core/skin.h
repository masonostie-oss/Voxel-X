/* 1.9.8: painted creatures (core/skin.c). Only for drawing. SPDX-License-Identifier: MIT */
#ifndef VX_SKIN
#define VX_SKIN
#include "core.h"
enum { SKIN_COW, SKIN_ZOMBIE, SKIN_PIG, SKIN_SHEEP, SKIN_SHORN, SKIN_CHICKEN, SKIN_SKELETON, SKIN_VAMPIRE, SKIN_SPIDER, SKIN_BAT, SKIN_FROST,
       SKIN_STAG, SKIN_SQUID, SKIN_WOLF, SKIN_SITTING, SKIN_SLIME, SKIN_GHOST, SKIN_RAIDER,
       SKIN_YOU, SKIN_GEAR,                                          /* 1.9.8: the player, and the armor on them (skin_you) */
       SKIN_N };
#define SKIN_W 64
#define SKIN_H 32
#define SKIN_PARTS 13
#define SKIN_KINDS 10                                                /* sets of colours a skin has, at most */
typedef struct { MobBox b; uint8_t faces, wool, joint, id, uv[6][2]; } SkinPart;     /* faces: a bit each, those that can be seen; b.pad as in core.h;
                                                                      * wool: times SkinLook.dye; joint: 0 the body, else SkinLook.joint[joint - 1] turns it;
                                                                      * id: which of the skin's parts it is (skin_still) */
/* parts that turn: about a point (sixteenths, from the feet), by angles that a MobPose gives. A head comes first; ears turn with it */
enum { TURN_HEAD, TURN_ARM_L, TURN_ARM_R, TURN_SWAY, TURN_WAG, TURN_EAR_L, TURN_EAR_R, TURN_WING_L, TURN_WING_R, TURN_TWIG_L, TURN_TWIG_R, TURN_LEG_L, TURN_LEG_R };
#define SKIN_ON_HEAD(what) ((what) == TURN_EAR_L || (what) == TURN_EAR_R)
typedef struct { uint8_t what; int8_t at[3]; uint16_t parts; } SkinJoint;     /* parts: a bit each */
/* how a creature holds itself, 65536 a turn; all 0 is how it's drawn without one. app/pose.c works it out */
typedef struct MobPose { int16_t yaw, pitch, arm[2], tail, ear, wing, leg[2], across; } MobPose;   /* yaw: the head's, from the body's; pitch and arm: up;
                                                                      * 1.9.8, only you: leg: forward; across: the first arm's, to its left */
typedef struct { uint8_t skin, kind, flash, n, joints; uint16_t dye; const SkinJoint *joint; SkinPart p[SKIN_PARTS]; } SkinLook;
int  skin_look(const Mob *m, SkinLook *l);                          /* 0: no skin yet, draw mob_model's boxes */
/* 1.9.8: you, on creature's terms: what 0 is you, 1..4 the helmet, chestplate, leggings and boots you wear; wear: for each of the
 * four 0 for none, else skin_gear's number and one. 0: nothing to draw */
int  skin_you(const uint8_t wear[4], int what, SkinLook *l);
int  skin_gear(item_t it, int stage);                                /* the kind of SKIN_GEAR a piece of armor is drawn as */
void skin_face(const SkinPart *p, int f, int8_t pos[4][3], int16_t uv[4][2]);
int  skin_still(int skin, int id, SkinPart *p);                      /* a part as it's made, before any step; 0: no more of them */
int  skin_turn(const SkinJoint *j, const MobPose *p, int16_t turn[3]);    /* its angles about y, x and z, z's first; 0: it isn't turned */
void skin_turned(const SkinLook *l, int joint, const MobPose *p, fx32 at[3]);   /* a corner (1/4096 of a sixteenth) where the pose has it */
int  skin_pixels(int skin, uint8_t px[SKIN_W * SKIN_H]);            /* colour numbers 1..15; gives what is painted wrongly: 0 */
int  skin_kinds(int skin);
int  skin_set(int skin);                                             /* the skin whose colours it uses */
int  skin_place(int skin, uint8_t at[SKIN_PARTS][6][2]);
void skin_colours(int skin, int kind, uint16_t pal[16]);
int  skin_tint(int skin, int kind, int add[3], int mul[3]);         /* how a kind's colours follow from kind 0's: times mul / 25, plus add; 0: they don't */
void skin_flash(int flash, uint16_t pal[16]);                       /* 1: just hit, 2: burning */
#endif
