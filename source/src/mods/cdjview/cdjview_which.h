/* cdjview_which.h -- ExtendRR: which screen is on, the setting `view` (see cdjview_which.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_CDJVIEW_WHICH_H
#define XRR_CDJVIEW_WHICH_H

enum { VIEW_PLAYER, VIEW_CDJ, VIEW_VJ };
int  cdjv_view(void);                      /* what `view` says now */
void cdjv_view_say(int view);              /* write it, so the menu says the same */
/* The names from before `view`: the view they ask for since the last call, or -1 = nothing new. start: the first call;
 * now: the view that is on. Poll thread */
int  cdjv_view_old(int start, int now);

#endif
