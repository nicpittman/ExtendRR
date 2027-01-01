/* xd_first.c -- ExtendRR, extra decks: the first sound of a song, for AUTO CUE. See xd_hop.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "xd_int.h"

int xd_first_sound(int x, int32_t from, int n, float level, int32_t *at)
{
    static xd_f2 b[1024];                        /* one thread asks */
    struct xd_deck *k = xd_hop_deck(x);
    *at = -1;
    if (!k || !k->song) return -1;
    int32_t to = from + n, have = (int32_t)__atomic_load_n(&k->to, __ATOMIC_ACQUIRE);
    if (to > have) to = have;
    if (to <= from || !xd_win_has(k, from, to)) return 0;
    for (int32_t p = from; p < to; p += 1024) {
        int m = to - p < 1024 ? (int)(to - p) : 1024;
        xd_win_read(k, p, b, m);
        for (int i = 0; i < m; i++) if (b[i].l >= level || -b[i].l >= level || b[i].r >= level || -b[i].r >= level) { *at = p + i; return to - from; }
    }
    return to - from;
}
