/* 1.9.7: texture packs from files (pack.h): a folder or a .zip of PNG pictures, and the starter pack.
 * One small reader of our own for the packing both formats share. Everything in a file is checked before it's used:
 * at most PACK_FILES files and PACK_BYTES unpacked, no picture past 128 x 128, no name that leaves the pack's folder.
 * The DSi never reads these (it has packs the PC made ready).
 * SPDX-License-Identifier: MIT */
#include "pack.h"
#ifndef __NDS__
#include "ow_crc.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0777)
#endif

#define PACK_FILES 2000
#define PACK_BYTES (64u << 20)            /* unpacked, in all */
#define PNG_BYTES  (1u << 20)             /* one picture's file */
#define PATH_MOST  512

/* ---------------------------------------------------------------- unpacking (RFC 1951) */
typedef struct { const uint8_t *in; size_t n, at; uint32_t bits; int nbits, bad; } Bits;
static uint32_t take(Bits *b, int n)
{
    uint32_t v;
    while (b->nbits < n) {
        if (b->at >= b->n) { b->bad = 1; return 0; }
        b->bits |= (uint32_t)b->in[b->at++] << b->nbits;
        b->nbits += 8;
    }
    v = b->bits & ((1u << n) - 1);
    b->bits >>= n; b->nbits -= n;
    return v;
}
typedef struct { uint16_t count[16], sym[288]; } Huff;
/* codes by length, shortest first; 0 if the lengths claim more codes than there are */
static int huff(Huff *h, const uint8_t *len, int n)
{
    uint16_t off[16];
    int i, left = 1;
    memset(h->count, 0, sizeof(h->count));
    for (i = 0; i < n; i++) h->count[len[i]]++;
    h->count[0] = 0;
    for (i = 1; i < 16; i++) { left = left * 2 - h->count[i]; if (left < 0) return 0; }
    off[1] = 0;
    for (i = 1; i < 15; i++) off[i + 1] = (uint16_t)(off[i] + h->count[i]);
    for (i = 0; i < n; i++) if (len[i]) h->sym[off[len[i]]++] = (uint16_t)i;
    return 1;
}
static int symbol(Bits *b, const Huff *h)
{
    int code = 0, first = 0, at = 0, l;
    for (l = 1; l < 16; l++) {
        code |= (int)take(b, 1);
        if (b->bad) return -1;
        if (code - first < h->count[l]) return h->sym[at + code - first];
        at += h->count[l]; first = (first + h->count[l]) << 1; code <<= 1;
    }
    b->bad = 1;
    return -1;
}

long inflate_to(const uint8_t *in, size_t n, uint8_t *out, size_t cap, size_t *used)
{
    static const uint16_t LB[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const uint8_t LX[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static const uint16_t DB[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073,
                                     4097, 6145, 8193, 12289, 16385, 24577 };
    static const uint8_t DX[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    static const uint8_t ORDER[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    Bits b;
    Huff hl, hd;
    uint8_t len[320];
    size_t o = 0;
    int last, i;
    memset(&b, 0, sizeof(b));
    b.in = in; b.n = n;
    do {
        int kind;
        last = (int)take(&b, 1);
        kind = (int)take(&b, 2);
        if (b.bad || kind == 3) return -1;
        if (kind == 0) {                                 /* kept as it is */
            size_t l;
            b.bits = 0; b.nbits = 0;
            if (b.n - b.at < 4) return -1;
            l = b.in[b.at] | (size_t)b.in[b.at + 1] << 8;
            if ((l ^ 0xFFFF) != (b.in[b.at + 2] | (size_t)b.in[b.at + 3] << 8)) return -1;
            b.at += 4;
            if (l > b.n - b.at || l > cap - o) return -1;
            if (l) memcpy(out + o, b.in + b.at, l);
            o += l; b.at += l;
            continue;
        }
        if (kind == 1) {
            for (i = 0; i < 288; i++) len[i] = (uint8_t)(i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
            huff(&hl, len, 288);
            for (i = 0; i < 30; i++) len[i] = 5;
            huff(&hd, len, 30);
        } else {
            int nl = (int)take(&b, 5) + 257, nd = (int)take(&b, 5) + 1, nc = (int)take(&b, 4) + 4;
            if (b.bad || nl > 286 || nd > 30) return -1;
            memset(len, 0, sizeof(len));
            for (i = 0; i < nc; i++) len[ORDER[i]] = (uint8_t)take(&b, 3);
            if (b.bad || !huff(&hl, len, 19)) return -1;
            memset(len, 0, sizeof(len));
            for (i = 0; i < nl + nd;) {
                int s = symbol(&b, &hl), r = 1, v = 0;
                if (s < 0) return -1;
                if (s < 16) v = s;
                else if (s == 16) { if (!i) return -1; v = len[i - 1]; r = 3 + (int)take(&b, 2); }
                else r = s == 17 ? 3 + (int)take(&b, 3) : 11 + (int)take(&b, 7);
                if (b.bad || i + r > nl + nd) return -1;
                while (r--) len[i++] = (uint8_t)v;
            }
            if (!len[256] || !huff(&hl, len, nl) || !huff(&hd, len + nl, nd)) return -1;
        }
        for (;;) {
            int s = symbol(&b, &hl), d;
            size_t l, back;
            if (s < 0) return -1;
            if (s == 256) break;
            if (s < 256) { if (o >= cap) return -1; out[o++] = (uint8_t)s; continue; }
            if ((s -= 257) >= 29) return -1;
            l = LB[s] + take(&b, LX[s]);
            if ((d = symbol(&b, &hd)) < 0 || d >= 30) return -1;
            back = DB[d] + take(&b, DX[d]);
            if (b.bad || back > o || l > cap - o) return -1;
            while (l--) { out[o] = out[o - back]; o++; }
        }
    } while (!last);
    if (used) *used = b.at - (size_t)(b.nbits / 8);
    return (long)o;
}

/* ---------------------------------------------------------------- PNG */
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t adler(const uint8_t *p, size_t n)
{
    uint32_t a = 1, b = 0;
    while (n--) { a = (a + *p++) % 65521; b = (b + a) % 65521; }
    return b << 16 | a;
}
static const uint8_t PNG_SIG[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };

/* one pass of rows (the whole picture, or one of an interlaced one's seven): undo the filters in place, then the dots
 * go to px at x0 + i * dx, y0 + j * dy. Gives the bytes it took, or 0 when a row's filter is unknown */
typedef struct { int size, depth, kind, chan; uint8_t pal[256][4]; int npal, key_on; uint16_t key[3]; } Png;
static size_t png_pass(const Png *g, uint8_t *d, uint32_t *px, int w, int h, int x0, int y0, int dx, int dy)
{
    int bpp = (g->chan * g->depth + 7) / 8, row = (w * g->chan * g->depth + 7) / 8, x, y, c;
    uint8_t *up = NULL;
    size_t at = 0;
    if (!w || !h) return 0;
    for (y = 0; y < h; y++) {
        int f = d[at++];
        uint8_t *r = d + at;
        if (f > 4) return (size_t)-1;
        for (x = 0; x < row; x++) {
            int a = x >= bpp ? r[x - bpp] : 0, b = up ? up[x] : 0, q = up && x >= bpp ? up[x - bpp] : 0;
            if (f == 1) r[x] = (uint8_t)(r[x] + a);
            else if (f == 2) r[x] = (uint8_t)(r[x] + b);
            else if (f == 3) r[x] = (uint8_t)(r[x] + (a + b) / 2);
            else if (f == 4) {
                int p = a + b - q, pa = abs(p - a), pb = abs(p - b), pc = abs(p - q);
                r[x] = (uint8_t)(r[x] + (pa <= pb && pa <= pc ? a : pb <= pc ? b : q));
            }
        }
        for (x = 0; x < w; x++) {
            uint16_t v[4] = { 0, 0, 0, 0 };
            uint8_t o[4];
            for (c = 0; c < g->chan; c++) {
                int i = x * g->chan + c;
                v[c] = g->depth == 16 ? (uint16_t)(r[i * 2] << 8 | r[i * 2 + 1]) : g->depth == 8 ? r[i]
                     : (uint16_t)(r[i * g->depth / 8] >> (8 - g->depth - i * g->depth % 8) & ((1 << g->depth) - 1));
            }
            if (g->kind == 3) {
                if (v[0] >= g->npal) return (size_t)-1;
                memcpy(o, g->pal[v[0]], 4);
            } else {
                int grey = g->chan < 3, clear = g->key_on && v[0] == g->key[0] && (grey || (v[1] == g->key[1] && v[2] == g->key[2]));
                uint8_t e[4] = { 0, 0, 0, 0 };
                for (c = 0; c < g->chan; c++) e[c] = (uint8_t)(g->depth == 16 ? v[c] >> 8 : g->depth == 8 ? v[c] : v[c] * 255 / ((1 << g->depth) - 1));
                o[0] = e[0]; o[1] = grey ? e[0] : e[1]; o[2] = grey ? e[0] : e[2];
                o[3] = clear ? 0 : g->chan == 2 ? e[1] : g->chan == 4 ? e[3] : 255;
            }
            px[(y0 + y * dy) * g->size + x0 + x * dx] = o[0] | (uint32_t)o[1] << 8 | (uint32_t)o[2] << 16 | (uint32_t)o[3] << 24;
        }
        up = r;
        at += (size_t)row;
    }
    return at;
}

static uint32_t *read_png(const uint8_t *in, size_t n, int *size, int coat, char err[PACK_ERR])
{
    static const uint8_t X0[7] = { 0, 4, 0, 2, 0, 1, 0 }, Y0[7] = { 0, 0, 4, 0, 2, 0, 1 }, SX[7] = { 8, 8, 4, 4, 2, 2, 1 }, SY[7] = { 8, 8, 8, 4, 4, 2, 2 };
    Png g;
    uint8_t *z = NULL, *raw = NULL;
    uint32_t *px = NULL, w = 0, h = 0;
    size_t at = 8, zn = 0, want = 0, used = 0;
    int seen = 0, ended = 0, lace = 0, i;
    memset(&g, 0, sizeof(g));
    if (n < 8 || memcmp(in, PNG_SIG, 8)) { snprintf(err, PACK_ERR, "isn't a PNG picture"); return NULL; }
    snprintf(err, PACK_ERR, "is damaged");
    if (!(z = (uint8_t *)malloc(n))) { snprintf(err, PACK_ERR, "doesn't fit in memory"); return NULL; }
    while (!ended) {
        uint32_t l;
        const uint8_t *d;
        if (n - at < 12) goto bad;
        l = be32(in + at);
        if (l > n - at - 12) goto bad;
        d = in + at + 8;
        if (be32(d + l) != ow_crc32(0, in + at + 4, l + 4)) goto bad;
        if (!seen && memcmp(in + at + 4, "IHDR", 4)) goto bad;
        if (!memcmp(in + at + 4, "IHDR", 4)) {
            if (seen || l != 13) goto bad;
            seen = 1;
            w = be32(d); h = be32(d + 4);
            g.depth = d[8]; g.kind = d[9]; lace = d[12];
            if (!w || !h || d[10] || d[11] || lace > 1) goto bad;
            if (coat && (w != h * 2 || w < SKIN_W || w > COAT_BIG || (w & (w - 1)))) {
                snprintf(err, PACK_ERR, "is %u by %u, use 64 by 32, 128 by 64 or 256 by 128", (unsigned)w, (unsigned)h); goto bad; }
            if (!coat && w != h) { snprintf(err, PACK_ERR, "is %u by %u, it has to be square", (unsigned)w, (unsigned)h); goto bad; }
            if (!coat && w > PACK_BIG) { snprintf(err, PACK_ERR, "is %u by %u, the most is %d by %d", (unsigned)w, (unsigned)h, PACK_BIG, PACK_BIG); goto bad; }
            if (w < 8 || (w & (w - 1))) { snprintf(err, PACK_ERR, "is %u by %u, use 8, 16, 32, 64 or 128", (unsigned)w, (unsigned)h); goto bad; }
            g.chan = g.kind == 0 || g.kind == 3 ? 1 : g.kind == 2 ? 3 : g.kind == 4 ? 2 : g.kind == 6 ? 4 : 0;
            if (!g.chan || !(g.depth == 8 || (g.depth == 16 && g.kind != 3) || ((g.depth == 1 || g.depth == 2 || g.depth == 4) && g.chan == 1))) goto bad;
            g.size = (int)w;
        } else if (!memcmp(in + at + 4, "PLTE", 4)) {
            if (l % 3 || l > 768 || g.npal) goto bad;
            for (i = 0; i < (int)l / 3; i++) { memcpy(g.pal[i], d + i * 3, 3); g.pal[i][3] = 255; }
            g.npal = (int)l / 3;
        } else if (!memcmp(in + at + 4, "tRNS", 4)) {
            if (g.kind == 3) { if (l > (uint32_t)g.npal) goto bad; for (i = 0; i < (int)l; i++) g.pal[i][3] = d[i]; }
            else if (g.kind == 0 || g.kind == 2) {
                if (l != (g.kind ? 6u : 2u)) goto bad;
                for (i = 0; i < (int)l / 2; i++) g.key[i] = (uint16_t)(d[i * 2] << 8 | d[i * 2 + 1]);
                g.key_on = 1;
            }
        } else if (!memcmp(in + at + 4, "IDAT", 4)) { memcpy(z + zn, d, l); zn += l; }   /* never more than the file */
        else if (!memcmp(in + at + 4, "IEND", 4)) ended = 1;
        else if (!(in[at + 4] & 0x20)) goto bad;         /* something this reader must know and doesn't */
        at += 12 + (size_t)l;
    }
    if (zn < 6 || (z[0] & 15) != 8 || (z[0] * 256 + z[1]) % 31 || (z[1] & 32) || (g.kind == 3 && !g.npal)) goto bad;
    for (i = 0; i < (lace ? 7 : 1); i++) {
        size_t pw = lace ? (w - X0[i] + SX[i] - 1) / SX[i] : w, ph = lace ? (h - Y0[i] + SY[i] - 1) / SY[i] : h;
        if (pw && ph) want += ph * (1 + (pw * (size_t)(g.chan * g.depth) + 7) / 8);
    }
    raw = (uint8_t *)malloc(want);
    px = (uint32_t *)calloc((size_t)w * h, 4);
    if (!raw || !px) { snprintf(err, PACK_ERR, "doesn't fit in memory"); goto bad; }
    if (inflate_to(z + 2, zn - 2, raw, want, &used) != (long)want || used + 6 > zn || be32(z + 2 + used) != adler(raw, want)) goto bad;
    for (i = 0, at = 0; i < (lace ? 7 : 1); i++) {
        size_t t = lace ? png_pass(&g, raw + at, px, (int)(w - X0[i] + SX[i] - 1) / SX[i], (int)(h - Y0[i] + SY[i] - 1) / SY[i], X0[i], Y0[i], SX[i], SY[i])
                        : png_pass(&g, raw, px, (int)w, (int)h, 0, 0, 1, 1);
        if (t == (size_t)-1) goto bad;
        at += t;
    }
    free(z); free(raw);
    err[0] = 0;
    *size = (int)w;
    return px;
bad:
    free(z); free(raw); free(px);
    return NULL;
}
uint32_t *png_read(const uint8_t *in, size_t n, int *size, char err[PACK_ERR]) { return read_png(in, n, size, 0, err); }
uint32_t *png_read_coat(const uint8_t *in, size_t n, int *size, char err[PACK_ERR]) { return read_png(in, n, size, 1, err); }

/* a picture as a PNG any drawing program opens: not packed smaller, since it is a kilobyte */
static uint8_t *chunk(uint8_t *o, const char *name, const uint8_t *d, uint32_t n)
{
    uint32_t c;
    o[0] = (uint8_t)(n >> 24); o[1] = (uint8_t)(n >> 16); o[2] = (uint8_t)(n >> 8); o[3] = (uint8_t)n;
    memcpy(o + 4, name, 4);
    if (n) memcpy(o + 8, d, n);
    c = ow_crc32(0, o + 4, n + 4);
    o += 8 + n;
    o[0] = (uint8_t)(c >> 24); o[1] = (uint8_t)(c >> 16); o[2] = (uint8_t)(c >> 8); o[3] = (uint8_t)c;
    return o + 4;
}
uint8_t *png_write(const uint32_t *px, int size, size_t *n) { return png_write_wide(px, size, size, n); }
uint8_t *png_write_wide(const uint32_t *px, int size, int high, size_t *n)
{
    size_t row = (size_t)size * 4 + 1, raw = row * (size_t)high, zn = 2 + raw + (raw / 65535 + 1) * 5 + 4, i, at, o = 0;
    uint8_t *f = (uint8_t *)malloc(8 + 25 + 12 + zn + 12), *z = (uint8_t *)malloc(zn), *r = (uint8_t *)malloc(raw), *e, h[13] = { 0 };
    uint32_t a;
    if (!f || !z || !r) { free(f); free(z); free(r); return NULL; }
    for (i = 0; i < raw; i++) r[i] = i % row ? (uint8_t)(px[i / row * (size_t)size + (i % row - 1) / 4] >> ((i % row - 1) % 4 * 8)) : 0;
    z[o++] = 0x78; z[o++] = 0x01;
    for (at = 0; at < raw; at += 65535) {
        size_t l = raw - at < 65535 ? raw - at : 65535;
        z[o++] = at + l == raw;
        z[o++] = (uint8_t)l; z[o++] = (uint8_t)(l >> 8); z[o++] = (uint8_t)~l; z[o++] = (uint8_t)(~l >> 8);
        memcpy(z + o, r + at, l);
        o += l;
    }
    a = adler(r, raw);
    z[o++] = (uint8_t)(a >> 24); z[o++] = (uint8_t)(a >> 16); z[o++] = (uint8_t)(a >> 8); z[o++] = (uint8_t)a;
    memcpy(f, PNG_SIG, 8);
    h[2] = (uint8_t)(size >> 8); h[3] = (uint8_t)size; h[6] = (uint8_t)(high >> 8); h[7] = (uint8_t)high; h[8] = 8; h[9] = 6;
    e = chunk(f + 8, "IHDR", h, 13);
    e = chunk(e, "IDAT", z, (uint32_t)o);
    e = chunk(e, "IEND", NULL, 0);
    *n = (size_t)(e - f);
    free(z); free(r);
    return f;
}

/* ---------------------------------------------------------------- a pack */
void pack_free(Pack *p)
{
    int i;
    if (!p) return;
    for (i = 0; i < PIC_COUNT; i++) free(p->pic[i].px);
    for (i = 0; i < COATS; i++) free(p->coat[i].px);
    free(p);
}

static uint8_t *read_all(const char *path, size_t most, size_t *n)
{
    FILE *f = fopen(path, "rb");
    uint8_t *b = NULL;
    long l;
    if (!f) return NULL;
    if (!fseek(f, 0, SEEK_END) && (l = ftell(f)) >= 0 && (size_t)l <= most && !fseek(f, 0, SEEK_SET) && (b = (uint8_t *)malloc((size_t)l + 1)) != NULL) {
        *n = fread(b, 1, (size_t)l, f);
        if (*n != (size_t)l) { free(b); b = NULL; } else b[l] = 0;
    }
    fclose(f);
    return b;
}

/* letters, digits and plain signs only, so a pack's name always shows */
static void clean(char *out, size_t n, const char *in, size_t l)
{
    size_t i, o = 0;
    while (l && *in == ' ') { in++; l--; }
    for (i = 0; i < l && o + 1 < n; i++) out[o++] = in[i] >= 32 && in[i] < 127 ? in[i] : '?';
    while (o && out[o - 1] == ' ') o--;
    out[o] = 0;
}
static void read_txt(Pack *p, const char *t, size_t n)
{
    size_t at = 0;
    if (n >= 3 && !memcmp(t, "\xEF\xBB\xBF", 3)) at = 3;   /* Notepad's mark */
    while (at < n) {
        size_t e = at;
        while (e < n && t[e] != '\n' && t[e] != '\r') e++;
        if (e - at > 5 && !memcmp(t + at, "name=", 5)) clean(p->name, sizeof(p->name), t + at + 5, e - at - 5);
        if (e - at > 3 && !memcmp(t + at, "by=", 3)) clean(p->by, sizeof(p->by), t + at + 3, e - at - 3);
        at = e + 1;
    }
}

/* pack_peek: only these pictures are opened */
static const int *peek;
static int peek_n;
static int skipped(Pack *p, const char *name)
{
    char base[48];
    size_t l = strlen(name);
    int pic, i;
    if (!peek || l < 5 || l - 4 >= sizeof(base)) return 0;
    memcpy(base, name, l - 4); base[l - 4] = 0;
    if (coat_find(base) >= 0) { p->n++; return 1; }      /* 1.9.8 */
    if ((pic = pic_find(base)) < 0) return 0;
    for (i = 0; i < peek_n; i++) if (peek[i] == pic) return 0;
    p->n++;
    return 1;
}

/* 1.9.8: pictures 1.9.7 had whose things are gone from the game. A pack may still hold them: they are passed over, and
 * not told as names the game doesn't know */
static int gone_name(const char *base)
{
    static const char *const GONE[] = { "wooden_axe", "stone_axe", "iron_axe", "golden_axe", "diamond_axe", "wooden_hoe", "stone_hoe", "iron_hoe", "golden_hoe",
        "diamond_hoe", "stone_pickaxe", "stone_shovel", "stone_sword", "golden_pickaxe", "golden_shovel", "golden_sword", "golden_helmet", "golden_chestplate",
        "golden_leggings", "golden_boots", "chain_helmet", "chain_chestplate", "chain_leggings", "chain_boots", "gunpowder" };
    size_t i;
    if (strncmp(base, "items/", 6)) return 0;
    for (i = 0; i < sizeof(GONE) / sizeof(GONE[0]); i++) if (!strcmp(base + 6, GONE[i])) return 1;
    return 0;
}

/* one file of a pack by its name inside it. 0: it's broken, and why is in err */
static int one_file(Pack *p, const char *name, const uint8_t *d, size_t n, char err[PACK_ERR])
{
    char base[48], why[PACK_ERR];
    size_t l = strlen(name);
    int pic, coat, size;
    uint32_t *px;
    PackPic *to;
    const char *f = strrchr(name, '/');
    f = f ? f + 1 : name;
    if (!strcmp(name, "pack.txt")) { read_txt(p, (const char *)d, n); return 1; }
    if (l < 5 || strcmp(name + l - 4, ".png") || f[0] == '.' || (strncmp(name, "blocks/", 7) && strncmp(name, "items/", 6) && strncmp(name, "sky/", 4) && strncmp(name, "creatures/", 10))) return 1;
    pic = coat = -1;
    if (l - 4 < sizeof(base)) { memcpy(base, name, l - 4); base[l - 4] = 0; pic = pic_find(base); coat = coat_find(base); }
    if (pic < 0 && coat < 0) {
        if (l - 4 < sizeof(base) && gone_name(base)) return 1;
        if (!p->odd++) clean(p->odd_name, sizeof(p->odd_name), f, strlen(f));
        return 1;
    }
    if (n > PNG_BYTES) { snprintf(err, PACK_ERR, "%.40s is too large a file", f); return 0; }
    if (!(px = coat < 0 ? png_read(d, n, &size, why) : png_read_coat(d, n, &size, why))) { snprintf(err, PACK_ERR, "%.40s %.54s", f, why); return 0; }
    to = coat < 0 ? &p->pic[pic] : &p->coat[coat];
    if (to->px) free(to->px); else p->n++;
    to->px = px;
    to->size = size;
    if (size > p->size) p->size = size;
    return 1;
}

static int is_folder(const char *path) { struct stat st; return !stat(path, &st) && S_ISDIR(st.st_mode); }

static int from_folder(Pack *p, const char *path, char err[PACK_ERR])
{
    static const char *const SUB[5] = { "", "blocks/", "items/", "sky/", "creatures/" };
    char full[PATH_MOST], name[PATH_MOST];
    size_t total = 0;
    int k, files = 0, fine;
    for (k = 0; k < 5; k++) {
        DIR *d;
        struct dirent *e;
        snprintf(full, sizeof(full), "%s/%s", path, SUB[k]);
        if (k) full[strlen(full) - 1] = 0;
        if (!(d = opendir(full))) continue;
        while ((e = readdir(d)) != NULL) {
            uint8_t *b;
            size_t n = 0, l = strlen(e->d_name);
            int png = l > 4 && !strcmp(e->d_name + l - 4, ".png");
            if (e->d_name[0] == '.' || (k ? !png : strcmp(e->d_name, "pack.txt"))) continue;
            if (++files > PACK_FILES) { snprintf(err, PACK_ERR, "It has more than %d files", PACK_FILES); closedir(d); return 0; }
            if (snprintf(full, sizeof(full), "%s/%s%s", path, SUB[k], e->d_name) >= (int)sizeof(full)
                || snprintf(name, sizeof(name), "%s%s", SUB[k], e->d_name) >= (int)sizeof(name)) continue;
            if (is_folder(full)) continue;
            if (skipped(p, name)) continue;
            b = read_all(full, PNG_BYTES, &n);
            if (!b) { snprintf(err, PACK_ERR, "%.40s can't be read, or is too large", e->d_name); closedir(d); return 0; }
            total += n;
            if (total > PACK_BYTES) { snprintf(err, PACK_ERR, "It's larger than 64 MB"); free(b); closedir(d); return 0; }
            fine = one_file(p, name, b, n, err);
            free(b);
            if (!fine) { closedir(d); return 0; }
        }
        closedir(d);
    }
    return 1;
}

static uint32_t le16(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return le16(p) | le16(p + 2) << 16; }

/* the .zip's own list of files, at its end. Every number in it is checked against the file's length first */
static int from_zip(Pack *p, const char *path, char err[PACK_ERR])
{
    size_t n = 0, end, at, i, root = 0;
    uint8_t *z = read_all(path, PACK_BYTES, &n), *out = NULL;
    uint32_t files, dir, total = 0, k;
    char in_dir[PATH_MOST];
    int pass, ok = 0, found = 0;
    if (!z) { snprintf(err, PACK_ERR, "It can't be read, or it's larger than 64 MB"); return 0; }
    snprintf(err, PACK_ERR, "The .zip is damaged");
    if (n < 22) goto done;
    for (end = n - 22; le32(z + end) != 0x06054B50; end--) if (!end || n - end > 65557) goto done;
    files = le16(z + end + 10); dir = le32(z + end + 16);
    if (le16(z + end + 4) || le16(z + end + 8) != files) goto done;
    if (files > PACK_FILES) { snprintf(err, PACK_ERR, "It has more than %d files", PACK_FILES); goto done; }
    if (dir > end) goto done;
    /* twice: first the sizes, the names, and where in it the pack is (a .zip often holds one folder with the pack in
     * it); then the files themselves */
    for (pass = 0; pass < 2; pass++) {
        for (k = 0, at = dir; k < files; k++) {
            char name[PATH_MOST];
            uint32_t how, crc, packed, size, off, nl;
            const uint8_t *d;
            if (end - at < 46 || le32(z + at) != 0x02014B50) goto done;
            how = le16(z + at + 10); crc = le32(z + at + 16); packed = le32(z + at + 20); size = le32(z + at + 24); off = le32(z + at + 42);
            nl = le16(z + at + 28);
            if (nl > end - at - 46 || nl >= sizeof(name)) goto done;
            memcpy(name, z + at + 46, nl);
            name[nl] = 0;
            for (i = 0; i < nl; i++) { if (name[i] == '\\') name[i] = '/'; if (!name[i]) goto done; }
            if (le16(z + at + 8) & 1) { snprintf(err, PACK_ERR, "The .zip has a password"); goto done; }
            if (46 + nl + le16(z + at + 30) + le16(z + at + 32) > end - at) goto done;
            at += 46 + nl + le16(z + at + 30) + le16(z + at + 32);
            if (name[0] == '/' || strchr(name, ':') || !strncmp(name, "../", 3) || strstr(name, "/../") || !strcmp(name, "..")
                || (nl >= 3 && !strcmp(name + nl - 3, "/.."))) { snprintf(err, PACK_ERR, "A name in it leads out of the pack"); goto done; }
            if (!pass) {
                static const char *const IN[5] = { "pack.txt", "blocks/", "items/", "sky/", "creatures/" };
                if (size > PACK_BYTES - total) { snprintf(err, PACK_ERR, "It unpacks to more than 64 MB"); goto done; }
                total += size;
                for (i = 0; i < 5; i++) {                /* the shallowest place that looks like a pack */
                    const char *s = strstr(name, IN[i]);
                    if (s && (s == name || s[-1] == '/') && (!found || (size_t)(s - name) < root)) { root = (size_t)(s - name); found = 1; memcpy(in_dir, name, root); }
                }
                continue;
            }
            if (nl < root || name[nl - 1] == '/') continue;
            {   /* only the pack's own folder: the same beginning as where the pack was found */
                const char *in = name + root;
                size_t l = strlen(in);
                if (memcmp(name, in_dir, root)) continue;
                if (strcmp(in, "pack.txt") && (l < 5 || strcmp(in + l - 4, ".png"))) continue;
                if (skipped(p, in)) continue;
                if (off > n - 30 || le32(z + off) != 0x04034B50) goto done;
                i = (size_t)off + 30 + le16(z + off + 26) + le16(z + off + 28);
                if (i > n || packed > n - i) goto done;
                d = z + i;
                if (size > PNG_BYTES) { snprintf(err, PACK_ERR, "%.60s is too large a file", in); goto done; }
                if (how == 8) {
                    if (!(out = (uint8_t *)malloc((size_t)size + 1))) goto done;
                    if (inflate_to(d, packed, out, size, NULL) != (long)size) { snprintf(err, PACK_ERR, "%.60s is damaged", in); goto done; }
                    d = out;
                } else if (how || packed != size) { snprintf(err, PACK_ERR, "Save the .zip the normal way (Deflate)"); goto done; }
                if (ow_crc32(0, d, size) != crc) { snprintf(err, PACK_ERR, "%.60s is damaged", in); goto done; }
                if (!one_file(p, in, d, size, err)) goto done;
                free(out); out = NULL;
            }
        }
        if (!found) break;
    }
    ok = 1;
done:
    free(out);
    free(z);
    return ok;
}

Pack *pack_open(const char *path, char err[PACK_ERR])
{
    Pack *p = (Pack *)calloc(1, sizeof(*p));
    const char *b = path, *s;
    size_t l;
    int folder = is_folder(path);
    err[0] = 0;
    if (!p) { snprintf(err, PACK_ERR, "There isn't enough memory"); return NULL; }
    for (s = path; *s; s++) if ((*s == '/' || *s == '\\') && s[1]) b = s + 1;
    l = strlen(b);
    if (!folder && l > 4 && b[l - 4] == '.') l -= 4;
    clean(p->name, sizeof(p->name), b, l);               /* its file's name, unless pack.txt has one */
    if (!(folder ? from_folder(p, path, err) : from_zip(p, path, err))) { pack_free(p); return NULL; }
    if (!p->n) {
        if (p->odd) snprintf(err, PACK_ERR, "No picture's name in it is one the game knows (%.40s)", p->odd_name);
        else snprintf(err, PACK_ERR, "There are no pictures in it (blocks, items, sky, creatures)");
        pack_free(p);
        return NULL;
    }
    err[0] = 0;
    return p;
}

Pack *pack_peek(const char *path, const int *want, int n, char err[PACK_ERR])
{
    Pack *p;
    peek = want; peek_n = n;
    p = pack_open(path, err);
    peek = NULL;
    return p;
}

/* ---------------------------------------------------------------- the starter pack */
static const char NOTE[] =
    "Your own look for Voxel X\r\n"
    "\r\n"
    "Every picture here is one the game shows. Draw over any of them in a drawing program, save it, then press Reload on\r\n"
    "the Texture packs page (Settings, Graphics). Delete the ones you don't change: the game uses its own for those.\r\n"
    "\r\n"
    "- pack.txt: the pack's name and yours.\r\n"
    "- Sizes: 8, 16, 32, 64 or 128 dots across, always square (creatures: see below). Every picture\r\n"
    "  can have its own size. The DSi shows 16.\r\n"
    "- A dot is there or it isn't. Half see-through ones count as there, and under half as not. Blocks you can't see\r\n"
    "  through in the game stay solid.\r\n"
    "- The game colours these by the land they're in, so draw them in light greys: grass_top, tall_grass, fern, oak_leaves,\r\n"
    "  long_grass and large_fern (top and bottom). grass_side keeps your own colours.\r\n"
    "- Made for you from another picture, so they aren't here: torches on walls, beds from each side (from bed_foot and\r\n"
    "  bed_head), repeaters facing other ways (from repeater_off_south and repeater_on_south), and joined Spark wire (from\r\n"
    "  spark_wire_off, the cross, and spark_wire_off_dot). You can still add any of them under its own name, such as\r\n"
    "  torch_wall_left.\r\n"
    "- creatures: each picture is a creature unfolded, every side of its head, body and legs laid flat. Paint over the\r\n"
    "  sides where they are. 64 by 32 dots, or 128 by 64, or 256 by 128; the DSi shows 64 by 32 in 15 colours. The\r\n"
    "  sheep's wool takes a dye's colour, so leave it light. Desert, snow and elder ones and the wolves' other coats are\r\n"
    "  coloured from the plain picture when you delete theirs. player is you, armor_ pictures are the armor on you.\r\n"
    "- To share it, zip the folder. A .zip works in the packs folder as it is.\r\n"
    "- Draw your own. Don't copy pictures from other people's packs or games.\r\n";

int pack_write(const char *dir, const char *name, int look, const Pack *p, char err[PACK_ERR])
{
    static const char *const SUB[4] = { "blocks", "items", "sky", "creatures" };
    char path[PATH_MOST], pn[48];
    FILE *f;
    int i, k, ok;
    snprintf(err, PACK_ERR, "The pack couldn't be written. Is the disk full?");
    if (MKDIR(dir)) return 0;
    for (i = 0; i < 4; i++) { snprintf(path, sizeof(path), "%s/%s", dir, SUB[i]); if (MKDIR(path)) return 0; }
    snprintf(path, sizeof(path), "%s/pack.txt", dir);
    if (!(f = fopen(path, "wb"))) return 0;
    fprintf(f, "name=%s\r\nby=You\r\nversion=1\r\n", name);
    ok = !ferror(f);
    if (fclose(f) || !ok) return 0;
    snprintf(path, sizeof(path), "%s/how to draw a pack.txt", dir);
    if (!(f = fopen(path, "wb"))) return 0;
    ok = fwrite(NOTE, 1, sizeof(NOTE) - 1, f) == sizeof(NOTE) - 1;
    if (fclose(f) || !ok) return 0;
    for (i = 0; i < PIC_COUNT; i++) {
        static uint32_t px[256];
        uint16_t small[64], s[256];
        const uint32_t *from = px;
        int size = 16;
        uint8_t *b;
        size_t n;
        if (pic_from(i) >= 0) continue;
        if (look == LOOK_PACK && p && p->pic[i].px) { from = p->pic[i].px; size = p->pic[i].size; }
        else if (look == LOOK_RETRO && retro_pic(i, small)) { size = 8; memcpy(s, small, sizeof(small)); }
        else look_pixels(look, p, i, s);
        for (k = 0; from == px && k < size * size; k++)
            px[k] = s[k] & 0x8000 ? 0xFF000000u | (uint32_t)((s[k] >> 10 & 31) * 255 / 31) << 16 | (uint32_t)((s[k] >> 5 & 31) * 255 / 31) << 8
                                    | (uint32_t)((s[k] & 31) * 255 / 31) : 0;
        if (!(b = png_write(from, size, &n))) return 0;
        snprintf(path, sizeof(path), "%s/%s.png", dir, pic_name(i, pn));
        f = fopen(path, "wb");
        ok = f && fwrite(b, 1, n, f) == n;
        if (f && fclose(f)) ok = 0;
        free(b);
        if (!ok) return 0;
    }
    for (i = 0; i < COATS; i++) {                        /* 1.9.8: the painted creatures */
        static uint32_t px[SKIN_W * SKIN_H];
        static uint16_t c[SKIN_W * SKIN_H];
        const uint32_t *from = px;
        int w = SKIN_W;
        uint8_t *b;
        size_t n;
        if (look == LOOK_PACK && p && p->coat[i].px) { from = p->coat[i].px; w = p->coat[i].size; }
        else look_coat(look, p, i, c);
        for (k = 0; from == px && k < SKIN_W * SKIN_H; k++)
            px[k] = c[k] & 0x8000 ? 0xFF000000u | (uint32_t)((c[k] >> 10 & 31) * 255 / 31) << 16 | (uint32_t)((c[k] >> 5 & 31) * 255 / 31) << 8
                                    | (uint32_t)((c[k] & 31) * 255 / 31) : 0;
        if (!(b = png_write_wide(from, w, w / 2, &n))) return 0;
        snprintf(path, sizeof(path), "%s/%s.png", dir, coat_name(i, pn));
        f = fopen(path, "wb");
        ok = f && fwrite(b, 1, n, f) == n;
        if (f && fclose(f)) ok = 0;
        free(b);
        if (!ok) return 0;
    }
    err[0] = 0;
    return 1;
}
#endif
