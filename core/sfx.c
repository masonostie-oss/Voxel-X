/* 0.9.1: sound events. The rules say what happened; this queues a sound for it in Sim.snd (cleared each tick),
 * which app/sound.c plays. Nothing here is saved, packed or hashed, and nothing here draws from the Sim's rng, so
 * the game runs exactly as before with or without anyone listening. SPDX-License-Identifier: MIT */
#include "core.h"
#include "sim_int.h"

void sim_sound(Sim *s, int id, int32_t x, int32_t y, int32_t z, int arg)
{
    SoundEv *e;
    if (s->snd_n >= SND_MAX || id <= SND_NONE || id >= SND_COUNT) return;
    e = &s->snd[s->snd_n++];
    e->x = x; e->z = z;
    e->y = (int16_t)(y < -32768 ? -32768 : y > 32767 ? 32767 : y);
    e->id = (uint8_t)id;
    e->arg = (uint8_t)arg;
}

void sim_sound_at(Sim *s, int id, fx32 x, fx32 y, fx32 z, int arg)
{
    sim_sound(s, id, fx_floor(x), fx_floor(y), fx_floor(z), arg);
}

void sim_sound_block(Sim *s, int id, bid_t b, int32_t x, int32_t y, int32_t z)
{
    int m = sound_material(b), w = WOOD_OF(state_base(b));
    /* 1.5 sweep: a wood other than oak rides in the high bits, so each wood knocks at its own pitch (oak's stays MAT_WOOD) */
    if (m == MAT_WOOD && w > WOOD_OAK && w < WOOD_N) m |= w << 4;
    if (id == SND_BREAK && state_base(b) == B_COCOA) sim_sound(s, SND_POP, x, y, z, 1);   /* 2.0: a pod comes off with a pop */
    sim_sound(s, id, x, y, z, m);
}

int sim_sound_odds(const Sim *s, uint32_t salt, int n)
{
    return n <= 1 || sim_mix(sim_mix(s->ticks, salt), 0x50D5u) % (uint32_t)n == 0;
}

/* what a block sounds like underfoot and when it breaks, much as in Beta */
int sound_material(bid_t id)
{
    int b = state_base(id);
    if (b == B_AIR) return MAT_STONE;
    if (IS_WOOL(b) || b == B_CACTUS || b == B_CAKE || b == B_COBWEB || b == B_BED) return MAT_CLOTH;
    if (b == B_SNOW || b == B_SNOW_LAYER) return MAT_SNOW;
    if (b == B_SAND || b == B_SOUL_SAND || b == B_RED_SAND) return MAT_SAND;
    if (b == B_GLASS || b == B_ICE || b == B_PACKED_ICE || b == B_GLOWSTONE || b == B_PORTAL || b == B_TINTED_GLASS || b == B_AMETHYST_BLOCK
        || b == B_BUDDING_AMETHYST || b == B_AMETHYST_CLUSTER || IS_BUD(b) || b == B_GLASS_PANE) return MAT_GLASS;   /* 1.3: amethyst rings like glass */
    if (b == B_DIRT || b == B_GRAVEL || b == B_CLAY || b == B_FARMLAND || b == B_PODZOL || b == B_COARSE_DIRT
        || b == B_ROOTED_DIRT || b == B_DIRT_PATH || b == B_MYCELIUM) return MAT_GRAVEL;   /* 1.4 */
    if (b == B_GRASS || IS_LEAVES(b) || (BLOCKS[id].flags & BF_PLANT) || b == B_TNT || b == B_SPONGE || b == B_WHEAT
        || b == B_SUGAR_CANE || b == B_FERN || b == B_VINE || b == B_LILY_PAD || b == B_COCOA) return MAT_GRASS;   /* 1.5: vines and lily pads rustle */
    if (b == B_IRON_BLOCK || b == B_GOLD_BLOCK || b == B_DIAMOND_BLOCK || b == B_IRON_DOOR || b == B_SPAWNER
        || IS_RAIL(b) || b == B_COPPER_BLOCK || b == B_EMERALD_BLOCK || b == B_IRON_BARS) return MAT_METAL;   /* 1.3, 1.4 */
    if (BLOCKS[id].tool == TOOL_SAW || b == B_TORCH || b == B_LADDER || b == B_PUMPKIN || b == B_JACK_O_LANTERN)
        return MAT_WOOD;
    return MAT_STONE;
}

static fx32 absfx(fx32 v) { return v < 0 ? -v : v; }

/* after the player moved: a footstep about every 1.7 blocks walked on the ground (a swim stroke in water), and a
 * splash on falling into water. The block underfoot gives the step its sound */
void sim_sound_feet(const World *w, Sim *s, Person *me, fx32 x0, fx32 z0, int was_water)
{
    const Player *p = &me->pl;
    fx32 dx = absfx(p->x - x0), dz = absfx(p->z - z0);
    fx32 d = dx > dz ? dx + dz / 2 : dz + dx / 2;      /* near enough to the length */
    if (p->in_water == LIQ_WATER && was_water != LIQ_WATER && p->vy < -800) {
        sim_sound_at(s, SND_SPLASH, p->x, p->y, p->z, 0);
        me->snd_walk = 0;
        return;
    }
    if (p->flying || me->riding || d > FX_ONE || (!p->on_ground && !p->in_water)) { if (p->flying) me->snd_walk = 0; return; }
    me->snd_walk += d;
    if (me->snd_walk < FX_ONE * 17 / 10) return;
    me->snd_walk = 0;
    if (p->in_water) {
        sim_sound_at(s, SND_SWIM, p->x, p->y, p->z, 0);
        return;
    }
    {
        int32_t x = fx_floor(p->x), y = fx_floor(p->y - 256), z = fx_floor(p->z);
        bid_t under = world_get(w, x, y, z);   /* a slab, thin snow or farmland is in the feet's own cell */
        if (under == B_AIR) return;
        sim_sound_block(s, SND_STEP, under, x, y, z);
    }
}
