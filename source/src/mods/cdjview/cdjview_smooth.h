/* cdjview_smooth.h -- ExtendRR: CDJ View, where a deck is to a part of a column, for Smooth waveform.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player says a deck's place in steps of a block of sound (64 samples, 1.45 ms), and at 1 BAR a column of the waveform is 2.4 ms: from one picture to the
 * next the song would go on by a little too much and a little too little. So the place is fed here with the moment it was read, and where the next one
 * is within CDJV_SMOOTH_NEAR of what the tempo so far says, only a quarter of the difference is taken. Further off the player's place counts at once:
 * a jump, a hot cue, a loop, a load, a pause and a scratch are never glided over.
 * Pure: no clock, lock, allocation, log or player address. One struct for each deck, on CDJ View's thread. Nothing but the lanes reads it.
 * Evidence: host tests. How the steps look on a player is *unconfirmed*.
 */
#ifndef CDJVIEW_SMOOTH_H
#define CDJVIEW_SMOOTH_H
#include <stdint.h>

#define CDJV_SMOOTH_NEAR     132.3         /* samples, 3 ms: about two blocks of sound */
#define CDJV_SMOOTH_AHEAD_US 100000        /* so far it goes on by itself, at most */
#define CDJV_SMOOTH_STALE_US 300000        /* what is older says nothing about the tempo */

struct cdjv_smooth {
    double   pos, rate;                    /* samples at at_us; samples in a microsecond, 0 = not known */
    uint32_t from, at_us;                  /* what the player said last, and when */
    uint32_t gen, snapped;                 /* the load; how often it began anew */
    uint8_t  loaded, playing, have_pos, reverse;
};
/* us starts anew every 71 minutes; only differences count. The same moment twice says nothing about the tempo */
void   cdjv_smooth_feed(struct cdjv_smooth *e, uint32_t load_gen, int loaded, int have_pos, int playing, uint32_t pos_smp, uint32_t us, int reverse);
double cdjv_smooth_at(const struct cdjv_smooth *e, uint32_t us);          /* samples */

/* From one picture to the next, ms: as cdjview_fps asks. shares: stems or extra decks need the same idle time of the processor. Then half as many, and never more
 * than 10 a second, whatever was asked for: a page of a stem that comes late is heard */
enum { CDJV_SHARED_MS = 100 };
static inline int cdjv_step_ms(int asked, int shares) { return !shares ? asked : asked * 2 > CDJV_SHARED_MS ? asked * 2 : CDJV_SHARED_MS; }

#endif
