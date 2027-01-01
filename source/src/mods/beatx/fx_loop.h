/* fx_loop.h -- ExtendRR: a deck's beat loop, for SNAPSHOTS: which one runs, start one, leave it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FX_LOOP_H
#define XRR_FX_LOOP_H
#include <stdint.h>

int  fx_loop_check(void);                            /* at the start: 1 = the player's two calls are as known. 0: a snapshot has no loop */
int  fx_loop_deck(int ch);                           /* whose loop it is: the deck CH SELECT is at (FXC_), else the one that is heard */
int  fx_loop_now(int d, uint16_t n[2]);              /* 1 = a loop in beats runs on deck d; n: its length, { 0, 0 } = none */
int  fx_loop_set(int d, const uint16_t n[2]);        /* that one from here on, as its pad of BEAT LOOP does it; one that runs already stays the DJ's; n[0] = 0: out of the one that was started here. 1 = done */
void fx_loop_mine(int d);                            /* the one that runs now counts as started here: it was kept on a pad */
#endif
