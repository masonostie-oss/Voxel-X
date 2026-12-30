/* 1.9.8: a painted creature on Windows (core/skin.c). Included by main.c. SPDX-License-Identifier: MIT */
#include "../../core/skin.h"

/* a picture for each skin and kind of it, and the two flashes, made the first time one is seen */
static GLuint skin_tex(int skin, int kind, int flash)
{
    static GLuint id[SKIN_N][SKIN_KINDS + 2];
    static uint8_t px[SKIN_W * SKIN_H], rgba[SKIN_W * SKIN_H * 4];
    int at = flash ? SKIN_KINDS - 1 + flash : kind, i;
    uint16_t pal[16];
    if (id[skin][at]) return id[skin][at];
    skin_pixels(skin, px);
    if (flash) skin_flash(flash, pal);
    else skin_colours(skin, kind, pal);
    for (i = 0; i < SKIN_W * SKIN_H; i++) {
        uint16_t c = pal[px[i]];
        rgba[i * 4] = (uint8_t)((c & 31) * 255 / 31);
        rgba[i * 4 + 1] = (uint8_t)((c >> 5 & 31) * 255 / 31);
        rgba[i * 4 + 2] = (uint8_t)((c >> 10 & 31) * 255 / 31);
        rgba[i * 4 + 3] = px[i] ? 255 : 0;
    }
    glGenTextures(1, &id[skin][at]);
    glBindTexture(GL_TEXTURE_2D, id[skin][at]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SKIN_W, SKIN_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    return id[skin][at];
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
