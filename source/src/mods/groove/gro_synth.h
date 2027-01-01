/* gro_synth.h -- ExtendRR: the groovebox: what its sounds are calculated with: filters, envelopes, oscillators and the one small
 * room they all stand in. Plain C, only for gro_kit.c and gro_stab.c. All of it runs on the own thread, a slice at a time.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_GRO_SYNTH_H
#define XRR_GRO_SYNTH_H
#include <math.h>
#include <string.h>
#include "gro_int.h"

#define PI2 6.2831853f
/* ---- a filter with a low, a band and a high end. Its place is set once, or every few samples where it moves ---- */
struct flt { float g, k, a, lo, bd, low, band, high; };
static inline void flt_set(struct flt *f, float hz, float q)
{
    f->g = tanf(PI2 / 2 * (hz > 20000 ? 20000 : hz) / GRO_RATE); f->k = 1 / q; f->a = 1 / (1 + f->g * (f->g + f->k));
}
static inline void flt_run(struct flt *f, float x)
{
    f->high = (x - (f->k + f->g) * f->bd - f->lo) * f->a; f->band = f->g * f->high + f->bd; f->low = f->g * f->band + f->lo;
    f->bd = f->g * f->high + f->band; f->lo = f->g * f->band + f->low; f->band *= f->k;
}
static inline float fall(float ms) { return ms > 0 ? expf(-1 / (ms * 44.1f)) : 0; }        /* times this with each sample: down to 1/e after ms */

/* ---- how loud: begins at `at`, gets loud over `rise`, stays, falls. With more than one hand it begins again after each gap, as a clap does ---- */
struct env { float v, down, quick; int at, rise, stay, hands, gap; };
static inline float env_run(struct env *e, int i)
{
    if ((i -= e->at) < 0) return 0;
    if (e->hands > 1 && i < (e->hands - 1) * e->gap) { float v = i % e->gap ? e->v : 1; e->v = v * e->quick; return v; }
    if (e->hands > 1) { i -= (e->hands - 1) * e->gap; if (!i) e->v = 1; }
    if (i < e->rise) { float u = (float)i / (float)e->rise; e->v = 1; return u * u * (3 - 2 * u); }
    if (i < e->rise + e->stay) { e->v = 1; return 1; }
    float v = e->v; e->v *= e->down;
    return v;
}

/* ---- where a sound comes from ---- */
static inline float white(uint32_t *seed) { *seed = *seed * 1664525u + 1013904223u; return (float)(int32_t)*seed / 2147483648.f; }
static inline float corner(float p, float d)                          /* takes the harsh mirror tones off a saw or a square */
{
    if (p < d) { p /= d; return p + p - p * p - 1; }
    if (p > 1 - d) { p = (p - 1) / d; return p * p + p + p + 1; }
    return 0;
}
static inline float saw(float *p, float d) { float x = 2 * *p - 1 - corner(*p, d); *p += d; if (*p >= 1) *p -= 1; return x; }
static inline float square(float *p, float d)
{
    float h = *p + 0.5f, x = (*p < 0.5f ? 1.f : -1.f) + corner(*p, d); if (h >= 1) h -= 1;
    x -= corner(h, d); *p += d; if (*p >= 1) *p -= 1;
    return x;
}
static inline float sine(float *p, float d) { float x = sinf(PI2 * *p); *p += d; if (*p >= 1) *p -= 1; return x; }

/* ---- the room: nine first echoes and a short tail, left and right different. The same one for every sound of every kit; a kit only says how
 * much of it and how dark, so all of them stand in one place. It is worked into the sounds here and costs nothing while they play ---- */
#define ROOM_N 2048
struct room { float d[ROOM_N], c[4][1500], ap[2][400], lo[4]; int w, at[4], aat[2]; float dark; };
static inline void room_run(struct room *r, float x, float *left, float *right)
{
    static const int TL[5] = { 151, 367, 613, 997, 1409 }, TR[4] = { 223, 449, 787, 1201 }, CN[4] = { 1123, 1291, 1361, 1481 }, AN[2] = { 241, 307 };
    static const float GL[5] = { 0.62f, -0.45f, 0.38f, 0.27f, -0.2f }, GR[4] = { 0.58f, 0.44f, -0.34f, 0.24f };
    float l = 0, t = 0, s[2] = { 0, 0 };
    r->d[r->w] = x;
    for (int i = 0; i < 5; i++) l += GL[i] * r->d[(r->w - TL[i]) & (ROOM_N - 1)];
    for (int i = 0; i < 4; i++) t += GR[i] * r->d[(r->w - TR[i]) & (ROOM_N - 1)];
    float in = r->d[(r->w - 331) & (ROOM_N - 1)] * 0.35f; r->w = (r->w + 1) & (ROOM_N - 1);
    for (int i = 0; i < 4; i++) {                                     /* a tail of about a quarter of a second */
        float *c = &r->c[i][r->at[i]], o = *c; r->lo[i] += r->dark * (o - r->lo[i]); *c = in + 0.68f * r->lo[i];
        if (++r->at[i] == CN[i]) r->at[i] = 0;
        s[i & 1] += o;
    }
    for (int i = 0; i < 2; i++) {
        float *c = &r->ap[i][r->aat[i]], o = *c, y = o - 0.6f * s[i]; *c = s[i] + 0.6f * y; if (++r->aat[i] == AN[i]) r->aat[i] = 0;
        s[i] = y;
    }
    *left = l * 0.5f + s[0]; *right = t * 0.55f + s[1];
}
#endif
