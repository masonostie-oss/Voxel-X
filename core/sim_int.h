/* Shared between sim.c and mob.c only: the rules' own helpers. SPDX-License-Identifier: MIT */
#ifndef OV_SIM_INT_H
#define OV_SIM_INT_H
#include "core.h"

/* what a kind of creature is like: MOB_NUMBERS in numbers.h, a row each */
typedef struct {
    const char *name;
    uint8_t health;                   /* points, as the player's 100 */
    fx32 hw, h, speed;                /* box half width and height; walking speed */
    uint8_t hostile, dmg;             /* dmg: a melee hit on the player */
    item_t drop;
    uint8_t most;                     /* drops 0..most of it */
} MobInfo;
#ifdef NUMBERS_LIVE
extern MobInfo MOBS[MOB_KINDS];
#endif

/* ---- 2.0.1: who is here ----
 * A rule that does something to one player is handed that player (Person *me). The ones below are for what happens in the
 * world: the land around HOST is what lives, and each creature, item and blast looks for whoever is nearest. With one
 * player they cost a look at how many there are */
#define HOST(s) (&(s)->who[0])
Person  *sim_nearest_of(Sim *s, fx32 x, fx32 y, fx32 z);
const Person *sim_near_of(const Sim *s, int32_t x, int32_t z);
static inline Person *sim_nearest(Sim *s, fx32 x, fx32 y, fx32 z) { return s->people < 2 ? s->who : sim_nearest_of(s, x, y, z); }   /* to a point */
static inline const Person *sim_near(const Sim *s, int32_t x, int32_t z) { return s->people < 2 ? s->who : sim_near_of(s, x, z); }   /* to a column of blocks */
static inline Person *sim_rider(Sim *s, int id)        /* whoever sits on creature or vehicle id (its index + 1), or NULL */
{
    int i;
    for (i = 0; i < s->people; i++) if (s->who[i].riding == id) return &s->who[i];
    return NULL;
}
static inline uint32_t sim_told(Sim *s, Person *me, uint32_t ev) { if (me == HOST(s)) return ev; me->ev |= ev; return 0; }   /* what happened to me this tick */

/* 0.9.1: core/sfx.c: queue a sound for this tick (nothing else changes) */
void     sim_sound(Sim *s, int id, int32_t x, int32_t y, int32_t z, int arg);
void     sim_sound_at(Sim *s, int id, fx32 x, fx32 y, fx32 z, int arg);       /* at a point, e.g. a creature's feet */
void     sim_sound_block(Sim *s, int id, bid_t b, int32_t x, int32_t y, int32_t z);   /* a block sound in its material */
void     sim_sound_feet(const World *w, Sim *s, Person *me, fx32 x0, fx32 z0, int was_water); /* footsteps and splashes after a move */
int      sim_sound_odds(const Sim *s, uint32_t salt, int n);   /* 1 time in n, from the tick and salt (never sim_rand) */
uint32_t sim_rand(Sim *s);
uint32_t sim_mix(uint32_t h, uint32_t v);
int      sim_in_area(const Sim *s, int32_t x, int32_t z, int margin);   /* inside the 3 x 3 columns, less margin */
int      sim_in_area3(const Sim *s, int32_t x, int32_t y, int32_t z, int margin);   /* 1.6.5: and no lower than Sim.area_y0 */
int      sim_set_block(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id);
int      sim_snow_holds(bid_t below);   /* 0.9.4: can thin snow lie on this block? */
void     sim_drop_item(Sim *s, fx32 x, fx32 y, fx32 z, item_t it, int n);
void     sim_drop_slot(Sim *s, fx32 x, fx32 y, fx32 z, const Slot *k);   /* 0.9: a whole stack, its wear and number kept */
uint32_t sim_hurt(Sim *s, Person *me, int dmg, int cause);       /* cause: HURT_*, for the death message */
void     sim_blast_block(World *w, Sim *s, int32_t x, int32_t y, int32_t z);   /* an explosion takes this block */
void     sim_blast_begin(const Sim *s, int32_t cx, int32_t cy, int32_t cz, int r);   /* 0.9.4: around sim_blast_block calls */
void     sim_blast_end(void);
void     sim_unschedule(Sim *s, int32_t x, int32_t y, int32_t z);   /* 1.9.8 */
void     sim_drop_ent(World *w, Sim *s, int32_t x, int32_t y, int32_t z);      /* 0.9.3: its contents on the ground, its entry freed */
void     sim_schedule(const World *w, Sim *s, int32_t x, int32_t y, int32_t z);         /* 0.7: queue one cell's update */
void     sim_spill(Sim *s, fx32 x, fx32 y, fx32 z, Slot *k, int n);   /* 0.9: stacks out onto the ground */
void     sim_schedule_around(const World *w, Sim *s, int32_t x, int32_t y, int32_t z);  /* the cell and its 6 neighbours */
/* core/achieve.c (0.9.3) */
void     sim_achieve(Person *me, int a);                   /* report ACH_* this tick */
void     ach_item(Person *me, item_t it, int crafted);     /* crafted it, or picked it up */
void     ach_ride_tick(Sim *s, Person *me);

/* core/redstone.c (0.7) */
int      rs_dir(bid_t id);                             /* a part's facing (0 south 1 north 2 east 3 west 4 up 5 down), -1 none */
int      rs_on(bid_t id);                              /* lit, powered or pushed out */
int      rs_supported(const World *w, bid_t id, int32_t x, int32_t y, int32_t z);
int      rs_delay(bid_t id);                           /* ticks before its update; 0 = none of its own */
int      rs_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id);   /* 1 if it was a redstone block */
uint32_t rs_use(World *w, Sim *s, int32_t x, int32_t y, int32_t z);              /* lever, button, repeater: SIM_EV_CLICK */
bid_t    rs_place_state(const World *w, const Person *me, item_t it, const RayHit *r); /* 0: not a redstone part, or no room */
void     rs_door_set(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int open, int pow);
int      rs_door_powered(bid_t id);
int      rs_plate_pressed(const Sim *s, int32_t x, int32_t y, int32_t z, int wooden);
uint32_t rs_trapdoor_use(World *w, Sim *s, int32_t x, int32_t y, int32_t z);     /* 0.8: SIM_EV_DOOR */
/* core/home.c (0.8): beds, ladders, paintings and trapdoors */
int      home_place(World *w, Sim *s, Person *me, item_t it, const RayHit *r, uint32_t *ev);  /* 1 if it was one of them (placed or not) */
uint32_t home_sleep(World *w, Sim *s, Person *me, int32_t x, int32_t y, int32_t z);          /* SIM_EV_SLEPT or SIM_EV_NO_SLEEP */
uint32_t home_campfire(World *w, Sim *s, Person *me, int32_t x, int32_t y, int32_t z, item_t held);   /* 1.8.2: use: spawn, or light it */
int      home_room_closed(const World *w, int32_t x, int32_t y, int32_t z);          /* 1.8.2: air round it shut in, 4,096 at most */
int      home_room_owned(const World *w, int32_t x, int32_t y, int32_t z);           /* 1.8.3: and someone's: a door, bed or campfire */
int      grave_make(World *w, Sim *s, Person *me);                                               /* 1.8.4: core/grave.c */
void     grave_gone(Sim *s, int32_t x, int32_t y, int32_t z);
int      mob_frost_build(World *w, Sim *s, Person *me, int32_t x, int32_t y, int32_t z);         /* 1.8.4: a pumpkin on two snow blocks */
uint32_t grave_use(World *w, Sim *s, Person *me, int32_t x, int32_t y, int32_t z);
void     grave_stood(const World *w, Person *me);
void     sim_catch_up_sleep(World *w, Sim *s, uint32_t t);                           /* 1.8.2 */
int      home_bed_other(const World *w, bid_t id, int32_t x, int32_t y, int32_t z, int32_t *ox, int32_t *oz);   /* the bed's other half */
void     home_bed_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id);   /* half a bed alone goes */
void     home_wake(World *w, Sim *s, Person *me);                  /* 0.8.3: just back to life on the bed: step off beside it, or the world's spawn */
void     home_painting_gone(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t was);   /* 0.9.7: a big painting's cell went: the rest goes */
uint32_t home_painting_next(World *w, Sim *s, int32_t x, int32_t y, int32_t z);   /* 0.9.7: sneak + use: the next picture that fits */
int      mob_monster_near(const Sim *s, fx32 x, fx32 y, fx32 z, int r);        /* core/mob.c: one that would attack, within r blocks */
void     rs_plates_tick(World *w, Sim *s);
int      rs_powered(const World *w, int32_t x, int32_t y, int32_t z);               /* 0.9: power reaches the cell from a side */
void     rs_changed(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id);  /* 0.9: set a part, and tell what it powers */
/* core/ride.c (0.9): rails, boats and minecarts */
void     rail_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id);
int      ride_place(World *w, Sim *s, Person *me, const SimIn *in, const RayHit *r, uint32_t *ev);   /* 1 if the held item was a rail or vehicle */
int      ride_use(World *w, Sim *s, Person *me, const SimIn *in, uint32_t *ev);   /* 1 if the use button was on a boat or minecart */
int      ride_get_off(World *w, Person *me, const Mob *m, int must);  /* 1.1: off a vehicle or pig into open space; 1 if off */
void     ride_steer(Sim *s, Person *me, const SimIn *in);          /* the player in a boat paddles the way they look */
uint32_t ride_tick(World *w, Sim *s, Mob *m);          /* one boat's or minecart's tick */
void     ride_broken(Sim *s, Mob *m);                  /* what a vehicle leaves when broken */
void     ride_forget(Sim *s, const Mob *m);            /* a storage cart's slots go with it */
int      ride_cart_near(const Sim *s, const Person *me, int32_t id);     /* the storage cart whose slots are open is still in reach */
fx32     ride_seat(const Mob *m);                      /* how high the rider sits above its feet */
void     sim_island_mob(Sim *s, int kind, int32_t x, int32_t y, int32_t z, int store);   /* core/ride.c (1.9.9) */
void     sim_island_tick(World *w, Sim *s, Person *me, uint32_t ev);   /* core/island.c (1.9.9) */
Mob     *mob_add(Sim *s, int kind, int32_t x, int32_t y, int32_t z);   /* core/mob.c: a new creature or vehicle, NULL if full */
Mob     *mob_aimed(World *w, Sim *s, Person *me);                  /* core/mob.c: the creature or vehicle the player looks at */
void     mob_remove(Sim *s, Mob *m);                   /* core/mob.c: gone, and nothing points at it */
/* core/portal.c (0.7) */
uint32_t portal_light(World *w, Sim *s, Person *me, const RayHit *r);   /* flint and steel on a frame: SIM_EV_LIT */
void     portal_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id);
uint32_t portal_tick(World *w, Sim *s, Person *me);                       /* standing in one: SIM_EV_PORTAL when it takes the player */
void     portal_arrive(World *w, Sim *s, Person *me);                     /* the far side is loaded: find or build its portal */
void     sim_wear(const Sim *s, Person *me, uint32_t *ev);                      /* the held tool wears by one use */
void     sim_dungeon_loot(uint64_t seed, int32_t x, int32_t y, int32_t z, Slot out[CHEST_N]);   /* what a dungeon chest holds */
void     place_loot(int kind, uint64_t seed, int32_t x, int32_t y, int32_t z, Slot out[CHEST_N]);   /* 1.9.8: a LOOT_ kind of chest, terrain 12 (place.c) */
int      portal_try(World *w, Sim *s, int32_t x, int32_t y, int32_t z);   /* 0.9: lights a frame this cell is inside of: 1 if lit */
int      rs_block_powered(const World *w, int32_t x, int32_t y, int32_t z);   /* 0.9: core/redstone.c: power reaches this cell */
/* core/fire.c (0.9): fire and TNT */
int      fire_burns(bid_t id);                         /* Beta's flammability: the odds it catches, 0 = never */
int      fire_delay(bid_t id);                         /* ticks before a fire or TNT update; 0 = neither */
int      fire_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id);   /* 1 if it was fire or TNT */
int      fire_place(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int age);     /* fire here, if it can be (or a portal) */
void     fire_neighbour_changed(World *w, Sim *s, int32_t x, int32_t y, int32_t z);   /* fire beside a change may go out */
void     fire_tick_begin(void);                        /* once a tick, before the block updates */
void     fire_lava_tick(World *w, Sim *s, int32_t x, int32_t y, int32_t z, uint32_t r);   /* a random tick of lava */
uint32_t fire_light(World *w, Sim *s, Person *me, const RayHit *r);   /* flint and steel used on a block */
int      tnt_prime(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int fuse);   /* the TNT at x,y,z (already taken away) is lit */
uint32_t tnt_fall_tick(World *w, Sim *s, Fall *f);     /* primed TNT falls, rests and goes off */
void     sim_fall_slide(World *w, Fall *f, int grounded);   /* 0.9.3: a pushed falling block or TNT moves across (core/sim.c) */
uint32_t mob_explode(World *w, Sim *s, fx32 x, fx32 y, fx32 z, int r, int cause, int flaming);   /* core/mob.c */

/* core/weather.c (0.9) */
uint32_t weather_tick(World *w, Sim *s);               /* the spells, snow, lightning: SIM_EV_HURT if a strike hurt the player */
void     weather_clear(const World *w, Sim *s);        /* a night's sleep ends rain and thunder */
/* core/mob.c */
uint32_t mob_lightning(Sim *s, fx32 x, fx32 y, fx32 z);   /* 0.9: a strike at (x, y, z) hurts and burns what is near */
/* core/music.c (0.9): note blocks, jukeboxes, dispensers */
int      music_use(World *w, Sim *s, Person *me, int32_t x, int32_t y, int32_t z, uint32_t *ev);   /* the use button on one: 1 if it was one */
void     music_play(World *w, Sim *s, int32_t x, int32_t y, int32_t z);              /* a note block plays (hit or powered) */
void     music_power(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id, int on);   /* redstone: plays or fires on a rising edge */

/* core/mob.c */
Arrow   *mob_arrow_new(Sim *s, fx32 x, fx32 y, fx32 z, fx32 vx, fx32 vy, fx32 vz, int from);   /* 0.9: for dispensers */
uint32_t mobs_tick(World *w, Sim *s);                  /* creatures, arrows, spawning */
int      mob_attack(World *w, Sim *s, Person *me, uint32_t *ev);   /* the player's click: 1 if it hit a creature */
uint32_t flare_fire(Sim *s, Person *me);                           /* 1.9.8: the held signal flare goes up */
uint32_t bow_shoot(Sim *s, Person *me);                            /* the held bow: SIM_EV_SHOT, or 0 */
uint32_t egg_throw(Sim *s, Person *me);                            /* 0.6.1: the held egg */
uint32_t fish_use(World *w, Sim *s, Person *me);                   /* 0.8: the held fishing rod: cast, or reel in (SIM_EV_CAUGHT with a fish) */
int      mob_use(World *w, Sim *s, Person *me, uint32_t *ev);      /* the use button on a creature: 1 if it was on one */
uint32_t mob_digest(const Sim *s, uint32_t h);
int      mob_sheep_colour(const Sim *s, int32_t x, int32_t z);   /* 0.8.1: a new sheep's wool colour, at Beta's odds */
/* the fixed byte form of one creature and one arrow, for sim_pack and the save */
void mob_park_pack(const Mob *m, uint16_t burn, uint16_t air, fx32 fall, uint32_t time, uint8_t *o);   /* PARK_BYTES, as it waits */
void mob_park_unpack(Mob *m, uint16_t *burn, uint16_t *air, fx32 *fall, const uint8_t *r);
#define MOB_BYTES   39
#define ARROW_BYTES 28
#define MOBX_BYTES  14                                 /* 0.6.1: a creature's extras, kept apart so 0.6 saves still read */
#define FALL_BYTES  18
void mob_pack(const Mob *m, uint8_t *o);
void mob_unpack(Mob *m, const uint8_t *o);
void arrow_pack(const Arrow *a, uint8_t *o);
void arrow_unpack(Arrow *a, const uint8_t *o);
void mobx_pack(const Mob *m, uint8_t *o);
void mobx_unpack(Mob *m, const uint8_t *o);
void fall_pack(const Fall *f, uint8_t *o);
void fall_unpack(Fall *f, const uint8_t *o);
/* core/rules.c (0.9.7): difficulty, creatures' falls and drowning, mushrooms */
int      rules_monster(int kind);                      /* a monster Peaceful takes away (not wolves) */
int      rules_sleep_ambush(const Sim *s);            /* 1.8.2: something may wake you outside */
int      rules_damage(const Sim *s, int dmg, int cause);   /* a hit on the player, scaled by the difficulty (0: none) */
int      rules_armor_guards(int cause);                /* armour cuts it: everything but starving, as in Beta */
int      rules_fall(fx32 d);                           /* 1.9.8: what a fall of d hurts */
int      rules_starve_floor(const Sim *s);             /* the health starving stops at (0: it can kill) */
void     rules_player_tick(Sim *s, Person *me);                    /* Peaceful: slow healing, and food that never runs down */
void     rules_mob_tick(Sim *s, Mob *m, const World *w, fx32 y0, int falls);   /* after a creature moved: falls, drowning */
int      rules_soft_land(const World *w, const Player *b);   /* 1.9.8: the body is in water or powder snow now: no fall hurts */
int      rules_mushroom_tick(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id, uint32_t r);   /* 1 if it changed */
int      rules_huge_mushroom(World *w, Sim *s, int32_t x, int32_t y, int32_t z, uint32_t r);   /* bone meal: 1 if it grew */
void     mob_hurt_env(Sim *s, Mob *m, int dmg);         /* core/mob.c: a fall or drowning (no knock back, no anger) */
/* 0.9.7: statistics hooks (core/stats.c): they only add to the Stats being counted, never change the game */
void     stats_mined(int id);
void     stats_dealt(int dmg);
void     stats_kill(int kind);
void     stats_taken(int dmg);
int land_animal_test(int b, int kind, uint32_t r);   /* 1.7.6: the tests' look at the spawn rules */
int wolf_coat_test(int b);
#endif
