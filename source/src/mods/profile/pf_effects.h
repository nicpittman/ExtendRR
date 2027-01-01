/* pf_effects.h -- ExtendRR: every Color FX with its settings as heavy as they get, for work whose size is to be measured: pf_cal.c times each
 * alone, pf_load.c adds some of them to the sound thread.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_PF_EFFECTS_H
#define XRR_PF_EFFECTS_H
#include "../beatx/fx_list.h"
#include "../beatx/fx_unit.h"
#include "../colorfx/cfx_dsp.h"

#define FRAMES  64                               /* the player's block */
#define RATE    44100.f

/* Each Color FX as colorfx.c runs it, COLOR and PARAMETER full right: X(name, type, memory it needs, has a tempo) */
#define COLOR_FX(X) X("CRUSH", crush, 0, 0) X("SWEEP", sweep, 0, 1) X("SPACE", space, cfx_space_floats(RATE), 0) X("NOISE+", noise, 0, 0) X("PITCH+", pitch, cfx_pitch_floats(RATE), 0) \
    X("JET", jet, cfx_jet_floats(RATE), 0) X("GATE COMP", gcomp, 0, 1) X("FILTER ECHO", fecho, cfx_fecho_floats(RATE), 1) X("TREMOLO", trem, 0, 1) X("ZIP", zip, cfx_zip_floats(RATE), 1) \
    X("CLASSIC SWEEP", csweep, 0, 0) X("VOWEL", vowel, 0, 0)
static void init_noise(cfx_noise *x, float *mem, int cap) { (void)mem; (void)cap; cfx_noise_init(x, RATE, 1.f); cfx_noise_trim(x, CFX_NOISE_TRIM0); }
#define PLAIN(n) static void init_##n(cfx_##n *x, float *mem, int cap) { (void)mem; (void)cap; cfx_##n##_init(x, RATE, 1.f); }
#define WITH(n)  static void init_##n(cfx_##n *x, float *mem, int cap) { cfx_##n##_init(x, RATE, 1.f, mem, cap); }
PLAIN(crush) PLAIN(sweep) WITH(space) WITH(pitch) WITH(jet) PLAIN(gcomp) WITH(fecho) PLAIN(trem) WITH(zip) PLAIN(csweep) PLAIN(vowel)
#define tempo_crush(x) (void)0
#define tempo_space(x) (void)0
#define tempo_noise(x) (void)0
#define tempo_pitch(x) (void)0
#define tempo_jet(x) (void)0
#define tempo_csweep(x) (void)0
#define tempo_vowel(x) (void)0
#define tempo_sweep(x) cfx_sweep_bpm(x, 126.f)
#define tempo_gcomp(x) cfx_gcomp_bpm(x, 126.f)
#define tempo_fecho(x) cfx_fecho_bpm(x, 126.f)
#define tempo_trem(x) cfx_trem_bpm(x, 126.f)
#define tempo_zip(x) cfx_zip_bpm(x, 126.f)
enum {
#define X(name, n, m, t) K_##n,
    COLOR_FX(X)
#undef X
    K_N
};
static const char *const COLOR_NAME[K_N] = {
#define X(name, n, m, t) name,
    COLOR_FX(X)
#undef X
};
union color {
#define X(name, n, m, t) cfx_##n n;
    COLOR_FX(X)
#undef X
};
static void color_begin(int k, union color *u, float *mem, int cap)
{
    switch (k) {
#define X(name, n, m, t) case K_##n: { int need = m; init_##n(&u->n, mem, need < cap ? need : cap); tempo_##n(&u->n); cfx_##n##_param(&u->n, 1.f, 1); break; }
    COLOR_FX(X)
#undef X
    default: break;
    }
}
static void color_run(int k, union color *u, const float *in, float *out)
{
    switch (k) {
#define X(name, n, m, t) case K_##n: cfx_##n##_set(&u->n, 1.f); cfx_##n##_param(&u->n, 1.f, 0); cfx_##n##_process(&u->n, in, out, FRAMES); break;
    COLOR_FX(X)
#undef X
    default: break;
    }
}
#endif
