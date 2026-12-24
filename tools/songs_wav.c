/* Voxel-X 0.9.1: writes every song to build/sounds/song_<name>.wav (22050 Hz, mono, 16-bit) to listen to.
 * Usage: make sounds     SPDX-License-Identifier: MIT */
#include "../app/audio.h"
#include <stdio.h>
#include <stdlib.h>

#define RATE 22050

static void put32(unsigned char *p, uint32_t v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }
static void put16(unsigned char *p, unsigned v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }

int main(void)
{
    static SongState s;
    int16_t buf[1024];
    unsigned char hdr[44] = "RIFF\0\0\0\0WAVEfmt \20\0\0\0\1\0\1\0\0\0\0\0\0\0\0\0\2\0\20\0data";
    int song, n, k;
    for (song = SONG_NONE + 1; song < SONG_COUNT; song++) {
        char path[96], name[32];
        const char *p = song_name(song);
        FILE *f;
        for (k = 0; *p && k < 31; p++)      /* "Disc: Dusk" -> disc_dusk */
            if (*p >= 'A' && *p <= 'Z') name[k++] = (char)(*p + 32);
            else if ((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')) name[k++] = *p;
            else if (*p == ' ' && k && name[k - 1] != '_') name[k++] = '_';
        name[k] = 0;
        snprintf(path, sizeof(path), "build/sounds/song_%s.wav", name);
        if (!(f = fopen(path, "wb"))) { fprintf(stderr, "cannot write %s\n", path); return 1; }
        song_start(&s, song, RATE, 1);
        put32(hdr + 4, 36 + s.len * 2);
        put32(hdr + 24, RATE);
        put32(hdr + 28, RATE * 2);
        put32(hdr + 40, s.len * 2);
        fwrite(hdr, 1, 44, f);
        while ((n = song_render(&s, buf, 1024)) > 0)
            for (k = 0; k < n; k++) {
                unsigned char b[2];
                put16(b, (uint16_t)buf[k]);
                fwrite(b, 1, 2, f);
            }
        fclose(f);
        printf("%s  %.1f s\n", path, s.len / (double)RATE);
    }
    return 0;
}
