/* filled.h -- ExtendRR: the menu's side of a page that another file fills (page.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All on the menu thread, but filled_wants_deck (the key thread).
 */
#ifndef XRR_FILLED_H
#define XRR_FILLED_H
#include <stdint.h>
#include "../../ask/page.h"

const menu_page *filled(int page);           /* who fills PG_ page; NULL = it has rows, or the build is without that part */
void filled_show(int page);                  /* this page is shown now, -1 = the menu is closed: opens and closes what has to be */
void filled_turn(int d, int shift);
int  filled_push(void);
int  filled_back(void);                      /* 1 = the page took it */
void filled_deck(int shift);
int  filled_wants_deck(void);                /* DECK 1/2 is the page's now */
const char *filled_row(void);                /* bench (menu_rows) */
int  filled_tick(long now);                  /* 1 = draw again */
int  filled_whole(int page);                 /* this page has the whole screen */
void filled_whole_draw(uint16_t *px);        /* 800 x 480 */
void filled_whole_new(void);
int  filled_under(int page);                 /* 1 = it has rows, and a picture below them (menu_under) */
void filled_draw(uint16_t *px, int stride, int x, int y, int w, int h, int offer);      /* the ground, black already, in the Professional letters; offer: only for a picture below rows */

#endif
