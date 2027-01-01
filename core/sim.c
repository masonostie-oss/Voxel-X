/* The simulation step: one 50 ms tick, driven only by a SimIn record. SPDX-License-Identifier: MIT */
#include "core.h"
#include <stdlib.h>
#include "sim_int.h"
#include <string.h>

/* 0.9.4: the CRC-32 of v's 4 bytes (low first) after crc, as ow_crc32 gives it, a word at a time (four tables, one
 * per byte place): a blast mixes 4 of these for every block it takes, and on the DSi each was a call that walked a
 * byte buffer a byte at a time */
static uint32_t mix32(uint32_t crc, uint32_t v)
{
    static uint32_t t[4][256];
    if (!t[0][1]) {
        uint32_t i, k, c;
        for (i = 0; i < 256; i++) {
            for (c = i, k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[0][i] = c;
        }
        for (i = 0; i < 256; i++) for (k = 1; k < 4; k++) t[k][i] = t[0][t[k - 1][i] & 0xFF] ^ (t[k - 1][i] >> 8);
    }
    v ^= ~crc;
    return ~(t[3][v & 0xFF] ^ t[2][(v >> 8) & 0xFF] ^ t[1][(v >> 16) & 0xFF] ^ t[0][v >> 24]);
}
static uint32_t mix_edit(uint32_t h, int32_t x, int32_t y, int32_t z, uint32_t id)
{
    return mix32(mix32(mix32(mix32(h, (uint32_t)x), (uint32_t)y), (uint32_t)z), id);
}
static void respawn(Sim *s, Person *me);
static uint32_t rand_next(Sim *s) { s->rng = s->rng * 1103515245u + 12345u; return s->rng >> 16; }

uint8_t sim_machine = OW_PC;
OW_LIMITS_TABLE(GAME_LIMITS)

/* 2.0.1: the nearest of several players (sim_int.h's sim_nearest and sim_near answer by themselves with one) */
Person *sim_nearest_of(Sim *s, fx32 x, fx32 y, fx32 z)
{
    int64_t best = 0;
    int i, at = 0;
    for (i = 0; i < s->people; i++) {
        const Player *p = &s->who[i].pl;
        int64_t dx = p->x - (int64_t)x, dy = p->y - (int64_t)y, dz = p->z - (int64_t)z, d = (dx * dx >> 12) + (dy * dy >> 12) + (dz * dz >> 12);
        if (!i || d < best) { best = d; at = i; }
    }
    return &s->who[at];
}
const Person *sim_near_of(const Sim *s, int32_t x, int32_t z)
{
    int64_t best = 0;
    int i, at = 0;
    for (i = 0; i < s->people; i++) {
        int64_t dx = fx_floor(s->who[i].pl.x) - (int64_t)x, dz = fx_floor(s->who[i].pl.z) - (int64_t)z, d = dx * dx + dz * dz;
        if (!i || d < best) { best = d; at = i; }
    }
    return &s->who[at];
}

/* 2.0.1: a player as they start: well, fed, and with nothing but a creative player's first blocks */
static void person_init(Person *me, int creative)
{
    int i;
    memset(me, 0, sizeof(*me));
    me->health = HEALTH_MAX;
    me->air = AIR_MAX;
    me->food = FOOD_MAX;
    if (creative)
        for (i = 0; i < HOTBAR_N && CREATIVE_ITEMS[i]; i++) { me->inv.s[i].item = CREATIVE_ITEMS[i]; me->inv.s[i].count = 1; }
}

/* 2.0.1: one more player, where the world begins; NULL when it holds all it can */
Person *sim_join(Sim *s)
{
    Person *me;
    if (s->people >= LIM(s, people)) return NULL;
    me = &s->who[s->people++];
    person_init(me, s->creative);
    respawn(s, me);
    return me;
}

void sim_init(Sim *s, int creative)
{
    memset(s, 0, sizeof(*s));
    s->people = 1;
    s->machine = sim_machine;
    person_init(HOST(s), creative);
    s->creative = (uint8_t)creative;
    memcpy(s->rules, RULE_START, RULE_N);             /* 1.8.3: World settings as the game always was */
    s->rng = 0x5EED;
    s->difficulty = DIFF_NORMAL;                        /* 0.9.7 */
    s->port_ratio = PORT_RATIO_OLD;                     /* 1.2: a new world's screen sets PORT_RATIO_NEW */
    s->nplayers = 1;                                    /* 1.2: the players list, with the one player in it */
    s->player_list[0].id = 1;
    memcpy(s->player_list[0].name, "Player", 7);
}

/* is the land a tick works on, land columns each way from me, all here? */
static int land_ready(const World *w, const Person *me, int land)
{
    int32_t cx = floor_shift(fx_floor(me->pl.x), 4), cz = floor_shift(fx_floor(me->pl.z), 4);
    int dx, dz;
    for (dz = -land; dz <= land; dz++) for (dx = -land; dx <= land; dx++)
        if (!world_deep_ready(w, cx + dx, cz + dz, fx_floor(me->pl.y))) return 0;   /* 1.6.5: loaded, its deep ground made */
    return 1;
}
int sim_ready(const World *w, const Sim *s) { return land_ready(w, HOST(s), LIM(s, land)); }

/* 1.6.5: how low a tick works: in a tall world's deep ground SIM_DEEP under the player, so what waits to be made
 * further down never changes a run */
static int32_t area_floor(const World *w, const Person *me)
{
    int32_t y = fx_floor(me->pl.y) - SIM_DEEP;
    if (!W_DEEP(w, floor_shift(fx_floor(me->pl.x), 4)) || y < W_Y0(w)) return W_Y0(w);
    return y;
}

item_t sim_held(const Person *me)
{
    const Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    return k->count ? k->item : 0;
}

/* 1.6.4: what the held thing works as: nothing (a bare hand) when it is a worn-out tool */
item_t sim_held_tool(const Person *me)
{
    const Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    return k->count && !SLOT_WORN(k) ? k->item : 0;
}

BlockEnt *sim_ent(Sim *s, int32_t x, int32_t y, int32_t z)
{
    int i;
    for (i = 0; i < ENT_MAX; i++) {
        BlockEnt *e = &s->ent[i];
        if (e->kind && e->x == x && e->y == y && e->z == z) return e;
    }
    return NULL;
}

int can_reach_table(const Person *me) { return me->open == OPEN_TABLE; }
static int at_station(const Person *me, int table) { return !table || (table == 1 ? me->open == OPEN_TABLE : me->open == OPEN_STONECUTTER); }

/* ---- 0.8: signs. The text sits in the block entity's slots, three letters to a slot: count, then used's
 * low and high bytes. A line's letters run from its first column with no gaps, so a slot that holds any
 * letter has one in count (an empty count would make the save skip the slot). Such a slot is marked as
 * holding signs (item B_SIGN), so the save keeps it under a name it knows. burn is the line being written. */
static int sign_get(const BlockEnt *e, int i)
{
    const Slot *k = &e->s[i / 3];
    return i % 3 == 0 ? k->count : i % 3 == 1 ? (k->used & 255) : (k->used >> 8);
}

static void sign_set(BlockEnt *e, int i, int c)
{
    Slot *k = &e->s[i / 3];
    if (i % 3 == 0) k->count = (uint8_t)c;
    else if (i % 3 == 1) k->used = (uint16_t)((k->used & 0xFF00) | c);
    else k->used = (uint16_t)((k->used & 0x00FF) | (c << 8));
    if (k->count || k->used) k->item = B_SIGN;          /* the oak sign's name, whatever the sign's wood: only a mark */
    else memset(k, 0, sizeof(*k));
}

void (*sign_words)(int n, char out[SIGN_LINES][SIGN_COLS + 1]);
void sign_number(BlockEnt *e, int n) { sign_set(e, 0, '#'); sign_set(e, 1, '0' + n / 10); sign_set(e, 2, '0' + n % 10); e->burn_max = 1; }   /* burn_max: the mark of a numbered one */
int sign_numbered(const BlockEnt *e)                    /* 1.9.9 */
{
    int a, b;
    if (!e || e->kind != ENT_SIGN || sign_get(e, 0) != '#' || sign_get(e, 3) || !(e->burn_max & 1)) return -1;
    a = sign_get(e, 1) - '0'; b = sign_get(e, 2) - '0';
    return a >= 0 && a <= 9 && b >= 0 && b <= 9 ? a * 10 + b : -1;
}

int sign_char(const BlockEnt *e, int i)
{
    int c;
    if (!e || e->kind != ENT_SIGN || i < 0 || i >= SIGN_CHARS) return ' ';
    c = sign_get(e, i);
    return c >= 32 && c < 127 ? c : ' ';
}

int sign_line(const BlockEnt *e, int line, char out[SIGN_COLS + 1])
{
    int n = 0, say = sign_words ? sign_numbered(e) : -1;
    if (say >= 0 && line >= 0 && line < SIGN_LINES) {   /* 1.9.9 */
        char t[SIGN_LINES][SIGN_COLS + 1];
        memset(t, 0, sizeof(t));
        sign_words(say, t);
        if (out) memcpy(out, t[line], SIGN_COLS + 1);
        return (int)strlen(t[line]);
    }
    if (e && e->kind == ENT_SIGN && line >= 0 && line < SIGN_LINES)
        while (n < SIGN_COLS && sign_get(e, line * SIGN_COLS + n)) {
            if (out) out[n] = (char)sign_char(e, line * SIGN_COLS + n);
            n++;
        }
    if (out) out[n] = 0;
    return n;
}

int sign_facing(bid_t id, int *wall)
{
    int b = state_base(id);
    const char *p = BLOCKS[id].props, *f;
    static const char *const DIRS[4] = { "south", "north", "east", "west" };
    int d;
    if (!IS_SIGN(b)) return -1;
    if (wall) *wall = IS_WALL_SIGN(b);
    f = p ? strstr(p, IS_SIGN_POST(b) ? "rotation=" : "facing=") : NULL;
    if (!f) return 0;
    f += IS_SIGN_POST(b) ? 9 : 7;
    if (*f >= '0' && *f <= '9') {                       /* 0.9.7: turned between the four ways: the nearest of them */
        static const uint8_t NEAR[4] = { 0, 3, 1, 2 };   /* south, west, north, east */
        int r = f[0] - '0';
        if (f[1] >= '0' && f[1] <= '9') r = r * 10 + f[1] - '0';
        return NEAR[((r + 1) >> 2) & 3];
    }
    for (d = 0; d < 4; d++) if (!strncmp(f, DIRS[d], strlen(DIRS[d]))) return d;
    return 0;
}

int sign_rot16(bid_t id)                                /* 0.9.7 */
{
    static const uint8_t R[4] = { 0, 8, 12, 4 };        /* south, north, east, west */
    int wall = 0, d = sign_facing(id, &wall);
    const char *f;
    if (d < 0) return -1;
    if (!wall && BLOCKS[id].props && (f = strstr(BLOCKS[id].props, "rotation=")) != NULL && f[9] >= '0' && f[9] <= '9') {
        int r = f[9] - '0';
        if (f[10] >= '0' && f[10] <= '9') r = r * 10 + f[10] - '0';
        return r & 15;
    }
    return R[d];
}

uint16_t sign_ink(const BlockEnt *e)                    /* 0.9.7 */
{
    int c = e ? e->cook & 31 : 0;
    const uint8_t *k;
    if (!c || c > 16) return 0x0422;                    /* the old writing: RGB 2, 1, 1 of 31 */
    k = WOOL_RGB[c - 1];
    return (uint16_t)((k[2] >> 3) << 10 | (k[1] >> 3) << 5 | (k[0] >> 3));
}

int sign_glows(const BlockEnt *e) { return e && e->kind == ENT_SIGN && (e->cook & SIGN_GLOW); }   /* 0.9.7 */

/* 0.9.7: the use button on a sign, past Beta: a dye colours its writing, glowstone dust makes it glow (each takes one,
 * and nothing if the sign already shows it), anything else opens it to write on again. 0: not a sign with writing */
static uint32_t sign_use(World *w, Sim *s, Person *me, Slot *k, item_t it, int32_t x, int32_t y, int32_t z)
{
    BlockEnt *e = sim_ent(s, x, y, z);
    int c = it ? dye_color(it) : -1;
    if (!e || e->kind != ENT_SIGN) return 0;
    if (sign_numbered(e) >= 0) return SIM_EV_CLICK;    /* 1.9.9: the tutorial's own words stay */
    if (c >= 0 || it == I_GLOWSTONE_DUST) {
        int was = e->cook;
        if (c >= 0) e->cook = (uint16_t)((e->cook & ~31) | (c + 1));
        else e->cook |= SIGN_GLOW;
        if (e->cook == was) return 0;
        if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
        s->hash = mix32(s->hash, 0x5160D000u ^ e->cook);
        sim_sound_block(s, SND_PLACE, world_get(w, x, y, z), x, y, z);
        return SIM_EV_CLICK;
    }
    e->burn = 0;                                        /* writing starts again on the first line */
    me->open = OPEN_SIGN;
    me->open_x = x; me->open_y = y; me->open_z = z;
    return SIM_EV_OPEN_SIGN;
}

/* a letter typed into the open sign: 8 rubs out the last letter of the line, 10 goes to the next line, 11 back
 * to the one before (both wrap round, as in Beta), anything printable is added to the line if it has room */
static void sign_type(Sim *s, Person *me, int c)
{
    BlockEnt *e = me->open == OPEN_SIGN ? sim_ent(s, me->open_x, me->open_y, me->open_z) : NULL;
    int line, len;
    if (!e || e->kind != ENT_SIGN) return;
    line = e->burn % SIGN_LINES;
    len = sign_line(e, line, NULL);
    if (c == 8) { if (len) sign_set(e, line * SIGN_COLS + len - 1, 0); }
    else if (c == 10) e->burn = (uint16_t)((line + 1) % SIGN_LINES);
    else if (c == 11) e->burn = (uint16_t)((line + SIGN_LINES - 1) % SIGN_LINES);
    else if (c >= 32 && c < 127 && len < SIGN_COLS) sign_set(e, line * SIGN_COLS + len, c);
}

/* 0.9.7: large chests */
static const int8_t PAIR_DX[5] = { 0, -1, 1, 0, 0 }, PAIR_DZ[5] = { 0, 0, 0, -1, 1 };
int chest_pair(const World *w, int32_t x, int32_t y, int32_t z)
{
    int d;
    if (y < W_Y0(w) || y >= W_Y1(w) || state_base(world_get(w, x, y, z)) != B_CHEST) return CHEST_PAIR_NONE;
    for (d = 1; d <= 4; d++) if (state_base(world_get(w, x + PAIR_DX[d], y, z + PAIR_DZ[d])) == B_CHEST) return d;
    return CHEST_PAIR_NONE;
}

Slot *sim_slot(Sim *s, Person *me, int n)
{
    BlockEnt *e;
    if (n >= 0 && n < INV_N) return &me->inv.s[n];
    if (n >= SLOT_ARMOR && n < SLOT_ARMOR + ARMOR_N) return &me->armor[n - SLOT_ARMOR];   /* 0.7.1 */
    if (n < SLOT_C || (me->open != OPEN_CHEST && me->open != OPEN_FURNACE && me->open != OPEN_DISPENSER)) return NULL;
    if (me->open == OPEN_CHEST && me->open_pair >= 1 && me->open_pair <= 4) {   /* 0.9.7: a large chest, top half first */
        int i = n - SLOT_C, d = me->open_pair, top_other = d == CHEST_PAIR_WEST || d == CHEST_PAIR_NORTH;
        if (i >= 2 * CHEST_N) return NULL;
        if (top_other == (i < CHEST_N)) e = sim_ent(s, me->open_x + PAIR_DX[d], me->open_y, me->open_z + PAIR_DZ[d]);
        else e = sim_ent(s, me->open_x, me->open_y, me->open_z);
        return e && e->kind == ENT_CHEST ? &e->s[i % CHEST_N] : NULL;
    }
    e = sim_ent(s, me->open_x, me->open_y, me->open_z);
    if (!e || n - SLOT_C >= (e->kind == ENT_CHEST || e->kind == ENT_CART ? CHEST_N : e->kind == ENT_DISPENSER ? DISPENSER_N : 3)) return NULL;   /* 0.9: a storage cart's 27, a dispenser's 9 */
    return &e->s[n - SLOT_C];
}

/* ---- items on the ground ----
 * Drops near the player (the 3 x 3 columns a tick always has) fall and can be picked up;
 * farther ones wait where they are, so a run is the same at any view distance. */
static int near_player(const Sim *s, fx32 x, fx32 z)
{
    const Person *me = HOST(s);
    int land = LIM(s, land);
    int32_t dx = floor_shift(fx_floor(x), 4) - floor_shift(fx_floor(me->pl.x), 4);
    int32_t dz = floor_shift(fx_floor(z), 4) - floor_shift(fx_floor(me->pl.z), 4);
    return dx >= -land && dx <= land && dz >= -land && dz <= land;
}

static void drop_spawn(Sim *s, fx32 x, fx32 y, fx32 z, const Slot *k, int wait)
{
    const ItemInfo *t = k->count ? item_info(k->item) : NULL;
    Slot left = *k;
    Drop *d;
    int i, free = -1, most = LIM(s, drops);
    if (!t) return;
    for (i = 0; i < most && left.count; i++) {   /* join a stack of the same thing close by */
        fx32 dx, dy, dz;
        int room;
        d = &s->drop[i];
        if (!d->k.count) { if (free < 0) free = i; continue; }
        if (d->k.item != left.item || d->k.used != left.used) continue;
        dx = d->x - x; dy = d->y - y; dz = d->z - z;
        if (dx < -FX_ONE || dx > FX_ONE || dy < -FX_ONE || dy > FX_ONE || dz < -FX_ONE || dz > FX_ONE) continue;
        room = t->stack - d->k.count;
        if (room <= 0) continue;
        if (room > left.count) room = left.count;
        d->k.count = (uint8_t)(d->k.count + room);
        left.count = (uint8_t)(left.count - room);
        d->age = 0;
        if (d->wait < wait) d->wait = (uint8_t)wait;
    }
    if (!left.count) return;
    if (free < 0) {                                   /* all in use: one left behind far away goes, else the oldest */
        int64_t far = 0;
        for (i = 0; i < most; i++) {
            const Person *me = sim_near(s, fx_floor(s->drop[i].x), fx_floor(s->drop[i].z));
            int64_t dx = fx_floor(s->drop[i].x) - fx_floor(me->pl.x), dz = fx_floor(s->drop[i].z) - fx_floor(me->pl.z), dd = dx * dx + dz * dz;
            if (dd > far && !near_player(s, s->drop[i].x, s->drop[i].z)) { far = dd; free = i; }
        }
        if (free < 0) for (free = 0, i = 1; i < most; i++) if (s->drop[i].age > s->drop[free].age) free = i;
    }
    d = &s->drop[free];
    memset(d, 0, sizeof(*d));
    d->x = x; d->y = y; d->z = z;
    d->k = left;
    d->k.pad = 0;
    d->wait = (uint8_t)wait;
}

/* a whole stack into the inventory; tools keep their wear. Returns how many did not fit */
static int pick_up(Person *me, const Slot *k)
{
    const ItemInfo *t = item_info(k->item);
    int i, left = k->count;
    if (!t) return 0;
    if (t->stack > 1) return slots_add(me->inv.s, INV_N, k->item, k->count);
    for (i = 0; i < INV_N && left; i++)                /* 0.8.1: one to a slot (3 signs crafted with full pockets) */
        if (!me->inv.s[i].count) { me->inv.s[i] = *k; me->inv.s[i].count = 1; me->inv.s[i].pad = 0; left--; }
    return left;
}

/* one item into the pockets; returns 1 if there was no room */
static int pick_up_item(Person *me, item_t it) { return slots_add(me->inv.s, INV_N, it, 1) != 0; }

static int in_area(const Sim *s, int32_t x, int32_t z, int margin);
int block_top16(bid_t id)
{
    const BlockInfo *b = &BLOCKS[id];
    int i, top = 0;
    if (!b->solid) return 0;
    if (!b->shape) return 16;
    if (b->shape == SHAPE_CHEST) return 14;
    for (i = 0; i < SHAPES[b->shape].n; i++) if (SHAPES[b->shape].box[i][4] > top) top = SHAPES[b->shape].box[i][4];
    return top * 4;
}
static fx32 block_top(bid_t id) { return block_top16(id) * 256; }   /* height of the top of a solid block, 0..1 */

/* 1.9.8: an item in a whole block with another right above it climbed up through solid ground, a block a tick, until it lay
 * on a roof. It now comes out at the side nearest to it that is open; with none open it climbs as before */
static int drop_aside(const World *w, const Sim *s, Drop *d, int32_t cy)
{
    int32_t x = fx_floor(d->x), z = fx_floor(d->z);
    fx32 best = FXI(2), bx = 0, bz = 0;
    int k;
    if (cy + 1 >= W_Y1(w) || block_top(world_get(w, x, cy + 1, z)) != FX_ONE) return 0;
    for (k = 0; k < 4; k++) {
        int32_t nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
        fx32 off = k == 0 ? FXI(x + 1) - d->x : k == 1 ? d->x - FXI(x) : k == 2 ? FXI(z + 1) - d->z : d->z - FXI(z);
        if (off >= best || !in_area(s, nx, nz, 0) || block_top(world_get(w, nx, cy, nz))) continue;
        best = off;
        bx = k == 0 ? FXI(x + 1) + 512 : k == 1 ? FXI(x) - 512 : d->x;
        bz = k == 2 ? FXI(z + 1) + 512 : k == 3 ? FXI(z) - 512 : d->z;
    }
    if (best == FXI(2)) return 0;
    d->x = bx; d->z = bz; d->vy = 0;
    return 1;
}

static uint32_t drops_tick(World *w, Sim *s)
{
    uint32_t ev = 0;
    int i, p;
    for (i = 0; i < DROP_MAX; i++) {
        Drop *d = &s->drop[i];
        fx32 ny, top;
        int32_t cy;
        if (!d->k.count) continue;
        if (!near_player(s, d->x, d->z) || fx_floor(d->y) < s->area_y0) continue;   /* 1.6.5: or under where the tick works */
        if (++d->age >= DROP_AGE) { memset(d, 0, sizeof(*d)); continue; }   /* 1.9.8: only near you: what you left behind waits for you */
        if (d->wait) d->wait--;
        cy = fx_floor(d->y);
        top = block_top(world_get(w, fx_floor(d->x), cy, fx_floor(d->z)));
        if (top == FX_ONE && drop_aside(w, s, d, cy)) { }   /* 1.9.8: buried under a ceiling: out at the side */
        else if (top && d->y < FXI(cy) + top) {      /* inside a block (one was placed on it): pop out on top */
            d->y = FXI(cy) + top;
            d->vy = 0;
        } else {
            d->vy = d->vy - 160 < -2048 ? -2048 : d->vy - 160;
            ny = d->y + d->vy;
            cy = fx_floor(ny);
            top = block_top(world_get(w, fx_floor(d->x), cy, fx_floor(d->z)));
            if (top && ny < FXI(cy) + top) { ny = FXI(cy) + top; d->vy = 0; }
            d->y = ny;
            if (d->y < FXI(W_Y0(w) - 16)) { memset(d, 0, sizeof(*d)); continue; }   /* 1.6.5: under the world's own floor, not 0's */
        }
        for (p = 0; p < s->people && d->k.count && !d->wait; p++) {
            Person *me = &s->who[p];
            if (!me->health) continue;
            fx32 dx = d->x - me->pl.x, dy = d->y - me->pl.y, dz = d->z - me->pl.z;
            if (dx > -6144 && dx < 6144 && dz > -6144 && dz < 6144 && dy > -FX_ONE && dy < FXI(2)) {
                int left = pick_up(me, &d->k);
                if (left < d->k.count) {
                    ach_item(me, d->k.item, 0);          /* 0.9.3 */
                    ev |= sim_told(s, me, SIM_EV_PICKED);
                    s->hash = mix32(s->hash, 0xB0000000u | d->k.item);
                }
                if (left) d->k.count = (uint8_t)left;
                else memset(d, 0, sizeof(*d));
            }
        }
    }
    return ev;
}

/* everything in a block's chest or furnace, or the player's pockets, onto the ground */
static void spill(Sim *s, fx32 x, fx32 y, fx32 z, Slot *k, int n, int wait)
{
    int i;
    for (i = 0; i < n; i++) if (k[i].count) {
        drop_spawn(s, x + (fx32)(rand_next(s) % 2048) - 1024, y, z + (fx32)(rand_next(s) % 2048) - 1024, &k[i], wait);
        memset(&k[i], 0, sizeof(k[i]));
    }
}

void sim_spill(Sim *s, fx32 x, fx32 y, fx32 z, Slot *k, int n) { spill(s, x, y, z, k, n, 10); }   /* 0.9 */

/* ---- block updates (0.5): flowing water and lava, falling sand and gravel, plants losing their ground ----
 * An edit queues its cell and the 6 around it. A queued cell is only looked at and updated while it is
 * in the 3 x 3 columns around the player (with a block of margin, so its neighbours are loaded too);
 * farther ones wait, so a run is the same at any view distance. */
/* sim_ready checked the columns around where the player stood when the tick began; moving during the tick
 * must not pull an unloaded column in, or the outcome would depend on how far the world is loaded */
#define LAND_N(s) (2 * LIM(s, land) + 1)               /* 2.0.1: how many columns across: 3 */
static int32_t near_x0(const Sim *s) { return (s->area_cx - LIM(s, land)) * 16; }
static int32_t near_z0(const Sim *s) { return (s->area_cz - LIM(s, land)) * 16; }
static int in_area(const Sim *s, int32_t x, int32_t z, int margin)     /* inside the 3 x 3, less margin blocks */
{
    int32_t x0 = near_x0(s), z0 = near_z0(s), wide = LAND_N(s) * 16;
    return x >= x0 + margin && x < x0 + wide - margin && z >= z0 + margin && z < z0 + wide - margin;
}
/* 1.6.5: and no lower than the tick works (Sim.area_y0) */
static int in_area3(const Sim *s, int32_t x, int32_t y, int32_t z, int margin) { return y >= s->area_y0 && in_area(s, x, z, margin); }

static int update_delay_of(bid_t id)
{
    const BlockInfo *b = &BLOCKS[id];
    int r = rs_delay(id);
    if (r) return r;                                    /* 0.7: redstone parts, pistons, doors, portals */
    if ((r = fire_delay(id)) != 0) return r;            /* 0.9: fire, and TNT looking for power */
    if (state_base(id) == B_BED) return 1;              /* 0.8: is its other half still there? */
    if (b->liquid == LIQ_WATER) return 5;
    if (b->liquid == LIQ_LAVA) return 30;
    if (b->flags & BF_FALLS) return 2;
    if (b->flags & BF_PLANT) return 1;
    if (state_base(id) == B_FARMLAND || state_base(id) == B_CAKE || id == B_DIRT_PATH) return 1;   /* 0.8: covered over, or nothing under it */
    if (IS_LEAVES(state_base(id)) && !(b->props && strstr(b->props, "persistent=true"))) return 10;   /* 0.7.1: is a log still near? */
    return 0;
}

/* 0.9.4: each state's answer, worked out once: every block change asks it for 7 cells, and on the DSi the redstone,
 * fire and leaf checks (a text search for leaves) cost more than the rest of the change. 255: not yet known */
static int update_delay(bid_t id)
{
    static uint8_t known[STATE_MAX];
    static int ready;
    if (id >= STATE_MAX) return update_delay_of(id);
    if (!ready) { memset(known, 255, sizeof(known)); ready = 1; }
    if (known[id] == 255) known[id] = (uint8_t)update_delay_of(id);
    return known[id];
}

static void schedule(const World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    BlockTick *t;
    int i, d = 0;
    if (y < W_Y0(w) || y >= W_Y1(w)) return;
    if (in_area3(s, x, y, z, 0)) {                     /* loaded for sure: skip blocks that never update */
        d = update_delay(world_get(w, x, y, z));
        if (!d) return;
    }
    for (i = 0; i < s->nticks; i++)
        if (s->tick[i].x == x && s->tick[i].z == z && s->tick[i].y == y) return;
    if (s->nticks >= LIM(s, updates)) {                       /* full: 1.9.8: near the player, the farthest waiting one gives up its
                                                         * place. Half-done flows left behind all over a world used to fill the
                                                         * list for good, and then no sand fell and no water ran anywhere */
        int64_t far = 0;
        int at = -1;
        if (!in_area3(s, x, y, z, 0)) return;
        for (i = 0; i < s->nticks; i++) {
            const Person *me = sim_near(s, s->tick[i].x, s->tick[i].z);
            int64_t dx = s->tick[i].x - fx_floor(me->pl.x), dz = s->tick[i].z - fx_floor(me->pl.z), dd = dx * dx + dz * dz;
            if (dd > far && !in_area(s, s->tick[i].x, s->tick[i].z, 0)) { far = dd; at = i; }
        }
        if (at < 0) return;                            /* all of them near: this one is skipped */
        memmove(&s->tick[at], &s->tick[at + 1], sizeof(s->tick[0]) * (size_t)(s->nticks - 1 - at));
        s->nticks--;
    }
    t = &s->tick[s->nticks++];
    t->x = x; t->z = z; t->y = (int16_t)y;
    t->wait = (uint16_t)d;                              /* 0: look at the block once it is near */
}

void sim_unschedule(Sim *s, int32_t x, int32_t y, int32_t z)   /* 1.9.8: a waiting look at this block is dropped */
{
    int i;
    for (i = 0; i < s->nticks; i++)
        if (s->tick[i].x == x && s->tick[i].z == z && s->tick[i].y == y) {
            memmove(&s->tick[i], &s->tick[i + 1], sizeof(s->tick[0]) * (size_t)(s->nticks - 1 - i));
            s->nticks--;
            return;
        }
}

static void schedule_around(const World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    schedule(w, s, x, y, z);
    schedule(w, s, x + 1, y, z); schedule(w, s, x - 1, y, z);
    schedule(w, s, x, y + 1, z); schedule(w, s, x, y - 1, z);
    schedule(w, s, x, y, z + 1); schedule(w, s, x, y, z - 1);
}

/* every change the rules make goes through here: the world, the run's hash, and the neighbours' turn */
static int set_block(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    bid_t was = world_get(w, x, y, z);
    int was_sign = sign_facing(was, NULL) >= 0, i;
    if (!world_set(w, x, y, z, id)) return 0;
    s->hash = mix_edit(s->hash, x, y, z, id);
    for (i = 0; i < s->people; i++) {
        Person *me = &s->who[i];
        if (me->has_bed && x == me->bed_x && y == me->bed_y && z == me->bed_z
            && (me->spawn_fire ? id != B_CAMPFIRE && id != B_CAMPFIRE_OUT : state_base(id) != B_BED)) me->has_bed = me->spawn_fire = 0;   /* 0.8: the bed is gone (1.8.2: or the campfire; put out, it stays) */
    }
    schedule_around(w, s, x, y, z);
    fire_neighbour_changed(w, s, x, y, z);              /* 0.9 */
    if (BLOCKS[was].liquid == LIQ_WATER && BLOCKS[id].liquid != LIQ_WATER && y + 1 < W_Y1(w)) {
        int k;                                          /* 0.8.2: sugar cane on the ground this water touched looks again */
        for (k = 0; k < 4; k++) {
            int32_t cx = x + (k == 0) - (k == 1), cz = z + (k == 2) - (k == 3);
            if (world_get(w, cx, y + 1, cz) == B_SUGAR_CANE) schedule(w, s, cx, y + 1, cz);
        }
    }
    if (was_sign && sign_facing(id, NULL) < 0) {        /* 0.8: a sign that goes, however it goes, takes its text along */
        BlockEnt *e = sim_ent(s, x, y, z);
        if (e && e->kind == ENT_SIGN) memset(e, 0, sizeof(*e));
    }
    if (BLOCKS[was].level >= PAINT_OLD && state_base(was) == B_PAINTING && id != was)
        home_painting_gone(w, s, x, y, z, was);         /* 0.9.7: a cell of a big painting goes: all of it goes */
    return 1;
}

/* ---- helpers the creatures' rules (core/mob.c) share ---- */
uint32_t sim_rand(Sim *s) { return rand_next(s); }
uint32_t sim_mix(uint32_t h, uint32_t v) { return mix32(h, v); }
int sim_in_area(const Sim *s, int32_t x, int32_t z, int margin) { return in_area(s, x, z, margin); }
int sim_in_area3(const Sim *s, int32_t x, int32_t y, int32_t z, int margin) { return in_area3(s, x, y, z, margin); }
int sim_set_block(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id) { return set_block(w, s, x, y, z, id); }
void sim_schedule(const World *w, Sim *s, int32_t x, int32_t y, int32_t z) { schedule(w, s, x, y, z); }
void sim_schedule_around(const World *w, Sim *s, int32_t x, int32_t y, int32_t z) { schedule_around(w, s, x, y, z); }
void sim_drop_item(Sim *s, fx32 x, fx32 y, fx32 z, item_t it, int n)
{
    Slot k;
    if (n <= 0) return;
    k.item = it; k.count = (uint8_t)n; k.pad = 0; k.used = 0;
    drop_spawn(s, x, y, z, &k, 10);
}
void sim_drop_slot(Sim *s, fx32 x, fx32 y, fx32 z, const Slot *k) { drop_spawn(s, x, y, z, k, 10); }   /* 0.9 */

/* a cell a liquid can run into, or a falling block can drop through */
static int open_cell(bid_t id)
{
    const BlockInfo *b = &BLOCKS[id];
    return id == B_AIR || (!b->solid && (b->flags & (BF_PLANT | BF_ATTACH)));   /* 0.7: redstone parts wash away too */
}

/* 0.9.4: can thin snow lie on this block? As in Beta: a solid full cube, or leaves; never ice, glass, slabs or
 * stairs. Snow that falls, is placed or is generated only goes where this holds, and goes when it stops holding */
int sim_snow_holds(bid_t below)
{
    const BlockInfo *b = &BLOCKS[below];
    return b->solid && !b->shape && !b->liquid && below != B_ICE && (b->opaque || IS_LEAVES(state_base(below)));
}

/* can this plant stand at x,y,z? */
static int plant_ground(const World *w, bid_t plant, int32_t x, int32_t y, int32_t z)
{
    bid_t below = world_get(w, x, y - 1, z);
    int b = state_base(below), i;
    if (plant == B_CACTUS) {                            /* 0.7.3: as in Beta, nothing solid may touch its sides */
        static const int8_t D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (i = 0; i < 4; i++) if (BLOCKS[world_get(w, x + D[i][0], y, z + D[i][1])].solid) return 0;
        return b == B_SAND || b == B_CACTUS;
    }
    if (plant == B_DEAD_BUSH || plant == B_SHORT_DRY_GRASS || plant == B_TALL_DRY_GRASS)   /* 1.7.4: on dry ground of any kind */
        return b == B_SAND || b == B_RED_SAND || (b >= B_TERRACOTTA && b <= B_BLACK_TERRACOTTA)
            || (plant != B_DEAD_BUSH && (b == B_GRASS || b == B_DIRT || b == B_COARSE_DIRT || b == B_PODZOL));
    if (plant == B_CACTUS_FLOWER) return b == B_CACTUS || (BLOCKS[below].solid && BLOCKS[below].opaque);   /* 1.7.4 */
    if (plant == B_BAMBOO)                              /* 1.7.4: on bamboo, or on earth, sand or gravel */
        return b == B_BAMBOO || b == B_GRASS || b == B_DIRT || b == B_PODZOL || b == B_COARSE_DIRT || b == B_ROOTED_DIRT
            || b == B_MYCELIUM || b == B_SAND || b == B_RED_SAND || b == B_GRAVEL;
    if (plant == B_WHEAT) return b == B_FARMLAND;       /* 0.8 */
    if (plant == B_SNOW_LAYER) return sim_snow_holds(below);   /* 0.9.4: as in Beta, leaves hold it too */
    if (plant == B_BROWN_MUSHROOM || plant == B_RED_MUSHROOM || plant == B_AMETHYST_CLUSTER || IS_BUD(plant))   /* 1.3: a cluster too (1.4.1: buds) */
        return BLOCKS[below].solid && BLOCKS[below].opaque;
    if (plant == B_SUGAR_CANE) {                        /* on cane, or on ground that touches water */
        static const int8_t D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        if (b == B_SUGAR_CANE) return 1;
        if (b != B_GRASS && b != B_DIRT && b != B_SAND) return 0;
        for (i = 0; i < 4; i++)
            if (BLOCKS[world_get(w, x + D[i][0], y - 1, z + D[i][1])].liquid == LIQ_WATER) return 1;
        return 0;
    }
    if (IS_TALL_PLANT(plant)) {                         /* 1.7.4: the top stands on its own lower half, the lower half under its top */
        bid_t here = world_get(w, x, y, z);
        if (here == tall_upper(plant)) return b == plant && below != tall_upper(plant);
        if (state_base(here) == plant && state_base(world_get(w, x, y + 1, z)) != plant) return 0;
    }
    return b == B_GRASS || b == B_DIRT || b == B_PODZOL || b == B_COARSE_DIRT || b == B_ROOTED_DIRT || b == B_MYCELIUM;   /* 1.7.4: the new earths too */
}

static void drop_spawn(Sim *s, fx32 x, fx32 y, fx32 z, const Slot *k, int wait);

static void crop_drops(Sim *s, bid_t id, fx32 x, fx32 y, fx32 z);
static void wash_away(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id, bid_t with)
{
    if (state_base(id) == B_WHEAT) {                    /* 0.8 */
        if (!s->creative) crop_drops(s, id, FXI(x) + 2048, FXI(y) + 1024, FXI(z) + 2048);
    } else if ((BLOCKS[id].flags & (BF_PLANT | BF_ATTACH)) && BLOCKS[id].drop && !s->creative
               && id != B_SNOW_LAYER                     /* 0.9.4: as in Beta, thin snow that pops off or washes away leaves nothing */
               && !(IS_TALL_PLANT(state_base(id)) && id == tall_upper((bid_t)state_base(id)))) {   /* 1.7.4: a tall plant's lower half gives it */
        Slot k;
        k.item = BLOCKS[id].drop; k.count = 1; k.pad = 0; k.used = 0;
        drop_spawn(s, FXI(x) + 2048, FXI(y) + 1024, FXI(z) + 2048, &k, 10);
    }
    set_block(w, s, x, y, z, with);
}

/* 0.8.1: as in Beta, water and lava never run into a ladder, a sign or sugar cane (they hold it back), though
 * they wash away torches, wire, flowers and the like. 0.8.2: nor a painting (in Beta it hangs on in the water) */
static int liquid_open(bid_t id)
{
    int b = state_base(id);
    if (b == B_FIRE) return 1;                          /* 0.9.3: as in Beta, water and lava run into fire and put it out */
    return open_cell(id) && b != B_LADDER && !IS_SIGN(b) && b != B_SUGAR_CANE && b != B_PAINTING;
}

/* Beta's rule: a spreading liquid looks up to 4 blocks along the ground for the nearest drop,
 * and runs only the shortest way(s) there. With no drop in reach it spreads every way. */
#define FLOW_LOOK 4
static const int8_t FLOW_D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

static int flow_through(bid_t n, int liq)            /* can the liquid spread into this cell? */
{
    return liquid_open(n) || (BLOCKS[n].liquid == liq && BLOCKS[n].level);
}

static int flow_drop(const World *w, int liq, int32_t x, int32_t y, int32_t z)
{
    bid_t below = world_get(w, x, y - 1, z);
    return y > W_Y0(w) && (liquid_open(below) || BLOCKS[below].liquid == liq);
}

static int flow_cost(const World *w, int liq, int32_t x, int32_t y, int32_t z, int depth, int from)
{
    int i, best = 1000;
    for (i = 0; i < 4; i++) {
        int32_t nx = x + FLOW_D[i][0], nz = z + FLOW_D[i][1];
        int c;
        if (i == (from ^ 1) || !flow_through(world_get(w, nx, y, nz), liq)) continue;   /* no turning back */
        if (flow_drop(w, liq, nx, y, nz)) return depth;
        if (depth < FLOW_LOOK && (c = flow_cost(w, liq, nx, y, nz, depth + 1, i)) < best) best = c;
    }
    return best;
}

static void liquid_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    static const int8_t D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    const BlockInfo *b = &BLOCKS[id];
    int liq = b->liquid, lvl = b->level, step = liq == LIQ_LAVA ? 2 : 1, most = liq == LIQ_LAVA ? 6 : 7, i, next, wanted[4];
    bid_t below;
    if (liq == LIQ_LAVA) {                              /* lava meeting water sets hard */
        for (i = 0; i < 5; i++) {
            bid_t n = i < 4 ? world_get(w, x + D[i][0], y, z + D[i][1]) : world_get(w, x, y + 1, z);
            if (BLOCKS[n].liquid == LIQ_WATER) {
                set_block(w, s, x, y, z, lvl == 0 ? B_OBSIDIAN : B_COBBLE);
                sim_sound(s, SND_FIZZ, x, y, z, 0);       /* 0.9.1 */
                return;
            }
        }
    }
    if (lvl != 0) {                                     /* flowing: as strong as what feeds it, or gone */
        int want = 99, sources = 0, falling = BLOCKS[world_get(w, x, y + 1, z)].liquid == liq;
        bid_t now;
        if (!falling) for (i = 0; i < 4; i++) {
            const BlockInfo *n = &BLOCKS[world_get(w, x + D[i][0], y, z + D[i][1])];
            int nl;
            if (n->liquid != liq) continue;
            nl = n->level == LIQ_FALLING ? 0 : n->level;
            if (!n->level) sources++;
            if (nl + step < want) want = nl + step;
        }
        if (!falling && liq == LIQ_WATER && sources >= 2) {          /* two springs side by side make a third */
            const BlockInfo *u = &BLOCKS[world_get(w, x, y - 1, z)];
            if (u->solid || (u->liquid == LIQ_WATER && !u->level)) want = 0;
        }
        now = falling ? (bid_t)liquid_state(liq, LIQ_FALLING) : want > most ? B_AIR : (bid_t)liquid_state(liq, want);
        if (now != id) {
            set_block(w, s, x, y, z, now);
            if (now == B_AIR) return;
            id = now; lvl = BLOCKS[id].level;
        }
    }
    if (liq == LIQ_WATER && lvl != 0)                   /* 1.8.2: running water puts a campfire out (rain doesn't) */
        for (i = 0; i < 5; i++) {
            int32_t nx = x + (i == 0) - (i == 1), nz = z + (i == 2) - (i == 3), ny = i == 4 ? y - 1 : y;
            if (world_get(w, nx, ny, nz) == B_CAMPFIRE) set_block(w, s, nx, ny, nz, B_CAMPFIRE_OUT);
        }
    below = world_get(w, x, y - 1, z);
    if (y > W_Y0(w) && (liquid_open(below) || (BLOCKS[below].liquid == liq && BLOCKS[below].level && BLOCKS[below].level != LIQ_FALLING))) {
        if (below != B_AIR && !BLOCKS[below].liquid) wash_away(w, s, x, y - 1, z, below, (bid_t)liquid_state(liq, LIQ_FALLING));
        else set_block(w, s, x, y - 1, z, (bid_t)liquid_state(liq, LIQ_FALLING));
        return;                                         /* it falls rather than spreading */
    }
    if (BLOCKS[below].liquid == liq) return;            /* running into a pool */
    next = (lvl == 0 || lvl == LIQ_FALLING) ? step : lvl + step;
    if (next > most) return;
    {
        int cost[4], least = 1000;
        for (i = 0; i < 4; i++) {
            int32_t nx = x + D[i][0], nz = z + D[i][1];
            cost[i] = 1000;
            if (!flow_through(world_get(w, nx, y, nz), liq)) continue;
            cost[i] = flow_drop(w, liq, nx, y, nz) ? 0 : flow_cost(w, liq, nx, y, nz, 1, i);
            if (cost[i] < least) least = cost[i];
        }
        for (i = 0; i < 4; i++) wanted[i] = cost[i] == least;   /* no drop in reach: every way */
    }
    for (i = 0; i < 4; i++) {
        int32_t nx = x + D[i][0], nz = z + D[i][1];
        bid_t n = world_get(w, nx, y, nz);
        const BlockInfo *nb = &BLOCKS[n];
        if (!wanted[i]) continue;
        if (liquid_open(n)) {
            if (n != B_AIR) wash_away(w, s, nx, y, nz, n, (bid_t)liquid_state(liq, next));
            else set_block(w, s, nx, y, nz, (bid_t)liquid_state(liq, next));
        } else if (nb->liquid == liq && nb->level && nb->level != LIQ_FALLING && nb->level > next) {
            set_block(w, s, nx, y, nz, (bid_t)liquid_state(liq, next));
        }
    }
}

/* 0.7.1: leaves more than 4 leaf-steps from any log wither away. Gen trees keep every leaf within 4;
 * leaves the player put down are persistent and never come here */
static int log_near(const World *w, const Sim *s, int32_t x, int32_t y, int32_t z)
{
    static const int8_t D[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    static uint8_t seen[729], dist[729];               /* static: kept off the DSi's small stack */
    static uint16_t q[729];
    int head = 0, tail = 0, i;
    memset(seen, 0, sizeof(seen));
    q[tail] = 4 * 81 + 4 * 9 + 4; dist[tail++] = 0; seen[4 * 81 + 4 * 9 + 4] = 1;
    while (head < tail) {
        int c = q[head], d = dist[head++], cx = c / 81, cy = c / 9 % 9, cz = c % 9;
        for (i = 0; i < 6; i++) {
            int nx = cx + D[i][0], ny = cy + D[i][1], nz = cz + D[i][2], n;
            int base;
            if (nx < 0 || nx > 8 || ny < 0 || ny > 8 || nz < 0 || nz > 8) continue;
            n = nx * 81 + ny * 9 + nz;
            if (seen[n]) continue;
            seen[n] = 1;
            if (!in_area(s, x + nx - 4, z + nz - 4, 0)) return 1;   /* 0.9.3: past the 3 x 3 columns (loaded or not, by the view):
                                                                     * taken as a log, so the leaf stays and runs never differ */
            base = state_base(world_get(w, x + nx - 4, y + ny - 4, z + nz - 4));
            if (IS_LOG(base) || IS_STRIPPED_LOG(base)) return 1;   /* 1.4: a stripped trunk still holds its leaves */
            if (IS_LEAVES(base) && d + 1 < 4) { q[tail] = (uint16_t)n; dist[tail++] = (uint8_t)(d + 1); }
        }
    }
    return 0;
}

static void leaf_check(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int base = state_base(id);
    fx32 cx = FXI(x) + 2048, cy = FXI(y) + 1024, cz = FXI(z) + 2048;
    if (log_near(w, s, x, y, z) || !set_block(w, s, x, y, z, B_AIR)) return;
    if (s->creative) return;
    if (rand_next(s) % 20 == 0)
        sim_drop_item(s, cx, cy, cz, (item_t)WOOD_BLOCK(WOOD_OF(base), WP_SAPLING), 1);
    if (base == B_LEAVES && rand_next(s) % 12 == 0) sim_drop_item(s, cx, cy, cz, I_APPLE, 1);
}

static void block_update(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    const BlockInfo *b = &BLOCKS[id];
    if (b->liquid) { liquid_update(w, s, x, y, z, id); return; }
    if (b->flags & BF_FALLS) {                          /* sand and gravel: a falling block, or straight down if all are in use */
        int32_t ly = y;
        bid_t at;
        if (y <= W_Y0(w) || !(open_cell(at = world_get(w, x, y - 1, z)) || BLOCKS[at].liquid)) return;
        if (in_area3(s, x, y, z, 1)) {
            int i;
            for (i = 0; i < LIM(s, falling) && s->fall[i].id; i++) { }
            if (i < LIM(s, falling)) {
                Fall *f = &s->fall[i];
                f->x = FXI(x) + 2048; f->y = FXI(y); f->z = FXI(z) + 2048; f->vy = 0; f->id = id;
                set_block(w, s, x, y, z, B_AIR);
                return;
            }
        }
        while (ly > W_Y0(w) && (open_cell(at = world_get(w, x, ly - 1, z)) || BLOCKS[at].liquid)) ly--;
        if (ly == y) return;
        set_block(w, s, x, y, z, B_AIR);
        at = world_get(w, x, ly, z);
        if (at != B_AIR && !BLOCKS[at].liquid) wash_away(w, s, x, ly, z, at, id);
        else set_block(w, s, x, ly, z, id);
        return;
    }
    if (state_base(id) == B_BED) { home_bed_update(w, s, x, y, z, id); return; }   /* 0.8 */
    if (fire_update(w, s, x, y, z, id)) return;        /* 0.9 */
    if (rs_update(w, s, x, y, z, id)) return;          /* 0.7 */
    if (IS_LEAVES(state_base(id)) && update_delay(id)) { leaf_check(w, s, x, y, z, id); return; }   /* 0.7.1 */
    if (state_base(id) == B_FARMLAND || id == B_DIRT_PATH) {   /* 0.8: a solid block on farmland (1.4: or a path) turns it back to dirt */
        if (BLOCKS[world_get(w, x, y + 1, z)].solid) set_block(w, s, x, y, z, B_DIRT);
        return;
    }
    if (state_base(id) == B_CAKE) {                     /* 0.8: a cake with nothing under it is lost */
        if (!BLOCKS[world_get(w, x, y - 1, z)].solid) set_block(w, s, x, y, z, B_AIR);
        return;
    }
    if ((b->flags & BF_PLANT) && !plant_ground(w, (bid_t)state_base(id), x, y, z))
        wash_away(w, s, x, y, z, id, B_AIR);           /* no ground: it pops off */
}

/* 0.9.3: a falling block or primed TNT with sideways speed (a blast's push, primed TNT's hop) moves across like Beta's
 * entity: its 0.98 box stops at blocks, drag 0.98 a tick, and 0.7 more while it rests on the ground. One with no
 * sideways speed, the usual case, is left as it was */
void sim_fall_slide(World *w, Fall *f, int grounded)
{
    Player p;
    int hit;
    if (!f->vx && !f->vz) return;
    memset(&p, 0, sizeof(p));
    p.x = f->x; p.y = f->y; p.z = f->z;
    hit = body_push(w, &p, 2007, 4014, f->vx, 0, f->vz);
    f->x = p.x; f->z = p.z;
    if (hit & 1) f->vx = 0;
    if (hit & 2) f->vz = 0;
    f->vx = fx_mul(f->vx, grounded ? 2810 : 4014);      /* 0.98, or 0.98 x 0.7 on the ground */
    f->vz = fx_mul(f->vz, grounded ? 2810 : 4014);
    if (f->vx > -8 && f->vx < 8) f->vx = 0;             /* under 0.002 a tick: it has stopped */
    if (f->vz > -8 && f->vz < 8) f->vz = 0;
}

/* 0.6.1: falling sand and gravel. Like drops, they only move in the 3 x 3 columns. 0.9: and primed TNT */
static uint32_t falls_tick(World *w, Sim *s)
{
    uint32_t ev = 0;
    int i;
    for (i = 0; i < FALL_MAX; i++) {
        Fall *f = &s->fall[i];
        int32_t x, z, cy, ly;
        fx32 ny;
        bid_t at;
        if (!f->id) continue;
        x = fx_floor(f->x); z = fx_floor(f->z);
        if (!in_area3(s, x, fx_floor(f->y), z, 1)) continue;   /* it waits in the air until the player is near */
        if (f->id == B_TNT) { ev |= tnt_fall_tick(w, s, f); continue; }
        if (f->vx || f->vz) { sim_fall_slide(w, f, 0); x = fx_floor(f->x); z = fx_floor(f->z); }   /* 0.9.3: blown sideways */
        f->vy = fx_mul(f->vy - 164, 4014);               /* gravity 0.04 a tick, drag 0.98 */
        if (f->vy < -FX_ONE) f->vy = -FX_ONE;            /* never more than a block a tick, so no floor is skipped */
        ny = f->y + f->vy;
        if (f->vy > 0) {                                /* 0.9.3: thrown up by a blast: a block above stops it */
            cy = fx_floor(ny + FX_ONE - 1);
            if (cy >= W_Y1(w) || BLOCKS[world_get(w, x, cy, z)].solid) f->vy = 0;
            else f->y = ny;
            continue;
        }
        cy = fx_floor(ny);
        at = world_get(w, x, cy, z);
        if (cy >= W_Y0(w) && (open_cell(at) || BLOCKS[at].liquid)) { f->y = ny; continue; }
        ly = cy + 1;                                    /* it lands on top of cy */
        at = world_get(w, x, ly, z);
        if (ly < W_Y1(w) && (at == B_AIR || BLOCKS[at].liquid)) set_block(w, s, x, ly, z, f->id);
        else if (ly < W_Y1(w) && open_cell(at)) wash_away(w, s, x, ly, z, at, f->id);
        else sim_drop_item(s, f->x, f->y, f->z, f->id, 1);   /* something took its place: it breaks into an item */
        s->hash = mix32(s->hash, 0xFA000000u ^ (uint32_t)ly ^ ((uint32_t)x << 8) ^ ((uint32_t)z << 20));
        memset(f, 0, sizeof(*f));
    }
    return ev;
}

static void updates_tick(World *w, Sim *s)
{
    BlockTick due[TICK_STEP];
    int i, k = 0, nd = 0;
    fire_tick_begin();                                  /* 0.9 */
    for (i = 0; i < s->nticks; i++) {
        BlockTick t = s->tick[i];
        if (in_area3(s, t.x, t.y, t.z, 1)) {
            if (!t.wait) {                              /* queued from afar: now it can be looked at */
                t.wait = (uint16_t)update_delay(world_get(w, t.x, t.y, t.z));
                if (!t.wait) continue;
            }
            if (t.wait > 1) t.wait--;
            else if (nd < LIM(s, updates_tick)) { due[nd++] = t; continue; }
        }
        s->tick[k++] = t;
    }
    s->nticks = (uint16_t)k;
    for (i = 0; i < nd; i++) block_update(w, s, due[i].x, due[i].y, due[i].z);
}

/* ---- buckets ---- */
static void hand_over(Sim *s, Person *me, Slot *k, item_t it)     /* the held stack becomes it (one of a stack of buckets: it goes in the pockets) */
{
    Slot one;
    if (s->creative) return;
    if (k->count <= 1) { k->item = it; k->count = 1; k->used = 0; return; }
    k->count--;
    if (pick_up_item(me, it)) {
        one.item = it; one.count = 1; one.pad = 0; one.used = 0;
        drop_spawn(s, me->pl.x, me->pl.y + 1024, me->pl.z, &one, 40);
    }
}

static uint32_t use_bucket(World *w, Sim *s, Person *me, Slot *k, item_t it, const RayHit *solid)
{
    if (it == I_BUCKET && solid->hit && world_get(w, solid->x, solid->y, solid->z) == B_POWDER_SNOW) {   /* 1.7.6: scooped up */
        if (!set_block(w, s, solid->x, solid->y, solid->z, B_AIR)) return 0;
        hand_over(s, me, k, I_POWDER_SNOW_BUCKET);
        return SIM_EV_BUCKET;
    }
    if (it == I_POWDER_SNOW_BUCKET) {                   /* 1.7.6: and set down again where a block could go */
        int32_t x = solid->px, y = solid->py, z = solid->pz;
        bid_t at;
        if (!solid->hit || y < W_Y0(w) || y >= W_Y1(w)) return 0;
        at = world_get(w, x, y, z);
        if (!open_cell(at) && !(BLOCKS[at].flags & BF_REPLACE)) return 0;
        if (!set_block(w, s, x, y, z, B_POWDER_SNOW)) return 0;
        hand_over(s, me, k, I_BUCKET);
        return SIM_EV_BUCKET;
    }
    if (it == I_BUCKET) {
        RayHit r = player_raycast_liquid(w, &me->pl);
        bid_t id;
        if (!r.hit) return 0;
        id = world_get(w, r.x, r.y, r.z);
        if (!BLOCKS[id].liquid || BLOCKS[id].level) return 0;   /* only a source fills a bucket */
        set_block(w, s, r.x, r.y, r.z, B_AIR);
        hand_over(s, me, k, BLOCKS[id].liquid == LIQ_WATER ? I_WATER_BUCKET : I_LAVA_BUCKET);
        return SIM_EV_BUCKET;
    } else {
        int32_t x = solid->px, y = solid->py, z = solid->pz;
        bid_t at;
        if (!solid->hit || y < W_Y0(w) || y >= W_Y1(w)) return 0;
        at = world_get(w, solid->x, solid->y, solid->z);
        if (BLOCKS[at].flags & BF_REPLACE) { x = solid->x; y = solid->y; z = solid->z; }
        at = world_get(w, x, y, z);
        if (!open_cell(at) && !BLOCKS[at].liquid && state_base(at) != B_FIRE) return 0;   /* 0.9.3: poured over fire, as in Beta */
        if (it == I_WATER_BUCKET && IN_NETHER(x)) {         /* 0.7.2: water poured in the Nether dries up at once */
            s->hash = sim_mix(s->hash, 0xD7000000u ^ (uint32_t)y);
            hand_over(s, me, k, I_BUCKET);
            return SIM_EV_BUCKET;
        }
        if (at != B_AIR && !BLOCKS[at].liquid) wash_away(w, s, x, y, z, at, (bid_t)(it == I_WATER_BUCKET ? B_WATER : B_LAVA));
        else set_block(w, s, x, y, z, (bid_t)(it == I_WATER_BUCKET ? B_WATER : B_LAVA));
        hand_over(s, me, k, I_BUCKET);
        return SIM_EV_BUCKET;
    }
}

/* ---- health ---- */
/* 0.7.1: armor, as in Beta: helmet 3, chestplate 8, leggings 6, boots 3 points when new, fewer as it wears;
 * 20 points take off 80 % of a hit (1.9.8: 100 points, 15, 40, 30 and 15, so the bar runs smoothly). 0.9.7: as in Beta it guards against everything but hunger (falls, drowning, lava
 * and fire too; see rules_armor_guards). Each hit wears every piece worn */
static const uint8_t ARMOR_PTS[ARMOR_N] = ARMOR_NUMBERS;
int sim_armor_piece(const Person *me, int i)
{
    const Slot *k = &me->armor[i];
    const ItemInfo *t = k->count ? item_info(k->item) : NULL;
    if (!t || t->tool != TOOL_ARMOR || !t->uses) return 0;
    return (ARMOR_PTS[i] * t->speed * (t->uses - k->used) / 5 + t->uses - 1) / t->uses;   /* 1.9.8: a fifth of it a material */
}
int sim_armor(const Person *me)
{
    int i, n = 0;
    for (i = 0; i < ARMOR_N; i++) n += sim_armor_piece(me, i);
    return n > 100 ? 100 : n;
}

static int armor_cut(Person *me, int dmg)
{
    int pts = sim_armor(me), i, total, wear_by = dmg / 20 > 1 ? dmg / 20 : 1;
    if (!pts) return dmg;
    total = dmg * (125 - pts) + me->armor_carry;
    me->armor_carry = (uint8_t)(total % 125);
    for (i = 0; i < ARMOR_N; i++) {
        Slot *k = &me->armor[i];
        const ItemInfo *t = k->count ? item_info(k->item) : NULL;
        if (!t || t->tool != TOOL_ARMOR || !t->uses) continue;   /* 1.9.8: clothes don't wear */
        if (k->used >= t->uses) continue;               /* 1.6.4: worn through, it stays on but protects nothing */
        k->used = (uint16_t)(k->used + wear_by);
        if (k->used >= t->uses) k->used = t->uses;
    }
    return total / 125;
}

static uint32_t hurt(Sim *s, Person *me, int dmg, int cause)
{
    if (s->creative || dmg <= 0) return 0;
    if ((dmg = rules_damage(s, dmg, cause)) <= 0) return 0;   /* 0.9.7: the difficulty (Peaceful: no monster hurts) */
    sim_sound_at(s, SND_HURT, me->pl.x, me->pl.y, me->pl.z, 0);   /* 0.9.1 */
    /* 0.9.7: a stats hook for damage taken (dmg, before armour) can go here */
    if (rules_armor_guards(cause)) {                    /* 0.9.7: was creatures, arrows, blasts and cactus only */
        dmg = armor_cut(me, dmg);
        if (!dmg) { s->hash = mix32(s->hash, 0xD1000000u); return sim_told(s, me, SIM_EV_HURT); }   /* the armor took all of it */
    }
    if (me->soft_hit && cause >= HURT_MOB) {           /* 1.8.2: woken by it: a scratch, and never the last */
        dmg = AMBUSH_HURT;
        me->soft_hit = 0;
        if (me->health <= AMBUSH_HURT) return sim_told(s, me, SIM_EV_HURT);
    }
    me->last_hurt = (uint8_t)cause;
    if (me == HOST(s)) stats_taken(dmg >= me->health ? me->health : dmg);    /* 0.9.7: counts only */
    me->health = (uint8_t)(dmg >= me->health ? 0 : me->health - dmg);
    s->hash = mix32(s->hash, 0xD0000000u | (uint32_t)dmg);
    return sim_told(s, me, SIM_EV_HURT);
}

uint32_t sim_hurt(Sim *s, Person *me, int dmg, int cause) { return hurt(s, me, dmg, cause); }

static void respawn(Sim *s, Person *me)
{
    Player *p = &me->pl;
    p->x = FXI(s->spawn_x) + 2048; p->y = FXI(s->spawn_y ? s->spawn_y : WORLD_H); p->z = FXI(s->spawn_z) + 2048;
    if (me->has_bed) { p->x = FXI(me->bed_x) + 2048; p->y = FXI(me->bed_y) + 2048; p->z = FXI(me->bed_z) + 2048; }   /* 0.8: on the bed */
    p->vx = p->vy = p->vz = 0;
    p->flying = 0;
    me->health = HEALTH_MAX;
    me->air = AIR_MAX;
    me->food = FOOD_MAX;
    me->tired = 0;
    me->burn = 0;                                        /* 0.9 */
    me->riding = 0;                                      /* 0.9.1: off the boat, cart or pig, or the next tick puts the player back on it */
    me->fall_top = p->y;
    me->digging = 0;
    me->open = OPEN_NONE;
}

static uint32_t eat(Sim *s, Person *me)
{
    Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    const ItemInfo *t = k->count ? item_info(k->item) : NULL;
    int golden = k->count && k->item == I_GOLDEN_APPLE;  /* 0.8: fills the food and heals fully, so it is good even when full */
    if (!t || !t->food || s->creative || (me->food >= FOOD_MAX && !(golden && me->health < HEALTH_MAX))) return 0;
    me->food = (uint8_t)(me->food + t->food > FOOD_MAX ? FOOD_MAX : me->food + t->food);
    if (golden) me->health = HEALTH_MAX;
    if (k->item == I_SPOILED_MEAT && sim_rand(s) % 3 == 0) me->fx_hunger = 600;   /* 1.8.3: one bite in three: hungry for 30 s */
    if (!--k->count) {
        memset(k, 0, sizeof(*k));
        if (t->left) { k->item = t->left; k->count = 1; }   /* 0.7.1: stew leaves its bowl */
    } else if (t->left && slots_add(me->inv.s, INV_N, t->left, 1))   /* 1.1: stews stack; the bowl goes in the pockets, or */
        sim_drop_item(s, me->pl.x, me->pl.y + FXI(1), me->pl.z, t->left, 1);   /* drops at the player's feet when they are full */
    return SIM_EV_ATE;
}

/* ---- breaking ---- */
static int harvestable(const BlockInfo *b, const ItemInfo *tool)
{
    return b->tier == 0 || (tool && tool->tool == b->tool && tool->tier >= b->tier);
}

int sim_can_mine(bid_t id, item_t held) { return harvestable(&BLOCKS[id], item_info(held)); }

static uint16_t dig_need(const BlockInfo *b, const ItemInfo *tool)
{
    uint32_t base = (uint32_t)b->hard * (harvestable(b, tool) ? 3u : 10u), speed = 1;
    if (tool && tool->tool == b->tool && b->tool != TOOL_NONE) speed = tool->speed;
    if (tool && tool->tool == TOOL_SHEARS && (IS_LEAVES(state_base((bid_t)(b - BLOCKS))) || IS_WOOL(b - BLOCKS))) speed = tool->speed;   /* 0.6.1; 0.8.2: placed leaves and dyed wool too */
    if (tool && (tool->tool == TOOL_SWORD || tool->tool == TOOL_SHEARS) && b == &BLOCKS[B_COBWEB]) speed = 15;      /* 0.7.3 */
    else if (tool && tool->tool == TOOL_SWORD) { base = (base * 2 + 2) / 3; speed = 1; }   /* 0.9.3: a sword cuts anything 1.5 times as fast (Beta) */
    base = (base + speed - 1) / speed;
    return (uint16_t)(base ? base : 1);
}

static void wear(const Sim *s, Person *me, uint32_t *ev);
void sim_wear(const Sim *s, Person *me, uint32_t *ev) { wear(s, me, ev); }
static void wear(const Sim *s, Person *me, uint32_t *ev)
{
    Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    const ItemInfo *t = k->count ? item_info(k->item) : NULL;
    if (!t || !t->uses || s->creative || k->used >= t->uses) return;
    k->used = (uint16_t)(k->used + (t->tool == TOOL_SWORD ? 2 : 1));
    if (k->used >= t->uses) { k->used = t->uses; *ev |= SIM_EV_TOOL_BROKE; }   /* 1.6.4: worn out, kept as a stub */
}

/* ---- dungeon chests (0.6): the terrain puts the chest; what is in it is made the first time it is opened or broken ---- */
static void dungeon_loot(uint64_t seed, int32_t x, int32_t y, int32_t z, Slot out[CHEST_N])
{
    static const struct { item_t it; uint8_t most, weight; } LOOT[] = {
        { I_IRON_INGOT, 4, 10 }, { I_NITRE, 4, 10 }, { I_STRING, 4, 10 }, { I_BONE, 4, 10 },
        { I_APPLE, 3, 8 }, { I_BUCKET, 1, 6 }, { I_COAL, 6, 8 }, { I_ARROW, 8, 6 }, { I_GOLD_INGOT, 2, 3 },
        { I_DIAMOND, 1, 1 }, { I_SADDLE, 1, 4 } };   /* 0.6.1: saddles */
    uint32_t h = (uint32_t)seed ^ ((uint32_t)x * 0x9E3779B1u) ^ ((uint32_t)y * 0x85EBCA6Bu) ^ ((uint32_t)z * 0xC2B2AE35u) ^ (uint32_t)(seed >> 32);
    int roll, total = 0, i;
    memset(out, 0, CHEST_N * sizeof(Slot));
    for (i = 0; i < (int)(sizeof(LOOT) / sizeof(LOOT[0])); i++) total += LOOT[i].weight;
    for (roll = 0; roll < 8; roll++) {
        int pick, slot;
        h = h * 1103515245u + 12345u; h ^= h >> 15;
        if ((h >> 8) % 3 == 0) continue;                 /* about five things a chest */
        pick = (int)((h >> 12) % (uint32_t)total);
        for (i = 0; pick >= LOOT[i].weight; i++) pick -= LOOT[i].weight;
        slot = (int)((h >> 20) % CHEST_N);
        if (out[slot].count) continue;
        out[slot].item = LOOT[i].it;
        out[slot].count = (uint8_t)(1 + (h >> 4) % LOOT[i].most);
    }
    for (roll = 0; roll < 8; roll++) {                 /* 0.8.1: cocoa beans, Beta's 1 pick in 11, only into slots left empty,
                                                        * so everything the chests held before stays where it was */
        int slot;
        h = h * 1103515245u + 12345u; h ^= h >> 15;
        if ((h >> 8) % 11) continue;
        slot = (int)((h >> 20) % CHEST_N);
        if (out[slot].count) continue;
        out[slot].item = I_COCOA_BEANS;
        out[slot].count = 1;
    }
    for (roll = 0; roll < 8; roll++) {                 /* 0.9: a music disc, Beta's 1 pick in 110, likewise only into empty slots */
        int slot;
        h = h * 1103515245u + 12345u; h ^= h >> 15;
        if ((h >> 8) % 110) continue;
        slot = (int)((h >> 20) % CHEST_N);
        if (out[slot].count) continue;
        out[slot].item = (h >> 4) & 1 ? I_DISC_CAT : I_DISC_13;
        out[slot].count = 1;
    }
    for (roll = 0; roll < 8; roll++) {                 /* 1.5: the new woods' saplings and lily pads, so a world from 1.0 can
                                                        * grow every wood; likewise only into empty slots */
        static const item_t NEW15[4] = { B_JUNGLE_SAPLING, B_ACACIA_SAPLING, B_DARK_OAK_SAPLING, B_LILY_PAD };
        int slot;
        h = h * 1103515245u + 12345u; h ^= h >> 15;
        if ((h >> 8) % 10) continue;
        slot = (int)((h >> 20) % CHEST_N);
        if (out[slot].count) continue;
        out[slot].item = NEW15[(h >> 4) & 3];
        out[slot].count = (uint8_t)(1 + ((h >> 6) & 3));
    }
}

void sim_dungeon_loot(uint64_t seed, int32_t x, int32_t y, int32_t z, Slot out[CHEST_N]) { dungeon_loot(seed, x, y, z, out); }

/* 1.8.4: a chest the land put here, with loot nobody has taken yet: a dungeon's or an igloo cellar's */
static int loot_chest(const World *w, int32_t x, int32_t y, int32_t z)
{
    if (w->gen >= 12) return gen_loot_at(w->seed, w->gen, x, y, z);   /* 1.9.8 */
    return gen_dungeon_chest(w->seed, w->gen, x, y, z) || gen_igloo_chest(w->seed, w->gen, x, y, z);
}

static void land_loot(const World *w, int32_t x, int32_t y, int32_t z, Slot out[CHEST_N])   /* 1.9.8: terrain 12's go by where they stand */
{
    if (w->gen >= 12) place_loot(gen_loot_at(w->seed, w->gen, x, y, z), w->seed, x, y, z, out);
    else dungeon_loot(w->seed, x, y, z, out);
}

/* the chest entity for a dungeon chest nobody has opened yet; NULL if there is none or no room */
static BlockEnt *loot_ent(const World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    int i;
    if (state_base(world_get(w, x, y, z)) != B_CHEST || !loot_chest(w, x, y, z)) return NULL;   /* 1.8.4: an igloo's too */
    for (i = 0; i < LIM(s, ents) && s->ent[i].kind; i++) { }
    if (i == LIM(s, ents)) return NULL;
    memset(&s->ent[i], 0, sizeof(s->ent[i]));
    s->ent[i].kind = ENT_CHEST;
    s->ent[i].x = x; s->ent[i].y = (int16_t)y; s->ent[i].z = z;
    land_loot(w, x, y, z, s->ent[i].s);
    return &s->ent[i];
}

/* 0.9.7: the open chest's other half, found again from the world; a dungeon chest nobody opened yet gets its loot */
static void chest_pair_open(const World *w, Sim *s, Person *me)
{
    int d;
    me->open_pair = 0;
    if (me->open != OPEN_CHEST || (me->open_y == CART_ENT_Y && me->open_z == CART_ENT_Z)) return;
    d = chest_pair(w, me->open_x, me->open_y, me->open_z);
    if (!d) return;
    if (!sim_ent(s, me->open_x + PAIR_DX[d], me->open_y, me->open_z + PAIR_DZ[d])
        && !loot_ent(w, s, me->open_x + PAIR_DX[d], me->open_y, me->open_z + PAIR_DZ[d])) return;   /* no room: one half shows */
    me->open_pair = (uint8_t)d;
}

/* 0.9.7: a chest may go here: not beside two chests, nor beside a chest that already has its other half (Beta) */
static int chest_place_ok(const World *w, int32_t x, int32_t y, int32_t z, int *pair)
{
    int d, n = 0;
    *pair = 0;
    for (d = 1; d <= 4; d++) {
        int32_t nx = x + PAIR_DX[d], nz = z + PAIR_DZ[d];
        if (state_base(world_get(w, nx, y, nz)) != B_CHEST) continue;
        if (++n > 1 || chest_pair(w, nx, y, nz)) return 0;
        *pair = d;
    }
    return 1;
}

/* 0.9.7: the open chest's slots (both halves of a large one) in screen order; returns how many */
static int chest_slots(Sim *s, Person *me, Slot **out)
{
    int i, n = 0;
    if (me->open != OPEN_CHEST) return 0;
    for (i = 0; i < 2 * CHEST_N; i++) {
        Slot *k = sim_slot(s, me, SLOT_C + i);
        if (k) out[n++] = k;
    }
    return n;
}

/* 0.9.7: Sort: like stacks merged, then everything in order of item, wear (or map number) and count, the same order
 * whatever the chest held where. Past Beta, which has no sort */
static void sort_slots(Slot **at, int n)
{
    Slot list[2 * CHEST_N];
    int m = 0, i, j;
    for (i = 0; i < n; i++) if (at[i]->count) list[m++] = *at[i];
    for (i = 1; i < m; i++) {                           /* insertion sort: stable, and only 54 at most */
        Slot k = list[i];
        for (j = i; j > 0; j--) {
            const Slot *p = &list[j - 1];
            if (p->item < k.item || (p->item == k.item && (p->used < k.used || (p->used == k.used && p->count >= k.count)))) break;
            list[j] = list[j - 1];
        }
        list[j] = k;
    }
    for (i = 0; i < m; i++) {                           /* fill each stack from the ones after it of the same thing */
        const ItemInfo *t = item_info(list[i].item);
        int most = t ? t->stack : 1;
        for (j = i + 1; j < m && list[i].count < most; j++) {
            int mv;
            if (list[j].item != list[i].item || list[j].used != list[i].used || list[j].pad != list[i].pad || !list[j].count) continue;
            mv = most - list[i].count < list[j].count ? most - list[i].count : list[j].count;
            list[i].count = (uint8_t)(list[i].count + mv);
            list[j].count = (uint8_t)(list[j].count - mv);
        }
    }
    for (i = j = 0; i < m; i++) if (list[i].count) list[j++] = list[i];
    for (i = 0; i < n; i++) {
        if (i < j) *at[i] = list[i];
        else memset(at[i], 0, sizeof(*at[i]));
    }
}

static void chest_sort(Sim *s, Person *me)
{
    Slot *at[2 * CHEST_N];
    sort_slots(at, chest_slots(s, me, at));
}

/* 1.1: the same Sort for the player's own pockets: the three main rows, in place; the hotbar and armor stay as they are */
static void pocket_sort(Person *me)
{
    Slot *at[INV_N];
    int i, n = 0;
    for (i = HOTBAR_N; i < INV_N; i++) at[n++] = &me->inv.s[i];
    sort_slots(at, n);
}

/* 0.9.7: Move matching: every stack in the inventory (main rows, then the hotbar) whose item the chest already held goes
 * in, onto stacks of the same thing first, then into empty slots; what does not fit stays */
static void chest_match(Sim *s, Person *me)
{
    Slot *at[2 * CHEST_N];
    item_t had[2 * CHEST_N];
    int n = chest_slots(s, me, at), nh = 0, i, j, k;
    for (i = 0; i < n; i++) if (at[i]->count) had[nh++] = at[i]->item;
    for (k = 0; k < INV_N; k++) {
        Slot *a = &me->inv.s[k < INV_N - HOTBAR_N ? HOTBAR_N + k : k - (INV_N - HOTBAR_N)];
        const ItemInfo *t = a->count ? item_info(a->item) : NULL;
        int found = 0;
        if (!t) continue;
        for (j = 0; j < nh && !found; j++) found = had[j] == a->item;
        if (!found) continue;
        for (i = 0; i < n && a->count && t->stack > 1; i++) {
            Slot *b = at[i];
            int mv;
            if (!b->count || b->item != a->item || b->used != a->used || b->pad != a->pad || b->count >= t->stack) continue;
            mv = t->stack - b->count < a->count ? t->stack - b->count : a->count;
            b->count = (uint8_t)(b->count + mv);
            a->count = (uint8_t)(a->count - mv);
        }
        for (i = 0; i < n && a->count; i++)
            if (!at[i]->count) { *at[i] = *a; a->count = 0; }
        if (!a->count) memset(a, 0, sizeof(*a));
    }
}

/* 0.9.4: the block entities inside a blast's box, found once per blast: looking each block up among all ENT_MAX
 * entries cost more than the rest of the blast on the DSi. A blast makes no new entry, and an entry it empties has
 * kind 0, so searching only these (in the same order) finds what sim_ent would */
static struct { int on, n; uint16_t i[ENT_MAX]; } blast_ents;
void sim_blast_begin(const Sim *s, int32_t cx, int32_t cy, int32_t cz, int r)
{
    int i;
    blast_ents.on = 1; blast_ents.n = 0;
    for (i = 0; i < ENT_MAX; i++) {
        const BlockEnt *e = &s->ent[i];
        if (e->kind && e->x >= cx - r && e->x <= cx + r && e->y >= cy - r && e->y <= cy + r && e->z >= cz - r && e->z <= cz + r)
            blast_ents.i[blast_ents.n++] = (uint16_t)i;
    }
}
void sim_blast_end(void) { blast_ents.on = 0; }
static BlockEnt *blast_ent(Sim *s, int32_t x, int32_t y, int32_t z)
{
    int k;
    if (!blast_ents.on) return sim_ent(s, x, y, z);
    for (k = 0; k < blast_ents.n; k++) {
        BlockEnt *e = &s->ent[blast_ents.i[k]];
        if (e->kind && e->x == x && e->y == y && e->z == z) return e;
    }
    return NULL;
}

/* an explosion takes a block: what it held goes on the ground, and now and then the block itself */
void sim_blast_block(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    const BlockInfo *b = &BLOCKS[id];
    BlockEnt *e;
    fx32 cx = FXI(x) + 2048, cy = FXI(y) + 1024, cz = FXI(z) + 2048;
    if (id == B_AIR || b->hard == 255 || b->liquid || id == B_OBSIDIAN) return;
    if (id == B_TNT) {                                  /* 0.9: TNT in a blast is lit, with a shorter fuse (Beta: 10 to 29 ticks) */
        if (set_block(w, s, x, y, z, B_AIR)) tnt_prime(w, s, x, y, z, 10 + (int)(rand_next(s) % 20));
        return;
    }
    e = blast_ent(s, x, y, z);
    if (!set_block(w, s, x, y, z, B_AIR)) return;
    if (e) { if (e->kind != ENT_SIGN) spill(s, cx, cy, cz, e->s, CHEST_N, 10); memset(e, 0, sizeof(*e)); }
    else if (state_base(id) == B_CHEST && loot_chest(w, x, y, z)) {   /* 0.8.2: never opened: its loot spills,
                                                                                            * even with every block entity in use */
        Slot loot[CHEST_N];
        land_loot(w, x, y, z, loot);
        spill(s, cx, cy, cz, loot, CHEST_N, 10);
    }
    /* 0.8.2: a door or a bed is two blocks but one item: only its lower half (a bed's foot) can give it. A lower
     * half left standing breaks on its next update and gives the door then */
    if (b->drop && rand_next(s) % 4 == 0 && !(b->props && (strstr(b->props, "half=upper") || strstr(b->props, "part=head"))))
        sim_drop_item(s, cx, cy, cz, b->drop, 1);
}

/* 0.9.3: a block about to be replaced outright (a portal's frame built on the far side): what its chest, furnace,
 * dispenser or jukebox held goes on the ground, and its entry is freed, as when it breaks */
void sim_drop_ent(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    BlockEnt *e = sim_ent(s, x, y, z);
    fx32 cx = FXI(x) + 2048, cy = FXI(y) + 1024, cz = FXI(z) + 2048;
    if (e) {
        for (; e; e = sim_ent(s, x, y, z)) {            /* 1.9.8: all of them: a grave keeps two, and the second was lost to view */
            if (e->kind != ENT_SIGN) spill(s, cx, cy, cz, e->s, CHEST_N, 10);
            memset(e, 0, sizeof(*e));
        }
        grave_gone(s, x, y, z);
    } else if (state_base(world_get(w, x, y, z)) == B_CHEST && loot_chest(w, x, y, z)) {
        Slot loot[CHEST_N];
        land_loot(w, x, y, z, loot);
        spill(s, cx, cy, cz, loot, CHEST_N, 10);
    }
}

static uint32_t break_block(World *w, Sim *s, Person *me, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    const BlockInfo *b = &BLOCKS[id];
    const ItemInfo *tool = item_info(sim_held_tool(me));   /* 1.6.4: a worn-out tool digs as a hand */
    BlockEnt *e = sim_ent(s, x, y, z);
    Slot loot[CHEST_N];
    uint32_t ev = SIM_EV_BROKE;
    fx32 cx = FXI(x) + 2048, cy = FXI(y) + 1024, cz = FXI(z) + 2048;
    if (b->hard == 255) return 0;
    if (id == B_TNT && sim_held_tool(me) == I_FLINT_STEEL) {   /* 0.9: TNT hit with flint and steel in hand is lit, as in Beta 1.7.3 */
        if (!set_block(w, s, x, y, z, B_AIR)) return 0;
        tnt_prime(w, s, x, y, z, 80);
        return ev;
    }
    if (!e && state_base(id) == B_CHEST && loot_chest(w, x, y, z)) {   /* never opened: its loot spills */
        land_loot(w, x, y, z, loot);
        if (!s->creative) spill(s, cx, cy, cz, loot, CHEST_N, 10);
    }
    /* broken ice leaves water (unless there is nothing under it) */
    if (!set_block(w, s, x, y, z, id == B_ICE && !s->creative && !IN_NETHER(x) && world_get(w, x, y - 1, z) != B_AIR ? B_WATER : B_AIR)) return 0;
    if (me == HOST(s)) stats_mined(state_base(id));                        /* 0.9.7: counts only */
    if (IS_DOOR(state_base(id)) || IS_TALL_PLANT(state_base(id))) {   /* a door is two blocks: the other half goes too (1.7.4: a tall plant too) */
        int32_t oy = strstr(b->props, "half=upper") ? y - 1 : y + 1;
        if (state_base(world_get(w, x, oy, z)) == state_base(id)) set_block(w, s, x, oy, z, B_AIR);
    }
    if (state_base(id) == B_BED) {                      /* 0.8: so is a bed: one bed comes back, from the half that was broken */
        int32_t ox, oz;
        if (home_bed_other(w, id, x, y, z, &ox, &oz) && state_base(world_get(w, ox, y, oz)) == B_BED) set_block(w, s, ox, y, oz, B_AIR);
    }
    if (state_base(id) == B_PISTON_HEAD) {              /* 0.7: a piston's head takes its base with it */
        int d = rs_dir(id);
        int32_t bx = x - (d == 2) + (d == 3), by = y - (d == 4) + (d == 5), bz = z - (d == 0) + (d == 1);
        bid_t base = world_get(w, bx, by, bz);
        if ((state_base(base) == B_PISTON || state_base(base) == B_STICKY_PISTON) && rs_on(base) && rs_dir(base) == d) {
            set_block(w, s, bx, by, bz, B_AIR);
            if (!s->creative) sim_drop_item(s, FXI(bx) + 2048, FXI(by) + 1024, FXI(bz) + 2048, (item_t)state_base(base), 1);
        }
    }
    sim_sound_block(s, SND_BREAK, id, x, y, z);       /* 0.9.1 */
    if (e) {
        if (e->kind == ENT_JUKEBOX && e->s[0].count) sim_sound(s, SND_DISC, x, y, z, SND_DISC_STOP);   /* 0.9.1: its disc stops */
        if (!s->creative && e->kind != ENT_SIGN) spill(s, cx, cy, cz, e->s, CHEST_N, 10);   /* 0.8: a sign's slots hold letters */
        memset(e, 0, sizeof(*e));
    }
    if (s->creative) return ev;
    if (state_base(id) == B_WHEAT) crop_drops(s, id, cx, cy, cz);   /* 0.8 */
    else if (tool && tool->tool == TOOL_SHEARS && IS_LEAVES(state_base(id))) {   /* 0.6.1: shears keep the leaves */
        Slot k;
        k.item = (item_t)state_base(id); k.count = 1; k.pad = 0; k.used = 0;
        drop_spawn(s, cx, cy, cz, &k, 10);
    } else if (tool && tool->tool == TOOL_SHEARS && state_base(id) == B_VINE) {   /* 1.5: only shears keep a vine */
        sim_drop_item(s, cx, cy, cz, B_VINE, 1);
    } else if (state_base(id) == B_COCOA) {          /* 1.5: a ripe pod gives 3 beans, a smaller one 1 */
        sim_drop_item(s, cx, cy, cz, I_COCOA_BEANS, BLOCKS[id].level >= 2 ? 3 : 1);
    } else if (tool && tool->tool == TOOL_SHEARS && (id == B_TALL_GRASS || id == B_FERN || id == B_DEAD_BUSH)) {   /* 0.9.3: shears
                                                         * keep tall grass, ferns and dead bushes, as in Beta (and no seeds) */
        sim_drop_item(s, cx, cy, cz, (item_t)id, 1);
        id = B_AIR;
    } else if (harvestable(b, tool) && b->drop) {
        Slot k;
        k.item = b->drop; k.count = 1; k.pad = 0; k.used = 0;
        if (ore_of_shale(id)) id = ore_of_shale(id);    /* 1.6.3: a shale ore gives what its stone ore gives */
        if (id == B_REDSTONE_ORE) k.count = (uint8_t)(4 + rand_next(s) % 2);   /* 0.7: as in Beta */
        if (id == B_GLOWSTONE) k.count = (uint8_t)(2 + rand_next(s) % 3);
        if (id == B_GRAVEL && rand_next(s) % 10 == 0) k.item = I_FLINT;   /* 0.6: gravel sometimes gives flint, as in Beta */
        if (id == B_LAPIS_ORE) k.count = (uint8_t)(4 + rand_next(s) % 5);   /* 0.7.1 */
        if (id == B_CLAY || id == B_SNOW) k.count = 4;
        if (id == B_BOOKSHELF) k.count = 3;             /* 0.8: three books, as in Beta */
        if (id == B_COPPER_ORE) k.count = (uint8_t)(2 + rand_next(s) % (COPPER_DROP_MOST - 1));   /* 1.3 */
        if (id == B_NITRE_ORE) k.count = (uint8_t)(1 + rand_next(s) % NITRE_DROP_MOST);
        if (id == B_AMETHYST_CLUSTER) k.count = (uint8_t)(tool && tool->tool == TOOL_PICK ? 4 : 2);
        if (id == B_BROWN_CAP || id == B_RED_CAP) {     /* 0.9.7: 0 to 2 small mushrooms, mostly none (Beta 1.8) */
            int n = (int)(rand_next(s) % 10) - 7;
            k.count = (uint8_t)(n > 0 ? n : 0);
        }
        if (k.count) drop_spawn(s, cx, cy, cz, &k, 10);
    }
    if ((id == B_TALL_GRASS || id == B_FERN) && rand_next(s) % 8 == 0) sim_drop_item(s, cx, cy, cz, I_SEEDS, 1);   /* 0.8: as in Beta; 0.9: ferns too */
    if (state_base(id) == B_LEAVES && rand_next(s) % 12 == 0) {
        Slot k;
        k.item = I_APPLE; k.count = 1; k.pad = 0; k.used = 0;
        drop_spawn(s, cx, cy, cz, &k, 10);
    }
    if (IS_LEAVES(state_base(id)) && !(tool && tool->tool == TOOL_SHEARS) && rand_next(s) % 20 == 0) {   /* 0.7.1: a sapling */
        sim_drop_item(s, cx, cy, cz, (item_t)WOOD_BLOCK(WOOD_OF(state_base(id)), WP_SAPLING), 1);
    }
    me->tired = (uint16_t)(me->tired + 30);
    if (tool && (tool->tool == TOOL_PICK || tool->tool == TOOL_SAW || tool->tool == TOOL_SHOVEL || tool->tool == TOOL_SWORD
                 || tool->tool == TOOL_SHEARS)) wear(s, me, &ev);   /* 0.8.3: only tools wear by digging, not held armor, a bow or a rod */
    return ev;
}

/* survival: hold the button; each block takes time by hardness and tool */
/* 1.5: whole trees. From the cut log, the logs of the same wood joined to it at or above it, up to 256; a tree only
 * if none was placed, it touches 5 natural leaves or more, and every log is within 6 blocks sideways of the cut (logs
 * put down before 1.5 carry no mark, so a cabin wall beside a wild tree must not count). 0 means just the one log */
#define FELL_MAX 256
static int32_t fell_x[FELL_MAX], fell_y[FELL_MAX], fell_z[FELL_MAX];
static int fell_plan(const World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    int base = state_base(id), n = 1, i, leaves = 0, a, b, c;
    if (!IS_LOG(base) || (BLOCKS[id].props && strstr(BLOCKS[id].props, "placed=true"))) return 0;
    fell_x[0] = x; fell_y[0] = y; fell_z[0] = z;
    for (i = 0; i < n; i++) for (c = -1; c <= 1; c++) for (b = 0; b <= 1; b++) for (a = -1; a <= 1; a++) {
        int32_t X = fell_x[i] + a, Y = fell_y[i] + b, Z = fell_z[i] + c;
        bid_t t = world_get(w, X, Y, Z);
        int k, tb = state_base(t);
        if (!a && !b && !c) continue;
        if (IS_LEAVES(tb)) { if (!BLOCKS[t].props) leaves++; continue; }
        if (tb != base || Y < y) continue;
        if (BLOCKS[t].props && strstr(BLOCKS[t].props, "placed=true")) return 0;
        if (X - x > 6 || x - X > 6 || Z - z > 6 || z - Z > 6) return 0;
        for (k = 0; k < n && (fell_x[k] != X || fell_y[k] != Y || fell_z[k] != Z); k++) ;
        if (k < n) continue;
        if (n == FELL_MAX) return 0;
        fell_x[n] = X; fell_y[n] = Y; fell_z[n] = Z; n++;
    }
    return n > 1 && leaves >= 5 ? n : 0;
}
static uint16_t fell_need(uint16_t one, int n)        /* one log's time, and a quarter more for each further log, 6 s at most */
{
    uint32_t t = one + (uint32_t)one * (uint32_t)(n - 1) / 4;
    return (uint16_t)(t > 120 ? 120 : t);
}
static int fell_ok(const Sim *s, const Person *me, const SimIn *in, int n)  /* a saw (1.9.8: was an axe) with wear left for every log, not sneaking */
{
    const Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    const ItemInfo *t = k->count ? item_info(k->item) : NULL;
    if (n < 2 || in->down || !t || t->tool != TOOL_SAW) return 0;
    return s->creative || !t->uses || k->used + n <= t->uses;
}
static uint32_t fell_tree(World *w, Sim *s, Person *me, int n)
{
    Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    const ItemInfo *t = item_info(k->item);
    fx32 cx = FXI(fell_x[0]) + 2048, cy = FXI(fell_y[0]) + 1024, cz = FXI(fell_z[0]) + 2048;
    item_t log = (item_t)state_base(world_get(w, fell_x[0], fell_y[0], fell_z[0]));
    int i, left = n;
    for (i = n - 1; i >= 0; i--) set_block(w, s, fell_x[i], fell_y[i], fell_z[i], B_AIR);   /* from the top down */
    if (!s->creative) {
        while (left > 0) { int m = left > 64 ? 64 : left; sim_drop_item(s, cx, cy, cz, log, m); left -= m; }   /* all at the stump */
        if (t && t->uses) k->used = (uint16_t)(k->used + n > t->uses ? t->uses : k->used + n);   /* 1.6.4: never past worn out */
        me->tired = (uint16_t)(me->tired + 30 * n);
    }
    sim_sound_block(s, SND_BREAK, (bid_t)log, fell_x[0], fell_y[0], fell_z[0]);
    s->hash = sim_mix(s->hash, 0xFE110000u ^ (uint32_t)n);
    return SIM_EV_BROKE;
}

static uint32_t dig_tick(World *w, Sim *s, Person *me, const SimIn *in)
{
    RayHit r;
    const BlockInfo *b;
    if (!((in->held | in->press) & SIM_BREAK)) { me->digging = 0; me->dig = 0; return 0; }
    r = player_raycast(w, &me->pl);
    if (!r.hit) { me->digging = 0; return 0; }
    b = &BLOCKS[world_get(w, r.x, r.y, r.z)];
    if (b->hard == 255) { me->digging = 0; return 0; }
    if (!me->digging || r.x != me->dig_x || r.y != me->dig_y || r.z != me->dig_z) {
        me->digging = 1;
        me->dig_x = r.x; me->dig_y = r.y; me->dig_z = r.z;
        me->dig = 0;
        me->dig_need = dig_need(b, item_info(sim_held_tool(me)));
        { int n = fell_plan(w, r.x, r.y, r.z); if (fell_ok(s, me, in, n)) me->dig_need = fell_need(me->dig_need, n); }   /* 1.5: a whole tree takes longer */
        if (state_base(world_get(w, r.x, r.y, r.z)) == B_NOTE_BLOCK) music_play(w, s, r.x, r.y, r.z);   /* 0.9: a hit plays it */
    }
    if (++me->dig < me->dig_need) {
        if (me->dig % 4 == 1) sim_sound_block(s, SND_DIG, world_get(w, r.x, r.y, r.z), r.x, r.y, r.z);   /* 0.9.1: the knock of each hit */
        return 0;
    }
    me->digging = 0;
    me->dig = 0;
    {
        int n = fell_plan(w, r.x, r.y, r.z);              /* 1.5: an axe through a wild tree's log brings the tree down */
        if (fell_ok(s, me, in, n)) return fell_tree(w, s, me, n);
    }
    return break_block(w, s, me, r.x, r.y, r.z);
}

/* ---- placing ---- */
static bid_t facing_state(bid_t it, const Person *me, const RayHit *r)
{
    if (IS_LOG(it)) {                                   /* 1.5: marked as placed, so felling a tree never takes it */
        if (r->px != r->x) return (bid_t)state_with(it, "axis=x,placed=true");
        if (r->pz != r->z) return (bid_t)state_with(it, "axis=z,placed=true");
        return (bid_t)state_with(it, "axis=y,placed=true");
    }
    if (IS_STRIPPED_LOG(it)) {                          /* 1.4: stripped logs lie the same way */
        if (r->px != r->x) return (bid_t)state_with(it, "axis=x");
        if (r->pz != r->z) return (bid_t)state_with(it, "axis=z");
        return it;
    }
    if (IS_STAIRS(it)) {                                /* they climb the way the player looks */
        fx32 sn = fx_sin(me->pl.yaw), cs = fx_cos(me->pl.yaw);
        fx32 as = sn < 0 ? -sn : sn, ac = cs < 0 ? -cs : cs;
        const char *d = ac >= as ? (cs > 0 ? "south" : "north") : (sn > 0 ? "east" : "west");
        fx32 frac = r->hy - FXI(r->y);
        char p[32];
        /* 1.4: upside down when aimed at the upper half of a side or from below, as a slab goes on top */
        snprintf(p, sizeof(p), (r->py < r->y || (r->py == r->y && frac >= 2048)) ? "facing=%s,half=top" : "facing=%s", d);
        return (bid_t)state_with(it, p);
    }
    if (IS_GATE(it)) {                                  /* 1.4: a gate faces the way the player looks, across their path */
        fx32 sn = fx_sin(me->pl.yaw), cs = fx_cos(me->pl.yaw);
        fx32 as = sn < 0 ? -sn : sn, ac = cs < 0 ? -cs : cs;
        return (bid_t)state_with(it, ac >= as ? (cs > 0 ? "facing=south,open=false" : "facing=north,open=false")
                                              : (sn > 0 ? "facing=east,open=false" : "facing=west,open=false"));
    }
    if (IS_LEAVES(it)) return (bid_t)state_with(it, "persistent=true");   /* 0.7.1: placed leaves never wither */
    if (IS_SLAB(it)) {                                  /* the top half when aimed at the upper half or from below */
        fx32 frac = r->hy - FXI(r->y);
        if (r->py < r->y || (r->py == r->y && frac >= 2048)) return (bid_t)state_with(it, "type=top");
        return it;
    }
    if (it == B_FURNACE || it == B_CHEST || it == B_JACK_O_LANTERN || it == B_DISPENSER || it == B_LOCKED_CHEST) {   /* the front looks back at the player (0.9: dispensers) */
        fx32 sn = fx_sin(me->pl.yaw), cs = fx_cos(me->pl.yaw);
        fx32 as = sn < 0 ? -sn : sn, ac = cs < 0 ? -cs : cs;
        const char *f = ac >= as ? (cs > 0 ? "facing=north" : "facing=south") : (sn > 0 ? "facing=west" : "facing=east");
        return (bid_t)state_with(it, f);
    }
    return it;
}

static const char *look_dir(const Person *me)
{
    fx32 sn = fx_sin(me->pl.yaw), cs = fx_cos(me->pl.yaw);
    fx32 as = sn < 0 ? -sn : sn, ac = cs < 0 ? -cs : cs;
    return ac >= as ? (cs > 0 ? "south" : "north") : (sn > 0 ? "east" : "west");
}

static bid_t door_state(int door, const char *facing, int upper, int open)   /* door: B_DOOR or B_IRON_DOOR */
{
    char p[48];
    snprintf(p, sizeof(p), "facing=%s,half=%s,open=%s", facing, upper ? "upper" : "lower", open ? "true" : "false");
    return (bid_t)state_with(door, p);
}

/* opens or shuts both halves of a door */
static uint32_t use_door(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    const char *p = BLOCKS[world_get(w, x, y, z)].props, *f = strstr(p, "facing=");
    char facing[8];
    int upper = strstr(p, "half=upper") != NULL, open = strstr(p, "open=true") == NULL, n = 0;
    int32_t ly = upper ? y - 1 : y;
    int door = state_base(world_get(w, x, y, z));         /* 0.7.3: oak, birch or spruce */
    bid_t lo, hi;
    if (!f) return 0;
    for (f += 7; f[n] && f[n] != ',' && n < 7; n++) facing[n] = f[n];
    facing[n] = 0;
    lo = door_state(door, facing, 0, open); hi = door_state(door, facing, 1, open);
    if (rs_door_powered(world_get(w, x, y, z))) { rs_door_set(w, s, x, y, z, open, 1); return SIM_EV_DOOR; }   /* 0.7 */
    set_block(w, s, x, ly, z, lo);
    if (state_base(world_get(w, x, ly + 1, z)) == door) set_block(w, s, x, ly + 1, z, hi);
    return SIM_EV_DOOR;
}

/* 1.4: a fence gate swings open away from whoever opens it, and shuts unless someone stands in it */
static uint32_t use_gate(World *w, Sim *s, Person *me, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    const char *p = BLOCKS[id].props, *f = p ? strstr(p, "facing=") : NULL, *look = look_dir(me);
    int open = p && strstr(p, "open=true") != NULL, n = 0;
    char facing[8], st[40];
    if (!f) return 0;
    for (f += 7; f[n] && f[n] != ',' && n < 7; n++) facing[n] = f[n];
    facing[n] = 0;
    if (open && player_overlaps_block(&me->pl, x, y, z)) return 0;
    if (!open && gate_spans_x(id) == (look[0] == 'n' || look[0] == 's')) snprintf(facing, sizeof(facing), "%s", look);
    snprintf(st, sizeof(st), "facing=%s,open=%s%s", facing, open ? "false" : "true",
             strstr(p, "powered=true") ? ",powered=true" : "");   /* 1.4.1: it keeps its powered mark, as a door does */
    set_block(w, s, x, y, z, (bid_t)state_with((bid_t)state_base(id), st));
    return SIM_EV_DOOR;
}

static uint32_t place_door(World *w, Sim *s, Person *me, const RayHit *r, Slot *k)
{
    const char *f = look_dir(me);
    bid_t lo = door_state(k->item, f, 0, 0), hi = door_state(k->item, f, 1, 0), up = world_get(w, r->px, r->py + 1, r->pz),
          at = world_get(w, r->px, r->py, r->pz);
    if (at != B_AIR && !BLOCKS[at].liquid && !(BLOCKS[at].flags & BF_REPLACE)) return 0;   /* 1.9.8: past a slab, a torch or a sign: it took their place */
    if (r->py + 1 >= W_Y1(w) || (up != B_AIR && !BLOCKS[up].liquid && !(BLOCKS[up].flags & BF_REPLACE))) return 0;
    if (!BLOCKS[world_get(w, r->px, r->py - 1, r->pz)].solid) return 0;   /* it needs a floor */
    if (player_overlaps_block(&me->pl, r->px, r->py, r->pz) || player_overlaps_block(&me->pl, r->px, r->py + 1, r->pz)) return 0;
    if (!set_block(w, s, r->px, r->py, r->pz, lo)) return 0;
    set_block(w, s, r->px, r->py + 1, r->pz, hi);
    if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
    return SIM_EV_PLACED;
}

/* ---- 0.8: farming ---- */
static int grow_tree(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int kind, uint32_t r);

/* what broken (or washed off) wheat leaves: a seed while it grows; grown, its wheat and up to 3 seeds */
static void crop_drops(Sim *s, bid_t id, fx32 x, fx32 y, fx32 z)
{
    int seeds = 1, i;
    if (BLOCKS[id].level >= 7) {
        sim_drop_item(s, x, y, z, I_WHEAT, 1);
        for (seeds = 0, i = 0; i < 3; i++) seeds += (int)(rand_next(s) & 1);
    }
    sim_drop_item(s, x, y, z, I_SEEDS, seeds);
}

/* farmland is wet with water up to 4 blocks away, on its own level or one up (as in Beta) */
static int water_near(const World *w, int32_t x, int32_t y, int32_t z)
{
    int32_t dx, dy, dz;
    for (dy = 0; dy <= 1; dy++) for (dz = -4; dz <= 4; dz++) for (dx = -4; dx <= 4; dx++)
        if (BLOCKS[world_get(w, x + dx, y + dy, z + dz)].liquid == LIQ_WATER) return 1;
    return 0;
}

static int farmland_wet(bid_t id) { return BLOCKS[id].props && strstr(BLOCKS[id].props, "moisture=7") != NULL; }

static bid_t farmland_state(int wet) { return (bid_t)state_with(B_FARMLAND, wet ? "moisture=7" : "moisture=0"); }

static bid_t wheat_state(int age)
{
    char p[8];
    snprintf(p, sizeof(p), "age=%d", age < 0 ? 0 : age > 7 ? 7 : age);
    return (bid_t)state_with(B_WHEAT, p);
}

/* a random turn of farmland: water wets it; dry and with nothing planted, it goes back to dirt */
static int farmland_tick(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int wet = water_near(w, x, y, z);
    if (wet) return !farmland_wet(id) && set_block(w, s, x, y, z, farmland_state(1));
    if (farmland_wet(id)) return set_block(w, s, x, y, z, farmland_state(0));
    if (state_base(world_get(w, x, y + 1, z)) != B_WHEAT) return set_block(w, s, x, y, z, B_DIRT);
    return 0;
}

/* a random turn of wheat: with light it grows a stage, on 1 turn in 2 over wet farmland, 1 in 4 over dry */
static int wheat_tick(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id, uint32_t r)
{
    uint8_t l = world_light(w, x, y, z);
    int sky = (l >> 4) - sim_sky_dark(s), lit = (l & 15) > sky ? (l & 15) : sky;
    if (BLOCKS[id].level >= 7 || lit < 9) return 0;
    if (r & (farmland_wet(world_get(w, x, y - 1, z)) ? 1u : 3u)) return 0;
    return set_block(w, s, x, y, z, wheat_state(BLOCKS[id].level + 1));
}

/* 0.8.1: bone meal on grass, as in Beta: 128 tries, each a short random walk from the block over it (a step
 * more for every 16 tries) that keeps to grass with room above; an empty cell at the end gets tall grass,
 * or 1 time in 10 a flower (dandelions twice as often as roses). The walk takes one of the run's random
 * numbers as its seed, so it repeats exactly */
static uint32_t walk_next(uint32_t *h) { *h = *h * 1103515245u + 12345u; return (*h >> 16) & 0x7FFF; }

static void bone_meal_grass(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    uint32_t h = mix32(rand_next(s), (uint32_t)x ^ ((uint32_t)y << 24) ^ ((uint32_t)z << 12));
    int i, j;
    for (i = 0; i < 128; i++) {
        int32_t px = x, py = y + 1, pz = z, up;
        bid_t at;
        for (j = 0; j < i / 16; j++) {
            px += (int32_t)(walk_next(&h) % 3) - 1;
            up = (int32_t)(walk_next(&h) % 3) - 1;
            py += up * (int32_t)(walk_next(&h) % 3) / 2;
            pz += (int32_t)(walk_next(&h) % 3) - 1;
            at = world_get(w, px, py, pz);
            if (py < W_Y0(w) + 1 || py >= W_Y1(w) || world_get(w, px, py - 1, pz) != B_GRASS || (BLOCKS[at].solid && BLOCKS[at].opaque)) break;
        }
        if (j < i / 16 || world_get(w, px, py, pz) != B_AIR) continue;
        if (walk_next(&h) % 10) set_block(w, s, px, py, pz, B_TALL_GRASS);
        else set_block(w, s, px, py, pz, walk_next(&h) % 3 ? B_DANDELION : B_ROSE);
    }
}

/* jumping or falling onto farmland may trample it back to dirt (1 time in 4, as in Beta) */
static void trample(World *w, Sim *s, Person *me)
{
    int32_t x = fx_floor(me->pl.x), y = fx_floor(me->pl.y - 64), z = fx_floor(me->pl.z);
    if (state_base(world_get(w, x, y, z)) != B_FARMLAND || rand_next(s) % 4) return;
    set_block(w, s, x, y, z, B_DIRT);
}

/* a bite of cake: some food back, and a slice gone; the sixth bite finishes it. Not when full */
static uint32_t eat_cake(World *w, Sim *s, Person *me, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int bites = BLOCKS[id].level + 1;
    char p[12];
    if (me->food >= FOOD_MAX || s->creative) return 0;
    me->food = (uint8_t)(me->food + CAKE_FOOD > FOOD_MAX ? FOOD_MAX : me->food + CAKE_FOOD);
    if (bites >= 6) set_block(w, s, x, y, z, B_AIR);
    else {
        snprintf(p, sizeof(p), "bites=%d", bites);
        set_block(w, s, x, y, z, (bid_t)state_with(B_CAKE, p));
    }
    return SIM_EV_ATE;
}

/* a hoe tills grass or dirt, seeds go on farmland, bone meal ripens wheat or grows a sapling.
 * Returns 1 if the click was used, with its events in *ev */
static bid_t cocoa_up(bid_t id);
static bid_t cocoa_age(bid_t id, int age);
/* 1.7.4: a berry bush of that age; bamboo grows on its top, up to 10 to 14 tall by where it stands */
static bid_t berry_state(int age)
{
    char p[8];
    snprintf(p, sizeof(p), "age=%d", age);
    return (bid_t)state_with(B_SWEET_BERRY_BUSH, p);
}
static int bamboo_grow(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int n)
{
    int32_t low = y;
    int most = 10 + (int)(mix32((uint32_t)x * 0x9E3779B1u, (uint32_t)z) % 5u), grew = 0;
    while (low > W_Y0(w) && world_get(w, x, low - 1, z) == B_BAMBOO) low--;
    while (y + 1 < W_Y1(w) && world_get(w, x, y + 1, z) == B_BAMBOO) y++;
    while (n-- > 0 && y - low + 1 < most && y + 1 < W_Y1(w) && world_get(w, x, y + 1, z) == B_AIR) {
        if (!set_block(w, s, x, y + 1, z, B_BAMBOO)) break;
        y++; grew++;
    }
    return grew;
}

static int farm_use(World *w, Sim *s, Person *me, Slot *k, item_t it, const RayHit *r, int down, uint32_t *ev)
{
    bid_t there = world_get(w, r->x, r->y, r->z), above = world_get(w, r->x, r->y + 1, r->z);
    int base = state_base(there);
    const ItemInfo *t = SLOT_WORN(k) ? NULL : item_info(it);   /* 1.6.4: a worn-out tool does nothing here */
    if (it == I_COCOA_BEANS && base == B_JUNGLE_LOG && r->py == r->y) {   /* 1.5: beans on a jungle log's side */
        char p[32];
        int32_t px = r->px, py = r->py, pz = r->pz;
        const char *f = px > r->x ? "east" : px < r->x ? "west" : pz > r->z ? "south" : "north";   /* it looks out of that side */
        if (world_get(w, px, py, pz) != B_AIR) return 0;
        snprintf(p, sizeof(p), "facing=%s,age=0", f);
        if (!set_block(w, s, px, py, pz, (bid_t)state_with(B_COCOA, p))) return 0;
        if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
        *ev = SIM_EV_PLACED;
        return 1;
    }
    if (t && t->tool == TOOL_SHEARS && base == B_VINE && !strstr(BLOCKS[there].props, "stop=true")
        && state_base(world_get(w, r->x, r->y - 1, r->z)) != B_VINE) {   /* 1.5: shears on a vine's bottom end: it grows no more */
        char p[32];
        snprintf(p, sizeof(p), "%s,stop=true", BLOCKS[there].props);
        if (!set_block(w, s, r->x, r->y, r->z, (bid_t)state_with(B_VINE, p))) return 0;
        *ev = SIM_EV_PLACED;
        wear(s, me, ev);
        return 1;
    }
    if (t && t->tool == TOOL_SAW && (IS_LOG(base) || IS_BARK(base))) {   /* 1.4: strip the bark (1.5: of bark too) */
        bid_t to = WOOD_BLOCK(WOOD_OF(base), IS_BARK(base) ? WP_STRIPPED_BARK : WP_STRIPPED);
        if (BLOCKS[there].props) to = (bid_t)state_with(to, BLOCKS[there].props);   /* lying the same way */
        if (!set_block(w, s, r->x, r->y, r->z, to)) return 0;
        *ev = SIM_EV_PLACED;
        wear(s, me, ev);
        return 1;
    }
    if (t && t->tool == TOOL_SHEARS && ((base == B_WHEAT && BLOCKS[there].level >= 7) || (base == B_COCOA && BLOCKS[there].level >= 2))) {
        int wheat = base == B_WHEAT, more = wheat ? (int)(rand_next(s) % 3) : 2;   /* 1.9.8: shears cut a ripe crop and leave one planted */
        if (!set_block(w, s, r->x, r->y, r->z, wheat ? wheat_state(0) : cocoa_age(there, 0))) return 0;
        if (!s->creative) {
            if (wheat) sim_drop_item(s, FXI(r->x) + 2048, FXI(r->y) + 1024, FXI(r->z) + 2048, I_WHEAT, 1);
            if (more) sim_drop_item(s, FXI(r->x) + 2048, FXI(r->y) + 1024, FXI(r->z) + 2048, wheat ? I_SEEDS : I_COCOA_BEANS, more);
        }
        sim_sound_block(s, SND_BREAK, there, r->x, r->y, r->z);
        *ev = SIM_EV_PLACED;
        wear(s, me, ev);
        return 1;
    }
    if (t && t->tool == TOOL_SHOVEL && down) {   /* 1.4: a shovel flattens grass or dirt into a path (1.9.8: sneaking) */
        if ((base != B_GRASS && base != B_DIRT && base != B_PODZOL && base != B_COARSE_DIRT && base != B_ROOTED_DIRT && base != B_MYCELIUM)
            || above != B_AIR || r->py < r->y) return 0;
        if (!set_block(w, s, r->x, r->y, r->z, B_DIRT_PATH)) return 0;
        *ev = SIM_EV_PLACED;
        wear(s, me, ev);
        return 1;
    }
    if (t && t->tool == TOOL_SHOVEL) {                  /* 1.9.8: the hoe's work: rough ground is loosened first, then tilled */
        int rough = base == B_COARSE_DIRT || base == B_ROOTED_DIRT || base == B_PODZOL || base == B_MYCELIUM;
        if ((base != B_GRASS && base != B_DIRT && base != B_DIRT_PATH && !rough) || above != B_AIR || r->py < r->y) return 0;
        if (!rough) sim_achieve(me, ACH_HOE);
        if (!set_block(w, s, r->x, r->y, r->z, rough ? B_DIRT
                                               : farmland_state(water_near(w, r->x, r->y, r->z)))) return 0;
        *ev = SIM_EV_PLACED;
        wear(s, me, ev);
        return 1;
    }
    if (it == I_SWEET_BERRIES) {                        /* 1.7.4: berries planted on earth grow a bush; anywhere else they are eaten */
        if (r->py != r->y + 1 || above != B_AIR || !plant_ground(w, B_SWEET_BERRY_BUSH, r->x, r->y + 1, r->z)) return 0;
        if (!set_block(w, s, r->x, r->y + 1, r->z, B_SWEET_BERRY_BUSH)) return 0;
    } else if (it == I_SEEDS) {
        if (base != B_FARMLAND || r->py != r->y + 1 || above != B_AIR) return 0;
        if (!set_block(w, s, r->x, r->y + 1, r->z, wheat_state(0))) return 0;
    } else if (it == I_BONE_MEAL) {
        if (base == B_WHEAT && BLOCKS[there].level < 7) set_block(w, s, r->x, r->y, r->z, wheat_state(7));
        else if (IS_SAPLING(base)) grow_tree(w, s, r->x, r->y, r->z, base, rand_next(s));   /* used even with no room, as in Beta */
        else if (base == B_COCOA && BLOCKS[there].level < 2) set_block(w, s, r->x, r->y, r->z, cocoa_up(there));   /* 1.5: a size up */
        else if (base == B_GRASS) bone_meal_grass(w, s, r->x, r->y, r->z);   /* 0.8.1 */
        else if (base == B_SWEET_BERRY_BUSH && BLOCKS[there].level < 3)   /* 1.7.4: a berry bush an age older */
            set_block(w, s, r->x, r->y, r->z, berry_state(BLOCKS[there].level + 1));
        else if (base == B_BAMBOO) {                    /* 1.7.4: bamboo one or two higher, never past its height */
            if (!bamboo_grow(w, s, r->x, r->y, r->z, 1 + (int)(rand_next(s) & 1))) return 0;
        }
        else if (IS_TALL_FLOWER(base))                  /* 1.7.4: a tall flower gives another */
            sim_drop_item(s, r->x * FX_ONE + FX_ONE / 2, r->y * FX_ONE + FX_ONE / 2, r->z * FX_ONE + FX_ONE / 2, (item_t)base, 1);
        else if (base == B_BROWN_MUSHROOM || base == B_RED_MUSHROOM) {   /* 0.9.7: a huge mushroom, or nothing (kept) */
            if (!rules_huge_mushroom(w, s, r->x, r->y, r->z, rand_next(s))) return 0;
        } else return 0;
    } else return 0;
    if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
    *ev = SIM_EV_PLACED;
    return 1;
}

/* 0.8: a sign on top of a block stands on a post, its front toward the player; on a side it hangs on the wall.
 * Either way the sign opens to be written on */
static uint32_t place_sign(World *w, Sim *s, Person *me, const RayHit *r, Slot *k)
{
    static const char *const CARD[4] = { "south", "west", "north", "east" };   /* Beta's rotation 0, 4, 8, 12 */
    bid_t there = world_get(w, r->px, r->py, r->pz), st;
    const char *f = "south";
    char p[24];
    int i;
    if (there != B_AIR && !BLOCKS[there].liquid && !(BLOCKS[there].flags & BF_REPLACE)) return 0;
    if (r->py < r->y) return 0;                         /* nothing hangs under a ceiling */
    if (r->py > r->y || (r->px == r->x && r->pz == r->z)) {
        /* 0.9.7: on a post it turns 16 ways to face the player, as in Beta (the four ways are the 0.8 states) */
        int rot = (int)((((uint32_t)(32768u - me->pl.yaw) & 0xFFFFu) + 2048u) >> 12) & 15;
        if (rot & 3) snprintf(p, sizeof(p), "rotation=%d", rot);
        else snprintf(p, sizeof(p), "rotation=%s", CARD[rot >> 2]);
        st = (bid_t)state_with((bid_t)k->item, p);   /* 1.5: the sign's own wood */
    } else {
        f = r->px > r->x ? "east" : r->px < r->x ? "west" : r->pz > r->z ? "south" : "north";
        snprintf(p, sizeof(p), "facing=%s", f);
        st = (bid_t)state_with(WOOD_BLOCK(WOOD_OF(k->item), WP_WALL_SIGN), p);
    }
    if (!rs_supported(w, st, r->px, r->py, r->pz)) return 0;
    for (i = 0; i < LIM(s, ents) && s->ent[i].kind; i++) { }
    if (i == LIM(s, ents)) return SIM_EV_FULL;
    if (!set_block(w, s, r->px, r->py, r->pz, st)) return 0;
    memset(&s->ent[i], 0, sizeof(s->ent[i]));
    s->ent[i].kind = ENT_SIGN;
    s->ent[i].x = r->px; s->ent[i].y = (int16_t)r->py; s->ent[i].z = r->pz;
    if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
    me->open = OPEN_SIGN;
    me->open_x = r->px; me->open_y = r->py; me->open_z = r->pz;
    return SIM_EV_PLACED | SIM_EV_OPEN_SIGN;
}

static uint32_t do_place(World *w, Sim *s, Person *me, const SimIn *in)
{
    RayHit r = player_raycast(w, &me->pl);
    Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
    item_t it = k->count ? k->item : 0;
    bid_t there = B_AIR, st;
    int base = B_AIR, i, rs = 0, pair = 0;
    {
        uint32_t mev = 0;                               /* 0.6.1: a creature in front comes first */
        if (ride_use(w, s, me, in, &mev)) return mev;       /* 0.9: a boat or minecart */
        if (mob_use(w, s, me, &mev)) return mev;
    }
    if (r.hit) {
        there = world_get(w, r.x, r.y, r.z);
        base = state_base(there);
        if (!in->down && (base == B_LEVER || IS_BUTTON(base) || base == B_REPEATER)) return rs_use(w, s, r.x, r.y, r.z);   /* 0.7 */
        if (!in->down && IS_WOOD_DOOR(base)) return use_door(w, s, r.x, r.y, r.z);
        if (!in->down && IS_GATE(base)) return use_gate(w, s, me, r.x, r.y, r.z);   /* 1.4 */
        if (!in->down && base == B_CAKE) return eat_cake(w, s, me, r.x, r.y, r.z, there);   /* 0.8 */
        if (!in->down && IS_TRAPDOOR(base)) return rs_trapdoor_use(w, s, r.x, r.y, r.z);   /* 0.8 */
        if (!in->down && base == B_BED) return home_sleep(w, s, me, r.x, r.y, r.z);
        if (base == B_CAMPFIRE && it && !SLOT_WORN(k) && item_info(it)->tool == TOOL_SHOVEL) {   /* 1.9.8: a shovel puts it out */
            uint32_t cev = SIM_EV_PLACED;
            if (!set_block(w, s, r.x, r.y, r.z, B_CAMPFIRE_OUT)) return 0;
            sim_sound_block(s, SND_BREAK, there, r.x, r.y, r.z);
            wear(s, me, &cev);
            me->say = SAY_FIRE_OUT;
            return cev;
        }
        if (!in->down && (base == B_CAMPFIRE || base == B_CAMPFIRE_OUT)) return home_campfire(w, s, me, r.x, r.y, r.z, it);   /* 1.8.2 */
        if (base == B_GRAVE) return grave_use(w, s, me, r.x, r.y, r.z);   /* 1.8.4 */
        if (!in->down && IS_SIGN(base)) {   /* 0.9.7: dye, glow, or write again */
            uint32_t sev = sign_use(w, s, me, k, it, r.x, r.y, r.z);
            if (sev) return sev;
        }
        if (in->down && base == B_PAINTING) return home_painting_next(w, s, r.x, r.y, r.z);   /* 0.9.7: the next that fits */
        if (!in->down && (base == B_NOTE_BLOCK || base == B_JUKEBOX || base == B_DISPENSER)) {   /* 0.9 */
            uint32_t mev = 0;
            if (music_use(w, s, me, r.x, r.y, r.z, &mev)) return mev;
        }
        if (!in->down && base == B_STONECUTTER) {     /* 1.4.1: its screen is the crafting screen, with its own recipes */
            me->open = OPEN_STONECUTTER;
            me->open_x = r.x; me->open_y = r.y; me->open_z = r.z;
            return SIM_EV_OPEN_TABLE;
        }
        if (base == B_SWEET_BERRY_BUSH && (BLOCKS[there].level == 3 || (BLOCKS[there].level == 2 && it != I_BONE_MEAL))) {
            int n = BLOCKS[there].level == 3 ? 2 + (int)(rand_next(s) & 1) : 1 + (int)(rand_next(s) & 1);   /* 1.7.4: picked, it */
            if (!set_block(w, s, r.x, r.y, r.z, (bid_t)state_with(B_SWEET_BERRY_BUSH, "age=1"))) return 0;   /* starts over */
            sim_drop_item(s, FXI(r.x) + 2048, FXI(r.y) + 2048, FXI(r.z) + 2048, I_SWEET_BERRIES, n);
            return SIM_EV_PLACED;
        }
        if (!in->down && (base == B_TABLE || base == B_CHEST || base == B_FURNACE)) {
            if (base == B_CHEST && !sim_ent(s, r.x, r.y, r.z) && loot_chest(w, r.x, r.y, r.z)
                && !loot_ent(w, s, r.x, r.y, r.z)) return SIM_EV_FULL;
            if (base != B_TABLE && !sim_ent(s, r.x, r.y, r.z)) {   /* 1.9.8: one that came with the land (a cabin's or an igloo's */
                int i;                                             /* furnace): it had no room to keep things, and its screen flickered */
                for (i = 0; i < LIM(s, ents) && s->ent[i].kind; i++) { }
                if (i == LIM(s, ents)) return SIM_EV_FULL;
                memset(&s->ent[i], 0, sizeof(s->ent[i]));
                s->ent[i].kind = base == B_CHEST ? ENT_CHEST : ENT_FURNACE;
                s->ent[i].x = r.x; s->ent[i].y = (int16_t)r.y; s->ent[i].z = r.z;
            }
            me->open = (uint8_t)(base == B_TABLE ? OPEN_TABLE : base == B_CHEST ? OPEN_CHEST : OPEN_FURNACE);
            me->open_x = r.x; me->open_y = r.y; me->open_z = r.z;
            chest_pair_open(w, s, me);                      /* 0.9.7: and its other half */
            return base == B_TABLE ? SIM_EV_OPEN_TABLE : base == B_CHEST ? SIM_EV_OPEN_CHEST : SIM_EV_OPEN_FURNACE;
        }
    }
    {
        uint32_t rev = 0;                               /* 0.9: rails, boats and minecarts */
        if (ride_place(w, s, me, in, &r, &rev)) return rev;
    }
    if (it == B_LILY_PAD) {                             /* 1.5: on still water, aimed at through the water */
        RayHit lr = player_raycast_liquid(w, &me->pl);
        bid_t wt = lr.hit ? world_get(w, lr.x, lr.y, lr.z) : B_AIR;
        if (!(in->press & SIM_PLACE) || !lr.hit || BLOCKS[wt].liquid != LIQ_WATER || BLOCKS[wt].level || lr.y + 1 >= W_Y1(w)
            || world_get(w, lr.x, lr.y + 1, lr.z) != B_AIR || player_overlaps_block(&me->pl, lr.x, lr.y + 1, lr.z)) return 0;
        if (!set_block(w, s, lr.x, lr.y + 1, lr.z, B_LILY_PAD)) return 0;
        if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
        return SIM_EV_PLACED;
    }
    if (it == I_BUCKET || it == I_WATER_BUCKET || it == I_LAVA_BUCKET || it == I_POWDER_SNOW_BUCKET) return use_bucket(w, s, me, k, it, &r);
    if (SLOT_WORN(k)) return 0;                         /* 1.6.4: a worn-out bow, rod, flint and steel or shovel does nothing */
    if (it == I_BOW) return bow_shoot(s, me);
    if (it == I_EGG || it == I_SNOWBALL) return egg_throw(s, me);
    if (it == I_FLARE) return (in->press & SIM_PLACE) ? flare_fire(s, me) : 0;   /* 1.9.8 */
    if (it == I_FLINT_STEEL && r.hit) return fire_light(w, s, me, &r);   /* 0.7: a portal; 0.9: or fire */
    if (it && r.hit) {                                  /* 0.8: tilling, seeds, bone meal */
        uint32_t fev = 0;
        if (farm_use(w, s, me, k, it, &r, in->down, &fev)) return fev;
    }
    if (it == I_FISHING_ROD) return (in->press & SIM_PLACE) ? fish_use(w, s, me) : 0;   /* 0.8: cast, or reel in; a held button does not repeat */
    if (!r.hit) return eat(s, me);
    if (!it) return s->creative ? 0 : SIM_EV_NO_ITEM;
    if (it == I_REDSTONE) rs = 1;                       /* 0.7: redstone dust places wire */
    else if (it >= B_COUNT) return eat(s, me);              /* tools and plain items place nothing */
    else rs = (BLOCKS[it].flags & BF_ATTACH) || it == B_PISTON || it == B_STICKY_PISTON;
    if (IS_SLAB(it) && base == it &&                    /* slab on slab: a full block */
        ((BLOCKS[there].shape == SHAPE_SLAB_LOW && r.py > r.y) || (BLOCKS[there].shape == SHAPE_SLAB_HIGH && r.py < r.y))) {
        st = slab_double(it);                           /* 1.4: from one table, for every slab */
        if (!set_block(w, s, r.x, r.y, r.z, st)) return 0;
        if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
        return SIM_EV_PLACED;
    }
    if (r.py < W_Y0(w) || r.py >= W_Y1(w)) return 0;
    if (BLOCKS[there].flags & BF_REPLACE) { r.px = r.x; r.py = r.y; r.pz = r.z; }   /* over tall grass: it goes */
    if (IS_DOOR(it)) return place_door(w, s, me, &r, k);
    {
        uint32_t hev;                                   /* 0.8: beds, ladders, paintings, trapdoors */
        if (home_place(w, s, me, it, &r, &hev)) {
            if ((hev & SIM_EV_PLACED) && !s->creative && !--k->count) memset(k, 0, sizeof(*k));
            return hev;
        }
    }
    if (IS_SIGN_POST(it)) return place_sign(w, s, me, &r, k);   /* 0.8; 1.5: of any wood */
    if ((it == B_LEAF_LITTER || it == B_WILDFLOWERS) && state_base(world_get(w, r.x, r.y, r.z)) == it
        && BLOCKS[world_get(w, r.x, r.y, r.z)].level < 4) {   /* 1.7.4: one more clump in the same block */
        char p[12];
        snprintf(p, sizeof(p), "amount=%d", BLOCKS[world_get(w, r.x, r.y, r.z)].level + 1);
        if (!set_block(w, s, r.x, r.y, r.z, (bid_t)state_with(it, p))) return 0;
        if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
        return SIM_EV_PLACED;
    }
    there = world_get(w, r.px, r.py, r.pz);
    if (there != B_AIR && !BLOCKS[there].liquid && !(BLOCKS[there].flags & BF_REPLACE)) return 0;
    if (rs) {
        st = rs_place_state(w, me, it, &r);
        if (!st || (BLOCKS[st].solid && player_overlaps_block(&me->pl, r.px, r.py, r.pz))) return 0;
        if (!set_block(w, s, r.px, r.py, r.pz, st)) return 0;
        if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
        return SIM_EV_PLACED;
    }
    if ((BLOCKS[it].flags & BF_PLANT) && !plant_ground(w, it, r.px, r.py, r.pz)) return 0;
    if (IS_TALL_PLANT(it)) {                            /* 1.7.4: two blocks, as a door is */
        bid_t up = world_get(w, r.px, r.py + 1, r.pz);
        if (r.py + 1 >= W_Y1(w) || (up != B_AIR && !(BLOCKS[up].flags & BF_REPLACE))) return 0;
        if (!set_block(w, s, r.px, r.py, r.pz, it)) return 0;
        set_block(w, s, r.px, r.py + 1, r.pz, tall_upper(it));
        if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
        return SIM_EV_PLACED;
    }
    if (it == B_CAKE && !BLOCKS[world_get(w, r.px, r.py - 1, r.pz)].solid) return 0;   /* 0.8: a cake stands on something */
    if (BLOCKS[it].solid && player_overlaps_block(&me->pl, r.px, r.py, r.pz)) return 0;
    if (r.py < W_Y0(w) || r.py >= W_Y1(w)) return 0;
    if (it == B_CHEST && !chest_place_ok(w, r.px, r.py, r.pz, &pair)) return 0;   /* 0.9.7: never three in a row */
    i = ENT_MAX;
    if (it == B_CHEST || it == B_FURNACE) {
        BlockEnt *old = sim_ent(s, r.px, r.py, r.pz);   /* 0.9.3: one left over at this spot is taken over, never
                                                         * found again by the new chest (Beta: a new chest is empty) */
        if (old) i = (int)(old - s->ent);
        else {
            for (i = 0; i < LIM(s, ents) && s->ent[i].kind; i++) { }
            if (i == LIM(s, ents)) return SIM_EV_FULL;
        }
    }
    st = facing_state(it, me, &r);
    if (it == B_CHEST && pair) {                        /* 0.9.7: both halves face the same way, across the pair */
        int32_t ox = r.px + PAIR_DX[pair], oz = r.pz + PAIR_DZ[pair];
        bid_t other = world_get(w, ox, r.py, oz);
        const char *op = BLOCKS[other].props ? BLOCKS[other].props : "";
        int along_x = pair <= CHEST_PAIR_EAST;
        if (along_x ? (strstr(op, "north") || strstr(op, "south")) : (strstr(op, "east") || strstr(op, "west"))) st = other;
        else {
            st = (bid_t)state_with(B_CHEST, along_x ? (fx_cos(me->pl.yaw) > 0 ? "facing=north" : "facing=south")
                                                    : (fx_sin(me->pl.yaw) > 0 ? "facing=west" : "facing=east"));
            set_block(w, s, ox, r.py, oz, st);
        }
    }
    if (!set_block(w, s, r.px, r.py, r.pz, st)) return 0;
    if (i < ENT_MAX) {
        memset(&s->ent[i], 0, sizeof(s->ent[i]));
        s->ent[i].kind = it == B_CHEST ? ENT_CHEST : ENT_FURNACE;
        s->ent[i].x = r.px; s->ent[i].y = (int16_t)r.py; s->ent[i].z = r.pz;
    }
    if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
    if (it == B_PUMPKIN || it == B_JACK_O_LANTERN) mob_frost_build(w, s, me, r.px, r.py, r.pz);   /* 1.8.4: on two snow blocks */
    return SIM_EV_PLACED;
}

/* click on the press tick, then repeat every few ticks while held */
static int want(uint8_t bit, const SimIn *in, int8_t *wait)
{
    if (in->press & bit) { *wait = 6; return 1; }
    if (in->held & bit) {
        if (--*wait <= 0) { *wait = 5; return 1; }
        return 0;
    }
    *wait = 0;
    return 0;
}

/* ---- screens: moving stacks, crafting ---- */
static int armor_fits(int slot, const Slot *k)        /* 0.7.1: only a helmet goes on the head, and so on */
{
    const ItemInfo *t;
    if (slot < SLOT_ARMOR || slot >= SLOT_ARMOR + ARMOR_N) return 1;
    t = item_info(k->item);
    return t && t->tool == TOOL_ARMOR && t->tier == slot - SLOT_ARMOR;
}
static void do_op(World *w, Sim *s, Person *me, const SimIn *in)
{
    Slot *a = sim_slot(s, me, in->a), *b = sim_slot(s, me, in->b);
    const ItemInfo *t;
    int n;
    switch (in->op) {
    case OP_CLOSE: me->open = OPEN_NONE; return;
    case OP_TEXT: sign_type(s, me, in->a); return;          /* 0.8 */
    case OP_DIFFICULTY:                                 /* 0.9.7: from the pause menu, so a replay changes it too */
        if (in->a < DIFF_COUNT && in->a != s->difficulty) { s->difficulty = in->a; s->hash = mix32(s->hash, 0xD1F00000u | in->a); }
        return;
    case OP_RULE:                                       /* 1.8.3: also through the Sim, so a replay changes it too */
        if (in->a < RULE_N && in->b <= 1 && s->rules[in->a] != in->b) { s->rules[in->a] = in->b; s->hash = mix32(s->hash, 0x52550000u | in->a << 8 | in->b); }
        return;
    case OP_SORT: if (in->a == 1) pocket_sort(me); else chest_sort(s, me); return;   /* 0.9.7 the chest; 1.1 a = 1: the pockets */
    case OP_MATCH: chest_match(s, me); return;
    case OP_EAT: eat(s, me); return;
    case OP_PICK: {
        item_t it = (item_t)(in->a | (in->b << 8));
        Slot *k = &me->inv.s[me->inv.sel % HOTBAR_N];
        if (!s->creative || !item_info(it) || !item_info(it)->stack) return;   /* 0.8.2: no picking things that are never items, like a piston head */
        k->item = it; k->count = 1; k->used = 0;
        return;
    }
    case OP_DROP:                                       /* thrown a block's length ahead, or at the feet if a wall is there */
        if (a && a->count) {
            fx32 x = me->pl.x + fx_sin(me->pl.yaw), z = me->pl.z + fx_cos(me->pl.yaw), y = me->pl.y + FXI(1);
            if (BLOCKS[world_get(w, fx_floor(x), fx_floor(y), fx_floor(z))].solid) { x = me->pl.x; z = me->pl.z; y = me->pl.y + 1024; }
            drop_spawn(s, x, y, z, a, 40);
            memset(a, 0, sizeof(*a));
        }
        return;
    }
    if (!a || !b || a == b || !a->count) return;
    if (me->open == OPEN_FURNACE && in->b == SLOT_C + FURN_OUT) return;   /* the output only empties */
    if (me->open == OPEN_FURNACE && in->a == SLOT_C + FURN_OUT && b->count && b->item != a->item) return;   /* 0.8.2: nor swaps something in */
    if (s->limited == EDGE_KIND_ISLAND && me->open == OPEN_FURNACE && in->a == SLOT_C + FURN_OUT && (a->item == I_COPPER_INGOT || (item_info(a->item) && item_info(a->item)->food)))
        sim_achieve(me, a->item == I_COPPER_INGOT ? ACH_IRON : ACH_FISH);   /* 1.9.9: the tutorial's stops take any metal, any meal */
    if (me->open == OPEN_FURNACE && in->a == SLOT_C + FURN_OUT && (a->item == I_IRON_INGOT || a->item == I_COOKED_FISH))
        sim_achieve(me, a->item == I_IRON_INGOT ? ACH_IRON : ACH_FISH);   /* 0.9.3: taken out of the furnace, as in Beta */
    t = item_info(a->item);
    if (!t) return;
    if (!armor_fits(in->b, a) || (in->op == OP_MOVE && b->count && !armor_fits(in->a, b))) return;   /* 0.7.1 */
    if (in->op == OP_MOVE && (b->count && (b->item != a->item || t->stack == 1))) {
        Slot x = *a; *a = *b; *b = x;                   /* different things: swap */
        return;
    }
    if (b->count && b->item != a->item) return;
    n = in->op == OP_MOVE1 ? 1 : in->op == OP_HALF ? (a->count + 1) / 2 : a->count;
    if (n > t->stack - b->count) n = t->stack - b->count;
    if (n <= 0) return;
    if (!b->count) { b->item = a->item; b->used = a->used; }
    b->count = (uint8_t)(b->count + n);
    a->count = (uint8_t)(a->count - n);
    if (!a->count) memset(a, 0, sizeof(*a));
}

/* 1.6.4: a repair: as many of its material as it needs, or all there is, each giving back its share of the uses */
static uint32_t do_repair(Sim *s, Person *me, int n)
{
    Slot *k = n < INV_N ? &me->inv.s[n] : n < INV_N + ARMOR_N ? &me->armor[n - INV_N] : NULL;
    const ItemInfo *t = k && k->count ? item_info(k->item) : NULL;
    item_t mat = 0;
    int cost = t ? repair_info(k->item, &mat) : 0, share, need, have;
    if (!cost || !k->used || me->open != OPEN_TABLE) return SIM_EV_CRAFT_FAIL;
    share = (t->uses + cost - 1) / cost;
    need = (k->used + share - 1) / share;
    have = repair_count(&me->inv, mat);
    if (!have) return SIM_EV_CRAFT_FAIL;
    if (need > have) need = have;
    repair_take(&me->inv, mat, need);
    k->used = (uint16_t)(k->used > need * share ? k->used - need * share : 0);
    s->hash = sim_mix(s->hash, 0x4E9A0000u ^ (uint32_t)n << 8 ^ (uint32_t)need);
    return SIM_EV_CRAFTED;
}

static uint32_t do_craft(Sim *s, Person *me, int r)
{
    const Recipe *k;
    Inventory t;
    int i;
    if (!s->creative && r >= RECIPE_N) return do_repair(s, me, r - RECIPE_N);   /* 1.6.4 */
    if (s->creative || r < 0 || r >= RECIPE_N) return SIM_EV_CRAFT_FAIL;
    k = &RECIPES[r];
    if (!at_station(me, k->table) || !can_craft(&me->inv, r)) return SIM_EV_CRAFT_FAIL;   /* 1.4.1: or a stonecutter */
    t = me->inv;
    craft_take(&t, r);                                  /* 0.7.3: planks of any wood where any will do */
    i = slots_add(t.s, INV_N, k->out, k->nout);
    me->inv = t;
    if (i) {                                            /* no room: the rest lands at the player's feet */
        Slot left;
        left.item = k->out; left.count = (uint8_t)i; left.pad = 0; left.used = 0;
        drop_spawn(s, me->pl.x, me->pl.y, me->pl.z, &left, 40);
    }
    for (i = 0; i < RECIPE_IN; i++) {                   /* 0.8: what an input leaves (the cake's milk buckets come back empty) */
        const ItemInfo *ti = k->n[i] ? item_info(k->in[i]) : NULL;
        int n;
        if (!ti || !ti->left) continue;
        n = slots_add(me->inv.s, INV_N, ti->left, k->n[i]);
        if (n) sim_drop_item(s, me->pl.x, me->pl.y, me->pl.z, ti->left, n);
    }
    ach_item(me, k->out, 1);                             /* 0.9.3 */
    return SIM_EV_CRAFTED;
}

static void furnace_tick(BlockEnt *e)
{
    Slot *in = &e->s[FURN_IN], *fuel = &e->s[FURN_FUEL], *out = &e->s[FURN_OUT];
    const ItemInfo *ti = in->count ? item_info(in->item) : NULL, *tf = fuel->count ? item_info(fuel->item) : NULL;
    item_t made = ti ? ti->smelt : 0;
    int can = made && (!out->count || (out->item == made && out->count < item_info(made)->stack));
    if (e->burn) e->burn--;
    if (!e->burn && can && tf && tf->burn) {
        e->burn = e->burn_max = tf->burn;
        if (!--fuel->count) {
            item_t left = tf->left;                    /* a lava bucket leaves its bucket */
            memset(fuel, 0, sizeof(*fuel));
            if (left) { fuel->item = left; fuel->count = 1; }
        }
    }
    if (!e->burn || !can) { e->cook = 0; return; }
    if (++e->cook < COOK_TICKS) return;
    e->cook = 0;
    if (!--in->count) memset(in, 0, sizeof(*in));
    if (!out->count) { out->item = made; out->used = 0; }
    out->count++;
}

static void body_tick(World *w, Sim *s, Person *me, uint32_t *ev)
{
    Player *p = &me->pl;
    if (s->creative) return;
    if (p->flying || p->in_water || rules_soft_land(w, p) || player_in_web(w, p) || player_on_ladder(w, p)) me->fall_top = p->y;   /* 0.7.3: a web breaks a fall; 0.8 so does a ladder */
    else if (p->on_ground) {
        fx32 d = me->fall_top - p->y;
        if (d > FXI(FALL_SAFE)) *ev |= hurt(s, me, rules_fall(d), HURT_FALL);
        if (d >= 2048) trample(w, s, me);                   /* 0.8: a jump or a fall, not a step up */
        me->fall_top = p->y;
    } else if (p->y > me->fall_top) me->fall_top = p->y;

    if (BLOCKS[world_get(w, fx_floor(p->x), fx_floor(p->y + EYE_H), fx_floor(p->z))].liquid == LIQ_WATER) {
        if (me->air) me->air--;
        else if (s->ticks % 20 == 0) *ev |= hurt(s, me, DROWN_HURT, HURT_DROWN);
    } else {
        me->air = AIR_MAX;
    }
    if (s->ticks % 10 == 0) {                           /* 0.9.3: a head inside a whole solid block (sand fell on it, a piston
                                                         * pushed one in) chokes, CHOKE_HURT every half second, as in Beta */
        int k, in = 0;
        for (k = 0; k < 4 && !in; k++) {
            bid_t at = world_get(w, fx_floor(p->x + (k & 1 ? 1106 : -1106)), fx_floor(p->y + EYE_H), fx_floor(p->z + (k & 2 ? 1106 : -1106)));
            in = BLOCKS[at].solid && BLOCKS[at].opaque && !BLOCKS[at].liquid && (BLOCKS[at].shape == SHAPE_CUBE || BLOCKS[at].shape == SHAPE_BLOCK);
        }
        if (in) *ev |= hurt(s, me, CHOKE_HURT, HURT_SUFFOCATE);
    }
    /* lava burns; cactus pricks anything leaning on it */
    if (s->ticks % 10 == 0) {
        int32_t x, y, z;
        int lava = 0, prick = 0, berry = 0, powder = 0;
        for (y = fx_floor(p->y); y <= fx_floor(p->y + 7372); y++)
            for (z = fx_floor(p->z - 1485); z <= fx_floor(p->z + 1484); z++)
                for (x = fx_floor(p->x - 1485); x <= fx_floor(p->x + 1484); x++) {
                    bid_t id = world_get(w, x, y, z);
                    int inside = player_overlaps_block(p, x, y, z);
                    if (inside && BLOCKS[id].liquid == LIQ_LAVA) lava = 1;
                    if (id == B_CACTUS) prick = 1;
                    if (inside && state_base(id) == B_SWEET_BERRY_BUSH && BLOCKS[id].level) berry = 1;
                    if (inside && id == B_POWDER_SNOW) powder = 1;
                }
        {                                               /* 1.7.6: the cold creeps in, and after 7 seconds it hurts; any leather keeps it out */
            int leather = 0, i;
            for (i = 0; i < ARMOR_N; i++) leather |= me->armor[i].count && me->armor[i].item >= I_LEATHER_HELMET && me->armor[i].item <= I_LEATHER_BOOTS;
            if (powder && !leather && !s->creative) me->frost = (uint8_t)(me->frost + 10 > FROST_FULL + 20 ? FROST_FULL + 20 : me->frost + 10);
            else me->frost = (uint8_t)(me->frost > 20 ? me->frost - 20 : 0);
            if (me->frost >= FROST_FULL && s->ticks % 40 == 0) *ev |= hurt(s, me, COLD_HURT, HURT_FREEZE);
        }
        if (lava) *ev |= hurt(s, me, LAVA_HURT, HURT_LAVA);
        else if (prick) *ev |= hurt(s, me, PRICK_HURT, HURT_CACTUS);
        else if (berry && !me->pl.flying && s->ticks % 20 == 0       /* 1.7.4: thorns scratch a body pushing through at a walk, */
                 && (p->vx > 200 || p->vx < -200 || p->vz > 200 || p->vz < -200)) *ev |= hurt(s, me, PRICK_HURT, HURT_BUSH);   /* not one sneaking */
    }
    {                                                   /* 0.9: fire hurts and sets the player alight for 15 seconds (lava 30),
                                                         * burning hurts once a second, and water puts it out, as in Beta */
        int32_t x, y, z;
        int fire = 0;
        for (y = fx_floor(p->y); y <= fx_floor(p->y + 7372) && !fire; y++)
            for (z = fx_floor(p->z - 1485); z <= fx_floor(p->z + 1484) && !fire; z++)
                for (x = fx_floor(p->x - 1485); x <= fx_floor(p->x + 1484) && !fire; x++)
                    fire = state_base(world_get(w, x, y, z)) == B_FIRE && player_overlaps_block(p, x, y, z);
        if (p->in_water == LIQ_WATER || (me->burn && s->raining && sim_rain_at(w, s, fx_floor(p->x), fx_floor(p->y + 7372), fx_floor(p->z)) == 1)) me->burn = 0;   /* 0.9: rain too */
        else if (p->in_water == LIQ_LAVA) me->burn = 600;
        if (fire) {
            if (me->burn < 300) me->burn = 300;
            if (s->ticks % 10 == 0) *ev |= hurt(s, me, BURN_HURT, HURT_FIRE);
        } else if (me->burn && p->in_water != LIQ_LAVA && !(--me->burn % 20)) *ev |= hurt(s, me, BURN_HURT, HURT_FIRE);
    }
    rules_player_tick(s, me);                               /* 0.9.7: Peaceful heals and keeps the food full */
    /* 1.8.3: what monsters left on you, and the World setting for hunger */
    if (me->fx_hunger) { me->fx_hunger--; me->tired = (uint16_t)(me->tired + 25); }   /* about 5 of the 100 food in 2 s */
    if (me->fx_slow) me->fx_slow--;
    if (me->fx_noheal) me->fx_noheal--;
    if (!s->rules[RULE_HUNGER]) { me->tired = 0; if (me->food < FOOD_MAX) me->food = FOOD_MAX; }
    /* hunger: tiredness wears the food down; nearly full food heals, none at all hurts */
    while (me->tired >= HUNGER_COST) { me->tired = (uint16_t)(me->tired - HUNGER_COST); if (me->food) me->food--; }
    if (s->ticks % HEAL_EVERY == 0 && me->health && me->food >= HEAL_FOOD && me->health < HEALTH_MAX && !me->fx_noheal) {   /* 1.9.8: a point at a time */
        me->health++;
        me->tired = (uint16_t)(me->tired + HEAL_TIRED);
    }
    if (s->ticks % STARVE_EVERY == 0 && !me->food && me->health > rules_starve_floor(s)) *ev |= hurt(s, me, STARVE_HURT, HURT_STARVE);   /* 0.9.7: the floor by difficulty */
    if (!me->health) {                                   /* everything carried stays where the player fell */
        /* 0.9.7: a stats hook for deaths (cause s->last_hurt) can go here */
        if (!s->rules[RULE_KEEP] && !grave_make(w, s, me)) {   /* 1.8.3: World settings: keep your things; 1.8.4: else a grave */
            spill(s, p->x, p->y + 2048, p->z, me->inv.s, INV_N, 40);
            spill(s, p->x, p->y + 2048, p->z, me->armor, ARMOR_N, 40);   /* 0.7.1 */
        }
        me->fx_hunger = me->fx_slow = me->fx_noheal = 0;
        respawn(s, me);
        *ev |= SIM_EV_DIED;
    }
}

/* a furnace looks lit while it burns. Only loaded blocks change, and nothing in the run reads it */
static void furnace_look(World *w, const BlockEnt *e)
{
    bid_t id;
    const char *f;
    char want[32];
    int n = 0, lit;
    if (!world_column(w, floor_shift(e->x, 4), floor_shift(e->z, 4))) return;
    id = world_get(w, e->x, e->y, e->z);
    if (state_base(id) != B_FURNACE || !BLOCKS[id].props || !(f = strstr(BLOCKS[id].props, "facing="))) return;
    lit = strstr(BLOCKS[id].props, "lit=true") != NULL;
    if (lit == (e->burn > 0)) return;
    memcpy(want, "facing=", 7);
    for (f += 7, n = 7; *f && *f != ',' && n < 20; f++) want[n++] = *f;
    want[n] = 0;
    if (e->burn) memcpy(want + n, ",lit=true", 10);
    world_set(w, e->x, e->y, e->z, (bid_t)state_with(B_FURNACE, want));
}

/* 0.7.3: cactus and sugar cane grow one block on top, up to 3 tall, as in Beta (where it takes 16 random ticks; here 1 in 16) */
static void grow_stack(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int32_t low = y;
    while (low > W_Y0(w) && world_get(w, x, low - 1, z) == id) low--;   /* 1.9.8: below y 0 too, or it grew without end */
    while (y + 1 < W_Y1(w) && world_get(w, x, y + 1, z) == id) y++;
    if (y - low + 1 >= 3 || y + 1 >= W_Y1(w) || world_get(w, x, y + 1, z) != B_AIR) return;
    if (!plant_ground(w, id, x, y + 1, z)) return;
    set_block(w, s, x, y + 1, z, id);
}

/* 0.8.3: the light a plant or the ground at (x, y, z) gets now: the sky's, darker at night, or a torch's */
static int lit_now(const World *w, const Sim *s, int32_t x, int32_t y, int32_t z)
{
    uint8_t l = world_light(w, x, y, z);
    int sky = (l >> 4) - sim_sky_dark(s);
    return (l & 15) > sky ? (l & 15) : sky;
}

#define SHADES(b) (BLOCKS[b].opaque || BLOCKS[b].liquid || (b) == B_ICE)   /* shuts the light out of the grass under it */

/* 0.8.3: as in Beta, grass under a block that shuts out the light dies back to dirt, and lit grass spreads to dirt
 * near it; thin snow melts by a torch's light of 12 or more, ice by 9 or more (to water, or to nothing in the Nether) */
static int ground_tick(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id, uint32_t r)
{
    bid_t up;
    if (id == B_SNOW_LAYER || id == B_ICE) {
        if (id == B_SNOW_LAYER && y > W_Y0(w) && !sim_snow_holds(world_get(w, x, y - 1, z)))
            return set_block(w, s, x, y, z, B_AIR);     /* 0.9.4: snow left over nothing (saved worlds) goes, as in Beta */
        if ((world_light(w, x, y, z) & 15) <= (id == B_ICE ? 8 : 11)) return 0;
        set_block(w, s, x, y, z, id == B_ICE && !IN_NETHER(x) ? B_WATER : B_AIR);
        if (id == B_SNOW_LAYER && y > W_Y0(w) && state_base(world_get(w, x, y - 1, z)) == B_GRASS) set_block(w, s, x, y - 1, z, B_GRASS);
        return 1;
    }
    if (y + 1 >= W_Y1(w)) return 0;
    up = world_get(w, x, y + 1, z);
    if (SHADES(up) && lit_now(w, s, x, y + 1, z) < 4) {
        if (!(r & 3)) return set_block(w, s, x, y, z, B_DIRT);
    } else if (lit_now(w, s, x, y + 1, z) >= 9) {
        int32_t nx = x + (int32_t)((r >> 2) % 3) - 1, ny = y + (int32_t)((r >> 4) % 5) - 3, nz = z + (int32_t)((r >> 7) % 3) - 1;
        if (ny < W_Y0(w) || ny + 1 >= W_Y1(w) || !in_area(s, nx, nz, 0) || world_get(w, nx, ny, nz) != B_DIRT) return 0;
        up = world_get(w, nx, ny + 1, nz);
        if (!SHADES(up) && lit_now(w, s, nx, ny + 1, nz) >= 4) return set_block(w, s, nx, ny, nz, B_GRASS);
    }
    return 0;
}

/* 0.7.1: random ticks. Each tick, 3 cells in each 16-high section of the 3 x 3 columns get a turn, picked by a
 * hash of the tick (never the run's random numbers, so a world with nothing that grows runs as before).
 * Saplings use the turn; 0.7.3: so do cactus and sugar cane; 0.8.3: grass, thin snow and ice */
/* 0.9.5: a liquid source with air below it or beside it (a spring that terrain 6 set into a cave wall or cliff) */
static int spring_open(const World *w, int32_t x, int32_t y, int32_t z)
{
    return world_get(w, x, y - 1, z) == B_AIR || world_get(w, x + 1, y, z) == B_AIR || world_get(w, x - 1, y, z) == B_AIR
        || world_get(w, x, y, z + 1) == B_AIR || world_get(w, x, y, z - 1) == B_AIR;
}

/* 1.5: cocoa a size up, and vines growing down */
static bid_t cocoa_age(bid_t id, int age)
{
    char p[32];
    const char *f = strstr(BLOCKS[id].props, "facing=");
    int n = 0;
    while (f && f[7 + n] && f[7 + n] != ',' && n < 8) n++;
    snprintf(p, sizeof(p), "facing=%.*s,age=%d", n, f ? f + 7 : "south", age);
    return (bid_t)state_with(B_COCOA, p);
}
static bid_t cocoa_up(bid_t id) { return cocoa_age(id, BLOCKS[id].level + 1); }
static void vine_grow(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id)
{
    int n = 1;
    int32_t b = y;
    if (strstr(BLOCKS[id].props, "stop=true")) return;
    while (n < 12 && b > 1 && state_base(world_get(w, x, b - 1, z)) == B_VINE) { b--; n++; }
    if (b != y) return;                                 /* only the bottom end grows */
    while (n < 12 && y + 1 < W_Y1(w) && state_base(world_get(w, x, y + n, z)) == B_VINE) n++;   /* up to its top */
    if (n >= 12 || world_get(w, x, y - 1, z) != B_AIR) return;   /* never more than 12, never sideways */
    set_block(w, s, x, y - 1, z, (bid_t)state_with(B_VINE, BLOCKS[id].props));
}

static void grow_tick(World *w, Sim *s)
{
    int c, cx, cz, sy, k, n = LAND_N(s);
    /* 0.9.1: the 3 x 3 chunks in the same order (c = cz * 3 + cx), with no % 3 or / 3: the DSi has no divide */
    for (cz = 0; cz < n; cz++) for (cx = 0; cx < n; cx++) for (c = cz * n + cx, sy = W_SY0(w); sy < W_SY1(w); sy++) for (k = 0; k < 3; k++) {
        uint32_t h = mix32(mix32(0x6A0E0000u ^ s->ticks, (uint32_t)(c * 64 + sy * 4 + k)), (uint32_t)s->area_cx ^ ((uint32_t)s->area_cz << 16));
        int32_t x = near_x0(s) + cx * 16 + (int32_t)(h & 15), y = sy * 16 + (int32_t)((h >> 4) & 15), z = near_z0(s) + cz * 16 + (int32_t)((h >> 8) & 15);
        bid_t id = y < s->area_y0 ? B_STONE : world_get(w, x, y, z);   /* 1.6.5: under where the tick works, nothing grows */
        int base = state_base(id);                      /* 0.9.1: looked up once (432 cells a tick) */
        if (IS_SAPLING(base)) sim_grow(w, s, x, y, z, h >> 12);
        else if ((id == B_CACTUS || id == B_SUGAR_CANE) && !((h >> 12) & 3)) grow_stack(w, s, x, y, z, id);   /* 0.7.3 */
        else if (base == B_GRASS || id == B_SNOW_LAYER || id == B_ICE) sim_grow(w, s, x, y, z, h >> 12);   /* 0.8.3 */
        else if (id == B_BROWN_MUSHROOM || id == B_RED_MUSHROOM) sim_grow(w, s, x, y, z, h >> 12);   /* 0.9.7 */
        else if (w->gen >= 6 && BLOCKS[id].liquid && !BLOCKS[id].level && spring_open(w, x, y, z)) schedule(w, s, x, y, z);   /* 0.9.5: a terrain 6 spring starts to flow */
        else if (BLOCKS[id].liquid == LIQ_LAVA) fire_lava_tick(w, s, x, y, z, h >> 12);   /* 0.9: lava lights what burns near it */
        else if (state_base(id) == B_PORTAL) sim_sound(s, SND_PORTAL, x, y, z, 0);   /* 0.9.1: a portal's hum now and then */
        else if (BLOCKS[id].liquid == LIQ_WATER && BLOCKS[id].level) sim_sound(s, SND_WATER, x, y, z, 1);   /* running water */
        else if (state_base(id) == B_FIRE) schedule(w, s, x, y, z);   /* 0.9.1: a fire left out of a full update list gets its turn back */
        else if (base == B_LOCKED_CHEST) set_block(w, s, x, y, z, B_AIR);   /* 0.9.3: as in Beta, its first random tick takes it */
        else if (base == B_VINE && !((h >> 12) & 3)) vine_grow(w, s, x, y, z, id);   /* 1.5 */
        else if (base == B_SWEET_BERRY_BUSH && BLOCKS[id].level < 3 && (h >> 12) % 5 == 0 && lit_now(w, s, x, y + 1, z) >= 9)
            set_block(w, s, x, y, z, berry_state(BLOCKS[id].level + 1));   /* 1.7.4 */
        else if (id == B_BAMBOO && !((h >> 12) & 1)) bamboo_grow(w, s, x, y, z, 1);   /* 1.7.4: twice as quick as cane */
        else if (base == B_COCOA && BLOCKS[id].level < 2 && (h >> 12) % 5 == 0) set_block(w, s, x, y, z, cocoa_up(id));
        else if (id == B_BUDDING_AMETHYST && y + 1 < W_Y1(w) && (h >> 12) % AMETHYST_GROW == 0) {   /* 1.3: a cluster on top */
            bid_t up = world_get(w, x, y + 1, z);                   /* 1.4.1: through three buds, small to large, first */
            bid_t next = up == B_AIR ? B_SMALL_AMETHYST_BUD : up == B_SMALL_AMETHYST_BUD ? B_MEDIUM_AMETHYST_BUD
                       : up == B_MEDIUM_AMETHYST_BUD ? B_LARGE_AMETHYST_BUD : up == B_LARGE_AMETHYST_BUD ? B_AMETHYST_CLUSTER : B_AIR;
            if (next != B_AIR) set_block(w, s, x, y + 1, z, next);
        }
        {                                               /* 0.8: crops and farmland get turns of their own. The pick above is a
                                                         * CRC, so the same cell often comes up three times in a few ticks; a
                                                         * multiplying hash spreads these turns out, one roll each */
            uint32_t q = (s->ticks * 0x9E3779B1u) ^ ((uint32_t)(c * 64 + sy * 4 + k) * 0x85EBCA77u)
                       ^ ((uint32_t)s->area_cx * 0xC2B2AE3Du) ^ ((uint32_t)s->area_cz * 0x27D4EB2Fu);
            q ^= q >> 15; q *= 0x2C1B3C6Du; q ^= q >> 12; q *= 0x297A2D39u; q ^= q >> 15;
            x = near_x0(s) + cx * 16 + (int32_t)(q & 15); y = sy * 16 + (int32_t)((q >> 4) & 15); z = near_z0(s) + cz * 16 + (int32_t)((q >> 8) & 15);
            id = y < s->area_y0 ? B_STONE : world_get(w, x, y, z);
            base = state_base(id);
            if (base == B_WHEAT || base == B_FARMLAND) sim_grow(w, s, x, y, z, q >> 12);
        }
    }
}

/* 0.9: 1 oak sapling in 10 grows a big oak, the shape terrain 5 makes. It needs room for its trunk and branches,
 * or the sapling waits, as in Beta. Leaves fill only air and what a block may replace */
static int room_for_log(const World *w, int32_t x, int32_t y, int32_t z)
{
    bid_t at = world_get(w, x, y, z);
    return y < W_Y1(w) && (at == B_AIR || (BLOCKS[at].flags & BF_REPLACE) || IS_LEAVES(state_base(at)));
}

static int grow_big_oak(World *w, Sim *s, int32_t x, int32_t y, int32_t z, uint32_t r)
{
    BigOak o;
    int32_t h = y - 1;
    int c, dy, a, b, k, bx, by, bz;
    big_oak_shape(r, &o);
    if (h + o.trunk + 3 >= W_Y1(w)) return 0;
    for (dy = 2; dy <= o.trunk; dy++) if (!room_for_log(w, x, h + dy, z)) return 0;
    for (c = 1; c < o.n; c++) for (k = 1; big_oak_branch(&o, c, k, &bx, &by, &bz); k++)
        if (!room_for_log(w, x + bx, h + by, z + bz)) return 0;
    if (state_base(world_get(w, x, h, z)) == B_GRASS) set_block(w, s, x, h, z, B_DIRT);
    for (dy = 1; dy <= o.trunk; dy++) set_block(w, s, x, h + dy, z, B_LOG);
    for (c = 1; c < o.n; c++) for (k = 1; big_oak_branch(&o, c, k, &bx, &by, &bz); k++)
        if (world_get(w, x + bx, h + by, z + bz) != B_LOG) set_block(w, s, x + bx, h + by, z + bz, B_LOG);
    for (c = 0; c < o.n; c++) for (dy = -1; dy <= 2; dy++) for (b = -2; b <= 2; b++) for (a = -2; a <= 2; a++) {
        int32_t lx = x + o.c[c][0] + a, ly = h + o.c[c][1] + dy, lz = z + o.c[c][2] + b;
        bid_t at;
        if (!big_oak_leaf(a, dy, b)) continue;
        at = world_get(w, lx, ly, lz);
        if (at == B_AIR || (BLOCKS[at].flags & BF_REPLACE)) set_block(w, s, lx, ly, lz, B_LEAVES);
    }
    return 1;
}


/* 1.5: the new woods grow through tree.c. A jungle or dark oak sapling with three more of its kind in a square grows
 * the big tree there, or nothing if it has no room (the saplings stay); alone it grows the small one */
typedef struct { World *w; Sim *s; int place, ok, sap; } Grow15;
static void grow15_put(void *ctx, int x, int y, int z, bid_t id, int how)
{
    Grow15 *g = (Grow15 *)ctx;
    bid_t at = world_get(g->w, x, y, z);
    int base = state_base(at);
    if (!g->place) {
        if (y < W_Y0(g->w) + 1 || y >= W_Y1(g->w)) { g->ok = 0; return; }
        if (how == TP_LEAF || base == g->sap) return;
        if (how == TP_ROOT) return;
        if (!room_for_log(g->w, x, y, z)) g->ok = 0;
        return;
    }
    if (how == TP_LEAF) { if (at == B_AIR || (BLOCKS[at].flags & BF_REPLACE)) set_block(g->w, g->s, x, y, z, id); return; }
    if (how == TP_ROOT) {
        if (base == B_GRASS) set_block(g->w, g->s, x, y, z, B_DIRT);
        else if (at == B_AIR || (BLOCKS[at].flags & BF_REPLACE)) set_block(g->w, g->s, x, y, z, id);
        return;
    }
    set_block(g->w, g->s, x, y, z, id);
}
static int grow_tree15(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int kind, uint32_t r)
{
    Grow15 g;
    int w8 = WOOD_OF(kind), shape = w8 == WOOD_JUNGLE ? TS_JUNGLE : w8 == WOOD_ACACIA ? TS_ACACIA : w8 == WOOD_SPRUCE ? -1 : TS_DARK_OAK, i;
    int32_t ox = x, oz = z;
    if (w8 != WOOD_ACACIA) for (i = 0; i < 4; i++) {    /* the square it is part of, if any */
        int32_t ax = x - (i & 1), az = z - (i >> 1);
        if (state_base(world_get(w, ax, y, az)) == kind && state_base(world_get(w, ax + 1, y, az)) == kind
            && state_base(world_get(w, ax, y, az + 1)) == kind && state_base(world_get(w, ax + 1, y, az + 1)) == kind) {
            ox = ax; oz = az; shape = w8 == WOOD_JUNGLE ? TS_JUNGLE_BIG : w8 == WOOD_SPRUCE ? TS_GIANT_SPRUCE : TS_DARK_OAK_BIG;
            break;
        }
    }
    if (shape < 0) return 0;                            /* 1.7.5: a spruce sapling alone grows the old way */
    if (!in_area(s, ox, oz, tree_reach(shape) + 1) || y + tree_height(shape, r) >= W_Y1(w)) return 0;
    g.w = w; g.s = s; g.place = 0; g.ok = 1; g.sap = kind;
    tree_shape(shape, r, ox, y - 1, oz, grow15_put, &g);
    if (!g.ok) return 0;
    g.place = 1;
    for (i = 0; i < 4; i++) {                           /* the saplings go, the ground under them turns to dirt */
        int32_t ax = ox + (i & 1), az = oz + (i >> 1);
        if (i && shape != TS_JUNGLE_BIG && shape != TS_DARK_OAK_BIG && shape != TS_GIANT_SPRUCE) break;
        if (state_base(world_get(w, ax, y, az)) == kind) set_block(w, s, ax, y, az, B_AIR);
        if (state_base(world_get(w, ax, y - 1, az)) == B_GRASS) set_block(w, s, ax, y - 1, az, B_DIRT);
    }
    tree_shape(shape, r, ox, y - 1, oz, grow15_put, &g);
    return 1;
}

/* the tree a sapling becomes: the same shapes the world makes, if there is room */
static int grow_tree(World *w, Sim *s, int32_t x, int32_t y, int32_t z, int kind, uint32_t r)
{
    int trunk = 4 + (int)(r % 3), dy, a, b;
    int32_t h = y - 1, top;
    bid_t log = kind == B_BIRCH_SAPLING ? B_BIRCH_LOG : kind == B_SPRUCE_SAPLING ? B_SPRUCE_LOG : B_LOG;
    bid_t leaves = kind == B_BIRCH_SAPLING ? B_BIRCH_LEAVES : kind == B_SPRUCE_SAPLING ? B_SPRUCE_LEAVES : B_LEAVES;
    if (kind == B_SPRUCE_SAPLING) trunk += 2;
    if (kind == B_BIRCH_SAPLING) trunk += 1;
    if (WOOD_OF(kind) >= WOOD_JUNGLE) return grow_tree15(w, s, x, y, z, kind, r);   /* 1.5 */
    if (kind == B_SPRUCE_SAPLING && grow_tree15(w, s, x, y, z, kind, r)) return 1;   /* 1.7.5: four in a square grow a giant */
    /* 0.9.3: a tree only grows where all of it lands in the 3 x 3 columns (a big oak reaches 5 out, others 2), or what it
     * could place would depend on the view distance; the sapling waits for the player to come nearer */
    if (kind == B_OAK_SAPLING && (r >> 8) % 10 == 0) return in_area(s, x, z, 5) && grow_big_oak(w, s, x, y, z, r * 0x9E3779B1u);   /* 0.9: as in Beta */
    if (!in_area(s, x, z, 2)) return 0;
    top = h + trunk;
    if (top + 2 >= W_Y1(w)) return 0;
    for (dy = 2; dy < trunk + 2; dy++) {                /* room for the trunk and the top */
        bid_t at = world_get(w, x, h + dy, z);
        if (at != B_AIR && !(BLOCKS[at].flags & BF_REPLACE) && !IS_LEAVES(state_base(at))) return 0;
    }
    if (state_base(world_get(w, x, h, z)) == B_GRASS) set_block(w, s, x, h, z, B_DIRT);
    for (dy = 1; dy < trunk; dy++) set_block(w, s, x, h + dy, z, log);
    if (kind == B_SPRUCE_SAPLING) {
        for (dy = 1; dy >= 3 - trunk; dy--) {
            int k = 1 - dy, rr = k == 0 ? 0 : k <= 2 ? 1 : 2;
            for (b = -rr; b <= rr; b++) for (a = -rr; a <= rr; a++) {
                bid_t at;
                if (rr == 2 && (a == rr || a == -rr) && (b == rr || b == -rr)) continue;
                at = world_get(w, x + a, top + dy, z + b);
                if (at == B_AIR || (BLOCKS[at].flags & BF_REPLACE)) set_block(w, s, x + a, top + dy, z + b, leaves);
            }
        }
    } else {
        for (dy = -2; dy <= 1; dy++) {
            int rr = dy < 0 ? 2 : 1;
            for (b = -rr; b <= rr; b++) for (a = -rr; a <= rr; a++) {
                bid_t at;
                if ((a == rr || a == -rr) && (b == rr || b == -rr) && dy >= 0) continue;
                at = world_get(w, x + a, top + dy, z + b);
                if (at == B_AIR || (BLOCKS[at].flags & BF_REPLACE)) set_block(w, s, x + a, top + dy, z + b, leaves);
            }
        }
    }
    return 1;
}

/* one random tick of a sapling: with light it grows half way, then into a tree. r is the turn's own randomness */
int sim_grow(World *w, Sim *s, int32_t x, int32_t y, int32_t z, uint32_t r)
{
    bid_t id = world_get(w, x, y, z);
    int base = state_base(id);
    uint8_t l = world_light(w, x, y, z);
    int sky = (l >> 4) - sim_sky_dark(s), lit = (l & 15) > sky ? (l & 15) : sky;
    if (base == B_WHEAT) return wheat_tick(w, s, x, y, z, id, r);          /* 0.8 */
    if (base == B_FARMLAND) return farmland_tick(w, s, x, y, z, id);
    if (base == B_GRASS || id == B_SNOW_LAYER || id == B_ICE) return ground_tick(w, s, x, y, z, id, r);   /* 0.8.3 */
    if (id == B_BROWN_MUSHROOM || id == B_RED_MUSHROOM) return rules_mushroom_tick(w, s, x, y, z, id, r);   /* 0.9.7 */
    if (!IS_SAPLING(base) || lit < 9 || (r & 1)) return 0;
    if (!(BLOCKS[id].props && strstr(BLOCKS[id].props, "stage=1")))
        return set_block(w, s, x, y, z, (bid_t)state_with(base, "stage=1"));
    return grow_tree(w, s, x, y, z, base, r >> 1);
}

/* 0.9.3: off a boat, cart or pig under a low roof the player was left inside a block. Beta puts the rider on top of the
 * vehicle and then pushes them out of any block; here, when the spot they are left in is not clear, they go to the first
 * clear one of: the vehicle's own place, then the 8 cells round it, at its height, then one up. bx, by, bz: where the
 * vehicle was when the tick began. Not after a death or a portal (the player is far from it then) */
static void ride_unstick(const World *w, Sim *s, Person *me, fx32 bx, fx32 by, fx32 bz)
{
    static const int8_t D[9][2] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
    int up, i;
    if (me->pl.x - bx > FXI(3) || bx - me->pl.x > FXI(3) || me->pl.z - bz > FXI(3) || bz - me->pl.z > FXI(3)
        || player_box_free(w, me->pl.x, me->pl.y, me->pl.z)) return;
    for (up = 0; up < 2; up++) for (i = 0; i < 9; i++) {
        fx32 x = i ? FXI(fx_floor(bx) + D[i][0]) + 2048 : bx, y = by + FXI(up), z = i ? FXI(fx_floor(bz) + D[i][1]) + 2048 : bz;
        if (!player_box_free(w, x, y, z)) continue;
        me->pl.x = x; me->pl.y = y; me->pl.z = z;
        me->pl.vx = me->pl.vy = me->pl.vz = 0;
        me->fall_top = y;
        s->hash = mix32(s->hash, 0x0FF00000u | (uint32_t)(up * 9 + i));
        return;
    }
}

/* 0.9.4: auto-jump. On the ground, walking (not sneaking, flying, swimming or on a ladder) into a rise of one block jumps
 * by itself: the body a quarter block ahead along the way it is walking meets a block, half a block up it still does
 * (so not a slab or stair, which walking steps onto), one block up it fits, and there is room overhead to jump. So it
 * never jumps off an edge, into a wall two blocks high or at a fence */
static int auto_jump(const World *w, const Person *me, const TickInput *t)
{
    const Player *p = &me->pl;
    fx32 sn = fx_sin(p->yaw), cs = fx_cos(p->yaw), dx, dz, ax, az;
    if (!p->on_ground || p->flying || p->in_water || t->down || (!t->fwd && !t->strafe) || player_on_ladder(w, p)) return 0;
    dx = sn * t->fwd - cs * t->strafe;
    dz = cs * t->fwd + sn * t->strafe;
    if (t->fwd && t->strafe) { dx = fx_mul(dx, 2896); dz = fx_mul(dz, 2896); }
    ax = p->x + fx_mul(dx, 1024);
    az = p->z + fx_mul(dz, 1024);
    return !player_box_free(w, ax, p->y, az) && !player_box_free(w, ax, p->y + 2048, az)
        && player_box_free(w, ax, p->y + FX_ONE, az) && player_box_free(w, p->x, p->y + FX_ONE, p->z);
}

/* 1.2.3: the world's edge (see EDGE_*) */
int32_t sim_edge(const Sim *s, int ashlands)
{
    int32_t e = s->limited == EDGE_KIND_ISLAND ? ISLAND_EDGE : s->limited ? EDGE_LIMITED : EDGE_UNLIMITED;
    return ashlands ? e / (s->port_ratio == PORT_RATIO_NEW ? PORT_RATIO_NEW : PORT_RATIO_OLD) : e;
}

/* holds the player (and what they ride) inside it: a step past is taken back, and the speed that way stopped */
static fx32 edge_axis(fx32 v, int32_t mid, int32_t e, fx32 *speed, int *held)
{
    fx32 lo = FXI(mid - e) + 1024, hi = FXI(mid + e) - 1024;   /* a quarter block inside the last block */
    if (v < lo) { *held = 1; if (*speed < 0) *speed = 0; return lo; }
    if (v > hi) { *held = 1; if (*speed > 0) *speed = 0; return hi; }
    return v;
}

static uint32_t edge_hold(Sim *s, Person *me)
{
    int ash = IN_NETHER(fx_floor(me->pl.x)), held = 0;
    int32_t e = sim_edge(s, ash), mid = !ash && s->limited == EDGE_KIND_ISLAND ? ISLAND_MID : 0, mx = ash ? NETHER_MID : mid;
    fx32 nx = edge_axis(me->pl.x, mx, e, &me->pl.vx, &held), nz = edge_axis(me->pl.z, mid, e, &me->pl.vz, &held);
    if (!held) return 0;
    if (me->riding) { Mob *m = &s->mob[me->riding - 1]; m->b.x += nx - me->pl.x; m->b.z += nz - me->pl.z; m->b.vx = m->b.vz = 0; }
    me->pl.x = nx; me->pl.z = nz;
    return SIM_EV_EDGE;
}


/* ---- 1.8.2: time that catches up. A column with growing things that leaves the 3 x 3 the game runs keeps the world
 * time it left (World.park.away); when it comes back, or when the player wakes, its plants get the turns they would
 * have had, each turn played as it would have been, stopping once a plant is done: at most 64 a plant ---- */
#define CATCH_MAX (100u * DAY_TICKS)   /* time caught up at most: 100 days */
#define CATCH_TURNS 64
static int growable(bid_t id, int base)
{
    return IS_SAPLING(base) || id == B_CACTUS || id == B_SUGAR_CANE || base == B_WHEAT || base == B_VINE
        || (base == B_SWEET_BERRY_BUSH && BLOCKS[id].level < 3) || id == B_BAMBOO || (base == B_COCOA && BLOCKS[id].level < 2)
        || id == B_BUDDING_AMETHYST;
}

/* one random turn of a growing cell, as grow_tick gives it (wheat's turn as the crop pick gives it) */
static void grow_cell(World *w, Sim *s, int32_t x, int32_t y, int32_t z, bid_t id, int base, uint32_t h)
{
    if (base == B_WHEAT) sim_grow(w, s, x, y, z, h);
    else if (IS_SAPLING(base)) sim_grow(w, s, x, y, z, h);
    else if ((id == B_CACTUS || id == B_SUGAR_CANE) && !(h & 3)) grow_stack(w, s, x, y, z, id);
    else if (base == B_VINE && !(h & 3)) vine_grow(w, s, x, y, z, id);
    else if (base == B_SWEET_BERRY_BUSH && BLOCKS[id].level < 3 && h % 5 == 0 && lit_now(w, s, x, y + 1, z) >= 9)
        set_block(w, s, x, y, z, berry_state(BLOCKS[id].level + 1));
    else if (id == B_BAMBOO && !(h & 1)) bamboo_grow(w, s, x, y, z, 1);
    else if (base == B_COCOA && BLOCKS[id].level < 2 && h % 5 == 0) set_block(w, s, x, y, z, cocoa_up(id));
    else if (id == B_BUDDING_AMETHYST && y + 1 < W_Y1(w) && h % AMETHYST_GROW == 0) {
        bid_t up = world_get(w, x, y + 1, z);
        bid_t next = up == B_AIR ? B_SMALL_AMETHYST_BUD : up == B_SMALL_AMETHYST_BUD ? B_MEDIUM_AMETHYST_BUD
                   : up == B_MEDIUM_AMETHYST_BUD ? B_LARGE_AMETHYST_BUD : up == B_LARGE_AMETHYST_BUD ? B_AMETHYST_CLUSTER : B_AIR;
        if (next != B_AIR) set_block(w, s, x, y + 1, z, next);
    }
}

/* the kinds a section lists include something that grows (1.6.1's palettes say it without a look at its cells) */
static int section_grows(const Section *sec)
{
    int i;
    switch (sec->bpb) {
    case 0:  return growable(sec->one, state_base(sec->one));
    case 4:  for (i = 0; i < sec->pal_n; i++) if (growable(sec->pal16[i], state_base(sec->pal16[i]))) return 1; return 0;   /* 1.9.8: only the kinds in use: what lies past them is left over from another section */
    case 8:  for (i = 0; i < sec->pal_n; i++) if (growable(sec->pal[i], state_base(sec->pal[i]))) return 1; return 0;
    default: return 1;
    }
}

static int column_grows(const World *w, const Column *c)
{
    int sy;
    for (sy = W_SY0(w); sy < W_SY1(w); sy++) if (c->sec[sy] && section_grows(&c->sec[sy]->s)) return 1;
    return 0;
}

/* t ticks of growth for the column's plants: the turns that fall while the sky gives light 9 or more, at noon */
static void catch_up_column(World *w, Sim *s, int32_t cx, int32_t cz, uint32_t t)
{
    const Column *c = world_column(w, cx, cz);
    uint32_t time0 = s->time, h0;
    uint8_t rain0 = s->raining, thunder0 = s->thundering;
    int sy, i;
    if (!c || !c->loaded || !t) return;
    if (t > CATCH_MAX) t = CATCH_MAX;
    s->time = time0 / DAY_TICKS * DAY_TICKS + 6000;     /* a sunny noon for every turn: */
    s->raining = s->thundering = 0;                     /* the nights and rain are left out of the turns instead */
    h0 = mix32(0xCA7C0000u ^ time0, (uint32_t)cx * 0x9E3779B1u ^ (uint32_t)cz);
    for (sy = W_SY0(w); sy < W_SY1(w); sy++) {
        if (!c->sec[sy] || !section_grows(&c->sec[sy]->s)) continue;
        for (i = 0; i < SEC_CELLS; i++) {
            bid_t id = sec_get(&c->sec[sy]->s, i);
            int base = state_base(id), rate, k, n;
            int32_t x = cx * 16 + (i & 15), z = cz * 16 + ((i >> 4) & 15), y = sy * 16 + (i >> 8);
            uint32_t h, turns;
            if (!growable(id, base)) continue;
            rate = base == B_WHEAT ? 1 : 3;              /* turns a cell gets in 4,096 ticks */
            h = mix32(h0, (uint32_t)i * 0x85EBCA77u ^ (uint32_t)sy);
            /* the turns that come while the sky lights plants enough (23 parts in 40 of a day), less the fifth of them
             * grow_tick's pick gives a cell it has just had (measured in test_catchup182): 46 in 100 */
            turns = (uint32_t)(((uint64_t)t * (uint32_t)rate * 46u) / 409600u);
            if ((h % 409600u) < (uint32_t)(((uint64_t)t * (uint32_t)rate * 46u) % 409600u)) turns++;
            n = turns > CATCH_TURNS ? CATCH_TURNS : (int)turns;
            for (k = 0; k < n; k++) {
                bid_t now = world_get(w, x, y, z);
                if (now != id && !growable(now, state_base(now))) break;   /* a tree now, or gone */
                id = now; base = state_base(id);
                grow_cell(w, s, x, y, z, id, base, mix32(h, (uint32_t)k + 1));
            }
        }
    }
    s->time = time0; s->raining = rain0; s->thundering = thunder0;
    s->hash = sim_mix(s->hash, 0xCA7C0000u ^ t);
}

/* each tick: columns leaving the 3 x 3 note the time; columns coming into it catch up */
static void catch_up_area(World *w, Sim *s)
{
    Park *p = &w->park;
    int i, j, land = LIM(s, land);
    if (IN_NETHER(fx_floor(HOST(s)->pl.x))) { p->last_on = 0; return; }
    if (p->last_on && p->last_cx == s->area_cx && p->last_cz == s->area_cz) return;
    if (p->last_on)
        for (j = -land; j <= land; j++) for (i = -land; i <= land; i++) {
            int32_t cx = p->last_cx + i, cz = p->last_cz + j;
            const Column *c;
            if (cx >= s->area_cx - land && cx <= s->area_cx + land && cz >= s->area_cz - land && cz <= s->area_cz + land) continue;
            if ((c = world_column(w, cx, cz)) && c->loaded && column_grows(w, c))
                park_set_away(p, (uint64_t)(uint32_t)cx << 32 | (uint32_t)cz, s->time);
        }
    for (j = -land; j <= land; j++) for (i = -land; i <= land; i++) {
        int32_t cx = s->area_cx + i, cz = s->area_cz + j;
        uint32_t t0;
        if (p->last_on && cx >= p->last_cx - land && cx <= p->last_cx + land && cz >= p->last_cz - land && cz <= p->last_cz + land) continue;
        if (park_take_away(p, (uint64_t)(uint32_t)cx << 32 | (uint32_t)cz, &t0)) catch_up_column(w, s, cx, cz, s->time - t0);
    }
    p->last_cx = s->area_cx; p->last_cz = s->area_cz; p->last_on = 1;
}

/* 1.8.2: after a sleep: the 3 x 3's plants and every furnace get the time that passed */
static void furnace_tick(BlockEnt *e);
static void ents_tick(World *w, Sim *s, int now);
static void over_tick(World *w, Sim *s);
void sim_catch_up_sleep(World *w, Sim *s, uint32_t t)
{
    int i, j, land = LIM(s, land);
    uint32_t k;
    for (j = -land; j <= land; j++) for (i = -land; i <= land; i++) catch_up_column(w, s, s->area_cx + i, s->area_cz + j, t);
    for (i = 0; i < ENT_MAX; i++)
        if (s->ent[i].kind == ENT_FURNACE) for (k = 0; k < t && k < 64u * 200u; k++) furnace_tick(&s->ent[i]);
}

/* 1.8.2: asleep, then morning: the rain stops, the land near and the furnaces catch up; a hurt wakes the player at once,
 * and so does what waits outside, if anything does. 1.9.8: the night races past in those 5 seconds instead of the time
 * jumping to sunrise at the end, so you see it go; woken early, you keep the time that passed. SLEEP_END: when it ends */
#define AMBUSH_EARLY 600                                /* what waits outside wakes you in the last of the night */
uint32_t sim_sleep_end(const Person *me)
{
    uint32_t end = (me->sleep_from / DAY_TICKS + 1) * DAY_TICKS;
    if (me->ambush) end = end - AMBUSH_EARLY > me->sleep_from ? end - AMBUSH_EARLY : me->sleep_from;
    return end;
}
/* all: everyone here is asleep. 2.0.1: until they are, a sleeper lies and waits, and the night goes at its own pace */
static uint32_t sleep_tick(World *w, Sim *s, Person *me, int health0, int all)
{
    uint32_t end, jump;
    if (!me->sleeping) return 0;
    if (me->health < health0 || !me->health || me->riding) {
        me->sleeping = 0; me->ambush = 0;
        if (s->time > me->sleep_from) sim_catch_up_sleep(w, s, s->time - me->sleep_from);
        return 0;
    }
    if (!all) { me->sleeping = 1; me->sleep_from = s->time; return 0; }
    me->sleeping++;
    end = sim_sleep_end(me);
    if (me == HOST(s) && end > s->time) s->time += (end - s->time) / (uint32_t)(SLEEP_TICKS + 1 - me->sleeping);   /* the last tick lands on it */
    if (me->sleeping < SLEEP_TICKS) return 0;
    me->sleeping = 0;
    jump = s->time - me->sleep_from;
    if (me == HOST(s)) {                                 /* the world's part, once */
        weather_clear(w, s);
        sim_catch_up_sleep(w, s, jump);
    }
    me->pl.y = FXI(me->bed_y) + 2048 + 1024;
    if (me->ambush) {                                    /* outside: something is there when you wake */
        int32_t bx = fx_floor(me->pl.x), by = fx_floor(me->pl.y), bz = fx_floor(me->pl.z), i;
        static const int8_t D[4][2] = { { 2, 0 }, { -2, 0 }, { 0, 2 }, { 0, -2 } };
        me->ambush = 0;
        for (i = 0; i < 4; i++) {
            Mob *m;
            if (BLOCKS[world_get(w, bx + D[i][0], by, bz + D[i][1])].solid || BLOCKS[world_get(w, bx + D[i][0], by + 1, bz + D[i][1])].solid) continue;
            if ((m = mob_add(s, MOB_VAMPIRE, bx + D[i][0], by, bz + D[i][1])) != NULL) { me->soft_hit = 200;   /* 1.8.3: the Vampire */ me->say = SAY_AMBUSH; break; }
        }
        return 0;
    }
    s->hash = mix32(s->hash, 0xBED00001u ^ jump);
    return SIM_EV_SLEPT;
}

/* ---- a tick ----
 * 2.0.1: each player here has a turn: first their hands on the screens, then their moves, then, once the creatures have
 * moved, what that did to them. Everyone finishes a part before the next begins, and what lives in between (creatures,
 * items, blocks, weather) is the world's, done once. in: one for each player, in the order of Sim.who */
typedef struct {
    const SimIn *in;
    SimIn rest;                                         /* what in points to while asleep */
    int here;                                           /* their land is loaded: with it missing they wait */
    int open0, rode, health0, came;                     /* as the tick began: the screen open, what they sat on, their health; taken far off this tick */
    fx32 fromx, fromz, rbx, rby, rbz;                   /* where they were, and what they sat on */
} Turn;

static void turn_begin(Sim *s, Person *me, Turn *t, const SimIn *in)
{
    t->in = in;
    t->rode = me->riding; t->health0 = me->health; t->came = me->port_build != 0;
    t->fromx = me->pl.x; t->fromz = me->pl.z;
    if (me->sleeping) {                                  /* 1.8.2: asleep, the player only looks about */
        memset(&t->rest, 0, sizeof(t->rest));
        t->rest.yaw = in->yaw; t->rest.pitch = in->pitch; t->rest.sel = in->sel; t->rest.held = (uint8_t)(in->held & SIM_PAUSED);
        t->in = &t->rest;
    }
    me->say = SAY_NONE;
    me->ev = 0;
    if (t->rode) { const Mob *m = &s->mob[t->rode - 1]; t->rbx = m->b.x; t->rby = m->b.y; t->rbz = m->b.z; }   /* 0.9.3 */
}

/* come through a portal, or back to life, now that the land there is loaded */
static void turn_arrive(World *w, Sim *s, Person *me, int land)
{
    if (me->port_build && land_ready(w, me, land)) portal_arrive(w, s, me);   /* 0.7: just came through a portal */
    if (me->has_bed && land_ready(w, me, land) && me->pl.x == FXI(me->bed_x) + 2048 && me->pl.y == FXI(me->bed_y) + 2048
        && me->pl.z == FXI(me->bed_z) + 2048) home_wake(w, s, me);   /* 0.8.3: came back to life on the bed (only respawn puts a player there) */
    else if (!me->has_bed && !me->pl.flying && me->pl.x == FXI(s->spawn_x) + 2048 && me->pl.z == FXI(s->spawn_z) + 2048 && s->spawn_y
             && me->pl.y == FXI(s->spawn_y) && land_ready(w, me, land)) {   /* 1.9.8: at the world's spawn, and something was built there: up to the first room */
        int32_t y = s->spawn_y;
        while (y + 2 < W_Y1(w) && !player_box_free(w, me->pl.x, FXI(y), me->pl.z)) y++;
        if (y != s->spawn_y && y + 2 < W_Y1(w)) { me->pl.y = FXI(y); me->fall_top = me->pl.y; }
    }
}

/* looking about, the slot in hand, screens, and what is done on them: also while the game is paused */
static uint32_t turn_hands(World *w, Sim *s, Person *me, Turn *t)
{
    const SimIn *in = t->in;
    uint32_t ev = 0;
    int pitch;
    me->ach_n = 0;                                       /* 0.9.3: and only this tick's achievements */
    t->open0 = me->open;

    me->pl.yaw = in->yaw;
    pitch = in->pitch;
    if (pitch > PITCH_MAX) pitch = PITCH_MAX;
    if (pitch < -PITCH_MAX) pitch = -PITCH_MAX;
    me->pl.pitch = (int16_t)pitch;
    if (me->digging && me->inv.sel != in->sel % HOTBAR_N) { me->digging = 0; me->dig = 0; }   /* 1.9.8: another tool starts the block over:
                                                         * it kept the first one's speed, so a pickaxe's dig wore nothing */
    me->inv.sel = (uint8_t)(in->sel % HOTBAR_N);
    {                                                   /* 0.8.3: a blank map held in the overworld gets the next number */
        Slot *k = &me->inv.s[me->inv.sel];
        if (k->count && k->item == I_MAP && !k->used && !IN_NETHER(fx_floor(me->pl.x)) && s->map_next < 65534)
            k->used = (uint16_t)++s->map_next;
    }

    if ((in->press & SIM_FLY) && s->creative) {
        me->pl.flying = !me->pl.flying;
        me->pl.vy = 0;
        ev |= me->pl.flying ? SIM_EV_FLY_ON : SIM_EV_FLY_OFF;
    }
    /* a table, chest or furnace that is gone or out of reach closes its screen */
    if (me->open == OPEN_CHEST && me->open_y == CART_ENT_Y && me->open_z == CART_ENT_Z) {   /* 0.9: a storage cart's slots */
        if (!ride_cart_near(s, me, me->open_x)) me->open = OPEN_NONE;
    } else if (me->open) {
        int base = state_base(world_get(w, me->open_x, me->open_y, me->open_z));
        int64_t dx = me->open_x - fx_floor(me->pl.x), dy = me->open_y - fx_floor(me->pl.y), dz = me->open_z - fx_floor(me->pl.z);   /* 0.8.1: no overflow after a portal */
        int want_b = me->open == OPEN_TABLE ? B_TABLE : me->open == OPEN_CHEST ? B_CHEST : B_FURNACE;
        if (me->open == OPEN_SIGN) want_b = IS_SIGN(base) ? base : B_SIGN;   /* 0.8 */
        if (me->open == OPEN_DISPENSER) want_b = B_DISPENSER;   /* 0.9 */
        if (me->open == OPEN_STONECUTTER) want_b = B_STONECUTTER;   /* 1.4.1 */
        if (base != want_b || dx * dx + dy * dy + dz * dz > 64) me->open = OPEN_NONE;
    }
    chest_pair_open(w, s, me);                              /* 0.9.7: a large chest's other half, as the world has it now */
    if (in->op) do_op(w, s, me, in);
    if (in->craft) ev |= do_craft(s, me, in->craft - 1);

    me->sprinting = 0;
    return ev;
}

/* walking, hitting, digging, placing */
static uint32_t turn_moves(World *w, Sim *s, Person *me, const SimIn *in)
{
    uint32_t ev = 0;
    TickInput t;
    int was_water;
    fx32 x0, z0;
    t.fwd = in->fwd; t.strafe = in->strafe; t.jump = in->jump; t.down = in->down;
    /* 0.9.4: sprinting (later Minecraft's): asked for, going forward, not sneaking, flying, riding or swimming, and with
     * more than SPRINT_FOOD of food (any in creative). A wall it runs into stops it (below) */
    me->sprinting = (uint8_t)((in->held & SIM_SPRINT) && in->fwd > 0 && !in->down && !me->pl.flying && !me->riding
                             && !me->pl.in_water && (s->creative || me->food > SPRINT_FOOD));
    t.sprint = me->sprinting;
    if ((in->held & SIM_AUTOJUMP) && !t.jump && !me->riding && auto_jump(w, me, &t)) t.jump = 1;   /* 0.9.4 */
    if (!s->creative && !me->pl.flying) {                 /* moving and jumping make the player hungry */
        if (in->fwd || in->strafe) me->tired = (uint16_t)(me->tired + (me->sprinting ? SPRINT_TIRED : WALK_TIRED));
        if (t.jump && me->pl.on_ground && !me->pl.in_water) me->tired = (uint16_t)(me->tired + (me->sprinting ? SPRINT_JUMP_TIRED : JUMP_TIRED));
    }
    if (me->riding && (in->down || !s->mob[me->riding - 1].health)) {   /* 0.6.1: sneak to get off the pig */
        const Mob *mt = &s->mob[me->riding - 1];
        if (!mt->health) { me->riding = 0; me->fall_top = me->pl.y; }
        else ride_get_off(w, me, mt, 0);                 /* 1.1: into open space, not the ceiling; with no room, stays on */
    }
    x0 = me->pl.x; z0 = me->pl.z; was_water = me->pl.in_water;
    if (!me->riding) {
        powder_floor = me->armor[3].count && me->armor[3].item == I_LEATHER_BOOTS && !t.down ? fx_floor(me->pl.y + 64) : -1000000;   /* 1.7.6 */
        player_slowed = me->fx_slow != 0;               /* 1.8.3 */
        if (player_tick(w, &me->pl, &t)) me->sprinting = 0;   /* 0.9.4: ran into a wall */
        powder_floor = -1000000;
        player_slowed = 0;
        sim_sound_feet(w, s, me, x0, z0, was_water);        /* 0.9.1 */
        grave_stood(w, me);                              /* 1.8.4 */
    }
    if ((in->press & SIM_BREAK) && mob_attack(w, s, me, &ev)) {   /* 0.6: a click on a creature hits it, not the block behind */
        me->digging = 0; me->dig = 0;
        me->break_wait = 6;
    } else if (s->creative) {
        if (want(SIM_BREAK, in, &me->break_wait)) {
            RayHit r = player_raycast(w, &me->pl);
            if (r.hit) ev |= break_block(w, s, me, r.x, r.y, r.z);
        }
    } else {
        ev |= dig_tick(w, s, me, in);
    }
    if (want(SIM_PLACE, in, &me->place_wait)) {
        RayHit r = player_raycast(w, &me->pl);           /* 0.9.1: where the sound of placing or a door comes from */
        uint32_t pev = do_place(w, s, me, in);
        if (r.hit && (pev & SIM_EV_PLACED)) {
            bid_t b = world_get(w, r.px, r.py, r.pz);
            if (state_base(b) == B_FIRE) { }               /* flint and steel has its own sound */
            else if (b == B_AIR || BLOCKS[b].liquid) sim_sound_block(s, SND_PLACE, world_get(w, r.x, r.y, r.z), r.x, r.y, r.z);
            else sim_sound_block(s, SND_PLACE, b, r.px, r.py, r.pz);
        }
        if (r.hit && (pev & SIM_EV_DOOR)) {
            const char *pr = BLOCKS[world_get(w, r.x, r.y, r.z)].props;
            sim_sound(s, SND_DOOR, r.x, r.y, r.z, pr && strstr(pr, "open=true") ? 0 : 1);   /* 0 opened, 1 shut */
        }
        ev |= pev;
    }
    if (me->bow_wait) me->bow_wait--;
    if (me->riding) ride_steer(s, me, in);                   /* 0.9: paddling a boat */
    return ev;
}

/* after the creatures moved: carried along by what they sit on, held in by the world's edge, and how the body does */
static uint32_t turn_body(World *w, Sim *s, Person *me, Turn *t)
{
    uint32_t ev = 0;
    if (me->riding) {                                    /* on a pig: the player goes where it goes */
        const Mob *m = &s->mob[me->riding - 1];
        me->pl.x = m->b.x; me->pl.y = m->b.y + ride_seat(m); me->pl.z = m->b.z;   /* 0.9: or sits in a boat or minecart */
        me->pl.vx = me->pl.vy = me->pl.vz = 0;
        me->pl.on_ground = 1; me->pl.in_water = 0;
        me->fall_top = me->pl.y;
    }
    ev |= edge_hold(s, me);                                 /* 1.2.3 */
    if (t->rode && !me->riding) ride_unstick(w, s, me, t->rbx, t->rby, t->rbz);   /* 0.9.3: got off (or the vehicle went) under a low roof */
    ach_ride_tick(s, me);                                   /* 0.9.3 */
    body_tick(w, s, me, &ev);
    t->came |= me->pl.x - t->fromx > FXI(16) || t->fromx - me->pl.x > FXI(16) || me->pl.z - t->fromz > FXI(16) || t->fromz - me->pl.z > FXI(16);
    return ev;
}

static void turn_sounds(Sim *s, const Person *me, const Turn *t, uint32_t ev)   /* 0.9.1: the player's own sounds */
{
    fx32 px = me->pl.x, py = me->pl.y, pz = me->pl.z;
    if (ev & SIM_EV_ATE) sim_sound_at(s, SND_EAT, px, py, pz, 0);
    if (ev & SIM_EV_TOOL_BROKE) sim_sound_at(s, SND_TOOL_BREAK, px, py, pz, 0);
    if (ev & SIM_EV_PICKED) sim_sound_at(s, SND_POP, px, py, pz, 0);
    if (ev & SIM_EV_BUCKET) sim_sound_at(s, SND_WATER, px, py, pz, 0);
    if (ev & SIM_EV_PORTAL) sim_sound_at(s, SND_PORTAL_GO, px, py, pz, 0);
    if ((me->open == OPEN_CHEST) != (t->open0 == OPEN_CHEST)) {   /* a chest opened or shut (a storage cart's: at the player) */
        int cart = me->open_y == CART_ENT_Y && me->open_z == CART_ENT_Z;
        if (cart) sim_sound_at(s, SND_CHEST, px, py, pz, me->open != OPEN_CHEST);
        else sim_sound(s, SND_CHEST, me->open_x, me->open_y, me->open_z, me->open != OPEN_CHEST);
    }
}

#define EACH(i) for (i = 0; i < people; i++) if (turn[i].here)
uint32_t sim_step(World *w, Sim *s, const SimIn *in)
{
    Turn turn[PEOPLE_MAX];
    Person *me = s->who;
    uint32_t ev = 0;
    int i, came = 0;
    const int people = s->people, land = LIM(s, land);
    for (i = 0; i < people; i++) turn_begin(s, &me[i], &turn[i], &in[i]);
    if (!(in->held & SIM_PAUSED) && !sim_ready(w, s)) return SIM_EV_STALL;
    if (sim_ready(w, s)) { s->area_cx = floor_shift(fx_floor(me->pl.x), 4); s->area_cz = floor_shift(fx_floor(me->pl.z), 4); s->area_y0 = area_floor(w, me); catch_up_area(w, s); }
    for (i = 0; i < people; i++) {
        turn_arrive(w, s, &me[i], land);
        turn[i].here = !i || land_ready(w, &me[i], land);
    }
    s->note_n = 0;                                      /* 0.9: only this tick's notes show */
    s->snd_n = 0;                                       /* 0.9.1: and only this tick's sounds play */
    EACH(i) ev |= sim_told(s, &me[i], turn_hands(w, s, &me[i], &turn[i]));
    if (in->held & SIM_PAUSED) { s->ticks++; return ev; }

    EACH(i) ev |= sim_told(s, &me[i], turn_moves(w, s, &me[i], turn[i].in));
    ev |= mobs_tick(w, s);
    EACH(i) { ev |= sim_told(s, &me[i], turn_body(w, s, &me[i], &turn[i])); came |= turn[i].came; }
    ev |= drops_tick(w, s);
    for (i = 0; i < ENT_MAX; i++) if (s->ent[i].kind == ENT_FURNACE) { furnace_tick(&s->ent[i]); furnace_look(w, &s->ent[i]); }
    ents_tick(w, s, came);                              /* 1.9: far ones wait, near ones come back; 1.9.8: at once after a portal or
                                                         * waking at a bed, or a chest there looked empty for half a second */
    over_tick(w, s);                                    /* 2.1 */
    ev |= falls_tick(w, s);
    rs_plates_tick(w, s);                               /* 0.7 */
    EACH(i) ev |= sim_told(s, &me[i], portal_tick(w, s, &me[i]));
    grow_tick(w, s);                                    /* 0.7.1 */
    ev |= weather_tick(w, s);                           /* 0.9 */
    updates_tick(w, s);
    EACH(i) turn_sounds(s, &me[i], &turn[i], i ? me[i].ev : ev);

    {                                                   /* 1.8.2: the night passes once everyone here is asleep */
        int all = 1;
        for (i = 0; i < people; i++) all &= me[i].sleeping != 0;
        EACH(i) ev |= sim_told(s, &me[i], sleep_tick(w, s, &me[i], turn[i].health0, all));
    }
    if (s->limited == EDGE_KIND_ISLAND) EACH(i) sim_island_tick(w, s, &me[i], i ? me[i].ev : ev);   /* 1.9.9 */
    for (i = 0; i < people; i++) if (me[i].soft_hit) me[i].soft_hit--;
    s->ticks++;
    s->time++;
    for (i = 0; i < people; i++) s->hash = mix32(mix32(mix32(s->hash, (uint32_t)me[i].pl.x), (uint32_t)me[i].pl.y), (uint32_t)me[i].pl.z);
    return ev;
}
#undef EACH

static uint32_t mix_slots(uint32_t h, const Slot *k, int n)
{
    int i;
    for (i = 0; i < n; i++) h = mix32(h, k[i].count ? (uint32_t)k[i].item | ((uint32_t)k[i].count << 16) | ((uint32_t)k[i].used << 24) : 0);
    return h;
}

/* 2.0.1: anyone past the first: who[0] is mixed in piece by piece below, in the order it always was */
static uint32_t person_digest(uint32_t h, const Person *me)
{
    const Player *p = &me->pl;
    h = mix32(mix32(mix32(h, (uint32_t)p->x), (uint32_t)p->y), (uint32_t)p->z);
    h = mix32(mix32(mix32(h, (uint32_t)p->vx), (uint32_t)p->vy), (uint32_t)p->vz);
    h = mix32(h, (uint32_t)p->yaw | ((uint32_t)(uint16_t)p->pitch << 16));
    h = mix32(h, (uint32_t)p->on_ground | ((uint32_t)p->in_water << 8) | ((uint32_t)p->flying << 16) | ((uint32_t)me->inv.sel << 24));
    h = mix_slots(mix_slots(h, me->inv.s, INV_N), me->armor, ARMOR_N);
    h = mix32(h, me->health | ((uint32_t)me->air << 8) | ((uint32_t)me->armor_carry << 24));
    h = mix32(h, me->food | ((uint32_t)me->tired << 8) | ((uint32_t)me->last_hurt << 24));
    h = mix32(mix32(h, (uint32_t)me->fall_top), me->burn | ((uint32_t)me->soft_hit << 16));
    h = mix32(mix32(h, me->fx_hunger | (uint32_t)me->fx_slow << 16), me->fx_noheal | ((uint32_t)me->riding << 16) | ((uint32_t)me->bow_wait << 24));
    h = mix32(h, me->dig | ((uint32_t)me->digging << 16) | ((uint32_t)me->open << 24));
    h = mix32(h, me->has_bed | ((uint32_t)me->spawn_fire << 1) | ((uint32_t)me->has_grave << 2) | ((uint32_t)me->ambush << 3) | ((uint32_t)me->sleeping << 8)
                 | ((uint32_t)me->portal << 16) | ((uint32_t)me->port_cool << 24) | ((uint32_t)me->port_build << 25));
    if (me->has_bed) h = mix32(mix32(mix32(h, (uint32_t)me->bed_x), (uint32_t)me->bed_y), (uint32_t)me->bed_z);
    if (me->has_grave) h = mix32(mix32(mix32(h, (uint32_t)me->grave_x), (uint32_t)me->grave_y), (uint32_t)me->grave_z);
    return h;
}

uint32_t sim_digest(const Sim *s)
{
    const Person *me = HOST(s);
    uint32_t h = mix32(s->hash, s->ticks);
    int i;
    h = mix32(mix32(mix32(h, (uint32_t)me->pl.vx), (uint32_t)me->pl.vy), (uint32_t)me->pl.vz);
    h = mix32(h, (uint32_t)me->pl.yaw | ((uint32_t)(uint16_t)me->pl.pitch << 16));
    h = mix32(h, (uint32_t)me->pl.on_ground | ((uint32_t)me->pl.in_water << 8) | ((uint32_t)me->pl.flying << 16));
    h = mix32(h, me->inv.sel);
    h = mix_slots(h, me->inv.s, INV_N);
    h = mix32(mix32(mix32(h, me->health | ((uint32_t)me->air << 8)), s->time), s->rng);
    h = mix32(mix32(h, (uint32_t)me->fall_top), me->dig | ((uint32_t)me->digging << 16) | ((uint32_t)me->open << 24));
    for (i = 0; i < ENT_MAX; i++) {
        const BlockEnt *e = &s->ent[i];
        if (!e->kind) continue;
        h = mix32(mix32(mix32(mix32(h, (uint32_t)e->x), ((uint32_t)(uint16_t)e->y & 0xFF) | ((uint32_t)e->kind << 8) | ((uint32_t)(uint16_t)e->y & 0xFF00) << 8), (uint32_t)e->z),
                  e->burn | ((uint32_t)e->cook << 16));
        h = mix_slots(h, e->s, CHEST_N);
    }
    h = mix32(h, me->food | ((uint32_t)me->tired << 8));
    h = mix32(mix_slots(h, me->armor, ARMOR_N), me->armor_carry);   /* 0.7.1 */
    if (me->has_bed) h = mix32(mix32(mix32(h, (uint32_t)me->bed_x), (uint32_t)me->bed_y), (uint32_t)me->bed_z);   /* 0.8: only once there is one, so older runs keep their digest */
    if (me->sleeping | me->spawn_fire | me->ambush | me->soft_hit)   /* 1.8.2: likewise */
        h = mix32(h, me->sleeping | ((uint32_t)me->spawn_fire << 8) | ((uint32_t)me->ambush << 9) | ((uint32_t)me->soft_hit << 16));
    if (me->sleeping) h = mix32(h, me->sleep_from);       /* 1.9.8 */
    if (me->fx_hunger | me->fx_slow | me->fx_noheal) h = mix32(mix32(h, me->fx_hunger | (uint32_t)me->fx_slow << 16), me->fx_noheal);   /* 1.8.3 */
    if (memcmp(s->rules, RULE_START, RULE_N)) { int r; for (r = 0; r < RULE_N; r++) h = mix32(h, 0x80000000u | (uint32_t)r << 8 | s->rules[r]); }
    if (me->has_grave) h = mix32(mix32(mix32(h, (uint32_t)me->grave_x), (uint32_t)me->grave_y), (uint32_t)me->grave_z);   /* 1.8.4 */
    if (s->map_next) h = mix32(h, s->map_next);      /* 0.8.3: likewise only once a map has a number */
    if (me->burn) h = mix32(h, 0xF0000000u | me->burn);   /* 0.9: likewise only while the player burns */
    if (s->rain_end | s->thunder_end | s->raining | s->thundering | s->bolt)   /* 0.9: likewise only once the weather has changed */
        h = mix32(mix32(mix32(h, s->rain_end), s->thunder_end), s->raining | ((uint32_t)s->thundering << 8) | ((uint32_t)s->bolt << 16));
    if (s->difficulty != DIFF_NORMAL) h = mix32(h, 0xD1F00000u | s->difficulty);   /* 0.9.7: likewise only off Normal */
    if (s->port_ratio != PORT_RATIO_OLD) h = mix32(h, 0x9A7E0000u | s->port_ratio);   /* 1.2: likewise only at 4:1 */
    if (s->limited) h = mix32(h, 0xED6E0001u);         /* 1.2.3: likewise only in a Limited world */
    for (i = 0; i < s->port_links; i++)                 /* 1.1: likewise only once a portal pair is known */
        h = mix32(mix32(mix32(h, 0x9A1E0000u | (uint32_t)i), (uint32_t)s->port_link[i][0] ^ (uint32_t)s->port_link[i][2] << 8),
                  (uint32_t)s->port_link[i][3] ^ (uint32_t)s->port_link[i][5] << 8 ^ (uint32_t)s->port_link[i][4] << 24);
    for (i = 0; i < MOB_MAX; i++)                       /* 0.9.7: and only while a creature falls or holds its breath */
        if (s->mob_air[i] | s->mob_fall[i]) h = mix32(mix32(h, 0xA1000000u | (uint32_t)i << 16 | s->mob_air[i]), (uint32_t)s->mob_fall[i]);
    for (i = 0; i < DROP_MAX; i++) {
        const Drop *d = &s->drop[i];
        if (!d->k.count) continue;
        h = mix32(mix32(mix32(mix32(h, (uint32_t)d->x), (uint32_t)d->y), (uint32_t)d->z), (uint32_t)d->vy);
        h = mix32(mix_slots(h, &d->k, 1), d->age | ((uint32_t)d->wait << 16));
    }
    for (i = 0; i < s->nticks; i++) {                  /* nothing queued: the hash is the same as before 0.5 */
        const BlockTick *t = &s->tick[i];
        h = mix32(mix32(mix32(h, (uint32_t)t->x), (uint32_t)t->z), ((uint32_t)(uint16_t)t->y & 0xFF) | ((uint32_t)(uint16_t)t->y & 0xFF00) | ((uint32_t)t->wait << 16));
    }
    for (i = 1; i < s->people; i++) h = person_digest(h, &s->who[i]);
    return mob_digest(s, h);
}

/* A short scripted survival run: walking, digging by hand and with tools, placing, crafting,
 * a table and a furnace, eating, and a fall. Same digest on every platform and view radius. */
uint32_t sim_scripted(World *w, const char *record_to)
{
    Recorder rec;
    int recording = 0;
    static Sim *sp;                                   /* 0.8.3: about 200 KB with 1024 block entities: never on the stack;
                                                       * 0.9.7: taken from the heap the first time, so the DSi's program
                                                       * image (static data must fit its first 3.5 MB) keeps room */
    SimIn in;
    uint32_t rng = 777;
    int t;
    if (!sp && (sp = malloc(sizeof(Sim))) == NULL) return 0;
    memset(&in, 0, sizeof(in));
    sim_init(sp, 0);
    sp->machine = OW_DSI;                             /* 2.1: one list, so its number is the same on every machine */
    world_reset(w, 0x0571E5EEDull, NULL);
    sp->who[0].pl.x = FXI(8); sp->who[0].pl.z = FXI(8); sp->who[0].pl.y = FXI(gen_height(w->seed, 8, 8) + 2);
    sp->spawn_x = 8; sp->spawn_z = 8; sp->spawn_y = gen_height(w->seed, 8, 8) + 1;
    slots_add(sp->who[0].inv.s, INV_N, B_LOG, 8);
    slots_add(sp->who[0].inv.s, INV_N, B_COBBLE, 12);
    slots_add(sp->who[0].inv.s, INV_N, I_COAL, 3);
    slots_add(sp->who[0].inv.s, INV_N, B_IRON_ORE, 2);
    slots_add(sp->who[0].inv.s, INV_N, I_APPLE, 2);
    sp->who[0].health = 70;
    sp->who[0].food = 60;
    if (record_to) recording = rec_start(&rec, record_to, w->seed, w->gen, sp, &w->park);
    for (t = 0; t < 1200; t++) {
        in.press = 0; in.op = 0; in.a = in.b = 0; in.craft = 0;
        if (t < 600) {
            /* walk in circles, digging with held clicks and placing cobble */
            if (t % 40 == 0) {
                rng = rng * 1103515245u + 12345u;
                in.fwd = 1;
                in.strafe = (int8_t)((int)((rng >> 16) % 3) - 1);
                in.jump = (uint8_t)((rng >> 20) & 1);
            }
            in.yaw = (uint16_t)(in.yaw + 450);
            in.pitch = -9000;
            in.held = (uint8_t)((t % 60) < 30 ? SIM_BREAK : 0);
            if (t % 25 == 10) in.press = SIM_PLACE;
            in.sel = 1;                                  /* the cobble */
        } else {
            in.fwd = 0; in.strafe = 0; in.jump = 0; in.held = 0;
            in.pitch = -PITCH_MAX;
            switch (t) {
            case 600: in.craft = 1; break;               /* 4 planks */
            case 601: in.craft = 1; break;
            case 602: in.craft = 2; break;               /* sticks */
            case 603: in.craft = 3; break;               /* a table */
            case 604: in.craft = 8; break;               /* pickaxe without a table: fails */
            case 610: in.sel = 0; in.op = OP_EAT; break; /* the hotbar's first slot holds logs: nothing */
            }
            if (t == 620) {                              /* find the apples and the table and put them in the hotbar */
                int i;
                for (i = HOTBAR_N; i < INV_N; i++) if (sp->who[0].inv.s[i].item == I_APPLE) { in.op = OP_MOVE; in.a = (uint8_t)i; in.b = 5; }
            }
            if (t == 621) {
                int i;
                for (i = HOTBAR_N; i < INV_N; i++) if (sp->who[0].inv.s[i].item == B_TABLE) { in.op = OP_MOVE; in.a = (uint8_t)i; in.b = 6; }
            }
            if (t == 630) { in.sel = 5; in.op = OP_EAT; }
            if (t >= 640 && t < 700) { in.sel = 0; in.held = SIM_BREAK; in.pitch = -PITCH_MAX; }   /* dig down by hand */
            if (t >= 700 && t < 760) { in.fwd = 1; in.jump = 1; in.yaw = 0; in.pitch = 0; }
            if (t == 770) { in.sel = 6; in.press = SIM_PLACE; in.pitch = -6000; }                 /* place the table */
            if (t == 775) { in.press = SIM_PLACE; in.pitch = -6000; }                             /* and open it */
            if (t == 776) in.craft = 8;                                                           /* wooden pickaxe */
            if (t == 777) in.craft = 6;                                                           /* furnace */
            if (t == 778) in.op = OP_CLOSE;
            if (t >= 790 && t < 1000) { in.sel = 0; in.held = SIM_BREAK; in.pitch = -PITCH_MAX; in.yaw = (uint16_t)(t * 300); }
            if (t >= 1000) { in.fwd = (int8_t)(t % 80 < 40); in.yaw = (uint16_t)(t * 120); in.jump = (uint8_t)(t % 13 == 0); }
            if (t != 620 && t != 621 && in.op == OP_MOVE) in.op = 0;
            if (t >= 640 && in.sel == 0 && t % 200 == 100) {   /* hold the pickaxe if there is one */
                int i;
                for (i = 0; i < INV_N; i++) if (sp->who[0].inv.s[i].item == I_WOOD_PICK) { in.op = OP_MOVE; in.a = (uint8_t)i; in.b = 0; }
            }
        }
        world_set_center(w, floor_shift(fx_floor(sp->who[0].pl.x), 4), floor_shift(fx_floor(sp->who[0].pl.z), 4));
        while (world_stream(w, 1)) { }
        if (!(sim_step(w, sp, &in) & SIM_EV_STALL) && recording) rec_tick(&rec, &in);
    }
    if (recording) rec_finish(&rec, sp);
    return sim_digest(sp);
}

uint32_t sim_selftest(World *w) { return sim_scripted(w, NULL); }

/* ---- fixed byte form of the whole Sim ---- */
static uint8_t *put_slots(uint8_t *o, const Slot *k, int n)
{
    int i;
    for (i = 0; i < n; i++, o += 6) { ow_w16(o, k[i].item); o[2] = k[i].count; o[3] = 0; ow_w16(o + 4, k[i].used); }
    return o;
}

static const uint8_t *get_slots(const uint8_t *o, Slot *k, int n)
{
    int i;
    for (i = 0; i < n; i++, o += 6) { k[i].item = (item_t)ow_r16(o); k[i].count = o[2]; k[i].pad = 0; k[i].used = (uint16_t)ow_r16(o + 4); }
    return o;
}

/* 1.9: chests, furnaces, signs and the rest more than ENT_GO blocks away (across the ground) wait in World.park, as they
 * were, and come back once the player is within ENT_BACK, so a world can hold any number of them and the 1,024 in Sim
 * are the ones near. ENT_GO is past the PC's farthest view, so a sign in sight keeps its words. A storage cart's record
 * (off the map) stays. A furnace that comes back gets the ticks it was away, one by one until it has nothing left to
 * do, so it gives what it would have given burning all along. Twice a second, from distances alone, so the PC and the
 * DSi do it on the same tick */
#define ENT_GO   192
#define ENT_BACK 176
static void ent_park_pack(const BlockEnt *e, uint32_t time, uint8_t *o)
{
    ow_w32(o, (uint32_t)e->x); ow_w32(o + 4, (uint32_t)e->z); o[8] = (uint8_t)e->y; o[9] = e->kind;
    ow_w16(o + 10, e->burn); ow_w16(o + 12, e->burn_max); ow_w16(o + 14, e->cook);
    o = put_slots(o + 16, e->s, CHEST_N);
    o[0] = (uint8_t)(e->y >> 8);
    ow_w32(o + 1, time);
}
static uint32_t ent_park_unpack(BlockEnt *e, const uint8_t *o)
{
    memset(e, 0, sizeof(*e));
    e->x = (int32_t)ow_r32(o); e->z = (int32_t)ow_r32(o + 4); e->kind = o[9];
    e->burn = (uint16_t)ow_r16(o + 10); e->burn_max = (uint16_t)ow_r16(o + 12); e->cook = (uint16_t)ow_r16(o + 14);
    e->y = (int16_t)(o[8] | (int8_t)o[16 + CHEST_N * 6] * 256);
    get_slots(o + 16, e->s, CHEST_N);
    return ow_r32(o + 16 + CHEST_N * 6 + 1);
}
static void furnace_away(BlockEnt *e, uint32_t t)
{
    uint32_t k;
    for (k = 0; k < t && k < 4000000u; k++) {
        if (!e->burn && !e->cook) {                     /* cold: one tick shows whether it would ever light again */
            BlockEnt was = *e;
            furnace_tick(e);
            if (!memcmp(&was, e, sizeof(was))) break;
        } else furnace_tick(e);
    }
}
static void ents_tick(World *w, Sim *s, int now)
{
    Park *p = &w->park;
    uint32_t k;
    int i, free_at = 0;
    if (s->ticks % 10 != 7 && !now) return;
    for (i = 0; i < ENT_MAX; i++) {
        BlockEnt *e = &s->ent[i];
        uint8_t r[PARK_ENT_BYTES];
        int64_t dx, dz;
        if (!e->kind || e->kind == ENT_CART) continue;
        { const Player *p0 = &sim_near(s, e->x, e->z)->pl; dx = e->x - fx_floor(p0->x); dz = e->z - fx_floor(p0->z); }
        if (dx * dx + dz * dz <= (int64_t)ENT_GO * ENT_GO) continue;
        ent_park_pack(e, s->time, r);
        if (!park_add_ent(p, r)) break;                 /* no memory: it stays */
        s->hash = sim_mix(s->hash, 0x9C000000u | e->kind);
        memset(e, 0, sizeof(*e));
    }
    for (k = 0; k < p->ent_n; ) {
        const uint8_t *r = p->ent + (size_t)k * PARK_ENT_BYTES;
        int32_t ex = (int32_t)ow_r32(r), ez = (int32_t)ow_r32(r + 4);
        const Player *p0 = &sim_near(s, ex, ez)->pl;
        int64_t dx = ex - fx_floor(p0->x), dz = ez - fx_floor(p0->z);
        BlockEnt *e;
        uint32_t left;
        if (dx * dx + dz * dz > (int64_t)ENT_BACK * ENT_BACK) { k++; continue; }
        while (free_at < LIM(s, ents) && s->ent[free_at].kind) free_at++;
        if (free_at >= LIM(s, ents)) return;                 /* no room near: it waits on */
        e = &s->ent[free_at];
        left = ent_park_unpack(e, r);
        if (e->kind == ENT_FURNACE) { furnace_away(e, s->time - left); furnace_look(w, e); }
        s->hash = sim_mix(s->hash, 0x9D000000u | e->kind);
        memmove(p->ent + (size_t)k * PARK_ENT_BYTES, p->ent + (size_t)(k + 1) * PARK_ENT_BYTES, (size_t)(p->ent_n - k - 1) * PARK_ENT_BYTES);
        p->ent_n--;
    }
}

/* 2.1: how long the packed form is for a machine's list */
size_t sim_pack_bytes(int machine)
{
    return (size_t)SIM_PACK_OF(OW_LIMIT(machine, creatures) + OW_LIMIT(machine, vehicles), OW_LIMIT(machine, drops), OW_LIMIT(machine, updates),
                               OW_LIMIT(machine, arrows), OW_LIMIT(machine, falling));
}

/* 2.1: twice a second, what a bigger machine left over comes back once its land is alive and there is room for it */
static void over_tick(World *w, Sim *s)
{
    Park *p = &w->park;
    uint32_t k;
    int i;
    if (!p->over_n || s->ticks % 10 != 5) return;
    for (k = 0; k < p->over_n; ) {
        const uint8_t *r = p->over + (size_t)k * OVER_BYTES;
        int32_t x, y, z;
        int in = 0;
        if (r[0] == OVER_UPDATE) { x = (int32_t)ow_r32(r + 1); z = (int32_t)ow_r32(r + 5); y = (int16_t)ow_r16(r + 9); }
        else { x = fx_floor((fx32)ow_r32(r + 1)); y = fx_floor((fx32)ow_r32(r + 5)); z = fx_floor((fx32)ow_r32(r + 9)); }
        if (in_area3(s, x, y, z, 1)) switch (r[0]) {
        case OVER_DROP:
            {                                           /* a quarter stays free, or the next thing dropped would push one out */
                int used = 0;
                for (i = 0; i < LIM(s, drops); i++) used += s->drop[i].k.count != 0;
                if (used >= LIM(s, drops) * 3 / 4) break;
            }
            for (i = 0; i < LIM(s, drops) && s->drop[i].k.count; i++) { }
            if ((in = i < LIM(s, drops))) {
                Drop *d = &s->drop[i];
                memset(d, 0, sizeof(*d));
                d->x = (fx32)ow_r32(r + 1); d->y = (fx32)ow_r32(r + 5); d->z = (fx32)ow_r32(r + 9); d->vy = (fx32)ow_r32(r + 13);
                get_slots(r + 17, &d->k, 1);
                d->wait = r[23]; d->age = (uint16_t)ow_r16(r + 24);
            }
            break;
        case OVER_UPDATE:
            if ((in = s->nticks < LIM(s, updates))) schedule(w, s, x, y, z);
            break;
        case OVER_FALL:
            for (i = 0; i < LIM(s, falling) && s->fall[i].id; i++) { }
            if ((in = i < LIM(s, falling))) {
                fall_unpack(&s->fall[i], r + 1);
                s->fall[i].fuse = r[19]; s->fall[i].vx = (fx32)ow_r32(r + 20); s->fall[i].vz = (fx32)ow_r32(r + 24);
            }
            break;
        default: in = 1;
        }
        if (!in) { k++; continue; }
        s->hash = mix32(s->hash, 0x9E000000u | r[0]);
        memmove(p->over + (size_t)k * OVER_BYTES, p->over + (size_t)(k + 1) * OVER_BYTES, (size_t)(p->over_n - k - 1) * OVER_BYTES);
        p->over_n--;
    }
}

/* 2.0.1: who[0] and the world, as in 2.0: anyone past the first isn't packed (nobody can join a game yet) */
void sim_pack(const Sim *s, uint8_t *o)
{
    const Person *me = HOST(s);
    const Player *p = &me->pl;
    int i;
    const int nmob = LIM(s, creatures) + LIM(s, vehicles), ndrop = LIM(s, drops), nupd = LIM(s, updates), narr = LIM(s, arrows), nfall = LIM(s, falling);
    ow_w32(o, (uint32_t)p->x); ow_w32(o + 4, (uint32_t)p->y); ow_w32(o + 8, (uint32_t)p->z);
    ow_w32(o + 12, (uint32_t)p->vx); ow_w32(o + 16, (uint32_t)p->vy); ow_w32(o + 20, (uint32_t)p->vz);
    ow_w16(o + 24, p->yaw); ow_w16(o + 26, (uint16_t)p->pitch);
    o[28] = (uint8_t)(p->on_ground | (p->in_water << 1) | (p->flying << 3));
    o = put_slots(o + 29, me->inv.s, INV_N);
    *o++ = me->inv.sel;
    o[0] = s->creative; o[1] = (uint8_t)me->break_wait; o[2] = (uint8_t)me->place_wait; o[3] = me->health;
    ow_w16(o + 4, me->air); o[6] = me->open; o[7] = me->digging;
    ow_w32(o + 8, s->ticks); ow_w32(o + 12, s->time); ow_w32(o + 16, s->hash); ow_w32(o + 20, s->rng);
    ow_w32(o + 24, (uint32_t)me->fall_top);
    ow_w32(o + 28, (uint32_t)s->spawn_x); ow_w32(o + 32, (uint32_t)s->spawn_y); ow_w32(o + 36, (uint32_t)s->spawn_z);
    ow_w32(o + 40, (uint32_t)me->dig_x); ow_w32(o + 44, (uint32_t)me->dig_y); ow_w32(o + 48, (uint32_t)me->dig_z);
    ow_w16(o + 52, me->dig); ow_w16(o + 54, me->dig_need);
    ow_w32(o + 56, (uint32_t)me->open_x); ow_w32(o + 60, (uint32_t)me->open_y); ow_w32(o + 64, (uint32_t)me->open_z);
    o += 68;
    for (i = 0; i < ENT_MAX; i++) {
        const BlockEnt *e = &s->ent[i];
        ow_w32(o, (uint32_t)e->x); ow_w32(o + 4, (uint32_t)e->z); o[8] = (uint8_t)e->y; o[9] = e->kind;
        ow_w16(o + 10, e->burn); ow_w16(o + 12, e->burn_max); ow_w16(o + 14, e->cook);
        o = put_slots(o + 16, e->s, CHEST_N);
    }
    o[0] = me->food; ow_w16(o + 1, me->tired);
    o += 3;
    for (i = 0; i < ndrop; i++, o += 24) {
        const Drop *d = &s->drop[i];
        ow_w32(o, (uint32_t)d->x); ow_w32(o + 4, (uint32_t)d->y); ow_w32(o + 8, (uint32_t)d->z); ow_w32(o + 12, (uint32_t)d->vy);
        put_slots(o + 16, &d->k, 1);
        ow_w16(o + 22, d->age);
        o[19] = d->wait;
    }
    ow_w16(o, s->nticks);
    o += 2;
    for (i = 0; i < nupd; i++, o += 11) {
        const BlockTick *t = &s->tick[i];
        ow_w32(o, (uint32_t)t->x); o[4] = (uint8_t)t->y; ow_w32(o + 5, (uint32_t)t->z); ow_w16(o + 9, t->wait);
    }
    o[0] = me->bow_wait; ow_w16(o + 1, s->spawner_wait);  /* 0.6: creatures and arrows */
    o += 3;
    for (i = 0; i < nmob; i++, o += MOB_BYTES) mob_pack(&s->mob[i], o);
    for (i = 0; i < narr; i++, o += ARROW_BYTES) arrow_pack(&s->arrow[i], o);
    for (i = 0; i < nmob; i++, o += MOBX_BYTES) mobx_pack(&s->mob[i], o);   /* 0.6.1 */
    o[0] = me->riding; o[1] = me->last_hurt;
    o += 2;
    for (i = 0; i < nfall; i++, o += FALL_BYTES) fall_pack(&s->fall[i], o);
    o[0] = me->portal; o[1] = me->port_cool; o[2] = me->port_build;   /* 0.7 */
    o = put_slots(o + 3, me->armor, ARMOR_N);           /* 0.7.1 */
    o[0] = me->armor_carry;
    o[1] = me->has_bed;                                  /* 0.8 */
    ow_w32(o + 2, (uint32_t)me->bed_x); ow_w32(o + 6, (uint32_t)me->bed_y); ow_w32(o + 10, (uint32_t)me->bed_z);
    ow_w16(o + 14, s->map_next);                        /* 0.8.3 */
    o += 16;
    ow_w16(o, me->burn);                                 /* 0.9: burning, and primed TNT's fuses */
    for (i = 0; i < nmob; i++) ow_w16(o + 2 + i * 2, s->mob_burn[i]);
    for (i = 0; i < nfall; i++) o[2 + nmob * 2 + i] = s->fall[i].fuse;
    o += 2 + nmob * 2 + nfall;
    ow_w32(o, s->rain_end); ow_w32(o + 4, s->thunder_end);   /* 0.9: the weather */
    o[8] = s->raining; o[9] = s->thundering; o[10] = s->bolt; o[11] = (uint8_t)s->bolt_y;
    ow_w32(o + 12, (uint32_t)s->bolt_x); ow_w32(o + 16, (uint32_t)s->bolt_z);
    o += 20;
    for (i = 0; i < nfall; i++, o += 8) { ow_w32(o, (uint32_t)s->fall[i].vx); ow_w32(o + 4, (uint32_t)s->fall[i].vz); }   /* 0.9.3 */
    o[0] = s->rs_burn_n;                                /* 0.9.3: torch burnout */
    for (i = 0; i < RS_BURN_MAX; i++) {
        const RsBurn *r = &s->rs_burn[i];
        ow_w32(o + 1 + i * 13, (uint32_t)r->x); o[5 + i * 13] = (uint8_t)r->y;
        ow_w32(o + 6 + i * 13, (uint32_t)r->z); ow_w32(o + 10 + i * 13, r->t);
    }
    o += 1 + RS_BURN_MAX * 13;
    o[0] = s->difficulty;                               /* 0.9.7: difficulty, creatures' breath and falls */
    for (i = 0; i < nmob; i++) { ow_w16(o + 1 + i * 6, s->mob_air[i]); ow_w32(o + 3 + i * 6, (uint32_t)s->mob_fall[i]); }
    o += 1 + nmob * 6;
    o[0] = s->port_links; o[1] = s->port_link_next;     /* 1.1: portal pairs */
    for (i = 0; i < PORT_LINK_MAX * 6; i++) ow_w32(o + 2 + i * 4, (uint32_t)s->port_link[i / 6][i % 6]);
    o += 2 + PORT_LINK_MAX * 24;
    o[0] = me->port_has_from;
    for (i = 0; i < 3; i++) ow_w32(o + 1 + i * 4, (uint32_t)me->port_from[i]);
    o += 13;
    o[0] = (uint8_t)(s->port_ratio | (s->limited ? 0x80 : 0) | (s->limited == EDGE_KIND_ISLAND ? 0x40 : 0)); o[1] = s->nplayers;   /* 1.2: portal ratio, players list.
                                                         * 1.2.3: the top bit Limited, so the packed state keeps its size and
                                                         * replays from 1.2.2 still play */
    for (i = 0; i < PLAYERS_MAX; i++) {
        ow_w32(o + 2 + i * (4 + PLAYER_NAME_MAX), s->player_list[i].id);
        memcpy(o + 6 + i * (4 + PLAYER_NAME_MAX), s->player_list[i].name, PLAYER_NAME_MAX);
    }
    o += 2 + PLAYERS_MAX * (4 + PLAYER_NAME_MAX);
    for (i = 0; i < ENT_MAX; i++) o[i] = (uint8_t)(s->ent[i].y >> 8);   /* 1.2.2: heights' high bytes, after the rest */
    o += ENT_MAX;
    for (i = 0; i < nupd; i++) o[i] = (uint8_t)(s->tick[i].y >> 8);
    o += nupd;
    for (i = 0; i < RS_BURN_MAX; i++) o[i] = (uint8_t)(s->rs_burn[i].y >> 8);
    o[RS_BURN_MAX] = (uint8_t)(s->bolt_y >> 8);
    o[RS_BURN_MAX + 1] = me->frost;                      /* 1.7.6 */
    o[RS_BURN_MAX + 2] = me->sleeping; o[RS_BURN_MAX + 3] = me->spawn_fire; o[RS_BURN_MAX + 4] = me->ambush;   /* 1.8.2 */
    ow_w16(o + RS_BURN_MAX + 5, me->soft_hit);
    ow_w16(o + RS_BURN_MAX + 7, me->fx_hunger); ow_w16(o + RS_BURN_MAX + 9, me->fx_slow); ow_w16(o + RS_BURN_MAX + 11, me->fx_noheal);   /* 1.8.3 */
    memcpy(o + RS_BURN_MAX + 13, s->rules, 8);
    o[RS_BURN_MAX + 21] = me->has_grave;                 /* 1.8.4 */
    ow_w32(o + RS_BURN_MAX + 22, (uint32_t)me->grave_x); ow_w32(o + RS_BURN_MAX + 26, (uint32_t)me->grave_y); ow_w32(o + RS_BURN_MAX + 30, (uint32_t)me->grave_z);
    ow_w32(o + RS_BURN_MAX + 34, (uint32_t)me->stood_x); ow_w32(o + RS_BURN_MAX + 38, (uint32_t)me->stood_y); ow_w32(o + RS_BURN_MAX + 42, (uint32_t)me->stood_z);
    ow_w32(o + RS_BURN_MAX + 46, me->sleep_from);        /* 1.9.8 */
}

void sim_unpack(Sim *s, const uint8_t *o) { sim_unpack_as(s, o, sim_machine); }
void sim_unpack_as(Sim *s, const uint8_t *o, int machine)
{
    Person *me = HOST(s);
    Player *p = &me->pl;
    int i;
    const int nmob = OW_LIMIT(machine, creatures) + OW_LIMIT(machine, vehicles), ndrop = OW_LIMIT(machine, drops), nupd = OW_LIMIT(machine, updates),
              narr = OW_LIMIT(machine, arrows), nfall = OW_LIMIT(machine, falling);
    memset(s, 0, sizeof(*s));
    s->people = 1;
    s->machine = (uint8_t)machine;
    p->x = (fx32)ow_r32(o); p->y = (fx32)ow_r32(o + 4); p->z = (fx32)ow_r32(o + 8);
    p->vx = (fx32)ow_r32(o + 12); p->vy = (fx32)ow_r32(o + 16); p->vz = (fx32)ow_r32(o + 20);
    p->yaw = (uint16_t)ow_r16(o + 24); p->pitch = (int16_t)ow_r16(o + 26);
    p->on_ground = o[28] & 1; p->in_water = (o[28] >> 1) & 3; p->flying = (o[28] >> 3) & 1;
    o = get_slots(o + 29, me->inv.s, INV_N);
    me->inv.sel = *o++;
    s->creative = o[0]; me->break_wait = (int8_t)o[1]; me->place_wait = (int8_t)o[2]; me->health = o[3];
    me->air = (uint16_t)ow_r16(o + 4); me->open = o[6]; me->digging = o[7];
    s->ticks = ow_r32(o + 8); s->time = ow_r32(o + 12); s->hash = ow_r32(o + 16); s->rng = ow_r32(o + 20);
    me->fall_top = (fx32)ow_r32(o + 24);
    s->spawn_x = (int32_t)ow_r32(o + 28); s->spawn_y = (int32_t)ow_r32(o + 32); s->spawn_z = (int32_t)ow_r32(o + 36);
    me->dig_x = (int32_t)ow_r32(o + 40); me->dig_y = (int32_t)ow_r32(o + 44); me->dig_z = (int32_t)ow_r32(o + 48);
    me->dig = (uint16_t)ow_r16(o + 52); me->dig_need = (uint16_t)ow_r16(o + 54);
    me->open_x = (int32_t)ow_r32(o + 56); me->open_y = (int32_t)ow_r32(o + 60); me->open_z = (int32_t)ow_r32(o + 64);
    o += 68;
    for (i = 0; i < ENT_MAX; i++) {
        BlockEnt *e = &s->ent[i];
        e->x = (int32_t)ow_r32(o); e->z = (int32_t)ow_r32(o + 4); e->y = o[8]; e->kind = o[9];
        e->burn = (uint16_t)ow_r16(o + 10); e->burn_max = (uint16_t)ow_r16(o + 12); e->cook = (uint16_t)ow_r16(o + 14);
        o = get_slots(o + 16, e->s, CHEST_N);
    }
    me->food = o[0]; me->tired = (uint16_t)ow_r16(o + 1);
    o += 3;
    for (i = 0; i < ndrop; i++, o += 24) {
        Drop *d = &s->drop[i];
        d->x = (fx32)ow_r32(o); d->y = (fx32)ow_r32(o + 4); d->z = (fx32)ow_r32(o + 8); d->vy = (fx32)ow_r32(o + 12);
        get_slots(o + 16, &d->k, 1);
        d->wait = o[19];
        d->age = (uint16_t)ow_r16(o + 22);
    }
    s->nticks = (uint16_t)ow_r16(o);
    if (s->nticks > nupd) s->nticks = nupd;
    o += 2;
    for (i = 0; i < nupd; i++, o += 11) {
        BlockTick *t = &s->tick[i];
        t->x = (int32_t)ow_r32(o); t->y = o[4]; t->z = (int32_t)ow_r32(o + 5); t->wait = (uint16_t)ow_r16(o + 9);
    }
    me->bow_wait = o[0]; s->spawner_wait = (uint16_t)ow_r16(o + 1);
    o += 3;
    for (i = 0; i < nmob; i++, o += MOB_BYTES) mob_unpack(&s->mob[i], o);
    for (i = 0; i < narr; i++, o += ARROW_BYTES) arrow_unpack(&s->arrow[i], o);
    for (i = 0; i < nmob; i++, o += MOBX_BYTES) if (s->mob[i].health) mobx_unpack(&s->mob[i], o);
    me->riding = o[0] <= nmob ? o[0] : 0; me->last_hurt = o[1];
    o += 2;
    for (i = 0; i < nfall; i++, o += FALL_BYTES) fall_unpack(&s->fall[i], o);
    me->portal = o[0]; me->port_cool = o[1] ? 1 : 0; me->port_build = o[2] ? 1 : 0;   /* 0.7 */
    o = get_slots(o + 3, me->armor, ARMOR_N);           /* 0.7.1 */
    me->armor_carry = (uint8_t)(o[0] % 125);
    me->has_bed = o[1] ? 1 : 0;                          /* 0.8 */
    me->bed_x = (int32_t)ow_r32(o + 2); me->bed_y = (int32_t)ow_r32(o + 6); me->bed_z = (int32_t)ow_r32(o + 10);
    s->map_next = (uint16_t)ow_r16(o + 14);             /* 0.8.3 */
    o += 16;
    me->burn = (uint16_t)ow_r16(o);                      /* 0.9 */
    for (i = 0; i < nmob; i++) s->mob_burn[i] = s->mob[i].health ? (uint16_t)ow_r16(o + 2 + i * 2) : 0;
    for (i = 0; i < nfall; i++) s->fall[i].fuse = s->fall[i].id == B_TNT ? (o[2 + nmob * 2 + i] ? o[2 + nmob * 2 + i] : 1) : 0;
    o += 2 + nmob * 2 + nfall;
    s->rain_end = ow_r32(o); s->thunder_end = ow_r32(o + 4);   /* 0.9 */
    s->raining = o[8] ? 1 : 0; s->thundering = o[9] ? 1 : 0; s->bolt = o[10]; s->bolt_y = o[11];
    s->bolt_x = (int32_t)ow_r32(o + 12); s->bolt_z = (int32_t)ow_r32(o + 16);
    o += 20;
    for (i = 0; i < nfall; i++, o += 8)              /* 0.9.3: falling blocks' and primed TNT's sideways speed */
        if (s->fall[i].id) { s->fall[i].vx = (fx32)ow_r32(o); s->fall[i].vz = (fx32)ow_r32(o + 4); }
    s->rs_burn_n = o[0] <= RS_BURN_MAX ? o[0] : 0;      /* 0.9.3 */
    for (i = 0; i < RS_BURN_MAX; i++) {
        RsBurn *r = &s->rs_burn[i];
        r->x = (int32_t)ow_r32(o + 1 + i * 13); r->y = o[5 + i * 13];
        r->z = (int32_t)ow_r32(o + 6 + i * 13); r->t = ow_r32(o + 10 + i * 13);
    }
    o += 1 + RS_BURN_MAX * 13;
    s->difficulty = o[0] < DIFF_COUNT ? o[0] : DIFF_NORMAL;   /* 0.9.7 */
    for (i = 0; i < nmob; i++)
        if (s->mob[i].health) { s->mob_air[i] = (uint16_t)ow_r16(o + 1 + i * 6); s->mob_fall[i] = (fx32)ow_r32(o + 3 + i * 6); }
    o += 1 + nmob * 6;
    s->port_links = o[0] <= PORT_LINK_MAX ? o[0] : 0;   /* 1.1: portal pairs */
    s->port_link_next = (uint8_t)(o[1] % PORT_LINK_MAX);
    for (i = 0; i < PORT_LINK_MAX * 6; i++) s->port_link[i / 6][i % 6] = (int32_t)ow_r32(o + 2 + i * 4);
    o += 2 + PORT_LINK_MAX * 24;
    me->port_has_from = o[0] ? 1 : 0;
    for (i = 0; i < 3; i++) me->port_from[i] = (int32_t)ow_r32(o + 1 + i * 4);
    o += 13;
    s->port_ratio = (o[0] & 0x3F) == PORT_RATIO_NEW ? PORT_RATIO_NEW : PORT_RATIO_OLD;   /* 1.2 */
    s->limited = (uint8_t)((o[0] & 0xC0) == 0xC0 ? EDGE_KIND_ISLAND : o[0] >> 7);                             /* 1.2.3 */
    s->nplayers = o[1] >= 1 && o[1] <= PLAYERS_MAX ? o[1] : 1;
    for (i = 0; i < PLAYERS_MAX; i++) {
        s->player_list[i].id = ow_r32(o + 2 + i * (4 + PLAYER_NAME_MAX));
        memcpy(s->player_list[i].name, o + 6 + i * (4 + PLAYER_NAME_MAX), PLAYER_NAME_MAX);
        s->player_list[i].name[PLAYER_NAME_MAX - 1] = 0;
    }
    o += 2 + PLAYERS_MAX * (4 + PLAYER_NAME_MAX);
    for (i = 0; i < ENT_MAX; i++) s->ent[i].y = (int16_t)((s->ent[i].y & 0xFF) | (int8_t)o[i] * 256);   /* 1.2.2 */
    o += ENT_MAX;
    for (i = 0; i < nupd; i++) s->tick[i].y = (int16_t)((s->tick[i].y & 0xFF) | (int8_t)o[i] * 256);
    o += nupd;
    for (i = 0; i < RS_BURN_MAX; i++) s->rs_burn[i].y = (int16_t)((s->rs_burn[i].y & 0xFF) | (int8_t)o[i] * 256);
    s->bolt_y = (int16_t)((s->bolt_y & 0xFF) | (int8_t)o[RS_BURN_MAX] * 256);
    me->frost = o[RS_BURN_MAX + 1];                      /* 1.7.6 */
    me->sleeping = o[RS_BURN_MAX + 2]; me->spawn_fire = o[RS_BURN_MAX + 3]; me->ambush = o[RS_BURN_MAX + 4];   /* 1.8.2 */
    me->soft_hit = (uint16_t)ow_r16(o + RS_BURN_MAX + 5);
    me->fx_hunger = (uint16_t)ow_r16(o + RS_BURN_MAX + 7); me->fx_slow = (uint16_t)ow_r16(o + RS_BURN_MAX + 9); me->fx_noheal = (uint16_t)ow_r16(o + RS_BURN_MAX + 11);   /* 1.8.3 */
    memcpy(s->rules, o + RS_BURN_MAX + 13, 8);
    me->has_grave = o[RS_BURN_MAX + 21];                 /* 1.8.4 */
    me->grave_x = (int32_t)ow_r32(o + RS_BURN_MAX + 22); me->grave_y = (int32_t)ow_r32(o + RS_BURN_MAX + 26); me->grave_z = (int32_t)ow_r32(o + RS_BURN_MAX + 30);
    me->stood_x = (int32_t)ow_r32(o + RS_BURN_MAX + 34); me->stood_y = (int32_t)ow_r32(o + RS_BURN_MAX + 38); me->stood_z = (int32_t)ow_r32(o + RS_BURN_MAX + 42);
    me->sleep_from = ow_r32(o + RS_BURN_MAX + 46);       /* 1.9.8 */
}
