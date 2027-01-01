/* keep_rescue.h -- ExtendRR: a deck whose stick is gone, and what it plays when its song is not all here (keep.c is the module).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef KEEP_RESCUE_H
#define KEEP_RESCUE_H
void kr_begin(void);                             /* once: how long the player's own emergency loop is */
int  kr_can(int deck);                           /* a deck with nothing in memory could go on, on what is decoded: the beats it would loop, 0 = no */
int  kr_length(int decks);                       /* the player's own emergency loop comes now for one of these (1, 2, 3 = both): as long as fits. 0 = as short as it was */
void kr_poll(void);                              /* the keeper's, every 100 ms: the signs, and a loop at the moment it has to begin (it waits for that, at most 250 ms) */
/* A deck whose stick is gone and whose song we know nothing of: nothing of it is here and we cannot read for it, but what the player itself has is
 * played, and the loop at the end of that comes as well. kind: that stick, 2 USB1, 3 USB2; 0 = it has another song now */
void kr_own(int deck, int kind);
int  kr_is_own(int deck);                        /* the stick it came from, 0 = it is not so */
int  kr_left(int deck);                          /* seconds a deck whose stick is gone plays on before it loops; -1 = to the end of its song, or its stick is there; -2 = nobody knows how long */
int  kr_to_end(int deck);                        /* its stick is gone, and its song plays to its end */
int  kr_beats(int deck);                         /* it loops, so many beats; 0 = not */
#endif
