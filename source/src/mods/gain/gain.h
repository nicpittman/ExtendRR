/* gain.h -- ExtendRR: trim helper and auto gain. See gain.c. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
#ifndef GAIN_H
#define GAIN_H
#include <stddef.h>
#include <stdint.h>
/* fade.c, audio thread, round the player's own block of deck nr: the correction goes in before TRIM, so headphones and meter have it too.
 * in: 0 = nothing to do, else what to hand to out afterwards */
uint32_t xrr_gain_in(uint32_t nr, int n);
void     xrr_gain_out(uint32_t nr, uint32_t sound);
/* "TRIM +2 DB" while a deck that comes in is not as loud as the one that is heard: which deck (0, 1), -1 = nothing to say. Any thread */
int      xrr_gain_says(char *t, size_t cap);
#endif
