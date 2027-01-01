/* mine_stick.h -- ExtendRR host tests: see mine_stick.c. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
#ifndef MINE_STICK_H
#define MINE_STICK_H
#include <stdint.h>
struct mine_seen {
    int out, loads;                              /* for both threads: the stick is out; the player reads a song */
    int saves, pulls, cut_file, cut_copy;        /* after mine_stick_stop: how often; and how often one of the two was cut off */
    int both, older, stray, odd;                 /* must be 0: both broken; less than what was said to be saved; a song without its playlist; the test itself */
};
struct mine_seen *mine_stick_start(const char *in, const char *away, long clock, uint32_t seed);
long mine_stick_stop(void);
int mine_stick_same(void);
#endif
