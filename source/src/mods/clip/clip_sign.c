/* clip_sign.c -- ExtendRR: the line that says Rickroll is armed, as long as it is.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On the menu's plane, where each screen has nothing to read, as Radio's line (radio_card.c), and before that one. The menu's
 * thread asks for it with every tick (xrr_menu_sign) and draws it; while nothing is armed that is one look at one word.
 */
#include <string.h>
#include "../../platform/stockui.h"
#include "../../ui/ui.h"
#include "../../ask/view.h"
#include "../../ask/menu.h"
#include "clip_int.h"
#include "../../core/xrr.h"

#define LOOK_MS 100                       /* where it belongs is asked so often */
#define FOOT_MS 3000                      /* the foot of CDJ View taken for so long: this goes before the clocks there */
#define MAX_W 640
#define MAX_H 20
long xrr_now_ms(void);
XRR_MAY_LACK(xrr_cdjview_quick_open);
static uint16_t g_px[MAX_W * MAX_H];
static int g_say;                         /* ROLL_SAYS_ */

static void line(int w, int h)
{
    static const char *const LONG[] = { "", "", "", "not armed: the clip cannot be used, see the log" };
    static const char *const SHORT[] = { "", "", "", "not armed, see the log" };
    static const uint16_t LAMP[] = { UI_GREY, UI_GREY, UI_AMBER, UI_RED };
    const ui_surface s = { g_px, w, h };
    const char *t = w > 400 ? LONG[g_say] : SHORT[g_say];
    int y = (h - UI_S.cap + 1) / 2, x = ui_text_w(&UI_S, "RICKROLL") + 2 * 6;
    ui_fill(&s, 0, 0, w, h, UI_BLACK);
    ui_fill(&s, 0, 0, x, h, LAMP[g_say]);
    ui_text(&s, 6, y, &UI_S, "RICKROLL", UI_BLACK, LAMP[g_say]);
    ui_text_fit(&s, x + UI_GAP, y, w - x - UI_GAP - 6, &UI_S, t, UI_WHITE, UI_BLACK);
}
static void draw_stock(void) { line(536, 18); }
static void draw_cdj(void)   { line(260, 20); }
static void draw_vj(void)    { line(MAX_W, MAX_H); }
static const rrp_view STOCK = { 536, 18, 132, 142, 255, g_px, draw_stock, "rickroll sign", 1 };
static const rrp_view CDJ   = { 260, 20, 386, 459, 255, g_px, draw_cdj, "rickroll sign", 1 };
static const rrp_view VJ    = { MAX_W, MAX_H, (800 - MAX_W) / 2, 4, 255, g_px, draw_vj, "rickroll sign", 1 };

static const rrp_view *place(long now)
{
    static long free_at;
    int mode = 0;
    if (xrr_page_open()) return NULL;
    if (xrr_cdjview_shows_any()) {
        if (xrr_cdjview_info(&mode) >= 0 && mode == 3) return &VJ;
        if (xrr_cdjview_foot_free()) free_at = now;
        return now - free_at < LOOK_MS || (now - free_at > FOOT_MS && !(xrr_cdjview_quick_open && xrr_cdjview_quick_open())) ? &CDJ : NULL;
    }
    return rrp_stock_play_screen() == 1 && !rrp_stock_elsewhere() && !rrp_stock_deck_message(0) && !rrp_stock_deck_message(1) ? &STOCK : NULL;
}
const rrp_view *xrr_menu_sign(int *changed)
{
    static const rrp_view *at; static long looked;
    int say = clip_roll_says();
    if (say != ROLL_SAYS_NO) say = ROLL_SAYS_NOTHING;      /* armed, or nearly: only the menu says so, a line would give it away */
    *changed = 0;
    if (!say) { at = NULL; looked = 0; return NULL; }
    long now = xrr_now_ms();
    if (now - looked >= LOOK_MS) { looked = now; at = place(now); }
    if (say != g_say) { g_say = say; *changed = 1; }
    return at;
}
