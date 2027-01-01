/* home.c -- ExtendRR: out of every screen and back to the decks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player has a song list of its own under ours, and it knows nothing of ours. Its BROWSE goes from its list to the decks and
 * from everywhere else to its list, its BACK only goes up a folder there and never leaves it, and on the PLAY screen BACK even
 * opens it. With both lists in one room somebody could go round and round in them. So:
 *
 *   our list always lies over the decks   whoever opens it sends the player to its PLAY screen in the same moment
 *   BROWSE                                our list opens. In the player's list too, where the key rule holds (keyrule.h); else there it is
 *                                         the player's own way to the decks
 *   SHIFT + BACK                          the decks, from each of the player's screens
 *
 * The player's own keys do the work where there is one (BROWSE, TAG LIST and INFO close what they opened, BACK its menu window),
 * so the way is the one its handbook has. UTILITY and what else has no such key: the event the player itself raises when a loaded
 * song brings the PLAY screen back (platform/stockui.h). That one also comes when 0.4 s later another screen is there:
 * the key did not help, or the player was just about to show one when it was asked.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/input.h"
#include "../../platform/stockui.h"
#include "home.h"

#define LATE_MS 400                              /* a press to its screen on a unit: 150 ms */
enum { PLAY = 1, LIST, TAGS, DETAILS, SERVICE = 10 };           /* rrp_stock_screen() */

static volatile long g_asked;                    /* the PLAY screen was asked for at (ms), 0 = no, or it is there */

void home_forget(void) { g_asked = 0; }

int home_key(void)
{
    int at = rrp_stock_screen(), as = at == LIST ? RRP_KEY_BROWSE : at == TAGS ? RRP_KEY_TAGLIST : at == DETAILS ? RRP_KEY_INFO : 0;
    if (at < PLAY || at >= SERVICE) return 0;
    if (at != PLAY && !as && rrp_stock_home() < 0) return 0;
    long now = xrr_now_ms();
    g_asked = now ? now : 1;                     /* on the PLAY screen too: one of its others may be on the way */
    if (at == PLAY) return rrp_stock_menu() ? XRR_KEY_AS(RRP_KEY_BACK) : 1;
    xrr_log("HOME from the player's screen %d %s", at, as ? "with its own key" : "by its event");
    return as ? XRR_KEY_AS(as) : 1;
}

int home_browse(int rule)
{
    int at = rrp_stock_screen();
    return (at != LIST || rule) && at < SERVICE && rrp_computer_mode() != 1;
}

int home_on_list(void) { return rrp_stock_screen() == LIST && rrp_computer_mode() != 1; }

void home_tick(long now)
{
    long asked = g_asked;
    if (!asked || now - asked < LATE_MS) return;
    int at = rrp_stock_screen();
    if (!__atomic_compare_exchange_n(&g_asked, &asked, 0, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED) || at <= PLAY) return;
    int rc = rrp_stock_home();
    xrr_log("HOME screen %d is still up after %ld ms: asked by the player's event, rc=%d", at, now - asked, rc);
}
