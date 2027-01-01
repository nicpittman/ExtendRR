/* ui_write.c -- ExtendRR: a name written with the knob (see ui_write.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include "ui_write.h"

#define BLANK 36
static char sym(int k) { return (char)(k < 26 ? 'A' + k : k < 36 ? '0' + k - 26 : " -&+'"[k - BLANK]); }
static int sym_of(char c)
{
    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    for (int k = 0; k < UI_WRITE_SYMS; k++) if (sym(k) == c) return k;
    return -1;
}

void ui_write_start(struct ui_write *w, const char *t)
{
    size_t n = 0;
    for (; *t && n < UI_WRITE_MOST; t++) { const int k = sym_of(*t); if (k >= 0 && (k != BLANK || (n && w->t[n - 1] != ' '))) w->t[n++] = sym(k); }
    while (n && w->t[n - 1] == ' ') n--;
    w->t[n] = 0; w->at = n ? UI_WRITE_END : 'M' - 'A';               /* nothing yet: the middle of the alphabet */
}
int ui_write_turn(struct ui_write *w, int d, int fast)
{
    int at = w->at + (fast ? 3 * d : d);
    at = at < UI_WRITE_END ? UI_WRITE_END : at >= UI_WRITE_SYMS ? UI_WRITE_SYMS - 1 : at;
    const int moved = at != w->at; w->at = at;
    return moved;
}
int ui_write_jump(struct ui_write *w, int d)
{
    static const signed char TO[] = { UI_WRITE_END, 0, 'N' - 'A', 26, BLANK };
    const int n = (int)sizeof TO; int i;
    if (d > 0) { for (i = 0; i < n && TO[i] <= w->at; i++) { } } else for (i = n - 1; i >= 0 && TO[i] >= w->at; i--) { }
    if (i < 0 || i >= n) return 0;
    w->at = TO[i];
    return 1;
}
int ui_write_push(struct ui_write *w)
{
    const size_t n = strlen(w->t);
    if (w->at < 0) return 1;
    if (n >= UI_WRITE_MOST) return -1;
    if (sym(w->at) == ' ' && (!n || w->t[n - 1] == ' ')) return 0;   /* none in front, never two */
    w->t[n] = sym(w->at); w->t[n + 1] = 0;
    return 0;
}
int ui_write_back(struct ui_write *w)
{
    const size_t n = strlen(w->t);
    if (!n) return 0;
    w->at = sym_of(w->t[n - 1]);                 /* where the knob was */
    w->t[n - 1] = 0;
    return 1;
}
const char *ui_write_name(const struct ui_write *w)
{
    static char t[UI_WRITE_MOST + 1]; size_t n = strlen(w->t);
    memcpy(t, w->t, n + 1);
    while (n && t[n - 1] == ' ') t[--n] = 0;
    return t;
}

/* letter k in the middle of a box w x h; the space is the sign one knows from a keyboard */
static void letter(const ui_surface *s, int x, int y, int w, int h, const ui_font *f, int k, uint16_t c, uint16_t bg)
{
    const char t[2] = { sym(k), 0 };
    if (k != BLANK) { ui_text(s, x + (w - ui_text_w(f, t)) / 2, y + (h - f->cap) / 2, f, t, c, bg); return; }
    const int a = w > 20 ? 5 : w > 14 ? 3 : 1, b = y + (h + f->cap) / 2 - 2;
    ui_fill(s, x + a, b, w - 2 * a, 2, c); ui_fill(s, x + a, b - 5, 2, 6, c); ui_fill(s, x + w - a - 2, b - 5, 2, 6, c);
}
int ui_write_draw(const ui_surface *s, int x, int y, int w, const struct ui_write *in, const char *end, int can)
{
    const int big = w > 500, side = big ? 96 : 60, kw = (w - side - 8) / 26, kh = big ? 40 : 26, up = big ? 48 : 34, n = (int)strlen(in->t);
    const ui_font *f = big ? &UI_M : &UI_S, *g = big ? &UI_L : &UI_M; const int kx = x + side + 8, ky = y + up + 12;
    /* the name, and the letter under the knob where it will go: one place to look at */
    ui_ring(s, x, y, w, up, UI_LINE, UI_BLACK);
    int nx = x + 12; const int ty = y + (up - UI_L.cap) / 2;
    if (n) nx = ui_text(s, nx, ty, &UI_L, in->t, UI_WHITE, UI_BLACK);
    if (n && in->t[n - 1] == ' ') nx += 8;       /* a blank at the end is seen */
    if (in->at < 0) ui_fill(s, nx + 3, ty, 3, UI_L.cap, UI_AMBER);
    else if (n < UI_WRITE_MOST) { const char t[2] = { sym(in->at), 0 }; const int bw = in->at == BLANK ? 22 : ui_text_w(&UI_L, t) + 8; ui_block(s, nx + 2, y + 4, bw, up - 8, UI_AMBER, UI_BLACK); letter(s, nx + 2, y + 4, bw, up - 8, &UI_L, in->at, UI_BLACK, UI_AMBER); }
    if (n) { char t[12]; snprintf(t, sizeof t, "%d of %d", n, UI_WRITE_MOST); ui_text_right(s, x + w - 10, y + (up - UI_S.cap) / 2, &UI_S, t, n < UI_WRITE_MOST ? UI_GREY : UI_AMBER, UI_BLACK); }
    /* the button, as high as both rows, then A .. Z, and below them the figures and signs */
    const int on = in->at < 0, bh = 2 * kh + 4; const ui_font *b = big ? &UI_M : &UI_B;
    if (on) ui_block(s, x, ky, side, bh, can ? UI_SELECT : UI_GREY, UI_BLACK); else ui_ring(s, x, ky, side, bh, can ? UI_GREY : UI_LINE, UI_BLACK);
    ui_text(s, x + (side - ui_text_w(b, end)) / 2, ky + (bh - b->cap) / 2, b, end, on ? UI_BLACK : can ? UI_WHITE : UI_LINE, on ? can ? UI_SELECT : UI_GREY : UI_BLACK);
    for (int i = 0; i <= UI_WRITE_SYMS; i++) {                       /* the one under the knob is larger than its place: last, over its neighbours */
        const int last = i == UI_WRITE_SYMS, k = last ? in->at : i, lx = kx + (k < 26 ? k : k - 26) * kw, ly = ky + (k < 26 ? 0 : kh + 4), more = big ? 4 : 6;
        if (last && k >= 0) { const int bx = lx - more + kw + 2 * more > x + w ? x + w - kw - 2 * more : lx - more; ui_block(s, bx, ly, kw + 2 * more, kh, UI_SELECT, UI_BLACK); letter(s, bx, ly, kw + 2 * more, kh, g, k, UI_BLACK, UI_SELECT); }
        else if (!last && k != in->at) letter(s, lx, ly, kw, kh, f, k, UI_WHITE, UI_BLACK);
    }
    return ky + bh;
}
