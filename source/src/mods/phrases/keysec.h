/* keysec.h -- ExtendRR: the key sections of a song (INTRO, FULL, BREAK, BUILD, OUTRO), named by its sound.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * How it decides stands in keysec.c. No player, no file, no thread: the wave module's reader calls it once for each song.
 */
#ifndef XRR_KEYSEC_H
#define XRR_KEYSEC_H
#include "phrases.h"

/* What the decision was made from, for the log and for tools: counts only, nothing about which song it is */
struct key_info {
    uint16_t edges, off_one;             /* rekordbox's edges; those that did not lie on the first beat of a bar */
    uint16_t to_bass, by_bars[3];        /* moved to where the bass goes or comes; how far: 0, 1, 2 bars */
    uint16_t to_line;                    /* moved to a line of the song's own count of 4 bars */
    uint16_t alone;                      /* places where the bass clearly goes or comes with no edge within 2 bars */
    uint16_t bars[PHR_KINDS];            /* bars of each kind */
    uint8_t  no_bass, no_beat;           /* the song has none: no names */
};
/* raw: rekordbox's; grid: the file's own (phr_grid); bands: low, mid, high for each of count entries, 150 a second. For free().
 * NULL = no memory, or nothing to say: then rekordbox's own are the ones to show. info may be NULL. */
struct xrr_phrases *key_sections(const struct xrr_phrases *raw, const uint32_t *grid, uint32_t beats, const uint8_t *bands, uint32_t count, struct key_info *info);
#endif
