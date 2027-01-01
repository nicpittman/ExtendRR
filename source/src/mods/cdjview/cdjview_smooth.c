/* cdjview_smooth.c -- ExtendRR: CDJ View, where a deck is to a part of a column (cdjview_smooth.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "cdjview_smooth.h"

#define MS 44.1                            /* samples */
#define SHORT_US  18000                    /* two places nearer together say too little about the tempo. At 40 frames a second they are 25 ms apart, and now and then less */
#define JUMP      (100 * MS)               /* off what was expected, or back: a jump */
#define RATE_MOST (20 * MS / 1000)         /* + 2000 %, a jog wheel at its fastest */

void cdjv_smooth_feed(struct cdjv_smooth *e, uint32_t load_gen, int loaded, int have_pos, int playing, uint32_t pos_smp, uint32_t us, int reverse)
{
    const uint32_t age = us - e->at_us; const double went = (double)pos_smp - e->from;
    const int same = e->snapped && e->loaded && loaded && e->gen == load_gen && e->have_pos && have_pos && e->playing && playing && e->reverse == !!reverse;
    const double off = went - e->rate * age;                     /* from what the player said last time */
    if (!same || age > CDJV_SMOOTH_STALE_US || went < -JUMP || (age >= SHORT_US && (off > JUMP || off < -JUMP))) {
        e->pos = pos_smp; e->rate = 0; e->snapped++;
    } else {
        const double said = age >= SHORT_US ? went / age : 0, by = e->pos + e->rate * age, miss = pos_smp - by;
        const int near = said && e->rate && miss < CDJV_SMOOTH_NEAR && miss > -CDJV_SMOOTH_NEAR;
        e->pos = near ? by + miss / 4 : pos_smp;
        e->rate = near ? e->rate + (said - e->rate) / 8 : said;  /* a block more or less in 50 ms is 3 % */
        if (e->rate > RATE_MOST) e->rate = RATE_MOST;
        if (e->rate < -RATE_MOST) e->rate = -RATE_MOST;
    }
    e->from = pos_smp; e->at_us = us; e->gen = load_gen;
    e->loaded = !!loaded; e->playing = !!playing; e->have_pos = !!have_pos; e->reverse = !!reverse;
}

double cdjv_smooth_at(const struct cdjv_smooth *e, uint32_t us)
{
    if (!e->loaded || !e->have_pos) return 0;
    uint32_t age = e->playing ? us - e->at_us : 0;
    const double at = e->pos + e->rate * (age > CDJV_SMOOTH_AHEAD_US ? CDJV_SMOOTH_AHEAD_US : age);
    return at > 0 ? at : 0;
}
