/* li_text.c -- ExtendRR: Look inside, a text as less shows it (see li_view.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * TURN: a line. A quick turn: a page. With SHIFT: a page, in a long file a tenth of it, so the start and the end are never far away.
 * A line that is too long goes on in the next row. A wide page has the numbers of the lines beside them; behind a jump into a long file
 * nobody knows them, then there are none.
 * The page's answer holds a piece of the file round what is on the screen, 64 KB at most, and the reader brings the next one before the
 * text gets there. So a file may be as long as it likes, and it is open only while a piece is read.
 * The same for a file that is no text, as `cat` and `strings` would show it: what can be read, and a dot for everything between.
 */
#include <stdio.h>
#include <string.h>
#include "../../core/xrr.h"
#include "li_view.h"

#define TOP     40                               /* the page's own two lines are over it */
#define FOOT    18
#define LINE_H  15
#define GUT     46                               /* the numbers of the lines, over the whole screen */
#define EDGE    8192u                            /* less than this left on one side: the next piece */
#define ROUND   28672u                           /* so much of a new piece is before the text on the screen */
#define BACK    4096u                            /* a line that is longer has a beginning here and there */
#define REST_MS 120                              /* the knob rests: now it may read what a jump leads to */

enum { NEAR, LINE, END };                        /* T->to: what to do with the place once the piece is here */

/* One row of it. Returns the bytes it took, 0 = there is nothing. s NULL: it is not drawn */
int li_row(const ui_surface *s, int x, int y, int w, const char *t, int n, int any)
{
    char b[400]; int i = 0, len = 0, used = 0, most = any ? 256 : 512;
    while (i < n && t[i] != '\n' && i < most) {
        unsigned char c = (unsigned char)t[i]; char one[6] = ""; int k = 1;
        if (c >= 0xc2) { int all = c < 0xe0 ? 2 : c < 0xf0 ? 3 : c < 0xf5 ? 4 : 1; while (k < all && i + k < n && ((unsigned char)t[i + k] & 0xc0) == 0x80) k++; if (k < all) k = 1; }
        const int seen = c == '\t' || (c >= 32 && c < 127) || k > 1;
        if (c == '\t') memcpy(one, "    ", 5);
        else if (seen) memcpy(one, t + i, (size_t)k);
        else if (c == '\r' || (!c && any && i + 1 < n && t[i + 1] >= 32 && t[i + 1] < 127)) { i++; continue; }      /* two bytes a letter: the empty one is not shown */
        else { one[0] = any ? '.' : '?'; while (any && i + k < n && i + k < most && ((unsigned char)t[i + k] < 32 || (unsigned char)t[i + k] > 126) && t[i + k] != '\n' && t[i + k] != '\t') k++; }
        const int more = ui_text_w(&UI_S, one) + UI_S.gap;
        if ((used + more > w && len) || len + 6 > (int)sizeof b) break;
        memcpy(b + len, one, strlen(one)); len += (int)strlen(one); used += more; i += k;
    }
    b[len] = 0;
    if (i < n && t[i] == '\n') i++;
    if (s && len) ui_text_fit(s, x, y, w + 4, &UI_S, b, UI_WHITE, UI_BLACK);
    return i;
}
int li_lay(const ui_surface *s, int x, int y, int w, int rows, const char *t, int n)
{
    int i = 0;
    for (int row = 0; row < rows && i < n; row++) i += li_row(s, x, y + row * LINE_H, w, t + i, n - i, 0);
    return i;
}

/* ---- where we are. All of it in bytes of the file ---- */
static int is(const struct li_answer *f)  { return (f->what == LI_FILE || f->what == LI_LONG) && !f->word; }
static uint32_t to(const struct li_answer *f) { return f->at + (uint32_t)f->got; }
static int here(const struct li_text *T, const struct li_answer *f) { return is(f) && T->to == NEAR && T->row >= f->at && T->row <= to(f); }
static int took(const struct li_text *T, const struct li_answer *f, uint32_t at)      /* the row that begins there */
{
    return at < f->at || at >= to(f) ? 0 : li_row(NULL, 0, 0, T->w, f->text + (at - f->at), (int)(to(f) - at), T->any);
}
static uint32_t line_at(const struct li_answer *f, uint32_t at)      /* where the line begins that this byte is in */
{
    uint32_t low = at - f->at > BACK ? at - BACK : f->at;
    while (at > low && f->text[at - f->at - 1] != '\n') at--;
    return at;
}
static uint32_t before(const struct li_text *T, const struct li_answer *f, uint32_t at)
{
    if (at <= f->at) return f->at;
    uint32_t s = line_at(f, at - 1);
    for (int n; (n = took(T, f, s)) && s + (uint32_t)n < at; s += (uint32_t)n) { }
    return s;
}
static void below(struct li_text *T, const struct li_answer *f)
{
    int n; T->bottom = T->row;
    for (int r = 0; r < T->rows && (n = took(T, f, T->bottom)); r++) T->bottom += (uint32_t)n;
}
static int lines(const struct li_answer *f, uint32_t from, uint32_t until)
{
    int n = 0;
    for (const char *p = f->text + (from - f->at), *e = f->text + (until - f->at); p < e && (p = memchr(p, '\n', (size_t)(e - p))); p++) n++;
    return n;
}
/* The number of the line at row. Known from the start of the file, or from a place whose number was known and that is in the same piece */
static void number(struct li_text *T, const struct li_answer *f)
{
    if (!f->at) T->line = 1 + lines(f, 0, T->row);
    else if (!T->known || T->known_at < f->at || T->known_at > to(f)) T->line = 0;
    else T->line = T->known_at <= T->row ? T->known + lines(f, T->known_at, T->row) : T->known - lines(f, T->row, T->known_at);
    if (T->line) { T->known = T->line; T->known_at = T->row; }
    T->all = !f->at && f->end ? 1 + lines(f, 0, to(f)) - (f->got && f->text[f->got - 1] == '\n') : 0;
}
static void last(struct li_text *T, const struct li_answer *f)       /* the last line stands at the bottom */
{
    T->row = to(f);
    for (int r = 0; r < T->rows; r++) T->row = before(T, f, T->row);
}
static void arrive(struct li_text *T, const struct li_answer *f)     /* T->row is in this piece */
{
    if (T->row > to(f)) T->row = to(f);          /* it is shorter now */
    if (T->to == LINE) { uint32_t s = line_at(f, T->row); if (s > f->at ? f->text[s - f->at - 1] == '\n' : !f->at) T->row = s; }      /* a line without a beginning near by: right here */
    if (T->to == END) last(T, f);
    T->to = NEAR;
    below(T, f);
    if (f->end && T->bottom >= to(f)) { uint32_t at = T->row; last(T, f); if (T->row > at) T->row = at; below(T, f); }      /* no empty rows below the end */
    number(T, f);
}

void li_text_open(struct li_text *T, const char *path, int any, uint32_t at)
{
    memset(T, 0, sizeof *T);
    T->path = path; T->any = any; T->row = at; T->to = at ? LINE : NEAR;
}
void li_text_again(struct li_text *T) { T->asked = T->dead = 0; T->moved = 0; }
void li_text_room(struct li_text *T, const struct li_answer *f, int w, int h)
{
    const int rows = (h - TOP - FOOT) / LINE_H, wide = w - (w >= 700 && !T->any ? GUT : 0) - UI_SCROLL - 7;
    if (rows == T->rows && wide == T->w) return;
    T->rows = rows; T->w = wide;
    if (here(T, f)) { T->to = T->row ? LINE : NEAR; arrive(T, f); }
}
void li_text_answer(struct li_text *T, const struct li_answer *f)
{
    T->asked = 0;
    if (f->word || (f->at && f->what != LI_LONG)) return;            /* a small piece from the middle has no beginning of a line for sure */
    if (T->row < f->at || (T->row > to(f) && !f->end)) return;       /* it is another piece: asked for in a moment */
    if (T->to == END && !f->end) return;
    arrive(T, f);
}
int li_text_tick(struct li_text *T, long now, const struct li_answer *f)
{
    if (T->asked || T->dead || f->word || T->rows < 1) return 0;
    const int jump = !here(T, f);
    if (!jump && !(f->at && T->row - f->at < EDGE) && !(!f->end && to(f) - T->row < EDGE)) return 0;
    if (jump && T->moved && now - T->moved < REST_MS) return 0;
    uint32_t from = T->to == END ? LI_END : T->row > ROUND ? (T->row - ROUND) & ~15u : 0;
    if (!jump && f->what == LI_LONG && from == f->at) return 0;      /* there is no more on this side */
    if (li_ask(LI_LONG, T->path, from)) { T->dead = 1; return 1; }
    T->asked = 1;
    return 0;
}

/* ---- the knob ---- */
static int moved(struct li_text *T, const struct li_answer *f, uint32_t was) { if (T->row == was) return 0; below(T, f); number(T, f); return 1; }
static int by_rows(struct li_text *T, const struct li_answer *f, int n)
{
    const uint32_t was = T->row; int k;
    if (!here(T, f)) return 0;
    for (; n < 0; n++) T->row = before(T, f, T->row);
    for (; n > 0; n--) { below(T, f); if (!took(T, f, T->bottom) || !(k = took(T, f, T->row))) break; T->row += (uint32_t)k; }
    return moved(T, f, was);
}
int li_text_turn(struct li_text *T, const struct li_answer *f, int d, int fast) { return by_rows(T, f, fast ? d * (T->rows - 1) : d); }      /* one row stays for the eye */
int li_text_jump(struct li_text *T, const struct li_answer *f, int d)
{
    const uint32_t size = f->size > 0xfffffff0ll ? 0xfffffff0u : f->size > 0 ? (uint32_t)f->size : 0, tenth = size / 10, was = T->row, seen = T->bottom - T->row;
    if (!is(f)) return 0;
    if (T->to == NEAR && tenth <= (seen > 1024 ? seen : 1024)) return by_rows(T, f, d * (T->rows - 1));      /* a short one, or one of the system without a size */
    if (d > 0 && f->end && T->to == NEAR && T->bottom >= to(f)) return 0;            /* that is the end */
    if (T->to == END && d > 0) return 0;
    const int64_t at = T->to == END ? (int64_t)size - tenth : (int64_t)T->row + (int64_t)d * tenth;
    T->row = at <= 0 ? 0 : at >= size ? size : (uint32_t)at;
    T->to = d > 0 && at + (int64_t)tenth / 2 >= size ? END : at <= 0 ? NEAR : LINE;
    T->moved = xrr_now_ms();
    if (T->row >= f->at && T->row <= to(f) && (T->to != END || f->end) && (f->end || to(f) - T->row >= EDGE / 2)) arrive(T, f);
    return T->row != was || T->to != NEAR;
}
int      li_text_asked(const struct li_text *T) { return T->asked; }
uint32_t li_text_at(const struct li_text *T)    { return T->row; }
int      li_text_more(const struct li_text *T, const struct li_answer *f) { return T->row || !f->end || T->bottom < to(f); }
int      li_text_here(const struct li_text *T, const struct li_answer *f) { return here(T, f); }

/* ---- drawing: under the page's two lines ---- */
void li_text_draw(struct li_text *T, const struct li_ground *g, const struct li_answer *f)
{
    char t[80]; const int gut = g->w >= 700 && !T->any ? GUT : 0, y = g->y + TOP;
    li_text_room(T, f, g->w, g->h);
    if (!here(T, f)) return;
    const int rows = T->rows, w = T->w;
    uint32_t p = T->row; int no = T->line, on = p > f->at && f->text[p - f->at - 1] != '\n', n;      /* on: a line that goes on */
    for (int r = 0; r < rows && p < to(f); r++) {
        if (gut && no && !on) { snprintf(t, sizeof t, "%d", no); ui_text_right(g->s, g->x + gut - 12, y + r * LINE_H, &UI_S, t, UI_DIM, UI_BLACK); }
        if (!(n = li_row(g->s, g->x + gut, y + r * LINE_H, w, f->text + (p - f->at), (int)(to(f) - p), T->any))) break;
        p += (uint32_t)n; on = f->text[p - f->at - 1] != '\n'; no += no && !on;
    }
    const uint32_t size = f->size > 0 ? f->size > 0xffffffffll ? 0xffffffffu : (uint32_t)f->size : f->end ? to(f) : 0;
    const int all = !T->row && f->end && T->bottom >= to(f), pc = !size ? 0 : (int)((uint64_t)T->bottom * 100 / size);
    if (T->all && T->line) n = snprintf(t, sizeof t, "line %d of %d", T->line, T->all); else n = T->line ? snprintf(t, sizeof t, "line %d", T->line) : 0;
    if (T->any) n = 0;
    if (size) snprintf(t + n, sizeof t - (size_t)n, "%s%d %%", n ? ", " : "", pc > 100 ? 100 : pc); else t[n] = 0;
    ui_text_right(g->s, g->x + g->w, g->y + 20, &UI_S, t, UI_GREY, UI_BLACK);
    if (size && !all) ui_scroll(g->s, g->x + g->w - UI_SCROLL, y, rows * LINE_H - 3, (int)((uint64_t)T->row * 1000 / size), (int)((uint64_t)(T->bottom - T->row) * 1000 / size), 1000);
    if (!all) ui_text(g->s, g->x + gut, g->y + g->h - 15, &UI_S, size && size / 10 > (T->bottom - T->row > 1024 ? T->bottom - T->row : 1024) ? "SHIFT + TURN: a tenth of the file" : "SHIFT + TURN: a page", UI_GREY, UI_BLACK);
}
