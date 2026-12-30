/* The DSi's picture behind the menus, made on a PC and kept in the repo, so the DSi shows it at once.
 *   make title-pic          makes plat/ds/title_pic.h again: after a change to the place (app/pano.h), the terrain, the
 *                           light, the sky or a texture in it
 *   build/title_pic check   is the kept one still what the game's own code draws? (part of make test)
 * It draws the place ray by ray from a World the game's own terrain made. The World is read, never changed.
 * SPDX-License-Identifier: MIT */
#include "../app/app.h"
#include "../app/pano.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../plat/ds/title_pic.h"

#define PIC_BYTES (STILL_W * (STILL_TOP + STILL_BOT))
#define RADIUS 3                        /* columns each way: the picture looks corner to corner of this much ground */
#define CHUNKS 4500

#define FOCAL   150                     /* pixels to the picture plane: about 81 degrees across */
#define FOG_NEAR 56                     /* blocks ahead where the haze starts and where it hides everything */
#define FOG_FAR  104
#define DSCALE  64                      /* a ray's direction is in 1/64 pixels */

static struct {
    const World *w;
    const uint16_t (*tex)[256];
    uint16_t *px;                       /* STILL_W x (STILL_TOP + STILL_BOT) RGB555 */
    fx32 ex, ey, ez;
    int fx, fz, rx, rz;                 /* forward and right, 1/4096 */
    SkyLook sky;
    int at;                             /* pixels done */
} R;

static int mix(int a, int b, int f) { return a + (((b - a) * f) >> 8); }

static uint32_t rgb(int r, int g, int b) { return (uint32_t)r << 20 | (uint32_t)g << 10 | (uint32_t)b; }   /* 0..255 each */
#define RR(c) ((int)((c) >> 20))
#define GG(c) ((int)((c) >> 10 & 1023))
#define BB(c) ((int)((c) & 1023))

static uint32_t sky_px(const int d[3], int len)
{
    int up = d[1] * 4096 / len, i, c[3], f, w;
    f = up <= 0 ? 0 : up > 2600 ? 256 : up * 256 / 2600;
    f = 256 - (256 - f) * (256 - f) / 256;             /* most of the change low down, as the dome has it */
    w = d[0] * R.sky.glow_x > 0 ? d[0] * R.sky.glow_x / (len / 64 + 1) : 0;   /* 0..64 toward the glow */
    w = w * w / 64 * R.sky.glow_a / 64;                                /* 0..255 */
    w = w * (up < 0 ? 256 : up > 1000 ? 0 : 256 - up * 256 / 1000) / 256;
    for (i = 0; i < 3; i++) c[i] = mix(mix(R.sky.horizon[i], R.sky.zenith[i], f), R.sky.glow[i], w * 3 / 4);
    if (up > 180) {                                     /* the cloud layer, where the ray crosses it */
        fx32 rise = FXI(CLOUD_Y) - R.ey;
        int32_t k = rise / 64, x = R.ex + (int32_t)((int64_t)d[0] * k * 64 / d[1]), z = R.ez + (int32_t)((int64_t)d[2] * k * 64 / d[1]);
        if (cloud_at(x, z, PANO_TIME)) {
            int a = up > 700 ? 200 : (up - 180) * 200 / 520;
            for (i = 0; i < 3; i++) c[i] = mix(c[i], R.sky.cloud[i], a);
        }
    }
    return rgb(c[0], c[1], c[2]);
}

/* the block at a place the ray is walking through; *sec is the section it is in */
static bid_t at(int x, int y, int z, const Column **col)
{
    const Column *c = *col;
    const Section *s;
    if (y < W_Y0(R.w) || y >= W_Y1(R.w)) return B_AIR;
    if (!c || c->cx != (x >> 4) || c->cz != (z >> 4)) c = *col = world_column(R.w, x >> 4, z >> 4);
    if (!c) return B_AIR;
    if (!c->sec[y >> 4]) return B_AIR;             /* 1.2.1: sections are pointers (a window may leave some out) */
    s = &c->sec[y >> 4]->s;
    return s->nonair ? sec_get(s, CIDX(x & 15, y & 15, z & 15)) : B_AIR;
}

static int solid_at(int x, int y, int z)
{
    const Column *c = NULL;
    return (BLOCK_FL[at(x, y, z, &c)] & BFL_OPAQUE) != 0;
}

/* a face's soft corner shadow at (u, v), 0..4095 across it: the open cell in front is (x, y, z), a and b its two
 * sideways axes. 256 = none */
static int soft(int x, int y, int z, const int a[3], const int b[3], int u, int v)
{
#define S(i, j) solid_at(x + a[0] * (i) + b[0] * (j), y + a[1] * (i) + b[1] * (j), z + a[2] * (i) + b[2] * (j))
    static const short AO[4] = { 256, 208, 172, 142 };
    int s0 = S(-1, 0), s1 = S(1, 0), t0 = S(0, -1), t1 = S(0, 1), c00, c10, c01, c11, p, q;
    c00 = AO[s0 && t0 ? 3 : s0 + t0 + S(-1, -1)]; c10 = AO[s1 && t0 ? 3 : s1 + t0 + S(1, -1)];
    c01 = AO[s0 && t1 ? 3 : s0 + t1 + S(-1, 1)];  c11 = AO[s1 && t1 ? 3 : s1 + t1 + S(1, 1)];
    p = c00 + ((c10 - c00) * u >> 12); q = c01 + ((c11 - c01) * u >> 12);
    return p + ((q - p) * v >> 12);
#undef S
}

static uint32_t lit(uint16_t t, int tex, const Column *c, int x, int z, int k)   /* k 0..256 */
{
    int r = t & 31, g = t >> 5 & 31, b = t >> 10 & 31, tk = tint_kind(tex);
    if (tk && c) {
        uint16_t m = c->tint[tk - 1][(z & 15) * TINT_N + (x & 15)];
        r = r * (m & 31) / 31; g = g * (m >> 5 & 31) / 31; b = b * (m >> 10 & 31) / 31;
    }
    return rgb(r * k * 255 / 31 >> 8, g * k * 255 / 31 >> 8, b * k * 255 / 31 >> 8);
}

static int isq(int v) { int r = 0, b = 1 << 15; for (; b; b >>= 1) if ((r + b) * (int64_t)(r + b) <= v) r += b; return r; }

/* one ray, u and v pixels right of the middle and down from the hinge (in halves) */
static uint32_t ray(int u2, int v2)
{
    static const uint8_t LUM[16] = { 18, 24, 34, 46, 60, 74, 90, 106, 122, 140, 158, 176, 196, 216, 236, 255 };
    int d[3], len, m[3], st[3], i, ax = 1, n, water = 0, water_t = 0;
    int32_t dt[3], tm[3], t = 0;
    uint32_t out, wet = 0;
    const Column *col = NULL;
    fx32 o[3];
    d[0] = (R.fx * FOCAL + R.rx * u2 / 2) / (4096 / DSCALE);
    d[2] = (R.fz * FOCAL + R.rz * u2 / 2) / (4096 / DSCALE);
    d[1] = -(v2 + PANO_HORIZON * 2) * DSCALE / 2;
    len = isq((d[0] / 2) * (d[0] / 2) + (d[1] / 2) * (d[1] / 2) + (d[2] / 2) * (d[2] / 2)) * 2 + 1;
    o[0] = R.ex; o[1] = R.ey; o[2] = R.ez;
    for (i = 0; i < 3; i++) {
        int a = d[i] < 0 ? -d[i] : d[i];
        fx32 f = o[i] & 4095;
        m[i] = fx_floor(o[i]); st[i] = d[i] < 0 ? -1 : 1;
        dt[i] = a < 4 ? 1 << 28 : (1 << 30) / a;       /* 4096 units along the axis; a place is o + d * t / 2^18 */
        tm[i] = (int32_t)((int64_t)dt[i] * (d[i] < 0 ? f : 4096 - f) >> 12);
    }
    out = sky_px(d, len);
    for (n = 0; n < 400; n++) {
        bid_t id;
        const BlockInfo *bi;
        int deep;
        ax = tm[0] < tm[1] ? (tm[0] < tm[2] ? 0 : 2) : (tm[1] < tm[2] ? 1 : 2);
        t = tm[ax]; tm[ax] += dt[ax]; m[ax] += st[ax];
        deep = (int)((int64_t)FOCAL * DSCALE * t >> 30);                /* blocks ahead */
        if (deep >= FOG_FAR || (m[1] >= WORLD_H && st[1] > 0) || m[1] < 0) break;
        id = at(m[0], m[1], m[2], &col);
        if (id == B_AIR) continue;
        bi = &BLOCKS[id];
        if (bi->liquid) {
            if (water) continue;
            water = 1; water_t = t;
            {
                int hx = (int)(o[0] + ((int64_t)d[0] * t >> 18)) >> 8 & 15, hz = (int)(o[2] + ((int64_t)d[2] * t >> 18)) >> 8 & 15;
                wet = lit(R.tex[T_WATER][hz * 16 + hx], T_WATER, col, m[0], m[2], ax == 1 ? 256 : 200);
            }
            continue;
        }
        {
            int hx = (int)(o[0] + ((int64_t)d[0] * t >> 18)), hy = (int)(o[1] + ((int64_t)d[1] * t >> 18)), hz = (int)(o[2] + ((int64_t)d[2] * t >> 18));
            int face = ax * 2 + (st[ax] > 0), tu, tv, k, l, f[3], tex;
            static const uint8_t SIDE[6] = { 205, 205, 256 - 1, 128, 166, 166 };
            uint16_t p;
            if (bi->shape == SHAPE_CROSS) {             /* a plant: two pictures crossed corner to corner */
                int ox = hx - FXI(m[0]), oz = hz - FXI(m[2]), oy = hy - FXI(m[1]), w, hit = 0;
                for (w = 0; w < 2 && !hit; w++) {      /* x = z, then x = 1 - z */
                    int den = w ? d[0] + d[2] : d[0] - d[2], num = w ? 4096 - ox - oz : oz - ox, px, py;
                    int64_t s;
                    if (den > -4 && den < 4) continue;
                    s = ((int64_t)num << 12) / den;
                    if (s < 0) continue;
                    px = ox + (int)(d[0] * s >> 12); py = oy + (int)(d[1] * s >> 12);
                    if (px < 0 || px > 4095 || py < (tint_kind(bi->tex[0]) ? 256 : 0) || py > 4095) continue;   /* not tall grass's dark last row: from above it reads as a line on the ground */
                    p = R.tex[bi->tex[0]][(15 - (py >> 8)) * 16 + (px >> 8)];
                    if (p & 0x8000) hit = 1;
                }
                if (!hit) continue;
                l = world_light(R.w, m[0], m[1], m[2]) >> 4;
                out = lit(p, bi->tex[0], col, m[0], m[2], LUM[l]);
            } else {
                tex = bi->tex[face];
                if (ax == 0) { tu = d[0] > 0 ? hz : ~hz; tv = ~hy; } else if (ax == 2) { tu = d[2] > 0 ? ~hx : hx; tv = ~hy; } else { tu = hx; tv = hz; }
                p = R.tex[tex][(tv >> 8 & 15) * 16 + (tu >> 8 & 15)];
                if (!(p & 0x8000)) continue;                             /* through the gaps between leaves */
                f[0] = m[0]; f[1] = m[1]; f[2] = m[2]; f[ax] -= st[ax];  /* the open cell in front */
                l = world_light(R.w, f[0], f[1], f[2]) >> 4;
                k = LUM[l] * SIDE[face] >> 8;
                {
                    static const int X[3] = { 1, 0, 0 }, Y[3] = { 0, 1, 0 }, Z[3] = { 0, 0, 1 };
                    k = ax == 0 ? k * soft(f[0], f[1], f[2], Z, Y, hz & 4095, hy & 4095) >> 8
                      : ax == 1 ? k * soft(f[0], f[1], f[2], X, Z, hx & 4095, hz & 4095) >> 8
                                : k * soft(f[0], f[1], f[2], X, Y, hx & 4095, hy & 4095) >> 8;
                }
                out = lit(p, tex, col, m[0], m[2], k);
            }
            if (water) out = rgb((RR(out) + RR(wet) * 2) / 3, (GG(out) + GG(wet) * 2) / 3, (BB(out) + BB(wet) * 2) / 3);
            if (water) deep = (int)((int64_t)FOCAL * DSCALE * water_t >> 30);
            if (deep > FOG_NEAR) {
                int a = (deep - FOG_NEAR) * 256 / (FOG_FAR - FOG_NEAR);
                uint32_t s;
                d[1] = 0;
                s = sky_px(d, len);
                out = rgb(mix(RR(out), RR(s), a), mix(GG(out), GG(s), a), mix(BB(out), BB(s), a));
            }
            return out;
        }
    }
    if (water) {                                         /* deep water with no floor in reach */
        int a = (int)((int64_t)FOCAL * DSCALE * water_t >> 30);
        a = a <= FOG_NEAR ? 0 : (a - FOG_NEAR) * 256 / (FOG_FAR - FOG_NEAR);
        out = rgb(mix(RR(wet), RR(out), a), mix(GG(wet), GG(out), a), mix(BB(wet), BB(out), a));
    }
    return out;
}

static void still_begin(const World *w, const uint16_t tex[][256], uint16_t *px)
{
    Scene s;
    pano_scene(&s, PANO_STILL_YAW);
    R.w = w; R.tex = tex; R.px = px; R.at = 0;
    R.ex = s.ex; R.ey = s.ey; R.ez = s.ez;
    R.fx = fx_sin(s.yaw); R.fz = fx_cos(s.yaw);
    R.rx = -fx_cos(s.yaw); R.rz = fx_sin(s.yaw);
    sky_look(&s, &R.sky);
}

static int still_rays(int n)                                   /* n more of its pixels; returns how many are left */
{
    const int all = STILL_W * (STILL_TOP + STILL_BOT);
    static const uint8_t D[16] = { 0, 4, 1, 5, 6, 2, 7, 3, 1, 5, 0, 4, 7, 3, 6, 2 };   /* spreads the rounding to 5 bits: no bands in the sky */
    for (; n > 0 && R.at < all; n--, R.at++) {
        int row = R.at / STILL_W, i = R.at % STILL_W, e = D[(row & 3) * 4 + (i & 3)], r, g, b;
        /* rows of the top part are a pixel each and end STILL_OVER past the hinge; the bottom part's are two */
        int v2 = row < STILL_TOP ? (row - (STILL_TOP - STILL_OVER)) * 2 + 1 : ((row - STILL_TOP) * 2 - STILL_OVER) * 2 + 2;
        uint32_t c = ray(i * 2 - STILL_W + 1, v2);
        r = RR(c) + e; g = GG(c) + e; b = BB(c) + e;
        r = r > 255 ? 31 : r >> 3; g = g > 255 ? 31 : g >> 3; b = b > 255 ? 31 : b >> 3;
        R.px[R.at] = (uint16_t)(0x8000 | b << 10 | g << 5 | r);
    }
    return all - R.at;
}

/* ---- 255 colours for the picture (0 stays the plain backdrop): its colours split again and again where they spread
 * most, each part's average kept. work is 32,768 counts, and afterwards the colour number of every colour in it */
typedef struct { uint16_t c, n; } Tone;
static void tone_sort(Tone *t, Tone *tmp, int n, int sh)
{
    int at[33] = { 0 }, i;
    for (i = 0; i < n; i++) at[(t[i].c >> sh & 31) + 1]++;
    for (i = 0; i < 32; i++) at[i + 1] += at[i];
    for (i = 0; i < n; i++) tmp[at[t[i].c >> sh & 31]++] = t[i];
    memcpy(t, tmp, (size_t)n * sizeof(*t));
}

static int still_palette(const uint16_t *px, uint16_t pal[256], uint16_t *work)
{
    const int all = STILL_W * (STILL_TOP + STILL_BOT);
    static int16_t from[256], to[256], best[256], sh[256];
    Tone *t, *tmp;
    int i, j, k, n = 0, boxes = 1;
    memset(work, 0, 32768 * sizeof(*work));
    for (i = 0; i < all; i++) { uint16_t *h = &work[px[i] & 0x7FFF]; if (!*h) n++; if (*h < 65535) ++*h; }
    if (n > 32767 || !(t = (Tone *)malloc((size_t)n * 2 * sizeof(*t)))) return 0;
    tmp = t + n;
    for (i = 0, j = 0; i < 32768; i++) if (work[i]) { t[j].c = (uint16_t)i; t[j++].n = work[i]; }
    from[0] = 0; to[0] = (int16_t)n; best[0] = -1;
    while (boxes < 255) {
        int pick = -1, top = 0;
        uint32_t half, sum;
        for (i = 0; i < boxes; i++) {
            if (best[i] < 0) {                          /* this part's widest channel, times how much of the picture it is */
                int lo[3] = { 31, 31, 31 }, hi[3] = { 0, 0, 0 }, wide = 0, lg = 0;
                uint32_t cnt = 0;
                for (j = from[i]; j < to[i]; j++) {
                    cnt += t[j].n;
                    for (k = 0; k < 3; k++) { int v = t[j].c >> (k * 5) & 31; if (v < lo[k]) lo[k] = v; if (v > hi[k]) hi[k] = v; }
                }
                sh[i] = 0;
                for (k = 0; k < 3; k++) if (hi[k] - lo[k] > wide) { wide = hi[k] - lo[k]; sh[i] = (int16_t)(k * 5); }
                while (cnt >> lg) lg++;
                best[i] = (int16_t)(wide * wide * lg);
            }
            if (best[i] > top) { top = best[i]; pick = i; }
        }
        if (pick < 0) break;
        tone_sort(t + from[pick], tmp, to[pick] - from[pick], sh[pick]);
        for (half = 0, j = from[pick]; j < to[pick]; j++) half += t[j].n;
        for (sum = 0, j = from[pick]; j < to[pick] - 1; j++) {
            sum += t[j].n;
            if (sum * 2 >= half) { j++; break; }
        }
        from[boxes] = (int16_t)j; to[boxes] = to[pick]; to[pick] = (int16_t)j;
        best[boxes++] = -1; best[pick] = -1;
    }
    for (i = 0; i < boxes; i++) {
        uint32_t s[3] = { 0, 0, 0 }, cnt = 0;
        for (j = from[i]; j < to[i]; j++) {
            for (k = 0; k < 3; k++) s[k] += (uint32_t)(t[j].c >> (k * 5) & 31) * t[j].n;
            cnt += t[j].n;
            work[t[j].c] = (uint16_t)(i + 1);
        }
        if (!cnt) cnt = 1;
        pal[i + 1] = (uint16_t)(((s[2] + cnt / 2) / cnt) << 10 | ((s[1] + cnt / 2) / cnt) << 5 | (s[0] + cnt / 2) / cnt);
    }
    for (i = boxes + 1; i < 256; i++) pal[i] = 0;
    pal[0] = MENU_SLATE & 0x7FFF;
    free(t);
    return 1;
}

int main(int argc, char **argv)
{
    static World w;
    static uint16_t tex[T_COUNT][256], px[PIC_BYTES], pal[256], work[32768];
    static uint8_t pic[PIC_BYTES];
    int check = argc > 1 && !strcmp(argv[1], "check"), i;
    FILE *f;
    for (i = 0; i < T_COUNT; i++) {
        tex_generate(i, tex[i]);
        if (tex_tinted(i)) {                            /* the menus' own copy: a deeper green, calmer behind the buttons */
            const uint8_t *k = TEX_TINT_PLAINS[tex_tinted(i)];
            tex_tint(tex[i], k[0], k[1], k[2]);
        }
    }
    world_init(&w, malloc(world_mem_size(RADIUS, CHUNKS)), RADIUS, CHUNKS);
    w.lean_mesh = 1;
    world_reset(&w, PANO_SEED, NULL);
    w.gen = PANO_GEN;
    if (PANO_GEN >= GEN_TALL) world_set_height(&w, TALL_Y0, HEIGHT_OF(PANO_GEN));   /* 1.6.4 */
    world_set_center(&w, (PANO_X >> 4) + (fx_sin(PANO_STILL_YAW) > 0 ? RADIUS : -RADIUS),
                     (PANO_Z >> 4) + (fx_cos(PANO_STILL_YAW) > 0 ? RADIUS : -RADIUS));
    while (world_stream_units(&w, 100000)) ;
    still_begin(&w, (const uint16_t (*)[256])tex, px);
    while (still_rays(4096)) ;
    if (!still_palette(px, pal, work)) { printf("title picture: too many colours\n"); return 1; }
    for (i = 0; i < PIC_BYTES; i++) pic[i] = (uint8_t)work[px[i] & 0x7FFF];
    if (check) {
        for (i = 0; i < PIC_BYTES && pic[i] == (uint8_t)(TITLE_PIC[i >> 2] >> (i & 3) * 8); i++) ;
        if (i < PIC_BYTES || memcmp(pal, TITLE_PAL, sizeof(pal))) {
            printf("plat/ds/title_pic.h is not what the game draws now: run make title-pic, look at the DSi's menu, commit it\n");
            return 1;
        }
        printf("title picture ok\n");
        return 0;
    }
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
    return fclose(f) != 0;
}
