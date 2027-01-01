/* arc_score.h -- ExtendRR: RR Arcade, the best scores, and the same as a small text for the stick.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_ARC_SCORE_H
#define XRR_ARC_SCORE_H
#include <stddef.h>
#include <stdint.h>

#define ARC_SONG_BESTS 200                /* scores that belong to a song: the one not played for longest goes */
#define ARC_BESTS (ARC_SONG_BESTS + 56)
#define ARC_SCORE_TEXT (ARC_BESTS * 52 + 240)        /* room for all of it as text */
struct arc_best {                         /* everything but the score says what it is the best of */
    char game[12];
    uint32_t song;                        /* a number made of title, artist and length, never a name; 0 = no song */
    int32_t score;
    uint8_t who, level, record;           /* 1 or 2 players, 0 = no matter; the game's own number, such as the track */
    uint8_t less, keep;                   /* less: a time in ms, less is better. keep 0: until power off, never in the text */
};
struct arc_scores { struct arc_best best[ARC_BESTS]; uint32_t n; uint8_t unsaved; };      /* oldest first. unsaved: something new for the text */

int  arc_score_best(const struct arc_scores *s, const struct arc_best *of, int32_t *out);      /* 1 = there is one */
int  arc_score_top(const struct arc_scores *s, const struct arc_best *of, int32_t *out);       /* the same over every track (record) of it, without a song */
int  arc_score_add(struct arc_scores *s, const struct arc_best *b);        /* 1 = a new best, or the first */
size_t arc_score_text(const struct arc_scores *s, char *out, size_t cap);
int  arc_score_read(struct arc_scores *s, const char *text, size_t n);     /* adds what is better. -1 = damaged: taken as empty */
#endif
