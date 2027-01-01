/* reverb_rest.h -- ExtendRR: the player's Beat FX REVERB rests once it has rung out (reverb_rest.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_REVERB_REST_H
#define XRR_REVERB_REST_H

/* 1 = it rests this moment. times: how often it went to rest; blocks: how many were left out, 689 a second. NULL = not wanted. Any thread */
int xrr_reverb_rest(unsigned *times, unsigned *blocks);
#endif
