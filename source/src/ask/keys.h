/* keys.h -- ExtendRR: what a module that takes a key may ask first: whose the key is, and who has it now. The menu's files answer (mods/menu).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_ASK_KEYS_H
#define XRR_ASK_KEYS_H
#include <stdint.h>

/* mods/menu/keyrule.c. Any thread: 1 = the rule holds now: `screen_keys` and `start` say so, All mods is on, and no computer has the player.
 * Also in menu.h, for a build that may lack it */
int  xrr_screen_keys(void);
int  xrr_key_alone(unsigned id);                 /* any thread: 1 = the rule holds and the key alone is ours */
/* A visit: a stock page that was opened with SHIFT or from a row of ours. Until it is left all its keys are stock, and then the DJ is
 * where they were. */
enum { VISIT_NONE, VISIT_DECKS, VISIT_LIST, VISIT_MENU };        /* where somebody came from */
void visit_begin(int from);                      /* the page was just asked for. Key or menu thread */

/* mods/menu/home.c. Key thread. The player is to show its PLAY screen: what to answer for the key that asks for it. 0 = not possible here, the key is
 * the player's; else keep the key and answer this (the player's own key for it goes with it, if there is one). */
int  home_key(void);

/* mods/menu/shift.c. Any thread. 1 = the little box with the screens is up: KNOB PUSH takes the chosen one, nothing else may use it */
int  xrr_shift_switching(void);
/* The keys under a held SHIFT, one after the other; menu thread. -1 = no more, 0 = that one does nothing here now, 1 = *key and *what */
int  shift_row(int i, int list, const char **key, const char **what);

/* mods/menu/bothshift.c. Key thread, every key, before anyone keeps it: both SHIFT held, all mods off or on again */
void both_watch(unsigned id, unsigned ch, unsigned op);
#endif
