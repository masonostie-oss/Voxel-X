/* Voxel-X 0.9.1: the mixer. Every sound effect is synthesized here once at start-up (noise, filters, oscillators,
 * sweeps and envelopes, all made up for this game), then played from a fixed pool of voices with its volume falling
 * off with distance from the player. A small director picks the music (app/song.c composes it) and a playing
 * jukebox's disc. Integer only, so the DSi runs the same code. SPDX-License-Identifier: MIT */
#include "app.h"
#include "audio.h"
#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------------- the effects */
enum {
    FX_STEP,                                   /* MAT_COUNT of each: footsteps and digging */
    FX_BREAK = FX_STEP + MAT_COUNT,            /* a block breaking or being placed */
    FX_HURT = FX_BREAK + MAT_COUNT,
    FX_PIG, FX_PIG_HURT, FX_COW, FX_COW_HURT, FX_SHEEP, FX_SHEEP_HURT, FX_CHICKEN, FX_CHICKEN_HURT,
    FX_ZOMBIE, FX_ZOMBIE_HURT, FX_SKELETON, FX_SKELETON_HURT, FX_SPIDER, FX_SPIDER_HURT,
    FX_SQUID_HURT, FX_WOLF, FX_WOLF_HURT, FX_SLIME, FX_SLIME_HURT, FX_GHOST, FX_GHOST_HURT, FX_RAIDER, FX_RAIDER_HURT,
    FX_EXPLODE, FX_FUSE, FX_FIRE, FX_LAVA, FX_FIZZ, FX_SPLASH, FX_SWIM, FX_WATER, FX_RAIN, FX_THUNDER,
    FX_DOOR_OPEN, FX_DOOR_SHUT, FX_CLICK, FX_PISTON, FX_BOW, FX_WHOOSH, FX_ARROW_HIT, FX_EAT, FX_POP,
    FX_TOOL_BREAK, FX_PORTAL, FX_PORTAL_GO, FX_RUMBLE, FX_FLINT,
    FX_HARP, FX_BASS, FX_BASSDRUM, FX_SNARE, FX_STICKS,
    FX_DRIP, FX_DEEP,                          /* 1.6.4: a drip in a wet cave, the low rumble near a lava lake */
    FX_AMB_WIND, FX_AMB_BIRDS, FX_AMB_CRICKETS, FX_AMB_FROGS, FX_AMB_WAVES, FX_AMB_CAVE,   /* 1.7.6: the surroundings' loops */
    FX_COUNT
};

static const char *const FX_NAME[] = {
    "step stone", "step wood", "step gravel", "step grass", "step sand", "step glass", "step cloth", "step snow", "step metal",
    "break stone", "break wood", "break gravel", "break grass", "break sand", "break glass", "break cloth", "break snow", "break metal",
    "hurt", "pig", "pig hurt", "cow", "cow hurt", "sheep", "sheep hurt", "chicken", "chicken hurt",
    "zombie", "zombie hurt", "skeleton", "skeleton hurt", "spider", "spider hurt",
    "squid hurt", "wolf", "wolf hurt", "slime", "slime hurt", "ghost", "ghost hurt", "raider", "raider hurt",
    "explode", "fuse", "fire", "lava", "fizz", "splash", "swim", "water", "rain", "thunder",
    "door open", "door shut", "click", "piston", "bow", "whoosh", "arrow hit", "eat", "pop",
    "tool break", "portal", "portal go", "rumble", "flint",
    "harp", "bass", "bass drum", "snare", "sticks", "drip", "deep rumble",
    "wind", "birds", "crickets", "frogs", "waves", "cave air" };

/* the rate each is made at, and its length in ms: low rates for low sounds keep the memory down */
static const uint16_t FX_RATE[] = {
    11025, 11025, 11025, 11025, 11025, 11025, 11025, 11025, 11025,
    11025, 11025, 11025, 11025, 11025, 11025, 11025, 11025, 11025,
    11025, 8192, 8192, 8192, 8192, 8192, 8192, 11025, 11025,
    8192, 8192, 11025, 11025, 11025, 11025,
    8192, 8192, 11025, 8192, 8192, 8192, 11025, 8192, 8192,
    8192, 11025, 11025, 11025, 11025, 11025, 11025, 11025, 11025, 6000,
    11025, 11025, 16384, 11025, 11025, 11025, 11025, 11025, 16384,
    11025, 4096, 6000, 6000, 11025,
    11025, 6000, 8192, 11025, 16384, 16384, 4096,
    4096, 8192, 8192, 4096, 4096, 4096 };              /* 1.7.6: each loop 8 KB at most */
static const uint16_t FX_MS[] = {
    120, 130, 120, 130, 130, 110, 110, 140, 160,
    260, 280, 240, 220, 240, 420, 200, 240, 340,
    200, 360, 240, 620, 260, 480, 260, 260, 200,
    620, 300, 300, 200, 180, 140,
    260, 260, 300, 220, 200, 980, 320, 560, 320,
    1400, 700, 500, 160, 420, 480, 300, 420, 500, 2200,
    340, 260, 50, 260, 300, 340, 150, 240, 60,
    280, 1200, 1100, 420, 150,
    800, 700, 300, 240, 80, 220, 2400,
    1000, 500, 500, 1000, 1000, 1000 };

typedef char fx_tables_match[(sizeof(FX_NAME) / sizeof(FX_NAME[0]) == FX_COUNT && sizeof(FX_RATE) / 2 == FX_COUNT
                               && sizeof(FX_MS) / 2 == FX_COUNT) ? 1 : -1];

typedef struct { int16_t *pcm; uint32_t len, rate; } Fx;
static Fx fx[FX_COUNT];
static int16_t *fx_mem;
static uint32_t fx_bytes;

/* ---- synthesis helpers: Q15 amplitudes, 32-bit phases */
static int16_t SIN[1024];
static uint32_t nseed;
static int32_t noise(void) { nseed ^= nseed << 13; nseed ^= nseed >> 17; nseed ^= nseed << 5; return (int32_t)(nseed >> 16) - 32768; }
static uint32_t rnd(uint32_t n) { return n ? (uint32_t)(noise() + 32768) % n : 0; }
#define SINE(ph) ((int32_t)SIN[(ph) >> 22])
static int32_t tri(uint32_t ph) { int32_t v = (int32_t)(ph >> 15); return v < 65536 ? v - 32768 : 98303 - v; }
static int32_t saw(uint32_t ph) { return (int32_t)(ph >> 16) - 32768; }

static int R;                                  /* the rate of the effect being made */
static int32_t *acc;                           /* its samples while it is made */
static int N;                                  /* and how many */
static uint32_t inc_k;                         /* 2^28 / R: no division per sample (the DSi has no divider in its CPU) */

static uint32_t inc_of(int32_t hz16) { return (uint32_t)hz16 * inc_k; }   /* hz16 = Hz * 16 */
static int smp(int ms) { return ms * R / 1000; }
/* exponential fall per sample, Q16, for a time constant of tau ms */
static int32_t fall(int tau)
{
    int32_t t = smp(tau);
    return t < 2 ? 0 : 65536 - 65536 / t;
}

/* a state-variable filter (Chamberlin): low, band and high pass at once. It runs twice a sample (as at twice the
 * rate), so it stays stable up to a third of the rate */
typedef struct { int32_t lo, bp, f, q; } Svf;
static void svf_hz(Svf *s, int hz)
{
    int i = hz * 256 / R;                      /* sin(pi hz / (2 rate)) in the table */
    if (i > 85) i = 85;                        /* a sixth of the doubled rate */
    if (i < 1) i = 1;
    s->f = 2 * SIN[i];
}
static void svf_init(Svf *s, int hz, int q_pct) { s->lo = s->bp = 0; s->q = 32768 * q_pct / 100; svf_hz(s, hz); }
static int32_t svf_run(Svf *s, int32_t in, int mode)   /* mode 0 low, 1 band, 2 high */
{
    int32_t hi = 0;
    int k;
    for (k = 0; k < 2; k++) {
        s->lo += (int32_t)(((int64_t)s->f * s->bp) >> 15);
        hi = in - s->lo - (int32_t)(((int64_t)s->q * s->bp) >> 15);
        s->bp += (int32_t)(((int64_t)s->f * hi) >> 15);
        if (s->bp > 4000000) s->bp = 4000000;
        if (s->bp < -4000000) s->bp = -4000000;
    }
    return mode == 0 ? s->lo : mode == 1 ? s->bp : hi;
}

/* a struck sine: at `at` ms, hz falling to hz * end_pct / 100, dying with time constant tau ms */
static void knock(int at, int hz, int end_pct, int tau, int amp)
{
    int i, i0 = smp(at), n = smp(tau * 5);
    uint32_t ph = 0;
    int32_t env = amp, k = fall(tau), hz16 = hz * 16, d16 = hz * 16 * (end_pct - 100) / 100;
    int64_t h = (int64_t)hz16 << 16, dh = n ? ((int64_t)d16 << 16) / n : 0;
    for (i = 0; i < n && i0 + i < N; i++) {
        acc[i0 + i] += SINE(ph) * env >> 15;
        ph += inc_of((int32_t)(h >> 16));
        h += dh;
        env = (int32_t)(((int64_t)env * k) >> 16);
    }
}

/* filtered noise from at for len ms: attack att ms, then falling with tau ms (0 = held), through a filter whose
 * centre goes from hz0 to hz1; grain: 0 smooth, else a chance in 100 per sample to jump to a new loudness (crunch) */
static void hiss(int at, int len, int att, int tau, int mode, int hz0, int hz1, int q_pct, int grain, int amp)
{
    int i, i0 = smp(at), n = smp(len), a = smp(att) + 1;
    Svf f;
    int32_t env = amp, k = tau ? fall(tau) : 65536, g = 32767;
    svf_init(&f, hz0, q_pct);
    for (i = 0; i < n && i0 + i < N; i++) {
        int32_t v, e;
        if ((i & 15) == 0) svf_hz(&f, hz0 + (hz1 - hz0) * i / n);
        if (grain && rnd(100) < (uint32_t)grain) g = 4000 + (int32_t)rnd(28768);
        v = svf_run(&f, noise(), mode);
        e = i < a ? env * i / a : env;
        if (i >= a) env = (int32_t)(((int64_t)env * k) >> 16);
        if (n - i < 64) e = e * (n - i) / 64;
        acc[i0 + i] += (int32_t)(((int64_t)v * e >> 15) * g >> 15);
    }
}

/* a bubble: a sine whose pitch rises quickly as it dies, as a bubble does */
static void bubble(int at, int hz, int tau, int amp)
{
    int i, i0 = smp(at), n = smp(tau * 4);
    uint32_t ph = 0;
    int32_t env = amp, k = fall(tau), h = hz * 16, up = 65536 + 65536 / (smp(tau) + 8);   /* about an octave over its life */
    for (i = 0; i < n && i0 + i < N; i++) {
        acc[i0 + i] += SINE(ph) * env >> 15;
        ph += inc_of(h);
        h = (int32_t)(((int64_t)h * up) >> 16);
        env = (int32_t)(((int64_t)env * k) >> 16);
    }
}

/* a voice for creatures: a buzzing source gliding hz0 -> hz1 (Hz * 16), through two formant bands, with breath */
typedef struct { int hz0, hz1, f1, f2, q, breath, att, vib, vib_pct, am, am_pct, wave, rel_pct; } Vox;
static void voice(int at, int len, const Vox *v, int amp)
{
    int i, i0 = smp(at), n = smp(len), a = smp(v->att) + 1, rel = n * v->rel_pct / 100 + 1;
    Svf b1, b2;
    uint32_t ph = 0, vp = 0, ap = 0;
    int64_t hh = (int64_t)v->hz0 << 16, dh = n ? ((int64_t)(v->hz1 - v->hz0) << 16) / n : 0;
    int32_t vq = v->vib_pct * 328;             /* per cent in Q15 */
    svf_init(&b1, v->f1, v->q);
    svf_init(&b2, v->f2, v->q);
    for (i = 0; i < n && i0 + i < N; i++) {
        int32_t h = (int32_t)(hh >> 16), src, out, e;
        hh += dh;
        h += (int32_t)(((int64_t)h * vq * SINE(vp)) >> 30);
        src = v->wave == 0 ? saw(ph) : v->wave == 1 ? (ph < 0x60000000u ? 24000 : -10000) : tri(ph);
        src += noise() * v->breath / 100;
        out = svf_run(&b1, src, 1) + svf_run(&b2, src, 1) * 3 / 5;
        e = amp;
        if (i < a) e = e * i / a;
        if (n - i < rel) e = e * (n - i) / rel;
        if (v->am) e = (int32_t)((int64_t)e * (32768 - v->am_pct * (SINE(ap) + 32768) / 200) >> 15);
        acc[i0 + i] += (int32_t)((int64_t)out * e >> 15);
        ph += inc_of(h);
        vp += inc_of(v->vib * 16);
        ap += inc_of(v->am * 16);
    }
}

/* a plucked tone: harmonics 1-4 dying at their own rates */
static void pluck(int hz16, int tau, const int *mix, int amp)
{
    int i, h;
    for (h = 0; h < 4; h++) {
        uint32_t ph = (uint32_t)h * 0x2000000u, inc = inc_of(hz16 * (h + 1));
        int32_t env = amp * mix[h] / 100, k = fall(tau / (h + 1) + 10);
        if (!mix[h]) continue;
        for (i = 0; i < N; i++) {
            int32_t e = i < smp(3) ? env * i / (smp(3) + 1) : env;
            acc[i] += SINE(ph) * e >> 15;
            ph += inc;
            if (i >= smp(3)) env = (int32_t)(((int64_t)env * k) >> 16);
        }
    }
}

/* a few inharmonic partials struck together: metal */
static void clang(int at, const int *hz, int n, int tau, int amp)
{
    int i;
    for (i = 0; i < n; i++) knock(at, hz[i], 100, tau * (n - i) / n + 8, amp / (i + 1) + amp / 4);
}

/* ---- each effect */
static void make_step(int m, int brk)
{
    static const int METAL[4] = { 523, 1371, 2213, 3302 };
    int t, n = brk ? 4 : 1, j;
    for (j = 0; j < n; j++) {
        int at = j ? 20 + (int)rnd(brk ? 150 : 40) : 0, a = j ? 20000 - j * 2500 : 24000;
        switch (m) {
        case MAT_STONE:
            hiss(at, 70, 1, 18, 1, 1900, 1500, 70, 0, a);
            knock(at, 150 + (int)rnd(40), 70, 14, a / 2);
            if (brk) hiss(at, 90, 1, 30, 1, 1100, 900, 60, 30, a / 2);
            break;
        case MAT_WOOD:
            t = 330 + (int)rnd(90);
            knock(at, t, 96, 22, a * 2 / 3);
            knock(at, t * 23 / 10, 96, 12, a / 3);
            hiss(at, 40, 1, 8, 1, 1200, 900, 80, 0, a / 3);
            if (brk) hiss(at, 120, 2, 35, 1, 850, 700, 50, 20, a / 2);
            break;
        case MAT_GRAVEL:
            hiss(at, brk ? 200 : 110, 4, brk ? 60 : 35, 0, 1400, 900, 90, 25, a);
            break;
        case MAT_GRASS:
            hiss(at, brk ? 200 : 120, 12, brk ? 55 : 35, 2, 2600, 3200, 120, 8, a);
            break;
        case MAT_SAND:
            hiss(at, brk ? 220 : 120, 10, brk ? 60 : 40, 0, 3400, 2400, 110, 4, a);
            break;
        case MAT_GLASS:
            if (!brk) { knock(at, 2400 + (int)rnd(300), 95, 8, a / 2); hiss(at, 40, 1, 8, 1, 3000, 3000, 50, 0, a / 2); break; }
            {                                      /* shattering: many small bright pings and a rush */
                int k;
                hiss(0, 400, 2, 90, 2, 3500, 5000, 80, 12, 16000);
                for (k = 0; k < 14; k++) knock(5 + (int)rnd(300), 2200 + (int)rnd(2800), 100, 10 + (int)rnd(25), 9000 + (int)rnd(8000));
            }
            j = n;
            break;
        case MAT_CLOTH:
            hiss(at, brk ? 180 : 100, 10, brk ? 45 : 30, 0, 600, 450, 100, 0, a);
            break;
        case MAT_SNOW:
            hiss(at, brk ? 220 : 130, 8, brk ? 60 : 40, 0, 2100, 1600, 100, 40, a);
            break;
        default:                                   /* metal */
            clang(at, METAL, brk ? 4 : 3, brk ? 90 : 45, a / 2);
            hiss(at, 30, 1, 5, 2, 4000, 4000, 60, 0, a / 3);
            break;
        }
    }
}

static void make_creature(int f)
{
    Vox v;
    int k;
    memset(&v, 0, sizeof(v));
    v.q = 30; v.att = 15; v.rel_pct = 30;
    switch (f) {
    case FX_PIG:                                   /* two nasal grunts */
        v.hz0 = 200 * 16; v.hz1 = 165 * 16; v.f1 = 650; v.f2 = 1700; v.q = 18; v.breath = 25; v.wave = 1; v.att = 8;
        voice(0, 140, &v, 26000);
        v.hz0 = 185 * 16; v.hz1 = 150 * 16;
        voice(190, 160, &v, 22000);
        break;
    case FX_PIG_HURT:
        v.hz0 = 420 * 16; v.hz1 = 560 * 16; v.f1 = 900; v.f2 = 2100; v.q = 20; v.breath = 30; v.wave = 1; v.att = 6;
        voice(0, 220, &v, 26000);
        break;
    case FX_COW:                                   /* a long low call that opens up */
        v.hz0 = 105 * 16; v.hz1 = 92 * 16; v.f1 = 380; v.f2 = 900; v.q = 25; v.breath = 12; v.att = 80; v.vib = 5; v.vib_pct = 2; v.rel_pct = 35;
        voice(0, 600, &v, 28000);
        break;
    case FX_COW_HURT:
        v.hz0 = 150 * 16; v.hz1 = 120 * 16; v.f1 = 500; v.f2 = 1100; v.q = 25; v.breath = 20; v.att = 20;
        voice(0, 250, &v, 28000);
        break;
    case FX_SHEEP:                                 /* a wavering bleat */
        v.hz0 = 290 * 16; v.hz1 = 260 * 16; v.f1 = 750; v.f2 = 1250; v.q = 25; v.breath = 15; v.am = 9; v.am_pct = 70; v.att = 25;
        voice(0, 470, &v, 26000);
        break;
    case FX_SHEEP_HURT:
        v.hz0 = 380 * 16; v.hz1 = 330 * 16; v.f1 = 850; v.f2 = 1400; v.q = 25; v.breath = 20; v.am = 11; v.am_pct = 60;
        voice(0, 250, &v, 26000);
        break;
    case FX_CHICKEN:                               /* three quick clucks */
        for (k = 0; k < 3; k++) {
            v.hz0 = (640 + k * 60) * 16; v.hz1 = (520 + k * 40) * 16; v.f1 = 1100; v.f2 = 2300; v.q = 30; v.breath = 25; v.wave = 1; v.att = 4;
            voice(k * 80, 60, &v, 24000);
        }
        break;
    case FX_CHICKEN_HURT:
        v.hz0 = 950 * 16; v.hz1 = 760 * 16; v.f1 = 1500; v.f2 = 2700; v.q = 30; v.breath = 50; v.wave = 1; v.att = 5;
        voice(0, 190, &v, 24000);
        break;
    case FX_ZOMBIE:                                /* a slow rough groan */
        v.hz0 = 92 * 16; v.hz1 = 78 * 16; v.f1 = 480; v.f2 = 850; v.q = 30; v.breath = 45; v.att = 90; v.am = 23; v.am_pct = 35; v.rel_pct = 40;
        voice(0, 610, &v, 28000);
        break;
    case FX_ZOMBIE_HURT:
        v.hz0 = 140 * 16; v.hz1 = 100 * 16; v.f1 = 600; v.f2 = 1000; v.q = 30; v.breath = 55; v.att = 10; v.am = 31; v.am_pct = 40;
        voice(0, 290, &v, 28000);
        break;
    case FX_SKELETON:                              /* a dry rattle of small woody ticks */
        for (k = 0; k < 9; k++) {
            int at = k * 28 + (int)rnd(14);
            hiss(at, 25, 1, 5, 1, 2300 + (int)rnd(900), 2000, 40, 0, 20000);
            knock(at, 700 + (int)rnd(500), 98, 6, 8000);
        }
        break;
    case FX_SKELETON_HURT:
        for (k = 0; k < 6; k++) { int at = k * 22 + (int)rnd(10); hiss(at, 25, 1, 6, 1, 2600, 2200, 40, 0, 22000); knock(at, 900, 98, 6, 9000); }
        break;
    case FX_SPIDER:                                /* a tiny chitter: Voxel X's spiders are bee sized */
        for (k = 0; k < 7; k++) knock(k * 24 + (int)rnd(10), 3200 + (int)rnd(1400), 95, 3, 18000);
        hiss(0, 170, 10, 0, 2, 5000, 5500, 40, 30, 3000);
        break;
    case FX_SPIDER_HURT:
        v.hz0 = 2600 * 16; v.hz1 = 3400 * 16; v.f1 = 3000; v.f2 = 4500; v.q = 30; v.breath = 30; v.wave = 2; v.att = 4;
        voice(0, 120, &v, 20000);
        break;
    case FX_SQUID_HURT:                            /* a wet blub */
        bubble(0, 180, 40, 24000);
        bubble(60, 260, 30, 18000);
        hiss(0, 200, 5, 50, 0, 700, 400, 100, 0, 7000);
        break;
    case FX_WOLF:                                  /* a short bark */
        v.hz0 = 380 * 16; v.hz1 = 260 * 16; v.f1 = 850; v.f2 = 1500; v.q = 25; v.breath = 45; v.att = 5; v.rel_pct = 60;
        voice(0, 160, &v, 28000);
        break;
    case FX_WOLF_HURT:                             /* a whine */
        v.hz0 = 900 * 16; v.hz1 = 640 * 16; v.f1 = 1000; v.f2 = 2000; v.q = 35; v.breath = 10; v.wave = 2; v.att = 15; v.vib = 7; v.vib_pct = 3;
        voice(0, 240, &v, 26000);
        break;
    case FX_SLIME:                                 /* a squelch */
        bubble(0, 140, 45, 22000);
        hiss(0, 200, 5, 45, 0, 900, 300, 70, 10, 14000);
        break;
    case FX_SLIME_HURT:
        bubble(0, 220, 35, 22000);
        hiss(0, 150, 3, 35, 0, 1200, 400, 70, 10, 14000);
        break;
    case FX_GHOST:                                 /* 1.9.8: a hollow moan that rises and falls away, and a colder one over it */
        v.hz0 = 230 * 16; v.hz1 = 330 * 16; v.f1 = 420; v.f2 = 900; v.q = 45; v.breath = 60; v.wave = 2; v.att = 220; v.vib = 4; v.vib_pct = 3; v.rel_pct = 10;
        voice(0, 520, &v, 24000);
        v.hz0 = 330 * 16; v.hz1 = 205 * 16; v.att = 40; v.rel_pct = 60;
        voice(470, 480, &v, 24000);
        v.hz0 = 500 * 16; v.hz1 = 415 * 16; v.f1 = 1000; v.f2 = 1900; v.breath = 80; v.att = 260; v.rel_pct = 50;
        voice(180, 640, &v, 9000);
        break;
    case FX_GHOST_HURT:                            /* a gasp drawn inward */
        v.hz0 = 300 * 16; v.hz1 = 620 * 16; v.f1 = 700; v.f2 = 1700; v.q = 35; v.breath = 85; v.wave = 2; v.att = 110; v.vib = 11; v.vib_pct = 4; v.rel_pct = 20;
        voice(0, 300, &v, 26000);
        break;
    case FX_RAIDER:                                /* a dry growl inside a helmet, and a plate that shifts */
        v.hz0 = 74 * 16; v.hz1 = 60 * 16; v.f1 = 330; v.f2 = 720; v.q = 40; v.breath = 70; v.att = 60; v.am = 17; v.am_pct = 60; v.rel_pct = 45;
        voice(0, 540, &v, 27000);
        knock(90, 1250, 97, 5, 5000); knock(400, 980, 97, 6, 6000);
        break;
    default:                                       /* raider hurt: a cough of ash and a clank */
        v.hz0 = 118 * 16; v.hz1 = 82 * 16; v.f1 = 520; v.f2 = 1050; v.q = 26; v.breath = 80; v.att = 6; v.am = 27; v.am_pct = 45;
        voice(0, 280, &v, 26000);
        knock(0, 1500, 98, 5, 9000); knock(35, 1130, 98, 6, 7000);
        break;
    }
}

static void make_fx(int f)
{
    static const int TOOL[4] = { 1830, 2710, 3690, 4610 };
    static const int HARP[4] = { 100, 38, 16, 6 }, BASS[4] = { 100, 45, 22, 0 };
    int k;
    Vox v;
    if (f < FX_BREAK) { make_step(f - FX_STEP, 0); return; }
    if (f < FX_HURT) { make_step(f - FX_BREAK, 1); return; }
    if (f >= FX_PIG && f <= FX_RAIDER_HURT) { make_creature(f); return; }
    memset(&v, 0, sizeof(v));
    switch (f) {
    case FX_HURT:                                  /* a thump and a short grunt */
        knock(0, 170, 60, 30, 20000);
        v.hz0 = 150 * 16; v.hz1 = 115 * 16; v.f1 = 620; v.f2 = 1100; v.q = 30; v.breath = 40; v.att = 6; v.rel_pct = 50;
        voice(0, 170, &v, 20000);
        break;
    case FX_EXPLODE:                               /* a crack, then a roar that darkens and rolls away */
        hiss(0, 40, 1, 12, 2, 2500, 2500, 70, 0, 30000);
        hiss(0, 1400, 6, 330, 0, 3200, 160, 80, 6, 32000);
        knock(0, 62, 70, 220, 22000);
        break;
    case FX_FUSE:                                  /* a spitting hiss */
        hiss(0, 700, 30, 0, 2, 3000, 4200, 70, 18, 20000);
        for (k = 0; k < 16; k++) knock((int)rnd(660), 1500 + (int)rnd(2500), 100, 3, 9000);
        break;
    case FX_FIRE:                                  /* a soft roar with pops */
        hiss(0, 500, 60, 0, 0, 500, 700, 90, 0, 9000);
        for (k = 0; k < 9; k++) {
            int at = (int)rnd(470);
            hiss(at, 18, 1, 4, 1, 1800 + (int)rnd(2000), 1500, 50, 0, 14000 + (int)rnd(12000));
        }
        break;
    case FX_LAVA:                                  /* a thick pop */
        bubble(0, 120, 25, 26000);
        hiss(0, 60, 1, 12, 1, 600, 300, 80, 0, 12000);
        break;
    case FX_FIZZ:                                  /* steam */
        hiss(0, 420, 10, 140, 2, 3500, 2500, 60, 10, 22000);
        for (k = 0; k < 8; k++) bubble((int)rnd(250), 900 + (int)rnd(900), 8, 7000);
        break;
    case FX_SPLASH:                                /* a rush of water and bubbles */
        hiss(0, 480, 5, 110, 1, 1700, 900, 90, 0, 26000);
        hiss(0, 200, 2, 50, 2, 3500, 3000, 80, 0, 10000);
        for (k = 0; k < 10; k++) bubble(30 + (int)rnd(330), 300 + (int)rnd(700), 15 + (int)rnd(15), 9000);
        break;
    case FX_SWIM:                                  /* a stroke through water */
        hiss(0, 300, 70, 70, 1, 600, 1200, 100, 0, 20000);
        for (k = 0; k < 4; k++) bubble(60 + (int)rnd(160), 400 + (int)rnd(400), 15, 7000);
        break;
    case FX_WATER:                                 /* pouring and gurgling */
        hiss(0, 420, 30, 0, 0, 900, 700, 100, 15, 12000);
        for (k = 0; k < 12; k++) bubble((int)rnd(380), 250 + (int)rnd(600), 12 + (int)rnd(14), 14000);
        break;
    case FX_RAIN: {                                /* steady rain; its ends are blended so it loops without a seam */
        int i, x = smp(60);
        hiss(0, 560, 0, 0, 0, 3600, 3600, 120, 0, 14000);
        hiss(0, 560, 0, 0, 2, 5000, 5000, 100, 0, 5000);
        for (k = 0; k < 70; k++) knock((int)rnd(550), 2500 + (int)rnd(3000), 100, 2, 3000 + (int)rnd(4000));
        N -= x;
        for (i = 0; i < x; i++) acc[i] = (int32_t)(((int64_t)acc[i] * i + (int64_t)acc[N + i] * (x - i)) / x);
        break;
    }
    case FX_THUNDER:                               /* a crack and a long rolling rumble */
        hiss(0, 60, 1, 18, 2, 1800, 1800, 70, 0, 26000);
        hiss(0, 2200, 30, 900, 0, 420, 90, 80, 0, 30000);
        for (k = 0; k < 5; k++) hiss(150 + (int)rnd(1500), 500, 120, 180, 0, 260, 120, 70, 0, 18000);
        break;
    case FX_DOOR_OPEN: {                           /* a creak, from stick and slip */
        Svf b;
        int i, i0 = smp(20), n = smp(300);
        uint32_t ph = 0;
        knock(0, 210, 95, 18, 14000);
        svf_init(&b, 1300, 30);
        for (i = 0; i < n && i0 + i < N; i++) {
            int32_t h = (95 + 50 * i / n + (int)rnd(14)) * 16, e = 15000 * (n - i) / n;
            if (i < smp(30)) e = e * i / (smp(30) + 1);
            acc[i0 + i] += (int32_t)((int64_t)svf_run(&b, saw(ph), 1) * e >> 15);
            ph += inc_of(h);
        }
        break;
    }
    case FX_DOOR_SHUT:                             /* a wooden bump */
        knock(0, 115, 90, 35, 24000);
        knock(0, 270, 95, 18, 12000);
        hiss(0, 90, 1, 20, 0, 900, 500, 80, 0, 14000);
        break;
    case FX_CLICK:                                 /* two quick ticks */
        knock(0, 2600, 100, 2, 26000);
        hiss(0, 6, 0, 2, 2, 4000, 4000, 60, 0, 12000);
        knock(14, 3100, 100, 2, 16000);
        break;
    case FX_PISTON:                                /* a rush of air and a thud */
        hiss(0, 170, 30, 0, 1, 400, 1800, 70, 0, 18000);
        knock(150, 120, 80, 25, 20000);
        hiss(150, 60, 1, 15, 0, 1000, 600, 80, 0, 10000);
        break;
    case FX_BOW: {                                 /* a string's twang and the arrow's rush */
        static const int TW[4] = { 100, 40, 25, 10 };
        int save = N;
        N = smp(220);
        pluck(196 * 16, 90, TW, 20000);
        N = save;
        hiss(10, 260, 40, 80, 1, 900, 2600, 80, 0, 14000);
        break;
    }
    case FX_WHOOSH:                                /* air past something thrown */
        hiss(0, 340, 120, 70, 1, 500, 2200, 90, 0, 26000);
        break;
    case FX_ARROW_HIT:                             /* a thunk and a short shiver */
        knock(0, 300, 85, 15, 22000);
        hiss(0, 50, 1, 10, 0, 1500, 800, 80, 0, 16000);
        v.hz0 = 640 * 16; v.hz1 = 600 * 16; v.f1 = 650; v.f2 = 1300; v.q = 40; v.wave = 2; v.att = 2; v.am = 40; v.am_pct = 90; v.rel_pct = 90;
        voice(10, 130, &v, 8000);
        break;
    case FX_EAT:                                   /* crunching */
        for (k = 0; k < 3; k++) hiss(k * 75 + (int)rnd(15), 60, 2, 16, 0, 1700 - k * 200, 900, 90, 30, 24000);
        break;
    case FX_POP:                                   /* a little upward blip */
        v.hz0 = 650 * 16; v.hz1 = 1300 * 16; v.f1 = 900; v.f2 = 1700; v.q = 60; v.wave = 2; v.att = 2; v.rel_pct = 70;
        voice(0, 55, &v, 26000);
        break;
    case FX_TOOL_BREAK:                            /* a metal snap */
        clang(0, TOOL, 4, 70, 22000);
        hiss(0, 40, 0, 10, 2, 4500, 4500, 50, 0, 20000);
        break;
    case FX_PORTAL: {                              /* a slow, wobbling, two-voice hum */
        Svf b;
        int i;
        uint32_t p1 = 0, p2 = 0, lf = 0;
        svf_init(&b, 500, 40);
        for (i = 0; i < N; i++) {
            int32_t e = 20000;
            if (i < N / 4) e = e * i / (N / 4);
            if (i > N * 3 / 4) e = e * (N - i) / (N / 4 + 1);
            if ((i & 15) == 0) svf_hz(&b, 420 + SINE(lf) * 260 / 32768);
            acc[i] += (int32_t)((int64_t)svf_run(&b, (saw(p1) + saw(p2)) / 2 + noise() / 8, 0) * e >> 15);
            p1 += inc_of(87 * 16); p2 += inc_of(88 * 16 + 9); lf += inc_of(3 * 16);
        }
        break;
    }
    case FX_PORTAL_GO:                             /* rising through */
        hiss(0, 1100, 500, 0, 1, 200, 2600, 50, 0, 22000);
        hiss(0, 1100, 200, 300, 0, 300, 900, 60, 0, 12000);
        break;
    case FX_RUMBLE:                                /* wheels on rails, and the joints */
        hiss(0, 420, 30, 0, 0, 260, 220, 80, 0, 22000);
        knock(60, 900, 100, 6, 12000);
        knock(260, 850, 100, 6, 12000);
        break;
    case FX_DRIP:                                  /* 1.6.4: a drop falling into a pool: a tick, then a bright plink that falls */
        knock(0, 3800, 70, 2, 9000);
        bubble(6, 1700, 30, 20000);
        bubble(70, 2300, 12, 5000);
        break;
    case FX_AMB_WIND: case FX_AMB_WAVES: case FX_AMB_CAVE: {   /* 1.7.6: soft noise loops, their ends blended */
        int i, x = smp(120);
        if (f == FX_AMB_WIND) { hiss(0, 1000, 300, 0, 0, 260, 520, 70, 0, 12000); hiss(0, 1000, 500, 0, 1, 700, 380, 40, 0, 5000); }
        else if (f == FX_AMB_WAVES) { hiss(0, 1000, 450, 300, 0, 900, 500, 60, 0, 14000); hiss(80, 700, 200, 250, 2, 1500, 1500, 60, 0, 3000); }
        else { hiss(0, 1000, 0, 0, 1, 140, 160, 120, 0, 10000); hiss(0, 1000, 0, 0, 0, 90, 90, 80, 0, 6000); }
        N -= x;
        for (i = 0; i < x; i++) acc[i] = (int32_t)(((int64_t)acc[i] * i + (int64_t)acc[N + i] * (x - i)) / x);
        break;
    }
    case FX_AMB_BIRDS: {                           /* 1.7.6: two or three chirps rising and falling, room to breathe */
        int c, i;
        for (c = 0; c < 3; c++) {
            int at = smp(30 + c * 140 + (int)rnd(40)), len = smp(50 + (int)rnd(40)), hz0 = 2600 + (int)rnd(900), hz1 = hz0 + 900 - (int)rnd(1800);
            uint32_t ph = 0;
            for (i = 0; i < len && at + i < N; i++) {
                int32_t env = i < len / 4 ? i * 4096 / (len / 4) : (len - i) * 4096 / (len - len / 4), hz = hz0 + (hz1 - hz0) * i / len;
                ph += inc_of(hz * 16);
                acc[at + i] += SIN[ph >> 22] * env / 4096 * 8000 / 32768 * ((i / (len / 6 + 1)) & 1 ? 1 : 2);
            }
        }
        break;
    }
    case FX_AMB_CRICKETS: {                        /* 1.7.6: bursts of quick high pulses */
        int i;
        uint32_t ph = 0;
        for (i = 0; i < N; i++) {
            int t = i * 1000 / R, burst = t % 250 < 90, pulse = (t % 20) < 9;
            ph += inc_of(4300 * 16);
            if (burst && pulse) acc[i] += SIN[ph >> 22] / 6;
        }
        break;
    }
    case FX_AMB_FROGS: {                           /* 1.7.6: a croak or two, low and throaty */
        int c;
        for (c = 0; c < 2; c++) {
            int at = 60 + c * 420 + (int)rnd(120), k2;
            for (k2 = 0; k2 < 7; k2++) bubble(at + k2 * 22, 160 + (int)rnd(40), 18, 9000);
        }
        break;
    }
    case FX_DEEP:                                  /* 1.6.4: far under the ground: a slow low roll, with now and then a pop */
        hiss(0, 2400, 700, 700, 0, 90, 60, 120, 0, 24000);
        hiss(200, 1800, 400, 500, 0, 160, 110, 90, 0, 10000);
        for (k = 0; k < 3; k++) bubble(400 + (int)rnd(1500), 120 + (int)rnd(60), 40, 9000);
        break;
    case FX_FLINT:                                 /* a scrape and sparks */
        hiss(0, 60, 2, 20, 2, 3200, 4500, 60, 20, 24000);
        for (k = 0; k < 4; k++) knock(20 + (int)rnd(90), 3300 + (int)rnd(1800), 100, 3, 9000);
        break;
    case FX_HARP:                                  /* plucked, F#4 at 1.0 as the note block's middle note */
        pluck(370 * 16, 380, HARP, 24000);
        break;
    case FX_BASS:                                  /* plucked low, two octaves down */
        pluck(925 * 16 / 10, 260, BASS, 26000);
        break;
    case FX_BASSDRUM:                              /* a deep falling thump */
        knock(0, 150, 36, 70, 30000);
        hiss(0, 15, 0, 4, 0, 900, 900, 80, 0, 9000);
        break;
    case FX_SNARE:                                 /* a crack and a rattle */
        hiss(0, 220, 1, 55, 2, 2500, 2500, 70, 0, 22000);
        knock(0, 210, 90, 20, 14000);
        break;
    default:                                       /* sticks: a hard, short, hollow tick */
        knock(0, 2050, 100, 9, 22000);
        knock(0, 3350, 100, 6, 12000);
        break;
    }
}

/* every effect, made once: rate and length from the tables, loudness to a common peak */
static void make_all(void)
{
    uint32_t total = 0, most = 0;
    int f, i;
    for (i = 0; i < 1024; i++) SIN[i] = (int16_t)(fx_sin((uint16_t)(i * 64)) * 8 - (fx_sin((uint16_t)(i * 64)) >= 4096));
    for (f = 0; f < FX_COUNT; f++) {
        fx[f].rate = FX_RATE[f];
        fx[f].len = FX_RATE[f] * FX_MS[f] / 1000u;
        total += fx[f].len;
        if (fx[f].len > most) most = fx[f].len;
    }
    fx_mem = (int16_t *)malloc(total * 2 + 4);
    acc = (int32_t *)malloc(most * 4 + 4);
    if (!fx_mem || !acc) {
        free(fx_mem); free(acc);
        fx_mem = NULL; acc = NULL;
        memset(fx, 0, sizeof(fx));
        return;
    }
    fx_bytes = total * 2;
    total = 0;
    for (f = 0; f < FX_COUNT; f++) {
        int32_t peak = 1;
        int64_t gain;
        R = (int)fx[f].rate;
        N = (int)fx[f].len;
        inc_k = (1u << 28) / (uint32_t)R;
        nseed = (0x9E3779B9u ^ (uint32_t)f * 0x85EBCA77u) | 1u;
        memset(acc, 0, (size_t)N * 4);
        make_fx(f);
        fx[f].len = (uint32_t)N;                   /* the rain loop comes out a little shorter */
        for (i = 0; i < N; i++) {
            int32_t a = acc[i] < 0 ? -acc[i] : acc[i];
            if (a > peak) peak = a;
        }
        gain = ((int64_t)26000 << 16) / peak;      /* each to the same peak; the play tables set how loud */
        fx[f].pcm = fx_mem + total;
        for (i = 0; i < N; i++) {
            int32_t s = (int32_t)(((int64_t)acc[i] * gain) >> 16);
            if (N - i < 32 && f != FX_RAIN) s = s * (N - i) / 32;   /* no click at the end */
            fx[f].pcm[i] = (int16_t)(s > 32767 ? 32767 : s < -32767 ? -32767 : s);
        }
        total += (uint32_t)N;
    }
    free(acc);
    acc = NULL;
}

/* ---------------------------------------------------------------- the mixer */
#define NVOICE 16
typedef struct { const int16_t *pcm; uint32_t len, pos, step; int32_t vol; int on, loop; } Voice;
static Voice voices[NVOICE], rain;
/* 1.7.6: the surroundings: six loops, each at a level the app asks for, the two loudest playing; birds and frogs come
 * and go at random so their loops never sound like loops */
#define AMB_N 6
static Voice amb[AMB_N];
static int amb_want[AMB_N], amb_now[AMB_N], amb_gap[AMB_N], vol_amb = 80;
void sound_surroundings(const uint8_t lvl[6])
{
    int i, a = -1, b = -1;
    for (i = 0; i < AMB_N; i++) {                   /* the two loudest */
        if (a < 0 || lvl[i] > lvl[a]) { b = a; a = i; }
        else if (b < 0 || lvl[i] > lvl[b]) b = i;
    }
    for (i = 0; i < AMB_N; i++) amb_want[i] = (i == a || i == b) ? (lvl[i] > 100 ? 100 : lvl[i]) : 0;
}
void sound_set_surroundings(int v) { vol_amb = v < 0 ? 0 : v > 100 ? 100 : v; }
int sound_surroundings_on(void) { int i, n = 0; for (i = 0; i < AMB_N; i++) n += amb_want[i] > 0; return n; }
static int out_rate, inited;
static int vol_master = 100, vol_music = 70, vol_fx = 100;
static fx32 lis_x, lis_y, lis_z;
static uint32_t mseed = 0x2545F491u;
static uint32_t mrand(void) { mseed ^= mseed << 13; mseed ^= mseed >> 17; mseed ^= mseed << 5; return mseed; }

void sound_set_volume(int master, int music, int effects)
{
    vol_master = master < 0 ? 0 : master > 100 ? 100 : master;
    vol_music = music < 0 ? 0 : music > 100 ? 100 : music;
    vol_fx = effects < 0 ? 0 : effects > 100 ? 100 : effects;
}

void sound_listen(fx32 x, fx32 y, fx32 z) { lis_x = x; lis_y = y; lis_z = z; }

/* start an effect: vol 256 = full, pitch Q16 (65536 = as made) */
static void play(int f, int32_t vol, uint32_t pitch)
{
    Voice *v = NULL;
    int i;
    if (!inited || f < 0 || f >= FX_COUNT || !fx[f].len || vol <= 0) return;
    for (i = 0; i < NVOICE; i++) if (!voices[i].on) { v = &voices[i]; break; }
    if (!v) {                                      /* all busy: the quietest makes way, if this is louder */
        v = &voices[0];
        for (i = 1; i < NVOICE; i++) if (voices[i].vol < v->vol) v = &voices[i];
        if (v->vol > vol) return;
    }
    v->pcm = fx[f].pcm;
    v->len = fx[f].len;
    v->pos = 0;
    v->step = (uint32_t)(((uint64_t)fx[f].rate * pitch) / (uint32_t)out_rate);
    v->vol = vol > 512 ? 512 : vol;
    v->loop = 0;
    v->on = 1;
}

static uint32_t isqrt(uint64_t v)
{
    uint64_t r = 0, b = (uint64_t)1 << 62;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return (uint32_t)r;
}

/* how loud something at the middle of block x,y,z is here, from 256 at the ear to 0 at `range` blocks */
static int32_t near(int32_t x, int32_t y, int32_t z, int range)
{
    int64_t dx = ((int64_t)FXI(x) + 2048 - lis_x) >> 8, dy = ((int64_t)FXI(y) + 2048 - lis_y) >> 8, dz = ((int64_t)FXI(z) + 2048 - lis_z) >> 8;
    uint32_t d = isqrt((uint64_t)(dx * dx + dy * dy + dz * dz));   /* 1/16 blocks */
    if (d >= (uint32_t)range * 16) return 0;
    return (int32_t)(256 - d * 256 / ((uint32_t)range * 16));
}

/* a pitch near 1.0: spread in 1/100ths either way */
static uint32_t vary(int lo_pct, int hi_pct)
{
    return (uint32_t)(65536 * lo_pct / 100 + (int)(mrand() % (uint32_t)(65536 * (hi_pct - lo_pct) / 100 + 1)));
}

static const uint32_t NOTE_STEP[NOTE_PITCHES] = {
    32768, 34716, 36781, 38968, 41285, 43740, 46341, 49097, 52016, 55109, 58386, 61858, 65536,
    69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715, 131072 };
static const int8_t MOB_IDLE[MOB_PIGMAN + 1] = { FX_PIG, FX_COW, FX_SHEEP, FX_CHICKEN, FX_ZOMBIE, FX_SKELETON, -1, FX_SPIDER,
                                                 -1, FX_WOLF, FX_SLIME, FX_GHOST, FX_RAIDER };
static const int8_t MOB_PAIN[MOB_PIGMAN + 1] = { FX_PIG_HURT, FX_COW_HURT, FX_SHEEP_HURT, FX_CHICKEN_HURT, FX_ZOMBIE_HURT,
                                                 FX_SKELETON_HURT, -1, FX_SPIDER_HURT, FX_SQUID_HURT, FX_WOLF_HURT,
                                                 FX_SLIME_HURT, FX_GHOST_HURT, FX_RAIDER_HURT };

/* what a sound event plays: the effect, its loudness (256 full), pitch range and how far it carries */
typedef struct { int f, vol, lo, hi, range; } Play;
static Play play_of(int id, int arg)
{
    Play p;
    int m = (arg & 15) < MAT_COUNT ? arg & 15 : MAT_STONE, k = arg <= MOB_PIGMAN ? arg : arg == MOB_STAG ? MOB_COW : arg == MOB_VAMPIRE ? MOB_ZOMBIE : arg == MOB_BAT ? MOB_CHICKEN : arg == MOB_FROST ? MOB_SLIME : MOB_PIG;   /* 1.7.6: the Stag lows; 1.8.3: a Vampire hurts and dies as a zombie; 1.8.4: a bat chirps, a Frost Construct squelches */
    int wood = m == MAT_WOOD && (arg >> 4) < WOOD_N ? arg >> 4 : WOOD_OAK;   /* 1.5 sweep: each wood's own knock */
    p.f = -1; p.vol = 200; p.lo = 92; p.hi = 108; p.range = 16;
    switch (id) {
    case SND_STEP:   p.f = FX_STEP + m; p.vol = 70; break;
    case SND_DIG:    p.f = FX_STEP + m; p.vol = 55; p.lo = 48; p.hi = 56;
        if (arg == SND_DIG_WRONG) { p.f = FX_STEP + MAT_METAL; p.vol = 80; p.lo = 128; p.hi = 140; }   /* 1.9.8: the tool glances off with a clink */
        break;
    case SND_BREAK:  p.f = FX_BREAK + m; p.vol = 210; p.lo = 76; p.hi = 88; break;
    case SND_PLACE:  p.f = FX_BREAK + m; p.vol = 170; p.lo = 72; p.hi = 84; break;
    case SND_HURT:   p.f = FX_HURT; p.vol = 220; p.lo = 90; p.hi = 110; break;
    case SND_MOB_IDLE:  p.f = MOB_IDLE[k]; p.vol = k == MOB_SPIDER ? 50 : 190; p.lo = 85; p.hi = 115; if (k == MOB_GHAST) { p.vol = 100; p.lo = 62; p.hi = 74; p.range = 24; } break;
    case SND_MOB_HURT:  p.f = MOB_PAIN[k]; p.vol = k == MOB_SPIDER ? 70 : 210; p.lo = 85; p.hi = 115; break;
    case SND_MOB_DEATH: p.f = MOB_PAIN[k]; p.vol = k == MOB_SPIDER ? 70 : 220; p.lo = 68; p.hi = 80; break;
    case SND_EXPLODE: p.f = FX_EXPLODE; p.vol = arg ? 170 : 256; p.lo = arg ? 120 : 85; p.hi = arg ? 135 : 105; p.range = 32; break;
    case SND_FUSE:   p.f = FX_FUSE; p.vol = 150; p.lo = 95; p.hi = 105; break;
    case SND_FIRE:   p.f = FX_FIRE; p.vol = 110; p.lo = 75; p.hi = 125; break;
    case SND_LAVA:   p.f = FX_LAVA; p.vol = 110; p.lo = 80; p.hi = 130; break;
    case SND_FIZZ:   p.f = FX_FIZZ; p.vol = 130; p.lo = 80; p.hi = 120; break;
    case SND_SPLASH: p.f = FX_SPLASH; p.vol = arg ? 80 : 200; p.lo = arg ? 135 : 90; p.hi = arg ? 155 : 110; break;
    case SND_SWIM:   p.f = FX_SWIM; p.vol = 100; p.lo = 80; p.hi = 120; break;
    case SND_WATER:  p.f = FX_WATER; p.vol = arg ? 55 : 160; p.lo = 85; p.hi = 115; if (arg) p.range = 12; break;
    case SND_THUNDER: p.f = FX_THUNDER; p.vol = 256; p.lo = 85; p.hi = 110; p.range = 0; break;   /* heard everywhere */
    case SND_DOOR:   p.f = arg ? FX_DOOR_SHUT : FX_DOOR_OPEN; p.vol = 170; p.lo = 90; p.hi = 110; break;
    case SND_CHEST:  p.f = arg ? FX_DOOR_SHUT : FX_DOOR_OPEN; p.vol = 150; p.lo = arg ? 78 : 66; p.hi = arg ? 86 : 74; break;
    case SND_CLICK:  p.f = FX_CLICK; p.vol = 130; p.lo = arg ? 82 : 100; p.hi = arg ? 86 : 104; break;
    case SND_PLATE:  p.f = FX_CLICK; p.vol = 100; p.lo = arg ? 56 : 66; p.hi = arg ? 60 : 70; break;
    case SND_PISTON: p.f = FX_PISTON; p.vol = 150; p.lo = arg ? 80 : 95; p.hi = arg ? 90 : 105; break;
    case SND_BOW:    p.f = arg ? FX_WHOOSH : FX_BOW; p.vol = arg ? 110 : 170; p.lo = arg ? 120 : 90; p.hi = arg ? 140 : 110; break;
    case SND_ARROW_HIT: p.f = FX_ARROW_HIT; p.vol = arg ? 80 : 150; p.lo = arg ? 140 : 90; p.hi = arg ? 160 : 110; break;
    case SND_EAT:    p.f = FX_EAT; p.vol = 150; p.lo = 85; p.hi = 115; break;
    case SND_POP:    p.f = FX_POP; p.vol = arg ? 230 : 100; p.lo = arg ? 48 : 85; p.hi = arg ? 56 : 135; break;   /* 1: a cocoa pod (2.0), deep and hollow */
    case SND_TOOL_BREAK: p.f = FX_TOOL_BREAK; p.vol = 200; p.lo = 90; p.hi = 105; break;
    case SND_PORTAL: p.f = FX_PORTAL; p.vol = arg ? 150 : 80; p.lo = arg ? 70 : 85; p.hi = arg ? 75 : 115; break;
    case SND_PORTAL_GO: p.f = FX_PORTAL_GO; p.vol = 190; break;
    case SND_MINECART: p.f = FX_RUMBLE; p.vol = 55 + (arg & 3) * 35; p.lo = 80 + (arg & 3) * 10; p.hi = p.lo + 6; break;
    case SND_BOAT:   p.f = FX_SWIM; p.vol = 80; p.lo = 65; p.hi = 80; break;
    case SND_DISPENSE: p.f = FX_CLICK; p.vol = 130; p.lo = arg ? 118 : 98; p.hi = arg ? 122 : 102; break;
    case SND_FLINT:  p.f = FX_FLINT; p.vol = 140; p.lo = 90; p.hi = 115; break;
    case SND_FIREBALL:                             /* 1.9.8: a soul flame: let go, the wail before it, or going out */
        p.f = arg == 1 ? FX_GHOST : arg == 2 ? FX_FIZZ : FX_WHOOSH; p.vol = arg == 1 ? 230 : arg == 2 ? 120 : 170;
        p.lo = arg == 1 ? 104 : arg == 2 ? 60 : 78; p.hi = arg == 1 ? 116 : arg == 2 ? 70 : 88; p.range = 32;
        break;
    case SND_NOTE: {                               /* Beta: the block under it picks the instrument; heard far */
        static const int8_t INSTR[5] = { FX_HARP, FX_BASSDRUM, FX_SNARE, FX_STICKS, FX_BASS };
        int ins = arg >> 5;
        p.f = INSTR[ins < 5 ? ins : 0]; p.vol = 220; p.lo = p.hi = 0; p.range = 48;
        break;
    }
    default: break;                                /* SND_DISC: the director's */
    }
    if (wood != WOOD_OAK && id >= SND_STEP && id <= SND_PLACE) {   /* steps, digging, breaking and placing */
        p.lo = p.lo * WOODS[wood].pitch / 128; p.hi = p.hi * WOODS[wood].pitch / 128;
    }
    return p;
}

int sound_fx_of(int id, int arg) { return play_of(id, arg).f; }
const char *sound_fx_name(int f) { return f >= 0 && f < FX_COUNT ? FX_NAME[f] : "none"; }
int sound_fx_count(void) { return FX_COUNT; }
const int16_t *sound_fx_pcm(int f, uint32_t *len, uint32_t *rate)
{
    if (f < 0 || f >= FX_COUNT) return NULL;
    if (len) *len = fx[f].len;
    if (rate) *rate = fx[f].rate;
    return fx[f].pcm;
}
uint32_t sound_fx_bytes(void) { return fx_bytes; }
int sound_voices(void) { int i, n = 0; for (i = 0; i < NVOICE; i++) n += voices[i].on; return n; }

/* ---------------------------------------------------------------- music: the director */
#define FADE_S 1                                   /* a song cut off fades over this many seconds */
static SongState bg, disc;
static int bg_on, bg_fade, disc_on, disc_which = -1;
static int32_t disc_x, disc_y, disc_z;
static int where = SM_QUIET, w_nether, w_night, w_creative;
static uint32_t gap;                               /* samples before the next song */
static int rain_lvl;

static void bg_stop(void) { if (bg_on && !bg_fade) bg_fade = out_rate * FADE_S; }

void sound_music(int to, int nether, int night, int creative)
{
    w_nether = nether; w_night = night; w_creative = creative;
    if (to == where) return;
    where = to;
    bg_stop();
    disc_on = 0;
    if (!out_rate) return;
    /* Beta keeps long quiet stretches between songs; the first in a world comes after half a minute or so */
    gap = to == SM_TITLE ? (uint32_t)out_rate : (uint32_t)out_rate * (25 + mrand() % 50);
}

void sound_rain(int level) { rain_lvl = level < 0 ? 0 : level > 100 ? 100 : level; }

int sound_disc(int32_t *x, int32_t *y, int32_t *z)
{
    if (!disc_on) return 0;
    *x = disc_x; *y = disc_y; *z = disc_z;
    return 1;
}
void sound_disc_stop(void) { disc_on = 0; }

void sound_click(void) { if (inited) play(FX_CLICK, 70, 52000); }

/* 1.6.4: the caves' own sounds, which the app picks (they are not part of the game): a drip, or the deep rumble */
void sound_cave(int deep, int32_t x, int32_t y, int32_t z)
{
    int32_t v = near(x, y, z, deep ? 24 : 16);
    if (v) play(deep ? FX_DEEP : FX_DRIP, (deep ? 150 : 110) * v / 256, vary(deep ? 90 : 85, deep ? 108 : 118));
}

void sound_events(const SoundEv *e, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        Play p;
        int32_t v;
        if (e[i].id == SND_DISC) {                 /* the jukebox: one disc plays at a time, the latest */
            if (e[i].arg == SND_DISC_STOP) {
                if (disc_on && disc_x == e[i].x && disc_y == e[i].y && disc_z == e[i].z) disc_on = 0;
            } else if (out_rate) {
                disc_x = e[i].x; disc_y = e[i].y; disc_z = e[i].z;
                disc_which = e[i].arg ? SONG_DISC_CAT : SONG_DISC_13;
                song_start(&disc, disc_which, out_rate, 0xD15C0000u + (uint32_t)disc_which);   /* a disc plays the same each time */
                disc_on = 1;
            }
            continue;
        }
        p = play_of(e[i].id, e[i].arg);
        if (p.f < 0) continue;
        if (!p.range) v = 256 - (256 - 120) * (256 - near(e[i].x, e[i].y, e[i].z, 160)) / 256;   /* thunder: far is quieter */
        else v = near(e[i].x, e[i].y, e[i].z, p.range);
        if (!v) continue;
        play(p.f, p.vol * v / 256, e[i].id == SND_NOTE ? NOTE_STEP[(e[i].arg & 31) < NOTE_PITCHES ? (e[i].arg & 31) : 12]
                                                       : vary(p.lo, p.hi));
    }
}

void sound_init(int rate)
{
    int k;
    out_rate = rate > 0 ? rate : 16384;
    if (!fx_mem) make_all();
    memset(voices, 0, sizeof(voices));
    memset(&rain, 0, sizeof(rain));
    if (fx[FX_RAIN].len) {
        rain.pcm = fx[FX_RAIN].pcm; rain.len = fx[FX_RAIN].len;
        rain.step = (uint32_t)(((uint64_t)fx[FX_RAIN].rate << 16) / (uint32_t)out_rate);
        rain.loop = 1; rain.on = 1;
    }
    for (k = 0; k < AMB_N; k++) {                   /* 1.7.6 */
        Fx *e = &fx[FX_AMB_WIND + k];
        memset(&amb[k], 0, sizeof(amb[k]));
        amb_now[k] = amb_want[k] = 0; amb_gap[k] = 0;
        if (!e->len) continue;
        amb[k].pcm = e->pcm; amb[k].len = e->len;
        amb[k].step = (uint32_t)(((uint64_t)e->rate << 16) / (uint32_t)out_rate);
        amb[k].loop = 1; amb[k].on = 1;
    }
    bg_on = disc_on = 0;
    gap = (uint32_t)out_rate;
    inited = fx_mem != NULL;
}

/* one voice into the sum: linear between samples, vol Q8 */
static void mix_voice(Voice *v, int32_t *sum, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        uint32_t k = v->pos >> 16;
        int32_t s0, s1;
        if (k + 1 >= v->len) {
            if (!v->loop) { v->on = 0; return; }
            v->pos -= (v->len - 1) << 16;
            k = v->pos >> 16;
        }
        s0 = v->pcm[k]; s1 = v->pcm[k + 1];
        sum[i] += (s0 + (((s1 - s0) * (int32_t)((v->pos >> 4) & 0xFFF)) >> 12)) * v->vol;
        v->pos += v->step;
    }
}

#define CHUNK 256
void sound_mix(int16_t *out, int frames)
{
    static int32_t sum[CHUNK];
    static int16_t mus[CHUNK];
    /* 0.9.1: the gains once per call, so no division runs per sample (the DSi's CPU has no divider) */
    int32_t fxg = vol_master * vol_fx * 65536 / (256 * 10000);    /* Q16, applied to the Q8 voice sum */
    int32_t mug = vol_master * vol_music * 4096 / 10000;           /* Q12 */
    while (frames > 0) {
        int n = frames < CHUNK ? frames : CHUNK, i, j;
        memset(sum, 0, sizeof(sum));
        if (inited) {
            int any = 0;
            for (j = 0; j < NVOICE; j++) if (voices[j].on) { mix_voice(&voices[j], sum, n); any = 1; }
            if (rain_lvl && rain.on) { rain.vol = rain_lvl * 110 / 100; mix_voice(&rain, sum, n); any = 1; }
            for (j = 0; j < AMB_N; j++) {           /* 1.7.6: the surroundings, under the effects' slider and their own */
                int gated = j == 1 || j == 3;       /* birds, frogs */
                amb_now[j] += (amb_want[j] - amb_now[j] + (amb_want[j] > amb_now[j] ? 7 : -7)) / 8;   /* a smooth fade */
                if (!amb_now[j] || !amb[j].on || !vol_amb) continue;
                if (gated) {                        /* a pass, then a quiet spell of a second to three */
                    if (amb_gap[j] > 0) { amb_gap[j] -= n; continue; }
                    if (amb[j].pos + (uint32_t)n * amb[j].step >= (amb[j].len - 1) << 16) {
                        amb[j].pos = 0;
                        amb[j].step = (uint32_t)(((uint64_t)fx[FX_AMB_WIND + j].rate << 16) / (uint32_t)out_rate) * vary(90, 112) >> 16;
                        amb_gap[j] = out_rate * (10 + (int)(mrand() % 20)) / 10;
                    }
                }
                amb[j].vol = amb_now[j] * vol_amb / 100 * 60 / 100;
                mix_voice(&amb[j], sum, n);
                any = 1;
            }
            /* 0.9.4: the same (sum * fxg) >> 16 without a 64-bit multiply (a library call a sample on the DSi):
             * fxg is 0..256, so with sum = hi * 65536 + lo (lo 0..65535) it is hi * fxg + (lo * fxg >> 16) exactly;
             * and with no effect playing the sum is all 0 and stays 0 */
            if (any) for (i = 0; i < n; i++) sum[i] = (sum[i] >> 16) * fxg + (int32_t)(((uint32_t)sum[i] & 0xFFFFu) * (uint32_t)fxg >> 16);
            /* music: a jukebox's disc holds the background song where it is until it ends or stops */
            if (disc_on) {
                int got = song_render(&disc, mus, n);
                int32_t g = mug * near(disc_x, disc_y, disc_z, 64) >> 8;
                for (i = 0; i < got; i++) sum[i] += mus[i] * g >> 12;
                if (got < n) disc_on = 0;
            } else if (bg_on) {
                int got = song_render(&bg, mus, n);
                int32_t g = mug;
                if (bg_fade) {                     /* fading out: one step per chunk is smooth enough */
                    g = (int32_t)((int64_t)mug * bg_fade / (out_rate * FADE_S));
                    bg_fade -= n;
                    if (bg_fade <= 0) { bg_fade = 0; bg_on = 0; got = 0; }
                }
                for (i = 0; i < got; i++) sum[i] += mus[i] * g >> 12;
                if (got < n && bg_on) {            /* it ended: quiet for a long while (Beta), or a short pause on the title */
                    bg_on = 0;
                    gap = where == SM_TITLE ? (uint32_t)out_rate * 12 : (uint32_t)out_rate * (120 + mrand() % 180);
                }
            } else if (where != SM_QUIET) {
                if (gap > (uint32_t)n) gap -= (uint32_t)n;
                else {
                    int song = where == SM_TITLE ? SONG_TITLE : song_pick(mrand(), w_nether, w_night, w_creative);
                    song_start(&bg, song, out_rate, mrand());
                    bg_on = 1; bg_fade = 0;
                }
            }
        }
        for (i = 0; i < n; i++) {                  /* a soft knee above 24000, then a hard stop */
            int32_t s = sum[i];
            if (s > 24000) s = 24000 + (s - 24000) / 4;
            else if (s < -24000) s = -24000 + (s + 24000) / 4;
            out[i] = (int16_t)(s > 32767 ? 32767 : s < -32767 ? -32767 : s);
        }
        out += n;
        frames -= n;
    }
}
