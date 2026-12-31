/* 1.9.7: a pack saved for the DSi, packs/<name>.vxp: the PC makes it with Save for DSi, the DSi reads it. One small
 * file, checked whole before any of it is used:
 *   0 "VXP1"   4 the CRC-32 of all from byte 8   8 the file's length   12 pictures   14 palettes   16 name   48 by whom
 *   80         the palettes, 16 RGB555 colours each
 *   then       the pictures: the hash of its name (blocks/stone), its palette, 1 if some dots are see-through (those have
 *              colour 0), and 16 x 16 dots, two to a byte, the first in the low half
 *   last       the menus' scene in this look: 256 colours, then STILL_W x (STILL_TOP + STILL_BOT) colour numbers
 *   1.9.8      if the pack paints any creature, "VXP2" in place of "VXP1", and after the scene each of them: the hash of its
 *              name (creatures/cow), its 16 colours, dark ones first, colour 0 the gap, and 64 x 32 dots, two to a byte
 * All numbers lowest byte first. Pictures share palettes, so they fit the DSi's palette memory.
 * SPDX-License-Identifier: MIT */
#include "pack.h"
#include "pano.h"
#include "ow_crc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VXP_HEAD 80
#define VXP_PAL  32
#define VXP_REC  136
#define VXP_STILL (512 + STILL_W * (STILL_TOP + STILL_BOT))
#define VXP_PICS 2048                                   /* more than any version will have */
#define VXP_PALS 384                                    /* the DSi has room for 512, and draws other things too */

static uint32_t g16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t g32(const uint8_t *p) { return g16(p) | g16(p + 2) << 16; }

static uint32_t hash_of(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
    return h;
}
static uint32_t name_hash(int pic) { char b[48]; return hash_of(pic_name(pic, b)); }

/* ---- reading, on the DSi and in the tests ---- */
void vxp_free(Vxp *v) { if (v) { free(v->d); free(v); } }

Vxp *vxp_open(const char *path, char err[PACK_ERR])
{
    FILE *f = fopen(path, "rb");
    Vxp *v = (Vxp *)calloc(1, sizeof(*v));
    uint8_t h[VXP_HEAD];
    uint32_t len, want, at;
    int i, k, coats = 0;
    snprintf(err, PACK_ERR, "It can't be read");
    if (!f || !v) goto bad;
    if (fread(h, 1, VXP_HEAD, f) != VXP_HEAD || memcmp(h, "VXP", 3)) { snprintf(err, PACK_ERR, "It isn't a pack saved for the DSi"); goto bad; }
    if (h[3] != '1' && h[3] != '2') { snprintf(err, PACK_ERR, "It needs a newer version of the game"); goto bad; }
    len = g32(h + 8); v->n = (int)g16(h + 12); v->pals = (int)g16(h + 14);
    want = VXP_HEAD + (uint32_t)v->pals * VXP_PAL + (uint32_t)v->n * VXP_REC + VXP_STILL;
    if (h[3] == '2' && len > want) { coats = (int)((len - want) / VXP_COAT); if (coats > 1024) coats = 0; want += (uint32_t)coats * VXP_COAT; }
    snprintf(err, PACK_ERR, "It's damaged: save it again on the PC");
    if (len != want || !v->n || v->n > VXP_PICS || !v->pals || v->pals > VXP_PALS) goto bad;
    v->d = (uint8_t *)malloc(len);
    if (!v->d && save_low_memory) { save_low_memory(); v->d = (uint8_t *)malloc(len); }   /* the DSi's draw lists give theirs back */
    if (!v->d) { snprintf(err, PACK_ERR, "There isn't enough memory"); goto bad; }
    memcpy(v->d, h, VXP_HEAD);
    for (at = VXP_HEAD; at < len; at += k)          /* in small pieces: one long read came back wrong from an emulated card */
        if ((k = (int)fread(v->d + at, 1, len - at < 256 ? len - at : 256, f)) <= 0) goto bad;
    if (fgetc(f) != EOF || ow_crc32(0, v->d + 8, len - 8) != g32(h + 4)) goto bad;
    v->pal = v->d + VXP_HEAD;
    v->rec = v->pal + v->pals * VXP_PAL;
    v->still_pal = v->rec + v->n * VXP_REC;
    v->still = v->still_pal + 512;
    v->skin = v->still_pal + VXP_STILL;
    for (i = 0; i < v->n; i++) if ((int)g16(v->rec + i * VXP_REC + 4) >= v->pals) goto bad;
    for (k = 0; k < PACK_NAME - 1; k++) {
        v->name[k] = h[16 + k] >= 32 && h[16 + k] < 127 ? (char)h[16 + k] : 0;
        v->by[k] = h[48 + k] >= 32 && h[48 + k] < 127 ? (char)h[48 + k] : 0;
    }
    for (i = 0; i < PIC_COUNT; i++) {
        uint32_t want_h = name_hash(i);
        const uint8_t *r = v->rec;
        for (k = 0; k < v->n && g32(r) != want_h; k++) r += VXP_REC;
        v->at[i] = (int16_t)(k < v->n ? k : -1);
    }
    for (i = 0; i < COATS; i++) {
        char b[48];
        uint32_t want_h = hash_of(coat_name(i, b));
        for (k = 0; k < coats && g32(v->skin + k * VXP_COAT) != want_h; k++) { }
        v->coat[i] = (int16_t)(k < coats ? k : -1);
    }
    fclose(f);
    err[0] = 0;
    return v;
bad:
    if (f) fclose(f);
    vxp_free(v);
    return NULL;
}

int vxp_pixels(const Vxp *v, int pic, uint16_t out[256])
{
    const uint8_t *r, *p;
    int i;
    if (!v || pic < 0 || pic >= PIC_COUNT || v->at[pic] < 0) return 0;
    r = v->rec + v->at[pic] * VXP_REC;
    p = v->pal + g16(r + 4) * VXP_PAL;
    for (i = 0; i < 256; i++) {
        int c = r[8 + i / 2] >> (i % 2 * 4) & 15;
        out[i] = !c && r[6] & 1 ? 0 : (uint16_t)(0x8000 | g16(p + c * 2));
    }
    return 1;
}

/* ---- saving, on the PC ---- */
#ifndef __NDS__
static void p16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void p32(uint8_t *p, uint32_t v) { p16(p, v); p16(p + 2, v >> 16); }

static int apart(uint16_t a, uint16_t b)
{
    int d = 0, k;
    for (k = 0; k < 15; k += 5) { int e = (a >> k & 31) - (b >> k & 31); d += e * e; }
    return d;
}

/* colours with how many dots have each; fewer: the pair whose joining changes the least becomes one */
typedef struct { uint16_t c[34]; uint16_t n[34]; int num; int holes; } Few;
static int few_join(Few *f, int most)                   /* gives how much it changed */
{
    int i, j, cost = 0;
    while (f->num > most) {
        int bi = 0, bj = 1, best = 1 << 30, a, b, k;
        uint16_t c = 0;
        for (i = 0; i < f->num; i++) for (j = i + 1; j < f->num; j++) {
            int d = apart(f->c[i], f->c[j]) * (f->n[i] < f->n[j] ? f->n[i] : f->n[j]);
            if (d < best) { best = d; bi = i; bj = j; }
        }
        a = f->n[bi]; b = f->n[bj];
        for (k = 0; k < 15; k += 5) c |= (uint16_t)((((f->c[bi] >> k & 31) * a + (f->c[bj] >> k & 31) * b + (a + b) / 2) / (a + b)) << k);
        f->c[bi] = c; f->n[bi] = (uint16_t)(a + b > 65535 ? 65535 : a + b);
        f->num--;
        f->c[bj] = f->c[f->num]; f->n[bj] = f->n[f->num];
        cost += best;
    }
    return cost;
}
/* b's colours into a, as many as fit in most; 0: they don't, and a is as it was */
static int few_add(Few *a, const Few *b, int most)
{
    Few t = *a;
    int i, k;
    for (i = 0; i < b->num; i++) {
        for (k = 0; k < t.num && t.c[k] != b->c[i]; k++) { }
        if (k == t.num) { if (t.num >= most) return 0; t.c[t.num] = b->c[i]; t.n[t.num++] = 0; }
        t.n[k] = (uint16_t)(t.n[k] + b->n[i] > 65535 ? 65535 : t.n[k] + b->n[i]);
    }
    t.holes |= b->holes;
    *a = t;
    return 1;
}
static int few_room(const Few *a, const Few *b) { return a->holes || b->holes ? 15 : 16; }

/* a picture's colours, at most 16 (15 with holes): a picture with hundreds is first rounded a little */
static void few_of(const uint16_t *px, int dots, int holes, Few *f)
{
    static uint16_t c[SKIN_W * SKIN_H], n[SKIN_W * SKIN_H];
    int i, k, num = 0;
    memset(f, 0, sizeof(*f));
    f->holes = holes;
    for (i = 0; i < dots; i++) {
        if (!(px[i] & 0x8000)) { f->holes = 1; continue; }
        for (k = 0; k < num && c[k] != (px[i] & 0x7FFF); k++) { }
        if (k == num) { c[num] = px[i] & 0x7FFF; n[num++] = 0; }
        n[k]++;
    }
    for (i = 0; i < num; i++) {                          /* the commonest first; each later one into the list, joining as it fills */
        for (k = i + 1; k < num; k++) if (n[k] > n[i]) { uint16_t t = c[i]; c[i] = c[k]; c[k] = t; t = n[i]; n[i] = n[k]; n[k] = t; }
        f->c[f->num] = c[i]; f->n[f->num++] = n[i];
        few_join(f, 32);
    }
    few_join(f, few_room(f, f));
}

/* about what a's colours lose drawn in b's; and the palette that would lose the least joined with number i */
static int32_t few_loss(const Few *a, const Few *b)
{
    int32_t sum = 0;
    int i, k;
    for (i = 0; i < a->num; i++) {
        int least = 1 << 30;
        for (k = 0; k < b->num; k++) { int d = apart(a->c[i], b->c[k]); if (d < least) least = d; }
        sum += least * a->n[i];
    }
    return sum;
}
static void near_pal(const Few *pal, int pals, int i, int *who, int32_t *loss)
{
    int j;
    *loss = 0x7FFFFFFF; *who = i ? 0 : 1;
    for (j = 0; j < pals; j++) {
        int32_t a, b;
        if (j == i) continue;
        a = few_loss(&pal[i], &pal[j]); b = few_loss(&pal[j], &pal[i]);
        if (b < a) a = b;
        if (a < *loss) { *loss = a; *who = j; }
    }
}

/* 1.9.8: a creature's picture as the file has it: at most 15 colours, dark ones first, spread over 1 to 15, since the DSi's flash
 * when one is hit colours by number */
static void put_coat(uint8_t *o, uint32_t hash, const uint16_t px[SKIN_W * SKIN_H])
{
    static uint8_t to[16];
    Few f;
    int i, j, k;
    few_of(px, SKIN_W * SKIN_H, 1, &f);
    p32(o, hash);
#define LIGHT_OF(c) (((c) & 31) * 3 + ((c) >> 5 & 31) * 5 + ((c) >> 10 & 31))
    for (i = 1; i < f.num; i++) for (j = i; j && LIGHT_OF(f.c[j]) < LIGHT_OF(f.c[j - 1]); j--) { uint16_t t = f.c[j]; f.c[j] = f.c[j - 1]; f.c[j - 1] = t; }
    for (i = 0; i < f.num; i++) { to[i] = (uint8_t)(f.num > 1 ? 1 + i * 14 / (f.num - 1) : 8); p16(o + 4 + to[i] * 2, f.c[i]); }
    for (i = 0; i < SKIN_W * SKIN_H; i++) {
        int c = 0, least = 1 << 30;
        if (px[i] & 0x8000) for (k = 0; k < f.num; k++) { int e = apart(f.c[k], px[i] & 0x7FFF); if (e < least) { least = e; c = to[k]; } }
        o[36 + i / 2] |= (uint8_t)(c << (i % 2 * 4));
    }
}

/* a creature goes into the file only if the pack paints it another way than the game */
static int saves_coat(int look, const Pack *p, int c, uint16_t out[SKIN_W * SKIN_H])
{
    static uint16_t game[SKIN_W * SKIN_H];
    look_coat(LOOK_MAIN, NULL, c, game);
    return look_coat(look, p, c, out) && memcmp(out, game, sizeof(game));
}

/* own, pal: PIC_COUNT of each; tex: the block pictures for the scene */
static int save_with(Few *own, Few *pal, uint16_t (*tex)[256], const char *path, const char *name, const char *by, int look, const Pack *p, char err[PACK_ERR])
{
    static uint16_t still_pal[256];
    static int16_t in[PIC_COUNT];                        /* each picture's palette */
    static int by_i[PIC_COUNT];
    static int32_t loss[PIC_COUNT];
    static uint16_t skin[SKIN_W * SKIN_H];
    int coats = 0;
    uint16_t px[256];
    uint32_t len;
    uint8_t *d, *o;
    FILE *f;
    int i, j, k, pals = 0, ok;
    char tmp[600];
    for (i = 0; i < PIC_COUNT; i++) {                    /* each into the palette that needs the fewest more colours */
        int best = -1, most = 99;
        look_pixels(look, p, i, px);
        few_of(px, 256, 0, &own[i]);
        for (j = 0; j < pals; j++) {
            Few t = pal[j];
            if (!few_add(&t, &own[i], few_room(&t, &own[i])) || t.num - pal[j].num >= most) continue;
            if (t.num > few_room(&t, &t)) continue;
            most = t.num - pal[j].num; best = j;
        }
        if (best < 0) { best = pals++; memset(&pal[best], 0, sizeof(pal[best])); }
        few_add(&pal[best], &own[i], few_room(&pal[best], &own[i]));
        in[i] = (int16_t)best;
    }
    for (i = 0; i < pals; i++) near_pal(pal, pals, i, &by_i[i], &loss[i]);
    while (pals > VXP_PALS) {                            /* too many: the two that lose the least together share one */
        int bi = 0, bj, last = pals - 1;
        for (i = 1; i < pals; i++) if (loss[i] < loss[bi]) bi = i;
        bj = by_i[bi];
        if (bj < bi) { int t = bi; bi = bj; bj = t; }
        few_add(&pal[bi], &pal[bj], 32);
        few_join(&pal[bi], few_room(&pal[bi], &pal[bi]));
        pal[bj] = pal[last];
        for (i = 0; i < PIC_COUNT; i++) { if (in[i] == bj) in[i] = (int16_t)bi; if (in[i] == last) in[i] = (int16_t)bj; }
        pals--;
        for (i = 0; i < pals; i++) {
            if (i == bj) { by_i[i] = by_i[last]; loss[i] = loss[last]; }
            if (by_i[i] == last && i != bj && bj != last) by_i[i] = bj;
            else if (by_i[i] == bi || by_i[i] == bj || i == bi || i == bj) near_pal(pal, pals, i, &by_i[i], &loss[i]);
        }
    }
    for (i = 0; i < COATS; i++) coats += saves_coat(look, p, i, skin);
    len = VXP_HEAD + (uint32_t)pals * VXP_PAL + PIC_COUNT * VXP_REC + VXP_STILL + (uint32_t)coats * VXP_COAT;
    snprintf(err, PACK_ERR, "There isn't enough memory");
    if (!(d = (uint8_t *)calloc(1, len))) return 0;
    memcpy(d, coats ? "VXP2" : "VXP1", 4);
    p32(d + 8, len); p16(d + 12, PIC_COUNT); p16(d + 14, (uint32_t)pals);
    snprintf((char *)d + 16, PACK_NAME, "%s", name);
    snprintf((char *)d + 48, PACK_NAME, "%s", by);
    for (i = 0; i < pals; i++) for (k = 0; k < pal[i].num; k++) p16(d + VXP_HEAD + i * VXP_PAL + (k + pal[i].holes) * 2, pal[i].c[k]);
    o = d + VXP_HEAD + pals * VXP_PAL;
    for (i = 0; i < PIC_COUNT; i++, o += VXP_REC) {
        const Few *q = &pal[in[i]];
        look_pixels(look, p, i, px);
        p32(o, name_hash(i)); p16(o + 4, (uint32_t)in[i]);
        for (j = 0; j < 256; j++) {
            int c = 0, least = 1 << 30;
            if (!(px[j] & 0x8000)) o[6] = 1;
            else for (k = 0; k < q->num; k++) { int e = apart(q->c[k], px[j] & 0x7FFF); if (e < least) { least = e; c = k + q->holes; } }
            o[8 + j / 2] |= (uint8_t)(c << (j % 2 * 4));
        }
    }
    for (i = 0; i < T_COUNT; i++) {
        look_pixels(look, p, i, tex[i]);
        if (tex_tinted(i)) { const uint8_t *t = TEX_TINT_PLAINS[tex_tinted(i)]; tex_tint(tex[i], t[0], t[1], t[2]); }
    }
    if (!still_make((const uint16_t (*)[256])tex, o + 512, still_pal)) { free(d); return 0; }
    for (i = 0; i < 256; i++) p16(o + i * 2, still_pal[i]);
    for (i = 0, o += VXP_STILL; i < COATS; i++) if (saves_coat(look, p, i, skin)) {
        char b[48];
        put_coat(o, hash_of(coat_name(i, b)), skin);
        o += VXP_COAT;
    }
    p32(d + 4, ow_crc32(0, d + 8, len - 8));
    snprintf(err, PACK_ERR, "It couldn't be written. Is the disk full?");
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) { free(d); return 0; }
    f = fopen(tmp, "wb");                                /* whole or not at all */
    ok = f && fwrite(d, 1, len, f) == len;
    if (f && !ow_flush_close(f)) ok = 0;                 /* 1.9.8: on the card before it takes the old one's place */
    free(d);
    if (ok) { remove(path); ok = !rename(tmp, path); }
    if (!ok) { remove(tmp); return 0; }
    err[0] = 0;
    return 1;
}

int vxp_save(const char *path, const char *name, const char *by, int look, const Pack *p, char err[PACK_ERR])
{
    Few *own = (Few *)calloc(PIC_COUNT * 2, sizeof(*own));      /* from malloc: 340 KB that only this needs */
    uint16_t (*tex)[256] = (uint16_t (*)[256])calloc(T_COUNT, sizeof(*tex));
    int ok = 0;
    snprintf(err, PACK_ERR, "There isn't enough memory");
    if (own && tex) ok = save_with(own, own + PIC_COUNT, tex, path, name, by, look, p, err);
    free(own);
    free(tex);
    return ok;
}
#endif
