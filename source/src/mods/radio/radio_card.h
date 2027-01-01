/* radio_card.h -- ExtendRR: the line of Radio and Automix on the screen, for automix_win.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_RADIO_CARD_H
#define XRR_RADIO_CARD_H
#include "../../ui/ui.h"

/* Texts in our letters (Latin-1). Left to right: the sign, then what plays (VJ View only, the others show it anyway),
 * then word main, more, right, and the key that opens the window. right and key have their place, main is cut for them, more
 * is only there if all of it fits. On the narrow one of CDJ View the key stands in place of all but the sign, while turn is set */
typedef struct {
    int on;                              /* the sign is green; 0 grey, 2 amber */
    int hold, turn;                      /* hold: that key is held to switch off, so far in 1/1000; 0 = not */
    char sign[10], now[64], word[8], main[64], more[64], right[28], key[24];
} radio_card;

/* Show it, on whichever screen is up; NULL = nothing to show. Automix's thread, at least once a second. It keeps away while
 * a message of the player, another screen, the menu or a list is up. 1 = it can be seen now */
int radio_card_show(const radio_card *c);

/* "HOLD  off" on a bar that fills, ending at x: for the line and the window. Where it begins */
int radio_card_hold(const ui_surface *s, int x, int y, int h, int part);

#endif
