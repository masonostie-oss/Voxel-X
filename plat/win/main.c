/* Windows front end: the window, input and timing come from ow-core's Windows layer
 * (ow-core/plat/ow_win.c); this file maps keys and draws with OpenGL 1.1. No other libraries.
 * SPDX-License-Identifier: MIT */
#include "plat/ow_win.h"
#include <GL/gl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../app/app.h"
#include "../../app/body.h"
#include "../../app/font.h"
#include "../../app/pano.h"
#include "../../app/move.h"
#include "../../app/pack.h"
#include "../../app/audio.h"
#include <mmsystem.h>

#ifndef GL_NEAREST_MIPMAP_LINEAR
#define GL_NEAREST_MIPMAP_LINEAR 0x2702
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#define MAX_RADIUS 11
#define CHUNKS     60000
#define CANVAS_H   192
#define CANVAS_MAX 512

static OwWin win;
#define win_w win.w
#define win_h win.h

static GLuint tex[T_COUNT], icon_tex[I_END - I_STICK], overlay_tex, overlay_top_tex, font_tex, lists;   /* 1.3.2: overlay_top */
static uint8_t tex_mip[T_COUNT];                     /* 1.3.2: has its smaller copies (a solid texture) */
static int mip_on;
static GLuint crack_gl[CRACK_STAGES], shadow_gl;   /* 0.9.6 */
static GLuint paint_gl[PAINT_KINDS];                 /* 0.9.7: each painting whole, 16 texels a block (rows past 48 unused) */
#define SLOTS ((2 * MAX_RADIUS + 1) * (2 * MAX_RADIUS + 1) * SECS_TALL)   /* 1.6.2: a tall world's 24 */
#define SEC_ID(i, sy) ((i) * SECS_TALL + (sy) + SEC_BELOW)
#define ID_COL(id)    ((id) / SECS_TALL)
#define ID_SY(id)     ((id) % SECS_TALL - SEC_BELOW)
static uint32_t cache_rev[SLOTS];
/* 0.7.3: what each display list holds now, so a stale list can still be drawn until it is rebuilt */
static uint32_t cache_col[SLOTS];   /* Column.serial the list was built from */
static signed char cache_dark[SLOTS];
static uint8_t cache_ok[SLOTS];
static uint16_t canvas_px[CANVAS_MAX * CANVAS_H];
static uint32_t canvas_rgba[CANVAS_MAX * CANVAS_H];
static Canvas canvas = { canvas_px, 256, CANVAS_H };
static int ui_k = 1, ui_x0, ui_y0;   /* 1.3.2: screen pixels to a menu pixel, and where the menus begin */

/* ---------------------------------------------------------------- input */
/* 0.9: what each key does comes from app_key_bits (app/app.c), which follows the player's key bindings */

/* number keys 1..9, 0, - and = pick hotbar slots 1..12 */
static int slot_of(const OwWin *w)
{
    static const int vk[12] = { '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', VK_OEM_MINUS, VK_OEM_PLUS };
    int i, slot = 0;
    for (i = 0; i < 12; i++) if (w->pressed[vk[i]]) slot = i + 1;
    return slot;
}

/* ---------------------------------------------------------------- 0.9.2: game controller
 * Xbox-style controllers through XInput, loaded when the game starts (no import library), so the exe runs on a
 * PC with no XInput and no controller. The first connected controller plays; empty slots are looked at again
 * once a second, as asking about an empty one is slow, so a controller can be plugged in or out at any time */
typedef struct { WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } XGamepad;   /* XInput's own layouts */
typedef struct { DWORD packet; XGamepad pad; } XState;
typedef struct { WORD left, right; } XVibration;
typedef DWORD (WINAPI *xget_fn)(DWORD, XState *);
typedef DWORD (WINAPI *xset_fn)(DWORD, XVibration *);
static xget_fn xget;
static xset_fn xset;
static int pad_user = -1, pad_wait, pad_shake = -1;

static void pad_open(void)
{
    static const char *const DLL[3] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
    int i;
    for (i = 0; i < 3 && !xget; i++) {
        HMODULE m = LoadLibraryA(DLL[i]);
        if (!m) continue;
        xget = (xget_fn)(void (*)(void))GetProcAddress(m, "XInputGetState");
        xset = (xset_fn)(void (*)(void))GetProcAddress(m, "XInputSetState");
        if (!xget) { xset = NULL; FreeLibrary(m); }
    }
}

static void pad_read(Pad *p, int ms)
{
    XState st;
    DWORD u;
    memset(p, 0, sizeof(*p));
    if (!xget) return;
    if (pad_user >= 0 && xget((DWORD)pad_user, &st) != ERROR_SUCCESS) { pad_user = -1; pad_wait = 0; pad_shake = -1; }
    if (pad_user < 0) {
        if ((pad_wait -= ms) > 0) return;
        pad_wait = 1000;
        for (u = 0; u < 4 && pad_user < 0; u++) if (xget(u, &st) == ERROR_SUCCESS) pad_user = (int)u;
        if (pad_user < 0) return;
    }
    p->on = 1;
    p->buttons = st.pad.buttons;
    p->lt = st.pad.lt; p->rt = st.pad.rt;
    p->lx = st.pad.lx; p->ly = st.pad.ly; p->rx = st.pad.rx; p->ry = st.pad.ry;
}

/* level 0..100 on both motors, sent only when it changes */
static void pad_rumble(int level)
{
    XVibration v;
    if (!xset || pad_user < 0 || level == pad_shake) return;
    v.left = (WORD)(level * 655);                   /* the big, slow motor */
    v.right = (WORD)(level * 400);                  /* the small, fast one, a little softer */
    if (xset((DWORD)pad_user, &v) == ERROR_SUCCESS) pad_shake = level;
}

/* ---------------------------------------------------------------- drawing */
static GLuint sky_tex[2];                           /* 0.9.6: the sun and the moon */

/* 0.9.6: a held or dropped block's light l, times its grass or leaf colour if it takes one */
static void item_color(int t, float l)
{
    uint16_t c = tint_plain(t);
    glColor3f(l * (c & 31) / 31.0f, l * ((c >> 5) & 31) / 31.0f, l * ((c >> 10) & 31) / 31.0f);
}

/* 1.9.7: a picture of the look in use as red green blue alpha bytes, at its own size (8 to PACK_BIG across). Gives the size */
static const uint8_t *pic_rgba(int pic, int *size)
{
    static uint8_t rgba[256 * 4];
    const uint8_t *big;
    uint16_t px[256];
    int i;
    if ((*size = pack_full(pic, &big)) > 0) return big;
    pack_pixels(pic, px);
    for (i = 0; i < 256; i++) {
        rgba[i * 4] = (uint8_t)((px[i] & 31) * 255 / 31);
        rgba[i * 4 + 1] = (uint8_t)(((px[i] >> 5) & 31) * 255 / 31);
        rgba[i * 4 + 2] = (uint8_t)(((px[i] >> 10) & 31) * 255 / 31);
        rgba[i * 4 + 3] = px[i] & 0x8000 ? 255 : 0;
    }
    *size = 16;
    return rgba;
}
static void tex_sharp(GLuint t)
{
    glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

/* 1.9.7: every picture of the look in use: at the start, and again when another texture pack is picked */
static uint32_t pics_rev;
static void pictures_setup(void)
{
    static uint8_t own[PACK_BIG * PACK_BIG * 4], mip[PACK_BIG * PACK_BIG];   /* the smaller copies: half as large each way at most */
    int t, i, n;
    pics_rev = pack_rev();
    for (t = 0; t < PIC_COUNT; t++) {
        const uint8_t *px = pic_rgba(t, &n);
        size_t len = (size_t)(n * n * 4);
        int solid = 1;
        tex_sharp(t < T_COUNT ? tex[t] : t < PIC_SUN ? icon_tex[t - PIC_ITEM] : t < PIC_CRACK ? sky_tex[t - PIC_SUN] : crack_gl[t - PIC_CRACK]);
        if (IS_WATER_TEX(t) || t >= PIC_SUN) {              /* water lets the ground through; the sun and moon fill their square; */
            memcpy(own, px, len);                        /* cracks are dark lines a little see-through, lighter chips more so */
            for (i = 0; i < n * n; i++) {
                uint8_t *a = &own[i * 4 + 3];
                *a = IS_WATER_TEX(t) ? (*a ? 170 : 0) : t < PIC_CRACK ? 255 : !*a ? 0 : own[i * 4] < 82 ? 170 : 110;
            }
            px = own;
        }
        if (t < T_COUNT && !IS_WATER_TEX(t)) {             /* 1.3.2: a solid texture gets its smaller copies, for far away */
            const uint8_t *src = px;
            int s = n, lv, j, c;
            for (i = 0; i < n * n; i++) solid &= px[i * 4 + 3] == 255;
            for (lv = 1; solid && s > 1; lv++) {        /* each a quarter the size: the average of each 2 x 2 */
                s /= 2;
                for (j = 0; j < s; j++) for (i = 0; i < s; i++) for (c = 0; c < 4; c++) {   /* in place: each lands at or before what it's made from */
                    int w2 = s * 2, a = src[((2 * j) * w2 + 2 * i) * 4 + c] + src[((2 * j) * w2 + 2 * i + 1) * 4 + c]
                           + src[((2 * j + 1) * w2 + 2 * i) * 4 + c] + src[((2 * j + 1) * w2 + 2 * i + 1) * 4 + c];
                    mip[(j * s + i) * 4 + c] = (uint8_t)((a + 2) / 4);
                }
                glTexImage2D(GL_TEXTURE_2D, lv, GL_RGBA, s, s, 0, GL_RGBA, GL_UNSIGNED_BYTE, mip);
                src = mip;
            }
            tex_mip[t] = (uint8_t)solid;
        }
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, n, n, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);   /* the whole size last */
    }
    mip_on = 0;                                         /* set_mipmaps puts them to use again */
}

static void gl_setup(void)
{
    glGenTextures(T_COUNT, tex);
    glGenTextures(I_END - I_STICK, icon_tex);
    glGenTextures(2, sky_tex);                          /* 0.9.6 */
    glGenTextures(CRACK_STAGES, crack_gl);
    pictures_setup();
    glGenTextures(1, &overlay_tex);
    glBindTexture(GL_TEXTURE_2D, overlay_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, CANVAS_MAX, 256, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenTextures(1, &overlay_top_tex);                  /* 1.3.2: what the menus draw over the sharp icons */
    glBindTexture(GL_TEXTURE_2D, overlay_top_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, CANVAS_MAX, 256, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    {   /* 0.8: the 6x10 font as a texture for writing on signs: 16 glyphs a row in 8x16 cells */
        static uint8_t f[128 * 128 * 4];
        int g, r, b;
        memset(f, 0, sizeof(f));
        for (g = 0; g < 95; g++) for (r = 0; r < 10; r++) for (b = 0; b < 6; b++)
            if (FONT6X10[g][r] & (0x20 >> b)) {
                uint8_t *q = f + (((g / 16) * 16 + r) * 128 + (g % 16) * 8 + b) * 4;
                q[0] = q[1] = q[2] = q[3] = 255;
            }
        glGenTextures(1, &font_tex);
        glBindTexture(GL_TEXTURE_2D, font_tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 128, 128, 0, GL_RGBA, GL_UNSIGNED_BYTE, f);
    }
    {   /* 0.9.6: the soft shadow under creatures and items */
        uint16_t px[256];
        uint8_t rgba[256 * 4], al[256];
        int i;
        shadow_tex(px, al);
        for (i = 0; i < 256; i++) {
            rgba[i * 4] = (uint8_t)((px[i] & 31) * 255 / 31);
            rgba[i * 4 + 1] = (uint8_t)(((px[i] >> 5) & 31) * 255 / 31);
            rgba[i * 4 + 2] = (uint8_t)(((px[i] >> 10) & 31) * 255 / 31);
            rgba[i * 4 + 3] = al[i];
        }
        glGenTextures(1, &shadow_gl);
        glBindTexture(GL_TEXTURE_2D, shadow_gl);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
    {   /* 0.9.7: the paintings, at most 64 x 64 (a 4 x 3 picture leaves its last 16 rows empty), about 100 KB */
        static uint8_t rgba[64 * 64 * 4];
        int k, x, y;
        glGenTextures(PAINT_KINDS, paint_gl);
        for (k = PAINT_OLD; k < PAINT_KINDS; k++) {
            int W = PAINT_W[k] * 16, H = PAINT_H[k] * 16, TH = H > 32 ? 64 : H;
            memset(rgba, 0, sizeof(rgba));
            for (y = 0; y < H; y++) for (x = 0; x < W; x++) {
                uint16_t c = paint_px(k, x, y);
                uint8_t *o = rgba + (y * W + x) * 4;
                o[0] = (uint8_t)((c & 31) * 255 / 31); o[1] = (uint8_t)(((c >> 5) & 31) * 255 / 31);
                o[2] = (uint8_t)(((c >> 10) & 31) * 255 / 31); o[3] = 255;
            }
            glBindTexture(GL_TEXTURE_2D, paint_gl[k]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, TH, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        }
    }
    lists = glGenLists(SLOTS * 3);                  /* 1.9.2: the ground, water, and small plants */
}

/* microseconds, for the per-frame budgets */
static uint32_t usec_now(void)
{
    static LARGE_INTEGER f;
    LARGE_INTEGER t;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (uint32_t)(t.QuadPart * 1000000 / f.QuadPart);
}

/* light level 0..15 to brightness; 0.7.4: the brightness setting picks the curve (normal is the old one) */
static int bright_now = 1;
static float lum(int l)
{
    if (bright_now == 0) return 0.03f + 0.97f * powf((float)l / 15.0f, 1.7f);
    if (bright_now == 2) return 0.18f + 0.82f * (float)l / 15.0f;
    return 0.07f + 0.93f * powf((float)l / 15.0f, 1.4f);
}

/* 0.7.4: full screen and vsync from the settings screen */
static int is_fullscreen(void) { return !(GetWindowLong(win.hwnd, GWL_STYLE) & WS_OVERLAPPEDWINDOW); }
static void set_fullscreen(int on) { if (is_fullscreen() != !!on) ow_win_fullscreen_toggle(&win); }
static void set_vsync(int on)
{
    typedef BOOL (WINAPI *swap_fn)(int);
    swap_fn f = (swap_fn)(void *)wglGetProcAddress("wglSwapIntervalEXT");
    if (f) f(on ? 1 : 0);
}

/* 0.9.7: a corner's brightness with smooth lighting: the open cells' light averaged, then its soft shadow */
static float corner_lum(const SmoothCorner *k, int dark, int flat)
{
    static const float AO[4] = { 1.0f, 0.80f, 0.66f, 0.54f };
    float sum = 0;
    int i;
    if (!k->n) return lum(flat) * AO[k->ao & 3];
    for (i = 0; i < k->n; i++) sum += lum(QUAD_LIGHT(k->l[i], dark));
    return sum / k->n * AO[k->ao & 3];
}

/* 0.7.3: sort the quads by texture once (a counting sort), then build both lists in one walk each.
 * 0.9.7: with smooth lighting each corner of a block's face takes its own light (quad_smooth) */
/* 1.9.2: water 0 is the ground without small plants, 1 the water, 2 the small plants alone (Small plants: Near draws them
 * only near) */
static int list_has(int t, int water)
{
    return IS_WATER_TEX(t) ? water == 1 : IS_SMALL_PLANT_TEX(t) ? water == 2 : water == 0;
}
static void compile(const World *w, const Column *col, int sy, const SecSlot *s, GLuint list, int water, int dark)
{
    static const float shade[6] = { 0.80f, 0.80f, 1.00f, 0.50f, 0.65f, 0.65f };
    static const Quad **order;
    static int order_cap;
    int start[T_COUNT + 1], fill[T_COUNT];
    const MeshChunk *c;
    int t, i, k, n = 0;
    memset(start, 0, sizeof(start));
    for (c = s->mesh; c; c = c->next) for (i = 0; i < c->n; i++) {
        t = QUAD_TEX(&c->q[i]);                         /* 1.3.1: 9 bits */
        if (t < T_COUNT && list_has(t, water)) { start[t + 1]++; n++; }
    }
    if (n > order_cap) {
        const Quad **o = (const Quad **)realloc((void *)order, sizeof(*order) * (size_t)n);
        if (!o) n = 0;
        else { order = o; order_cap = n; }
    }
    for (t = 0; t < T_COUNT; t++) { start[t + 1] += start[t]; fill[t] = start[t]; }
    if (n) for (c = s->mesh; c; c = c->next) for (i = 0; i < c->n; i++) {
        t = QUAD_TEX(&c->q[i]);
        if (t < T_COUNT && list_has(t, water)) order[fill[t]++] = &c->q[i];
    }
    glNewList(list, GL_COMPILE);
    for (t = 0; n && t < T_COUNT; t++) {
        if (start[t] == start[t + 1]) continue;
        glBindTexture(GL_TEXTURE_2D, tex[t]);
        glBegin(GL_QUADS);
        for (i = start[t]; i < start[t + 1]; i++) {
            const Quad *q = order[i];
            uint8_t pos[4][3], uv[4][2];
            uint16_t tc[4];
            float l = lum(QUAD_LIGHT(q->light, dark)) * shade[QUAD_FACE(q)], lc[4];
            int tinted, smooth;
            SmoothCorner sm[4];
            float lift;
            glColor3f(l, l, l);
            quad_corners(q, pos, uv);
            lift = quad_cover(q) ? 1.0f / 64 : 0.0f;       /* 1.9: leaf litter and wildflowers just over the ground */
            tinted = tint_corners(col, t, pos, tc);         /* 0.9.6: grass and leaves take their biome's colour */
            smooth = w->smooth && !water && quad_smooth(w, col, sy, q, sm);
            for (k = 0; k < 4; k++)
                lc[k] = smooth ? corner_lum(&sm[k], dark, QUAD_LIGHT(q->light, dark)) * shade[QUAD_FACE(q)] : l;
            for (k = 0; k < 4; k++) {
                if (tinted) glColor3f(lc[k] * (tc[k] & 31) / 31.0f, lc[k] * ((tc[k] >> 5) & 31) / 31.0f, lc[k] * ((tc[k] >> 10) & 31) / 31.0f);
                else if (smooth) glColor3f(lc[k], lc[k], lc[k]);
                glTexCoord2f(uv[k][0] * 0.25f, uv[k][1] * 0.25f);   /* quarter blocks */
                glVertex3f(pos[k][0] * 0.25f, pos[k][1] * 0.25f + lift, pos[k][2] * 0.25f);
            }
        }
        glEnd();
    }
    glEndList();
}

/* items on the ground: block items as small spinning cubes, other items as a spinning flat icon */
static void draw_drops(const Scene *sc, float ex, float ey, float ez)
{
    static const signed char cube[6][4][3] = {
        { {0,0,0},{0,1,0},{1,1,0},{1,0,0} }, { {0,0,1},{1,0,1},{1,1,1},{0,1,1} },
        { {0,1,0},{0,1,1},{1,1,1},{1,1,0} }, { {0,0,0},{1,0,0},{1,0,1},{0,0,1} },
        { {0,0,0},{0,0,1},{0,1,1},{0,1,0} }, { {1,0,0},{1,1,0},{1,1,1},{1,0,1} } };
    static const float uvs[4][2] = { {0,1},{0,0},{1,0},{1,1} };
    int i, f, v;
    if (!sc->drops) return;
    glDisable(GL_CULL_FACE);
    for (i = 0; i < DROP_MAX; i++) {
        const Drop *d = &sc->drops[i];
        int t, l;
        float b;
        if (!d->k.count || !world_point_seen(sc->w, fx_floor(d->x), fx_floor(d->y), fx_floor(d->z))) continue;
        l = QUAD_LIGHT(world_light(sc->w, fx_floor(d->x), fx_floor(d->y + FX_ONE / 4), fx_floor(d->z)), sc->dark);
        b = lum(l);
        t = item_icon_tex(d->k.item);
        glPushMatrix();
        glTranslatef(d->x / 4096.0f - ex, d->y / 4096.0f - ey + 0.13f, d->z / 4096.0f - ez);
        glRotatef((float)(d->age % 120) * 3.0f, 0, 1, 0);
        if (t >= 0) {
            glBindTexture(GL_TEXTURE_2D, tex[t]);
            glScalef(0.25f, 0.25f, 0.25f);
            glTranslatef(-0.5f, -0.5f, -0.5f);
            glBegin(GL_QUADS);
            for (f = 0; f < 6; f++) {
                float sh = f == 2 ? 1.0f : f == 3 ? 0.5f : 0.75f;
                item_color(t, b * sh);              /* 0.9.6 */
                for (v = 0; v < 4; v++) {
                    glTexCoord2f(uvs[v][0], uvs[v][1]);
                    glVertex3f(cube[f][v][0], cube[f][v][1], cube[f][v][2]);
                }
            }
            glEnd();
        } else if (d->k.item >= I_STICK && d->k.item < I_END) {
            glBindTexture(GL_TEXTURE_2D, icon_tex[d->k.item - I_STICK]);
            glColor3f(b, b, b);
            glBegin(GL_QUADS);
            glTexCoord2f(0, 1); glVertex3f(-0.2f, -0.13f, 0);
            glTexCoord2f(1, 1); glVertex3f(0.2f, -0.13f, 0);
            glTexCoord2f(1, 0); glVertex3f(0.2f, 0.27f, 0);
            glTexCoord2f(0, 0); glVertex3f(-0.2f, 0.27f, 0);
            glEnd();
        }
        glPopMatrix();
    }
    for (i = 0; sc->falls && i < FALL_MAX; i++) {      /* 0.6.1: falling sand and gravel, full size */
        const Fall *fb = &sc->falls[i];
        int t, l, flash;
        float b;
        if (!fb->id) continue;
        l = QUAD_LIGHT(world_light(sc->w, fx_floor(fb->x), fx_floor(fb->y + FX_ONE / 2), fx_floor(fb->z)), sc->dark);
        flash = fb->id == B_TNT && !((fb->fuse / 5) & 1);   /* 0.9: primed TNT flashes, as in Beta */
        b = lum(flash ? 15 : l);
        t = item_icon_tex(fb->id);
        if (t < 0) continue;
        glPushMatrix();
        glTranslatef(fb->x / 4096.0f - ex - 0.5f, fb->y / 4096.0f - ey, fb->z / 4096.0f - ez - 0.5f);
        glBindTexture(GL_TEXTURE_2D, tex[t]);
        glBegin(GL_QUADS);
        for (f = 0; f < 6; f++) {
            float sh = flash ? 1.0f : f == 2 ? 1.0f : f == 3 ? 0.5f : 0.75f;
            glColor3f(b * sh, b * sh, b * sh);
            for (v = 0; v < 4; v++) {
                glTexCoord2f(uvs[v][0], uvs[v][1]);
                glVertex3f(cube[f][v][0], cube[f][v][1], cube[f][v][2]);
            }
        }
        glEnd();
        glPopMatrix();
    }
    glColor3f(1, 1, 1);
    glEnable(GL_CULL_FACE);
}

/* 0.9: floating notes over note blocks and jukeboxes: a head and a stem turned to face the eye, full bright */
static void draw_notes(const Scene *sc, float ex, float ey, float ez)
{
    static const float Q[2][4] = { { -3, 0, 1, 3 }, { 0, 3, 1, 9 } };   /* x0 y0 x1 y1 in 1/16 blocks */
    int i, q;
    if (!sc->notes || !sc->nnotes) return;
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    for (i = 0; i < sc->nnotes; i++) {
        const NoteFx *n = &sc->notes[i];
        if (!world_point_seen(sc->w, fx_floor(n->x), fx_floor(n->y), fx_floor(n->z))) continue;
        glPushMatrix();
        glTranslatef(n->x / 4096.0f - ex, n->y / 4096.0f - ey, n->z / 4096.0f - ez);
        glRotatef(sc->yaw * 360.0f / 65536.0f, 0, 1, 0);
        glColor3f(n->r / 31.0f, n->g / 31.0f, n->b / 31.0f);
        glBegin(GL_QUADS);
        for (q = 0; q < 2; q++) {
            glVertex3f(Q[q][0] / 16.0f, Q[q][1] / 16.0f, 0); glVertex3f(Q[q][2] / 16.0f, Q[q][1] / 16.0f, 0);
            glVertex3f(Q[q][2] / 16.0f, Q[q][3] / 16.0f, 0); glVertex3f(Q[q][0] / 16.0f, Q[q][3] / 16.0f, 0);
        }
        glEnd();
        glPopMatrix();
    }
    glEnable(GL_CULL_FACE);
}

/* 0.6: creatures as a few coloured boxes, arrows as thin sticks */
static void box16(const MobBox *b, float r, float g, float bl, float light)
{
    static const signed char face[6][4][3] = {
        { {0,0,0},{0,1,0},{1,1,0},{1,0,0} }, { {0,0,1},{1,0,1},{1,1,1},{0,1,1} },
        { {0,1,0},{0,1,1},{1,1,1},{1,1,0} }, { {0,0,0},{1,0,0},{1,0,1},{0,0,1} },
        { {0,0,0},{0,0,1},{0,1,1},{0,1,0} }, { {1,0,0},{1,1,0},{1,1,1},{1,0,1} } };
    static const float sh[6] = { 0.65f, 0.8f, 1.0f, 0.5f, 0.7f, 0.7f };
    float lo[3], hi[3];
    int f, v;
    lo[0] = b->x0 / 16.0f; lo[1] = b->y0 / 16.0f; lo[2] = b->z0 / 16.0f;
    hi[0] = b->x1 / 16.0f; hi[1] = b->y1 / 16.0f; hi[2] = b->z1 / 16.0f;
    for (f = 0; f < 6; f++) {
        float k = sh[f] * light;
        glColor3f(r * k, g * k, bl * k);
        for (v = 0; v < 4; v++)
            glVertex3f(face[f][v][0] ? hi[0] : lo[0], face[f][v][1] ? hi[1] : lo[1], face[f][v][2] ? hi[2] : lo[2]);
    }
}

#include "skin_gl.h"                                /* 1.9.8: painted creatures */
static void draw_mobs(const Scene *sc, float ex, float ey, float ez)
{
    static const MobBox STICK = { -1, -1, -5, 1, 1, 5, 18, 13, 7, 0 };
    static const MobBox FLARE = { -3, -3, -3, 3, 3, 3, 31, 8, 5, 0 };   /* 1.9.8 */
    static const MobBox EGG = { -1, -1, -1, 1, 2, 1, 31, 30, 27, 0 };
    static const MobBox SOUL[2] = { { -2, -2, -2, 2, 3, 3, 27, 31, 31, 0 }, { -3, -1, -5, 3, 2, 1, 11, 27, 28, 0 } };
    int i, j, n;
    if (!sc->mobs) return;
    glDisable(GL_TEXTURE_2D);
    for (i = 0; i < MOB_MAX; i++) {
        const Mob *m = &sc->mobs[i];
        const MobBox *bx;
        float light;
        int l, scale;
        if (!m->health || !world_point_seen(sc->w, fx_floor(m->b.x), fx_floor(m->b.y), fx_floor(m->b.z))) continue;   /* 0.7.5: behind walls */
        n = mob_model(m, &bx, &scale);
        l = QUAD_LIGHT(world_light(sc->w, fx_floor(m->b.x), fx_floor(m->b.y + FX_ONE / 2), fx_floor(m->b.z)), sc->dark);
        light = lum(l);
        glPushMatrix();
        glTranslatef(m->b.x / 4096.0f - ex, m->b.y / 4096.0f - ey, m->b.z / 4096.0f - ez);
        glRotatef(m->b.yaw * 360.0f / 65536.0f, 0, 1, 0);
        if (scale > 1) glScalef((float)scale, (float)scale, (float)scale);   /* big slimes */
        if (skin_draw(m, sc->poses ? &sc->poses[i] : NULL, light)) { glPopMatrix(); continue; }   /* 1.9.8 */
        glBegin(GL_QUADS);
        for (j = 0; j < n; j++) {
            float r = bx[j].r / 31.0f, g = bx[j].g / 31.0f, b = bx[j].b / 31.0f;
            if (m->hurt) { r = 1.0f; g *= 0.5f; b *= 0.5f; }                 /* just hit: red */
            else if (m->flags & MF_BURNING) { r = 1.0f; g = g * 0.6f + 0.3f; b *= 0.3f; }
            box16(&bx[j], r, g, b, bx[j].pad == 3 ? 1.0f : light);   /* 1.8.5: a glowing detail at full light */
        }
        glEnd();
        glPopMatrix();
    }
    for (i = 0; sc->arrows && i < ARROW_MAX; i++) {
        const Arrow *a = &sc->arrows[i];
        if (!a->age || !world_point_seen(sc->w, fx_floor(a->x), fx_floor(a->y), fx_floor(a->z))) continue;
        if (a->from == ARROW_BOBBER) {                  /* 0.8: a red and white bobber, ducking under on a bite, and its line */
            static const MobBox TOP = { -1, 0, -1, 1, 2, 1, 30, 4, 4, 0 }, BOT = { -1, -2, -1, 1, 0, 1, 31, 31, 31, 0 };
            float bx = a->x / 4096.0f - ex, by = a->y / 4096.0f - ey - (BOBBER_BITING(a) ? 0.12f : 0.0f), bz = a->z / 4096.0f - ez;
            float yw = sc->yaw * 6.2831853f / 65536.0f, pt = sc->pitch * 6.2831853f / 65536.0f;
            float fx = sinf(yw) * cosf(pt), fy = sinf(pt), fz = cosf(yw) * cosf(pt), rx = -cosf(yw), rz = sinf(yw);
            glPushMatrix();
            glTranslatef(bx, by, bz);
            glBegin(GL_QUADS);
            box16(&TOP, 0.95f, 0.15f, 0.12f, 1.0f);
            box16(&BOT, 0.95f, 0.95f, 0.95f, 1.0f);
            glEnd();
            glPopMatrix();
            glColor3f(0.1f, 0.1f, 0.1f);
            glLineWidth(1.0f);
            glBegin(GL_LINES);
            glVertex3f(fx * 0.7f + rx * 0.3f, fy * 0.7f - 0.2f, fz * 0.7f + rz * 0.3f);   /* the rod's tip, by the hand */
            glVertex3f(bx, by + 0.12f, bz);
            glEnd();
            continue;
        }
        glPushMatrix();
        glTranslatef(a->x / 4096.0f - ex, a->y / 4096.0f - ey, a->z / 4096.0f - ez);
        glRotatef(yaw_toward(a->vx, a->vz) * 360.0f / 65536.0f, 0, 1, 0);
        glBegin(GL_QUADS);
        if (a->from == ARROW_EGG || a->from == ARROW_SNOWBALL) box16(&EGG, 1.0f, 0.97f, a->from == ARROW_EGG ? 0.88f : 1.0f, 1.0f);   /* a thrown egg or snowball */
        else if (a->from == ARROW_FLARE) box16(&FLARE, 1.0f, 0.25f + 0.1f * (float)(a->age & 3), 0.16f, 1.0f);   /* 1.9.8 */
        else if (a->from == ARROW_FIREBALL || a->from == ARROW_FIREBALL_BACK) {   /* 1.9.8: a soul flame, bright in a paler shell */
            box16(&SOUL[0], 0.85f, 1.0f, 1.0f, 1.0f);
            box16(&SOUL[1], 0.35f, 0.85f, 0.88f, 1.0f);
        } else box16(&STICK, STICK.r / 31.0f, STICK.g / 31.0f, STICK.b / 31.0f, 1.0f);
        glEnd();
        glPopMatrix();
    }
    glColor3f(1, 1, 1);
}

/* 0.9.6: the sky behind everything, drawn first with no depth: the dome with its sunrise band, the stars, the moon
 * and the sun, the last three added on (shapes from app.c). The eye is at the origin, turned, not moved */
static void draw_sky(const SkyLook *k)
{
    static SkyVert dome[SKY_SEGS_PC * (6 - 1)][4];
    static fx32 st[SKY_STARS_PC][4][3];
    fx32 q[4][3];
    const fx32 R = FXI(100);
    int n, i, v;
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    n = sky_dome(k, SKY_SEGS_PC, 0, R, SKY_SEGS_PC * 5, dome);
    glBegin(GL_QUADS);
    for (i = 0; i < n; i++) for (v = 0; v < 4; v++) {
        glColor3ub(dome[i][v].c[0], dome[i][v].c[1], dome[i][v].c[2]);
        glVertex3f(dome[i][v].p[0] / 4096.0f, dome[i][v].p[1] / 4096.0f, dome[i][v].p[2] / 4096.0f);
    }
    glEnd();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);              /* light added to the sky, as Beta's */
    if ((n = sky_stars(k, SKY_STARS_PC, R, 410, st)) != 0) {   /* 0.1 to 0.2 blocks at 100: a pixel or two */
        glColor4f(1, 1, 1, k->star_a / 255.0f);
        glBegin(GL_QUADS);
        for (i = 0; i < n; i++) for (v = 0; v < 4; v++) glVertex3f(st[i][v][0] / 4096.0f, st[i][v][1] / 4096.0f, st[i][v][2] / 4096.0f);
        glEnd();
    }
    glEnable(GL_TEXTURE_2D);
    for (i = 1; i >= 0; i--) {                      /* the moon, then the sun */
        static const float UV[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
        if (!sky_body(k, i, R, q)) continue;
        glBindTexture(GL_TEXTURE_2D, sky_tex[i]);
        glColor4f(1, 1, 1, (i ? k->moon_a : k->sun_a) / 255.0f);
        glBegin(GL_QUADS);
        for (v = 0; v < 4; v++) { glTexCoord2f(UV[v][0], UV[v][1]); glVertex3f(q[v][0] / 4096.0f, q[v][1] / 4096.0f, q[v][2] / 4096.0f); }
        glEnd();
    }
    glDisable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_ALPHA_TEST);
    glEnable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FOG);
    glColor4f(1, 1, 1, 1);
}

/* 0.9.6: the clouds, after the ground: 3D boxes (only their outer faces, shaded by side) or flat ones, fading
 * into the fog toward their edge */
static void draw_clouds(const Scene *sc, const SkyLook *k, int range)
{
    static CloudBox b[2048];
    static const float SH[6] = { 1.0f, 0.72f, 0.9f, 0.9f, 0.8f, 0.8f };   /* top, bottom, -x, +x, -z, +z */
    float a = k->cloud_a / 255.0f;
    int n, i, f;
    if (!sc->clouds || (n = cloud_boxes(sc, range, sc->clouds == 1, 2048, b)) == 0) return;
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glFogf(GL_FOG_START, range * 0.45f);
    glFogf(GL_FOG_END, (float)range);
    if (sc->clouds == 1) glDisable(GL_CULL_FACE);
    glBegin(GL_QUADS);
    for (i = 0; i < n; i++) {
        float x0 = b[i].x0 / 4096.0f, x1 = b[i].x1 / 4096.0f, z0 = b[i].z0 / 4096.0f, z1 = b[i].z1 / 4096.0f;
        float y0 = b[i].y0 / 4096.0f, y1 = b[i].y1 / 4096.0f;
        if (sc->clouds == 1) {                      /* flat: one sheet at the layer's foot */
            glColor4f(k->cloud[0] / 255.0f, k->cloud[1] / 255.0f, k->cloud[2] / 255.0f, a);
            glVertex3f(x0, y0, z0); glVertex3f(x1, y0, z0); glVertex3f(x1, y0, z1); glVertex3f(x0, y0, z1);
            continue;
        }
        for (f = 0; f < 6; f++) {
            if (f >= 2 && !(b[i].open & (1 << (f - 2)))) continue;   /* a side against more cloud */
            glColor4f(k->cloud[0] * SH[f] / 255.0f, k->cloud[1] * SH[f] / 255.0f, k->cloud[2] * SH[f] / 255.0f, a);
            switch (f) {                            /* each wound counter-clockwise seen from outside */
            case 0: glVertex3f(x0, y1, z0); glVertex3f(x0, y1, z1); glVertex3f(x1, y1, z1); glVertex3f(x1, y1, z0); break;
            case 1: glVertex3f(x0, y0, z0); glVertex3f(x1, y0, z0); glVertex3f(x1, y0, z1); glVertex3f(x0, y0, z1); break;
            case 2: glVertex3f(x0, y0, z0); glVertex3f(x0, y0, z1); glVertex3f(x0, y1, z1); glVertex3f(x0, y1, z0); break;
            case 3: glVertex3f(x1, y0, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y1, z1); glVertex3f(x1, y0, z1); break;
            case 4: glVertex3f(x0, y0, z0); glVertex3f(x0, y1, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y0, z0); break;
            default: glVertex3f(x0, y0, z1); glVertex3f(x1, y0, z1); glVertex3f(x1, y1, z1); glVertex3f(x0, y1, z1); break;
            }
        }
    }
    glEnd();
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glEnable(GL_ALPHA_TEST);
    glEnable(GL_TEXTURE_2D);
    glColor4f(1, 1, 1, 1);
}

/* 0.9: rain streaks or snowflakes around the eye, and a lightning bolt (shapes from app.c) */
static void draw_weather(const Scene *sc, float ex, float ey, float ez)
{
    static fx32 q[WEATHER_PC][4][3];
    fx32 b[BOLT_SEGS][4][3];
    int n, i, k;
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    n = sc->rain ? weather_quads(sc, WEATHER_PC, q) : 0;
    if (n) {
        if (sc->fall == 2) glColor4f(1.0f, 1.0f, 1.0f, 0.9f);
        else glColor4f(0.62f, 0.68f, 0.85f, 0.5f);
        glBegin(GL_QUADS);
        for (i = 0; i < n; i++) for (k = 0; k < 4; k++) glVertex3f(q[i][k][0] / 4096.0f, q[i][k][1] / 4096.0f, q[i][k][2] / 4096.0f);
        glEnd();
    }
    if ((n = bolt_quads(sc, b)) != 0) {
        float bx = (sc->bolt_x + 0.5f) - ex, by = (float)sc->bolt_y - ey, bz = (sc->bolt_z + 0.5f) - ez;
        glDisable(GL_FOG);                          /* it lights the sky: no fading into it */
        glColor4f(0.9f, 0.92f, 1.0f, 0.95f);
        glBegin(GL_QUADS);
        for (i = 0; i < n; i++) for (k = 0; k < 4; k++)
            glVertex3f(bx + b[i][k][0] / 4096.0f, by + b[i][k][1] / 4096.0f, bz + b[i][k][2] / 4096.0f);
        glEnd();
        glEnable(GL_FOG);
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_ALPHA_TEST);
    glEnable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glColor4f(1, 1, 1, 1);
}

/* 0.9.7: the paintings bigger than a block (and the new single ones): each picture as one quad, 1/16 block out
 * from its wall, lit by the light at its middle; the mesh draws nothing for their cells */
static void draw_paintings(const Scene *sc, float ex, float ey, float ez)
{
    int i, j;
    if (!sc->ents) return;
    glEnable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    for (i = 0; i < ENT_MAX; i++) {
        const BlockEnt *e = &sc->ents[i];
        fx32 q[4][3];
        int32_t mid[3];
        int k;
        float dx, dz, b, v1;
        if (e->kind != ENT_PAINTING) continue;
        dx = e->x + 0.5f - ex; dz = e->z + 0.5f - ez;
        if (dx * dx + dz * dz > 160 * 160 || !painting_quad(sc->w, e, FX_ONE / 16, q, &k, mid)) continue;
        if (!world_point_seen(sc->w, mid[0], mid[1], mid[2])) continue;
        b = lum(QUAD_LIGHT(world_light(sc->w, mid[0], mid[1], mid[2]), sc->dark)) * (q[0][0] != q[1][0] ? 0.65f : 0.80f);
        v1 = PAINT_H[k] == 3 ? 0.75f : 1.0f;            /* a 4 x 3 picture fills 48 of its texture's 64 rows */
        glBindTexture(GL_TEXTURE_2D, paint_gl[k]);
        glColor3f(b, b, b);
        glBegin(GL_QUADS);
        for (j = 0; j < 4; j++) {
            glTexCoord2f(j == 1 || j == 2 ? 1.0f : 0.0f, j < 2 ? 0.0f : v1);
            glVertex3f(q[j][0] / 4096.0f - ex, q[j][1] / 4096.0f - ey, q[j][2] / 4096.0f - ez);
        }
        glEnd();
    }
    glEnable(GL_CULL_FACE);
    glColor3f(1, 1, 1);
}

/* 0.8: the writing on signs within 16 blocks: letters from the font texture, just in front of the board.
 * 0.9.7: the boards of signs turned between the four ways (the mesh draws only their posts), writing that faces the
 * way the sign does, in its dye's colour, lit like the board or, with glowstone dust, full bright */
static void draw_signs(const Scene *sc, float ex, float ey, float ez)
{
    static const float F[4][3] = { { 0, 0, 1 }, { 0, 0, -1 }, { 1, 0, 0 }, { -1, 0, 0 } };   /* south, north, east, west */
    int i, ln, k;
    if (!sc->ents) return;
    glEnable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glBindTexture(GL_TEXTURE_2D, tex[T_SIGN]);
    glBegin(GL_QUADS);
    for (i = 0; i < ENT_MAX; i++) {
        const BlockEnt *e = &sc->ents[i];
        fx32 q[4][3];
        float dx, dz, b;
        int j;
        if (e->kind != ENT_SIGN) continue;
        dx = e->x + 0.5f - ex; dz = e->z + 0.5f - ez;
        if (dx * dx + dz * dz > 96 * 96 || !world_point_seen(sc->w, e->x, e->y, e->z) || !sign_board_quad(sc->w, e, q)) continue;
        b = lum(QUAD_LIGHT(world_light(sc->w, e->x, e->y, e->z), sc->dark)) * 0.8f;
        glColor3f(b, b, b);
        for (j = 0; j < 4; j++) {
            glTexCoord2f(j == 1 || j == 2 ? 1.0f : 0.0f, j < 2 ? 0.0f : 0.5f);
            glVertex3f(q[j][0] / 4096.0f - ex, q[j][1] / 4096.0f - ey, q[j][2] / 4096.0f - ez);
        }
    }
    glEnd();
    glBindTexture(GL_TEXTURE_2D, font_tex);
    glBegin(GL_QUADS);
    for (i = 0; i < ENT_MAX; i++) {
        const BlockEnt *e = &sc->ents[i];
        float cx, cy, cz, dx, dz, rx, rz, fx, fz, lv;
        int wall, f, rot;
        uint16_t ink;
        if (e->kind != ENT_SIGN) continue;
        dx = e->x + 0.5f - ex; dz = e->z + 0.5f - ez;
        if (dx * dx + dz * dz > 16 * 16 || !world_point_seen(sc->w, e->x, e->y, e->z)) continue;
        f = sign_facing(world_get(sc->w, e->x, e->y, e->z), &wall);
        if (f < 0) continue;
        rot = sign_rot16(world_get(sc->w, e->x, e->y, e->z));
        fx = F[f][0]; fz = F[f][2];
        if (!wall && (rot & 3)) { fx = -sinf(rot * 0.39269908f); fz = cosf(rot * 0.39269908f); }   /* 22.5 degrees a step */
        ink = sign_ink(e);
        lv = sign_glows(e) ? 1.0f : lum(QUAD_LIGHT(world_light(sc->w, e->x, e->y, e->z), sc->dark));
        glColor3f((ink & 31) / 31.0f * lv, ((ink >> 5) & 31) / 31.0f * lv, ((ink >> 10) & 31) / 31.0f * lv);
        cx = e->x + 0.5f - ex; cy = e->y + (wall ? 0.5f : 0.75f) - ey; cz = e->z + 0.5f - ez;
        if (wall) { cx -= fx * 0.25f; cz -= fz * 0.25f; }
        cx += fx * 0.02f; cz += fz * 0.02f;
        rx = fz; rz = -fx;                                 /* to the right, for someone reading it */
        for (ln = 0; ln < SIGN_LINES; ln++) {
            char t[SIGN_COLS + 1];
            int n = sign_line(e, ln, t);
            float y1 = cy + 0.2f - ln * 0.1f, y0 = y1 - 0.1f, x = -n * 0.06f / 2;
            for (k = 0; k < n; k++, x += 0.06f) {
                int g = (unsigned char)t[k] - 32;
                float u0 = (g % 16) * 8 / 128.0f, v0 = (g / 16) * 16 / 128.0f, u1 = u0 + 6 / 128.0f, v1 = v0 + 10 / 128.0f;
                if (g <= 0 || g >= 95) continue;
                glTexCoord2f(u0, v1); glVertex3f(cx + rx * x, y0, cz + rz * x);
                glTexCoord2f(u1, v1); glVertex3f(cx + rx * (x + 0.06f), y0, cz + rz * (x + 0.06f));
                glTexCoord2f(u1, v0); glVertex3f(cx + rx * (x + 0.06f), y1, cz + rz * (x + 0.06f));
                glTexCoord2f(u0, v0); glVertex3f(cx + rx * x, y1, cz + rz * x);
            }
        }
    }
    glEnd();
    glEnable(GL_CULL_FACE);
    glColor3f(1, 1, 1);
}

#include "move_gl.h"                    /* 1.9.8 */

/* the picture of what the hand holds, bound */
static void bind_held(const Scene *sc)
{
    static GLuint stub_tex;
    static item_t stub_of;
    static uint32_t stub_rev;
    if (sc->held_worn) {                             /* 1.6.5: a worn-out tool's stub, drawn when it's first held */
        if (!stub_tex) glGenTextures(1, &stub_tex);
        glBindTexture(GL_TEXTURE_2D, stub_tex);
        if (stub_of != sc->held || stub_rev != pack_rev()) {
            uint16_t px[256];
            uint8_t rgba[256 * 4];
            int i;
            pack_stub(sc->held, px);
            for (i = 0; i < 256; i++) {
                rgba[i * 4] = (uint8_t)((px[i] & 31) * 255 / 31);
                rgba[i * 4 + 1] = (uint8_t)(((px[i] >> 5) & 31) * 255 / 31);
                rgba[i * 4 + 2] = (uint8_t)(((px[i] >> 10) & 31) * 255 / 31);
                rgba[i * 4 + 3] = (uint8_t)((px[i] & 0x8000) ? 255 : 0);
            }
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
            stub_of = sc->held;
            stub_rev = pack_rev();
        }
    } else glBindTexture(GL_TEXTURE_2D, sc->pull ? bow_tex(sc->pull) : icon_tex[sc->held - I_STICK]);   /* 1.9.8: pull */
}

/* 0.7.3: the player's own hand at the bottom right, holding a block as a small cube, an item as its picture, or bare.
 * It swings forward when the player hits or places. Drawn last, over everything, so a wall never cuts into it */
static void draw_hand(const Scene *sc)
{
    static const signed char cube[6][4][3] = {
        { {0,0,0},{0,1,0},{1,1,0},{1,0,0} }, { {0,0,1},{1,0,1},{1,1,1},{0,1,1} },
        { {0,1,0},{0,1,1},{1,1,1},{1,1,0} }, { {0,0,0},{1,0,0},{1,0,1},{0,0,1} },
        { {0,0,0},{0,0,1},{0,1,1},{0,1,0} }, { {1,0,0},{1,1,0},{1,1,1},{1,0,1} } };
    static const float uvs[4][2] = { {0,1},{0,0},{1,0},{1,1} };
    static const MobBox ARM = { -2, -2, -12, 2, 2, 0, 27, 20, 15, 0 };   /* 4 x 4 x 12 sixteenths, skin coloured */
    const HandPose *hp = &sc->pose;                      /* 1.9.8 */
    int l = QUAD_LIGHT(world_light(sc->w, fx_floor(sc->ex), fx_floor(sc->ey), fx_floor(sc->ez)), sc->dark);
    float b = lum(l);
    int t = sc->held ? item_icon_tex(sc->held) : -1, f, v;
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glTranslatef((hp->at[0] + sc->hand[0]) / 4096.0f, (hp->at[1] + sc->hand[1]) / 4096.0f, (hp->at[2] + sc->hand[2]) / 4096.0f);
    glRotatef(hp->turn[1] * 360.0f / 65536, 0, 1, 0);
    glRotatef(hp->turn[0] * 360.0f / 65536, 1, 0, 0);
    glRotatef(hp->turn[2] * 360.0f / 65536, 0, 0, 1);
    if (t >= 0) {                                        /* a block */
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, tex[t]);
        glRotatef(45.0f, 0, 1, 0);
        glScalef(0.4f, 0.4f, 0.4f);
        glTranslatef(-0.5f, -0.5f, -0.5f);
        glBegin(GL_QUADS);
        for (f = 0; f < 6; f++) {
            float sh = f == 2 ? 1.0f : f == 3 ? 0.5f : 0.75f;
            item_color(t, b * sh);              /* 0.9.6 */
            for (v = 0; v < 4; v++) {
                glTexCoord2f(uvs[v][0], uvs[v][1]);
                glVertex3f(cube[f][v][0], cube[f][v][1], cube[f][v][2]);
            }
        }
        glEnd();
    } else if (sc->held >= I_STICK && sc->held < I_END) {   /* an item: its picture, held up at a slant */
        glEnable(GL_TEXTURE_2D);
        bind_held(sc);
        if (hp->tool) {                                  /* 1.9.8: turned over, about its handle's end, and as thick as a dot */
            float S = HAND_TOOL / 4096.0f, x1 = S * 2.5f / 16, y0 = -S * 1.5f / 16;
            glBegin(GL_QUADS);
            for (v = 5; v >= 0; v--) {
                float z = -v * S / 80, c = v ? b * 0.62f : b;
                glColor3f(c, c, c);
                glTexCoord2f(1, 1); glVertex3f(x1 - S, y0, z);
                glTexCoord2f(0, 1); glVertex3f(x1, y0, z);
                glTexCoord2f(0, 0); glVertex3f(x1, y0 + S, z);
                glTexCoord2f(1, 0); glVertex3f(x1 - S, y0 + S, z);
            }
            glEnd();
        } else {
        glRotatef(-20.0f, 0, 1, 0);
        glColor3f(b, b, b);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 1); glVertex3f(-0.25f, -0.2f, 0);
        glTexCoord2f(1, 1); glVertex3f(0.25f, -0.2f, 0);
        glTexCoord2f(1, 0); glVertex3f(0.25f, 0.3f, 0);
        glTexCoord2f(0, 0); glVertex3f(-0.25f, 0.3f, 0);
        glEnd();
        }
    } else {                                             /* the bare arm, reaching in from the corner */
        glDisable(GL_TEXTURE_2D);
        glTranslatef(0.1f, -0.15f, 0.45f);
        glRotatef(20.0f, 1, 0, 0);
        glRotatef(-15.0f, 0, 1, 0);
        glScalef(1.6f, 1.6f, 1.6f);
        glBegin(GL_QUADS);
        box16(&ARM, ARM.r / 31.0f, ARM.g / 31.0f, ARM.b / 31.0f, b);
        glEnd();
    }
    glPopMatrix();
    glColor3f(1, 1, 1);
    glEnable(GL_CULL_FACE);
    glDisable(GL_TEXTURE_2D);
}

/* 1.9.8: you, from outside: your body, the armor on it and what you hold (app/body.h) */
static void draw_body(const Scene *sc, float ex, float ey, float ez)
{
    static const float SH[6] = { 0.65f, 0.8f, 1.0f, 0.5f, 0.7f, 0.7f };
    const Body *y = &sc->body;
    SkinLook l;
    BodyHeld h;
    int i, f, v, t = sc->held ? item_icon_tex(sc->held) : -1;
    float b = lum(QUAD_LIGHT(world_light(sc->w, fx_floor(y->x), fx_floor(y->y + EYE_H), fx_floor(y->z)), sc->dark));
    glPushMatrix();
    glTranslatef(y->x / 4096.0f - ex, y->y / 4096.0f - ey, y->z / 4096.0f - ez);
    glRotatef(y->yaw * 360.0f / 65536.0f, 0, 1, 0);
    for (i = 0; i <= ARMOR_N; i++) if (skin_you(y->wear, i, &l)) { l.flash = y->flash; skin_show(&l, &y->pose, b); }
    glEnable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    for (i = 0; i < 6; i++) {                            /* a picture is as thick as a dot; a block has its six faces at once */
        body_held(sc, i, &h);
        if (!h.kind || (h.kind == 2 && i)) break;
        if (h.kind == 2) glBindTexture(GL_TEXTURE_2D, tex[t]); else if (!i) bind_held(sc);
        glBegin(GL_QUADS);
        for (f = 0; f < h.n; f++) {
            float k = h.kind == 2 ? b * SH[f] : i == 0 || i == 5 ? b : b * 0.62f;
            if (h.kind == 2) item_color(t, k); else glColor3f(k, k, k);
            for (v = 0; v < 4; v++) { glTexCoord2f(h.uv[v][0], h.uv[v][1]); glVertex3f(h.q[f][v][0] / 4096.0f, h.q[f][v][1] / 4096.0f, h.q[f][v][2] / 4096.0f); }
        }
        glEnd();
    }
    glEnable(GL_CULL_FACE);
    glDisable(GL_TEXTURE_2D);
    glColor3f(1, 1, 1);
    glPopMatrix();
}

/* 0.9.6: what lies on the world's faces: soft shadows under creatures and drops (FX_SHADOW_PC, nearest first) and the
 * dug block's cracks. See-through, pulled a little toward the eye so they never flicker into the faces under them */
static void draw_marks(const Scene *sc)
{
    static FxShadow sh[FX_SHADOW_PC];
    static const float uvs[4][2] = { {0,0},{1,0},{1,1},{0,1} };
    fx32 cq[3][4][3];
    uint8_t cuv[3][4][2];
    int n, i, k;
    glEnable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f, -2.0f);
    if ((n = fx_shadow_quads(sc, FX_SHADOW_PC, sh)) != 0) {
        glBindTexture(GL_TEXTURE_2D, shadow_gl);
        glBegin(GL_QUADS);
        for (i = 0; i < n; i++) {
            glColor4f(0, 0, 0, sh[i].alpha / 18.0f);
            for (k = 0; k < 4; k++) {
                glTexCoord2f(uvs[k][0], uvs[k][1]);
                glVertex3f(sh[i].q[k][0] / 4096.0f, sh[i].q[k][1] / 4096.0f, sh[i].q[k][2] / 4096.0f);
            }
        }
        glEnd();
    }
    if (sc->crack && (n = crack_quads(sc, cq, cuv)) != 0) {
        float l = lum(QUAD_LIGHT(world_light(sc->w, fx_floor(sc->ex), fx_floor(sc->ey), fx_floor(sc->ez)), sc->dark));
        glBindTexture(GL_TEXTURE_2D, crack_gl[sc->crack - 1]);
        glColor4f(l, l, l, 1);
        glBegin(GL_QUADS);
        for (i = 0; i < n; i++) for (k = 0; k < 4; k++) {
            glTexCoord2f(cuv[i][k][0] / 16.0f, cuv[i][k][1] / 16.0f);
            glVertex3f(cq[i][k][0] / 4096.0f, cq[i][k][1] / 4096.0f, cq[i][k][2] / 4096.0f);
        }
        glEnd();
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_ALPHA_TEST);
    glEnable(GL_CULL_FACE);
    glColor4f(1, 1, 1, 1);
}

/* 0.9.6: particles, small squares facing the eye: the solid bits first, then smoke, splashes and the like blended */
static void draw_particles(const Scene *sc)
{
    static FxQuad q[FX_PART_PC];
    int n, i, k, pass;
    if (sc->fx == FX_OFF || !(n = fx_particle_quads(sc, FX_PART_PC, q))) return;
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    for (pass = 0; pass < 2; pass++) {
        if (pass) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
        glBegin(GL_QUADS);
        for (i = 0; i < n; i++) {
            float l;
            if ((q[i].alpha < 31) != pass) continue;
            l = lum(q[i].light);
            glColor4f((q[i].col & 31) / 31.0f * l, ((q[i].col >> 5) & 31) / 31.0f * l, ((q[i].col >> 10) & 31) / 31.0f * l,
                      q[i].alpha / 31.0f);
            for (k = 0; k < 4; k++) glVertex3f(q[i].q[k][0] / 4096.0f, q[i].q[k][1] / 4096.0f, q[i].q[k][2] / 4096.0f);
        }
        glEnd();
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_ALPHA_TEST);
    glEnable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glColor4f(1, 1, 1, 1);
}

static void draw_world(const Scene *sc, int *quads)
{
    static int visible[SLOTS];
    World *w = sc->w;
    int n = 0, i, sy, pass;
    float ex = sc->ex / 4096.0f, ey = sc->ey / 4096.0f, ez = sc->ez / 4096.0f;
    float half = (float)(sc->fov >= 10 && sc->fov <= 120 ? sc->fov : 70) * 0.5f * 3.14159265f / 180.0f;
    float aspect = (float)win_w / (float)win_h, top = 0.05f * tanf(half);
    fx32 tan_y = (fx32)(tanf(half) * 4096.0f), tan_x = (fx32)(tan_y * aspect);   /* 0.7.4: the field of view setting */
    int key = sc->dark * 4 + sc->bright;           /* faces are baked for one darkness and one brightness */
    float far_d = (float)((w->radius - 1) * 16);
    float night = sc->dark / 11.0f;
    GLfloat fog[4];
    float fog_s, fog_e;                             /* 1.6.5: where the fog starts and ends */
    SkyLook sky;                                    /* 0.9.6 */
    static int stale[SLOTS];
    static int32_t stale_d[SLOTS];
    int nstale;
    uint32_t t0;

    bright_now = sc->bright;
    /* the sky goes from day blue to night blue; lit faces were baked for one darkness, so rebuild them */
    fog[0] = 0.55f + (0.02f - 0.55f) * night;
    fog[1] = 0.72f + (0.03f - 0.72f) * night;
    fog[2] = 0.95f + (0.08f - 0.95f) * night;
    fog[3] = 1.0f;
    if (sc->rain || sc->bolt) {                         /* 0.9: grey in the rain, darker in a storm, white in a flash */
        int c[3], k;
        for (k = 0; k < 3; k++) c[k] = (int)(fog[k] * 1000.0f);
        weather_sky(sc, c, 1000);
        for (k = 0; k < 3; k++) fog[k] = c[k] / 1000.0f;
    }

    sky_look(sc, &sky);                                 /* 0.9.6: the sky's own colours, smooth through dusk */
    if (sky.show) for (i = 0; i < 3; i++) fog[i] = sky.fog[i] / 255.0f;
    if (sc->underground) { fog[0] = 0.02f; fog[1] = 0.02f; fog[2] = 0.03f; }
    if (sc->nether) { fog[0] = 0.28f; fog[1] = 0.06f; fog[2] = 0.03f; }
    if (sc->in_water == 2) { fog[0] = 0.80f; fog[1] = 0.25f; fog[2] = 0.02f; }
    else if (sc->in_water) { fog[0] = 0.05f; fog[1] = 0.15f; fog[2] = 0.40f; }
    glClearColor(fog[0], fog[1], fog[2], 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-top * aspect, top * aspect, -top, top, 0.05, 600.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glRotatef(-sc->pitch * 360.0f / 65536.0f, 1, 0, 0);
    glRotatef(180.0f - sc->yaw * 360.0f / 65536.0f, 0, 1, 0);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.3f);
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    fog_s = far_d * 0.6f; fog_e = far_d * 1.15f;
    if (sc->underground && !sc->nether && sc->w && W_TALL(sc->w) && sc->ey < 0) {   /* 1.6.5: deep caves close in, a haze in the dark */
        float d = (float)-sc->ey / (4096.0f * 64.0f);
        if (d > 1) d = 1;
        fog_s += (18.0f - fog_s) * d;
        fog_e += (56.0f - fog_e) * d;
    }
    glFogf(GL_FOG_START, sc->in_water == 2 ? 0.2f : sc->in_water ? 2.0f : fog_s);
    glFogf(GL_FOG_END, sc->in_water == 2 ? 3.0f : sc->in_water ? 24.0f : fog_e);
    glFogfv(GL_FOG_COLOR, fog);
    if (sky.show) draw_sky(&sky);                       /* 0.9.6 */

    /* 0.7.3: rebuilding every list in one frame (at dusk, or when many sections change) froze the game.
     * Now stale sections are rebuilt nearest first within a time budget; the rest keep drawing their
     * old list for a few frames. A list left by another column in the same slot is never drawn. */
    *quads = 0;
    nstale = 0;
    for (i = 0; i < w->dim * w->dim; i++) {
        Column *c = &w->cols[i];
        if (!c->loaded) continue;
        for (sy = W_SY0(w); sy < W_SY1(w); sy++) {
            SecSlot *s = c->sec[sy];
            int id = SEC_ID(i, sy), mine;
            fx32 vx = FXI(c->cx * 16 + 8) - sc->ex, vy = FXI(sy * 16 + 8) - sc->ey, vz = FXI(c->cz * 16 + 8) - sc->ez;
            if (!s->quads || !WORLD_SEEN(w, s)) continue;     /* 0.7.5: hidden behind solid ground */
            if (!view_visible(vx, vy, vz, sc->yaw, sc->pitch, tan_x, tan_y)) continue;
            mine = cache_ok[id] && cache_col[id] == c->serial;
            if (!mine || cache_rev[id] != s->rev || cache_dark[id] != key) {
                int32_t dx = fx_floor(vx), dy = fx_floor(vy), dz = fx_floor(vz), d = dx * dx + dy * dy + dz * dz, j;
                for (j = nstale++; j > 0 && stale_d[j - 1] > d; j--) { stale[j] = stale[j - 1]; stale_d[j] = stale_d[j - 1]; }
                stale[j] = id;
                stale_d[j] = d;
                if (!mine) continue;            /* nothing of this column to draw yet */
            }
            visible[n++] = id;
            *quads += s->quads;
        }
    }
    t0 = usec_now();
    for (i = 0; i < nstale; i++) {
        int id = stale[i], fresh;
        Column *c = &w->cols[ID_COL(id)];
        SecSlot *s = c->sec[ID_SY(id)];
        /* the sections around the eye are always rebuilt at once: they hold the player's own edits */
        if (i && stale_d[i] > 24 * 24 && usec_now() - t0 > 5000) break;
        fresh = !(cache_ok[id] && cache_col[id] == c->serial);
        compile(w, c, ID_SY(id), s, lists + id * 3, 0, sc->dark);   /* 0.9.7: the world and section, for smooth lighting */
        compile(w, c, ID_SY(id), s, lists + id * 3 + 1, 1, sc->dark);
        compile(w, c, ID_SY(id), s, lists + id * 3 + 2, 2, sc->dark);   /* 1.9.2 */
        cache_rev[id] = s->rev;
        cache_dark[id] = (signed char)key;
        cache_col[id] = c->serial;
        cache_ok[id] = 1;
        if (fresh) { visible[n++] = id; *quads += s->quads; }
    }
    flow_show(sc);                                      /* 1.9.8 */
    for (pass = 0; pass < 2; pass++) {
        if (pass) draw_moving(sc);                      /* 1.9.8: doors and lids, before the water */
        if (pass) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
        for (i = 0; i < n; i++) {
            Column *c = &w->cols[ID_COL(visible[i])];
            glPushMatrix();
            glTranslatef(c->cx * 16 - ex, ID_SY(visible[i]) * 16 - ey, c->cz * 16 - ez);
            glCallList(lists + visible[i] * 3 + pass);
            if (!pass) {                                 /* 1.9.2: the small plants, unless they're too far for Small plants */
                float px = c->cx * 16 + 8 - ex, py = ID_SY(visible[i]) * 16 + 8 - ey, pz = c->cz * 16 + 8 - ez;
                if (!sc->plant_reach || px * px + py * py + pz * pz <= (float)(sc->plant_reach * sc->plant_reach)) glCallList(lists + visible[i] * 3 + 2);
            }
            glPopMatrix();
        }
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    draw_marks(sc);                                  /* 0.9.6: shadows and cracks */
    draw_drops(sc, ex, ey, ez);
    draw_mobs(sc, ex, ey, ez);
    if (sc->body.on) draw_body(sc, ex, ey, ez);          /* 1.9.8 */
    draw_notes(sc, ex, ey, ez);                      /* 0.9 */
    draw_paintings(sc, ex, ey, ez);                  /* 0.9.7 */
    draw_signs(sc, ex, ey, ez);
    draw_particles(sc);                              /* 0.9.6 */
    if (sky.show) {                                     /* 0.9.6: past the ground, and never under 96 blocks */
        int range = (int)far_d + 48 < 96 ? 96 : (int)far_d + 48 > 256 ? 256 : (int)far_d + 48;
        draw_clouds(sc, &sky, range);
        glFogf(GL_FOG_START, sc->in_water == 2 ? 0.2f : sc->in_water ? 2.0f : fog_s);
        glFogf(GL_FOG_END, sc->in_water == 2 ? 3.0f : sc->in_water ? 24.0f : fog_e);
    }
    if (sc->rain || sc->bolt) draw_weather(sc, ex, ey, ez);   /* 0.9 */
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_FOG);

    if (sc->has_target) {
        float a = -0.003f, b = 1.003f;
        static const int edge[12][2] = { {0,1},{1,3},{3,2},{2,0},{4,5},{5,7},{7,6},{6,4},{0,4},{1,5},{2,6},{3,7} };
        glColor3f(0.05f, 0.05f, 0.05f);
        glLineWidth(2.0f);
        glBegin(GL_LINES);
        for (i = 0; i < 24; i++) {
            int v = edge[i / 2][i % 2];
            glVertex3f(sc->tx - ex + ((v & 1) ? b : a), sc->ty - ey + ((v & 2) ? b : a),
                       sc->tz - ez + ((v & 4) ? b : a));
        }
        glEnd();
    }
    if (sc->show_hand) draw_hand(sc);                    /* 0.7.3; 0.7.4 can turn it off */
    if (weather_flash(sc) && !sc->underground) {         /* 0.9: a lightning strike lights everything for a moment */
        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
        glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
        glDisable(GL_DEPTH_TEST); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glColor4f(0.8f, 0.85f, 1.0f, weather_flash(sc) * 0.004f);
        glBegin(GL_QUADS);
        glVertex2f(-1, -1); glVertex2f(1, -1); glVertex2f(1, 1); glVertex2f(-1, 1);
        glEnd();
        glDisable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_DEPTH_TEST); glEnable(GL_CULL_FACE); glEnable(GL_ALPHA_TEST);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION); glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glColor4f(1, 1, 1, 1);
    }
}

/* 1.2: a menu's dark veil over the scene, level 0 .. 256 */
static void draw_veil(int level)
{
    if (level <= 0) return;
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f((MENU_SLATE & 31) / 31.0f, ((MENU_SLATE >> 5) & 31) / 31.0f, ((MENU_SLATE >> 10) & 31) / 31.0f, level / 256.0f);
    glBegin(GL_QUADS);
    glVertex2f(-1, -1); glVertex2f(1, -1); glVertex2f(1, 1); glVertex2f(-1, 1);
    glEnd();
    glDisable(GL_BLEND);
    glColor4f(1, 1, 1, 1);
}

static void overlay_quad(GLuint t);
static void draw_overlay(void)
{
    int i, n = canvas.w * CANVAS_H;
    for (i = 0; i < n; i++) {
        uint16_t p = canvas_px[i];
        uint32_t r = (p & 31) * 255 / 31, g = ((p >> 5) & 31) * 255 / 31, b = ((p >> 10) & 31) * 255 / 31;
        canvas_rgba[i] = (p & 0x8000) ? (0xFF000000u | (b << 16) | (g << 8) | r) : 0;
    }
    overlay_quad(overlay_tex);
}

/* the canvas (canvas_rgba) on the window, a whole number of window pixels to each of its own */
static void overlay_quad(GLuint t)
{
    float u = (float)canvas.w / CANVAS_MAX, v = (float)CANVAS_H / 256;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, canvas.w, CANVAS_H, GL_RGBA, GL_UNSIGNED_BYTE, canvas_rgba);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
    glColor3f(1, 1, 1);
    {
        float x0 = -1.0f + 2.0f * ui_x0 / win_w, x1 = x0 + 2.0f * canvas.w * ui_k / win_w;
        float y1 = 1.0f - 2.0f * ui_y0 / win_h, y0 = y1 - 2.0f * CANVAS_H * ui_k / win_h;
        glBegin(GL_QUADS);
        glTexCoord2f(0, v); glVertex2f(x0, y0);
        glTexCoord2f(u, v); glVertex2f(x1, y0);
        glTexCoord2f(u, 0); glVertex2f(x1, y1);
        glTexCoord2f(0, 0); glVertex2f(x0, y1);
        glEnd();
    }
}

/* 1.3.2: Smooth far textures: far away, the solid textures use their smaller copies, so they don't shimmer */
static void set_mipmaps(int on)
{
    int t;
    if (on == mip_on) return;
    mip_on = on;
    for (t = 0; t < T_COUNT; t++) if (tex_mip[t]) {
        glBindTexture(GL_TEXTURE_2D, tex[t]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, on ? GL_NEAREST_MIPMAP_LINEAR : GL_NEAREST);
    }
}

/* ---------------------------------------------------------------- 1.3.2: sharp block icons
 * The menus list the 3D block icons (app_icons) instead of drawing them into the canvas. Each is drawn here at the
 * window's own size, with the same view, the same shading and the same 16 x 16 textures, so every texel shows with clean
 * edges. A box corner (x, y, z, in blocks) goes to (8 + 8 (x - z), 8 + 4 (x + z - 2 y)) of the icon's 16 x 16, as in
 * build_block_icon (app/app.c). Then whatever the canvas drew over an icon after it (a count, a wear bar, a tooltip)
 * goes back on top. */
static void sharp_at(float wx, float wy, float toward)  /* window pixels, y down; toward: larger is nearer the viewer */
{
    glVertex3f(-1.0f + 2.0f * wx / win_w, 1.0f - 2.0f * wy / win_h, -toward / 4096.0f);
}
static void sharp_vertex(float ox, float oy, float k, float x, float y, float z, float u, float v, float depth)
{
    glTexCoord2f(u, v);
    sharp_at(ox + (8 + 8 * (x - z)) * k, oy + (8 + 4 * (x + z - 2 * y)) * k, depth + x + y + z);
}
static void sharp_flat(float ox, float oy, float k, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, float depth)
{
    glTexCoord2f(u0, v0); sharp_at(ox + x0 * k, oy + y0 * k, depth);
    glTexCoord2f(u1, v0); sharp_at(ox + x1 * k, oy + y0 * k, depth);
    glTexCoord2f(u1, v1); sharp_at(ox + x1 * k, oy + y1 * k, depth);
    glTexCoord2f(u0, v1); sharp_at(ox + x0 * k, oy + y1 * k, depth);
}
static void sharp_colour(int t, float lit, int dim)
{
    float r = lit, g = lit, b = lit;
    if (tex_tinted(t)) {                                 /* menus show grass and leaves in a plains green */
        const uint8_t *c = TEX_TINT_PLAINS[tex_tinted(t)];
        r *= c[0] / 255.0f; g *= c[1] / 255.0f; b *= c[2] / 255.0f;
    }
    if (dim) { r *= 0.5f; g *= 0.5f; b *= 0.5f; }
    glColor3f(r, g, b);
}
static void draw_sharp_icons(void)
{
    const AppIcon *ic;
    const uint16_t (*under)[256];
    int n = app_icons(&ic, &under), i, j, x, y;
    float k = (float)ui_k;
    if (!n) return;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);                             /* the usual GL_LESS: the nearer face of a stair wins */
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_FOG);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
    for (i = 0; i < n; i++) {
        IconGeom g;
        float ox = (float)(ui_x0 + ic[i].x * ui_k), oy = (float)(ui_y0 + ic[i].y * ui_k), d = (float)(i * 8);
        int dim = ic[i].dim, b;
        app_icon_geom(ic[i].item, &g);
        if (g.kind == ICON_DOOR) {                       /* its two halves, one above the other */
            glBindTexture(GL_TEXTURE_2D, tex[g.tex_top]);
            sharp_colour(g.tex_top, 1.0f, dim);
            glBegin(GL_QUADS); sharp_flat(ox, oy, k, 4, 0, 12, 8, 0, 0, 1, 1, d); glEnd();
            glBindTexture(GL_TEXTURE_2D, tex[g.tex2]);
            sharp_colour(g.tex2, 1.0f, dim);
            glBegin(GL_QUADS); sharp_flat(ox, oy, k, 4, 8, 12, 16, 0, 0, 1, 1, d); glEnd();
            continue;
        }
        if (g.kind == ICON_SIGN) {                       /* a board on a post, with its edge darker and a few lines */
            glBindTexture(GL_TEXTURE_2D, tex[T_LOG_SIDE]);
            sharp_colour(T_LOG_SIDE, 26 / 32.0f, dim);
            glBegin(GL_QUADS); sharp_flat(ox, oy, k, 7, 10, 8, 16, 7 / 16.0f, 10 / 16.0f, 8 / 16.0f, 1, d); glEnd();
            sharp_colour(T_LOG_SIDE, 20 / 32.0f, dim);
            glBegin(GL_QUADS); sharp_flat(ox, oy, k, 8, 10, 9, 16, 8 / 16.0f, 10 / 16.0f, 9 / 16.0f, 1, d); glEnd();
            glBindTexture(GL_TEXTURE_2D, tex[T_SIGN]);
            sharp_colour(T_SIGN, 22 / 32.0f, dim);
            glBegin(GL_QUADS); sharp_flat(ox, oy, k, 1, 1, 15, 10, 1 / 16.0f, 1 / 16.0f, 15 / 16.0f, 10 / 16.0f, d); glEnd();
            sharp_colour(T_SIGN, 1.0f, dim);
            glBegin(GL_QUADS); sharp_flat(ox, oy, k, 2, 2, 14, 9, 2 / 16.0f, 2 / 16.0f, 14 / 16.0f, 9 / 16.0f, d + 1); glEnd();
            sharp_colour(T_SIGN, 10 / 32.0f, dim);
            glBegin(GL_QUADS);
            sharp_flat(ox, oy, k, 4, 4, 7, 5, 4 / 16.0f, 4 / 16.0f, 7 / 16.0f, 5 / 16.0f, d + 2);
            sharp_flat(ox, oy, k, 8, 4, 11, 5, 8 / 16.0f, 4 / 16.0f, 11 / 16.0f, 5 / 16.0f, d + 2);
            sharp_flat(ox, oy, k, 4, 6, 7, 7, 4 / 16.0f, 6 / 16.0f, 7 / 16.0f, 7 / 16.0f, d + 2);
            sharp_flat(ox, oy, k, 8, 6, 10, 7, 8 / 16.0f, 6 / 16.0f, 10 / 16.0f, 7 / 16.0f, d + 2);
            glEnd();
            continue;
        }
        for (b = 0; b < g.n; b++) {
            const uint8_t *bx = g.box[b];
            float x0 = bx[0] / 4.0f, y0 = bx[1] / 4.0f, z0 = bx[2] / 4.0f, x1 = bx[3] / 4.0f, y1 = bx[4] / 4.0f, z1 = bx[5] / 4.0f;
            glBindTexture(GL_TEXTURE_2D, tex[g.tex_top]);   /* the top, lit fully */
            sharp_colour(g.tex_top, 1.0f, dim);
            glBegin(GL_QUADS);
            sharp_vertex(ox, oy, k, x0, y1, z0, x0, z0, d); sharp_vertex(ox, oy, k, x1, y1, z0, x1, z0, d);
            sharp_vertex(ox, oy, k, x1, y1, z1, x1, z1, d); sharp_vertex(ox, oy, k, x0, y1, z1, x0, z1, d);
            glEnd();
            glBindTexture(GL_TEXTURE_2D, tex[g.tex_z]);     /* +z, the left side */
            sharp_colour(g.tex_z, 26 / 32.0f, dim);
            glBegin(GL_QUADS);
            sharp_vertex(ox, oy, k, x0, y0, z1, x0, 1 - y0, d); sharp_vertex(ox, oy, k, x1, y0, z1, x1, 1 - y0, d);
            sharp_vertex(ox, oy, k, x1, y1, z1, x1, 1 - y1, d); sharp_vertex(ox, oy, k, x0, y1, z1, x0, 1 - y1, d);
            glEnd();
            glBindTexture(GL_TEXTURE_2D, tex[g.tex_x]);     /* +x, the right side */
            sharp_colour(g.tex_x, 20 / 32.0f, dim);
            glBegin(GL_QUADS);
            sharp_vertex(ox, oy, k, x1, y0, z0, 1 - z0, 1 - y0, d); sharp_vertex(ox, oy, k, x1, y0, z1, 1 - z1, 1 - y0, d);
            sharp_vertex(ox, oy, k, x1, y1, z1, 1 - z1, 1 - y1, d); sharp_vertex(ox, oy, k, x1, y1, z0, 1 - z0, 1 - y1, d);
            glEnd();
        }
    }
    glDisable(GL_DEPTH_TEST);
    glColor3f(1, 1, 1);
    /* what the menus drew over the icons later goes back on top */
    memset(canvas_rgba, 0, sizeof(uint32_t) * (size_t)canvas.w * CANVAS_H);
    for (i = 0; i < n; i++) for (j = 0; j < 16; j++) for (x = 0; x < 16; x++) {
        int cx = ic[i].x + x;
        y = ic[i].y + j;
        if (cx < 0 || y < 0 || cx >= canvas.w || y >= CANVAS_H) continue;
        {
            uint16_t p = canvas_px[y * canvas.w + cx];
            if (p != under[i][j * 16 + x] && (p & 0x8000)) {
                uint32_t r = (p & 31) * 255 / 31, gg = ((p >> 5) & 31) * 255 / 31, bb = ((p >> 10) & 31) * 255 / 31;
                canvas_rgba[y * canvas.w + cx] = 0xFF000000u | (bb << 16) | (gg << 8) | r;
            }
        }
    }
    overlay_quad(overlay_top_tex);
}

/* ---------------------------------------------------------------- 0.9.1: sound through winmm
 * Mono 16-bit at 22050 Hz in a ring of small buffers, topped up from the main loop: no thread, and a
 * frame never waits on the device. A buffer the device has finished is mixed again and queued. */
#define AU_RATE 22050
#define AU_BUFS 6                                   /* 6 x 512 samples: about 140 ms queued */
#define AU_LEN  512
static HWAVEOUT au_dev;
static WAVEHDR au_hdr[AU_BUFS];
static int16_t au_pcm[AU_BUFS][AU_LEN];
static int au_ok, au_next;

static void audio_open(void)
{
    WAVEFORMATEX f;
    int i;
    memset(&f, 0, sizeof(f));
    f.wFormatTag = WAVE_FORMAT_PCM;
    f.nChannels = 1;
    f.nSamplesPerSec = AU_RATE;
    f.wBitsPerSample = 16;
    f.nBlockAlign = 2;
    f.nAvgBytesPerSec = AU_RATE * 2;
    if (waveOutOpen(&au_dev, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) return;   /* no device: silent */
    for (i = 0; i < AU_BUFS; i++) {
        memset(&au_hdr[i], 0, sizeof(au_hdr[i]));
        au_hdr[i].lpData = (LPSTR)au_pcm[i];
        au_hdr[i].dwBufferLength = sizeof(au_pcm[i]);
        waveOutPrepareHeader(au_dev, &au_hdr[i], sizeof(WAVEHDR));
    }
    au_ok = 1;
}

static void audio_pump(void)                        /* the device plays them in order, so refill in order */
{
    int k;
    if (!au_ok) return;
    for (k = 0; k < AU_BUFS && !(au_hdr[au_next].dwFlags & WHDR_INQUEUE); k++) {
        sound_mix(au_pcm[au_next], AU_LEN);
        waveOutWrite(au_dev, &au_hdr[au_next], sizeof(WAVEHDR));
        au_next = (au_next + 1) % AU_BUFS;
    }
}

static void audio_close(void)
{
    int i;
    if (!au_ok) return;
    waveOutReset(au_dev);
    for (i = 0; i < AU_BUFS; i++) waveOutUnprepareHeader(au_dev, &au_hdr[i], sizeof(WAVEHDR));
    waveOutClose(au_dev);
    au_ok = 0;
}

/* ---------------------------------------------------------------- main */
static unsigned drives(void) { return GetLogicalDrives(); }
#ifndef SX_PC                                       /* Studio-X's stand-in PC has no file window */
static void open_folder(const char *path)           /* 1.9.7 */
{
    char full[MAX_PATH];
    DWORD n = GetFullPathNameA(path, sizeof(full), full, NULL);
    if (n && n < sizeof(full)) ShellExecuteA(win.hwnd, "explore", full, NULL, NULL, SW_SHOWNORMAL);
}
#endif

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    Platform p;
    char exe[256];
    int frames = 0, fps_ms = 0, quads = 0, frame_ms, waited = 0;   /* 1.9.4: frame_ms: the shortest frame, from Most frames */
    uint8_t mouse_was[5] = { 0, 0, 0, 0, 0 };
    (void)prev; (void)cmd;

    ow_win_exe_dir(exe, sizeof(exe));
    if (!ow_win_open(&win, inst, "Voxel X", 1024, 768, 1)) {
        ow_win_alert(&win, "Could not start OpenGL.");
        return 1;
    }
    win.on_close = app_suspend;
    gl_setup();

    memset(&p, 0, sizeof(p));
    strcpy(p.data_dir, ".");
    snprintf(p.browse_start, sizeof(p.browse_start), "%s", exe);
    p.max_radius = MAX_RADIUS;
    p.chunks = CHUNKS;
    p.world_mem = malloc(world_mem_size(MAX_RADIUS, CHUNKS));
    p.drives = drives;
    p.entropy = ow_win_entropy;
    p.usec = usec_now;
    p.set_fullscreen = set_fullscreen;
    p.is_fullscreen = is_fullscreen;
    p.set_vsync = set_vsync;
    p.packs = 1;                                    /* 1.9.7 */
#ifndef SX_PC
    p.open_folder = open_folder;
#endif
    if (!p.world_mem) {
        ow_win_alert(&win, "Not enough memory.");
        return 1;
    }
    pad_open();                                     /* 0.9.2 */
    sound_init(AU_RATE);                            /* 0.9.1: before app_init, which sets the volumes from settings */
    app_init(&p);
    app_sharp_icons(1);                                 /* 1.3.2 */
    audio_open();

    ow_win_show(&win, show);

    for (frame_ms = 8;;) {                          /* 1.9.4: Most frames sets frame_ms */
        Input in;
        Scene sc;
        int ms, k;
        float scale;

        if (!ow_win_pump(&win)) break;
        audio_pump();
        ms = ow_win_elapsed(&win, frame_ms > 33 ? 33 : frame_ms);   /* 1.9.4: Most frames (was always 8 ms) */
        if (!ms) continue;
        waited += ms;                                   /* 2.0: a long frame in the background is waited out in short sleeps: */
        if (waited < frame_ms && !win.focused) continue;   /* the sound stays fed, and coming back to the window ends it */
        ms = waited; waited = 0;

        /* 1.3.2: the menus and HUD are drawn a whole number of screen pixels to each of theirs, so every pixel is the same
         * size (at 1200 lines: 6 to 1, and a strip of 24 lines above and below where the world still shows) */
        ui_k = win_h / CANVAS_H > 1 ? win_h / CANVAS_H : 1;
        canvas.w = win_w / ui_k;
        if (canvas.w < 256) canvas.w = 256;
        if (canvas.w > CANVAS_MAX) canvas.w = CANVAS_MAX;
        ui_x0 = (win_w - canvas.w * ui_k) / 2;
        ui_y0 = (win_h - CANVAS_H * ui_k) / 2;
        scale = 1.0f / (float)ui_k;

        memset(&in, 0, sizeof(in));
        for (k = 0; k < 256; k++) {
            if (win.held[k]) in.held |= app_key_bits(k);
            if (win.pressed[k]) {
                in.pressed |= app_key_bits(k);
                if (!in.key) in.key = k;                /* 0.9: for binding a key */
            }
        }
        for (k = VK_LBUTTON; k <= VK_MBUTTON; k++) {   /* 0.9: mouse buttons outside mouse-look, from held (0.9.2: the middle too) */
            if (k == VK_CANCEL) continue;
            if (win.held[k] && !mouse_was[k] && !in.key) in.key = k;
            mouse_was[k] = win.held[k];
        }
        if (win.focused) pad_read(&in.pad, ms);     /* 0.9.2: never a key, so never bound; ignored in the background */
        if (win.look_lost) in.pressed |= K_PAUSE;
        in.wheel = win.wheel;
        in.slot = slot_of(&win);
        in.ch = win.typed;
        /* a click shorter than one frame still counts */
        in.ptr_down = win.mouse_down || win.mouse_click;
        in.ptr_x = (int)((win.mouse_x - ui_x0) * scale);
        in.ptr_y = (int)((win.mouse_y - ui_y0) * scale);
        in.ptr_moved = win.mouse_moved;
        in.away = !win.focused;                         /* 2.0 */
#ifndef SX_PC                                       /* Studio-X's stand-in PC is never minimised */
        if (in.away && IsIconic(win.hwnd)) in.away = 2;
#endif
        in.dropped = win.dropped[0] ? win.dropped : NULL;

        ow_win_look(&win, app_wants_mouse(), &in.look_dx, &in.look_dy);
        if (win.captured) {
            in.ptr_down = 0;
            in.ptr_moved = 0;
        }

        if (!app_frame(&in, ms, &canvas, &canvas)) break;
        if (pics_rev != pack_rev()) pictures_setup();   /* 1.9.7: another texture pack */
        pad_rumble(win.focused ? app_rumble() : 0);   /* 0.9.2 */
        ow_win_end_frame(&win);

        glViewport(0, 0, win_w, win_h);
        app_scene(&sc);
        set_mipmaps(sc.mipmaps);                        /* 1.3.2 */
        frame_ms = sc.frame_ms > 0 ? sc.frame_ms : 8;   /* 1.9.4: from the next frame */
        if (in.away == 2) continue;                     /* 2.0: minimised: nothing to see */
        if (sc.draw3d) { draw_world(&sc, &quads); draw_veil(sc.veil); }
        else glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        draw_overlay();
        draw_sharp_icons();                             /* 1.3.2 */
        ow_win_swap(&win);

        frames++;
        fps_ms += ms;
        if (fps_ms >= 500) {
            app_set_fps(frames * 1000 / fps_ms, quads);
            frames = fps_ms = 0;
        }
    }
    pad_rumble(0);
    app_suspend();
    audio_close();
    return 0;
}
