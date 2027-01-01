/* 0.9: note blocks, jukeboxes and music discs, and dispensers, as in Beta 1.7.3. SPDX-License-Identifier: MIT
 * A note is heard (0.9.1: a SND_NOTE sound, its instrument from the block under it, played by app/sound.c) and shows
 * as a small floating note over the block (the screen reads Sim.note_fx); a jukebox with a disc in plays it (SND_DISC)
 * and shows notes and a "Now playing" line.
 * A note block keeps its pitch in a block entity (ENT_NOTE, pitch in burn), made the first time it is tuned, so an
 * untuned note block costs no entry; being powered is a block state (powered=true), so it plays on the rising edge.
 * A jukebox's disc sits in slot 0 of an ENT_JUKEBOX entity while it is in. A dispenser's 9 slots are an ENT_DISPENSER
 * entity, made when it is first opened; it fires on the rising edge of its triggered=true state. */
#include "core.h"
#include "sim_int.h"
#include <string.h>
#include <stdio.h>

static const char *const FACING[4] = { "south", "north", "east", "west" };
static const int8_t FX[4] = { 0, 0, 1, -1 }, FZ[4] = { 1, -1, 0, 0 };

static BlockEnt *ent_new(Sim *s, int32_t x, int32_t y, int32_t z, int kind)
{
    int i;
    for (i = 0; i < LIM(s, ents) && s->ent[i].kind; i++) { }
    if (i == LIM(s, ents)) return NULL;
    memset(&s->ent[i], 0, sizeof(s->ent[i]));
    s->ent[i].kind = (uint8_t)kind;
    s->ent[i].x = x; s->ent[i].y = (int16_t)y; s->ent[i].z = z;
    return &s->ent[i];
}

/* the entity of this kind at x,y,z; one of another kind left there by a block that went is taken over */
static BlockEnt *ent_at(Sim *s, int32_t x, int32_t y, int32_t z, int kind, int make)
{
    BlockEnt *e = sim_ent(s, x, y, z);
    if (e && e->kind != kind) { memset(e, 0, sizeof(*e)); e = NULL; }
    return e ? e : make ? ent_new(s, x, y, z, kind) : NULL;
}

/* ---- note blocks ---- */
int note_instrument(const World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y - 1, z);
    int b = state_base(id);
    if (b == B_GLASS || b == B_GLOWSTONE) return INSTR_CLICKS;
    if (b == B_SAND || b == B_GRAVEL || b == B_SOUL_SAND) return INSTR_SNARE;
    if (!BLOCKS[id].solid || b == B_PUMPKIN || b == B_JACK_O_LANTERN) return INSTR_HARP;
    if (BLOCKS[id].tool == TOOL_SAW) return INSTR_BASS;              /* wood */
    if (BLOCKS[id].tool == TOOL_PICK && b != B_IRON_BLOCK && b != B_GOLD_BLOCK && b != B_DIAMOND_BLOCK && b != B_ICE
        && b != B_IRON_DOOR && b != B_SPAWNER) return INSTR_BASS_DRUM;   /* stone */
    return INSTR_HARP;
}

const char *note_instrument_name(int instr)
{
    static const char *const N[5] = { "Harp", "Bass drum", "Snare drum", "Clicks", "Bass" };
    return instr >= 0 && instr < 5 ? N[instr] : N[0];
}

const char *note_name(int pitch)
{
    static const char *const N[12] = { "F#", "G", "G#", "A", "A#", "B", "C", "C#", "D", "D#", "E", "F" };
    return N[(pitch % 12 + 12) % 12];
}

int note_pitch(Sim *s, int32_t x, int32_t y, int32_t z)
{
    BlockEnt *e = sim_ent(s, x, y, z);
    return e && e->kind == ENT_NOTE ? e->burn % NOTE_PITCHES : 0;
}

/* Beta: it plays only with air above it */
void music_play(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    NotePlay *n;
    if (y + 1 < W_Y1(w) && world_get(w, x, y + 1, z) != B_AIR) return;
    if (s->note_n >= NOTE_FX_MAX) return;
    n = &s->note_fx[s->note_n++];
    n->x = x; n->y = (int16_t)y; n->z = z;
    n->pitch = (uint8_t)note_pitch(s, x, y, z);
    sim_sound(s, SND_NOTE, x, y, z, n->pitch | note_instrument(w, x, y, z) << 5);   /* 0.9.1 */
}

/* ---- jukeboxes and discs ---- */
const char *disc_title(item_t it)
{
    return it == I_DISC_13 ? "Disc Dusk" : it == I_DISC_CAT ? "Disc Lantern" : NULL;
}

int music_status(const World *w, Sim *s, int32_t x, int32_t y, int32_t z, char *out, int n)
{
    int b = state_base(world_get(w, x, y, z));
    BlockEnt *e;
    if (b == B_NOTE_BLOCK) {
        int p = note_pitch(s, x, y, z);
        snprintf(out, (size_t)n, "%s: %s (%d)", note_instrument_name(note_instrument(w, x, y, z)), note_name(p), p);
        return 1;
    }
    if (b != B_JUKEBOX) return 0;
    e = sim_ent(s, x, y, z);
    if (e && e->kind == ENT_JUKEBOX && e->s[0].count && disc_title(e->s[0].item)) snprintf(out, (size_t)n, "Now playing: %s", disc_title(e->s[0].item));
    else snprintf(out, (size_t)n, "Jukebox: empty");
    return 1;
}

/* ---- dispensers ---- */
static int disp_facing(bid_t id)
{
    const char *p = BLOCKS[id].props;
    int f;
    for (f = 0; p && f < 4; f++) if (!strncmp(p + 7, FACING[f], strlen(FACING[f]))) return f;
    return 0;
}

static bid_t disp_state(int f, int triggered)
{
    char p[32];
    snprintf(p, sizeof(p), "facing=%s%s", FACING[f & 3], triggered ? ",triggered=true" : "");
    return (bid_t)state_with(B_DISPENSER, p);
}

/* Beta: one non-empty slot picked at random; arrows fly, snowballs and eggs are thrown, anything else drops out */
static void dispense(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    BlockEnt *e = ent_at(s, x, y, z, ENT_DISPENSER, 0);
    int f = disp_facing(id), i, pick = -1, seen = 0;
    fx32 cx, cy, cz;
    Slot one;
    (void)w;
    if (!e) return;
    for (i = 0; i < DISPENSER_N; i++)
        if (e->s[i].count && sim_rand(s) % (uint32_t)++seen == 0) pick = i;
    if (pick < 0) { sim_sound(s, SND_DISPENSE, x, y, z, 1); return; }   /* empty: Beta only clicks (0.9.1: heard now) */
    sim_sound(s, SND_DISPENSE, x, y, z, 0);
    one = e->s[pick];
    one.count = 1;
    if (!--e->s[pick].count) memset(&e->s[pick], 0, sizeof(e->s[pick]));
    cx = FXI(x) + FX_ONE / 2 + FX[f] * 2458;            /* 0.6 of a block out of its front */
    cy = FXI(y) + FX_ONE / 2;
    cz = FXI(z) + FX_ONE / 2 + FZ[f] * 2458;
    if (one.item == I_ARROW || one.item == I_SNOWBALL || one.item == I_EGG) {
        /* 1.1 blocks a tick, a little up, spread a little */
        fx32 vx = FX[f] * 4480 + (fx32)(sim_rand(s) % 369) - 184, vy = 448 + (fx32)(sim_rand(s) % 369) - 184;
        fx32 vz = FZ[f] * 4480 + (fx32)(sim_rand(s) % 369) - 184;
        Arrow *a = mob_arrow_new(s, cx, cy, cz, vx, vy, vz, one.item == I_ARROW ? ARROW_PLAYER : one.item == I_EGG ? ARROW_EGG : ARROW_SNOWBALL);
        a->pad = ARROW_DISPENSED;                       /* 0.9.1: it hits the player too, and is nobody's (Beta) */
    } else sim_drop_slot(s, cx, cy - FX_ONE / 4, cz, &one);
}

/* redstone reached a note block or dispenser: on is whether it is powered now */
void music_power(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id, int on)
{
    int b = state_base(id);
    if (b == B_NOTE_BLOCK) {
        int was = id != B_NOTE_BLOCK;
        if (on == was) return;
        sim_set_block(w, s, x, y, z, on ? (bid_t)state_with(B_NOTE_BLOCK, "powered=true") : (bid_t)B_NOTE_BLOCK);
        if (on) music_play(w, s, x, y, z);
    } else if (b == B_DISPENSER) {
        int was = BLOCKS[id].props && strstr(BLOCKS[id].props, "triggered=true") != NULL, f = disp_facing(id);
        if (on == was) return;
        sim_set_block(w, s, x, y, z, disp_state(f, on));
        if (on) dispense(w, s, x, y, z, id);
    }
}

/* the use button on a note block, jukebox or dispenser: 1 if it was one (ev gets what happened) */
int music_use(World *w, Sim *s, Person *me, int32_t x, int32_t y, int32_t z, uint32_t *ev)
{
    int b = state_base(world_get(w, x, y, z));
    Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    BlockEnt *e;
    if (b == B_NOTE_BLOCK) {                            /* one up the scale, round again after 24, and play it */
        e = ent_at(s, x, y, z, ENT_NOTE, 1);
        if (!e) { *ev = SIM_EV_FULL; return 1; }
        e->burn = (uint16_t)((e->burn + 1) % NOTE_PITCHES);
        music_play(w, s, x, y, z);
        *ev = SIM_EV_CLICK;
        return 1;
    }
    if (b == B_JUKEBOX) {
        e = ent_at(s, x, y, z, ENT_JUKEBOX, 0);
        if (e && e->s[0].count) {                       /* out comes the disc */
            sim_drop_slot(s, FXI(x) + FX_ONE / 2, FXI(y) + FX_ONE + FX_ONE / 8, FXI(z) + FX_ONE / 2, &e->s[0]);
            memset(e, 0, sizeof(*e));
            sim_sound(s, SND_DISC, x, y, z, SND_DISC_STOP);   /* 0.9.1 */
            *ev = SIM_EV_CLICK;
            return 1;
        }
        if (!k->count || !disc_title(k->item)) return 0;   /* Beta: nothing in the hand to put in, so a held block is placed */
        if (!e && !(e = ent_new(s, x, y, z, ENT_JUKEBOX))) { *ev = SIM_EV_FULL; return 1; }
        e->s[0] = *k;
        e->s[0].count = 1;
        sim_sound(s, SND_DISC, x, y, z, e->s[0].item == I_DISC_CAT);   /* 0.9.1: 0 = 13, 1 = cat */
        if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
        *ev = SIM_EV_CLICK;
        return 1;
    }
    if (b == B_DISPENSER) {
        if (!ent_at(s, x, y, z, ENT_DISPENSER, 1)) { *ev = SIM_EV_FULL; return 1; }
        me->open = OPEN_DISPENSER;
        me->open_x = x; me->open_y = y; me->open_z = z;
        *ev = SIM_EV_OPEN_CHEST;
        return 1;
    }
    return 0;
}
