/* fx_color.h -- ExtendRR: TREMOLO, JET, CRUSH and VOWEL: Color FX of this mod, played from the Beat FX controls.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The sound is the one of colorfx/cfx_dsp.h. A COLOR knob has two sides, LEVEL/DEPTH has one: 0 is the song, full is
 * the end of a side, and where the two sides differ BEAT says which. The cores set themselves by their knob every 16
 * frames; here that is done once per piece, with LEVEL as the knob, and their own count is held off (ctr).
 */
#ifndef XRR_FX_COLOR_H
#define XRR_FX_COLOR_H
#include "fx_filter.h"

static inline void color_knob(cfx_chase *k, int *ctr, float at, int n) { k->cur = k->target = at; *ctr = -n; }
/* another side: over in about 30 ms */
static inline float color_side(float at, float to, const struct fx_in *x, int n) { return at + (to - at) * cfx_clamp((float)n / (0.03f * x->sr), 0.f, 1.f); }

/* as loud as the song, whatever is in it: bands and combs hit one song and miss the next */
static inline void color_even(struct fx_even *v, const struct fx_in *x, const float *in, float *out, float least, float most, int n)
{
    fx_even_to(v, x, in, out, 0.f, least, most, n);
    for (int i = 0; i < n; i++) v2_put(out + 2 * i, v2_mul(v2_all(fx_next(&v->g)), v2_get(out + 2 * i)));
}

/* ================================= TREMOLO ================================== *
 * The volume goes up and down in a soft wave, loudest on the beat. LEVEL: how far down. BEAT: how long a wave is.
 * The Color FX runs free and has four speeds; this one is on the beat grid, at every BEAT. */
struct fx_st_trem { struct fx_ramp g; float last; };
static float fx_trem_wave(const struct fx_in *x, int n)                  /* 0 on the beat, 1 between two */
{
    float s, c, p = fx_phase(x, x->beats, n);
    cfx_sincos(2.f * CFX_PI * (p < 0.5f ? p : 1.f - p), &s, &c);
    return 0.5f - 0.5f * c;
}
static void fx_trem_begin(void *st, const struct fx_in *x, float *line)
{
    struct fx_st_trem *s = st;
    (void)line;
    s->last = fx_trem_wave(x, 0); s->g.v = 1.f - x->lv * s->last;
}
static void fx_trem_run(void *st, const struct fx_in *x, const float *in, float *out, int n)
{
    struct fx_st_trem *s = st;
    float off = (s->last - fx_trem_wave(x, 0)) * (1.f - (float)n / (0.006f * x->sr));      /* another BEAT, or the song jumped: over from where it was */
    s->last = fx_trem_wave(x, n) + off;
    fx_to(&s->g, 1.f - x->lv * s->last, n);
    for (int i = 0; i < n; i++) v2_put(out + 2 * i, v2_mul(v2_all(fx_next(&s->g)), v2_get(in + 2 * i)));
}

/* =================================== JET ==================================== *
 * A flanger whose place is set by hand. LEVEL: how far it has gone. BEAT: UP or DOWN. */
static const char *const FX_JET_PICK[2] = { "UP", "DOWN" };
struct fx_st_jet { cfx_jet j; struct fx_ramp mix; struct fx_even even; float at, came; };
static float fx_jet_at(const struct fx_in *x) { return x->pick ? -x->lv : x->lv; }
static void fx_jet_begin(void *st, const struct fx_in *x, float *line)
{
    struct fx_st_jet *s = st;
    memset(s, 0, sizeof *s);
    s->at = fx_jet_at(x);
    cfx_jet_init(&s->j, x->sr, 0.5f, line, (int)FX_LINE);
}
static void fx_jet_run(void *st, const struct fx_in *x, const float *in, float *out, int n)
{
    struct fx_st_jet *s = st;
    float own[2 * FX_PIECE];
    s->at = color_side(s->at, fx_jet_at(x), x, n);
    color_knob(&s->j.knob, &s->j.ctr, s->at, n);
    cfx_jet_ctrl(&s->j);
    s->j.a = s->j.eng = 1.f;                                             /* all of it: how much is heard goes by LEVEL, without steps */
    if (s->came < 1.f) for (int i = 0; i < n; i++) {                     /* its line is empty at first: a song that starts in it at once comes back as clicks */
        s->came = cfx_clamp(s->came + 1.f / (0.004f * x->sr), 0.f, 1.f);
        v2_put(own + 2 * i, v2_mul(v2_all(cfx_smoothstep(s->came)), v2_get(in + 2 * i)));
    } else fx_take(own, in, n);
    cfx_jet_process(&s->j, own, out, n);
    fx_to(&s->mix, cfx_smoothstep(cfx_clamp(8.f * x->lv, 0.f, 1.f)), n);
    for (int i = 0; i < n; i++) {
        fx_v2 dry = v2_get(in + 2 * i);
        v2_put(out + 2 * i, v2_mla(dry, v2_all(fx_next(&s->mix)), v2_sub(v2_get(out + 2 * i), dry)));
    }
    color_even(&s->even, x, in, out, 0.7f, 1.5f, n);
}

/* ================================== CRUSH =================================== *
 * Fewer and fewer steps, 16 bits down to 3, and from a fifth of LEVEL on fewer samples too. BEAT has nothing to say. */
static const char *const FX_CRUSH_PICK[1] = { "NOT USED" };
struct fx_st_crush { cfx_crush c; };
static void fx_crush_begin(void *st, const struct fx_in *x, float *line)
{
    struct fx_st_crush *s = st;
    (void)line;
    cfx_crush_init(&s->c, x->sr, 0.5f);
    s->c.peak = x->ref;                                                  /* the steps are measured by the song's peak: known already */
}
static void fx_crush_run(void *st, const struct fx_in *x, const float *in, float *out, int n)
{
    struct fx_st_crush *s = st;
    color_knob(&s->c.knob, &s->c.ctr, x->lv, n);
    cfx_crush_ctrl(&s->c);
    cfx_crush_process(&s->c, in, out, n);
}

/* ================================== VOWEL =================================== *
 * The song sings a vowel. LEVEL: from "ah" to the other one. BEAT: which one that is. Vowels, Q and levels are the Color
 * FX's; the filters are fx_filter.h's, which stay calm while the vowel moves. */
static const char *const FX_VOWEL_PICK[2] = { "AH TO EE", "AH TO OO" };
struct fx_st_vowel { struct fx_svf f[3]; struct fx_even even; struct fx_ramp mix; float at; };
static float fx_vowel_at(const struct fx_in *x) { return x->pick ? -x->lv : x->lv; }
static void fx_vowel_begin(void *st, const struct fx_in *x, float *line)
{
    struct fx_st_vowel *s = st;
    (void)line;
    memset(s, 0, sizeof *s);
    s->at = fx_vowel_at(x);
}
static void fx_vowel_run(void *st, const struct fx_in *x, const float *in, float *out, int n)
{
    struct fx_st_vowel *s = st;
    float w[2 * FX_PIECE], sum[2 * FX_PIECE];
    s->at = color_side(s->at, fx_vowel_at(x), x, n);
    float place = 2.f + 2.f * s->at, t;                                  /* 0 oo .. 2 ah .. 4 ee */
    int i0 = place >= 3.f ? 3 : place > 0.f ? (int)place : 0;
    t = place - (float)i0;
    memset(sum, 0, sizeof sum);
    for (int k = 0; k < 3; k++) {
        const float a = CFX_VOWEL_F[i0][k], b = CFX_VOWEL_F[i0 + 1][k];
        fx_svf_to(&s->f[k], a * cfx_exp2(t * cfx_log2(b / a)), 6.f, x->sr, n);
        fx_take(w, in, n);
        fx_svf_run(&s->f[k], SVF_BAND, w, n);
        fx_blend(sum, sum, w, CFX_VOWEL_MK * CFX_VOWEL_G[k], CFX_VOWEL_MK * CFX_VOWEL_G[k], n);
    }
    fx_to(&s->mix, cfx_smoothstep(cfx_clamp(3.f * cfx_absf(s->at), 0.f, 1.f)), n);
    for (int i = 0; i < n; i++) {
        fx_v2 dry = v2_get(in + 2 * i);
        v2_put(out + 2 * i, v2_mla(dry, v2_all(fx_next(&s->mix)), v2_sub(v2_get(sum + 2 * i), dry)));
    }
    color_even(&s->even, x, in, out, 0.3f, 2.5f, n);
}
#endif
