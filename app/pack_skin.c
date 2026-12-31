/* 1.9.8: the creatures' painted pictures in a pack: creatures/<name>.png. Each is laid out as core/skin.c lays it out (a
 * starter pack shows how), 64 x 32 dots, or 2 or 4 times that on the PC. A creature that comes in several colours has a
 * picture for each; one the pack leaves out is made from the plain one, coloured as the game colours its own. Part of the
 * looks (pack.h). SPDX-License-Identifier: MIT */
#include "pack.h"
#include <stdio.h>
#include <string.h>

static const struct { uint8_t skin, kind; const char *name; } COAT[COATS] = {
    { SKIN_COW, 0, "cow" }, { SKIN_PIG, 0, "pig" }, { SKIN_SHEEP, 0, "sheep" }, { SKIN_SHORN, 0, "sheep_shorn" }, { SKIN_CHICKEN, 0, "chicken" },
    { SKIN_STAG, 0, "mossback_stag" }, { SKIN_SQUID, 0, "squid" }, { SKIN_BAT, 0, "bat" }, { SKIN_FROST, 0, "frost_construct" },
    { SKIN_WOLF, 0, "wolf" }, { SKIN_WOLF, 1, "wolf_pale" }, { SKIN_WOLF, 2, "wolf_black" }, { SKIN_WOLF, 3, "wolf_brown" }, { SKIN_WOLF, 4, "wolf_sandy" },
    { SKIN_SITTING, 0, "wolf_sitting" }, { SKIN_SITTING, 1, "wolf_sitting_pale" }, { SKIN_SITTING, 2, "wolf_sitting_black" },
    { SKIN_SITTING, 3, "wolf_sitting_brown" }, { SKIN_SITTING, 4, "wolf_sitting_sandy" },
    { SKIN_ZOMBIE, 0, "zombie" }, { SKIN_ZOMBIE, 1, "zombie_desert" }, { SKIN_ZOMBIE, 2, "zombie_snow" },
    { SKIN_SKELETON, 0, "skeleton" }, { SKIN_SKELETON, 1, "skeleton_desert" }, { SKIN_SKELETON, 2, "skeleton_snow" },
    { SKIN_VAMPIRE, 0, "vampire" }, { SKIN_VAMPIRE, 1, "vampire_desert" }, { SKIN_VAMPIRE, 2, "vampire_snow" }, { SKIN_VAMPIRE, 3, "vampire_elder" },
    { SKIN_SPIDER, 0, "spider" }, { SKIN_SPIDER, 1, "spider_jungle" }, { SKIN_SLIME, 0, "slime" },
    { SKIN_GHOST, 0, "ghost" }, { SKIN_RAIDER, 0, "revenant_raider" }, { SKIN_YOU, 0, "player" },
    { SKIN_GEAR, 0, "armor_leather" }, { SKIN_GEAR, 1, "armor_wood" }, { SKIN_GEAR, 2, "armor_copper" }, { SKIN_GEAR, 3, "armor_iron" },
    { SKIN_GEAR, 4, "armor_tungsten" }, { SKIN_GEAR, 5, "armor_diamond" }, { SKIN_GEAR, 6, "armor_gold_crown" },
    { SKIN_GEAR, 7, "armor_copper_green_1" }, { SKIN_GEAR, 8, "armor_copper_green_2" }, { SKIN_GEAR, 9, "armor_copper_green_3" } };

const char *coat_name(int c, char buf[48])
{
    snprintf(buf, 48, "creatures/%s", c >= 0 && c < COATS ? COAT[c].name : "");
    return buf;
}
int coat_find(const char *name)
{
    int i;
    if (strncmp(name, "creatures/", 10)) return -1;
    for (i = 0; i < COATS; i++) if (!strcmp(COAT[i].name, name + 10)) return i;
    return -1;
}
int coat_of(int skin, int kind)
{
    int i;
    for (i = 0; i < COATS; i++) if (COAT[i].skin == skin && COAT[i].kind == kind) return i;
    return -1;
}

/* the plain one to colour it from, when the pack lacks it; -1: the game's own picture is used */
static int plain_of(int c, int add[3], int mul[3])
{
    return COAT[c].kind && skin_tint(COAT[c].skin, COAT[c].kind, add, mul) ? coat_of(COAT[c].skin, 0) : -1;
}
static int tinted(int v, int add, int mul, int most) { v = v * mul / 25 + add; return v < 0 ? 0 : v > most ? most : v; }

int look_coat(int look, const Pack *p, int c, uint16_t out[SKIN_W * SKIN_H])
{
    static uint8_t px[SKIN_W * SKIN_H];
    uint16_t pal[16];
    int i;
    if (c < 0 || c >= COATS) c = 0;
    if (look == LOOK_SAVED && vxp_coat(NULL, c, px, pal)) {
        for (i = 0; i < SKIN_W * SKIN_H; i++) out[i] = px[i] ? (uint16_t)(0x8000 | pal[px[i]]) : 0;
        return 1;
    }
    if (look == LOOK_PACK && p) {
        int add[3] = { 0, 0, 0 }, mul[3] = { 25, 25, 25 }, from = c, k, x, y, u, v;
        const PackPic *s;
        if (!p->coat[c].px) from = plain_of(c, add, mul);
        s = from >= 0 ? &p->coat[from] : NULL;
        if (s && s->px) {
            k = s->size / SKIN_W;
            for (y = 0; y < SKIN_H; y++) for (x = 0; x < SKIN_W; x++) {
                uint32_t sum[3] = { 0, 0, 0 }, n = 0;
                for (v = 0; v < k; v++) for (u = 0; u < k; u++) {
                    uint32_t q = s->px[(y * k + v) * s->size + x * k + u];
                    if (q >> 24 < 128) continue;
                    sum[0] += q & 255; sum[1] += q >> 8 & 255; sum[2] += q >> 16 & 255; n++;
                }
                out[y * SKIN_W + x] = 0;
                if (n * 2 < (uint32_t)(k * k)) continue;
                out[y * SKIN_W + x] = 0x8000;
                for (i = 0; i < 3; i++) out[y * SKIN_W + x] |= (uint16_t)(tinted((int)(sum[i] / n) >> 3, add[i], mul[i], 31) << (i * 5));
            }
            return 1;
        }
    }
    skin_pixels(COAT[c].skin, px);
    skin_colours(COAT[c].skin, COAT[c].kind, pal);
    for (i = 0; i < SKIN_W * SKIN_H; i++) out[i] = px[i] ? (uint16_t)(0x8000 | pal[px[i]]) : 0;
    return 0;
}

#ifndef __NDS__
int pack_coat_full(const Pack *p, int c, uint32_t *out)
{
    int add[3] = { 0, 0, 0 }, mul[3] = { 25, 25, 25 }, from = c, i, k;
    const PackPic *s;
    if (!p || c < 0 || c >= COATS) return 0;
    if (!p->coat[c].px) from = plain_of(c, add, mul);
    if (from < 0 || !(s = &p->coat[from])->px) return 0;
    for (i = 0; i < s->size * s->size / 2; i++) {
        uint32_t q = s->px[i], r = 0xFF000000u;
        if (q >> 24 < 128) { out[i] = 0; continue; }
        for (k = 0; k < 3; k++) r |= (uint32_t)tinted((int)(q >> (k * 8) & 255), add[k] * 8, mul[k], 255) << (k * 8);
        out[i] = r;
    }
    return s->size;
}
#endif
