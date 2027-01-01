/* tips_draw.c -- ExtendRR: tips, how the line and the sheet look. One look for both, on every screen: a key as a soft dark block, behind
 * it in plain words what it does. The parts are the menu's own (ui/ui.h); nothing in here knows of screens or settings.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "tips_int.h"

/* ---------------------------------- the line --------------------------------- *
 * It is drawn when it changes: five times as it comes, five as it goes, and not once in between. */
#define CAP_H    16
#define BETWEEN  18                      /* from one key to the next */
static uint16_t part(uint16_t to, uint16_t from, int step)          /* step of TL_FADE on the way */
{
    int r = (to >> 11) * step + (from >> 11) * (TL_FADE - step), g = (to >> 5 & 63) * step + (from >> 5 & 63) * (TL_FADE - step), b = (to & 31) * step + (from & 31) * (TL_FADE - step);
    return (uint16_t)(r / TL_FADE << 11 | g / TL_FADE << 5 | b / TL_FADE);
}
int tips_line_w(const struct tips_line *l)
{
    int w = 0;
    for (int i = 0; i < l->n; i++) w += (i ? BETWEEN : 0) + (l->it[i].key[0] ? ui_text_w(&UI_S, l->it[i].key) + 2 * 6 + UI_GAP - 1 : 0) + ui_text_w(&UI_S, l->it[i].what);
    return w;
}
void tips_line_draw(const ui_surface *s, int x, int y, const struct tips_line *l, uint16_t ground, int step)
{
    const uint16_t block = part(ground == UI_BLACK ? UI_LINE : UI_RGB(58, 64, 80), ground, step), key = part(UI_WHITE, ground, step), what = part(UI_GREY, ground, step);
    const int ty = y + (TL_H - UI_S.cap) / 2;
    for (int i = 0; i < l->n; i++) {
        if (i) x += BETWEEN;
        if (l->it[i].key[0]) {
            const int w = ui_text_w(&UI_S, l->it[i].key) + 2 * 6;
            ui_block(s, x, y + 1, w, CAP_H, block, ground);
            ui_text(s, x + 6, ty, &UI_S, l->it[i].key, key, block);
            x += w + UI_GAP - 1;
        }
        x = ui_text(s, x, ty, &UI_S, l->it[i].what, l->it[i].key[0] ? what : key, ground);
    }
}

/* ---------------------------------- the sheet -------------------------------- *
 * The screen's name; its own keys; a thin line, WITH SHIFT, and those. Three columns, read from the top down. */
#define TITLE    42                      /* down to the first row */
#define MIDDLE   30                      /* the line with WITH SHIFT */
#define FOOT     8
static int rows(int n) { return (n + TT_COL - 1) / TT_COL; }
int tips_sheet_rows(int here, int with) { return rows(here) + rows(with); }
static int pitch(const struct tips_sheet *t)                        /* 29, and closer together only when nearly everything is switched on */
{
    const int n = rows(t->here) + rows(t->with), most = n ? (TT_H - TITLE - MIDDLE - FOOT) / n : 29;
    return most < 29 ? most : 29;
}
int tips_sheet_h(const struct tips_sheet *t) { return TITLE + (rows(t->here) + rows(t->with)) * pitch(t) + (t->here && t->with ? MIDDLE : 0) + FOOT; }
static int cell_w(const struct tips_cell *c) { return ui_text_w(&UI_S, c->key) + 2 * UI_GAP + UI_GAP + ui_text_w(&UI_R, c->what); }
int tips_sheet_cols(const struct tips_sheet *t, int w[TT_COL])     /* all the same, and only if a long one needs it each as wide as it must be */
{
    int most = 0, sum = 0; const int all = TT_W - 2 * UI_PAD;
    for (int c = 0; c < TT_COL; c++) w[c] = 0;
    for (int k = 0; k < t->here + t->with; k++) {
        const int c = k < t->here ? k / rows(t->here) : (k - t->here) / rows(t->with), is = cell_w(&t->c[k]) + UI_GAP;
        if (is > w[c]) w[c] = is;
    }
    for (int c = 0; c < TT_COL; c++) { sum += w[c]; if (w[c] > most) most = w[c]; }
    for (int c = 0; c < TT_COL; c++) if (most <= all / TT_COL) w[c] = all / TT_COL; else if (sum < all) w[c] += (all - sum) / TT_COL;
    return all - sum;
}
static void cells(const ui_surface *s, int x0, int y0, const struct tips_cell *c, int n, int step, const int *col)
{
    const int r = rows(n), high = step - 5 < 22 ? step - 5 : 22;
    for (int i = 0; i < n; i++) {
        if (i && i % r == 0) x0 += *col++;
        const int x = x0, y = y0 + i % r * step, w = ui_text_w(&UI_S, c[i].key) + 2 * UI_GAP;
        ui_block(s, x, y, w, high, UI_LINE, UI_BLACK);
        ui_text(s, x + UI_GAP, y + (high - UI_S.cap) / 2, &UI_S, c[i].key, UI_WHITE, UI_LINE);
        ui_text_fit(s, x + w + UI_GAP, y + (high - UI_R.cap) / 2, *col - w - 2 * UI_GAP, &UI_R, c[i].what, UI_WHITE, UI_BLACK);
    }
}
void tips_sheet_draw(const ui_surface *s, int x0, int y0, const struct tips_sheet *t)
{
    const int h = tips_sheet_h(t), step = pitch(t), x = x0 + UI_PAD, r = x0 + TT_W - UI_PAD;
    int y = y0 + TITLE, col[TT_COL];
    tips_sheet_cols(t, col);
    ui_fill(s, x0, y0, TT_W, h, UI_BLACK);
    ui_outline(s, x0, y0, TT_W, h, UI_FRAME, UI_CYAN);
    const int at = ui_text(s, x, y0 + 13, &UI_M, t->name, UI_CYAN, UI_BLACK) + UI_GAP;
    if (t->more[0]) ui_text(s, at, y0 + 13, &UI_M, t->more, UI_GREY, UI_BLACK);
    ui_text_right(s, r, y0 + 15, &UI_S, t->close, UI_GREY, UI_BLACK);
    if (t->here) { cells(s, x, y, t->c, t->here, step, col); y += rows(t->here) * step; }
    if (t->here && t->with) {
        const int e = ui_text(s, x, y + 9, &UI_S, tips_with_shift, UI_GREY, UI_BLACK) + UI_GAP;
        ui_fill(s, e, y + 9 + UI_S.cap / 2, r - e, 1, UI_LINE);
        y += MIDDLE;
    }
    if (t->with) cells(s, x, y, t->c + t->here, t->with, step, col);
}
