/* home.h -- ExtendRR: the opening page of the song list (browser_home.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef BRW_HOME_H
#define BRW_HOME_H
#include "brw_look.h"

/* what the opening page has above the sticks: I_HOME by .key, I_FAV with .key = HOME_FAV + its number in the list of favourites (xrr_played.nr).
 * The sticks, TAG LIST and UP NEXT have keys below these */
enum { HOME_MIX = 16, HOME_NOW, HOME_MY, HOME_GAL, HOME_KEPT, HOME_STEMS, HOME_STEMS2, HOME_FAV = 64 };

/* menu thread */
void brw_home_rows(void);                        /* those rows, the first ones of the page. Under g_lib_mx */
const char *brw_home_says(int cat);              /* of the rows C_TAG and C_UP: what comes next there, or how a song gets there */
void brw_home_push(const struct item *it);       /* PUSH on one of them: there, and BACK leads back to the page */
void brw_home_stems(int src);                     /* SONGS WITH STEMS of that stick (2, 3), as if its row was pushed */
int  brw_home_wall(int d, int c);                /* the knob goes to row c: a spin up stops at the first stick as ever, one more turn after a rest goes on */
int  brw_home_tick(void);                        /* the favourites changed */
int  brw_home_can_mark(int *on);                 /* the row under the cursor, or the playlist that is open, can be a favourite; on: it is one */
void brw_home_mark(void);                        /* it becomes one, or is one no more */
#endif
