/* arcade_int.h -- ExtendRR: RR Arcade, between arcade.c and arcade_file.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_ARCADE_INT_H
#define XRR_ARCADE_INT_H
#include <stddef.h>
/* Both from the poll thread. ExtendRR_LOG/scores.txt on the one stick with ExtendRR.txt in its root. */
int arcade_file_read(char *text, size_t cap);             /* bytes read; 0 = there is none (or no such stick) */
int arcade_file_save(const char *text, size_t n);         /* 0 = on the stick; -2 = no stick with the mods, -3 = two, -1 = else; the log says why, and what was there is still there */
#endif
