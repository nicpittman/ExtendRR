/* hold.h -- ExtendRR: keep a deck's fader, TRIM and EQ knobs at their values while the hand moves them. See hold.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef HOLD_H
#define HOLD_H
#include "hold_core.h"
enum { HOLD_TRIM, HOLD_HI, HOLD_MID, HOLD_LOW, HOLD_FADER, HOLD_N };      /* the controls */

int  xrr_hold_init(void);                        /* after xrr_fade_init, whose hook it runs in: 0 ready, -1 refused */
/* deck 0 / 1. One thread of ours only, and xrr_hold_alive at least once in two seconds as long as a control is HELD or WAIT:
 * without it xrr_hold_ease is done by itself. */
int  xrr_hold_deck(int deck);                    /* all its controls stay where they are: 0 done, -1 nothing is held */
int  xrr_hold_these(int deck, int controls);     /* only these, 1 << HOLD_TRIM ... */
void xrr_hold_free(int deck);                    /* each control is the player's again once the hand meets its value (WAIT until then) */
void xrr_hold_drop(int deck);                    /* now: the player's values go to the hand's, the whole way in one second */
void xrr_hold_ease(int deck);                    /* nothing changes in the sound; a control goes to the hand once that moves it */
void xrr_hold_alive(void);                       /* All mods off eases everything here */
int  xrr_hold_state(int deck, int control);      /* HOLD_PASS .. HOLD_TOUCH */
float xrr_hold_hand(int deck, int control);      /* where the hand has it, 0..1; the player's value as long as nobody moved it */
float xrr_hold_value(int deck, int control);     /* what the player has, 0..1; -1 = not known */
unsigned xrr_hold_lost(void);                    /* times it went back by itself */
void xrr_hold_tick(void *channel, unsigned deck, int n);     /* fade.c, audio thread, before the player's own block */
#endif
