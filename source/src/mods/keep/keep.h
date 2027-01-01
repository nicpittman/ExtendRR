/* keep.h -- ExtendRR: a deck's song in memory, for the screens (src/mods/keep).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_KEEP_H
#define XRR_KEEP_H
#include <stdint.h>
#include "../../ask/rows.h"          /* xrr_keep_says */
/* 1 = a deck whose song is in memory plays on when its stick is pulled or stopped (three more hooks on the stick's way out).
 * 0 = the song is copied and read from memory, and a stick that goes ends as on a stock player: EMERGENCY LOOP */
#ifndef KEEP_LEAVING
#define KEEP_LEAVING 1
#endif
enum { KEEP_NOT, KEEP_COMING, KEEP_ALL, KEEP_ALONE };      /* nothing; a part; all of it to its end: its stick may go; its stick is gone and it plays from memory */
int xrr_keep_state(int deck);            /* deck 0/1. Any thread, no lock */
int xrr_keep_percent(int deck);          /* how much of it is in memory */
/* The setting is on, this deck has a song, and nothing would play on if its stick went now: why, in a few words for the DJ. NULL = it is protected, at
 * least for a while, or there is no song, or the setting is off. Any thread, no lock. A song whose copy only begins has a few seconds before it counts */
const char *xrr_keep_bare(int deck);
/* Its stick is in and a part of the song is here: so many seconds from now on would play, then a long loop. It grows as the copy goes, and stays if
 * there is no room for all. -1 = it is not so, or all of it is here. Any thread, no lock */
int xrr_keep_part(int deck);
int xrr_keep_left(int deck);             /* its stick is gone: seconds it plays before it loops; -1 = to the end of the song, or it loops already, or its stick is there; -2 = it loops later, nobody knows when */
/* Its load record says that a deck is empty, and it is not: the player took the song off its screens when the stick went and plays on what it has read, or it
 * stands and Song rescue has its song. As long as that goes on, the seconds that are left; -2 = not known how many; -1 = it is empty. kind and id: the song it had last. Also with Song
 * rescue off. Any thread, no lock */
int xrr_keep_sounds(int deck, int *kind, uint32_t *id);
/* 1 = the deck plays, asked of the engine: also right when the stick went and took the player's own clock for that deck with it */
int xrr_keep_plays(int deck);
/* Where the deck is in its song, and how long that is, in ms, asked of the engine too: the seconds that are left above are only of what is here. 1 = known */
int xrr_keep_clock(int deck, int *at, int *total);
/* An extra deck is about to read a song of so many MB into memory: it comes first. Copies go back, those of decks that stand before the others,
 * and what has been played before what comes, until so much and what the player needs is free. Waits for it, a few ms, at most 0.5 s. Not for an audio thread */
void xrr_keep_room(int mb);
int64_t xrr_keep_near(const void *stream, int64_t at, int n);     /* of such a song: the place nearest to this byte from which n bytes are here (or all to its end), -1 = nowhere. Any thread, no lock */
int xrr_keep_gone(const void *stream);   /* 1 = this page stream's stick is gone and we give what is here: more never comes, unless it is put in again. Any thread, no lock */
int xrr_keep_loops(int deck);            /* RESCUE: its stick is gone, the song is at the end of what is here, and it loops so many beats; 0 = not */

/* ---- the small disk beside a song, and what is said (keep_sign.c). Any thread, no lock ----
 * deck 0/1, and 2/3 for Deck 3 and 4, whose songs are in memory anyway. 0 = no sign: no song, Song rescue is off, or it is to be silent.
 * 1 .. 99 = so many % are here. While the setting is `silent` only KEEP_SIGN_LEFT comes: that song will not play to its end */
enum { KEEP_SIGN_BARE = -1,              /* nothing protects it: the stick has to stay */
       KEEP_SIGN_ALL = 100,              /* all of it is here: its stick may go */
       KEEP_SIGN_OUT = 200,              /* its stick is out, and it plays from memory to its end */
       KEEP_SIGN_LEFT,                   /* its stick is out, and only a part is here */
       KEEP_SIGN_BACK };                 /* it plays from memory, and its stick is in again */
int xrr_keep_sign(int deck) __attribute__((weak));      /* a build without Song rescue: NULL */
enum { KEEP_SAYS_SILENT, KEEP_SAYS_SIGN, KEEP_SAYS_CLEAR };      /* setting rescue_says */
int xrr_keep_talks(void);
/* The song of a deck, for the page and the list of songs in memory. 1 = o has it, 0 = that deck has none. Menu thread */
struct xrr_kept {
    int kind; uint32_t id;               /* its stick, 2 USB1, 3 USB2, and its number there */
    int sign, percent, mb, of;           /* xrr_keep_sign as if `clear`; so much of it is here, and so many MB of so many */
    int secs;                            /* from where the deck is, so many seconds are safe; -1 = to its end; -2 = not known yet */
    int len;                             /* the song's length in seconds, 0 = not known */
    const char *why;                     /* not all of it is here: why, in a few words; else "" */
    char title[96];
};
int xrr_kept(int deck, struct xrr_kept *o);
int xrr_keep_mb(void);                   /* MB that all copies use now, without the songs of Deck 3 and 4 */
int xrr_keep_free(void);                 /* MB that are free, as Song rescue reckons; it leaves LEAVE_MB of them alone */
int xrr_keep_most(void);                 /* MB: the most it ever takes */
int xrr_keep_runs(void);                 /* Song rescue is at work now */
int xrr_keep_copying(void);              /* an actual file read is active or just ended; read-only, any thread */
/* TRACK SEARCH, key thread: by -1 back, +1 on. 1 = kept: the song has gone back to its beginning in memory. 0 = the player's (keep_jump.c) */
int xrr_keep_track(int deck, int by) __attribute__((weak));
void xrr_keep_keys(int on) __attribute__((weak));      /* the poll thread: that is wanted now */
#endif
