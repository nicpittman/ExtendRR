/* fx_filter.h -- ExtendRR: the filter every filter of the FX page is made of, and what keeps it as loud as the song.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A state-variable filter, two poles a stage: what it remembers are the two values inside it, not old samples, so
 * it stays calm while its frequency runs. Its four factors go in a straight line from piece to piece,
 * the frequency itself moves along pitch: whoever calls fx_svf_to works in octaves. Sound is
 * interleaved stereo here, in place.
 */
#ifndef XRR_FX_FILTER_H
#define XRR_FX_FILTER_H
#include "fx_core.h"

enum { SVF_LOW, SVF_HIGH, SVF_BAND };                                    /* BAND: 0 dB in the middle */
#define FLAT4A 0.5412f                                                   /* the two Q of a flat filter of four poles */
#define FLAT4B 1.3066f

struct fx_svf { float c[4], d[4], z1[2], z2[2], hz, q; int runs; };      /* a1 a2 a3 k, their step a frame */

/* before each piece: where it should be at its end */
static inline void fx_svf_to(struct fx_svf *f, float hz, float q, float sr, int n)
{
    if (hz == f->hz && q == f->q) { v4_put(f->d, v4_all(0.f)); return; }
    float s, c, g, k = 1.f / q, t[4];
    cfx_sincos(CFX_PI * cfx_clamp(hz, 2.f, 0.45f * sr) / sr, &s, &c);
    g = s / c;
    t[0] = 1.f / (1.f + g * (g + k)); t[1] = g * t[0]; t[2] = g * t[1]; t[3] = k;
    f->hz = hz; f->q = q;
    if (!f->runs) { f->runs = 1; memcpy(f->c, t, sizeof t); v4_put(f->d, v4_all(0.f)); return; }
    v4_put(f->d, v4_mul(v4_sub(v4_get(t), v4_get(f->c)), v4_all(1.f / (float)n)));
}
/* a high-pass on its way down: slower than its own swing, or old bass is still in it and the gain is still up when it is open.
 * 420 Hz to 100 in 30 ms, to 30 in 120 */
static inline float fx_opens(const struct fx_svf *f, float hz, float sr, int n)
{
    float least = f->hz * (1.f - 0.25f * f->hz * (float)n / sr);
    return hz < least ? least : hz;
}
static inline void fx_svf_run(struct fx_svf *f, const int kind, float *x, int n)
{
    fx_v2 z1 = v2_get(f->z1), z2 = v2_get(f->z2);
    fx_v4 c = v4_get(f->c);
    const fx_v4 d = v4_get(f->d);
    const fx_v2 tiny = v2_all(FX_TINY);
    if (f->runs == 1) { f->runs = 2; z2 = v2_get(x); }                   /* as if this value had been there for long: no jolt when it comes in */
    for (int i = 0; i < n; i++) {
        c = v4_add(c, d);
        fx_v2 in = v2_get(x + 2 * i), v3 = v2_sub(in, z2);
        fx_v2 v1 = V2_MLA_AT(V2_MUL_AT(z1, c, 0), v3, c, 1), v2 = V2_MLA_AT(V2_MLA_AT(z2, z1, c, 1), v3, c, 2);
        z1 = v2_add(v2_sub(v2_add(v1, v1), z1), tiny); z2 = v2_add(v2_sub(v2_add(v2, v2), z2), tiny);
        v2_put(x + 2 * i, kind == SVF_LOW ? v2 : kind == SVF_BAND ? V2_MUL_AT(v1, c, 3) : v2_sub(V2_MLS_AT(in, v1, c, 3), v2));
    }
    v2_put(f->z1, z1); v2_put(f->z2, z2); v4_put(f->c, c);
}

/* How loud, about as an ear weighs it: the loudness standard (BS.1770) with one-pole filters. Treble counts 4 dB more, deep bass less. */
struct fx_ear { float a[2], b[2], t[2], e; };
static inline float fx_ear_run(struct fx_ear *r, const float *x, float sr, float over, int n)
{
    const fx_v2 pole = v2_all(6.2831853f * 38.f / sr), high = v2_all(fx_pole(1700.f, sr)), more = v2_all(0.585f), tiny = v2_all(FX_TINY);
    fx_v2 a = v2_get(r->a), b = v2_get(r->b), t = v2_get(r->t), s = v2_all(0.f);
    for (int i = 0; i < n; i++) {
        fx_v2 h = v2_sub(v2_get(x + 2 * i), a);
        a = v2_add(v2_mla(a, pole, h), tiny);
        fx_v2 k = v2_sub(h, b);
        b = v2_add(v2_mla(b, pole, k), tiny);
        fx_v2 u = v2_sub(k, t);
        t = v2_add(v2_mla(t, high, u), tiny);
        k = v2_mla(k, more, u);
        s = v2_mla(s, k, k);
    }
    float p[2];
    v2_put(r->t, t); v2_put(r->a, a); v2_put(r->b, b); v2_put(p, s);
    r->e += ((p[0] + p[1]) / (float)n - r->e) * (float)n / (over * sr);
    return r->e;
}
/* The gain that makes the effect as loud as the song. From their relation, not their level: the song's own loud and
 * quiet stay as they are. It looks at the last 0.3 s, while LEVEL turns only at the last few ms. rest = loudness of something else
 * that is added; least .. most = how far it may go; at LEVEL 0 it is 1. */
struct fx_even { struct fx_ear dry, wet; struct fx_ramp g; float lv, rush; };
static inline void fx_even_to(struct fx_even *v, const struct fx_in *x, const float *dry, const float *wet, float rest, float least, float most, int n)
{
    if (v->g.v <= 0.f) { v->g.v = 1.f; v->lv = x->lv; }                  /* the first piece */
    v->rush = cfx_clamp(v->rush * (1.f - (float)n / (0.06f * x->sr)) + 20.f * cfx_absf(x->lv - v->lv), 0.f, 10.f); v->lv = x->lv;
    float over = 0.3f / (1.f + v->rush), d = fx_ear_run(&v->dry, dry, x->sr, over, n), w = fx_ear_run(&v->wet, wet, x->sr, over, n), nil = 1e-6f * x->ref * x->ref, g;
    d = d > rest ? d - rest : 0.f;
    g = cfx_clamp(fx_sqrt((d + nil) / (w + nil)), least, 1.f + (most - 1.f) * (x->lv < 0.2f ? 5.f * x->lv : 1.f));
    fx_to(&v->g, v->g.v + (g - v->g.v) * (float)n / ((g < v->g.v ? 0.008f : 0.04f) * x->sr), n);        /* down quickly: when a filter opens again it must not be loud */
}

/* where in a wave of so many beats the song is, n frames into this piece, 0 .. 1; waves start on the grid */
static inline float fx_phase(const struct fx_in *x, float beats, int n)
{
    double p = (x->pos + (double)x->step * n) / (double)beats;
    float f = (float)(p - (double)(int)p);
    return f < 0.f ? f + 1.f : f;
}
/* a value that follows another one within about 10 ms, quicker in a short wave: no edges where a wave starts again */
static inline float fx_after(float v, float to, const struct fx_in *x, int n)
{
    float t = 0.010f, w = x->beats * 7.5f / x->bpm;                      /* an eighth of the wave, in seconds */
    if (w < t) t = w;
    float k = (float)n / (t * x->sr);
    return v + (to - v) * (k > 1.f ? 1.f : k);
}
#endif
