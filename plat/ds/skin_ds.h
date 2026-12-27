/* 1.9.8: a painted creature on the DSi (core/skin.c). Included by main.c. SPDX-License-Identifier: MIT */
#include "../../core/skin.h"

static int skin_id[SKIN_N];             /* the pictures, 1 KB each at 16 colours; 0: no room, draw the boxes */
static int skin_pal[SKIN_N][SKIN_KINDS];         /* who holds the colours of each kind of it: palettes take 32 bytes each */
static int flash_pal[3];                /* and of the two flashes, shared by every skin */

/* a palette kept for later: it needs a picture to belong to, so a tiny one (32 bytes) */
static int skin_keep(const uint16_t *pal)
{
    static uint8_t none[32] __attribute__((aligned(4)));
    int id = 0;
    if (!glGenTextures(1, &id)) return 0;
    glBindTexture(GL_TEXTURE_2D, id);
    if (glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16, TEXTURE_SIZE_8, TEXTURE_SIZE_8, 0, TEXGEN_TEXCOORD, none)
        && glColorTableEXT(GL_TEXTURE_2D, 0, 16, 0, 0, pal)) return id;
    glDeleteTextures(1, &id);
    return 0;
}

static void skin_setup(void)            /* at the end of gfx_setup: what doesn't fit is drawn as boxes, as before */
{
    static uint8_t px[SKIN_W * SKIN_H], nib[SKIN_W * SKIN_H / 2] __attribute__((aligned(4)));
    uint16_t pal[16];
    int k, i;
    vramSetBankG(VRAM_G_TEX_PALETTE_SLOT1);         /* 16 KB more for palettes: bank F has under 1 KB left */
    for (i = 1; i < 3; i++) { skin_flash(i, pal); flash_pal[i] = skin_keep(pal); }
    for (k = 0; k < SKIN_N; k++) {
        skin_pixels(k, px);
        for (i = 0; i < SKIN_W * SKIN_H; i += 2) nib[i / 2] = (uint8_t)(px[i] | px[i + 1] << 4);
        DC_FlushRange(nib, sizeof(nib));
        if (!glGenTextures(1, &skin_id[k])) { skin_id[k] = 0; return; }
        glBindTexture(GL_TEXTURE_2D, skin_id[k]);
        for (i = 0; i < skin_kinds(k); i++) {
            if (skin_set(k) != k) { skin_pal[k][i] = skin_pal[skin_set(k)][i]; continue; }
            skin_colours(k, i, pal);
            skin_pal[k][i] = skin_keep(pal);
        }
        glBindTexture(GL_TEXTURE_2D, skin_id[k]);
        if (!skin_pal[k][0] || !glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16, TEXTURE_SIZE_64, TEXTURE_SIZE_32, 0,
                                              TEXGEN_TEXCOORD | GL_TEXTURE_COLOR0_TRANSPARENT, nib)
            || !glAssignColorTable(GL_TEXTURE_2D, skin_pal[k][0])) { glDeleteTextures(1, &skin_id[k]); skin_id[k] = 0; }
    }
}

/* called with the matrix on the creature and no picture bound, and leaves it so. The faces it sent; 0: draw the boxes */
static int skin_draw(const Mob *m, int light, int detail)
{
    static const uint8_t face_shade[6] = { 4, 5, 2, 3, 0, 1 };   /* as box16's */
    static SkinLook l;
    int8_t pos[4][3];
    int16_t uv[4][2];
    int i, f, k, sent = 0, pal;
    uint16_t col;
    if (!skin_look(m, &l) || !skin_id[l.skin]) return 0;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(5) | POLY_FOG);
    glBindTexture(GL_TEXTURE_2D, skin_id[l.skin]);
    pal = l.flash ? flash_pal[l.flash] : skin_pal[l.skin][l.kind];
    if (pal) glAssignColorTable(GL_TEXTURE_2D, pal);
    glBegin(GL_QUADS);
    for (i = 0; i < l.n; i++) {
        if (l.p[i].b.pad && l.p[i].b.pad != 3 && !detail) continue;
        for (f = 0; f < 6; f++) {
            if (!(l.p[i].faces >> f & 1)) continue;
            skin_face(&l.p[i], f, pos, uv);
            col = shade[face_shade[f]][l.p[i].b.pad == 3 ? 15 : light];   /* a glowing part at full light, and from afar */
            if (l.p[i].wool) {
                const uint8_t *by = lv_mul[col & 31];
                col = RGB15(by[l.dye & 31], by[l.dye >> 5 & 31], by[l.dye >> 10 & 31]);
            }
            GFX_COLOR = col;
            for (k = 0; k < 4; k++) {
                glTexCoord2t16(uv[k][0], uv[k][1]);
                glVertex3v16(pos[k][0] * 64, pos[k][1] * 64, pos[k][2] * 64);
            }
            sent++;
        }
    }
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(5) | POLY_FOG);
    glBindTexture(GL_TEXTURE_2D, 0);
    return sent;
}
