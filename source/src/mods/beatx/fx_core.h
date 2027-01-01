/* fx_core.h -- ExtendRR: what the effects of the FX page are built from.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * An effect is a start and a run function (struct fx_def). fx_unit.c calls run for a piece of at
 * most FX_PIECE frames and does the rest for all of them: ON and OFF, the fades, the change to
 * another effect, LEVEL 0, bad numbers, the limit on peaks. So an effect only says how it sounds
 * at LEVEL lv: next to 0 as good as the plain song, 1 = all of it.
 *
 * Sound thread: no locks, no allocation, no files, no log, no libm (cfx_dsp.h has what is needed).
 */
#ifndef XRR_FX_CORE_H
#define XRR_FX_CORE_H
#include "../colorfx/cfx_dsp.h"
#include "../../core/fx_vec.h"

#define FX_PIECE  16                     /* frames; values are worked out once per piece and glide in between */
#define FX_LINE   81920u                 /* floats of memory an effect gets: the hall's */
#define FX_TINY   1e-18f                 /* added where a loop would otherwise fade into denormal numbers */
#define FX_STATE  1024                   /* bytes for an effect's own values */
#define FX_SPEEDS 6                      /* chops of 1/2, 1/4, 1/8, 1/8 triplet, 1/16, 1/32 */

struct fx_in {
    float sr, lv;                        /* sample rate; LEVEL at the end of the piece, already smooth */
    float beats;                         /* BEAT as a length, in beats */
    int   pick, speed;                   /* BEAT as a choice; the speed set by hand, 0 .. FX_SPEEDS - 1, for the BEAT that has it */
    float bpm, step;                     /* tempo as heard; beats per frame */
    double pos;                          /* position in beats at the first frame; whole = on the beat, multiple of 4 = first of a bar */
    int   grid;                          /* 0: the song has no beat grid, pos only counts on */
    float share;                         /* how much of the song goes through it, 0 = it was switched off: for one that makes sound itself */
    float ref;                           /* the song's peak of the last seconds: at TRIM 12 o'clock a loud song is only at 0.23 here */
};

#define FX_ZERO 0.01f                    /* LEVEL at 0: a knob may stop a hair above it */
struct fx_def {
    const char *name;
    void (*start)(void *st, const struct fx_in *x, float *line);        /* line: FX_LINE floats, not cleared */
    void (*run)(void *st, const struct fx_in *x, const float *in, float *out, int n);
    uint8_t tail;                        /* 1: rings on after OFF (it gets silence then) */
    uint8_t picks, first, manual;        /* BEAT chooses one of so many, and starts with this one; 0 = BEAT is a length. manual: at this one the speed is set by hand, 0 = none */
    const char *const *pick;             /* their names */
    uint8_t zero;                        /* 1: it makes sound itself, and LEVEL has to be at 0 once before it does (fx_ctl.c) */
    float (*far)(const void *st);        /* it has a course of its own from ON on: how far it is, 0 .. 1. It runs on while LEVEL is at 0 */
};

static inline float fx_mix(float a, float b, float t) { return a + (b - a) * t; }
static inline float fx_sqrt(float x) { return x > 1e-30f ? cfx_exp2(0.5f * cfx_log2(x)) : 0.f; }
static inline float fx_pole(float hz, float sr) { return 1.f - cfx_exp(-2.f * CFX_PI * hz / sr); }     /* factor of a one-pole low-pass */
static inline float fx_sin1(float turn)                                  /* sin(2 pi turn), turn 0 .. 1 */
{
    float s, c, sg = 1.f;
    if (turn >= 0.5f) { turn -= 0.5f; sg = -1.f; }
    cfx_sincos(2.f * CFX_PI * turn, &s, &c);
    return sg * s;
}
/* a value that glides over a piece */
struct fx_ramp { float v, d; };
static inline void fx_to(struct fx_ramp *r, float target, int n) { r->d = (target - r->v) / (float)n; }
static inline float fx_next(struct fx_ramp *r) { return r->v += r->d; }
/* the loops over four values at once work on whole pieces: arrays are FX_PIECE long, values past n count for nothing */
#define EACH4(i, n) for (int i = 0; i < (n); i += 4)
static inline void fx_copy(float *to, const float *from)                 /* FX_PIECE values */
{
    fx_v4 a = v4_get(from), b = v4_get(from + 4), c = v4_get(from + 8), d = v4_get(from + 12);
    v4_put(to, a); v4_put(to + 4, b); v4_put(to + 8, c); v4_put(to + 12, d);
}
static inline void fx_split(const float *lr, float *l, float *r, int n) { EACH4(i, n) { fx_v4 a, b; v4_split(lr + 2 * i, &a, &b); v4_put(l + i, a); v4_put(r + i, b); } }
/* whole pieces of stereo sound: always FX_PIECE frames, unused ones are 0 */
static inline void fx_take(float *piece, const float *lr, int n)
{
    if (n == FX_PIECE) { fx_copy(piece, lr); fx_copy(piece + FX_PIECE, lr + FX_PIECE); return; }
    memset(piece, 0, 2 * FX_PIECE * sizeof *piece); memcpy(piece, lr, (size_t)n * 8);
}
static inline void fx_give(float *lr, const float *piece, int n)
{
    if (n == FX_PIECE) { fx_copy(lr, piece); fx_copy(lr + FX_PIECE, piece + FX_PIECE); } else memcpy(lr, piece, (size_t)n * 8);
}
static inline float fx_energy(const float *x)                            /* sum of squares; a bad number anywhere makes it bad */
{
    fx_v4 e = v4_all(0.f);
    for (int i = 0; i < 2 * FX_PIECE; i += 8) { fx_v4 a = v4_get(x + i), b = v4_get(x + i + 4); e = v4_mla(v4_mla(e, a, a), b, b); }
    return v4_sum(e);
}
static inline float fx_peak(const float *x)
{
    fx_v4 m = v4_all(0.f);
    for (int i = 0; i < 2 * FX_PIECE; i += 8) m = v4_max(m, v4_max(v4_abs(v4_get(x + i)), v4_abs(v4_get(x + i + 4))));
    return v4_top(m);
}
/* sum + in x a gain that goes from a (before the piece) to b (at frame n) */
static inline void fx_blend(float *out, const float *sum, const float *in, float a, float b, int n)
{
    float d = (b - a) / (float)n, s[4] = { a + d, a + d, a + 2.f * d, a + 2.f * d };
    fx_v4 g = v4_get(s);
    const fx_v4 dd = v4_all(2.f * d);
    for (int i = 0; i < 2 * n; i += 8) {
        fx_v4 h = v4_add(g, dd);
        v4_put(out + i, v4_mla(v4_get(sum + i), v4_get(in + i), g)); v4_put(out + i + 4, v4_mla(v4_get(sum + i + 4), v4_get(in + i + 4), h));
        g = v4_add(h, dd);
    }
}
static inline float fx_soft(float x)                                     /* small sounds pass as they are, nothing above 1 comes out */
{
    x = cfx_clamp(x, -1.5f, 1.5f);
    return x * (1.f - x * x * (4.f / 27.f));
}
/* the song at two gains: the bass and the rest. Both 1 = the song itself */
struct fx_two { struct fx_ramp low, high; float pole, z[2]; };
static inline void fx_two_run(struct fx_two *t, const float *in, float *out, int n)
{
    const fx_v2 pole = v2_all(t->pole), tiny = v2_all(FX_TINY);
    fx_v2 y = v2_get(t->z);
    for (int i = 0; i < n; i++) {
        fx_v2 x = v2_get(in + 2 * i);
        y = v2_add(v2_mla(y, pole, v2_sub(x, y)), tiny);
        v2_put(out + 2 * i, v2_mla(v2_mul(v2_all(fx_next(&t->low)), y), v2_all(fx_next(&t->high)), v2_sub(x, y)));
    }
    v2_put(t->z, y);
}
static const float FX_NIL[2 * FX_PIECE];                                 /* silence */
/* between b and c (t = 0 .. 1), through four points */
static inline float fx_cubic(float a, float b, float c, float d, float t)
{
    float k1 = 0.5f * (c - a), k2 = a - 2.5f * b + 2.f * c - 0.5f * d, k3 = 0.5f * (d - a) + 1.5f * (b - c);
    return b + t * (k1 + t * (k2 + t * k3));
}
/* two-pole filter, both channels, its values stay between pieces (cfx_dsp.h's formulas) */
static inline void fx_bq_run(cfx_bq *q, float *l, float *r, int n)
{
    const fx_v2 b0 = v2_all(q->b0), b1 = v2_all(q->b1), b2 = v2_all(q->b2), a1 = v2_all(q->a1), a2 = v2_all(q->a2), tiny = v2_all(FX_TINY);
    fx_v2 p = v2_from(&q->z1l, &q->z1r), s = v2_from(&q->z2l, &q->z2r);
    for (int i = 0; i < n; i++) {
        fx_v2 x = v2_from(&l[i], &r[i]), y = v2_mla(p, b0, x);
        p = v2_add(v2_add(v2_mls(v2_mul(b1, x), a1, y), s), tiny);
        s = v2_mls(v2_mul(b2, x), a2, y);
        v2_to(y, &l[i], &r[i]);
    }
    v2_to(p, &q->z1l, &q->z1r); v2_to(s, &q->z2l, &q->z2r);
}
#endif
