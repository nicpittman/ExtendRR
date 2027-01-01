/* fx_riser.h -- ExtendRR: NOISE RISER, noise that is heard through a long hall, with a tremolo in time with the song.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The noise riser with its tremolo is Asis Aziz's work: pull request 10 of RRMODS, src/mods/riser. The noise and the hall are those of
 * the mod `riser` (riser_dsp.h) as they are; the tremolo is made anew for this page: its speed is a length in beats and it stands on the
 * song's grid, loudest on the beat.
 *
 * LEVEL: how loud. The song itself stays as it is. BEAT: the tremolo, OFF at first. OFF stops the noise, the
 * hall rings out. It is as loud as the song asks for, as NOISE UP is, at the most as that one at its top; it falls only slowly in a break,
 * and where no song is there is no riser.
 * LEVEL has to be at zero once before anything is heard of it: fx_ctl.c (fx_def.zero).
 */
#ifndef XRR_FX_RISER_H
#define XRR_FX_RISER_H
#include "fx_filter.h"
#include "../riser/riser_dsp.h"

static const char *const FX_RISER_PICK[5] = { "OFF", "1 BEAT", "1/2 BEAT", "1/4 BEAT", "1/8 BEAT" };
static const float FX_RISER_LEN[5] = { 0.f, 1.f, 0.5f, 0.25f, 0.125f };
#define FX_RISER_CEIL (-6.f)             /* dB: what riser_dsp.h makes at the most, before it is brought to the song's height */
#define FX_RISER_LOUD 2.2f               /* times the song's loudness: at full 1.4 dB under the song, NOISE UP at its top is 0.6 dB over it (host_fx_test.c) */
#define FX_RISER_KEEP 20.f               /* seconds in which it follows the song down: a break is quieter, and that is where it is wanted */
#define FX_RISER_STEP 0.12f              /* the tremolo in one piece at the most: a jump in the song, or another speed, is no edge */
struct fx_st_riser { riser_t r; struct fx_ear ear; struct fx_ramp g; float song, trem; };
_Static_assert(CFX_CTRL == FX_PIECE, "riser_dsp.h works in the same pieces");

static void fx_riser_begin(void *st, const struct fx_in *x, float *line)
{
    struct fx_st_riser *s = st;
    memset(s, 0, sizeof *s);
    riser_init_fc(&s->r, x->sr, FX_RISER_CEIL, RISER_FC, line, (int)FX_LINE);
    s->trem = 1.f;
}
/* how open the tremolo is at this place of the song */
static inline float fx_riser_trem(const struct fx_in *x, int n)
{
    float len = FX_RISER_LEN[x->pick], t;
    if (len <= 0.f) return 1.f;
    t = fx_phase(x, len, n); t = t < 0.5f ? 2.f * t : 2.f - 2.f * t;
    return 1.f - t * t * (3.f - 2.f * t);
}
static void fx_riser_run(void *st, const struct fx_in *x, const float *in, float *out, int n)
{
    struct fx_st_riser *s = st;
    float w[2 * FX_PIECE], d = fx_riser_trem(x, n) - s->trem, e;
    memset(w, 0, sizeof w);
    riser_set(&s->r, x->share > 0.f ? x->lv : 0.f);                      /* switched off: no new noise, the hall goes on */
    riser_process(&s->r, w, n);
    if (x->share > 0.f) { e = fx_ear_run(&s->ear, in, x->sr, 0.3f, n); s->song += (e - s->song) * (float)n / ((e > s->song ? 1.f : FX_RISER_KEEP) * x->sr); }
    s->trem += d > FX_RISER_STEP ? FX_RISER_STEP : d < -FX_RISER_STEP ? -FX_RISER_STEP : d;
    fx_to(&s->g, FX_RISER_LOUD * fx_sqrt(s->song) * s->trem, n);
    for (int i = 0; i < n; i++) v2_put(out + 2 * i, v2_mla(v2_get(in + 2 * i), v2_all(fx_next(&s->g)), v2_get(w + 2 * i)));
}
#endif
