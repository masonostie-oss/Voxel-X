/* Voxel-X 0.9.1: sound and music. Every sound and every note of music is made here in code (no sample
 * files, nothing taken from another game): sound effects are synthesized once at start-up, music is
 * composed and played live from a seed. The mixer (app/sound.c) owns the output; the composer (app/song.c)
 * only renders a song's samples when asked. Integer only, so the same code runs on the DSi. */
#ifndef VX_AUDIO_H
#define VX_AUDIO_H
#include <stdint.h>

/* ---- songs (app/song.c) */
enum {
    SONG_NONE,
    SONG_TITLE,                 /* the title screen */
    SONG_DAY_1, SONG_DAY_2, SONG_DAY_3, SONG_DAY_4,   /* the overworld, by day */
    SONG_NIGHT_1, SONG_NIGHT_2, /* the overworld, at night or underground */
    SONG_NETHER_1, SONG_NETHER_2,
    SONG_CREATIVE_1,
    SONG_DISC_13, SONG_DISC_CAT,                      /* the two jukebox discs (I_DISC_13, I_DISC_CAT) */
    SONG_COUNT
};

typedef struct SongState {      /* a song in progress; the composer's own state, fixed size */
    int song, rate;
    uint32_t seed, pos, len;    /* pos and len in samples */
    int32_t w[48];              /* the composer's working state (voices, phases, envelopes) */
} SongState;

void song_start(SongState *s, int song, int rate, uint32_t seed);
/* writes up to `frames` mono samples (signed 16-bit, about -12000..12000 so the mixer has headroom)
 * and returns how many it wrote; 0 once the song has ended */
int song_render(SongState *s, int16_t *out, int frames);
const char *song_name(int song);              /* e.g. "Day 1", "Disc: Dusk" */
/* which song plays next in the world: nether 0/1, night 0/1, creative 0/1; never a disc or the title */
int song_pick(uint32_t seed, int nether, int night, int creative);

/* ---- the mixer (app/sound.c) */
void sound_init(int rate);                     /* synthesize the effects; rate is the output rate */
void sound_mix(int16_t *out, int frames);      /* mono output, called by the platform */
void sound_set_volume(int master, int music, int effects);   /* 0..100 each */
void sound_surroundings(const uint8_t lvl[6]);   /* 1.7.6: wind, birds, crickets, frogs, waves, cave air: 0..100 each */
void sound_set_surroundings(int vol);           /* 1.7.6: their own slider, 0..100 */
int  sound_surroundings_on(void);              /* 1.7.6: how many of them play (two at most) */
#endif
