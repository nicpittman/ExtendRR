/* ctc_int.h -- ExtendRR: CATCH, inside: an empty pad of the sample pad catches what its deck just played, and plays it as a loop.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   catch.c      the pads: what a press does, catching, emptying, bringing back           (key thread; the sample pad's small thread)
 *   ctc_cut.c    where the last bars began and ended in what was heard                     (the small thread; plain C)
 *   ctc_room.c   where both decks are in their beats, and which one the loops follow       (the small thread)
 *   ctc_sound.c  the last 23 s of both decks in memory, and the loops into the master      (sound thread)
 *   ctc_voice.h  the clock and the voices                                                  (sound thread; plain C)
 *   ctc_draw.c   a pad's field in the panel, and the sign while a loop sounds              (menu thread)
 *
 * Beats are doubles: 1.0 is one beat, and a bar begins at every multiple of 4. A block is the player's own, 64 frames.
 */
#ifndef XRR_CTC_INT_H
#define XRR_CTC_INT_H
#include <stdint.h>
#include <stddef.h>
#include "../../ui/ui.h"
#include "samples.h"

#define CTC_PADS   8
#define CTC_BLOCK  64
#define CTC_LOG    16384u                 /* blocks kept: 23.8 s, 4.2 MB for each deck */
#define CTC_RING   (CTC_LOG * CTC_BLOCK)  /* the same in frames */
#define CTC_NO     INT32_MIN              /* in the log: the deck stood, or its beats are not known */
#define CTC_ONE    65536                  /* one beat, in the log */
#define CTC_SEAM   256                    /* frames, 5.8 ms: a loop's end goes over into what was heard before its beginning */
#define CTC_EDGE   32                     /* frames beside the loop, so that a place between two samples can be worked out at both ends */
#define CTC_COLS   96                     /* its picture */

/* ---- a loop. Written once by the small thread, then only read ---- */
struct ctc_loop {
    const int16_t *pcm;                   /* left and right in turn; CTC_EDGE more before and after it */
    int32_t len; int bars, deck;          /* frames; 1, 2, 4, 8; the deck it was caught from, 0 or 1 */
    double beat;                          /* frames of one beat, as it was heard */
    float gain;                           /* as loud as that deck with its fader up */
    uint32_t end;                         /* the block it was cut at: another length is cut at the same place */
    uint8_t shape[CTC_COLS];              /* 0..255 */
    void *mem; uint32_t bytes;
};

/* ---- ctc_cut.c ---- */
enum { CTC_OK, CTC_WAIT, CTC_STANDS, CTC_SHORT, CTC_UNEVEN };
struct ctc_cut { int bars; int32_t back, len; double beat; uint32_t wait; };      /* back: frames from the loop's beginning to the end of the log; wait: blocks until the bar is over */
/* log: CTC_LOG places, block i at i % CTC_LOG; n: blocks written so far; step: how much of a beat (CTC_ONE) one block is.
 * The last `bars` whole bars, or as many as were heard in one go: 4, 2, 1. Pressed less than half a beat before a bar's end that bar counts: CTC_WAIT */
int ctc_cut(const int32_t *log, uint32_t n, int32_t step, int bars, struct ctc_cut *o);

/* ---- ctc_room.c ---- */
struct ctc_line {                         /* a song's beats around where it is now: a straight line */
    double pos, beat;                     /* at this place, in frames of the song, it is this beat */
    double each;                          /* beats for each frame of the song */
    double rate;                          /* beats for each of our frames */
    double speed, late;                   /* frames of the song for each of ours; frames between the place and what is heard */
    uint32_t engine; int32_t ok;
};
struct ctc_room { struct ctc_line l[2]; int32_t ref, lows; };         /* ref: the deck the loops follow, -1 = none; lows: 1 = loops keep theirs */
enum { CTC_D_NONE, CTC_D_STANDS, CTC_D_NO_GRID, CTC_D_PLAYS };
int  ctc_room_known(void);                /* the player's words for it are the known ones */
void ctc_room_look(void);                 /* the small thread, every 25 ms */
int  ctc_room_deck(int d);                /* CTC_D_ */
int  ctc_room_cut(void);                  /* the loops have no lows now */
float ctc_room_level(int d);              /* what the channel makes of a song with its TRIM as it is now */

/* ---- ctc_sound.c ---- */
int  ctc_sound_known(void);
int  ctc_sound_start(void);               /* the small thread: memory, and from now on it listens. 0, or -1 = no memory */
void ctc_sound_run(int on);               /* off: the loops end, and nothing is written down any more */
void ctc_sound_mix(float *lr, int n, float vol);          /* the sound thread, from the sample pad's own place */
int  ctc_sound_idle(void);                /* 1 = it does not need the next block */
void ctc_sound_room(const struct ctc_room *r);
const int32_t *ctc_sound_log(int d, uint32_t *n);
/* frames of deck d from `back` frames before the end of block n - 1; 0 = all of them still there after the copy */
int  ctc_sound_copy(int d, uint32_t n, int32_t back, int16_t *to, int32_t frames);
void ctc_sound_loop(int p, const struct ctc_loop *l);     /* what pad p plays; NULL = nothing, what sounds ends in some ms */
int  ctc_sound_holds(const struct ctc_loop *l);           /* it may still be read */
void ctc_sound_want(int p, int on, int now);              /* key thread: sounds or not, on the beat; now: at once */
int  ctc_sound_wants(int p);
enum { CTC_SILENT, CTC_COMES, CTC_SOUNDS, CTC_GOES };
int  ctc_sound_is(int p, int *beat);      /* CTC_..., and which beat of the loop it is at */
int  ctc_sound_cost(unsigned *mean, unsigned *longest);      /* blocks since the last look; tenths of a microsecond for one, microseconds */

/* ---- catch.c ---- */
extern struct ctc_loop *ctc_loops[CTC_PADS];              /* by __atomic_ */
enum { CTC_P_NOT, CTC_P_FREE, CTC_P_WORKS, CTC_P_LOOP };              /* not ours; empty; it is being caught; there is a loop */
int  ctc_pad(int p, const struct ctc_loop **l);
const char *ctc_pad_says(int p);          /* why the last press caught nothing, for a moment; NULL */
int  ctc_bars(void);
int  ctc_len(void);                       /* of the pad that is held */
int  ctc_undo(int p);                     /* SHIFT + this pad brings back what was emptied */
int  ctc_fresh(int p);                    /* caught, and never played yet */
int  ctc_held(void);                      /* the pad that is down, -1 = none of ours */
int ctc_lows_mode(void);                  /* 0 auto, 1 cut, 2 full */
#endif
