/* speed.h -- ExtendRR: how much arithmetic is left over for live stems (speed.c). All weak: a build without it has no such test.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SPEED_H
#define XRR_SPEED_H
#define SP_SECONDS 8
int  sp_start(int scale) __attribute__((weak));                  /* poll thread. 0 = it runs; scale: thousandths of its time */
int  sp_done(unsigned drops, char *t, unsigned n) __attribute__((weak)); /* 0 = not yet, else 1 + TG_, and its result in words. drops: gaps in the sound since the start */
/* Which decks play while it counts: all four, whatever they play. of: 0 = now, 1 = those that played from its start to its end.
 * Up to three lines: these, the others and why they are not in it, and where stems are off. Returns how many */
#define SP_LINES 3
int  sp_decks(int of, char line[SP_LINES][96]) __attribute__((weak));
void sp_stop(void) __attribute__((weak));                        /* any thread; it ends within a moment */
#endif
