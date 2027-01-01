/* xd_need.h -- ExtendRR, extra decks: does a deck of the player need its stick now? One answer for all who read from a stick beside them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XD_NEED_H
#define XD_NEED_H
#include "xd_int.h"
#if __has_include("../keep/keep.h")
#include "../keep/keep.h"
int xrr_keep_state(int deck) __attribute__((weak));
#endif
static inline int xd_decks_need(void)
{
    struct xd_real r;
    for (int d = 0; d < 2; d++) {
        xd_real_deck(d, &r);
#ifdef XRR_KEEP_H
        if (xrr_keep_state && xrr_keep_state(d) == KEEP_ALONE) continue;       /* its stick is gone, so it needs none: an extra deck may have to take over from it now */
#endif
        if (r.needs) return 1;
    }
    return 0;
}
#endif
