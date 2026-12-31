/* 1.9.7: texture packs: names, the frozen Classic, Retro's rules, the file reader, the starter pack.
 * SPDX-License-Identifier: MIT */
#include "../app/pack.h"
#include "ow_crc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failed;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, what); failed = 1; } } while (0)

static uint32_t rnd(void) { static uint32_t s = 0x19070u; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static const char *nm(int pic) { static char b[4][48]; static int k; k = (k + 1) & 3; return pic_name(pic, b[k]); }
static int run(const char *cmd) { return system(cmd); }

static uint8_t *load(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    uint8_t *b = (uint8_t *)malloc(1 << 20);
    if (!f || !b) { printf("FAIL no %s\n", path); exit(1); }
    *n = fread(b, 1, 1 << 20, f);
    fclose(f);
    return b;
}
static void store(const char *path, const void *d, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(d, 1, n, f) != n || fclose(f)) { printf("FAIL can't write %s\n", path); exit(1); }
}

/* ---- names ---- */
static void test_names(void)
{
    uint32_t sum = 0;
    int i, j;
    for (i = 0; i < PIC_COUNT; i++) {
        char b[48];
        const char *s;
        pic_name(i, b);
        s = strchr(b, '/');
        if (!s || !s[1]) { printf("FAIL picture %d has no file name: add it at the end of the list in app/pack.c\n", i); failed = 1; continue; }
        for (s++; *s; s++) CHECK((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_', b);
        j = pic_find(b);
        if (j != i) { printf("FAIL %s names pictures %d and %d\n", b, j, i); failed = 1; }
        if (classic_has(i)) sum = ow_crc32(sum, b, strlen(b) + 1);
    }
    CHECK(pic_find("blocks/stoen") < 0 && pic_find("stone") < 0 && pic_find("items/stone") < 0, "an unknown name isn't found");
    CHECK(sum == 0x956BD046u, "the names of 1.9.7's pictures never change (packs go by them)");   /* 1.9.8: without the 25 items that left */
    printf("  names: %d pictures, checksum %08X\n", PIC_COUNT, (unsigned)sum);
}

/* ---- Classic ---- */
static void test_classic(void)
{
    uint32_t sum = 0;
    int i;
    for (i = 0; i < PIC_COUNT; i++) {
        uint16_t px[256];
        if (!classic_has(i)) continue;
        look_pixels(LOOK_CLASSIC, NULL, i, px);
        sum = ow_crc32(sum, px, sizeof(px));
    }
    CHECK(sum == 0x17724AE2u, "Classic is 1.9's pictures, frozen");   /* 2.0: was C3B4DEA4; only its three chest pictures changed, for the smaller chest */
    printf("  Classic: checksum %08X\n", (unsigned)sum);
}

/* ---- the file reader ---- */
static uint32_t kinds_px(int x, int y)                  /* the picture tests/pack/kinds.zip holds, saved many ways */
{
    if (x < 3 && y < 3) return 0;
    return 0xFF000000u | (uint32_t)((x + y) / 8 * 85 % 256) << 16 | (uint32_t)(y / 4 * 85) << 8 | (uint32_t)(x / 4 * 85);
}
static void test_kinds(void)
{
    static const char *const RGB[8] = { "blocks/stone", "blocks/dirt", "blocks/sand", "blocks/gravel", "blocks/clay", "items/stick", "items/coal", "items/apple" };
    static const char *const GREY[5] = { "blocks/ice", "blocks/snow", "sky/sun", "sky/moon", "blocks/lava" };
    char err[PACK_ERR];
    Pack *p = pack_open("tests/pack/kinds.zip", err);
    int k, i;
    if (!p) { printf("FAIL kinds.zip: %s\n", err); failed = 1; return; }
    CHECK(!strcmp(p->name, "Every kind") && !strcmp(p->by, "The tests"), "pack.txt gives the name and who made it");
    CHECK(p->n == 13 && p->size == 16, "every picture in it was read");
    CHECK(p->odd == 1 && !strcmp(p->odd_name, "stoen.png"), "a name the game doesn't know is told");
    for (k = 0; k < 13; k++) {
        const char *name = k < 8 ? RGB[k] : GREY[k - 8];
        const PackPic *c = &p->pic[pic_find(name)];
        int bad = 0;
        for (i = 0; c->px && i < 256; i++) {
            uint32_t w = kinds_px(i & 15, i >> 4), g = (uint32_t)((i & 15) / 4 * 85), v = c->px[i];
            if (k >= 8) w = (k == 9 && !g ? 0 : k == 10 && !(w >> 24) ? 0 : 0xFF000000u) | g << 16 | g << 8 | g;
            if (k == 3) w |= 0xFF000000u;               /* saved without see-through dots: they come out black */
            bad += v >> 24 != w >> 24 || (v >> 24 && v != w);
        }
        if (!c->px || bad) { printf("FAIL %s reads wrong (%d dots)\n", name, bad); failed = 1; }
    }
    pack_free(p);
}

static void refused(const char *path, const char *say)
{
    char err[PACK_ERR];
    Pack *p = pack_open(path, err);
    if (p || strcmp(err, say)) { printf("FAIL %s: \"%s\", not \"%s\"\n", path, p ? "accepted" : err, say); failed = 1; }
    pack_free(p);
}
static void patch_crc(uint8_t *png) { uint32_t c = ow_crc32(0, png + 12, 17); png[29] = (uint8_t)(c >> 24); png[30] = (uint8_t)(c >> 16); png[31] = (uint8_t)(c >> 8); png[32] = (uint8_t)c; }

static void test_refused(void)
{
    static uint32_t px[16 * 16];
    char err[PACK_ERR];
    uint8_t *f, *z;
    size_t n, zn, i;
    Pack *p;
    CHECK(!run("rm -rf build/t_pack && mkdir -p build/t_pack/a/blocks build/t_pack/empty build/t_pack/odd/blocks"), "test folder");
    for (i = 0; i < 256; i++) px[i] = 0xFF2040FFu;
    f = png_write(px, 16, &n);
    store("build/t_pack/a/blocks/stone.png", f, n);
    p = pack_open("build/t_pack/a", err);
    CHECK(p && p->n == 1 && !strcmp(p->name, "a"), "a pack with a single picture works");
    if (p) {                                            /* and everything else comes from the main set */
        uint16_t a[256], b[256];
        int k, bad = 0;
        for (k = 1; k < PIC_COUNT; k++) { look_pixels(LOOK_PACK, p, k, a); look_pixels(LOOK_MAIN, NULL, k, b); bad += memcmp(a, b, sizeof(a)) != 0; }
        look_pixels(LOOK_PACK, p, T_STONE, a);
        CHECK(!bad && a[0] == (0x8000 | 4 << 10 | 8 << 5 | 31), "one picture changes one picture");
        pack_free(p);
    }
    f[19] = 20; patch_crc(f); store("build/t_pack/a/blocks/stone.png", f, n);
    refused("build/t_pack/a", "stone.png is 20 by 16, it has to be square");
    f[23] = 20; patch_crc(f); store("build/t_pack/a/blocks/stone.png", f, n);
    refused("build/t_pack/a", "stone.png is 20 by 20, use 8, 16, 32, 64 or 128");
    f[18] = f[22] = 1; f[19] = f[23] = 0; patch_crc(f); store("build/t_pack/a/blocks/stone.png", f, n);
    refused("build/t_pack/a", "stone.png is 256 by 256, the most is 128 by 128");
    store("build/t_pack/a/blocks/stone.png", "GIF89a, really", 14);
    refused("build/t_pack/a", "stone.png isn't a PNG picture");
    refused("build/t_pack/empty", "There are no pictures in it (blocks, items, sky, creatures)");
    store("build/t_pack/odd/blocks/stoen.png", "x", 1);
    refused("build/t_pack/odd", "No picture's name in it is one the game knows (stoen.png)");
    refused("build/t_pack/none.zip", "It can't be read, or it's larger than 64 MB");
    z = load("tests/pack/kinds.zip", &zn);
    store("build/t_pack/cut.zip", z, zn - 30);
    refused("build/t_pack/cut.zip", "The .zip is damaged");
    for (i = 0; i + 13 < zn; i++) if (!memcmp(z + i, "Kinds/blocks/", 13)) { memcpy(z + i, "../ds/blocks/", 13); }
    store("build/t_pack/out.zip", z, zn);
    refused("build/t_pack/out.zip", "A name in it leads out of the pack");
    free(z);
    z = load("tests/pack/kinds.zip", &zn);              /* a list that says one picture unpacks to 100 MB */
    for (i = 0; i + 46 < zn; i++) if (!memcmp(z + i, "PK\1\2", 4) && !memcmp(z + i + 46, "Kinds/items/", 12)) { z[i + 27] = 6; break; }
    store("build/t_pack/big.zip", z, zn);
    refused("build/t_pack/big.zip", "It unpacks to more than 64 MB");
    free(z);
    free(f);
}

/* 1,000 damaged files: each is refused, or still reads as whole pictures of an allowed size; never a crash */
static void test_damaged(void)
{
    uint8_t *z, *f, *t;
    size_t zn, n, i;
    static uint32_t px[32 * 32];
    char err[PACK_ERR];
    int k, ok = 0, png_ok = 0;
    z = load("tests/pack/kinds.zip", &zn);
    t = (uint8_t *)malloc(zn > 8192 ? zn : 8192);
    for (k = 0; k < 500; k++) {
        size_t m = zn;
        Pack *p;
        memcpy(t, z, zn);
        for (i = 0; i < 1 + rnd() % 4; i++) t[k % 3 == 0 ? zn - 1 - rnd() % (zn / 4) : rnd() % zn] = (uint8_t)rnd();
        if (k % 7 == 0) m = rnd() % zn;
        store("build/t_pack/hurt.zip", t, m);
        p = pack_open("build/t_pack/hurt.zip", err);
        CHECK(p || err[0], "a refused pack says why");
        ok += p != NULL;
        pack_free(p);
    }
    for (i = 0; i < 32 * 32; i++) px[i] = rnd() | 0xFF000000u;
    f = png_write(px, 32, &n);
    for (k = 0; k < 500; k++) {
        size_t m = n;
        int size = 0;
        uint32_t *q;
        memcpy(t, f, n);
        t[rnd() % n] ^= (uint8_t)(1 + rnd() % 255);
        if (k % 5 == 0) m = rnd() % n;
        if (k % 5 == 1) {                               /* past the outer checks, into the unpacking: a true CRC over bad data */
            uint32_t l = (uint32_t)t[33] << 24 | (uint32_t)t[34] << 16 | (uint32_t)t[35] << 8 | t[36], c;
            memcpy(t, f, n);
            t[41 + rnd() % 60] ^= (uint8_t)(1 + rnd() % 255);
            if (l < n - 45) { c = ow_crc32(0, t + 37, l + 4); for (i = 0; i < 4; i++) t[41 + l + i] = (uint8_t)(c >> (24 - 8 * i)); }
        }
        q = png_read(t, m, &size, err);
        CHECK(q ? size == 32 : err[0] != 0, "a refused PNG says why");
        png_ok += q && memcmp(q, px, sizeof(px));       /* (bits nobody reads may change: then it's the same picture) */
        free(q);
    }
    for (k = 0; k < 2000; k++) {                        /* and the unpacking alone, on noise */
        static uint8_t in[256], out[1024];
        for (i = 0; i < sizeof(in); i++) in[i] = (uint8_t)rnd();
        in[0] = (uint8_t)((in[0] & ~7u) | (k & 1 ? 3 : 5));
        CHECK(inflate_to(in, 1 + rnd() % 256, out, rnd() % 1024, NULL) <= 1024, "unpacking stays inside its buffer");
    }
    CHECK(!png_ok, "every damaged PNG is caught");
    printf("  damaged files: 500 .zip (%d harmless), 500 PNG, all caught\n", ok);
    free(z); free(f); free(t);
}

/* ---- Retro's own rules ---- */
static int solid(int pic) { uint16_t a[256]; int i; look_pixels(LOOK_MAIN, NULL, pic, a); for (i = 0; i < 256; i++) if (!(a[i] & 0x8000)) return 0; return 1; }
static void small4(const uint16_t px[64], int c[16][4])   /* 4 by 4: each the average of four dots, and how many are drawn */
{
    int i, k;
    memset(c, 0, 16 * sizeof(c[0]));
    for (i = 0; i < 64; i++) if (px[i] & 0x8000) {
        int *o = c[i / 16 * 4 + (i & 7) / 2];
        for (k = 0; k < 3; k++) o[k] += (px[i] >> (5 * k) & 31) * 255 / 31;
        o[3]++;
    }
    for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) if (c[i][3]) c[i][k] /= c[i][3];
}
static void test_retro(void)
{
    /* the few that may look alike from far off: they are alike */
    static const int16_t ALIKE[][2] = { { T_SHALE_TILES, T_CRACKED_SHALE_TILES } };
    static int all[PIC_COUNT][16][4];
    static uint8_t have[PIC_COUNT], face[T_COUNT];
    int i, j, k, m, most = 0, pairs = 0;
    for (i = 0; i < PIC_COUNT; i++) {
        uint16_t px[64], seen[64];
        int n = 0;
        if (!retro_pic(i, px)) { if (pic_from(i) < 0) { printf("FAIL Retro has no %s\n", nm(i)); failed = 1; } continue; }
        have[i] = 1;
        for (j = 0; j < 64; j++) {
            if (!(px[j] & 0x8000)) continue;
            for (k = 0; k < RETRO_COLOURS; k++) if ((px[j] & 0x7FFF) == ((RETRO_RGB[k][2] >> 3) << 10 | (RETRO_RGB[k][1] >> 3) << 5 | RETRO_RGB[k][0] >> 3)) break;
            CHECK(k < RETRO_COLOURS, "Retro stays in its palette");
            for (m = 0; m < n && seen[m] != px[j]; m++) {}
            if (m == n) seen[n++] = px[j];
        }
        if (n > 8) { printf("FAIL Retro's %s has %d colours\n", nm(i), n); failed = 1; }
        if (n > most) most = n;
        if (solid(i)) for (j = 0; j < 64; j++) if (!(px[j] & 0x8000)) { printf("FAIL Retro's %s has a hole\n", nm(i)); failed = 1; break; }
        small4(px, all[i]);
    }
    for (i = 1; i < B_COUNT; i++) if (BLOCKS[i].shape == SHAPE_CUBE && BLOCKS[i].opaque) { face[BLOCKS[i].tex[5]] = 1; face[BLOCKS[i].tex[4]] = 1; }
    for (i = 0; i < T_COUNT; i++) for (j = i + 1; j < T_COUNT; j++) {   /* the sides of whole blocks */
        int d = 0;
        if (!have[i] || !have[j] || !face[i] || !face[j]) continue;
        for (k = 0; k < 16; k++) for (m = 0; m < 3; m++) { int e = all[i][k][m] - all[j][k][m]; d += e * e; }
        if (d >= 48 * 10 * 10) continue;
        for (k = 0; k < (int)(sizeof(ALIKE) / sizeof(ALIKE[0])) && !(ALIKE[k][0] == i && ALIKE[k][1] == j); k++) {}
        if (k == (int)(sizeof(ALIKE) / sizeof(ALIKE[0]))) { printf("FAIL Retro's %s and %s look alike from far off (%d)\n", nm(i), nm(j), d / 48); failed = 1; }
        else pairs++;
    }
    printf("  Retro: at most %d colours a picture, %d pairs allowed to look alike\n", most, pairs);
}

/* 1.9.8: how far apart the solid blocks of the main look are, two by two: steps of 31 a dot and colour, on average. 2 is easy to
 * tell; the closer ones are a stone and its polish, clays and wools of one dye, earths with one body. None may come closer than
 * PAIR_LEAST, nor may there be more of them than PAIR_CLOSE: a new block has to look like itself */
#define PAIR_LEAST 90                     /* hundredths */
#define PAIR_CLOSE 79
static void test_pairs(void)
{
    static uint16_t px[T_COUNT][256];
    static uint8_t used[T_COUNT];
    int i, j, k, c, n = 0, close = 0, least = 99999;
    memset(used, 0, sizeof(used));
    for (i = 1; i < B_COUNT; i++) if (BLOCKS[i].solid && !BLOCKS[i].shape && !BLOCKS[i].liquid) used[BLOCKS[i].tex[0]] = 1;
    for (i = 0; i < T_COUNT; i++) if (used[i]) { look_pixels(LOOK_MAIN, NULL, i, px[i]); n++; }
    for (i = 0; i < T_COUNT; i++) for (j = i + 1; used[i] && j < T_COUNT; j++) if (used[j]) {
        int d = 0;
        for (k = 0; k < 256; k++) for (c = 0; c < 15; c += 5) d += abs((px[i][k] >> c & 31) - (px[j][k] >> c & 31));
        d = d * 100 / 768;
        if (d < least) least = d;
        if (d < 200) close++;
        if (d < PAIR_LEAST) { printf("FAIL %s and %s are %d.%02d steps apart\n", nm(i), nm(j), d / 100, d % 100); failed = 1; }
    }
    CHECK(close <= PAIR_CLOSE, "no more blocks that look alike than there were");
    printf("  %d solid blocks' pictures: the closest two %d.%02d steps apart, %d pairs under 2\n", n, least / 100, least % 100, close);
}

/* ---- the starter pack ---- */
static void test_starter(int look, const char *name)
{
    char err[PACK_ERR], dir[64];
    Pack *p;
    int i, bad = 0, left = 0;
    uint16_t a[256], b[256];
    snprintf(dir, sizeof(dir), "build/t_pack/%s", name);
    CHECK(pack_write(dir, name, look, NULL, err), err);
    CHECK(!pack_write(dir, name, look, NULL, err), "a pack is never written over another");
    p = pack_open(dir, err);
    if (!p) { printf("FAIL starter %s: %s\n", name, err); failed = 1; return; }
    for (i = 0; i < PIC_COUNT; i++) {
        left += pic_from(i) >= 0;
        look_pixels(look, NULL, i, a);
        look_pixels(LOOK_PACK, p, i, b);
        if (i > T_REPEATER && i < T_REPEATER + 8) continue;   /* turned ones: their stone's grain turns with them */
        if (memcmp(a, b, sizeof(a))) { if (!bad++) printf("  %s differs\n", nm(i)); }
    }
    CHECK(!bad, "a starter pack looks exactly like the look it was made from, turned and joined pictures too");
    for (i = 0; i < COATS; i++) {                        /* 1.9.8 */
        static uint16_t c[SKIN_W * SKIN_H], d[SKIN_W * SKIN_H];
        look_coat(look, NULL, i, c);
        CHECK(look_coat(LOOK_PACK, p, i, d) == 1 && !memcmp(c, d, sizeof(c)), "and so do its creatures");
    }
    CHECK(p->n == PIC_COUNT - left + COATS && !p->odd, "every other picture is in it");
    printf("  starter pack from %s: %d pictures, %d made from others\n", name, p->n, left);
    pack_free(p);
}

/* ---- a pack saved for the DSi: read back as it looks, at most 16 colours a picture, and any damage caught ---- */
static void test_vxp(void)
{
    static const char *const F = "build/t_pack/saved.vxp";
    char err[PACK_ERR];
    int look, i, j, k, same;
    long far_off;
    Vxp *v;
    for (look = LOOK_MAIN; look <= LOOK_RETRO; look++) {
        CHECK(vxp_save(F, "A pack", "Somebody", look, NULL, err), err);
        v = vxp_open(F, err);
        CHECK(v, err);
        if (!v) return;
        CHECK(!strcmp(v->name, "A pack") && !strcmp(v->by, "Somebody") && v->n == PIC_COUNT, "its names and every picture");
        for (i = same = 0, far_off = 0; i < PIC_COUNT; i++) {
            uint16_t a[256], b[256];
            int holes = 0;
            look_pixels(look, NULL, i, a);
            CHECK(vxp_pixels(v, i, b), "a picture by its name");
            for (j = 0; j < 256; j++) {
                holes += (a[j] ^ b[j]) >> 15;
                for (k = 0; k < 15; k += 5) { int e = (a[j] >> k & 31) - (b[j] >> k & 31); far_off += e * e; }
            }
            CHECK(!holes, "the same dots see-through");
            same += !memcmp(a, b, sizeof(a));
        }
        printf("  saved for the DSi, look %d: %d palettes, %d of %d pictures exactly the same, off by %ld in 1000 (of 31 squared) a colour\n",
               look, v->pals, same, PIC_COUNT, far_off * 1000 / (PIC_COUNT * 256 * 3));
        CHECK(far_off < PIC_COUNT * 256 * 3 / 2, "close to the look it was saved from");
        if (look == LOOK_RETRO) {
            pack_use_saved(v);
            for (i = 0; i < PIC_COUNT; i++) {
                uint16_t a[256], b[256];
                pack_pixels(i, a); vxp_pixels(v, i, b);
                if (memcmp(a, b, sizeof(a))) { printf("FAIL saved %s isn't what shows\n", nm(i)); failed = 1; }
            }
            pack_use_saved(NULL);
        }
        vxp_free(v);
    }
    {   /* a pack with hundreds of colours in every picture: rounded into the palettes there is room for */
        static Pack p;
        static uint16_t a[256], b[256];
        for (i = 0; i < PIC_COUNT; i++) {
            if (!(p.pic[i].px = (uint32_t *)malloc(256 * 4))) return;
            p.pic[i].size = 16;
            for (j = 0; j < 256; j++) p.pic[i].px[j] = 0xFF000000u | (uint32_t)((j & 15) * 8 + i % 7 * 18) | (uint32_t)((j >> 4) * 8 + i % 11 * 11) << 8 | (uint32_t)(i % 13 * 18 + (j * 7 & 15)) << 16;
        }
        CHECK(vxp_save(F, "Many", "", LOOK_PACK, &p, err), err);
        v = vxp_open(F, err);
        CHECK(v, err);
        for (i = 0, far_off = 0; v && i < PIC_COUNT; i++) {
            look_pixels(LOOK_PACK, &p, i, a); vxp_pixels(v, i, b);
            for (j = 0; j < 256; j++) for (k = 0; k < 15; k += 5) { int e = (a[j] >> k & 31) - (b[j] >> k & 31); far_off += e * e; }
        }
        if (v) printf("  saved for the DSi, many colours: %d palettes, off by %ld in 1000 a colour\n", v->pals, far_off * 1000 / (PIC_COUNT * 256 * 3));
        CHECK(far_off < PIC_COUNT * 256L * 3 * 9, "still close");
        vxp_free(v);
        for (i = 0; i < PIC_COUNT; i++) free(p.pic[i].px);
    }
    {   /* damage: one byte changed, or the end missing */
        FILE *f = fopen(F, "rb");
        static uint8_t d[500000];
        size_t n = fread(d, 1, sizeof(d), f);
        uint32_t r = 7;
        int caught = 0;
        fclose(f);
        for (i = 0; i < 200; i++) {
            size_t at, len = n;
            uint8_t was;
            r = r * 1103515245u + 12345u;
            at = i < 90 ? (size_t)i : (size_t)(r >> 4) % n; was = d[at];
            if (i % 10 == 9) len = at; else d[at] ^= (uint8_t)(1 + (r >> 20) % 255);
            f = fopen("build/t_pack/hurt.vxp", "wb"); fwrite(d, 1, len, f); fclose(f);
            d[at] = was;
            v = vxp_open("build/t_pack/hurt.vxp", err);
            caught += !v && err[0];
            vxp_free(v);
        }
        CHECK(caught == 200, "every damaged one is refused");
    }
}

/* ---- the DSi's picture memory, as plat/ds/main.c fills it: shared palettes, and what every look takes ---- */
static void test_dsi_room(void)
{
    static const char *const NAME[5] = { "Voxel X", "Classic", "Retro", "", "saved, many colours" };
    static PackPal pal[512];
    static int in[PIC_COUNT];
    char err[PACK_ERR];
    int look, i, j, k;
    Vxp *v = vxp_open("build/t_pack/saved.vxp", err);    /* test_vxp's last: as many palettes as a file can have */
    CHECK(v, err);
    pack_use_saved(v);
    for (look = LOOK_MAIN; look <= LOOK_SAVED; look++) {
        int pals = 0, big = 0, bytes;
        if (look == LOOK_PACK) continue;
        for (i = 0; i < PIC_COUNT; i++) {
            uint16_t px[256];
            look_pixels(look, NULL, i, px);
            in[i] = pal_join(pal, &pals, 448, px, 256);
            big += in[i] < 0;
        }
        for (i = 0; i < PIC_COUNT; i++) {                /* every colour is there, exactly */
            uint16_t px[256];
            const PackPal *p = &pal[in[i] < 0 ? 0 : in[i]];
            look_pixels(look, NULL, i, px);
            if (in[i] >= 0) for (j = 0; j < 256; j++) {
                if (!(px[j] & 0x8000)) { if (!p->clear) { printf("FAIL %s: no see-through colour\n", nm(i)); failed = 1; break; } continue; }
                for (k = p->clear; k < p->n && p->c[k] != (px[j] & 0x7FFF); k++) { }
                if (k == p->n) { printf("FAIL %s: a colour is missing\n", nm(i)); failed = 1; break; }
            }
        }
        bytes = big * 512 + (PIC_COUNT - big) * 128;
        printf("  on the DSi, %s: %d KB of pictures, %d palettes, %d in full colour\n", NAME[look], bytes / 1024, pals, big);
        CHECK(pals <= 448 && bytes <= 110 * 1024, "every look fits the DSi's picture memory");
    }
    pack_use_saved(NULL);
    vxp_free(v);
}

/* ---- the game itself never sees a pack: the same simulation with every look ---- */
static void test_same_sim(void)
{
    static World w;
    uint32_t first = 0, d;
    int k;
    world_init(&w, malloc(world_mem_size(6, 5000)), 6, 5000);
    for (k = LOOK_MAIN; k <= LOOK_RETRO; k++) {
        pack_use(k, NULL);
        d = sim_selftest(&w);
        if (!k) first = d;
        CHECK(d == first, "the simulation is the same with every look");
    }
    pack_use(LOOK_MAIN, NULL);
    printf("  same simulation with every look: %08X\n", (unsigned)first);
}

/* 1.9.8: a pack from 1.9.7 still works: pictures of things that are gone are passed over, and other odd names still told */
static void test_gone(void)
{
    char err[PACK_ERR];
    size_t n;
    uint8_t *d;
    Pack *p;
    CHECK(!run("rm -rf build/t_pack/old && mkdir -p build/t_pack/old/items build/t_pack/old/blocks"), "test folder");
    d = load("build/t_pack/Voxel X/blocks/stone.png", &n);
    store("build/t_pack/old/blocks/stone.png", d, n);
    store("build/t_pack/old/items/golden_pickaxe.png", d, n);
    store("build/t_pack/old/items/gunpowder.png", d, n);
    p = pack_open("build/t_pack/old", err);
    CHECK(p && p->n == 1 && !p->odd, "a picture of something gone is passed over");
    if (p) pack_free(p);
    store("build/t_pack/old/items/golden_pickax.png", d, n);
    p = pack_open("build/t_pack/old", err);
    CHECK(p && p->n == 1 && p->odd == 1, "and a slip in a name is still told");
    if (p) pack_free(p);
    free(d);
}

/* 1.9.8: creatures in a pack: every colouring has its file, a pack may paint just one, its other colours follow, other sizes are
 * read, wrong ones refused, and all of it comes through to the DSi's file */
static void test_coats(void)
{
    static uint32_t px[128 * 64], full[COAT_BIG * COAT_BIG / 2];
    static uint16_t a[SKIN_W * SKIN_H], b[SKIN_W * SKIN_H];
    static const char *const F = "build/t_pack/coats.vxp";
    char err[PACK_ERR], n1[48];
    uint8_t *f;
    size_t n;
    int i, k, all = 0, cow = coat_find("creatures/cow"), zom = coat_find("creatures/zombie"), desert = coat_find("creatures/zombie_desert"), bad = 0;
    Pack *p;
    Vxp *v;
    for (k = 0; k < SKIN_N; k++) for (i = 0; i < skin_kinds(k); i++) {
        if (i == 3 && (k == SKIN_ZOMBIE || k == SKIN_SKELETON)) continue;   /* only a Vampire is ever an Elder */
        CHECK(coat_of(k, i) >= 0, "every kind of every painted creature has a picture in a pack");
        all++;
    }
    for (i = 0; i < COATS; i++) CHECK(coat_find(coat_name(i, n1)) == i, "found by its name");
    CHECK(all == COATS && coat_find("creatures/cat") < 0 && coat_find("cow") < 0, "and there are no others");
    CHECK(!run("rm -rf build/t_pack/zoo && mkdir -p build/t_pack/zoo/creatures"), "test folder");
    for (i = 0; i < 128 * 64; i++) px[i] = i / 128 < 32 ? 0xFF000000u | (uint32_t)(i % 128) | 0x4000u : 0xFF80A0C0u;
    f = png_write_wide(px, 128, 64, &n);
    store("build/t_pack/zoo/creatures/zombie.png", f, n);
    p = pack_open("build/t_pack/zoo", err);
    CHECK(p && p->n == 1, "a pack with just a zombie works");
    if (!p) { printf("  %s\n", err); return; }
    CHECK(look_coat(LOOK_PACK, p, zom, a) == 1 && a[40 * SKIN_W / 2 - 1] & 0x8000 && a[SKIN_W * SKIN_H - 1] == (0x8000 | 16 << 10 | 20 << 5 | 24), "twice as fine, shrunk");
    CHECK(look_coat(LOOK_PACK, p, desert, b) == 1 && b[SKIN_W * SKIN_H - 1] == (0x8000 | 12 << 10 | 23 << 5 | 30), "the desert's one takes its colours from it");
    CHECK(pack_coat_full(p, zom, full) == 128 && full[128 * 64 - 1] == 0xFF80A0C0u && pack_coat_full(p, desert, full) == 128 && full[128 * 64 - 1] == 0xFF60B8F0u
          && !pack_coat_full(p, cow, full) && !pack_coat_full(NULL, zom, full), "the PC has it at its own size");
    CHECK(!look_coat(LOOK_PACK, p, cow, a) && !look_coat(LOOK_MAIN, NULL, cow, b) && !memcmp(a, b, sizeof(a)), "a creature it lacks is the game's");
    CHECK(vxp_save(F, "Zoo", "", LOOK_PACK, p, err), err);
    v = vxp_open(F, err);
    CHECK(v, err);
    if (v) {
        long off = 0;
        pack_use_saved(v);
        CHECK(!pack_coat(SKIN_COW, 0, b) && !memcmp(a, b, sizeof(a)), "saved: only what the pack paints");
        CHECK(pack_coat(SKIN_ZOMBIE, 2, b) == 1, "and what follows from it");
        for (i = 0; i < 3; i++) {
            look_coat(LOOK_PACK, p, zom + i, a); CHECK(pack_coat(SKIN_ZOMBIE, i, b) == 1, "each kind");
            for (k = 0; k < SKIN_W * SKIN_H; k++) { int e = (a[k] & 31) - (b[k] & 31); bad += (a[k] ^ b[k]) >> 15; off += e * e; }
        }
        CHECK(!bad && off < SKIN_W * SKIN_H * 3 * 2, "its dots close to the pack's");
        pack_use_saved(NULL);
        vxp_free(v);
    }
    pack_free(p);
    f[19] = 64; f[23] = 64; patch_crc(f); store("build/t_pack/zoo/creatures/zombie.png", f, n);
    refused("build/t_pack/zoo", "zombie.png is 64 by 64, use 64 by 32, 128 by 64 or 256 by 128");
    free(f);
    {   /* all of them, as the starter pack has them: nothing lost on the way to the DSi, and what it takes there */
        FILE *s;
        long size;
        p = pack_open("build/t_pack/Voxel X", err);
        CHECK(p && vxp_save(F, "All", "", LOOK_PACK, p, err), err);
        v = vxp_open(F, err);
        CHECK(v && v->coat[cow] < 0 && v->coat[COATS - 1] < 0, "creatures left as the game's take no room");
        vxp_free(v);
        for (i = 0; p && i < COATS; i++) for (k = 0; k < SKIN_W * SKIN_H; k++) p->coat[i].px[k] ^= 0x080808u;   /* every colour a step off */
        CHECK(p && vxp_save(F, "All", "", LOOK_PACK, p, err), err);
        v = vxp_open(F, err);
        CHECK(v, err);
        for (i = 0; v && i < COATS; i++) {
            uint8_t c[SKIN_W * SKIN_H];
            uint16_t pal[16];
            look_coat(LOOK_PACK, p, i, a);
            CHECK(vxp_coat(v, i, c, pal), "each creature is in the file");
            for (k = 0; k < SKIN_W * SKIN_H; k++) if (a[k] != (c[k] ? 0x8000 | pal[c[k]] : 0)) { bad++; break; }
        }
        CHECK(!bad, "every creature comes through exactly");
        vxp_free(v); pack_free(p);
        s = fopen(F, "rb"); CHECK(s, "the file"); fseek(s, 0, SEEK_END); size = ftell(s); fclose(s);
        printf("  creatures: %d pictures; saved for the DSi with all of them: %ld KB, %d KB of its picture memory\n", COATS, size / 1024, COATS);
    }
}

int main(void)
{
    registry_init();
    test_names();
    test_classic();
    test_retro();
    test_pairs();
    test_kinds();
    test_refused();
    test_damaged();
    test_starter(LOOK_MAIN, "Voxel X");
    test_gone();
    test_starter(LOOK_CLASSIC, "Classic");
    test_starter(LOOK_RETRO, "Retro");
    test_vxp();
    test_coats();
    test_dsi_room();
    test_same_sim();
    if (failed) return 1;
    printf("all pack tests passed\n");
    return 0;
}
