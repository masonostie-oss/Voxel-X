/* 1.9.9: the Tutorial tab (its topics, their pages and the button that makes the island) and the words of the island's
 * signs. Part of app.c. The words are in hints_data.h, made by tools/island/pack.py. SPDX-License-Identifier: MIT */
#include "hints_data.h"

/* {jump} and the like become the button that does it now: the DSi's, the controller's while one is in use, or the key set */
static const char *hint_button(const char *k, size_t n)
{
    static const struct { const char *name, *ds, *pad; int8_t key; } B_[] = {
        { "move", "D-pad", "L stick", -1 }, { "look", "Stylus", "R stick", -1 }, { "jump", "A", "A", KA_JUMP },
        { "sneak", "B", "B", KA_SNEAK }, { "sprint", "Up twice", "L click", KA_SPRINT }, { "brk", "R", "RT", KA_BREAK },
        { "use", "L", "LT", KA_PLACE }, { "items", "Items", "Y", KA_ITEMS }, { "cam", "Your face", NULL, KA_VIEW } };
    size_t i;
    if (n == 5 && !strncmp(k, "again", 5)) return A.p.is_ds ? "Tap again to stop." : "";
    if (n == 4 && !strncmp(k, "zoom", 4)) {             /* held on the PC, a button to tap on the DSi */
        static char z[24];
        if (A.p.is_ds) return "Tap Zoom";
        snprintf(z, sizeof(z), "Hold %s", A.pad_on ? "R click" : app_key_name(A.keys[KA_ZOOM]));
        return z;
    }
    if (n == 4 && !strncmp(k, "name", 4)) return A.user[0] ? A.user : "Everything";
    for (i = 0; i < sizeof(B_) / sizeof(B_[0]); i++) {
        if (strlen(B_[i].name) != n || strncmp(k, B_[i].name, n)) continue;
        if (A.p.is_ds) return B_[i].ds;
        if (A.pad_on && B_[i].pad) return B_[i].pad;
        if (B_[i].key >= 0) return app_key_name(A.keys[B_[i].key]);
        if (i) return "Mouse";
        return A.keys[KA_FORWARD] == 'W' && A.keys[KA_LEFT] == 'A' && A.keys[KA_BACK] == 'S' && A.keys[KA_RIGHT] == 'D' ? "WASD" : "Your keys";
    }
    return "?";
}

static void hint_words(char *o, size_t max, const char *t)
{
    size_t n = 0;
    while (*t && n + 1 < max) {
        const char *e = *t == '{' ? strchr(t, '}') : NULL, *b;
        if (!e) { o[n++] = *t++; continue; }
        for (b = hint_button(t + 1, (size_t)(e - t - 1)); *b && n + 1 < max; ) o[n++] = *b++;
        t = e + 1;
    }
    o[n] = 0;
}

/* a sign's four lines of 15: as many words to a line as fit, a new line at | */
static void hint_sign(int k, char out[SIGN_LINES][SIGN_COLS + 1])
{
    char t[160];
    int ln = 0, n = 0, i, w;
    if (k < 0 || k >= HINT_SAY_N) return;
    hint_words(t, sizeof(t), HINT_SAY[k]);
    for (i = 0; t[i] && ln < SIGN_LINES; ) {
        if (t[i] == '|') { ln++; n = 0; i++; continue; }
        if (t[i] == ' ') { i++; continue; }
        for (w = 0; t[i + w] && t[i + w] != ' ' && t[i + w] != '|'; w++) { }
        if (n && n + 1 + w > SIGN_COLS) { ln++; n = 0; }
        if (ln >= SIGN_LINES) break;
        if (n) out[ln][n++] = ' ';
        for (; w; w--, i++) if (n < SIGN_COLS) out[ln][n++] = t[i];
        out[ln][n] = 0;
    }
}

/* a new tutorial map, in a world of its own; the world being played is saved first */
static void create_island(void)
{
    char root[SAVE_PATH_MAX], dir[SAVE_PATH_MAX];
    WorldMeta m;
    int k, i;
    if (A.playing) {
        leave_game();
        if (A.playing) { set_state(ST_PAUSE); return; } /* it could not be saved: stay (the message says so) */
    }
    saves_dir(root, sizeof(root));
    MKDIR(A.p.data_dir);
    MKDIR(root);
    free_folder(dir, sizeof(dir), root);
    memset(&m, 0, sizeof(m));
    m.seed = ISLAND_SEED; m.gen_version = GEN_VERSION; m.limited = 1;
    list_dir(root, 1);                                  /* the names already there: Ostie Works Tutorial, then 2, 3 .. */
    for (k = 1; k < 100; k++) {
        if (k == 1) snprintf(m.name, sizeof(m.name), "Ostie Works Tutorial");
        else snprintf(m.name, sizeof(m.name), "Ostie Works Tutorial %d", k);
        for (i = 0; i < A.n_ent && strcmp(A.ent[i].title, m.name); i++) { }
        if (i == A.n_ent) break;
    }
    if (MKDIR(dir) || !save_create(&A.save, dir, &m)) {
        message(ST_TITLE, "Could not create the map.", A.p.is_ds ? "Check the SD card." : "Is the folder writable?", "");
        return;
    }
    start_game();
    A.sim.port_ratio = PORT_RATIO_NEW;
    sim_island_start(&A.sim);
    world_set_center(&A.w, floor_shift(fx_floor(A.sim.pl.x), 4), floor_shift(fx_floor(A.sim.pl.z), 4));
    world_set_eye(&A.w, fx_floor(A.sim.pl.y));
}

static int hint_topic = -1, hint_page, hint_ask;        /* the page open, and Create pressed once inside a world */
static Canvas *hint_top;                                /* the DSi's top screen, for the page's picture */

static void hint_icon(Canvas *c, int x, int y, const char *name, int k)
{
    uint16_t px[256];
    Canvas t = { px, 16, 16 };
    int i, j, it = item_from_name(name);
    memset(px, 0, sizeof(px));
    item_icon_at(&t, 0, 0, (item_t)(it < 0 ? B_SIGN : it), 0);
    for (j = 0; j < 16 * k; j++) for (i = 0; i < 16 * k; i++) {
        uint16_t p = px[(j / k) * 16 + i / k];
        if (p & 0x8000) c->px[(y + j) * c->w + x + i] = p;
    }
}

/* 1: something else is on the screen now */
static int hints_panel(Canvas *c, int ox, int back)
{
    int x = ox + SET_PX, i, n;
    char b[64];
    if (hint_topic < 0) {
        int ask = hint_ask && A.playing;
        if (button_lit(c, x, 24, SET_PW, 18, ask ? "Save this world and go there" : "Create tutorial map", ask)) {
            if (A.playing && !ask) hint_ask = 1;
            else { hint_ask = 0; create_island(); return 1; }
        }
        for (i = 0; i < HINT_TOPICS; i++) {
            int bx = x + (i / 5) * 98, by = 46 + (i % 5) * 21;
            if (button(c, bx, by, 96, 19, "")) { hint_topic = i; hint_page = 0; hint_ask = 0; }
            hint_icon(c, bx + 3, by + 1, HINT_ICON[i], 1);
            text(c, bx + 23, by + 5, HINT_SHORT[i], COL(31, 31, 31), 1);
        }
        return 0;
    }
    n = HINT_FROM[hint_topic + 1] - HINT_FROM[hint_topic];
    {
        const HintPage *p = &HINT_PAGE[HINT_FROM[hint_topic] + hint_page];
        int ds = A.p.is_ds, y = ds ? 68 : 102;
        fill(c, x, 24, SET_PW, 124, COL(4, 4, 5));
        text(c, x + 4, 28, HINT_NAME[hint_topic], COL(20, 22, 24), 1);
        if (!ds) hint_icon(c, x + 4, 44, p->pic, 3);
        else if (hint_top) {
            fill(hint_top, 0, 0, hint_top->w, hint_top->h, COL(3, 4, 6));
            hint_icon(hint_top, 80, 34, p->pic, 6);
            text(hint_top, (hint_top->w - text_w(p->title, 2)) / 2, 146, p->title, COL(31, 31, 31), 2);
        }
        else hint_icon(c, x + SET_PW - 38, 28, p->pic, 2); /* in a world the top screen is the game's */
        text(c, ds ? x + 4 : x + 60, ds ? 48 : 60, p->title, COL(31, 31, 18), 1);
        for (i = 0; i < 3; i++) { hint_words(b, sizeof(b), p->line[i]); text(c, x + 1, y + i * 13, b, COL(31, 31, 31), 1); }
    }
    i = swipe(x, 24, SET_PW, 124, 1);
    if (button(c, x, 150, 34, 18, "<")) i = -1;
    if (button(c, x + SET_PW - 34, 150, 34, 18, ">")) i = 1;
    if (i) hint_page = (hint_page + i + n) % n;
    if (button(c, x + 72, 150, 50, 18, "Topics") || back) hint_topic = -1;
    snprintf(b, sizeof(b), "%d/%d", hint_page + 1, n);
    text(c, x + 53 - text_w(b, 1) / 2, 155, b, COL(24, 24, 26), 1);
    return 0;
}
