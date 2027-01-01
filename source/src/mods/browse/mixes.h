/* mixes.h -- ExtendRR: which tracks mix well with the one that plays (the list BEST MATCHES).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Pure arithmetic: no player addresses, clock, log, lock or allocation. The caller says what plays
 * (mix_ask), judges every track once (mix_judge), hands over those that fit (mix_put) and gets the
 * best ones in order (mix_end). At most `cap` tracks are kept, so 20,000 tracks cost one pass and no memory beyond the caller's.
 *
 * Keys are numbers 0..23 = Camelot 1A, 1B, 2A, 2B ... 12A, 12B (keys.h xrr_keys_index), -1 = unknown.
 * BPM is x 100, 0 = unknown. Tempo changes are in 0.01 %.
 */
#ifndef XRR_MIXES_H
#define XRR_MIXES_H
#include <stdint.h>

/* how a track's key fits, as heard at the tempo it will play at */
enum { MIX_SAME, MIX_RELATIVE, MIX_UP, MIX_DOWN, MIX_BOOST, MIX_NOKEY, MIX_RELS };
/* its beat against the one that plays: 87 BPM fits 174 at half time */
enum { MIX_X1, MIX_HALF, MIX_DOUBLE };

/* What a track costs; the lowest sum is the best. This table is the whole ranking. */
typedef struct {
    uint16_t key[MIX_RELS];                  /* by relation */
    uint16_t percent;                        /* each 1 % of tempo change */
    uint16_t octave;                         /* half or double time */
    uint16_t off;                            /* between two keys (mix_fit.off is not 0) */
    uint16_t nobpm;                          /* BPM unknown */
} mix_weights;
extern const mix_weights MIX_WEIGHTS;
#define MIX_OFF_CENTS 25                     /* further than this from a key counts as between two keys */

typedef struct {                             /* what plays, and the deck the next track goes to */
    int key;                                 /* as written in the library */
    uint32_t bpm;                            /* now, with the tempo slider */
    int reach;                               /* largest tempo change of the next deck, 0.01 %, below 2500 */
    int shift;                               /* cents its sound is off the written key (Master Tempo off), else 0 */
    int follows;                             /* 1: the next deck's key moves with its tempo (Master Tempo off there) */
} mix_ask;

typedef struct {
    uint32_t at, cost;                       /* at: the caller's number for it; of equal ones the lower comes first */
    int16_t tempo;                           /* the change it needs, 0.01 %; 0 when its BPM is unknown */
    uint8_t rel, beat, nobpm;                /* MIX_SAME.., MIX_X1.. */
    int8_t semis, off;                       /* semitones and cents its sound moves against what plays */
    uint8_t same;                            /* what else they have in common: best.h; 0 here */
} mix_fit;

/* Does this track fit? 1 = yes, *f filled in (all but at). A track with neither key nor BPM never does. */
int mix_judge(const mix_ask *a, int key, uint32_t bpm, mix_fit *f);

typedef struct { mix_fit *out; int cap, n; } mix_rank;
void mix_begin(mix_rank *r, mix_fit *out, int cap);
void mix_put(mix_rank *r, const mix_fit *f);
int  mix_end(mix_rank *r);                   /* out[0..n) best first; returns n */

/* the relation of key b, heard semis semitones higher, to key a; -1 = does not fit */
int mix_relation(int a, int b, int semis);
/* cents between two speeds (1200 = twice as fast); 0 when one of them is unknown */
int mix_cents(uint32_t to, uint32_t from);

/* The deck to find tracks for, 0 / 1, or -1 when neither has a track. now: the deck the list is for already
 * (-1: just opened, or its track is gone); held: the user chose it; newer: the deck loaded last (-1 unknown).
 *   chosen by the user, or still playing: stays
 *   one deck plays: that one        both play: the one loaded last
 *   nothing plays: stays, or the one loaded last */
int mix_deck(const int has[2], const int plays[2], int newer, int now, int held);

#endif
