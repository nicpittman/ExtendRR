/* smp_over.c -- ExtendRR: the sample pad, and what came after it on the same pads.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every claim is asked about every key (core xrr_onkey_claim), so two parts that both think a side's pads are theirs would both act. There is one
 * answer for all of them: xrr_samples_pads. It is 1 only while the sample pad was opened LAST on that side.
 *
 *   Deck 3 in the hands (DECK 1/2)            has the left side as long as the left side is Deck 3
 *   the Groovebox                             takes no side that is samples (gro_keys.c gro_open); it can only get one while Deck 3 has it
 *   the FX page                               takes only the sides that are free (beatx/fx_pads.c): it is never over the samples, whoever was first
 *
 * What lies under them is not closed: it is there again, without a press, when the other one goes. Opened again (HOT CUE held) the sample pad is the
 * last one itself.
 *
 * Asked and answered on the sample pad's own small thread, every 25 ms; read on any.
 */
#include "../../core/xrr.h"
#include "../../ask/dc_sign.h"
#include "smp_int.h"
#include "../../ask/busy.h"

XRR_MAY_LACK(xrr_groove_pads);        /* ../groove/groove.h */

static int g_over[2], g_was[2];                          /* SMP_OVER_: who has this side and came after us; who had it at the last look */

int smp_over(int d) { return __atomic_load_n(&g_over[d], __ATOMIC_SEQ_CST); }
static int others(int d)
{
    return (deck_lent(d) ? SMP_OVER_DECK3 : 0) | (xrr_groove_pads && xrr_groove_pads(d) ? SMP_OVER_GROOVE : 0);
}
/* opened: a bit for each side the sample pad was opened on just now: there it is the last one. There: the sides it is open on at all */
void smp_over_look(int opened, int there)
{
    for (int d = 0; d < 2; d++) {
        int now = others(d), came = now & ~g_was[d], over = opened >> d & 1 || !(there >> d & 1) ? 0 : (smp_over(d) | came) & now;
        g_was[d] = now;
        if (over != smp_over(d)) __atomic_store_n(&g_over[d], over, __ATOMIC_SEQ_CST);
    }
}
