/* acue.h -- ExtendRR: AUTO CUE comes back when Autoplay is switched off (src/mods/autoplay/acue.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_ACUE_H
#define XRR_ACUE_H

/* For xrr_autoplay_set, on the player's message thread: _decks before the player's own setter, _switched after it. */
int  xrr_acue_decks(void);                       /* the decks with AUTO CUE on: bit 0 deck 1, bit 1 deck 2; -1 = not known */
void xrr_acue_switched(int on, int before);      /* Autoplay is now on or off; before: the decks as they were */
/* For the menu's rows, menu thread. _row: as _decks, read a few times a second; _set: 0 = the player has it now, waits for its message thread */
int  xrr_acue_row(void) __attribute__((weak));
int  xrr_acue_set(int deck, int on) __attribute__((weak));

#endif
