/* deckfoot.h -- ExtendRR: both songs under our song list (deckfoot.c). Menu thread.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DECKFOOT_H
#define XRR_DECKFOOT_H
#include <stdint.h>
int  brw_foot_on(void) __attribute__((weak));               /* list_foot is not stock: the list has the whole screen */
void brw_foot_fresh(void) __attribute__((weak));            /* the picture holds something else: draw all of it */
int  brw_foot_tick(long now) __attribute__((weak));         /* 1 = something to draw */
void brw_foot_draw(uint16_t *px) __attribute__((weak));     /* FM_W x FM_H, below BRW_H */
unsigned brw_foot_air(void) __attribute__((weak));          /* bit d: deck d is on air now, whether this strip is shown or not */
void brw_foot_gone(void) __attribute__((weak));             /* the list closes */
#endif
