/* bm_grid.c -- ExtendRR: beatmatch practice, a play position on a track's beat grid. See bm_core.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Times are compared as samples x 10 and ms x 441 (44.1 samples per ms), so nothing is rounded. The
 * last beat pair is kept: a playing deck needs one new beat per beat, a jump needs a search.
 */
#include "bm_core.h"

#define BEAT_MIN_MS 100u            /* 600 and 20 BPM: outside, the pair is no beat grid */
#define BEAT_MAX_MS 3000u
#define PAST_END    4               /* beats the first and last pair may be carried on past the grid */

static int pair(struct bm_grid *g, uint32_t i)
{
    if (g->have && i == g->i + 1) g->a = g->b; else { g->have = 0; if (g->read(g->ctx, i, &g->a)) return -1; }
    g->have = 0;
    if (g->read(g->ctx, i + 1, &g->b)) return -1;
    g->i = i; g->have = 1;
    return 0;
}
int bm_grid_at(struct bm_grid *g, int32_t pos, int64_t *beat_q16, uint32_t *bar)
{
    int64_t x = (int64_t)pos * 10 - (int64_t)g->offset_ms * 441;
    if (g->n < 2 || g->n > 200000u) return -1;
#define IN_PAIR() ((x >= (int64_t)g->a.ms * 441 || g->i == 0) && (x < (int64_t)g->b.ms * 441 || g->i == g->n - 2))
    if (!g->have || g->i > g->n - 2 || !IN_PAIR()) {
        if (g->have && g->i + 2 < g->n && x >= (int64_t)g->b.ms * 441 && pair(g, g->i + 1)) return -1;
        if (!g->have || g->i > g->n - 2 || !IN_PAIR()) {
            uint32_t lo = 0, hi = g->n - 2;                 /* the last beat at or before x that has one after it */
            while (lo < hi) {
                uint32_t mid = (lo + hi + 1) / 2;
                struct bm_beat m;
                if (g->read(g->ctx, mid, &m)) return -1;
                if ((int64_t)m.ms * 441 <= x) lo = mid; else hi = mid - 1;
            }
            g->have = 0;
            if (pair(g, lo)) return -1;
        }
    }
    uint32_t len = g->b.ms - g->a.ms;
    if (len < BEAT_MIN_MS || len > BEAT_MAX_MS) return -1;   /* also when the beats go backwards */
    int64_t in = (x - (int64_t)g->a.ms * 441) * 65536, den = (int64_t)len * 441;
    int64_t part = in >= 0 ? in / den : -((-in + den - 1) / den);
    if (part < -PAST_END * 65536 || part > (1 + PAST_END) * 65536) return -1;
    *beat_q16 = (int64_t)g->i * 65536 + part;
    *bar = g->a.bar - 1u < 4 ? (uint32_t)((int64_t)g->a.bar - 1 + (part >> 16)) % 4 + 1 : 0;
    return 0;
}
