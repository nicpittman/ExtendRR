/* decksong.h -- ExtendRR: which song a deck of the player has, also after its stick has gone.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * When a stick goes, the player empties its own load record of that deck, and the song plays on from memory (keep.c). Who shows a deck asks
 * here and not the record: a deck that sounds, or whose song is in memory, never says "No song". CDJ View has the same rule in cdjfeed.c.
 */
#ifndef XRR_DECKSONG_H
#define XRR_DECKSONG_H
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "keep.h"

XRR_MAY_LACK(xrr_keep_sounds);
XRR_MAY_LACK(xrr_keep_plays);
XRR_MAY_LACK(xrr_keep_clock);
XRR_MAY_LACK(xrr_kept);

/* As rrp_deck_rec. *gone: 1 = its stick has gone and the record is empty: the player's clock for that deck went with it, so ask xrr_keep_clock and xrr_keep_plays */
static inline int deck_song_now(int d, uint32_t *state, int *kind, uint32_t *id, int *gone)
{
    const int rc = rrp_deck_rec(d, state, kind, id); int its = 0; uint32_t nr = 0;
    *gone = 0;
    if (rc || !rrp_deck_bare(*state) || !xrr_keep_sounds || xrr_keep_sounds(d, &its, &nr) == -1) return rc;
    *state = RRP_DECK_LOADED; *kind = its; *id = nr; *gone = 1;
    return 0;
}
#endif
