/* groove.h -- ExtendRR: the groovebox, for the other modules.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_GROOVE_H
#define XRR_GROOVE_H
#include "../../ask/busy.h"          /* whether it is at work: for everybody */
/* for the profile: piece k of it (from 0; NULL = no more, or no memory), then as many blocks of it as one likes, then end. One thread */
const char *xrr_groove_cost_begin(int k);
void xrr_groove_cost_block(void);
void xrr_groove_cost_end(void);
#endif
