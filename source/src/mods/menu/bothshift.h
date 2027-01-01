/* bothshift.h -- ExtendRR: both SHIFT keys held, all mods off or on again (bothshift.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_BOTHSHIFT_H
#define XRR_BOTHSHIFT_H
#include <stdint.h>
#include "../../platform/display.h"
#include "../../ask/keys.h"          /* both_watch */

void both_start(void);                           /* once, before the first key */
void both_poll(void);                            /* poll thread: if the menu's thread does not get to it */
/* Menu thread, every tick. 1 = the switch was thrown just now: close what is open, the box goes first */
int  both_tick(long now);
int  both_on(void);                              /* menu thread, after both_tick() said 1: 1 = all mods are on again */
void both_silent(void);                          /* and something else says so: no box */
/* Menu thread: the box that says so, or NULL. px: room for 800 x 310 */
const rrp_view *both_view(long now, uint16_t *px);
#endif
