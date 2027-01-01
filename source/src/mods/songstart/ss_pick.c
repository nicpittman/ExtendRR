/* ss_pick.c -- ExtendRR: the first beat after the first sound of a song. See songstart.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * rekordbox carries the grid back over silence to the start of the file, so its first line says nothing about the music. Only the list counts,
 * no BPM: a tempo that changes needs nothing of its own. Whatever the list holds, the answer lies between SS_EARLY before and SS_FAR after the sound.
 */
#include "songstart.h"

#define NEAR_MS 100u                             /* two beats closer or further apart than this are no beat grid: 600 and 20 BPM */
#define FAR_MS  3000u

static int64_t frame(const struct bm_grid *g, const struct bm_beat *b)      /* as the player turns ms into frames (Quantize::calcSampleFromBeat): rounded down */
{
    int64_t t = ((int64_t)b->ms + g->offset_ms) * 441;
    return t >= 0 ? t / 10 : -((-t + 9) / 10);
}
static int is_grid(const struct bm_grid *g, uint32_t i, const struct bm_beat *b)      /* the beat beside it is as far away as a beat is */
{
    struct bm_beat o;
    if (g->read(g->ctx, i ? i - 1 : 1, &o)) return 0;
    uint32_t apart = i ? b->ms - o.ms : o.ms - b->ms;
    return apart >= NEAR_MS && apart <= FAR_MS;
}
int32_t ss_pick(const struct bm_grid *g, int32_t sound, int32_t len, int how)
{
    if ((how != SS_BEAT && how != SS_BAR) || sound < 0 || g->n < 2 || g->n > 200000u) return -1;
    int64_t from = (int64_t)sound - SS_EARLY, to = (int64_t)sound + (how == SS_BAR ? SS_FAR_BAR : SS_FAR_BEAT);
    uint32_t lo = 0, hi = g->n;                  /* the first beat at or after `from` */
    struct bm_beat b;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (g->read(g->ctx, mid, &b)) return -1;
        if (frame(g, &b) < from) lo = mid + 1; else hi = mid;
    }
    for (uint32_t i = lo; i < g->n; i++) {
        if (g->read(g->ctx, i, &b)) return -1;
        int64_t at = frame(g, &b);
        if (at < from || at > to || !is_grid(g, i, &b)) return -1;
        if (how == SS_BAR && b.bar != 1) continue;
        if (at < 0) at = 0;                      /* GRID ADJUST can put it before the song: the sound at 0:00 is its beat */
        return at < (int64_t)len - 2 ? (int32_t)at : -1;
    }
    return -1;
}
