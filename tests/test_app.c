/* Drives the shared app the way a platform layer does: taps, keys and frames.
 * Usage: test_app [ds]     SPDX-License-Identifier: MIT */
#include "../app/app.h"
#include "../app/body.h"
#include "../app/held.h"
#include "../app/swing.h"
#include "../app/font.h"
#include "../app/pano.h"
#include "../app/pack.h"
#include "../app/audio.h"
#include "../core/sim_int.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/resource.h>
#include <sys/wait.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

static uint16_t top_px[256 * 192], bot_px[256 * 192];
static Canvas top = { top_px, 256, 192 }, bot = { bot_px, 256, 192 };
static int is_ds;
static Scene sc;

static unsigned entropy(void) { static unsigned s = 12345; return s += 7919; }

static void frame(const Input *in)
{
    Input none;
    if (!in) { memset(&none, 0, sizeof(none)); in = &none; }
    CHECK(app_frame(in, 16, &top, is_ds ? &bot : &top));
    app_scene(&sc);
}
static void tap(int x, int y)
{
    Input in;
    memset(&in, 0, sizeof(in));
    in.ptr_down = 1; in.ptr_x = x; in.ptr_y = y; in.ptr_moved = 1;
    frame(&in);
    in.ptr_down = 0; in.ptr_moved = 0;
    frame(&in);
}
/* 0.7.6: type text, a character a frame (PC) */
static void type(const char *t)
{
    Input in;
    for (; *t; t++) {
        memset(&in, 0, sizeof(in));
        in.ch = *t;
        if (*t == 'e') in.pressed = 1 << 12;        /* K_CRAFT: the E key also sends its letter */
        frame(&in);
    }
}
static void dump(const char *path, const uint16_t *px)
{
    FILE *f = fopen(path, "wb");
    CHECK(f);
    fwrite(px, 2, 256 * 192, f);
    fclose(f);
}
static void press(uint32_t k)
{
    Input in;
    memset(&in, 0, sizeof(in));
    in.pressed = k; in.held = k;
    frame(&in);
    frame(NULL); frame(NULL); frame(NULL);          /* a click acts on the next 50 ms tick */
}
static void load_world(void)
{
    int i;
    for (i = 0; i < 3000 && !app_wants_mouse(); i++) frame(NULL);
    CHECK(app_wants_mouse());
    for (i = 0; i < 200; i++) frame(NULL);           /* settle on the ground */
}
static int count_blocks(const World *w, int32_t x, int32_t y, int32_t z, uint8_t id)
{
    int i, j, k, n = 0;
    for (j = -8; j <= 8; j++) for (k = -8; k <= 8; k++) for (i = -8; i <= 8; i++)
        if (world_get(w, x + i, y + j, z + k) == id) n++;
    return n;
}

/* 0.7.5: a setting as stored in settings.txt, or -99 when it is not there */
static int setting(const char *key)
{
    FILE *f = fopen("build/t_app/settings.txt", "r");
    char line[64];
    int v = -99;
    size_t n = strlen(key);
    if (!f) return v;
    while (fgets(line, sizeof(line), f))
        if (!strncmp(line, key, n) && line[n] == '=') v = atoi(line + n + 1);
    fclose(f);
    return v;
}
/* 0.7.6 settings: category tabs on the left (all four show here: Video, Controls, Map, World), rows on the
 * right. A row's middle toggles a switch; a slider has - at x 174-187, its bar from 190 to 235 and + at 238-251;
 * segmented values end at x 252 */
static int row_y(int row) { return 24 + row * 21 + 9; }
/* 0.9.4: tabs 20 apart (was 24). 1.3.2: the PC has Graphics second, so its eight are 18 apart; 1.8: so has the
 * DSi, its six still 20 apart. cat counts Video, Controls, Map, World, Audio, then the PC's Gamepad and Keys */
static void tab(int cat) { int j = cat >= 1 ? cat + 1 : cat; if (is_ds) tap(29, 33 + j * 20); else tap(29, 31 + j * 16); }   /* 1.9.9: nine on the PC, 16 apart */
static void tab_graphics(void) { if (is_ds) tap(29, 33 + 20); else tap(29, 31 + 16); }   /* 1.3.2 (PC); 1.8 (DSi) */
static void tap_row(int row) { tap(140, row_y(row)); }
static void row_minus(int row) { tap(182, row_y(row)); }
static void row_plus(int row) { tap(246, row_y(row)); }
static void settings_back(void) { tap(29, 178); }

/* 1.2: the menus. Title: Play, Settings, Check replay down the middle. Play opens the worlds: Create at the top left,
 * Import beside it, then the worlds, 29 apart. Create: Mode's second row, Create at the bottom right */
static void tap_play(void) { tap(128, is_ds ? 51 : 67); }
static void tap_settings(void) { tap(128, is_ds ? 81 : 97); }
static void tap_replays(void) { tap(128, is_ds ? 111 : 125); }
static void tap_world(int row) { tap(100, 61 + row * 29); }
static void create_open(void) { tap_play(); tap(80, 33); }
static void create_go(void) { tap(160, 177); }
static void new_world(int creative)
{
    create_open();
    if (creative) tap(210, 57);
    create_go();
}

/* a pretend clock: every reading is 0.7 ms after the last, so the per-frame budgets are exercised */
static uint32_t fake_us;
static uint32_t fake_usec(void) { return fake_us += 700; }

/* 0.8.3: writing on signs and the fishing line, as the DSi draws them (plat/ds can't be built here) */
static void put_sign_text(BlockEnt *e, int line, const char *t)    /* three letters to a slot, as core/sim.c keeps them */
{
    int k;
    for (k = 0; t[k] && k < SIGN_COLS; k++) {
        int i = line * SIGN_COLS + k;
        Slot *sl = &e->s[i / 3];
        if (i % 3 == 0) sl->count = (uint8_t)t[k];
        else if (i % 3 == 1) sl->used = (uint16_t)((sl->used & 0xFF00) | (uint8_t)t[k]);
        else sl->used = (uint16_t)((sl->used & 0x00FF) | ((uint8_t)t[k] << 8));
        sl->item = B_SIGN;
    }
}
static void test_dsi083(void)
{
    static uint16_t font[SIGN_FONT_W * SIGN_FONT_H];
    static BlockEnt ents[ENT_MAX];
    SignGlyph gl[SIGN_CHARS];
    SignFace f;
    Scene s = sc;
    Arrow a;
    Frustum v;
    fx32 q[4][3], tip[3] = { 866, -389, -819 };
    bid_t wall = state_from_name("wall_sign[facing=south]"), post = state_from_name("sign[rotation=east]");
    int i, j, k, g, u, vv, n, pick[8], wall_out, dir;
    int32_t ex = fx_floor(sc.ex), ey = fx_floor(sc.ey), ez = fx_floor(sc.ez), spot[4][3];
    bid_t was[4];

    /* the font: every glyph's bits, in its own 6x10 corner of an 8x10 cell, and nothing else */
    sign_font(font);
    n = 0;
    for (g = 0; g < 95; g++) {
        sign_font_uv(g, &u, &vv);
        CHECK(u + 8 <= SIGN_FONT_W && vv + 10 <= SIGN_FONT_H);
        for (j = 0; j < 10; j++) for (k = 0; k < 6; k++) {
            int on = (FONT6X10[g][j] & (0x20 >> k)) != 0;
            CHECK(((font[(vv + j) * SIGN_FONT_W + u + k] & 0x8000) != 0) == on);
            n += on;
        }
    }
    for (i = 0, k = 0; i < SIGN_FONT_W * SIGN_FONT_H; i++) k += (font[i] & 0x8000) != 0;
    CHECK(k == n && n > 400);
    sign_font_uv('H' - 32, &u, &vv);
    CHECK(u == 8 * (40 % 16) && vv == 10 * (40 / 16));

    /* where the writing goes: a wall sign facing south sits a quarter block off the wall to its north */
    CHECK(sign_facing(wall, &wall_out) == 0 && wall_out == 1);
    CHECK(sign_facing(post, &wall_out) == 2 && wall_out == 0);
    memset(ents, 0, sizeof(ents));
    ents[0].kind = ENT_SIGN; ents[0].x = 10; ents[0].y = 64; ents[0].z = 20;
    CHECK(sign_face(wall, &ents[0], 123, &f));
    CHECK(f.x == FXI(10) + 2048 && f.y == FXI(64) + 2048 && f.z == FXI(20) + 2048 - 1024 + 123);
    CHECK(f.rx == 1 && f.rz == 0);
    CHECK(sign_face(post, &ents[0], 123, &f));
    CHECK(f.x == FXI(10) + 2048 + 123 && f.y == FXI(64) + 3072 && f.z == FXI(20) + 2048 && f.rx == 0 && f.rz == -1);
    CHECK(!sign_face(B_STONE, &ents[0], 123, &f));

    /* the letters: spaces left out, each line centred, four lines over 0.4 block, all on the board */
    put_sign_text(&ents[0], 0, "Hi there");
    put_sign_text(&ents[0], 3, "XXXXXXXXXXXXXXX");
    n = sign_glyphs(&ents[0], gl);
    CHECK(n == 7 + 15);
    CHECK(gl[0].x == -8 * SIGN_GLYPH_W / 2 && gl[0].y == SIGN_GLYPH_H && gl[0].g == 'H' - 32);
    CHECK(gl[2].x == gl[0].x + 3 * SIGN_GLYPH_W && gl[2].g == 't' - 32);
    CHECK(gl[7].y == -2 * SIGN_GLYPH_H && gl[7].x == -15 * SIGN_GLYPH_W / 2);
    for (i = 0; i < n; i++) {
        CHECK(gl[i].x >= -2048 && gl[i].x + SIGN_GLYPH_W <= 2048);          /* inside the one-block board */
        CHECK(gl[i].y >= -1024 && gl[i].y + SIGN_GLYPH_H <= 1024);          /* and its half block of height */
    }

    /* which signs: written, near, seen, nearest first, the nearest few; four air spots by the eye */
    dir = 0;
    for (i = 0; i < 4; i++) {
        static const int OFF[4][3] = { { 3, 0, 0 }, { -2, 0, 0 }, { 0, 0, 5 }, { 0, 0, -7 } };
        spot[i][0] = ex + OFF[i][0]; spot[i][1] = ey; spot[i][2] = ez + OFF[i][2];
        was[i] = world_get(s.w, spot[i][0], spot[i][1], spot[i][2]);
        if (was[i] == B_AIR) dir++;
    }
    if (dir == 4) {
        memset(ents, 0, sizeof(ents));
        for (i = 0; i < 4; i++) {
            BlockEnt *e = &ents[10 + i * 5];
            world_set(s.w, spot[i][0], spot[i][1], spot[i][2], wall);
            e->kind = ENT_SIGN; e->x = spot[i][0]; e->y = (uint8_t)spot[i][1]; e->z = spot[i][2];
            put_sign_text(e, 1, "Voxel X");
        }
        ents[2].kind = ENT_SIGN; ents[2].x = ex + 1; ents[2].y = (uint8_t)ey; ents[2].z = ez;   /* blank, and no sign block */
        ents[3].kind = ENT_CHEST; ents[3].x = ex; ents[3].y = (uint8_t)ey; ents[3].z = ez + 1;
        s.ents = ents; s.decor = NULL;            /* 1.9: its own block entities, not the app's list */
        world_cull(s.w, ex, ey, ez);
        n = sign_nearest(&s, NULL, 10, 8, pick);
        CHECK(n == 4);
        CHECK(pick[0] == 15 && pick[1] == 10 && pick[2] == 20 && pick[3] == 25);   /* 2, 3, 5 then 7 blocks off */
        CHECK(sign_nearest(&s, NULL, 6, 8, pick) == 3);
        CHECK(sign_nearest(&s, NULL, 10, 2, pick) == 2 && pick[0] == 15 && pick[1] == 10);
        view_set(&v, 0, 0, 3824, 2868);                                       /* looking south, +z */
        n = sign_nearest(&s, &v, 10, 8, pick);
        CHECK(n == 1 && pick[0] == 20);                                      /* the others are beside or behind */
        put_sign_text(&ents[10], 0, "");
        memset(ents[15].s, 0, sizeof(ents[15].s));                         /* rubbed out: no longer drawn */
        CHECK(sign_nearest(&s, NULL, 10, 8, pick) == 3 && pick[0] == 10);
        for (i = 0; i < 4; i++) world_set(s.w, spot[i][0], spot[i][1], spot[i][2], was[i]);
        world_cull(s.w, ex, ey, ez);
    } else printf("dsi 0.8.3: no open spots by the eye, sign picking not checked\n");

    /* the fishing line: facing south, level, the bobber 5 blocks ahead and its top a block down */
    s.yaw = 0; s.pitch = 0; s.fov = 70;
    memset(&a, 0, sizeof(a));
    a.from = ARROW_BOBBER; a.age = 1;
    a.x = s.ex; a.y = s.ey - FXI(1) - 492; a.z = s.ez + FXI(5);
    CHECK(rod_line(&s, &a, tip, q));
    for (k = 0; k < 3; k++) {
        CHECK((q[0][k] + q[1][k]) / 2 - tip[k] <= 1 && (q[0][k] + q[1][k]) / 2 - tip[k] >= -1);
        for (i = 0; i < 4; i++) CHECK(q[i][k] / 4 < 32768 && q[i][k] / 4 >= -32768);   /* v16 */
    }
    CHECK((q[2][0] + q[3][0]) / 2 <= 2 && (q[2][0] + q[3][0]) / 2 >= -2);
    CHECK((q[2][1] + q[3][1]) / 2 - -FXI(1) <= 2 && (q[2][1] + q[3][1]) / 2 - -FXI(1) >= -2);
    CHECK(q[2][2] == -FXI(5) && q[0][2] == -819);
    {   /* about 1.5 pixels wide at each end: 0.0073 block a pixel per block of depth */
        int32_t wa = (q[1][0] - q[0][0]) * (q[1][0] - q[0][0]) + (q[1][1] - q[0][1]) * (q[1][1] - q[0][1]);
        int32_t wb = (q[2][0] - q[3][0]) * (q[2][0] - q[3][0]) + (q[2][1] - q[3][1]) * (q[2][1] - q[3][1]);
        CHECK(wb > 180 * 180 && wb < 260 * 260);                           /* 1.5 px at 5 blocks is 0.055 block = 224 */
        CHECK(wa >= 4 && wa < 16 * 16);
        /* across the line as it shows on screen */
        int64_t dot = (int64_t)(q[2][0] - q[3][0]) * ((q[2][0] + q[3][0]) / 2 * 4096 / FXI(5) - tip[0] * 4096 / 819)
                    + (int64_t)(q[2][1] - q[3][1]) * ((q[2][1] + q[3][1]) / 2 * 4096 / FXI(5) - tip[1] * 4096 / 819);
        CHECK(dot < 50000 && dot > -50000);                                 /* |width| x |run| is about 1,000,000 */
    }
    a.vz = 1; a.pad = BOB_WATER;                                             /* a bite: the bobber ducks */
    CHECK(BOBBER_BITING(&a) && rod_line(&s, &a, tip, q));
    CHECK((q[2][1] + q[3][1]) / 2 + FXI(1) + 480 <= 2 && (q[2][1] + q[3][1]) / 2 + FXI(1) + 480 >= -2);
    a.vz = 0; a.pad = 0;
    s.fov = 20;                                                              /* zoomed: thinner, the same number of pixels */
    CHECK(rod_line(&s, &a, tip, q) && (q[2][0] - q[3][0]) * (q[2][0] - q[3][0]) < 70 * 70);
    s.fov = 70;
    s.yaw = 16384;                                                           /* facing east: ahead is +x */
    a.x = s.ex + FXI(5); a.z = s.ez;
    CHECK(rod_line(&s, &a, tip, q) && q[2][2] == -FXI(5));
    s.yaw = 0;
    a.x = s.ex; a.z = s.ez - FXI(3);                                         /* behind: cut off in front of the eye */
    CHECK(rod_line(&s, &a, tip, q) && q[2][2] <= -690 && q[2][2] >= -710);
    a.z = s.ez + FXI(40);                                                    /* too far for the DSi's vertex range */
    CHECK(!rod_line(&s, &a, tip, q));
    a.z = s.ez + FXI(5); a.from = ARROW_PLAYER;
    CHECK(!rod_line(&s, &a, tip, q));
    printf("dsi 0.8.3 sign writing and fishing line ok\n");
}

/* 0.9: the world picker (Info, Rename, Delete with its confirm step) and, on the PC, key bindings */
static void test_app09(const Platform *p)
{
    const char *w9 = "build/t_app/w09";
    WorldInfo wi, wa;
    Input in;
    int i;
    /* on a folder of its own: path tricks, a folder that is no world, rename, info, delete */
    CHECK(system("mkdir -p build/t_app/w09/c && cp -r build/t_app/saves/world1 build/t_app/w09/a"
                 " && cp -r build/t_app/saves/world1 build/t_app/w09/b && echo keep > build/t_app/w09/c/x.txt"
                 " && cd build/t_app/w09/b && echo n > notes.txt && echo m > map_3.dat && echo m > map_4.tmp"
                 " && echo r > r.9.9.tmp && echo l > level.bak && echo p > replay.orp") == 0);
    CHECK(!app_world_folder_ok("") && !app_world_folder_ok(".") && !app_world_folder_ok(".."));
    CHECK(!app_world_folder_ok("../x") && !app_world_folder_ok("a/b") && !app_world_folder_ok("a\\b"));
    CHECK(!app_world_folder_ok("c:") && !app_world_folder_ok(".hidden") && app_world_folder_ok("world 2"));
    CHECK(app_world_delete(w9, "../saves") == 0 && app_world_delete("build", "t_app") == 0);
    CHECK(app_world_delete(w9, "c") == 0 && system("test -f build/t_app/w09/c/x.txt") == 0);   /* no world: kept */
    CHECK(app_world_info("build/t_app/saves", "world1", &wi));
    CHECK(app_world_info(w9, "a", &wa) && wa.m.seed == wi.m.seed && wa.bytes > 0 && wa.files >= 3 && !wa.replay);
    CHECK(!app_world_info(w9, "c", &wa) && !app_world_info(w9, "..", &wa));
    CHECK(app_world_rename(w9, "a", "My Base"));
    CHECK(app_world_info(w9, "a", &wa) && !strcmp(wa.m.name, "My Base") && wa.m.seed == wi.m.seed
          && wa.m.creative == wi.m.creative && wa.m.gen_version == wi.m.gen_version);
    CHECK(!app_world_rename(w9, "a", "") && !app_world_rename(w9, "a", "   ") && !app_world_rename(w9, "a", "x/y"));
    CHECK(!app_world_rename(w9, "a", "123456789012345678901234") && !app_world_rename(w9, "../w09/a", "x"));
    CHECK(app_world_info(w9, "b", &wa) && wa.replay);
    CHECK(app_world_delete(w9, "b") == 2);            /* every file of the world, and nothing else */
    CHECK(system("test -f build/t_app/w09/b/notes.txt && test $(ls -A build/t_app/w09/b | wc -l) -eq 1") == 0);
    CHECK(app_world_delete(w9, "a") == 1 && system("test ! -e build/t_app/w09/a") == 0);
    CHECK(system("test -f build/t_app/saves/world1/world.meta") == 0);

    /* from the title: Play, the "..." of the world played last (the folder "moved"): Rename, Delete */
    CHECK(system("touch -d '1 hour' build/t_app/saves/moved/level.oww") == 0);
    tap_play();
    tap(236, 61);                                    /* ... on the first world */
    dump("build/t_app/world_info.raw", is_ds ? bot_px : top_px);
    tap(210, 82);                                    /* Rename */
    if (is_ds) {
        for (i = 0; i < 10; i++) tap(172, 154);      /* Del */
        tap(139, 102); tap(211, 76); tap(163, 128); tap(67, 76);   /* h o m e */
        dump("build/t_app/rename.raw", top_px);      /* the name up top, the keyboard below */
        tap(222, 17);                                /* Save */
    } else {
        for (i = 0; i < 10; i++) press(K_BACK);      /* Backspace */
        type("home");
        dump("build/t_app/rename.raw", top_px);
        press(K_OK);                                 /* Enter */
    }
    CHECK(app_world_info("build/t_app/saves", "moved", &wa)
          && (!strcmp(wa.m.name, "home") || !strcmp(wa.m.name, "HOME")));   /* the DSi keeps the sign's Caps */
    CHECK(system("cd build/t_app/saves/moved && echo m > map_7.dat && echo m > map_8.tmp && echo r > r.0.0.bak") == 0);
    tap(210, 114);                                   /* Delete */
    tap(70, 126);                                    /* Keep it */
    CHECK(system("test -f build/t_app/saves/moved/world.meta") == 0);
    tap(210, 114);                                   /* Delete */
    tap(180, 126);                                   /* Delete, for good */
    CHECK(system("test ! -e build/t_app/saves/moved && test -f build/t_app/saves/world1/world.meta") == 0);
    tap(38, 177);                                    /* Back to the title */
    printf("world picker ok\n");

    /* key bindings: Settings, Controls; the keys sit in two columns of six under look speed and invert.
     * 0.9.4: on their own Keys tab (the last, PC only), two columns of seven */
    tap_settings();                                   /* Settings */
    tab(is_ds ? 1 : 6);
    memset(&in, 0, sizeof(in));
    if (is_ds) {                                     /* the DSi's buttons stay fixed: no keys there */
        tap(108, 155);
        in.key = 'J';
        frame(&in);
        CHECK(setting("key_jump") == -99 && app_key_of(KA_JUMP) == 0x20);
        settings_back();
        printf("keys fixed on the DSi ok\n");
        return;
    }
    tap(108, 113);                                   /* Jump */
    in.key = 'J'; frame(&in);
    CHECK(setting("key_jump") == 'J' && (app_key_bits('J') & K_JUMP) && !(app_key_bits(0x20) & K_JUMP));
    tap(206, 73);                                    /* Fly, onto J: they swap */
    in.key = 'J'; frame(&in);
    CHECK(setting("key_fly") == 'J' && setting("key_jump") == 'F' && (app_key_bits('F') & K_JUMP));
    tap(206, 93);                                    /* Zoom, onto Enter: fixed, refused */
    in.key = 0x0D; frame(&in);
    CHECK(setting("key_zoom") == 'C');
    tap(108, 133);                                   /* Sneak, then Esc keeps it and stays in Settings */
    in.key = 0x1B; in.pressed = K_PAUSE | K_BACK; frame(&in);
    CHECK(setting("key_sneak") == 0x10);
    memset(&in, 0, sizeof(in));
    tap(206, 33);                                    /* Place, onto a left click over Reset keys */
    in.key = 1; in.ptr_down = 1; in.ptr_x = 206; in.ptr_y = 153; in.ptr_moved = 1;
    frame(&in);
    in.key = 0; in.ptr_down = 0; in.ptr_moved = 0;
    frame(&in);
    CHECK(setting("key_place") == 1 && setting("key_break") == 2 && setting("key_jump") == 'F');   /* Reset untouched */
    dump("build/t_app/keys.raw", top_px);            /* the Keys tab, to look at */
    CHECK(app_bind_key(KA_ZOOM, '5') == 0 && app_bind_key(KA_ZOOM, 0x26) == 0 && app_bind_key(KA_COUNT, 'Q') == 0);
    CHECK(!strcmp(app_key_name(0x20), "Space") && !strcmp(app_key_name('Q'), "Q") && !strcmp(app_key_name(0x71), "F2"));
    settings_back();
    app_init(p);                                     /* kept in settings.txt */
    CHECK(app_key_of(KA_PLACE) == 1 && app_key_of(KA_BREAK) == 2 && app_key_of(KA_FLY) == 'J');
    CHECK((app_key_bits(1) & K_PLACE) && (app_key_bits(2) & K_BREAK) && (app_key_bits(0x1B) & K_BACK));
    frame(NULL);
    tap_settings();                                   /* Settings, Keys, Reset keys */
    tab(6);
    tap(206, 153);
    CHECK(setting("key_jump") == 0x20 && setting("key_place") == 2 && setting("key_fly") == 'F');
    CHECK(app_bind_key(KA_JUMP, 'J') == 1);          /* a doubled key in the file: 0.9.2: only that pair goes back */
    settings_back();
    {
        FILE *f = fopen("build/t_app/settings.txt", "a");
        CHECK(f);
        fputs("key_fly=87\n", f);                    /* W, which Forward has */
        fclose(f);
    }
    app_init(p);
    CHECK(app_key_of(KA_JUMP) == 'J' && app_key_of(KA_FLY) == 'F' && app_key_of(KA_FORWARD) == 'W');
    frame(NULL);
    printf("key bindings ok\n");
}

/* 1.2: the new menus: the username (typed, kept, in every world opened, and left alone when never set), a named world
 * with a typed seed, the worlds newest first, and the scene behind the menus on each layout */
static void type_ds(const char *t)                   /* on the touch keyboard, small letters and digits */
{
    static const char *const ROWS[4] = { "1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm,.?" };
    int j;
    for (; *t; t++) for (j = 0; j < 4; j++) {
        const char *k = strchr(ROWS[j], *t);
        if (k) tap(8 + (int)(k - ROWS[j]) * 24 + 11, 38 + j * 26 + 12);
    }
}
static void wait_scene(void)
{
    int i;
    for (i = 0; i < 20000 && app_backdrop() != 2; i++) frame(NULL);
    CHECK(app_backdrop() == 2);
}
/* 1.3.2 (PC): sharp block icons. The 3D blocks are listed, not drawn into the canvas, and what the menus draw over them
 * later (a stack's count) is drawn on the canvas, so the screen puts it back on top; unmakeable recipes are dimmed */
static void test_sharp132(void)
{
    const AppIcon *ic;
    const uint16_t (*under)[256];
    Sim *s;
    int n, i, j, k, stone = -1, stair = -1, over = 0, white = 0, dim = 0, same = 1;
    app_sharp_icons(1);
    new_world(0);
    load_world();
    s = app_sim();
    s->who[0].inv.s[0].item = B_STONE; s->who[0].inv.s[0].count = 37;
    s->who[0].inv.s[1].item = B_COBBLE_STAIRS; s->who[0].inv.s[1].count = 1;
    frame(NULL);
    n = app_icons(&ic, &under);
    for (i = 0; i < n; i++) {
        if (ic[i].item == B_STONE && stone < 0) stone = i;
        if (ic[i].item == B_COBBLE_STAIRS && stair < 0) stair = i;
    }
    CHECK(stone >= 0 && stair >= 0);                  /* both in the toolbar */
    if (stone >= 0) for (j = 0; j < 16; j++) for (i = 0; i < 16; i++) {
        int x = ic[stone].x + i, y = ic[stone].y + j;
        uint16_t p = top_px[y * 256 + x];
        if (x < 0 || y < 0 || x >= 256 || y >= 192) continue;
        if (p != under[stone][j * 16 + i]) { over++; white += (p & 0x7FFF) == 0x7FFF; }
    }
    CHECK(over > 0 && white > 0);                     /* "37" was drawn after the icon: it goes back on top */
    if (stair >= 0) for (j = 0; j < 16; j++) for (i = 0; i < 16; i++) {
        int x = ic[stair].x + i, y = ic[stair].y + j;
        if (x >= 0 && y >= 0 && x < 256 && y < 192) same &= top_px[y * 256 + x] == under[stair][j * 16 + i];
    }
    CHECK(same);                                      /* one of a stack shows no count, and the icon itself isn't in the canvas */
    press(K_CRAFT);                                   /* Craft: what can't be made yet is dimmed */
    tap(30, 12);                                      /* the Craft tab (the screen opens on the last one) */
    frame(NULL);
    n = app_icons(&ic, &under);
    for (k = 0; k < n; k++) dim += ic[k].dim;
    printf("  craft: %d icons, %d dimmed\n", n, dim);
    CHECK(n > 10 && dim > 0);
    press(K_CRAFT);
    press(K_PAUSE);
    tap(128, 158);                                    /* Save and Quit */
    app_sharp_icons(0);
    frame(NULL);
    CHECK(!app_icons(&ic, &under));
    printf("1.3.2 sharp icons: counts on top, unmakeable ones dimmed ok\n");
}

static void test_menus12(const Platform *p)
{
    WorldInfo wi;
    const char *last;
    int i, before = app_text_clipped(&last), diff = 0;
    char was[PLAYER_NAME_MAX];
    CHECK(system("rm -rf build/t_app && mkdir -p build/t_app") == 0);
    app_init(p);
    frame(NULL);
    CHECK(!strcmp(app_username(), "Player") && app_backdrop() == (is_ds ? 2 : 1));   /* the PC's menus are up before the scene is; the DSi's scene is there at once */
    /* never set: a world made keeps "Player" */
    new_world(0);
    load_world();
    {   /* 1.3: the line under the held tool on the DSi's bottom screen read "eft: 1561/1561" */
        Sim *sm = app_sim();
        Slot keep = sm->who[0].inv.s[sm->who[0].inv.sel];
        char line[64];
        sm->who[0].inv.s[sm->who[0].inv.sel].item = I_DIAMOND_PICK; sm->who[0].inv.s[sm->who[0].inv.sel].count = 1; sm->who[0].inv.s[sm->who[0].inv.sel].used = 0;
        CHECK(app_uses_line(line, sizeof(line)) && !strcmp(line, "Uses: 1561/1561"));
        sm->who[0].inv.s[sm->who[0].inv.sel].item = B_DIRT;
        CHECK(!app_uses_line(line, sizeof(line)));
        sm->who[0].inv.s[sm->who[0].inv.sel] = keep;
    }
    strcpy(was, app_sim()->player_list[0].name);
    CHECK(!strcmp(was, "Player"));
    press(K_PAUSE);
    CHECK(is_ds ? sc.hold && !sc.draw3d : sc.draw3d && sc.w && sc.veil > 0 && !sc.show_hand && !sc.has_target);   /* the world stays up behind */
    tap(128, 158);                                   /* Save and Quit */
    /* the profile: a name of more than 15 letters is cut, Cancel keeps the old one */
    tap(20, 177);
    if (is_ds) { type_ds("mason1"); tap(222, 154); } else { type("mason1"); press(K_PAUSE | K_BACK); }
    CHECK(!strcmp(app_username(), "Player"));
    tap(20, 177);
    if (is_ds) { type_ds("mason12345678901234"); dump("build/t_app/profile.raw", bot_px); tap(222, 17); }
    else { type("mason12345678901234"); dump("build/t_app/profile.raw", top_px); press(K_OK); }
    CHECK(!strcmp(app_username(), is_ds && strcmp(app_username(), "mason1234567890") ? "MASON1234567890" : "mason1234567890"));
    strcpy(was, app_username());
    app_init(p);                                     /* kept in settings.txt */
    frame(NULL);
    CHECK(!strcmp(app_username(), was));
    /* the world from before takes it when opened, and saves it */
    tap_play();
    tap_world(0);
    load_world();
    CHECK(!strcmp(app_sim()->player_list[0].name, was) && app_sim()->player_list[0].id == 1 && app_sim()->nplayers == 1);
    press(K_PAUSE);
    tap(128, 158);
    CHECK(system("sed -i /username/d build/t_app/settings.txt") == 0);
    app_init(p);
    frame(NULL);
    CHECK(!strcmp(app_username(), "Player"));
    tap_play();
    tap_world(0);
    load_world();
    CHECK(!strcmp(app_sim()->player_list[0].name, was));   /* no username here: the world's own name stays */
    press(K_PAUSE);
    tap(128, 158);
    /* a world with a name and a seed of our own */
    create_open();
    if (is_ds) {
        tap(150, 36);                                /* Name */
        for (i = 0; i < 8; i++) tap(172, 154);
        type_ds("lake 7"); tap(222, 17);
        tap(120, 103);                               /* Seed: the number pad */
        for (i = 0; i < 9; i++) tap(60, 38 + 3 * 36 + 16);   /* Del */
        tap(128, 54); tap(195, 54); tap(61, 90);     /* 2 3 4 */
        tap(222, 17);
    } else {
        for (i = 0; i < 8; i++) press(K_BACK);
        type("lake7");
        tap(100, 103);                               /* Seed */
        for (i = 0; i < 9; i++) press(K_BACK);
        type("2x34");                                /* numbers only */
    }
    for (i = 0; i < 80; i++) frame(NULL);          /* the seed's map fills in */
    dump("build/t_app/create.raw", is_ds ? bot_px : top_px);
    create_go();
    load_world();
    CHECK(app_world_info("build/t_app/saves", "world2", &wi) && wi.m.seed == 234 && wi.m.gen_version == GEN_VERSION && !wi.m.creative);
    CHECK(!strcmp(wi.m.name, "lake7") || !strcmp(wi.m.name, "LAKE7"));
    press(K_PAUSE);
    tap(128, 158);
    /* newest first: the older one goes on top once it was played last */
    CHECK(system("touch -d '1 hour' build/t_app/saves/world1/level.oww") == 0);
    tap_play();
    tap(236, 61);
    tap(210, 44);                                    /* Play */
    load_world();
    CHECK(sc.w->seed != 234);
    press(K_PAUSE);
    tap(128, 158);
    /* 1.9.8: no Terrain row: Beta and Classic lands are off the list for now, so every new world is the newest */
    create_open();
    create_go();
    load_world();
    CHECK(app_world_info("build/t_app/saves", "world3", &wi) && wi.m.gen_version == GEN_VERSION && sc.w->gen == GEN_VERSION);
    press(K_PAUSE);
    tap(128, 158);
    /* 1.8.3: World settings, from the New World screen and from the pause menu */
    {
        const char *cl;
        int c0 = app_text_clipped(&cl);
        create_open();
        tap(210, 12);                                /* World settings, top right */
        frame(NULL);
        tap(170, 51);                                /* Monsters: Off */
        tap(128, 178);                               /* Back */
        create_go();
        load_world();
        CHECK(app_sim()->rules[RULE_MONSTERS] == 0 && app_sim()->rules[RULE_HUNGER] == 1);
        press(K_PAUSE);
        tap(128, 98);                                /* World settings */
        frame(NULL);
        tap(230, 51);                                /* Monsters: On */
        frame(NULL); frame(NULL);
        tap(128, 178);                               /* Back to the pause menu */
        CHECK(app_sim()->rules[RULE_MONSTERS] == 1);
        CHECK(app_text_clipped(&cl) == c0);
        tap(128, 158);
        printf("1.8.3 World settings ok: monsters off for a new world, back on from the pause menu\n");
    }
    /* the scene behind the menus. DSi: a picture that is part of the program (make test's title_pic check looks at it); PC: the camera turns, unless the
     * setting holds it still */
    wait_scene();
    for (i = 0; i < 80; i++) frame(NULL);
    if (is_ds) {
        StillView v, v2;
        CHECK(!sc.draw3d && !sc.hold);
        for (i = 0; i < 5000; i++) {                 /* never past the picture's edges */
            still_view((uint32_t)i * 17, &v);
            CHECK(v.x >= 0 && v.x + 255 * v.step < STILL_W * 256 && v.top_y >= 0 && v.top_y + 191 * v.step < STILL_TOP * 256);
            CHECK(v.bot_y >= 0 && v.bot_y + 191 * (v.step / 2) < STILL_BOT * 256);
        }
        still_view(STILL_LOOP, &v); still_view(0, &v2);
        CHECK(v.x == v2.x && v.step == v2.step && v.top_y == v2.top_y && v.bot_y == v2.bot_y);   /* comes round without a jump */
        app_still_view(&v);
        CHECK(v.on);
        for (i = 0; i < 100; i++) frame(NULL);
        app_still_view(&v2);
        CHECK(v2.on && (v2.x != v.x || v2.step != v.step));
        CHECK(system("touch build/t_app/title.pic") == 0);   /* what 1.2 to 1.2.3 drew and kept on the card */
        app_init(p);
        CHECK(system("test ! -e build/t_app/title.pic") == 0);
        frame(NULL);                                 /* a cold start: there on the first frame, */
        app_still_view(&v);
        CHECK(app_backdrop() == 2 && v.on);
        new_world(0);                                /* while a world loads, */
        app_still_view(&v);
        CHECK(v.on);
        load_world();
        app_still_view(&v);
        CHECK(!v.on);
        press(K_PAUSE);
        tap(128, 158);
        app_still_view(&v);
        CHECK(v.on);                                 /* and at once when it is left, however soon it was opened */
    } else {
        uint16_t yaw;
        CHECK(sc.draw3d && sc.w && sc.veil > 0 && sc.veil < 128 && !sc.mobs && !sc.show_hand);
        yaw = sc.yaw;
        for (i = 0; i < 100; i++) frame(NULL);
        CHECK(sc.yaw != yaw);
        tap_settings(); tab(3); tap_row(2);          /* World: Moving menu background, off (1.3.2: under the parity check) */
        CHECK(setting("movingmenu") == 0);
        yaw = sc.yaw;
        for (i = 0; i < 100; i++) frame(NULL);
        CHECK(sc.yaw == yaw);
        tap_row(2);
        CHECK(setting("movingmenu") == 1);
        settings_back();
        for (i = 0; i < 256 * 192; i++) diff += !(top_px[i] & 0x8000);
        CHECK(diff > 20000);                         /* the canvas lets it through */
    }
    i = app_text_clipped(&last) - before;
    if (i) printf("clipped text: %d, last \"%s\"\n", i, last ? last : "");
    CHECK(i == 0);
    printf("1.2 menus ok: username, named world with its seed, newest first, the scene behind\n");
}

/* 0.9.1: sound. Every effect is made and is neither silent nor clipped; a scripted run gives the events the
 * speakers need (the instrument by the block below a note block); the run's digest is still the old one; the
 * mixer stays in range with every voice busy */
static int snd_seen(const Sim *s, int id, int *arg)          /* how many of this tick's events are id */
{
    int i, n = 0;
    for (i = 0; i < s->snd_n; i++) if (s->snd[i].id == id) { n++; if (arg) *arg = s->snd[i].arg; }
    return n;
}
static int snd_run(World *w, Sim *s, SimIn *in, int ticks, int id, int *arg)   /* ticks, counting events id */
{
    int n = 0;
    while (ticks-- > 0) {
        memset(s->mob, 0, sizeof(s->mob));                    /* nothing walks in to get in the way */
        sim_step(w, s, in);
        n += snd_seen(s, id, arg);
    }
    return n;
}
static int snd_aim(World *w, Player *p, int32_t x, int32_t y, int32_t z)   /* the pitch that looks at x,y,z */
{
    int pitch;
    for (pitch = -16000; pitch <= 16000; pitch += 100) {
        RayHit r;
        p->pitch = (int16_t)pitch;
        r = player_raycast(w, p);
        if (r.hit && r.x == x && r.y == y && r.z == z) return pitch;
    }
    return 0;
}
static void test_sound091(void)
{
    static Sim s;
    static int16_t out[16384];
    World *w = (World *)malloc(sizeof(World)), *d = (World *)malloc(sizeof(World));
    void *wm = malloc(world_mem_size(2, 6000)), *dm = malloc(world_mem_size(1, 60));
    SimIn in;
    SoundEv ev[20];
    uint32_t bytes = 0, len, rate;
    int f, i, k, n, arg = -1, lo = 0, hi = 0, nz = 0;
    int32_t dx, dy, dz;

    sound_init(16384);
    for (f = 0; f < sound_fx_count(); f++) {                /* each one there, loud enough, never past full scale */
        const int16_t *pcm = sound_fx_pcm(f, &len, &rate);
        int peak = 0;
        uint32_t sum = 0;
        CHECK(pcm && len >= 64 && rate >= 4000 && rate <= 22050);
        for (k = 0; k < (int)len; k++) {
            int a = pcm[k] < 0 ? -pcm[k] : pcm[k];
            if (a > peak) peak = a;
            sum += (uint32_t)a;
        }
        if (peak < 8000 || peak > 32000 || sum / len < 150) printf("FAIL effect %s: peak %d mean %u\n", sound_fx_name(f), peak, sum / len);
        CHECK(peak >= 8000 && peak <= 32000 && sum / len >= 150);
        bytes += len * 2;
    }
    CHECK(bytes <= sound_fx_bytes() && sound_fx_bytes() - bytes < 8192);   /* the rain loop is cut a little short of its block */
    for (k = SND_STEP; k < SND_DISC; k++) CHECK(sound_fx_of(k, k == SND_MOB_IDLE ? MOB_PIG : 0) >= 0);

    /* the run: a stone floor */
    world_init(w, wm, 2, 6000);
    world_reset(w, 4242, NULL);
    while (world_stream(w, 1)) { }
    for (dz = -6; dz < 24; dz++) for (dx = -6; dx < 24; dx++) {
        world_set(w, dx, 100, dz, B_STONE);
        for (dy = 101; dy < 106; dy++) world_set(w, dx, dy, dz, 0);
    }
    while (world_stream(w, 1)) { }
    sim_init(&s, 0);
    s.machine = OW_DSI;                                     /* 2.1: this world is too small for a PC's living land */
    s.time = 1000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(2) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    memset(&in, 0, sizeof(in));
    snd_run(w, &s, &in, 2, 0, NULL);
    in.fwd = 1;                                             /* footsteps on stone */
    n = snd_run(w, &s, &in, 30, SND_STEP, &arg);
    CHECK(n >= 2 && arg == MAT_STONE);
    in.fwd = 0;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.z = FXI(2) + 2048; s.who[0].pl.vx = s.who[0].pl.vz = 0;
    snd_run(w, &s, &in, 2, 0, NULL);
    memset(&s.who[0].inv.s[0], 0, sizeof(Slot));                   /* place planks on the floor: a wooden sound */
    s.who[0].inv.s[0].item = B_PLANKS; s.who[0].inv.s[0].count = 4;
    in.sel = 0;
    in.pitch = (int16_t)snd_aim(w, &s.who[0].pl, 8, 100, 4);
    CHECK(in.pitch != 0);
    in.press = in.held = SIM_PLACE;
    n = snd_run(w, &s, &in, 1, SND_PLACE, &arg);
    in.press = in.held = 0;
    CHECK(n == 1 && arg == MAT_WOOD && state_base(world_get(w, 8, 101, 4)) == B_PLANKS);
    in.pitch = (int16_t)snd_aim(w, &s.who[0].pl, 8, 101, 4);       /* dig it out: knocks, then the break */
    in.held = SIM_BREAK;
    for (i = 0, n = k = 0; i < 400 && world_get(w, 8, 101, 4) != B_AIR; i++) {
        k += snd_run(w, &s, &in, 1, SND_DIG, NULL);
        n += snd_seen(&s, SND_BREAK, &arg);
    }
    in.held = 0;
    CHECK(world_get(w, 8, 101, 4) == B_AIR && n == 1 && arg == MAT_WOOD && k >= 2);
    s.who[0].pl.y = FXI(110); s.who[0].fall_top = s.who[0].pl.y;                 /* a fall that hurts */
    CHECK(snd_run(w, &s, &in, 40, SND_HURT, NULL) >= 1 && s.who[0].health < 100);
    world_set(w, 20, 101, 20, B_AIR);                       /* TNT, well away: the fuse, then the blast */
    CHECK(tnt_prime(w, &s, 20, 101, 20, 10));
    CHECK(snd_seen(&s, SND_FUSE, NULL) == 1);
    CHECK(snd_run(w, &s, &in, 30, SND_EXPLODE, NULL) == 1);
    /* a note block on stone is a bass drum; on planks, a bass */
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(4) + 2048; s.who[0].pl.vx = s.who[0].pl.vy = s.who[0].pl.vz = 0;
    s.who[0].fall_top = s.who[0].pl.y; s.who[0].health = 100;
    sim_set_block(w, &s, 8, 101, 6, B_NOTE_BLOCK);
    memset(&s.who[0].inv.s[0], 0, sizeof(Slot));
    snd_run(w, &s, &in, 2, 0, NULL);
    in.pitch = (int16_t)snd_aim(w, &s.who[0].pl, 8, 101, 6);
    in.press = SIM_PLACE;
    n = snd_run(w, &s, &in, 1, SND_NOTE, &arg);
    in.press = 0;
    CHECK(n == 1 && arg >> 5 == INSTR_BASS_DRUM && (arg & 31) == 1 && !strcmp(sound_fx_name(sound_fx_of(SND_NOTE, arg)), "bass drum"));
    sim_set_block(w, &s, 8, 100, 6, B_PLANKS);
    in.press = SIM_PLACE;
    n = snd_run(w, &s, &in, 1, SND_NOTE, &arg);
    in.press = 0;
    CHECK(n == 1 && arg >> 5 == INSTR_BASS && (arg & 31) == 2 && !strcmp(sound_fx_name(sound_fx_of(SND_NOTE, arg)), "bass"));
    /* sounds are not part of the game state: the scripted run still gives the old digest */
    world_init(d, dm, 1, 60);
    CHECK(sim_selftest(d) == 0x6746CFADu);   /* 1.9.8: was D4177FCF, plain items start at 1024, health and damage count to 100 and new ores moved state ids. 1.8.4: was 1EADDABA, the grave moved state ids and no monster comes in view. 1.8.2: was 6B2F6940, the campfire moved state ids. 1.7.4: was 0367B9B1, new state ids. 1.7.3: was 48F49275, new state ids. 1.6.3: was 55FF4030, new state ids. 1.5: was 4208B6E8 (1.4.1), new state ids. 1.4.1: was 06EEEA0A (1.4), 722D02C0 (1.3); new state ids */   /* 1.3: was 85BD1238; the 27 new blocks moved the non-default state ids (the
                                               * same run with 1.2.5's drops gives this too). 0.9.7: was 8C161A52; the huge mushroom blocks moved the non-default state ids
                                               * (that alone gives this; the 0.9.7 rules change nothing in the run). 0.9.3: was
                                               * 955D3B09; the locked chest moved them */

    /* the mixer: every voice busy at full volume, with rain, music and a disc, stays in range */
    sound_set_volume(100, 100, 100);
    sound_listen(FXI(8), FXI(102), FXI(4));
    memset(ev, 0, sizeof(ev));
    for (i = 0; i < 20; i++) { ev[i].id = (uint8_t)(i & 1 ? SND_EXPLODE : SND_THUNDER); ev[i].x = 8; ev[i].y = 101; ev[i].z = 4 + (i & 3); }
    sound_events(ev, 20);
    CHECK(sound_voices() == 16);
    ev[0].id = SND_DISC; ev[0].arg = 1;
    sound_events(ev, 1);
    CHECK(sound_disc(&dx, &dy, &dz) && dx == 8 && dz == 4);
    sound_rain(100);
    sound_mix(out, 16384);
    for (i = 0; i < 16384; i++) {
        if (out[i] < lo) lo = out[i];
        if (out[i] > hi) hi = out[i];
        nz += out[i] != 0;
    }
    CHECK(lo >= -32767 && hi <= 32767 && hi > 10000 && lo < -10000 && nz > 16000);
    ev[0].arg = SND_DISC_STOP;
    sound_events(ev, 1);
    CHECK(!sound_disc(&dx, &dy, &dz));
    sound_rain(0);
    sound_music(SM_TITLE, 0, 0, 0);                         /* the title song comes after a second */
    for (i = nz = 0; i < 4; i++) { sound_mix(out, 16384); for (k = 0; k < 16384; k++) nz += out[k] != 0; }
    CHECK(nz > 8000);
    sound_music(SM_QUIET, 0, 0, 0);
    {                                                       /* 1.7.6: the surroundings: six loops of 8 KB or less, two at once */
        static const uint8_t ALL[6] = { 30, 90, 80, 70, 60, 50 }, NONE[6] = { 0 };
        int big = 0, a;
        for (a = 0; a < 6; a++) {
            const int16_t *pcm = sound_fx_pcm(sound_fx_count() - 6 + a, &len, &rate);
            big += !pcm || len * 2 > 8192;
        }
        CHECK(!big && !strcmp(sound_fx_name(sound_fx_count() - 6), "wind") && !strcmp(sound_fx_name(sound_fx_count() - 1), "cave air"));
        sound_surroundings(ALL);
        CHECK(sound_surroundings_on() == 2);
        for (i = nz = 0; i < 2; i++) { sound_mix(out, 16384); for (k = 0; k < 16384; k++) nz += out[k] != 0; }
        CHECK(nz > 8000);
        sound_surroundings(NONE);
        CHECK(sound_surroundings_on() == 0);
        printf("sound 1.7.6: the surroundings' six loops at 8 KB or less, two playing at once\n");
    }
    printf("sound 0.9.1: %d effects, %u KB, events ok\n", sound_fx_count(), (unsigned)(sound_fx_bytes() + 1023) / 1024);
    free(wm); free(dm); free(w); free(d);
}

/* 0.9.1: the soundtrack. Every song renders in full at 16384 Hz: its length in range, not silent, inside
 * the mixer's range, no clicks, silent at both ends, the same samples for the same seed whatever the chunk
 * size, and a different seed changes the details but not the length */
/* ---- 1.9.8: things that move ---- */
#include "../app/move.h"
typedef struct { int pos[4][3], uv[4][2], tex, face, light; } Mv198;   /* corners in 1/4096 blocks from the block's own corner */

static int mv198_mesh(World *w, int32_t x, int32_t y, int32_t z, int cells, Mv198 out[])   /* the faces the mesh has inside these cells */
{
    int n = 0, i, j, k, sy;
    for (sy = (int)y >> 4; sy <= ((int)y + cells - 1) >> 4; sy++) {
        const MeshChunk *m;
        for (m = world_column(w, x >> 4, z >> 4)->sec[sy]->mesh; m; m = m->next) for (i = 0; i < m->n; i++) {
            const Quad *q = &m->q[i];
            uint8_t pos[4][3], uv[4][2];
            int in = 1;                                                       /* corners and texels in quarter blocks */
            Mv198 *o = &out[n];
            if (IS_CHEST_TEX(QUAD_TEX(q)) && (q->face & QUAD_FINE)) {         /* 2.0: a chest, in sixteenths */
                uint16_t cp[4][3];
                chest_corners(q, cp, uv);
                for (j = 0; j < 4; j++) {
                    o->pos[j][0] = cp[j][0] * 256 - (x & 15) * 4096;
                    o->pos[j][1] = cp[j][1] * 256 + sy * 65536 - y * 4096;
                    o->pos[j][2] = cp[j][2] * 256 - (z & 15) * 4096;
                    for (k = 0; k < 3; k++) in &= o->pos[j][k] >= 0 && o->pos[j][k] <= 4096;
                    for (k = 0; k < 2; k++) o->uv[j][k] = uv[j][k];
                }
                o->tex = QUAD_TEX(q); o->face = QUAD_FACE(q); o->light = q->light;
                if (in) { CHECK(n < 60); n++; }
                continue;
            }
            quad_corners(q, pos, uv);
            for (j = 0; j < 4; j++) {
                o->pos[j][0] = pos[j][0] * 1024 - (x & 15) * 4096;
                o->pos[j][1] = pos[j][1] * 1024 + sy * 65536 - y * 4096;
                o->pos[j][2] = pos[j][2] * 1024 - (z & 15) * 4096;
                for (k = 0; k < 3; k++) in &= o->pos[j][k] >= 0 && o->pos[j][k] <= (k == 1 ? cells : 1) * 4096;
                for (k = 0; k < 2; k++) o->uv[j][k] = uv[j][k] * 4;
            }
            if (QUAD_FACE(q) == 2 && o->pos[0][1] == 0) in = 0;               /* the floor's top */
            o->tex = QUAD_TEX(q); o->face = QUAD_FACE(q); o->light = q->light;
            if (in) { CHECK(n < 60); n++; }
        }
    }
    return n;
}
static int mv198_near(int a, int b, int by) { return a - b <= by && b - a <= by; }
static int mv198_same(const Mv198 *a, const Mv198 *b, int by, int uv)      /* the same face, whichever corner comes first */
{
    int r, i, k;
    if (a->tex != b->tex || (uv && (a->face != b->face || a->light != b->light))) return 0;
    for (r = 0; r < 4; r++) {
        int ok = 1;
        for (i = 0; i < 4 && ok; i++) {
            for (k = 0; k < 3; k++) ok &= mv198_near(a->pos[i][k], b->pos[(i + r) & 3][k], by);
            if (uv) for (k = 0; k < 2; k++) ok &= a->uv[i][k] == b->uv[(i + r) & 3][k];
        }
        if (ok) return 1;
    }
    return 0;
}
static int mv198_all_in(const Mv198 *a, int na, const Mv198 *b, int nb, int by, int uv)   /* every face of a is one of b's */
{
    int i, j;
    for (i = 0; i < na; i++) {
        for (j = 0; j < nb && !mv198_same(&a[i], &b[j], by, uv); j++) { }
        if (j == nb) return 0;
    }
    return na;
}
static int mv198_drawn(World *w, int32_t x, int32_t y, int32_t z, Mv198 out[])   /* the moving faces, the same way */
{
    static MoveQuad q[MOVE_QUADS];
    Scene s;
    int n, i, j, k;
    memset(&s, 0, sizeof(s));
    s.w = w; s.ex = FXI(x); s.ey = FXI(y); s.ez = FXI(z);
    n = move_quads(&s, NULL, MOVE_QUADS, q);
    for (i = 0; i < n; i++) {
        for (j = 0; j < 4; j++) {
            for (k = 0; k < 3; k++) out[i].pos[j][k] = q[i].q[j][k];
            out[i].uv[j][0] = q[i].uv[j][0]; out[i].uv[j][1] = q[i].uv[j][1];
        }
        out[i].tex = q[i].tex; out[i].face = q[i].face; out[i].light = q[i].light;
    }
    return n;
}
static void mv198_box(const Mv198 *a, int n, int b[6])
{
    int i, j, k;
    for (k = 0; k < 3; k++) { b[k] = 1 << 30; b[3 + k] = -(1 << 30); }
    for (i = 0; i < n; i++) for (j = 0; j < 4; j++) for (k = 0; k < 3; k++) {
        if (a[i].pos[j][k] < b[k]) b[k] = a[i].pos[j][k];
        if (a[i].pos[j][k] > b[3 + k]) b[3 + k] = a[i].pos[j][k];
    }
}
static int mv198_boxes(const Mv198 *a, int na, const Mv198 *b, int nb, int by)
{
    int p[6], q[6], k, ok = 1;
    mv198_box(a, na, p); mv198_box(b, nb, q);
    for (k = 0; k < 6; k++) ok &= mv198_near(p[k], q[k], by);
    return ok;
}
static void mv198_noise(Sim *s, int id, int arg, int32_t x, int32_t y, int32_t z)
{
    s->snd_n = 1;
    s->snd[0].id = (uint8_t)id; s->snd[0].arg = (uint8_t)arg; s->snd[0].x = x; s->snd[0].y = (int16_t)y; s->snd[0].z = z;
}

static void test_moving198(void)
{
    static const char *FACE[4] = { "south", "north", "east", "west" };
    static Sim s, t;
    static Mv198 was[64], now[64], mv[MOVE_QUADS];
    static uint16_t still[256], px[256], last[256];
    World *w = (World *)malloc(sizeof(World)), *v = (World *)malloc(sizeof(World));
    void *wm = malloc(world_mem_size(2, 6000)), *vm = malloc(world_mem_size(2, 6000));
    SimIn in;
    int k, f, h, i, j, st, open, nw, nn, nm, most = 0;
    int32_t x = 8, y = 101, z = 6, dx, dy, dz;

    /* pictures: each step only moves the still picture's own texels about, at every size; it never stands still, and the
     * last step runs into the first */
    for (k = 0; k < FLOW_KINDS; k++) {
        static const int SIZE[4] = { 8, 16, 32, 64 };
        int bytes = 0;
        CHECK(FLOWS[k].steps <= FLOW_MOST && flow_step(k, 0) == 0
              && flow_step(k, (uint32_t)(FLOWS[k].ms * FLOWS[k].steps)) == 0 && flow_step(k, (uint32_t)FLOWS[k].ms * 3) == 3);
        for (j = 0; j < 4; j++) for (st = 0; st < FLOWS[k].steps; st++) for (i = 0; i < SIZE[j] * SIZE[j]; i++) {
            int from = flow_from(k, st, SIZE[j], i % SIZE[j], i / SIZE[j]);
            CHECK(from < SIZE[j] * SIZE[j] && (from >= 0 || k == FLOW_FIRE));
        }
        tex_generate(FLOWS[k].tex, still);
        flow_pixels(k, FLOWS[k].steps - 1, still, last);
        for (st = 0; st < FLOWS[k].steps; st++) {
            int moved = 0;
            flow_pixels(k, st, still, px);
            for (i = 0; i < 256; i++) moved += px[i] != last[i];
            CHECK(moved > (k == FLOW_WATER || k == FLOW_LAVA ? 8 : 20));   /* still ones: a little at a time */
            if (k == FLOW_WATER) CHECK(moved < 80);      /* a lake sways: it never slides */
            memcpy(last, px, sizeof(px));
            bytes += 512;
        }
        (void)bytes;
    }
    for (k = 0; k < BOW_PULLS; k++) {                      /* the bow: four pictures, 16 colours at most (the DSi's small kind) */
        uint16_t pal[16];
        int np = 0;
        item_icon(I_BOW, still);
        bow_pixels(still, k, px);
        CHECK(!k || memcmp(px, last, sizeof(px)));
        memcpy(last, px, sizeof(px));
        for (i = 0; i < 256; i++) if (px[i] & 0x8000) {
            for (j = 0; j < np && pal[j] != px[i]; j++) { }
            if (j == np) { CHECK(np < 15); pal[np++] = px[i]; }
        }
    }

    world_init(w, wm, 2, 6000);
    world_reset(w, 4242, NULL);
    w->smooth = !is_ds; w->lean_mesh = (uint8_t)is_ds;
    while (world_stream(w, 1)) { }
    for (dz = -8; dz < 24; dz++) for (dx = -8; dx < 24; dx++) {
        world_set(w, dx, 100, dz, B_STONE);
        for (dy = 101; dy < 110; dy++) world_set(w, dx, dy, dz, 0);
    }
    while (world_stream(w, 1)) { }
    sim_init(&s, 0); s.machine = OW_DSI;   /* 2.1: a small world */
    s.time = 6000;
    s.who[0].pl.x = FXI(8) + 2048; s.who[0].pl.y = FXI(101); s.who[0].pl.z = FXI(2) + 2048; s.who[0].fall_top = s.who[0].pl.y;
    move_reset(); hand_reset();

    /* doors, trapdoors and gates, each way round: it starts where the mesh had it, ends where the mesh will have it, and
     * its faces go back into the mesh exactly as a mesh made afresh has them */
    for (k = 0; k < 4; k++) for (f = 0; f < 4; f++) for (open = 1; open >= 0; open--) for (h = 0; h < 2; h++) {
        static const char *NAME[4] = { "oak_door", "iron_door", "trapdoor", "oak_fence_gate" };
        char p[2][2][80];
        int cells = k < 2 ? 2 : 1, a, b;
        for (a = 0; a < 2; a++) for (b = 0; b < cells; b++)
            if (cells == 2) snprintf(p[a][b], 80, "%s[facing=%s,half=%s,open=%s]", NAME[k], FACE[f], b ? "upper" : "lower", a ? "true" : "false");
            else snprintf(p[a][b], 80, "%s[facing=%s,open=%s]", NAME[k], FACE[f], a ? "true" : "false");
        for (b = 0; b < cells; b++) { CHECK(state_from_name(p[!open][b]) > 0 && state_from_name(p[open][b]) > 0); world_set(w, x, y + b, z, state_from_name(p[!open][b])); }
        while (world_mesh_step(w, 64)) { }
        nw = mv198_mesh(w, x, y, z, cells, was);
        for (b = 0; b < cells; b++) world_set(w, x, y + b, z, state_from_name(p[open][b]));
        mv198_noise(&s, SND_DOOR, !open, x, y + (h && cells == 2), z);      /* the sound may come from either half */
        move_sounds(w, &s);
        s.snd_n = 0;
        CHECK(move_count() == 1 && w->out_n == cells);
        CHECK(mv198_drawn(w, x, y, z, mv) == 0);                            /* the old mesh still shows it */
        while (world_mesh_step(w, 64)) { }
        CHECK(mv198_mesh(w, x, y, z, cells, now) == 0);                     /* and now it's left out */
        move_frame(w, &s, 0);
        nm = mv198_drawn(w, x, y, z, mv);
        CHECK(nm >= 6 && mv198_boxes(was, nw, mv, nm, k == 3 ? 1048 : 24));   /* an open gate's leaves are a quarter block thinner */
        if (k < 3) CHECK(mv198_all_in(was, nw, mv, nm, 24, 0));
        if (nm > most) most = nm;
        move_frame(w, &s, 100);
        nm = mv198_drawn(w, x, y, z, mv);
        CHECK(!mv198_boxes(was, nw, mv, nm, k == 3 ? 700 : 400));                          /* half way */
        move_frame(w, &s, 99);
        nm = mv198_drawn(w, x, y, z, mv);
        {
            uint32_t rev = world_column(w, 0, 0)->sec[(int)y >> 4]->rev;
            move_frame(w, &s, 16);
            CHECK(move_count() == 0 && w->out_n == 0 && world_column(w, 0, 0)->sec[(int)y >> 4]->rev != rev
                  && world_mesh_clean(w, x, y, z));
        }
        nn = mv198_mesh(w, x, y, z, cells, now);
        CHECK(nn > 0 && mv198_boxes(now, nn, mv, nm, 24));
        if (k < 3 || open) CHECK(mv198_all_in(now, nn, mv, nm, 24, 1));     /* the last picture was the mesh's own (a shut gate's
                                                                             * rails are whole there, two halves here) */
        world_remesh(w, x, y, z);
        while (world_mesh_step(w, 64)) { }
        nw = mv198_mesh(w, x, y, z, cells, was);
        CHECK(nw == nn && mv198_all_in(was, nw, now, nn, 0, 1) && mv198_all_in(now, nn, was, nw, 0, 1));
        if (k == 0) for (i = 0; i < nw; i++) if (was[i].face != 2 && was[i].face != 3) {   /* the handle (texel 12) is never at the hinge */
            int wide = 0, at = 0, ax;
            for (ax = 0; ax < 3; ax += 2) {
                int lo = 4096, hi = 0;
                for (j = 0; j < 4; j++) { if (was[i].pos[j][ax] < lo) lo = was[i].pos[j][ax]; if (was[i].pos[j][ax] > hi) hi = was[i].pos[j][ax]; }
                if (hi - lo == 4096) { wide = 1; for (j = 0; j < 4; j++) if (was[i].uv[j][0] == 16) at = was[i].pos[j][ax]; }
            }
            if (wide) {                                                      /* the hinge: the corner the shut and open leaf share */
                static const int HX[4] = { 0, 4096, 0, 4096 }, HZ[4] = { 0, 4096, 4096, 0 };
                CHECK(at != (was[i].face < 2 ? HZ[f] : HX[f]));
            }
        }
        for (b = 0; b < cells; b++) world_set(w, x, y + b, z, 0);
    }

    /* a chest, and a large one, in the sim: the lid is up before its screen opens, comes down after, and nothing of it
     * reaches the game: the same run without any drawing ends the same */
    world_init(v, vm, 2, 6000);
    world_reset(v, 4242, NULL);
    while (world_stream(v, 1)) { }
    for (dz = -8; dz < 24; dz++) for (dx = -8; dx < 24; dx++) {
        world_set(v, dx, 100, dz, B_STONE);
        for (dy = 101; dy < 110; dy++) world_set(v, dx, dy, dz, 0);
    }
    while (world_stream(v, 1)) { }
    s.who[0].pl.x = FXI(8) + 400;                                 /* in line with the open leaf too */
    memcpy(&t, &s, sizeof(t));
    memset(&in, 0, sizeof(in));
    for (h = 0; h < 2; h++) {
        World *o = h ? v : w;
        Sim *g = h ? &t : &s;
        sim_set_block(o, g, 8, 101, 4, state_from_name("oak_door[facing=south,half=lower,open=false]"));
        sim_set_block(o, g, 8, 102, 4, state_from_name("oak_door[facing=south,half=upper,open=false]"));
        sim_set_block(o, g, 12, 101, 4, B_CHEST);
        sim_set_block(o, g, 13, 101, 4, B_CHEST);
    }
    for (i = 0; i < 90; i++) {
        in.press = 0;
        if (i == 5 || i == 20 || i == 22) { in.yaw = 0; in.press = SIM_PLACE; in.pitch = (int16_t)snd_aim(w, &s.who[0].pl, 8, 101 + (i != 5), 4); if (i == 22) CHECK(move_count() == 1); }
        for (h = 0; h < 2; h++) { Sim *g = h ? &t : &s; memset(g->mob, 0, sizeof(g->mob)); if (i == 40) g->who[0].pl.x = FXI(12) + 2048; }
        if (i == 41) { in.pitch = (int16_t)snd_aim(w, &s.who[0].pl, 12, 101, 4); in.press = SIM_PLACE; }
        in.op = i == 60 ? OP_CLOSE : OP_NONE;
        sim_step(w, &s, &in);
        move_sounds(w, &s); hand_tick(w, &s, 2);
        if (i == 41) CHECK(s.who[0].open == OPEN_CHEST && move_count() == 2 && move_lid_opening());
        for (j = 0; j < 3; j++) { move_frame(w, &s, 17); hand_frame(&s, 17, 1); while (world_mesh_step(w, 4)) { } }
        if (i == 50) {
            CHECK(!move_lid_opening() && move_count() == 2 && w->out_n == 2);     /* up, and it stays up */
            nm = mv198_drawn(w, 12, 101, 4, mv);
            if (nm > most) most = nm;
            CHECK(nm > 40 && nm <= 70);                                             /* 2.0: both halves of one long chest */
        }
        if (i == 60) CHECK(s.who[0].open == OPEN_NONE && move_count() == 2);
        sim_step(v, &t, &in);
    }
    CHECK(move_count() == 0 && w->out_n == 0);
    CHECK(sim_digest(&s) == sim_digest(&t));
    for (dz = 0; dz < 16; dz++) for (dx = 0; dx < 16; dx++) for (dy = 99; dy < 106; dy++) CHECK(world_get(w, dx, dy, dz) == world_get(v, dx, dy, dz));
    nn = mv198_mesh(w, 12, 101, 4, 1, now);
    CHECK(nn >= 3);

    /* half way, it turns back from where it is; broken while it moves, it's gone at once; at most six move */
    {
        bid_t d[2][2];
        d[0][0] = state_from_name("oak_door[facing=south,half=lower,open=false]"); d[0][1] = state_from_name("oak_door[facing=south,half=upper,open=false]");
        d[1][0] = state_from_name("oak_door[facing=south,half=lower,open=true]"); d[1][1] = state_from_name("oak_door[facing=south,half=upper,open=true]");
        for (j = 1; j >= 0; j--) {
            for (i = 0; i < 2; i++) world_set(w, 8, 101 + i, 4, d[j][i]);
            mv198_noise(&s, SND_DOOR, !j, 8, 101, 4);
            if (!j) nw = mv198_drawn(w, 8, 101, 4, was);
            move_sounds(w, &s);
            while (world_mesh_step(w, 64)) { }
            move_frame(w, &s, 0);
            if (!j) { nm = mv198_drawn(w, 8, 101, 4, mv); CHECK(nm == nw && mv198_boxes(was, nw, mv, nm, 24)); }
            move_frame(w, &s, 90);
        }
        CHECK(move_count() == 1);
        world_set(w, 8, 101, 4, 0); world_set(w, 8, 102, 4, 0);
        move_frame(w, &s, 16);
        CHECK(move_count() == 0 && w->out_n == 0);
        for (k = 0; k < 9; k++) {
            for (i = 0; i < 2; i++) world_set(w, k, 101 + i, 8, d[1][i]);
            mv198_noise(&s, SND_DOOR, 0, k, 101, 8);
            move_sounds(w, &s);
        }
        CHECK(move_count() == MOVE_MOST && w->out_n == MESH_OUT);
        while (world_mesh_step(w, 64)) { }
        for (k = 0; k < 30; k++) move_frame(w, &s, 17);
        CHECK(move_count() == 0 && w->out_n == 0 && mv198_mesh(w, 8, 101, 8, 2, now) > 0 && mv198_mesh(w, 0, 101, 8, 2, now) > 0);
        mv198_noise(&s, SND_DOOR, 0, 8, 101, 8);                            /* too far to see: it just changes */
        s.who[0].pl.x += FXI(60);
        move_sounds(w, &s);
        CHECK(move_count() == 0);
        s.who[0].pl.x -= FXI(60);
    }

    /* the hand: with View bobbing off it neither dips nor moves; the bow's string is drawn again after each shot */
    for (h = 0; h < 2; h++) {
        Scene c;
        int low = 0, seen = 0, dip = 0;
        s.snd_n = 0; s.who[0].bow_wait = 0; s.who[0].riding = 0;
        memset(s.who[0].inv.s, 0, sizeof(s.who[0].inv.s));
        s.who[0].inv.s[0].item = B_STONE; s.who[0].inv.s[0].count = 1; s.who[0].inv.sel = 0;
        s.who[0].inv.s[1].item = I_BOW; s.who[0].inv.s[1].count = 1; s.who[0].inv.s[2].item = I_ARROW; s.who[0].inv.s[2].count = 9;
        hand_reset();
        s.who[0].pl.on_ground = 1;
        for (i = 0; i < 120; i++) {
            if (i == 10) s.who[0].inv.sel = 1;
            if (i == 30) s.who[0].bow_wait = 15;
            else if (s.who[0].bow_wait) s.who[0].bow_wait--;
            s.who[0].pl.on_ground = i < 60 || i > 70; s.who[0].pl.vy = s.who[0].pl.on_ground ? 0 : -4000;
            hand_tick(w, &s, 0); hand_frame(&s, 50, h);
            memset(&c, 0, sizeof(c));
            hand_scene(&c);
            if (i == 9) CHECK(c.held == B_STONE && c.pull == 0);
            if (i == 25) CHECK(c.held == I_BOW && c.pull == 1);
            if (c.hand[1] < 0) low++;
            if (c.ey < 0) dip++;
            if (c.pull > 0) seen |= 1 << c.pull;
        }
        CHECK(seen == 0x1E);
        CHECK(h ? low > 0 && dip > 0 : low == 0 && dip == 0);
    }
    printf("moving198: water, lava, fire, portals, doors, gates, lids, bow and hand ok; %d faces at most for one (%s)\n", most, is_ds ? "DSi" : "PC");
    move_reset(); hand_reset();
    free(w); free(v); free(wm); free(vm);
}

/* ---- 1.9.8: creatures' heads, arms, tails and ears (app/pose.c) ---- */
static void pose_run(const World *w, Sim *s, int ticks)
{
    int k;
    while (ticks-- > 0) {
        pose_tick(w, s);
        for (k = 0; k < 3; k++) pose_frame(s, 17);
        for (k = 0; k < MOB_MAX; k++) if (s->mob[k].health) { s->mob[k].age++; if (s->mob[k].cool) s->mob[k].cool--; }
    }
}
static int pose_angle(int a, int b) { int d = (int16_t)(a - b); return d < 0 ? -d : d; }

/* 1.9.8: the camera: behind you, before you, and back in your eyes; short of a wall; and nothing in the game knows of it */
static void view_next(void)
{
    Input in;
    if (is_ds) { tap(100, 17); return; }
    memset(&in, 0, sizeof(in));
    in.pressed = in.held = K_VIEW;
    frame(&in);
}
static fx32 view_off(int axis) { return axis ? sc.ez - sc.body.z : sc.ex - sc.body.x; }
static void view_198(void)
{
    Sim *s = app_sim();
    World *w = (World *)sc.w;
    Slot keep = s->who[0].armor[1], hand = s->who[0].inv.s[s->who[0].inv.sel];
    uint16_t yaw = s->who[0].pl.yaw;
    int16_t pitch = s->who[0].pl.pitch;
    Held h;
    fx32 far;
    int i, x, y, z, X = fx_floor(s->who[0].pl.x), Y = fx_floor(s->who[0].pl.y), Z = fx_floor(s->who[0].pl.z);
    bid_t was[7][3][13];
    for (x = 0; x < 7; x++) for (y = 0; y < 3; y++) for (z = 0; z < 13; z++) { was[x][y][z] = world_get(w, X + x - 3, Y + y, Z + z - 6); world_set(w, X + x - 3, Y + y, Z + z - 6, B_AIR); }
    s->who[0].pl.yaw = 0; s->who[0].pl.pitch = 0;
    s->who[0].armor[1].item = I_IRON_CHEST; s->who[0].armor[1].count = 1;
    s->who[0].inv.s[s->who[0].inv.sel].item = I_IRON_PICK; s->who[0].inv.s[s->who[0].inv.sel].count = 1; s->who[0].inv.s[s->who[0].inv.sel].used = 0;
    frame(NULL);
    CHECK(!sc.view && !sc.body.on && sc.show_hand);
    if (is_ds) for (i = 0; i < 256; i++) CHECK(bot_px[(9 + i / 16) * 256 + 92 + i % 16] & 0x8000);        /* your face on its button, seen on the DSi */
    view_next();
    for (i = 0; i < 80; i++) frame(NULL);
    far = -view_off(1);
    CHECK(sc.view == VIEW_BEHIND && sc.body.on && !sc.show_hand && sc.yaw == 0 && far > FXI(3) && far <= FXI(4));   /* you look along +z */
    CHECK(!sc.body.wear[0] && sc.body.wear[1] == skin_gear(I_IRON_CHEST, 0) + 1);
    body_held(&sc, &h);
    CHECK(h.kind == HOLD_PICK && h.flat && h.n == 1 && h.q[0].q[0][0] < 0 && h.q[0].q[0][0] > -FXI(2));   /* in the right hand */
    s->who[0].inv.s[s->who[0].inv.sel].item = B_DIRT;
    frame(NULL);
    body_held(&sc, &h);
    CHECK(h.kind == HOLD_BLOCK && h.n == 6);
    for (x = 0; x < 7; x++) for (y = 0; y < 3; y++) world_set(w, X + x - 3, Y + y, Z - 3, B_STONE);       /* a wall behind you */
    frame(NULL);
    CHECK(-view_off(1) < far && sc.ez > FXI(Z - 2));
    view_next();
    for (i = 0; i < 80; i++) frame(NULL);
    CHECK(sc.view == VIEW_FRONT && sc.body.on && sc.yaw == 32768 && view_off(1) > FXI(3));
    CHECK(s->who[0].pl.yaw == 0 && sc.body.pose.yaw < 2000 && sc.body.pose.yaw > -2000);                         /* you still look where you did */
    view_next();
    frame(NULL);
    CHECK(!sc.view && !sc.body.on && sc.show_hand && sc.yaw == 0);
    for (x = 0; x < 7; x++) for (y = 0; y < 3; y++) for (z = 0; z < 13; z++) world_set(w, X + x - 3, Y + y, Z + z - 6, was[x][y][z]);
    s->who[0].armor[1] = keep; s->who[0].inv.s[s->who[0].inv.sel] = hand; s->who[0].pl.yaw = yaw; s->who[0].pl.pitch = pitch;
    frame(NULL);
    /* and each tool's own swing */
    CHECK(swing_kind(I_IRON_PICK) == SWING_CHOP && swing_kind(I_WOOD_SHOVEL) == SWING_SCOOP && swing_kind(I_COPPER_SAW) == SWING_SAW
          && swing_kind(I_DIAMOND_SWORD) == SWING_SWEEP && swing_kind(0) == SWING_PLAIN && swing_kind(B_DIRT) == SWING_PLAIN);
    printf("1.9.8 the camera ok\n");
}

/* 2.0: every thing has a shape in every place; what leads (a pick's point, a blade's edge, a bow's wood) is ahead */
static void test_held20(void)
{
    int it, place, i, v, n = 0;
    for (it = 1; it < I_END; it++) {
        int k = hold_kind((item_t)it);
        if (it >= B_COUNT && it < I_STICK) continue;
        if (it < B_COUNT && !BLOCKS[it].name) continue;
        CHECK(k > HOLD_NONE && k < HOLD_KINDS);
        for (place = 0; place < HELD_PLACES; place++) {
            const Held *h = held_shape((item_t)it, place);
            CHECK(h->kind == k && h->n > 0 && h->n <= HELD_QUADS && h == held_shape((item_t)it, place));
            for (i = 0; i < h->n; i++) {
                CHECK(h->q[i].tex >= -1 && h->q[i].tex < T_COUNT);
                for (v = 0; v < 4; v++) CHECK(h->q[i].uv[v][0] <= 16 && h->q[i].uv[v][1] <= 16);
            }
        }
        if (k < HOLD_BLOCK) {
            const HeldQuad *q = &held_shape((item_t)it, HELD_EYE)->q[0];   /* corners: lower left, lower right, upper right, upper left */
            if (k == HOLD_PICK || k == HOLD_SHOVEL || k == HOLD_SAW || k == HOLD_SWORD || k == HOLD_BOW || k == HOLD_ROD)
                CHECK(q->q[1][2] < q->q[3][2] - 512 && q->q[2][1] > q->q[0][1] + 1024);   /* its lower right side is ahead, its tip up */
        }
        n++;
    }
    CHECK(hold_kind(0) == HOLD_NONE && !held_shape(0, HELD_EYE)->n);
    for (i = 0; i < 3; i++) {                              /* each look's bow has its wood at the lower right, where held.c looks for it */
        uint16_t px[256];
        int wood = 0, none = 0;
        look_pixels(i == 0 ? LOOK_MAIN : i == 1 ? LOOK_CLASSIC : LOOK_RETRO, NULL, pic_find("items/bow"), px);
        for (v = 8; v < 14; v++) wood += (px[v * 17] & 0x8000) != 0;
        for (v = 0; v < 5; v++) none += (px[v * 17] & 0x8000) != 0;
        CHECK(wood > 0 && !none);
    }
    printf("2.0 %d things held\n", n);
}

static void test_creatures198(void)
{
    static const uint8_t HEADED[] = { MOB_COW, MOB_PIG, MOB_SHEEP, MOB_CHICKEN, MOB_STAG, MOB_WOLF, MOB_ZOMBIE, MOB_SKELETON, MOB_PIGMAN, MOB_GHAST, MOB_VAMPIRE, MOB_FROST };
    static Sim s, was;
    static World w;
    const MobPose *p = pose_all();
    Mob *m = &s.mob[3];
    SkinLook l;
    int k, i, j, n, turn;
    memset(&w, 0, sizeof(w));
    w.lean_mesh = (uint8_t)is_ds;
    sim_init(&s, 0);
    s.who[0].pl.x = FXI(8); s.who[0].pl.y = FXI(100); s.who[0].pl.z = FXI(8);
    pose_reset();
    for (k = 0; k < MOB_KINDS; k++) {                      /* every joint: parts that are there, its point in or by one of them, a head first */
        static const MobPose none;
        memset(m, 0, sizeof(*m));
        m->kind = (uint8_t)k; m->size = 1; m->health = 10; m->flags = MF_TAMED;
        for (n = 0; n < 2; n++, m->flags = MF_TAMED | MF_SIT | MF_SHEARED) if (skin_look(m, &l)) for (j = 0; j < l.joints; j++) {
            int near = 0, any = 0;
            CHECK(j ? l.joint[j].what != TURN_HEAD : l.joint[j].what == TURN_HEAD);
            for (i = 0; i < l.n; i++) if (l.p[i].joint == j + 1) {
                const MobBox *b = &l.p[i].b;
                const int8_t *at = l.joint[j].at;
                fx32 c[3];
                any++;
                near |= at[0] >= b->x0 - 1 && at[0] <= b->x1 + 1 && at[1] >= b->y0 - 1 && at[1] <= b->y1 + 1 && at[2] >= b->z0 - 1 && at[2] <= b->z1 + 1;
                c[0] = b->x0 * 4096; c[1] = b->y1 * 4096; c[2] = b->z1 * 4096;
                skin_turned(&l, j + 1, &none, c);           /* no pose: just as it's made */
                CHECK(c[0] == b->x0 * 4096 && c[1] == b->y1 * 4096 && c[2] == b->z1 * 4096);
            }
            CHECK(any && near);
        }
    }
    for (k = 0; k < (int)sizeof(HEADED); k++) for (turn = -1; turn <= 1; turn++) {   /* its nose ends up pointing at your eyes */
        fx32 a[3], b[3], ex, ey, ez;
        int seen = 0, calm = 0, ok = 0, pt;
        memset(m, 0, sizeof(*m));
        pose_reset();
        m->kind = HEADED[k]; m->health = 10; m->b.on_ground = 1;
        m->b.x = FXI(8) + FXI(3); m->b.y = FXI(100); m->b.z = FXI(12);
        m->b.yaw = (uint16_t)(yaw_toward(s.who[0].pl.x - m->b.x, s.who[0].pl.z - m->b.z) + turn * 6000);
        s.creative = 1;
        for (i = 0; i < 900 && !(seen && calm); i++) {
            pose_run(&w, &s, 1);
            CHECK(skin_look(m, &l));
            a[0] = l.joint[0].at[0] * 4096; a[1] = l.joint[0].at[1] * 4096; a[2] = l.joint[0].at[2] * 4096;
            b[0] = a[0]; b[1] = a[1]; b[2] = a[2] + FXI(8);
            skin_turned(&l, 1, &p[3], b);
            pt = (int16_t)yaw_toward(b[0] - a[0], b[2] - a[2]);
            ex = s.who[0].pl.x - m->b.x; ez = s.who[0].pl.z - m->b.z; ey = s.who[0].pl.y + EYE_H - m->b.y - a[1] / 16;
            ok = pose_angle(m->b.yaw + pt, yaw_toward(ex, ez)) < 900
                 && pose_angle((int16_t)yaw_toward(b[1] - a[1], b[2] - a[2] > b[0] - a[0] ? b[2] - a[2] : b[0] - a[0]), (int16_t)yaw_toward(ey, FXI(5))) < 2600;
            if (ok) seen = 1;
            else if (seen) calm = 1;
        }
        CHECK(seen);
        if (turn && m->kind != MOB_WOLF) CHECK(calm);         /* and not all of the time */
    }
    /* you behind it, or on it, or far off */
    memset(m, 0, sizeof(*m)); pose_reset();
    m->kind = MOB_COW; m->health = 10; m->b.on_ground = 1; m->b.x = FXI(8); m->b.y = FXI(100); m->b.z = FXI(12);
    for (i = 0; i < 400; i++) { pose_run(&w, &s, 1); CHECK(p[3].yaw < 3400 && p[3].yaw > -3400 && !p[3].pitch); }
    m->b.yaw = 32768;
    s.who[0].riding = 4;
    for (i = 0; i < 400; i++) { pose_run(&w, &s, 1); CHECK(!p[3].pitch); }
    s.who[0].riding = 0;
    m->b.z = FXI(40);
    pose_run(&w, &s, 2);
    CHECK(!p[3].yaw && !p[3].pitch && !p[3].tail);
    /* arms: hanging, level when it's after you, up to strike, down with the blow */
    for (k = 0; k < 3; k++) {
        static const uint8_t ARMED[3] = { MOB_ZOMBIE, MOB_SKELETON, MOB_VAMPIRE };
        memset(m, 0, sizeof(*m)); pose_reset();
        m->kind = ARMED[k]; m->health = 10; m->b.on_ground = 1; m->b.x = FXI(8); m->b.y = FXI(100); m->b.z = FXI(18); m->b.yaw = 32768;
        s.creative = 1;
        pose_run(&w, &s, 30);
        CHECK(p[3].arm[0] < -11000 && p[3].arm[0] == p[3].arm[1]);
        s.creative = 0;
        pose_run(&w, &s, 30);
        CHECK(p[3].arm[0] == 0);
        m->flags |= MF_ANGRY;
        pose_run(&w, &s, 30);
        CHECK(p[3].arm[0] == 0);
        m->b.z = FXI(10);
        pose_run(&w, &s, 30);
        CHECK(m->kind == MOB_SKELETON ? p[3].arm[0] == 0 : p[3].arm[0] > 8000);
        m->cool = 20;
        pose_run(&w, &s, 3);
        CHECK(m->kind == MOB_SKELETON ? p[3].arm[0] > 1500 : p[3].arm[0] < -1500);
        pose_run(&w, &s, 8);
        CHECK(p[3].arm[0] < 700 && p[3].arm[0] > -700);
    }
    /* the Raider's arm: as painted at rest, angry and raised; down with the blow, and lower still off balance; the Ghost's sleeves drift */
    memset(m, 0, sizeof(*m)); pose_reset();
    m->kind = MOB_PIGMAN; m->health = 100; m->b.on_ground = 1; m->b.x = FXI(8); m->b.y = FXI(100); m->b.z = FXI(10); m->b.yaw = 32768;
    s.creative = 0;
    pose_run(&w, &s, 30); CHECK(p[3].arm[0] == 0 && p[3].arm[1] == 0);
    m->flags |= MF_ANGRY; m->fuse = 5;
    pose_run(&w, &s, 30); CHECK(p[3].arm[1] == 0);
    m->fuse = 0; m->cool = 20;
    pose_run(&w, &s, 3); CHECK(p[3].arm[1] < -3000);
    pose_run(&w, &s, 20); CHECK(p[3].arm[1] == 0);
    m->fuse = RAIDER_MISS + 10;
    pose_run(&w, &s, 20); CHECK(p[3].arm[1] < -9000);
    memset(m, 0, sizeof(*m)); pose_reset();
    m->kind = MOB_GHAST; m->health = 50; m->b.x = FXI(8); m->b.y = FXI(100); m->b.z = FXI(14);
    for (i = n = 0; i < 200; i++) { pose_run(&w, &s, 1); CHECK(p[3].arm[0] < 1700 && p[3].arm[0] > -1700); n |= p[3].arm[0] > 900 ? 1 : p[3].arm[0] < -900 ? 2 : 0; }
    CHECK(n == 3);
    /* tails, ears and wings, all within their limits; on the DSi only up close */
    {
        static const uint8_t K[6] = { MOB_WOLF, MOB_COW, MOB_STAG, MOB_PIG, MOB_SHEEP, MOB_CHICKEN };
        for (k = 0; k < 6; k++) for (n = 0; n < 2; n++) {
            int tail = 0, ear = 0, wing = 0;
            memset(m, 0, sizeof(*m)); pose_reset();
            m->kind = K[k]; m->health = 10; m->b.on_ground = K[k] != MOB_CHICKEN; m->b.x = FXI(8); m->b.y = FXI(100); m->b.z = n ? FXI(22) : FXI(12);
            for (i = 0; i < 600; i++) {
                pose_run(&w, &s, 1);
                CHECK(p[3].tail < 5000 && p[3].tail > -5000 && p[3].ear >= 0 && p[3].ear < 6000 && p[3].wing >= 0 && p[3].wing < 16000);
                tail += p[3].tail > 700 || p[3].tail < -700; ear += p[3].ear > 1500; wing += p[3].wing > 4000;
            }
            if (n && is_ds) CHECK(!tail && !ear && !wing);
            else CHECK((k >= 3 || tail > 20) && (k == 0 || k == 3 || k == 4 ? ear > 3 && ear < 150 : !ear) && (k == 5 ? wing > 300 : !wing));
        }
    }
    memcpy(&was, &s, sizeof(s));
    pose_tick(&w, &s); pose_frame(&s, 16);
    CHECK(sim_digest(&was) == sim_digest(&s));
    pose_reset();
    printf("creatures198: heads, arms, tails and ears ok (%s)\n", is_ds ? "DSi" : "PC");
}

static void test_song091(void)
{
    static int16_t buf[1000];
    int i, k, n, seen[SONG_COUNT];
    long cost;
    clock_t c0;
    SongState s;
    for (i = SONG_TITLE; i < SONG_COUNT; i++) {
        uint32_t h = 2166136261U, h2 = 2166136261U, hp = 0, hq = 2166136261U, cnt = 0, len, lo, ring = 0;
        int prev = 0, peak = 0, clicks = 0, maxjump = 0, early = 0, D[13], disc = i >= SONG_DISC_13;
        long long sq = 0;
        memset(D, 0, sizeof(D));
        song_start(&s, i, 16384, 777);
        len = s.len;
        lo = (disc ? 115U : 85U) * 16384U;
        CHECK(len >= lo && len <= 185U * 16384U);
        while ((n = song_render(&s, buf, 1000)) > 0) {
            for (k = 0; k < n; k++) {
                int x = buf[k], dd = abs(x - prev), c, j, m = 0;
                h = (h ^ (uint16_t)x) * 16777619U;
                if (++cnt == 20U * 16384U) hp = h;
                if (abs(x) > peak) peak = abs(x);
                if (dd > maxjump) maxjump = dd;
                if (cnt <= 64 && abs(x) > 300) early = 1;
                sq += (long long)x * x;
                D[ring] = dd;
                ring = (ring + 1) % 13;
                c = (int)((ring + 6) % 13);              /* the jump six samples back, against its neighbours */
                if (cnt > 13 && D[c] >= 1500) {
                    for (j = 0; j < 13; j++) if (j != c && D[j] > m) m = D[j];
                    if (D[c] > 4 * m) clicks++;
                }
                prev = x;
            }
        }
        CHECK(cnt == len && song_render(&s, buf, 10) == 0);
        CHECK(!early && prev == 0);                       /* fades in from and out to silence */
        CHECK(peak >= 3000 && peak <= 12000 && sq / cnt >= 600 * 600);
        CHECK(!clicks && maxjump < 6000);
        song_start(&s, i, 16384, 777);                    /* the same seed in odd chunks: the same samples */
        for (k = 0; (n = song_render(&s, buf, 1 + (k * 37) % 997)) > 0; k++) {
            int j;
            for (j = 0; j < n; j++) h2 = (h2 ^ (uint16_t)buf[j]) * 16777619U;
        }
        CHECK(h2 == h);
        song_start(&s, i, 16384, 778);                    /* another seed: the same length, other details */
        CHECK(s.len == len);
        for (cnt = 0; cnt < 20U * 16384U; cnt += (uint32_t)n) {
            n = song_render(&s, buf, 1000);
            for (k = 0; k < n && cnt + (uint32_t)k < 20U * 16384U; k++) hq = (hq ^ (uint16_t)buf[k]) * 16777619U;
        }
        CHECK(hq != hp);
        printf("song %-10s %6.1f s  peak %5d  max step %4d  hash %08X\n", song_name(i), len / 16384.0, peak, maxjump,
               (unsigned)h);
    }
    c0 = clock();                                         /* the render cost, for the DSi estimate */
    for (i = 0; i < 4; i++) {
        song_start(&s, SONG_DAY_2, 16384, (uint32_t)i);
        while (song_render(&s, buf, 256) > 0) {}
    }
    cost = (long)(4.0 * s.len / ((double)(clock() - c0) * 1000.0 / CLOCKS_PER_SEC + 0.001));
    printf("song render cost: %ld samples per ms here (16.4 per ms is real time at 16384 Hz)\n", cost);
    memset(seen, 0, sizeof(seen));
    for (k = 0; k < 2000; k++) {
        int nether = k & 1, night = k >> 1 & 1, creative = k >> 2 & 1, p = song_pick((uint32_t)k * 2654435761U, nether, night, creative);
        CHECK(p > SONG_TITLE && p < SONG_DISC_13);
        if (nether) CHECK(p == SONG_NETHER_1 || p == SONG_NETHER_2);
        else if (night) CHECK(p == SONG_NIGHT_1 || p == SONG_NIGHT_2 || (creative && p == SONG_CREATIVE_1));
        else CHECK((p >= SONG_DAY_1 && p <= SONG_DAY_4) || (creative && p == SONG_CREATIVE_1));
        seen[p]++;
    }
    for (i = SONG_DAY_1; i < SONG_DISC_13; i++) CHECK(seen[i] > 0);
    CHECK(!strcmp(song_name(SONG_DAY_1), "Day 1") && !strcmp(song_name(SONG_DISC_CAT), "Disc: Lantern"));
    CHECK(!strcmp(song_name(SONG_DISC_13), "Disc: Dusk") && !strcmp(song_name(SONG_NONE), ""));
    song_start(&s, SONG_NONE, 16384, 1);
    CHECK(song_render(&s, buf, 10) == 0);
    printf("song 0.9.1 soundtrack ok\n");
}

/* 0.9.2: a game controller and touch. The controller is faked through Input.pad: the d-pad moves the focus
 * to the nearest button that way and round from the last to the first; the Gamepad settings are kept; key clashes
 * in settings.txt reset only the pair; a controller press binds no key; in a world the sticks move and look,
 * the shoulders change the hotbar slot, the triggers dig and place, X throws, Y opens the items and the d-pad
 * and A move a stack there; a hurt shakes it; a stylus drag moves a stack, splits it in half mode, and a tap
 * that slips over a slot's edge still picks up the slot it began on */
static void pad_frame(uint16_t buttons, int lx, int ly, int rx, int ry, int lt, int rt)
{
    Input in;
    memset(&in, 0, sizeof(in));
    in.pad.on = 1;
    in.pad.buttons = buttons;
    in.pad.lx = (int16_t)lx; in.pad.ly = (int16_t)ly; in.pad.rx = (int16_t)rx; in.pad.ry = (int16_t)ry;
    in.pad.lt = (uint8_t)lt; in.pad.rt = (uint8_t)rt;
    frame(&in);
}
static void pad_press(uint16_t buttons)                    /* down for a frame, then up, then a few frames for the tick */
{
    pad_frame(buttons, 0, 0, 0, 0, 0, 0);
    pad_frame(0, 0, 0, 0, 0, 0, 0);
    pad_frame(0, 0, 0, 0, 0, 0, 0); pad_frame(0, 0, 0, 0, 0, 0, 0); pad_frame(0, 0, 0, 0, 0, 0, 0);
}
static void drag(int x0, int y0, int x1, int y1)
{
    Input in;
    int k;
    memset(&in, 0, sizeof(in));
    in.ptr_down = 1; in.ptr_moved = 1;
    for (k = 0; k <= 4; k++) {
        in.ptr_x = x0 + (x1 - x0) * k / 4; in.ptr_y = y0 + (y1 - y0) * k / 4;
        frame(&in);
    }
    in.ptr_down = 0; in.ptr_moved = 0;
    frame(&in);
}
static void test_controls092(const Platform *p)
{
    Input in;
    Sim *s;
    int i, last = is_ds ? 3 : 4, sel;
    fx32 x0, z0;
    uint16_t yaw0;
    int16_t pitch0;

    /* the title's buttons with the d-pad: up from Play goes round to the last (the profile), down comes back */
    memset(&in, 0, sizeof(in));
    in.ptr_moved = 1; in.ptr_x = 128; in.ptr_y = is_ds ? 60 : 76;  /* the mouse over Play */
    frame(&in);
    CHECK(app_focus() == 0);
    pad_press(PAD_UP);
    CHECK(app_focus() == last);
    pad_press(PAD_DOWN);
    CHECK(app_focus() == 0);
    pad_press(PAD_DOWN);
    CHECK(app_focus() == 1);
    pad_press(PAD_A);                                 /* Settings */
    if (is_ds) {
        int inv0 = setting("invert");
        tab(1);
        tap_row(1);                                  /* we are in Settings: Invert Y changes */
        CHECK(setting("invert") == !inv0);
        tap_row(1);
        pad_press(PAD_B);                            /* B: back to the title */
    } else {
        tab(5);                                      /* Gamepad */
        row_plus(0); tap_row(1); tap_row(2);
        CHECK(setting("pad_look") == 4 && setting("pad_invert") == 1 && setting("rumble") == 0);
        pad_press(PAD_B);
        app_init(p);                                 /* read back: each changes from what was kept */
        frame(NULL);
        tap_settings();
        tab(5);
        row_minus(0); tap_row(1); tap_row(2);
        CHECK(setting("pad_look") == 3 && setting("pad_invert") == 0 && setting("rumble") == 1);
        dump("build/t_app/gamepad.raw", top_px);
        /* a controller press while a key is awaited binds nothing, and the wait ends */
        tab(6);
        sel = app_key_of(KA_JUMP);
        tap(108, 113);                               /* Jump */
        pad_press(PAD_A);
        memset(&in, 0, sizeof(in));
        in.key = 'K'; in.pressed = app_key_bits('K');
        frame(&in);
        CHECK(app_key_of(KA_JUMP) == sel && setting("key_jump") == sel);
        CHECK(app_bind_key(KA_ZOOM, 0x04) == 1 && !strcmp(app_key_name(0x04), "MMB"));   /* the middle button, Alt */
        CHECK(app_bind_key(KA_ZOOM, 0x12) == 1 && !strcmp(app_key_name(0x12), "Alt") && (app_key_bits(0x12) & K_ZOOM));
        settings_back();
        {                                            /* clashes in the file: only those go back */
            FILE *f = fopen("build/t_app/settings.txt", "a");
            CHECK(f);
            fputs("key_jump=74\nkey_left=87\nkey_sneak=13\nkey_place=4\n", f);   /* J; W (Forward's); Enter (fixed); middle */
            fclose(f);
        }
        app_init(p);
        CHECK(app_key_of(KA_JUMP) == 'J' && app_key_of(KA_LEFT) == 'A' && app_key_of(KA_FORWARD) == 'W');
        CHECK(app_key_of(KA_SNEAK) == 0x10 && app_key_of(KA_PLACE) == 0x04 && app_key_of(KA_ZOOM) == 0x12);
        app_keys_default();
        frame(NULL);
        tap_settings();                               /* Settings and back: the defaults kept */
        settings_back();
        CHECK(setting("key_jump") == 0x20 && setting("key_zoom") == 'C');
    }
    printf("controller menus, wrapping and gamepad settings ok\n");

    /* a new survival world, played with the controller */
    new_world(0);       /* Play, New World, Create */
    load_world();
    s = app_sim();
    x0 = s->who[0].pl.x; z0 = s->who[0].pl.z;
    for (i = 0; i < 20; i++) pad_frame(0, 0, 8000, 0, 0, 0, 0);   /* inside the dead zone: still */
    CHECK(s->who[0].pl.x == x0 && s->who[0].pl.z == z0);
    for (i = 0; i < 30; i++) pad_frame(0, 0, 32767, 0, 0, 0, 0);
    pad_frame(0, 0, 0, 0, 0, 0, 0);
    CHECK((s->who[0].pl.x - x0) * (s->who[0].pl.x - x0) / FX_ONE + (s->who[0].pl.z - z0) * (s->who[0].pl.z - z0) / FX_ONE > FX_ONE / 4);
    yaw0 = s->who[0].pl.yaw; pitch0 = s->who[0].pl.pitch;
    for (i = 0; i < 10; i++) pad_frame(0, 0, 0, 5000, -5000, 0, 0);   /* a resting stick turns nothing */
    CHECK(s->who[0].pl.yaw == yaw0 && s->who[0].pl.pitch == pitch0);
    for (i = 0; i < 10; i++) pad_frame(0, 0, 0, 32767, 0, 0, 0);
    CHECK((int16_t)(s->who[0].pl.yaw - yaw0) < -3000);        /* right turns right, as the mouse does */
    s->who[0].pl.pitch = 0;
    for (i = 0; i < 5; i++) pad_frame(0, 0, 0, 0, 32767, 0, 0);
    CHECK(s->who[0].pl.pitch > 1000);                         /* up looks up */
    sel = s->who[0].inv.sel;
    pad_press(PAD_RB); CHECK(s->who[0].inv.sel == (sel + 1) % HOTBAR_N);
    pad_press(PAD_LB); CHECK(s->who[0].inv.sel == sel);
    pad_press(PAD_RIGHT); CHECK(s->who[0].inv.sel == (sel + 1) % HOTBAR_N);
    pad_press(PAD_LEFT); CHECK(s->who[0].inv.sel == sel);
    s->who[0].inv.s[sel].item = B_DIRT; s->who[0].inv.s[sel].count = 5; s->who[0].inv.s[sel].used = 0;
    {                                                /* on open, level ground, wherever this world began */
        World *w = (World *)sc.w;
        int32_t X = fx_floor(s->who[0].pl.x), Y = fx_floor(s->who[0].pl.y), Z = fx_floor(s->who[0].pl.z), a, b, c;
        for (c = -4; c <= 4; c++) for (a = -4; a <= 4; a++) for (b = -1; b <= 3; b++) world_set(w, X + a, Y + b, Z + c, b < 0 ? B_DIRT : B_AIR);
    }
    s->who[0].pl.pitch = -4500;                             /* look at the ground ahead */
    pad_frame(0, 0, 0, 0, 0, 0, 0);
    CHECK(sc.has_target);
    pad_frame(0, 0, 0, 0, 0, 0, 255);               /* RT: a hit, and the hand swings */
    pad_frame(0, 0, 0, 0, 0, 0, 255);
    CHECK(sc.swing > 0);
    pad_frame(0, 0, 0, 0, 0, 0, 0);
    pad_frame(0, 0, 0, 0, 0, 255, 0);               /* LT: place */
    for (i = 0; i < 6; i++) pad_frame(0, 0, 0, 0, 0, 0, 0);
    CHECK(s->who[0].inv.s[sel].count == 4);
    pad_press(PAD_X);                                /* X throws the held stack */
    CHECK(s->who[0].inv.s[sel].count == 0);
    printf("controller move, look, hotbar, use, attack and throw ok\n");

    /* Y: the items, focus on the hotbar's slot; A picks up, the d-pad moves, A puts down; B closes */
    s->who[0].inv.sel = 0;
    s->who[0].inv.s[0].item = B_DIRT; s->who[0].inv.s[0].count = 10;
    memset(&s->who[0].inv.s[1], 0, sizeof(s->who[0].inv.s[1]));
    pad_press(PAD_Y);
    tap(70, 12);                                     /* 1.2.5: the Bag tab, which the screen then opens on */
    frame(NULL);
    CHECK(!app_wants_mouse() && app_focus_slot() == 0);
    pad_press(PAD_A);
    pad_press(PAD_RIGHT);
    CHECK(app_focus_slot() == 1);
    pad_press(PAD_A);
    CHECK(s->who[0].inv.s[1].item == B_DIRT && s->who[0].inv.s[1].count == 10 && s->who[0].inv.s[0].count == 0);
    pad_press(PAD_UP);
    CHECK(app_focus_slot() == 28);                    /* the main row above the hotbar */
    pad_press(PAD_DOWN);
    CHECK(app_focus_slot() == 1);
    pad_press(PAD_LEFT); pad_press(PAD_LEFT);         /* past slot 0: round to the row's far end */
    CHECK(app_focus_slot() != 0 && app_focus_slot() != 1);
    dump("build/t_app/pad_items.raw", is_ds ? bot_px : top_px);
    pad_press(PAD_B);
    CHECK(app_wants_mouse());
    pad_press(PAD_START);
    CHECK(!app_wants_mouse());
    pad_press(PAD_START);
    CHECK(app_wants_mouse());
    printf("controller items screen ok\n");

    /* hurt: a fall shakes the controller */
    s->who[0].health = 100;
    s->who[0].pl.y += FXI(12);
    for (i = 0; i < 300 && s->who[0].health >= 100; i++) pad_frame(0, 0, 0, 0, 0, 0, 0);
    CHECK(s->who[0].health < 100 && app_rumble() > 0);
    for (i = 0; i < 40; i++) pad_frame(0, 0, 0, 0, 0, 0, 0);
    CHECK(app_rumble() == 0);
    printf("controller rumble ok\n");

    /* touch: drag a stack, split it, and a tap that slips over a slot's edge */
    press(K_CRAFT);
    for (i = 9; i <= 12; i++) memset(&s->who[0].inv.s[i], 0, sizeof(s->who[0].inv.s[i]));
    s->who[0].inv.s[9].item = B_DIRT; s->who[0].inv.s[9].count = 10;
    drag(16, 37, 40, 37);                           /* slot 9 to slot 10 */
    CHECK(s->who[0].inv.s[10].item == B_DIRT && s->who[0].inv.s[10].count == 10 && s->who[0].inv.s[9].count == 0);
    tap(88, 138);                                    /* Move: half */
    drag(40, 37, 64, 37);                           /* slot 10 to 11: half each */
    CHECK(s->who[0].inv.s[10].count == 5 && s->who[0].inv.s[11].count == 5);
    tap(52, 138);                                    /* back to Move: all */
    memset(&in, 0, sizeof(in));
    in.ptr_down = 1; in.ptr_moved = 1; in.ptr_x = 50; in.ptr_y = 37;   /* slot 10's right edge */
    frame(&in);
    in.ptr_x = 53;                                   /* slips into slot 11 */
    frame(&in);
    in.ptr_down = 0; in.ptr_moved = 0;
    frame(&in);
    tap(88, 37);                                     /* slot 12 */
    CHECK(s->who[0].inv.s[12].count == 5 && s->who[0].inv.s[10].count == 0 && s->who[0].inv.s[11].count == 5);
    tap(246, 8);                                     /* X */
    CHECK(app_wants_mouse());
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
    printf("touch drag, split and edge tap ok\n");
}

/* 0.9.4: the DSi pass. Text drawn past a screen's edge is counted by the app; nothing in these tests may do it,
 * on either layout. The two toasts wider than the DSi's 256 pixels now wrap onto two lines. */
static void test_dsi094_app(void)
{
    Input in;
    Sim *s;
    World *w;
    const char *last = NULL;
    int i, before;
    new_world(0);                                   /* Create (survival) */
    load_world();
    s = app_sim();
    if (is_ds) {                                     /* look down, as above */
        memset(&in, 0, sizeof(in));
        in.ptr_down = 1; in.ptr_x = 128; in.ptr_y = 60; in.ptr_moved = 1;
        frame(&in);
        in.ptr_y = 99;
        frame(&in);
        frame(NULL);
    } else {
        memset(&in, 0, sizeof(in));
        in.look_dy = 117;
        frame(&in);
    }
    frame(NULL);
    CHECK(sc.draw3d && sc.has_target);
    w = sc.w;
    before = app_text_clipped(&last);
    world_set(w, sc.tx, sc.ty, sc.tz, state_from_name("bed[facing=south,part=foot]"));
    s->time = (s->time / 24000) * 24000 + 15000;
    CHECK(mob_add(s, MOB_ZOMBIE, sc.tx + 3, sc.ty + 1, sc.tz));
    press(K_PLACE);                                  /* 1.8.2: the first use makes it the spawn point */
    press(K_PLACE);
    CHECK(app_toast() && !strcmp(app_toast(), "You may not rest now, there are monsters nearby"));
    for (i = 0; i < 4; i++) frame(NULL);
    dump("build/t_app/toast_long.raw", top_px);   /* the toast is drawn on the top screen on both layouts */
    CHECK(app_text_clipped(&last) == before);       /* 282 pixels wide: two lines now, nothing past the edge */
    world_set(w, sc.tx, sc.ty, sc.tz, B_AIR);
    printf("long toast wraps ok\n");

    /* the 0.9.3 achievements page and every settings tab of this layout */
    press(K_PAUSE);
    tap(128, 181);                                   /* Achievements */
    frame(NULL);
    dump("build/t_app/achievements.raw", is_ds ? bot_px : top_px);
    tap(128, 174);                                   /* Back */
    tap(128, 130);                                   /* Settings */
    for (i = 0; i < 6; i++) { tab(i); frame(NULL); }
    tab_graphics();                                  /* 1.8: the DSi's Graphics page too */
    frame(NULL);
    settings_back();
    CHECK(!app_wants_mouse());
    tap(128, 158);                                   /* Save and Quit */
    i = app_text_clipped(&last);
    if (i) printf("clipped text: %d, last \"%s\"\n", i, last ? last : "");
    CHECK(i == 0);
    printf("0.9.4 dsi screens ok: no text past a screen's edge\n");
}

/* 0.9.4: quality of life. Settings: Auto-jump and Toggle sneak in Controls (auto-jump on by default on the DSi only),
 * View bobbing in Video, and on the PC a Keys tab with Sprint (Ctrl). In a world: double-tapping forward sprints, so
 * does Sprint held (DSi: SELECT with the d-pad's up, which then does not fly) and the controller's left stick click;
 * the PC widens its view a little while sprinting; toggle sneak; pick block (middle button, controller d-pad down);
 * auto-jump up a step; view bobbing moves the eye while walking */
static void qol_frames(uint32_t held, int n)
{
    Input in;
    memset(&in, 0, sizeof(in));
    in.held = held;
    while (n-- > 0) frame(&in);
}
static void qol_press(uint32_t k, uint32_t held)    /* pressed for a frame while held stays down */
{
    Input in;
    memset(&in, 0, sizeof(in));
    in.pressed = k; in.held = k | held;
    frame(&in);
}
static void test_qol094_app(void)
{
    Input in;
    Sim *s;
    World *w;
    int32_t bx, by, bz, x, z;
    int i, bob = 0, aj = is_ds;
    fx32 y0;

    tap_settings();                                   /* Settings */
    tab(1);                                          /* Controls: look, invert, auto-jump, toggle sneak */
    tap_row(2); CHECK(setting("autojump") == !aj);
    tap_row(2); CHECK(setting("autojump") == aj);
    if (!is_ds) { tap_row(2); CHECK(setting("autojump") == 1); }   /* on, for the step below */
    tap_row(3); CHECK(setting("togglesneak") == 1);
    tab(0);                                          /* Video: the last row */
    tap_row(4); CHECK(setting("bobbing") == 1);    /* 1.3.2: the PC's view moved to Graphics */
    if (!is_ds) {                                    /* the Keys tab: Sprint, Ctrl by default */
        tab(6);
        tap(206, 113);                               /* Sprint */
        memset(&in, 0, sizeof(in));
        in.key = 'R'; frame(&in);
        CHECK(setting("key_sprint") == 'R' && (app_key_bits('R') & K_SPRINT));
        tap(206, 153);                               /* Reset keys */
        CHECK(setting("key_sprint") == 0x11 && (app_key_bits(0x11) & K_SPRINT) && app_key_bits(0x04) == K_PICK);
        dump("build/t_app/keys094.raw", top_px);
    }
    settings_back();

    new_world(1);                                   /* Create */
    load_world();
    s = app_sim();
    w = sc.w;
    CHECK(s->creative);
    /* a stone floor where the player stands, 20 blocks each way and clear above, with a step of cobble 4 blocks
     * south, 3 deep */
    bx = fx_floor(s->who[0].pl.x); bz = fx_floor(s->who[0].pl.z); by = fx_floor(s->who[0].pl.y);
    for (z = -10; z <= 10; z++) for (x = -10; x <= 10; x++) {
        world_set(w, bx + x, by - 1, bz + z, B_STONE);
        for (i = 0; i < 6; i++) world_set(w, bx + x, by + i, bz + z, B_AIR);
        if (z >= 4 && z < 7) world_set(w, bx + x, by, bz + z, B_COBBLE);
    }
    s->who[0].pl.x = FXI(bx) + 2048; s->who[0].pl.y = FXI(by); s->who[0].pl.z = FXI(bz) + 2048;
    s->who[0].pl.yaw = 0; s->who[0].pl.pitch = 0;                  /* facing south (+z) */
    for (i = 0; i < 8; i++) frame(NULL);
    CHECK(s->who[0].pl.y == FXI(by) && !s->who[0].pl.flying);

    /* double-tap forward: sprinting, until forward is let go */
    qol_press(K_UP, 0); qol_frames(0, 2);
    qol_press(K_UP, 0); qol_frames(K_UP, 6);
    CHECK(s->who[0].sprinting);
    if (!is_ds) CHECK(sc.fov > 70 && sc.fov <= 77);
    qol_frames(0, 4);
    CHECK(!s->who[0].sprinting);
    s->who[0].pl.z = FXI(bz) + 2048;
    /* a single press only walks; Sprint held (DSi: SELECT) sprints, and on the DSi SELECT used so does not fly */
    for (i = 0; i < 20; i++) frame(NULL);
    qol_frames(K_UP, 6);
    CHECK(!s->who[0].sprinting);
    qol_frames(K_UP | (is_ds ? K_FLY : K_SPRINT), 6);
    CHECK(s->who[0].sprinting);
    qol_frames(0, 4);
    CHECK(!s->who[0].sprinting && !s->who[0].pl.flying);
    if (is_ds) {                                     /* SELECT alone, let go: flying, then walking */
        qol_press(K_FLY, 0); qol_frames(0, 4);
        CHECK(s->who[0].pl.flying);
        qol_press(K_FLY, 0); qol_frames(0, 4);
        CHECK(!s->who[0].pl.flying);
    }
    s->who[0].pl.z = FXI(bz) + 2048;
    for (i = 0; i < 20; i++) frame(NULL);
    pad_frame(PAD_LS, 0, 30000, 0, 0, 0, 0);         /* the controller: the left stick pushed and clicked */
    for (i = 0; i < 6; i++) pad_frame(0, 0, 30000, 0, 0, 0, 0);
    CHECK(s->who[0].sprinting);
    for (i = 0; i < 4; i++) pad_frame(0, 0, 0, 0, 0, 0, 0);
    CHECK(!s->who[0].sprinting);
    printf("sprint: double tap, key, %s, controller ok\n", is_ds ? "SELECT + up" : "Ctrl");

    /* auto-jump: walking south from the middle goes up the step */
    s->who[0].pl.x = FXI(bx) + 2048; s->who[0].pl.y = FXI(by); s->who[0].pl.z = FXI(bz) + 2048; s->who[0].pl.vx = s->who[0].pl.vz = 0;
    for (i = 0; i < 4; i++) frame(NULL);
    qol_frames(K_UP, 90);
    CHECK(s->who[0].pl.y >= FXI(by + 1) && s->who[0].pl.z > FXI(bz + 4));
    printf("auto-jump ok\n");

    /* view bobbing: walking on flat ground, the eye dips below standing height */
    s->who[0].pl.x = FXI(bx) + 2048; s->who[0].pl.y = FXI(by); s->who[0].pl.z = FXI(bz - 8) + 2048; s->who[0].pl.vx = s->who[0].pl.vz = 0;
    for (i = 0; i < 12; i++) frame(NULL);
    y0 = s->who[0].pl.y + EYE_H;
    CHECK(sc.ey == y0);
    for (i = 0; i < 40; i++) { qol_frames(K_UP, 1); if (s->who[0].pl.y == FXI(by) && sc.ey < y0 - 64) bob = 1; }
    CHECK(bob);
    qol_frames(0, 20);
    CHECK(sc.ey == s->who[0].pl.y + EYE_H);
    printf("view bobbing ok\n");

    /* toggle sneak: a press sneaks (the eye dips), another stands */
    qol_press(K_SNEAK, 0); qol_frames(0, 4);
    CHECK(sc.ey == s->who[0].pl.y + EYE_H - 328);
    qol_press(K_SNEAK, 0); qol_frames(0, 4);
    CHECK(sc.ey == s->who[0].pl.y + EYE_H);
    printf("toggle sneak ok\n");

    /* pick block: looking down at the stone. Creative puts it in an empty hotbar slot and picks that */
    for (i = 0; i < HOTBAR_N; i++) { s->who[0].inv.s[i].item = B_DIRT; s->who[0].inv.s[i].count = 1; }
    s->who[0].inv.s[4].count = 0; s->who[0].inv.s[4].item = 0;
    s->who[0].inv.sel = 1;
    s->who[0].pl.pitch = -15000;
    frame(NULL);
    qol_press(K_PICK, 0); qol_frames(0, 4);
    CHECK(s->who[0].inv.sel == 4 && s->who[0].inv.s[4].item == B_STONE && s->who[0].inv.s[4].count == 1);
    s->who[0].inv.sel = 0;
    pad_press(PAD_DOWN);                              /* the controller's d-pad down: it is in the hotbar now */
    CHECK(s->who[0].inv.sel == 4);
    s->creative = 0;                                  /* survival: only picks a slot that has it */
    s->who[0].inv.s[4].item = B_DIRT; s->who[0].inv.sel = 2;
    qol_press(K_PICK, 0); qol_frames(0, 4);
    CHECK(s->who[0].inv.sel == 2 && s->who[0].inv.s[2].item == B_DIRT);
    s->creative = 1;
    printf("pick block ok\n");

    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
    tap_settings();                                   /* Settings: back to the defaults for any later test */
    tab(1);
    if (!is_ds) tap_row(2);
    tap_row(3);
    tab(0);
    tap_row(4);                                      /* View bobbing */
    settings_back();
    CHECK(setting("autojump") == aj && setting("togglesneak") == 0 && setting("bobbing") == 0);
}

/* 0.9.5: the loading map. A Map tab switch, on by default (an old settings file without it too), kept in the file.
 * On: while a world is built, a square of the area's columns sits above the words and the bar; each cell is dark
 * until its column has loaded, then coloured, the middle first and every cell by the end. Off: the screen as before.
 * Loading never touches the Sim. */
static int lmap_dark(uint16_t v) { return v == COL(3, 3, 4) || v == COL(5, 5, 6); }
static void load095_world(int on, int dim)
{
    static Sim was;
    const uint16_t *px = is_ds ? bot_px : top_px;
    int cs = 120 / dim, side, x0, y0, i, j, n, last = 0, frames = 0, part = 0, first = 1, k;
    if (cs * dim > 128) cs = 128 / dim;
    side = cs * dim; x0 = (256 - side) / 2; y0 = (192 - side - 34) / 2;
    new_world(0);                                   /* Create */
    for (k = 0; k < 3000 && !app_wants_mouse(); k++) {
        frame(NULL);
        if (!k) was = *app_sim();
        else if (!app_wants_mouse()) CHECK(!memcmp(&was, app_sim(), sizeof(was)));   /* nothing in the Sim moves */
        if (!on) {                                   /* as before: the words and the bar at 90 and 106, no square */
            CHECK(px[(y0 - 1) * 256 + x0 - 1] != COL(20, 20, 22) && px[(y0 - 1) * 256 + x0 + 40] != COL(20, 20, 22));
            CHECK(px[107 * 256 + 39] == COL(3, 3, 3) || px[107 * 256 + 39] == COL(14, 26, 10));
            if (k == 1) dump("build/t_app/load095_off.raw", px);
            continue;
        }
        CHECK(px[(y0 - 1) * 256 + x0 - 1] == COL(20, 20, 22) && px[(y0 + side) * 256 + x0 + side] == COL(20, 20, 22));
        CHECK(px[(y0 + side + 29) * 256 + 39] == COL(3, 3, 3) || px[(y0 + side + 29) * 256 + 39] == COL(14, 26, 10));
        for (n = 0, j = 0; j < dim; j++)
            for (i = 0; i < dim; i++) n += !lmap_dark(px[(y0 + j * cs + 1) * 256 + x0 + i * cs + 1]);
        CHECK(n >= last);                            /* a cell once coloured stays */
        if (n && first) {                            /* the middle comes first, the corners last */
            first = 0;
            CHECK(!lmap_dark(px[(y0 + dim / 2 * cs + 1) * 256 + x0 + dim / 2 * cs + 1]));
            CHECK(lmap_dark(px[(y0 + 1) * 256 + x0 + 1]) && lmap_dark(px[(y0 + side - cs + 1) * 256 + x0 + side - cs + 1]));
        }
        if (n > 0 && n < dim * dim && !part++) dump("build/t_app/load095_on.raw", px);
        last = n;
        frames++;
    }
    CHECK(app_wants_mouse());
    if (on) {
        CHECK(last == dim * dim && part > 0);
        printf("loading map: %d x %d columns, %d px each, %d frames filling, all coloured\n", dim, dim, cs, part);
    }
    (void)frames;
    for (i = 0; i < 20; i++) frame(NULL);
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
}

/* 1.9.8: the power goes while the settings are being saved: a second process saves them and is stopped at each byte of the file in
 * turn. What the game reads next is always whole: the old settings, or the new ones */
static int whole_settings(const Platform *p, int achievements)   /* what the game reads: its loadmap, or -1 if anything is lost */
{
    FILE *f;
    char line[64];
    int name = 0;
    app_init(p);
    f = text_open("build/t_app/settings.txt");
    if (!f) return -1;
    while (fgets(line, sizeof(line), f)) name |= !strcmp(line, "username=Cut short\n");
    fclose(f);
    if (!name) return -1;
    frame(NULL);
    tap_settings();
    tab(2);
    tap_row(1);                                      /* saved again from what the game has: nothing is lost there either */
    name = setting("achievements") == achievements && setting("master") == 35 && setting("end") == 1 ? !setting("loadmap") : -1;
    tap_row(1);
    settings_back();
    return name;
}
static void test_cut198(const Platform *p)
{
    static char was[4096], old[4096];
    const char *path = "build/t_app/settings.txt", *tmp = "build/t_app/settings.txt.tmp";
    int n, at, len, bad = 0, killed = 0, done = 0;
    FILE *f = fopen(path, "r");
    CHECK(f);
    len = (int)fread(was, 1, sizeof(was) - 1, f);    /* put back at the end */
    fclose(f);
    CHECK((f = fopen(path, "a")) != NULL);
    fputs("achievements=2d\nmaster=35\nloadmap=1\nusername=Cut short\n", f);
    fclose(f);
    app_init(p);
    frame(NULL);
    tap_settings();
    tab(2);
    tap_row(1); tap_row(1);                          /* now the game's own file, loadmap 1 */
    CHECK((f = fopen(path, "r")) != NULL);
    n = (int)fread(old, 1, sizeof(old) - 1, f);
    fclose(f);
    CHECK(n > 300 && setting("loadmap") == 1);
    fflush(stdout);
    for (at = 0; at <= n; at++) {
        int st;
        pid_t pid = fork();
        CHECK(pid >= 0);
        if (!pid) {
            struct rlimit r = { (rlim_t)at, (rlim_t)at };
            struct rlimit none = { 0, 0 };
            setrlimit(RLIMIT_CORE, &none);
            setrlimit(RLIMIT_FSIZE, &r);             /* the system stops this process at the first byte past it */
            tap_row(1);
            _exit(0);
        }
        CHECK(waitpid(pid, &st, 0) == pid);
        killed += WIFSIGNALED(st) != 0;
        if ((f = fopen(path, "r")) == NULL) { bad++; continue; }
        {
            static char now[4096];
            int m = (int)fread(now, 1, sizeof(now) - 1, f), whole = setting("loadmap");
            fclose(f);
            if (whole == 0 && at == n) done = 1;     /* it got to the end: the new file */
            else if (m != n || memcmp(now, old, (size_t)n)) bad++;
        }
    }
    settings_back();
    CHECK(!bad && killed == n && done);
    /* what the game itself reads after a cut: early, late, and between the old file's removal and the new one's move */
    for (at = 0; at < 5; at++) {
        int k;
        for (k = 0; k < 2; k++) {
            char body[4096], *l;
            int cut = at == 0 ? 0 : at == 1 ? 40 : at == 2 ? n - 1 : n;
            strcpy(body, old);
            CHECK((l = strstr(body, "loadmap=1\n")) != NULL);
            if (k) l[8] = '0';
            CHECK((f = fopen(k ? tmp : path, "w")) != NULL);
            fwrite(body, 1, (size_t)(k ? cut : n), f);
            fclose(f);
        }
        if (at == 4) remove(path);
        CHECK(whole_settings(p, 2) == (at == 4 ? 0 : 1));   /* setting() reads the 2 of 2d */
        CHECK(access(tmp, F_OK));                    /* the next save takes the leftover's place */
    }
    /* a file cut short by an older build beside a whole new one, and an older build's whole file beside a cut new one */
    CHECK((f = fopen(tmp, "w")) != NULL); fputs(old, f); fclose(f);
    CHECK((f = fopen(path, "w")) != NULL); fwrite(old, 1, 100, f); fclose(f);
    CHECK(whole_settings(p, 2) == 1);
    CHECK((f = fopen(path, "w")) != NULL); fwrite(old, 1, (size_t)n - 6, f); fclose(f);
    CHECK((f = fopen(tmp, "w")) != NULL); fwrite(old, 1, 60, f); fclose(f);
    CHECK(whole_settings(p, 2) == 1);
    remove(tmp);
    CHECK((f = fopen(path, "w")) != NULL);
    fwrite(was, 1, (size_t)len, f);
    fclose(f);
    app_init(p);
    frame(NULL);
    printf("settings cut short at each of %d bytes: always whole ok\n", n);
}

static void test_load095(const Platform *p)
{
    char lines[64][64];
    int n = 0, i, dim;
    FILE *f = fopen("build/t_app/settings.txt", "r");
    CHECK(f);                                        /* an older settings file: no loadmap line */
    while (n < 64 && fgets(lines[n], sizeof(lines[n]), f)) if (strncmp(lines[n], "loadmap=", 8)) n++;
    fclose(f);
    CHECK((f = fopen("build/t_app/settings.txt", "w")) != NULL);
    for (i = 0; i < n; i++) fputs(lines[i], f);
    fclose(f);
    CHECK(setting("loadmap") == -99);
    app_init(p);
    frame(NULL);
    tap_settings();                                   /* Settings, Map: the map, then the loading map */
    tab(2);
    settings_back();
    CHECK(setting("loadmap") == 1);                  /* on by default */
    tap_settings();
    tab(2);
    tap_row(1);
    CHECK(setting("loadmap") == 0);
    dump("build/t_app/settings095.raw", is_ds ? bot_px : top_px);
    settings_back();
    app_init(p);                                     /* read back */
    frame(NULL);
    tap_settings();
    tab(2);
    settings_back();
    CHECK(setting("loadmap") == 0);
    dim = is_ds ? 2 * (setting("dsview") / 16 + 1) + 1 : 2 * (setting("view") + 1) + 1;
    if (is_ds && dim > 2 * p->max_radius + 1) dim = 2 * p->max_radius + 1;
    load095_world(0, dim);
    tap_settings();                                   /* on again, the default */
    tab(2);
    tap_row(1);
    CHECK(setting("loadmap") == 1);
    settings_back();
    load095_world(1, dim);
    printf("0.9.5 loading map ok\n");
}

/* 0.9.6: digging cracks, particles and creature shadows. They only draw: the Sim is never written, their numbers
 * are their own, and the DSi's stay inside its small caps */
/* 1.9.2: Small plants, in Graphics on both: Far (the usual) or Near, which draws grass and flowers 10 blocks out; saved, and
 * read back. The PC's Low preset picks Near */
static void test_plants192(const Platform *p)
{
    int row = 6;                                     /* the PC: under the preset and five more */
    if (is_ds) {                                     /* 1.9: the DSi has no Small plants: they thin out in the fog */
        tap_settings();
        tab_graphics();
        CHECK(setting("plants") <= 0);
        settings_back();
        tap_play();
        tap_world(0);
        load_world();
        CHECK(sc.draw3d && sc.plant_reach == 0);
        press(K_PAUSE);
        tap(128, 158);                               /* Save and Quit */
        frame(NULL);
        tap_settings();                              /* 1.9.3: the DSi's Frame pace, under Clouds: Free, Steady */
        tab_graphics();
        tap(240, row_y(2));
        CHECK(setting("pace") == 1);
        tap(192, row_y(2));
        CHECK(setting("pace") == 0);
        tap(240, row_y(3));                          /* 1.9.5: Far pictures, under Frame pace: Sharp, Calm */
        CHECK(setting("farpictures") == 1);
        tap(203, row_y(3));
        CHECK(setting("farpictures") == 0);
        settings_back();
        printf("1.9 dsi: no Small plants row, frame pace and far pictures\n");
        return;
    }
    tap_settings();
    tab_graphics();
    CHECK(setting("plants") <= 0);
    tap(240, row_y(row));                            /* Far, Near */
    CHECK(setting("plants") == 1);
    settings_back();
    app_init(p);                                     /* read back, and into the newest world */
    frame(NULL);
    tap_play();
    tap_world(0);
    load_world();
    CHECK(sc.draw3d && sc.plant_reach == 10);
    press(K_PAUSE);
    tap(128, 130);                                   /* Settings */
    tab_graphics();
    tap(208, row_y(row));
    CHECK(setting("plants") == 0);
    settings_back();
    press(K_PAUSE);
    frame(NULL);
    CHECK(sc.draw3d && sc.plant_reach == 0);
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
    frame(NULL);
    {                                                /* the PC has vsync; 1.9.4: and Most frames, under view bobbing in Video */
        CHECK(setting("pace") == -99 && setting("mostfps") == 1);   /* 120 to start with, as before */
        tap_settings();
        tab(0);
        tap(159, row_y(5));                          /* 60, 120, 144, Free */
        CHECK(setting("mostfps") == 0);
        tap(237, row_y(5));
        CHECK(setting("mostfps") == 3);
        tap(182, row_y(5));
        CHECK(setting("mostfps") == 1);
        settings_back();
    }
    printf("1.9.2 small plants ok: far or near, saved, in the world\n");
}

static void test_fx096(const Platform *p)
{
    static FxQuad q[FX_PART_PC];
    static FxShadow sh[FX_SHADOW_PC];
    static Sim was;
    static Mob mobs[MOB_MAX];
    static uint16_t before[256], tpx[256];
    fx32 cq[3][4][3];
    uint8_t cuv[3][4][2], al[256];
    uint16_t px[256];
    SoundEv ev[4];
    Scene s2;
    Input in;
    int level = is_ds ? FX_DSI : FX_ALL, cap = is_ds ? FX_PART_DS : FX_PART_PC, most = is_ds ? FX_SHADOW_DS : FX_SHADOW_PC;
    int i, k, n, prev = 0, stages = 0, top = 0, match = 0, nq;
    int32_t tx, ty, tz, bid;
    fx32 gy;

    for (k = 0; k < CRACK_STAGES; k++) {             /* the crack grows from stage to stage, keeping its lines */
        crack_tex(k, px);
        for (n = 0, i = 0; i < 256; i++) {
            int line = (px[i] & 0x8000) && (px[i] & 31) < 10;
            n += line;
            if (k && (before[i] & 0x8000) && (before[i] & 31) < 10) CHECK(line);
        }
        CHECK(n > prev && n < 100);
        prev = n;
        memcpy(before, px, sizeof(before));
    }
    CHECK(prev >= 50);
    shadow_tex(px, al);                              /* dark in the middle, nothing at the corners */
    CHECK(al[8 * 16 + 8] > 150 && al[0] == 0 && (px[8 * 16 + 8] & 0x8000) && !(px[0] & 0x8000));

    if (!is_ds) {                                    /* the PC's setting (1.3.2: in Graphics) */
        tap_settings();
        tab_graphics();                              /* 1.3.2: Graphics, under the preset and the view */
        tap(208, row_y(2));
        CHECK(setting("particles") == FX_FEWER);
        tap(240, row_y(2));
        CHECK(setting("particles") == FX_OFF);
        dump("build/t_app/fx096_set.raw", top_px);
        settings_back();
        app_init(p);                                 /* read back */
        frame(NULL);
        tap_settings();
        tab_graphics();
        tap(176, row_y(2));
        CHECK(setting("particles") == FX_ALL);
        settings_back();
    } else {                                         /* 1.8: the DSi's Graphics page: its few particles or none, flat clouds or none */
        CHECK(setting("particles") != FX_OFF);       /* on to start with */
        tap_settings();
        tab_graphics();
        tap(240, row_y(0));                          /* Particles: On, Off (1.9: first again, Speed or looks is gone) */
        CHECK(setting("particles") == FX_OFF);
        tap(208, row_y(1));                          /* Clouds: Off, Flat */
        CHECK(setting("clouds") == 0);
        dump("build/t_app/graphics185_dsi.raw", bot_px);
        settings_back();
        app_init(p);                                 /* read back */
        frame(NULL);
        tap_settings();
        tab_graphics();
        tap(214, row_y(0));
        CHECK(setting("particles") == FX_ALL);
        tap(240, row_y(1));
        CHECK(setting("clouds") == 1);
        settings_back();
        printf("1.8 dsi graphics page ok: particles and clouds can be turned off\n");
    }

    new_world(0);
    load_world();
    CHECK(!app_sim()->creative && sc.fx == level);
    if (is_ds) {                                     /* look down at the ground */
        memset(&in, 0, sizeof(in));
        in.ptr_down = 1; in.ptr_x = 128; in.ptr_y = 60; in.ptr_moved = 1;
        frame(&in);
        in.ptr_y = 99;
        frame(&in);
        frame(NULL);
    } else {
        memset(&in, 0, sizeof(in));
        in.look_dy = 117;
        frame(&in);
    }
    frame(NULL);
    CHECK(sc.has_target && !sc.crack);
    tx = sc.tx; ty = sc.ty; tz = sc.tz;
    bid = world_get(sc.w, tx, ty, tz);
    memset(&in, 0, sizeof(in));
    in.held = K_BREAK;
    for (i = 0; i < 400 && world_get(sc.w, tx, ty, tz) != B_AIR; i++) {   /* dig it: the crack grows with the digging */
        frame(&in);
        if (sc.crack) {
            CHECK(sc.crack >= top && sc.crack <= CRACK_STAGES && sc.crack_x == tx && sc.crack_y == ty && sc.crack_z == tz);
            if (sc.crack > top) stages++;
            top = sc.crack;
            n = crack_quads(&sc, cq, cuv);
            CHECK(n >= 1 && n <= 3);
            for (k = 0; k < 4; k++) CHECK(cq[0][k][0] > -FXI(3) && cq[0][k][0] < FXI(3) && cq[0][k][1] > -FXI(4) && cq[0][k][1] < FXI(2)
                                          && cuv[0][k][0] <= 16 && cuv[0][k][1] <= 16);
        }
    }
    CHECK(world_get(sc.w, tx, ty, tz) == B_AIR && !sc.crack);
    CHECK(stages >= (is_ds ? 4 : 5) && top == CRACK_STAGES);
    CHECK(fx_count() > 0 && fx_count() <= cap);      /* bits from the digging and the break */
    nq = fx_particle_quads(&sc, cap, q);
    CHECK(nq > 0 && nq <= fx_count());
    tex_generate(BLOCKS[bid].tex[0], tpx);
    for (i = 0; i < nq; i++) {
        for (k = 0; k < 4; k++) CHECK(q[i].q[k][0] > -FXI(8) && q[i].q[k][0] < FXI(8) && q[i].q[k][1] > -FXI(8) && q[i].q[k][1] < FXI(8));
        CHECK(q[i].alpha >= 1 && q[i].alpha <= 31 && q[i].light <= 15);
        for (k = 0; k < 256; k++) if ((tpx[k] | 0x8000) == q[i].col) { match++; break; }
    }
    CHECK(match > 0);                                /* in the block's own colours */
    printf("fx096: dug block %d: %d crack stages shown, %d particles (%d in its colours)\n", (int)bid, stages, nq, match);

    was = *app_sim();                                /* bursts, fades and shadows: none of it writes the Sim */
    memset(ev, 0, sizeof(ev));
    ev[0].id = SND_EXPLODE; ev[1].id = SND_SPLASH; ev[2].id = SND_BREAK; ev[2].arg = MAT_SAND; ev[3].id = SND_FIZZ;
    for (k = 0; k < 4; k++) { ev[k].x = fx_floor(sc.ex) + 2; ev[k].y = (int16_t)fx_floor(sc.ey); ev[k].z = fx_floor(sc.ez); }
    for (i = 0; i < 40; i++) fx_sound(sc.w, ev, 4, sc.ex, sc.ey, sc.ez, level);
    CHECK(fx_count() == cap);                        /* full, never more */
    fx_tick(sc.w, app_sim(), level);
    fx_move(sc.w, 16);
    nq = fx_particle_quads(&sc, cap, q);
    CHECK(nq > 0 && nq <= cap);
    if (!is_ds) {
        fx_sound(sc.w, ev, 4, sc.ex, sc.ey, sc.ez, FX_FEWER);
        for (i = 0; i < 40; i++) fx_sound(sc.w, ev, 4, sc.ex, sc.ey, sc.ez, FX_FEWER);
        CHECK(fx_count() == FX_PART_PC / 3);
        fx_sound(sc.w, ev, 4, sc.ex, sc.ey, sc.ez, FX_OFF);
        CHECK(fx_count() == 0);
        s2 = sc; s2.fx = FX_OFF;
        CHECK(fx_particle_quads(&s2, cap, q) == 0);
        fx_sound(sc.w, ev, 4, sc.ex, sc.ey, sc.ez, FX_ALL);
        CHECK(fx_count() > 0);
    }
    for (i = 0; i < 60; i++) fx_move(sc.w, 100);     /* six seconds: all gone */
    CHECK(fx_count() == 0);

    memset(mobs, 0, sizeof(mobs));                   /* shadows: under a pig on the ground, fainter above it, none high up */
    s2 = sc;
    s2.mobs = mobs;
    s2.drops = NULL;
    mobs[0].kind = MOB_PIG; mobs[0].health = 50;
    mobs[0].b.x = app_sim()->who[0].pl.x + FXI(2); mobs[0].b.y = app_sim()->who[0].pl.y; mobs[0].b.z = app_sim()->who[0].pl.z;
    while (world_get(sc.w, fx_floor(mobs[0].b.x), fx_floor(mobs[0].b.y), fx_floor(mobs[0].b.z)) != B_AIR) mobs[0].b.y += FX_ONE;
    while (world_get(sc.w, fx_floor(mobs[0].b.x), fx_floor(mobs[0].b.y) - 1, fx_floor(mobs[0].b.z)) == B_AIR) mobs[0].b.y -= FX_ONE;
    mobs[0].b.y = FXI(fx_floor(mobs[0].b.y));
    CHECK(fx_shadow_quads(&s2, most, sh) == 1 && sh[0].alpha == 16);
    gy = sh[0].q[0][1] + s2.ey - mobs[0].b.y;        /* just above the ground */
    CHECK(gy > 0 && gy < 128);
    CHECK(sh[0].q[1][0] - sh[0].q[0][0] > FXI(1) / 2 && sh[0].q[2][2] - sh[0].q[1][2] > FXI(1) / 2);
    mobs[0].b.y += FXI(2);
    CHECK(fx_shadow_quads(&s2, most, sh) == 1 && sh[0].alpha == 8);
    mobs[0].b.y += FXI(3);
    CHECK(fx_shadow_quads(&s2, most, sh) == 0);
    mobs[0].b.y -= FXI(5);
    for (i = 1; i < MOB_MAX; i++) { mobs[i] = mobs[0]; mobs[i].b.x += FXI(i % 6) / 2; mobs[i].b.z += FXI(i / 6) / 2; }
    n = fx_shadow_quads(&s2, most, sh);
    CHECK(n == most);                                /* nearest ones only */
    CHECK(!memcmp(&was, app_sim(), sizeof(was)));
    printf("fx096: caps %d particles, %d shadows, 3 crack faces: %d quads at most%s\n", cap, most, cap + most + 3,
           is_ds ? " of the 150 kept for things" : "");
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
    printf("0.9.6 cracks, particles and shadows ok\n");
}

/* 0.9.6: the sky (the sun and moon's paths, the glow at dawn and dusk only, stars at night, rain hiding them, smooth
 * colours, the dome, the clouds drifting east) and the grass and leaf colours by biome (one colour in classic worlds,
 * neighbours matching at their edges, gentle steps across borders), with what they cost the DSi */
#define CLOUD_DS_TEST 44                             /* the DSi's cloud range (plat/ds/main.c CLOUD_DS_RANGE) */
static void test_sky096(void)
{
    static SkyVert dome[SKY_SEGS_PC * 5][4];
    static fx32 st[SKY_STARS_PC][4][3];
    static CloudBox cb[4096], cb2[4096];
    static Column col[2];
    static World tw;
    Scene s;
    SkyLook k, m;
    fx32 q[4][3];
    uint16_t px[256], tc[4];
    int i, j, n, v, ch, step = 0, worst = 0, on = 0, ds_most = 0, pc_quads = 0, gx, gz, distinct = 0;
    long sun = 0, moon = 0;
    static uint16_t seen[4096];
    uint8_t pos[4][3] = { { 0, 0, 0 }, { 64, 0, 0 }, { 64, 0, 64 }, { 0, 0, 64 } };

    memset(&s, 0, sizeof(s));
    s.time = 6000;                                   /* noon: the sun straight up, no glow, no stars */
    sky_look(&s, &k);
    CHECK(k.show && k.sun[1] > 4090 && k.sun_a == 255 && k.moon_a == 0 && k.star_a == 0 && k.glow_a == 0);
    CHECK(k.zenith[2] > k.zenith[0] + 80 && k.horizon[0] > k.zenith[0] && !sky_body(&k, 1, FXI(100), q));
    CHECK(sky_body(&k, 0, FXI(100), q) && q[0][1] > FXI(98) && q[2][1] > FXI(98));
    CHECK(sky_dome(&k, SKY_SEGS_PC, 0, FXI(100), SKY_SEGS_PC * 5, dome) == SKY_SEGS_PC * 5);
    CHECK(sky_dome(&k, SKY_SEGS_DS, 1, FXI(76), 24, dome) == 0);   /* the DSi's band: only at dawn and dusk */
    printf("sky noon: zenith %d %d %d, horizon %d %d %d\n", k.zenith[0], k.zenith[1], k.zenith[2], k.horizon[0], k.horizon[1], k.horizon[2]);
    s.time = 0;                                      /* sunrise: in the east, a strong glow there */
    sky_look(&s, &k);
    CHECK(k.sun[0] > 4090 && k.glow_a > 200 && k.glow_x == 1 && k.star_a == 0);
    n = sky_dome(&k, SKY_SEGS_DS, 1, FXI(76), 24, dome);
    CHECK(n > 0 && n <= 12);
    for (i = 0; i < n; i++) for (v = 0; v < 4; v++) {   /* the band's edges are the clear colour; every corner 76 out */
        int32_t x = fx_floor(dome[i][v].p[0] * 4), y = fx_floor(dome[i][v].p[1] * 4), z = fx_floor(dome[i][v].p[2] * 4), d = x * x + y * y + z * z;
        CHECK(d > 300 * 300 && d < 308 * 308);
        if (dome[i][v].p[1] < 0 || dome[i][v].p[1] > FXI(30))
            for (ch = 0; ch < 3; ch++) CHECK(dome[i][v].c[ch] == k.fog[ch]);
    }
    printf("sky sunrise: glow %d %d %d strength %d, DSi band %d quads\n", k.glow[0], k.glow[1], k.glow[2], k.glow_a, n);
    s.yaw = 16384;                                   /* looking east, into it: the fog takes the glow */
    sky_look(&s, &m);
    CHECK(m.fog[1] < k.fog[1] && m.fog[0] >= k.fog[0] - 2);
    s.yaw = 0;
    s.time = 12000;                                  /* sunset: in the west */
    sky_look(&s, &k);
    CHECK(k.sun[0] < -4090 && k.glow_a > 200 && k.glow_x == -1);
    s.time = 18000;                                  /* midnight: the moon up, the stars out */
    sky_look(&s, &k);
    CHECK(k.sun[1] < -4090 && k.sun_a == 0 && k.moon_a == 255 && k.star_a == 255 && k.glow_a == 0);
    CHECK(k.zenith[0] < 20 && k.zenith[2] < 30 && sky_body(&k, 1, FXI(100), q) && !sky_body(&k, 0, FXI(100), q));
    n = sky_stars(&k, SKY_STARS_PC, FXI(100), 410, st);
    CHECK(n == SKY_STARS_PC);
    for (i = 0; i < n; i++) for (v = 0; v < 4; v++) CHECK(st[i][v][1] > 0);
    CHECK(sky_stars(&k, SKY_STARS_DS, FXI(72), 1229, st) == SKY_STARS_DS);
    s.rain = 100; s.thunder = 100;                   /* a storm hides them and greys the sky */
    sky_look(&s, &m);
    CHECK(m.moon_a == 0 && m.star_a == 0 && !sky_body(&m, 1, FXI(100), q) && !sky_stars(&m, 24, FXI(72), 1229, st));
    s.time = 0;
    sky_look(&s, &m);
    CHECK(m.sun_a == 0 && m.glow_a == 0);
    s.rain = s.thunder = 0;
    s.nether = 1; sky_look(&s, &m); CHECK(!m.show && !sky_dome(&m, 16, 0, FXI(100), 80, dome)); s.nether = 0;
    s.underground = 1; sky_look(&s, &m); CHECK(!m.show); s.underground = 0;
    s.in_water = 1; sky_look(&s, &m); CHECK(!m.show); s.in_water = 0;
    for (i = 11800; i < 24400; i += 5) {             /* through dusk and dawn the colours move a little at a time */
        int t;
        s.time = (uint32_t)(i % DAY_TICKS);
        sky_look(&s, &m);
        if (i > 11800) for (ch = 0; ch < 3; ch++) {
            t = m.horizon[ch] - k.horizon[ch]; if (t < 0) t = -t; if (t > step) step = t;
            t = m.zenith[ch] - k.zenith[ch]; if (t < 0) t = -t; if (t > step) step = t;
        }
        k = m;
    }
    CHECK(step <= 2);
    for (i = 0; i < 2; i++) {                        /* the sun and moon pictures: solid, the sun brighter and warmer */
        sky_texture(i, px);
        for (j = 0; j < 256; j++) {
            CHECK(px[j] & 0x8000);
            if (i) moon += (px[j] & 31) + ((px[j] >> 5) & 31); else sun += (px[j] & 31) + ((px[j] >> 5) & 31) - ((px[j] >> 10) & 31);
        }
    }
    CHECK(sun > moon * 3 / 4 && sun > 256 * 30);
    printf("sky: steps through dusk at most %d, stars %d (DSi 24)\n", step, n);

    /* clouds: the same boxes 100 ticks on, 3 blocks further east; the DSi's few fit its cap */
    s.time = 5000; s.ex = FXI(100); s.ey = FXI(70); s.ez = FXI(-40);
    n = cloud_boxes(&s, 160, 0, 4096, cb);
    s.time = 5100; s.ex += FXI(3);
    CHECK(n > 20 && cloud_boxes(&s, 160, 0, 4096, cb2) == n && !memcmp(cb, cb2, sizeof(cb[0]) * (size_t)n));
    for (i = 0; i < n; i++) {
        CHECK(cb[i].y1 - cb[i].y0 == FXI(CLOUD_H) && cb[i].y0 == FXI(CLOUD_Y - 70) && cb[i].x1 - cb[i].x0 == FXI(CLOUD_CELL));
        pc_quads += 2;
        for (j = 0; j < 4; j++) pc_quads += (cb[i].open >> j) & 1;
    }
    for (gz = 0; gz < 64; gz++) for (gx = 0; gx < 64; gx++) {   /* how much of the sky is cloud, over a few places */
        s.ex = FXI(gx * 37); s.ez = FXI(gz * 53);
        if (!gx && !gz) continue;
        if ((gx | gz) & 7) continue;
        v = cloud_boxes(&s, CLOUD_DS_TEST, 1, 4096, cb2);
        if (v > ds_most) ds_most = v;
        on += cloud_boxes(&s, 200, 0, 4096, cb2);
    }
    on = on * 100 / (63 * 873);                     /* a 200-block circle holds about 873 cells */
    CHECK(on >= 20 && on <= 60);
    s.nether = 1; CHECK(!cloud_boxes(&s, 160, 1, 16, cb)); s.nether = 0;
    printf("clouds: %d%% of the sky, %d boxes in 160 blocks (%d quads in 3D), DSi flat at most %d in %d blocks\n", on, n, pc_quads, ds_most, CLOUD_DS_TEST);

    /* grass and leaf colours: classic one colour; terrain 6's corners match across columns and change gently */
    registry_init();
    memset(&tw, 0, sizeof(tw));
    tw.seed = 4242; tw.gen = 1;
    tint_column(&tw, &col[0]);
    for (i = 1; i < TINT_N * TINT_N; i++) CHECK(col[0].tint[0][i] == col[0].tint[0][0] && col[0].tint[1][i] == col[0].tint[1][0]);
    CHECK(tint_corners(&col[0], T_GRASS_TOP, pos, tc) && tint_corners(&col[0], T_FERN, pos, tc) && tint_corners(&col[0], T_LEAVES, pos, tc));
    CHECK(!tint_corners(&col[0], T_STONE, pos, tc) && !tint_corners(&col[0], T_GRASS_SIDE, pos, tc));
    CHECK(!tint_corners(&col[0], T_BIRCH_LEAVES, pos, tc) && !tint_corners(&col[0], T_SPRUCE_LEAVES, pos, tc));   /* their own colours */
    for (i = 0; i < T_COUNT; i++) CHECK(!!tint_kind(i) == (i == T_GRASS_TOP || i == T_TALL_GRASS || i == T_FERN || i == T_LEAVES
                                        || (i >= T_TALL_LOW + 8 && i < T_TALL_LOW + 12)));   /* 1.7.4: long grass and large fern */
    CHECK(tint_plain(T_STONE) == 0xFFFF && tint_plain(T_LEAVES) == col[0].tint[1][0] && tint_plain(T_FERN) == col[0].tint[0][0]);   /* held, dropped */
    memset(seen, 0, sizeof(seen));
    for (v = 5; v <= 6; v++) {
        tw.gen = (uint16_t)v;
        for (gz = -24; gz < 24; gz++) for (gx = -24; gx < 24; gx++) {
            col[0].cx = gx; col[0].cz = gz; tint_column(&tw, &col[0]);
            col[1].cx = gx + 1; col[1].cz = gz; tint_column(&tw, &col[1]);
            for (j = 0; j < TINT_N; j++) CHECK(col[0].tint[0][j * TINT_N + 16] == col[1].tint[0][j * TINT_N]);
            for (j = 0; j < TINT_N * TINT_N; j++) {
                uint16_t a = col[0].tint[0][j];
                if (!seen[a & 4095]) { seen[a & 4095] = 1; distinct++; }
                for (i = 0; i < 2; i++) {                /* to the next corner along x and along z */
                    int nb = i ? j + TINT_N : j + 1;
                    if ((i ? j / TINT_N == 16 : j % TINT_N == 16)) continue;
                    for (ch = 0; ch < 3; ch++) {
                        int t = ((a >> (ch * 5)) & 31) - ((col[0].tint[0][nb] >> (ch * 5)) & 31);
                        if (t < 0) t = -t;
                        if (t > worst) worst = t;
                    }
                }
            }
        }
    }
    CHECK(distinct > 40 && worst <= 2);
    printf("biome colours: 2 x 48 x 48 columns, %d grass colours, steps of at most %d (of 31) from block to block\n", distinct, worst);
    printf("0.9.6 sky ok\n");
}

/* 0.9.7 looks: smooth lighting (only even faces merge; soft corners by solid blocks; what it costs in quads on this
 * terrain), paintings (26 of our own, the largest that fit, sneak + use steps through all that fit, a cell going takes
 * the whole picture and gives one painting, how both front ends draw them) and signs (16 ways on a post, dye and
 * glowstone on the writing, use to write again, turned boards) */
static int looks_quads(World *w, int smooth, int lean, int32_t ex, int32_t ey, int32_t ez, int *near, uint32_t *lost)
{
    int i, sy, n = 0;
    w->smooth = (uint8_t)smooth; w->lean_mesh = (uint8_t)lean;
    w->lost_quads = 0;
    for (i = 0; i < w->dim * w->dim; i++) if (w->cols[i].loaded) for (sy = 0; sy < WORLD_SECS_Y; sy++) w->cols[i].sec[sy]->dirty = 1;
    world_mesh_step(w, 1 << 30);
    *near = 0;
    for (i = 0; i < w->dim * w->dim; i++) {
        const Column *c = &w->cols[i];
        if (!c->loaded) continue;
        for (sy = 0; sy < WORLD_SECS_Y; sy++) {
            int32_t dx = c->cx * 16 + 8 - ex, dy = sy * 16 + 8 - ey, dz = c->cz * 16 + 8 - ez;
            n += c->sec[sy]->quads;
            if (dx * dx + dy * dy + dz * dz <= 24 * 24) *near += c->sec[sy]->quads;   /* sections with a part within 16 blocks */
        }
    }
    *lost = w->lost_quads;
    return n;
}

static const Quad *looks_quad_at(const World *w, int32_t x, int32_t y, int32_t z, int face)   /* the 1 x 1 face of a block */
{
    const Column *c = world_column(w, x >> 4, z >> 4);
    const MeshChunk *m;
    int i;
    if (!c) return NULL;
    for (m = c->sec[y >> 4]->mesh; m; m = m->next) for (i = 0; i < m->n; i++) {
        const Quad *q = &m->q[i];
        if (QUAD_FACE(q) == face && !(q->face & QUAD_FINE) && q->x == (x & 15) && q->y == (y & 15) && q->z == (z & 15)) return q;
    }
    return NULL;
}

static void test_looks097(const Platform *p)
{
    static Sim ts;
    World *w;
    SimIn in;
    RayHit r;
    uint32_t ev, lost0, lost1;
    int i, k, n, near0, near1, flat, sm, seen, start, kind;
    int32_t ex, ey, ez, bx, by = 112, bz, mid[3];
    fx32 q[4][3];
    SmoothCorner cn[4];
    const Quad *fq;
    BlockEnt *e;
    Scene s2;
    int pick[16];
    uint16_t small[32 * 32];
    (void)p;

    if (!is_ds) {                                    /* the PC's setting: Graphics tab (1.3.2), on by default, saved */
        tap_settings();
        tab_graphics();
        CHECK(setting("smooth") == 1);
        tap_row(4);
        CHECK(setting("smooth") == 0);
        tap_row(4);
        CHECK(setting("smooth") == 1);
        settings_back();
    } else CHECK(setting("smooth") == -99);          /* the DSi draws flat */
    new_world(0);
    load_world();
    w = sc.w;
    CHECK(w->smooth == !is_ds);
    ex = fx_floor(sc.ex); ey = fx_floor(sc.ey); ez = fx_floor(sc.ez);

    /* smooth lighting on this new world's ground: what it costs */
    flat = looks_quads(w, 0, 0, ex, ey, ez, &near0, &lost0);
    sm = looks_quads(w, 1, 0, ex, ey, ez, &near1, &lost1);
    CHECK(sm > flat && sm < flat * 3);
    printf("looks097: smooth lighting on terrain %d: %d quads flat, %d smooth (+%d%%), %d KB more mesh; near the eye "
           "(sections within 24 blocks) %d flat, %d smooth; lost %u\n", (int)w->gen, flat, sm, (sm - flat) * 100 / flat,
           (sm - flat) * 8 / 1024, near0, near1, (unsigned)lost1);
    n = looks_quads(w, 0, 1, ex, ey, ez, &near0, &lost0);
    printf("looks097: the DSi's lean mesh here: %d quads, %d near; smooth would need every corner's light (not lean) and "
           "4 colours a quad\n", n, near0);

    /* soft corners: a stone floor high in the sky, one block on it */
    bx = ex + 3; bz = ez + 3;
    for (k = -3; k <= 3; k++) for (i = -3; i <= 3; i++) world_set(w, bx + i, by, bz + k, B_STONE);
    world_set(w, bx, by + 1, bz, B_STONE);
    looks_quads(w, 1, 0, ex, ey, ez, &near0, &lost0);
    fq = looks_quad_at(w, bx - 1, by, bz, 2);        /* the floor beside the block: its own quad, two corners shaded */
    CHECK(fq && QUAD_W(fq) == 1 && QUAD_H(fq) == 1 && quad_smooth(w, world_column(w, bx >> 4, bz >> 4), by >> 4, fq, cn));
    for (k = 0, n = 0; k < 4; k++) {
        uint8_t pos[4][3], uv[4][2];
        quad_corners(fq, pos, uv);
        CHECK(cn[k].ao == ((pos[k][0] >> 2) == ((bx - 1) & 15) + 1));   /* the corners on the block's side */
        CHECK(cn[k].n == (cn[k].ao ? 3 : 4) && cn[k].l[0] == 0xF0);
        n += cn[k].ao;
    }
    CHECK(n == 2);
    for (i = 0, n = 0; i < 4; i++) {
        const Quad *cq = looks_quad_at(w, bx - 3 + (i & 1) * 6, by, bz - 3 + (i >> 1) * 6, 2);
        n += cq && QUAD_W(cq) == 1 && QUAD_H(cq) == 1;
    }
    CHECK(n == 0);                                   /* the floor's far corners are even: merged into bigger quads */
    world_set(w, bx, by + 1, bz, B_AIR);
    for (k = -3; k <= 3; k++) for (i = -3; i <= 3; i++) world_set(w, bx + i, by, bz + k, B_AIR);
    looks_quads(w, w->smooth, is_ds, ex, ey, ez, &near0, &lost0);   /* back as the platform has it */
    w->lean_mesh = (uint8_t)is_ds;
    printf("looks097: soft corners beside a block ok\n");

    /* paintings: every picture has its size, a frame, and fits the DSi's half size */
    for (k = 0; k < PAINT_KINDS; k++) {
        int pw, ph;
        CHECK(PAINT_W[k] >= 1 && PAINT_W[k] <= 4 && PAINT_H[k] >= 1 && PAINT_H[k] <= 4 && painting_title(k)[0]);
        CHECK(paint_px(k, 0, 0) & 0x8000);
        if (k < PAINT_OLD) continue;
        CHECK(paint_px(k, 0, 5) == paint_px(k, 5, 0) && paint_px(k, PAINT_W[k] * 16 - 1, 3) == paint_px(k, 3, PAINT_H[k] * 16 - 1));
        paint_small(k, small, &pw, &ph);
        CHECK(pw == PAINT_W[k] * 8 && ph == PAINT_H[k] * 8 && pw <= 32 && ph <= 32 && (small[0] & 0x8000));
    }
    CHECK(PAINT_KINDS >= 25 && PAINT_W[25] == 4 && PAINT_H[25] == 4 && PAINT_W[21] == 4 && PAINT_H[21] == 3);

    /* a wall 6 x 6 high in the air, facing north; a Sim of the test's own stands in front */
    sim_init(&ts, 0);
    ts.who[0].pl.x = FXI(bx) + 2048; ts.who[0].pl.y = FXI(by - 2); ts.who[0].pl.z = FXI(bz - 5) + 2048;
    ts.area_cx = bx >> 4; ts.area_cz = bz >> 4;       /* wherever this world began */
    for (k = 0; k < 6; k++) for (i = 0; i < 6; i++) world_set(w, bx + i, by + k, bz, B_STONE);
    memset(&r, 0, sizeof(r));
    r.hit = 1; r.x = bx + 2; r.y = by + 2; r.z = bz; r.px = bx + 2; r.py = by + 2; r.pz = bz - 1;
    CHECK(home_place(w, &ts, &ts.who[0], B_PAINTING, &r, &ev) && (ev & SIM_EV_PLACED));
    e = sim_ent(&ts, bx + 3, by + 1, bz - 1);         /* centred on the cell aimed at: right is -x facing north */
    CHECK(e && e->kind == ENT_PAINTING && e->burn >= 23 && e->burn < PAINT_KINDS);   /* the largest: 4 x 4 */
    for (k = 0; k < 4; k++) for (i = 0; i < 4; i++) {
        bid_t b = world_get(w, bx + 3 - i, by + 1 + k, bz - 1);
        CHECK(state_base(b) == B_PAINTING && BLOCKS[b].level == 4 + i + 4 * k && BLOCKS[b].shape == SHAPE_ART_N);
    }
    CHECK(painting_quad(w, e, 256, q, &kind, mid) && kind == e->burn);
    CHECK(q[0][0] == FXI(bx + 4) && q[1][0] == FXI(bx) && q[0][1] == FXI(by + 5) && q[3][1] == FXI(by + 1)
          && q[0][2] == FXI(bz) - 256 && q[2][2] == q[0][2] && mid[0] == bx + 2 && mid[1] == by + 2);
    s2 = sc; s2.ents = ts.ent; s2.decor = NULL;
    s2.ex = FXI(bx) + 2048; s2.ey = FXI(by + 2); s2.ez = FXI(bz - 6);
    CHECK(painting_nearest(&s2, NULL, 32, 8, pick) == 1 && pick[0] == (int)(e - ts.ent));
    start = e->burn;
    for (k = PAINT_OLD, n = 0, i = 0; k < PAINT_KINDS; k++) {   /* texture memory: the PC's whole, the DSi's half size */
        int th = PAINT_H[k] * 8;
        n += PAINT_W[k] * 16 * (PAINT_H[k] == 3 ? 64 : PAINT_H[k] * 16) * 4;
        i += PAINT_W[k] * 8 * (th <= 8 ? 8 : th <= 16 ? 16 : 32) * 2;
    }
    printf("looks097: %d paintings, %d new: PC textures %d KB (RGBA), DSi %d bytes (RGB555, 8 texels a block)\n",
           PAINT_KINDS, PAINT_KINDS - PAINT_OLD, n / 1024, i);
    CHECK(i <= 17 * 1024);
    for (k = 0, seen = 0; k < PAINT_KINDS; k++) {    /* sneak + use: every picture fits here, each in turn, then round */
        BlockEnt *pe;
        bid_t b = world_get(w, bx + 3, by + 1, bz - 1);
        int now = BLOCKS[b].level < PAINT_OLD ? BLOCKS[b].level : (pe = sim_ent(&ts, bx + 3, by + 1, bz - 1)) ? pe->burn : -1;
        CHECK(now >= 0 && painting_kind(w, &ts, bx + 3 - (PAINT_W[now] - 1), by + PAINT_H[now], bz - 1) == now);
        seen |= 1 << now;
        for (i = 0, n = 0; i < 16; i++) n += state_base(world_get(w, bx + 3 - (i & 3), by + 1 + (i >> 2), bz - 1)) == B_PAINTING;
        CHECK(n == PAINT_W[now] * PAINT_H[now]);     /* the cells it no longer covers are free again */
        CHECK(home_painting_next(w, &ts, bx + 3, by + 1, bz - 1) == SIM_EV_CLICK);
    }
    CHECK(seen == (1 << PAINT_KINDS) - 1 && (e = sim_ent(&ts, bx + 3, by + 1, bz - 1)) && e->burn == start);
    sim_set_block(w, &ts, bx + 1, by + 3, bz - 1, B_AIR);   /* one cell taken: the whole picture goes */
    for (k = 0, n = 0; k < 4; k++) for (i = 0; i < 4; i++) n += world_get(w, bx + 3 - i, by + 1 + k, bz - 1) != B_AIR;
    CHECK(n == 0 && !sim_ent(&ts, bx + 3, by + 1, bz - 1));
    CHECK(home_place(w, &ts, &ts.who[0], B_PAINTING, &r, &ev) && (ev & SIM_EV_PLACED));
    memset(ts.drop, 0, sizeof(ts.drop));
    sim_set_block(w, &ts, bx + 2, by + 4, bz, B_AIR);   /* its wall goes under one cell: one painting drops */
    memset(&in, 0, sizeof(in));
    in.yaw = 0; in.pitch = 0;
    for (i = 0; i < 6; i++) sim_step(w, &ts, &in);
    for (k = 0, n = 0, i = 0; i < DROP_MAX; i++) if (ts.drop[i].k.count && ts.drop[i].k.item == B_PAINTING) n += ts.drop[i].k.count;
    for (k = 0; k < 16; k++) CHECK(world_get(w, bx + 3 - (k & 3), by + 1 + (k >> 2), bz - 1) == B_AIR);
    CHECK(n == 1);
    world_set(w, bx + 2, by + 4, bz, B_STONE);
    for (k = 0; k < 2; k++) {                       /* a single block of wall takes a single one; two across, two by one */
        for (n = 0; n < 6; n++) for (i = 0; i < 6; i++) world_set(w, bx + i, by + n, bz, B_AIR);
        world_set(w, bx + 2, by + 2, bz, B_STONE);
        if (k) world_set(w, bx + 1, by + 2, bz, B_STONE);   /* to the right, seen from the north */
        CHECK(home_place(w, &ts, &ts.who[0], B_PAINTING, &r, &ev) && (ev & SIM_EV_PLACED));
        {
            bid_t b = world_get(w, bx + 2, by + 2, bz - 1);
            BlockEnt *pe = sim_ent(&ts, bx + 2, by + 2, bz - 1);
            int got = BLOCKS[b].level < PAINT_OLD ? BLOCKS[b].level : pe ? pe->burn : -1;
            CHECK(got >= 0 && PAINT_H[got] == 1 && PAINT_W[got] == 1 + k);
        }
        sim_set_block(w, &ts, bx + 2, by + 2, bz - 1, B_AIR);
        CHECK(world_get(w, bx + 1, by + 2, bz - 1) == B_AIR);
    }
    printf("looks097: the largest that fit; sneak + use steps through all %d on a 4 x 4 wall; one drops\n", PAINT_KINDS);

    /* signs: 16 ways on a post, as the player looks; dye, glowstone, writing again */
    for (i = 0; i < 6; i++) for (n = 0; n < 6; n++) world_set(w, bx + i, by + n, bz, B_AIR);
    world_set(w, bx, by, bz, B_STONE);
    for (k = 0; k < 16; k++) {
        int wall = 0;
        bid_t b;
        world_set(w, bx, by + 1, bz, B_AIR);
        memset(ts.ent, 0, sizeof(ts.ent));
        ts.who[0].open = OPEN_NONE;
        ts.who[0].pl.x = FXI(bx) + 2048; ts.who[0].pl.y = FXI(by + 1); ts.who[0].pl.z = FXI(bz) + 2048;
        memset(&ts.who[0].inv, 0, sizeof(ts.who[0].inv));
        ts.who[0].inv.s[0].item = B_SIGN; ts.who[0].inv.s[0].count = 1;
        memset(&in, 0, sizeof(in));
        in.yaw = (uint16_t)(32768u - (uint32_t)k * 4096u + 900u);   /* a little off the 16 ways: still that one */
        in.pitch = -16384;                          /* straight down at the stone under the feet */
        for (i = 0; i < 8 && state_base(world_get(w, bx, by + 1, bz)) != B_SIGN; i++) {
            in.held = in.press = (uint8_t)(i & 1 ? 0 : SIM_PLACE);
            sim_step(w, &ts, &in);
        }
        b = world_get(w, bx, by + 1, bz);
        CHECK(state_base(b) == B_SIGN && sign_rot16(b) == k && sign_facing(b, &wall) >= 0 && !wall);
        CHECK((BLOCKS[b].shape == SHAPE_SIGN_POST) == ((k & 3) != 0));
        e = sim_ent(&ts, bx, by + 1, bz);
        CHECK(e && e->kind == ENT_SIGN && ts.who[0].open == OPEN_SIGN);
        CHECK(sign_board_quad(w, e, q) == ((k & 3) != 0));
        if (k & 3) {                                 /* the board turns with it: its right side is cos, sin of the turn */
            fx32 rx = q[1][0] - q[0][0], rz = q[1][2] - q[0][2];
            CHECK(rx == fx_cos((uint16_t)(k * 4096)) / 2 * 2 && rz == fx_sin((uint16_t)(k * 4096)) / 2 * 2);
        }
    }
    {
        SignFace f;
        int wall;
        bid_t b = (bid_t)state_with(B_SIGN, "rotation=south");
        CHECK(sign_rot16(b) == 0 && sign_rot16((bid_t)state_with(B_SIGN, "rotation=west")) == 4
              && sign_rot16((bid_t)state_with(B_SIGN, "rotation=north")) == 8 && sign_rot16((bid_t)state_with(B_SIGN, "rotation=east")) == 12);
        b = (bid_t)state_with(B_WALL_SIGN, "facing=west");
        CHECK(sign_rot16(b) == 4 && sign_facing(b, &wall) == 3 && wall && sign_rot16(B_STONE) == -1);
        b = (bid_t)state_with(B_SIGN, "rotation=6");    /* south-west and a half: its writing faces that way */
        CHECK(sign_facing(b, NULL) == 3 && sign_face(b, e, 0, &f));
        CHECK(f.ux == fx_cos(6 * 4096) && f.uz == fx_sin(6 * 4096));
    }
    /* the last sign stands at rotation 15: dye it red, make it glow, write on it again */
    ts.who[0].open = OPEN_NONE;
    CHECK(e->cook == 0 && sign_ink(e) == 0x0422 && !sign_glows(e));   /* as the 0.8 signs */
    memset(&ts.who[0].inv, 0, sizeof(ts.who[0].inv));
    ts.who[0].inv.s[0].item = I_ROSE_RED; ts.who[0].inv.s[0].count = 2;
    ts.who[0].inv.s[1].item = I_GLOWSTONE_DUST; ts.who[0].inv.s[1].count = 1;
    ts.who[0].pl.x = FXI(bx) + 2048; ts.who[0].pl.y = FXI(by + 1); ts.who[0].pl.z = FXI(bz - 2) + 2048;
    world_set(w, bx, by, bz - 2, B_STONE);
    memset(&in, 0, sizeof(in));
    in.yaw = 0; in.pitch = -3000;                   /* north is behind: look south at the sign */
    {
        RayHit hr;
        Player pl = ts.who[0].pl;
        int pitch;
        for (pitch = 0; pitch > -12000; pitch -= 500) {
            pl.yaw = 0; pl.pitch = (int16_t)pitch;
            hr = player_raycast(w, &pl);
            if (hr.hit && hr.x == bx && hr.y == by + 1 && hr.z == bz) break;
        }
        CHECK(pitch > -12000);
        in.pitch = (int16_t)pitch;
    }
    in.held = in.press = SIM_PLACE; in.sel = 0;
    sim_step(w, &ts, &in);
    CHECK(sign_ink(e) != 0x0422 && (e->cook & 31) == 15 && ts.who[0].inv.s[0].count == 1 && ts.who[0].open == OPEN_NONE);   /* red, one dye used */
    in.held = in.press = 0; sim_step(w, &ts, &in);
    in.held = in.press = SIM_PLACE;
    sim_step(w, &ts, &in);
    CHECK(ts.who[0].inv.s[0].count == 1);                   /* red again: nothing happens, nothing used */
    in.held = in.press = 0; sim_step(w, &ts, &in);
    in.sel = 1; in.held = in.press = SIM_PLACE;
    sim_step(w, &ts, &in);
    CHECK(sign_glows(e) && !ts.who[0].inv.s[1].count && (e->cook & 31) == 15);
    in.held = in.press = 0; sim_step(w, &ts, &in);
    in.sel = 2; in.held = in.press = SIM_PLACE;      /* an empty hand: write on it again */
    sim_step(w, &ts, &in);
    CHECK(ts.who[0].open == OPEN_SIGN && ts.who[0].open_x == bx && ts.who[0].open_y == by + 1 && ts.who[0].open_z == bz && e->burn == 0);
    s2 = sc; s2.ents = ts.ent; s2.decor = NULL; s2.ex = ts.who[0].pl.x; s2.ey = ts.who[0].pl.y; s2.ez = ts.who[0].pl.z;
    CHECK(sign_turned_nearest(&s2, NULL, 16, 6, pick) == 1);
    printf("looks097: signs 16 ways, dyed and glowing writing, written again ok\n");
    world_set(w, bx, by + 1, bz, B_AIR);
    world_set(w, bx, by, bz, B_AIR);
    world_set(w, bx, by, bz - 2, B_AIR);
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
    printf("0.9.7 smooth lighting, paintings and signs ok\n");
}

/* 0.9.7: large chests (two side by side, never three; Sort and Move matching) and statistics (counted beside the Sim,
 * never in it; per world and every world; records; files that load back, skipping what they don't know) */
static int stores_place(World *w, Sim *s, int32_t cx, int32_t y0, int32_t z0)
{
    SimIn in;
    world_set(w, cx, y0 + 1, z0 + 2, B_STONE);       /* something to put it against */
    CHECK(world_get(w, cx, y0 + 1, z0 + 2) == B_STONE);
    s->who[0].pl.x = FXI(cx) + 2048; s->who[0].pl.y = FXI(y0); s->who[0].pl.z = FXI(z0) + 2048;
    s->who[0].pl.vx = s->who[0].pl.vy = s->who[0].pl.vz = 0;
    s->who[0].inv.s[0].item = B_CHEST; s->who[0].inv.s[0].count = 1; s->who[0].inv.s[0].used = 0;
    s->who[0].place_wait = 0; s->who[0].open = OPEN_NONE;
    memset(&in, 0, sizeof(in));
    in.press = in.held = SIM_PLACE;
    sim_step(w, s, &in);
    world_set(w, cx, y0 + 1, z0 + 2, B_AIR);
    return state_base(world_get(w, cx, y0 + 1, z0 + 1)) == B_CHEST;
}
static int stores_total(const Sim *s, item_t it)    /* on the ground and carried */
{
    int i, n = 0;
    for (i = 0; i < DROP_MAX; i++) if (s->drop[i].k.count && s->drop[i].k.item == it) n += s->drop[i].k.count;
    for (i = 0; i < INV_N; i++) if (s->who[0].inv.s[i].count && s->who[0].inv.s[i].item == it) n += s->who[0].inv.s[i].count;
    return n;
}
static void stores_slot(Slot *k, item_t it, int n, int used)
{
    k->item = it; k->count = (uint8_t)n; k->pad = 0; k->used = (uint16_t)used;
}

static void test_stores097(const Platform *p)
{
    static Sim s, s2, first;
    static Stats st, st2, st3, was;
    World *w;
    BlockEnt *ea, *eb;
    SimIn in;
    Input key;
    char path[96];
    int32_t bx, bz, y0 = 130, x, y;
    int i, found, lo, hi, clip0 = app_text_clipped(NULL);
    uint32_t ev, day;
    (void)p;

    new_world(0);       /* Play, New World, Create: survival */
    load_world();
    w = sc.w;
    s = *app_sim();
    CHECK(!s.creative);
    bx = fx_floor(s.who[0].pl.x); bz = fx_floor(s.who[0].pl.z);
    for (x = bx - 1; x <= bx + 8; x++)               /* a clear shelf high up, a floor to stand on */
        for (y = y0 - 1; y <= y0 + 3; y++)
            for (i = 0; i < 4; i++) {
                bid_t want = y == y0 - 1 && !i ? B_STONE : B_AIR;
                world_set(w, x, y, bz + i, want);
                CHECK(world_get(w, x, y, bz + i) == want);
            }

    /* two make a pair; a third beside a pair, or one between two, is refused */
    CHECK(stores_place(w, &s, bx, y0, bz));
    CHECK(chest_pair(w, bx, y0 + 1, bz + 1) == CHEST_PAIR_NONE);
    CHECK(stores_place(w, &s, bx + 1, y0, bz));
    CHECK(chest_pair(w, bx, y0 + 1, bz + 1) == CHEST_PAIR_EAST && chest_pair(w, bx + 1, y0 + 1, bz + 1) == CHEST_PAIR_WEST);
    CHECK(world_get(w, bx, y0 + 1, bz + 1) == world_get(w, bx + 1, y0 + 1, bz + 1));   /* both face the same way */
    CHECK(!stores_place(w, &s, bx + 2, y0, bz));
    CHECK(s.who[0].inv.s[0].count == 1);                    /* the refused chest stays in the hand */
    CHECK(stores_place(w, &s, bx + 4, y0, bz));
    CHECK(stores_place(w, &s, bx + 6, y0, bz));
    CHECK(!stores_place(w, &s, bx + 5, y0, bz));
    CHECK(chest_pair(w, bx + 4, y0 + 1, bz + 1) == CHEST_PAIR_NONE);
    printf("0.9.7 large chests: a pair joins, a third is refused\n");

    /* opening either half shows both, the west half on top */
    memset(&s.who[0].inv.s[0], 0, sizeof(Slot));
    s.who[0].pl.x = FXI(bx + 1) + 2048;
    s.who[0].place_wait = 0;
    memset(&in, 0, sizeof(in));
    in.press = in.held = SIM_PLACE;
    ev = sim_step(w, &s, &in);
    CHECK((ev & SIM_EV_OPEN_CHEST) && s.who[0].open == OPEN_CHEST && s.who[0].open_x == bx + 1 && s.who[0].open_pair == CHEST_PAIR_WEST);
    ea = sim_ent(&s, bx, y0 + 1, bz + 1); eb = sim_ent(&s, bx + 1, y0 + 1, bz + 1);
    CHECK(ea && eb && ea != eb);
    CHECK(sim_slot(&s, &s.who[0], SLOT_C) == &ea->s[0] && sim_slot(&s, &s.who[0], SLOT_C + 26) == &ea->s[26]);
    CHECK(sim_slot(&s, &s.who[0], SLOT_C + 27) == &eb->s[0] && sim_slot(&s, &s.who[0], SLOT_C + 53) == &eb->s[26] && !sim_slot(&s, &s.who[0], SLOT_C + 54));
    memset(&in, 0, sizeof(in));
    in.held = SIM_PAUSED;
    s2 = s;
    sim_step(w, &s, &in);                            /* a paused tick, counted or not, is the same tick */
    sim_step_stats(w, &s2, &in, &st, &st2);
    CHECK(!memcmp(&s, &s2, sizeof(s)) && s.who[0].open_pair == CHEST_PAIR_WEST);
    memset(&st, 0, sizeof(st)); memset(&st2, 0, sizeof(st2));

    /* Sort: like stacks merged, ordered by item then wear, and the same whatever the start */
    stores_slot(&ea->s[5], B_COBBLE, 10, 0); stores_slot(&eb->s[3], B_COBBLE, 60, 0);
    stores_slot(&ea->s[0], B_DIRT, 3, 0); stores_slot(&eb->s[0], B_DIRT, 63, 0);
    stores_slot(&eb->s[26], I_IRON_SWORD, 1, 5); stores_slot(&ea->s[10], I_IRON_SWORD, 1, 2);
    in.op = OP_SORT;
    sim_step(w, &s, &in);
    lo = B_DIRT < B_COBBLE ? B_DIRT : B_COBBLE; hi = B_DIRT < B_COBBLE ? B_COBBLE : B_DIRT;
    CHECK(ea->s[0].item == lo && ea->s[0].count == 64 && ea->s[1].item == lo && ea->s[1].count == (lo == B_DIRT ? 2 : 6));
    CHECK(ea->s[2].item == hi && ea->s[2].count == 64 && ea->s[3].item == hi && ea->s[3].count == (hi == B_DIRT ? 2 : 6));
    CHECK(ea->s[4].item == I_IRON_SWORD && ea->s[4].used == 2 && ea->s[5].item == I_IRON_SWORD && ea->s[5].used == 5);
    for (i = 6; i < 2 * CHEST_N; i++) CHECK(!sim_slot(&s, &s.who[0], SLOT_C + i)->count);
    memcpy(first.ent, s.ent, sizeof(first.ent));
    for (i = 0; i < 6; i++) { Slot t = ea->s[i]; memset(&ea->s[i], 0, sizeof(t)); eb->s[26 - 3 * i] = t; }   /* scattered */
    { Slot t = eb->s[26]; t.count = 30; eb->s[26] = t; stores_slot(&ea->s[8], t.item, 34, 0); }       /* and split */
    sim_step(w, &s, &in);
    CHECK(!memcmp(first.ent, s.ent, sizeof(first.ent)));

    /* Move matching: what the chest already holds goes in, onto its stacks first; the rest stays */
    stores_slot(&s.who[0].inv.s[12], B_COBBLE, 20, 0);
    stores_slot(&s.who[0].inv.s[3], B_DIRT, 5, 0);
    stores_slot(&s.who[0].inv.s[20], I_APPLE, 7, 0);
    in.op = OP_MATCH;
    sim_step(w, &s, &in);
    CHECK(!s.who[0].inv.s[12].count && !s.who[0].inv.s[3].count && s.who[0].inv.s[20].count == 7);
    for (found = 0, i = 0; i < 2 * CHEST_N; i++) {
        const Slot *k = sim_slot(&s, &s.who[0], SLOT_C + i);
        if (k->count && k->item == B_COBBLE) found += k->count;
        CHECK(!k->count || k->item != I_APPLE);
    }
    CHECK(found == 90 && ea->s[lo == B_COBBLE ? 1 : 3].count == 26);
    printf("0.9.7 large chests: sort and move matching\n");

    /* the chest screen, through the app: the lower half, Sort, Move matching */
    stores_slot(&eb->s[20], B_DIRT, 1, 0);
    *app_sim() = s;
    frame(NULL); frame(NULL);
    dump("build/t_app/stores097_top.raw", is_ds ? bot_px : top_px);
    ea = sim_ent(app_sim(), bx, y0 + 1, bz + 1); eb = sim_ent(app_sim(), bx + 1, y0 + 1, bz + 1);
    CHECK(app_sim()->who[0].open == OPEN_CHEST && app_sim()->who[0].open_pair);
    tap(210, 102);                                   /* Sort */
    CHECK(!eb->s[20].count && ea->s[lo == B_DIRT ? 1 : 3].count == 8);
    stores_slot(&eb->s[0], B_GRAVEL, 5, 0);          /* the lower half's first slot */
    found = CHEST_N;
    tap(210, 123);                                   /* the other half */
    frame(NULL);
    dump("build/t_app/stores097_lower.raw", is_ds ? bot_px : top_px);
    CHECK(!app_sim()->who[0].inv.s[9].count);
    tap(4 + ((found - CHEST_N) % 9) * 19 + 9, 25 + ((found - CHEST_N) / 9) * 19 + 9);   /* pick the gravel up */
    tap(13, 97);                                     /* and put it in the first main row slot */
    CHECK(app_sim()->who[0].inv.s[9].item == B_GRAVEL && app_sim()->who[0].inv.s[9].count == 5);
    stores_slot(&eb->s[25], B_GRAVEL, 1, 0);
    tap(210, 76);                                    /* Put same */
    CHECK(!app_sim()->who[0].inv.s[9].count && eb->s[25].count == 6);
    tap(246, 8);                                     /* X: close */
    CHECK(app_sim()->who[0].open == OPEN_NONE && app_wants_mouse());
    s = *app_sim();
    printf("0.9.7 large chest screen: both halves, sort, move matching\n");

    /* breaking one half spills only that half; it is counted as mined */
    ea = sim_ent(&s, bx, y0 + 1, bz + 1); eb = sim_ent(&s, bx + 1, y0 + 1, bz + 1);
    stores_slot(&eb->s[4], B_SAND, 33, 0);
    for (found = 0, i = 0; i < CHEST_N; i++) if (ea->s[i].count && ea->s[i].item == B_COBBLE) found += ea->s[i].count;
    found += stores_total(&s, B_COBBLE);
    s.who[0].pl.x = FXI(bx) + 2048; s.who[0].pl.y = FXI(y0); s.who[0].pl.z = FXI(bz) + 2048;
    memset(&in, 0, sizeof(in));
    in.held = SIM_BREAK; in.press = SIM_BREAK;
    for (i = 0; i < 1200 && state_base(world_get(w, bx, y0 + 1, bz + 1)) == B_CHEST; i++) {
        sim_step_stats(w, &s, &in, &st, &st2);
        in.press = 0;
    }
    CHECK(state_base(world_get(w, bx, y0 + 1, bz + 1)) != B_CHEST);
    in.held = 0;                                     /* or a leaf behind it would go next */
    for (i = 0; i < 10; i++) sim_step_stats(w, &s, &in, &st, &st2);
    eb = sim_ent(&s, bx + 1, y0 + 1, bz + 1);
    CHECK(stores_total(&s, B_COBBLE) == found && stores_total(&s, B_SAND) == 0 && eb && eb->s[4].count == 33);
    CHECK(chest_pair(w, bx + 1, y0 + 1, bz + 1) == CHEST_PAIR_NONE);
    CHECK(st.mined[B_CHEST] == 1 && st.gen[SG_MINED] == 1 && st2.mined[B_CHEST] == 1 && st.best_day == 1 && st2.best_day == 1);
    CHECK(st.gen[SG_TICKS] > 10 && st.gen[SG_TICKS] == st2.gen[SG_TICKS] && st.life == st.gen[SG_TICKS]);
    CHECK(st.has_deepest && st.deepest == y0 && st2.deepest == y0);
    printf("0.9.7 large chests: a broken half spills only its own\n");

    /* records: a night lived through counts at dawn; one with a death in it does not */
    memset(&in, 0, sizeof(in));
    day = s.time / DAY_TICKS + 1;
    s.time = day * DAY_TICKS + 1000; sim_step_stats(w, &s, &in, &st, &st2);
    s.time = day * DAY_TICKS + 15000; sim_step_stats(w, &s, &in, &st, &st2);
    CHECK(st.night_on && st.night_ok && st.nights == 0);
    s.time = (day + 1) * DAY_TICKS + 10; sim_step_stats(w, &s, &in, &st, &st2);
    CHECK(st.nights == 1 && st2.nights == 1 && st.day == day + 1 && !st.day_mined);
    s.time = (day + 1) * DAY_TICKS + 15000; sim_step_stats(w, &s, &in, &st, &st2);
    i = (int)st.life;
    s.who[0].health = 0;
    ev = sim_step_stats(w, &s, &in, &st, &st2);
    CHECK((ev & SIM_EV_DIED) && st.gen[SG_DEATHS] == 1 && st2.gen[SG_DEATHS] == 1 && !st.life && st.best_life >= (uint32_t)i);
    s.time = (day + 2) * DAY_TICKS + 10; sim_step_stats(w, &s, &in, &st, &st2);
    CHECK(st.nights == 1 && st.life == 1);
    printf("0.9.7 records: nights %lu, longest life %lu ticks, deepest y %ld\n", (unsigned long)st.nights,
           (unsigned long)st.best_life, (long)st.deepest);

    /* files: back as they were; lines from a newer version skipped; no file, all zero */
    CHECK(stats_save(&st, "build/t_app/stats097.txt"));
    { FILE *f = fopen("build/t_app/stats097.txt", "a"); CHECK(f); fputs("future.thing=5\nnot a line\nfuture=9\n", f); fclose(f); }
    CHECK(stats_load(&st3, "build/t_app/stats097.txt"));
    CHECK(!memcmp(st3.gen, st.gen, sizeof(st.gen)) && !memcmp(st3.mined, st.mined, sizeof(st.mined))
          && !memcmp(st3.used, st.used, sizeof(st.used)) && st3.nights == st.nights && st3.best_life == st.best_life
          && st3.deepest == st.deepest && st3.has_deepest && st3.day == st.day && st3.night_ok == st.night_ok);
    CHECK(!stats_load(&st3, "build/t_app/no-such-stats.txt") && !st3.gen[SG_TICKS] && !st3.has_deepest);

    /* through the app: a fall counts as fallen and as damage taken, a jump as a jump, walking as walked */
    was = *app_stats(0);
    CHECK(was.gen[SG_OPENED] == 1 && was.gen[SG_CREATED] == 1 && was.gen[SG_TICKS] > 0);
    app_sim()->who[0].pl.y = FXI(y0 + 12); app_sim()->who[0].fall_top = app_sim()->who[0].pl.y; app_sim()->who[0].pl.vy = 0;
    for (i = 0; i < 300 && (i < 6 || !app_sim()->who[0].pl.on_ground); i++) frame(NULL);
    CHECK(app_sim()->who[0].pl.on_ground && app_stats(0)->gen[SG_FALL] >= was.gen[SG_FALL] + 1000);
    CHECK(app_stats(0)->gen[SG_TAKEN] > was.gen[SG_TAKEN] && app_stats(1)->gen[SG_TAKEN] >= app_stats(0)->gen[SG_TAKEN]);
    memset(&key, 0, sizeof(key));
    key.held = K_JUMP;
    for (i = 0; i < 30; i++) frame(&key);
    key.held = K_LEFT;
    for (i = 0; i < 30; i++) frame(&key);
    CHECK(app_stats(0)->gen[SG_JUMPS] > was.gen[SG_JUMPS] && app_stats(0)->gen[SG_WALK] > was.gen[SG_WALK]);
    CHECK(app_stats(1)->gen[SG_CREATED] >= 1 && app_stats(1)->gen[SG_OPENED] >= app_stats(1)->gen[SG_CREATED]);

    /* the Statistics screen from the pause menu: every tab, both sets, no text past the screen's edge */
    press(K_PAUSE);
    tap(179, 181);                                   /* Statistics */
    frame(NULL);
    dump("build/t_app/stats097_general.raw", is_ds ? bot_px : top_px);
    tap(74, 24); frame(NULL);                        /* Blocks */
    tap(116, 24); frame(NULL);                       /* Items */
    tap(167, 24); frame(NULL);                       /* Creatures */
    tap(224, 24); frame(NULL);                       /* Records */
    dump("build/t_app/stats097_records.raw", is_ds ? bot_px : top_px);
    tap(138, 178); frame(NULL);                      /* All worlds */
    for (i = 0; i < 5; i++) { tap(26 + i * 50, 24); frame(NULL); }
    CHECK(app_text_clipped(NULL) == clip0);
    tap(220, 178);                                   /* Back */
    tap(128, 158);                                   /* Save and Quit */
    CHECK(!app_wants_mouse());

    /* the files: the world's in its folder, every world's beside settings.txt */
    CHECK(stats_load(&st3, "build/t_app/stats.txt") && st3.gen[SG_TICKS] >= app_stats(0)->gen[SG_TICKS]
          && st3.gen[SG_CREATED] >= 1);
    for (found = 0, i = 1; i < 200 && !found; i++) {
        snprintf(path, sizeof(path), "build/t_app/saves/world%d/stats.txt", i);
        found = stats_load(&st3, path) && st3.gen[SG_TICKS] == app_stats(0)->gen[SG_TICKS] && st3.gen[SG_FALL] == app_stats(0)->gen[SG_FALL];
    }
    CHECK(found && st3.gen[SG_CREATED] == 1 && st3.gen[SG_TAKEN] > 0);
    CHECK(save_is_world_file("stats.txt"));
    printf("0.9.7 statistics: ticks %lu, walked %lu cm, fell %lu cm, jumps %lu; files ok\n",
           (unsigned long)st3.gen[SG_TICKS], (unsigned long)st3.gen[SG_WALK], (unsigned long)st3.gen[SG_FALL],
           (unsigned long)st3.gen[SG_JUMPS]);
}

static void at_table(World *w, Sim *s)
{
    s->who[0].open_x = fx_floor(s->who[0].pl.x) + 1; s->who[0].open_y = fx_floor(s->who[0].pl.y) + 2; s->who[0].open_z = fx_floor(s->who[0].pl.z);
    world_set(w, s->who[0].open_x, s->who[0].open_y, s->who[0].open_z, B_TABLE);
    s->who[0].open = OPEN_TABLE;
}
/* 1.2.5: the item screens. Every creative item and everything a recipe makes is in their list; every group draws with
 * no text cut off, at the DSi's size and the PC's narrow and wide ones; at a table a tap makes what is shown; without one
 * it says so and takes nothing; Ready keeps its order while you make things; the Bag's quick row makes; a missing part
 * leads to its own recipe; Other way changes the recipe; a furnace and a dispenser open and take a stack */
static uint16_t wide_px[341 * 192];
static void item_screens(void)
{
    Sim *s = app_sim();
    World *w = sc.w;                                  /* the DSi's scene has none while a menu is open */
    Inventory bag;
    uint16_t *px0 = top.px;
    int i, k, m, wide, clip0 = app_text_clipped(NULL), c0 = s->creative, x;
    for (i = 0; CREATIVE_ITEMS[i]; i++) CHECK(app_item_listed(CREATIVE_ITEMS[i]));
    for (i = 0; i < RECIPE_N; i++) CHECK(app_item_listed(RECIPES[i].out));
    CHECK(app_wants_mouse());
    memset(s->who[0].inv.s, 0, sizeof(s->who[0].inv.s));
    s->who[0].inv.s[0].item = B_LOG; s->who[0].inv.s[0].count = 5;
    s->who[0].inv.s[1].item = I_IRON_INGOT; s->who[0].inv.s[1].count = 7;
    s->who[0].inv.s[2].item = I_STICK; s->who[0].inv.s[2].count = 3;
    s->who[0].inv.s[3].item = B_BROWN_CAP; s->who[0].inv.s[3].count = 64;   /* the longest name */
    for (wide = 0; wide < (is_ds ? 1 : 2); wide++) {
        if (wide) { top.px = wide_px; top.w = 341; }
        x = wide ? 6 : 2;
        for (m = 0; m < 3; m++) {                    /* survival, a table, creative */
            s->creative = m == 2;
            bag = s->who[0].inv;
            press(K_CRAFT);
            if (m == 1) at_table(w, s);
            frame(NULL);
            for (k = 0; k < 8; k++) {
                tap(x + 20, 34 + k * 21);
                for (i = 0; i < 60; i++)
                    if (i < 50 || i % 10 < 8) tap(x + 58 + i % 10 * 20, 35 + i / 10 * 20);   /* not the map: in the hand it takes a number */
            }
            tap(x + 68, 12); frame(NULL);            /* Bag */
            tap(x + 88, 113); frame(NULL); tap(x + 88, 113);
            tap(x + 20, 12); frame(NULL);
            s->who[0].open = OPEN_NONE;
            s->who[0].inv = bag;
            press(K_CRAFT);
            CHECK(app_wants_mouse());
        }
        CHECK(app_text_clipped(NULL) == clip0);
        top.px = px0; top.w = 256;
    }
    printf("1.2.5 item screens: %d recipes listed, every group drawn, no text cut off\n", RECIPE_N);

    /* by hand: an iron pickaxe shows it needs a table, and nothing is taken; at a table two taps make one */
    s->creative = 0;
    memset(s->who[0].inv.s, 0, sizeof(s->who[0].inv.s));
    s->who[0].inv.s[0].item = I_IRON_INGOT; s->who[0].inv.s[0].count = 7;
    s->who[0].inv.s[1].item = I_STICK; s->who[0].inv.s[1].count = 5;
    press(K_CRAFT);
    tap(22, 139);                                    /* Tools */
    tap(60, 75); tap(60, 75); tap(220, 158);         /* third row: iron pickaxe */
    CHECK(app_item_shown() == I_IRON_PICK && inv_count(&s->who[0].inv, I_IRON_INGOT) == 7 && !inv_count(&s->who[0].inv, I_IRON_PICK));
    at_table(w, s);
    frame(NULL);
    tap(80, 75);                                     /* the axe beside it, then back */
    CHECK(app_item_shown() == I_IRON_SAW && !inv_count(&s->who[0].inv, I_IRON_SAW));
    tap(60, 75);
    CHECK(!inv_count(&s->who[0].inv, I_IRON_PICK));
    tap(60, 75);
    CHECK(inv_count(&s->who[0].inv, I_IRON_PICK) == 1 && inv_count(&s->who[0].inv, I_IRON_INGOT) == 4 && inv_count(&s->who[0].inv, I_STICK) == 3);
    tap(220, 180);                                   /* All: one more */
    CHECK(inv_count(&s->who[0].inv, I_IRON_PICK) == 2 && inv_count(&s->who[0].inv, I_IRON_INGOT) == 1);
    tap(94, 170);                                    /* its second part: how to make sticks */
    CHECK(app_item_shown() == I_STICK);
    s->who[0].open = OPEN_NONE;
    press(K_CRAFT);

    /* the d-pad goes down past what shows: Build has more rows here than fit */
    press(K_CRAFT);
    tap(22, 55);                                     /* Build */
    tap(60, 55);
    for (i = 0; i < 60 && app_item_shown() != B_GLOWSTONE; i++) press(K_MDOWN);   /* 1.3: was 7. 1.4: 11. 1.4.1: 20. 1.5: 28, a row to each wood and part. 1.5 sweep: 23, one wood at a time. 1.6.3: 24, the bone block */
    printf("  build rows: %d presses down to the last\n", i);
    CHECK(app_item_shown() == B_GLOWSTONE && i == 24);   /* its last row */
    for (k = i, i = 0; i < k; i++) press(K_MUP);
    CHECK(app_item_shown() == B_PLANKS);
    press(K_CRAFT);

    /* Ready: what runs out stays where it was, and can't be made */
    memset(s->who[0].inv.s, 0, sizeof(s->who[0].inv.s));
    s->who[0].inv.s[0].item = B_LOG; s->who[0].inv.s[0].count = 1;
    s->who[0].inv.s[1].item = B_ROSE; s->who[0].inv.s[1].count = 2;
    press(K_CRAFT);
    tap(22, 34);                                     /* Ready: oak planks, then red dye */
    CHECK(app_item_shown() == B_PLANKS);
    tap(60, 35);
    CHECK(inv_count(&s->who[0].inv, B_PLANKS) == 4 && !inv_count(&s->who[0].inv, B_LOG));
    tap(60, 35);
    CHECK(app_item_shown() == B_PLANKS && inv_count(&s->who[0].inv, B_PLANKS) == 4);
    tap(80, 35);
    CHECK(app_item_shown() == I_ROSE_RED && !inv_count(&s->who[0].inv, I_ROSE_RED));
    tap(70, 12);                                     /* the Bag's quick row: a first tap picks, a second makes */
    frame(NULL);
    for (i = 0; i < 8 && !inv_count(&s->who[0].inv, I_ROSE_RED); i++) { tap(52 + i * 20, 170); if (app_item_shown() == I_ROSE_RED) tap(52 + i * 20, 170); }
    CHECK(inv_count(&s->who[0].inv, I_ROSE_RED) == 2 && inv_count(&s->who[0].inv, B_ROSE) == 1);
    tap(26, 12);
    press(K_CRAFT);

    /* Other way: torches from charcoal when both are there */
    memset(s->who[0].inv.s, 0, sizeof(s->who[0].inv.s));
    s->who[0].inv.s[0].item = I_COAL; s->who[0].inv.s[0].count = 1;
    s->who[0].inv.s[1].item = I_CHARCOAL; s->who[0].inv.s[1].count = 1;
    s->who[0].inv.s[2].item = I_STICK; s->who[0].inv.s[2].count = 2;
    press(K_CRAFT);
    tap(22, 76);                                     /* Home: the second row starts with the torch */
    tap(60, 55);
    CHECK(app_item_shown() == B_TORCH);
    tap(170, 175);                                   /* Swap */
    tap(220, 158);                                   /* Make 1 */
    CHECK(inv_count(&s->who[0].inv, B_TORCH) == 4 && inv_count(&s->who[0].inv, I_COAL) == 1 && !inv_count(&s->who[0].inv, I_CHARCOAL));
    press(K_CRAFT);

    /* creative: a tap fills the chosen slot, another slot is chosen with a tap */
    s->creative = 1;
    press(K_CRAFT);
    tap(22, 34);                                     /* Build */
    tap(48 + 5 + (252 - 48 - 5 + 2 - 180) / 2 + 3 * 20 + 8, 177);
    CHECK(s->who[0].inv.sel == 3);
    tap(60, 55);
    CHECK(s->who[0].inv.s[3].item == B_BIRCH_LOG);
    CHECK(app_text_clipped(NULL) == clip0);
    press(K_CRAFT);
    CHECK(app_wants_mouse());
    s->creative = (uint8_t)c0;
    {   /* 1.9.8: a furnace that came with the land (a cabin's, an igloo's) has nothing kept for it yet: its screen opened and shut
         * at every frame. It stays open, shuts once, and holds what is put in */
        int32_t bx = fx_floor(s->who[0].pl.x), by = fx_floor(s->who[0].pl.y) - 1, bz = fx_floor(s->who[0].pl.z);
        static const char *const HOW[3] = { "facing=south", "facing=south,lit=true", "facing=north" };
        int16_t pitch = s->who[0].pl.pitch;
        bid_t was = world_get(w, bx, by, bz), over = world_get(w, bx, by + 1, bz);
        BlockEnt *e;
        world_set(w, bx, by + 1, bz, B_AIR);               /* the fern you stand in */
        for (i = 0; i < 4; i++) {                      /* the last a chest with nothing kept for it */
            int shut = 0;
            if ((e = sim_ent(s, bx, by, bz)) != NULL) memset(e, 0, sizeof(*e));
            world_set(w, bx, by, bz, i == 3 ? (bid_t)B_CHEST : (bid_t)state_with(B_FURNACE, HOW[i]));
            s->who[0].pl.pitch = -16000;
            frame(NULL);
            press(K_PLACE);
            CHECK(s->who[0].open == (i == 3 ? OPEN_CHEST : OPEN_FURNACE));
            for (k = 0; k < 40; k++) frame(NULL);      /* a chest's lid takes a moment */
            for (k = 0; k < 30; k++) { frame(NULL); shut += app_wants_mouse(); }
            CHECK(!shut && (e = sim_ent(s, bx, by, bz)) != NULL);
            if (i == 0) dump("build/t_app/furnace198.raw", is_ds ? bot_px : top_px);
            press(K_CRAFT);
            CHECK(s->who[0].open == OPEN_NONE && app_wants_mouse());
            for (k = 0; k < 40; k++) frame(NULL);
            CHECK(app_wants_mouse());                  /* and it doesn't come back by itself */
        }
        if ((e = sim_ent(s, bx, by, bz)) != NULL) memset(e, 0, sizeof(*e));
        world_set(w, bx, by, bz, was);
        world_set(w, bx, by + 1, bz, over);
        s->who[0].pl.pitch = pitch;
    }
    printf("1.2.5 item screens: craft by tap, needs a table, parts, Ready, quick make, other way, creative slots\n");
}

/* 1.9.7 (PC): the Texture packs page: a look picked is kept and there at the next start; a pack that breaks or goes away
 * never takes the pictures with it; a .zip dropped on the window goes in packs/; the starter pack */
static int pack_line(const char *want)              /* settings.txt has this pack line; "" for none */
{
    FILE *f = fopen("build/t_app/settings.txt", "r");
    char line[128], got[128] = "";
    CHECK(f);
    while (fgets(line, sizeof(line), f)) if (!strncmp(line, "pack=", 5)) { line[strcspn(line, "\r\n")] = 0; strcpy(got, line + 5); }
    fclose(f);
    return !strcmp(got, want);
}
static void packs_page(void) { tap_settings(); tab_graphics(); tap(200, row_y(is_ds ? 4 : 7)); frame(NULL); frame(NULL); }
static void pack_row(int i) { int k; tap(150, 61 + i * 29); for (k = 0; is_ds && k < 4; k++) frame(NULL); }
static void test_packs197(const Platform *p)
{
    Input in;
    uint16_t a[256], b[256];
    uint32_t rev;
    int i;
    char err[PACK_ERR];
    FILE *f;
    if (is_ds) {                                        /* the DSi: the same looks, and packs the PC saved */
        app_init(p);
        frame(NULL);
        packs_page();
        pack_row(2);
        CHECK(pack_look() == LOOK_RETRO && pack_line("retro"));
        dump("build/t_app/packs_ds.raw", bot_px);
        CHECK(vxp_save("build/t_app/packs/Old handheld.vxp", "Old handheld", "Mason", LOOK_RETRO, NULL, err));
        CHECK((f = fopen("build/t_app/packs/hurt.vxp", "wb")) != NULL);
        fputs("VXP1 cut short", f);
        fclose(f);
        app_init(p);
        CHECK(pack_look() == LOOK_RETRO);
        frame(NULL);
        packs_page();
        for (i = 0; i < 4; i++) frame(NULL);
        dump("build/t_app/packs_ds2.raw", bot_px);
        tap(150, 53 + 3 * 29);                          /* a damaged one: a message says so, and Retro stays */
        for (i = 0; i < 4; i++) frame(NULL);
        CHECK(pack_look() == LOOK_RETRO && pack_line("retro"));
        press(K_OK);
        tap(230, 177);                                  /* the next page */
        frame(NULL);
        tap(150, 53);
        for (i = 0; i < 4; i++) frame(NULL);
        CHECK(pack_look() == LOOK_SAVED && pack_line("file:Old handheld.vxp"));
        app_init(p);
        CHECK(pack_look() == LOOK_SAVED);               /* there again at the next start */
        retro_pic(T_STONE, a);
        pack_tex(T_STONE, b);
        CHECK(a[0] == b[0] && a[63] == b[255]);
        CHECK(!remove("build/t_app/packs/Old handheld.vxp"));
        app_init(p);
        CHECK(pack_look() == LOOK_MAIN && pack_line(""));
        press(K_OK);
        printf("texture packs page and packs from the PC ok\n");
        return;
    }
    app_init(p);
    frame(NULL);
    CHECK(pack_look() == LOOK_MAIN);
    packs_page();
    pack_row(2);
    CHECK(pack_look() == LOOK_RETRO && pack_line("retro"));
    dump("build/t_app/packs.raw", top_px);
    app_init(p);                                        /* the next start */
    CHECK(pack_look() == LOOK_RETRO);
    retro_pic(T_STONE, a);
    pack_tex(T_STONE, b);
    CHECK(a[0] == b[0] && a[63] == b[255]);
    frame(NULL);
    packs_page();
    pack_row(1);
    CHECK(pack_look() == LOOK_CLASSIC && pack_line("classic"));
    tap(95, 33);                                        /* Starter pack, of Classic */
    CHECK((f = fopen("build/t_app/packs/My pack/blocks/stone.png", "rb")) != NULL);
    fclose(f);
    press(K_OK);                                        /* its message: OK, back on the page that shows it */
    frame(NULL); frame(NULL); frame(NULL);
    pack_row(3);
    CHECK(pack_look() == LOOK_PACK && pack_line("file:My pack"));
    app_init(p);
    CHECK(pack_look() == LOOK_PACK);
    pack_tex(T_STONE, a); classic_tex(T_STONE, b);
    CHECK(!memcmp(a, b, sizeof(a)));
    frame(NULL);
    packs_page();
    tap(160, 33);                                       /* Save for DSi */
    for (i = 0; i < 4; i++) frame(NULL);
    CHECK((f = fopen("build/t_app/packs/My pack.vxp", "rb")) != NULL);
    fclose(f);
    press(K_OK);
    CHECK((f = fopen("build/t_app/packs/My pack/blocks/stone.png", "wb")) != NULL);   /* broken while it is worn */
    fputs("not a picture", f);
    fclose(f);
    rev = pack_rev();
    tap(225, 33);                                       /* Reload: says why, and the old pictures stay */
    CHECK(pack_look() == LOOK_PACK && pack_rev() == rev);
    pack_tex(T_STONE, a);
    CHECK(!memcmp(a, b, sizeof(a)));
    press(K_OK);
    app_init(p);                                        /* but it can't start with it: the game's own look, and the file says so */
    CHECK(pack_look() == LOOK_MAIN && pack_line(""));
    press(K_OK);
    memset(&in, 0, sizeof(in));
    in.dropped = "tests/pack/kinds.zip";
    frame(&in);
    CHECK((f = fopen("build/t_app/packs/kinds.zip", "rb")) != NULL);
    fclose(f);
    for (i = 0; i < 200; i++) frame(NULL);              /* "Added" fades */
    pack_row(3);
    CHECK(pack_look() == LOOK_PACK && pack_line("file:kinds.zip"));
    in.dropped = "tests/test_app.c";                    /* not a .zip: no pack */
    frame(&in);
    CHECK(pack_line("file:kinds.zip"));
    app_init(p);
    CHECK(!remove("build/t_app/packs/kinds.zip"));      /* gone at the next start */
    app_init(p);
    CHECK(pack_look() == LOOK_MAIN && pack_line(""));
    press(K_OK);
    /* a starter pack is written once: never over one that is there */
    CHECK(!pack_write("build/t_app/packs/My pack", "My pack", LOOK_MAIN, NULL, err));
    printf("texture packs page, kept looks, broken and missing packs ok\n");
}

/* 1.9: the DSi's speed test plays by itself in a world of its own, writes speedtest.txt, shows its results until a
 * button, and leaves the worlds and the statistics as they were */
static int count_worlds(void)
{
    DIR *d = opendir("build/t_app/saves");
    struct dirent *e;
    int n = 0;
    while (d && (e = readdir(d)) != NULL) if (e->d_name[0] != '.') n++;
    if (d) closedir(d);
    return n;
}
static long file_size(const char *path)
{
    FILE *f = fopen(path, "rb");
    long n;
    if (!f) return -1;
    fseek(f, 0, SEEK_END); n = ftell(f); fclose(f);
    return n;
}
static void test_speedtest19(const Platform *p)
{
    int worlds, i;
    long stats;
    char line[400];
    FILE *f;
    Input in;
    app_init(p);
    frame(NULL);
    worlds = count_worlds();
    stats = file_size("build/t_app/stats.txt");
    remove("build/t_app/speedtest.txt");
    tap_settings();
    tab(3);                                          /* World: parity check and its line, moving menus, then this */
    tap(232, row_y(3));                              /* Speed test: Run */
    for (i = 0; i < 30000 && file_size("build/t_app/speedtest.txt") < 0; i++) frame(NULL);
    CHECK(file_size("build/t_app/speedtest.txt") > 0);
    CHECK(count_worlds() == worlds);
    CHECK(file_size("build/t_app/speedtest") < 0 && !opendir("build/t_app/speedtest"));
    CHECK(file_size("build/t_app/stats.txt") == stats);
    f = fopen("build/t_app/speedtest.txt", "r");
    CHECK(f);
    i = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "now, Walk:") || strstr(line, "now, Run:") || strstr(line, "now, Fly new:") || strstr(line, "now, Fly back:")
            || strstr(line, "as 1.8, Walk:") || strstr(line, "as 1.8, Fly back:")) i++;
        if (strstr(line, "stopped")) i = -100;
    }
    fclose(f);
    CHECK(i == 6);
    for (i = 0; i < 20; i++) frame(NULL);            /* the results stay */
    CHECK(!app_wants_mouse());
    {
        FILE *g = fopen("build/t_app/speedtest.raw", "wb");
        CHECK(g);
        fwrite(bot_px, 2, 256 * 192, g);
        fclose(g);
    }
    memset(&in, 0, sizeof(in));
    in.pressed = K_OK;
    frame(&in);
    settings_back();
    printf("speed test ok\n");
}

/* 1.9.8: the bars of 100, what stands on the screen while the night goes by, and the realms' names */
static int bar_len(const Canvas *c, int x, int y, int from_right)   /* how many of the 80 pixels are lit, on the bar's middle row */
{
    int i, n = 0;
    for (i = 0; i < 80; i++) {
        uint16_t p = c->px[(y + 3) * c->w + x + (from_right ? 79 - i : i)];
        int lum = (p & 31) + (p >> 5 & 31) + (p >> 10 & 31);
        if ((from_right ? 79 - i : i) % 8 && lum > 24) n = i + 1;
    }
    return n;
}
static void test_bars198_app(const Platform *p)
{
    Sim *s;
    int i, hx = is_ds ? 256 - 91 : 38, fx = is_ds ? hx : 38 + 180 - 88, hy = is_ds ? 3 : 161, fy = is_ds ? 12 : 161, ay = is_ds ? 21 : 152;
    int skies = 0, shut = 0, back = 0, n, first;
    uint32_t was;
    app_init(p);
    frame(NULL);
    new_world(0);
    load_world();
    s = app_sim();
    CHECK(!s->creative && s->who[0].health == 100 && s->who[0].food == 100);
    for (i = 0; i < ARMOR_N; i++) { s->who[0].armor[i].item = (item_t)((i & 1 ? I_DIAMOND_HELMET : I_TUNGSTEN_HELMET) + i); s->who[0].armor[i].count = 1; }
    s->who[0].health = 45; s->who[0].food = 70; s->who[0].tired = 0;
    if (!is_ds) {                                    /* the PC's glide there, and the hit's trail shrinks after it */
        frame(NULL);
        CHECK(bar_len(&top, hx + 8, hy, 0) > 60);
        for (i = 0; i < 12; i++) { s->who[0].health = 45; frame(NULL); }
        dump("build/t_app/bars_hit.raw", top_px);
    }
    for (i = 0; i < 150; i++) { s->who[0].health = 45; s->who[0].food = 70; s->who[0].air = AIR_MAX / 2; frame(NULL); }
    dump("build/t_app/bars.raw", top_px);
    printf("  bars: health %d, food %d, armor %d (of 80 pixels)\n", bar_len(&top, hx + 8, hy, 0), bar_len(&top, is_ds ? fx + 8 : fx, fy, !is_ds), bar_len(&top, hx + 8, ay, 0));
    CHECK(bar_len(&top, hx + 8, hy, 0) == 36 && bar_len(&top, is_ds ? fx + 8 : fx, fy, !is_ds) >= 55);
    CHECK(bar_len(&top, hx + 8, ay, 0) >= 72 && bar_len(&top, hx + 8, ay, 0) <= 74);           /* two pieces of tungsten, two of diamond: 91 */
    memset(s->who[0].armor, 0, sizeof(s->who[0].armor));
    s->who[0].health = 100; s->who[0].food = 100;

    /* a night: the bed is where the player stands; the eyes shut, open on the sky over the land, and on the morning */
    s->time = 14000; s->who[0].sleep_from = 14000; s->who[0].has_bed = 1; s->who[0].spawn_fire = 0; s->who[0].ambush = 0;
    s->who[0].bed_x = fx_floor(s->who[0].pl.x); s->who[0].bed_y = fx_floor(s->who[0].pl.y); s->who[0].bed_z = fx_floor(s->who[0].pl.z);
    s->who[0].sleeping = 1;
    was = 14000; first = 1; n = 0;
    while (s->who[0].sleeping && n < 1000) {
        frame(NULL);
        n++;
        if (!s->who[0].sleeping) break;
        CHECK(sc.time >= was && sc.time <= 24000);
        was = sc.time;
        CHECK(!sc.show_hand && !sc.has_target && !(top_px[96 * 256 + 124] & 0x8000));   /* no crosshair */
        CHECK(!first || sc.veil < 128);              /* it does not start in the dark */
        first = 0;
        if (sc.ey > FXI(CLOUD_Y_OF(sc.w) - 40)) {
            CHECK(sc.pitch > 0 && !sc.underground && !sc.in_water);
            if (sc.veil < 20) skies++;
        } else if (sc.veil >= 240) shut++;
    }
    CHECK(n > 290 && n < 320);                      /* 5 seconds of 16 ms frames */
    CHECK(s->time >= 24000 && s->time < 24010);
    frame(NULL);
    CHECK(sc.ey < FXI(CLOUD_Y_OF(sc.w) - 40) && sc.veil > 180);
    for (i = 0; i < 40; i++) { frame(NULL); back += sc.veil > 0; }
    CHECK(!sc.veil && back > 20 && back < 35);
    printf("  a night asleep: %d frames, %d of open sky, eyes shut %d, opening %d\n", n, skies, shut, back);
    CHECK(skies > 200);
    CHECK(!strcmp(realm_name(realm_of(0)), "Surface Realm") && !strcmp(realm_name(realm_of(NETHER_X0)), "Molten Realm"));
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
    printf("bars and the night ok\n");
}

/* ---- 2.0: the small fixes on the screen: Resume first, what a food fills, the death screen, the background, fireflies and leaves */
static int differ(const uint16_t *a, const uint16_t *b, int x0, int y0, int x1, int y1)
{
    int x, y, n = 0;
    for (y = y0; y < y1; y++) for (x = x0; x < x1; x++) n += a[y * 256 + x] != b[y * 256 + x];
    return n;
}
static void die20(Sim *s)                             /* and the screen that follows, its buttons ready */
{
    int i;
    s->who[0].health = 0;
    for (i = 0; i < 12 && app_wants_mouse(); i++) frame(NULL);
    CHECK(!app_wants_mouse());
}
/* 2.0: What's new, from the title screen: every page fits, its picture is an item, it goes round, and nothing in it tells what
 * the tutorial island keeps */
static void test_news20(const Platform *p)
{
    static const char *const HUSH[] = { "secret", "door open", "big door", "ring of", "stone with", "eleven" };
    static uint16_t was[2][256 * 192];
    const char *cl;
    char b[80];
    int i, j, k, n, c0, w;
    app_init(p);
    for (i = 0; i < 3; i++) frame(NULL);
    dump(is_ds ? "build/t_app/title20ds.raw" : "build/t_app/title20.raw", is_ds ? bot_px : top_px);
    tap(226, 176);
    c0 = app_text_clipped(&cl);
    for (n = 0; app_news(n, 0, b, sizeof(b)); n++) {
        for (i = 0; (k = app_news(n, i, b, sizeof(b))) != 0; i++) {
            CHECK(k == 1 && b[0] && strlen(b) <= 38 && !strchr(b, '{') && !strchr(b, '?'));
            for (j = 0; j < 6; j++) CHECK(!strstr(b, HUSH[j]));
        }
        frame(NULL);
        if (is_ds) memcpy(was[1], top_px, sizeof(was[1]));
        if (n == 0) memcpy(was[0], is_ds ? bot_px : top_px, sizeof(was[0]));
        snprintf(b, sizeof(b), "build/t_app/news20%s%d.raw", is_ds ? "ds" : "", n);
        dump(b, is_ds ? bot_px : top_px);
        tap(230, 174);                                  /* > */
    }
    frame(NULL);
    w = is_ds ? differ(was[0], bot_px, 0, 40, 256, 160) : differ(was[0], top_px, 0, 40, 256, 160);
    CHECK(n == 8 && !w && app_text_clipped(&cl) == c0);     /* round again to the first page, and all of it on the screen */
    press(K_BACK);
    frame(NULL);
    memcpy(was[0], is_ds ? bot_px : top_px, sizeof(was[0]));   /* the title again: Settings opens from it */
    tap_settings();
    CHECK(differ(was[0], is_ds ? bot_px : top_px, 0, 20, 60, 150));
    settings_back();
    printf("  what's new ok: %d pages\n", n);
}

static void test_small20_app(const Platform *p)
{
    static uint16_t was[256 * 192];
    static FxQuad fq[FX_PART_PC];
    Input in;
    Sim *s;
    World *w;
    char line[64];
    int i, k, n, m, land;
    int32_t gx, gy, gz;
    fx32 dx, dy, dz;
    app_init(p);
    frame(NULL);
    new_world(0);
    memset(&in, 0, sizeof(in));
    in.away = 2; frame(&in);                         /* behind other windows it still loads at full speed */
    CHECK(sc.frame_ms < 40);
    load_world();
    s = app_sim();

    /* Resume is the first button, and the one in focus */
    press(K_PAUSE);
    CHECK(!app_wants_mouse() && app_focus() <= 0);
    dump("build/t_app/pause20.raw", is_ds ? bot_px : top_px);
    tap(128, 42);
    CHECK(app_wants_mouse());

    /* the window in the background: 15 frames a second, 5 minimised (the PC reads it) */
    memset(&in, 0, sizeof(in));
    frame(NULL); k = sc.frame_ms;
    in.away = 1; frame(&in); CHECK(sc.frame_ms == 66);
    in.away = 2; frame(&in); CHECK(sc.frame_ms == 200);
    frame(NULL); CHECK(sc.frame_ms == k && k < 40);

    /* a food in the hand says what it fills, and the bar shows it; never past full, nor in creative */
    memset(&s->who[0].inv, 0, sizeof(s->who[0].inv));
    s->who[0].food = 40; s->who[0].tired = 0;
    for (i = 0; i < 80; i++) frame(NULL);
    memcpy(was, top_px, sizeof(was));
    CHECK(!is_ds || !app_uses_line(line, sizeof(line)));
    s->who[0].inv.s[0].item = I_BREAD; s->who[0].inv.s[0].count = 3; s->who[0].inv.sel = 0;
    memset(&in, 0, sizeof(in)); in.slot = 1; frame(&in);
    for (i = 0; i < 80; i++) { s->who[0].food = 40; frame(NULL); }
    n = is_ds ? differ(was, top_px, 160, 9, 256, 21) : differ(was, top_px, 120, 158, 220, 170);
    dump("build/t_app/food20.raw", top_px);
    if (is_ds) {
        CHECK(app_uses_line(line, sizeof(line)) && !strncmp(line, "Food: +", 7) && atoi(line + 7) == item_info(I_BREAD)->food);
        dump("build/t_app/food20_bot.raw", bot_px);
    }
    printf("  food preview: %d pixels of the bar change, bread fills %d\n", n, item_info(I_BREAD)->food);
    CHECK(n > 20);
    s->who[0].food = 95;
    frame(NULL); frame(NULL);
    if (is_ds) CHECK(app_uses_line(line, sizeof(line)) && atoi(line + 7) == item_info(I_BREAD)->food);   /* the line keeps the food's own number */
    press(K_CRAFT);
    for (i = 0; i < 4; i++) frame(NULL);
    dump("build/t_app/bag20.raw", is_ds ? bot_px : top_px);
    press(K_CRAFT);
    if (!app_wants_mouse()) tap(246, 8);
    CHECK(app_wants_mouse());

    /* dying: the place you fell, what got you, the grave; buttons that wait, then Respawn at home */
    s->who[0].food = 100;
    s->spawn_x = fx_floor(s->who[0].pl.x); s->spawn_z = fx_floor(s->who[0].pl.z);
    s->who[0].inv.s[0].item = B_COBBLE; s->who[0].inv.s[0].count = 9;
    s->who[0].pl.x += FXI(20); s->who[0].pl.y = FXI(gen_surface(sc.w->seed, sc.w->gen, fx_floor(s->who[0].pl.x), fx_floor(s->who[0].pl.z)) + 1); s->who[0].fall_top = s->who[0].pl.y;
    for (i = 0; i < 80; i++) { s->who[0].health = 100; s->who[0].fall_top = s->who[0].pl.y; frame(NULL); }
    dx = s->who[0].pl.x; dy = s->who[0].pl.y; dz = s->who[0].pl.z;
    die20(s);
    CHECK(s->who[0].has_grave && s->who[0].health == 100);         /* the game has gone on: you are home already, the screen waits */
    gx = s->who[0].grave_x; gy = s->who[0].grave_y; gz = s->who[0].grave_z;
    CHECK(is_ds || (sc.ex - dx < FXI(1) && dx - sc.ex < FXI(1) && sc.ez - dz < FXI(1) && dz - sc.ez < FXI(1) && sc.ey <= dy + EYE_H));   /* the DSi's top screen holds its last picture */
    tap(128, is_ds ? 108 : 124);                     /* too soon: a press meant for the fight does nothing */
    CHECK(!app_wants_mouse());
    press(K_PAUSE);
    CHECK(!app_wants_mouse());
    for (i = 0; i < 60; i++) frame(NULL);
    dump("build/t_app/dead20.raw", is_ds ? bot_px : top_px);
    if (is_ds) dump("build/t_app/dead20_top.raw", top_px);
    else {
        CHECK(sc.veil >= 100 && sc.ey < dy + EYE_H - 2000 && !sc.show_hand);
    }
    k = (int)s->ticks;
    for (i = 0; i < 20; i++) frame(NULL);
    CHECK((int)s->ticks == k);                       /* nothing moves behind it */
    tap(128, is_ds ? 108 : 124);                     /* Respawn */
    CHECK(app_wants_mouse());
    for (i = land = 0; i < 400; i++) { frame(NULL); land += s->who[0].pl.on_ground; }
    CHECK(land > 100 && s->who[0].health > 60 && s->who[0].pl.x - dx < -FXI(8) && !s->who[0].inv.s[0].count);
    w = sc.w;
    if (world_column(w, gx >> 4, gz >> 4)) CHECK(world_get(w, gx, gy, gz) == B_GRAVE);

    /* with nothing carried there is no grave; Save and Quit from the screen, and the world opens at home */
    memset(&s->who[0].inv, 0, sizeof(s->who[0].inv)); memset(s->who[0].armor, 0, sizeof(s->who[0].armor));
    s->who[0].has_grave = 0;
    die20(s);
    CHECK(!s->who[0].has_grave);
    for (i = 0; i < 60; i++) frame(NULL);
    dump("build/t_app/dead20_bare.raw", is_ds ? bot_px : top_px);
    tap(128, is_ds ? 140 : 156);                     /* Save and Quit */
    for (i = 0; i < 3; i++) frame(NULL);
    CHECK(!app_wants_mouse());
    tap_play();
    tap_world(0);
    load_world();
    s = app_sim(); w = sc.w;
    CHECK(s->who[0].health > 60);

    /* dying right where you wake: the grave is kept through Save and Quit, and you wake on top of it, not in it */
    gx = fx_floor(s->who[0].pl.x); gy = fx_floor(s->who[0].pl.y); gz = fx_floor(s->who[0].pl.z);
    s->spawn_x = gx; s->spawn_y = (int16_t)gy; s->spawn_z = gz;
    s->who[0].pl.x = FXI(gx) + 2048; s->who[0].pl.z = FXI(gz) + 2048;
    s->who[0].inv.s[0].item = B_COBBLE; s->who[0].inv.s[0].count = 9;
    die20(s);
    CHECK(s->who[0].has_grave);
    gx = s->who[0].grave_x; gy = s->who[0].grave_y; gz = s->who[0].grave_z;
    for (i = 0; i < 60; i++) frame(NULL);
    tap(128, is_ds ? 140 : 156);                     /* Save and Quit */
    for (i = 0; i < 3; i++) frame(NULL);
    tap_play();
    tap_world(0);
    load_world();
    s = app_sim(); w = sc.w;
    printf("  a grave where you wake: %d %d %d, block %d; you at %d %d %d\n", (int)gx, (int)gy, (int)gz, world_get(w, gx, gy, gz) == B_GRAVE,
           (int)fx_floor(s->who[0].pl.x), (int)fx_floor(s->who[0].pl.y), (int)fx_floor(s->who[0].pl.z));
    CHECK(s->who[0].has_grave && world_get(w, gx, gy, gz) == B_GRAVE && sim_ent(s, gx, gy, gz) && player_box_free(w, s->who[0].pl.x, s->who[0].pl.y, s->who[0].pl.z));
    for (i = 0; i < 3; i++) sim_ent(s, gx, gy, gz)->s[i].count = 0;

    /* fireflies over grass at night, leaves coming down in woods: on the PC, and never with Particles off or on the DSi */
    {
        static Sim t;
        int32_t x, y, z;
        int32_t px = fx_floor(s->who[0].pl.x), py = fx_floor(s->who[0].pl.y), pz = fx_floor(s->who[0].pl.z);
        uint64_t seed0;
        int lvl, got[3][4];                           /* [none, Fewer, All or the DSi's][night, day, wet night, leaves] */
        t = *s;
        memset(t.mob, 0, sizeof(t.mob)); memset(t.arrow, 0, sizeof(t.arrow)); memset(t.fall, 0, sizeof(t.fall)); t.snd_n = 0;
        for (z = -16; z <= 16; z++) for (x = -16; x <= 16; x++) {
            if (!world_column(w, (px + x) >> 4, (pz + z) >> 4)) continue;
            for (y = -17; y < 24; y++) world_set(w, px + x, py + y, pz + z, y < 0 ? B_GRASS : B_AIR);
        }
        for (i = 0; i < 60; i++) frame(NULL);
        for (seed0 = w->seed, w->seed = 1; ; w->seed++) {   /* a land with fireflies all round, whatever world this is */
            for (z = -16, n = 0; z <= 16; z += 8) for (x = -16; x <= 16; x += 8) {
                const Land *l = land_of(gen_biome_at(w->seed, w->gen, px + x, pz + z));
                n += (l->flags & LF_GRASSY) && !(l->flags & (LF_SNOWY | LF_DRY));
            }
            if (n == 25) break;
        }
        for (lvl = 0; lvl < 3; lvl++) for (k = 0; k < 4; k++) {
            int level = lvl == 0 ? FX_OFF : is_ds ? FX_DSI : lvl == 1 ? FX_FEWER : FX_ALL, glow = 0;
            fx_reset();
            t.raining = k == 2; t.time = k == 1 || k == 3 ? 5000 : DAY_TICKS / 2 + 5000;
            if (k == 3) for (z = -10; z <= 10; z++) for (x = -10; x <= 10; x++) if (world_column(w, (px + x) >> 4, (pz + z) >> 4)) world_set(w, px + x, py + 7, pz + z, B_BIRCH_LEAVES);
            for (i = 0; i < 400; i++) { fx_tick(w, &t, level); fx_move(w, 50); }
            got[lvl][k] = fx_count();
            sc.fx = level; sc.ex = t.who[0].pl.x; sc.ey = t.who[0].pl.y + EYE_H; sc.ez = t.who[0].pl.z;
            for (n = m = 0; n < 65536; n += 4096) {
                int q;
                sc.yaw = (uint16_t)n; sc.pitch = 0;
                m = fx_particle_quads(&sc, FX_PART_PC, fq);
                for (q = 0; q < m; q++) glow += fq[q].light == 15;
            }
            if (k == 0 && !is_ds && lvl == 2) CHECK(glow > 0);
            for (i = 0; k == 3 && i < 400; i++) fx_move(w, 50);   /* and every leaf has gone from the ground in the end */
            if (k == 3) CHECK(fx_count() == 0);
            if (k == 3) for (z = -10; z <= 10; z++) for (x = -10; x <= 10; x++) if (world_column(w, (px + x) >> 4, (pz + z) >> 4)) world_set(w, px + x, py + 7, pz + z, B_AIR);
        }
        printf("  fireflies %d at night (Fewer %d), %d by day, %d in rain; leaves falling %d (Fewer %d)\n", got[2][0], got[1][0], got[2][1], got[2][2], got[2][3], got[1][3]);
        for (k = 0; k < 4; k++) CHECK(!got[0][k]);
        CHECK(!got[2][1] && !got[2][2]);
        if (is_ds) CHECK(!got[2][0] && !got[2][3]);
        else CHECK(got[2][0] >= 16 && got[2][0] <= 70 && got[1][0] < got[2][0] && got[2][3] >= 20 && got[2][3] <= 40 && got[1][3] < got[2][3]);
        fx_reset();
        w->seed = seed0;
    }
    frame(NULL);
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
    printf("2.0 small fixes ok\n");
}

/* 1.9.9: the Tutorial tab: its pages, the map it makes, the signs in the buttons in use, and what the island leaves out */
static void test_island199_app(const Platform *p)
{
    Sim *s = app_sim();
    const Stats *all;
    char line[SIGN_COLS + 1];
    uint32_t walked;
    int i, k, n = 0;
    app_init(p);
    for (i = 0; i < 4; i++) frame(NULL);
    tap_settings();
    tab(is_ds ? 5 : 7);
    dump(is_ds ? "build/t_app/tut_ds.raw" : "build/t_app/tut_pc.raw", is_ds ? bot_px : top_px);
    tap(208, 76);                                    /* Nights */
    frame(NULL);
    dump(is_ds ? "build/t_app/tut_page_ds.raw" : "build/t_app/tut_page_pc.raw", is_ds ? bot_px : top_px);
    if (is_ds) dump("build/t_app/tut_page_ds_top.raw", top_px);
    for (i = 0; i < 6; i++) tap(236, 159);           /* > round and past the end */
    press(K_BACK);                                   /* back to the topics, still in Settings */
    tap(150, 33);                                    /* Create tutorial map */
    load_world();
    CHECK(s->limited == EDGE_KIND_ISLAND);
    CHECK(fx_floor(s->who[0].pl.x) == 8 && fx_floor(s->who[0].pl.y) == 80 && fx_floor(s->who[0].pl.z) == 6);
    for (i = 0; i < ENT_MAX; i++) if (s->ent[i].kind == ENT_SIGN && sign_numbered(&s->ent[i]) >= 0) {
        n++;
        for (k = 0; k < SIGN_LINES; k++) CHECK(sign_line(&s->ent[i], k, line) <= SIGN_COLS && !strchr(line, '{'));
        if (sign_numbered(&s->ent[i]) == 0) { sign_line(&s->ent[i], 0, line); CHECK(!strcmp(line, is_ds ? "D-pad: walk" : "WASD: walk")); sign_line(&s->ent[i], 3, line); CHECK(!strcmp(line, "Then go outside")); }
    }
    CHECK(n == 25);
    all = app_stats(1); walked = all->gen[SG_WALK];
    { Input in; memset(&in, 0, sizeof(in)); in.held = K_UP; for (i = 0; i < 60; i++) frame(&in); }
    CHECK(app_stats(1)->gen[SG_WALK] == walked && app_stats(0)->gen[SG_WALK] > 0);   /* its steps are not in every world's */
    dump(is_ds ? "build/t_app/tut_hall_ds.raw" : "build/t_app/tut_hall_pc.raw", top_px);
    /* its list, in Achievements' place: one stop is done (out of the door), and a pick puts a light there */
    s->who[0].pl.x = FXI(56 - 48) + 2048; s->who[0].pl.y = FXI(81); s->who[0].pl.z = FXI(61 - 48) + 2048; s->who[0].fall_top = s->who[0].pl.y;
    for (i = 0; i < 40; i++) frame(NULL);
    CHECK(sim_island_done(s) == 1);
    dump(is_ds ? "build/t_app/tut_done_ds.raw" : "build/t_app/tut_done_pc.raw", top_px);
    press(K_PAUSE);
    dump(is_ds ? "build/t_app/tut_pause_ds.raw" : "build/t_app/tut_pause_pc.raw", is_ds ? bot_px : top_px);
    tap(80, 179);
    frame(NULL);
    dump(is_ds ? "build/t_app/tut_list_ds.raw" : "build/t_app/tut_list_pc.raw", is_ds ? bot_px : top_px);
    tap(180, 91);                                    /* Sleep till dawn */
    {
        FxQuad q[8];
        Scene sc;
        for (i = 0; i < 4; i++) frame(NULL);
        app_scene(&sc);
        CHECK(sc.draw3d && fx_particle_quads(&sc, 8, q) >= 4 && q[0].light == 15 && q[0].alpha > q[3].alpha);
        for (k = 0; k < 4; k++) for (n = 0; n < 4; n++) for (i = 0; i < 3; i++) CHECK(q[k].q[n][i] < FXI(32) && q[k].q[n][i] > -FXI(32));
    }
    dump(is_ds ? "build/t_app/tut_light_ds.raw" : "build/t_app/tut_light_pc.raw", is_ds ? bot_px : top_px);
    /* the button by your name: the map is saved, and the screen for a new world comes */
    s->who[0].pl.x = FXI(57 - 48) + 2048; s->who[0].pl.y = FXI(81); s->who[0].pl.z = FXI(40 - 48) + 2048; s->who[0].pl.yaw = 32768; s->who[0].pl.pitch = -4500; s->who[0].fall_top = s->who[0].pl.y;
    for (i = 0; i < ENT_MAX; i++) if (s->ent[i].kind == ENT_CART && s->ent[i].x == -1) { s->ent[i].burn = 0x7FF; s->ent[i].burn_max |= 0x25; }   /* as if all of it was done, and three secrets */
    for (i = 0; i < 160; i++) frame(NULL);
    CHECK(s->limited == EDGE_KIND_ISLAND && s->ticks > 60 && sim_island_done(s) == 0xFFF);
    CHECK(strstr(BLOCKS[world_get(sc.w, 57 - 48, 81, 43 - 48)].props, "open=true") != NULL);
    CHECK(!system("sleep 2"));                       /* the list has the last played on top, by the second */
    press(K_PLACE);
    for (i = 0; i < 60; i++) frame(NULL);
    dump(is_ds ? "build/t_app/tut_own_ds.raw" : "build/t_app/tut_own_pc.raw", is_ds ? bot_px : top_px);
    CHECK(!app_wants_mouse());
    /* opened again: what was done still is, and the button doesn't go off by itself */
    tap(36, 177);                                    /* Back */
    for (i = 0; i < 3; i++) press(K_BACK);
    tap_play();
    tap_world(0);
    load_world();
    CHECK(s->limited == EDGE_KIND_ISLAND && sim_island_done(s) == 0xFFF && sim_island_found(s) == 0x25);
    CHECK(strstr(BLOCKS[world_get(sc.w, 57 - 48, 81, 43 - 48)].props, "open=true") != NULL);
    for (i = 0; i < 100; i++) frame(NULL);
    CHECK(app_wants_mouse());
    /* a second one, from inside the first: asked once, saved, and named 2 */
    press(K_PAUSE);
    tap(128, 130);
    tab(is_ds ? 5 : 7);
    tap(150, 33);
    CHECK(s->ticks > 40);                             /* asked first: still in the old one */
    tap(150, 33);
    load_world();
    CHECK(s->limited == EDGE_KIND_ISLAND);
    CHECK(!system("cat build/t_app/saves/*/world.meta | grep -aq 'Ostie Works Tutorial 2'"));
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
    printf("1.9.9 tutorial tab and map ok\n");
}

int main(int argc, char **argv)
{
    Platform p;
    World *w;
    Input in;
    int32_t x, y, z, tx, ty, tz;
    int i;

    is_ds = argc > 1 && !strcmp(argv[1], "ds");
    memset(&p, 0, sizeof(p));
    p.is_ds = is_ds;
    strcpy(p.data_dir, "build/t_app");
    strcpy(p.browse_start, "build/t_app/");
    p.max_radius = is_ds ? 3 : 11;
    p.chunks = is_ds ? 4500 : 60000;
    p.world_mem = malloc(world_mem_size(p.max_radius, p.chunks));
    p.entropy = entropy;
    p.usec = fake_usec;
    p.packs = 1;                                     /* 1.9.7 */
    CHECK(system("rm -rf build/t_app && mkdir -p build/t_app") == 0);
    {   /* 1.9.8: a card that has been played on: the statistics are read before any block is set up */
        FILE *f = fopen("build/t_app/stats.txt", "w");
        CHECK(f);
        fputs("voxel-x stats 1\nmined.stone=157\nmined.7=3\ncrafted.oak_planks=2\nused.no_such=1\n", f);
        fclose(f);
    }
    app_init(&p);
    CHECK(app_stats(1)->mined[B_STONE] == 157 && app_stats(1)->mined[7] == 3 && app_stats(1)->crafted[B_PLANKS] == 2);
    frame(NULL);

    new_world(1);                                   /* Create */
    load_world();

    /* creative: put a lamp in the first hotbar slot from the items screen */
    memset(&in, 0, sizeof(in));
    in.slot = 1;
    frame(&in);
    press(K_CRAFT);
    tap(22, 55);                                     /* 1.2.5: Create, Home */
    tap(80, 55);                                     /* lamp: second row, second column */
    CHECK(app_sim()->who[0].inv.s[0].item == B_LAMP);
    tap(246, 8);                                     /* X: close */
    CHECK(app_wants_mouse());
    if (is_ds) {                                     /* drag the stylus to look down */
        memset(&in, 0, sizeof(in));
        in.ptr_down = 1; in.ptr_x = 128; in.ptr_y = 60; in.ptr_moved = 1;
        frame(&in);
        in.ptr_y = 99;
        frame(&in);
        frame(NULL);
    } else {
        memset(&in, 0, sizeof(in));
        in.look_dy = 117;
        frame(&in);
    }
    frame(NULL);
    CHECK(sc.draw3d && sc.has_target);
    w = sc.w;
    x = fx_floor(sc.ex); y = fx_floor(sc.ey); z = fx_floor(sc.ez);
    tx = sc.tx; ty = sc.ty; tz = sc.tz;
    CHECK(count_blocks(w, x, y, z, B_LAMP) == 0);
    for (i = -1; i <= 1; i++) if (BLOCKS[world_get(w, x, y + i, z + 1)].flags & BF_PLANT) world_set((World *)w, x, y + i, z + 1, B_AIR);   /* 1.9.8: the first world starts in a meadow: no flower in the way */

    press(K_PLACE);
    CHECK(count_blocks(w, x, y, z, B_LAMP) == 1);
    CHECK(world_get(w, sc.tx, sc.ty, sc.tz) == B_LAMP);   /* now looking at it */
    printf("place ok (target %d %d %d -> %d %d %d)\n", (int)tx, (int)ty, (int)tz,
           (int)sc.tx, (int)sc.ty, (int)sc.tz);

    press(K_BREAK);
    CHECK(count_blocks(w, x, y, z, B_LAMP) == 0);
    printf("break ok\n");

    press(K_PLACE);                                  /* leave a lamp behind */
    CHECK(count_blocks(w, x, y, z, B_LAMP) == 1);
    tx = sc.tx; ty = sc.ty; tz = sc.tz;

    {                                                /* 0.8: a bed in place of the lamp: no sleep by day, then sleep at night */
        Sim *s = app_sim();
        uint32_t t0 = s->time;
        world_set(w, tx, ty, tz, state_from_name("bed[facing=south,part=foot]"));
        s->time = (t0 / 24000) * 24000 + 1000;
        press(K_PLACE);                              /* 1.8.2: the first use makes it the spawn point */
        CHECK(app_toast() && !strcmp(app_toast(), "Spawn point set!"));
        press(K_PLACE);
        CHECK(app_toast() && !strcmp(app_toast(), "You can only sleep at night"));
        s->time = (t0 / 24000) * 24000 + 15000;
        press(K_PLACE);
        s->who[0].ambush = 0;
        {
            int f;
            for (f = 0; f < 400 && (s->who[0].sleeping || !app_toast() || strncmp(app_toast(), "Good morning", 12)); f++) frame(NULL);   /* 5 seconds asleep */
        }
        CHECK(app_toast() && !strncmp(app_toast(), "Good morning", 12));
        CHECK(s->who[0].has_bed && s->who[0].bed_x == tx && s->who[0].bed_y == ty && s->who[0].bed_z == tz);
        printf("bed ok: %s\n", app_toast());
        s->who[0].has_bed = 0;
        world_set(w, tx, ty, tz, B_LAMP);
    }

    /* walking moves the player (try each way: terrain may block some) */
    {
        static const uint32_t way[4] = { K_DOWN, K_LEFT, K_RIGHT, K_UP };
        fx32 sx = sc.ex, sz = sc.ez;
        int moved = 0, d;
        for (d = 0; d < 4 && !moved; d++) {
            memset(&in, 0, sizeof(in));
            in.held = way[d] | K_JUMP;
            for (i = 0; i < 60; i++) frame(&in);
            moved = llabs((long long)sc.ex - sx) > FX_ONE / 2 || llabs((long long)sc.ez - sz) > FX_ONE / 2;
        }
        CHECK(moved);
        printf("walk ok\n");
    }

    /* save and quit, reopen from My Worlds, the lamp is still there */
    press(K_PAUSE);
    CHECK(!app_wants_mouse());
    tap(128, 158);                                   /* Save and Quit */
    tap_play();                                      /* Play: the worlds */
    tap_world(0);
    load_world();
    CHECK(world_get(sc.w, tx, ty, tz) == B_LAMP);
    printf("reload ok\n");

    /* import that world from a folder */
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
    CHECK(system("mkdir -p build/t_app/card && cp -r build/t_app/saves/world1 build/t_app/card/moved"
                 " && rm -rf build/t_app/saves/world1"
                 " && echo not-a-world-file > build/t_app/card/moved/notes.txt") == 0);
    CHECK(system("ls build/t_app/card/moved/r.*.orr > /dev/null && test -f build/t_app/card/moved/level.oww") == 0);
    tap_play();
    tap(216, 33);                                    /* Import */
    tap(128, 58);                                    /* card/ (first entry, sorted) */
    tap(128, 58);                                    /* [WORLD] moved */
    tap(128, 152);                                   /* OK: the worlds */
    tap_world(0);
    load_world();
    CHECK(world_get(sc.w, tx, ty, tz) == B_LAMP);
    CHECK(system("ls build/t_app/saves/moved/r.*.orr > /dev/null && test -f build/t_app/saves/moved/world.meta"
                 " && test ! -e build/t_app/saves/moved/notes.txt") == 0);   /* every world file, nothing else */
    printf("import ok\n");

    /* 0.7.5: every setting, from the title. Each change is stored at once, and later shows in the scene.
     * 0.7.6: by category. Video: view (DSi: 24 or 32 blocks; PC: chunks slider), field of view (PC),
     * brightness, hand, FPS. Controls: look speed, invert. Map: map. World: parity check (from the title) */
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
    tap_settings();                                   /* Settings */
    tab(1);                                          /* Controls */
    row_plus(0); CHECK(setting("look") == 4);
    tap(191, row_y(0)); CHECK(setting("look") == 1); /* the slider's left end */
    tap(235, row_y(0)); CHECK(setting("look") == 5); /* and its right end */
    {                                                /* drag along it to the middle */
        memset(&in, 0, sizeof(in));
        in.ptr_down = 1; in.ptr_x = 191; in.ptr_y = row_y(0); in.ptr_moved = 1;
        frame(&in);
        CHECK(setting("look") == 1);
        in.ptr_x = 211;
        frame(&in);
        in.ptr_down = 0; in.ptr_moved = 0;
        frame(&in);
        CHECK(setting("look") == 3);
    }
    row_plus(0); row_plus(0); CHECK(setting("look") == 5);   /* stops at 5 */
    row_minus(0); row_minus(0); CHECK(setting("look") == 3);
    tap_row(1); CHECK(setting("invert") == 1);
    tap_row(1); CHECK(setting("invert") == 0);
    tab(0);                                          /* Video */
    if (is_ds) {                                     /* 1.9: 24 blocks only (1.2.4 had 24, 32, Auto) */
        CHECK(setting("dsview") == 24);
        tap(242, row_y(0)); CHECK(setting("dsview") == 24);
    }
    else {                                           /* 1.3.2: the PC's view is in Graphics, under the preset */
        tab_graphics();
        row_plus(1); CHECK(setting("view") == 7); row_minus(1); CHECK(setting("view") == 6);
        tap(120, row_y(0));                          /* Preset: Low */
        CHECK(setting("view") == 4 && setting("particles") == FX_FEWER && setting("clouds") == 1 && setting("smooth") == 0
              && setting("mipmaps") == 0);
        tap(193, row_y(0));                          /* High */
        CHECK(setting("view") == 10 && setting("particles") == FX_ALL && setting("clouds") == 2 && setting("smooth") == 1
              && setting("mipmaps") == 1);
        tap(155, row_y(0));                          /* Medium: how a game starts */
        CHECK(setting("view") == 6 && setting("smooth") == 1 && setting("mipmaps") == 1);
        tap_row(5); CHECK(setting("mipmaps") == 0);  /* Smooth far textures off: Custom now */
        tap_row(5); CHECK(setting("mipmaps") == 1);
        {                                            /* the Graphics tab, to look at */
            FILE *f = fopen("build/t_app/graphics.raw", "wb");
            CHECK(f);
            fwrite(top_px, 2, 256 * 192, f);
            fclose(f);
        }
        tab(0);
        row_plus(0); CHECK(setting("fov") == 80);
        tap(235, row_y(0)); CHECK(setting("fov") == 110);
        row_plus(0); CHECK(setting("fov") == 110);   /* stops at 110 */
        tap(191, row_y(0)); CHECK(setting("fov") == 50);
        row_plus(0); row_plus(0); CHECK(setting("fov") == 70);
    }
    tap(231, row_y(1)); CHECK(setting("bright") == 2);   /* Bright */
    tap(146, row_y(1)); CHECK(setting("bright") == 0);   /* Moody */
    tap(187, row_y(1)); CHECK(setting("bright") == 1);   /* Normal */
    tap_row(2); CHECK(setting("hand") == 0);
    tap_row(2); CHECK(setting("hand") == 1);
    tap_row(3); CHECK(setting("fps") == 0);
    tap_row(3); CHECK(setting("fps") == 1);
    {                                                /* the Video tab, to look at */
        FILE *f = fopen("build/t_app/settings.raw", "wb");
        CHECK(f);
        fwrite(is_ds ? bot_px : top_px, 2, 256 * 192, f);
        fclose(f);
    }
    tab(2);                                          /* Map */
    tap(208, row_y(0)); CHECK(setting("map") == 1);  /* Large */
    tap(240, row_y(0)); CHECK(setting("map") == 2);  /* Off */
    tap(170, row_y(0)); CHECK(setting("map") == 0);  /* Small */
    tab(3);                                          /* World */
    tap(232, row_y(0));                              /* Parity check: Run */
    CHECK(app_message() && !strcmp(app_message(), "Simulation check finished."));
    frame(NULL);
    {
        FILE *f = fopen("build/t_app/screen.raw", "wb");
        CHECK(f);
        fwrite(is_ds ? bot_px : top_px, 2, 256 * 192, f);
        fclose(f);
    }
    printf("every setting stored at once ok\n");
    /* survival: holding break digs the block under the player after a while */
    tap(128, 152);                                   /* OK */
    settings_back();                                 /* Back to the title */
    new_world(0);                                   /* Create */
    load_world();
    if (is_ds) {                                     /* the DSi view setting was kept and used */
        FILE *f = fopen("build/t_app/settings.txt", "r");
        char line[64];
        int found = 0;
        CHECK(f);
        while (fgets(line, sizeof(line), f)) found |= !strcmp(line, "dsview=24\n");
        fclose(f);
        CHECK(found && sc.w->radius == 2);
        printf("ds view setting ok\n");
    }
    CHECK(sc.bright == 1 && sc.show_hand == 1 && sc.fov == 70);   /* the settings reach the scene */
    if (is_ds) {
        memset(&in, 0, sizeof(in));
        in.ptr_down = 1; in.ptr_x = 128; in.ptr_y = 60; in.ptr_moved = 1;
        frame(&in);
        in.ptr_y = 99;
        frame(&in);
        frame(NULL);
    } else {
        memset(&in, 0, sizeof(in));
        in.look_dy = 117;
        frame(&in);
    }
    frame(NULL);
    CHECK(sc.has_target);
    tx = sc.tx; ty = sc.ty; tz = sc.tz;
    i = world_get(sc.w, tx, ty, tz);
    memset(&in, 0, sizeof(in));
    in.held = K_BREAK;
    frame(&in);
    CHECK(world_get(sc.w, tx, ty, tz) == i);         /* not broken at once */
    for (i = 0; i < 400 && world_get(sc.w, tx, ty, tz) != B_AIR; i++) frame(&in);
    CHECK(world_get(sc.w, tx, ty, tz) == B_AIR);
    printf("survival dig ok (%d frames)\n", i);

    /* 0.7.3 recipe book: Build tab, oak planks, make all from two logs */
    {
        Sim *s = app_sim();
        CHECK(slots_add(s->who[0].inv.s, INV_N, B_LOG, 2) == 0);
        press(K_CRAFT);
        tap(26, 12);                                 /* 1.2.5: the Craft tab */
        tap(22, 55);                                 /* Build */
        tap(80, 55);                                 /* something else first (the oak slab), then */
        tap(60, 55);                                 /* 1.5 sweep: under the wood picker's row, oak planks: a first tap only shows what it needs */
        CHECK(app_item_shown() == B_PLANKS && inv_count(&s->who[0].inv, B_LOG) == 2);
        dump("build/t_app/book.raw", is_ds ? bot_px : top_px);   /* a picture of the screen, to look at */
        if (is_ds) dump("build/t_app/sheet.raw", top_px);         /* and the DSi's top screen beside it */
        tap(220, 180);                               /* All */
        CHECK(inv_count(&s->who[0].inv, B_LOG) == 0);
        CHECK(inv_count(&s->who[0].inv, B_PLANKS) == 8);
        CHECK(slots_add(s->who[0].inv.s, INV_N, B_LOG, 1) == 0);
        tap(60, 55);                                 /* a second tap on it: makes one */
        CHECK(inv_count(&s->who[0].inv, B_LOG) == 0);
        CHECK(inv_count(&s->who[0].inv, B_PLANKS) == 12);
        tap(80, 35);                                 /* 1.5 sweep: the wood picker's second log, birch: Build shows birch things */
        tap(60, 55);
        CHECK(app_item_shown() == B_BIRCH_PLANKS);
        tap(60, 35);                                 /* and back to oak */
        tap(60, 55);
        CHECK(app_item_shown() == B_PLANKS);
        printf("wood picker ok\n");
        if (!is_ds) {                                /* search: finds planks in any tab */
            CHECK(slots_add(s->who[0].inv.s, INV_N, B_LOG, 1) == 0);
            tap(22, 139);                            /* Tools: no planks there */
            tap(145, 12);                            /* the search field */
            type("planks");
            press(K_PAUSE | K_BACK);                 /* Esc: leaves the field, the screen stays */
            CHECK(!app_wants_mouse());
            tap(60, 35);                             /* first found: oak planks */
            CHECK(app_item_shown() == B_PLANKS);
            tap(220, 158);                           /* Make 1 */
            CHECK(inv_count(&s->who[0].inv, B_PLANKS) == 16);
            dump("build/t_app/search.raw", top_px);
            printf("search ok\n");
        }
        tap(246, 8);                                 /* X: close */
        CHECK(app_wants_mouse());
        printf("recipe book ok\n");
        {
            Inventory keep = s->who[0].inv;
            int mode = s->creative;
            item_screens();
            s->who[0].inv = keep; s->creative = (uint8_t)mode;
        }
    }

    {                                                /* 0.7.5: the map and readouts, to look at */
        FILE *f = fopen("build/t_app/hud.raw", "wb");
        for (i = 0; i < 40; i++) frame(NULL);
        CHECK(f);
        fwrite(is_ds ? bot_px : top_px, 2, 256 * 192, f);
        fclose(f);
    }
    /* 0.7.5: zoom (PC: hold C; DSi: the Zoom button) and, on the DSi, a tap on the map */
    if (is_ds) {
        tap(87, 17);
        CHECK(sc.fov == 20);
        tap(87, 17);
        CHECK(sc.fov == 70);
        view_198();                                  /* 1.9.8 */
        tap(60, 90);                                 /* small map -> large */
        CHECK(setting("map") == 1);
        tap(60, 90);                                 /* large -> off */
        CHECK(setting("map") == 2);
    } else {
        memset(&in, 0, sizeof(in));
        in.held = K_ZOOM;
        frame(&in);
        CHECK(sc.fov == 17);
        frame(NULL);
        CHECK(sc.fov == 70);
        view_198();                                  /* 1.9.8 */
    }
    printf("zoom and map ok\n");

    /* 0.8: a sign opens its editor; letters typed (PC) or tapped (DSi) end up on it; Done shuts it */
    {
        Sim *s = app_sim();
        const BlockEnt *e = NULL;
        char line[SIGN_COLS + 1];
        int k, j;
        uint16_t c0;
        s->who[0].inv.s[s->who[0].inv.sel].item = B_SIGN; s->who[0].inv.s[s->who[0].inv.sel].count = 1; s->who[0].inv.s[s->who[0].inv.sel].used = 0;
        s->who[0].pl.pitch = -15000;                        /* looking down at the ground */
        frame(NULL);
        press(K_PLACE);
        CHECK(s->who[0].open == OPEN_SIGN && !app_wants_mouse());
        for (k = 0; k < ENT_MAX; k++)
            if (s->ent[k].kind == ENT_SIGN && s->ent[k].x == s->who[0].open_x && s->ent[k].y == s->who[0].open_y && s->ent[k].z == s->who[0].open_z) e = &s->ent[k];
        CHECK(e != NULL);
        if (is_ds) {
            tap(8 + 5 * 24 + 11, 36 + 2 * 26 + 12);   /* h */
            tap(8 + 7 * 24 + 11, 36 + 1 * 26 + 12);   /* i */
            tap(222, 152);                           /* Line */
            tap(30, 152);                            /* ABC */
            tap(8 + 1 * 24 + 11, 36 + 0 * 26 + 12);   /* 2 */
            tap(8 + 3 * 24 + 11, 36 + 1 * 26 + 12);   /* R */
            tap(8 + 9 * 24 + 11, 36 + 3 * 26 + 12);   /* ? */
            tap(172, 152);                           /* Del */
        } else {
            type("hi");
            press(K_OK);                             /* Enter: next line */
            type("2Re");                             /* the E key does not open the inventory here */
            press(K_BACK);                           /* Backspace */
        }
        CHECK(sign_line(e, 0, line) == 2 && !strcmp(line, "hi"));
        CHECK(sign_line(e, 1, line) == 2 && !strcmp(line, "2R"));
        dump("build/t_app/sign.raw", top_px);        /* the sign being written, to look at */
        if (is_ds) dump("build/t_app/sign_keys.raw", bot_px);
        for (j = 0, c0 = top_px[60 * 256 + 128], k = 0; k < 256; k++) if (top_px[60 * 256 + k] != c0) j++;
        CHECK(j > 0);                                /* something drawn across the board */
        if (is_ds) tap(222, 17);                     /* Done */
        else press(K_PAUSE | K_BACK);                /* Esc */
        CHECK(s->who[0].open == OPEN_NONE && app_wants_mouse());
        CHECK(sign_line(e, 1, NULL) == 2);
        printf("sign editor ok\n");

        /* 0.8.3: a map in the hand is Beta's explored map: a blank one gets its number on the first tick, then
         * fills in around the holder; the sheet sits in the middle (DSi: the lower screen), even with the map
         * setting off (the DSi test turned it off) */
        s->who[0].inv.s[s->who[0].inv.sel].item = I_MAP; s->who[0].inv.s[s->who[0].inv.sel].count = 1; s->who[0].inv.s[s->who[0].inv.sel].used = 0;
        s->who[0].pl.pitch = 0;
        for (k = 0; k < 70; k++) frame(NULL);       /* 16 ms frames: about 22 ticks, every pixel column looked at */
        CHECK(s->map_next >= 1 && s->who[0].inv.s[s->who[0].inv.sel].used == s->map_next);
        {
            const MapData *hm = app_held_map();
            const uint16_t *cv = is_ds ? bot_px : top_px;
            int seen = 0, mx0 = (256 - MAP_W) / 2, my0 = is_ds ? 40 : 14, differ = 0;
            int32_t px = fx_floor(s->who[0].pl.x), pz = fx_floor(s->who[0].pl.z);
            CHECK(hm && hm->id == s->who[0].inv.s[s->who[0].inv.sel].used);
            CHECK(px >= hm->x0 && px < hm->x0 + MAP_W && pz >= hm->z0 && pz < hm->z0 + MAP_W);   /* around the holder */
            CHECK((hm->x0 + 64) % 128 == 0 && (hm->z0 + 64) % 128 == 0);                          /* on Beta's grid */
            for (k = 0; k < MAP_W * MAP_W; k++) seen += hm->px[k] != 0;
            CHECK(seen > 2000);
            CHECK(cv[(my0 - 5) * 256 + mx0 + 40] == (0x8000 | (11 << 10) | (16 << 5) | 19));   /* the sheet's edge */
            for (k = 0; k < MAP_W; k++) differ += cv[(my0 + 100) * 256 + mx0 + k] != cv[(my0 + 100) * 256 + mx0];
            CHECK(differ > 0);                                                                  /* land on it */
            printf("held map: map_%d, corner %d %d, %d of %d pixels seen\n", (int)hm->id - 1, (int)hm->x0, (int)hm->z0,
                   seen, MAP_W * MAP_W);
        }
        dump("build/t_app/map_held.raw", is_ds ? bot_px : top_px);
        s->who[0].inv.s[s->who[0].inv.sel].item = I_COMPASS;
        for (k = 0; k < 4; k++) frame(NULL);
        dump("build/t_app/compass.raw", is_ds ? bot_px : top_px);
        s->who[0].inv.s[s->who[0].inv.sel].count = 0; s->who[0].inv.s[s->who[0].inv.sel].item = 0;
        frame(NULL);
        printf("held map and compass ok\n");
    }

    test_dsi083();

    /* 0.7.5: record a replay in a new world, then Check replay from the title */
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
    CHECK(system("ls build/t_app/saves/*/map_0.dat > /dev/null") == 0);   /* 0.8.3: the held map was saved with its world */
    new_world(0);                                   /* Create */
    load_world();
    press(K_PAUSE);
    tap(128, 130);                                   /* Settings */
    tab(3);                                          /* World */
    tap_row(0);                                      /* Record replay */
    settings_back();
    tap(128, 42);                                    /* Resume */
    CHECK(app_wants_mouse());
    memset(&in, 0, sizeof(in));
    in.held = K_UP;
    for (i = 0; i < 120; i++) frame(&in);
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit: the replay is finished */
    tap_replays();                                   /* Check replay */
    tap(128, 62);                                    /* the one world with a replay */
    for (i = 0; i < 20000 && !app_message(); i++) frame(NULL);
    CHECK(app_message());
    printf("check replay: %s (%d frames)\n", app_message(), i);
    CHECK(!strcmp(app_message(), "Replay matches."));
    tap(128, 152);                                   /* OK */
    tap(35, 176);                                    /* Back to the title (0.9: Back is at the left) */
    test_app09(&p);
    test_sound091();
    test_moving198();                                /* 1.9.8 */
    test_held20();
    test_creatures198();
    if (!is_ds) test_song091();                     /* 0.9.1: the songs do not depend on the layout */
    test_controls092(&p);
    test_dsi094_app();
    test_qol094_app();
    test_load095(&p);
    test_cut198(&p);                                 /* 1.9.8 */
    test_fx096(&p);
    test_plants192(&p);
    test_packs197(&p);                               /* 1.9.7 */
    test_sky096();                                   /* 0.9.6 */
    test_looks097(&p);                               /* 0.9.7 */
    test_stores097(&p);                              /* 0.9.7 */
    test_menus12(&p);                                /* 1.2, the new menus */
    test_bars198_app(&p);                            /* 1.9.8 */
    test_small20_app(&p);                            /* 2.0 */
    test_news20(&p);                                 /* 2.0 */
    test_island199_app(&p);                          /* 1.9.9 */
    if (is_ds) test_speedtest19(&p);                 /* 1.9 */
    if (!is_ds) test_sharp132();                     /* 1.3.2 */
    if (!is_ds) CHECK(setting("clouds") == 2);     /* 0.9.6: 3D clouds by default on the PC */

    printf("ALL APP TESTS PASSED (%s)\n", is_ds ? "ds layout" : "pc");
    free(p.world_mem);
    return 0;
}
