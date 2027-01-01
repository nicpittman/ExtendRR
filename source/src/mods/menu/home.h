/* home.h -- ExtendRR: out of every screen and back to the decks (home.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_HOME_H
#define XRR_HOME_H
#include "../../ask/keys.h"          /* home_key */

/* Key thread. BROWSE with Song list = ExtendRR and nothing of ours open: 1 = our list opens, 0 = the key is the player's. rule: the key alone is ours (keyrule.h) */
int  home_browse(int rule);
/* Any thread: the player's own list is on the screen, and it is no computer's */
int  home_on_list(void);
/* Key thread: a key that opens one of the player's own screens. What was asked for before does not count any more */
void home_forget(void);
/* Menu thread, every tick: did it come? */
void home_tick(long now);
#endif
