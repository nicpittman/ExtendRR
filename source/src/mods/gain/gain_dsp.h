/* gain_dsp.h -- ExtendRR: one deck's sound times a factor, without a step. See gain.c. No player address in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The audio thread owns `now`; one other thread sets `to` and `ms`. At 1 and arrived nothing is touched or copied.
 */
#ifndef GAIN_DSP_H
#define GAIN_DSP_H
#include <stdint.h>

#define GAIN_MOST 64                             /* frames in a block of the player */
#define GAIN_MAX 1.585f                          /* + 4 dB */
#define GAIN_MIN 0.501f                          /* - 6 dB */
struct gain_ch { float to, now; int per; float out[GAIN_MOST * 2] __attribute__((aligned(16))); };      /* per: frames for a way of 1. The player's own code reads out, perhaps four at a time */

static inline float gain_sane(float g) { return g >= GAIN_MIN && g <= GAIN_MAX ? g : g > GAIN_MAX && g < 100 ? GAIN_MAX : g < GAIN_MIN && g > 0 ? GAIN_MIN : 1.0f; }      /* 1 for a NaN */
/* in: n frames left, right -> what the channel should read: in itself, or out */
static inline const float *gain_run(struct gain_ch *g, const float *in, int n)
{
    float to, now = g->now; __atomic_load(&g->to, &to, __ATOMIC_RELAXED);
    if ((to == 1.0f && now == 1.0f) || n < 1 || n > GAIN_MOST) return in;
    int per = __atomic_load_n(&g->per, __ATOMIC_RELAXED); const float step = 1.0f / (float)(per < 64 ? 64 : per);
    for (int i = 0; i < n; i++) {
        if (now < to) { now += step; if (now > to) now = to; } else if (now > to) { now -= step; if (now < to) now = to; }
        g->out[2 * i] = in[2 * i] * now; g->out[2 * i + 1] = in[2 * i + 1] * now;
    }
    __atomic_store(&g->now, &now, __ATOMIC_RELAXED);
    return g->out;
}
static inline void gain_to(struct gain_ch *g, float to, int ms) { to = gain_sane(to); __atomic_store_n(&g->per, ms * 44, __ATOMIC_RELAXED); __atomic_store(&g->to, &to, __ATOMIC_RELAXED); }
#endif
