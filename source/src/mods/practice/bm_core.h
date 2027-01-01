/* bm_core.h -- ExtendRR: beatmatch practice, the game itself (rounds, lock test, score).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Pure C: no player addresses, no clock, no allocation, no log. The module feeds one sample of both
 * decks about every 20 ms; bm_feed answers with events and leaves state, result and score in the
 * game. The same samples always give the same answer (tests/host_practice_test.c).
 *
 * One deck plays (the reference), the other is the DJ's. The round starts when the DJ's deck starts,
 * is won when the beats have stayed together for the level's number of beats, and is void when SYNC
 * comes on. Units: beats in q16 (65536 = one beat), offsets in microseconds, tempo difference in
 * parts per million (10000 = 1 %). A positive offset or tempo = the DJ's deck is ahead or too fast.
 */
#ifndef RRMODS_BM_CORE_H
#define RRMODS_BM_CORE_H
#include <stdint.h>
#include "../../ask/beatgrid.h"       /* bm_beat, bm_grid */

/* what a deck is doing; POS = beat_q16 is good. LOOP and SLIP are for the log, no rule reads them */
enum { BM_LOADED = 1, BM_GRID = 2, BM_PLAYING = 4, BM_SYNC = 8, BM_POS = 16, BM_LOOP = 32, BM_SLIP = 64 };

struct bm_deck {
    uint32_t flags;
    uint32_t track;                 /* another number = another track */
    uint32_t bpm_x100;              /* with the tempo slider */
    uint32_t bar;                   /* beat of the bar 1..4 of the beat at or before the position, 0 = not known */
    int64_t  beat_q16;              /* beats since the first one of the grid */
};
struct bm_sample { uint32_t t_ms; struct bm_deck d[2]; };       /* t_ms: any clock that only goes up; may wrap */

enum bm_state { BM_WAIT, BM_READY, BM_MATCH, BM_HOLD, BM_DONE, BM_TIMEOUT, BM_VOID };
/* why it waits (what the DJ should do), or why the round is void */
enum bm_why {
    BM_W_NONE, BM_W_LOAD, BM_W_NOGRID, BM_W_SYNC, BM_W_STOP_ONE, BM_W_PLAY_ONE, BM_W_SHUFFLE, BM_W_TOO_FAR,
    BM_V_SYNC, BM_V_LOADED, BM_V_REF_STOP, BM_V_LEFT, BM_V_NO_DATA
};
enum bm_hint { BM_H_NONE, BM_H_FASTER, BM_H_SLOWER, BM_H_PUSH, BM_H_BACK };   /* level 1 only */
enum {                              /* events, one bit each */
    BM_E_READY = 1, BM_E_START = 2, BM_E_LOCKED = 4, BM_E_LOST = 8, BM_E_CORRECTION = 16, BM_E_DONE = 32,
    BM_E_TIMEOUT = 64, BM_E_VOID = 128, BM_E_LEVEL_UP = 256, BM_E_LEVEL_DOWN = 512
};

#define BM_LEVELS 5
struct bm_level {
    int32_t tol_us;                 /* a beat within this counts as together */
    int32_t tempo_zero_ppm;         /* tempo difference that scores nothing */
    uint32_t par_ms, limit_ms;      /* full time points up to par, none at the limit */
    uint32_t hold;                  /* beats to stay together after the lock */
    uint8_t arrows, says_locked;    /* help on the screen */
};
extern const struct bm_level bm_levels[BM_LEVELS];

struct bm_result {
    uint32_t lock_ms;               /* start of the round to the lock that held: its first beat, or a later last correction */
    int32_t  tempo_ppm;             /* mean tempo difference during the hold, signed */
    int32_t  worst_us;              /* furthest beat of the hold */
    int32_t  drift_us;              /* last 4 beats of the hold against its first 4 */
    uint32_t corr, corr_hold, lost; /* corrections before the lock, during the hold; locks that broke */
    int8_t   bar_off;               /* 0 = on the one, 1..3 beats late, -1 = not judged */
    int32_t  spread_us, range_us;   /* readings within one beat of the hold: middle half (mean), all of them (widest). For the log */
};
struct bm_score { uint8_t time, tempo, hold, corr, one, total; };       /* 25 25 25 15 10, total 0..100 */

#define BM_WIN 8                    /* beats that must be together before it is a lock */
#define BM_BIN 64                   /* samples kept per beat */
struct bm_game {
    /* to read */
    uint8_t state, why, hint, level, ref;       /* level 0..4; ref = the deck that sets the beat */
    uint8_t who;                    /* LOAD, NO GRID: which decks, bit 0 = deck 1 */
    struct bm_result res;           /* complete in BM_DONE */
    struct bm_score score;
    uint8_t played_level;           /* the level of res and score */
    uint32_t points, rounds, best;  /* this session: sum of score x level number, rounds done, best score */
    int32_t off_us, tempo_ppm;      /* the last beat's offset and tempo difference */
    uint32_t hold_n;                /* beats held so far */
    /* the game's own */
    uint8_t mul[2], any, good, bad, warm, out_n, last_play, have_pred, back; int8_t side;
    uint32_t t_last, t_start, t_end, t_ref, t_mine, t_pos, t_corr, track[2];
    int64_t bin_i, bin_last; uint32_t bin_t; int32_t bin[BM_BIN]; uint32_t bin_n; uint32_t bar_votes[4];
    uint32_t win_n, win_t[BM_WIN]; int32_t win[BM_WIN];
    int32_t pred_us, corr_ppm, head_us[4], tail_us[4];
    int64_t tempo_sum, spread_sum;
};

void bm_init(struct bm_game *g, int level);                             /* level 0..4 */
unsigned bm_feed(struct bm_game *g, const struct bm_sample *s);         /* events */
int bm_hides(const struct bm_game *g);                                  /* 1 = the numbers should be hidden now */
struct bm_score bm_score_of(const struct bm_level *l, const struct bm_result *r);
/* what the readout says now: at most 8 characters, "" = nothing. now_ms: the samples' clock */
const char *bm_text(const struct bm_game *g, uint32_t now_ms, char out[9]);
#endif
