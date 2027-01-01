/* cue.h -- ExtendRR: the hot cue under a pad, for gate.c and protect.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_HOTCUE_H
#define XRR_HOTCUE_H
#include <stdint.h>

int hotcue_words(const uint32_t (*c)[2], int n, const char *tag);      /* 1 = all of them are stock; else "<tag>_REFUSED ..." */
int hotcue_known(void);                          /* 1 = the player's way to the records below is the known one; asked once */
void *hotcue_player(int d);                      /* deck 0/1's playengine::Player, NULL = not there */
/* The hot cue 1 .. 8 that pad 0 .. 3 of deck 0/1 means now, *at = its start in samples. 0 = the pads are no hot cues, or none is stored there */
int hotcue_at(int d, int pad, int32_t *at);
uint32_t hotcue_track(int d);                    /* what is loaded, 0 = nothing */

#endif
