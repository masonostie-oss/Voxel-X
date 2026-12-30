/* The DSi's picture behind the menus, made on a PC and kept in the repo, so the DSi shows it at once.
 *   make title-pic          makes plat/ds/title_pic.h and title_retro.h (Retro's) again: after a change to the place (app/pano.h), the terrain, the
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
#include "../plat/ds/title_retro.h"

#define PIC_BYTES (STILL_W * (STILL_TOP + STILL_BOT))

/* the scene in one look: made, then compared with the kept one or written. 0 is fine */
static int scene(int look, const char *file, const char *name, const uint32_t *kept, const uint16_t *kept_pal, int check)
{
    static uint16_t tex[T_COUNT][256], pal[256];
    static uint8_t pic[PIC_BYTES];
    int i;
    FILE *f;
    for (i = 0; i < T_COUNT; i++) {
        look_pixels(look, NULL, i, tex[i]);
        if (tex_tinted(i)) {                            /* the menus' own copy: a deeper green, calmer behind the buttons */
            const uint8_t *k = TEX_TINT_PLAINS[tex_tinted(i)];
            tex_tint(tex[i], k[0], k[1], k[2]);
        }
    }
    if (!still_make((const uint16_t (*)[256])tex, pic, pal)) { printf("title picture: not enough memory\n"); return 1; }
    if (check) {
        for (i = 0; i < PIC_BYTES && pic[i] == (uint8_t)(kept[i >> 2] >> (i & 3) * 8); i++) ;
        if (i < PIC_BYTES || memcmp(pal, kept_pal, sizeof(pal))) {
            printf("%s is not what the game draws now: run make title-pic, look at the DSi's menu, commit it\n", file);
            return 1;
        }
        return 0;
    }
    if (!(f = fopen(file, "wb"))) { printf("can't write %s\n", file); return 1; }
    fprintf(f, "/* Made by tools/title_pic.c (make title-pic). Don't edit. The menus' scene: %d x %d for the top screen, then\n"
               " * %d x %d for the bottom one, a colour number a pixel, four to a word, lowest first. SPDX-License-Identifier: MIT */\n",
            STILL_W, STILL_TOP, STILL_W, STILL_BOT);
    fprintf(f, "static const uint16_t %s_PAL[256] = {", name);
    for (i = 0; i < 256; i++) fprintf(f, "%s0x%04X,", i % 16 ? "" : "\n", pal[i]);
    fprintf(f, "\n};\nstatic const uint32_t %s_PIC[%d] = {", name, PIC_BYTES / 4);
    for (i = 0; i < PIC_BYTES; i += 4)
        fprintf(f, "%s0x%08X,", i % 48 ? "" : "\n", (unsigned)(pic[i] | pic[i + 1] << 8 | pic[i + 2] << 16 | (uint32_t)pic[i + 3] << 24));
    fprintf(f, "\n};\n");
    return fclose(f) != 0;
}

int main(int argc, char **argv)
{
    int check = argc > 1 && !strcmp(argv[1], "check"), bad;
    bad = scene(LOOK_MAIN, "plat/ds/title_pic.h", "TITLE", TITLE_PIC, TITLE_PAL, check);
    bad |= scene(LOOK_RETRO, "plat/ds/title_retro.h", "RETRO", RETRO_PIC, RETRO_PAL, check);   /* 1.9.7 */
    if (check && !bad) printf("title pictures ok\n");
    return bad;
}
