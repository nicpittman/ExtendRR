/* playerset.h -- ExtendRR: settings of the player's own UTILITY menu as rows of the MODS menu (playerset.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For the menu's rows (mods/menu/live.c), as its own calls: menu thread only. AUTO PLAY MODE, the eighth row of that page, is mods/autoplay's.
 */
#ifndef XRR_PLAYERSET_H
#define XRR_PLAYERSET_H
#include <stdint.h>

/* The player's own setting (UTILITY > AUTO PLAY MODE), for a row in the MODS menu. They work with the
 * module off too: nothing is patched for them. Any thread but the audio thread. */
int  xrr_autoplay_get(void);            /* 1 on, 0 off, -1 not known (other firmware): show no row */
int  xrr_autoplay_set(int on);          /* 0 = the player has it now, -1 = not possible; waits for the message thread */
/* The player's own table of settings, as mods/autoplay reads it. The same threads */
int  xrr_player_setting(int id, int *v);        /* any of the player's settings by its number: 1 = *v is its value, 0 = never changed, -1 = not known */
int  xrr_autoplay_words(const uint32_t (*c)[2], int n, const char *what);        /* 1 = these words of the player are stock; else the log names the first that is not */

enum { PS_LOADLOCK, PS_QUANTIZE, PS_HOTCUE, PS_CUELEVEL, PS_EQCURVE, PS_PHONES, PS_BRIGHT, PS_FIRST2, PS_CUECOLOR = PS_FIRST2, PS_ONAIR, PS_CHFADER, PS_MASTERATT, PS_SAVER, PS_STANDBY, PS_N };      /* from FIRST2 on: a check of their own */

int  playerset_now(int r);                       /* the choice that counts, -1 = a value we do not know, -2 = not known at all */
int  playerset_choices(int r);
const char *playerset_text(int r, int k);        /* "" = no such choice */
int  playerset_apply(int r, int k);              /* 0 = the player has it now; waits for its message thread */
int xrr_load_locked(void);                        /* the player's LOAD LOCK: a deck that plays takes no song. 1 on, 0 off, -1 not known yet */
#endif
