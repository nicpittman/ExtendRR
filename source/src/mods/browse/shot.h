/* shot.h -- ExtendRR: a screenshot becomes a picture file on the stick.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef BRW_SHOT_H
#define BRW_SHOT_H
#include <stddef.h>
#include <stdint.h>

enum { SHOT_W = 800, SHOT_H = 480, SHOTS_WAIT = 9 };     /* so many wait in memory at most: 768 KB each */

/* ---- shot_png.c ---- */
/* The screen as a PNG, from its RGB565 pixels in the open file `from`. put gets it in pieces of up to 8 KB and may end it: anything but 0. Returns 0,
 * what put said, or -1 = the pixels cannot be read. One at a time: its memory is fixed */
int  shot_png(int from, int (*put)(void *to, const void *b, size_t n), void *to);

/* ---- shot_file.c ---- */
/* XRR_DIR/shot-n.raw is there, all of it: it goes to the stick by itself, and the sign says where. n: 1, 2, 3 and so on. 0 = done or on its way */
int  shot_new(int n);
int  shot_waiting(void);                 /* so many are in memory only */

#endif
