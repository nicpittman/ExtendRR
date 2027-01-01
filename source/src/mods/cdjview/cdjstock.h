/* cdjstock.h -- ExtendRR: the player's own waveform for CDJ View, height and colour as it draws them (cdjstock.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_CDJSTOCK_H
#define XRR_CDJSTOCK_H
#include <stdint.h>

void cdjv_stock_tick(long now, int want);                 /* the poll thread, every time: want = CDJ View is chosen and Waveform is STOCK; else the copies go */
/* The view's thread: 3 bytes for each entry (150 a second): height 1 .. 52 (0 is drawn as 1), then the colour, RGB565, high byte
 * first. NULL = the player has none (yet). gen is another one after every change. They stay until cdjv_stock_done() */
const uint8_t *cdjv_stock_hold(int d, uint32_t *count, uint32_t *gen);
const uint8_t *cdjv_stock_whole(int d);                   /* right after cdjv_stock_hold(): its whole song (cdjview_draw.h, stock_whole), NULL = none. The same gen counts for it */
void cdjv_stock_done(void);
#endif
