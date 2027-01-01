/* stockrest.h -- ExtendRR platform: the player's own PLAY screen rests while something of ours covers it (stockrest.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_STOCKREST_H
#define XRR_STOCKREST_H

/* 1 = its waveforms rest while they are covered, 0 = it keeps drawing, as ever (setting stock_covered, until power off).
 * What is in force from now on, or -1 = not on this firmware. Any thread */
int  xrr_stock_rest(int on);
int  xrr_stock_resting(void);          /* 1 = it rests this moment, 0 = it draws, -1 = not on this firmware */
/* The cover is about to go: returns once the player has drawn one whole picture under it, after 160 ms at the latest (250 with
 * screenrest.c), at once if it did not rest. Any thread but the player's screen task; no lock may be held */
void xrr_stock_whole(void);
/* Pictures of the PLAY screen since the last call: drawn, and with the waveforms left out */
void xrr_stock_rest_count(unsigned *drawn, unsigned *rested);
#endif
