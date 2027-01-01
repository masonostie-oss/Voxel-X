/* 0.7: the Nether portal. Flint and steel lights an obsidian frame; standing in the portal takes the player
 * to the Nether, which is the part of the same world from x = NETHER_X0 on, at an eighth of the distance.
 * The far side finds a portal near where the player lands, or builds one. SPDX-License-Identifier: MIT */
#include "sim_int.h"
#include <string.h>


static int is_portal(bid_t id) { return state_base(id) == B_PORTAL; }

/* is the 2 x 3 inside with its lowest, most negative corner at x,y,z (along x when ax, else along z) an empty
 * obsidian frame? Corners are not needed, as in Beta */
static int frame_ok(const World *w, int32_t x, int32_t y, int32_t z, int ax)
{
    int i, j;
    int32_t dx = ax ? 1 : 0, dz = ax ? 0 : 1;
    if (y < W_Y0(w) + 1 || y + 3 >= W_Y1(w)) return 0;
    for (i = 0; i < 2; i++) {
        if (world_get(w, x + dx * i, y - 1, z + dz * i) != B_OBSIDIAN) return 0;
        if (world_get(w, x + dx * i, y + 3, z + dz * i) != B_OBSIDIAN) return 0;
        for (j = 0; j < 3; j++) {                       /* 0.9: fire inside counts as empty: it is what lights it */
            bid_t in = world_get(w, x + dx * i, y + j, z + dz * i);
            if (in != B_AIR && state_base(in) != B_FIRE) return 0;
        }
    }
    for (j = 0; j < 3; j++) {
        if (world_get(w, x - dx, y + j, z - dz) != B_OBSIDIAN) return 0;
        if (world_get(w, x + dx * 2, y + j, z + dz * 2) != B_OBSIDIAN) return 0;
    }
    return 1;
}

static void fill(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int ax)
{
    bid_t st = ax ? B_PORTAL : (bid_t)state_with(B_PORTAL, "axis=z");
    int i, j;
    for (i = 0; i < 2; i++) for (j = 0; j < 3; j++) sim_set_block(w, s, x + (ax ? i : 0), y + j, z + (ax ? 0 : i), st);
}

/* 0.9: lights a frame that the cell x,y,z is inside of (fire there, or flint and steel used in front of it) */
int portal_try(World *w, Sim *s, int32_t x0, int32_t y0, int32_t z0)
{
    int ax, o, dy;
    if (!sim_in_area(s, x0, z0, 3)) return 0;
    for (ax = 1; ax >= 0; ax--) for (o = 0; o >= -1; o--) for (dy = 0; dy >= -2; dy--) {
        int32_t x = x0 + (ax ? o : 0), y = y0 + dy, z = z0 + (ax ? 0 : o);
        if (!frame_ok(w, x, y, z, ax)) continue;
        fill(w, s, x, y, z, ax);
        return 1;
    }
    return 0;
}

/* flint and steel used on a block: lights a frame that the cell in front of the clicked face is inside of */
uint32_t portal_light(World *w, Sim *s, Person *me, const RayHit *r)
{
    uint32_t ev = SIM_EV_LIT;
    if (!portal_try(w, s, r->px, r->py, r->pz)) return 0;   /* 0.9: no frame: fire is lit there instead (core/fire.c) */
    sim_wear(s, me, &ev);
    return ev;
}

/* a portal goes out when its frame is broken: each sheet needs portal or obsidian above, below and to both sides */
void portal_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int ax = strstr(BLOCKS[id].props, "axis=x") != NULL, k;
    const int32_t N[4][3] = { { 0, 1, 0 }, { 0, -1, 0 }, { ax, 0, !ax }, { -ax, 0, -!ax } };
    for (k = 0; k < 4; k++) {
        bid_t n = world_get(w, x + N[k][0], y + N[k][1], z + N[k][2]);
        if (n != B_OBSIDIAN && !is_portal(n)) { sim_set_block(w, s, x, y, z, B_AIR); return; }
    }
}

/* 1.1: a portal's own cell: from any cell of its sheet, down to the lowest, then along its axis to the most negative.
 * 0 if x,y,z is not portal */
static int portal_key(const World *w, int32_t x, int32_t y, int32_t z, int32_t k[3])
{
    bid_t id = world_get(w, x, y, z);
    int ax, n;
    if (!is_portal(id)) return 0;
    ax = strstr(BLOCKS[id].props, "axis=x") != NULL;
    for (n = 0; n < 8 && is_portal(world_get(w, x, y - 1, z)); n++) y--;
    for (n = 0; n < 8 && is_portal(world_get(w, x - ax, y, z - !ax)); n++) { x -= ax; z -= !ax; }
    k[0] = x; k[1] = y; k[2] = z;
    return 1;
}

static int link_find(const Sim *s, const int32_t k[3])
{
    int i;
    for (i = 0; i < s->port_links; i++)
        if (s->port_link[i][0] == k[0] && s->port_link[i][1] == k[1] && s->port_link[i][2] == k[2]) return i;
    return -1;
}

/* 1.1: remembers that portal a leads to portal b, in place of what a led to before */
static void link_set(Sim *s, const int32_t a[3], const int32_t b[3])
{
    int i = link_find(s, a);
    if (i < 0) {
        if (s->port_links < PORT_LINK_MAX) i = s->port_links++;
        else { i = s->port_link_next; s->port_link_next = (uint8_t)((s->port_link_next + 1) % PORT_LINK_MAX); }
    }
    s->port_link[i][0] = a[0]; s->port_link[i][1] = a[1]; s->port_link[i][2] = a[2];
    s->port_link[i][3] = b[0]; s->port_link[i][4] = b[1]; s->port_link[i][5] = b[2];
}

/* once a tick: count the time spent standing in a portal, and go through */
uint32_t portal_tick(World *w, Sim *s, Person *me)
{
    int32_t px = fx_floor(me->pl.x), py = fx_floor(me->pl.y), pz = fx_floor(me->pl.z);
    int in = is_portal(world_get(w, px, py, pz)) || is_portal(world_get(w, px, py + 1, pz)), link;
    if (!in) { me->portal = 0; me->port_cool = 0; return 0; }
    if (me->port_cool || me->port_build) return 0;        /* step out first */
    if (!me->portal) sim_sound(s, SND_PORTAL, px, py, pz, 1);   /* 0.9.1: stepping in, the hum rises */
    if (++me->portal < (s->creative ? 1 : PORTAL_WAIT)) return 0;
    me->portal = 0;
    me->port_cool = 1;
    me->port_build = 1;
    me->riding = 0;
    me->port_has_from = (uint8_t)(portal_key(w, px, py, pz, me->port_from) || portal_key(w, px, py + 1, pz, me->port_from));
    if (me->port_has_from && (link = link_find(s, me->port_from)) >= 0) {   /* 1.1: been through it before: to its partner */
        me->pl.x = FXI(s->port_link[link][3]) + 2048;
        me->pl.z = FXI(s->port_link[link][5]) + 2048;
    } else if (IN_NETHER(px)) {
        int r = s->port_ratio == PORT_RATIO_NEW ? PORT_RATIO_NEW : PORT_RATIO_OLD;   /* 1.2: saved with the world */
        int32_t ox = (px - NETHER_MID) * r, oz = pz, e = sim_edge(s, 0) - 8;   /* 0.9.3: kept inside the overworld;
                                                         * 1.2.3: inside its edge, with room for a frame */
        if (ox < -e) ox = -e;
        if (ox > e) ox = e;
        if (oz < -e / r) oz = -e / r;
        if (oz > e / r) oz = e / r;
        me->pl.x = FXI(ox) + 2048;
        me->pl.z = FXI(oz * r) + 2048;
    } else {
        int sh = s->port_ratio == PORT_RATIO_NEW ? 2 : 3;   /* 1.2: a quarter or an eighth of the distance */
        int32_t ax = px >> sh, az = pz >> sh, e = sim_edge(s, 1) - 8;   /* 1.2.3: inside the Ashlands' edge */
        if (ax < -e) ax = -e;
        if (ax > e) ax = e;
        if (az < -e) az = -e;
        if (az > e) az = e;
        me->pl.x = FXI(NETHER_MID + ax) + 2048;
        me->pl.z = FXI(az) + 2048;
    }
    me->pl.vx = me->pl.vy = me->pl.vz = 0;
    me->digging = 0;
    s->hash = sim_mix(s->hash, 0x9047A100u ^ (uint32_t)px);
    return SIM_EV_PORTAL;
}

/* the first tick the land on the far side is loaded: stand by a portal near there, or build one */
void portal_arrive(World *w, Sim *s, Person *me)
{
    int32_t x = fx_floor(me->pl.x), z = fx_floor(me->pl.z), y, bx, by = NO_Y, bz, i, j, k;   /* 1.6.2: NO_Y, none found */
    int nether = IN_NETHER(x), best = 1 << 30;
    me->port_build = 0;
    for (k = -12; k <= 12; k++) for (i = -12; i <= 12; i++)   /* the nearest portal within 12 blocks */
        for (y = W_Y0(w) + 1; y < W_Y1(w) - 1; y++) {
            int d;
            if (!is_portal(world_get(w, x + i, y, z + k)) || is_portal(world_get(w, x + i, y - 1, z + k))) continue;
            d = i * i + k * k + (y - fx_floor(me->pl.y)) * (y - fx_floor(me->pl.y));
            if (d < best) { best = d; bx = x + i; by = y; bz = z + k; }
        }
    if (by == NO_Y) {                                   /* none: build a frame along x, with room around it */
        if (nether) {
            y = fx_floor(me->pl.y);
            if (y < 40) y = 40;
            if (y > 100) y = 100;
        } else {
            for (y = W_Y1(w) - 6; y > W_Y0(w) + 2; y--) {
                bid_t g = world_get(w, x, y - 1, z);
                if (BLOCKS[g].solid && !BLOCKS[g].liquid) break;
                if (BLOCKS[g].liquid) break;
            }
            if (y > W_Y1(w) - 6) y = W_Y1(w) - 6;
        }
        for (k = -1; k <= 1; k++) for (i = -1; i <= 2; i++) for (j = -1; j <= 3; j++) {
            bid_t b;
            if (k == 0) b = (i == -1 || i == 2 || j == -1 || j == 3) ? B_OBSIDIAN : B_AIR;
            else b = j == -1 ? B_OBSIDIAN : B_AIR;   /* a floor to stand on either side, and room above it */
            if (world_get(w, x + i, y + j, z + k) != b) sim_drop_ent(w, s, x + i, y + j, z + k);   /* 0.9.3: a chest in the way spills */
            sim_set_block(w, s, x + i, y + j, z + k, b);
        }
        fill(w, s, x, y, z, 1);
        bx = x; by = y; bz = z;
    }
    if (me->port_has_from) {                             /* 1.1: the two portals now lead to each other */
        int32_t k[3];
        if (portal_key(w, bx, by, bz, k)) { link_set(s, me->port_from, k); link_set(s, k, me->port_from); }
        me->port_has_from = 0;
    }
    {                                                   /* step out in front of it: the side across its sheet */
        int ax = strstr(BLOCKS[world_get(w, bx, by, bz)].props, "axis=x") != NULL;
        int32_t fx = bx + !ax, fz = bz + ax;
        if (BLOCKS[world_get(w, fx, by, fz)].solid || BLOCKS[world_get(w, fx, by + 1, fz)].solid) { fx = bx - !ax; fz = bz - ax; }
        me->pl.x = FXI(fx) + 2048;
        me->pl.y = FXI(by);
        me->pl.z = FXI(fz) + 2048;
    }
    me->pl.vx = me->pl.vy = me->pl.vz = 0;
    me->fall_top = me->pl.y;
}

/* 1.9.8: the three realms' names on the screen (Mason, December 30). The Outer Realm comes in 4.0 */
int realm_of(int32_t x) { return IN_NETHER(x) ? REALM_MOLTEN : REALM_SURFACE; }
const char *realm_name(int realm)
{
    static const char *const NAME[3] = { "Surface Realm", "Molten Realm", "Outer Realm" };
    return NAME[realm >= 0 && realm < 3 ? realm : 0];
}
