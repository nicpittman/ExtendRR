/* launch_deck.h -- ExtendRR: a deck on its beat grid, read as launch on the bar does it, for other modules (automix).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Whoever uses these checks LAUNCH_WORDS (rr108.h) first. One struct ref for each thread and deck.
 */
#ifndef XRR_LAUNCH_DECK_H
#define XRR_LAUNCH_DECK_H
#include "../../ask/beatgrid.h"
#include "launch_core.h"

struct ref { uint32_t beats; struct bm_grid g; };          /* beats: where they are in the player's memory */
int     xrr_launch_ref(struct ref *r, int d);              /* the grid of the song on deck d. 0 = done, -1 = it has none (yet) */
int     xrr_launch_look(struct ref *r, int d, struct ln_sample *s);          /* where deck d is now; s->ok 0: read too slowly, ask again. -1 = no engine */
int32_t xrr_launch_pos(int d);                             /* its place, in samples at 44.1 kHz; -1 = no engine */
int64_t xrr_launch_now(void);                              /* the clock of ln_sample.now_us */
#endif
