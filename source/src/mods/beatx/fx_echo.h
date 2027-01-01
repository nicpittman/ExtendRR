/* fx_echo.h -- ExtendRR: the echo of the way out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One stereo line. What comes out of it goes through a high-pass, is heard, and goes round again
 * through a low-pass and a soft curve: every repeat is thinner and darker, a kick never piles up, and
 * at full feedback the curve holds the loop below its ceiling. The low-pass comes before the curve,
 * so the curve makes no overtones that would fold back. Left and right change places on each
 * turn and one side is a little stronger, so the repeats step from side to side.
 * The length: a small change (the tempo slider) glides, as a tape would; a larger one fades
 * over, so it makes no chirp. What was never written reads as silence, so nothing is cleared.
 */
#ifndef XRR_FX_ECHO_H
#define XRR_FX_ECHO_H
#include "fx_core.h"

#define ECHO_SIDE 0.18f                  /* 0 = both sides alike */

struct fx_echo {
    float *m;
    uint32_t mask, w, have;              /* frames in the line - 1; frames written, and how many of them are in the line */
    double len;                          /* length now (a float is too coarse between frames that far back) */
    float to, old, xf, xs;               /* where it glides to, the one fading out, the fade 0 .. 1 */
    cfx_bq hp, lp;
};

/* so many beats in frames; too long for the line = half, still in time */
static inline float fx_echo_len(float beats, const struct fx_in *x, uint32_t line)
{
    float f = beats * 60.f / x->bpm * x->sr;
    while (f > (float)(line - 32)) f *= 0.5f;
    return (float)(int)(f + 0.5f);
}
static inline void fx_echo_start(struct fx_echo *e, float *m, uint32_t line, float len, float sr, float low_hz, float high_hz)
{
    memset(e, 0, sizeof *e);
    e->m = m; e->mask = line - 1; e->len = e->to = e->old = len; e->xf = 1.f; e->xs = 1.f / (0.030f * sr);
    cfx_bq_set(&e->hp, 1, low_hz, 0.6f, sr);
    cfx_bq_set(&e->lp, 0, high_hz, 0.6f, sr);
}
static inline void fx_echo_to(struct fx_echo *e, float len)              /* once per piece */
{
    float d = len > e->to ? len - e->to : e->to - len;
    if (e->xf < 1.f || d < 0.5f) return;
    if (d < 0.03f * e->to) e->to = len;
    else { e->old = (float)(int)e->len; e->len = e->to = len; e->xf = 0.f; }
}
/* one piece from the line at a length that goes from a to b */
static inline void fx_echo_tap(const struct fx_echo *e, double a, double b, float *l, float *r, int n)
{
    const uint32_t mask = e->mask;
    if (a == b && a == (double)(uint32_t)a) {
        uint32_t k = e->w - (uint32_t)a;
        for (int i = 0; i < n; i++, k++) {
            const float *p = &e->m[2 * (k & mask)];
            int there = e->have + (uint32_t)i >= (uint32_t)a;
            l[i] = there ? p[0] : 0.f; r[i] = there ? p[1] : 0.f;
        }
        return;
    }
    const uint32_t base = (uint32_t)a - 1;
    float at = (float)(a - (double)base), d = (float)(b - a) / (float)n;
    for (int i = 0; i < n; i++) {
        at += d;
        uint32_t up = (uint32_t)at + 1, whole = base + up;              /* the frame before the place, and how far past it */
        float t = (float)up - at;
        uint32_t k = e->w + (uint32_t)i - whole;
        if (e->have + (uint32_t)i < whole + 2) { l[i] = r[i] = 0.f; continue; }
        const float *p0 = &e->m[2 * ((k - 1) & mask)], *p1 = &e->m[2 * (k & mask)],
                    *p2 = &e->m[2 * ((k + 1) & mask)], *p3 = &e->m[2 * ((k + 2) & mask)];
        l[i] = fx_cubic(p0[0], p1[0], p2[0], p3[0], t);
        r[i] = fx_cubic(p0[1], p1[1], p2[1], p3[1], t);
    }
}
/* what comes back from the line, filtered: wl, wr. Call fx_echo_put with the same n next. */
static inline void fx_echo_get(struct fx_echo *e, float *wl, float *wr, int n)
{
    double from = e->len;
    float most = 0.0025f * (float)n;                                     /* a glide bends the pitch by 4 cents at most */
    e->len += cfx_clamp((float)(e->to - from), -most, most);
    fx_echo_tap(e, from, e->len, wl, wr, n);
    if (e->xf < 1.f) {
        float l[FX_PIECE], r[FX_PIECE];
        fx_echo_tap(e, e->old, e->old, l, r, n);
        for (int i = 0; i < n; i++) {
            e->xf = e->xf + e->xs > 1.f ? 1.f : e->xf + e->xs;
            float k = cfx_smoothstep(e->xf);
            wl[i] = fx_mix(l[i], wl[i], k); wr[i] = fx_mix(r[i], wr[i], k);
        }
    }
    fx_bq_run(&e->hp, wl, wr, n);
}
/* ref: the song's peak. The curve holds the loop below 1.6 times that, so TRIM does not change the sound */
static inline void fx_echo_put(struct fx_echo *e, const float *in, const float *wl, const float *wr, struct fx_ramp *send, struct fx_ramp *fb, float ref, int n)
{
    float l[FX_PIECE], r[FX_PIECE], k;
    ref *= 1.6f; k = 1.f / ref;
    for (int i = 0; i < n; i++) {
        float s = fx_next(send), f = fx_next(fb);
        l[i] = in[2 * i] * s * (1.f + ECHO_SIDE) + f * wr[i];
        r[i] = in[2 * i + 1] * s * (1.f - ECHO_SIDE) + f * wl[i];
    }
    fx_bq_run(&e->lp, l, r, n);
    for (int i = 0; i < n; i++) { float *p = &e->m[2 * ((e->w + (uint32_t)i) & e->mask)]; p[0] = ref * fx_soft(k * l[i]); p[1] = ref * fx_soft(k * r[i]); }
    e->w += (uint32_t)n;
    if (e->have <= e->mask) e->have += (uint32_t)n;
}
#endif
