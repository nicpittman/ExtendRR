/* arcade_mod.h -- ExtendRR: RR Arcade, for the MODS menu.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_ARCADE_MOD_H
#define XRR_ARCADE_MOD_H
#include "../../ask/busy.h"          /* whether it is at work: for everybody */
#include "../../ask/rows.h"          /* xrr_arcade_why */
/* The row RR Arcade. Opening comes after its question ("Locks jog, PLAY, CUE and pads"), and the menu closes then. Any thread */
int xrr_arcade_open(void);                /* 0 = it comes up with the next look at the screen, at most 0.3 s; <0 = it can not run here */
void xrr_arcade_close(void);              /* the menu's CLOSED: ends it, or takes back an opening that is still on its way */
#endif
