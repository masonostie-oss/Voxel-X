/* The scene behind the menus: one fixed place in one fixed world, made by the game's own terrain.
 * The PC loads it into the World the menus leave idle and draws it live, the camera turning slowly round.
 * The DSi has it as a picture in its program (plat/ds/title_pic.h, made by tools/title_pic.c) and only moves and
 * scales that with the hardware. The picture is one tall view through both screens: the top screen's part goes up
 * from the gap between them (the hinge), the bottom one's down from it, each a little past it so the view can move.
 * SPDX-License-Identifier: MIT */
#include "app.h"
#include "pano.h"
#include <string.h>

/* the place itself, looking along yaw */
void pano_scene(Scene *s, uint16_t yaw)
{
    memset(s, 0, sizeof(*s));
    s->ex = PANO_X * FX_ONE + FX_ONE / 2; s->ey = PANO_Y * FX_ONE + FX_ONE / 2; s->ez = PANO_Z * FX_ONE + FX_ONE / 2;
    s->yaw = yaw;
    s->time = PANO_TIME;
    s->dark = sky_dark(PANO_TIME);
    s->fov = 70;
    s->bright = 1;
}

/* the DSi's view of the still at ms: in and out and side to side, all on one round of STILL_LOOP, so it never jumps.
 * step is the picture's pixels to one on screen, in 256ths; x and y each screen's top left place in its own part */
void still_view(uint32_t ms, StillView *v)
{
    uint16_t a = (uint16_t)((ms % STILL_LOOP) * 65536u / STILL_LOOP);
    int slack, dy;
    v->step = 204 + (fx_cos(a) * 32 >> 12);                 /* 0.67 to 0.92 */
    slack = (STILL_W - 1) * 256 - STILL_W * v->step;
    v->x = slack / 2 + (int)((int64_t)fx_sin(a) * (slack * 15 / 32) >> 12);
    dy = fx_sin((uint16_t)(a * 2)) * 14 >> 4;                 /* 14 pixels up and down */
    v->top_y = (STILL_TOP - STILL_OVER) * 256 + dy - 192 * v->step;
    v->bot_y = (STILL_OVER * 256 + dy) / 2;                 /* the bottom part's rows are two pixels tall */
}

uint16_t still_tone(uint16_t c, int k)
{
    int i, o = 0;
    for (i = 0; i < 15; i += 5) { int a = MENU_SLATE >> i & 31, b = c >> i & 31; o |= (a + (b - a) * k / 32) << i; }
    return (uint16_t)o;
}
