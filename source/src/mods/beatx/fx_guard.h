/* fx_guard.h -- ExtendRR: what keeps peaks down behind an effect of the FX page (fx_unit.c) and behind a chain of two (fx_chain.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A gain, and a knee for what comes too fast for it. Nothing above lim: not one bit changes.
 */
#ifndef XRR_FX_GUARD_H
#define XRR_FX_GUARD_H
#include "fx_core.h"

/* above lim it bends, smoothly, and never reaches cap */
static inline float fx_knee(float x, float lim, float cap)
{
    float a = cfx_absf(x) - lim, k = cap - lim;
    if (a <= 0.f) return x;
    a /= k;
    a = lim + k * (a + a * a) / (1.f + a + a * a);                       /* slope 1 and no curvature where it begins */
    return x < 0.f ? -a : a;
}
/* a piece p: from lim on it is turned down, cap is never passed. gain: where it stands, 1 at the start; k: seconds of this piece; back: how soon the gain returns */
static inline void fx_guard(float *gain, float *p, float lim, float cap, float k, float back, int n)
{
    float was = *gain, top = fx_peak(p), g = top > lim ? lim / top : 1.f;
    if (g > was) g = was + (g - was) * (k < back ? k / back : 1.f);
    if (g > 0.9999f) g = 1.f;
    *gain = g;
    if (was >= 1.f && g >= 1.f) return;
    for (int i = 0; i < n; i++) {                                        /* an S from one gain to the next: a straight line has a corner at each end */
        float m = fx_mix(was, g, cfx_smoothstep((float)(i + 1) / (float)n));
        v2_put(p + 2 * i, v2_mul(v2_get(p + 2 * i), v2_all(m)));
    }
    if (top * (was > g ? was : g) > lim) for (int i = 0; i < 2 * n; i++) p[i] = fx_knee(p[i], lim, cap);
}
#endif
