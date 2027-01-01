/* fx_sign.c -- ExtendRR: the line that says an effect is on while the FX page is closed, where the screen has no word of it. And for four
 * seconds what is in the bank that a held COLOR FX button has chosen: its lamp says the number only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * VJ View shows no Beat FX at all, and no screen shows a COLOR FX that the full page switched on. A line on the menu's plane, in the places
 * of Radio's (radio_card.c) and before it. The page's thread says what (fx_sign_say), the menu's thread asks with every tick
 * (xrr_fxpage_sign): with nothing to say that is one look at one word.
 */
#include "../../core/xrr.h"
#include "../../platform/stockui.h"
#include "../../ask/view.h"
#include "../colorfx/colorfx.h"
#include "../../ask/live.h"
#include "../../ask/menu.h"
#include "fx_draw.h"

#define MAX_W 640
#define MAX_H 20
#define BANK_MS 4000
#define FOOT_MS 3000                      /* the foot of CDJ View taken for so long: this goes before the clocks there */
XRR_MAY_LACK(xrr_cdjview_quick_open);
static uint16_t g_px[MAX_W * MAX_H];
static int g_at;                          /* 1 + place in V, 0 = nothing to say */
static unsigned g_new;                    /* goes on with every word that changes */

static void line(int w, int h)
{
    static const char *const CH[FXC_N] = { [FXC_DECK1] = "DECK 1", [FXC_DECK2] = "DECK 2", [FXC_MIC] = "MIC", [FXC_AUX] = "AUX", [FXC_MASTER] = "MASTER" };
    const ui_surface s = { g_px, w, h }; struct fx_show v; char t[96], n[24]; const char *lamp = "FX ON", *name; char many[8]; int count;
    fxd_now(&v); name = fxd_name(&v, n, sizeof n); count = fxd_count(&v);
    if (count > 1) { snprintf(many, sizeof many, "%d ON", count); lamp = many; }
    const char *ch = v.ch >= 0 && v.ch < FXC_N && CH[v.ch] ? CH[v.ch] : "";
    if (!v.on) { lamp = "COLOR FX"; snprintf(t, sizeof t, "%s is on", v.color); }
    else snprintf(t, sizeof t, "%s%s%s, %d %%%s%s", name && name[0] ? name : "Beat FX", ch[0] ? ", " : "", ch, v.level, v.color[0] ? " and COLOR FX " : "", v.color);
    int y = (h - UI_S.cap + 1) / 2, x = ui_text_w(&UI_S, lamp) + 2 * 6, end = w - 6;
    ui_fill(&s, 0, 0, w, h, UI_BLACK); ui_fill(&s, 0, 0, x, h, UI_GREEN); ui_text(&s, 6, y, &UI_S, lamp, UI_BLACK, UI_GREEN);
    if (w > 400 && v.track[0]) end = ui_text_right(&s, end, y, &UI_S, v.track, UI_GREY, UI_BLACK) - 12;
    if (w > 600 || (w > 400 && !v.track[0])) end = ui_text_right(&s, end, y, &UI_S, "FX ON/OFF: off", UI_GREY, UI_BLACK) - 12;
    ui_text_fit(&s, x + UI_GAP, y, end - x - UI_GAP, &UI_S, t, UI_WHITE, UI_BLACK);
}
/* COLOR FX BANK 3: what the four play, in the order of the buttons. Over the player's screen there is no room for the buttons' names */
static void bank(int w, int h)
{
    const ui_surface s = { g_px, w, h }; struct menu_bank b; char t[24], all[96]; int now = live_now(LV_CFX), n = live_bank(LV_CFX, now, &b);
    live_text(LV_CFX, now, all, 12); snprintf(t, sizeof t, "COLOR FX %.10s", all);
    const int y = (h - UI_S.cap + 1) / 2, x = ui_text_w(&UI_S, t) + 2 * 6; size_t l = 0;
    ui_fill(&s, 0, 0, w, h, UI_BLACK); ui_fill(&s, 0, 0, x, h, UI_SELECT); ui_text(&s, 6, y, &UI_S, t, UI_BLACK, UI_SELECT);
    for (int k = 0; k < n; k++) l += (size_t)snprintf(all + l, sizeof all - l, "%s%s", k ? ", " : "", b.at[k].fx);
    if (n) ui_text_fit(&s, x + UI_GAP, y, w - 6 - x - UI_GAP, &UI_S, all, UI_WHITE, UI_BLACK);
}
static void bank_stock(void) { bank(536, 18); }
static void bank_cdj(void)   { bank(620, 20); }
static void bank_vj(void)    { bank(MAX_W, MAX_H); }
static void draw_stock(void) { line(536, 18); }
static void draw_cdj(void)   { line(260, 20); }
static void draw_vj(void)    { line(MAX_W, MAX_H); }
#define BANKS 3                           /* the same three places for the bank; in CDJ View all of the foot but its COLOR FX */
static const rrp_view V[2 * BANKS] = { { 536, 18, 132, 142, 255, g_px, draw_stock, "effect sign", 1 }, { 260, 20, 386, 459, 255, g_px, draw_cdj, "effect sign", 1 },
                               { MAX_W, MAX_H, (800 - MAX_W) / 2, 4, 255, g_px, draw_vj, "effect sign", 1 },
                               { 536, 18, 132, 142, 255, g_px, bank_stock, "bank sign", 1 }, { 620, 20, 176, 459, 255, g_px, bank_cdj, "bank sign", 1 },
                               { MAX_W, MAX_H, (800 - MAX_W) / 2, 4, 255, g_px, bank_vj, "bank sign", 1 } };
/* a button was held: another bank of the four is there now, and neither the page nor the menu did it. 1 = say so, with *news at the start */
static int bank_new(int page, long now, int *news)
{
    static int was = -1; static long from; int is = 0, n = 0, on = 0;
    if (xrr_cfx_info(&is, &n, &on) || !on || !n) is = -1;
    if (is != was) { *news = 1; from = was >= 0 && is >= 0 && is < XRR_CFX_MINE && !page && !xrr_page_open() ? now : 0; was = is; }
    return from && now - from < BANK_MS;
}

/* The page's thread, with every look. color = a COLOR FX of the page is on */
void fx_sign_say(int page, int on, int color, int changed)
{
    static long free_at; long now = xrr_now_ms(); int at = 0, mode = 0, says = bank_new(page, now, &changed);
    if (says && !page && !xrr_page_open()) {
        if (!xrr_cdjview_shows_any()) at = rrp_stock_play_screen() == 1 && !rrp_stock_elsewhere() && !rrp_stock_deck_message(0) && !rrp_stock_deck_message(1) ? BANKS + 1 : 0;
        else at = xrr_cdjview_info(&mode) >= 0 && mode == 3 ? BANKS + 3 : xrr_cdjview_quick_open && xrr_cdjview_quick_open() ? 0 : BANKS + 2;
    }
    if (!at && !page && (on || color) && !xrr_page_open()) {
        if (!xrr_cdjview_shows_any()) at = color && rrp_stock_play_screen() == 1 && !rrp_stock_elsewhere() && !rrp_stock_deck_message(0) && !rrp_stock_deck_message(1);
        else if (xrr_cdjview_info(&mode) >= 0 && mode == 3) at = 3;
        else if (color) { if (xrr_cdjview_foot_free()) free_at = now; at = now - free_at < 100 || (now - free_at > FOOT_MS && !(xrr_cdjview_quick_open && xrr_cdjview_quick_open())) ? 2 : 0; }
    }
    if (changed || at != g_at) __atomic_add_fetch(&g_new, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&g_at, at, __ATOMIC_RELEASE);
}
const rrp_view *xrr_fxpage_sign(int *changed)
{
    static unsigned seen; int at = __atomic_load_n(&g_at, __ATOMIC_ACQUIRE);
    if (!at) return NULL;
    unsigned n = __atomic_load_n(&g_new, __ATOMIC_ACQUIRE);
    if (n != seen) { seen = n; *changed = 1; }
    return &V[at - 1];
}
