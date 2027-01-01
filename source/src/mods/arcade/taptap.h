/* taptap.h -- ExtendRR: RR Arcade, TAPRR: what its files share, and what its tests look into.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_TAPTAP_H
#define XRR_TAPTAP_H
#include "arc_gfx.h"

/* The windows, in ms to each side of a note: easy, normal, hard. The first ones (45 110, 35 90, 25 70) were too hard */
#define TAP_PERFECT { 65, 50, 35 }
#define TAP_GOOD    { 160, 125, 85 }

#define TAP_NOTES 3000                    /* HARD has about 5 a second */
enum { TAP_PAIR = 1, TAP_PART = 2 };      /* flag: one of two at once; the first of a new part of 16 bars */
struct tap_note { uint32_t smp; uint16_t hold_ms; uint8_t lane, flag; };      /* hold_ms 0 = a tap */

/* The notes of a whole song, taptap_notes.c. The same song and level give the same notes. 0 = no beat grid or no waveform.
 * What holds for every song (tests/arcade_taptap_test.c):
 *   - never more than two at once, and two only from NORMAL on, on a full beat where low and loud meet, 2 s apart at least,
 *     with no other note for most of a beat after them
 *   - never closer than 400 / 170 / 95 ms, the same lane never within 400 / 240 / 180 ms
 *   - quick ones run up or down the lanes, four at most
 *   - long ones on every level, where a sound stays (a voice, a pad, a bass), one at a time, then a rest. Meanwhile nothing on EASY,
 *     else full beats only
 *   - where the song rests, so do the hands */
int tap_notes_make(struct tap_note *out, int room, const struct arc_music *m, int level);

enum { TAP_OPEN, TAP_HIT_PERFECT, TAP_HIT_GOOD, TAP_MISSED, TAP_SKIPPED,      /* what became of a note; skipped: the music jumped over it, or it lies outside the game */
       TAP_EARLY, TAP_LATE, TAP_HELD, TAP_LET_GO };       /* only words: a good one, which way it was off; a long one, held to its end or let go before */
#define TAP_SAMPLES 9
#define TAP_PRESSES 24
struct tap_side {
    int32_t score; int streak, best, perfect, good, missed, stray;        /* stray: pads hit for nothing while notes were about */
    int32_t late_sum; int late_n;         /* ms, over all hits, what was learnt included: is TIMING right? */
    int16_t learnt;                       /* as tap_learnt, of these hands */
    struct { int32_t at; uint8_t lane; } press[TAP_PRESSES]; uint32_t presses;      /* the last ones, and how many there were: what is learnt from */
    struct tap_sample { int32_t ms; uint32_t presses, notes, met; } sample[TAP_SAMPLES]; uint32_t samples, taught, met;      /* of the last notes that taught something: how late the press, and how many presses,
                                           * notes and notes with a press there were until then. The notes before taught are done with that */
    uint32_t next;                        /* all notes before this one are done */
    int hold, hold_paid, gone;            /* the note that is held, -1 = none; quarters of a second paid for it; the last one that was let go too soon, -1 */
    int longs, dropped;                   /* long ones that were begun, and let go too soon */
    uint8_t held, word;                   /* ARC_ bits that are down; the word that shows: TAP_, 0 = none */
    uint16_t word_ms, lane_ms[4];         /* since the word, since the last hit in each lane; 65535 = long ago */
    uint8_t lane_how[4];
    uint16_t press_ms[4];                 /* since the pad went down, hit or not */
    uint16_t time_ms;                     /* TIMING was changed so long ago */
    float heat;                           /* 0 .. 5, what the world shows: follows the streak, and winds down in a second */
    uint8_t did[TAP_NOTES];
};
struct taptap {
    int players, level, whole; uint32_t rnd, ms;
    uint32_t count, last;                 /* notes; the last that counts */
    uint32_t was; int started, silent_ms;        /* where the music was at the last step */
    struct tap_side side[2];
    struct tap_note note[TAP_NOTES];
};
#define TAP_AHEAD { 1600, 1400, 1200 }    /* ms: a note is seen so long before it is due. Slower ones look due while they only touch their ring */
#define TAP_TIMING_MAX 200
extern int16_t tap_timing;                /* TIMING, ms: the song is heard so much later than the player says where it is. Pads and picture both follow it. arcade.c keeps it */
#define TAP_LEARN_MAX 180
extern int16_t tap_learnt;                /* where the next game begins, kept like TIMING. ms: so much later than the note do the hands of this player come. What counts reaches from the note to there, so a
                                           * press while the note is on its line is always right. Never the picture: hands that follow the picture would then push it further and further from the sound */
extern const uint32_t tap_lane[4];        /* the lanes and their pads */
struct tap_tells { int hits, late, perfect, missed, stray, longs, dropped, level; };      /* late: ms, on average */
void tap_tell(const void *g, struct tap_tells *o);     /* deck 1, for the log: is TIMING right on the real player, and are the notes? */
int  tap_accuracy(const struct tap_side *s);      /* 0 .. 1000 */
int  tap_heat(int streak);                /* 0 .. 5: 0, 16, 32, 64, 128, 256 */
void taptap_draw(const void *g, struct arc_canvas *c, const struct arc_music *m);
void taptap_summary(const void *g, struct arc_canvas *c, const struct arc_final *f);
void taptap_cover(struct arc_canvas *c, float x, float y, float z, float beat);
#endif
