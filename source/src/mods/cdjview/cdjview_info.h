/* cdjview_info.h -- ExtendRR: the loaded songs in full over the view (cdjview_info.c), for cdjview.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_CDJVIEW_INFO_H
#define XRR_CDJVIEW_INFO_H
/* the view's thread: with every picture; shown 0 = the view goes, and so does the box. layout: CDJV_* (VJ View: CDJV_DOUBLE); show: the deck SINGLE is about */
void cdjv_info(int shown, int layout, int show, long now);
int  cdjv_info_up(void);                   /* any thread */
void cdjv_info_done(void);                  /* a deck is being played: any thread */
#endif
