/* xd_hop.h -- ExtendRR, extra decks: hot cues, beat jumps and loops, without a gap and without a click. How: xd_hop.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Any thread but the audio thread. Every call answers XD_OK or why not (enum xd_why, decks.h), and nothing has changed then:
 *   XD_W_BUSY      it does not play (or its first block is not heard yet), or that makes no sense now: LOOP IN inside a loop
 *   XD_W_RANGE     it would lead out of the song, there is no such hot cue, or the loop would be too short
 *   XD_W_NOT_YET   the song's beats are not known, and that needs them
 * XD_OK = it comes. Without Master Tempo it is heard about 0.05 s later, with it later, because Master Tempo has read on
 * already. A jump on the beat waits for its beat; if it cannot be ready for that one, for the next. The latest press counts.
 * xd_seek and a new song end a loop and forget what waits; tempo, bend and Master Tempo change nothing of it.
 *
 * snap: the player's QUANTIZE, in eighths of a beat: 0 = off, 1, 2, 4, 8 = QUANTIZE BEAT VALUE 1/8, 1/4, 1/2, 1.
 */
#ifndef XD_HOP_H
#define XD_HOP_H
#include <stdint.h>
#include "../../ask/beatgrid.h"

enum { XD_CUES = 8, XD_MOST_BEATS = 512, XD_ALL_BEATS = 65536 };          /* of a loop or a jump on; back, to the start of any song: 6 hours at 180 BPM */
struct xd_cue { int32_t at, end; uint8_t set, rgb[3]; };     /* frames of the song; end > at: a saved loop; rgb 0, 0, 0 = no colour */

/* After xd_load_song, as soon as the analysis is read; both are forgotten with the song */
int xd_hop_song(int x, const struct bm_beat *b, uint32_t n);             /* its beats; copied */
int xd_hop_cues(int x, const struct xd_cue c[XD_CUES]);                  /* hot cues A .. H; the sound after each is made ready at once */
int xd_cues_read(const uint8_t *f, uint32_t n, struct xd_cue c[XD_CUES]);            /* (xd_cues.c) out of a whole ANLZ0000.EXT, or .DAT, that is this song's: how many */

int xd_hop_cue(int x, int i, int snap);          /* hot cue 0 .. 7. A saved loop begins to loop. It stands: XD_W_BUSY, start from c[i].at as with PLAY */
int xd_hop_beats(int x, int n);                  /* so many beats on, or back: at once, the place in the beat stays. In a loop the loop moves */
#define XD_THIRD 11                              /* n32, asked for and given back: a third of a beat to the frame, not 11 / 32 */
int xd_loop_auto(int x, int n32, int snap);      /* a loop of n32 / 32 beats from here; in a loop: that size, or out of it if it has it already */
int xd_loop_in(int x, int snap);                 /* from here ... */
int xd_loop_out(int x, int snap);                /* ... to here, and it loops */
int xd_loop_exit(int x, int snap);               /* out of the loop; not in one: back into the last one */
int xd_loop_size(int x, int up);                 /* 1 = twice as long, 0 = half */
int xd_hop_slip(int x, int32_t frames);          /* so many frames of the song on, or back, in one step: SYNC. In a loop it stays in it. A place asked for before and not heard yet counts as reached */
void xd_loop_keep(int x, int32_t in, int32_t out);           /* the loop to go back into with xd_loop_exit, of a song that was taken off for a while. Right after its load */
int xd_loop_slip_out(int x);                     /* out of the loop, to where the song would be without it. That is behind its end: XD_W_RANGE, and only out of the loop */

/* AUTO CUE (xd_first.c): looks through n frames from `from` on, as far as they are decoded. *at = the first one as loud as level (1 = full), -1 = there is
 * none. -> how many were looked at, 0 = nothing is there yet, -1 = no song. One thread */
int xd_first_sound(int x, int32_t from, int n, float level, int32_t *at);

struct xd_hop_info {
    uint8_t  loop;                               /* 0 none, 1 there is one to go back to, 2 it loops, also while that is still on its way */
    uint8_t  in_set;                             /* LOOP IN was pressed, LOOP OUT is waited for */
    uint8_t  waits;                              /* a jump or a change of the loop is on its way ... */
    int8_t   cue;                                /* ... to this hot cue, -1 = to none */
    int32_t  wait_ms;                            /* until it is heard; -1 = not known yet */
    int32_t  in, out;                            /* of that loop, frames; in alone while in_set */
    int32_t  n32;                                /* its size in 32nds of a beat, 0 = no whole number of them */
    uint8_t  beats;                              /* the song's beats are known */
    struct xd_cue c[XD_CUES]; uint8_t ready;     /* one bit for each cue whose sound is decoded */
};
int xd_hop_get(int x, struct xd_hop_info *o);    /* for the screen; 0 = read */
#endif
