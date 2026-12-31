/* 1.9.8: a painted creature on the DSi (core/skin.c). Included by main.c. SPDX-License-Identifier: MIT */
#include "../../core/skin.h"

static int skin_id[SKIN_N][SKIN_KINDS]; /* the pictures, 1 KB each at 16 colours, one for all kinds unless a pack paints them; 0: no room, draw the boxes */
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

/* a creature's picture, with whose colours; 0: no room */
static int skin_send(const uint8_t *px, int pal)
{
    static uint8_t nib[SKIN_W * SKIN_H / 2] __attribute__((aligned(4)));
    int id = 0, i;
    for (i = 0; i < SKIN_W * SKIN_H; i += 2) nib[i / 2] = (uint8_t)(px[i] | px[i + 1] << 4);
    DC_FlushRange(nib, sizeof(nib));
    if (!glGenTextures(1, &id)) return 0;
    glBindTexture(GL_TEXTURE_2D, id);
    if (glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16, TEXTURE_SIZE_64, TEXTURE_SIZE_32, 0, TEXGEN_TEXCOORD | GL_TEXTURE_COLOR0_TRANSPARENT, nib)
        && glAssignColorTable(GL_TEXTURE_2D, pal)) return id;
    glDeleteTextures(1, &id);
    return 0;
}
static int pack_painted(int skin, int kind) { static uint8_t px[SKIN_W * SKIN_H]; uint16_t pal[16]; return pack_look() == LOOK_SAVED && vxp_coat(NULL, coat_of(skin, kind), px, pal); }

static void skin_make_ready(int k);
static void skin_setup(void)            /* at the end of gfx_setup: what doesn't fit is drawn as boxes, as before */
{
    static uint8_t px[SKIN_W * SKIN_H];
    uint16_t pal[16];
    int k, i;
    memset(skin_id, 0, sizeof(skin_id)); memset(skin_pal, 0, sizeof(skin_pal));   /* 1.9.7: another look loads all pictures anew */
    vramSetBankG(VRAM_G_TEX_PALETTE_SLOT1);         /* 16 KB more for palettes: bank F has under 1 KB left */
    for (i = 1; i < 3; i++) { skin_flash(i, pal); flash_pal[i] = skin_keep(pal); }
    for (k = 0; k < SKIN_N; k++) {
        int all = 0, one = 0;
        for (i = 0; i < skin_kinds(k); i++) {
            int own = pack_look() == LOOK_SAVED && vxp_coat(NULL, coat_of(k, i), px, pal);   /* 1.9.8: painted by the pack */
            if (!own) skin_colours(k, i, pal);
            skin_pal[k][i] = !own && skin_set(k) != k && !pack_painted(skin_set(k), i) ? skin_pal[skin_set(k)][i] : skin_keep(pal);
            if (!skin_pal[k][i]) continue;
            if (own) skin_id[k][i] = skin_send(px, skin_pal[k][i]);
            else {
                if (!all) { skin_pixels(k, px); all = skin_send(px, skin_pal[k][i]); }
                skin_id[k][i] = all;
            }
            one |= skin_id[k][i];
        }
        if (one) skin_make_ready(k);
    }
}

/* every face's corners, worked out once: a corner of the picture and one of the creature in a word each, just as the 3D
 * hardware takes them (its 10-bit corners count in 64ths, which are sixteenths of a block here), so sending a face is nine
 * writes. A step only moves a leg's words along. 22 KB for all of them; without room each face is worked out as it's sent */
typedef struct { uint32_t uv, at; } SkinCorner;
typedef struct { const SkinCorner *c; int8_t y0, z0; } SkinReady;
static SkinReady skin_ready[SKIN_N][SKIN_PARTS];

static void skin_corners(const SkinPart *p, int f, SkinCorner c[4])
{
    int8_t pos[4][3];
    int16_t uv[4][2];
    int k;
    skin_face(p, f, pos, uv);
    for (k = 0; k < 4; k++) {
        c[k].uv = (uint16_t)uv[k][0] | (uint32_t)uv[k][1] << 16;
        c[k].at = (pos[k][0] & 1023u) | (pos[k][1] & 1023u) << 10 | (pos[k][2] & 1023u) << 20;
    }
}

static void skin_make_ready(int k)
{
    SkinPart p;
    int i, f, n;
    for (i = 0; skin_still(k, i, &p); i++) {
        SkinCorner *c;
        if (skin_ready[k][i].c) continue;          /* made already */
        for (f = n = 0; f < 6; f++) n += p.faces >> f & 1;
        if (!(c = (SkinCorner *)malloc(sizeof(SkinCorner) * 4 * (size_t)n))) return;
        skin_ready[k][i].c = c; skin_ready[k][i].y0 = p.b.y0; skin_ready[k][i].z0 = p.b.z0;
        for (f = 0; f < 6; f++) if (p.faces >> f & 1) { skin_corners(&p, f, c); c += 4; }
    }
}

#ifdef SX_NDS_H                          /* Studio-X's stand-in DSi has no 10-bit corners */
#define SKIN_SEND(t, v) do { uint32_t a_ = (v); glTexCoord2t16((int16_t)(t), (int16_t)((t) >> 16)); \
    glVertex3v16((int32_t)(a_ << 22) >> 22 << 6, (int32_t)(a_ << 12) >> 22 << 6, (int32_t)(a_ << 2) >> 22 << 6); } while (0)
#else
#define SKIN_SEND(t, v) do { GFX_TEX_COORD = (t); GFX_VERTEX10 = (v); } while (0)
#endif

/* one part's faces */
static int skin_part(const SkinLook *l, const SkinPart *p, int light)
{
    static const uint8_t face_shade[6] = { 4, 5, 2, 3, 0, 1 };   /* as box16's */
    const SkinReady *r = &skin_ready[l->skin][p->id];
    const SkinCorner *c = r->c;
    SkinCorner own[4];
    int f, dy = p->b.y0 - r->y0, dz = p->b.z0 - r->z0, sent = 0;
    if (p->b.pad == 3) light = 15;                /* a glowing part at full light, and from afar */
    for (f = 0; f < 6; f++) {
        uint32_t col;
        if (!(p->faces >> f & 1)) continue;
        col = shade[face_shade[f]][light];
        if (p->wool) {
            const uint8_t *by = lv_mul[col & 31];
            col = RGB15(by[l->dye & 31], by[l->dye >> 5 & 31], by[l->dye >> 10 & 31]);
        }
        GFX_COLOR = col;
        if (!r->c || dy | dz) {                   /* a leg on its way */
            int k;
            if (!r->c) skin_corners(p, f, own);
            else for (k = 0; k < 4; k++) {
                own[k].uv = c[k].uv;
                own[k].at = (c[k].at & 1023u) | (((c[k].at >> 10) + (uint32_t)dy) & 1023u) << 10 | (((c[k].at >> 20) + (uint32_t)dz) & 1023u) << 20;
            }
            for (k = 0; k < 4; k++) SKIN_SEND(own[k].uv, own[k].at);
        } else {
            SKIN_SEND(c[0].uv, c[0].at); SKIN_SEND(c[1].uv, c[1].at);
            SKIN_SEND(c[2].uv, c[2].at); SKIN_SEND(c[3].uv, c[3].at);
        }
        if (r->c) c += 4;
        sent++;
    }
    return sent;
}

/* called with the matrix on the creature and no picture bound, and leaves it so. The faces it sent; 0: draw the boxes */
static int skin_show(const SkinLook *l, const MobPose *pose, int light, int detail)
{
    int16_t t[SKIN_PARTS][3];
    int i, g, sent = 0, pal, turned = 0, k;               /* turned: a bit for each joint that is */
    if (!skin_id[l->skin][l->kind]) return 0;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(5) | POLY_FOG);
    glBindTexture(GL_TEXTURE_2D, skin_id[l->skin][l->kind]);
    pal = l->flash ? flash_pal[l->flash] : skin_pal[l->skin][l->kind];
    if (pal) glAssignColorTable(GL_TEXTURE_2D, pal);
    for (g = 0; pose && g < l->joints; g++)
        if (skin_turn(&l->joint[g], pose, t[g]) || (SKIN_ON_HEAD(l->joint[g].what) && (turned & 1))) turned |= 1 << g;
    glBegin(GL_QUADS);
    for (i = 0; i < l->n; i++) {                       /* first the parts that aren't turned */
        const SkinPart *p = &l->p[i];
        if ((p->b.pad && p->b.pad != 3 && !detail) || (p->joint && (turned >> (p->joint - 1) & 1))) continue;
        sent += skin_part(l, p, light);
    }
    for (g = 0; g < l->joints; g++) {                  /* then each joint's, the 3D hardware turning them */
        int on = 0;
        if (!(turned >> g & 1)) continue;
        for (i = 0; i < l->n; i++) {
            const SkinPart *p = &l->p[i];
            if (p->joint != g + 1 || (p->b.pad && p->b.pad != 3 && !detail)) continue;
            if (!on) {
                on = 1;
                glPushMatrix();
                for (k = SKIN_ON_HEAD(l->joint[g].what) ? 0 : g; ; k = g) {   /* an ear turns with the head */
                    const int8_t *at = l->joint[k].at;
                    glTranslatef32(at[0] * 64, at[1] * 64, at[2] * 64);
                    if (t[k][0]) glRotateYi(t[k][0] / 2);
                    if (t[k][1]) glRotateXi(t[k][1] / 2);
                    if (t[k][2]) glRotateZi(t[k][2] / 2);
                    glTranslatef32(-at[0] * 64, -at[1] * 64, -at[2] * 64);
                    if (k == g) break;
                }
                glBegin(GL_QUADS);
            }
            sent += skin_part(l, p, light);
        }
        if (on) glPopMatrix(1);
    }
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(5) | POLY_FOG);
    glBindTexture(GL_TEXTURE_2D, 0);
    return sent;
}

static int skin_draw(const Mob *m, const MobPose *pose, int light, int detail)
{
    static SkinLook l;
    return skin_look(m, &l) ? skin_show(&l, pose, light, detail) : 0;
}
