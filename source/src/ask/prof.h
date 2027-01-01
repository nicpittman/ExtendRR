/* prof.h -- ExtendRR: the audio and screen counters of prof.c, for the headroom test.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_PROF_H
#define XRR_PROF_H
#include <stdint.h>

struct xrr_prof_count { uint32_t writes, underruns, play_frames;      /* since they are counted */
                        uint32_t max_gap_us; };                       /* longest between two writes, since the last xrr_prof_count() */
int  xrr_prof_audio(int in);                        /* only the audio writes: in = 1 puts the hook in, once; 0 = it is in, -1 = it is not */
int  xrr_prof_start(void);                          /* put the watch-only hooks in, once. 0 = the audio writes are counted. Poll thread */
void xrr_prof_count(struct xrr_prof_count *o);

/* The same places, looked at closer, while a test measures (xrr_span_use(1), core/xrr_span.h). Everything since the last call; one
 * reader at a time; the first call of a test only begins. A block is 64 frames of the sound, 1,451 us */
#define XRR_PROF_STEPS 16
struct xrr_prof_fine {
    uint32_t blocks, us, longest_us, longest_at;          /* the sound thread's own time for each block, and when the longest was (xrr_now_ms) */
    uint32_t step[XRR_PROF_STEPS];                        /* so many blocks of 0 to 99 us, 100 to 199 ... the last: 1,500 and more */
    uint32_t gap_us;                                      /* longest between two writes */
    uint32_t pics, wall_us, own_us, wall_longest, own_longest;        /* the player's PLAY picture: from start to end, and what it used of the processor */
    uint32_t updates, update_us;                          /* its way to the screen */
    uint32_t columns, timed, player_us, ours_us;          /* waveform columns; those with the clock on, and what the player's and our part of them took */
};
uint32_t xrr_prof_drops(void);                            /* underruns since they are counted; for as many readers as like */
uint32_t xrr_prof_late(void);                             /* how often a write came later than XRR_PROF_GAP, since they are counted; for as many readers as like */
void xrr_prof_fine(struct xrr_prof_fine *o);
uint32_t xrr_prof_gap(void);                              /* longest between two writes since this was last asked: for whoever must stop in time */

/* Closer still, also only while a test measures: steps of 25 us, and what ran in the longest blocks. The sound thread adds a few numbers for each
 * block and reads the clock twice more; no lock, no memory request, no other system call. One reader at a time */
enum { PT_BEATFX, PT_PAGE, PT_COLOR, PT_GROOVE, PT_SAMPLES, PT_DECKS, PT_LOAD, PT_N };       /* LOAD: the test's own, XRR_MASTER_TEST */
#define XRR_PROF_PARTS { "Beat FX", "FX page", "Color FX", "Groovebox", "samples and clips", "Decks 3 and 4", "the test's effects" }
#define XRR_PROF_NEAR  61                                 /* the last: 1,500 and more */
#define XRR_PROF_LONG  10
#define XRR_PROF_CLOSE 1088                               /* us: 75 % of the time a block has */
#define XRR_PROF_LATE  1451
#define XRR_PROF_GAP   2400                               /* half a millisecond before the player's store is empty */
struct xrr_prof_long {                                    /* only words of 32 bits: it is copied word by word */
    uint32_t us, at;                                      /* the thread's own time; when (xrr_now_ms) */
    uint32_t gap_us, waited_us;                           /* since the write before; so long it was kept from working in the middle of it, by other threads, a lock or the memory */
    uint32_t part[PT_N];                                  /* us of ours. What is left of `us` is the player's own sound and what interrupted it */
};
struct xrr_prof_near {                                    /* since the last call */
    uint32_t blocks, us, step[XRR_PROF_NEAR];
    uint32_t close, late, gaps;                           /* blocks over XRR_PROF_CLOSE and over XRR_PROF_LATE; so many times XRR_PROF_GAP between two writes */
    uint32_t gap_us, waited_us;                           /* the longest of each */
    uint32_t part[PT_N];                                  /* us of ours, all blocks */
    uint32_t clocks;                                      /* how often the clock was read for all of this */
    int32_t n; struct xrr_prof_long top[XRR_PROF_LONG];   /* the longest first */
};
void xrr_prof_near(struct xrr_prof_near *o) __attribute__((weak));
/* A guard for work that a test adds to the sound: 1 from the block after one that took longer than `us`, or came later than XRR_PROF_GAP. It stays 1 until
 * the guard is set anew. The sound thread asks. 0 us = no guard */
void xrr_prof_guard(uint32_t us) __attribute__((weak));
int  xrr_prof_guarded(void) __attribute__((weak));

#endif
