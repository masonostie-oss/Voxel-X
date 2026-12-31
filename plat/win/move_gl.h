/* 1.9.8: things that move, on the PC (app/move.h): part of plat/win/main.c. SPDX-License-Identifier: MIT */

/* water, lava, fire and portals: their picture's next step, when it's due, at whatever size the look in use has it */
static void flow_show(const Scene *sc)
{
    static uint8_t *still[FLOW_KINDS], now[PACK_BIG * PACK_BIG * 4], mip[PACK_BIG * PACK_BIG];   /* mip: a quarter of it at most */
    static int size[FLOW_KINDS], shown[FLOW_KINDS];
    static uint32_t rev;
    static int made;
    int k, i, c;
    if (!made || rev != pics_rev) {                          /* 1.9.7: another texture pack */
        for (k = 0; k < FLOW_KINDS; k++) {
            int n;
            const uint8_t *px = pic_rgba(FLOWS[k].tex, &n);
            free(still[k]);
            size[k] = n;
            shown[k] = -1;
            still[k] = (uint8_t *)malloc((size_t)(n * n * 4));
            if (!still[k]) continue;
            memcpy(still[k], px, (size_t)(n * n * 4));
            if (IS_WATER_TEX(FLOWS[k].tex)) for (i = 0; i < n * n; i++) if (still[k][i * 4 + 3]) still[k][i * 4 + 3] = 170;
        }
        made = 1; rev = pics_rev;
    }
    for (k = 0; k < FLOW_KINDS; k++) {
        int st = flow_step(k, sc->ms), n = size[k], lv, s = n, x, y;
        const uint8_t *src = now;
        if (st == shown[k] || !still[k]) continue;
        shown[k] = st;
        for (i = 0; i < n * n; i++) {
            int from = flow_from(k, st, n, i % n, i / n);
            for (c = 0; c < 4; c++) now[i * 4 + c] = from < 0 ? 0 : still[k][from * 4 + c];
        }
        glBindTexture(GL_TEXTURE_2D, tex[FLOWS[k].tex]);
        for (lv = 1; tex_mip[FLOWS[k].tex] && s > 1; lv++) {   /* its smaller copies for far away, as when it was made */
            s /= 2;
            for (y = 0; y < s; y++) for (x = 0; x < s; x++) for (c = 0; c < 4; c++) {
                int w2 = s * 2, a = src[((2 * y) * w2 + 2 * x) * 4 + c] + src[((2 * y) * w2 + 2 * x + 1) * 4 + c]
                       + src[((2 * y + 1) * w2 + 2 * x) * 4 + c] + src[((2 * y + 1) * w2 + 2 * x + 1) * 4 + c];
                mip[(y * s + x) * 4 + c] = (uint8_t)((a + 2) / 4);
            }
            glTexImage2D(GL_TEXTURE_2D, lv, GL_RGBA, s, s, 0, GL_RGBA, GL_UNSIGNED_BYTE, mip);
            src = mip;
        }
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, n, n, 0, GL_RGBA, GL_UNSIGNED_BYTE, now);   /* the whole size last */
    }
}

/* doors and lids on their way */
static void draw_moving(const Scene *sc)
{
    static const float shade[6] = { 0.80f, 0.80f, 1.00f, 0.50f, 0.65f, 0.65f };   /* as compile's */
    static MoveQuad q[MOVE_QUADS];
    int n = move_quads(sc, NULL, MOVE_QUADS, q), i, k;
    for (i = 0; i < n; i++) {
        float l = lum(QUAD_LIGHT(q[i].light, sc->dark)) * shade[q[i].face] * q[i].dim / 16.0f;
        glBindTexture(GL_TEXTURE_2D, tex[q[i].tex]);
        glColor3f(l, l, l);
        glBegin(GL_QUADS);
        for (k = 0; k < 4; k++) {
            glTexCoord2f(q[i].uv[k][0] / 16.0f, q[i].uv[k][1] / 16.0f);
            glVertex3f(q[i].q[k][0] / 4096.0f, q[i].q[k][1] / 4096.0f, q[i].q[k][2] / 4096.0f);
        }
        glEnd();
    }
    glColor3f(1, 1, 1);
}

/* a held bow's pictures (Scene.pull 1..4) */
static GLuint bow_tex(int pull)
{
    static GLuint id[BOW_PULLS + 1];
    static uint32_t rev[BOW_PULLS + 1];
    if (!id[pull] || rev[pull] != pics_rev) {
        uint16_t still[256], px[256];
        uint8_t rgba[256 * 4];
        int i;
        pack_icon(I_BOW, still);
        bow_pixels(still, pull - 1, px);
        for (i = 0; i < 256; i++) {
            rgba[i * 4] = (uint8_t)((px[i] & 31) * 255 / 31);
            rgba[i * 4 + 1] = (uint8_t)(((px[i] >> 5) & 31) * 255 / 31);
            rgba[i * 4 + 2] = (uint8_t)(((px[i] >> 10) & 31) * 255 / 31);
            rgba[i * 4 + 3] = (uint8_t)((px[i] & 0x8000) ? 255 : 0);
        }
        if (!id[pull]) glGenTextures(1, &id[pull]);
        rev[pull] = pics_rev;
        glBindTexture(GL_TEXTURE_2D, id[pull]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
    return id[pull];
}
