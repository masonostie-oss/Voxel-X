/* 0.9.3: Beta 1.7.3's 16 achievements. The game only reports each as it happens (Sim.ach, this tick's, never saved,
 * packed or hashed, so a run goes the same with or without them); the app keeps the earned ones for every world, as
 * Beta does, and one is earned only after the one before it in Beta's tree. 1.9.8: the names are ours too (they were Beta's).
 * SPDX-License-Identifier: MIT */
#include "sim_int.h"

static const struct { const char *name, *text; int8_t parent; } ACH[ACH_COUNT] = {
    { "Pockets Full",       "Open your inventory",                     -1 },
    { "First Log",          "Punch a tree until a log falls out",      ACH_INVENTORY },
    { "A Place to Work",    "Make a crafting table from planks",       ACH_WOOD },
    { "Down We Go",         "Make a pickaxe from planks and sticks",   ACH_TABLE },
    { "Warm Hands",         "Build a furnace from cobblestone",        ACH_PICKAXE },
    { "Made of Metal",      "Smelt iron ore into an ingot",            ACH_FURNACE },
    { "Good Soil",          "Till some ground with a shovel",          ACH_TABLE },
    { "Fresh Loaf",         "Make bread from wheat",                   ACH_HOE },
    { "Save Me a Slice",    "Make a cake",                             ACH_HOE },
    { "Sharper Edge",       "Make a copper pickaxe",                   ACH_PICKAXE },
    { "Catch of the Day",   "Catch a fish and cook it",                ACH_FURNACE },
    { "The Long Line",      "Ride a minecart 1 km from where you got in", ACH_IRON },
    { "Ready for Night",    "Make a sword from planks and sticks",     ACH_TABLE },
    { "Still Standing",     "Defeat a monster",                        ACH_SWORD },
    { "Good Leather",       "Pick up some leather",                    ACH_MONSTER },
    { "Flying Bacon",       "Ride a pig off a drop of over 5 blocks",  ACH_COW },
};

const char *ach_name(int a)  { return a >= 0 && a < ACH_COUNT ? ACH[a].name : "?"; }
const char *ach_text(int a)  { return a >= 0 && a < ACH_COUNT ? ACH[a].text : ""; }
int         ach_parent(int a) { return a >= 0 && a < ACH_COUNT ? ACH[a].parent : -1; }

int ach_earn(uint32_t *got, int a)
{
    int p = ach_parent(a);
    if (a < 0 || a >= ACH_COUNT || (*got >> a & 1) || (p >= 0 && !(*got >> p & 1))) return 0;
    *got |= 1u << a;
    return 1;
}

void sim_achieve(Person *me, int a)
{
    int i;
    for (i = 0; i < me->ach_n; i++) if (me->ach[i] == a) return;
    if (me->ach_n < ACH_EV_MAX) me->ach[me->ach_n++] = (uint8_t)a;
}

/* what crafting or taking an item counts for */
void ach_item(Person *me, item_t it, int crafted)
{
    if (crafted) {
        int a = it == B_TABLE ? ACH_TABLE : it == I_WOOD_PICK ? ACH_PICKAXE : it == B_FURNACE ? ACH_FURNACE
              : it == I_BREAD ? ACH_BREAD : it == B_CAKE ? ACH_CAKE
              : it == I_COPPER_PICK ? ACH_BETTER_PICK : it == I_WOOD_SWORD ? ACH_SWORD : -1;
        if (a >= 0) sim_achieve(me, a);
    } else if (IS_LOG(it)) sim_achieve(me, ACH_WOOD);
    else if (it == I_LEATHER) sim_achieve(me, ACH_COW);
}

/* once a tick: a minecart ride 1,000 blocks from where it began (in a straight line, as Beta measures), and a ridden
 * pig landing from over 5 blocks up */
void ach_ride_tick(Sim *s, Person *me)
{
    const Mob *m = me->riding ? &s->mob[me->riding - 1] : NULL;
    int cart = m && m->kind == MOB_MINECART, pig = m && m->kind == MOB_PIG;
    if (!cart) me->ach_cart = 0;
    else if (!me->ach_cart) { me->ach_cart = 1; me->ach_cart_x = fx_floor(m->b.x); me->ach_cart_z = fx_floor(m->b.z); }
    else {
        int64_t dx = fx_floor(m->b.x) - me->ach_cart_x, dz = fx_floor(m->b.z) - me->ach_cart_z;
        if (dx * dx + dz * dz >= 1000000) sim_achieve(me, ACH_RAIL);
    }
    if (!pig) me->ach_pig = 0;
    else if (!me->ach_pig || m->b.y > me->ach_pig_top) { me->ach_pig = 1; me->ach_pig_top = m->b.y; }
    if (pig && m->b.on_ground) {
        if (me->ach_pig_top - m->b.y > FXI(5)) sim_achieve(me, ACH_PIG);
        me->ach_pig_top = m->b.y;
    }
}
