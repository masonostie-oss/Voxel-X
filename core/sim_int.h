/* Shared between sim.c and mob.c only: the rules' own helpers. SPDX-License-Identifier: MIT */
#ifndef OV_SIM_INT_H
#define OV_SIM_INT_H
#include "core.h"

uint32_t sim_rand(Sim *s);
uint32_t sim_mix(uint32_t h, uint32_t v);
int      sim_in_area(const Sim *s, int32_t x, int32_t z, int margin);   /* inside the 3 x 3 columns, less margin */
int      sim_set_block(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id);
void     sim_drop_item(Sim *s, fx32 x, fx32 y, fx32 z, item_t it, int n);
uint32_t sim_hurt(Sim *s, int dmg, int cause);       /* cause: HURT_*, for the death message */
void     sim_blast_block(World *w, Sim *s, int32_t x, int32_t y, int32_t z);   /* an explosion takes this block */

/* core/mob.c */
uint32_t mobs_tick(World *w, Sim *s);                  /* creatures, arrows, spawning */
int      mob_attack(World *w, Sim *s, uint32_t *ev);   /* the player's click: 1 if it hit a creature */
uint32_t bow_shoot(Sim *s);                            /* the held bow: SIM_EV_SHOT, or 0 */
uint32_t egg_throw(Sim *s);                            /* 0.6.1: the held egg */
int      mob_use(World *w, Sim *s, uint32_t *ev);      /* the use button on a creature: 1 if it was on one */
uint32_t mob_digest(const Sim *s, uint32_t h);
/* the fixed byte form of one creature and one arrow, for sim_pack and the save */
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
#endif
