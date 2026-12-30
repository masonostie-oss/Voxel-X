/* 1.9.8: each tool swings its own way (swing.h). SPDX-License-Identifier: MIT */
#include "swing.h"
#include <string.h>

/* A swing is a few places the hand passes, in hundredths of a block (right, up, back) and degrees (round x: + leans the
 * tool back over the shoulder; round y; round z: + lays it over to the left), at so many thousandths of the swing. Slow
 * tools land once in 8 ticks, the time of two of the Sim's knocks; the saw's two strokes land with one each */
typedef struct { int16_t at, x, y, z, rx, ry, rz; } Key;
#define LANDS 350                         /* when a chop or a scoop lands, and the saw's first stroke */
static const Key CHOP[]  = { { 0, 0, 0, 0, 0, 0, 0 }, { 170, 2, 10, 6, 26, 0, -4 }, { LANDS, -14, -2, -26, -64, 6, 10 }, { 500, -12, 0, -22, -50, 4, 8 }, { 1000, 0, 0, 0, 0, 0, 0 } };
static const Key SCOOP[] = { { 0, 0, 0, 0, 0, 0, 0 }, { 150, 2, 6, 10, -14, 0, 0 }, { LANDS, -16, 0, -34, -52, 0, 6 }, { 620, -12, 14, -16, 4, 0, 26 }, { 1000, 0, 0, 0, 0, 0, 0 } };
static const Key SAWS[]  = { { 0, -4, 12, 0, -30, 14, 30 }, { LANDS, -34, 14, -32, -40, 14, 38 }, { 600, -4, 12, 0, -30, 14, 30 }, { 850, -34, 14, -32, -40, 14, 38 }, { 1000, -8, 12, -6, -31, 14, 31 } };
static const Key SWEEP[] = { { 0, 0, 0, 0, 0, 0, 0 }, { 140, 6, 6, 4, 10, -10, -24 }, { 400, -30, 14, -22, -34, 8, 44 }, { 650, -62, 8, -14, -30, 8, 70 }, { 1000, 0, 0, 0, 0, 0, 0 } };
static const struct { const Key *k; int n, ms; } SWINGS[] = { { NULL, 0, 300 }, { CHOP, 5, 400 }, { SCOOP, 5, 400 }, { SAWS, 5, 400 }, { SWEEP, 5, 300 } };

#define KICK_MS 100
static struct {
    int kind, ms;                         /* ms: into the swing, 0 at rest */
    int kick_ms;                          /* a hit has just landed: the hand is pushed back */
    int32_t now[6];                       /* where the hand is: 1/4096 blocks, and 65536 a turn */
} sw;

int swing_kind(item_t it)
{
    const ItemInfo *t = it >= I_STICK ? item_info(it) : NULL;
    if (!t) return SWING_PLAIN;
    return t->tool == TOOL_PICK ? SWING_CHOP : t->tool == TOOL_SHOVEL ? SWING_SCOOP : t->tool == TOOL_SAW ? SWING_SAW : t->tool == TOOL_SWORD ? SWING_SWEEP : SWING_PLAIN;
}
int swing_ms(int kind) { return SWINGS[kind].ms; }
void swing_reset(void) { memset(&sw, 0, sizeof(sw)); }
void swing_press(void) { sw.ms = 1; }

static int slow(int kind) { return kind == SWING_CHOP || kind == SWING_SCOOP; }
int swing_quiet(const Sim *s) { return s->digging && s->dig % 8 == 5 && slow(swing_kind(sim_held(s))); }

void swing_tick(const Sim *s, uint32_t ev)
{
    int k = swing_kind(sim_held(s));
    if ((ev & (SIM_EV_HIT | SIM_EV_BROKE)) || (s->digging && s->dig % (slow(k) ? 8 : 4) == 1)) sw.kick_ms = KICK_MS;
}

static void aim(const Sim *s, int32_t to[6])          /* where the swing would have the hand now */
{
    int len = SWINGS[sw.kind].ms, i, j;
    const Key *k = SWINGS[sw.kind].k;
    int32_t p = sw.ms * 1000 / len, a;
    (void)s;
    memset(to, 0, 6 * sizeof(to[0]));
    if (!sw.ms) return;
    if (!k) {                             /* as it was since 0.7.3: forward, over to the left and down */
        int32_t s1 = fx_sin((uint16_t)(p * 32768 / 1000)), s2 = fx_sin((uint16_t)(p * 65536 / 1000));
        if (s1 < 0) s1 = 0;
        to[0] = -s1 / 4; to[1] = s2 * 12 / 100; to[2] = -s1 / 5; to[3] = -s1 * 7282 / 4096;
        return;
    }
    for (i = 1; i < SWINGS[sw.kind].n - 1 && p > k[i].at; i++) { }
    a = (p - k[i - 1].at) * 1000 / (k[i].at - k[i - 1].at);
    a = a * a / 1000 * (3000 - 2 * a) / 1000;             /* eases in and out of each place */
    for (j = 0; j < 6; j++) {
        const int16_t *u = &k[i - 1].x, *v = &k[i].x;
        int32_t w = u[j] * 1000 + (v[j] - u[j]) * a;
        to[j] = j < 3 ? w / 100 * 4096 / 1000 : w / 45 * 8192 / 1000;
    }
}

void swing_frame(const Sim *s, int ms, int since, int digging)
{
    int32_t to[6], pull = ms >= 32 ? 4096 : ms * 128;
    int k = swing_kind(sim_held(s)), j;
    if (k != sw.kind) { sw.kind = k; if (sw.ms > swing_ms(k)) sw.ms = 0; }
    if (digging && s->digging && s->dig && k != SWING_PLAIN && k != SWING_SWEEP)   /* in step with the Sim's knocks */
        sw.ms = 1 + (LANDS * SWINGS[k].ms / 1000 + ((s->dig - 1) % 8) * 50 + (since > 49 ? 49 : since)) % SWINGS[k].ms;
    else if (sw.ms) { sw.ms += ms; if (sw.ms >= SWINGS[k].ms) sw.ms = 0; }
    if (digging && !sw.ms) sw.ms = 1;
    if (sw.kick_ms > 0) sw.kick_ms -= ms;
    aim(s, to);
    if (k == SWING_PLAIN) { memcpy(sw.now, to, sizeof(to)); return; }
    for (j = 0; j < 6; j++) sw.now[j] += (to[j] - sw.now[j]) * pull / 4096;   /* never a jump, whatever it was doing */
}

void swing_scene(Scene *s)
{
    int k = swing_kind(s->held), kick = sw.kick_ms > 0 ? sw.kick_ms * 4096 / KICK_MS : 0;
    HandPose *p = &s->pose;
    s->swing = sw.ms ? sw.ms * 4096 / SWINGS[sw.kind].ms : 0;
    if (s->swing > 4095) s->swing = 4095;
    p->tool = (uint8_t)(k != SWING_PLAIN);
    p->at[0] = 2294 + sw.now[0]; p->at[1] = -2130 + sw.now[1]; p->at[2] = -2949 + sw.now[2];   /* (0.56, -0.52, -0.72) */
    p->turn[0] = sw.now[3]; p->turn[1] = sw.now[4]; p->turn[2] = sw.now[5];
    if (p->tool) {                        /* held by its handle at the lower right, its head up and ahead */
        p->at[0] += 340; p->at[1] -= 330; p->at[2] -= 420;
        p->turn[1] += 5100; p->turn[2] -= 3300;           /* 28 and -18 degrees */
    }
    p->at[2] += kick * 5 / 100; p->turn[0] += kick * 1100 / 4096;
}
