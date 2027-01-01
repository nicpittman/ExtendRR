/* fx_grid.h -- ExtendRR: a deck's beat grid, handed to the sound thread.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The grid is in the player's memory, which can go while it is read. So another thread copies it into
 * the one of two places the sound thread is not in, and says so. Nobody waits: is the sound thread not over there yet,
 * the copy is made at the next look. Where a position is on it: practice/bm_grid.c.
 */
#ifndef XRR_FX_GRID_H
#define XRR_FX_GRID_H
#include "../../ask/beatgrid.h"

#define FX_BEATS 8192u                   /* an hour at 136 BPM; a longer song has no grid from there on */
struct fx_grid_copy { uint32_t n; int32_t offset_ms; struct bm_beat b[FX_BEATS]; };
struct fx_grid {
    struct fx_grid_copy c[2];
    int said, in;                        /* atomic: the newest copy; the one the sound thread is in */
    struct bm_grid g;                    /* the sound thread's */
};

/* the thread that copies: where to, or NULL = not now; then fx_grid_say. What is said now: fx_grid_last */
static inline struct fx_grid_copy *fx_grid_free(struct fx_grid *g)
{
    return __atomic_load_n(&g->in, __ATOMIC_ACQUIRE) == g->said ? &g->c[!g->said] : NULL;
}
static inline const struct fx_grid_copy *fx_grid_last(const struct fx_grid *g) { return &g->c[g->said]; }
static inline void fx_grid_say(struct fx_grid *g) { __atomic_store_n(&g->said, !g->said, __ATOMIC_RELEASE); }

/* the sound thread, for every deck in every block: go over to the newest copy */
static int fx_grid_beat(void *ctx, uint32_t i, struct bm_beat *o) { *o = ((const struct fx_grid_copy *)ctx)->b[i]; return 0; }
static inline void fx_grid_take(struct fx_grid *g)
{
    int s = __atomic_load_n(&g->said, __ATOMIC_ACQUIRE);
    if (s == __atomic_load_n(&g->in, __ATOMIC_RELAXED)) return;
    struct fx_grid_copy *c = &g->c[s];
    g->g = (struct bm_grid){ .read = fx_grid_beat, .ctx = c, .n = c->n, .offset_ms = c->offset_ms };
    __atomic_store_n(&g->in, s, __ATOMIC_RELEASE);
}
/* pos: samples at 44.1 kHz. 1 = *beats is where that is, a multiple of 4 being the first beat of a bar */
static inline int fx_grid_at(struct fx_grid *g, int32_t pos, double *beats)
{
    int64_t q; uint32_t bar;
    if (!g->g.read || bm_grid_at(&g->g, pos, &q, &bar)) return 0;
    int64_t whole = q >> 16;
    *beats = (double)q / 65536.0 + (bar ? (double)(((int64_t)(bar - 1) - whole) & 3) : 0.0);
    return 1;
}
#endif
