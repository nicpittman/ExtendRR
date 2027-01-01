/* stockkey.h -- ExtendRR platform: a page of the player's own, opened for whoever wants to go there.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * As if somebody had pressed the key for it: MENU held (UTILITY), BROWSE (its song list), the knob held on the PLAY screen (GRID
 * ADJUST). The press goes to the player's own UI task the way its keys do, so what comes then, and the way back, are the player's.
 * It takes a moment: nothing here waits for it. Menu thread.
 */
#ifndef RRP_STOCKKEY_H
#define RRP_STOCKKEY_H

enum { RRP_OPEN_UTILITY, RRP_OPEN_LIST, RRP_OPEN_GRID, RRP_OPEN_N };
/* 1 = the player can go there from where it is now; 0 = not now (GRID ADJUST: no song with a beat grid, or another screen is up; the
 * others: it is there already); -1 = not the known code: never */
int rrp_stock_can_open(int what);
int rrp_stock_open(int what);
/* GRID ADJUST off again, by the same held knob. 0 = done, -1 = it is not on, or not possible here */
int rrp_stock_grid_off(void);                    /* 0 = pressed */
int rrp_stock_grid(void);                        /* its GRID ADJUST mode is on: 1, 0, -1 = ExtendRR cannot tell. Any thread */
/* Its knob, turned in GRID ADJUST: UiKey_EncoderRotate, then its UI task moves the grid of the deck its screen works on by so many ms
 * (GridAdjust), and notes it as after any turn by hand. MENU > RESET there sets it to 0. ready: 1 = the code is as known. by: the
 * lines of deck 0 / 1 go ms later (less than 0: earlier); 0 = turned, -1 = not: GRID ADJUST is off, or on for the other deck */
int rrp_stock_grid_ready(void);
int rrp_stock_grid_by(int deck, int ms);

#endif
