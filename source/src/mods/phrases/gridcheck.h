/* gridcheck.h -- ExtendRR: says when a song's beat grid is off (gridcheck.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_GRIDCHECK_H
#define XRR_GRIDCHECK_H
void xrr_gridcheck_tick(long now);       /* the warnings' thread, on every look, while warnings = on */
#endif
