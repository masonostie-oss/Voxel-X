/* The DSi's picture behind the menus, made on a PC and kept in the repo, so the DSi shows it at once.
 *   make title-pic          makes plat/ds/title_pic.h and files/retro.vxs (Retro's) again: after a change to the place (app/pano.h), the terrain, the
 *                           light, the sky or a texture in it
 *   build/title_pic check   is the kept one still what the game's own code draws? (part of make test)
 * app/still_pic.c does the drawing.
 * SPDX-License-Identifier: MIT */
#include "../app/app.h"
#include "../app/pano.h"
#include "../app/pack.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../plat/ds/title_pic.h"

#define PIC_BYTES (STILL_W * (STILL_TOP + STILL_BOT))

/* 1.9.7: Retro's scene is no part of the DSi's program but a file inside the .nds (Makefile.ds, plat/ds/files), read when
 * Retro is picked: "VXS1", the CRC-32 of the rest, 256 colours, then the dots */
#define RETRO_FILE "plat/ds/files/retro.vxs"
#define VXS_BYTES (8 + 512 + PIC_BYTES)

/* the scene in one look: 0 is fine */
static int scene(int look, uint8_t *pic, uint16_t *pal)
{
    static uint16_t tex[T_COUNT][256];
    int i;
    for (i = 0; i < T_COUNT; i++) {
        look_pixels(look, NULL, i, tex[i]);
        if (tex_tinted(i)) {                            /* the menus' own copy: a deeper green, calmer behind the buttons */
            const uint8_t *k = TEX_TINT_PLAINS[tex_tinted(i)];
            tex_tint(tex[i], k[0], k[1], k[2]);
        }
    }
    if (still_make((const uint16_t (*)[256])tex, pic, pal)) return 0;
    printf("title picture: not enough memory\n");
    return 1;
}

static int stale(const char *file)
{
    printf("%s is not what the game draws now: run make title-pic, look at the DSi's menu, commit it\n", file);
    return 1;
}

int main(int argc, char **argv)
{
    static uint16_t pal[256];
    static uint8_t pic[PIC_BYTES], out[VXS_BYTES], old[VXS_BYTES + 1];
    int check = argc > 1 && !strcmp(argv[1], "check"), i;
    FILE *f;
    uint32_t crc;
    if (scene(LOOK_MAIN, pic, pal)) return 1;
    if (check) {
        for (i = 0; i < PIC_BYTES && pic[i] == (uint8_t)(TITLE_PIC[i >> 2] >> (i & 3) * 8); i++) ;
        if (i < PIC_BYTES || memcmp(pal, TITLE_PAL, sizeof(pal))) return stale("plat/ds/title_pic.h");
    } else {
        if (!(f = fopen("plat/ds/title_pic.h", "wb"))) { printf("can't write plat/ds/title_pic.h\n"); return 1; }
        fprintf(f, "/* Made by tools/title_pic.c (make title-pic). Don't edit. The menus' scene: %d x %d for the top screen, then\n"
                   " * %d x %d for the bottom one, a colour number a pixel, four to a word, lowest first. SPDX-License-Identifier: MIT */\n",
                STILL_W, STILL_TOP, STILL_W, STILL_BOT);
        fprintf(f, "static const uint16_t TITLE_PAL[256] = {");
        for (i = 0; i < 256; i++) fprintf(f, "%s0x%04X,", i % 16 ? "" : "\n", pal[i]);
        fprintf(f, "\n};\nstatic const uint32_t TITLE_PIC[%d] = {", PIC_BYTES / 4);
        for (i = 0; i < PIC_BYTES; i += 4)
            fprintf(f, "%s0x%08X,", i % 48 ? "" : "\n", (unsigned)(pic[i] | pic[i + 1] << 8 | pic[i + 2] << 16 | (uint32_t)pic[i + 3] << 24));
        fprintf(f, "\n};\n");
        if (fclose(f)) return 1;
    }
    if (scene(LOOK_RETRO, pic, pal)) return 1;
    memcpy(out, "VXS1", 4);
    for (i = 0; i < 256; i++) { out[8 + i * 2] = (uint8_t)pal[i]; out[9 + i * 2] = (uint8_t)(pal[i] >> 8); }
    memcpy(out + 520, pic, PIC_BYTES);
    crc = ow_crc32(0, out + 8, VXS_BYTES - 8);
    for (i = 0; i < 4; i++) out[4 + i] = (uint8_t)(crc >> i * 8);
    if (check) {
        size_t n = 0;
        if ((f = fopen(RETRO_FILE, "rb"))) { n = fread(old, 1, sizeof(old), f); fclose(f); }
        if (n != VXS_BYTES || memcmp(old, out, VXS_BYTES)) return stale(RETRO_FILE);
        printf("title pictures ok\n");
        return 0;
    }
    if (!(f = fopen(RETRO_FILE, "wb"))) { printf("can't write " RETRO_FILE "\n"); return 1; }
    i = fwrite(out, 1, VXS_BYTES, f) != VXS_BYTES;
    return fclose(f) || i;
}
