/* jog.h -- ExtendRR: JOG ADJUST (jogadjust.c) as the menu and its page see it. Menu thread.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_JOG_H
#define XRR_JOG_H

#define JOG_LOW    (-5)
#define JOG_MEDIUM 0                     /* the player's own feel */
#define JOG_HIGH   5
#define JOG_MOST   8                     /* the scale goes from -8 to 8: jogadjust.c says why */

int xrr_jog_ok(void);                    /* the module runs */
int xrr_jog_vinyl(int deck);             /* deck 0 / 1: VINYL on 1, off 0: no effect there. -1 = not known */
int xrr_jog_adjust(void);                /* what counts now, -JOG_MOST .. JOG_MOST */
int xrr_jog_adjust_read(void);           /* the setting was changed: takes it now, not at the next poll. -> what it says */
/* jog_page.c, for the menu's row LOW / MEDIUM / HIGH / CUSTOM: */
int xrr_jog_adjust_set(int x);           /* counts at once, until power off. 0 = taken, -1 = not (All mods is off) */
int xrr_jog_choice(void);                /* 0 .. 3, -2 = the module does not run */
const char *xrr_jog_text(int k);         /* choice k; k < 0: what counts now, "CUSTOM +3" */

#endif
