/* DS / DSi front end (BlocksDS libnds): input, the 3D top screen and two 16-bit
 * canvases. Start-up, clock, SD card and the error screen come from ow-core/plat/ow_nds.c.
 * SPDX-License-Identifier: MIT */
/* 1.9: ready-made draw lists are the DSi's way (Mason's DSi: walking 41 fps against 27); make -f Makefile.ds NO_LISTS=1
 * builds without them, to compare */
#if !defined(NO_LISTS) && !defined(DRAW_LISTS)
#define DRAW_LISTS
#endif
#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat/ow_nds.h"
#include "../../app/app.h"
#include "../../app/body.h"
#include "../../app/audio.h"
#include "../../app/pano.h"
#include "../../app/move.h"
#include "../../app/pack.h"
#include "../../core/prof.h"
#include "title_pic.h"

#define PLANT_DIST (20 * 20)            /* plants are drawn in sections nearer than this (blocks, squared) */
#define MAX_SUBMIT 1500                 /* quads sent per frame: each takes 4 of the hardware's 6,144 vertices (0.7.6: only
                                           on-screen quads are sent now, so this is the real limit; was 3600) */
#define KEEP_FOR_THINGS 150             /* 0.7.6: held back from the ground for creatures, drops, water and the hand */
#define BLOCK_V16  1024                 /* 1 block = 0.25 GL units */
#define SIGN_RANGE 10                   /* 0.8.3: signs nearer than this many blocks show their writing, */
#define SIGN_RANGE_ZOOM 24              /* 1.9.9: and this many while zoomed in, which is when they can be read */
#define SIGN_MOST  4                    /* only the nearest few, */
#define COVER_LIFT 24                   /* 1.9: leaf litter and wildflowers this far over the ground, 1/43 block */
#define SIGN_QUADS 96                   /* and at most this many letters a frame (a quad each), out of the shared budget */

static uint16_t top_px[256 * 192], bot_px[256 * 192];
static Canvas top = { top_px, 256, 192 }, bot = { bot_px, 256, 192 };
static int tex_id[T_COUNT], icon_id[I_END - I_STICK];
/* 0.9.6: a texture's handle, or the first texture's for a number out of range, so a bad number never reads past tex_id */
static int tex_of(int t) { return (unsigned)t < T_COUNT ? tex_id[t] : tex_id[0]; }
static int far_id[T_COUNT];             /* 1.9.5: each solid block picture at 8 x 8, for Far pictures Calm (0: none) */
static int calm_on;                     /* this frame's Scene.calm */
#ifdef TEX8                             /* 1.9 test build (TEX8=1): every solid block picture at 8 x 8, near ones too */
#define CALM_DIST (-1)
#else
#define CALM_DIST (9 * 9)                /* Calm: sections farther than this (blocks, squared) */
#endif
static int font_id;                     /* 0.8.3: the sign font, 128 x 64 */
static int crack_id[CRACK_STAGES], shadow_id;   /* 0.9.6: 11 more 16 x 16 textures, 5.5 KB */
static int sky_id[2];                   /* 0.9.6: the sun and the moon, 16 x 16 */
static int paint_id[PAINT_KINDS];       /* 0.9.7: the paintings at 8 texels a block, 16.5 KB */
#define TURNED_MOST 6                   /* 0.9.7: boards of turned signs drawn a frame, nearest first (a quad each) */

/* ---------------------------------------------------------------- 3D */
static uint16_t shade[6][16];
static int shade_bright = -1;
static uint8_t lv_mul[32][32];          /* 0.9.6: a colour channel (0..31) times a light level (0..31), over 31 */

/* light level to colour, per face; 0.7.4: one curve per brightness setting (moody, normal, bright) */
static void make_shade(int bright)
{
    static const uint8_t curve[3][16] = {
        { 1, 2, 2, 3, 4, 5, 7, 9, 11, 13, 16, 19, 22, 25, 28, 31 },
        { 2, 3, 4, 5, 7, 8, 10, 12, 14, 16, 19, 21, 23, 26, 28, 31 },
        { 6, 8, 9, 11, 12, 14, 16, 17, 19, 21, 22, 24, 26, 28, 29, 31 } };
    static const uint8_t face[6] = { 16, 16, 20, 10, 13, 13 };      /* out of 20 */
    int f, l;
    if (bright < 0 || bright > 2) bright = 1;
    for (f = 0; f < 6; f++) for (l = 0; l < 16; l++) {
        int v = curve[bright][l] * face[f] / 20;
        if (v < 1) v = 1;
        shade[f][l] = RGB15(v, v, v);
    }
    shade_bright = bright;
}

/* 1.3: a texture of 16 colours or fewer (one of them see-through, if any pixel is) goes up as 4-bit colour numbers and a
 * palette of its own: a quarter of the texture memory, and exactly the same colours. A texture with more stays 16-bit */
static uint32_t tex_bytes16, tex_bytes4;    /* what went up each way, for the stress test's notes */
static int tex_upload(int ss, int st, int param, const uint16_t *px)
{
    static uint8_t nib[128 * 64 / 2];
    uint16_t pal[16];
    int w = 8 << ss, h = 8 << st, n = w * h, i, k, np = 0, clear = 0;
    for (i = 0; i < n; i++) if (!(px[i] & 0x8000)) { clear = 1; break; }
    np = clear;                               /* colour 0 is see-through */
    if (clear) pal[0] = 0;
    for (i = 0; i < n && np <= 16; i++) {
        if (!(px[i] & 0x8000)) continue;
        for (k = clear; k < np && pal[k] != (px[i] & 0x7FFF); k++) { }
        if (k == np) { if (np == 16) { np = 17; break; } pal[np++] = (uint16_t)(px[i] & 0x7FFF); }
    }
    if (np > 16 || n / 2 > (int)sizeof(nib)) {
        tex_bytes16 += (uint32_t)n * 2;
        return glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, ss, st, 0, param, px);
    }
    memset(nib, 0, (size_t)n / 2);
    for (i = 0; i < n; i++) {
        int c = 0;
        if (px[i] & 0x8000) for (c = clear; pal[c] != (px[i] & 0x7FFF); c++) { }
        nib[i / 2] |= (uint8_t)(c << (i % 2 * 4));
    }
    for (k = np; k < 16; k++) pal[k] = 0;
    DC_FlushRange(nib, (size_t)n / 2);
    tex_bytes4 += (uint32_t)n / 2;
    if (!glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16, ss, st, 0, param | (clear ? GL_TEXTURE_COLOR0_TRANSPARENT : 0), nib)) return 0;
    return glColorTableEXT(GL_TEXTURE_2D, 0, 16, 0, 0, pal);
}

/* 1.9.7: a 16 x 16 picture in a palette it shares with others (pack.h, pal_join; -1: in full colour). own[pal] is the
 * texture that first brought the palette, 0 until one has */
static int tex_shared(int id, int param, const uint16_t *px, const PackPal *pal, int in, int *own)
{
    static uint8_t nib[128];
    const PackPal *p;
    int i;
    if (in < 0) return tex_upload(TEXTURE_SIZE_16, TEXTURE_SIZE_16, param, px);
    p = &pal[in];
    memset(nib, 0, sizeof(nib));
    for (i = 0; i < 256; i++) {
        int c = 0;
        if (px[i] & 0x8000) for (c = p->clear; c < 15 && p->c[c] != (px[i] & 0x7FFF); c++) { }
        nib[i / 2] |= (uint8_t)(c << (i % 2 * 4));
    }
    DC_FlushRange(nib, sizeof(nib));
    tex_bytes4 += sizeof(nib);
    if (!glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16, TEXTURE_SIZE_16, TEXTURE_SIZE_16, 0,
                      param | (p->clear ? GL_TEXTURE_COLOR0_TRANSPARENT : 0), nib)) return 0;
    if (own[in]) return !!glAssignColorTable(GL_TEXTURE_2D, own[in]);
    own[in] = id;
    return glColorTableEXT(GL_TEXTURE_2D, 0, 16, 0, 0, p->c);
}

/* 1.9.5: a solid 16 x 16 picture at 8 x 8, each texel the average of four, for far land (Far pictures Calm: far land
 * flickers less). A 16-colour picture keeps to its palette's colours (each texel the nearest) and shares it, so this
 * takes 32 bytes of picture memory and no palette room; a fuller one takes 128. 0: none (not solid, or no room) */
static int tex_far(const uint16_t *px, const PackPal *p, int near)
{
    static uint16_t q[64];
    static uint8_t nib[32];
    int i, k, x, y;
    for (i = 0; i < 256; i++) if (!(px[i] & 0x8000)) return 0;
    for (y = 0; y < 8; y++) for (x = 0; x < 8; x++) {
        int c[3] = { 0, 0, 0 }, dy, dx, ch;
        for (dy = 0; dy < 2; dy++) for (dx = 0; dx < 2; dx++) {
            int v = px[(y * 2 + dy) * 16 + x * 2 + dx];
            for (ch = 0; ch < 3; ch++) c[ch] += (v >> (ch * 5)) & 31;
        }
        q[y * 8 + x] = (uint16_t)(0x8000 | ((c[0] + 2) / 4) | ((c[1] + 2) / 4) << 5 | ((c[2] + 2) / 4) << 10);
    }
    if (!p) {
        DC_FlushRange(q, sizeof(q));
        return glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TEXTURE_SIZE_8, TEXTURE_SIZE_8, 0,
                            TEXGEN_TEXCOORD | GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T, q);
    }
    memset(nib, 0, sizeof(nib));
    for (i = 0; i < 64; i++) {
        int best = p->clear, bd = 1 << 30;
        for (k = p->clear; k < p->n; k++) {
            int d = 0, ch;
            for (ch = 0; ch < 3; ch++) { int e = ((q[i] >> (ch * 5)) & 31) - ((p->c[k] >> (ch * 5)) & 31); d += e * e; }
            if (d < bd) { bd = d; best = k; }
        }
        nib[i / 2] |= (uint8_t)(best << (i % 2 * 4));
    }
    DC_FlushRange(nib, sizeof(nib));
    if (!glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16, TEXTURE_SIZE_8, TEXTURE_SIZE_8, 0,
                      TEXGEN_TEXCOORD | GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T, nib)) return 0;
    return !!glAssignColorTable(GL_TEXTURE_2D, near);
}

static int sky_dim;                    /* Scene.dark for this frame */
static Frustum view;                      /* 0.7.6: this frame's frustum, for each quad */
#include "move_ds.h"                    /* 1.9.8 */
#include "skin_ds.h"                    /* 1.9.8: painted creatures */

static int stub_id[I_END - I_STICK];    /* 1.6.5: a worn-out tool's stub, made the first time it's held */
#ifdef DRAW_LISTS
void dl_drop_all(void);
#endif

/* 1.9.7: every picture, in the look in use: once the game has read its settings, and again when another texture pack is
 * picked. All of picture memory is filled afresh, so it never breaks up into small gaps. Palettes first, for all the
 * pictures; then the pictures, which take what the menus already hold where they can */
#define PALS_MOST 448                   /* of the 512 there's room for: the rest is the letters', the paintings' and the stubs' */
static uint32_t pics_rev;
static const uint16_t *pic_px(int pic)
{
    static uint16_t px[256];
    const uint16_t *p = app_picture(pic);
    if (p) return p;
    pack_pixels(pic, px);
    return px;
}
static void pictures_setup(void)
{
    const int WRAP = TEXGEN_TEXCOORD | GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T;
    PackPal *pal;
    int *in, *own;
    int t, ok = 1, pals = 0;            /* 0.9.6: every texture made, or a clear message */
#ifdef DRAW_LISTS
    dl_drop_all();                      /* made again: a far picture may be there in one look only. First, as they hold most of the memory */
#endif
    pal = (PackPal *)calloc(PALS_MOST, sizeof(*pal));
    in = (int *)malloc(PIC_COUNT * sizeof(*in));
    own = (int *)calloc(PALS_MOST, sizeof(*own));
    if (!pal || !in || !own) ow_nds_fatal("Voxel X", "Not enough memory.");
    pics_rev = pack_rev();
    glResetTextures();
    tex_bytes16 = tex_bytes4 = 0;
    memset(stub_id, 0, sizeof(stub_id));
    for (t = 0; t < PIC_COUNT; t++) in[t] = pal_join(pal, &pals, PALS_MOST, pic_px(t), 256);
    ok &= !!glGenTextures(T_COUNT, tex_id);
    ok &= !!glGenTextures(I_END - I_STICK, icon_id);           /* icons for plain items lying on the ground */
    ok &= !!glGenTextures(CRACK_STAGES, crack_id);             /* 0.9.6: the digging cracks, one-bit see-through like the block textures */
    ok &= !!glGenTextures(2, sky_id);                          /* 0.9.6: the sun and moon */
    for (t = 0; ok && t < PIC_COUNT; t++) {
        const uint16_t *px = pic_px(t);
        int id = t < T_COUNT ? tex_id[t] : t < PIC_SUN ? icon_id[t - PIC_ITEM] : t < PIC_CRACK ? sky_id[t - PIC_SUN] : crack_id[t - PIC_CRACK];
        DC_FlushRange(px, 512);
        glBindTexture(GL_TEXTURE_2D, id);
        ok &= !!tex_shared(id, t < T_COUNT ? WRAP : TEXGEN_TEXCOORD, px, pal, in[t], own);
    }
    {   /* 0.8.3: the 6x10 font for writing on signs: 16 KB more in banks A and D, which had about 104 KB free */
        static uint16_t fpx[SIGN_FONT_W * SIGN_FONT_H];
        sign_font(fpx);
        DC_FlushRange(fpx, sizeof(fpx));
        ok &= !!glGenTextures(1, &font_id);
        glBindTexture(GL_TEXTURE_2D, font_id);
        ok &= !!tex_upload(TEXTURE_SIZE_128, TEXTURE_SIZE_64, TEXGEN_TEXCOORD, fpx);
    }
    {   /* 0.9.6: the round shadow */
        static uint16_t px[256];
        static uint8_t al[256];
        shadow_tex(px, al);
        DC_FlushRange(px, sizeof(px));
        ok &= !!glGenTextures(1, &shadow_id);
        glBindTexture(GL_TEXTURE_2D, shadow_id);
        ok &= !!tex_upload(TEXTURE_SIZE_16, TEXTURE_SIZE_16, TEXGEN_TEXCOORD, px);
    }
    {   /* 0.9.7: the paintings, half size (8 texels a block, 32 x 32 at most: a 4 x 3 picture leaves 8 rows empty).
         * 22 textures, 16.5 KB in banks A and D, which had about 70 KB free */
        static uint16_t ppx[32 * 32];
        int w, h;
        ok &= !!glGenTextures(PAINT_KINDS, paint_id);
        for (t = PAINT_OLD; t < PAINT_KINDS; t++) {
            memset(ppx, 0, sizeof(ppx));
            paint_small(t, ppx, &w, &h);
            DC_FlushRange(ppx, sizeof(ppx));
            glBindTexture(GL_TEXTURE_2D, paint_id[t]);
            ok &= !!tex_upload(w <= 8 ? TEXTURE_SIZE_8 : w <= 16 ? TEXTURE_SIZE_16 : TEXTURE_SIZE_32,
                                 h <= 8 ? TEXTURE_SIZE_8 : h <= 16 ? TEXTURE_SIZE_16 : TEXTURE_SIZE_32, TEXGEN_TEXCOORD, ppx);
        }
    }
    if (!ok) ow_nds_fatal("Voxel X", "Not enough texture memory.");
    flow_setup(pal, in);                            /* 1.9.8: water, lava, fire and portals move, in the palettes just shared */
    bow_forget();
    skin_setup();
    if (glGenTextures(T_COUNT, far_id))             /* 1.9.5: last, so they never take room the rest need */
        for (t = 0; t < T_COUNT; t++) {
            glBindTexture(GL_TEXTURE_2D, far_id[t]);
            if (!tex_far(pic_px(t), in[t] < 0 ? NULL : &pal[in[t]], tex_id[t])) far_id[t] = 0;
        }
    else memset(far_id, 0, sizeof(far_id));
    free(pal); free(in); free(own);
}

static void gfx_setup(void)
{
    int t, l;

    make_shade(1);
    for (l = 0; l < 32; l++) for (t = 0; t < 32; t++) lv_mul[l][t] = (uint8_t)((t * l * 33 + 512) >> 10);   /* 0.9.6 */
    glInit();
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glClearPolyID(63);
    glClearDepth(GL_MAX_DEPTH);
    glViewport(0, 0, 255, 191);
    vramSetBankA(VRAM_A_TEXTURE);
    vramSetBankD(VRAM_D_TEXTURE);              /* 1.9: slot 3, its own: libnds places a picture by its bank's address, so at slot 1 every picture in D drew as nothing */
    vramSetBankF(VRAM_F_TEX_PALETTE);          /* 1.3: the 16-colour textures' palettes (32 bytes each, 16 KB) */    /* 0.8: block textures and item icons are past bank A's 128 KB (about 150 KB) */
}

#define MAX_R 3                         /* largest radius the DS front end supports */

typedef struct { const SecSlot *s; QuadBase qb; fx32 x, y, z; int32_t dist; const Column *col; int inside; } Visible;   /* 0.9.6: col; 1.9: inside */
static int reach = 32, fog_reach;      /* 0.7.6: blocks the DSi draws out to, and what the fog table is set for */
static ViewAuto view_auto;             /* 1.2.4: the Auto view */
static QuadView qview;                    /* 1.2.4: the same, as tables (quad_view_in) */
#define MAX_VIS ((2 * MAX_R + 1) * (2 * MAX_R + 1) * SECS_TALL)   /* 1.6.2: a tall world's 24 */
static Visible vis[MAX_VIS];


static int gather(const Scene *sc)
{
    World *w = sc->w;
    int i, j, sy, n = 0;
    for (i = 0; i < w->dim * w->dim; i++) {
        const Column *c = &w->cols[i];
        if (!c->loaded) continue;
        for (sy = W_SY0(w); sy < W_SY1(w); sy++) {
            const SecSlot *s = c->sec[sy];
            Visible v;
            int32_t dx, dy, dz;
            if (!s->quads || n >= MAX_VIS || !WORLD_SEEN(w, s)) continue;   /* 0.7.5: hidden behind solid ground */
            v.s = s;
            v.col = c;
            v.x = FXI(c->cx * 16) - sc->ex;
            v.y = FXI(sy * 16) - sc->ey;
            v.z = FXI(c->cz * 16) - sc->ez;
            /* 0.8.2: the frame's frustum, set just before (same yaw, pitch and zoom), not worked out again per section */
            if (!view_in(&view, v.x + FXI(8), v.y + FXI(8), v.z + FXI(8), FXI(14)))   /* 0.7.5: zoomed is fov 20 */
                continue;
            dx = fx_floor(v.x) + 8;
            dy = fx_floor(v.y) + 8;
            dz = fx_floor(v.z) + 8;
            v.dist = dx * dx + dy * dy + dz * dz;
            if (v.dist > (reach + 14) * (reach + 14)) continue;    /* 0.7.6: wholly past the round view */
            quad_base_set(&qview, &v.qb, v.x, v.y, v.z);   /* 1.2.4 */
            v.inside = view_holds(&view, v.x + FXI(8), v.y + FXI(8), v.z + FXI(8), FXI(14));   /* 1.9: no view test a quad */
            for (j = n++; j > 0 && vis[j - 1].dist > v.dist; j--) vis[j] = vis[j - 1];
            vis[j] = v;
        }
    }
    return n;
}

/* is the eye (at the origin) on the front side of this face? */
static inline int faces_eye(const Quad *q, const Visible *v)
{
    if (q->face & QUAD_FINE) return 1;           /* slabs, stairs, doors: the hardware culls them */
    switch (q->face) {
    case 0: return v->x + FXI(q->x + 1) < 0;
    case 1: return v->x + FXI(q->x) > 0;
    case 2: return v->y + FXI(q->y + 1) < 0;
    case 3: return v->y + FXI(q->y) > 0;
    case 4: return v->z + FXI(q->z + 1) < 0;
    default: return v->z + FXI(q->z) > 0;
    }
}

/* 1.2.4: every quad of face g in this section looks away from the eye (faces_eye would say so for each full face). Full
 * faces sit at whole blocks 0 to 15; the +y group also holds thin snow tops, a quarter block up, so it is skipped only
 * when the eye is below the whole section */
static inline int face_away(int g, const Visible *v)
{
    switch (g) {
    case 0: return v->x + FXI(1) >= 0;
    case 1: return v->x + FXI(15) <= 0;
    case 2: return v->y >= 0;
    case 3: return v->y + FXI(15) <= 0;
    case 4: return v->z + FXI(1) >= 0;
    default: return v->z + FXI(15) <= 0;
    }
}

/* 0.7.6: the DSi draws a round view, reach blocks out, and fades its edge into the sky with the hardware fog.
 * The corners of the loaded square used to cost about half the faces, past the ~1,536 quads the hardware
 * can hold (6,144 vertices). Fog works on the depth buffer, which is far from even: work out the table here. */

static int fog_z(float blocks)                 /* the 15-bit depth the hardware compares, at this distance */
{
    const float n = 154 / 4096.0f, f = 20, d = blocks / 4;   /* the projection's near and far, GL units */
    float z = (f + n) / (f - n) - 2 * f * n / ((f - n) * d);
    return (int)(0x3FFF + 0x4000 * z);
}

static void fog_setup(int r)
{
    int z0 = fog_z(r * 0.75f), z1 = fog_z((float)r), span = z1 - z0, shift = 10, i;
    while (shift > 0 && 32 * (0x400 >> shift) < span) shift--;      /* each table entry covers 0x400 >> shift */
    glFogShift(shift);
    *(vu16 *)0x0400035C = (uint16)z0;                            /* GFX_FOG_OFFSET: where the fog starts */
    for (i = 0; i < 32; i++) {
        int d = i * (0x400 >> shift) * 127 / (span > 0 ? span : 1);
        glFogDensity(i, d > 127 ? 127 : d);
    }
    glEnable(GL_FOG);
    fog_reach = r;
}

enum { PASS_LIT, PASS_DARK, PASS_WATER };
#define DARK_REACH 12                  /* 1.6.3: no unlit face farther than this */
static int plant_dist = PLANT_DIST;    /* 1.9.2: small plants are drawn in sections nearer than this (Small plants) */
static int32_t plant_all_q, plant_none_q;   /* 1.9: small plants: all nearer than the first, none past the second (quarter blocks, squared) */

/* 1.9: small plants thin out through the fog, so no section of grass appears at once: every one is drawn to where the fog
 * starts (three quarters of the view), then fewer and fewer, none at the view's edge. Which ones go is fixed by where each
 * stands, so walking toward a field brings its plants in one by one, inside the fog */
static int plant_keep(const Quad *q, const Visible *v)
{
    int sc = (q->face & QUAD_FINE) ? 1 : 4;
    int32_t x = floor_shift(v->x, 10) + q->x * sc + QUAD_W(q) * sc / 2, y = floor_shift(v->y, 10) + q->y * sc,
            z = floor_shift(v->z, 10) + q->z * sc + QUAD_W(q) * sc / 2, d = x * x + y * y + z * z;
    uint32_t h;
    if (d <= plant_all_q) return 1;
    if (d >= plant_none_q) return 0;
    h = ((uint32_t)(uintptr_t)v->s >> 3) * 2654435761u ^ (uint32_t)(q->x | q->y << 6 | q->z << 12 | (q->face & 7) << 18) * 40503u;
    h = (h ^ h >> 15) & 1023;
    return (int64_t)h * (plant_none_q - plant_all_q) < (int64_t)(plant_none_q - d) * 1024;
}

/* 0.9.6: a biome colour (RGB555) times a grey light level: m is lv_mul[level], each channel times level / 31 */
static inline uint16_t tint_mul(uint16_t t, const uint8_t *m)
{
    return RGB15(m[t & 31], m[(t >> 5) & 31], m[(t >> 10) & 31]);
}

/* 0.9.6: a held or dropped block's colour c (grey), times its grass or leaf colour if it takes one */
static uint16_t item_tint(int t, uint16_t c)
{
    return tint_kind(t) ? tint_mul(tint_plain(t), lv_mul[c & 31]) : c;
}

/* 1.2.4: the ground's quads are sorted into the three passes in one walk (they were walked once for each pass), with
 * every test a quad needs to be drawn; each list keeps the order the passes drew in, so what is drawn is the same */
typedef struct { const Quad *q; uint16_t vi; } Pick;
static Pick *picks[3];
static int npick[3];
#ifdef DRAW_LISTS
static uint8_t vis_listed[MAX_VIS];     /* 1.9 test build: this visible section's lit faces come from its draw lists */
#endif

VX_HOT static void sort_quads(int n, int dark, int most)
{
    int i, j, p;
    const MeshChunk *c;
    if (!picks[0]) for (p = 0; p < 3; p++) if (!(picks[p] = (Pick *)malloc(sizeof(Pick) * MAX_SUBMIT))) ow_nds_fatal("Voxel X", "Not enough memory.");
    npick[0] = npick[1] = npick[2] = 0;
    if (most > MAX_SUBMIT) most = MAX_SUBMIT;
    for (i = 0; i < n; i++) {
        const Visible *v = &vis[i];
        int nch = 0, g, k, away[7];
        if (npick[PASS_LIT] >= most && (!dark || npick[PASS_DARK] >= most) && npick[PASS_WATER] >= MAX_SUBMIT) break;
        for (c = v->s->mesh; c; c = c->next) nch++;
        for (g = 0; g < 7; g++) away[g] = g < 6 && face_away(g, v);
        /* the section's quads by face, as made (SecSlot.face_at): a face whose every quad looks away from the eye is
         * skipped whole, without reading its quads; the test per quad (faces_eye) still runs on the rest. The chunks
         * are walked as before (newest first), so a frame with more quads than the budget keeps the same ones */
        for (c = v->s->mesh, k = nch - 1; c; c = c->next, k--) {
            int b0 = k * QUADS_PER_CHUNK, b1 = b0 + c->n;
            for (g = 0; g < 7; g++) {
                int lo = v->s->face_at[g], hi = g < 6 ? v->s->face_at[g + 1] : v->s->quads;
                if (away[g]) continue;
                if (lo < b0) lo = b0;
                if (hi > b1) hi = b1;
            for (j = lo; j < hi; j++) {
                const Quad *q = &c->q[j - b0];
                p = q->tex;                              /* the low byte of its picture is enough to rule nearly every quad out */
                p = (p == (T_WATER & 255) || p == (T_WATER_FLOW & 255)) && IS_WATER_TEX(QUAD_TEX(q)) ? PASS_WATER : q->light == 0 ? PASS_DARK : PASS_LIT;
#ifdef DRAW_LISTS
                if (p == PASS_LIT && vis_listed[i]) continue;   /* 1.9 test build */
#endif
                if (p == PASS_DARK && !dark) continue;
                if (p == PASS_DARK && !quad_within(q, v->x, v->y, v->z, DARK_REACH)) continue;   /* 1.6.3: unlit walls
                                                         * fade to black by 12 blocks, so past that none is drawn (great caverns) */
                if (npick[p] >= (p == PASS_WATER ? MAX_SUBMIT : most)) continue;
                if (!faces_eye(q, v)) continue;
                if (IS_NEAR_PLANT_TEX(QUAD_TEX(q)) && (IS_SMALL_PLANT_TEX(QUAD_TEX(q)) ? !plant_keep(q, v) : v->dist > PLANT_DIST)) continue;
                                                         /* grass and flowers: near only; 0.9: ferns; 1.9: small plants thin out in the fog */
                if (v->dist > (reach - 14) * (reach - 14) && !quad_within(q, v->x, v->y, v->z, reach)) continue;   /* 0.7.6: round view */
                if (!v->inside && !quad_view_in(&qview, &v->qb, q)) continue;   /* 0.7.6: off screen, so the hardware would drop it */
                picks[p][npick[p]].q = q;
                picks[p][npick[p]].vi = (uint16_t)i;
                npick[p]++;
            }
            }
        }
    }
}

VX_HOT static void draw_pass(int pass, int *budget)
{
    int i, k, last = -1, tk = 0, at = -1, last_far = 0, uvs = 6, lift;
    glPolyFmt(pass == PASS_WATER ? POLY_ALPHA(20) | POLY_CULL_BACK | POLY_ID(2) | POLY_FOG
                                 : POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(1) | POLY_FOG);
    for (i = 0; i < npick[pass] && *budget > 0; i++) {
        const Quad *q = picks[pass][i].q;
        const Visible *v = &vis[picks[pass][i].vi];
        uint8_t pos[4][3], uv[4][2];
        uint16_t col;
        if (picks[pass][i].vi != at) {
            if (at >= 0) glPopMatrix(1);
            at = picks[pass][i].vi;
            glPushMatrix();
            glTranslatef32(v->x / 4, v->y / 4, v->z / 4);
        }
        {
            int t = QUAD_TEX(q), fa = calm_on && v->dist > CALM_DIST && (unsigned)t < T_COUNT && far_id[t];   /* 1.9.5 */
            if (t != last || fa != last_far) {
                last = t;
                last_far = fa;
                glBindTexture(GL_TEXTURE_2D, fa ? far_id[t] : tex_of(last));
                tk = tint_kind(last);
                uvs = fa ? 5 : 6;                       /* 8 texels a block, not 16 */
            }
        }
        quad_corners(q, pos, uv);
        lift = quad_cover(q) ? COVER_LIFT : 0;          /* 1.9: leaf litter and wildflowers just over the ground */
        glBegin(GL_QUADS);
        col = shade[QUAD_FACE(q)][QUAD_LIGHT(q->light, sky_dim)];
        /* 0.9.6: biome colours from the column. A face a block or less across (leaves, mostly) takes one; a wider
         * one (merged grass) one at each corner, so borders blend */
        if (tk && ((q->face & QUAD_FINE) ? QUAD_W(q) > 4 || QUAD_H(q) > 4 : QUAD_W(q) > 1 || QUAD_H(q) > 1)) {
            const uint8_t *m = lv_mul[col & 31];
            const uint16_t *tt = v->col->tint[tk - 1];
            for (k = 0; k < 4; k++) {
                GFX_COLOR = tint_mul(tt[(pos[k][2] >> 2) * TINT_N + (pos[k][0] >> 2)], m);
                glTexCoord2t16(uv[k][0] << uvs, uv[k][1] << uvs);
                glVertex3v16(pos[k][0] << 8, (pos[k][1] << 8) + lift, pos[k][2] << 8);
            }
        } else {
            if (tk) col = tint_mul(v->col->tint[tk - 1][(pos[0][2] >> 2) * TINT_N + (pos[0][0] >> 2)], lv_mul[col & 31]);
            GFX_COLOR = col;
            for (k = 0; k < 4; k++) {
                glTexCoord2t16(uv[k][0] << uvs, uv[k][1] << uvs);   /* quarter blocks: 4 texels (1.9.5: 2 far, with Calm) */
                glVertex3v16(pos[k][0] << 8, (pos[k][1] << 8) + lift, pos[k][2] << 8);
            }
        }
        --*budget;
    }
    if (at >= 0) glPopMatrix(1);
}

/* one thin strip lying in the plane "axis = at" */
static void strip(int axis, int at, int u0, int u1, int v0, int v1)
{
    int i;
    for (i = 0; i < 4; i++) {
        int p[3];
        p[axis] = at;
        p[(axis + 1) % 3] = (i == 1 || i == 2) ? u1 : u0;
        p[(axis + 2) % 3] = i >= 2 ? v1 : v0;
        glVertex3v16(p[0], p[1], p[2]);
    }
}

/* The hardware's wireframe mode is faint and emulators differ, so the target
 * block is outlined with solid strips along each edge. */
static void draw_outline(const Scene *sc)
{
    const int lo = -4, hi = BLOCK_V16 + 4, t = 24;
    int axis, side;

    glBindTexture(GL_TEXTURE_2D, 0);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(3));
    glPushMatrix();
    /* shrink toward the eye: same place on screen, a little nearer than the block */
    glScalef32(4050, 4050, 4050);
    glTranslatef32((FXI(sc->tx) - sc->ex) / 4, (FXI(sc->ty) - sc->ey) / 4, (FXI(sc->tz) - sc->ez) / 4);
    glBegin(GL_QUADS);
    GFX_COLOR = RGB15(1, 1, 1);
    for (axis = 0; axis < 3; axis++) for (side = 0; side < 2; side++) {
        int at = side ? hi : lo;
        strip(axis, at, lo, hi, lo, lo + t);
        strip(axis, at, lo, hi, hi - t, hi);
        strip(axis, at, lo, lo + t, lo + t, hi - t);
        strip(axis, at, hi - t, hi, lo + t, hi - t);
    }
    glPopMatrix(1);
}

/* items on the ground near the player: block items as small spinning cubes, others as a spinning icon */
/* 0.6: creatures as a few untextured boxes, arrows as thin sticks; only near ones */
static void box16(const MobBox *b, int tint, int l)
{
    static const signed char cube[6][4][3] = {
        { {0,0,0},{0,1,0},{1,1,0},{1,0,0} }, { {0,0,1},{1,0,1},{1,1,1},{0,1,1} },
        { {0,1,0},{0,1,1},{1,1,1},{1,1,0} }, { {0,0,0},{1,0,0},{1,0,1},{0,0,1} },
        { {0,0,0},{0,0,1},{0,1,1},{0,1,0} }, { {1,0,0},{1,1,0},{1,1,1},{1,0,1} } };
    static const uint8_t face_shade[6] = { 4, 5, 2, 3, 0, 1 };
    int f, k, r = b->r, g = b->g, bl = b->b;
    if (tint == 1) { r = 31; g /= 2; bl /= 2; }
    else if (tint == 3) { r = 31; g = g * 3 / 5 + 9; bl = bl * 3 / 10; }
    for (f = 0; f < 6; f++) {
        int v = shade[face_shade[f]][l] & 31;
        GFX_COLOR = RGB15(r * v / 31, g * v / 31, bl * v / 31);
        for (k = 0; k < 4; k++)
            glVertex3v16((cube[f][k][0] ? b->x1 : b->x0) * 64, (cube[f][k][1] ? b->y1 : b->y0) * 64,
                         (cube[f][k][2] ? b->z1 : b->z0) * 64);
    }
}

/* 0.8.3: the fishing line, one thin quad from the rod's tip to the bobber, worked out in eye space (app.c rod_line)
 * and drawn like the hand, from the eye. Returns the quads it sent */
static int draw_rod_line(const Scene *sc, const Arrow *a)
{
    /* the rod's tip at rest in draw_hand: texel (13, 3) of the rod's picture, turned 20 degrees, about
     * (0.21, -0.095, -0.2) blocks from the eye, in 1/4096 blocks */
    static const fx32 TIP[3] = { 866, -389, -819 };
    fx32 q[4][3];
    int k;
    if (!rod_line(sc, a, TIP, q)) return 0;
    glPushMatrix();
    glLoadIdentity();
    glBegin(GL_QUADS);
    GFX_COLOR = RGB15(3, 3, 3);
    for (k = 0; k < 4; k++) glVertex3v16(q[k][0] / 4, q[k][1] / 4, q[k][2] / 4);   /* 1 block = 1024 */
    glPopMatrix(1);
    return 1;
}

static int near_eye(const Scene *sc, fx32 x, fx32 z)
{
    return x - sc->ex <= FXI(20) && sc->ex - x <= FXI(20) && z - sc->ez <= FXI(20) && sc->ez - z <= FXI(20);
}

static int near_eye_n(const Scene *sc, fx32 x, fx32 z, int blocks)
{
    return x - sc->ex <= FXI(blocks) && sc->ex - x <= FXI(blocks) && z - sc->ez <= FXI(blocks) && sc->ez - z <= FXI(blocks);
}

static void draw_mobs(const Scene *sc, int *budget)
{
    static const MobBox STICK = { -1, -1, -5, 1, 1, 5, 18, 13, 7, 0 };
    static const MobBox FLARE = { -2, -2, -2, 2, 2, 2, 31, 8, 5, 0 };   /* 1.9.8 */
    static const MobBox EGG = { -1, -1, -1, 1, 2, 1, 31, 30, 27, 0 };
    static const MobBox BOBBER = { -1, -1, -1, 1, 2, 1, 30, 6, 6, 0 };   /* 0.8: a red bobber; 0.8.3: and its line */
    static const MobBox SOUL = { -3, -2, -3, 3, 3, 3, 16, 30, 30, 0 };   /* 1.9.8: a soul flame */
    int i, j, n;
    if (!sc->mobs) return;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(5) | POLY_FOG);
    glBindTexture(GL_TEXTURE_2D, 0);
    for (i = 0; i < MOB_MAX && *budget >= 24; i++) {
        const Mob *m = &sc->mobs[i];
        const MobBox *bx;
        int l, tint, scale, drawn = 0, detail;
        if (!m->health || !near_eye(sc, m->b.x, m->b.z)) continue;
        if (!world_point_seen(sc->w, fx_floor(m->b.x), fx_floor(m->b.y), fx_floor(m->b.z))) continue;   /* 0.7.5: behind walls */
        n = mob_model(m, &bx, &scale);
        l = QUAD_LIGHT(world_light(sc->w, fx_floor(m->b.x), fx_floor(m->b.y + FX_ONE / 2), fx_floor(m->b.z)), sky_dim);
        tint = m->hurt ? 1 : (m->flags & MF_BURNING) ? 3 : 0;
        glPushMatrix();
        glTranslatef32((m->b.x - sc->ex) / 4, (m->b.y - sc->ey) / 4, (m->b.z - sc->ez) / 4);
        glRotateYi(m->b.yaw / 2);
        if (scale > 1) glScalef32(inttof32(scale), inttof32(scale), inttof32(scale));   /* big slimes */
        detail = *budget >= 160 && near_eye_n(sc, m->b.x, m->b.z, 8);   /* 0.9.6: eyes, ears and spots only up close, with polygons to spare */
        if ((drawn = skin_draw(m, sc->poses ? &sc->poses[i] : NULL, l, detail)) != 0) { glPopMatrix(1); *budget -= drawn; continue; }   /* 1.9.8 */
        glBegin(GL_QUADS);
        for (j = 0; j < n; j++) {
            if (bx[j].pad && bx[j].pad != 3 && !detail) continue;   /* 1.8.5: a glowing detail shows from afar */
            box16(&bx[j], tint, bx[j].pad == 3 ? 15 : l);
            drawn++;
        }
        glPopMatrix(1);
        *budget -= drawn * 6;
    }
    for (i = 0; sc->arrows && i < ARROW_MAX && *budget >= 6; i++) {
        const Arrow *a = &sc->arrows[i];
        if (!a->age || !near_eye(sc, a->x, a->z) || !world_point_seen(sc->w, fx_floor(a->x), fx_floor(a->y), fx_floor(a->z))) continue;
        glPushMatrix();
        glTranslatef32((a->x - sc->ex) / 4, (a->y - sc->ey - (BOBBER_BITING(a) ? 480 : 0)) / 4, (a->z - sc->ez) / 4);   /* a biting bobber ducks */
        if (a->from != ARROW_BOBBER) glRotateYi(yaw_toward(a->vx, a->vz) / 2);
        glBegin(GL_QUADS);
        box16(a->from == ARROW_BOBBER ? &BOBBER : a->from == ARROW_FLARE ? &FLARE : a->from == ARROW_EGG || a->from == ARROW_SNOWBALL ? &EGG 
              : a->from == ARROW_FIREBALL || a->from == ARROW_FIREBALL_BACK ? &SOUL : &STICK, 0, 15);   /* a thrown egg is a small white box */
        glPopMatrix(1);
        *budget -= 6;
        if (a->from == ARROW_BOBBER && *budget >= 1) *budget -= draw_rod_line(sc, a);
    }
}

/* 0.9: rain streaks or snowflakes (a couple of dozen thin quads) and a lightning bolt (6), shapes from app.c */
static void draw_weather(const Scene *sc, int *budget)
{
    static fx32 q[WEATHER_DS][4][3];
    fx32 b[BOLT_SEGS][4][3];
    int n, i, k;
    glBindTexture(GL_TEXTURE_2D, 0);
    if (sc->rain && *budget > 0 && (n = weather_quads(sc, WEATHER_DS < *budget ? WEATHER_DS : *budget, q)) != 0) {
        glPolyFmt(POLY_ALPHA(sc->fall == 2 ? 28 : 14) | POLY_CULL_NONE | POLY_ID(6) | POLY_FOG);
        glPushMatrix();
        glBegin(GL_QUADS);
        GFX_COLOR = sc->fall == 2 ? RGB15(31, 31, 31) : RGB15(20, 22, 27);
        for (i = 0; i < n; i++) for (k = 0; k < 4; k++) glVertex3v16(q[i][k][0] / 4, q[i][k][1] / 4, q[i][k][2] / 4);   /* 1 block = 1024 */
        glPopMatrix(1);
        *budget -= n;
    }
    if (*budget >= BOLT_SEGS && (n = bolt_quads(sc, b)) != 0) {
        glPolyFmt(POLY_ALPHA(29) | POLY_CULL_NONE | POLY_ID(7));   /* no fog: it lights the sky */
        glPushMatrix();
        glTranslatef32((FXI(sc->bolt_x) + 2048 - sc->ex) / 4, (FXI(sc->bolt_y) - sc->ey) / 4, (FXI(sc->bolt_z) + 2048 - sc->ez) / 4);
        glScalef32(inttof32(8), inttof32(8), inttof32(8));   /* 48 blocks high: 1 block = 128 here, in v16 range */
        glBegin(GL_QUADS);
        GFX_COLOR = RGB15(28, 29, 31);
        for (i = 0; i < n; i++) for (k = 0; k < 4; k++) glVertex3v16(b[i][k][0] / 32, b[i][k][1] / 32, b[i][k][2] / 32);
        glPopMatrix(1);
        *budget -= n;
    }
}

static void draw_drops(const Scene *sc, int *budget)
{
    static const signed char cube[6][4][3] = {
        { {0,0,0},{0,1,0},{1,1,0},{1,0,0} }, { {0,0,1},{1,0,1},{1,1,1},{0,1,1} },
        { {0,1,0},{0,1,1},{1,1,1},{1,1,0} }, { {0,0,0},{1,0,0},{1,0,1},{0,0,1} },
        { {0,0,0},{0,0,1},{0,1,1},{0,1,0} }, { {1,0,0},{1,1,0},{1,1,1},{1,0,1} } };
    static const uint8_t uvs[4][2] = { {0,16},{0,0},{16,0},{16,16} };
    static const uint8_t face_shade[6] = { 4, 5, 2, 3, 0, 1 };
    const int S = BLOCK_V16 / 4;                       /* a quarter block */
    int i, f, k;
    if (!sc->drops) return;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(4) | POLY_FOG);
    for (i = 0; i < DROP_MAX && *budget >= 6; i++) {
        const Drop *d = &sc->drops[i];
        int t, l;
        if (!d->k.count || !world_point_seen(sc->w, fx_floor(d->x), fx_floor(d->y), fx_floor(d->z))) continue;
        if (d->x - sc->ex > FXI(24) || sc->ex - d->x > FXI(24) || d->z - sc->ez > FXI(24) || sc->ez - d->z > FXI(24))
            continue;
        l = QUAD_LIGHT(world_light(sc->w, fx_floor(d->x), fx_floor(d->y + FX_ONE / 4), fx_floor(d->z)), sky_dim);
        t = item_icon_tex(d->k.item);
        if (t < 0 && (d->k.item < I_STICK || d->k.item >= I_END)) continue;
        glPushMatrix();
        glTranslatef32((d->x - sc->ex) / 4, (d->y - sc->ey + FX_ONE / 8) / 4, (d->z - sc->ez) / 4);
        glRotateYi((int)(d->age % 120) * 32768 / 120);
        glBindTexture(GL_TEXTURE_2D, t >= 0 ? tex_of(t) : icon_id[d->k.item - I_STICK]);
        glBegin(GL_QUADS);
        if (t >= 0) {
            for (f = 0; f < 6; f++) {
                GFX_COLOR = item_tint(t, shade[face_shade[f]][l]);   /* 0.9.6 */
                for (k = 0; k < 4; k++) {
                    glTexCoord2t16(uvs[k][0] << 4, uvs[k][1] << 4);
                    glVertex3v16(cube[f][k][0] * S - S / 2, cube[f][k][1] * S - S / 2, cube[f][k][2] * S - S / 2);
                }
            }
            *budget -= 6;
        } else {
            GFX_COLOR = shade[0][l];
            for (k = 0; k < 4; k++) {
                glTexCoord2t16(uvs[k][0] << 4, uvs[k][1] << 4);
                glVertex3v16((uvs[k][0] ? 1 : -1) * S * 4 / 5, (uvs[k][1] ? -S / 2 : S * 11 / 10), 0);
            }
            *budget -= 1;
        }
        glPopMatrix(1);
    }
    for (i = 0; sc->falls && i < FALL_MAX && *budget >= 6; i++) {   /* 0.6.1: falling sand and gravel, full size */
        const Fall *fb = &sc->falls[i];
        int t, l, flash;
        if (!fb->id || (t = item_icon_tex(fb->id)) < 0) continue;
        if (fb->x - sc->ex > FXI(24) || sc->ex - fb->x > FXI(24) || fb->z - sc->ez > FXI(24) || sc->ez - fb->z > FXI(24))
            continue;
        l = QUAD_LIGHT(world_light(sc->w, fx_floor(fb->x), fx_floor(fb->y + FX_ONE / 2), fx_floor(fb->z)), sky_dim);
        flash = fb->id == B_TNT && !((fb->fuse / 5) & 1);   /* 0.9: primed TNT flashes, as in Beta */
        if (flash) l = 15;
        glPushMatrix();
        glTranslatef32((fb->x - sc->ex - FX_ONE / 2) / 4, (fb->y - sc->ey) / 4, (fb->z - sc->ez - FX_ONE / 2) / 4);
        glBindTexture(GL_TEXTURE_2D, tex_of(t));
        glBegin(GL_QUADS);
        for (f = 0; f < 6; f++) {
            GFX_COLOR = shade[flash ? 2 : face_shade[f]][l];
            for (k = 0; k < 4; k++) {
                glTexCoord2t16(uvs[k][0] << 4, uvs[k][1] << 4);
                glVertex3v16(cube[f][k][0] * BLOCK_V16, cube[f][k][1] * BLOCK_V16, cube[f][k][2] * BLOCK_V16);
            }
        }
        glPopMatrix(1);
        *budget -= 6;
    }
}

/* 0.9: floating notes over note blocks and jukeboxes: a head and a stem, two flat quads turned to face the eye, full bright */
static void draw_notes(const Scene *sc, int *budget)
{
    static const signed char Q[2][4] = { { -3, 0, 1, 3 }, { 0, 3, 1, 9 } };   /* x0 y0 x1 y1 in 1/16 blocks */
    int i, q;
    if (!sc->notes || !sc->nnotes) return;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(6) | POLY_FOG);
    glBindTexture(GL_TEXTURE_2D, 0);
    for (i = 0; i < sc->nnotes && *budget >= 2; i++) {
        const NoteFx *n = &sc->notes[i];
        if (!near_eye(sc, n->x, n->z) || !world_point_seen(sc->w, fx_floor(n->x), fx_floor(n->y), fx_floor(n->z))) continue;
        glPushMatrix();
        glTranslatef32((n->x - sc->ex) / 4, (n->y - sc->ey) / 4, (n->z - sc->ez) / 4);
        glRotateYi(sc->yaw / 2);
        glBegin(GL_QUADS);
        GFX_COLOR = RGB15(n->r, n->g, n->b);
        for (q = 0; q < 2; q++) {
            glVertex3v16(Q[q][0] * 64, Q[q][1] * 64, 0); glVertex3v16(Q[q][2] * 64, Q[q][1] * 64, 0);
            glVertex3v16(Q[q][2] * 64, Q[q][3] * 64, 0); glVertex3v16(Q[q][0] * 64, Q[q][3] * 64, 0);
        }
        glPopMatrix(1);
        *budget -= 2;
    }
}

/* 0.9.7: one quad, corners q (the world's, 1/4096 blocks) with texels (0,0) (tw,0) (tw,th) (0,th), at q[3] */
static void flat_quad(const Scene *sc, fx32 q[4][3], int tw, int th, uint16_t col)
{
    int j;
    glPushMatrix();
    glTranslatef32((q[3][0] - sc->ex) / 4, (q[3][1] - sc->ey) / 4, (q[3][2] - sc->ez) / 4);
    glBegin(GL_QUADS);
    GFX_COLOR = col;
    for (j = 0; j < 4; j++) {
        glTexCoord2t16((j == 1 || j == 2 ? tw : 0) << 4, (j < 2 ? 0 : th) << 4);
        glVertex3v16((q[j][0] - q[3][0]) / 4, (q[j][1] - q[3][1]) / 4, (q[j][2] - q[3][2]) / 4);
    }
    glPopMatrix(1);
}

/* 0.9.7: the nearest paintings bigger than the 0.8 ones, a quad each, as on PC (the mesh draws nothing for their
 * cells), leaving room for the hand */
static void draw_paintings(const Scene *sc, int *budget)
{
    int pick[PAINT_MOST_DS], n, i;
    if (*budget <= 8 || !(n = painting_nearest(sc, &view, reach, PAINT_MOST_DS, pick))) return;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(8) | POLY_FOG);
    for (i = 0; i < n && *budget > 8; i++) {
        fx32 q[4][3];
        int32_t m[3];
        int k, l;
        if (!painting_quad(sc->w, &sc->ents[pick[i]], 300, q, &k, m)) continue;   /* 0.07 block out, for the DSi's depth */
        l = QUAD_LIGHT(world_light(sc->w, m[0], m[1], m[2]), sky_dim);
        glBindTexture(GL_TEXTURE_2D, paint_id[k]);
        flat_quad(sc, q, PAINT_W[k] * 8, PAINT_H[k] * 8, shade[q[0][0] != q[1][0] ? 4 : 0][l]);
        --*budget;
    }
}

/* 0.9.7: the boards of the nearest signs turned between the four ways (the mesh draws only their posts) */
static void draw_sign_boards(const Scene *sc, int *budget)
{
    int pick[TURNED_MOST], n, i;
    if (*budget <= 8 || !(n = sign_turned_nearest(sc, &view, reach, TURNED_MOST, pick))) return;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(1) | POLY_FOG);
    glBindTexture(GL_TEXTURE_2D, tex_of(T_SIGN));
    for (i = 0; i < n && *budget > 8; i++) {
        const BlockEnt *e = &sc->ents[pick[i]];
        fx32 q[4][3];
        if (!sign_board_quad(sc->w, e, q)) continue;
        flat_quad(sc, q, 16, 8, shade[0][QUAD_LIGHT(world_light(sc->w, e->x, e->y, e->z), sky_dim)]);
        --*budget;
    }
}

/* 0.8.3: the writing on the nearest few signs, black letters from the font texture just in front of the board, as
 * on PC; a quad a letter, whole signs only, nearest first, within SIGN_QUADS and leaving room for the hand */
static void draw_sign_text(const Scene *sc, int *budget)
{
    static SignGlyph gl[SIGN_CHARS];
    int pick[SIGN_MOST], n, i, j, left = *budget - 6;
    if (left > SIGN_QUADS) left = SIGN_QUADS;
    if (left <= 0 || !(n = sign_nearest(sc, &view, sc->fov < 70 ? SIGN_RANGE_ZOOM : SIGN_RANGE, SIGN_MOST, pick))) return;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(7) | POLY_FOG);
    glBindTexture(GL_TEXTURE_2D, font_id);
    for (i = 0; i < n; i++) {
        const BlockEnt *e = &sc->ents[pick[i]];
        SignFace f;
        int m;
        if (!sign_face(world_get(sc->w, e->x, e->y, e->z), e, 123, &f)) continue;   /* 0.03 block out: PC's 0.02 plus a little for the DSi's depth */
        m = sign_glyphs(e, gl);
        if (m > left) break;
        glPushMatrix();
        glTranslatef32((f.x - sc->ex) / 4, (f.y - sc->ey) / 4, (f.z - sc->ez) / 4);
        glBegin(GL_QUADS);
        {   /* 0.9.7: the dye's colour, lit like the board, or full bright with glowstone dust */
            uint16_t ink = sign_ink(e);
            int l = QUAD_LIGHT(world_light(sc->w, e->x, e->y, e->z), sky_dim);
            GFX_COLOR = sign_glows(e) ? ink : tint_mul(ink, lv_mul[shade[2][l] & 31]);
        }
        for (j = 0; j < m; j++) {               /* 0.9.7: along the reader's right in 1/4096 (exact for the four ways) */
            int u, v, x0 = gl[j].x / 4, x1 = (gl[j].x + SIGN_GLYPH_W) / 4, y0 = gl[j].y / 4, y1 = (gl[j].y + SIGN_GLYPH_H) / 4;
            int ax0 = (f.ux * x0) >> 12, az0 = (f.uz * x0) >> 12, ax1 = (f.ux * x1) >> 12, az1 = (f.uz * x1) >> 12;
            sign_font_uv(gl[j].g, &u, &v);
            glTexCoord2t16(u << 4, (v + 10) << 4);
            glVertex3v16(ax0, y0, az0);
            glTexCoord2t16((u + 6) << 4, (v + 10) << 4);
            glVertex3v16(ax1, y0, az1);
            glTexCoord2t16((u + 6) << 4, v << 4);
            glVertex3v16(ax1, y1, az1);
            glTexCoord2t16(u << 4, v << 4);
            glVertex3v16(ax0, y1, az0);
        }
        glPopMatrix(1);
        left -= m;
        *budget -= m;
    }
}

/* 0.7.3: the player's own hand at the bottom right: a held block as a small cube, an item as its picture, or bare.
 * The DSi cannot clear depth in the middle of a frame, so the hand is drawn small and close to the eye (the same on
 * screen), nearer than any wall can come */
/* the picture of what the hand holds, bound */
static void bind_held(const Scene *sc)
{
    if (sc->held_worn && !stub_id[sc->held - I_STICK]) {
        static uint16_t px[256];
        int id = 0;
        pack_stub(sc->held, px);
        DC_FlushRange(px, sizeof(px));
        if (glGenTextures(1, &id)) {
            glBindTexture(GL_TEXTURE_2D, id);
            if (tex_upload(TEXTURE_SIZE_16, TEXTURE_SIZE_16, TEXGEN_TEXCOORD, px)) stub_id[sc->held - I_STICK] = id;
        }
    }
    if (sc->pull) glBindTexture(GL_TEXTURE_2D, bow_id(sc->pull));   /* 1.9.8 */
    else glBindTexture(GL_TEXTURE_2D, sc->held_worn && stub_id[sc->held - I_STICK] ? stub_id[sc->held - I_STICK] : icon_id[sc->held - I_STICK]);
}

static void draw_hand(const Scene *sc, int *budget)
{
    static const signed char cube[6][4][3] = {
        { {0,0,0},{0,1,0},{1,1,0},{1,0,0} }, { {0,0,1},{1,0,1},{1,1,1},{0,1,1} },
        { {0,1,0},{0,1,1},{1,1,1},{1,1,0} }, { {0,0,0},{1,0,0},{1,0,1},{0,0,1} },
        { {0,0,0},{0,0,1},{0,1,1},{0,1,0} }, { {1,0,0},{1,1,0},{1,1,1},{1,0,1} } };
    static const uint8_t uvs[4][2] = { {0,16},{0,0},{16,0},{16,16} };
    static const uint8_t face_shade[6] = { 4, 5, 2, 3, 0, 1 };
    static const MobBox ARM = { -2, -2, -12, 2, 2, 0, 27, 20, 15, 0 };
    const int K = BLOCK_V16 * 3 / 10;                  /* 0.3 of the size: one block of the hand's world, in v16 */
    const HandPose *hp = &sc->pose;                    /* 1.9.8 */
    int l = QUAD_LIGHT(world_light(sc->w, fx_floor(sc->ex), fx_floor(sc->ey), fx_floor(sc->ez)), sky_dim);
    int t = sc->held ? item_icon_tex(sc->held) : -1, f, k;
    if (*budget < 6) return;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(6));
    glPushMatrix();
    glLoadIdentity();
    /* the same place as on PC, times 0.3; f32 here: 1 block = 1024; 32768 a turn */
    glTranslatef32((K * (hp->at[0] + sc->hand[0])) >> 12, (K * (hp->at[1] + sc->hand[1])) >> 12, (K * (hp->at[2] + sc->hand[2])) >> 12);
    if (hp->turn[1]) glRotateYi(hp->turn[1] / 2);
    if (hp->turn[0]) glRotateXi(hp->turn[0] / 2);
    if (hp->turn[2]) glRotateZi(hp->turn[2] / 2);
    if (t >= 0) {
        int S = K * 2 / 5;                             /* 0.4 of a block */
        glBindTexture(GL_TEXTURE_2D, tex_of(t));
        glRotateYi(4096);                              /* 45 degrees */
        glBegin(GL_QUADS);
        for (f = 0; f < 6; f++) {
            GFX_COLOR = item_tint(t, shade[face_shade[f]][l]);   /* 0.9.6 */
            for (k = 0; k < 4; k++) {
                glTexCoord2t16(uvs[k][0] << 4, uvs[k][1] << 4);
                glVertex3v16(cube[f][k][0] * S - S / 2, cube[f][k][1] * S - S / 2, cube[f][k][2] * S - S / 2);
            }
        }
        *budget -= 6;
    } else if (sc->held >= I_STICK && sc->held < I_END) {
        int S = K / 4;
        bind_held(sc);
        if (!hp->tool) glRotateYi(-1820);              /* 20 degrees */
        glBegin(GL_QUADS);
        GFX_COLOR = shade[0][l];
        if (hp->tool) for (k = 0; k < 4; k++) {        /* 1.9.8: turned over, about its handle's end */
            int T = K * HAND_TOOL >> 12, x1 = T * 5 / 32, y0 = -T * 3 / 32;
            glTexCoord2t16((16 - uvs[k][0]) << 4, uvs[k][1] << 4);
            glVertex3v16(uvs[k][0] ? x1 : x1 - T, uvs[k][1] ? y0 : y0 + T, 0);
        } else for (k = 0; k < 4; k++) {
            glTexCoord2t16(uvs[k][0] << 4, uvs[k][1] << 4);
            glVertex3v16((uvs[k][0] ? 1 : -1) * S, uvs[k][1] ? -S * 4 / 5 : S * 6 / 5, 0);
        }
        *budget -= 1;
    } else {
        glBindTexture(GL_TEXTURE_2D, 0);
        glTranslatef32(K * 1 / 10, -K * 15 / 100, K * 45 / 100);
        glRotateXi(1820);
        glRotateYi(-1365);
        glScalef32(inttof32(3) * 16 / 100, inttof32(3) * 16 / 100, inttof32(3) * 16 / 100);   /* box16 draws 1 block = 1024: x 0.3 x 1.6 */
        glBegin(GL_QUADS);
        box16(&ARM, 0, l);
        *budget -= 6;
    }
    glPopMatrix(1);
}

/* 1.9.8: you, from outside: your body, the armor on it and what you hold (app/body.h): some 60 faces at most */
static void draw_body(const Scene *sc, int *budget)
{
    static const uint8_t face_shade[6] = { 4, 5, 2, 3, 0, 1 };
    static SkinLook l;
    static BodyHeld h;
    const Body *y = &sc->body;
    int i, f, v, t = sc->held ? item_icon_tex(sc->held) : -1;
    int light = QUAD_LIGHT(world_light(sc->w, fx_floor(y->x), fx_floor(y->y + EYE_H), fx_floor(y->z)), sky_dim);
    if (*budget < 70) return;
    glPushMatrix();
    glTranslatef32((y->x - sc->ex) / 4, (y->y - sc->ey) / 4, (y->z - sc->ez) / 4);
    glRotateYi(y->yaw / 2);
    for (i = 0; i <= ARMOR_N; i++) if (skin_you(y->wear, i, &l)) { l.flash = y->flash; *budget -= skin_show(&l, &y->pose, light, 1); }
    body_held(sc, 0, &h);
    if (h.kind) {
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(6) | POLY_FOG);
        if (h.kind == 2) glBindTexture(GL_TEXTURE_2D, tex_of(t)); else bind_held(sc);
        glBegin(GL_QUADS);
        for (f = 0; f < h.n; f++) {
            GFX_COLOR = h.kind == 2 ? item_tint(t, shade[face_shade[f]][light]) : shade[2][light];
            for (v = 0; v < 4; v++) {
                glTexCoord2t16(h.uv[v][0] << 8, h.uv[v][1] << 8);
                glVertex3v16(h.q[f][v][0] / 4, h.q[f][v][1] / 4, h.q[f][v][2] / 4);   /* 1 block = 1024 */
            }
        }
        *budget -= h.n;
    }
    glPopMatrix(1);
}

/* 0.9.6: the dug block's cracks over the faces that face the eye (up to 3 quads), pulled toward the eye like the
 * outline so they never sink into the block; lit as the eye is */
static void draw_cracks(const Scene *sc, int *budget)
{
    fx32 q[3][4][3];
    uint8_t uv[3][4][2];
    int n, i, k, l;
    if (*budget < 3 || !(n = crack_quads(sc, q, uv))) return;
    l = QUAD_LIGHT(world_light(sc->w, fx_floor(sc->ex), fx_floor(sc->ey), fx_floor(sc->ez)), sky_dim);
    glPolyFmt(POLY_ALPHA(22) | POLY_CULL_NONE | POLY_ID(8) | POLY_FOG);
    glBindTexture(GL_TEXTURE_2D, crack_id[sc->crack - 1]);
    glPushMatrix();
    glScalef32(4050, 4050, 4050);
    glBegin(GL_QUADS);
    GFX_COLOR = shade[2][l];
    for (i = 0; i < n; i++) for (k = 0; k < 4; k++) {
        glTexCoord2t16(uv[i][k][0] << 4, uv[i][k][1] << 4);
        glVertex3v16(q[i][k][0] / 4, q[i][k][1] / 4, q[i][k][2] / 4);   /* 1 block = 1024 */
    }
    glPopMatrix(1);
    *budget -= n;
}

/* 0.9.6: round shadows under the nearest few creatures and drops, fainter the higher they are (a quad each), and
 * the particles: small squares facing the eye, untextured (FX_PART_DS at most). Both leave 6 for the hand. The
 * hardware will not blend a see-through polygon over one with its own ID, so shadows and smoke never stack darker */
static void draw_shadows(const Scene *sc, int *budget)
{
    static FxShadow q[FX_SHADOW_DS];
    static const uint8_t uvs[4][2] = { {0,0},{16,0},{16,16},{0,16} };
    int n, i, k, most = *budget - 6 < FX_SHADOW_DS ? *budget - 6 : FX_SHADOW_DS;
    if (most <= 0 || !(n = fx_shadow_quads(sc, most, q))) return;
    glBindTexture(GL_TEXTURE_2D, shadow_id);
    for (i = 0; i < n; i++) {
        glPolyFmt(POLY_ALPHA(q[i].alpha) | POLY_CULL_NONE | POLY_ID(9) | POLY_FOG);
        glBegin(GL_QUADS);
        GFX_COLOR = RGB15(0, 0, 0);
        for (k = 0; k < 4; k++) {
            glTexCoord2t16(uvs[k][0] << 4, uvs[k][1] << 4);
            glVertex3v16(q[i].q[k][0] / 4, q[i].q[k][1] / 4, q[i].q[k][2] / 4);
        }
    }
    *budget -= n;
}

static void draw_particles(const Scene *sc, int *budget)
{
    static FxQuad q[FX_PART_DS];
    int n, i, k, most = *budget - 6 < FX_PART_DS ? *budget - 6 : FX_PART_DS, last = -1;
    if (most <= 0 || !(n = fx_particle_quads(sc, most, q))) return;
    glBindTexture(GL_TEXTURE_2D, 0);
    for (i = 0; i < n; i++) {
        int c = q[i].col, v = shade[2][q[i].light] & 31;
        if (q[i].alpha != last) {                    /* a new polygon format only when the see-through level changes */
            last = q[i].alpha;
            glPolyFmt(POLY_ALPHA(last) | POLY_CULL_NONE | POLY_ID(last == 31 ? 10 : 11) | POLY_FOG);
            glBegin(GL_QUADS);
        }
        GFX_COLOR = RGB15((c & 31) * v / 31, ((c >> 5) & 31) * v / 31, ((c >> 10) & 31) * v / 31);
        for (k = 0; k < 4; k++) glVertex3v16(q[i].q[k][0] / 4, q[i].q[k][1] / 4, q[i].q[k][2] / 4);
    }
    *budget -= n;
}

/* 0.9.6: the sky, lighter than the PC's: the clear colour is the horizon's, with the sunrise band (up to 12 quads)
 * only at dawn and dusk, the sun and moon (1 each), up to 16 flat clouds and up to 24 stars, all within SKY_DS_MOST
 * of what the frame has left. Everything sits 44 to 76 blocks out, past the 46 the ground reaches and inside the
 * far plane at 80, so the ground hides it without any fog; a cloud fades to the clear colour toward its edge */
#define SKY_DS_MOST 48
#define SKY_DS_CLOUDS 16
#define CLOUD_DS_RANGE 44
static void sky_v(const fx32 p[3]) { glVertex3v16(p[0] / 32, p[1] / 32, p[2] / 32); }   /* 1 block = 128 under the x8 */

static void draw_sky(const Scene *sc, const SkyLook *k, int *budget)
{
    static SkyVert band[SKY_SEGS_DS * 3][4];
    static fx32 st[SKY_STARS_DS][4][3];
    static CloudBox cb[SKY_DS_CLOUDS];
    static const uint8_t UV[4][2] = { { 0, 0 }, { 16, 0 }, { 16, 16 }, { 0, 16 } };
    const int far = POLY_CULL_NONE | POLY_RENDER_FAR_POLYS;
    fx32 q[4][3];
    int left = *budget < SKY_DS_MOST ? *budget : SKY_DS_MOST, n, i, v;
    if (!k->show || left <= 0) return;
    glPushMatrix();
    glScalef32(inttof32(8), inttof32(8), inttof32(8));
    for (i = 0; i < 2 && left > 0; i++) {              /* the sun and the moon */
        int a = (i ? k->moon_a : k->sun_a) * 31 / 255;
        if (a < 1 || !sky_body(k, i, FXI(70), q)) continue;
        glPolyFmt(POLY_ALPHA(a) | far | POLY_ID(20 + i));
        glBindTexture(GL_TEXTURE_2D, sky_id[i]);
        glBegin(GL_QUADS);
        GFX_COLOR = RGB15(31, 31, 31);
        for (v = 0; v < 4; v++) { glTexCoord2t16(UV[v][0] << 4, UV[v][1] << 4); sky_v(q[v]); }
        left--;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    if ((n = sky_dome(k, SKY_SEGS_DS, 1, FXI(76), left < SKY_SEGS_DS * 3 ? left : SKY_SEGS_DS * 3, band)) != 0) {
        glPolyFmt(POLY_ALPHA(31) | far | POLY_ID(22));
        glBegin(GL_QUADS);
        for (i = 0; i < n; i++) for (v = 0; v < 4; v++) {
            GFX_COLOR = RGB15(band[i][v].c[0] >> 3, band[i][v].c[1] >> 3, band[i][v].c[2] >> 3);
            glVertex3v16(band[i][v].p[0] / 32, band[i][v].p[1] / 32, band[i][v].p[2] / 32);
        }
        left -= n;
    }
    if (sc->clouds && left > 0 && (n = cloud_boxes(sc, CLOUD_DS_RANGE, 1, left < SKY_DS_CLOUDS ? left : SKY_DS_CLOUDS, cb)) != 0) {
        fx32 y = cb[0].y0 > FXI(52) ? FXI(52) : cb[0].y0 < -FXI(52) ? -FXI(52) : cb[0].y0;   /* far below: kept in reach */
        glPolyFmt(POLY_ALPHA(k->cloud_a * 31 / 255) | far | POLY_ID(23));
        glBegin(GL_QUADS);
        for (i = 0; i < n; i++) for (v = 0; v < 4; v++) {
            fx32 x = v == 1 || v == 2 ? cb[i].x1 : cb[i].x0, z = v >= 2 ? cb[i].z1 : cb[i].z0;
            int32_t ax = fx_floor(x < 0 ? -x : x), az = fx_floor(z < 0 ? -z : z), d = ax > az ? ax : az, f, c[3], ch;
            f = d <= CLOUD_DS_RANGE / 2 ? 0 : (d - CLOUD_DS_RANGE / 2) * 256 / (CLOUD_DS_RANGE / 2);   /* fades over the outer half */
            if (f > 256) f = 256;
            for (ch = 0; ch < 3; ch++) c[ch] = (k->cloud[ch] + (((k->fog[ch] - k->cloud[ch]) * f) >> 8)) >> 3;
            GFX_COLOR = RGB15(c[0], c[1], c[2]);
            glVertex3v16(x / 32, y / 32, z / 32);
        }
        left -= n;
    }
    if (left > 0 && (n = sky_stars(k, left < SKY_STARS_DS ? left : SKY_STARS_DS, FXI(72), 1229, st)) != 0) {   /* 0.3 blocks: about a pixel */
        int a = k->star_a * 31 / 255;
        if (a >= 1) {
            glPolyFmt(POLY_ALPHA(a) | far | POLY_RENDER_1DOT_POLYS | POLY_ID(24));
            glBegin(GL_QUADS);
            GFX_COLOR = RGB15(31, 31, 30);
            for (i = 0; i < n; i++) for (v = 0; v < 4; v++) sky_v(st[i][v]);
            left -= n;
        }
    }
    glPopMatrix(1);
    *budget -= (*budget < SKY_DS_MOST ? *budget : SKY_DS_MOST) - left;
}

#ifdef DRAW_LISTS
/* 1.9 (the DSi's way; NO_LISTS=1 builds without): ready-made draw lists. Each section's lit faces are kept as packed
 * hardware commands, one list a picture and a face direction, which the hardware takes in by DMA (glCallList) instead of
 * every corner being sent by hand each frame. A list holds no picture: the picture is bound before it, so pictures can
 * change (texture packs) and the lists stay good. Lists are made again when the section changes, the sky's light
 * changes, or it crosses the distances of Far pictures or Small plants, at most DL_PER_FRAME a frame, nearest first;
 * until then a section is drawn as before. The whole lot can be thrown away at once (dl_drop_all). Each list counts as
 * all its faces against the frame's 1,500, as the hardware may draw them all */
#define DL_HASH 2048
#define DL_PER_FRAME 4
#ifndef DL_SHOWN
#define DL_SHOWN 2                      /* a list's faces counted against the frame's 1,500: half, as the hardware drops the ones
                                         * off screen (counting them all left the land beyond the nearest sections undrawn) */
#endif
#define DL_BYTES_MOST (2 * 1024 * 1024)
typedef struct { uint16_t tex; uint8_t g; uint16_t quads; uint32_t *w; } DlSub;
#define DL_GONE ((const SecSlot *)1)    /* a freed entry, so the entries after it in the table are still found */
typedef struct {
    const SecSlot *s;                   /* NULL: never used; DL_GONE: freed */
    uint32_t rev, used, bytes;
    int8_t dim; uint8_t far, plants;
    uint16_t nsub;
    DlSub *sub;
} DlEntry;
static DlEntry dl[DL_HASH];
static uint32_t dl_frame, dl_bytes;
static void dl_free(DlEntry *e)
{
    int i;
    for (i = 0; i < e->nsub; i++) free(e->sub[i].w);
    free(e->sub);
    dl_bytes -= e->bytes < dl_bytes ? e->bytes : dl_bytes;   /* 1.9: never below zero, or no list is made again */
    memset(e, 0, sizeof(*e));
    e->s = DL_GONE;
}
static int dl_live(const DlEntry *e) { return e->s && e->s != DL_GONE; }
void dl_drop_all(void) { int i; for (i = 0; i < DL_HASH; i++) if (dl_live(&dl[i])) dl_free(&dl[i]); memset(dl, 0, sizeof(dl)); }
static DlEntry *dl_slot(const SecSlot *s, int make)
{
    uint32_t h = (uint32_t)((uintptr_t)s >> 4) * 2654435761u >> 21, k;
    DlEntry *spare = NULL;
    for (k = 0; k < DL_HASH; k++) {
        DlEntry *e = &dl[(h + k) & (DL_HASH - 1)];
        if (e->s == s) return e;
        if (e->s == DL_GONE) { if (!spare) spare = e; continue; }
        if (!e->s) return make ? (spare ? spare : e) : NULL;
    }
    return make ? spare : NULL;
}
/* packed commands: up to four ids in a word, then their arguments */
static uint32_t *dl_w, dl_n, dl_cap, dl_head, dl_ncmd, dl_args[8], dl_nargs;
static void dl_flush(void)
{
    uint32_t i;
    if (!dl_ncmd) return;
    if (dl_n + 1 + dl_nargs <= dl_cap) {
        dl_w[dl_n++] = dl_head;
        for (i = 0; i < dl_nargs; i++) dl_w[dl_n++] = dl_args[i];
    } else dl_cap = 0;                  /* out of room: the list is left out */
    dl_head = dl_ncmd = dl_nargs = 0;
}
static void dl_cmd(uint32_t id, int nargs, uint32_t a, uint32_t b)
{
    if (dl_ncmd == 4 || dl_nargs + nargs > 8) dl_flush();
    dl_head |= id << (dl_ncmd++ * 8);
    if (nargs > 0) dl_args[dl_nargs++] = a;
    if (nargs > 1) dl_args[dl_nargs++] = b;
}
static void dl_vertex(int u, int v, int x, int y, int z)
{
    dl_cmd(FIFO_TEX_COORD, 1, (uint32_t)(v & 0xFFFF) << 16 | (uint32_t)(u & 0xFFFF), 0);
    dl_cmd(FIFO_VERTEX16, 2, (uint32_t)(y & 0xFFFF) << 16 | (uint32_t)(x & 0xFFFF), (uint32_t)(z & 0xFFFF));
}
static int dl_build(DlEntry *e, const Visible *v, int far, int plants)
{
    static uint16_t cnt[7][T_COUNT];
    const SecSlot *s = v->s;
    const MeshChunk *c;
    int nch = 0, k, g, t, nsub = 0, j;
    DlSub *sub;
    memset(cnt, 0, sizeof(cnt));
    for (c = s->mesh; c; c = c->next) nch++;
    for (c = s->mesh, k = nch - 1; c; c = c->next, k--) for (g = 0; g < 7; g++) {
        int b0 = k * QUADS_PER_CHUNK, lo = s->face_at[g], hi = g < 6 ? s->face_at[g + 1] : s->quads;
        if (lo < b0) lo = b0;
        if (hi > b0 + c->n) hi = b0 + c->n;
        for (j = lo; j < hi; j++) {
            const Quad *q = &c->q[j - b0];
            t = QUAD_TEX(q);
            if (t >= T_COUNT || IS_WATER_TEX(t) || q->light == 0) continue;
            if (IS_NEAR_PLANT_TEX(t) && (IS_SMALL_PLANT_TEX(t) ? !plants : v->dist > PLANT_DIST)) continue;
            if (!cnt[g][t]++) nsub++;
        }
    }
    if (!(sub = (DlSub *)calloc((size_t)(nsub ? nsub : 1), sizeof(DlSub)))) return 0;
    e->sub = sub; e->nsub = 0; e->bytes = 0;
    for (g = 0; g < 7; g++) for (t = 0; t < T_COUNT; t++) {
        int tk = tint_kind(t), uvs = far && far_id[t] ? 5 : 6;
        if (!cnt[g][t]) continue;
        dl_cap = 2 + (uint32_t)cnt[g][t] * 20;
        if (!(dl_w = (uint32_t *)malloc(dl_cap * 4))) { e->bytes = 0; return 0; }
        dl_n = 1; dl_head = dl_ncmd = dl_nargs = 0;
        dl_cmd(FIFO_BEGIN, 1, GL_QUADS, 0);
        for (c = s->mesh, k = nch - 1; c; c = c->next, k--) {
            int b0 = k * QUADS_PER_CHUNK, lo = s->face_at[g], hi = g < 6 ? s->face_at[g + 1] : s->quads;
            if (lo < b0) lo = b0;
            if (hi > b0 + c->n) hi = b0 + c->n;
            for (j = lo; j < hi; j++) {
                const Quad *q = &c->q[j - b0];
                uint8_t pos[4][3], uv[4][2];
                uint16_t col;
                int i2;
                if (QUAD_TEX(q) != t || q->light == 0) continue;
                quad_corners(q, pos, uv);
                col = shade[QUAD_FACE(q)][QUAD_LIGHT(q->light, sky_dim)];
                if (tk && ((q->face & QUAD_FINE) ? QUAD_W(q) > 4 || QUAD_H(q) > 4 : QUAD_W(q) > 1 || QUAD_H(q) > 1)) {
                    const uint8_t *m = lv_mul[col & 31];
                    const uint16_t *tt = v->col->tint[tk - 1];
                    for (i2 = 0; i2 < 4; i2++) {
                        dl_cmd(FIFO_COLOR, 1, tint_mul(tt[(pos[i2][2] >> 2) * TINT_N + (pos[i2][0] >> 2)], m), 0);
                        dl_vertex(uv[i2][0] << uvs, uv[i2][1] << uvs, pos[i2][0] << 8, (pos[i2][1] << 8) + (quad_cover(q) ? COVER_LIFT : 0), pos[i2][2] << 8);
                    }
                } else {
                    if (tk) col = tint_mul(v->col->tint[tk - 1][(pos[0][2] >> 2) * TINT_N + (pos[0][0] >> 2)], lv_mul[col & 31]);
                    dl_cmd(FIFO_COLOR, 1, col, 0);
                    for (i2 = 0; i2 < 4; i2++) dl_vertex(uv[i2][0] << uvs, uv[i2][1] << uvs, pos[i2][0] << 8, (pos[i2][1] << 8) + (quad_cover(q) ? COVER_LIFT : 0), pos[i2][2] << 8);
                }
            }
        }
        dl_flush();
        if (!dl_cap) { free(dl_w); e->bytes = 0; return 0; }   /* 1.9: dl_bytes never had this entry's bytes */
        dl_w[0] = dl_n - 1;
        sub[e->nsub].tex = (uint16_t)(far && far_id[t] ? 0x8000 | t : t);
        sub[e->nsub].g = (uint8_t)g;
        sub[e->nsub].quads = cnt[g][t];
        sub[e->nsub].w = dl_w;
        e->nsub++;
        e->bytes += dl_n * 4;
    }
    dl_bytes += e->bytes;
    return 1;
}
/* which visible sections have their lists, making a few; drops lists of sections unseen for a while */
static void dl_prepare(int n)
{
    int i, made = 0;
    dl_frame++;
    for (i = (int)(dl_frame % 16); i < DL_HASH; i += 16)   /* unseen for 4 seconds: let go (first, so this frame's finds hold) */
        if (dl_live(&dl[i]) && dl_frame - dl[i].used > 120) dl_free(&dl[i]);
    for (i = 0; i < n; i++) {
        const Visible *v = &vis[i];
        int far = calm_on && v->dist > CALM_DIST, plants = v->dist <= plant_dist;
        DlEntry *e = dl_slot(v->s, 1);
        vis_listed[i] = 0;
        if (!e) continue;
        if (e->s == v->s && (e->rev != v->s->rev || e->dim != sky_dim || e->far != far || e->plants != plants)) {
            if (made >= DL_PER_FRAME) { e->used = dl_frame; continue; }
            dl_free(e);
        }
        if (!dl_live(e)) {
            if (made >= DL_PER_FRAME || dl_bytes > DL_BYTES_MOST) continue;
            made++;
            e->s = v->s; e->rev = v->s->rev; e->dim = (int8_t)sky_dim; e->far = (uint8_t)far; e->plants = (uint8_t)plants;
            if (!dl_build(e, v, far, plants)) { dl_free(e); continue; }
        }
        e->used = dl_frame;
        vis_listed[i] = 1;
    }
}
static void dl_draw(int n, int *budget)
{
    int i, j, last = -1;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(1) | POLY_FOG);
    for (i = 0; i < n && *budget > 0; i++) {
        const Visible *v = &vis[i];
        const DlEntry *e;
        int away[7], g;
        int want = 0;
        if (!vis_listed[i]) continue;
        if (!(e = dl_slot(v->s, 0))) { vis_listed[i] = 0; continue; }
        for (g = 0; g < 7; g++) away[g] = g < 6 && face_away(g, v);
        for (j = 0; j < e->nsub; j++) if (!away[e->sub[j].g]) want += e->sub[j].quads / DL_SHOWN;
        if (want > *budget) { vis_listed[i] = 0; continue; }   /* 1.9: not all of it fits: drawn the normal way, quad by
                                                 * quad as far as the budget goes, never half from a list and nothing after */
        glPushMatrix();
        glTranslatef32(v->x / 4, v->y / 4, v->z / 4);
        for (j = 0; j < e->nsub; j++) {
            const DlSub *u = &e->sub[j];
            if (away[u->g]) continue;
            if (u->tex != last) { last = u->tex; glBindTexture(GL_TEXTURE_2D, last & 0x8000 ? far_id[last & 0x7FFF] : tex_of(last)); }
            glCallList(u->w);
            *budget -= u->quads / DL_SHOWN;
        }
        glPopMatrix(1);
    }
}
#endif

static int draw_world(const Scene *sc)
{
    int n, budget = MAX_SUBMIT;

    int sky[3], i;
    SkyLook k;                                  /* 0.9.6 */

    sky_look(sc, &k);
    sky_dim = sc->dark;
    calm_on = sc->calm;                                 /* 1.9.5 */
#ifdef TEX8
    calm_on = 1;
#endif
    plant_dist = sc->plant_reach > 0 && sc->plant_reach < 20 ? sc->plant_reach * sc->plant_reach : PLANT_DIST;   /* 1.9.2 */
    {                                           /* 1.9: the small plants' fade, with the fog (Near: by 10 blocks) */
        int far = sc->plant_reach > 0 && sc->plant_reach < 20 ? sc->plant_reach * 4 : (sc->auto_view ? view_auto.reach : DS_REACH(sc->w)) * 4;
        plant_none_q = far * far;
        plant_all_q = far * far * 9 / 16;
    }
    if (sc->bright != shade_bright) make_shade(sc->bright);
    if (sc->in_water == 2) { sky[0] = 24; sky[1] = 8; sky[2] = 1; }
    else if (sc->in_water) { sky[0] = 2; sky[1] = 5; sky[2] = 12; }
    else if (sc->nether) { sky[0] = 9; sky[1] = 2; sky[2] = 1; }
    else if (sc->underground) { sky[0] = 1; sky[1] = 1; sky[2] = 1; }
    else {
        sky[0] = 17 - 16 * sc->dark / 11; sky[1] = 22 - 21 * sc->dark / 11; sky[2] = 29 - 26 * sc->dark / 11;
        if (sc->rain || sc->bolt) weather_sky(sc, sky, 31);   /* 0.9: grey in the rain, white in a lightning flash */
        if (sc->dark > 0) sky_dim = sc->dark * (100 - weather_flash(sc)) / 100;   /* the flash lights the land too (free here) */
        if (k.show) for (i = 0; i < 3; i++) sky[i] = k.fog[i] >> 3;   /* 0.9.6: the horizon, smooth through dusk */
    }
    glClearColor(sky[0], sky[1], sky[2], 31);
    reach = sc->auto_view ? view_auto.reach : DS_REACH(sc->w);   /* 1.2.4 */
    if (reach != fog_reach) fog_setup(reach);
    glFogColor(sky[0], sky[1], sky[2], 31);      /* the far edge fades into whatever is behind it */

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspectivef32(degreesToAngle(sc->fov <= 10 ? 10 : sc->fov < 70 ? 20 : 70), inttof32(4) / 3, 154, inttof32(20));   /* 0.7.5: Zoom
                                                 * button; 1.3: a spyglass */
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glRotateXi(-sc->pitch / 2);                 /* libnds: 32768 = one turn */
    glRotateYi(16384 - sc->yaw / 2);

    if (sc->has_target) draw_outline(sc);
    view_set(&view, sc->yaw, sc->pitch, sc->fov <= 10 ? 478 : sc->fov < 70 ? 963 : 3824, sc->fov <= 10 ? 358 : sc->fov < 70 ? 722 : 2868);
    quad_view_set(&qview, &view);              /* 1.2.4 */
    n = gather(sc);
    budget -= KEEP_FOR_THINGS;                  /* 0.7.6: the ground never crowds out creatures, drops and the hand */
    /* Unlit faces only matter away from open sky (caves, sealed rooms). */
#ifdef DRAW_LISTS
    dl_prepare(n);                              /* 1.9 */
    dl_draw(n, &budget);                        /* first: a section its lists can't all fit goes back to the quads */
#endif
    sort_quads(n, (world_light(sc->w, fx_floor(sc->ex), fx_floor(sc->ey), fx_floor(sc->ez)) >> 4) < 15, budget);   /* 1.2.4 */
    draw_pass(PASS_LIT, &budget);
    draw_pass(PASS_DARK, &budget);
    if (budget < 0) budget = 0;
    budget += KEEP_FOR_THINGS;
    if (sc->crack) draw_cracks(sc, &budget);    /* 0.9.6 */
    /* 1.4: big paintings and turned signs' boards before creatures and drops (16 quads at most): with a few creatures
     * near, they took the whole of what was held back, and the paintings (whose cells the mesh leaves empty) vanished */
    draw_moving(sc, &budget);                   /* 1.9.8 */
    draw_paintings(sc, &budget);                /* 0.9.7 */
    draw_sign_boards(sc, &budget);
    draw_drops(sc, &budget);
    if (sc->body.on) draw_body(sc, &budget);    /* 1.9.8: before the creatures: you're always there */
    draw_mobs(sc, &budget);
    draw_notes(sc, &budget);                    /* 0.9 */
    draw_sign_text(sc, &budget);                /* 0.8.3 */
    if (sc->rain || sc->bolt) draw_weather(sc, &budget);   /* 0.9 */
    draw_pass(PASS_WATER, &budget);
    draw_shadows(sc, &budget);                  /* 0.9.6: after the water, so they never take its quads */
    if (sc->fx != FX_OFF) draw_particles(sc, &budget);
    if (sc->show_hand) draw_hand(sc, &budget);         /* 0.7.3; 0.7.4 can turn it off */
    draw_sky(sc, &k, &budget);                  /* 0.9.6: last, from what is left */
    return MAX_SUBMIT - budget;
}

/* ---------------------------------------------------------------- main */
static void read_input(Input *in)
{
    uint32_t held, down;
    touchPosition t;
    static const struct { uint32_t ds, app; } map[] = {
        { KEY_UP, K_UP | K_MUP }, { KEY_DOWN, K_DOWN | K_MDOWN },
        { KEY_LEFT, K_LEFT | K_MLEFT }, { KEY_RIGHT, K_RIGHT | K_MRIGHT },   /* 0.9.2: menu focus left and right too */
        { KEY_A, K_JUMP | K_OK }, { KEY_B, K_SNEAK | K_BACK },
        { KEY_R, K_BREAK }, { KEY_L, K_PLACE },
        { KEY_X, K_NEXT }, { KEY_Y, K_PREV },
        { KEY_START, K_PAUSE }, { KEY_SELECT, K_FLY },
    };
    unsigned i;

    memset(in, 0, sizeof(*in));
    scanKeys();
    held = keysHeld();
    down = keysDown();
    for (i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        if (held & map[i].ds) in->held |= map[i].app;
        if (down & map[i].ds) in->pressed |= map[i].app;
    }
    if (held & KEY_TOUCH) {
        touchRead(&t);
        in->ptr_down = 1;
        in->ptr_moved = 1;
        in->ptr_x = t.px;
        in->ptr_y = t.py;
    }
    if (ow_nds_lid_shut(held)) app_suspend();
}

/* ---------------------------------------------------------------- 1.2: the still scene behind the menus
 * A 256-colour picture on each engine's layer 3, under the canvas: 64 KB in bank E for the top screen, and 32 KB for the
 * bottom one in the end of bank C, past the 192 lines its canvas uses (its rows are drawn two pixels tall, and never read
 * past row 127). It is part of the program (title_pic.h) and copied in once, before anything else is loaded, so it is on
 * both screens from the first moment. The hardware moves and scales it, so it costs the menus nothing; the bottom one's
 * colours are darker, under the buttons */
static int bg_still, bg_still_sub;
static void still_move(const StillView *v)
{
    REG_BG3PA = REG_BG3PD = (int16_t)v->step;
    REG_BG3PB = REG_BG3PC = 0;
    REG_BG3X = v->x; REG_BG3Y = v->top_y;
    REG_BG3PA_SUB = (int16_t)v->step; REG_BG3PD_SUB = (int16_t)(v->step / 2);
    REG_BG3PB_SUB = REG_BG3PC_SUB = 0;
    REG_BG3X_SUB = v->x; REG_BG3Y_SUB = v->bot_y;
}

/* the scene's dots and its 256 colours (two bytes each, lowest first) into both screens' picture memory */
static void still_copy(const uint8_t *pic, const uint8_t *pal)
{
    int i;
    DC_FlushRange(pic, STILL_W * (STILL_TOP + STILL_BOT));
    dmaCopyHalfWords(3, pic, bgGetGfxPtr(bg_still), STILL_W * STILL_TOP);
    dmaCopyHalfWords(3, pic + STILL_W * STILL_TOP, bgGetGfxPtr(bg_still_sub), STILL_W * STILL_BOT);
    BG_PALETTE[0] = BG_PALETTE_SUB[0] = MENU_SLATE & 0x7FFF;
    for (i = 1; i < 256; i++) {
        uint16_t c = (uint16_t)(pal[i * 2] | pal[i * 2 + 1] << 8);
        BG_PALETTE[i] = still_tone(c, STILL_LIT_TOP);
        BG_PALETTE_SUB[i] = still_tone(c, STILL_LIT_BOT);
    }
}

/* 1.9.7: Retro's scene isn't in the program (96 KB) but a file inside the .nds, read here when Retro is picked. rom is the
 * .nds itself, as the launcher names it. The header at 0x48 says where the list of files is; its first entry is where the
 * one file starts and ends (tools/title_pic.c makes it). 0: no name, not there, or damaged, and the usual scene stays */
#define VXS_BYTES (8 + 512 + STILL_W * (STILL_TOP + STILL_BOT))
static const char *rom;
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static int still_retro(void)
{
    FILE *f = rom ? fopen(rom, "rb") : NULL;
    uint8_t h[8], *d = NULL;
    int n = 0, k = 1, ok = 0;
    if (!f) return 0;
    if (fseek(f, 0x48, SEEK_SET) || fread(h, 1, 4, f) != 4) goto end;
    if (fseek(f, (long)le32(h), SEEK_SET) || fread(h, 1, 8, f) != 8) goto end;
    if (le32(h + 4) - le32(h) != VXS_BYTES || fseek(f, (long)le32(h), SEEK_SET)) goto end;
    if (!(d = (uint8_t *)malloc(VXS_BYTES))) goto end;
    for (; n < VXS_BYTES && k > 0; n += k) k = (int)fread(d + n, 1, VXS_BYTES - n < 256 ? (size_t)(VXS_BYTES - n) : 256, f);   /* small pieces: pack_vxp.c says why */
    ok = n == VXS_BYTES && !memcmp(d, "VXS1", 4) && ow_crc32(0, d + 8, VXS_BYTES - 8) == le32(d + 4);
    if (ok) still_copy(d + 520, d + 8);
end:
    free(d);
    fclose(f);
    return ok;
}

/* 1.9.7: the scene in the look in use: a saved pack brings its own */
static void still_look(void)
{
    const uint8_t *pal, *pic = app_look_still(&pal);
    if (!pic && pack_look() == LOOK_RETRO && still_retro()) return;
    if (!pic) { pic = (const uint8_t *)TITLE_PIC; pal = (const uint8_t *)TITLE_PAL; }
    still_copy(pic, pal);
}

static void still_setup(void)
{
    StillView v;
    vramSetBankE(VRAM_E_MAIN_BG);
    bg_still = bgInit(3, BgType_Bmp8, BgSize_B8_256x256, 0, 0);
    bg_still_sub = bgInitSub(3, BgType_Bmp8, BgSize_B8_256x256, 6, 0);
    if (bg_still < 0 || bg_still_sub < 0) ow_nds_fatal("Voxel X", "Could not set up the menu scene.");
    bgSetPriority(bg_still, 2);
    bgSetPriority(bg_still_sub, 2);
    videoBgDisable(0);                              /* the 3D layer lies over it, and has nothing to show yet */
    still_copy((const uint8_t *)TITLE_PIC, (const uint8_t *)TITLE_PAL);
    still_view(0, &v);
    still_move(&v);
}

static void still_show(void)                        /* in the blank between frames */
{
    static int on = 1;
    StillView v;
    app_still_view(&v);
    if (v.on) still_move(&v);
    if (v.on == on) return;
    on = v.on;
    if (on) { bgShow(bg_still); bgShow(bg_still_sub); }
    else { bgHide(bg_still); bgHide(bg_still_sub); }
}

static void fatal(const char *msg) { ow_nds_fatal("Voxel X", msg); }

/* ---------------------------------------------------------------- 0.9.1: sound
 * One hardware channel loops a ring of mono 16-bit samples forever. ARM9 timers 2 and 3 (0 and 1 are the
 * CPU timing pair) count the samples it has played: the sound clock is half the bus clock and its reload
 * is 1024 at 16384 Hz, so 2048 bus ticks are one sample and both stay in step. Each frame the mixer writes
 * up to LEAD samples ahead of the play position and clears the rest, so a long frame plays silence, not
 * a loop of old sound. Uses the libnds sound FIFO, which the stock ARM7 (arm7_minimal) serves. */
#define SND_RATE 16384
#define SND_RING 8192                               /* 0.5 s; a power of two that divides the 65536 count */
#define SND_LEAD 1536                               /* about 94 ms written ahead, enough for a slow frame */
static int16_t snd_ring[SND_RING] __attribute__((aligned(32)));
static uint32_t snd_wr, snd_last;                    /* samples written, and the last play count read */

static uint32_t snd_played(void)                    /* timer 3's 16-bit count widened by the frame-to-frame step */
{
    uint16_t now = TIMER_DATA(3);
    snd_last += (uint16_t)(now - (uint16_t)snd_last);
    return snd_last;
}

static void snd_fill(uint32_t from, uint32_t n, int mix)
{
    while (n) {
        uint32_t at = from & (SND_RING - 1), k = SND_RING - at < n ? SND_RING - at : n;
        if (mix) sound_mix(snd_ring + at, (int)k);
        else memset(snd_ring + at, 0, k * 2);
        from += k;
        n -= k;
    }
}

static int snd_ok = 1;                              /* 0.9.6: 0 if no sound channel could start */
static void snd_start(void)
{
    soundEnable();
    sound_init(SND_RATE);
    memset(snd_ring, 0, sizeof(snd_ring));
    DC_FlushRange(snd_ring, sizeof(snd_ring));
    TIMER_CR(2) = 0;
    TIMER_CR(3) = 0;
    TIMER_DATA(2) = (uint16_t)(65536 - 2048);
    TIMER_DATA(3) = 0;
    TIMER_CR(3) = TIMER_ENABLE | TIMER_CASCADE;
    if (soundPlaySample(snd_ring, SoundFormat_16Bit, sizeof(snd_ring), SND_RATE, 127, 64, true, 0) < 0) {
        TIMER_CR(3) = 0;                            /* 0.9.6: no free channel: the game goes on without sound */
        snd_ok = 0;
        return;
    }
    TIMER_CR(2) = TIMER_ENABLE | TIMER_DIV_1;
    snd_wr = snd_last = 0;
}

static void snd_pump(void)
{
    if (!snd_ok) return;                            /* 0.9.6 */
    uint32_t play = snd_played(), to = play + SND_LEAD;
    if ((int32_t)(snd_wr - (play + 64)) < 0) snd_wr = play + 64;   /* fell behind (a long frame): skip ahead */
    if ((int32_t)(to - snd_wr) > 0) {
        snd_fill(snd_wr, to - snd_wr, 1);
        snd_wr = to;
    }
    snd_fill(snd_wr, SND_RING - SND_LEAD - 512, 0);  /* the rest, up to a margin behind the play position */
    DC_FlushRange(snd_ring, sizeof(snd_ring));
}

/* 0.7.3: microseconds from the CPU timing timers ow_nds_boot starts (33.514 MHz); wraps about every
 * two minutes, which only cuts one frame's budget short */
/* 1.9: microseconds until the next refresh begins (the screen's line counter: 263 lines of 63.56 us, 192 drawn); 0 inside it */
static uint32_t to_vblank_us(void)
{
    unsigned v = *(volatile uint16_t *)0x04000006;     /* REG_VCOUNT */
    /* 1.9: in the blanking period (lines 192 to 262) a picture sent now is taken at the next one's start, 455 - v lines on */
    return v < 192 ? (192 - v) * 6356u / 100u : (455 - v) * 6356u / 100u;
}
/* 1.9: microseconds, counted on from the 33.5 MHz timer's steps: the timer itself wraps every 128 s, and reading it
 * straight sent the clock back once each time (the speed test's averages of thousands of ms) */
static uint32_t ds_usec(void)
{
    static uint32_t last_tick, us;
    static uint64_t frac;
    uint32_t t = cpuGetTiming(), d = t - last_tick;
    last_tick = t;
    frac += (uint64_t)d * 1000u;
    us += (uint32_t)(frac / 33514u);
    frac %= 33514u;
    return us;
}

int main(int argc, char **argv)
{
    Platform p;
    int bg_top, bg_bot, radius, chunks, quads = 0;
    uint32_t last_ms = 0, fps_from = 0, frames = 0;
    uint32_t room_from = 0;                         /* 1.9.3: Frame pace Steady: since when every frame had room to spare */
    int pace = 2, late = 0;                         /* the screen refreshes a frame: 2 (30 a second) or 3 (20) */
    char root[8];
    if (argc > 0 && argv && argv[0] && argv[0][0]) rom = argv[0];

    ow_nds_boot();
    if (!ow_nds_storage(root, sizeof(root))) fatal("Could not open the SD card.");

    memset(&p, 0, sizeof(p));
    p.is_ds = 1;
    snprintf(p.data_dir, sizeof(p.data_dir), "%svoxel-x", root);
    snprintf(p.browse_start, sizeof(p.browse_start), "%s", root);

    radius = isDSiMode() ? MAX_R : 2;
    chunks = isDSiMode() ? 4500 : 1800;
    p.world_mem = malloc(world_mem_size(radius, chunks));
    if (!p.world_mem && radius > 2) {
        radius = 2;
        chunks = 1800;
        p.world_mem = malloc(world_mem_size(radius, chunks));
    }
    if (!p.world_mem) fatal("Not enough memory.");
    p.max_radius = radius;
    p.chunks = chunks;
    p.entropy = ow_nds_entropy;
    p.usec = ds_usec;
    p.packs = 1;                                    /* 1.9.7 */
#ifdef DRAW_LISTS
    save_low_memory = dl_drop_all;              /* 1.9: a save short of memory takes the lists' back; they are made again */
#endif

    lcdMainOnTop();
    videoSetMode(MODE_5_3D);
    vramSetBankB(VRAM_B_MAIN_BG_0x06020000);     /* 1.2: after bank E, which holds the menus' scene */
    bg_top = bgInit(2, BgType_Bmp16, BgSize_B16_256x256, 8, 0);
    if (bg_top < 0) fatal("Could not set up the top screen.");   /* 0.9.6 */
    bgSetPriority(bg_top, 0);                   /* canvas over the 3D layer */
    REG_BG0CNT = BG_PRIORITY(1);
    videoSetModeSub(MODE_5_2D);
    vramSetBankC(VRAM_C_SUB_BG);
    bg_bot = bgInitSub(2, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    if (bg_bot < 0) fatal("Could not set up the bottom screen.");   /* 0.9.6 */
    bgSetPriority(bg_bot, 0);
    dmaFillHalfWords(0, bgGetGfxPtr(bg_top), 256 * 256 * 2);
    dmaFillHalfWords(0, bgGetGfxPtr(bg_bot), 256 * 256 * 2);
    still_setup();                                  /* 1.2 */

    gfx_setup();
    snd_start();                                    /* 0.9.1: before app_init, which sets the volumes from settings */
    app_init(&p);
    pictures_setup();                               /* 1.9.7: after the settings, which name the look */
    still_look();
    view_auto_init(&view_auto);

    uint32_t carry_us = 0, carry0;
    for (;;) {
        Input in;
        Scene sc;
        uint32_t vb0 = ow_nds_vblanks(), used;
        uint32_t now = ow_nds_ms();
        int ms = (int)(now - last_ms);
        last_ms = now;

        read_input(&in);
        {                                               /* 1.9: the speed test times the parts of a frame */
            uint32_t f0 = ds_usec();
            app_frame(&in, ms, &top, &bot);
            if (pics_rev != pack_rev()) {               /* 1.9.7: another look was picked. The 3D picture on the screen is made of
                                                         * the old one, so it's hidden; app_scene has a new one drawn, in a menu too */
                videoBgDisable(0);
                pictures_setup();
                still_look();
            }
            PROF(P_SCENE, app_scene(&sc));
            if (sc.draw3d) PROF(P_DRAW, quads = draw_world(&sc));
            prof_us[P_SCREENS] += carry_us;             /* 1.9: the last frame's screen copies and sound, after its wait */
            app_prof_frame(ds_usec() - f0 + carry_us);
        }
        if (sc.draw3d && sc.auto_view) view_auto_step(&view_auto, ms);   /* 1.2.4: last frame's length moves the Auto view */
        if (sc.steady && sc.draw3d && !sc.hold) {       /* 1.9.3: Steady shows a new picture every pace refreshes, no sooner */
            int room = ow_nds_vblanks() - vb0 < (uint32_t)pace - 1;   /* done with time left over */
            while (ow_nds_vblanks() - vb0 < (uint32_t)pace - 1) {   /* 1.9: the wait loads land, if a part fits */
                uint32_t l = to_vblank_us();
                if (!(l > 3000 && app_idle(l - 1000))) swiWaitForVBlank();
            }
            if (!room || pace == 2) room_from = ow_nds_vblanks();
        }
        {                                               /* 1.9.8: eyes closing and opening: the top screen's own dimmer */
            static int dim;
            int d = sc.draw3d && sc.veil > 0 ? sc.veil * 16 / 256 : 0;
            if (d != dim) setBrightness(1, -(dim = d));
        }
        if (!sc.hold) glFlush(0);                       /* 1.2: a menu in a world: the last picture of it stays up */
        {                                               /* 1.9: until the screen takes the picture, load land if a part fits;
                                                         * when that ran past the refresh, the picture is up: no wait */
            uint32_t vb = ow_nds_vblanks(), l = to_vblank_us();
            if (l > 3000) app_idle(l - 1000);
            if (ow_nds_vblanks() == vb) swiWaitForVBlank();
        }
        used = ow_nds_vblanks() - vb0;
        if (sc.steady && sc.draw3d && !sc.hold) {       /* 10 late frames in a row: one refresh more; 5 seconds with room: one less */
            late = used > (uint32_t)pace ? late + 1 : 0;
            if (0 && late >= 10 && pace < 3) { pace = 3; late = 0; room_from = ow_nds_vblanks(); }   /* 1.9: Steady holds 30: a late
                                                     * frame shows one refresh later, as on Free, but it never drops to 20 */
            else if (pace == 3 && ow_nds_vblanks() - room_from >= 300) { pace = 2; late = 0; }
        } else { pace = 2; late = 0; room_from = ow_nds_vblanks(); }
        carry0 = ds_usec();
        flow_show(&sc);                                 /* 1.9.8: first, while the 3D hardware rests */
        if (sc.draw3d || sc.hold) videoBgEnable(0);     /* 1.2: no 3D: the still scene, or the plain colour, shows instead */
        else videoBgDisable(0);
        still_show();
        snd_pump();

        if (app_dirty() & 1) {
            DC_FlushRange(top_px, sizeof(top_px));
            dmaCopy(top_px, bgGetGfxPtr(bg_top), sizeof(top_px));
        }
        if (app_dirty() & 2) {
            DC_FlushRange(bot_px, sizeof(bot_px));
            dmaCopy(bot_px, bgGetGfxPtr(bg_bot), sizeof(bot_px));
        }

        carry_us = ds_usec() - carry0;
        frames++;
        if (now - fps_from >= 1000) {
            app_set_fps((int)(frames * 1000u / (now - fps_from)), quads);
            fps_from = now;
            frames = 0;
        }
    }
}
