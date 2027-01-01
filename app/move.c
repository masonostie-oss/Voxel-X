/* 1.9.8: things that move (move.h). SPDX-License-Identifier: MIT */
#include "move.h"
#include <string.h>

/* ---------------------------------------------------------------- moving pictures */
const Flow FLOWS[FLOW_KINDS] = { { T_WATER, 32, 180 }, { T_LAVA, 32, 240 }, { T_FIRE, 8, 90 }, { T_PORTAL, 16, 130 }, { T_FURNACE_LIT, 8, 120 },
                               { T_WATER_FLOW, 16, 110 }, { T_LAVA_FLOW, 16, 330 } };

int flow_step(int kind, uint32_t ms) { return (int)(ms / (uint32_t)FLOWS[kind].ms % (uint32_t)FLOWS[kind].steps); }

int flow_from(int kind, int step, int n, int x, int y)
{
    /* places across the picture in 1/4096 of it, a turn of the sine being 65536: u * 16 is once across */
    int u = (2 * x + 1) * 2048 / n, v = (2 * y + 1) * 2048 / n, t = step * (65536 / FLOWS[kind].steps), du = 0, dv = 0, sx, sy;
#define WAVE(a) fx_sin((uint16_t)(a))
    switch (kind) {
    case FLOW_WATER:                      /* a lake at rest: each row leans a dot or so one way and back, in its own time */
        du = WAVE(v * 16 + t) * 280 / 4096;
        dv = WAVE(u * 16 + t) * 150 / 4096;
        break;
    case FLOW_LAVA:                       /* the same, thicker */
        du = WAVE(v * 16 + t) * 260 / 4096;
        dv = WAVE(u * 16 + t) * 260 / 4096;
        break;
    case FLOW_WATER_RUN:                  /* waves that run along, swaying: down a waterfall's side */
        du = WAVE(v * 16 + t) * 340 / 4096;
        dv = WAVE(u * 16 + t) * 200 / 4096 - step * 256;
        break;
    case FLOW_LAVA_RUN:                   /* slow, heavy folds */
        du = WAVE(v * 16 + t) * 420 / 4096 + WAVE(v * 32 - t) * 130 / 4096;
        dv = WAVE(u * 16 - t) * 300 / 4096 - step * 256;
        break;
    case FLOW_PORTAL:                     /* rising, and winding about itself */
        du = WAVE(v * 16 + t) * 560 / 4096;
        dv = WAVE(u * 32 + t) * 240 / 4096 + step * 256;
        break;
    case FLOW_FURNACE: {                  /* the fire licks about inside the mouth, the rest of the front stays put */
        enum { L = 4 * 256, R = 12 * 256 - 1, T = 8 * 256, B = 14 * 256 - 1 };
        if (u < L || u > R || v < T || v > B) break;
        du = WAVE(v * 40 + t) * 420 / 4096;
        dv = WAVE(u * 48 - t) * 380 / 4096;
        if (u + du < L || u + du > R) du = -du;
        if (v + dv < T || v + dv > B) dv = -dv;
    } break;
    default: {                            /* fire: each tongue grows and sinks in its own time, and its tip leans about */
        static const uint8_t WHEN[8] = { 0, 5, 2, 7, 3, 6, 1, 4 };
        int up = 4096 - v, lean = up * up / 4096, tall;
        du = WAVE(t + v * 12) * 420 / 4096 * lean / 4096;
        u += du;
        if (u < 0 || u > 4095) return -1;
        tall = 4096 + WAVE(t + WHEN[u >> 9] * 8192) * 900 / 4096;      /* how far up the picture this row looks */
        v = 4096 - up * tall / 4096;
        if (v < 0) return -1;
        if (v > 4095) v = 4095;
        return (v * n >> 12) * n + (u * n >> 12);
    }
    }
#undef WAVE
    sx = ((u + du) & 4095) * n >> 12;
    sy = ((v + dv) & 4095) * n >> 12;
    return sy * n + sx;
}

void flow_pixels(int kind, int step, const uint16_t still[256], uint16_t out[256])
{
    int x, y;
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        int k = flow_from(kind, step, 16, x, y);
        out[y * 16 + x] = k < 0 ? 0 : still[k];
    }
}

/* ---------------------------------------------------------------- doors and lids */
#define SWING_TIME 200                    /* ms: a door, trapdoor or gate */
#define LID_UP     240
#define LID_DOWN   200
#define LID_TURN   13600                  /* a lid opens this far, 65536 a turn (75 degrees) */
enum { MV_NONE, MV_DOOR, MV_TRAP, MV_GATE, MV_LID };
enum { MV_WAIT, MV_GO, MV_STAY };         /* its section's mesh still shows it; moving; a lid that stays up */
typedef struct {
    uint8_t kind, state, cells, open;     /* open: which way it goes */
    int32_t x, y, z;                      /* the lower half of a door */
    bid_t id[2];                          /* the block (and a door's upper half) once it has changed */
    int from, ms;                         /* 0 shut .. 4096 open: where it started, and how long ago */
} Mover;
static Mover mv[MOVE_MOST];

void move_reset(void) { memset(mv, 0, sizeof(mv)); }
int move_count(void) { int i, n = 0; for (i = 0; i < MOVE_MOST; i++) n += mv[i].kind != MV_NONE; return n; }

static int mv_len(const Mover *m) { return m->kind != MV_LID ? SWING_TIME : m->open ? LID_UP : LID_DOWN; }
static int mv_at(const Mover *m)          /* how far open now */
{
    int to = m->open ? 4096 : 0, t;
    if (m->state == MV_WAIT) return m->from;
    if (m->state == MV_STAY || m->ms >= mv_len(m)) return to;
    t = m->ms * 4096 / mv_len(m);
    t = fx_mul(fx_mul(t, t), 3 * 4096 - 2 * t);          /* starts and ends gently */
    return m->from + (int)((int32_t)(to - m->from) * t / 4096);
}

static void mv_leave(World *w, const Mover *m, int on)
{
    int k;
    for (k = 0; k < m->cells; k++) world_leave_out(w, m->x, m->y + k, m->z, on);
}
static int mv_clean(const World *w, const Mover *m)
{
    return world_mesh_clean(w, m->x, m->y, m->z) && (m->cells < 2 || world_mesh_clean(w, m->x, m->y + 1, m->z));
}

static void mv_start(World *w, const Sim *s, int kind, int open, int32_t x, int32_t y, int32_t z)
{
    int i, free_at = -1, k, cells = kind == MV_DOOR ? 2 : 1, far = w->lean_mesh ? 20 : 48;
    int64_t dx = (int64_t)x - fx_floor(YOU_IN(s).pl.x), dy = (int64_t)y - fx_floor(YOU_IN(s).pl.y), dz = (int64_t)z - fx_floor(YOU_IN(s).pl.z);
    Mover *m;
    for (i = 0; i < MOVE_MOST; i++) {
        if (mv[i].kind && mv[i].x == x && mv[i].y == y && mv[i].z == z) break;
        if (!mv[i].kind && free_at < 0) free_at = i;
    }
    if (i < MOVE_MOST) {                  /* moving already: it turns back from where it is */
        m = &mv[i];
        if (m->open != open) {
            m->from = mv_at(m);
            m->ms = 0;
            m->open = (uint8_t)open;
            if (m->state == MV_STAY) m->state = MV_GO;
        }
    } else {
        if (free_at < 0 || dx * dx + dy * dy + dz * dz > far * far || w->out_n + cells > MESH_OUT) return;
        m = &mv[free_at];
        memset(m, 0, sizeof(*m));
        m->kind = (uint8_t)kind; m->state = MV_WAIT; m->cells = (uint8_t)cells; m->open = (uint8_t)open;
        m->x = x; m->y = y; m->z = z;
        m->from = open ? 0 : 4096;
        mv_leave(w, m, 1);
        if (kind == MV_LID) world_remesh(w, x, y, z);   /* a door's own change does this */
    }
    for (k = 0; k < cells; k++) m->id[k] = world_get(w, x, y + k, z);
}

static int is_open(bid_t id) { const char *p = BLOCKS[id].props; return p && strstr(p, "open=true") != NULL; }

static void lid(World *w, const Sim *s, int32_t x, int32_t y, int32_t z, int open)
{
    if (state_base(world_get(w, x, y, z)) != B_CHEST) return;
    if (open && BLOCKS[world_get(w, x, y + 1, z)].opaque) return;    /* no room above for a lid */
    mv_start(w, s, MV_LID, open, x, y, z);
}

void move_sounds(World *w, const Sim *s)
{
    int i;
    for (i = 0; i < s->snd_n; i++) {
        const SoundEv *e = &s->snd[i];
        if (e->id == SND_DOOR) {
            bid_t id = world_get(w, e->x, e->y, e->z);
            int b = state_base(id), y = e->y;
            if (IS_DOOR(b)) {
                const char *p = BLOCKS[id].props;
                if (p && strstr(p, "half=upper")) y--;
                if (state_base(world_get(w, e->x, y, e->z)) == b && state_base(world_get(w, e->x, y + 1, e->z)) == b)
                    mv_start(w, s, MV_DOOR, is_open(id), e->x, y, e->z);
            } else if (IS_TRAPDOOR(b)) mv_start(w, s, MV_TRAP, is_open(id), e->x, y, e->z);
            else if (IS_GATE(b)) mv_start(w, s, MV_GATE, is_open(id), e->x, y, e->z);
        } else if (e->id == SND_CHEST) {
            static const int8_t DX[5] = { 0, -1, 1, 0, 0 }, DZ[5] = { 0, 0, 0, -1, 1 };
            int d = chest_pair(w, e->x, e->y, e->z);
            lid(w, s, e->x, e->y, e->z, !e->arg);
            if (d) lid(w, s, e->x + DX[d], e->y, e->z + DZ[d], !e->arg);   /* a large chest: both halves */
        }
    }
}

void move_frame(World *w, const Sim *s, int ms)
{
    int i, k;
    for (i = 0; i < MOVE_MOST; i++) {
        Mover *m = &mv[i];
        int same = 1;
        if (!m->kind) continue;
        for (k = 0; k < m->cells; k++) same &= world_get(w, m->x, m->y + k, m->z) == m->id[k];
        if (!same) {                      /* broken, changed or out of sight: its own change makes the mesh again */
            mv_leave(w, m, 0);
            m->kind = MV_NONE;
            continue;
        }
        if (m->kind == MV_LID && m->open && YOU_IN(s).open != OPEN_CHEST) {   /* shut without a sound (another world's save) */
            m->from = mv_at(m); m->ms = 0; m->open = 0;
            if (m->state == MV_STAY) m->state = MV_GO;
        }
        if (m->state == MV_WAIT) {        /* the mesh that showed it as it was has gone: it's ours to draw */
            if (mv_clean(w, m)) m->state = MV_GO;
            continue;
        }
        if (m->state == MV_GO) m->ms += ms;
        if (m->state == MV_GO && m->ms >= mv_len(m)) {
            if (m->kind == MV_LID && m->open) m->state = MV_STAY;
            else if (mv_clean(w, m)) {    /* a mesh that waits to be made again is made without it: drawn here until then */
                mv_leave(w, m, 0);
                for (k = 0; k < m->cells; k++) mesh_put_back(w, m->x, m->y + k, m->z);
                m->kind = MV_NONE;
            }
        }
    }
}

int move_lid_opening(void)
{
    int i;
    for (i = 0; i < MOVE_MOST; i++) if (mv[i].kind == MV_LID && mv[i].open && mv[i].state != MV_STAY) return 1;
    return 0;
}

typedef struct {                          /* where a box is drawn: turned about a line along axis (0 x, 1 y, 2 z) */
    fx32 org[3];                          /* its block's corner from the eye */
    int axis; fx32 at[2];                 /* the line's place on the next two axes, 1/4096 blocks */
    fx32 sn, cs;
} Turn;
typedef struct { MoveQuad *q; int n, most; } Out;

/* a face whose corners (1/16 blocks) and dots are known */
static void put_quad(Out *o, const Turn *t, int f, int pos[4][3], uint8_t uv[4][2], int tex, uint8_t light, int dim)
{
    int i, k;
    MoveQuad *m;
    if (o->n >= o->most) return;
    m = &o->q[o->n++];
    memcpy(m->uv, uv, sizeof(m->uv));
    for (i = 0; i < 4; i++) {
        fx32 p[3];
        for (k = 0; k < 3; k++) p[k] = pos[i][k] * 256;
        if (t->sn || t->cs != FX_ONE) {
            int a = (t->axis + 1) % 3, b = (t->axis + 2) % 3;
            fx32 ra = p[a] - t->at[0], rb = p[b] - t->at[1];
            p[a] = t->at[0] + fx_mul(ra, t->cs) - fx_mul(rb, t->sn);
            p[b] = t->at[1] + fx_mul(ra, t->sn) + fx_mul(rb, t->cs);
        }
        for (k = 0; k < 3; k++) m->q[i][k] = t->org[k] + p[k];
    }
    m->tex = (uint16_t)tex; m->light = light; m->face = (uint8_t)f; m->dim = (uint8_t)dim;
}

static void put_face(Out *o, const Turn *t, int f, const int lo[3], const int hi[3], int mirror, int tex, uint8_t light, int dim)
{
    int pos[4][3];
    uint8_t uv[4][2];
    box_face(f, lo, hi, mirror, pos, uv);
    put_quad(o, t, f, pos, uv, tex, light, dim);
}

static void turn_set(Turn *t, int angle) { t->sn = fx_sin((uint16_t)angle); t->cs = fx_cos((uint16_t)angle); if (!(angle & 65535)) t->sn = 0, t->cs = FX_ONE; }

/* a leaf as it will stand (box), and as it stood before (was), in quarter blocks: turned away from its end, left of a
 * quarter turn, about the corner the two share */
static void leaf_turn(Turn *t, int axis, const uint8_t box[6], const uint8_t was[6], int left)
{
    int a = (axis + 1) % 3, b = (axis + 2) % 3, k, c[2], d[2], sum_a, sum_b;
    t->axis = axis;
    for (k = 0; k < 2; k++) {
        int x = k ? b : a, lo = box[x] > was[x] ? box[x] : was[x], hi = box[3 + x] < was[3 + x] ? box[3 + x] : was[3 + x];
        t->at[k] = (lo + hi) * 512;
        c[k] = (box[x] + box[3 + x]) * 512 - t->at[k];
        d[k] = (was[x] + was[3 + x]) * 512 - t->at[k];
    }
    sum_a = -c[1] * d[0] + c[0] * d[1] >= 0;         /* turned forward a quarter, (-c1, c0): does it point where it was? */
    sum_b = left * 4;                                 /* 4096 of a quarter turn: 16384 of 65536 */
    turn_set(t, sum_a ? sum_b : -sum_b);
}

static void put_box(Out *o, const Turn *t, const uint8_t b[6], const BlockInfo *bi, int mirror, uint8_t light)
{
    int lo[3], hi[3], k, f;
    for (k = 0; k < 3; k++) { lo[k] = b[k] * 4; hi[k] = b[3 + k] * 4; }
    for (f = 0; f < 6; f++) put_face(o, t, f, lo, hi, mirror, bi->tex[f], light, 16);
}

static int facing_of(bid_t id)            /* south, north, east, west: the order of the state tables in core/blocks.c */
{
    const char *p = BLOCKS[id].props ? strstr(BLOCKS[id].props, "facing=") : NULL;
    return !p ? 0 : p[7] == 'n' ? 1 : p[7] == 'e' ? 2 : p[7] == 'w' ? 3 : 0;
}

static void put_swing(Out *o, Turn *t, const World *w, const Mover *m)
{
    static const uint8_t SHUT[4] = { SHAPE_PANEL_Z0, SHAPE_PANEL_Z3, SHAPE_PANEL_X0, SHAPE_PANEL_X3 };
    static const uint8_t OPEN[4] = { SHAPE_PANEL_X0, SHAPE_PANEL_X3, SHAPE_PANEL_Z3, SHAPE_PANEL_Z0 };
    static const uint8_t SWUNG[4] = { SHAPE_GATE_OPEN_S, SHAPE_GATE_OPEN_N, SHAPE_GATE_OPEN_E, SHAPE_GATE_OPEN_W };
    /* a shut gate's leaves, whole, and as the mesh draws them: a stile and two rails each */
    static const uint8_t LEAF[2][2][6] = { { { 0, 1, 1, 2, 4, 3 }, { 2, 1, 1, 4, 4, 3 } }, { { 1, 1, 0, 3, 4, 2 }, { 1, 1, 2, 3, 4, 4 } } };
    static const uint8_t PART[2][2][3][6] = {
        { { { 0, 1, 1, 1, 4, 3 }, { 1, 1, 1, 2, 2, 3 }, { 1, 3, 1, 2, 4, 3 } }, { { 3, 1, 1, 4, 4, 3 }, { 2, 1, 1, 3, 2, 3 }, { 2, 3, 1, 3, 4, 3 } } },
        { { { 1, 1, 0, 3, 4, 1 }, { 1, 1, 1, 3, 2, 2 }, { 1, 3, 1, 3, 4, 2 } }, { { 1, 1, 3, 3, 4, 4 }, { 1, 1, 2, 3, 2, 3 }, { 1, 3, 2, 3, 4, 3 } } } };
    int at = mv_at(m), left = m->open ? 4096 - at : at, f = facing_of(m->id[0]), k, j;
    for (k = 0; k < m->cells; k++) {
        const BlockInfo *bi = &BLOCKS[m->id[k]];
        uint8_t l = mesh_light(w, world_light(w, m->x, m->y + k, m->z));
        if (k) t->org[1] += FX_ONE;
        if (m->kind == MV_DOOR) {
            leaf_turn(t, 1, SHAPES[bi->shape].box[0], SHAPES[m->open ? SHUT[f] : OPEN[f]].box[0], left);
            put_box(o, t, SHAPES[bi->shape].box[0], bi, door_mirrored(m->id[k]), l);
        } else if (m->kind == MV_TRAP) {
            leaf_turn(t, f < 2 ? 0 : 2, SHAPES[bi->shape].box[0], SHAPES[m->open ? SHAPE_PLATE : SHUT[f]].box[0], left);
            put_box(o, t, SHAPES[bi->shape].box[0], bi, 0, l);
        } else for (j = 0; j < 2; j++) {
            const Shape *op = &SHAPES[SWUNG[f]];
            const uint8_t *shut = LEAF[f >= 2][j];
            int i;
            leaf_turn(t, 1, m->open ? op->box[j] : shut, m->open ? shut : op->box[j], left);
            if (m->open) put_box(o, t, op->box[j], bi, 0, l);
            else for (i = 0; i < 3; i++) put_box(o, t, PART[f >= 2][j][i], bi, 0, l);
        }
    }
}

/* 2.0: a face of a box of a chest, in the parts a large one has (core/mesh.c) */
static void put_part(Out *o, const Turn *t, int f, const int lo[3], const int hi[3], int join, int tex, uint8_t light, int dim)
{
    int pos[4][3], k;
    uint8_t uv[4][2];
    for (k = 0; k < 2; k++) if (chest_part(f, lo, hi, join, k, pos, uv)) put_quad(o, t, f, pos, uv, tex, light, dim);
}

static void put_chest(Out *o, Turn *t, const World *w, const Mover *m)
{
    const BlockInfo *bi = &BLOCKS[m->id[0]];
    uint8_t l = mesh_light(w, world_light(w, m->x, m->y, m->z)), up = mesh_light(w, world_light(w, m->x, m->y + 1, m->z)), b[6], uv[4][2];
    int lo[3], hi[3], in[6], lo2[3], hi2[3], pos[4][3], front = 4, f, k, side, join = chest_pair(w, m->x, m->y, m->z);
    if (BLOCKS[m->id[0]].emit) l = up = (uint8_t)(l | BLOCKS[m->id[0]].emit);
    chest_box(join, b);
    for (k = 0; k < 3; k++) { lo[k] = b[k]; hi[k] = b[3 + k]; }
    for (k = 0; k < 6; k++) in[k] = b[k] == 0 || b[k] == 16 ? b[k] : k < 3 ? b[k] + 1 : b[k] - 1;   /* inside its walls, a dot thick; open to its other half */
    in[1] = 2;
    hi[1] = CHEST_LID;
    for (f = 0; f < 6; f++) if (bi->tex[f] == T_CHEST_FRONT) front = f;
    t->sn = 0; t->cs = FX_ONE;
    for (f = 0; f < 6; f++) if (f != 2 && (f != 3 || !BLOCKS[world_get(w, m->x, m->y - 1, m->z)].opaque))
        put_part(o, t, f, lo, hi, join, f == 3 ? T_CHEST_TOP : T_CHEST_SIDE, l, 16);
    for (side = 0; side < 6; side++) {                              /* each wall: its rim, and its inside */
        int a = side >> 1;
        if (a == 1) continue;
        for (k = 0; k < 3; k++) { lo2[k] = lo[k]; hi2[k] = hi[k]; }
        if (a == 2) { lo2[0] = in[0]; hi2[0] = in[3]; }             /* the other two walls have the corners */
        if (side & 1) hi2[a] = in[a]; else lo2[a] = in[3 + a];
        if (lo2[a] >= hi2[a]) continue;                              /* no wall between the two halves */
        put_part(o, t, 2, lo2, hi2, join, T_CHEST_TOP, l, 16);
        lo2[1] = in[1];
        if (a == 0) { lo2[2] = in[2]; hi2[2] = in[5]; }
        if (join && a == (join <= CHEST_PAIR_EAST ? 0 : 2)) put_face(o, t, side ^ 1, lo2, hi2, 0, T_CHEST_TOP, l, 9);   /* the far end looks at the other half */
        else put_part(o, t, side ^ 1, lo2, hi2, join, T_CHEST_TOP, l, 9);
    }
    for (k = 0; k < 3; k++) { lo2[k] = in[k]; hi2[k] = in[3 + k]; }
    lo2[1] = 0; hi2[1] = 2;
    put_part(o, t, 2, lo2, hi2, join, T_CHEST_TOP, l, 6);            /* the bottom, in the dark */
    /* the lid, turned about its back lower edge: axis (z, x) for a front along x, (x: y, z) for one along z */
    lo[1] = CHEST_LID; hi[1] = b[4];
    {
        int back = front == 0 || front == 4 ? lo[front >> 1] : hi[front >> 1], a = mv_at(m) * LID_TURN / 4096;
        if (front < 2) {                                             /* about z: the next two axes are x, y */
            t->axis = 2; t->at[0] = back * 256; t->at[1] = CHEST_LID * 256;
            turn_set(t, front == 0 ? a : -a);
        } else {                                                     /* about x: y, z */
            t->axis = 0; t->at[0] = CHEST_LID * 256; t->at[1] = back * 256;
            turn_set(t, front == 4 ? -a : a);
        }
    }
    for (f = 0; f < 6; f++) {
        put_part(o, t, f, lo, hi, join, f == 2 || f == 3 ? T_CHEST_TOP : T_CHEST_SIDE, f == 2 ? up : l, f == 3 ? 10 : 16);
        if ((f == front || !w->lean_mesh) && chest_latch(f, front, join, pos, uv)) put_quad(o, t, f, pos, uv, T_CHEST_FRONT, l, 16);
    }
}

int move_quads(const Scene *s, const Frustum *view, int most, MoveQuad out[])
{
    Out o;
    int i;
    o.q = out; o.n = 0; o.most = most < MOVE_QUADS ? most : MOVE_QUADS;
    if (!s->w || s->w->out_n == 0) return 0;
    for (i = 0; i < MOVE_MOST; i++) {
        const Mover *m = &mv[i];
        Turn t;
        if (!m->kind || m->state == MV_WAIT) continue;
        if (!world_point_seen(s->w, m->x, m->y, m->z) && (m->cells < 2 || !world_point_seen(s->w, m->x, m->y + 1, m->z))) continue;
        t.org[0] = FXI(m->x) - s->ex; t.org[1] = FXI(m->y) - s->ey; t.org[2] = FXI(m->z) - s->ez;
        if (view && !view_in(view, t.org[0] + 2048, t.org[1] + 2048 * m->cells, t.org[2] + 2048, FXI(2))) continue;
        if (m->kind == MV_LID) put_chest(&o, &t, s->w, m);
        else put_swing(&o, &t, s->w, m);
    }
    return o.n;
}

/* ---------------------------------------------------------------- the hand */
/* The bow's own picture has its wood at the lower right and its string at the upper left; held.c turns the wood ahead, so
 * the arrow points at what you aim at. The string's texels (the pale ones on the line between the tips, not wood)
 * are taken out, and a bent string, an arrow and its head drawn in their place */
void bow_pixels(const uint16_t still[256], int step, uint16_t out[256])
{
    static const int8_t END[2][2] = { { 12, 2 }, { 2, 12 } };
    const uint16_t string = 0x8000 | 27 << 10 | 27 << 5 | 27, shaft = 0x8000 | 8 << 10 | 14 << 5 | 19, head = 0x8000 | 25 << 10 | 24 << 5 | 24;
    uint16_t px[256];
    int i, k, at = 7 - 1 - step;                    /* where the string is held: 5, 4, 3 along the diagonal */
    memcpy(px, still, sizeof(px));
    if (step > 0) {
        for (i = 3; i <= 11; i++) {
            uint16_t c = still[(14 - i) * 16 + i];
            if ((c & 0x8000) && (c & 31) > 18 && (c >> 10 & 31) > 18) px[(14 - i) * 16 + i] = 0;
        }
        for (k = 0; k < 2; k++) {
            int x0 = END[k][0], y0 = END[k][1], dx = at - x0, dy = at - y0, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, n = ax > ay ? ax : ay;
            for (i = 0; i <= n; i++) {
                int x = x0 + (dx * i * 2 + (dx > 0 ? n : -n)) / (2 * n), y = y0 + (dy * i * 2 + (dy > 0 ? n : -n)) / (2 * n);
                if (!(px[y * 16 + x] & 0x8000)) px[y * 16 + x] = string;
            }
        }
        for (i = at; i <= at + 8; i++) px[i * 17] = i == at + 8 ? head : shaft;
        px[(at + 7) * 16 + at + 8] = px[(at + 8) * 16 + at + 7] = head;
    }
    for (i = 0; i < 256; i++) out[i] = px[i];
}

#define DOWN_MS 110                       /* what it held goes down, */
#define UP_MS   130                       /* and the new thing comes up */
#define EAT_MS  420
#define LAND_MS 260
#define READY_MS 1500                     /* a bow stays drawn this long after it's ready again */
static struct {
    item_t show, last, food;              /* what the hand shows; the held thing a tick ago; what is being eaten */
    uint8_t show_worn, was_ground, wait;
    int down, eat_ms, land_ms, land, ready_ms, moves, arrows;
    fx32 vy;
} hv;

void hand_reset(void) { memset(&hv, 0, sizeof(hv)); hv.was_ground = 1; }

void hand_tick(const World *w, const Sim *s, int fx)
{
    int i;
    const ItemInfo *ii = item_info(hv.last);
    for (i = 0; i < s->snd_n; i++) if (s->snd[i].id == SND_EAT && ii && ii->food) {
        hv.food = hv.last;
        hv.eat_ms = EAT_MS;
        fx_crumbs(w, s, hv.food, fx);
    }
    if (YOU_IN(s).pl.on_ground && !hv.was_ground && hv.vy < -1200 && !YOU_IN(s).pl.in_water && !YOU_IN(s).riding) {
        hv.land = -hv.vy / 7 > 900 ? 900 : -hv.vy / 7;   /* a jump's end 0.06 of a block, a long fall 0.22 at most */
        hv.land_ms = LAND_MS;
    }
    hv.was_ground = YOU_IN(s).pl.on_ground; hv.vy = YOU_IN(s).pl.vy;
    hv.last = sim_held(&YOU_IN(s));
    if (hv.last == I_BOW) {
        hv.arrows = s->creative || inv_count(&YOU_IN(s).inv, I_ARROW) > 0;
        if (YOU_IN(s).bow_wait) hv.ready_ms = READY_MS;
        hv.wait = YOU_IN(s).bow_wait;
    } else hv.ready_ms = hv.wait = 0;
}

void hand_frame(const Sim *s, int ms, int moves)
{
    const Slot *k = &YOU_IN(s).inv.s[YOU_IN(s).inv.sel % HOTBAR_N];
    item_t now = sim_held(&YOU_IN(s));
    hv.moves = moves;
    if (hv.eat_ms > 0) { hv.eat_ms -= ms; if (moves && hv.eat_ms > 0) now = hv.food; }
    if (hv.land_ms > 0) hv.land_ms -= ms;
    if (hv.ready_ms > 0 && !YOU_IN(s).bow_wait) hv.ready_ms -= ms;
    if (!moves) { hv.show = now; hv.down = 0; }
    else if (hv.show != now) {
        hv.down += ms * 4096 / DOWN_MS;
        if (hv.down >= 4096 || (hv.eat_ms > 0 && now == hv.food)) { if (hv.down > 4096) hv.down = 4096; hv.show = now; }
    } else if (hv.down > 0) { hv.down -= ms * 4096 / UP_MS; if (hv.down < 0) hv.down = 0; }
    if (hv.show == sim_held(&YOU_IN(s))) hv.show_worn = (uint8_t)(hv.show && SLOT_WORN(k));
}

static int bow_now(void)                  /* right after a shot the string is slack, then it's drawn again, and let down later */
{
    if (hv.show != I_BOW || hv.show_worn) return 0;
    if (!hv.arrows || hv.ready_ms <= 0) return 1;
    if (hv.wait) return hv.wait > 12 ? 1 : hv.wait > 8 ? 2 : hv.wait > 4 ? 3 : 4;
    return hv.ready_ms < 100 ? 2 : hv.ready_ms < 200 ? 3 : 4;
}

void hand_scene(Scene *s)
{
    s->held = hv.show;
    s->held_worn = hv.show_worn;
    s->pull = bow_now();
    if (s->pull > 1) { s->hand[0] -= 300 + s->pull * 100; s->hand[1] += 300 + s->pull * 100; }   /* a drawn bow is raised */
    if (!hv.moves) return;
    s->hand[1] -= hv.down * 5 / 8;
    if (hv.eat_ms > 0) {                  /* up to the mouth, with a few bites */
        int p = (EAT_MS - hv.eat_ms) * 4096 / EAT_MS, e = p * 4 < 4096 ? p * 4 : (4096 - p) * 4 < 4096 ? (4096 - p) * 4 : 4096;
        s->hand[0] -= e * 1700 / 4096;
        s->hand[1] += e * (900 + fx_sin((uint16_t)(p * 64)) / 16) / 4096;
    }
    if (hv.land_ms > 0) s->ey -= fx_mul(hv.land, fx_sin((uint16_t)((LAND_MS - hv.land_ms) * 32768 / LAND_MS)));
}
