/* 1.8.4: graves and the compass. When the player dies, everything carried goes into a grave on the nearest safe
 * ground within 32 blocks (where they last stood safely when there is none: in lava, over the void, in a full room).
 * A grave can't be broken, not even by a blast; using it gives everything back, each piece to the slot it came from
 * when that slot is free, and when it is empty it goes. Every grave shows on the map (2.0), the newest one brightest. With
 * World settings' Keep things on death there is none. SPDX-License-Identifier: MIT */
#include "sim_int.h"
#include <string.h>

#define GRAVE_REACH 32
#define GRAVE_UPDOWN 8

/* a place a grave can stand: room for it and a body over it, on solid ground, out of any liquid or fire */
static int grave_ok(const World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t a, b, g;
    if (y - 1 < W_Y0(w) || y + 1 >= W_Y1(w) || !world_column(w, floor_shift(x, 4), floor_shift(z, 4))) return 0;
    a = world_get(w, x, y, z); b = world_get(w, x, y + 1, z); g = world_get(w, x, y - 1, z);
    if (!(a == B_AIR || (BLOCKS[a].flags & BF_REPLACE)) || BLOCKS[a].liquid) return 0;
    if (BLOCKS[b].solid || BLOCKS[b].liquid || state_base(b) == B_FIRE) return 0;
    return BLOCKS[g].solid && !BLOCKS[g].liquid && state_base(g) != B_FIRE && state_base(g) != B_GRAVE && state_base(g) != B_CACTUS
        && BLOCKS[g].shape == SHAPE_CUBE;
}

/* the nearest such place, ring by ring out to 32 blocks and 8 up or down */
static int grave_spot(const World *w, const Person *me, int32_t *ox, int32_t *oy, int32_t *oz)
{
    int32_t x0 = fx_floor(me->pl.x), y0 = fx_floor(me->pl.y), z0 = fx_floor(me->pl.z), r, dx, dz, dy;
    int64_t best = -1;
    if (y0 < W_Y0(w) + 1) y0 = W_Y0(w) + 1;
    if (y0 > W_Y1(w) - 2) y0 = W_Y1(w) - 2;
    for (r = 0; r <= GRAVE_REACH && best < 0; r++)
        for (dz = -r; dz <= r; dz++) for (dx = -r; dx <= r; dx++) {
            if (dx != -r && dx != r && dz != -r && dz != r) continue;   /* this ring only */
            for (dy = -GRAVE_UPDOWN; dy <= GRAVE_UPDOWN; dy++) {
                int64_t d = (int64_t)dx * dx + (int64_t)dz * dz + (int64_t)dy * dy;
                if ((best < 0 || d < best) && grave_ok(w, x0 + dx, y0 + dy, z0 + dz)) { best = d; *ox = x0 + dx; *oy = y0 + dy; *oz = z0 + dz; }
            }
        }
    if (best >= 0) return 1;
    if ((me->stood_x || me->stood_y || me->stood_z) && grave_ok(w, me->stood_x, me->stood_y, me->stood_z)) {   /* where they last stood */
        *ox = me->stood_x; *oy = me->stood_y; *oz = me->stood_z;
        return 1;
    }
    return 0;
}

static BlockEnt *grave_ent(Sim *s, int32_t x, int32_t y, int32_t z, int kind)
{
    int i;
    for (i = 0; i < ENT_MAX; i++) {
        BlockEnt *e = &s->ent[i];
        if (e->kind == kind && e->x == x && e->y == y && e->z == z) return e;
    }
    return NULL;
}

/* the player has died: their things into a grave. 0 if there is nothing to keep, or no place or room: they fall as before */
int grave_make(World *w, Sim *s, Person *me)
{
    int i, a = -1, b = -1, any = 0;
    int32_t x, y, z;
    for (i = 0; i < INV_N; i++) any |= me->inv.s[i].count != 0;
    for (i = 0; i < ARMOR_N; i++) any |= me->armor[i].count != 0;
    if (!any || !grave_spot(w, me, &x, &y, &z)) return 0;
    for (i = 0; i < LIM(s, ents) && b < 0; i++) if (!s->ent[i].kind) { if (a < 0) a = i; else b = i; }
    if (b < 0) return 0;
    if (!sim_set_block(w, s, x, y, z, B_GRAVE)) return 0;
    memset(&s->ent[a], 0, sizeof(BlockEnt)); memset(&s->ent[b], 0, sizeof(BlockEnt));
    s->ent[a].kind = ENT_GRAVE; s->ent[b].kind = ENT_GRAVE2;
    s->ent[a].x = s->ent[b].x = x; s->ent[a].y = s->ent[b].y = (int16_t)y; s->ent[a].z = s->ent[b].z = z;
    memcpy(s->ent[a].s, me->inv.s, CHEST_N * sizeof(Slot));
    memcpy(s->ent[b].s, me->inv.s + CHEST_N, (INV_N - CHEST_N) * sizeof(Slot));
    memcpy(s->ent[b].s + (INV_N - CHEST_N), me->armor, ARMOR_N * sizeof(Slot));
    memset(me->inv.s, 0, sizeof(me->inv.s)); memset(me->armor, 0, sizeof(me->armor));
    me->has_grave = 1; me->grave_x = x; me->grave_y = y; me->grave_z = z;
    me->say = SAY_GRAVE_MADE;
    s->hash = sim_mix(s->hash, 0x6EA7E000u ^ (uint32_t)x ^ ((uint32_t)z << 12) ^ ((uint32_t)y << 24));
    return 1;
}

/* one piece back: to its own slot when that is free, else anywhere it fits; 0 if it stays */
static int give_back(Slot *own, Slot *pocket, int n, Slot *k)
{
    if (!k->count) return 1;
    if (own && !own->count) { *own = *k; memset(k, 0, sizeof(*k)); return 1; }
    if (k->used) {                                      /* a worn tool or piece: one free slot, as it is */
        int i;
        for (i = 0; i < n; i++) if (!pocket[i].count) { pocket[i] = *k; memset(k, 0, sizeof(*k)); return 1; }
        return 0;
    }
    k->count = (uint8_t)slots_add(pocket, n, k->item, k->count);   /* what didn't fit */
    if (!k->count) memset(k, 0, sizeof(*k));
    return !k->count;
}

/* whoever's it was: it isn't their newest grave any more */
void grave_gone(Sim *s, int32_t x, int32_t y, int32_t z)
{
    int i;
    for (i = 0; i < s->people; i++) {
        Person *p = &s->who[i];
        if (p->has_grave && p->grave_x == x && p->grave_y == y && p->grave_z == z) p->has_grave = 0;
    }
}

uint32_t grave_use(World *w, Sim *s, Person *me, int32_t x, int32_t y, int32_t z)
{
    BlockEnt *a = grave_ent(s, x, y, z, ENT_GRAVE), *b = grave_ent(s, x, y, z, ENT_GRAVE2);
    int i, left = 0;
    if (a) for (i = 0; i < CHEST_N; i++) left += !give_back(&me->inv.s[i], me->inv.s, INV_N, &a->s[i]);
    if (b) {
        for (i = 0; i < INV_N - CHEST_N; i++) left += !give_back(&me->inv.s[CHEST_N + i], me->inv.s, INV_N, &b->s[i]);
        for (i = 0; i < ARMOR_N; i++) left += !give_back(&me->armor[i], me->inv.s, INV_N, &b->s[INV_N - CHEST_N + i]);
    }
    s->hash = sim_mix(s->hash, 0x6EA7EB00u | (uint32_t)left);
    if (left) { me->say = SAY_GRAVE_FULL; return SIM_EV_PLACED; }
    if (a) memset(a, 0, sizeof(*a));
    if (b) memset(b, 0, sizeof(*b));
    sim_set_block(w, s, x, y, z, B_AIR);
    grave_gone(s, x, y, z);
    me->say = SAY_GRAVE_BACK;
    sim_sound_at(s, SND_POP, FXI(x) + 2048, FXI(y), FXI(z) + 2048, 0);
    return SIM_EV_PLACED;
}

/* 2.0: every grave of the player's in the realm they are in, near or waiting far off (ents_tick), at most most of them, the
 * newest first when it is one of them. Returns how many */
int graves_known(const World *w, const Sim *s, const Person *me, int32_t at[][3], int most)
{
    const Park *p = &w->park;
    int here = IN_NETHER(fx_floor(me->pl.x)), n = 0, i;
    uint32_t k;
    if (me->has_grave && most > 0 && IN_NETHER(me->grave_x) == here) { at[0][0] = me->grave_x; at[0][1] = me->grave_y; at[0][2] = me->grave_z; n = 1; }
    for (k = 0; k < ENT_MAX + p->ent_n && n < most; k++) {
        int32_t x, y, z;
        if (k < ENT_MAX) {
            const BlockEnt *e = &s->ent[k];
            if (e->kind != ENT_GRAVE) continue;
            x = e->x; y = e->y; z = e->z;
        } else {
            const uint8_t *r = p->ent + (size_t)(k - ENT_MAX) * PARK_ENT_BYTES;   /* as ent_park_pack writes it */
            if (r[9] != ENT_GRAVE) continue;
            x = (int32_t)ow_r32(r); z = (int32_t)ow_r32(r + 4); y = r[8] | (int8_t)r[16 + CHEST_N * 6] * 256;
        }
        if (IN_NETHER(x) != here) continue;
        for (i = 0; i < n && !(at[i][0] == x && at[i][1] == y && at[i][2] == z); i++) { }
        if (i == n) { at[n][0] = x; at[n][1] = y; at[n][2] = z; n++; }
    }
    return n;
}

/* the last safe ground the player stood on: solid, dry, not burning */
void grave_stood(const World *w, Person *me)
{
    int32_t x = fx_floor(me->pl.x), y = fx_floor(me->pl.y), z = fx_floor(me->pl.z);
    if (!me->pl.on_ground || me->pl.in_water || me->burn || !me->health) return;
    if (grave_ok(w, x, y, z)) { me->stood_x = x; me->stood_y = y; me->stood_z = z; }
}

/* ---- the compass: your bed or campfire, else where the world began. In the Molten Realm the portal you came through (2.0:
 * port_from is the last one you went into, and its link the one you came out of), else the nearest you know */
int sim_compass(const Sim *s, const Person *me, int32_t *x, int32_t *z)
{
    int32_t px = fx_floor(me->pl.x), pz = fx_floor(me->pl.z);
    if (IN_NETHER(px)) {
        int i, k, found = 0;
        int64_t best = 0;
        for (i = 0; i < s->port_links && i < PORT_LINK_MAX; i++) {
            const int32_t *l = s->port_link[i];
            if (l[0] != me->port_from[0] || l[1] != me->port_from[1] || l[2] != me->port_from[2] || !IN_NETHER(l[3])) continue;
            *x = l[3]; *z = l[5];
            return 1;
        }
        for (i = 0; i < s->port_links && i < PORT_LINK_MAX; i++) for (k = 0; k < 2; k++) {
            int32_t cx = s->port_link[i][k * 3], cz = s->port_link[i][k * 3 + 2];
            int64_t d = ((int64_t)cx - px) * ((int64_t)cx - px) + ((int64_t)cz - pz) * ((int64_t)cz - pz);
            if (!IN_NETHER(cx) || (found && d >= best)) continue;
            best = d; *x = cx; *z = cz; found = 1;
        }
        return found;
    }
    if (me->has_bed && !IN_NETHER(me->bed_x)) { *x = me->bed_x; *z = me->bed_z; return 1; }
    *x = s->spawn_x; *z = s->spawn_z;
    return 1;
}
