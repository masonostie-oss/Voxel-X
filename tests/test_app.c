/* Drives the shared app the way a platform layer does: taps, keys and frames.
 * Usage: test_app [ds]     SPDX-License-Identifier: MIT */
#include "../app/app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
/* 0.7.6: keep the pointer down on one spot for some frames, then let go */
static void hold(int x, int y, int frames)
{
    Input in;
    memset(&in, 0, sizeof(in));
    in.ptr_down = 1; in.ptr_x = x; in.ptr_y = y; in.ptr_moved = 1;
    while (frames-- > 0) { frame(&in); in.ptr_moved = 0; }
    in.ptr_down = 0;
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
static void tab(int cat) { tap(29, 34 + cat * 24); }
static void tap_row(int row) { tap(140, row_y(row)); }
static void row_minus(int row) { tap(182, row_y(row)); }
static void row_plus(int row) { tap(246, row_y(row)); }
static void settings_back(void) { tap(29, 178); }

/* a pretend clock: every reading is 0.7 ms after the last, so the per-frame budgets are exercised */
static uint32_t fake_us;
static uint32_t fake_usec(void) { return fake_us += 700; }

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
    CHECK(system("rm -rf build/t_app && mkdir -p build") == 0);
    app_init(&p);
    frame(NULL);

    tap(128, 83);                                    /* Play */
    tap(128, 74);                                    /* New World */
    tap(128, 78);                                    /* Mode: Creative */
    tap(128, 152);                                   /* Create */
    load_world();

    /* creative: put a lamp in the first hotbar slot from the items screen */
    memset(&in, 0, sizeof(in));
    in.slot = 1;
    frame(&in);
    press(K_CRAFT);
    tap(22, 26);                                     /* 0.7.6: Build tab */
    tap(55, 45);                                     /* lamp: the sixth Build item, second row, first column */
    CHECK(app_sim()->inv.s[0].item == B_LAMP);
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
        press(K_PLACE);
        CHECK(app_toast() && !strcmp(app_toast(), "You can only sleep at night"));
        s->time = (t0 / 24000) * 24000 + 15000;
        press(K_PLACE);
        CHECK(app_toast() && !strncmp(app_toast(), "Good morning", 12));
        CHECK(s->has_bed && s->bed_x == tx && s->bed_y == ty && s->bed_z == tz);
        printf("bed ok: %s\n", app_toast());
        s->has_bed = 0;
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
    tap(128, 83);                                    /* Play */
    tap(128, 102);                                   /* My Worlds */
    tap(128, 62);                                    /* first world */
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
    tap(128, 83);                                    /* Play */
    tap(128, 130);                                   /* Import Save */
    tap(128, 58);                                    /* card/ (first entry, sorted) */
    tap(128, 58);                                    /* [WORLD] moved */
    tap(128, 152);                                   /* OK */
    tap(128, 102);                                   /* My Worlds */
    tap(128, 62);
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
    tap(128, 110);                                   /* Settings */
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
    if (is_ds) { tap(160, row_y(0)); CHECK(setting("dsview") == 24); }   /* 32 -> 24, kept for the world below */
    else { row_plus(0); CHECK(setting("view") == 7); row_minus(0); CHECK(setting("view") == 6); }
    if (!is_ds) {
        row_plus(1); CHECK(setting("fov") == 80);
        tap(235, row_y(1)); CHECK(setting("fov") == 110);
        row_plus(1); CHECK(setting("fov") == 110);   /* stops at 110 */
        tap(191, row_y(1)); CHECK(setting("fov") == 50);
        row_plus(1); row_plus(1); CHECK(setting("fov") == 70);
    }
    tap(231, row_y(is_ds ? 1 : 2)); CHECK(setting("bright") == 2);   /* Bright */
    tap(146, row_y(is_ds ? 1 : 2)); CHECK(setting("bright") == 0);   /* Moody */
    tap(187, row_y(is_ds ? 1 : 2)); CHECK(setting("bright") == 1);   /* Normal */
    tap_row(is_ds ? 2 : 3); CHECK(setting("hand") == 0);
    tap_row(is_ds ? 2 : 3); CHECK(setting("hand") == 1);
    tap_row(is_ds ? 3 : 4); CHECK(setting("fps") == 0);
    tap_row(is_ds ? 3 : 4); CHECK(setting("fps") == 1);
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
    tap(128, 83);                                    /* Play */
    tap(128, 74);                                    /* New World (survival) */
    tap(128, 152);                                   /* Create */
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
        CHECK(slots_add(s->inv.s, INV_N, B_LOG, 2) == 0);
        press(K_CRAFT);
        tap(22, 26);                                 /* 0.7.6: Build tab */
        tap(55, 27);                                 /* first picture: oak planks */
        dump("build/t_app/book.raw", is_ds ? bot_px : top_px);   /* a picture of the screen, to look at */
        if (is_ds) dump("build/t_app/sheet.raw", top_px);         /* and the DSi's top screen beside it */
        hold(168, 71, 40);                           /* hold Craft: make all */
        CHECK(inv_count(&s->inv, B_LOG) == 0);
        CHECK(inv_count(&s->inv, B_PLANKS) == 8);
        CHECK(slots_add(s->inv.s, INV_N, B_LOG, 1) == 0);
        tap(168, 71);                                /* one tap: one craft */
        CHECK(inv_count(&s->inv, B_LOG) == 0);
        CHECK(inv_count(&s->inv, B_PLANKS) == 12);
        if (!is_ds) {                                /* search: finds planks in any tab */
            CHECK(slots_add(s->inv.s, INV_N, B_LOG, 1) == 0);
            tap(22, 45);                             /* Equip tab: no planks there */
            tap(145, 8);                             /* the search field */
            type("planks");
            press(K_PAUSE | K_BACK);                 /* Esc: leaves the field, the screen stays */
            CHECK(!app_wants_mouse());
            tap(55, 27);                             /* first found: oak planks */
            tap(168, 71);
            CHECK(inv_count(&s->inv, B_PLANKS) == 16);
            dump("build/t_app/search.raw", top_px);
            printf("search ok\n");
        }
        tap(246, 8);                                 /* X: close */
        CHECK(app_wants_mouse());
        printf("recipe book ok\n");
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
    }
    printf("zoom and map ok\n");

    /* 0.8: a sign opens its editor; letters typed (PC) or tapped (DSi) end up on it; Done shuts it */
    {
        Sim *s = app_sim();
        const BlockEnt *e = NULL;
        char line[SIGN_COLS + 1];
        int k, j;
        uint16_t c0;
        s->inv.s[s->inv.sel].item = B_SIGN; s->inv.s[s->inv.sel].count = 1; s->inv.s[s->inv.sel].used = 0;
        s->pl.pitch = -15000;                        /* looking down at the ground */
        frame(NULL);
        press(K_PLACE);
        CHECK(s->open == OPEN_SIGN && !app_wants_mouse());
        for (k = 0; k < ENT_MAX; k++)
            if (s->ent[k].kind == ENT_SIGN && s->ent[k].x == s->open_x && s->ent[k].y == s->open_y && s->ent[k].z == s->open_z) e = &s->ent[k];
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
        CHECK(s->open == OPEN_NONE && app_wants_mouse());
        CHECK(sign_line(e, 1, NULL) == 2);
        printf("sign editor ok\n");

        /* 0.8.3: a map in the hand is Beta's explored map: a blank one gets its number on the first tick, then
         * fills in around the holder; the sheet sits in the middle (DSi: the lower screen), even with the map
         * setting off (the DSi test turned it off) */
        s->inv.s[s->inv.sel].item = I_MAP; s->inv.s[s->inv.sel].count = 1; s->inv.s[s->inv.sel].used = 0;
        s->pl.pitch = 0;
        for (k = 0; k < 70; k++) frame(NULL);       /* 16 ms frames: about 22 ticks, every pixel column looked at */
        CHECK(s->map_next >= 1 && s->inv.s[s->inv.sel].used == s->map_next);
        {
            const MapData *hm = app_held_map();
            const uint16_t *cv = is_ds ? bot_px : top_px;
            int seen = 0, mx0 = (256 - MAP_W) / 2, my0 = is_ds ? 40 : 14, differ = 0;
            int32_t px = fx_floor(s->pl.x), pz = fx_floor(s->pl.z);
            CHECK(hm && hm->id == s->inv.s[s->inv.sel].used);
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
        s->inv.s[s->inv.sel].item = I_COMPASS;
        for (k = 0; k < 4; k++) frame(NULL);
        dump("build/t_app/compass.raw", is_ds ? bot_px : top_px);
        s->inv.s[s->inv.sel].count = 0; s->inv.s[s->inv.sel].item = 0;
        frame(NULL);
        printf("held map and compass ok\n");
    }

    /* 0.7.5: record a replay in a new world, then Check replay from the title */
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit */
    CHECK(system("ls build/t_app/saves/*/map_0.dat > /dev/null") == 0);   /* 0.8.3: the held map was saved with its world */
    tap(128, 83);                                    /* Play */
    tap(128, 74);                                    /* New World */
    tap(128, 152);                                   /* Create */
    load_world();
    press(K_PAUSE);
    tap(128, 130);                                   /* Settings */
    tab(3);                                          /* World */
    tap_row(0);                                      /* Record replay */
    settings_back();
    tap(128, 74);                                    /* Resume */
    CHECK(app_wants_mouse());
    memset(&in, 0, sizeof(in));
    in.held = K_UP;
    for (i = 0; i < 120; i++) frame(&in);
    press(K_PAUSE);
    tap(128, 158);                                   /* Save and Quit: the replay is finished */
    tap(128, 138);                                   /* Check replay */
    tap(128, 62);                                    /* the one world with a replay */
    for (i = 0; i < 20000 && !app_message(); i++) frame(NULL);
    CHECK(app_message());
    printf("check replay: %s (%d frames)\n", app_message(), i);
    CHECK(!strcmp(app_message(), "Replay matches."));
    tap(128, 152);                                   /* OK */
    tap(128, 176);                                   /* Back to the title */

    printf("ALL APP TESTS PASSED (%s)\n", is_ds ? "ds layout" : "pc");
    free(p.world_mem);
    return 0;
}
