/* gridlog.h -- ExtendRR: writes into the log what a check of the beat grids would do to each song that is loaded (gridlog.c). Moves nothing.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_GRIDLOG_H
#define XRR_GRIDLOG_H
#include <stdint.h>
struct bm_beat;
void xrr_gridlog_tick(long now);         /* the warnings' thread, on every look: starts and ends the thread that measures, with debug = on */
/* A song on an extra deck (2 = deck 3, 3 = deck 4), from the thread that read it: first its beats and the ms the DJ moved them by, then its waveform.
 * Both are copied, and nothing is when debug = off. Never from the sound thread */
void xrr_gridlog_beats(int deck, const struct bm_beat *b, uint32_t n, int by);
void xrr_gridlog_bands(int deck, const uint8_t *bands, uint32_t count);
#endif
