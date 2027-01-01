/* fxtime.h -- ExtendRR: free Beat FX time, what others may ask.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FXTIME_H
#define XRR_FXTIME_H
#include <stddef.h>
/* the Beat FX value as the player shows it: "1/4 BEAT", "312 ms", "50 %". 0 = not known (yet: it is read while somebody asks) */
int xrr_fxtime_says(char *o, size_t cap);
#endif
