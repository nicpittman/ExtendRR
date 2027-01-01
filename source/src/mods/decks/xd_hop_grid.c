/* xd_hop_grid.c -- ExtendRR, extra decks: a song's beats as places, finer than the file has them. See xd_hop.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * rekordbox writes each beat in whole ms. A loop of one beat at 128 BPM would be 469 ms long and not 468.75, and after a minute it
 * would be 32 ms beside the other deck. So wherever the beats of a stretch with one BPM lie on a line, to 1.5 ms, the line counts and
 * not the ms. A stretch that does not is halved until it does, or is taken as it is written.
 */
#include "xd_int.h"
#include <math.h>

#define OFF_LINE 1.5                             /* ms */
static int on_a_line(const struct bm_beat *b, uint32_t i, uint32_t k)
{
    double one = ((double)b[k].ms - b[i].ms) / (k - i);
    for (uint32_t j = i; j <= k; j++) if (fabs(b[i].ms + one * (j - i) - b[j].ms) > OFF_LINE) return 0;
    return 1;
}
int xd_grid_make(struct xd_grid *g, const struct bm_beat *b, uint32_t n)         /* 0 = made; at is for free() */
{
    memset(g, 0, sizeof *g);
    if (!b || n < 2 || n > 200000u) return -1;
    for (uint32_t i = 1; i < n; i++) if (b[i].ms <= b[i - 1].ms || b[i].ms > 24u * 3600000u) return -1;
    double *at = malloc(n * sizeof *at);
    if (!at) return -1;
    for (uint32_t i = 0; i + 1 < n; ) {
        uint32_t k = i + 1;
        while (k + 1 < n && b[k].bpm_x100 == b[i].bpm_x100) k++;             /* the first beat of the next stretch ends this one */
        while (k > i + 1 && !on_a_line(b, i, k)) k = i + (k - i) / 2;
        double one = ((double)b[k].ms - b[i].ms) / (k - i);
        for (uint32_t j = i; j <= k; j++) at[j] = (b[i].ms + one * (j - i)) * (XD_RATE / 1000.);
        i = k;
    }
    g->at = at; g->n = n;
    return 0;
}
/* Before the first and after the last beat the nearest pair goes on. Without beats only the BPM counts, and beat 0 is the song's start */
double xd_grid_beat(const struct xd_grid *g, double frame)
{
    if (g->n < 2) return g->one > 0 ? frame / g->one : 0;
    uint32_t lo = 0, hi = g->n - 2;
    while (lo < hi) { uint32_t mid = (lo + hi + 1) / 2; if (g->at[mid] <= frame) lo = mid; else hi = mid - 1; }
    return lo + (frame - g->at[lo]) / (g->at[lo + 1] - g->at[lo]);
}
double xd_grid_frame(const struct xd_grid *g, double beat)
{
    if (g->n < 2) return beat * g->one;
    double i = floor(beat); uint32_t k = i < 0 ? 0 : i > g->n - 2 ? g->n - 2 : (uint32_t)i;
    return g->at[k] + (beat - k) * (g->at[k + 1] - g->at[k]);
}
