/* stockscreen.h -- ExtendRR: a line in the log whenever the player shows another of its screens (stockscreen.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_STOCKSCREEN_H
#define XRR_STOCKSCREEN_H
/* ours: what of ours is open, in a word. The menu's thread, every time */
void stockscreen_tick(const char *ours, long now);
#endif
