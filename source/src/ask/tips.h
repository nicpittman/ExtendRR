/* tips.h -- ExtendRR: what a screen may ask of the tips (mods/tips): are they on, a word at the right moment, the words of an empty place.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Declare them weak: without that module, and with tips = off, nothing of it is ever seen. What the menu calls is in mods/tips/tips.h.
 */
#ifndef XRR_ASK_TIPS_H
#define XRR_ASK_TIPS_H

/* ---- any thread ---- */
int  xrr_tips_on(void);                  /* 1 = tips are on, and so are the mods */
/* Something happened that is easy to miss or to take for a fault: said once after power-on, if the moment is a calm one */
enum { TM_NO_STEMS, TM_SLIDER, TM_NO_PHRASES, TM_STOCK_LIST, TM_WAY_OUT, TM_BACK_CDJ, TM_BACK_VJ, TM_N };
void xrr_tips_moment(int what);
/* The words of a place with nothing in it. was: what stands there with tips = off */
enum { TE_LIST, TE_LIST_HOW, TE_DECK, TE_FOLDER_HOW, TE_N };
const char *xrr_tips_empty(int which, const char *was);
#endif
