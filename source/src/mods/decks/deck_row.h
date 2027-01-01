/* deck_row.h -- ExtendRR: one deck as a row over the whole width: a line of text, the scrolling waveform, the whole song.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DECK_ROW_H
#define XRR_DECK_ROW_H
#include "deck_look.h"

enum { ROW_X = 52, ROW_W = CDJV_W - ROW_X, ROW_OVER_W = 744, ROW_GAP = 2 };          /* where the waveforms are; between a row's three parts */
_Static_assert(ROW_OVER_W <= STRIP_MAX, "the whole song's columns fit");
struct dk_whole { struct over_view o; uint8_t how; };
struct dk_row { struct dk_head head; struct lane_view lane; struct ring_key ring; struct over_cols cols; struct dk_whole whole; };      /* what is on the screen now */
struct dk_shape { uint8_t head, wave, whole; };                          /* the three heights */
static inline int dk_row_h(const struct dk_shape *a) { return a->head + a->wave + a->whole + 2 * ROW_GAP; }
static inline int dk_row_ext(const struct dk_shape *a) { return (a->wave - LANE_RAIL - 1) / 2; }       /* the ring: ROW_W times this many pixels */
/* deck i's row at y; the changed parts go into c->rect, or everything is drawn (full) */
void dk_row_draw(struct cdjv_canvas *c, struct dk_row *p, uint16_t *ring, const struct cdjv_state *s, const struct dk_scene *q, int i, int y, const struct dk_shape *a, int full);
#endif
