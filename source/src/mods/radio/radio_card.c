/* radio_card.c -- ExtendRR: the line of Radio and Automix on the screen. See radio_card.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One line on the menu's plane (menu.h: xrr_note), where each screen has nothing to read: on the player's own between
 * the two waveforms, in CDJ View in the bar at the foot, in VJ View at the top. Drawn on the menu's thread, only when
 * a word changes.
 */
#include <pthread.h>
#include <string.h>
#include "../../platform/stockui.h"
#include "../../ui/ui.h"
#include "../../ask/view.h"
#include "../../ui/say.h"
#include "radio_card.h"
#include "../../core/xrr.h"
#include "../../ask/warn.h"

#define MAX_W 640
#define MAX_H 20
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static radio_card g_card;                /* g_mx */
static uint16_t g_px[MAX_W * MAX_H];     /* the menu's thread */

int radio_card_hold(const ui_surface *s, int x, int y, int h, int part)
{
    static const char SAYS[] = "HOLD: off"; int w = 2 * ui_text_w(&UI_S, SAYS), full = w * (part > 1000 ? 1000 : part) / 1000, at = x - w;
    ui_fill(s, at, y, w, h, UI_LINE); ui_fill(s, at, y, full, h, UI_AMBER);
    ui_text(s, at + 6, y + (h - UI_S.cap + 1) / 2, &UI_S, SAYS, full > w / 2 + 6 ? UI_BLACK : UI_WHITE, full > w / 2 + 6 ? UI_AMBER : UI_LINE);
    return at;
}
static void line(int w, int h, int now)
{
    const ui_surface s = { g_px, w, h };
    radio_card c;
    pthread_mutex_lock(&g_mx); c = g_card; pthread_mutex_unlock(&g_mx);
    const uint16_t lamp = c.on == 2 ? UI_AMBER : c.on ? UI_GREEN : UI_GREY;
    int y = (h - UI_S.cap + 1) / 2, x = ui_text_w(&UI_S, c.sign) + 2 * 6, end = w - 6;
    ui_fill(&s, 0, 0, w, h, UI_BLACK);
    ui_fill(&s, 0, 0, x, h, lamp);
    ui_text(&s, 6, y, &UI_S, c.sign, UI_BLACK, lamp);
    x += UI_GAP;
    if (c.hold) end = radio_card_hold(&s, w, 0, h, c.hold) - UI_GAP;
    else if (c.key[0] && w > 400) end = ui_text_right(&s, end, y, &UI_S, c.key, UI_GREY, UI_BLACK) - 16;
    if (w <= 400 && (c.hold || (c.turn && c.key[0]))) { if (!c.hold) ui_text(&s, x, y, &UI_S, c.key, UI_WHITE, UI_BLACK); return; }
    if (now && c.now[0]) {
        x = ui_text_fit(&s, x, y, w * 3 / 10, &UI_S, c.now, UI_GREY, UI_BLACK) + UI_GAP;
        ui_fill(&s, x, 3, 1, h - 6, UI_DIM); x += UI_GAP;
    }
    if (c.right[0]) end = ui_text_right(&s, end, y, &UI_S, c.right, UI_GREY, UI_BLACK) - 12;
    if (c.word[0]) x = ui_text_fit(&s, x, y, end - x, &UI_S, c.word, UI_GREY, UI_BLACK) + 5;
    const ui_font *f = c.on == 2 && ui_text_w(&UI_B, c.main) <= end - x ? &UI_B : &UI_S;          /* it waits for a hand: larger */
    x = ui_text_fit(&s, x, (h - f->cap + 1) / 2, end - x, f, c.main, UI_WHITE, UI_BLACK) + UI_GAP;
    if (c.more[0] && ui_text_w(&UI_S, c.more) <= end - x) ui_text_fit(&s, x, y, end - x, &UI_S, c.more, UI_GREY, UI_BLACK);
}
#define STOCK_W 536                      /* the player's own: the free strip between its two waveforms */
#define STOCK_H 18
#define CDJ_W   260                      /* CDJ View: in the bar at the foot, between the Beat FX and the clock */
#define CDJ_H   20
static void draw_stock(void) { line(STOCK_W, STOCK_H, 0); }
static void draw_cdj(void)   { line(CDJ_W, CDJ_H, 0); }
static void draw_vj(void)    { line(MAX_W, MAX_H, 1); }
static const rrp_view STOCK = { STOCK_W, STOCK_H, 132, 142, 255, g_px, draw_stock, "radio line", 1 };
static const rrp_view CDJ   = { CDJ_W, CDJ_H, 386, 459, 255, g_px, draw_cdj, "radio line", 1 };
static const rrp_view VJ    = { MAX_W, MAX_H, (800 - MAX_W) / 2, 4, 255, g_px, draw_vj, "radio line", 1 };

XRR_MAY_LACK(xrr_warn_notes);              /* warn.h: a warning has this line on the player's own screen */
XRR_MAY_LACK(xrr_cdjview_foot_free);       /* cdjview.h: nothing else is there now */
static const rrp_view *place(void)       /* NULL: nowhere, something else is up */
{
    int mode = 0;
    if (xrr_page_open() || (xrr_warn_notes && xrr_warn_notes())) return NULL;
    if (xrr_cdjview_shows_any()) {
        if (xrr_cdjview_info(&mode) >= 0 && mode == 3) return &VJ;
        return !xrr_cdjview_foot_free || xrr_cdjview_foot_free() ? &CDJ : NULL;
    }
    return rrp_stock_play_screen() == 1 && !rrp_stock_elsewhere() && !rrp_stock_deck_message(0) && !rrp_stock_deck_message(1) ? &STOCK : NULL;
}
int radio_card_show(const radio_card *c)
{
    static const rrp_view *at;           /* where it is */
    const rrp_view *to = c ? place() : NULL;
    if (!to) { if (at && xrr_note_mine(at)) xrr_note(NULL, 0); at = NULL; return 0; }
    pthread_mutex_lock(&g_mx);
    int changed = at != to || memcmp(&g_card, c, sizeof *c) != 0;
    g_card = *c;
    pthread_mutex_unlock(&g_mx);
    at = to;
    return xrr_note(to, changed);
}
