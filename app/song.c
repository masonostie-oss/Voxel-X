/* Voxel-X 0.9.1: the soundtrack. Every song is our own music, written here as note strings and played by a
 * small integer FM synth: six voices (two pads, bass, lead, arpeggio, echo), a table sine, envelopes and a
 * one-pole low-pass. A seed varies the ornaments, arpeggios, voicings and touch, so each play differs a
 * little while every song keeps its own tune. All working state lives in SongState.w; no globals change.
 * SPDX-License-Identifier: MIT */
#include "audio.h"
#include "ow_sintab.h"
#include <string.h>

/* ---- timbres: attack, decay (time constant) and release in ms; FM ratio in 16ths; FM depth */
enum { T_PAD, T_PADW, T_PIANO, T_BELL, T_GLASS, T_BASS, T_PLUCK, T_PLBASS, T_DRONE, T_PULSE, T_EERIE, T_FLUTE };
typedef struct { uint16_t atk, dec, rel; uint8_t ratio, depth; } Timbre;
static const Timbre TIMBRES[] = {
    {  700,  9000, 1600, 16, 14 },   /* T_PAD: soft swell */
    { 1100, 12000, 2200, 32, 12 },   /* T_PADW: warmer, organ-like */
    {    4,  1500,  350, 16, 70 },   /* T_PIANO: struck, brightness falls with the note */
    {    3,  2400,  700, 56, 45 },   /* T_BELL: 3.5 ratio, a little inharmonic */
    {    8,  3200,  900, 48, 30 },   /* T_GLASS: soft and glassy */
    {   20,  2600,  220, 16, 30 },   /* T_BASS: round */
    {    3,   280,  120, 32, 50 },   /* T_PLUCK: short and bright */
    {    4,   450,  100, 16, 60 },   /* T_PLBASS: bouncy bass */
    { 2200, 20000, 2800,  8, 40 },   /* T_DRONE: half-ratio, dark and slow */
    {   90,  1100,  700, 16, 50 },   /* T_PULSE: slow throbs */
    {  380,  4200, 1500, 23, 45 },   /* T_EERIE: 1.44 ratio, unsettled */
    {   70,  5000,  260, 16, 18 },   /* T_FLUTE: airy lead */
};

static const uint8_t MODES[][7] = {
    { 0, 2, 4, 5, 7, 9, 11 },   /* 0 ionian */
    { 0, 2, 3, 5, 7, 9, 10 },   /* 1 dorian */
    { 0, 1, 3, 5, 7, 8, 10 },   /* 2 phrygian */
    { 0, 2, 4, 6, 7, 9, 11 },   /* 3 lydian */
    { 0, 2, 4, 5, 7, 9, 10 },   /* 4 mixolydian */
    { 0, 2, 3, 5, 7, 8, 10 },   /* 5 aeolian */
    { 0, 2, 3, 5, 7, 8, 11 },   /* 6 harmonic minor */
    { 0, 1, 3, 6, 7, 8, 10 },   /* 7 our own: phrygian with a raised fourth */
};

/* A song. Notes are scale steps written as letters: 'h' is the tonic at `root`, 'i' the next step up,
 * 'o' the octave, 'g' the step below and so on; '-' holds, '.' rests. prog gives the chord root of each
 * bar ('1'..'7'). The form is a string of sections, each the whole progression unless noted:
 *   i  intro, first half of the progression: pads and bass       A B  phrase A or B, everything playing
 *   a b  the same phrase with seeded ornaments                   p  interlude: pads, bass, arpeggio
 *   q  pads, bass, arpeggio and a few seeded chord-tone notes      o  two-bar ending on the tonic (phrase C)
 * bassp and arpp hold one or more one-bar patterns split by '|'. Bass: r root, f fifth, t third, o octave.
 * Arpeggio: 0 root, 1 third, 2 fifth, 3 octave, 4 the third above. */
typedef struct {
    const char *name;
    uint8_t bpm, bar, root, mode;       /* bpm counts quarter notes; a step is an eighth; bar is steps per bar */
    int8_t pad, bass, arp;              /* centre of the pads, bass and arpeggio, in semitones from root */
    const char *prog, *form, *mel[3], *bassp, *arpp;
    uint8_t tim[4];                     /* timbres: pads, bass, lead (and echo), arpeggio */
    uint8_t vol[5];                     /* pads, bass, lead, arpeggio, echo */
    uint8_t master, lp, echo, echoup, colour, dens;
    /* master in 64ths; lp is the low-pass (256 open) at 16384 Hz; echo is the delay in steps (0 none), echoup
     * lifts it an octave; colour: pads play 0 the triad, 1 third, fifth and seventh, 2 third, fifth and ninth;
     * dens is the chance in 100 of a note on each beat in a q section */
} SongDef;

static const SongDef SONGS[SONG_COUNT] = {
    { "", 0, 8, 60, 0, 0, 0, 0, "1", "", { "", "", "" }, "", "", { 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0 },
    { "Title", 84, 8, 62, 0, -3, -24, 0, "14651425", "iABapBo",
      { "l--ml-j-k-m-o---q-o-m--ln---....l--ml-j-k-m-o-p-p--om-k-l-----..",
        "o--no-q-r-q-o-m-q---o-m-n-l-n-p-o--no-q-r-q-o-m-m-k-i-k-n---i---",
        "l--ml-j-h-------" },
      "r---f---|r-----o-", "0.2.3.2.|0...2.4.|..3...2.",
      { T_PAD, T_BASS, T_PIANO, T_BELL }, { 80, 110, 175, 70, 55 }, 72, 210, 3, 1, 2, 20 },
    { "Day 1", 70, 8, 65, 3, -5, -24, 0, "11226655", "iAqBpAo",
      { "j---l---o-------m---k---i-------q---o---m---.---n---p---l-------",
        "l-j-h---i-j-l---k-m-p---m-------o-m-j---h-j-m---n---l---i-------",
        "j---l---h-------" },
      "r-------", "3.......|....2...|2...4...",
      { T_PAD, T_BASS, T_PIANO, T_GLASS }, { 85, 100, 170, 70, 60 }, 72, 190, 3, 0, 1, 20 },
    { "Day 2", 92, 6, 63, 0, -3, -24, 0, "13416255", "iAApBaBAo",
      { "j-l-o-n---l-m-k-m-l-----m-o-q-p---m-n-p-n-l---..",
        "o---n-l---j-k-m-o-q-----o---m-k---i-g-i-l-i---..",
        "j---h-------" },
      "r-----", "0.2.3.|..2.4.|3.....",
      { T_PAD, T_BASS, T_BELL, T_GLASS }, { 80, 105, 165, 65, 50 }, 72, 200, 4, 1, 0, 20 },
    { "Day 3", 76, 8, 57, 0, -2, -12, 12, "14156425", "iAaBpAo",
      { "h-i-j---m---k---j-l-j-h-i-------j-m-o---m-k-m---k-i-f---g---e---",
        "l---o---q-o-m---l-j-l---n-------o-q-o---m-o-r---q-p-m---n---i---",
        "j-i-h-----------" },
      "r---f---|r-------", "0.2.3.4.|3.2.0...|..2...3.",
      { T_PADW, T_BASS, T_PIANO, T_PLUCK }, { 75, 105, 175, 60, 55 }, 72, 200, 3, 0, 1, 20 },
    { "Day 4", 75, 6, 67, 0, -5, -24, -12, "14146541", "iAApBqaBo",
      { "l--j--k--m--l-----o--m--q--o--p-n-l-m--k--j-----",
        "h-i-j-k-----j-k-l-m-----o--q--p--n--o--m--l-----",
        "j--i--h-----" },
      "r-----|r--f--", "3.....|..4...|2..3..",
      { T_PAD, T_BASS, T_BELL, T_PIANO }, { 85, 100, 160, 70, 50 }, 72, 190, 3, 1, 0, 20 },
    { "Night 1", 60, 8, 64, 5, -5, -24, 0, "11446655", "iAqBao",
      { "l-------j---....k-------m---....o---q---m-------n---l---i---....",
        "o---n-l-j-------m---o---r---....q---o---m---j---l---n---p-------",
        "l---j---h-------" },
      "r-------", "........|....3...|........|2.......",
      { T_PADW, T_BASS, T_PIANO, T_GLASS }, { 75, 95, 140, 45, 50 }, 72, 170, 4, 0, 1, 14 },
    { "Night 2", 64, 6, 62, 1, -3, -24, 12, "14147351", "iAqBqao",
      { "l---j-m-----h---j-k-----n---p-l-----n---i-h---..",
        "o-----r---m-q---o-p---m-p---r-q---n-p-----l---..",
        "j---h-------" },
      "r-----", "......|3.....|......",
      { T_PAD, T_BASS, T_GLASS, T_BELL }, { 80, 95, 150, 40, 50 }, 72, 170, 3, 1, 0, 14 },
    { "Ashlands 1", 56, 8, 52, 2, -5, -12, -12, "11221176", "iAqBo",
      { "h-------........i-------........j---h---........g-------f---....",
        "l---k---j-------k---i---m-------l-------........k-------j---....",
        "i---h-----------" },
      "r---r---|r-------", "0.......|........|0...0...",
      { T_DRONE, T_PULSE, T_EERIE, T_PULSE }, { 110, 130, 130, 70, 50 }, 72, 110, 4, 0, 0, 12 },
    { "Ashlands 2", 64, 8, 48, 6, 0, -12, 0, "11664455", "iAqBao",
      { "l-------k---j---j-------........m---k---h-------n-------i---....",
        "o-------q---o---o---m---j-------k---m---o-------n---l---n---....",
        "i---h-----------" },
      "r..r....|r.......", "........|2.......|........",
      { T_DRONE, T_PULSE, T_EERIE, T_BELL }, { 105, 130, 125, 55, 0 }, 72, 100, 0, 0, 0, 12 },
    { "Creative 1", 96, 8, 64, 0, -5, -24, 12, "12416245", "iAaBpBAo",
      { "o-l-j-l-m---k-i-k-m-o-r-q-------q-o-m-o-p---m---o-m-k-m-n---p---",
        "s---q---r-q-p---r---o---l-j-l-o-q---s---r-p-m---m-o-r---p-------",
        "o-l-j-h---------" },
      "r---f---|r-o-f---", "0.2.3.4.|3.4.2.3.|0.3.2.4.",
      { T_PADW, T_BASS, T_FLUTE, T_BELL }, { 75, 100, 165, 60, 50 }, 72, 220, 3, 1, 2, 20 },
    { "Disc: Dusk", 56, 10, 50, 7, 0, -12, 12, "11226644", "iAqBo",
      { "l-----j---....k-----i-------------m-l---o-----m---j---------k---i-----h---......",
        "s---------r---n-----p---------..o---m---q---------....o-----n---k-----i---......",
        "j-----h-------------" },
      "r---------|r----f----", "....3.....|..........|.4......2.",
      { T_DRONE, T_PULSE, T_EERIE, T_BELL }, { 100, 115, 140, 55, 55 }, 72, 150, 5, 1, 0, 30 },
    { "Disc: Lantern", 126, 8, 67, 4, -7, -24, -12, "17411745", "iAABaBpbAo",
      { "l.j.h.j.n.p.r-p.o.m.k.m.l---.jl.l.j.h.j.n.p.r.p.o.q.o.m.l-n-p-..",
        "o.o.n.o.p.r.p.n.m.k.m.o.q---o---s.q.o.q.r.p.n.p.m-o-q-o-p.n.l...",
        "l.j.h.j.h-------" },
      "r.ofr.o.|r.r.f.o.", "..2...2.|..1.2.1.|.2..2.2.",
      { T_PAD, T_PLBASS, T_PLUCK, T_PLUCK }, { 60, 140, 170, 75, 0 }, 72, 230, 0, 0, 0, 20 },
};

/* ---- the working state in SongState.w: six voices of six words, then the player */
enum { NV = 6, VW = 6 };            /* voice words: phase, increment, mod phase, envelope, rate, control */
enum { W_STEP = 36, W_LEFT, W_LPY, W_GAIN, W_GINC, W_SPS, W_CB, W_TOTAL, W_FADE, W_LPQ };
enum { V_PAD0, V_PAD1, V_BASS, V_LEAD, V_ARP, V_ECHO };
enum { M_OFF = -1, M_NONE = -2 };
#define ONE (1 << 24)
/* control word: stage (0 off, 1 attack, 2 decay, 3 release) | note << 2 | velocity << 9 */

static uint32_t mix32(uint32_t a)
{
    a ^= a >> 16; a *= 0x7feb352dU; a ^= a >> 15; a *= 0x846ca68bU; a ^= a >> 16;
    return a;
}
static uint32_t hv(const SongState *s, int step, uint32_t salt)
{
    return mix32(s->seed * 0x9E3779B1U ^ mix32((uint32_t)step * 0x85EBCA77U + salt * 0xC2B2AE35U + (uint32_t)s->song));
}

static int midi_of(const SongDef *d, int deg)
{
    int o = deg >= 0 ? deg / 7 : -((6 - deg) / 7);
    return d->root + 12 * o + MODES[d->mode][deg - 7 * o];
}
static int seclen(const SongDef *d, int c)
{
    int bars = (int)strlen(d->prog);
    return (c == 'i' ? bars / 2 : c == 'o' ? 2 : bars) * d->bar;
}
static int locate(const SongDef *d, int step, int *t)   /* the section a step falls in, and the step within it */
{
    const char *f;
    if (step < 0) return 0;
    for (f = d->form; *f; f++) {
        int n = seclen(d, *f);
        if (step < n) { *t = step; return *f; }
        step -= n;
    }
    return 0;
}
static int chord_of(const SongDef *d, int c, int t)
{
    return c == 'o' ? d->prog[0] - '1' : d->prog[t / d->bar] - '1';
}
static char pat_at(const char *p, int variant, int pos, int bar)
{
    int count = ((int)strlen(p) + 1) / (bar + 1);
    if (count < 1) return '.';
    return p[(variant % count) * (bar + 1) + pos];
}
static int is_note(int ch) { return ch >= 'a' && ch <= 'z'; }

static uint32_t note_inc(int n, int rate)
{
    static const uint32_t HZ[12] = {   /* MIDI 60..71 in Hz, 16.16 */
        17145893, 18165441, 19245614, 20390018, 21602472, 22887021,
        24247954, 25689813, 27217409, 28835840, 30550508, 32367136 };
    int o;
    uint32_t f;
    if (n < 12) n = 12;
    if (n > 120) n = 120;
    o = n / 12 - 5;
    f = o >= 0 ? HZ[n % 12] << o : HZ[n % 12] >> -o;
    return (uint32_t)(((uint64_t)f << 16) / (uint32_t)rate);
}
static int32_t rate_of(int32_t cb, int ms)    /* per-sample decay rate for a time constant, Q24 */
{
    int32_t c = cb * 1000 / (ms ? ms : 1);
    return c < 1 ? 1 : c > 65535 ? 65535 : c;
}
static int timbre_of(const SongDef *d, int v)
{
    return v <= V_PAD1 ? d->tim[0] : v == V_BASS ? d->tim[1] : v == V_ARP ? d->tim[3] : d->tim[2];
}

static void note_on(SongState *s, const SongDef *d, int v, int n, int vel)
{
    int32_t *w = s->w + v * VW;
    const Timbre *t = &TIMBRES[timbre_of(d, v)];
    int32_t peak, a;
    if (vel <= 0) return;
    if (vel > 255) vel = 255;
    if (n < 12) n = 12;
    if (n > 120) n = 120;
    peak = vel << 16;
    w[1] = (int32_t)note_inc(n, s->rate);
    if (w[3] >= peak) {
        w[4] = rate_of(s->w[W_CB], t->dec);
        w[5] = 2 | n << 2 | vel << 9;
    } else {
        a = (int32_t)t->atk * s->rate / 1000;
        a = (peak - w[3]) / (a > 0 ? a : 1);
        w[4] = a > 0 ? a : 1;
        w[5] = 1 | n << 2 | vel << 9;
    }
}
static void note_off(SongState *s, const SongDef *d, int v)
{
    int32_t *w = s->w + v * VW;
    int st = w[5] & 3;
    if (st == 1 || st == 2) {
        w[4] = rate_of(s->w[W_CB], TIMBRES[timbre_of(d, v)].rel);
        w[5] = (w[5] & ~3) | 3;
    }
}

/* the lead at a step: a note, M_OFF or M_NONE; *vel its touch */
static int mel_at(const SongState *s, const SongDef *d, int step, int *vel)
{
    static const uint8_t PICK[4] = { 0, 2, 4, 7 };
    uint32_t h = hv(s, step, 1);
    int t = 0, c = locate(d, step, &t), n, ch, varied;
    const char *m;
    *vel = d->vol[2] * (216 + (int)(h >> 26)) >> 8;
    if (!c) return M_NONE;
    if (c == 'q') {
        int deg;
        if (t % 2 || (int)(h % 100) >= d->dens) return M_NONE;
        deg = chord_of(d, c, t) + PICK[(h >> 8) & 3];
        if (deg > 9) deg -= 7;
        *vel = *vel * 3 / 4;
        return midi_of(d, deg);
    }
    if (c == 'i' || c == 'p') return t == 0 ? M_OFF : M_NONE;
    m = d->mel[c == 'o' ? 2 : (c | 32) - 'a'];
    n = (int)strlen(m);
    if (t >= n) return t == n ? M_OFF : M_NONE;
    varied = c == 'a' || c == 'b';
    ch = m[t];
    if (ch == '.') {      /* seeded: approach the next note from the step above */
        if (varied && t + 1 < n && is_note(m[t + 1]) && (h & 255) < 90) {
            *vel = *vel * 3 / 4;
            return midi_of(d, m[t + 1] - 'h' + 1);
        }
        return M_OFF;
    }
    if (ch == '-') {      /* seeded: a long note steps up a third halfway */
        if (varied && t > 0 && is_note(m[t - 1]) && t + 1 < n && m[t + 1] == '-' && (h & 255) < 56) {
            *vel = *vel * 4 / 5;
            return midi_of(d, m[t - 1] - 'h' + 2);
        }
        return M_NONE;
    }
    return is_note(ch) ? midi_of(d, ch - 'h') : M_NONE;
}

/* pads: the chord's tones, each voice moving to the nearest one (smooth voice leading) */
static void pads(SongState *s, const SongDef *d, int cd, uint32_t h)
{
    static const int8_t COL[3][3] = { { 0, 2, 4 }, { 2, 4, 6 }, { 2, 4, 8 } };
    int centre = d->root + d->pad, used = 0, v, k;
    for (v = 0; v < 2; v++) {
        int prev = (s->w[v * VW + 5] >> 2) & 127, best = -1, bn = 0;
        if (!prev) prev = centre + (v ? 4 : 0) + (int)((h >> (v * 4)) & 3) - 1;
        for (k = 0; k < 3; k++) {
            int pc, nn, dd;
            if (used >> k & 1) continue;
            pc = midi_of(d, cd + COL[d->colour][k]);
            dd = ((prev - pc) % 12 + 12) % 12;
            nn = dd <= 6 ? prev - dd : prev - dd + 12;
            while (nn > centre + 8) nn -= 12;
            while (nn < centre - 8) nn += 12;
            if (best < 0 || (nn > prev ? nn - prev : prev - nn) < (bn > prev ? bn - prev : prev - bn)) { best = k; bn = nn; }
        }
        used |= 1 << best;
        note_on(s, d, v, bn, d->vol[0] * (232 + (int)((h >> (8 + v * 8)) & 23)) >> 8);
    }
}

static void do_step(SongState *s, const SongDef *d, int st)
{
    int t = 0, c, cd, b, sb, n, vel, v, root;
    uint32_t h;
    char ch;
    if (st == s->w[W_TOTAL]) { for (v = 0; v < NV; v++) note_off(s, d, v); return; }
    if (st > s->w[W_TOTAL]) return;
    c = locate(d, st, &t);
    if (!c) return;
    h = hv(s, st, 2);
    cd = chord_of(d, c, t);
    b = t / d->bar;
    sb = t % d->bar;
    if (sb == 0) pads(s, d, cd, h);
    /* bass, around root + d->bass */
    n = midi_of(d, cd) - d->root;
    n = ((n % 12) + 12) % 12;
    root = d->root + d->bass + (n > 6 ? n - 12 : n);
    ch = pat_at(d->bassp, b, sb, d->bar);
    if (ch == '.') note_off(s, d, V_BASS);
    else if (ch != '-') {
        n = ch == 'f' ? midi_of(d, cd + 4) - midi_of(d, cd) : ch == 't' ? midi_of(d, cd + 2) - midi_of(d, cd)
          : ch == 'o' ? 12 : 0;
        note_on(s, d, V_BASS, root + n, d->vol[1] * (228 + (int)((h >> 20) & 27)) >> 8);
    }
    /* arpeggio, a seeded pattern for each bar */
    if (c != 'i') {
        static const uint8_t AT[5] = { 0, 2, 4, 7, 9 };
        ch = pat_at(d->arpp, (int)(hv(s, st - sb, 3) % 7), sb, d->bar);
        if (ch >= '0' && ch <= '4') {
            int base = cd >= 4 ? cd - 7 : cd;
            note_on(s, d, V_ARP, midi_of(d, base + AT[ch - '0']) + d->arp, d->vol[3] * (200 + (int)(h >> 26)) >> 8);
        }
    }
    /* the lead, and its echo a few steps behind */
    n = mel_at(s, d, st, &vel);
    if (n >= 0) note_on(s, d, V_LEAD, n, vel);
    else if (n == M_OFF) note_off(s, d, V_LEAD);
    if (d->echo && d->vol[4]) {
        n = mel_at(s, d, st - d->echo, &vel);
        if (n >= 0) note_on(s, d, V_ECHO, n + (d->echoup ? 12 : 0), vel * d->vol[4] / d->vol[2]);
        else if (n == M_OFF) note_off(s, d, V_ECHO);
    }
}

static void run_voice(int32_t *w, const Timbre *t, int32_t cb, int32_t *acc, int n)
{
    uint32_t ph = (uint32_t)w[0], inc = (uint32_t)w[1], mp = (uint32_t)w[2];
    uint32_t minc = (inc >> 4) * t->ratio, dq = t->depth;
    int32_t env = w[3], rate = w[4], ctl = w[5], stage = ctl & 3, peak = ((ctl >> 9) & 255) << 16;
    int i;
    for (i = 0; i < n; i++) {
        int32_t e = env >> 12;
        uint32_t off = (uint32_t)(SINTAB[mp >> 22] * e) * dq;
        acc[i] += (SINTAB[(ph + off) >> 22] * e) >> 12;
        ph += inc;
        mp += minc;
        if (stage == 1) {
            env += rate;
            if (env >= peak) { env = peak; stage = 2; rate = rate_of(cb, t->dec); }
        } else {
            env -= (int32_t)(((uint32_t)(env >> 8) * (uint32_t)rate) >> 16) + 1;
            if (env < 4096) { env = 0; stage = 0; break; }
        }
    }
    w[0] = (int32_t)ph; w[2] = (int32_t)mp; w[3] = env; w[4] = rate;
    w[5] = (ctl & ~3) | stage;
}

void song_start(SongState *s, int song, int rate, uint32_t seed)
{
    const SongDef *d;
    const char *f;
    int32_t total = 0, lpq;
    memset(s, 0, sizeof(*s));
    s->song = song;
    s->rate = rate;
    s->seed = seed;
    if (song <= SONG_NONE || song >= SONG_COUNT || rate < 4000) return;   /* len 0: nothing to play */
    d = &SONGS[song];
    for (f = d->form; *f; f++) total += seclen(d, *f);
    s->w[W_TOTAL] = total;
    s->w[W_SPS] = rate * 30 / d->bpm;               /* an eighth note */
    s->w[W_CB] = (int32_t)(((uint32_t)1 << 24) / (uint32_t)rate);
    s->w[W_GINC] = ONE / (rate / 3);                /* a third of a second fade in */
    lpq = (int32_t)d->lp * 16384 / rate;
    s->w[W_LPQ] = lpq > 256 ? 256 : lpq < 8 ? 8 : lpq;
    s->len = (uint32_t)(total * s->w[W_SPS] + 4 * rate);   /* four seconds for the last notes to ring */
    s->w[W_FADE] = (int32_t)(s->len - 7 * (uint32_t)rate);
}

int song_render(SongState *s, int16_t *out, int frames)
{
    const SongDef *d;
    int32_t acc[128];
    int done = 0;
    if (s->song <= SONG_NONE || s->song >= SONG_COUNT) return 0;
    d = &SONGS[s->song];
    while (done < frames && s->pos < s->len) {
        int n = frames - done, i, v;
        int32_t g, ginc, lpy, lpq, gm;
        if (!s->w[W_LEFT]) {
            do_step(s, d, s->w[W_STEP]++);
            s->w[W_LEFT] = s->w[W_SPS];
        }
        if ((int32_t)s->pos == s->w[W_FADE])      /* the fade out: reach silence just before the end */
            s->w[W_GINC] = -(s->w[W_GAIN] / (int32_t)(s->len - s->pos)) - 1;
        if (n > 128) n = 128;
        if (n > s->w[W_LEFT]) n = s->w[W_LEFT];
        if ((uint32_t)n > s->len - s->pos) n = (int)(s->len - s->pos);
        if ((int32_t)s->pos < s->w[W_FADE] && (int32_t)s->pos + n > s->w[W_FADE]) n = s->w[W_FADE] - (int32_t)s->pos;
        memset(acc, 0, (size_t)n * sizeof(acc[0]));
        for (v = 0; v < NV; v++)
            if (s->w[v * VW + 5] & 3) run_voice(s->w + v * VW, &TIMBRES[timbre_of(d, v)], s->w[W_CB], acc, n);
        g = s->w[W_GAIN]; ginc = s->w[W_GINC]; lpy = s->w[W_LPY]; lpq = s->w[W_LPQ];
        for (i = 0; i < n; i++) {
            int32_t x;
            g += ginc;
            if (g >= ONE) { g = ONE; ginc = 0; }
            else if (g <= 0) { g = 0; ginc = 0; }
            gm = ((g >> 10) * d->master) >> 6;
            x = (acc[i] * gm) >> 14;
            x = (x - lpy) * lpq;
            lpy += (x + (x > 0 ? 255 : 0)) >> 8;        /* rounded away from zero, so it settles on 0 */
            out[done + i] = (int16_t)(lpy > 12000 ? 12000 : lpy < -12000 ? -12000 : lpy);
        }
        s->w[W_GAIN] = g; s->w[W_GINC] = ginc; s->w[W_LPY] = lpy;
        s->w[W_LEFT] -= n;
        s->pos += (uint32_t)n;
        done += n;
    }
    return done;
}

const char *song_name(int song)
{
    return song > SONG_NONE && song < SONG_COUNT ? SONGS[song].name : "";
}

/* the overworld plays the day or night songs, Creative 1 joins them in creative; the Nether has its own */
int song_pick(uint32_t seed, int nether, int night, int creative)
{
    uint32_t h = mix32(seed ^ 0x5bd1e995U);
    if (nether) return SONG_NETHER_1 + (int)(h & 1);
    if (night) return creative && h % 3 == 0 ? SONG_CREATIVE_1 : SONG_NIGHT_1 + (int)((h >> 8) & 1);
    if (creative && h % 3 == 0) return SONG_CREATIVE_1;
    return SONG_DAY_1 + (int)((h >> 8) & 3);
}
