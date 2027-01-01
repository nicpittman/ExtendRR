/* aside.h -- ExtendRR: our menu or our list had to make way for the player, and comes back where it was (aside.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_MENU_ASIDE_H
#define XRR_MENU_ASIDE_H
enum { ASIDE_NONE, ASIDE_MENU, ASIDE_LIST };
void aside_begin(int what, int line, int play, long now);        /* menu thread: `what` was just closed, not by the DJ. line: the message that stands there, 0 = none; play: rrp_stock_play_screen() under ours */
void aside_end(const char *why);                 /* any thread: it does not come back */
void aside_key(unsigned id, unsigned op, int sh);        /* key thread: a key that opens a screen, or SHIFT + BACK, says where the DJ wants to be */
int  aside_tick(int box, int line, int play, long now);          /* menu thread, every tick: ASIDE_MENU or ASIDE_LIST once, when the way is free again */
#endif
