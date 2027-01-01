/* filled.c -- ExtendRR: the menu's side of a page that another file fills (page.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * To add one: its name in the table below, a PG_ and a title (look.h, settings.c), and the row that opens it (set_opens).
 */
#include <stddef.h>
#include "../../ui/ui.h"
#include <stdio.h>
#include "../../ask/look.h"
#include "filled.h"
#include "../../ask/tree.h"
#include "../../core/xrr.h"
#include "../../ask/rows.h"

extern const menu_under xrr_eq_under __attribute__((weak));     /* mixer/eq_page.c */
extern const menu_under xrr_keep_under __attribute__((weak));   /* keep/keep_page.c */
extern const menu_page xrr_eqstyle_page __attribute__((weak));  /* mixer/eq_style.c */
extern const menu_page xrr_jog_page __attribute__((weak));      /* jog/jog_page.c */
extern const menu_page xrr_setups_page __attribute__((weak));   /* setups/setups_page.c */
extern const menu_page xrr_samples_page __attribute__((weak));  /* samples/smp_page.c */
extern const menu_page xrr_look_page __attribute__((weak));     /* lookinside/li_page.c */
extern const menu_page xrr_files_page __attribute__((weak));    /* lookinside/li_page.c, once more */
extern const menu_page xrr_term_page __attribute__((weak));     /* terminal/term_page.c */
XRR_MAY_LACK(xrr_term_there);
extern const menu_page xrr_tests_page __attribute__((weak));    /* tests/tests_page.c */
extern const menu_page xrr_live_page __attribute__((weak));     /* tests/tests_live.c */
XRR_MAY_LACK(ts_live_there);
extern const menu_page xrr_pre_page __attribute__((weak));      /* preflight/pre_page.c */
extern const menu_page xrr_tm_page __attribute__((weak));       /* trackmem/tm_page.c */
extern const menu_page xrr_credits_page __attribute__((weak));  /* credits.c */
extern const menu_page xrr_guide_page __attribute__((weak));    /* guide/guide_page.c */
extern const menu_page xrr_buttons_page __attribute__((weak));  /* buttons.c */
extern const menu_page xrr_monitor_page __attribute__((weak));  /* monitor/mon_page.c */
XRR_MAY_LACK(xrr_monitor_there);
extern const menu_page xrr_movies_page __attribute__((weak));   /* movies/movies_page.c */
const menu_page *filled(int page)
{
    return page == PG_EQSTYLE ? &xrr_eqstyle_page : page == PG_JOG ? &xrr_jog_page : page == PG_SAMPLES ? &xrr_samples_page : page == PG_LOOK ? &xrr_look_page : page == PG_FILES ? &xrr_files_page : page == PG_TERM && xrr_term_there && xrr_term_there() ? &xrr_term_page : page == PG_TESTS ? &xrr_tests_page
         : page == PG_LIVE && ts_live_there && ts_live_there() ? &xrr_live_page : page == PG_CREDITS ? &xrr_credits_page : page == PG_GUIDE ? &xrr_guide_page
         : page == PG_PRE ? &xrr_pre_page
         : page == PG_TRACK ? &xrr_tm_page : page == PG_MONITOR && xrr_monitor_there && xrr_monitor_there() ? &xrr_monitor_page : page == PG_MOVIES ? &xrr_movies_page : page == PG_PROFILES ? &xrr_setups_page : page == PG_BUTTONS ? &xrr_buttons_page : NULL;
}
static const menu_under *under(int page) { return page == PG_EQ ? &xrr_eq_under : page == PG_RESCUE ? &xrr_keep_under : NULL; }
int filled_under(int page) { return under(page) != NULL; }

#define TICK_MS 40
static const menu_page *g_on;
static const menu_under *g_under;
static volatile int g_deck;

void filled_show(int page)
{
    const menu_page *p = page < 0 ? NULL : filled(page);
    g_under = page < 0 ? NULL : under(page);
    if (p == g_on) return;
    g_deck = 0;
    if (g_on && g_on->close) g_on->close();
    g_on = p;
    if (p && p->open) p->open();
    g_deck = p && p->deck;
}
int  filled_wants_deck(void) { return g_deck; }
void filled_deck(int shift) { if (g_on && g_on->deck) g_on->deck(shift); }
int  filled_push(void) { return g_on ? g_on->push() : 0; }
int  filled_back(void) { return g_on && g_on->back && g_on->back(); }
void filled_turn(int d, int shift)
{
    int one = d > 0 ? 1 : -1;                    /* the player counts a quick turn as 10 or 20 */
    if (!g_on || !d) return;
    if (shift && g_on->shift_turn) g_on->shift_turn(one); else g_on->turn(one, d != one);
}
const char *filled_row(void) { return g_on && g_on->row ? g_on->row() : ""; }
int filled_tick(long now)
{
    static long last;
    if ((!g_under && (!g_on || !g_on->tick)) || now - last < TICK_MS) return 0;
    last = now;
    return g_under ? g_under->tick(now) : g_on->tick(now);
}

int  filled_whole(int page) { const menu_page *p = filled(page); return p && p->whole; }
void filled_whole_draw(uint16_t *px) { if (g_on && g_on->whole) g_on->whole(px); }
void filled_whole_new(void) { if (g_on && g_on->whole_new) g_on->whole_new(); }

/* ---------------------------------- pen ---------------------------------- */
#define CHIP_H   22
#define CHIP_PAD 4
#define CHIP     UI_RGB(26, 30, 38)
static ui_surface S;
static int g_big;                                /* over the whole screen: the next size of letters */
static const ui_font *font(int size) { return size == PEN_SMALL ? g_big ? &UI_R : &UI_S : size == PEN_TEXT ? g_big ? &UI_M : &UI_R : g_big ? &UI_L : &UI_B; }
static void p_fill(int x, int y, int w, int h, uint16_t c) { ui_fill(&S, x, y, w, h, c); }
static int  p_text(int x, int y, int size, const char *t, uint16_t fg, uint16_t bg) { return ui_text(&S, x, y, font(size), t, fg, bg); }
static int  p_text_w(int size, const char *t) { return ui_text_w(font(size), t); }
static int  p_cap(int size) { return font(size)->cap; }
static int  p_chip_w(const char *t) { return ui_text_w(font(PEN_SMALL), t) + 2 * (CHIP_PAD + 4 * g_big); }
static int  p_chip(int x, int y, const char *t, int state)
{
    int w = p_chip_w(t), h = g_big ? CHIP_H + 6 : CHIP_H; const ui_font *f = font(PEN_SMALL);
    uint16_t bg = state == PEN_NOW ? UI_SELECT : state == PEN_OFFER ? UI_AMBER : CHIP;
    ui_block(&S, x, y, w, h, bg, UI_BLACK);
    ui_text(&S, x + CHIP_PAD + 4 * g_big, y + (h - f->cap) / 2, f, t, state == PEN_PLAIN ? UI_GREY : UI_BLACK, bg);
    return x + w;
}
void filled_draw(uint16_t *px, int stride, int x, int y, int w, int h, int offer)
{
    xrr_deck_set_follow();
    page_pen p = { px, stride, x, y, w, h, 0,
                   { [PC_BG] = UI_BLACK, [PC_TEXT] = UI_WHITE, [PC_DIM] = UI_GREY, [PC_LINE] = UI_LINE, [PC_ON] = UI_GREEN, [PC_OFFER] = UI_AMBER, [PC_WARN] = UI_RED,
                     [PC_DECK1] = UI_DECK1, [PC_DECK2] = UI_DECK2 },
                   p_fill, p_text, p_text_w, p_cap, p_chip, p_chip_w, CHIP_H };
    g_big = stride > MENU_W;
    p.chip_h = g_big ? CHIP_H + 6 : CHIP_H;
    S = (ui_surface){ px, stride, y + h + 6 };
    if (g_on) g_on->draw(&p); else if (g_under) g_under->draw(&p, offer);
}
