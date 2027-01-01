/* movies_page.c -- ExtendRR: MODS menu > More > Movie list: the films and clips on the stick.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of ask/page.h. First the folders, MOVIES and CLIPS and those in them, with how many are in each: PUSH goes in, BACK leaves.
 * In one: TURN chooses, PUSH starts it and the menu closes, BACK goes up to the folders. Each film with its length and, once it was begun,
 * where it goes on. The foot says why it can not start now, or how an empty folder is filled, else the keys while one runs.
 * Only here do the names of files and folders stand: row(), for the bench's log, has numbers.
 */
#include "../../core/xrr.h"
#include "../../ui/theme.h"
#include "../../ask/page.h"
#include "movies.h"

/* menu thread: the folder under the cursor, and whether it is open; there the row under the cursor, the first one shown; why that one can not start */
static int g_folder, g_in, g_at, g_top; static const char *g_why;

static const struct movie_folder *folder(void) { return xrr_movie_folder(g_folder); }
static int item(void) { return g_in && g_at < folder()->n ? folder()->first + g_at : -1; }      /* the film under the cursor, -1 = none */
static void ask(void) { g_why = g_in ? xrr_movie_why_it(item()) : xrr_movie_why(); }
static void open_page(void)                                   /* always at the folders, on one that has something: the last one, else the first */
{
    g_in = 0;
    if (!folder()->n) { g_folder = g_at = g_top = 0; while (g_folder < xrr_movie_folders() - 1 && !folder()->n) g_folder++; }
    ask();
}
static int turn(int d, int fast)
{
    int n = g_in ? folder()->n : xrr_movie_folders(), *at = g_in ? &g_at : &g_folder, to = *at + (fast ? 4 * d : d);
    to = to < 0 ? 0 : to >= n ? n - 1 : to;
    if (to == *at || n < 1) return 0;
    if (!g_in) g_at = g_top = 0;                              /* another folder: from its first film */
    *at = to; ask(); return 1;
}
static int push(void)
{
    if (!g_in) { g_in = 1; ask(); return 1; }
    if (item() < 0) return 0;
    return xrr_movie_start(item()) ? (ask(), 1) : PAGE_LEAVE;
}
static int back(void) { int was = g_in; g_in = 0; ask(); return was; }
static int tick(long now)
{
    static long last; const char *was = g_why;
    if (now - last < 500) return 0;
    last = now; ask();
    return was != g_why;
}
static void keys(const char *w[3]) { w[0] = "choose"; w[1] = !g_in ? "open" : item() < 0 || xrr_movie_bad(item()) ? NULL : "start"; w[2] = g_in ? "folders" : "back"; }

static void clock_text(char *o, size_t n, uint32_t s, int hours)
{
    if (hours) snprintf(o, n, "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60)); else snprintf(o, n, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
}
/* the two lines of a row: the name, and small what is to know about it */
static const char *folder_text(int k, char *o, size_t n)
{
    const struct movie_folder *f = xrr_movie_folder(k); int bad = 0; const char *what = f->clips ? "clip" : "film";
    for (int i = 0; i < f->n; i++) bad += xrr_movie_bad(f->first + i) != NULL;
    int l = f->n > bad ? snprintf(o, n, "%d %s%s", f->n - bad, what, f->n - bad > 1 ? "s" : "") : snprintf(o, n, "no %ss", what);
    if (bad) l += snprintf(o + l, n - (size_t)l, ", %d %s not play", bad, bad > 1 ? "do" : "does");
    if (f->in) snprintf(o + l, n - (size_t)l, ", in %s", f->in->name);
    return f->name;
}
static const char *film_text(int i, char *o, size_t n)
{
    char a[32], c[32]; uint32_t at = xrr_movie_goes_on(i); int hours = !folder()->clips;
    clock_text(a, sizeof a, xrr_movie_seconds(i), hours); clock_text(c, sizeof c, at, hours);
    if (xrr_movie_bad(i)) snprintf(o, n, "does not play"); else snprintf(o, n, at ? "%s, continues at %s" : "%s", a, c);
    return xrr_movie_name(i);
}
/* how the folder under the cursor is filled, one line of the small menu */
static const char *fill_it(void)
{
    const struct movie_folder *f = folder();
    return f->in ? f->clips ? "Copy .rrclip files to this folder on a computer" : "Copy .rrmovie files to this folder on a computer"
         : f->clips ? "Copy .rrclip files to CLIPS next to ExtendRR.txt" : "Copy .rrmovie files to MOVIES next to ExtendRR.txt";
}
static void draw(const page_pen *p)
{
    const struct movie_folder *f = folder();
    int cap = p->cap(PEN_TEXT), small = p->cap(PEN_SMALL), h = cap + small + 20, foot = p->y + p->h - 2 * small - 14, y = p->y;
    int n = g_in ? f->n : xrr_movie_folders(), at = g_in ? g_at : g_folder, first = 0; char a[32], b[96];
    if (g_in) {                                               /* where we are */
        snprintf(b, sizeof b, "%s%s%s", f->in ? f->in->name : "", f->in ? " / " : "", f->name);
        p->text(p->x + 8, y + 2, PEN_SMALL, b, p->c[PC_DIM], p->c[PC_BG]); y += small + 10;
    }
    int rows = (foot - y) / h;
    if (g_in) { if (at < g_top) g_top = at; if (at >= g_top + rows) g_top = at - rows + 1; first = g_top; } else if (at >= rows) first = at - rows + 1;
    if (!n) p->text(p->x + 8, y + 6, PEN_TEXT, "This folder is empty", p->c[PC_TEXT], p->c[PC_BG]);
    for (int i = first; i < n && i < first + rows; i++, y += h) {
        int on = i == at; uint16_t bg = on ? UI_SELECT : p->c[PC_BG], fg = p->c[on ? PC_BG : PC_TEXT], low = p->c[on ? PC_BG : PC_DIM];
        const char *name = g_in ? film_text(f->first + i, b, sizeof b) : folder_text(i, b, sizeof b);
        if (on) p->fill(p->x, y, p->w, h - 2, bg);
        p->text(p->x + 8, y + 6, PEN_TEXT, name, fg, bg);
        p->text(p->x + 8, y + cap + 12, PEN_SMALL, b, low, bg);
        if (on && n > rows) { snprintf(a, sizeof a, "%d of %d", i + 1, n); p->text(p->x + p->w - p->text_w(PEN_SMALL, a) - 8, y + cap + 12, PEN_SMALL, a, low, bg); }
    }
    const char *bad = g_in ? xrr_movie_bad(item()) : NULL, *help = f->n ? NULL : fill_it();
    p->text(p->x + 8, foot + 2, PEN_SMALL, help ? help : g_why ? g_why : "During the film   PUSH: pause   TURN: 10 s", p->c[help ? PC_TEXT : g_why ? PC_WARN : PC_DIM], p->c[PC_BG]);
    p->text(p->x + 8, foot + small + 10, PEN_SMALL, !bad && !help ? "Empty deck: PLAY, CUE, WHEEL control the film" : f->clips ? "Convert clips with ExtendRR Studio on a computer" : "Convert films with ExtendRR Studio on a computer", p->c[PC_DIM], p->c[PC_BG]);
}
static const char *row(void) { static char t[24]; if (!g_in) snprintf(t, sizeof t, "folder %d", g_folder + 1); else snprintf(t, sizeof t, "%s %d", folder()->clips ? "clip" : "film", g_at + 1); return t; }
const menu_page xrr_movies_page = { .title = "Movie list", .open = open_page, .turn = turn, .push = push, .back = back, .tick = tick, .keys = keys, .draw = draw, .row = row };
