/* launch_core.h -- ExtendRR: launch on the bar, when to start (no player addresses, no clock: tested on a computer).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The other deck plays; ours waits and starts with its next bar. Every few ms the module feeds where the other
 * deck is. The player moves that position on in audio blocks, so a reading is up to a block old and never early:
 * of the last readings the one that says "soonest" is the freshest, and that one counts.
 */
#ifndef LAUNCH_CORE_H
#define LAUNCH_CORE_H
#include <stdint.h>

#define LN_KEEP     16                    /* readings that count */
#define LN_MIN_US   60000                 /* a bar nearer than this when SHIFT + PLAY comes: the one after it */
#define LN_BLIND_US 400000                /* so long without a reading: given up */

enum { LN_WAIT, LN_GO, LN_LOST };         /* LOST: the other deck stopped, or cannot be read */
struct ln_sample {                        /* the other deck */
    int64_t  now_us, beat_q16;            /* beats x 65536 since the first one of its grid */
    uint32_t bar, bpm_x100;               /* beat of the bar 1..4 at beat_q16; with the tempo slider */
    int      ok, playing;                 /* ok 0 = could not be read this time */
};
struct ln_wait {
    int64_t  target, last, seen_us, soon[LN_KEEP];
    uint32_t n; int lead_us, moved;       /* moved: how often it had to aim again (a loop, a jump) */
};
/* 0 = waiting for the bar; -1 = there is no bar to wait for. lead_us: how long a start takes to be heard */
int ln_aim(struct ln_wait *w, const struct ln_sample *s, int lead_us);
/* *left_us: until the call has to be made, *beats: 1.. to show */
int ln_step(struct ln_wait *w, const struct ln_sample *s, int64_t *left_us, int *beats);
#endif
