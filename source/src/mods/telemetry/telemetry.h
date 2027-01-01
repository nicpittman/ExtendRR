/* telemetry.h -- ExtendRR: the telemetry recorder (src/mods/telemetry), for the Save row of the MODS menu.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_TELEMETRY_H
#define XRR_TELEMETRY_H
#include "../../ask/rows.h"          /* xrr_tele_save */

/* The same as <name>.rrt: written beside it, then it takes the place of the older one. Given up when *halt is 1. For autosave.c */
int xrr_tele_save_over(int dir, const char *name, const volatile int *halt);

#endif
