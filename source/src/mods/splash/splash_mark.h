/* splash_mark.h -- ExtendRR: the ExtendRR wordmark, as pixels (made by tools/gen_splash_mark.py).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SPLASH_MARK_H
#define XRR_SPLASH_MARK_H
#include <stdint.h>
#define MARK_W   600
#define MARK_H   100
#define MARK_RR  436                     /* the first R begins here: blue from now on */
#define MARK_CAP 96                      /* the capitals, from row 2 on */
#define MARK_TOP 2
extern const uint8_t splash_mark_runs[6169];
#endif
