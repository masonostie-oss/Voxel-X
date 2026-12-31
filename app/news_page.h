/* 2.0: What's new, from the title screen: a few short pages on what came since 1.0. Part of app.c.
 * Never what the tutorial island keeps for you to find. SPDX-License-Identifier: MIT */
#define NEWS_W 244
#define NEWS_LINES 4
typedef struct { const char *pic, *title, *line[NEWS_LINES]; } NewsPage;   /* {cam} and the like as in hints_page.h */
static const NewsPage NEWS[] = {
    { "campfire", "Voxel X 2.0", { "Everything made since 1.0 is in here.", "Worlds from before 1.9.8 don't open", "in it. They stay in your list, safe.", "New ones open in every later version." } },
    { "grass_block", "New land", { "Mountain ranges, frozen seas and", "18 big lands, from -96 to 303.", "Look for cabins, towers and wells,", "and six kinds of dungeon." } },
    { "tungsten_pickaxe", "Tools and armor", { "Wood, copper, iron, tungsten, diamond.", "A saw brings down a whole tree.", "The shovel tills the ground too.", "Worn-out tools can be repaired." } },
    { "bread", "Bars to 100", { "Health, food, armor and air each", "go from 0 to 100.", "Hold a food to see what it fills.", "Better armor stops more of a hit." } },
    { "bed", "The night", { "Beds and campfires set your spawn.", "Vampires keep away from light.", "If you die, your things wait in a", "grave, and the map shows it." } },
    { "acacia_stairs", "Building", { "New woods, stones, stairs, slabs,", "walls and gates to build with.", "Doors swing, chest lids open, and", "water and fire move." } },
    { "map", "See it your way", { "Texture packs are in Settings,", "Graphics: Classic, Retro, your own.", "{cam}: see yourself from outside,", "with your armor on." } },
    { "sign", "New here?", { "Settings, Tutorial has short tips,", "and a small island to learn on.", "The full list of changes is in the", "change log on GitHub." } } };
#define NEWS_N ((int)(sizeof(NEWS) / sizeof(NEWS[0])))
static int news_page;

int app_news(int page, int line, char *out, size_t max)  /* for the tests: a page's line as shown; 0: no such line */
{
    if (page < 0 || page >= NEWS_N || line < 0 || line >= NEWS_LINES) return 0;
    hint_words(out, max, NEWS[page].line[line]);
    return item_from_name(NEWS[page].pic) >= 0 ? 1 : -1;
}

static void news_screen(Canvas *top, Canvas *bot, int back)
{
    const NewsPage *p = &NEWS[news_page];
    int ds = A.p.is_ds, x = (bot->w - NEWS_W) / 2, i, d;
    char b[64];
    label(bot, ds ? 8 : 34, "What's new", COL(31, 31, 31));
    fill(bot, x, 50, NEWS_W, 106, COL(4, 4, 5));
    if (ds) {                                           /* the picture fills the top screen */
        fill(top, 0, 0, top->w, top->h, COL(3, 4, 6));
        hint_icon(top, 80, 34, p->pic, 6);
        text(top, (top->w - text_w(p->title, 2)) / 2, 146, p->title, COL(31, 31, 31), 2);
        text(bot, x + 8, 60, p->title, COL(31, 31, 18), 1);
    } else {
        hint_icon(bot, x + 8, 54, p->pic, 2);
        text(bot, x + 50, 63, p->title, COL(31, 31, 18), 1);
    }
    for (i = 0; i < NEWS_LINES; i++) {
        hint_words(b, sizeof(b), p->line[i]);
        text(bot, x + 8, 92 + i * 15, b, COL(31, 31, 31), 1);
    }
    d = swipe(x, 50, NEWS_W, 106, 1);
    if (button(bot, x + NEWS_W - 40, 164, 40, 20, ">")) d = 1;   /* first, so it's the one in focus */
    if (button(bot, x, 164, 40, 20, "<")) d = -1;
    if (d) news_page = (news_page + d + NEWS_N) % NEWS_N;
    snprintf(b, sizeof(b), "%d/%d", news_page + 1, NEWS_N);
    text(bot, x + 60 - text_w(b, 1) / 2, 170, b, COL(24, 24, 26), 1);
    if (button(bot, x + 82, 164, 80, 20, "Back") || back) set_state(ST_TITLE);
}
