/* automix_keys.h -- ExtendRR: what the hands do while AUTOMIX is on (automix_keys.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef AUTOMIX_KEYS_H
#define AUTOMIX_KEYS_H
#include "mix_run.h"

int  keys_start(void);                           /* 0 = connected */
enum { KEYS_NONE, KEYS_ON, KEYS_OFF };
int  keys_ask(void);                             /* since the last call: SHIFT + SYNC while it was off, SHIFT + SYNC held for KEYS_HOLD_MS while it was on */
#define KEYS_HOLD_MS 800
int  keys_holds(void);                           /* ms: SHIFT + SYNC is held to switch it off, 0 = not */
int  keys_flip(long *at);                        /* 1 = a short SHIFT + SYNC while it was on: the window up or down; at: when it was pressed */
long keys_used(void);                            /* when the knob was turned or pushed last under the window */
void keys_take(struct mx_look *l);               /* touch, touched, push, hold since the last call, and down */
void keys_clear(void);
void keys_sync(int ours);                        /* SHIFT + SYNC is ours: automix_key */
void keys_state(int st, int cur);                /* mx_run.st and .cur: what counts as a touch */
void keys_window(int up, int push, int turn);    /* the window can be seen, not only the line; and it says PUSH; and turning chooses in it */
void keys_folds(void (*fold)(void));             /* BACK takes the window away: this is called for it, on the key thread */
void keys_rows(int row, int settings);           /* the chosen one, and which of them is SETTINGS (-1 = none): PUSH there opens the menu's page Auto */
int  keys_turned(int *push);                     /* so far the knob was turned in it since the last call; push: so far when PUSH came, below 0 = before the last call */
/* where fader and EQ stand (0..1), for a control that has not been moved yet */
void keys_stand(int deck, float fader, float hi, float mid, float low);
/* asked by CDJ View and VJ View (weak there), on the key thread: 1 = the window takes a turn (turn = 1) or a push (0) of the knob now. Every
 * claim sees every key, so the view must leave it alone: the same condition as its own */
int  xrr_automix_knob(int turn);
/* the same, for BACK, alone or with SHIFT: 1 = this press folds the window, and that is all it does. The view may ask before or after our own claim saw it */
int  xrr_automix_back(void);
#endif
