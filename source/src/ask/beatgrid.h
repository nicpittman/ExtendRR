/* beatgrid.h -- ExtendRR: where a position is on a song's beat grid. One reading of it for everybody who counts beats.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * bm_grid_at is in mods/practice/bm_core.c, where it was written first. Pure: no player addresses, no clock, no log.
 */
#ifndef XRR_BEATGRID_H
#define XRR_BEATGRID_H
#include <stdint.h>

/* Where a position is on a track's beat grid. The beats are read through a callback, two per new
 * beat, because on the unit they are in the player's memory. */
struct bm_beat { uint16_t bar, bpm_x100; uint32_t ms; };                /* the player's own layout, 8 bytes */
struct bm_grid {
    int (*read)(void *ctx, uint32_t i, struct bm_beat *out);            /* 0 = read */
    void *ctx;
    uint32_t n; int32_t offset_ms;                                      /* beats; ms added to every beat */
    uint32_t i; struct bm_beat a, b; uint8_t have;                      /* the beat pair of the last answer */
};
/* The beats of an analysis file, moved by what the DJ turned with GRID ADJUST (PQTZ byte 18, signed, big endian: the player keeps it there and adds
 * it on decks 1 and 2). A beat that would lie before the song's start is left out -> how many are left */
static inline uint32_t bm_beats_move(struct bm_beat *b, uint32_t n, int32_t by)
{
    uint32_t k = 0;
    for (uint32_t i = 0; by && i < n; i++) if ((int64_t)b[i].ms + by >= 0) { b[k] = b[i]; b[k++].ms += (uint32_t)by; }
    return by ? k : n;
}
/* pos: samples at 44.1 kHz. 0 = *beat_q16 and *bar are set; else the position is not on the grid */
int bm_grid_at(struct bm_grid *g, int32_t pos, int64_t *beat_q16, uint32_t *bar);

/* mods/samples/smp_beat.c: the beat of the deck that plays, for whoever waits for it */
int  smp_beat_ok(void);                                    /* the player's words for it are the known ones */
int32_t smp_next_bar(void);                               /* so many frames of 44.1 kHz until the next bar, -1 = not known */
#endif
