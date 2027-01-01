/* fx_tone.h -- ExtendRR: NOISE UP, FILTER and PHONE.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All of the song goes through these filters, nothing is mixed in beside it: song and filtered song
 * together would hollow each other out. At LEVEL 0 the filters stand wide open, the high-pass far below the
 * bass: near it, its phase alone would raise the peaks and the limit on them would turn the song down.
 */
#ifndef XRR_FX_TONE_H
#define XRR_FX_TONE_H
#include "fx_filter.h"

/* ================================= NOISE UP ================================= *
 * ON starts one rise: noise comes in low and dull, climbs and gets louder, and in the upper half the song loses its bass
 * (two gentle shelves: a steep high-pass turns the bass's phase, and the peaks it makes would push the whole song down).
 * At the top it holds until OFF; then noise and filter are gone at once, for the drop. BEAT: how long the rise takes. It ends
 * on a beat, so it may be up to half a beat longer or shorter. LEVEL: how strong it gets, at any moment.
 * The noise is as loud as the song asks for, and does not fall with it into a break. */
static const char *const FX_NOISE_PICK[4] = { "4 BEATS", "8 BEATS", "16 BEATS", "32 BEATS" };
static const float FX_NOISE_LEN[4] = { 4.f, 8.f, 16.f, 32.f };
struct fx_st_noise { struct fx_two bass[2]; struct fx_svf low, top[2]; struct fx_even even; struct fx_ramp g; uint32_t rnd[2]; double far; float pace, song; int pick; };      /* far: a float loses 9 ms on 32 beats */

static void fx_noise_begin(void *st, const struct fx_in *x, float *line)
{
    struct fx_st_noise *s = st;
    (void)line; (void)x;
    memset(s, 0, sizeof *s);
    s->rnd[0] = 0x9e3779b9u; s->rnd[1] = 0x7f4a7c15u; s->pick = -1;
    for (int i = 0; i < 2; i++) s->bass[i].low.v = s->bass[i].high.v = 1.f;
}
static float fx_noise_far(const void *st) { return (float)((const struct fx_st_noise *)st)->far; }
/* what is left of the way, so that it ends on a beat; another BEAT on the way: the rest goes at its pace */
static float fx_noise_pace(const struct fx_in *x, float far)
{
    double end = x->pos + (double)((1.f - far) * FX_NOISE_LEN[x->pick]) + 0.5, beat = (double)(int)end;
    if (beat > end) beat -= 1.0;                                         /* below 0 (int) goes up */
    float left = (float)(beat - x->pos);
    return (1.f - far) / (left > 0.25f ? left : 0.25f);
}
/* how loud this noise is for an ear at one and the same gain, along the way (measured, K-weighted energy): brightest in the middle */
static inline float fx_noise_ear(float r)
{
    float up = 0.2f + 5.7f * r, down = 7.4f - 6.f * r;
    if (up > 3.5f) up = 3.5f;
    if (down < 1.8f) down = 1.8f;
    return up < down ? up : down;
}
static void fx_noise_run(void *st, const struct fx_in *x, const float *in, float *out, int n)
{
    struct fx_st_noise *s = st;
    float L = x->lv, w[2 * FX_PIECE], r, d, hz, a;
    if (x->pick != s->pick) { s->pick = x->pick; s->pace = fx_noise_pace(x, (float)s->far); }
    s->far += (double)(s->pace * x->step) * n;
    if (s->far > 1.) s->far = 1.;
    r = (float)s->far;
    hz = 600.f * cfx_exp2(4.3f * r);                                     /* 600 Hz .. 12 kHz */
    d = r > 0.5f ? 2.f * r - 1.f : 0.f; d *= d * L * (0.5f + 0.5f * L);  /* how far the bass is gone; it goes late, when the noise can fill its place */
    for (int i = 0; i < 2; i++) {
        s->bass[i].pole = fx_pole(120.f * cfx_exp2(1.74f * d), x->sr);
        fx_to(&s->bass[i].low, cfx_exp2(-3.f * d) - 0.125f * d, n); fx_to(&s->bass[i].high, 1.f, n);
    }
    fx_svf_to(&s->low, 0.4f * hz, 0.8f, x->sr, n);
    fx_svf_to(&s->top[0], hz, 0.7f, x->sr, n); fx_svf_to(&s->top[1], hz, 2.f, x->sr, n);

    fx_two_run(&s->bass[0], in, out, n); fx_two_run(&s->bass[1], out, out, n);
    for (int i = 0; i < 2 * n; i++) w[i] = cfx_noise_rnd(&s->rnd[i & 1]);
    fx_svf_run(&s->low, SVF_HIGH, w, n); fx_svf_run(&s->top[0], SVF_LOW, w, n); fx_svf_run(&s->top[1], SVF_LOW, w, n);

    float share = 0.48f * L * (1.5f - 0.5f * L) * r * (0.5f + 0.5f * r), e = s->even.dry.e;   /* of the song's loudness */
    s->song += (e - s->song) * (float)n / ((e > s->song ? 1.f : 8.f) * x->sr);
    a = share * fx_sqrt(s->song);
    fx_to(&s->g, a * fx_sqrt(1.35f * x->sr / (hz * fx_noise_ear(r))), n);
    fx_even_to(&s->even, x, in, out, 1.8f * a * a, 0.7f, 1.6f, n);
    for (int i = 0; i < n; i++) {
        float g = fx_next(&s->even.g);
        v2_put(out + 2 * i, v2_mla(v2_mul(v2_all(g), v2_get(out + 2 * i)), v2_all(fx_next(&s->g)), v2_get(w + 2 * i)));
    }
}

/* ================================== FILTER ================================== *
 * The Beat FX FILTER of a Pioneer mixer: the cut-off goes up and down with the beat. A low-pass that is open on the beat, closing, and
 * open again on the next. LEVEL: how far it closes and how much it sings. BEAT: how long one such wave is. What lies under 200 Hz is
 * never touched, and what the filter takes away is gone: nothing turns the rest up for it. */
struct fx_st_sweep { struct fx_svf f[2]; float wave; };

static void fx_sweep_begin(void *st, const struct fx_in *x, float *line) { (void)x; (void)line; memset(st, 0, sizeof(struct fx_st_sweep)); }
static void fx_sweep_run(void *st, const struct fx_in *x, const float *in, float *out, int n)
{
    struct fx_st_sweep *s = st;
    float L = x->lv, p = fx_phase(x, x->beats, n), hz;
    s->wave = fx_after(s->wave, p < 0.5f ? cfx_smoothstep(2.f * p) : cfx_smoothstep(2.f - 2.f * p), x, n);
    hz = 17000.f * cfx_exp2(-(6.f * L * (1.6f - 0.6f * L)) * s->wave);   /* down to 266 Hz; at half LEVEL already four octaves */
    fx_svf_to(&s->f[0], hz, FLAT4A, x->sr, n); fx_svf_to(&s->f[1], hz, FLAT4B + 1.7f * L, x->sr, n);
    fx_copy(out, in); fx_copy(out + FX_PIECE, in + FX_PIECE);
    fx_svf_run(&s->f[0], SVF_LOW, out, n); fx_svf_run(&s->f[1], SVF_LOW, out, n);
}

/* ================================== PHONE =================================== *
 * LEVEL: from the full song to one that comes out of something small. BEAT: out of what. The band is cut before
 * the soft curve, and the curve is kept where it only bends: three times the band is the highest it makes. */
static const char *const FX_PHONE_PICK[3] = { "NEXT DOOR", "RADIO", "PHONE" };
static const struct { float low, high, sing, dirt, narrow, most; } FX_PHONE[3] = {
    {   3.f,  260.f, 0.9f, 0.f, 0.3f, 1.2f },                            /* through a wall: only what walls let through */
    { 260.f, 5000.f, 1.3f, 0.8f, 0.6f, 2.0f },
    { 420.f, 3000.f, 2.2f, 1.4f, 1.0f, 2.0f },
};
struct fx_st_phone { struct fx_svf low[2], high[2]; struct fx_even even; struct fx_ramp dirt, narrow; float at[6]; };

static void fx_phone_begin(void *st, const struct fx_in *x, float *line)
{
    struct fx_st_phone *s = st;
    (void)line;
    memset(s, 0, sizeof *s);
    memcpy(s->at, &FX_PHONE[x->pick], sizeof s->at);
    s->at[0] = cfx_log2(s->at[0] / 3.f); s->at[1] = cfx_log2(s->at[1] / 18000.f);
    s->narrow.v = 0.f; s->dirt.v = 0.05f;
}
static void fx_phone_run(void *st, const struct fx_in *x, const float *in, float *out, int n)
{
    struct fx_st_phone *s = st;
    float L = x->lv, k = L * (1.5f - 0.5f * L), to[6], glide = (float)n / (0.03f * x->sr);
    memcpy(to, &FX_PHONE[x->pick], sizeof to);
    to[0] = cfx_log2(to[0] / 3.f); to[1] = cfx_log2(to[1] / 18000.f);   /* octaves from wide open */
    for (int i = 0; i < 6; i++) s->at[i] += (to[i] - s->at[i]) * glide;  /* another BEAT: it moves over */
    float low = fx_opens(&s->low[0], 3.f * cfx_exp2(k * s->at[0]), x->sr, n), high = 18000.f * cfx_exp2(k * s->at[1]), q = fx_mix(0.71f, s->at[2], k);
    fx_svf_to(&s->low[0], low, 0.71f, x->sr, n);  fx_svf_to(&s->low[1], low, q, x->sr, n);
    fx_svf_to(&s->high[0], high, 0.71f, x->sr, n); fx_svf_to(&s->high[1], high, q, x->sr, n);
    fx_to(&s->narrow, 0.5f * L * s->at[4], n);
    fx_to(&s->dirt, (0.05f + L * s->at[3]) / x->ref, n);

    for (int i = 0; i < n; i++) {                                        /* small things have one speaker */
        float m = fx_next(&s->narrow) * (in[2 * i + 1] - in[2 * i]);
        out[2 * i] = in[2 * i] + m; out[2 * i + 1] = in[2 * i + 1] - m;
    }
    fx_svf_run(&s->low[0], SVF_HIGH, out, n);
    fx_svf_run(&s->high[0], SVF_LOW, out, n); fx_svf_run(&s->high[1], SVF_LOW, out, n);
    for (int i = 0; i < n; i++) {
        float d = fx_next(&s->dirt), u = 1.f / d;
        out[2 * i] = u * fx_soft(d * out[2 * i]); out[2 * i + 1] = u * fx_soft(d * out[2 * i + 1]);
    }
    fx_svf_run(&s->low[1], SVF_HIGH, out, n);
    fx_even_to(&s->even, x, in, out, 0.f, 0.5f, s->at[5], n);
    for (int i = 0; i < n; i++) v2_put(out + 2 * i, v2_mul(v2_all(fx_next(&s->even.g)), v2_get(out + 2 * i)));
}
#endif
