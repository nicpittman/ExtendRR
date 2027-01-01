/* browser_peek.h -- ExtendRR: what is inside the row under the cursor, beside the list (browser_peek.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef BROWSER_PEEK_H
#define BROWSER_PEEK_H
#include "brw_look.h"
#include "../../ui/ui.h"

#define BRW_PEEK_X 400                           /* the list ends here, the other half is the rest */
enum { PEEK_NONE, PEEK_SONGS, PEEK_LISTS };
typedef struct { uint8_t icon; char name[72], end[12]; } brw_peekrow;
typedef struct brw_peek { unsigned seq; int kind, n; brw_peekrow row[BRW_ROWS]; } brw_peek;     /* seq: another number when it changed */
const brw_peek *brw_peek_of(const brw_now *b, unsigned gen, long now);        /* NULL: this page has no other half. gen: the g_lib_gen the list is from */
int  brw_peek_tick(long now);                    /* 1 = the cursor rests: draw again */
void brw_peek_draw(const ui_surface *s, int x, int y, int row_y, int row_h, const brw_peek *p);

#endif
