/* xrr_last.h -- ExtendRR core: what a mod is doing right now, for the last line when the player dies (xrr_last.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_LAST_H
#define XRR_LAST_H
/* Two stores and nothing else, so it may stand around every picture. what: who and which one, a text that stays where it is and may
 * be written over; step: a literal. NULL, NULL: nothing special. One place for all: only for a screen that has the player to itself. */
extern const char *volatile xrr_last_what, *volatile xrr_last_step;
static inline void xrr_doing(const char *what, const char *step) { xrr_last_what = what; xrr_last_step = step; }
#endif
