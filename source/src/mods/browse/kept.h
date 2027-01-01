/* kept.h -- ExtendRR: the folder "IN MEMORY" of the song list (kept.c). Menu thread.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef BRW_KEPT_H
#define BRW_KEPT_H
#include "../setlist/history.h"
int brw_kept_tick(long now);                     /* 1 = there is another song in it, or more of one */
int brw_kept_count(void);                        /* songs; 0 = the folder is not there */
const struct xrr_played *brw_kept(int i);        /* .artist says how much of it is in memory, .nr is its deck */
void brw_kept_says(char *o, unsigned n);         /* beside its row on the first page: what all of it uses */
#endif
