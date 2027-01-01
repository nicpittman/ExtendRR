/* keyrule.c -- ExtendRR: whose the keys for a screen are, and a stock page as a visit (keyrule.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player knows nothing of SHIFT for these keys (CODE, input.h), so SHIFT + MENU handed on is its MENU, with the hold for UTILITY.
 *
 * A visit begins when the key goes to the player. Its page comes a moment later (150 ms on a unit; BROWSE and a tap of MENU count on
 * the release). It is over when the plain PLAY screen has been there again for LEFT_MS: from one of its pages to the next the player
 * may pass it. What was pressed last says how: BACK, MENU, BROWSE, TAG LIST or INFO is "back", so our list or our menu opens again
 * where it was; LOAD or a push of the knob brought a song, and a source button something else: then the decks are what is wanted.
 *
 * BACK on such a page goes up a folder, or out of a list of values, and at the top it does nothing at all: the way out was another key
 * on each page. So where it does nothing, and the page was opened from our menu, it leads back there, also where the key rule does not hold.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/input.h"
#include "../../platform/stockkey.h"
#include "../../platform/stockui.h"
#include "keyrule.h"
#include "../../ask/look.h"
#include "../../ask/screens.h"

#define COME_MS 1500                             /* nothing came for so long after the last key: there is no page to leave */
#define LEFT_MS 150

#pragma weak menu_list_mods

static volatile int g_rule = 1;
static volatile int g_menu = 1, g_info = 1, g_tags = 1;          /* that screen is ours */
static int ours(const char *key) { char v[16]; return !(xrr_cfg(key, v, sizeof v) && !strcmp(v, "stock")); }
int keyrule_alone(unsigned id)
{
    if (id == RRP_KEY_MENU) return g_menu;
    if (id == RRP_KEY_INFO) return g_info;
    if (id == RRP_KEY_TAGLIST || id == RRP_KEY_TAGTRACK) return g_tags;
    return !menu_list_mods || menu_list_mods();                  /* BROWSE, USB 1, USB 2 */
}
int xrr_key_alone(unsigned id) { return xrr_screen_keys() && keyrule_alone(id); }
int xrr_screen_keys(void) { return g_rule && xrr_mods_on() && rrp_computer_mode() != 1; }
void keyrule_follow(void)
{

    static int said = -1;
    static int own = 7;
    int is = screens_extendrr() && ours("screen_keys"), now;
    g_rule = is; g_menu = ours("menu_screen"); g_info = ours("info_screen"); g_tags = ours("tag_list");
    if ((now = g_menu | g_info << 1 | g_tags << 2) != own) xrr_log("KEY_RULE on STOCK:%s%s%s%s", g_menu ? "" : " MENU", g_info ? "" : " INFO", g_tags ? "" : " TAG LIST", now == 7 ? " none" : "");
    own = now;
    if (is != said) xrr_log("KEY_RULE MENU, BROWSE, TAG LIST, INFO: alone %s, with SHIFT %s", is ? XRR_PRODUCT : "stock", is ? "stock" : XRR_PRODUCT);
    said = is;
}
int keyrule_for(unsigned id) { return id == RRP_KEY_MENU || id == RRP_KEY_BROWSE || id == RRP_KEY_TAGLIST || id == RRP_KEY_INFO; }

static volatile int g_back, g_loose;             /* BACK of ours leaves it; the rule does not hold: only that brings our menu back */
static volatile int g_from, g_seen, g_away, g_grid;              /* VISIT_; its page came; it ends at the decks; it was GRID ADJUST, which a held knob ends */
static volatile long g_asked, g_plain;

void visit_begin(int from)
{
    const int rule = xrr_screen_keys();
    if (!rule && from != VISIT_MENU) return;     /* as before the rule: nothing brings ours back */
    g_loose = !rule; g_back = 0;
    g_seen = g_away = g_grid = 0; g_plain = 0; g_asked = xrr_now_ms();
    __atomic_store_n(&g_from, from, __ATOMIC_RELEASE);
}
int visit_on(void) { return __atomic_load_n(&g_from, __ATOMIC_ACQUIRE) != VISIT_NONE; }
void visit_end(const char *why)
{
    if (__atomic_exchange_n(&g_from, VISIT_NONE, __ATOMIC_ACQ_REL) != VISIT_NONE) xrr_log("VISIT over: %s", why);
}
void visit_key(unsigned id, unsigned op)
{
    if (!g_seen) g_asked = xrr_now_ms();                         /* the key that opens it is still held, or was let go just now */
    if (op != RRP_OP_DOWN) return;
    if (keyrule_for(id) || id == RRP_KEY_BACK) g_away = 0;
    else if (id == RRP_KEY_LOAD || (id == RRP_KEY_KNOB && !g_grid) || (id >= RRP_KEY_SRC_FIRST && id <= RRP_KEY_SRC_LAST)) g_away = 1;
}
int visit_back(void)
{
    if (__atomic_load_n(&g_from, __ATOMIC_ACQUIRE) != VISIT_MENU || !g_seen || rrp_stock_box() > 0) return 0;
    if (!(rrp_stock_grid() == 1 ? !rrp_stock_grid_off() : rrp_stock_back_dead() == 1)) return 0;
    g_back = 1;
    return 1;
}
int visit_tick(long now)
{
    int from = __atomic_load_n(&g_from, __ATOMIC_ACQUIRE);
    if (from == VISIT_NONE) return VISIT_NONE;
    if (!xrr_mods_on()) { visit_end("all mods are off"); return VISIT_NONE; }
    int grid = rrp_stock_grid() == 1;
    if (grid || rrp_stock_screen() > 1 || rrp_stock_menu()) { g_seen = 1; g_plain = 0; if (grid) g_grid = 1; return VISIT_NONE; }
    if (!g_seen) { if (now - g_asked > COME_MS) visit_end("no stock page came"); return VISIT_NONE; }
    if (!g_plain) { g_plain = now ? now : 1; return VISIT_NONE; }
    if (now - g_plain < LEFT_MS) return VISIT_NONE;
    int away = g_away || (g_loose && !g_back);
    visit_end(g_away ? "left with a song or a source, to the decks" : away ? "left" : from == VISIT_LIST ? "left, back to our list" : from == VISIT_MENU ? "left, back to our menu" : "left");
    return away || from == VISIT_DECKS ? VISIT_NONE : from;
}
