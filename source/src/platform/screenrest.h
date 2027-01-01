/* screenrest.h -- ExtendRR platform: the player's screen is not put together while ours covers all of it (screenrest.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SCREENREST_H
#define XRR_SCREENREST_H

int  xrr_screen_resting(void);         /* 1 = the last round of the player's screen task was left out, 0 = it was not. Any thread */
/* The cover is about to go: returns once the player's whole screen is in the picture memory, after 250 ms at the latest. For
 * xrr_stock_whole() only, which everybody calls (stockrest.h) */
void xrr_screen_whole(void);
/* fn stands round the player's update from now on and calls it itself: fn(a, b, c, d) as DS_GR_UpdateScreen. One at a time: src/mods/prof.
 * 0 = it does, -1 = the player's code is another one */
int  xrr_screen_watch(void (*fn)(uint32_t, uint32_t, uint32_t, uint32_t));
/* A second one, beside prof's, that only looks: before(layer) and after() are called in the player's screen task, right before and right after
 * each update. While there is one no update is left out. Both NULL: it is over. Short, no lock, no file. 0 = done, -1 = another code. src/mods/gfxtest */
int  xrr_screen_look(void (*before)(uint32_t layer), void (*after)(void));
#endif
