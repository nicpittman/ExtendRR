/* keep_limit.h -- ExtendRR: when the copying looks like trouble, it ends by itself (keep.c is the module).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef KEEP_LIMIT_H
#define KEEP_LIMIT_H
#include <stdint.h>
void kl_ours(int kind, uint32_t ms, long now);           /* one of our reads of 64 KB took so long. kind: 2 = USB1, 3 = USB2 */
void kl_players(int kind, uint32_t ms, long now);        /* one of the player's own, 12 KB: any of its page threads, no lock, no wait */
void kl_reserve(int deck, int kind, int plays, int place, int ahead, long now);      /* the keeper, with every look: frames */
void kl_memory(int mb, int least, long now);             /* so much is free, and so much should be */
int  kl_look(long now);                                  /* the keeper, after those: 1 = it has just stopped or begun again, and the log has said why */
int  kl_stopped(int kind, long now);                     /* 1 = nothing is copied from this stick now */
void kl_new(int kind);                                   /* another stick, or Song rescue was switched off and on: from the start. 0 = both */
#endif
