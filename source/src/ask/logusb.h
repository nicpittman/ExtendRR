/* logusb.h -- ExtendRR: the log goes to the stick by itself (logusb.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_LOGUSB_H
#define XRR_LOGUSB_H

int xrr_logusb_number(void) __attribute__((weak));      /* N of ExtendRR_LOG/log-N.txt that is being written; 0 = off, or nothing yet. Any thread */

long xrr_stick_room_mb(int dir) __attribute__((weak)); /* MB free on the stick this open folder is on; -1 = not known */

#endif
