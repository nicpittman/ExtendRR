/* dt_rules.h -- ExtendRR, deck test: the rules it passes or fails by. Numbers in, one word and one reason out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The numbers stand in dt_rules.c, fixed before a run, and each run writes them into the log beside what it measured. Nothing of the
 * player in here and no clock: the same code is run against made-up faults (tests/host_dtrules_test.c), and each fault has to be
 * caught by its own rule and by no other.
 *
 * What the numbers rest on: the first run on the player (test9, two MP3 songs with Master Tempo): longest time between two
 * blocks 1.60 ms with two decks, 1.65 with three, 1.62 with four; decks 1 and 2 with 17.1 s decoded; Master Tempo with 1736 frames
 * waiting; an extra deck with 6.7 s decoded and 83 of 96 blocks ready, there 1.2 s after LOAD; 203 MB left.
 */
#ifndef XRR_DT_RULES_H
#define XRR_DT_RULES_H
#include <stdint.h>

enum dt_word { DT_NONE, DT_YES, DT_JUST, DT_NO, DT_OPEN };             /* OPEN: not known, because a condition was not met */

/* In the order in which they decide: first what the room would hear */
enum dt_rule {
    DT_R_GAP,                            /* us: the longest time between two blocks of the audio thread; the output holds 2.90 ms */
    DT_R_CLOSE,                          /* how many were over 2.40 ms, half a millisecond before a gap */
    DT_R_REAL1, DT_R_REAL2,              /* ms: the least decoded sound of deck 1, 2. Never counted near the end of a song */
    DT_R_TEMPO1, DT_R_TEMPO2,            /* frames: the least that Master Tempo of deck 1, 2 had made ahead */
    DT_R_LATE,                           /* blocks of an extra deck that were not there in time: a hole in ITS sound */
    DT_R_EXTRA3, DT_R_EXTRA4,            /* ms: the least decoded sound of deck 3, 4 */
    DT_R_RING,                           /* blocks: the fewest an extra deck had ready, of 96 */
    DT_R_READY,                          /* ms from LOAD to ready, without the time it left the stick to decks 1 and 2 */
    DT_R_STICK,                          /* ms: the slowest piece of 64 KB from the stick */
    DT_R_TURN,                           /* thousandths of the time: an extra deck waited for its turn at the stick */
    DT_R_QUEUE,                          /* thousandths of the time: a worker was ready to run and had no processor */
    DT_R_CPU0, DT_R_CPU1,                /* % of the seconds in which that core had less than 5 % free (what only takes idle time counts as free) */
    DT_R_MEMORY,                         /* MB left */
    DT_RULES
};
#define DT_NA INT32_MIN             /* not measured, or this player cannot say it */

struct dt_limit {
    const char *name, *unit;             /* for the log */
    const char *bad;                     /* in a DJ's words: what is wrong when it does not pass */
    int32_t yes, no;                     /* up to `yes` it is a YES, from `no` on a NO, between them ONLY JUST */
    uint8_t less;                        /* 1: less is worse */
    uint8_t need;                        /* 1: without this number there is no answer */
    uint8_t base;                        /* two decks alone may fail it too. 1: then the answer is not known; 2: then it does not count */
};
extern const struct dt_limit DT_LIMIT[DT_RULES];
#define DT_NEVER_UP   INT32_MAX          /* `no` of a rule that alone never says NO */
#define DT_NEVER_DOWN (INT32_MIN + 1)

int  dt_word_of(int rule, int32_t v);    /* DT_YES, JUST, NO; DT_NONE = not measured */
struct dt_answer { uint8_t word, rule, base; };                        /* rule: the one that decided, DT_RULES = none; base: two decks alone do it too */
/* v: the DT_RULES numbers of one part. alone: the same part with two decks alone, NULL = not run (yet) */
struct dt_answer dt_judge(const int32_t v[DT_RULES], const int32_t *alone);
/* 1 = the same part with two decks alone has to be run before this answer is fair */
int  dt_wants_alone(const int32_t v[DT_RULES]);
void dt_none(int32_t v[DT_RULES]);       /* all of them DT_NA */
/* v becomes the worse of the two, rule by rule: a long run is made of minutes */
void dt_worse(int32_t v[DT_RULES], const int32_t more[DT_RULES]);
/* of several parts: a NO decides, then what is not known, then ONLY JUST; which one it was */
int  dt_total(const struct dt_answer *a, int n, int *which);
/* "1.65 ms", "17.1 s", "83 of 96"; "?" = not known */
void dt_number(char *out, unsigned cap, int rule, int32_t v);

/* ---- does what a deck has decoded count now? ----
 * A song that comes to its end has little decoded, and that is right. In test9 that was taken for a deck that fell behind: with
 * 3.6 s of the song left it had 3.5 s decoded, which is all there was. */
struct dt_song {
    uint8_t loaded, playing, at_end;     /* at_end: xd_real_deck says so */
    int32_t ahead_ms;                    /* decoded after the place; -1 = cannot tell */
    int32_t left_ms;                     /* of the song; -1 = cannot tell */
    uint32_t song;                       /* another number for every song */
};
struct dt_deck { uint32_t song; long since, seen, runs; int32_t last; uint8_t armed; };          /* zero at first */
#define DT_FULL_MS 10000                 /* a real deck: so much was there once since the song came: from now on little is a sign ... */
#define DT_FULL_X  5000                  /* an extra deck keeps 8.9 s at most: 3 of its 11.9 s lie behind the place */
#define DT_ARM_MS  20000                 /* ... or it had so long for it */
#define DT_END_MS  3000                  /* the rest of a song that is not decoded, at most, when it comes to its end */
#define DT_JUMP_MS 1000                  /* a deck that runs dry loses at most twice the time that went by. More at once is a jump: SEARCH, a hot cue, the jog wheel */
#define DT_STEADY_MS 3000                /* after PLAY and after a jump Master Tempo starts from nothing */
enum { DT_C_AHEAD = 1, DT_C_TEMPO = 2 };
int  dt_counts(struct dt_deck *d, const struct dt_song *s, int32_t full_ms, long now);          /* every look; bits: ahead_ms counts, Master Tempo's reserve counts */

#endif
