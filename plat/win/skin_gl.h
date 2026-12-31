/* 1.9.8: a painted creature on Windows (core/skin.c). Included by main.c. SPDX-License-Identifier: MIT */
#include "../../core/skin.h"

static uint32_t skin_rgba(uint16_t c)
{
    return 0xFF000000u | (uint32_t)((c >> 10 & 31) * 255 / 31) << 16 | (uint32_t)((c >> 5 & 31) * 255 / 31) << 8 | (uint32_t)((c & 31) * 255 / 31);
}

/* a picture for each skin and kind of it, plain and in the two flashes, made the first time one is seen, and again in another
 * look. A pack's own is kept at its own size */
static GLuint skin_tex(int skin, int kind, int flash)
{
    static GLuint id[SKIN_N][SKIN_KINDS][3];
    static uint8_t px[SKIN_W * SKIN_H];
    static uint32_t rgba[COAT_BIG * COAT_BIG / 2], rev;
    GLuint *at = &id[skin][kind][flash];
    uint16_t pal[16];
    int i, w;
    if (rev != pack_rev()) {
        glDeleteTextures(SKIN_N * SKIN_KINDS * 3, &id[0][0][0]);
        memset(id, 0, sizeof(id));
        rev = pack_rev();
    }
    if (*at) return *at;
    if (flash) skin_flash(flash, pal);
    if ((w = pack_coat_full(pack_worn(), coat_of(skin, kind), rgba)) == 0) {
        w = SKIN_W;
        skin_pixels(skin, px);
        if (!flash) skin_colours(skin, kind, pal);
        for (i = 0; i < SKIN_W * SKIN_H; i++) rgba[i] = px[i] ? skin_rgba(pal[px[i]]) : 0;
    } else for (i = 0; flash && i < w * w / 2; i++) {      /* a flash goes by how light a dot is */
        uint32_t q = rgba[i];
        if (q) rgba[i] = skin_rgba(pal[1 + ((q & 255) * 3 + (q >> 8 & 255) * 5 + (q >> 16 & 255)) / 9 * 14 / 255]);
    }
    glGenTextures(1, at);
    glBindTexture(GL_TEXTURE_2D, *at);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, w / 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    return *at;
}

/* called with the matrix on the creature and pictures off, and leaves them off */
static void skin_show(const SkinLook *l, const MobPose *pose, float light)
{
    static const float SH[6] = { 0.65f, 0.8f, 1.0f, 0.5f, 0.7f, 0.7f };   /* as box16's */
    int8_t pos[4][3];
    int16_t uv[4][2];
    float k;
    int i, f, v;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, skin_tex(l->skin, l->kind, l->flash));
    glBegin(GL_QUADS);
    for (i = 0; i < l->n; i++) for (f = 0; f < 6; f++) {
        if (!(l->p[i].faces >> f & 1)) continue;
        skin_face(&l->p[i], f, pos, uv);
        k = SH[f] * (l->p[i].b.pad == 3 ? 1.0f : light);     /* a glowing part at full light */
        if (l->p[i].wool) glColor3f(k * (l->dye & 31) / 31, k * (l->dye >> 5 & 31) / 31, k * (l->dye >> 10 & 31) / 31);
        else glColor3f(k, k, k);
        for (v = 0; v < 4; v++) {
            glTexCoord2f(uv[v][0] / (16.0f * SKIN_W), uv[v][1] / (16.0f * SKIN_H));
            if (pose && l->p[i].joint) {                      /* a head, an arm, a tail: turned */
                fx32 at[3];
                at[0] = pos[v][0] * 4096; at[1] = pos[v][1] * 4096; at[2] = pos[v][2] * 4096;
                skin_turned(l, l->p[i].joint, pose, at);
                glVertex3f(at[0] / 65536.0f, at[1] / 65536.0f, at[2] / 65536.0f);
            } else glVertex3f(pos[v][0] / 16.0f, pos[v][1] / 16.0f, pos[v][2] / 16.0f);
        }
    }
    glEnd();
    glDisable(GL_TEXTURE_2D);
}

static int skin_draw(const Mob *m, const MobPose *pose, float light)
{
    SkinLook l;
    if (!skin_look(m, &l)) return 0;
    skin_show(&l, pose, light);
    return 1;
}
