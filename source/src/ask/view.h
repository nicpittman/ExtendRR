/* view.h -- ExtendRR: which view is on the screen, CDJ View or VJ View, and whether there is room in it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For everybody who puts something beside or over it. Answered in mods/cdjview; a build may lack it: ask weakly (XRR_MAY_LACK).
 * More of the same, already weak, for what works under a menu: xrr_cdjview_shows and xrr_cdjview_lent in menu.h.
 */
#ifndef XRR_VIEW_H
#define XRR_VIEW_H
#include <stddef.h>

/* *mode = 0 off, 1 double, 2 single, 3 a guest instead (cdjview.h): what is on, also while another screen is up.
 * <0 = cannot be switched on here (cdjview.c says why in the log once it is tried). The setting `view` switches it */
int   xrr_cdjview_info(int *mode);
int   xrr_cdjview_shows_any(void);        /* CDJ View or VJ View is on the screen now. Any thread */
int   xrr_cdjview_dj(void);               /* VJ View with the decks under the picture (vj_decks): the knob, INFO and the pads are the DJ's then. Any thread */
/* The deck a box may lie over: the one that does not play, or while both do the one with more of its song left; -1 = none plays. plays: who does.
 * For INFO and the Groovebox. Any thread but the sound's */
int   xrr_cdjview_aside(int plays[2]);

/* ---- its last line ---- */
int   xrr_cdjview_foot_free(void);        /* nothing stands in the middle of CDJ View's last line: 260 x 20 at 386, 459 are free. Any thread */
int  xrr_cdjview_foot_end(void);                              /* nothing stands at its right end: no AUTO PLAY, recording or set clock */
int  xrr_cdjview_foot_fx(char *o, size_t cap);                /* the effect that runs, by name, for a line that lies over the whole of it; 0 = none */
int   xrr_cdjview_quick_open(void);              /* its line of settings is open: the knob is that line's. Any thread */
int  xrr_cdjview_quick_back(void);         /* 1 = this press of BACK is the line's, or was a moment ago */
#endif
