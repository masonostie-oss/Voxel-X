/* Draws every creature model (core/mob.c) from the front-left and writes a PPM: build/models.ppm.
 * A quick way to look at the boxes without starting the game. Usage: build/modelsheet [yaw_degrees]
 * SPDX-License-Identifier: MIT */
#include "../core/core.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CELL 220
#define COLS 5
#define ROWS 3

typedef struct { float x, y, z; } V3;
typedef struct { float sx[4], sy[4], depth; float r, g, b; } Poly;

static uint8_t img[CELL * COLS * CELL * ROWS * 3];
static float zbuf[CELL * COLS * CELL * ROWS];

static void tri(int ox, int oy, const float *x, const float *y, const float *z, float r, float g, float b)
{
    float minx = x[0], maxx = x[0], miny = y[0], maxy = y[0];
    int i, px, py;
    float den;
    for (i = 1; i < 3; i++) {
        if (x[i] < minx) minx = x[i];
        if (x[i] > maxx) maxx = x[i];
        if (y[i] < miny) miny = y[i];
        if (y[i] > maxy) maxy = y[i];
    }
    den = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2]);
    if (fabsf(den) < 1e-6f) return;
    for (py = (int)floorf(miny); py <= (int)ceilf(maxy); py++)
        for (px = (int)floorf(minx); px <= (int)ceilf(maxx); px++) {
            float cx = px + 0.5f, cy = py + 0.5f;
            float a = ((y[1] - y[2]) * (cx - x[2]) + (x[2] - x[1]) * (cy - y[2])) / den;
            float bb = ((y[2] - y[0]) * (cx - x[2]) + (x[0] - x[2]) * (cy - y[2])) / den;
            float c = 1.0f - a - bb, d;
            int X = ox + px, Y = oy + py;
            if (X < 0 || Y < 0 || X >= CELL * COLS || Y >= CELL * ROWS) continue;
            if (a < -0.001f || bb < -0.001f || c < -0.001f) continue;
            d = a * z[0] + bb * z[1] + c * z[2];
            if (zbuf[Y * CELL * COLS + X] >= d) continue;      /* larger z = nearer */
            zbuf[Y * CELL * COLS + X] = d;
            img[(Y * CELL * COLS + X) * 3 + 0] = (uint8_t)(r > 1 ? 255 : r * 255);
            img[(Y * CELL * COLS + X) * 3 + 1] = (uint8_t)(g > 1 ? 255 : g * 255);
            img[(Y * CELL * COLS + X) * 3 + 2] = (uint8_t)(b > 1 ? 255 : b * 255);
        }
}

static void draw_model(int cx, int cy, const Mob *m, float yaw, float pitch)
{
    static const signed char face[6][4][3] = {
        { {0,0,0},{0,1,0},{1,1,0},{1,0,0} }, { {0,0,1},{1,0,1},{1,1,1},{0,1,1} },
        { {0,1,0},{0,1,1},{1,1,1},{1,1,0} }, { {0,0,0},{1,0,0},{1,0,1},{0,0,1} },
        { {0,0,0},{0,0,1},{0,1,1},{0,1,0} }, { {1,0,0},{1,1,0},{1,1,1},{1,0,1} } };
    static const float sh[6] = { 0.65f, 0.8f, 1.0f, 0.5f, 0.7f, 0.7f };
    const MobBox *bx;
    int scale, n, j, f, v;
    float cy_ = cosf(yaw), sy_ = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch), px = 5.0f;
    n = mob_model(m, &bx, &scale);
    if (scale > 1) px = 5.0f / (float)scale * 1.4f;
    for (j = 0; j < n; j++)
        for (f = 0; f < 6; f++) {
            float X[4], Y[4], Z[4];
            for (v = 0; v < 4; v++) {
                float x = (face[f][v][0] ? bx[j].x1 : bx[j].x0) * (float)scale;
                float y = (face[f][v][1] ? bx[j].y1 : bx[j].y0) * (float)scale - 8.0f * (float)scale;
                float z = (face[f][v][2] ? bx[j].z1 : bx[j].z0) * (float)scale;
                float x2 = x * cy_ + z * sy_, z2 = -x * sy_ + z * cy_;            /* turn about y */
                float y3 = y * cp - z2 * sp, z3 = y * sp + z2 * cp;               /* tilt toward the viewer */
                X[v] = cx + x2 * px;
                Y[v] = cy - y3 * px;
                Z[v] = z3;
            }
            {
                /* skip faces turned away: screen-space winding, as GL does */
                float area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
                if (area > 0) continue;
            }
            {
                float k = sh[f], r = bx[j].r / 31.0f * k, g = bx[j].g / 31.0f * k, b = bx[j].b / 31.0f * k;
                float xs[3], ys[3], zs[3];
                int ix[2][3] = { {0, 1, 2}, {0, 2, 3} }, t, i;
                for (t = 0; t < 2; t++) {
                    for (i = 0; i < 3; i++) { xs[i] = X[ix[t][i]]; ys[i] = Y[ix[t][i]]; zs[i] = Z[ix[t][i]]; }
                    tri(0, 0, xs, ys, zs, r, g, b);
                }
            }
        }
}

int main(int argc, char **argv)
{
    static const struct { int kind, extra, flags; const char *name; } L[] = {
        { MOB_PIG, 0, 0, "pig" }, { MOB_PIG, MX_SADDLE, 0, "saddled pig" }, { MOB_COW, 0, 0, "cow" },
        { MOB_SHEEP, 0, 0, "sheep" }, { MOB_SHEEP, 0, MF_SHEARED, "shorn sheep" },
        { MOB_CHICKEN, 0, 0, "chicken" }, { MOB_WOLF, 0, 0, "wolf" }, { MOB_WOLF, 0, MF_TAMED, "tame wolf" },
        { MOB_WOLF, 0, MF_SIT | MF_TAMED, "sitting wolf" }, { MOB_SQUID, 0, 0, "squid" },
        { MOB_ZOMBIE, 0, 0, "zombie" }, { MOB_SKELETON, 0, 0, "skeleton" }, { MOB_CREEPER, 0, 0, "creeper" },
        { MOB_SPIDER, 0, 0, "spider" }, { MOB_PIGMAN, 0, 0, "pigman" } };
    float yaw = (argc > 1 ? (float)atof(argv[1]) : 35.0f) * 3.14159265f / 180.0f;
    int i, x, y, boxes = 0;
    FILE *f;
    for (i = 0; i < CELL * COLS * CELL * ROWS; i++) {
        zbuf[i] = -1e9f;
        img[i * 3] = 140; img[i * 3 + 1] = 190; img[i * 3 + 2] = 235;
    }
    for (i = 0; i < (int)(sizeof(L) / sizeof(L[0])); i++) {
        Mob m;
        const MobBox *bx;
        int sc;
        memset(&m, 0, sizeof(m));
        m.kind = (uint8_t)L[i].kind; m.extra = (uint8_t)L[i].extra; m.flags = (uint8_t)L[i].flags; m.health = 1; m.size = 1;
        draw_model((i % COLS) * CELL + CELL / 2, (i / COLS) * CELL + CELL * 6 / 10, &m, yaw, 0.45f);
        printf("%-14s %d boxes\n", L[i].name, mob_model(&m, &bx, &sc));
        boxes += 0;
    }
    (void)boxes; (void)x; (void)y;
    f = fopen("build/models.ppm", "wb");
    if (!f) { fprintf(stderr, "cannot write build/models.ppm\n"); return 1; }
    fprintf(f, "P6\n%d %d\n255\n", CELL * COLS, CELL * ROWS);
    fwrite(img, 1, sizeof(img), f);
    fclose(f);
    return 0;
}
