/* ol_bands.c -- ExtendRR, Open Library: from a song's sound to its waveform in three bands. See ol_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Low is what is under 200 Hz, high what is over 2000 Hz, mid the rest: filters of second order (Butterworth), left and right each for itself, so that
 * two sides that are against each other do not vanish. A column is half the peak and half the loudness (RMS x 1.41) of 1/150 s: a steady tone
 * of a level gives just that level, a single click less than that. It judges nothing: no beat, no BPM.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "ol_int.h"

#define LOW_HZ  200.0f
#define HIGH_HZ 2000.0f
static struct ol_low filter(float hz, float rate, int high)
{
    const float k = tanf(3.14159265f * hz / rate), n = 1.0f / (1.0f + 1.41421356f * k + k * k); struct ol_low f;
    memset(&f, 0, sizeof f);
    f.b0 = high ? n : k * k * n; f.b1 = high ? -2.0f * f.b0 : 2.0f * f.b0; f.b2 = f.b0;
    f.a1 = 2.0f * (k * k - 1.0f) * n; f.a2 = (1.0f - 1.41421356f * k + k * k) * n;
    return f;
}
static inline float run(struct ol_low *f, int side, float x)
{
    float *z = f->z[side]; const float y = f->b0 * x + z[0];
    z[0] = f->b1 * x - f->a1 * y + z[1]; z[1] = f->b2 * x - f->a2 * y;
    return y;
}
static void rest(struct ol_low *f)               /* in silence the last rests get ever smaller, and numbers that small are slow */
{
    for (int i = 0; i < 4; i++) if (fabsf(f->z[i >> 1][i & 1]) < 1e-12f) f->z[i >> 1][i & 1] = 0;
}
int ol_bands_open(struct ol_bands *o, uint32_t rate)
{
    memset(o, 0, sizeof *o);
    if (rate != 44100 && rate != 48000) return -1;
    o->step = rate / OL_PER_S;
    o->low = filter(LOW_HZ, (float)rate, 0); o->over = filter(LOW_HZ, (float)rate, 1);
    o->under = filter(HIGH_HZ, (float)rate, 0); o->high = filter(HIGH_HZ, (float)rate, 1);
    return 0;
}
static int column(struct ol_bands *o)
{
    if (o->n == o->room) {
        const uint32_t room = o->room ? o->room * 2 : 60 * OL_PER_S; uint8_t *b = realloc(o->b, (size_t)room * 3);
        if (!b) return -1;
        o->b = b; o->room = room;
    }
    for (int i = 0; i < 3; i++) {
        const float v = 0.5f * o->peak[i] + 0.70710678f * sqrtf(o->sum[i] / (2.0f * (float)o->in));
        o->b[3 * o->n + (uint32_t)i] = v >= 1.0f ? 255 : (uint8_t)(v * 255.0f + 0.5f);
        o->peak[i] = o->sum[i] = 0;
    }
    o->n++; o->in = 0;
    rest(&o->low); rest(&o->over); rest(&o->under); rest(&o->high);
    return 0;
}
int ol_bands_add(struct ol_bands *o, const int16_t *x, int n)
{
    if (o->n >= OL_MOST_S * OL_PER_S) return 1;
    for (int i = 0; i < n; i++) {
        for (int side = 0; side < 2; side++) {
            const float s = (float)x[2 * i + side] * (1.0f / 32768.0f);
            const float v[3] = { run(&o->low, side, s), run(&o->under, side, run(&o->over, side, s)), run(&o->high, side, s) };
            for (int b = 0; b < 3; b++) { const float a = fabsf(v[b]); if (a > o->peak[b]) o->peak[b] = a; o->sum[b] += a * a; }
        }
        if (++o->in == o->step && column(o)) return -1;
    }
    return 0;
}
void ol_bands_end(struct ol_bands *o) { if (o->in >= o->step / 2) column(o); }
void ol_bands_free(struct ol_bands *o) { free(o->b); o->b = NULL; o->n = o->room = 0; }
