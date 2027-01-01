/* fx_dry.h -- ExtendRR: how much of the player's own Beat FX is heard, beside another effect. LEVEL/DEPTH is for both of them; this is for the one.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Nothing in the player is moved for it: the block before its effect is kept, and mixed with what the effect made of it. At 100 percent
 * nothing is kept and not one bit is changed. Sound thread only, but for `part`.
 */
#ifndef XRR_FX_DRY_H
#define XRR_FX_DRY_H
#include <string.h>

#define FX_DRY_N 1024                        /* frames of the longest block */
struct fx_dry { float s[2 * FX_DRY_N], mix; int n; };        /* mix: 0 .. 1, on its way to part. 1 at the start */
static inline void fx_dry_keep(struct fx_dry *d, const float *music, int n, int part)          /* before the player's effect. part: percent */
{
    d->n = 0;
    if (n <= 0 || n > FX_DRY_N || (part >= 100 && d->mix >= 1.f)) return;
    memcpy(d->s, music, (size_t)n * 2 * sizeof *music); d->n = n;
}
static inline void fx_dry_mix(struct fx_dry *d, float *music, int n, int part, float sr)       /* after it */
{
    float to = part >= 100 ? 1.f : part <= 0 ? 0.f : (float)part / 100.f, most = 20.f / sr, m = d->mix;      /* all the way in 50 ms at the quickest */
    if (d->n != n || n <= 0) { if (part >= 100) d->mix = 1.f; return; }
    for (int i = 0; i < n; i++) {
        m = to > m + most ? m + most : to < m - most ? m - most : to;
        for (int k = 0; k < 2; k++) music[2 * i + k] = d->s[2 * i + k] + (music[2 * i + k] - d->s[2 * i + k]) * m;
    }
    d->mix = m; d->n = 0;
}
#endif
