/* The simulation step: one 50 ms tick, driven only by a SimIn record. SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

static uint32_t mix32(uint32_t crc, uint32_t v)
{
    uint8_t b[4];
    b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); b[2] = (uint8_t)(v >> 16); b[3] = (uint8_t)(v >> 24);
    return ow_crc32(crc, b, 4);
}
static uint32_t mix_edit(uint32_t h, int32_t x, int32_t y, int32_t z, uint32_t id)
{
    return mix32(mix32(mix32(mix32(h, (uint32_t)x), (uint32_t)y), (uint32_t)z), id);
}
static uint32_t rand_next(Sim *s) { s->rng = s->rng * 1103515245u + 12345u; return s->rng >> 16; }

void sim_init(Sim *s, int creative)
{
    int i;
    memset(s, 0, sizeof(*s));
    s->creative = (uint8_t)creative;
    s->health = HEALTH_MAX;
    s->air = AIR_MAX;
    s->rng = 0x5EED;
    if (creative)
        for (i = 0; i < HOTBAR_N && CREATIVE_ITEMS[i]; i++) { s->inv.s[i].item = CREATIVE_ITEMS[i]; s->inv.s[i].count = 1; }
}

int sim_ready(const World *w, const Sim *s)
{
    int32_t cx = floor_shift(fx_floor(s->pl.x), 4), cz = floor_shift(fx_floor(s->pl.z), 4);
    int dx, dz;
    for (dz = -1; dz <= 1; dz++) for (dx = -1; dx <= 1; dx++)
        if (!world_column(w, cx + dx, cz + dz)) return 0;
    return 1;
}

item_t sim_held(const Sim *s)
{
    const Slot *k = &s->inv.s[s->inv.sel % HOTBAR_N];
    return k->count ? k->item : 0;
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

int can_reach_table(const Sim *s) { return s->open == OPEN_TABLE; }

Slot *sim_slot(Sim *s, int n)
{
    BlockEnt *e;
    if (n >= 0 && n < INV_N) return &s->inv.s[n];
    if (n < SLOT_C || (s->open != OPEN_CHEST && s->open != OPEN_FURNACE)) return NULL;
    e = sim_ent(s, s->open_x, s->open_y, s->open_z);
    if (!e || n - SLOT_C >= (e->kind == ENT_CHEST ? CHEST_N : 3)) return NULL;
    return &e->s[n - SLOT_C];
}

/* ---- health ---- */
static uint32_t hurt(Sim *s, int dmg)
{
    if (s->creative || dmg <= 0) return 0;
    s->health = (uint8_t)(dmg >= s->health ? 0 : s->health - dmg);
    s->hash = mix32(s->hash, 0xD0000000u | (uint32_t)dmg);
    return SIM_EV_HURT;
}

static void respawn(Sim *s)
{
    Player *p = &s->pl;
    p->x = FXI(s->spawn_x) + 2048; p->y = FXI(s->spawn_y ? s->spawn_y : WORLD_H); p->z = FXI(s->spawn_z) + 2048;
    p->vx = p->vy = p->vz = 0;
    p->flying = 0;
    s->health = HEALTH_MAX;
    s->air = AIR_MAX;
    s->fall_top = p->y;
    s->digging = 0;
    s->open = OPEN_NONE;
}

static uint32_t eat(Sim *s)
{
    Slot *k = &s->inv.s[s->inv.sel % HOTBAR_N];
    const ItemInfo *t = k->count ? item_info(k->item) : NULL;
    if (!t || !t->food || s->health >= HEALTH_MAX || s->creative) return 0;
    s->health = (uint8_t)(s->health + t->food > HEALTH_MAX ? HEALTH_MAX : s->health + t->food);
    if (!--k->count) memset(k, 0, sizeof(*k));
    return SIM_EV_ATE;
}

/* ---- breaking ---- */
static int harvestable(const BlockInfo *b, const ItemInfo *tool)
{
    return b->tier == 0 || (tool && tool->tool == b->tool && tool->tier >= b->tier);
}

static uint16_t dig_need(const BlockInfo *b, const ItemInfo *tool)
{
    uint32_t base = (uint32_t)b->hard * (harvestable(b, tool) ? 3u : 10u), speed = 1;
    if (tool && tool->tool == b->tool && b->tool != TOOL_NONE) speed = tool->speed;
    base = (base + speed - 1) / speed;
    return (uint16_t)(base ? base : 1);
}

static void wear(Sim *s, uint32_t *ev)
{
    Slot *k = &s->inv.s[s->inv.sel % HOTBAR_N];
    const ItemInfo *t = k->count ? item_info(k->item) : NULL;
    if (!t || !t->uses || s->creative) return;
    k->used = (uint16_t)(k->used + (t->tool == TOOL_SWORD ? 2 : 1));
    if (k->used >= t->uses) { memset(k, 0, sizeof(*k)); *ev |= SIM_EV_TOOL_BROKE; }
}

static uint32_t break_block(World *w, Sim *s, int32_t x, int32_t y, int32_t z)
{
    bid_t id = world_get(w, x, y, z);
    const BlockInfo *b = &BLOCKS[id];
    const ItemInfo *tool = item_info(sim_held(s));
    BlockEnt *e = sim_ent(s, x, y, z);
    uint32_t ev = SIM_EV_BROKE;
    if (b->hard == 255) return 0;
    if (e && !s->creative) {                            /* contents go to the player, or the block stays */
        Inventory t = s->inv;
        int i;
        for (i = 0; i < CHEST_N; i++)
            if (e->s[i].count && slots_add(t.s, INV_N, e->s[i].item, e->s[i].count)) return SIM_EV_FULL;
        s->inv = t;
    }
    if (!world_set(w, x, y, z, B_AIR)) return 0;
    if (e) memset(e, 0, sizeof(*e));
    s->hash = mix_edit(s->hash, x, y, z, B_AIR);
    if (s->creative) return ev;
    if (harvestable(b, tool) && b->drop) slots_add(s->inv.s, INV_N, b->drop, 1);   /* no room: the drop is lost */
    if (state_base(id) == B_LEAVES && rand_next(s) % 20 == 0) slots_add(s->inv.s, INV_N, I_APPLE, 1);
    wear(s, &ev);
    return ev;
}

/* survival: hold the button; each block takes time by hardness and tool */
static uint32_t dig_tick(World *w, Sim *s, const SimIn *in)
{
    RayHit r;
    const BlockInfo *b;
    if (!((in->held | in->press) & SIM_BREAK)) { s->digging = 0; s->dig = 0; return 0; }
    r = player_raycast(w, &s->pl);
    if (!r.hit) { s->digging = 0; return 0; }
    b = &BLOCKS[world_get(w, r.x, r.y, r.z)];
    if (b->hard == 255) { s->digging = 0; return 0; }
    if (!s->digging || r.x != s->dig_x || r.y != s->dig_y || r.z != s->dig_z) {
        s->digging = 1;
        s->dig_x = r.x; s->dig_y = r.y; s->dig_z = r.z;
        s->dig = 0;
        s->dig_need = dig_need(b, item_info(sim_held(s)));
    }
    if (++s->dig < s->dig_need) return 0;
    s->digging = 0;
    s->dig = 0;
    return break_block(w, s, r.x, r.y, r.z);
}

/* ---- placing ---- */
static bid_t facing_state(bid_t it, const Sim *s, const RayHit *r)
{
    if (it == B_LOG) {
        if (r->px != r->x) return (bid_t)state_with(B_LOG, "axis=x");
        if (r->pz != r->z) return (bid_t)state_with(B_LOG, "axis=z");
        return B_LOG;
    }
    if (it == B_FURNACE || it == B_CHEST) {             /* the front looks back at the player */
        fx32 sn = fx_sin(s->pl.yaw), cs = fx_cos(s->pl.yaw);
        fx32 as = sn < 0 ? -sn : sn, ac = cs < 0 ? -cs : cs;
        const char *f = ac >= as ? (cs > 0 ? "facing=north" : "facing=south") : (sn > 0 ? "facing=west" : "facing=east");
        return (bid_t)state_with(it, f);
    }
    return it;
}

static uint32_t do_place(World *w, Sim *s, const SimIn *in)
{
    RayHit r = player_raycast(w, &s->pl);
    Slot *k = &s->inv.s[s->inv.sel % HOTBAR_N];
    item_t it = k->count ? k->item : 0;
    bid_t there, st;
    int base, i;
    if (!r.hit) return eat(s);
    base = state_base(world_get(w, r.x, r.y, r.z));
    if (!in->down && (base == B_TABLE || base == B_CHEST || base == B_FURNACE)) {
        s->open = (uint8_t)(base == B_TABLE ? OPEN_TABLE : base == B_CHEST ? OPEN_CHEST : OPEN_FURNACE);
        s->open_x = r.x; s->open_y = r.y; s->open_z = r.z;
        return base == B_TABLE ? SIM_EV_OPEN_TABLE : base == B_CHEST ? SIM_EV_OPEN_CHEST : SIM_EV_OPEN_FURNACE;
    }
    if (!it) return s->creative ? 0 : SIM_EV_NO_ITEM;
    if (it >= B_COUNT) return eat(s);                   /* tools and plain items place nothing */
    there = world_get(w, r.px, r.py, r.pz);
    if (there != B_AIR && there != B_WATER) return 0;
    if (BLOCKS[it].solid && player_overlaps_block(&s->pl, r.px, r.py, r.pz)) return 0;
    if (r.py < 0 || r.py >= WORLD_H) return 0;
    i = ENT_MAX;
    if (it == B_CHEST || it == B_FURNACE) {
        for (i = 0; i < ENT_MAX && s->ent[i].kind; i++) { }
        if (i == ENT_MAX) return SIM_EV_FULL;
    }
    st = facing_state(it, s, &r);
    if (!world_set(w, r.px, r.py, r.pz, st)) return 0;
    if (i < ENT_MAX) {
        memset(&s->ent[i], 0, sizeof(s->ent[i]));
        s->ent[i].kind = it == B_CHEST ? ENT_CHEST : ENT_FURNACE;
        s->ent[i].x = r.px; s->ent[i].y = (uint8_t)r.py; s->ent[i].z = r.pz;
    }
    s->hash = mix_edit(s->hash, r.px, r.py, r.pz, st);
    if (!s->creative && !--k->count) memset(k, 0, sizeof(*k));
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
static void do_op(Sim *s, const SimIn *in)
{
    Slot *a = sim_slot(s, in->a), *b = sim_slot(s, in->b);
    const ItemInfo *t;
    int n;
    switch (in->op) {
    case OP_CLOSE: s->open = OPEN_NONE; return;
    case OP_EAT: eat(s); return;
    case OP_PICK: {
        item_t it = (item_t)(in->a | (in->b << 8));
        Slot *k = &s->inv.s[s->inv.sel % HOTBAR_N];
        if (!s->creative || !item_info(it)) return;
        k->item = it; k->count = 1; k->used = 0;
        return;
    }
    case OP_DROP:
        if (a) memset(a, 0, sizeof(*a));                /* items have no ground form yet: dropped is gone */
        return;
    }
    if (!a || !b || a == b || !a->count) return;
    if (s->open == OPEN_FURNACE && in->b == SLOT_C + FURN_OUT) return;   /* the output only empties */
    t = item_info(a->item);
    if (!t) return;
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

static uint32_t do_craft(Sim *s, int r)
{
    const Recipe *k;
    Inventory t;
    int i;
    if (s->creative || r < 0 || r >= RECIPE_N) return SIM_EV_CRAFT_FAIL;
    k = &RECIPES[r];
    if ((k->table && !can_reach_table(s)) || !can_craft(&s->inv, r)) return SIM_EV_CRAFT_FAIL;
    t = s->inv;
    for (i = 0; i < 3; i++) if (k->n[i]) inv_take(&t, k->in[i], k->n[i]);
    if (slots_add(t.s, INV_N, k->out, k->nout)) return SIM_EV_FULL;
    s->inv = t;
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
        if (!--fuel->count) memset(fuel, 0, sizeof(*fuel));
    }
    if (!e->burn || !can) { e->cook = 0; return; }
    if (++e->cook < COOK_TICKS) return;
    e->cook = 0;
    if (!--in->count) memset(in, 0, sizeof(*in));
    if (!out->count) { out->item = made; out->used = 0; }
    out->count++;
}

static void body_tick(World *w, Sim *s, uint32_t *ev)
{
    Player *p = &s->pl;
    if (s->creative) return;
    if (p->flying || p->in_water) s->fall_top = p->y;
    else if (p->on_ground) {
        fx32 d = s->fall_top - p->y;
        if (d > FXI(3)) *ev |= hurt(s, fx_floor(d - FXI(3) + FX_ONE - 1));
        s->fall_top = p->y;
    } else if (p->y > s->fall_top) s->fall_top = p->y;

    if (world_get(w, fx_floor(p->x), fx_floor(p->y + EYE_H), fx_floor(p->z)) == B_WATER) {
        if (s->air) s->air--;
        else if (s->ticks % 20 == 0) *ev |= hurt(s, 2);
    } else {
        s->air = AIR_MAX;
    }
    if (!s->health) { respawn(s); *ev |= SIM_EV_DIED; }
}

uint32_t sim_step(World *w, Sim *s, const SimIn *in)
{
    uint32_t ev = 0;
    TickInput t;
    int pitch, i;
    if (!(in->held & SIM_PAUSED) && !sim_ready(w, s)) return SIM_EV_STALL;

    s->pl.yaw = in->yaw;
    pitch = in->pitch;
    if (pitch > PITCH_MAX) pitch = PITCH_MAX;
    if (pitch < -PITCH_MAX) pitch = -PITCH_MAX;
    s->pl.pitch = (int16_t)pitch;
    s->inv.sel = (uint8_t)(in->sel % HOTBAR_N);

    if ((in->press & SIM_FLY) && s->creative) {
        s->pl.flying = !s->pl.flying;
        s->pl.vy = 0;
        ev |= s->pl.flying ? SIM_EV_FLY_ON : SIM_EV_FLY_OFF;
    }
    /* a table, chest or furnace that is gone or out of reach closes its screen */
    if (s->open) {
        int base = state_base(world_get(w, s->open_x, s->open_y, s->open_z));
        int32_t dx = s->open_x - fx_floor(s->pl.x), dy = s->open_y - fx_floor(s->pl.y), dz = s->open_z - fx_floor(s->pl.z);
        int want_b = s->open == OPEN_TABLE ? B_TABLE : s->open == OPEN_CHEST ? B_CHEST : B_FURNACE;
        if (base != want_b || dx * dx + dy * dy + dz * dz > 64) s->open = OPEN_NONE;
    }
    if (in->op) do_op(s, in);
    if (in->craft) ev |= do_craft(s, in->craft - 1);

    if (in->held & SIM_PAUSED) { s->ticks++; return ev; }

    t.fwd = in->fwd; t.strafe = in->strafe; t.jump = in->jump; t.down = in->down;
    player_tick(w, &s->pl, &t);
    if (s->creative) {
        if (want(SIM_BREAK, in, &s->break_wait)) {
            RayHit r = player_raycast(w, &s->pl);
            if (r.hit) ev |= break_block(w, s, r.x, r.y, r.z);
        }
    } else {
        ev |= dig_tick(w, s, in);
    }
    if (want(SIM_PLACE, in, &s->place_wait)) ev |= do_place(w, s, in);
    body_tick(w, s, &ev);
    for (i = 0; i < ENT_MAX; i++) if (s->ent[i].kind == ENT_FURNACE) furnace_tick(&s->ent[i]);

    s->ticks++;
    s->time++;
    s->hash = mix32(mix32(mix32(s->hash, (uint32_t)s->pl.x), (uint32_t)s->pl.y), (uint32_t)s->pl.z);
    return ev;
}

static uint32_t mix_slots(uint32_t h, const Slot *k, int n)
{
    int i;
    for (i = 0; i < n; i++) h = mix32(h, k[i].count ? (uint32_t)k[i].item | ((uint32_t)k[i].count << 16) | ((uint32_t)k[i].used << 24) : 0);
    return h;
}

uint32_t sim_digest(const Sim *s)
{
    uint32_t h = mix32(s->hash, s->ticks);
    int i;
    h = mix32(mix32(mix32(h, (uint32_t)s->pl.vx), (uint32_t)s->pl.vy), (uint32_t)s->pl.vz);
    h = mix32(h, (uint32_t)s->pl.yaw | ((uint32_t)(uint16_t)s->pl.pitch << 16));
    h = mix32(h, (uint32_t)s->pl.on_ground | ((uint32_t)s->pl.in_water << 8) | ((uint32_t)s->pl.flying << 16));
    h = mix32(h, s->inv.sel);
    h = mix_slots(h, s->inv.s, INV_N);
    h = mix32(mix32(mix32(h, s->health | ((uint32_t)s->air << 8)), s->time), s->rng);
    h = mix32(mix32(h, (uint32_t)s->fall_top), s->dig | ((uint32_t)s->digging << 16) | ((uint32_t)s->open << 24));
    for (i = 0; i < ENT_MAX; i++) {
        const BlockEnt *e = &s->ent[i];
        if (!e->kind) continue;
        h = mix32(mix32(mix32(mix32(h, (uint32_t)e->x), e->y | ((uint32_t)e->kind << 8)), (uint32_t)e->z),
                  e->burn | ((uint32_t)e->cook << 16));
        h = mix_slots(h, e->s, CHEST_N);
    }
    return h;
}

/* A short scripted survival run: walking, digging by hand and with tools, placing, crafting,
 * a table and a furnace, eating, and a fall. Same digest on every platform and view radius. */
uint32_t sim_scripted(World *w, const char *record_to)
{
    Recorder rec;
    int recording = 0;
    Sim s;
    SimIn in;
    uint32_t rng = 777;
    int t;
    memset(&in, 0, sizeof(in));
    sim_init(&s, 0);
    world_reset(w, 0x0571E5EEDull, NULL);
    s.pl.x = FXI(8); s.pl.z = FXI(8); s.pl.y = FXI(gen_height(w->seed, 8, 8) + 2);
    s.spawn_x = 8; s.spawn_z = 8; s.spawn_y = gen_height(w->seed, 8, 8) + 1;
    slots_add(s.inv.s, INV_N, B_LOG, 8);
    slots_add(s.inv.s, INV_N, B_COBBLE, 12);
    slots_add(s.inv.s, INV_N, I_COAL, 3);
    slots_add(s.inv.s, INV_N, B_IRON_ORE, 2);
    slots_add(s.inv.s, INV_N, I_APPLE, 2);
    s.health = 14;
    if (record_to) recording = rec_start(&rec, record_to, w->seed, GEN_VERSION, &s);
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
                for (i = HOTBAR_N; i < INV_N; i++) if (s.inv.s[i].item == I_APPLE) { in.op = OP_MOVE; in.a = (uint8_t)i; in.b = 5; }
            }
            if (t == 621) {
                int i;
                for (i = HOTBAR_N; i < INV_N; i++) if (s.inv.s[i].item == B_TABLE) { in.op = OP_MOVE; in.a = (uint8_t)i; in.b = 6; }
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
                for (i = 0; i < INV_N; i++) if (s.inv.s[i].item == I_WOOD_PICK) { in.op = OP_MOVE; in.a = (uint8_t)i; in.b = 0; }
            }
        }
        world_set_center(w, floor_shift(fx_floor(s.pl.x), 4), floor_shift(fx_floor(s.pl.z), 4));
        while (world_stream(w, 1)) { }
        if (!(sim_step(w, &s, &in) & SIM_EV_STALL) && recording) rec_tick(&rec, &in);
    }
    if (recording) rec_finish(&rec, &s);
    return sim_digest(&s);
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

void sim_pack(const Sim *s, uint8_t *o)
{
    const Player *p = &s->pl;
    int i;
    ow_w32(o, (uint32_t)p->x); ow_w32(o + 4, (uint32_t)p->y); ow_w32(o + 8, (uint32_t)p->z);
    ow_w32(o + 12, (uint32_t)p->vx); ow_w32(o + 16, (uint32_t)p->vy); ow_w32(o + 20, (uint32_t)p->vz);
    ow_w16(o + 24, p->yaw); ow_w16(o + 26, (uint16_t)p->pitch);
    o[28] = (uint8_t)(p->on_ground | (p->in_water << 1) | (p->flying << 2));
    o = put_slots(o + 29, s->inv.s, INV_N);
    *o++ = s->inv.sel;
    o[0] = s->creative; o[1] = (uint8_t)s->break_wait; o[2] = (uint8_t)s->place_wait; o[3] = s->health;
    ow_w16(o + 4, s->air); o[6] = s->open; o[7] = s->digging;
    ow_w32(o + 8, s->ticks); ow_w32(o + 12, s->time); ow_w32(o + 16, s->hash); ow_w32(o + 20, s->rng);
    ow_w32(o + 24, (uint32_t)s->fall_top);
    ow_w32(o + 28, (uint32_t)s->spawn_x); ow_w32(o + 32, (uint32_t)s->spawn_y); ow_w32(o + 36, (uint32_t)s->spawn_z);
    ow_w32(o + 40, (uint32_t)s->dig_x); ow_w32(o + 44, (uint32_t)s->dig_y); ow_w32(o + 48, (uint32_t)s->dig_z);
    ow_w16(o + 52, s->dig); ow_w16(o + 54, s->dig_need);
    ow_w32(o + 56, (uint32_t)s->open_x); ow_w32(o + 60, (uint32_t)s->open_y); ow_w32(o + 64, (uint32_t)s->open_z);
    o += 68;
    for (i = 0; i < ENT_MAX; i++) {
        const BlockEnt *e = &s->ent[i];
        ow_w32(o, (uint32_t)e->x); ow_w32(o + 4, (uint32_t)e->z); o[8] = e->y; o[9] = e->kind;
        ow_w16(o + 10, e->burn); ow_w16(o + 12, e->burn_max); ow_w16(o + 14, e->cook);
        o = put_slots(o + 16, e->s, CHEST_N);
    }
}

void sim_unpack(Sim *s, const uint8_t *o)
{
    Player *p = &s->pl;
    int i;
    memset(s, 0, sizeof(*s));
    p->x = (fx32)ow_r32(o); p->y = (fx32)ow_r32(o + 4); p->z = (fx32)ow_r32(o + 8);
    p->vx = (fx32)ow_r32(o + 12); p->vy = (fx32)ow_r32(o + 16); p->vz = (fx32)ow_r32(o + 20);
    p->yaw = (uint16_t)ow_r16(o + 24); p->pitch = (int16_t)ow_r16(o + 26);
    p->on_ground = o[28] & 1; p->in_water = (o[28] >> 1) & 1; p->flying = (o[28] >> 2) & 1;
    o = get_slots(o + 29, s->inv.s, INV_N);
    s->inv.sel = *o++;
    s->creative = o[0]; s->break_wait = (int8_t)o[1]; s->place_wait = (int8_t)o[2]; s->health = o[3];
    s->air = (uint16_t)ow_r16(o + 4); s->open = o[6]; s->digging = o[7];
    s->ticks = ow_r32(o + 8); s->time = ow_r32(o + 12); s->hash = ow_r32(o + 16); s->rng = ow_r32(o + 20);
    s->fall_top = (fx32)ow_r32(o + 24);
    s->spawn_x = (int32_t)ow_r32(o + 28); s->spawn_y = (int32_t)ow_r32(o + 32); s->spawn_z = (int32_t)ow_r32(o + 36);
    s->dig_x = (int32_t)ow_r32(o + 40); s->dig_y = (int32_t)ow_r32(o + 44); s->dig_z = (int32_t)ow_r32(o + 48);
    s->dig = (uint16_t)ow_r16(o + 52); s->dig_need = (uint16_t)ow_r16(o + 54);
    s->open_x = (int32_t)ow_r32(o + 56); s->open_y = (int32_t)ow_r32(o + 60); s->open_z = (int32_t)ow_r32(o + 64);
    o += 68;
    for (i = 0; i < ENT_MAX; i++) {
        BlockEnt *e = &s->ent[i];
        e->x = (int32_t)ow_r32(o); e->z = (int32_t)ow_r32(o + 4); e->y = o[8]; e->kind = o[9];
        e->burn = (uint16_t)ow_r16(o + 10); e->burn_max = (uint16_t)ow_r16(o + 12); e->cook = (uint16_t)ow_r16(o + 14);
        o = get_slots(o + 16, e->s, CHEST_N);
    }
}
