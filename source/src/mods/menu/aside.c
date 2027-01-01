/* aside.c -- ExtendRR: our menu or our list had to make way for the player, and comes back where it was (aside.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * No screen of ours goes by itself. Only the player can take one away: with a box, which push and BACK have to answer, with a line in its
 * bar that lies under ours, or with a page of its own (a computer took over). A box and a page are waited for until they are gone; a line
 * may stand there for a whole song, so ours comes back after READ_MS, and what it says has been read. A new line starts that again.
 *
 * It does not come back when the DJ went somewhere else in between: MENU, BROWSE, TAG LIST, INFO, a source button, SHIFT + BACK and both
 * SHIFT keys. Push and BACK answer the box, LOAD and the playing keys say nothing about screens.
 */
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "aside.h"
#include "keyrule.h"

#define READ_MS 5000
#define FREE_MS 300                              /* the player goes from a box to the next one */

static volatile int g_what;                      /* ASIDE_ */
static int g_play, g_line;                       /* menu thread */
static long g_line_at, g_free;

void aside_begin(int what, int line, int play, long now)
{
    g_play = play; g_line = line; g_line_at = now; g_free = 0;
    __atomic_store_n(&g_what, what, __ATOMIC_RELEASE);
}
void aside_end(const char *why)
{
    if (__atomic_exchange_n(&g_what, ASIDE_NONE, __ATOMIC_ACQ_REL)) xrr_log("ASIDE over: %s", why);
}
void aside_key(unsigned id, unsigned op, int sh)
{
    if (op != RRP_OP_DOWN || !__atomic_load_n(&g_what, __ATOMIC_RELAXED)) return;
    if ((id == RRP_KEY_BACK && sh) || keyrule_for(id) || (id >= RRP_KEY_SRC_FIRST && id <= RRP_KEY_SRC_LAST)) aside_end("another screen was asked for");
}
int aside_tick(int box, int line, int play, long now)
{
    const int what = __atomic_load_n(&g_what, __ATOMIC_ACQUIRE);
    if (!what) return ASIDE_NONE;
    if (!xrr_mods_on()) { aside_end("all mods are off"); return ASIDE_NONE; }
    if (line != g_line) { g_line = line; g_line_at = now; }
    if (box || (line && now - g_line_at < READ_MS) || (g_play == 1 && play != 1)) { g_free = 0; return ASIDE_NONE; }
    if (!g_free) { g_free = now ? now : 1; return ASIDE_NONE; }
    if (now - g_free < FREE_MS || __atomic_exchange_n(&g_what, ASIDE_NONE, __ATOMIC_ACQ_REL) != what) return ASIDE_NONE;
    xrr_log("ASIDE the way is free: our %s is back where it was", what == ASIDE_LIST ? "list" : "menu");
    return what;
}
