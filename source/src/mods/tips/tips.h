/* tips.h -- ExtendRR: a calm line when a screen opens, the keys of this screen on a held SHIFT, a word at the right moment.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All texts stand in tips_text.c, in one table. tips.c decides when, tips_draw.c how it looks.
 * Setting: tips = on (default: a screen's line comes the first two times after power-on) / first (once) / off.
 * Other modules declare what they call weak: without this module, and with tips = off, nothing of it is ever seen.
 */
#ifndef XRR_TIPS_H
#define XRR_TIPS_H
#include <stdint.h>
#include "../../platform/display.h"
#include "../../ui/ui.h"
#include "../../ask/tips.h"          /* what any screen asks: xrr_tips_on, _moment, _empty */

/* ---- key thread, every key, also those a view keeps ---- */
void xrr_tips_key(unsigned id, unsigned op);

/* ---- the menu's thread ---- */
/* With every tick in which nothing else of ours is on the plane. NULL = nothing; *changed = 1: draw it again */
const rrp_view *xrr_tips_line(int *changed);
int  xrr_tips_answers(void);            /* 1 = a line that answers a key is due or up on the stock screen: Song rescue's small sign, which stands there too, waits */
/* The same over our song list, into its picture. held: a sheet is over it. 0 = nothing new, 1 = draw the list again, 2 = all of it: the line went */
int  xrr_tips_list(int held);
void xrr_tips_list_draw(uint16_t *px, int w, int h);
/* A held SHIFT: 0 = the plain sheet, else how many keys stand on this one, and how big it is */
int  xrr_tips_sheet(int list, int *w, int *h);
void xrr_tips_sheet_draw(const ui_surface *s, int x0, int y0);
#endif
