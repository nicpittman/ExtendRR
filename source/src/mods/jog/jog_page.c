/* jog_page.c -- ExtendRR: MODS menu > Decks > Jog adjust > CUSTOM: one value, from shorter to longer.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of ask/page.h, in the Professional letters whatever menu_style says. Made to be tried with the page open:
 *   TURN   one step, and it counts at once: throw the wheel and hear it
 *   PUSH   MEDIUM, the player's own feel, to compare; again: back to the value
 *   BACK   leaves; everything stays as it is shown
 * Top right, always as it is now: whether VINYL is on, on both decks or on which; without it there is nothing to hear.
 * It shows what counts (jogadjust.c) and keeps nothing of its own but the value to come back to.
 */
#include "../../core/xrr.h"
#include "../../ask/page.h"
#include "jog.h"

static const signed char AT[3] = { JOG_LOW, JOG_MEDIUM, JOG_HIGH };
static const char *const NAME[4] = { "LOW", "MEDIUM", "HIGH", "CUSTOM" };
static int g_mine;                               /* the value before MEDIUM, 0 = none. It outlives the page */
static int g_shown;
static int state(void) { return xrr_jog_adjust() * 16 + (xrr_jog_vinyl(0) + 1) * 4 + xrr_jog_vinyl(1) + 1; }

static int choice(int x) { for (int k = 0; k < 3; k++) if (AT[k] == x) return k; return 3; }
int xrr_jog_choice(void) { return xrr_jog_ok() ? choice(xrr_jog_adjust()) : -2; }
int xrr_jog_adjust_set(int x)
{
    char s[8]; int k = choice(x);
    static const char *const WORD[3] = { "low", "medium", "high" };
    if (!xrr_jog_ok() || x < -JOG_MOST || x > JOG_MOST) return -1;
    if (k < 3) snprintf(s, sizeof s, "%s", WORD[k]); else snprintf(s, sizeof s, "%d", x);
    return xrr_cfg_set("jog_adjust", s) == 0 && xrr_jog_adjust_read() == x ? 0 : -1;
}
static const char *number(int x, char o[8]) { snprintf(o, 8, x > 0 ? "+%d" : "%d", x); return o; }
const char *xrr_jog_text(int k)
{
    static char t[16]; char n[8];
    if (k < 0 && (k = xrr_jog_choice()) == 3) { snprintf(t, sizeof t, "CUSTOM %s", number(xrr_jog_adjust(), n)); return t; }
    return k >= 0 && k < 4 ? NAME[k] : "";
}

/* ---------------------------------- draw --------------------------------- */
/* VINYL of both decks in one line, or a line each when they differ */
static void vinyl(const page_pen *p, int right, int y)
{
    int v[2] = { xrr_jog_vinyl(0), xrr_jog_vinyl(1) }, two = v[0] != v[1]; char t[48];
    for (int d = 0; d <= two; d++, y += p->cap(PEN_SMALL) + 8) {
        if (v[d] < 0) continue;
        snprintf(t, sizeof t, "%s%s", !two ? "" : d ? "Deck 2 " : "Deck 1 ", v[d] ? "VINYL ON" : "VINYL OFF: no effect now");
        p->text(right - p->text_w(PEN_SMALL, t), y, PEN_SMALL, t, p->c[v[d] ? PC_ON : PC_WARN], p->c[PC_BG]);
    }
}
static void draw(const page_pen *p)
{
    int x = xrr_jog_adjust(), k = choice(x), small = p->cap(PEN_SMALL), big = p->cap(PEN_VALUE), left = p->x + 28, step = (p->w - 56) / (2 * JOG_MOST), mid = left + JOG_MOST * step, y = p->y + 104, at = mid + x * step, w; char t[8];
    uint16_t bg = p->c[PC_BG], on = p->c[k == 1 ? PC_TEXT : PC_ON];
    g_shown = state();
    /* the number, its name, what it does */
    w = p->text_w(PEN_VALUE, "+8") + 14; number(x, t);
    p->fill(p->x, p->y, w, big + 8, on);
    p->text(p->x + (w - p->text_w(PEN_VALUE, t)) / 2, p->y + 4, PEN_VALUE, t, bg, on);
    p->text(p->x + w + 9, p->y + 4, PEN_VALUE, NAME[k], p->c[PC_TEXT], bg);
    vinyl(p, p->x + p->w, p->y + 4 + big - small);
    /* the scale: MEDIUM to the value filled, a mark on it */
    for (int i = -JOG_MOST; i <= JOG_MOST; i++) { int h = choice(i) < 3 ? 13 : 7; p->fill(mid + i * step, y - h, 1, 2 * h + 1, p->c[choice(i) < 3 ? PC_DIM : PC_LINE]); }
    p->fill(left, y - 1, 2 * JOG_MOST * step + 1, 3, p->c[PC_LINE]);
    if (x) p->fill(x < 0 ? at : mid, y - 2, x < 0 ? mid - at : at - mid, 5, on);
    p->fill(at - 6, y - 14, 13, 29, bg); p->fill(at - 4, y - 10, 9, 21, on);
    for (int i = 0; i < 3; i++) p->chip(mid + AT[i] * step - p->chip_w(NAME[i]) / 2, y - 24 - p->chip_h, NAME[i], i == k ? PEN_NOW : PEN_PLAIN);
    p->text(left, y + 22, PEN_SMALL, "shorter", p->c[PC_DIM], bg);
    p->text(left + 2 * JOG_MOST * step - p->text_w(PEN_SMALL, "longer"), y + 22, PEN_SMALL, "longer", p->c[PC_DIM], bg);
    /* in words. How much shorter or longer: only when it has been measured on a real wheel */
    const char *say = !x ? "Stock" : x < 0 ? "Throws and backspins end sooner" : "Throws and backspins last longer";
    p->text(p->x + (p->w - p->text_w(PEN_TEXT, say)) / 2, y + 62, PEN_TEXT, say, p->c[PC_TEXT], bg);
    p->text(p->x, p->y + p->h - 2 * small - 13, PEN_SMALL, !xrr_jog_vinyl(0) && !xrr_jog_vinyl(1) ? "Switch VINYL on, then throw the jog wheel to test it." : "Throw the jog wheel now to test it.", p->c[PC_DIM], bg);
    p->text(p->x, p->y + p->h - small - 3, PEN_SMALL, "Scratching and nudging do not change.", p->c[PC_DIM], bg);
}

/* ---------------------------------- keys --------------------------------- */
static int page_turn(int d, int fast) { (void)fast; return xrr_jog_adjust_set(xrr_jog_adjust() + d) == 0; }      /* it stops at the ends */
static int page_push(void)
{
    int x = xrr_jog_adjust();
    if (!x) return g_mine && xrr_jog_adjust_set(g_mine) == 0;
    if (xrr_jog_adjust_set(0) != 0) return 0;
    g_mine = x;
    return 1;
}
static int page_tick(long now) { (void)now; return state() != g_shown; }      /* VINYL, All mods, or ExtendRR.txt */
static void page_close(void) { xrr_log("JOG_PAGE left at %d", xrr_jog_adjust()); }
static void page_keys(const char *w[3])
{
    static char back[8];
    w[0] = "adjust"; w[1] = xrr_jog_adjust() ? "compare" : g_mine ? number(g_mine, back) : NULL; w[2] = "back";
}
const menu_page xrr_jog_page = { "Jog adjust", NULL, page_close, page_turn, page_push, NULL, page_tick, page_keys, draw, NULL, NULL };
