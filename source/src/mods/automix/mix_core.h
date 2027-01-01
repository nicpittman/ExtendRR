/* mix_core.h -- ExtendRR: AUTOMIX, the sums: where a mix begins and ends, how loud each song is on the way, and how the
 * beats stay together. No player addresses and no clock in here (tests/host_automix_test.c runs whole sets with it).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Beats are counted from the first one of a song's beat grid and kept x 65536 (q16), times in microseconds, tempo changes in
 * parts per million (10000 = 1 %).
 */
#ifndef MIX_CORE_H
#define MIX_CORE_H
#include <stdint.h>
#include "../phrases/phrases.h"
#include "../../ask/beatgrid.h"

enum { MX_SMOOTH, MX_QUICK, MX_CUT, MX_STYLES };
#define MX_APART 60000                   /* further from its own tempo than this no song is chosen */
#define MX_MOST  80000                   /* and further than this none is bent, however the old one is moved */
#define MX_FAR   40000                   /* further than this from its own tempo a song is laid over the old one for eight bars only: it runs wrong meanwhile */
#define MX_ROOM  5000                    /* so much of the slider stays free, to keep the beats together with */

/* ---- a song ---- */
#define MX_LINES 200
struct mx_song {
    struct bm_grid g; uint32_t beats;    /* beats 0 = it has no grid */
    uint32_t bpm_x100; int32_t len_ms;   /* its own tempo */
    uint16_t line[MX_LINES]; uint8_t kind[MX_LINES]; int lines;      /* beats where something begins, rising; kind: PHR_, of what begins there; the last one: the end */
    uint8_t known;                       /* they are rekordbox's phrases; 0 = counted, 16 bars each */
    uint16_t first_full;                 /* first beat with bass in the waveform analysis, 0 if unknown or already present */
};
/* g, bpm_x100 and len_ms are set; p: rekordbox's phrases, n = 0 without */
void    mx_lines(struct mx_song *s, const struct xrr_phrase *p, int n);
int32_t mx_ms(struct mx_song *s, uint32_t beat);                     /* where that beat is, ms; -1 = nowhere */
int32_t mx_last(struct mx_song *s, int more);    /* the last beat that counts, so many more allowed than the grid has */

/* ---- a mix ---- */
/* nothing; together; from one beat to the next (only CUT); when the old song has ended; the old one goes as an echo on a line, and the new one is
 * there; the old one goes down over some bars, and the new one comes on a line (no beats, or no memory for an echo) */
enum { MX_NONE, MX_BLEND, MX_CHANGE, MX_END, MX_ECHO, MX_FADE };
enum { MXW_OK, MXW_TEMPO, MXW_BEATS, MXW_LATE, MXW_SHORT, MXW_WIDE, MXW_SYNC, MXW_LOCK };      /* why it is no blend; LOCK: the beats did not come together */
enum { MXB_NONE, MXB_KEYS, MXB_INTRO, MXB_START, MXB_OUTRO, MXB_KIND, MXB_LATE, MXB_TEMPO };    /* why a blend is short: the keys clash; the new song has no intro, or a short one; the old one no quiet end; the kind of music; little time is left; further apart than MX_FAR */
struct mx_plan {
    uint8_t kind, why, bars, half;       /* half: 0 same tempo; 1 the new song counts half as fast; 2 twice as fast */
    uint8_t brief, early, clock;         /* MXB_; early transition; the old song has no beats: two a second are counted */
    uint16_t first_full;                 /* incoming song's first FULL section, in its own beats */
    int64_t from, swap, to;              /* beats of the old song: the new one is heard from here; the basses change places; the old one is gone. FADE: the old one goes down from here; the new one is heard; the old one is gone */
    uint32_t line; int64_t at;           /* the beat of the new song that falls on at, a beat of the old one: from, as it was planned. from can move after that, this pair stays */
    int32_t pre_us;                      /* so long before that it has to start, unheard: it stands that far before its line */
    int32_t ppm;                         /* its tempo against its own */
};
struct mx_ask {
    struct mx_song *old, *nw;
    int64_t beat; uint32_t bpm_x100;     /* the old song now, with its slider */
    int32_t pos_ms;                      /* where the new one stands */
    int32_t reach;                       /* how far the new deck's slider goes, ppm; 0 = it cannot be set */
    int sync;                            /* SYNC is on there, and the old deck is its MASTER: the player holds it in time. Any other SYNC is taken off before it starts (mix_door.h) */
    int style; int32_t lead_ms;          /* not before that much time */
    int64_t after; int now;              /* not before that beat of the old song, 0 = any; now: at the next bar, on a line or not */
    int plain;                           /* no blend, whatever fits */
    int clash, brief, echo;              /* the keys do not go together; music with short mixes; there is an echo */
};
#define MX_CLOCK 12000                   /* a song without beats: bpm_x100 and beat are given as if it had 120 BPM from its beginning */
int  mx_clash(int a, int b);             /* keys: (Camelot number - 1) * 2 + 1 for A, + 2 for B; 0 = not known. 1 = not the same number and no neighbours */
void mx_plan(const struct mx_ask *a, struct mx_plan *p);
/* where the new song's beat should be, as long as the old one is at beat */
int64_t mx_beat_of(const struct mx_plan *p, int64_t beat);

/* ---- how loud: of what fader and knobs give, 0..1. [0] the old song, [1] the new one ---- */
void mx_curve(float x, float vol[2]);    /* x: 0 at from, 1 at to */
/* Old deck's q16 beats. A four- or eight-bar crossfade, shortened only by the end of the blend. */
void mx_bass_window(const struct mx_plan *p, int64_t *start, int64_t *end);
float mx_even(float x, float swap);      /* x as the levels take it: at the swap both songs are at the middle, wherever that is */
void mx_tone(float x, float swap, float mid[2], float high[2]);      /* swap: x where the basses change places. Never two full mids */
#define MX_BACK .35f                     /* what stays of mids and highs that stand back: -9 dB */
void mx_fading(const struct mx_plan *p, int64_t beat, float *vol, float *bass);      /* FADE: the old song */

/* ---- the beats together ---- */
#define MX_WIN 9
struct mx_lock {
    int32_t win[MX_WIN]; int n;          /* the last readings: how far the new song is ahead, us */
    int64_t set_us;                      /* when the tempo was changed last */
    int32_t off, tune, worst;            /* the middle of them; what is added to the tempo, ppm; worst since it was locked */
    uint8_t locked;
    uint8_t fast; int32_t room;          /* 1: it is hardly heard yet, all of it at once; 2: not at all. No more than room, ppm, 0 = any */
    uint8_t sure; int32_t est; int64_t at;       /* where it is by the last changes and the readings, and when that was */
    int32_t step, want;                  /* the tempo goes only in steps of so many ppm (range WIDE), 0 = finely; the tempo without tune */
};
void mx_lock_new(struct mx_lock *l);
int  mx_lock_feed(struct mx_lock *l, int64_t now, int32_t off_us);   /* 1 = tune has a new value */
#define MX_TOGETHER_US 15000             /* so near is together */
#define MX_LOST_US     35000             /* so far is not */
#endif
