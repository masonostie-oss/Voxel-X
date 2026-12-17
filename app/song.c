/* Voxel-X 0.9.1: a stand-in for the composer, so the mixer builds and tests on its own. The real app/song.c
 * replaces this file. Each song here is a few quiet notes. SPDX-License-Identifier: MIT */
#include "audio.h"
#include <string.h>

void song_start(SongState *s, int song, int rate, uint32_t seed)
{
    memset(s, 0, sizeof(*s));
    s->song = song;
    s->rate = rate > 0 ? rate : 16384;
    s->seed = seed;
    s->len = (uint32_t)s->rate * (song >= SONG_DISC_13 ? 20u : 6u);
}

int song_render(SongState *s, int16_t *out, int frames)
{
    static const uint16_t HZ[4] = { 262, 330, 392, 523 };
    int i;
    for (i = 0; i < frames && s->pos < s->len; i++, s->pos++) {
        uint32_t note = s->pos / (uint32_t)s->rate, t = s->pos % (uint32_t)s->rate;
        uint32_t period = (uint32_t)s->rate / HZ[(note + s->seed + (uint32_t)s->song) % 4];
        int32_t amp = 3000 - (int32_t)(t * 3000u / (uint32_t)s->rate);
        out[i] = (int16_t)((s->pos % period) * 2 < period ? amp : -amp);
    }
    return i;
}

const char *song_name(int song)
{
    static const char *const N[SONG_COUNT] = { "None", "Title", "Day 1", "Day 2", "Day 3", "Day 4", "Night 1", "Night 2",
                                               "Nether 1", "Nether 2", "Creative 1", "Disc: 13", "Disc: cat" };
    return song >= 0 && song < SONG_COUNT ? N[song] : "None";
}

int song_pick(uint32_t seed, int nether, int night, int creative)
{
    if (nether) return SONG_NETHER_1 + (int)(seed % 2);
    if (creative && seed % 3 == 0) return SONG_CREATIVE_1;
    if (night) return SONG_NIGHT_1 + (int)(seed % 2);
    return SONG_DAY_1 + (int)(seed % 4);
}
