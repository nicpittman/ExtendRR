/* fx_loop.c -- ExtendRR: see fx_loop.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's own beat loop, started with the call its BEAT LOOP pads make, on the beat; it ends as RELOOP/EXIT ends it. A loop the DJ
 * made with LOOP IN and OUT has no length in beats: it is not kept, and it is never ended from here.
 */
#include <string.h>
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "fx_loop.h"
#include "fx_ctl.h"

static int g_known; static uint16_t g_mine[2][2];    /* the loop that was started here, on each deck */

int fx_loop_check(void)
{
    static const struct { uintptr_t a; uint32_t w[2]; } W[] = { { DJ_BEATLOOP, { DJ_BEATLOOP_W0, DJ_BEATLOOP_W1 } }, { DJ_LOOPEXIT, { DJ_LOOPEXIT_W0, DJ_LOOPEXIT_W1 } } };
    for (unsigned i = 0; i < 2; i++) { uint32_t w[2]; if (rrp_peek(W[i].a, w, 8) || memcmp(w, W[i].w, 8)) { xrr_log("FX_PAGE snapshots without loops: 0x%x is not stock", (unsigned)W[i].a); return 0; } }
    return g_known = 1;
}
int fx_loop_deck(int ch)
{
    struct rrp_transport t; struct rrp_mix m; uint32_t seen; int level[2];
    if (ch == FXC_DECK1 || ch == FXC_DECK2) return ch == FXC_DECK2;
    for (int d = 0; d < 2; d++) level[d] = rrp_deck_transport(d, &t, &seen) || !t.playing ? -1 : rrp_deck_mix(d, &m) ? 0 : m.level;
    return level[1] > level[0];
}
int fx_loop_now(int d, uint16_t n[2])
{
    struct rrp_status s;
    n[0] = n[1] = 0;
    if (!g_known || rrp_deck_status(d, &s) || !s.looping || !s.beats_num || !s.beats_den) return 0;
    n[0] = s.beats_num; n[1] = s.beats_den;
    return 1;
}
void fx_loop_mine(int d) { fx_loop_now(d, g_mine[d]); }
int fx_loop_set(int d, const uint16_t n[2])
{
    uint16_t is[2]; void *dj = g_known ? xrr_dj() : NULL; int runs = fx_loop_now(d, is);
    if (!dj) return 0;
    if (!n[0]) {
        int mine = runs && g_mine[d][0] && !memcmp(is, g_mine[d], sizeof is);      /* the DJ made it another length since: it is the DJ's */
        g_mine[d][0] = 0;
        if (mine) { xrr_log("FX_PAGE deck %d: out of the loop", d + 1); CALL(int (*)(void *, int, int), DJ_LOOPEXIT)(dj, d, 0); }
        return mine;
    }
    if (!rrp_deck_may_play(d)) return 0;                     /* a loop begins on a deck that plays */
    if (runs && !memcmp(is, n, sizeof is)) return 1;             /* it runs: whose it is stays as it was. The DJ's own is not ended from here */
    xrr_log("FX_PAGE deck %d: loop %u/%u", d + 1, n[0], n[1]);
    CALL(int (*)(void *, int, const uint16_t *, int, int), DJ_BEATLOOP)(dj, d, n, 1, 0);
    memcpy(g_mine[d], n, sizeof g_mine[d]);
    return 1;
}
