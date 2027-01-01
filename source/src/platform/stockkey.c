/* stockkey.c -- ExtendRR platform: a page of the player's own, opened for whoever wants to go there (see stockkey.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * BrowseUiIf::InputKey writes the key's place in pushKey (UiKey_KeyPush) and raises bit 0 of the UI task's flag; the task looks at
 * all places and calls the key's function. This does the same three steps: down, held (if it is to be), up. A real press of the
 * same key at the same moment would share its place; it is one word each time, and the worst is that one of the two is not seen.
 */
#include <stdint.h>
#include <string.h>
#include "../abi/rr108.h"
#include "../core/xrr.h"
#include "peek.h"
#include "stockkey.h"
#include "stockui.h"

static int words(const uint32_t (*c)[2], unsigned n)
{
    uint32_t v;
    for (unsigned i = 0; i < n; i++) if (rrp_peek_word(c[i][0], &v) || v != c[i][1]) { xrr_log("STOCKKEY_REFUSED the word at 0x%lx is not stock", (unsigned long)c[i][0]); return 0; }
    return 1;
}
#define KNOWN(list) static const uint32_t C[][2] = list; static volatile int ok; if (!ok) ok = words(C, sizeof C / sizeof *C) ? 1 : -1; return ok > 0
static int press_known(void) { KNOWN(SK_PRESS_CODE); }
static int menu_known(void)  { KNOWN(SK_MENU_CODE); }
static int knob_known(void)  { KNOWN(SK_KNOB_CODE); }
static int grid_known(void)  { KNOWN(SK_GRID_CODE); }

int rrp_stock_grid(void) { uint32_t v; return !grid_known() || rrp_peek_word(GRID_ADJUST_ON, &v) ? -1 : v != 0; }

static int turn_known(void)  { KNOWN(SK_TURN_CODE); }
int rrp_stock_grid_ready(void) { return press_known() && knob_known() && grid_known() && turn_known(); }
int rrp_stock_grid_by(int deck, int ms)
{
    typedef int (*fn_turn)(int by);
    typedef int (*fn_set)(int number, uint32_t bits);
    uint32_t number; int half = ms / 2, one = ms - 2 * half;
    if (!ms || ms > 999 || ms < -999 || !rrp_stock_grid_ready() || rrp_stock_grid() != 1 || rrp_stock_screen() != (int)UIB_MODE_PLAY || rrp_stock_menu() || rrp_stock_active_deck() != deck
        || rrp_peek_word(FLG_UI_EVENT, &number) || number < 1 || number > 32) return -1;
    if (half) CALL(fn_turn, A_UIKEY_ROTATE)(half);                /* a fast turn, more than two steps, counts twice there */
    if (half && half >= -2 && half <= 2) CALL(fn_turn, A_UIKEY_ROTATE)(half);
    if (one) CALL(fn_turn, A_UIKEY_ROTATE)(one);
    return CALL(fn_set, A_SET_FLG)((int)number, SK_FLG_TURN) ? -1 : 0;
}

int rrp_stock_can_open(int what)
{
    typedef int (*fn_able)(void);
    int at = rrp_stock_screen();
    if (at < 0 || what < 0 || what >= RRP_OPEN_N || !press_known() || (what == RRP_OPEN_UTILITY && !menu_known()) || (what == RRP_OPEN_GRID && (!knob_known() || !grid_known()))) return -1;
    if (at >= (int)UIB_MODE_SERVICE) return 0;
    if (what == RRP_OPEN_UTILITY) return at < 6;                    /* 6 .. 9 are its pages */
    if (what == RRP_OPEN_LIST) return at != 2;                      /* from there BROWSE goes back */
    return at == (int)UIB_MODE_PLAY && !rrp_stock_menu() && !rrp_stock_grid() && CALL(fn_able, A_GRID_ABLE)() != 0;
}
static int press(int what)
{
    typedef int (*fn_push)(int kind, int down, int held, int turned, int shift);
    typedef int (*fn_set)(int number, uint32_t bits);
    static const uint8_t KIND[RRP_OPEN_N] = { SK_MENU, SK_BROWSE, SK_KNOB };
    uint32_t number;
    if (rrp_peek_word(FLG_UI_EVENT, &number) || number < 1 || number > 32) return -1;
    CALL(fn_push, A_UIKEY_PUSH)(KIND[what], 1, 0, 0, 0);
    if (what != RRP_OPEN_LIST) CALL(fn_push, A_UIKEY_PUSH)(KIND[what], 0, 1, 0, 0);
    CALL(fn_push, A_UIKEY_PUSH)(KIND[what], 0, 0, 0, 0);
    return CALL(fn_set, A_SET_FLG)((int)number, SK_FLG_KEY) ? -1 : 0;
}
int rrp_stock_open(int what) { return rrp_stock_can_open(what) == 1 ? press(what) : -1; }
int rrp_stock_grid_off(void)
{
    return !press_known() || !knob_known() || rrp_stock_grid() != 1 || rrp_stock_screen() != (int)UIB_MODE_PLAY || rrp_stock_menu() ? -1 : press(RRP_OPEN_GRID);
}
