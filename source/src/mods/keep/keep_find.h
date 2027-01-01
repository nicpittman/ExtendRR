/* keep_find.h -- ExtendRR: which file a deck of the player reads its song from, and from which stick (keep.c is the module).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef KEEP_FIND_H
#define KEEP_FIND_H
#include <stdint.h>
struct kf_song {
    uint32_t stream, page;                       /* the player's LocalInputStream and the page stream around it (0 = not known: found by its reads) */
    uint64_t size;
    uint32_t reader;                             /* the player's file reader, with the way 1 */
    int kind, way;                               /* 2 = USB1, 3 = USB2; 1 = found in the deck's reader, 2 = by its reads */
    char how[150];                               /* for the log: what was found, or which look said no, with the value that was there */
};
/* The song deck d has open, every step of the way checked. 1 = found, 0 = no: how says which look it was. Ask kp_mark before and give it to
 * kp_take, which then knows that the stream is still the same. The keeper's thread only */
int  kf_deck(int d, struct kf_song *f);
/* 1 = the song deck d has open is on this stick of ours for certain, also when we cannot keep it: its path says so, and the deck's load record no other one.
 * A song that comes over LINK, or from the other stick, has nothing to do with this one. Any thread, no lock */
int  kf_from(int d, int kind);
uint32_t kf_stream(int d);                       /* its LocalInputStream as the deck's reader has it, 0 = not found. Any thread, no lock; kp_mark before */
/* Frames: how far the player itself has the song of deck d, on what is decoded and in its own pages, without the stick and without a copy of ours. Of a
 * 320 kbit MP3 that is 95 s, of a FLAC 45 s, of a WAV 35 s. 0 = not known */
int  kf_own_end(int d);
int  kf_hears(int d, uint32_t page);              /* 1 = the decoder of deck d sleeps after a read that failed, and when it is woken it hears of the next one, too. Only while this page stream is held (kp_go_on) */
void kf_reads(uint32_t stream);                  /* the player reads it now: any of its page threads, no lock, no wait */
void kf_closed(uint32_t stream);                 /* it is about to be deleted. Before kp_closed */
#endif
