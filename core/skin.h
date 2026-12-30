/* 1.9.8: painted creatures (core/skin.c). Only for drawing. SPDX-License-Identifier: MIT */
#ifndef VX_SKIN
#define VX_SKIN
#include "core.h"
enum { SKIN_COW, SKIN_ZOMBIE, SKIN_PIG, SKIN_SHEEP, SKIN_SHORN, SKIN_CHICKEN, SKIN_SKELETON, SKIN_VAMPIRE, SKIN_SPIDER, SKIN_BAT, SKIN_FROST,
       SKIN_STAG, SKIN_SQUID, SKIN_WOLF, SKIN_SITTING, SKIN_SLIME, SKIN_GHOST, SKIN_RAIDER, SKIN_N };
#define SKIN_W 64
#define SKIN_H 32
#define SKIN_PARTS 13
#define SKIN_KINDS 5                                                 /* sets of colours a skin has, at most */
typedef struct { MobBox b; uint8_t faces, wool, uv[6][2]; } SkinPart;     /* faces: a bit each, those that can be seen; b.pad as in core.h;
                                                                      * wool: times SkinLook.dye */
typedef struct { uint8_t skin, kind, flash, n; uint16_t dye; SkinPart p[SKIN_PARTS]; } SkinLook;
int  skin_look(const Mob *m, SkinLook *l);                          /* 0: no skin yet, draw mob_model's boxes */
void skin_face(const SkinPart *p, int f, int8_t pos[4][3], int16_t uv[4][2]);
int  skin_pixels(int skin, uint8_t px[SKIN_W * SKIN_H]);            /* colour numbers 1..15; gives what is painted wrongly: 0 */
int  skin_kinds(int skin);
int  skin_set(int skin);                                             /* the skin whose colours it uses */
int  skin_place(int skin, uint8_t at[SKIN_PARTS][6][2]);
void skin_colours(int skin, int kind, uint16_t pal[16]);
void skin_flash(int flash, uint16_t pal[16]);                       /* 1: just hit, 2: burning */
#endif
