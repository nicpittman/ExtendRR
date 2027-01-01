/* stockui.c -- ExtendRR platform: what the player itself has on the screen (see stockui.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * rr108.h (MSG_*, UI_CTRL) has where each word comes from. All of it is read from the player's
 * code; *unconfirmed* on a unit. The words are only trusted while the player's functions that read
 * them are the known ones; if not, the answer is "cannot tell" and the caller stays off the screen.
 */
#include <stdint.h>
#include <string.h>
#include "../abi/rr108.h"
#include "../core/xrr.h"
#include "peek.h"
#include "stockui.h"

static int is(uint32_t a, uint32_t w) { uint32_t v; return !rrp_peek_word(a, &v) && v == w; }
static int known(void)
{
    static volatile int k;                 /* 1 yes, -1 no; the player's code never changes while it runs */
    if (!k) k = is(A_MSG_STATUS + 8, MSG_STATUS_W2) && is(A_MSG_STATUS + 16, MSG_STATUS_W4) && is(A_MSG_STATUS_LIT, CMN_SYSTEM_INFO)
             && is(A_MSG_BROWSE, MSG_BROWSE_W0) && is(A_MSG_BROWSE + 4, MSG_BROWSE_W1)
             && is(A_MSG_DECK, MSG_DECK_W0) && is(A_MSG_DECK + 4, MSG_DECK_W1) && is(A_MSG_DECK + 8, MSG_DECK_W2) ? 1 : -1;
    return k > 0;
}
/* A number no message has still means that something is up, so it is passed on as it is. */
static int number(uint32_t v) { return v > 0x7fffffffu ? 0x7fffffff : (int)v; }

int rrp_stock_message(void)
{
    uint32_t a, b;
    if (!known() || rrp_peek_word(MSG_STATUS, &a) || rrp_peek_word(MSG_BROWSE, &b)) return -1;
    return a ? number(a) : (int)(b & 0xffffu);
}
int rrp_stock_line(void)
{
    uint32_t a;
    return !known() || rrp_peek_word(MSG_STATUS, &a) ? -1 : number(a);
}
int rrp_stock_box(void)
{
    uint32_t b;
    return !known() || rrp_peek_word(MSG_BROWSE, &b) ? -1 : (int)(b & 0xffffu);
}
int rrp_stock_deck_message(int deck)
{
    uint32_t v;
    if ((unsigned)deck >= 2 || !known() || rrp_peek_word(MSG_DECK(deck), &v)) return -1;
    return number(v);
}
int rrp_stock_play_screen(void)
{
    uint32_t e[2][UI_CTRL_N / 4], menu;    /* the first two entries */
    if (!is(UI_WINDOW + 16, UI_CTRL) || rrp_peek(UI_CTRL, e, sizeof e) || e[0][0] != 0 || e[1][0] != 1 || rrp_peek_word(UI_MENU_SHOWN, &menu)) return -1;
    return e[0][UI_CTRL_SHOWN / 4] == 1 && !menu;
}
int rrp_stock_active_deck(void)
{
    uint32_t v;
    if (!is(A_ACTIVE_DECK, ACTIVE_DECK_W0) || !is(A_ACTIVE_DECK + 4, ACTIVE_DECK_W1) || !is(A_ACTIVE_DECK + 8, ACTIVE_DECK_W2) || rrp_peek_word(ACTIVE_DECK, &v)) return -1;
    return v == 1 || v == 2 ? (int)v - 1 : -1;
}
/* ---- which of its screens, and home ---- */
static int same(uint32_t a, const uint32_t *w, unsigned bytes)
{
    uint32_t v[12];
    return bytes <= sizeof v && !rrp_peek(a, v, bytes) && !memcmp(v, w, bytes);
}
int rrp_stock_screen(void)
{
    static const uint32_t CODE[] = UI_MODE_CODE;
    static volatile int ok;
    uint32_t v;
    if (!ok) ok = same(A_UI_MODE, CODE, sizeof CODE) ? 1 : -1;
    return ok < 0 || rrp_peek_word(UI_BROWSE, &v) || v < UIB_MODE_PLAY || v > UIB_MODE_SERVICE ? -1 : (int)v;
}
int rrp_stock_menu(void) { uint32_t v; return rrp_stock_screen() > 0 && !rrp_peek_word(UI_BROWSE + UIB_MENU, &v) && v != 0; }
int rrp_stock_records(void)
{
    static const uint32_t C[][3] = { REC_CODE };
    static volatile int ok;
    uint32_t me, mo, w, vt, on;
    if (!ok) { int k = 1; for (unsigned i = 0; i < sizeof C / sizeof *C; i++) k &= is(C[i][0], C[i][1]) && is(C[i][0] + 4, C[i][2]); ok = k ? 1 : -1; }
    if (ok < 0 || rrp_peek_word(A_ME_SINGLETON, &me) || !me || rrp_peek_word(me + ME_MASTER, &mo) || !mo || rrp_peek_word(mo + MO_WAVWRITER, &w) || !w) return -1;
    return rrp_peek_word(w, &vt) || vt != WAVW_VPTR || rrp_peek_word(w + WAVW_ON, &on) ? -1 : (on & 0xffu) != 0;
}
int rrp_stock_back_dead(void)
{
    static const uint32_t C[][2] = UIB_BACK_CODE;
    static volatile int ok;
    uint32_t v;
    const int at = rrp_stock_screen();
    if (!ok) { int k = 1; for (unsigned i = 0; i < sizeof C / sizeof *C; i++) k &= is(C[i][0], C[i][1]); ok = k ? 1 : -1; }
    if (ok < 0 || at < 0) return -1;
    if ((at != (int)UIB_MODE_LIST && at != (int)UIB_MODE_TAGS && at != (int)UIB_MODE_UTILITY) || rrp_stock_menu()) return 0;
    if (at == (int)UIB_MODE_UTILITY) return rrp_peek_word(UI_BROWSE + UIB_ACTIVE_LIST, &v) ? -1 : v != 1;
    if (rrp_peek_word(UI_BROWSE + UIB_DEPTH_LIST, &v)) return -1;
    v = at == (int)UIB_MODE_LIST ? v & 0xffffu : v >> 16;
    return v == 0 || v == 0xffffu;
}
int rrp_stock_home(void)
{
    typedef int (*fn_set)(int number, uint32_t bits);
    static const uint32_t TASK[] = UI_TASK_HOME_CODE, SET[] = SET_FLG_CODE;
    static volatile int ok;
    uint32_t number;
    int at = rrp_stock_screen();
    if (at == (int)UIB_MODE_PLAY) return 0;
    if (at < 0 || at >= (int)UIB_MODE_SERVICE) return -1;
    if (!ok) ok = same(A_UI_TASK_HOME, TASK, sizeof TASK) && same(A_SET_FLG, SET, sizeof SET) ? 1 : -1;
    if (ok < 0 || rrp_peek_word(FLG_UI_EVENT, &number) || number < 1 || number > 32) return -1;
    return CALL(fn_set, A_SET_FLG)((int)number, UI_FLG_HOME) ? -1 : 1;
}

const char *rrp_stock_elsewhere(void) { return rrp_stock_elsewhere_but(NULL); }
const char *rrp_stock_elsewhere_but(int (*told)(int box, int msg))
{
    uint32_t ui[10];                                              /* uiBrowse +0 .. +0x24 */
    int m = rrp_stock_line(), b = rrp_stock_box(), play = rrp_stock_play_screen();
    if (m < 0 || b < 0) return "the player's messages cannot be read";
    if ((m && !(told && told(0, m))) || (b && !(told && told(1, b)))) return "the player shows a message";
    if (play != 1) return play < 0 ? "the player's screen table cannot be read" : "another screen or the menu is up";
    if (rrp_peek(UI_BROWSE, ui, sizeof ui)) return "uiBrowse cannot be read";
    if (ui[0] == UIB_MODE_LIST) return "a browse list is up";
    if (ui[0x14 / 4] || ui[0x24 / 4]) return "a menu or track details are up";
    return NULL;
}
