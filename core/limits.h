/* 2.0.1: how much each machine takes on, in one list (ow-core/ow_limits.h says how it works). The rules, the blocks, the
 * creatures and the saved worlds are the same everywhere; only these numbers may differ. The DSi's are
 * what every machine had in 2.0; 2.1 gives the PC 144 x 144 blocks of living land. A world saved with more than the DSi
 * can hold still opens there: what is too much waits in the save (Park) and comes back where there is room.
 *
 * L(name, DSi, in between, PC, kind, what it is). OW_RULES changes how a run comes out, so a replay remembers which list it
 * was made by (Sim.machine); OW_DRAW only changes what is shown.
 * In the rules, read one with LIM(s, name), and size an array with OW_MOST(name). SPDX-License-Identifier: MIT */
#ifndef OV_LIMITS_H
#define OV_LIMITS_H
#include "ow_limits.h"

#define GAME_LIMITS(L) \
    L(people,          2,     2,     2, OW_RULES, "Players in one world") \
    L(land,            1,     2,     4, OW_RULES, "Columns of living land, each way from yours") \
    L(creatures,      24,    48,   100, OW_RULES, "Creatures at once") \
    L(far_groups,      0,     1,     3, OW_RULES, "Groups of animals and monsters out past the near land, each as many as live near") \
    L(vehicles,        8,    12,    24, OW_RULES, "Boats and minecarts at once") \
    L(arrows,         16,    32,    64, OW_RULES, "Arrows, snowballs and flames in the air") \
    L(falling,        32,    64,   128, OW_RULES, "Falling blocks and lit TNT") \
    L(drops,         128,   256,   512, OW_RULES, "Stacks of items on the ground") \
    L(ents,         1024,  1024,  1024, OW_RULES, "Chests, furnaces, signs and the like near you") \
    L(updates,       512,  1024,  2048, OW_RULES, "Block changes waiting their turn") \
    L(updates_tick,   64,   128,   256, OW_RULES, "Block changes made in a tick") \
    L(wires,         256,   256,   256, OW_RULES, "Pieces of wire in one line") \
    L(burnouts,       24,    24,    24, OW_RULES, "Spark torches watched for burning out") \
    L(view,            3,     8,    11, OW_DRAW,  "Columns of land loaded, each way, at most") \
    L(mesh,         4500, 30000, 60000, OW_DRAW,  "Packets of 32 block faces") \
    L(light_queue,  8192, 16384, 16384, OW_DRAW,  "Cells waiting for light") \
    L(particles,      36,   133,   400, OW_DRAW,  "Particles at once") \
    L(shadows,         6,    16,    32, OW_DRAW,  "Shadows under creatures and items") \
    L(stars,          24,   160,   320, OW_DRAW,  "Stars")
OW_LIMITS(GAME_LIMITS)
#endif
