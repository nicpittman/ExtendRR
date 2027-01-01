/* li_raw.c -- ExtendRR: Look inside, a file byte by byte (see li_view.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All of the file, however long it is: numbers on the left, the same bytes as letters on the right, and on top where that is: the part of
 * the file, the place of its first byte, per cent, and a bar with the parts. TURN: a page. A quick turn: a hundredth of the file. With
 * SHIFT: from part to part. While the knob turns only the place changes and nothing is read; when it rests, 4 KB round the page come
 * from the reader, which opens the file for it and closes it at once, so USB STOP never waits for a page that is open.
 */
#include "../../core/xrr.h"
#include "li_view.h"

#define REST_MS 120                              /* the knob rests: now it may read */
#define TOP     44
#define FOOT    20

static struct {
    uint32_t at, size; int each, rows;           /* the first byte that is shown; bytes in a row, rows on a page */
    long moved; int asked, dead; char path[LI_PATH];
    const struct li_part *part; int parts; char is[90];
} R = { .each = 8, .rows = 12 };

static uint32_t page(void) { return (uint32_t)(R.each * R.rows); }
static uint32_t last(void)                       /* where the last page begins */
{
    uint32_t row = (uint32_t)R.each, up = R.size / row + (R.size % row != 0);
    return up > (uint32_t)R.rows ? (up - (uint32_t)R.rows) * row : 0;
}
static int here(const struct li_answer *f)       /* what is on the screen is in f */
{
    return (f->what == LI_FILE || f->what == LI_LONG) && !f->word && R.at >= f->at && ((uint64_t)R.at + page() <= (uint64_t)f->at + (uint32_t)f->got || (f->end && R.at <= f->at + (uint32_t)f->got));
}
void li_raw_open(const char *path, const struct li_part *part, int parts, const char *is, uint32_t at)
{
    snprintf(R.is, sizeof R.is, "%s", is[0] ? is : "Byte by byte");
    R.at = at - at % (uint32_t)R.each; R.size = 0; R.moved = 0; R.asked = R.dead = 0; R.part = part; R.parts = parts;
    snprintf(R.path, sizeof R.path, "%s", path);
}
static int go(int64_t to)
{
    int64_t end = last();
    to = to < 0 ? 0 : to > end ? end : to;
    to -= to % R.each;
    if (to == R.at) return 0;
    R.at = (uint32_t)to; R.moved = xrr_now_ms();
    return 1;
}
int li_raw_turn(int d, int fast)
{
    int64_t by = page();
    if (fast) { by *= 4; if (by < R.size / 100) by = R.size / 100 / page() * page(); }
    return go((int64_t)R.at + d * by);
}
int li_raw_part(int d)
{
    if (!R.parts) return go((int64_t)R.at + (int64_t)d * (R.size / 10 > page() ? R.size / 10 : page()));
    if (d > 0) { for (int i = 0; i < R.parts; i++) if (R.part[i].at / (uint32_t)R.each * (uint32_t)R.each > R.at) return go(R.part[i].at); return go(last()); }
    for (int i = R.parts - 1; i >= 0; i--) if (R.part[i].at / (uint32_t)R.each * (uint32_t)R.each < R.at) return go(R.part[i].at);
    return go(0);
}
int li_raw_at(uint32_t *at) { *at = R.at; return R.moved != 0; }
int li_raw_asked(void) { return R.asked; }
void li_raw_answer(const struct li_answer *f)
{
    R.asked = 0;
    if (f->word) return;
    R.size = f->size >= 0 ? f->size > 0xffffffffll ? 0xffffffffu : (uint32_t)f->size : f->at + (uint32_t)f->got;      /* the system's own texts have no size */
    if (R.at > last()) R.at = last();            /* it is shorter now */
}
int li_raw_tick(long now, const struct li_answer *f)
{
    if (R.asked || R.dead || f->word || here(f) || (R.moved && now - R.moved < REST_MS)) return 0;
    uint32_t room = (LI_CHUNK - page()) / 2, from = R.at > room ? (R.at - room) & ~15u : 0;      /* as much before it as after it */
    if (f->what == LI_FILE && !f->got && f->end && f->at == from) return 0;      /* there is nothing */
    if (li_ask(LI_FILE, R.path, from)) { R.dead = 1; return 1; }
    R.asked = 1;
    return 0;
}

/* ---- drawing ---- */
static const struct li_part *part_at(uint32_t at)
{
    for (int i = R.parts - 1; i >= 0; i--) if (R.part[i].at <= at) return at - R.part[i].at < R.part[i].len ? &R.part[i] : NULL;
    return NULL;
}
static void bar(const struct li_ground *g)       /* the whole file, its parts, and the piece that is shown */
{
    int y = g->y + 34, x0, x1;
    ui_fill(g->s, g->x, y, g->w, 4, UI_LINE);
    if (!R.size) return;
    for (int i = 0; i < R.parts; i++) { x0 = g->x + (int)((uint64_t)R.part[i].at * (unsigned)g->w / R.size); if (x0 > g->x) ui_fill(g->s, x0, y, 1, 4, UI_GREY); }
    x0 = (int)((uint64_t)R.at * (unsigned)g->w / R.size); x1 = (int)(((uint64_t)R.at + page()) * (unsigned)g->w / R.size);
    if (x1 > g->w) x1 = g->w;
    if (x1 < x0 + 4) x1 = x0 + 4;
    if (x1 > g->w) { x1 = g->w; x0 = x1 - 4; }
    ui_fill(g->s, g->x + x0, y - 1, x1 - x0, 6, UI_WHITE);
}
static void in_cell(const struct li_ground *g, int x, int y, int w, const char *t, uint16_t c, uint16_t bg) { ui_text(g->s, x + (w - ui_text_w(&UI_S, t)) / 2, y, &UI_S, t, c, bg); }
static int digits(void) { int n = 4; while (n < 8 && R.size >> (n * 4)) n++; return n; }
static void head(const struct li_ground *g)      /* the part we are in, those that begin further down on this page, and the place */
{
    char t[80]; int k = 0, x = g->x; uint64_t to = (uint64_t)R.at + page();
    snprintf(t, sizeof t, "%0*X of %X, %d %%", digits(), (unsigned)R.at, (unsigned)R.size, !R.size || to >= R.size ? 100 : (int)(to * 100 / R.size));
    int r = ui_text_right(g->s, x + g->w, g->y + 18, &UI_S, t, UI_GREY, UI_BLACK) - UI_GAP;
    while (k < R.parts && R.part[k].at < R.at) k++;
    const struct li_part *p = k < R.parts && R.part[k].at < R.at + (uint32_t)R.each ? &R.part[k++] : part_at(R.at);
    x = ui_text_fit(g->s, x, g->y + 18, r - x, &UI_S, p ? p->name : R.is, UI_WHITE, UI_BLACK);
    for (; k < R.parts && R.part[k].at < to; k++) {
        if (x + 16 + ui_text_w(&UI_S, R.part[k].name) > r) return;
        x = ui_text(g->s, x + 16, g->y + 18, &UI_S, R.part[k].name, UI_GREY, UI_BLACK);
    }
}
void li_raw_draw(const struct li_ground *g, const struct li_answer *f)
{
    static const char HEX[] = "0123456789ABCDEF";
    int wide = g->w >= 700, line = wide ? 17 : 15, letter = wide ? 14 : 13, each = wide ? 16 : 8, rows = (g->h - TOP - FOOT) / line;
    char t[16], one[2] = "", two[3] = ""; int x = g->x, y = g->y + TOP;
    if (each != R.each || rows != R.rows) { R.each = each; R.rows = rows; R.at -= R.at % (uint32_t)each; if (R.size && R.at > last()) R.at = last(); }
    int bytes = x + digits() * (ui_text_w(&UI_S, "0") + UI_S.gap) + 8, half = wide ? 8 : 0, letters = g->x + g->w - each * letter, cell = (letters - 8 - half - bytes) / each;
    if (cell > 26) { cell = 26; letters = bytes + each * cell + half + 16; }
    head(g); bar(g);
    int is = here(f), mark = 0, k = 0;           /* mark: so many bytes of a part's name are left */
    while (k < R.parts && R.part[k].at < R.at) k++;
    for (int row = 0; row < rows; row++, y += line) {
        uint32_t at = R.at + (uint32_t)(row * each);
        if (at >= R.size) break;
        snprintf(t, sizeof t, "%0*X", digits(), (unsigned)at); ui_text(g->s, x, y + 2, &UI_S, t, UI_DIM, UI_BLACK);
        for (int i = 0; is && i < each; i++) {
            uint32_t b = at + (uint32_t)i;
            if (b < f->at || b - f->at >= (uint32_t)f->got) break;
            unsigned char c = (unsigned char)f->text[b - f->at]; int cx = bytes + i * cell + (i > 7 ? half : 0), seen = c > 32 && c < 127;
            if (k < R.parts && R.part[k].at == b) { mark = 4; k++; }
            uint16_t bg = mark ? UI_BAR : UI_BLACK;      /* where a part begins, its name stands out */
            if (mark) { ui_fill(g->s, cx, y - 1, cell, line - 1, bg); mark--; }
            two[0] = HEX[c >> 4]; two[1] = HEX[c & 15]; in_cell(g, cx, y + 2, cell, two, bg != UI_BLACK ? UI_WHITE : c ? UI_GREY : UI_DIM, bg);
            one[0] = seen ? (char)c : c == 32 ? ' ' : '.'; in_cell(g, letters + i * letter, y + 2, letter, one, seen ? UI_WHITE : UI_DIM, UI_BLACK);
        }
    }
    if (is && !f->got) ui_text(g->s, x, g->y + TOP + 40, &UI_B, "An empty file", UI_GREY, UI_BLACK);
    int deck; long ms = is ? 0 : li_waits(&deck);
    if (R.dead || ms > 400) { ui_text(g->s, x, g->y + g->h - 13, &UI_S, R.dead ? "No answer. Remove the stick, or switch the power off and on" : deck ? "A deck is loading and has priority" : "Reading", UI_AMBER, UI_BLACK); return; }
    ui_text(g->s, x, g->y + g->h - 13, &UI_S, R.parts ? "SHIFT + TURN: next part" : "SHIFT + TURN: a tenth of the file", UI_GREY, UI_BLACK);
}
