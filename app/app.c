/* Menus, HUD, game loop and world management. SPDX-License-Identifier: MIT */
#include "app.h"
#include "font.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0777)
#endif

#define TITLE "OSTIECRAFT"
#define VERSION "0.2"

enum { ST_TITLE, ST_PLAY, ST_NEW, ST_WORLDS, ST_IMPORT, ST_SETTINGS, ST_MESSAGE,
       ST_LOADING, ST_GAME, ST_PAUSE, ST_CRAFT };

#define MAX_ENTRIES 96
typedef struct { char name[64]; uint8_t is_world, creative; } Entry;

static struct {
    Platform p;
    World w;
    Save save;
    Sim sim;                          /* the game state: player, inventory, tick counters */
    Recorder rec;
    int recording;
    uint8_t latch;                    /* SIM_* presses waiting for the next tick */
    int state, settings_back, msg_back;
    int frame, ms_total;
    int dirty, shown_state;           /* which canvases changed this frame */
    int readonly;                     /* world holds data from a newer build: never overwrite it */
    uint32_t seen_damaged;
    uint32_t top_sig, bot_sig;

    /* input / widgets */
    const Input *in;
    int was_down, press_x, press_y, last_x, last_y, released;
    int focus, nbtn, prev_nbtn;

    /* menus */
    Entry ent[MAX_ENTRIES];
    int n_ent, page;
    char path[SAVE_PATH_MAX];
    char msg[3][64];
    uint32_t new_seed;
    int new_creative, typing_seed;

    /* game */
    int playing, tick_acc, since_save, load_total;
    fx32 px, py, pz;                  /* position one tick ago */
    int dragging, drag_x, drag_y;
    char toast[48];
    int toast_ms, fps, quads;

    /* settings */
    int look, invert, show_fps, view;
} A;

static uint16_t tex_px[T_COUNT][256];

/* ---------------------------------------------------------------- drawing */
static void fill(Canvas *c, int x, int y, int w, int h, uint16_t col)
{
    int i, j;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > c->w) w = c->w - x;
    if (y + h > c->h) h = c->h - y;
    for (j = 0; j < h; j++) {
        uint16_t *p = c->px + (y + j) * c->w + x;
        for (i = 0; i < w; i++) p[i] = col;
    }
}

static void glyph(Canvas *c, int x, int y, int ch, uint16_t col, int s)
{
    int r, b;
    if (ch < 32 || ch > 126) ch = '?';
    for (r = 0; r < 10; r++) for (b = 0; b < 6; b++)
        if (FONT6X10[ch - 32][r] & (0x20 >> b)) fill(c, x + b * s, y + r * s, s, s, col);
}

static int text_w(const char *t, int s) { return (int)strlen(t) * 6 * s; }

static void text(Canvas *c, int x, int y, const char *t, uint16_t col, int s)
{
    for (; *t; t++, x += 6 * s) {
        glyph(c, x + s, y + s, (unsigned char)*t, COL(3, 3, 3), s);
        glyph(c, x, y, (unsigned char)*t, col, s);
    }
}
static void centred(Canvas *c, int y, const char *t, uint16_t col, int s)
{
    text(c, (c->w - text_w(t, s)) / 2, y, t, col, s);
}

static void icon(Canvas *c, int x, int y, int tex, int dim)
{
    int i, j;
    for (j = 0; j < 16; j++) for (i = 0; i < 16; i++) {
        uint16_t p = tex_px[tex][j * 16 + i];
        if (!(p & 0x8000) || x + i < 0 || y + j < 0 || x + i >= c->w || y + j >= c->h) continue;
        if (dim) p = (uint16_t)(0x8000 | ((p >> 1) & 0x3DEF));
        c->px[(y + j) * c->w + x + i] = p;
    }
}

static void backdrop(Canvas *c)
{
    int x, y;
    for (y = 0; y < c->h; y++) {
        uint16_t *row = c->px + y * c->w;
        const uint16_t *src = &tex_px[T_DIRT][(y & 15) * 16];
        for (x = 0; x < c->w; x++) row[x] = (uint16_t)(0x8000 | ((src[x & 15] >> 1) & 0x3DEF));
    }
}

/* ---------------------------------------------------------------- widgets */
static void set_state(int s)
{
    A.state = s;
    A.focus = 0;
    A.prev_nbtn = 0;
    A.released = 0;
}

static int inside(int px, int py, int x, int y, int w, int h)
{
    return px >= x && px < x + w && py >= y && py < y + h;
}

static int button(Canvas *c, int x, int y, int w, int h, const char *label)
{
    int id = A.nbtn++, on;
    if (A.in->ptr_moved && inside(A.in->ptr_x, A.in->ptr_y, x, y, w, h)) A.focus = id;
    on = A.focus == id;
    fill(c, x, y, w, h, COL(2, 2, 2));
    fill(c, x + 1, y + 1, w - 2, h - 2, on ? COL(14, 20, 12) : COL(13, 13, 14));
    fill(c, x + 1, y + 1, w - 2, 1, on ? COL(22, 28, 20) : COL(19, 19, 20));
    text(c, x + (w - text_w(label, 1)) / 2, y + (h - 10) / 2, label,
         on ? COL(31, 31, 20) : COL(29, 29, 29), 1);
    if (A.released && inside(A.press_x, A.press_y, x, y, w, h)
        && inside(A.last_x, A.last_y, x, y, w, h)) {
        A.released = 0;
        return 1;
    }
    if (on && (A.in->pressed & K_OK)) return 1;
    return 0;
}

static void message(int back, const char *a, const char *b, const char *c)
{
    snprintf(A.msg[0], sizeof(A.msg[0]), "%s", a);
    snprintf(A.msg[1], sizeof(A.msg[1]), "%s", b);
    snprintf(A.msg[2], sizeof(A.msg[2]), "%s", c);
    A.msg_back = back;
    set_state(ST_MESSAGE);
}

static void toast(const char *t)
{
    snprintf(A.toast, sizeof(A.toast), "%s", t);
    A.toast_ms = 2000;
}

/* ---------------------------------------------------------------- files */
static void path_join(char *out, size_t n, const char *a, const char *b)
{
    size_t l = strlen(a);
    snprintf(out, n, "%s%s%s", a, (l && a[l - 1] == '/') ? "" : "/", b);
}
static void saves_dir(char *out, size_t n) { path_join(out, n, A.p.data_dir, "saves"); }

static int is_dir(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static int cmp_entry(const void *a, const void *b)
{
    const Entry *x = (const Entry *)a, *y = (const Entry *)b;
    if (x->is_world != y->is_world) return y->is_world - x->is_world;
    return strcmp(x->name, y->name);
}

/* fill the entry list from a folder. worlds_only hides ordinary folders */
static void list_dir(const char *dir, int worlds_only)
{
    DIR *d;
    struct dirent *e;
    A.n_ent = 0;
    A.page = 0;
    if (!dir[0]) {                                        /* Windows drive list */
        unsigned m = A.p.drives ? A.p.drives() : 0;
        int i;
        for (i = 0; i < 26; i++) if (m & (1u << i)) {
            Entry *t = &A.ent[A.n_ent++];
            memset(t, 0, sizeof(*t));
            snprintf(t->name, sizeof(t->name), "%c:", 'A' + i);
        }
        return;
    }
    d = opendir(dir);
    if (!d) return;
    while (A.n_ent < MAX_ENTRIES && (e = readdir(d)) != NULL) {
        char full[SAVE_PATH_MAX];
        WorldMeta m;
        Entry *t = &A.ent[A.n_ent];
        if (e->d_name[0] == '.' || strlen(e->d_name) >= sizeof(t->name)) continue;
        path_join(full, sizeof(full), dir, e->d_name);
        if (!is_dir(full)) continue;
        memset(t, 0, sizeof(*t));
        memcpy(t->name, e->d_name, strlen(e->d_name));   /* length checked above */
        if (save_read_meta(full, &m)) { t->is_world = 1; t->creative = m.creative; }
        if (worlds_only && !t->is_world) continue;
        A.n_ent++;
    }
    closedir(d);
    qsort(A.ent, (size_t)A.n_ent, sizeof(Entry), cmp_entry);
}

static int copy_file(const char *from, const char *to)
{
    static uint8_t buf[2048];
    FILE *in = fopen(from, "rb"), *out;
    size_t n;
    int ok = 1;
    if (!in) return -1;                                   /* absent */
    out = fopen(to, "wb");
    if (!out) { fclose(in); return 0; }
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
        if (fwrite(buf, 1, n, out) != n) { ok = 0; break; }
    if (ferror(in)) ok = 0;
    fclose(in);
    if (fclose(out)) ok = 0;
    return ok;
}

/* removes the files of a world folder that this build knows, then the folder if it is empty */
static void remove_world_files(const char *dir)
{
    char path[SAVE_PATH_MAX];
    DIR *d = opendir(dir);
    struct dirent *e;
    while (d && (e = readdir(d)) != NULL) {
        if (!save_is_world_file(e->d_name)) continue;
        path_join(path, sizeof(path), dir, e->d_name);
        remove(path);
    }
    if (d) closedir(d);
    rmdir(dir);
}

static void import_world(const char *src)
{
    char root[SAVE_PATH_MAX], dst[SAVE_PATH_MAX], a[SAVE_PATH_MAX], b[SAVE_PATH_MAX], name[40];
    const char *base = src, *p;
    WorldMeta m;
    DIR *d;
    struct dirent *e;
    int i, n = 1, ok = 1, copied = 0;
    if (!save_read_meta(src, &m)) {
        message(ST_PLAY, "That folder is not a world", "this version can open.", "");
        return;
    }
    for (p = src; *p; p++) if ((*p == '/' || *p == '\\') && p[1]) base = p + 1;
    saves_dir(root, sizeof(root));
    MKDIR(root);
    snprintf(name, sizeof(name), "%.24s", base);
    for (i = 0; name[i]; i++) if (strchr("/\\:*?\"<>|", name[i])) name[i] = 0;
    if (!name[0]) strcpy(name, "imported");
    path_join(dst, sizeof(dst), root, name);
    while (is_dir(dst) && n < 100) {
        char alt[64];
        snprintf(alt, sizeof(alt), "%s-%d", name, ++n);
        path_join(dst, sizeof(dst), root, alt);
    }
    if (MKDIR(dst)) { message(ST_PLAY, "Could not create the folder", "Is the card full?", ""); return; }
    /* a world is world.meta, level.oww and one r.<x>.<z>.orr per region, plus any .tmp/.bak
     * left by an interrupted compaction (save_open settles those in the copy) */
    d = opendir(src);
    if (!d) ok = 0;
    while (ok && (e = readdir(d)) != NULL) {
        if (!save_is_world_file(e->d_name)) continue;
        path_join(a, sizeof(a), src, e->d_name);
        path_join(b, sizeof(b), dst, e->d_name);
        if (copy_file(a, b) <= 0) ok = 0;
        else copied++;
    }
    if (d) closedir(d);
    if (!ok || !copied) {
        remove_world_files(dst);
        message(ST_PLAY, "Copy failed.", "Is the card full?", "");
        return;
    }
    message(ST_PLAY, "World imported:", m.name, "It is now in My Worlds.");
}

/* ---------------------------------------------------------------- settings */
static void settings_path(char *o, size_t n) { path_join(o, n, A.p.data_dir, "settings.txt"); }

static void load_settings(void)
{
    char path[SAVE_PATH_MAX], line[64];
    FILE *f;
    A.look = 3; A.invert = 0; A.show_fps = 1; A.view = 6;
    settings_path(path, sizeof(path));
    f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        int v;
        if (sscanf(line, "look=%d", &v) == 1 && v >= 1 && v <= 5) A.look = v;
        if (sscanf(line, "invert=%d", &v) == 1) A.invert = !!v;
        if (sscanf(line, "fps=%d", &v) == 1) A.show_fps = !!v;
        if (sscanf(line, "view=%d", &v) == 1 && v >= 4 && v <= 10) A.view = v;
    }
    fclose(f);
}

static void store_settings(void)
{
    char path[SAVE_PATH_MAX];
    FILE *f;
    settings_path(path, sizeof(path));
    f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "look=%d\ninvert=%d\nfps=%d\nview=%d\n", A.look, A.invert, A.show_fps, A.view);
    fclose(f);
}

/* ---------------------------------------------------------------- game */
static int checkpoint(void)
{
    if (!A.playing || A.readonly) return 1;
    A.since_save = 0;
    if (save_checkpoint(&A.save, &A.w, &A.sim.pl, &A.sim.inv)) return 1;
    if (A.save.unsafe) toast("SAVE FAILED: reopen this world");
    else toast("SAVE FAILED: card full or locked?");
    return 0;
}
static void checkpoint_cb(void *ctx) { (void)ctx; checkpoint(); }

void app_suspend(void) { if (A.playing && A.state != ST_LOADING) checkpoint(); }

static void init_world_mem(void)
{
    int radius = A.p.is_ds ? A.p.max_radius : A.view + 1;
    if (radius > A.p.max_radius) radius = A.p.max_radius;
    world_init(&A.w, A.p.world_mem, radius, A.p.chunks);
    A.w.lean_mesh = (uint8_t)A.p.is_ds;
}

static void spawn(uint64_t seed, Player *p)
{
    int32_t x = 8, z = 8;
    int i;
    for (i = 0; i < 200 && gen_height(seed, x, z) <= SEA_LEVEL; i++) x += 16;
    memset(p, 0, sizeof(*p));
    p->x = FXI(x) + 2048;
    p->z = FXI(z) + 2048;
    p->y = 0;                                           /* placed after loading */
}

static void stop_recording(void);

static void start_game(void)
{
    init_world_mem();
    world_reset(&A.w, A.save.meta.seed, &A.save);
    A.w.checkpoint = checkpoint_cb;
    stop_recording();
    sim_init(&A.sim, A.save.meta.creative);
    A.latch = 0;
    if (A.save.has_player) { A.sim.pl = A.save.player; A.sim.inv = A.save.inv; }
    else spawn(A.save.meta.seed, &A.sim.pl);
    A.sim.pl.flying = 0;
    A.readonly = A.save.readonly;    /* a newer build's world: play it, never write it */
    if (A.readonly) toast("Made by a newer version: NOT saving");
    A.seen_damaged = 0;
    world_set_center(&A.w, floor_shift(fx_floor(A.sim.pl.x), 4), floor_shift(fx_floor(A.sim.pl.z), 4));
    A.load_total = world_missing(&A.w);
    A.playing = 1;
    set_state(ST_LOADING);
}

static void finish_loading(void)
{
    int32_t x = fx_floor(A.sim.pl.x), z = fx_floor(A.sim.pl.z);
    if (!A.save.has_player) {
        int y;
        for (y = WORLD_H - 1; y > 0; y--)
            if (BLOCKS[world_get(&A.w, x, y, z)].solid) break;
        A.sim.pl.y = FXI(y + 1);
        checkpoint();
    }
    A.px = A.sim.pl.x; A.py = A.sim.pl.y; A.pz = A.sim.pl.z;
    A.tick_acc = 0;
    set_state(ST_GAME);
}

static void leave_game(void)
{
    if (!checkpoint()) return;        /* stay in the world rather than lose work */
    stop_recording();
    save_compact(&A.save, 0);
    A.playing = 0;
    world_reset(&A.w, 0, NULL);
    set_state(ST_TITLE);
}

static void create_world(void)
{
    char root[SAVE_PATH_MAX], dir[SAVE_PATH_MAX], name[32];
    WorldMeta m;
    int n;
    saves_dir(root, sizeof(root));
    MKDIR(A.p.data_dir);
    MKDIR(root);
    for (n = 1; n < 1000; n++) {
        snprintf(name, sizeof(name), "world%d", n);
        path_join(dir, sizeof(dir), root, name);
        if (!is_dir(dir)) break;
    }
    memset(&m, 0, sizeof(m));
    m.seed = A.new_seed;
    m.creative = (uint8_t)A.new_creative;
    snprintf(m.name, sizeof(m.name), "World %d", n);
    if (MKDIR(dir) || !save_create(&A.save, dir, &m)) {
        message(ST_PLAY, "Could not create the world.",
                A.p.is_ds ? "Check the SD card." : "Is the folder writable?", "");
        return;
    }
    start_game();
}

static void open_world(const char *folder)
{
    char root[SAVE_PATH_MAX], dir[SAVE_PATH_MAX];
    saves_dir(root, sizeof(root));
    path_join(dir, sizeof(dir), root, folder);
    if (!save_open(&A.save, dir)) {
        if (A.save.too_new) message(ST_PLAY, "This world needs a newer", "version of " TITLE ".", "");
        else message(ST_PLAY, "Could not open that world.", "", "");
        return;
    }
    start_game();
}

static int sel_block(void) { return HOTBAR[A.sim.inv.sel % HOTBAR_N]; }

/* runs one simulation tick and records it; 0 = the terrain is not loaded yet, nothing happened */
static int step_sim(const SimIn *in)
{
    uint32_t ev;
    A.px = A.sim.pl.x; A.py = A.sim.pl.y; A.pz = A.sim.pl.z;
    ev = sim_step(&A.w, &A.sim, in);
    if (ev & SIM_EV_STALL) return 0;
    if (A.recording) rec_tick(&A.rec, in);
    if (ev & SIM_EV_NO_ITEM) toast("You have none of that");
    if (ev & SIM_EV_FLY_ON) toast("Flying");
    if (ev & SIM_EV_FLY_OFF) toast("Walking");
    if (ev & SIM_EV_CRAFTED) toast("Crafted");
    if (ev & SIM_EV_CRAFT_FAIL) toast("Not enough materials");
    return 1;
}

static void stop_recording(void)
{
    if (!A.recording) return;
    A.recording = 0;
    toast(rec_finish(&A.rec, &A.sim) ? "Replay saved" : "Replay failed");
}

static int tick(uint32_t held)
{
    SimIn t;
    memset(&t, 0, sizeof(t));
    t.fwd = (int8_t)(!!(held & K_UP) - !!(held & K_DOWN));
    t.strafe = (int8_t)(!!(held & K_RIGHT) - !!(held & K_LEFT));
    t.jump = !!(held & K_JUMP);
    t.down = !!(held & K_SNEAK);
    t.held = (uint8_t)((held & K_BREAK ? SIM_BREAK : 0) | (held & K_PLACE ? SIM_PLACE : 0));
    t.press = A.latch;
    t.sel = A.sim.inv.sel;
    t.yaw = A.sim.pl.yaw;
    t.pitch = A.sim.pl.pitch;
    if (!step_sim(&t)) return 0;
    A.latch = 0;
    return 1;
}

static void turn(int dx, int dy)
{
    int pitch;
    A.sim.pl.yaw = (uint16_t)(A.sim.pl.yaw - dx * (20 + 14 * A.look));
    pitch = A.sim.pl.pitch - (A.invert ? -dy : dy) * (20 + 14 * A.look);
    if (pitch > PITCH_MAX) pitch = PITCH_MAX;
    if (pitch < -PITCH_MAX) pitch = -PITCH_MAX;
    A.sim.pl.pitch = (int16_t)pitch;
}

/* ---------------------------------------------------------------- hotbar */
static int hot_x(const Canvas *c) { return (c->w - HOTBAR_N * 20) / 2; }
#define HOT_Y 170

static void draw_hotbar(Canvas *c)
{
    int i, x0 = hot_x(c);
    for (i = 0; i < HOTBAR_N; i++) {
        int id = HOTBAR[i], x = x0 + i * 20, have = A.save.meta.creative || A.sim.inv.count[id];
        fill(c, x, HOT_Y, 20, 20, i == A.sim.inv.sel ? COL(31, 31, 31) : COL(4, 4, 4));
        fill(c, x + 1 + (i == A.sim.inv.sel), HOT_Y + 1 + (i == A.sim.inv.sel),
             18 - 2 * (i == A.sim.inv.sel), 18 - 2 * (i == A.sim.inv.sel), COL(10, 10, 11));
        icon(c, x + 2, HOT_Y + 2, BLOCKS[id].tex[4], !have);
        if (!A.save.meta.creative && A.sim.inv.count[id]) {
            char n[8];
            snprintf(n, sizeof(n), "%d", A.sim.inv.count[id]);
            text(c, x + 19 - text_w(n, 1), HOT_Y + 10, n, COL(31, 31, 31), 1);
        }
    }
}

static uint32_t mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

/* The DS keeps its canvases between frames and only redraws what changed. */
static void game_redraw(Canvas *top, Canvas *bot, int fresh)
{
    uint32_t t = 2166136261u, b = 2166136261u;
    const char *s;
    int i;
    if (A.show_fps) t = mix(mix(t, (uint32_t)A.fps), (uint32_t)A.quads);
    t = mix(t, (uint32_t)A.readonly);
    if (A.toast_ms > 0) for (s = A.toast; *s; s++) t = mix(t, (uint8_t)*s);
    b = mix(mix(b, A.sim.inv.sel), A.save.meta.creative);
    for (i = 0; i < HOTBAR_N; i++) b = mix(b, A.sim.inv.count[HOTBAR[i]]);
    b = mix(b, (uint32_t)(A.in->ptr_down | (A.was_down << 1)));
    A.dirty = (fresh || !A.p.is_ds || t != A.top_sig ? 1 : 0) | (fresh || !A.p.is_ds || b != A.bot_sig ? 2 : 0);
    A.top_sig = t;
    A.bot_sig = b;
    if (A.p.is_ds) {
        if (A.dirty & 1) memset(top->px, 0, (size_t)top->w * top->h * 2);
        if (A.dirty & 2) fill(bot, 0, 0, bot->w, bot->h, COL(4, 5, 6));
    }
}

static void game_frame(const Input *in, int ms, Canvas *top, Canvas *bot)
{
    int old_sel = A.sim.inv.sel, cx, cz, open_menu = 0, open_craft = 0, fresh = A.shown_state != ST_GAME;
    char buf[64];

    if (A.p.is_ds) {                                    /* bottom screen */
        /* stylus: tap a slot, or drag anywhere above the hotbar to look */
        if (in->ptr_down) {
            if (!A.was_down) {
                A.dragging = in->ptr_y > 32 && in->ptr_y < HOT_Y;
                if (in->ptr_y >= HOT_Y && in->ptr_x >= hot_x(bot)
                    && in->ptr_x < hot_x(bot) + HOTBAR_N * 20)
                    A.sim.inv.sel = (uint8_t)((in->ptr_x - hot_x(bot)) / 20);
            } else if (A.dragging) {
                turn((in->ptr_x - A.drag_x) * 3, (in->ptr_y - A.drag_y) * 3);
            }
            A.drag_x = in->ptr_x;
            A.drag_y = in->ptr_y;
        }
    } else {
        turn(in->look_dx, in->look_dy);
    }

    if (in->pressed & K_NEXT) A.sim.inv.sel = (uint8_t)((A.sim.inv.sel + 1) % HOTBAR_N);
    if (in->pressed & K_PREV) A.sim.inv.sel = (uint8_t)((A.sim.inv.sel + HOTBAR_N - 1) % HOTBAR_N);
    if (in->wheel) A.sim.inv.sel = (uint8_t)((A.sim.inv.sel + HOTBAR_N - (in->wheel > 0 ? 1 : -1)) % HOTBAR_N);
    if (in->slot >= 1 && in->slot <= HOTBAR_N) A.sim.inv.sel = (uint8_t)(in->slot - 1);
    if (old_sel != A.sim.inv.sel && !A.p.is_ds) toast(BLOCKS[sel_block()].name);
    /* presses are kept until the next tick, so a quick click is never lost between two ticks */
    if ((in->pressed & K_FLY) && A.save.meta.creative) A.latch |= SIM_FLY;
    if (in->pressed & K_BREAK) A.latch |= SIM_BREAK;
    if (in->pressed & K_PLACE) A.latch |= SIM_PLACE;

    A.tick_acc += ms > 250 ? 250 : ms;
    while (A.tick_acc >= 50) {
        if (!tick(in->held)) { if (A.tick_acc > 50) A.tick_acc = 50; break; }
        A.tick_acc -= 50;
    }

    cx = floor_shift(fx_floor(A.sim.pl.x), 4);
    cz = floor_shift(fx_floor(A.sim.pl.z), 4);
    world_set_center(&A.w, cx, cz);
    world_stream(&A.w, A.p.is_ds ? 1 : 2);
    world_mesh_step(&A.w, A.p.is_ds ? 1 : 24);

    if (A.w.newer && !A.readonly) {
        A.readonly = 1;
        toast("Made by a newer version: NOT saving");
    } else if (A.w.damaged != A.seen_damaged) {
        A.seen_damaged = A.w.damaged;
        toast("Some saved blocks were unreadable");
    }
    A.since_save += ms;
    if (A.since_save > 60000 && checkpoint()) toast("Saved");

    game_redraw(top, bot, fresh);
    if (A.p.is_ds) {
        A.focus = -1;                                   /* no d-pad focus in game */
        if (button(bot, 6, 6, 72, 22, "Menu")) open_menu = 1;
        if (button(bot, 178, 6, 72, 22, "Craft")) open_craft = 1;
        A.focus = -1;
        if (A.dirty & 2) {
            centred(bot, 62, "Drag here to look", COL(20, 22, 24), 1);
            centred(bot, 82, "R dig   L place   A jump", COL(16, 18, 20), 1);
            centred(bot, 96, "X / Y change block", COL(16, 18, 20), 1);
            centred(bot, 110, A.save.meta.creative ? "SELECT fly   B sink" : "START pause", COL(16, 18, 20), 1);
            centred(bot, 146, BLOCKS[sel_block()].name, COL(31, 31, 22), 1);
        }
    }

    /* crosshair and status */
    fill(top, top->w / 2 - 4, top->h / 2, 9, 1, COL(31, 31, 31));
    fill(top, top->w / 2, top->h / 2 - 4, 1, 9, COL(31, 31, 31));
    if (A.show_fps) {
        snprintf(buf, sizeof(buf), "%d fps  %d quads", A.fps, A.quads);
        text(top, 3, 3, buf, COL(31, 31, 31), 1);
    }
    if (A.readonly && (A.dirty & 1)) text(top, 3, A.p.is_ds ? 180 : 14, "READ-ONLY: changes are not saved", COL(31, 12, 8), 1);
    if (A.toast_ms > 0) {
        A.toast_ms -= ms;
        centred(top, A.p.is_ds ? 168 : 152, A.toast, COL(31, 31, 22), 1);
    }
    if (A.dirty & 2) draw_hotbar(bot);

    if (in->pressed & K_PAUSE) open_menu = 1;
    if (in->pressed & K_CRAFT) open_craft = 1;
    if (open_menu) { checkpoint(); set_state(ST_PAUSE); }
    else if (open_craft) set_state(ST_CRAFT);
}

/* ---------------------------------------------------------------- menus */
static void title_art(Canvas *top)
{
    int y = A.p.is_ds ? 66 : 12, x = (top->w - text_w(TITLE, 3)) / 2;
    text(top, x, y, TITLE, COL(20, 29, 14), 3);
    centred(top, y + 34, "Voxel PCDS engine  v" VERSION, COL(22, 22, 22), 1);
}

#define BW 180
#define BX ((bot->w - BW) / 2)

static int menu_frame(const Input *in, Canvas *top, Canvas *bot)
{
    char buf[96], full[SAVE_PATH_MAX];
    int i, per = 5, pages, back = (in->pressed & K_BACK) != 0;

    backdrop(top);
    if (bot != top) backdrop(bot);
    if (A.p.is_ds || A.state == ST_TITLE || A.state == ST_PLAY) title_art(top);

    switch (A.state) {
    case ST_TITLE:
        if (button(bot, BX, 70, BW, 26, "Play")) set_state(ST_PLAY);
        if (button(bot, BX, 102, BW, 26, "Settings")) { A.settings_back = ST_TITLE; set_state(ST_SETTINGS); }
        if (!A.p.is_ds && button(bot, BX, 134, BW, 26, "Quit")) return 0;
        break;

    case ST_PLAY:
        if (button(bot, BX, 62, BW, 24, "New World")) {
            A.new_seed = (uint32_t)(A.p.entropy() % 1000000000u);
            A.new_creative = 0;
            A.typing_seed = 0;
            set_state(ST_NEW);
        }
        if (button(bot, BX, 90, BW, 24, "My Worlds")) {
            saves_dir(full, sizeof(full));
            list_dir(full, 1);
            set_state(ST_WORLDS);
        }
        if (button(bot, BX, 118, BW, 24, "Import Save")) {
            snprintf(A.path, sizeof(A.path), "%s", A.p.browse_start);
            list_dir(A.path, 0);
            set_state(ST_IMPORT);
        }
        if (button(bot, BX, 150, BW, 22, "Back") || back) set_state(ST_TITLE);
        break;

    case ST_NEW:
        centred(bot, 48, "New World", COL(31, 31, 31), 1);
        if (button(bot, BX, 66, BW, 24, A.new_creative ? "Mode: Creative" : "Mode: Survival"))
            A.new_creative = !A.new_creative;
        snprintf(buf, sizeof(buf), "Seed: %u  (change)", (unsigned)A.new_seed);
        if (button(bot, BX, 94, BW, 24, buf)) {
            A.new_seed = (uint32_t)(A.p.entropy() % 1000000000u);
            A.typing_seed = 0;
        }
        if (in->ch >= '0' && in->ch <= '9') {             /* type a seed (PC) */
            if (!A.typing_seed) { A.new_seed = 0; A.typing_seed = 1; }
            if (A.new_seed < 100000000u) A.new_seed = A.new_seed * 10 + (uint32_t)(in->ch - '0');
        }
        if (button(bot, BX, 126, BW, 24, "Create")) create_world();
        if (button(bot, BX, 156, BW, 22, "Back") || (back && !in->ch)) set_state(ST_PLAY);
        break;

    case ST_WORLDS:
    case ST_IMPORT: {
        int imp = A.state == ST_IMPORT, list_top = imp ? 48 : 52;
        if (imp) {
            const char *p = A.path[0] ? A.path : "Drives";
            int max = (bot->w - 8) / 6, len = (int)strlen(p);
            centred(bot, A.p.is_ds ? 8 : 20, "Pick a world folder", COL(31, 31, 31), 1);
            text(bot, 4, A.p.is_ds ? 24 : 34, len > max ? p + len - max : p, COL(20, 24, 28), 1);
        } else {
            centred(bot, 32, "My Worlds", COL(31, 31, 31), 1);
        }
        pages = (A.n_ent + per - 1) / per;
        if (pages < 1) pages = 1;
        if (!A.n_ent) centred(bot, 90, imp ? "No folders here" : "No worlds yet", COL(22, 22, 22), 1);
        for (i = 0; i < per && A.page * per + i < A.n_ent; i++) {
            Entry *e = &A.ent[A.page * per + i];
            if (!imp) snprintf(buf, sizeof(buf), "%.22s (%s)", e->name, e->creative ? "creative" : "survival");
            else snprintf(buf, sizeof(buf), e->is_world ? "[WORLD] %.28s" : "%.34s/", e->name);
            if (button(bot, (bot->w - 236) / 2, list_top + i * 22, 236, 20, buf)) {
                if (!imp) { open_world(e->name); break; }
                if (A.path[0]) path_join(full, sizeof(full), A.path, e->name);
                else snprintf(full, sizeof(full), "%s/", e->name);
                if (e->is_world) import_world(full);
                else { snprintf(A.path, sizeof(A.path), "%s", full); list_dir(A.path, 0); A.focus = 0; }
                break;
            }
        }
        if (A.state != ST_WORLDS && A.state != ST_IMPORT) break;
        i = (bot->w - 244) / 2;
        if (button(bot, i, 166, 58, 20, "Back") || back) { set_state(ST_PLAY); break; }
        if (imp && button(bot, i + 62, 166, 58, 20, "Up")) {
            char *s;
            size_t l = strlen(A.path);
            if (l > 1 && A.path[l - 1] == '/' && A.path[l - 2] != ':') A.path[l - 1] = 0;   /* not "C:/", "sd:/" */
            s = strrchr(A.path, '/');
            if (s && s[1]) s[1] = 0;                      /* keep the trailing slash of a root */
            else if (A.p.drives) A.path[0] = 0;
            list_dir(A.path, 0);
        }
        if (button(bot, i + 124, 166, 58, 20, "Prev") && A.page > 0) A.page--;
        if (button(bot, i + 186, 166, 58, 20, "Next") && A.page + 1 < pages) A.page++;
        break;
    }

    case ST_SETTINGS:
        centred(bot, 40, "Settings", COL(31, 31, 31), 1);
        snprintf(buf, sizeof(buf), "Look speed: %d", A.look);
        if (button(bot, BX, 54, BW, 20, buf)) A.look = A.look % 5 + 1;
        if (button(bot, BX, 76, BW, 20, A.invert ? "Invert Y: On" : "Invert Y: Off")) A.invert = !A.invert;
        if (button(bot, BX, 98, BW, 20, A.show_fps ? "Show FPS: On" : "Show FPS: Off")) A.show_fps = !A.show_fps;
        if (A.p.is_ds) snprintf(buf, sizeof(buf), "View: %d blocks (fixed)", (A.p.max_radius - 1) * 16);
        else snprintf(buf, sizeof(buf), "View: %d chunks", A.view);
        if (button(bot, BX, 120, BW, 20, buf) && !A.p.is_ds) A.view = A.view >= 10 ? 4 : A.view + 1;
        if (A.settings_back == ST_PAUSE && button(bot, BX, 142, BW, 20, A.recording ? "Recording: On" : "Record replay: Off")) {
            if (A.recording) stop_recording();
            else {
                char rp[SAVE_PATH_MAX + 16];
                snprintf(rp, sizeof(rp), "%s/replay.orp", A.save.dir);
                A.recording = rec_start(&A.rec, rp, A.save.meta.seed, GEN_VERSION, &A.sim);
                toast(A.recording ? "Recording (replay.orp)" : "Could not start recording");
            }
        }
        if (A.settings_back == ST_TITLE && button(bot, BX, 142, BW, 20, "Parity check")) {
            uint32_t h, h2;
            init_world_mem();
            h = core_check(&A.w);
            h2 = sim_selftest(&A.w);
            world_reset(&A.w, 0, NULL);
            snprintf(buf, sizeof(buf), "Result: %08X  sim %08X", (unsigned)h, (unsigned)h2);
            message(ST_SETTINGS, "Simulation check finished.", buf, "PC and DSi should match.");
            break;
        }
        if (button(bot, BX, 166, BW, 20, "Back") || back) { store_settings(); set_state(A.settings_back); }
        break;

    case ST_MESSAGE:
        for (i = 0; i < 3; i++) centred(bot, 70 + i * 16, A.msg[i], COL(31, 31, 31), 1);
        if (button(bot, BX, 140, BW, 24, "OK") || back) set_state(A.msg_back);
        break;

    case ST_LOADING: {
        int left = world_stream(&A.w, A.p.is_ds ? 1 : 12), pct;
        if (!left) left = world_mesh_step(&A.w, A.p.is_ds ? 6 : 200);
        else left = A.load_total;
        pct = A.load_total ? 100 - world_missing(&A.w) * 100 / A.load_total : 100;
        snprintf(buf, sizeof(buf), "Building world... %d%%", pct);
        centred(bot, 90, buf, COL(31, 31, 31), 1);
        fill(bot, BX, 106, BW, 6, COL(3, 3, 3));
        fill(bot, BX, 106, BW * pct / 100, 6, COL(14, 26, 10));
        if (!left && !world_missing(&A.w)) finish_loading();
        break;
    }

    case ST_PAUSE:
        centred(bot, 44, "Paused - world saved", COL(31, 31, 31), 1);
        if (button(bot, BX, 62, BW, 24, "Resume") || back || (in->pressed & K_PAUSE)) set_state(ST_GAME);
        else if (button(bot, BX, 90, BW, 24, "Craft")) set_state(ST_CRAFT);
        else if (button(bot, BX, 118, BW, 24, "Settings")) { A.settings_back = ST_PAUSE; set_state(ST_SETTINGS); }
        else if (button(bot, BX, 146, BW, 24, "Save and Quit")) leave_game();
        break;

    case ST_CRAFT:
        centred(bot, 34, A.save.meta.creative ? "Creative: nothing to craft" : "Craft", COL(31, 31, 31), 1);
        for (i = 0; i < RECIPE_N; i++)
            if (button(bot, (bot->w - 236) / 2, 48 + i * 22, 236, 20, RECIPES[i].label))
            {
                SimIn t;
                memset(&t, 0, sizeof(t));
                t.held = SIM_PAUSED; t.craft = (uint8_t)(i + 1);
                t.sel = A.sim.inv.sel; t.yaw = A.sim.pl.yaw; t.pitch = A.sim.pl.pitch;
                step_sim(&t);
            }
        if (A.toast_ms > 0) { A.toast_ms -= 16; centred(bot, 160, A.toast, COL(31, 31, 22), 1); }
        if (button(bot, BX, 172, BW, 18, "Back") || back || (in->pressed & K_CRAFT)) set_state(ST_GAME);
        break;
    }
    return 1;
}

/* ---------------------------------------------------------------- entry points */
void app_init(const Platform *p)
{
    int i;
    char root[SAVE_PATH_MAX];
    memset(&A, 0, sizeof(A));
    A.p = *p;
    for (i = 0; i < T_COUNT; i++) tex_generate(i, tex_px[i]);
    MKDIR(A.p.data_dir);
    saves_dir(root, sizeof(root));
    MKDIR(root);
    load_settings();
    init_world_mem();
    set_state(ST_TITLE);
}

int app_frame(const Input *in, int ms, Canvas *top, Canvas *bot)
{
    int alive = 1;
    A.in = in;
    A.frame++;
    if (in->ptr_down) {
        if (!A.was_down) { A.press_x = in->ptr_x; A.press_y = in->ptr_y; }
        A.last_x = in->ptr_x;
        A.last_y = in->ptr_y;
    }
    A.released = A.was_down && !in->ptr_down;
    if (A.prev_nbtn > 0) {
        if (in->pressed & K_MDOWN) A.focus = (A.focus + 1) % A.prev_nbtn;
        if (in->pressed & K_MUP) A.focus = (A.focus + A.prev_nbtn - 1) % A.prev_nbtn;
    }
    A.nbtn = 0;

    if (in->dropped && !A.playing) import_world(in->dropped);

    A.dirty = 3;
    if (A.state != ST_GAME || !A.p.is_ds) {
        memset(top->px, 0, (size_t)top->w * top->h * 2);
        if (bot != top) memset(bot->px, 0, (size_t)bot->w * bot->h * 2);
    }
    {
        int state = A.state;                       /* what this frame shows */
        if (state == ST_GAME) game_frame(in, ms, top, bot);
        else alive = menu_frame(in, top, bot);
        A.shown_state = state;
    }

    A.prev_nbtn = A.nbtn;
    A.was_down = in->ptr_down;
    return alive;
}

void app_scene(Scene *s)
{
    fx32 t;
    memset(s, 0, sizeof(*s));
    if (A.state != ST_GAME) return;
    t = A.tick_acc * FX_ONE / 50;
    s->draw3d = 1;
    s->w = &A.w;
    s->ex = A.px + fx_mul(A.sim.pl.x - A.px, t);
    s->ey = A.py + fx_mul(A.sim.pl.y - A.py, t) + EYE_H;
    s->ez = A.pz + fx_mul(A.sim.pl.z - A.pz, t);
    s->yaw = A.sim.pl.yaw;
    s->pitch = A.sim.pl.pitch;
    {
        RayHit r = player_raycast(&A.w, &A.sim.pl);
        s->has_target = r.hit;
        s->tx = r.x; s->ty = r.y; s->tz = r.z;
    }
    s->underground = !(world_light(&A.w, fx_floor(s->ex), fx_floor(s->ey), fx_floor(s->ez)) >> 4);
    s->in_water = world_get(&A.w, fx_floor(s->ex), fx_floor(s->ey), fx_floor(s->ez)) == B_WATER;
}

int app_wants_mouse(void) { return A.state == ST_GAME; }
int app_dirty(void) { return A.dirty; }
void app_set_fps(int fps, int quads) { A.fps = fps; A.quads = quads; }
