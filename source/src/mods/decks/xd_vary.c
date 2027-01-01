/* xd_vary.c -- ExtendRR, extra decks: another tempo without Master Tempo, the pitch goes with it. See xd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's own way does this too (dsp::TimeStretchManager in mode 0), but with most of the work Master Tempo has:
 * 62 against 98 ms of processor time per second of sound in the emulator. An extra deck has to be cheap, so this does no
 * more than it must: each new frame is the sum of the 32 old ones around its place, times a row of a low-pass (Kaiser
 * window, half way down at 20.6 kHz); 128 rows for the places between two frames, and what lies between two rows is a
 * straight line. Errors: tests/host_vary_test.c.
 *
 * The place is a frame and a fraction of 2^32, so nothing adds up over a long song. A block starts one frame after t->pos,
 * as the player's does (xd_tempo.c). Back at 0 % the fraction is used up within one block, then the song's own samples come.
 */
#include "xd_int.h"
#include <arm_neon.h>
#include <math.h>

#define TAPS 32
#define ROWS 128
#define LEFT (TAPS / 2 - 1)
static float g_row[ROWS + 1][TAPS] __attribute__((aligned(16)));
static int g_made;

static double bessel0(double x) { double s = 1, t = 1; for (int k = 1; k < 40; k++) { t *= x / (2 * k) * (x / (2 * k)); s += t; } return s; }
void xd_vary_make(void)
{
    const double pi = 3.14159265358979323846, beta = 6.8, half = TAPS / 2.0, cut = 20600.0 / 22050.0, i0 = bessel0(beta);
    if (g_made) return;
    for (int f = 0; f <= ROWS; f++) {
        double v[TAPS], sum = 0;
        for (int k = 0; k < TAPS; k++) {
            double at = k - LEFT - (double)f / ROWS, w = at / half, x = pi * cut * at;
            v[k] = w <= -1 || w >= 1 ? 0 : (x == 0 ? 1 : sin(x) / x) * bessel0(beta * sqrt(1 - w * w)) / i0;
            sum += v[k];
        }
        for (int k = 0; k < TAPS; k++) g_row[f][k] = (float)(v[k] / sum);
    }
    g_made = 1;
}
static inline xd_f2 one(const xd_f2 *x, uint32_t frac)
{
    const float *a = g_row[frac >> 25], *b = a + TAPS;
    float32x4_t f = vdupq_n_f32((float)(frac & 0x1ffffff) * (1.f / 33554432.f)), l = vdupq_n_f32(0), r = l;
    for (int k = 0; k < TAPS; k += 4) {
        float32x4x2_t s = vld2q_f32(&x[k].l);
        float32x4_t c = vld1q_f32(a + k); c = vmlaq_f32(c, vsubq_f32(vld1q_f32(b + k), c), f);
        l = vmlaq_f32(l, s.val[0], c); r = vmlaq_f32(r, s.val[1], c);
    }
    float32x2_t s = vpadd_f32(vadd_f32(vget_low_f32(l), vget_high_f32(l)), vadd_f32(vget_low_f32(r), vget_high_f32(r)));
    return (xd_f2){ vget_lane_f32(s, 0), vget_lane_f32(s, 1) };
}
/* The place of a sample is the one before it and the speed there. So both ways, and through zero */
void xd_vary_way(struct xd_tempo *t, xd_f2 *out, float v0, float v1)
{
    xd_f2 in[(int)XD_FASTEST * XD_BLOCK + TAPS + 4];
    int64_t at = t->frac, lo = at, hi = at, end, step = (int64_t)((double)v0 * 4294967296.0), more = (int64_t)(((double)v1 - (double)v0) * 4294967296.0 / XD_BLOCK), s = step + more / 2;
    end = at; for (int i = 0; i < XD_BLOCK; i++, s += more) { if (end < lo) lo = end; if (end > hi) hi = end; end += s; }
    int32_t a = (int32_t)(lo >> 32), n = (int32_t)(hi >> 32) - a + TAPS;
    t->read(t->who, t->pos + 1 - LEFT + a, in, n);
    s = step + more / 2;
    for (int i = 0; i < XD_BLOCK; i++, at += s, s += more) out[i] = one(in + ((int32_t)(at >> 32) - a), (uint32_t)at);
    t->pos += (int32_t)(at >> 32); t->frac = (uint32_t)at;
}
/* One block at speed 0 .. 2; t->pos and t->frac go on */
void xd_vary_run(struct xd_tempo *t, xd_f2 *out)
{
    xd_f2 in[2 * XD_BLOCK + TAPS + 2];
    uint64_t step = (uint64_t)((double)t->speed * 4294967296.0), at = t->frac;
    if (t->speed == 1.f) {
        if (!t->frac) { t->read(t->who, t->pos + 1, out, XD_BLOCK); t->pos += XD_BLOCK; return; }
        step += (0x100000000ull - t->frac + XD_BLOCK - 1) / XD_BLOCK;
    }
    int n = (int)((at + step * (XD_BLOCK - 1)) >> 32) + TAPS;
    t->read(t->who, t->pos + 1 - LEFT, in, n);
    for (int i = 0; i < XD_BLOCK; i++, at += step) out[i] = one(in + (at >> 32), (uint32_t)at);
    t->pos += (int32_t)(at >> 32); t->frac = t->speed == 1.f ? 0 : (uint32_t)at;
}
