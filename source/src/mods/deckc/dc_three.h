/* dc_three.h -- ExtendRR, deck 3: CDJ View with three decks, in each of its four layouts. Numbers in, a picture out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DC_THREE_H
#define XRR_DC_THREE_H
#include "dc_desk.h"

/* s: CDJ View's state (decks 1, 2, zoom, playhead, Beat FX); song: deck 3's, and after it deck 4's if k->decks is 4; k: the numbers of all, k->decks of them (0: three); big: SINGLE's deck, from 0.
 * The changed parts are in c->rect. -> how many */
int three_draw(const struct cdjv_state *s, const struct cdjv_deck *song, const struct desk *k, int big, struct cdjv_canvas *c);
#endif
