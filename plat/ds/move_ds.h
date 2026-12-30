/* 1.9.8: things that move, on the DSi (app/move.h): part of plat/ds/main.c. SPDX-License-Identifier: MIT */

/* ---- moving pictures: every step is made at the start, as colour numbers into the palette the still picture already
 * has (or 16-bit colours, for a picture of more than 16), so showing one is a copy of 128 or 512 bytes over the picture
 * where it lies. That happens in the blank before the 3D hardware starts on the next picture (line 214), and is left
 * for the next frame when there isn't time: a step late is never seen */
static uint8_t *flow_px[FLOW_KINDS];                /* steps one after another */
static int flow_bytes[FLOW_KINDS], flow_shown[FLOW_KINDS], flow_clear[FLOW_KINDS];   /* clear: colour 0 is see-through */

static const uint16_t *pic_px(int pic);
/* after each load of the pictures (1.9.7: another look): pal and in as pictures_setup shared them out */
static void flow_setup(const PackPal *pal, const int *in)
{
    static uint16_t still[256], px[256];
    int k, i, st, c;
    for (k = 0; k < FLOW_KINDS; k++) {
        const PackPal *p = in[FLOWS[k].tex] < 0 ? NULL : &pal[in[FLOWS[k].tex]];   /* NULL: in full colour */
        int clear = 0;
        free(flow_px[k]);
        flow_px[k] = NULL;
        memcpy(still, pic_px(FLOWS[k].tex), sizeof(still));     /* the same dots the palettes were shared out for */
        for (i = 0; i < 256; i++) if (!(still[i] & 0x8000)) { clear = 1; break; }
        if (!clear && FLOWS[k].tex == T_FIRE) continue;         /* no see-through colour for its edges: it stays still */
        flow_bytes[k] = p ? 128 : 512;
        flow_clear[k] = p && p->clear;
        flow_px[k] = (uint8_t *)malloc((size_t)(flow_bytes[k] * FLOWS[k].steps));
        if (!flow_px[k]) continue;                  /* no room: that picture stays still */
        for (st = 0; st < FLOWS[k].steps; st++) {
            uint8_t *o = flow_px[k] + st * flow_bytes[k];
            flow_pixels(k, st, still, px);
            if (!p) { memcpy(o, px, 512); continue; }
            memset(o, 0, 128);
            for (i = 0; i < 256; i++) {
                c = 0;
                if (px[i] & 0x8000) for (c = p->clear; c < 15 && p->c[c] != (px[i] & 0x7FFF); c++) { }
                o[i / 2] |= (uint8_t)(c << (i % 2 * 4));
            }
        }
        flow_shown[k] = -1;
    }
}

static void flow_show(const Scene *sc)              /* right after the wait for the screen */
{
    int k, open = 0;
    if (!sc->draw3d) return;
    for (k = 0; k < FLOW_KINDS; k++) {
        int st = flow_step(k, sc->ms);
        if (!flow_px[k] || st == flow_shown[k]) continue;
#ifdef SX_NDS_H                                     /* Studio-X's stand-in DSi has no picture memory to write to */
        (void)open;
        glBindTexture(GL_TEXTURE_2D, tex_id[FLOWS[k].tex]);
        glTexImage2D(GL_TEXTURE_2D, 0, flow_bytes[k] == 128 ? GL_RGB16 : GL_RGBA, TEXTURE_SIZE_16, TEXTURE_SIZE_16, 0,
                     TEXGEN_TEXCOORD | GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T
                     | (flow_clear[k] ? GL_TEXTURE_COLOR0_TRANSPARENT : 0), flow_px[k] + st * flow_bytes[k]);
#else
        {
            const uint32_t *from = (const uint32_t *)(flow_px[k] + st * flow_bytes[k]);
            volatile uint32_t *to = (volatile uint32_t *)glGetTexturePointer(tex_id[FLOWS[k].tex]);
            int i, line = *(volatile uint16_t *)0x04000006;    /* REG_VCOUNT */
            if (!to) continue;
            if (line < 192 || line > 208) break;
            if (!open) { vramSetBankA(VRAM_A_LCD); vramSetBankD(VRAM_D_LCD); open = 1; }
            for (i = 0; i < flow_bytes[k] / 4; i++) to[i] = from[i];
        }
#endif
        flow_shown[k] = st;
    }
    if (open) { vramSetBankA(VRAM_A_TEXTURE); vramSetBankD(VRAM_D_TEXTURE_SLOT3); }
}

/* ---- doors and lids on their way */
static void draw_moving(const Scene *sc, int *budget)
{
    static MoveQuad q[MOVE_QUADS];
    int n, i, k, last = -1;
    if (*budget <= 8 || !(n = move_quads(sc, &view, *budget - 6, q))) return;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(1) | POLY_FOG);
    glPushMatrix();
    for (i = 0; i < n; i++) {
        int c = shade[q[i].face][QUAD_LIGHT(q[i].light, sky_dim)] & 31;
        if (q[i].tex != last) { last = q[i].tex; glBindTexture(GL_TEXTURE_2D, tex_of(last)); }
        glBegin(GL_QUADS);
        c = c * q[i].dim / 16;
        GFX_COLOR = RGB15(c, c, c);
        for (k = 0; k < 4; k++) {
            glTexCoord2t16(q[i].uv[k][0] << 4, q[i].uv[k][1] << 4);
            glVertex3v16(q[i].q[k][0] / 4, q[i].q[k][1] / 4, q[i].q[k][2] / 4);   /* 1 block = 1024 */
        }
    }
    glPopMatrix(1);
    *budget -= n;
}

/* a held bow's pictures (Scene.pull 1..4), each made the first time it's held so: 128 bytes */
static int bow_ids[BOW_PULLS + 1];
static void bow_forget(void) { memset(bow_ids, 0, sizeof(bow_ids)); }   /* 1.9.7: the pictures were loaded anew */
static int bow_id(int pull)
{
    int *id = bow_ids;
    if (!id[pull]) {
        static uint16_t still[256], px[256];
        int t = 0;
        pack_icon(I_BOW, still);
        bow_pixels(still, pull - 1, px);
        if (glGenTextures(1, &t)) {
            glBindTexture(GL_TEXTURE_2D, t);
            if (tex_upload(TEXTURE_SIZE_16, TEXTURE_SIZE_16, TEXGEN_TEXCOORD, px)) id[pull] = t;
        }
    }
    return id[pull] ? id[pull] : icon_id[I_BOW - I_STICK];
}
