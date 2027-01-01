/* logname.h -- ExtendRR: a log without the names of songs (logname.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_LOGNAME_H
#define XRR_LOGNAME_H
/* Weak: a part of the core on its own (tests) has none of it */
void xrr_log_names_stay(int yes) __attribute__((weak));                  /* log_names = on */
void xrr_log_without_names(char *line) __attribute__((weak));            /* in place, never longer */
#endif
