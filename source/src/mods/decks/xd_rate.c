/* xd_rate.c -- ExtendRR, extra decks: a song recorded at 48000 a second brought to the player's 44100. See xd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * 147 new frames for every 160 old ones: each new one is the sum of the 64 old ones around it, times one of 147 rows of
 * a low-pass (Kaiser window, half way down at 22050 Hz, flat up to 20 kHz, and what would fold back below 20 kHz is
 * 85 dB down). A new frame depends on its number and the song alone, so after a jump the numbers are the same as without.
 *
 * The player has a converter of its own for this, common::SampleRateConverter: a curve through four points (dsp::
 * LagrangeSRC), without a low-pass. It is not used: the errors of such a curve are 27 dB down at 10 kHz and 15 dB at
 * 15 kHz, ours 95 dB (tests/host_rate_test.c has both). So a 48 kHz song has more treble here than on deck 1 or 2.
 * This runs in the decoder's thread, one deck after the other; the audio thread never comes here.
 */
#include "xd_int.h"
#include <arm_neon.h>
#include <math.h>

#define UP   147
#define DOWN 160
#define TAPS XD_RATE_TAPS
#define LEFT (TAPS / 2 - 1)                      /* old frames before the one a new frame starts from */

static float g_row[UP][TAPS] __attribute__((aligned(16)));
static int g_made;

static double bessel0(double x) { double s = 1, t = 1; for (int k = 1; k < 40; k++) { t *= x / (2 * k) * (x / (2 * k)); s += t; } return s; }
static void make_rows(void)
{
    const double pi = 3.14159265358979323846, beta = 8.4, half = TAPS / 2.0, cut = 44100.0 / 48000.0, i0 = bessel0(beta);
    for (int f = 0; f < UP; f++) {
        double v[TAPS], sum = 0;
        for (int k = 0; k < TAPS; k++) {
            double at = k - LEFT - (double)f / UP, w = at / half, x = pi * cut * at;
            v[k] = w <= -1 || w >= 1 ? 0 : (x == 0 ? 1 : sin(x) / x) * bessel0(beta * sqrt(1 - w * w)) / i0;
            sum += v[k];
        }
        for (int k = 0; k < TAPS; k++) g_row[f][k] = (float)(v[k] / sum);    /* every row adds up to 1: no tone from the rows themselves */
    }
    g_made = 1;
}
static int32_t old_of(uint32_t m, int *row) { uint32_t q = m / UP, r = m % UP; *row = (int)(r * DOWN % UP); return (int32_t)(q * DOWN + r * DOWN / UP); }
uint32_t xd_rate_len(uint32_t old) { return (uint32_t)(((uint64_t)old * UP + DOWN - 1) / DOWN); }

static xd_f2 one(const xd_f2 *x, const float *h)
{
    float32x4_t l = vdupq_n_f32(0), r = l, l2 = l, r2 = l;
    for (int k = 0; k < TAPS; k += 8) {
        float32x4x2_t a = vld2q_f32(&x[k].l), b = vld2q_f32(&x[k + 4].l);
        float32x4_t c = vld1q_f32(h + k), d = vld1q_f32(h + k + 4);
        l = vmlaq_f32(l, a.val[0], c); r = vmlaq_f32(r, a.val[1], c); l2 = vmlaq_f32(l2, b.val[0], d); r2 = vmlaq_f32(r2, b.val[1], d);
    }
    l = vaddq_f32(l, l2); r = vaddq_f32(r, r2);
    float32x2_t s = vpadd_f32(vadd_f32(vget_low_f32(l), vget_high_f32(l)), vadd_f32(vget_low_f32(r), vget_high_f32(r)));
    return (xd_f2){ vget_lane_f32(s, 0), vget_lane_f32(s, 1) };
}
/* New frames from `from`; get() reads old ones and answers as xd_dec_read does */
int xd_rate_read(struct xd_rate *r, uint32_t from, xd_f2 *out, int n, int (*get)(void *who, uint32_t from, xd_f2 *out, int n), void *who)
{
    int row, rc = 1;
    if (!g_made) make_rows();
    if (n > XD_RATE_MOST) n = XD_RATE_MOST;
    int32_t first = old_of(from, &row) - LEFT, want = old_of(from + (uint32_t)n - 1, &row) - LEFT + TAPS - first;
    if (first < r->at || first > r->at + r->n) {             /* a jump, or the first time */
        r->at = first; r->n = first < 0 ? -first : 0;        /* silence before the song */
        memset(r->in, 0, (size_t)r->n * sizeof *r->in); r->end = 0;
    } else if (first > r->at) {
        r->n -= first - r->at; memmove(r->in, r->in + (first - r->at), (size_t)r->n * sizeof *r->in); r->at = first;
    }
    while (r->n < want && !r->end) {
        rc = get(who, (uint32_t)(r->at + r->n), r->in + r->n, XD_RATE_IN - r->n);
        if (rc < 0) break;
        if (!rc) { r->end = r->at + r->n; break; }
        r->n += rc;
    }
    if (r->end && r->n < want) { memset(r->in + r->n, 0, (size_t)(want - r->n) * sizeof *r->in); r->n = want; }             /* and after it */
    int k = 0;
    for (; k < n; k++) {
        int32_t o = old_of(from + (uint32_t)k, &row);
        if ((r->end && o >= r->end) || o - LEFT - r->at + TAPS > r->n) break;
        out[k] = one(r->in + (o - LEFT - r->at), g_row[row]);
    }
    return k ? k : rc < 0 ? rc : 0;
}

/* ---- the decoder, always at 44100 ---- */
static int old(void *who, uint32_t from, xd_f2 *out, int n) { return xd_dec_read(who, from, out, n); }
int xd_dec_read44(struct xd_dec *d, uint32_t from, xd_f2 *out, int n) { return d->rate == 48000 ? xd_rate_read(&d->r, from, out, n, old, d) : xd_dec_read(d, from, out, n); }
uint32_t xd_dec_len44(const struct xd_dec *d) { return d->rate == 48000 ? xd_rate_len(d->frames) : d->frames; }
