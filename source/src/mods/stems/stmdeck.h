/* stmdeck.h -- ExtendRR: stems deck numbers and the optional extra-deck switch.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Decks 0 and 1 are the player's. Decks 2 and 3 are xd_deck[0] and [1], deck 3
 * and 4 on the panel. Four slots exist only so an opt-in can use them; the
 * existing two-deck path never starts work for the last two unless stems4 = on.
 */
#ifndef XRR_STMDECK_H
#define XRR_STMDECK_H
#include "../../core/xrr.h"

#define STM_DECKS 4
#define STM_STOCK_DECKS 2

static inline int stm4_on(void) { return xrr_cfg_on("stems4", 0); }
static inline int stm_deck_enabled(int d) { return d >= 0 && d < STM_STOCK_DECKS + (stm4_on() ? 2 : 0); }
/* The playback read of extra deck x (0, 1), stems applied. Its work-ahead or Master Tempo thread: no lock, no allocation, no log. 1 = done */
int xrr_stems4_read(int x, int32_t pos, float *out, uint32_t n);
int xrr_stems4_read_long(int x, int32_t pos, const float *source, float *out, uint32_t n);
#endif
