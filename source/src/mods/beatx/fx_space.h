/* fx_space.h -- ExtendRR: SPACE, a hall. As an echo and a plain reverb the page has the player's own.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The song's bass (below about 120 Hz) stays as it is: dry, in the middle, full.
 */
#ifndef XRR_FX_SPACE_H
#define XRR_FX_SPACE_H
#include "fx_hall.h"

static inline void fx_wet_add(struct fx_ramp *g, const float *l, const float *r, float *out, int n)
{
    for (int i = 0; i < n; i++) v2_put(out + 2 * i, v2_mla(v2_get(out + 2 * i), v2_from(&l[i], &r[i]), v2_all(fx_next(g))));
}

/* ================================== SPACE ================================== *
 * LEVEL: from a short room behind the song to a hall of 6 s in front of it. The song gives way as the
 * hall grows, its bass does not. BEAT: how long it rings. */
struct fx_st_space { struct fx_hall h; struct fx_two dry; struct fx_ramp wet; float size, lv, to_wet, to_dry; };
static const char *const FX_SPACE_PICK[3] = { "SHORT", "MEDIUM", "LONG" };
static const float FX_SPACE_SIZE[3] = { 0.4f, 1.f, 1.8f };

static float fx_space_tail(float L, float size) { return 1.3f * cfx_exp2(2.2f * L) * size; }        /* MEDIUM: 1.3 .. 6 s */
static void fx_space_values(struct fx_st_space *st, const struct fx_in *x)
{
    float L = x->lv, s, c;
    if (L == st->lv && st->size == FX_SPACE_SIZE[x->pick] && st->h.t60 > 0.f) return;         /* nobody moves anything */
    s = FX_SPACE_SIZE[x->pick] - st->size;                               /* another BEAT: the walls move for about 100 ms */
    st->size = cfx_absf(s) < 1e-3f || st->h.t60 <= 0.f ? FX_SPACE_SIZE[x->pick] : st->size + s * (float)FX_PIECE / (0.03f * x->sr);
    st->lv = L; st->h.t60 = fx_space_tail(L, st->size);
    cfx_sincos(0.5f * CFX_PI * L * (1.f - 0.24f * L), &s, &c);
    st->to_dry = c * (1.f - 0.3f * L * (1.f - L));                             /* a little earlier than the hall comes: the limiter has less to do */
    s = 2.6f * fx_sqrt(L * (2.f - L)) * (L < 0.125f ? 8.f * L : 1.f);    /* there early: at 25 % it is heard already */
    st->to_wet = s / fx_sqrt(st->h.t60);                                 /* a longer tail holds more sound: evened out */
}
static void fx_space_begin(void *st, const struct fx_in *x, float *line)
{
    struct fx_st_space *s = st;
    memset(s, 0, sizeof *s);
    fx_space_values(s, x);
    fx_hall_start(&s->h, line, x->sr, s->h.t60);
    s->wet.v = s->to_wet; s->dry.high.v = s->to_dry; s->dry.low.v = 1.f;
    s->dry.pole = fx_pole(120.f, x->sr);
}
static void fx_space_run(void *st, const struct fx_in *x, const float *in, float *out, int n)
{
    struct fx_st_space *s = st;
    float l[FX_PIECE], r[FX_PIECE], wl[FX_PIECE], wr[FX_PIECE];
    fx_space_values(s, x);
    fx_to(&s->wet, s->to_wet, n); fx_to(&s->dry.high, s->to_dry, n); fx_to(&s->dry.low, 1.f, n);
    fx_split(in, l, r, n);
    fx_hall_run(&s->h, l, r, wl, wr, n, x->sr);
    fx_two_run(&s->dry, in, out, n);
    fx_wet_add(&s->wet, wl, wr, out, n);
}
#endif
