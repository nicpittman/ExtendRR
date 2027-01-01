/* demo_song.h -- ExtendRR: two songs that nobody made, for a picture while no deck plays (the demo, the sleep screen).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DEMO_SONG_H
#define XRR_DEMO_SONG_H
#include <stdint.h>
#include "../cdjview/cdjview_draw.h"

/* ---- demo_song.c: two songs that nobody made, for when no deck plays ---- */
#define DM_BARS 96
struct dm_song {
    uint8_t bands[2][3 * 28800];          /* 192 s at 150 a second */
    struct cdjv_beat beat[2][DM_BARS * 4];
    struct cdjv_cue cue[2][7];
    struct cdjv_phrase sec[2][16]; uint8_t secs[2], ticks[2];       /* their key sections, made from the waveform as for a real song */
};
void dm_song_make(struct dm_song *g);
#define DM_SONG_WRAP 64                   /* so many bars after its first one a scene's music starts there again: a song never ends in here */
void dm_song_at(const struct dm_song *g, struct cdjv_state *s, uint32_t ms, int bar);      /* both decks, ms after bar */

#endif
