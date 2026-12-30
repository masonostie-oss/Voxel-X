/* The scene behind the menus (app/pano.c). SPDX-License-Identifier: MIT */
#ifndef OV_PANO_H
#define OV_PANO_H
#include "app.h"
/* the place: a river between reeds and flowers under a snowy mountain, a beach and the sea behind, late in the day.
 * After a change here: make title-pic, for the DSi's picture of it */
#define PANO_SEED 1565
#define PANO_GEN  9                    /* 1.3: the menu scene stayed terrain 6's land; 1.6.4: terrain 9's, the same river under a far higher mountain */
#define PANO_X (-1280)
#define PANO_Y 74
#define PANO_Z 1088
#define PANO_STILL_YAW 40960            /* down the river, corner to corner of what the DSi's picture loads */
#define PANO_TIME 11650                 /* just before sunset */
#define PANO_TURN  120000               /* the PC's camera goes once round in this many ms */
#define STILL_LOOP 80000                /* and the DSi's picture moves in and out once in this many */
#define MENU_SLATE COL(4, 5, 7)         /* behind menus with no scene */
#define PANO_HORIZON 96                 /* the still's horizon is this many pixels above the hinge */
#define STILL_OVER 32                   /* pixels each part goes past the hinge */
#define STILL_LIT_TOP 29                /* of 32: how bright the DSi's top screen shows it, and the bottom one under the buttons */
#define STILL_LIT_BOT 18
uint16_t still_tone(uint16_t c, int k);   /* a colour of it k of 32 of the way up from the plain backdrop */
void pano_scene(Scene *s, uint16_t yaw);
void still_view(uint32_t ms, StillView *v);
int  still_make(const uint16_t tex[][256], uint8_t *pic, uint16_t pal[256]);   /* still_pic.c */
int  cloud_at(fx32 x, fx32 z, uint32_t time);   /* app.c: is there cloud over this place */
#endif
