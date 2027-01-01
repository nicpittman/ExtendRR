/* bothshift_rule.h -- ExtendRR: both SHIFT keys held for half a second, and nothing else. The one rule for it, and its numbers.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Two go by it: bothshift.c (all mods off, and on again) and the watcher of "ExtendRR asleep" (src/loader/asleep_keys.h), which wakes ExtendRR.
 * For the DJ it is one gesture, so there is one text of it and one test for both (tests/host_asleepkeys_test.c). No clock and no call in here.
 *
 * Both have to be down, and from the first press until then no other button, no wheel and no turn of the browse knob. SHIFT + AUX and
 * SHIFT + LEVEL/DEPTH work with both SHIFTs too, so these two knobs end it as well. The other knobs and the faders do not, they report by themselves. */
#ifndef XRR_BOTHSHIFT_RULE_H
#define XRR_BOTHSHIFT_RULE_H
#include "../../platform/input.h"

#define BOTH_HOLD_MS 500
#define BOTH_DEAF_MS 5000                        /* after the gesture has woken ExtendRR: so long it does nothing, for whoever presses twice */
#define BOTH_ASLEEP_MARK "/dev/shm/rrmods-asleep-applied"      /* AMARK in src/loader/autoexec.in.sh: this power-on began asleep. If the library runs then, the gesture has woken it */

/* What one word of one key does to the hold. side[1], side[2]: is that SHIFT down; *spoilt: something else happened in this hold.
 * 1 = both are down and nothing else happened: the time counts. 0 = it does not, or no more */
static inline int both_counts(volatile int *side, int *spoilt, unsigned id, unsigned ch, unsigned op)
{
    if (id == RRP_KEY_SHIFT) {
        rrp_shift_track(side, ch, op);
        if (!side[1] && !side[2]) *spoilt = 0;
    } else if ((side[1] || side[2]) && (op == RRP_OP_DOWN || op == RRP_OP_TURN || id == RRP_KEY_AUXLV || id == RRP_KEY_LVDEPTH)) *spoilt = 1;
    return side[1] && side[2] && !*spoilt;
}
#endif
