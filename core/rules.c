/* 0.9.7: difficulty, creatures' falls and drowning, and mushrooms that spread, pop off and grow huge.
 * SPDX-License-Identifier: MIT */
#include "sim_int.h"

/* ---- difficulty ---- */
static const char *const DIFF_NAME[DIFF_COUNT] = { "Peaceful", "Easy", "Normal", "Hard" };

int sim_difficulty(const Sim *s) { return s->difficulty < DIFF_COUNT ? s->difficulty : DIFF_NORMAL; }
void sim_set_difficulty(Sim *s, int d) { s->difficulty = (uint8_t)(d >= 0 && d < DIFF_COUNT ? d : DIFF_NORMAL); }
const char *difficulty_name(int d) { return d >= 0 && d < DIFF_COUNT ? DIFF_NAME[d] : DIFF_NAME[DIFF_NORMAL]; }

/* as in Beta, Peaceful takes away the monsters (zombie pigmen and slimes too), never wolves */
int rules_monster(int kind)
{
    return kind == MOB_ZOMBIE || kind == MOB_SKELETON || kind == MOB_CREEPER || kind == MOB_VAMPIRE || kind == MOB_SPIDER
        || kind == MOB_SLIME || kind == MOB_GHAST || kind == MOB_PIGMAN;
}

/* Beta scales a monster's hit (its arrow and a creeper's blast too) by the difficulty: none on Peaceful, half and 5
 * on Easy (never more than the hit), as it is on Normal, half again on Hard. Wolves, falls, fire and the rest stay
 * as they are */
int rules_damage(const Sim *s, int dmg, int cause)
{
    int d = sim_difficulty(s), monster = cause == HURT_BOOM || cause == HURT_SHOT
        || (cause >= HURT_MOB && cause < HURT_MOB + MOB_KINDS && rules_monster(cause - HURT_MOB));
    if (!monster || d == DIFF_NORMAL) return dmg;
    if (d == DIFF_PEACEFUL) return 0;
    if (d == DIFF_EASY) return dmg / 2 + 5 < dmg ? dmg / 2 + 5 : dmg;
    return dmg * 3 / 2;
}

/* as in Beta, worn armour takes its share of every hurt: falls, fire, lava, drowning, a wall, lightning, as well as
 * creatures, arrows, blasts and cactus. Only starving (which Beta lacks) goes through it, as in later versions */
int rules_armor_guards(int cause) { return cause != HURT_STARVE; }
int rules_sleep_ambush(const Sim *s) { return s->rules[RULE_AMBUSH] != 0; }   /* 1.8.3: a World setting */
const uint8_t RULE_START[RULE_N] = { 1, 0, 1, 1, 1, 1, 1 };

/* starving stops at half your health on Easy and 5 of 100 on Normal (as before 0.9.7), and can kill on Hard */
int rules_starve_floor(const Sim *s)
{
    int d = sim_difficulty(s);
    return d == DIFF_HARD ? 0 : d == DIFF_NORMAL ? STARVE_HURT : HEALTH_MAX / 2;
}

/* Peaceful: 5 health back every second, as in Beta (1.9.8: a point at a time), and the food bar never runs down (it
 * fills back up as fast, so a starving player who turns on Peaceful is fed) */
void rules_player_tick(Sim *s)
{
    if (sim_difficulty(s) != DIFF_PEACEFUL) return;
    s->tired = 0;
    if (s->ticks % 4) return;
    if (s->health && s->health < HEALTH_MAX) s->health++;
    if (s->food < FOOD_MAX) s->food++;
}

/* 1.9.8: what a fall of d hurts, the player and creatures alike: smooth, so a slab's height counts for half a block */
int rules_fall(fx32 d)
{
    fx32 past = d - FXI(FALL_SAFE);
    if (past <= 0) return 0;
    if (past > FXI(400)) past = FXI(400);
    return (int)(((int64_t)past * FALL_HURT + FX_ONE / 2) >> 12);
}

/* 1.9.8: does the body stand in water or powder snow now? Player.in_water is from before the move, so a fast fall that
 * went through a shallow pool to its floor in one tick was taken as a fall onto stone */
int rules_soft_land(const World *w, const Player *b)
{
    bid_t at = world_get(w, fx_floor(b->x), fx_floor(b->y + 2048), fx_floor(b->z));
    return BLOCKS[at].liquid != LIQ_NONE || at == B_POWDER_SNOW;
}

/* ---- creatures: falls and drowning ----
 * After a creature's move (y0: its height before). A head under water uses up its breath (15 seconds, as the
 * player's), then hurts DROWN_HURT a second; squid, ghasts and vehicles never drown. falls: it takes Beta's fall damage,
 * FALL_HURT for each block past 3 (not chickens, which flap, nor slimes, ghasts or squid, as in Beta). Only
 * creatures in the 3 x 3 columns tick, so far ones cost nothing */
void rules_mob_tick(Sim *s, Mob *m, const World *w, fx32 y0, int falls)
{
    int i = (int)(m - s->mob);
    fx32 h = mob_height(m);
    if (m->kind != MOB_SQUID && m->kind != MOB_GHAST && !IS_VEHICLE(m->kind)) {
        bid_t at = world_get(w, fx_floor(m->b.x), fx_floor(m->b.y + h - (h >> 3)), fx_floor(m->b.z));
        if (BLOCKS[at].liquid != LIQ_WATER) s->mob_air[i] = 0;
        else if (s->mob_air[i] < AIR_MAX) s->mob_air[i]++;
        else if (m->age % 20 == 0) { mob_hurt_env(s, m, DROWN_HURT); if (!m->health) return; }
    }
    if (!falls || m->b.in_water || m->b.flying || rules_soft_land(w, &m->b)) { s->mob_fall[i] = 0; return; }
    if (m->b.y < y0) s->mob_fall[i] += y0 - m->b.y;
    if (m->b.on_ground) {
        fx32 d = s->mob_fall[i];
        s->mob_fall[i] = 0;
        if (d > FXI(FALL_SAFE)) mob_hurt_env(s, m, rules_fall(d));
    }
}

/* ---- mushrooms ----
 * Beta's rule on a random tick: in light of 13 or more (the full light, whatever the time of day) a mushroom pops off
 * as an item (here only under open sky or by a lamp, see mushroom_too_bright); otherwise now and then it spreads to a free cell beside it (a block either way, up or down one) on an
 * opaque block, in light of 12 or less. Past Beta, as later versions do, it stops spreading when 5 of its kind are
 * within 4 blocks across and 1 up or down. Beta's odds are 1 in 100 of its random ticks; this world gives fewer
 * random ticks, so 1 in 32 keeps about Beta's pace */
static int full_light(const World *w, int32_t x, int32_t y, int32_t z)
{
    uint8_t l = world_light(w, x, y, z);
    return (l >> 4) > (l & 15) ? l >> 4 : l & 15;
}

/* Too bright to stay: lit to 13 or more by a torch or the like, or by the open sky right above it. A mushroom in the
 * shade of a tree stays, so the mushrooms that terrain 6 sets under trees (and those older terrain sets in shade) keep
 * their place: the terrain itself never changes. Only the sky light counts here, so this stops at the first block above */
static int mushroom_too_bright(const World *w, int32_t x, int32_t y, int32_t z)
{
    uint8_t l = world_light(w, x, y, z);
    int32_t yy;
    if ((l & 15) >= 13) return 1;
    if ((l >> 4) < 13) return 0;
    for (yy = y + 1; yy < W_Y1(w); yy++) if (world_get(w, x, yy, z) != B_AIR) return 0;
    return 1;
}

int rules_mushroom_tick(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id, uint32_t r)
{
    int32_t nx, ny, nz, i, j, k;
    int n = 0;
    if (mushroom_too_bright(w, x, y, z)) {             /* 0.9.7: open sky or a lamp; a tree's shade keeps it */
        if (!sim_set_block(w, s, x, y, z, B_AIR)) return 0;
        sim_drop_item(s, FXI(x) + 2048, FXI(y) + 1024, FXI(z) + 2048, (item_t)id, 1);
        return 1;
    }
    if (r & 31) return 0;
    r = sim_mix(0x3B5A0000u, r);
    nx = x + (int32_t)(r % 3) - 1;
    ny = y + (int32_t)((r >> 8) & 1) - (int32_t)((r >> 9) & 1);
    nz = z + (int32_t)((r >> 12) % 3) - 1;
    if (ny < W_Y0(w) + 1 || ny >= W_Y1(w) || !sim_in_area(s, nx, nz, 0) || world_get(w, nx, ny, nz) != B_AIR) return 0;
    {
        bid_t below = world_get(w, nx, ny - 1, nz);
        if (!BLOCKS[below].solid || !BLOCKS[below].opaque || full_light(w, nx, ny, nz) >= 13) return 0;
    }
    for (j = y - 1; j <= y + 1; j++) for (k = z - 4; k <= z + 4; k++) for (i = x - 4; i <= x + 4; i++)
        if (world_get(w, i, j, k) == id && ++n >= 5) return 0;
    return sim_set_block(w, s, nx, ny, nz, id);
}

/* ---- huge mushrooms (past Beta, as Beta 1.8 has them) ----
 * Bone meal on a mushroom standing on grass or dirt grows a huge one, if there is room: a stem 4 to 6 blocks tall and
 * a cap on it. Brown: one flat layer 7 across with its corners cut. Red: a dome, a 3 x 3 top over three rings 5 across
 * (corners cut) round the top of the stem. Every cell it takes must be air, leaves or something a block replaces (tall
 * grass); otherwise nothing grows and the bone meal is kept */
static int grow_cell(World *w, Sim *s, int set, int32_t x, int32_t y, int32_t z, bid_t id, int origin)
{
    bid_t at;
    if (set) { sim_set_block(w, s, x, y, z, id); return 1; }
    at = world_get(w, x, y, z);
    return origin || at == B_AIR || IS_LEAVES(state_base(at)) || (BLOCKS[at].flags & BF_REPLACE);
}

int rules_huge_mushroom(World *w, Sim *s, int32_t x, int32_t y, int32_t z, uint32_t r)
{
    bid_t id = world_get(w, x, y, z), cap = id == B_RED_MUSHROOM ? B_RED_CAP : B_BROWN_CAP;
    int g = state_base(world_get(w, x, y - 1, z)), hgt = 4 + (int)(r % 3), set, i, dx, dz;
    int32_t top = y + hgt;
    if ((id != B_BROWN_MUSHROOM && id != B_RED_MUSHROOM) || (g != B_GRASS && g != B_DIRT)) return 0;
    if (top + 1 >= W_Y1(w) || !sim_in_area(s, x, z, 3)) return 0;
    for (set = 0; set < 2; set++) {
        for (i = 0; i < hgt; i++)
            if (!grow_cell(w, s, set, x, y + i, z, B_MUSHROOM_STEM, i == 0)) return 0;
        if (cap == B_BROWN_CAP) {
            for (dz = -3; dz <= 3; dz++) for (dx = -3; dx <= 3; dx++)
                if ((dx != -3 && dx != 3) || (dz != -3 && dz != 3))
                    if (!grow_cell(w, s, set, x + dx, top, z + dz, cap, 0)) return 0;
        } else {
            for (dz = -1; dz <= 1; dz++) for (dx = -1; dx <= 1; dx++)
                if (!grow_cell(w, s, set, x + dx, top, z + dz, cap, 0)) return 0;
            for (i = 1; i <= 3; i++) for (dz = -2; dz <= 2; dz++) for (dx = -2; dx <= 2; dx++) {
                int edge_x = dx == -2 || dx == 2, edge_z = dz == -2 || dz == 2;
                if ((edge_x || edge_z) && !(edge_x && edge_z) && !grow_cell(w, s, set, x + dx, top - i, z + dz, cap, 0)) return 0;
            }
        }
    }
    s->hash = sim_mix(s->hash, 0x4D550000u | (uint32_t)(hgt << 1 | (cap == B_RED_CAP)));
    return 1;
}
