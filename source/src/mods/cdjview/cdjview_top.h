/* cdjview_top.h -- ExtendRR: both decks above the FX page (cdjview_top.c). The view's own thread only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_CDJVIEW_TOP_H
#define XRR_CDJVIEW_TOP_H
#include "cdjview_draw.h"
struct cdjv_canvas *cdjv_top(int can, int three);        /* their picture, for as long as they are wanted; else NULL. three: this view shows deck 3 too, while that is on */
void cdjv_top_free(void);                  /* only when the plane shows something else */
void cdjv_top_lost(void);
int  cdjv_top_extra(void);                 /* CDJV_X_LESS, or 0 */
int  cdjv_top_zoom(int layout, int step);
#endif
