/* 1.9.7: the Texture packs page (Settings, Graphics; part of app.c) and the look in use: which one, put on at the start
 * and when picked, in a world too. Packs live in packs/ beside saves/: on the PC each is a folder or a .zip, on the DSi
 * a .vxp that the PC saved.
 * SPDX-License-Identifier: MIT */
#define PACKS_MOST (A.p.is_ds ? 32 : 200)               /* a row is about 3 KB */
#define PACK_SHOW 5                                     /* small pictures a row shows */
static const int SHOW_PIC[PACK_SHOW] = { T_GRASS_SIDE, T_LOG_SIDE, T_DIAMOND_ORE, T_COBBLE, PIC_ITEM + I_IRON_PICK - I_STICK };
typedef struct {
    int look, read;                                     /* LOOK_*; its file has been looked into */
    char file[PACK_FILE_MOST], name[PACK_NAME], line[64], err[PACK_ERR];   /* line: what the row says under the name */
    uint16_t px[PACK_SHOW][256];
} PackRow;
static PackRow *pk_row;
static int pk_n;
static int pk_pick, pk_wait;                            /* the DSi: a row was tapped; its look goes on in this many frames */
static int pk_saving;                                   /* Save for DSi was pressed: it says so for a frame, then does it (a second or two) */
static Pack *pk_now;                                    /* the pack in use, for LOOK_PACK */
static Vxp *vx_now;                                     /* and for LOOK_SAVED, the DSi's */

static int is_zip(const char *f) { size_t l = strlen(f); return l > 4 && (!strcmp(f + l - 4, ".zip") || !strcmp(f + l - 4, ".ZIP")); }
#ifndef __NDS__
static int file_there(const char *f) { struct stat st; return !stat(f, &st); }
#endif
static void packs_dir(char *o, size_t n) { path_join(o, n, A.p.data_dir, "packs"); }

static const char *pack_label(void)
{
    return pack_look() == LOOK_CLASSIC ? "Classic" : pack_look() == LOOK_RETRO ? "Retro" : pk_now ? pk_now->name : vx_now ? vx_now->name : "Voxel X";
}

const uint8_t *app_look_still(const uint8_t **pal)
{
    if (!vx_now) return NULL;
    *pal = vx_now->still_pal;
    return vx_now->still;
}

/* a plain sentence of up to 96 letters over the message screen's last two lines */
static void pack_message(const char *head, const char *why)
{
    char a[64];
    int cut = (int)strlen(why), most = 38;
    if (cut > most) for (cut = most; cut > 1 && why[cut] != ' '; cut--) { }
    if (cut < 2) cut = most;
    snprintf(a, sizeof(a), "%.*s", cut, why);
    message(ST_PACKS, head, a, (int)strlen(why) > cut ? why + cut + (why[cut] == ' ') : "");
}

/* puts a look on. 0: it can't be, with why in err, and the old one stays */
static int pack_wear(int look, const char *file, char err[PACK_ERR])
{
    Pack *p = NULL;
    Vxp *v = NULL;
    if (look >= LOOK_PACK) {
        char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX];
        packs_dir(dir, sizeof(dir));
        path_join(path, sizeof(path), dir, file);
        if (look == LOOK_SAVED) { if (!(v = vxp_open(path, err))) return 0; }
#ifndef __NDS__
        else if (!(p = pack_open(path, err))) return 0;
#endif
    }
    if (v) pack_use_saved(v); else pack_use(look, p);
#ifndef __NDS__
    pack_free(pk_now);
#endif
    vxp_free(vx_now);
    pk_now = p; vx_now = v;
    snprintf(A.pack_file, sizeof(A.pack_file), "%s", look >= LOOK_PACK ? file : "");
    pictures_load();
    return 1;
}

/* the look settings.txt names, as the game starts */
static void packs_start(int look)
{
    char err[PACK_ERR], file[PACK_FILE_MOST], t[64];
    snprintf(file, sizeof(file), "%s", A.pack_file);
    if (pack_wear(look, file, err)) return;
    pack_wear(LOOK_MAIN, "", err);
    snprintf(t, sizeof(t), "The pack %.28s", file);
    message(ST_TITLE, t, "can't be used now, so the game", "shows its own look.");
    store_settings();
}

static int pack_order(const void *a, const void *b)
{
    const char *x = ((const PackRow *)a)->file, *y = ((const PackRow *)b)->file;
    while (*x && tolower((unsigned char)*x) == tolower((unsigned char)*y)) { x++; y++; }
    return tolower((unsigned char)*x) - tolower((unsigned char)*y);
}

static void packs_list(void)
{
    static const struct { char name[12], line[32]; } OWN[3] = { { "Voxel X", "The game's own look" }, { "Classic", "How it looked until 1.9" }, { "Retro", "8 x 8, bold and simple" } };
    char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX];
    struct dirent *e;
    DIR *d;
    int i, k;
    if (!pk_row && !(pk_row = (PackRow *)malloc(PACKS_MOST * sizeof(*pk_row)))) { pk_n = 0; return; }
    for (pk_n = 0; pk_n < 3; pk_n++) {
        PackRow *r = &pk_row[pk_n];
        memset(r, 0, sizeof(*r));
        r->look = pk_n; r->read = 1;
        snprintf(r->name, sizeof(r->name), "%s", OWN[pk_n].name);
        snprintf(r->line, sizeof(r->line), "%s", OWN[pk_n].line);
        for (k = 0; k < PACK_SHOW; k++) look_pixels(pk_n, NULL, SHOW_PIC[k], r->px[k]);
    }
    packs_dir(dir, sizeof(dir));
    MKDIR(dir);
    d = opendir(dir);
    while (d && pk_n < PACKS_MOST && (e = readdir(d)) != NULL) {
        size_t l = strlen(e->d_name);
        PackRow *r = &pk_row[pk_n];
        if (e->d_name[0] == '.' || l >= PACK_FILE_MOST) continue;
        path_join(path, sizeof(path), dir, e->d_name);
        if (A.p.is_ds ? l < 5 || strcmp(e->d_name + l - 4, ".vxp") : !is_dir(path) && !is_zip(e->d_name)) continue;
        memset(r, 0, sizeof(*r));
        r->look = A.p.is_ds ? LOOK_SAVED : LOOK_PACK;
        snprintf(r->file, sizeof(r->file), "%s", e->d_name);
        for (i = 0; e->d_name[i] && i < PACK_NAME - 1; i++) r->name[i] = e->d_name[i] >= 32 && e->d_name[i] < 127 ? e->d_name[i] : '?';
        snprintf(r->line, sizeof(r->line), "Looking inside...");
        pk_n++;
    }
    if (d) closedir(d);
    qsort(pk_row + 3, (size_t)(pk_n - 3), sizeof(*pk_row), pack_order);
}

/* looks into one pack a frame, for its name and its few pictures */
static void packs_look_in(void)
{
    char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX];
    PackRow *r = NULL;
    int i, k;
    for (i = 0; i < pk_n && !r; i++) if (!pk_row[i].read) r = &pk_row[i];
    if (!r) return;
    r->read = 1;
    packs_dir(dir, sizeof(dir));
    path_join(path, sizeof(path), dir, r->file);
    if (r->look == LOOK_SAVED) {
        Vxp *v = vxp_open(path, r->err);
        if (v) {
            snprintf(r->name, sizeof(r->name), "%s", v->name);
            snprintf(r->line, sizeof(r->line), v->by[0] ? "By %s" : "Saved on the PC", v->by);
            for (k = 0; k < PACK_SHOW; k++) vxp_pixels(v, SHOW_PIC[k], r->px[k]);
            vxp_free(v);
        }
    }
#ifndef __NDS__
    else {
        Pack *p = pack_peek(path, SHOW_PIC, PACK_SHOW, r->err);
        if (p) {
            snprintf(r->name, sizeof(r->name), "%s", p->name);
            if (p->odd) snprintf(r->line, sizeof(r->line), "%d unknown name%s: %.36s", p->odd, p->odd > 1 ? "s" : "", p->odd_name);
            else snprintf(r->line, sizeof(r->line), "%d picture%s%s%s", p->n, p->n > 1 ? "s" : "", p->by[0] ? ", by " : "", p->by);
            for (k = 0; k < PACK_SHOW; k++) look_pixels(LOOK_PACK, p, SHOW_PIC[k], r->px[k]);
            pack_free(p);
        }
    }
#endif
    if (r->err[0]) snprintf(r->line, sizeof(r->line), "%.60s", r->err);
}

/* the row of the look in use */
static int pack_row_now(void)
{
    int i;
    for (i = 0; i < pk_n; i++) if (pk_row[i].look == pack_look() && (pack_look() < LOOK_PACK || !strcmp(pk_row[i].file, A.pack_file))) return i;
    return 0;
}

static void packs_open(void)
{
    pk_saving = pk_wait = 0;
    packs_list();
    A.page = pack_row_now() / 4;
    set_state(ST_PACKS);
}

/* ---- the PC's own part ---- */
/* a .zip dropped on the window: a copy goes in packs/ */
static void pack_dropped(const char *src)
{
#ifndef __NDS__
    char dir[SAVE_PATH_MAX], dst[SAVE_PATH_MAX + 80], name[64], err[PACK_ERR];
    const char *base = src, *s;
    Pack *p;
    int n = 1, i;
    if (A.state != ST_PACKS) packs_open();
    if (!(p = pack_peek(src, SHOW_PIC, PACK_SHOW, err))) { pack_message("That .zip isn't a pack the game can use:", err); return; }
    pack_free(p);
    for (s = src; *s; s++) if ((*s == '/' || *s == '\\') && s[1]) base = s + 1;
    snprintf(name, sizeof(name), "%.*s", (int)(strlen(base) - 4 > 40 ? 40 : strlen(base) - 4), base);
    packs_dir(dir, sizeof(dir));
    snprintf(dst, sizeof(dst), "%s/%s.zip", dir, name);
    if (!strcmp(src, dst)) return;
    while (file_there(dst) && n < 100) snprintf(dst, sizeof(dst), "%s/%s %d.zip", dir, name, ++n);
    if (file_there(dst) || copy_file(src, dst) <= 0) { message(ST_PACKS, "The pack couldn't be copied.", "Is the disk full?", ""); return; }
    packs_list();
    for (i = 3; i < pk_n; i++) if (!strcmp(pk_row[i].file, dst + strlen(dir) + 1)) A.page = i / 4;
    toast("Added to your packs");
#else
    (void)src;
#endif
}

/* the row's look on, or why not */
static void pack_pick(int i)
{
    char err[PACK_ERR];
    if (!pack_wear(pk_row[i].look, pk_row[i].file, err)) { pack_message("That pack can't be used:", err); return; }
    store_settings();
}

/* 1.9.7: the pack in use as one file for the DSi */
static void pack_for_dsi(void)
{
#ifndef __NDS__
    char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX + 48], name[PACK_NAME], err[PACK_ERR], b[64];
    int i;
    pk_saving = 0;
    if (pack_look() != LOOK_PACK) { message(ST_PACKS, "Your DSi has this look already.", "Pick a pack of your own", "to save it for the DSi."); return; }
    snprintf(name, sizeof(name), "%s", pk_now->name);
    for (i = 0; name[i]; i++) if (strchr("/\\:*?\"<>|.", name[i])) name[i] = '-';
    packs_dir(dir, sizeof(dir));
    snprintf(path, sizeof(path), "%s/%s.vxp", dir, name);
    A.w.gs_on = 0;                                      /* a section half made (1.9) starts again: making the menu's picture uses the same tables */
    if (!vxp_save(path, pk_now->name, pk_now->by, LOOK_PACK, pk_now, err)) { pack_message("It couldn't be saved for the DSi:", err); return; }
    snprintf(b, sizeof(b), "Copy %s.vxp", name);
    message(ST_PACKS, "Saved for your DSi.", b, "to voxel-x/packs on its SD card.");
#endif
}

/* a whole pack of the look in use, ready to draw over */
static void pack_starter(void)
{
#ifndef __NDS__
    char dir[SAVE_PATH_MAX], path[SAVE_PATH_MAX], name[24] = "My pack", err[PACK_ERR], b[64];
    int n = 1, i;
    packs_dir(dir, sizeof(dir));
    MKDIR(dir);
    path_join(path, sizeof(path), dir, name);
    while (is_dir(path) && n < 100) { snprintf(name, sizeof(name), "My pack %d", ++n); path_join(path, sizeof(path), dir, name); }
    if (!pack_write(path, name, pack_look(), pk_now, err)) { pack_message("No starter pack this time:", err); return; }
    packs_list();
    for (i = 3; i < pk_n; i++) if (!strcmp(pk_row[i].file, name)) A.page = i / 4;
    snprintf(b, sizeof(b), "It's \"%s\" in the packs folder.", name);
    message(ST_PACKS, "Your starter pack is ready.", b, "Draw over its pictures, then Reload.");
#endif
}

static void text_fit(Canvas *c, int x, int y, int w, const char *t, uint16_t col)
{
    char b[80];
    int most = w / 6;
    if (text_w(t, 1) <= w) { text(c, x, y, t, col, 1); return; }
    if (most > 78) most = 78;
    snprintf(b, sizeof(b), "%.*s..", most - 2, t);
    text(c, x, y, b, col, 1);
}

static void packs_screen(Canvas *bot, int back)
{
    int w = page_w(bot), x = (bot->w - w) / 2, i, j, k, per = 4, top = A.p.is_ds && pk_n > 3 ? 40 : 48, pages = (pk_n + 3) / 4, now = pack_row_now(), on, bw = (w - 12) / 4;
    char b[32], err[PACK_ERR];
    if (pk_wait) {
        label(bot, 88, "Changing the look...", COL(31, 31, 31));
        if (--pk_wait == 0 && pk_pick < pk_n) pack_pick(pk_pick);
        return;
    }
    if (pk_saving && --pk_saving == 0) { pack_for_dsi(); return; }
    if (pk_saving) { label(bot, 88, "Saving for your DSi...", COL(31, 31, 31)); return; }
    packs_look_in();
    if (A.page >= pages) A.page = pages ? pages - 1 : 0;
    label(bot, 7, "Texture packs", COL(31, 31, 31));
    if (A.p.open_folder && button(bot, x, 22, bw, 22, "Open folder")) {
        char dir[SAVE_PATH_MAX];
        packs_dir(dir, sizeof(dir));
        MKDIR(dir);
        A.p.open_folder(dir);
    }
    if (A.p.is_ds) { if (pk_n == 3) label(bot, 28, "Make packs on the PC, with Save for DSi", COL(24, 25, 26)); }   /* the others are the PC's */
    else if (button(bot, x + bw + 4, 22, bw, 22, "Starter pack")) { pack_starter(); return; }
    if (!A.p.is_ds && button(bot, x + 2 * (bw + 4), 22, bw, 22, "Save for DSi")) { pk_saving = pack_look() == LOOK_PACK ? 3 : 1; return; }
    if (!A.p.is_ds && button(bot, x + 3 * (bw + 4), 22, w - 3 * (bw + 4), 22, "Reload")) {
        char file[PACK_FILE_MOST];
        snprintf(file, sizeof(file), "%s", A.pack_file);
        packs_list();
        if (pack_look() == LOOK_PACK && !pack_wear(LOOK_PACK, file, err)) { pack_message("The old pictures stay for now:", err); return; }
        toast("Reloaded");
    }
    for (i = 0; i < per && A.page * per + i < pk_n; i++) {
        PackRow *r = &pk_row[A.page * per + i];
        int y = top + i * 29, hit = hit_area(x, y, w, 27, &on), lit = A.page * per + i == now, tx = x + 7 + PACK_SHOW * 18;
        button_face(bot, x, y, w, 27, "", on, lit);
        for (k = 0; k < PACK_SHOW && r->read && !r->err[0]; k++)
            for (j = 0; j < 256; j++) if (r->px[k][j] & 0x8000) bot->px[(y + 4 + j / 16) * bot->w + x + 5 + k * 18 + j % 16] = r->px[k][j];
        text_fit(bot, tx, y + 2, x + w - tx - 4, r->name, on ? COL(31, 31, 22) : COL(31, 31, 31));
        text_fit(bot, tx, y + 13, x + w - tx - 4, r->line, r->err[0] ? COL(31, 20, 14) : lit ? COL(29, 31, 28) : COL(24, 25, 26));
        if (!hit) continue;
        sound_click();
        if (A.p.is_ds) { pk_pick = A.page * per + i; pk_wait = 3; return; }   /* it takes the DSi a moment: say so first */
        pack_pick(A.page * per + i);
        if (A.state != ST_PACKS) return;
    }
    if ((i = swipe(x, 48, w, 116, 0)) != 0 && A.page + i >= 0 && A.page + i < pages) A.page += i;
    if (A.in->wheel && A.page - A.in->wheel >= 0 && A.page - A.in->wheel < pages) A.page -= A.in->wheel;
    if (button(bot, x, 166, 72, 22, "Back") || back) { set_state(ST_SETTINGS); return; }
    if (A.toast_ms > 0) A.toast_ms -= 16;
    if (A.toast_ms > 0) label(bot, 173, A.toast, COL(31, 31, 22));
    else if (pages > 1) {
        snprintf(b, sizeof(b), "%d of %d", A.page + 1, pages);
        if (button(bot, x + w - 130, 166, 34, 22, "<") && A.page > 0) A.page--;
        label_at(bot, x + w - 65 - text_w(b, 1) / 2, 172, b, COL(26, 26, 26));
        if (button(bot, x + w - 34, 166, 34, 22, ">") && A.page + 1 < pages) A.page++;
    }
}
