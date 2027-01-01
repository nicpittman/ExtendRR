/* cdjview_upright.h -- ExtendRR: CDJ View, waveforms that stand upright.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef CDJVIEW_UPRIGHT_H
#define CDJVIEW_UPRIGHT_H
#include "cdjview_int.h"

/* The scrolling waveform, what comes is above. g->x, g->y: left, top; g->w: its length; g->h = 2 * g->ext: its width; g->head: rows from
 * the bottom to "now"; g->side: the outer side, -1 left, 1 right: letters and bar numbers stand there, in a black strip of
 * g->rail beside the waveform, with the count to the next cue, or, with rail 0, over its edge; g->up 1, gut and thin 0.
 * lane_resolve() and lane_ring() take the same g */
void upright_geometry(struct lane_geom *g, const struct cdjv_rect *r, unsigned playhead_q8, int side, int rail);         /* r: waveform and strip */
void upright_lane(struct cv *v, const struct lane_geom *g, const struct lane_view *lv, const uint16_t *ring);
/* The whole song in the same direction, r->h long, all of it in r. From the inner side outwards: phrases or minutes, the line that is
 * white for what is left, the peaks, and the hot cues' letters: from UPRIGHT_LETTERS wide on beside the peaks, else over them. over_resolve() gets upright_cols() */
#define UPRIGHT_LETTERS 76
#define UPRIGHT_EXT(w) ((w) - ((w) < UPRIGHT_LETTERS ? 11 : 32))
static inline struct cdjv_rect upright_cols(const struct cdjv_rect *r) { return (struct cdjv_rect){ 0, 0, r->h, (int16_t)(UPRIGHT_EXT(r->w) + OVER_FRAME) }; }
void upright_over(struct cv *v, const struct cdjv_rect *r, const struct over_view *o, const struct over_cols *k, int side, int how);
/* one column of a whole song from x, y: dir 0 upwards, 1 to the right, -1 to the left */
void over_stack(struct cv *v, const struct over_cols *k, int col, int x, int y, int dir, int how, int played);
#endif
