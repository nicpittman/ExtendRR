/* setlist.h -- ExtendRR: the set list and the set clock (src/mods/setlist).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SETLIST_H
#define XRR_SETLIST_H
#include <stdint.h>

/* For whoever draws a clock. Bits: 1 = the set runs, for *set_s seconds of *len_s planned ones (0 = no
 * planned length); 2 = the player records, for *rec_s seconds. Any thread. */
enum { XRR_SET_RUNS = 1, XRR_SET_REC = 2 };
int xrr_set_clock(uint32_t *set_s, uint32_t *len_s, uint32_t *rec_s);

#endif
