/* dc_sync.h -- ExtendRR, deck C: in time with the deck that plays. Readings in, small orders out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * START. PLAY starts the song at once, as on a deck of the player with SYNC on: at the room's tempo, and on the beat that is
 * nearest to the moment the hand was there. A few hundredths beside it and it starts exactly where it stands; what is missing
 * is made up by running a little faster or slower. Further beside and it starts at the place in the song that belongs to this moment.
 * ON THE BAR. Only for the deck test and "Show me how": it is heard from where it stands on the next bar of the room. It runs
 * from a little before that place, with its volume at nothing. While it runs like that its distance from the room's beat is
 * measured and taken away, first with a jump, then by running a little faster or slower. On the bar the volume opens.
 * STAY. Afterwards the distance is looked at twice a second. More than 1.5 ms and it is taken away, at 1 % at most. A push
 * with the jog wheel is not taken away: from then on that is the distance to keep.
 * AGAIN. SYNC, or another deck became the MASTER, or the MASTER plays again: the room's tempo and its nearest beat. Far beside the beat it goes there in
 * one step, as a deck of the player does (its startBeatSync: a jump with a fade); the step has no hole (xd_hop_slip). What is left of it, and where only
 * this deck is heard all of it, by running faster or slower for a moment (dc_orders.c, dk_follow_master).
 *
 * Beats are counted in 1/65536. Nothing of the player in here and no clock.
 */
#ifndef XRR_DC_SYNC_H
#define XRR_DC_SYNC_H
#include <stdint.h>
#include "../../ask/beatgrid.h"

enum { DC_S_OFF, DC_S_COMING, DC_S_LOCKED, DC_S_FREE };      /* stands; runs unheard to the bar; follows the room; runs by itself */
enum dc_time { DC_T_NONE, DC_T_IN, DC_T_BEAT, DC_T_AHEAD, DC_T_BEHIND, DC_T_TEMPO };

struct dc_look {                 /* all of one moment */
    int64_t  us;                 /* now */
    int      room;               /* a deck plays that has beats */
    int64_t  room_q16;           /* its beats since the first one, */
    uint32_t room_bar;           /* 1 .. 4, 0 = its bars are not known, */
    uint32_t room_bpm;           /* x 100, as it is heard */
    int      moves;              /* deck C has begun to play from where it was last sent */
    int32_t  pos;                /* its frame that is heard next */
};
struct dc_do {                   /* what to do now; only what is set */
    uint8_t tempo_set, seek_set, volume_set, play_set, bend_set, slip_set, volume;
    int32_t tempo, seek, bend, slip;             /* % x 1000; frame; % x 1000; so many frames on, or back, in one step and without a hole */
};
struct dc_sync {
    int      st, k2;             /* k2: beats of deck C in two beats of the room: 1, 2, 4 */
    int64_t  unit;               /* a bar, or a beat where bars are not known */
    int32_t  tempo, bpm;         /* of deck C: tempo; its own BPM x 100 */
    int32_t  goal;               /* the tempo it is on its way to, SOFT_RATE at most; else the same */
    uint8_t  align, soft;        /* the nearest beat has to be found yet; so that the room does not notice */
    uint8_t  step;               /* 1 = it may go there in one step, once; 2 = that is on its way, */
    int64_t  step_e, step_us;    /* it was so far beside before; not waited for after this */
    uint32_t room_bpm;           /* the room's that this tempo was made for */
    int32_t  cue; int64_t cue_q16, at;           /* where it is heard from; its beat there; the room's beat at that moment */
    int64_t  was_us, quiet_us;   /* the last look; no reading counts before this */
    int32_t  lag_us;             /* from a jump to its first sound */
    int32_t  jump_us; uint8_t fresh;             /* the same as the starts of this deck have shown it, kept from start to start; it has just started with a jump */
    int32_t  e[7]; int n; int64_t sum;
    int64_t  shift_us, kept_us;  /* still to make up; the distance the hand gave it */
    int32_t  bend; uint8_t gentle;               /* 0 fast, 1 by itself, 2 another MASTER, 3 the hand on the wheel */
    int64_t  left_us;            /* until it is heard */
};
/* % x 1000 that brings a song of `bpm` to the room's (both x 100), at half or twice the beats if that is nearer; 0 = done, -1 = more than 20 % */
int  dc_sync_match(uint32_t room, uint32_t bpm, int32_t *tempo, int *k2);
/* PLAY: it is heard at once. made: it stands at `from` and its sound is made, at `tempo`. 1 = in time with the room; 0 = there is nothing to be in time with
 * (or tempos too far apart, or no beats, then at least the tempo) */
int  dc_sync_now(struct dc_sync *s, const struct dc_look *l, struct bm_grid *g, uint32_t bpm, int32_t from, int32_t tempo, int made, struct dc_do *o);
/* On the bar: 1 = it comes; 0 = as above, it starts at once */
int  dc_sync_start(struct dc_sync *s, const struct dc_look *l, struct bm_grid *g, uint32_t bpm, int32_t cue, int32_t tempo, struct dc_do *o);
void dc_sync_alone(struct dc_sync *s, int64_t us, uint32_t bpm, int32_t cue, int32_t tempo);          /* it plays from there at once and by itself: CUE is held */
void dc_sync_step(struct dc_sync *s, const struct dc_look *l, struct bm_grid *g, struct dc_do *o);
enum { DC_A_BEND, DC_A_SOFT, DC_A_STEP };        /* how it gets there: runs faster or slower; so slowly that the room does not notice; in one step if it is far */
/* It plays: in sync with the room again. how: DC_A_. 0 = done; -1 = there is no room, or its tempo is too far away: nothing changes;
 * 1 = its own song has no beats: only the tempo */
int  dc_sync_again(struct dc_sync *s, const struct dc_look *l, struct bm_grid *g, uint32_t bpm, int how, struct dc_do *o);
void dc_sync_push(struct dc_sync *s, int64_t us);        /* the jog wheel: so much further, or back */
void dc_sync_tempo(struct dc_sync *s, int32_t tempo);    /* the slider: it no longer follows */
int  dc_sync_beats(const struct dc_sync *s, const struct dc_look *l);     /* until it is heard, 0 = it is */
int  dc_sync_time(const struct dc_sync *s, const struct dc_look *l, struct bm_grid *g);      /* enum dc_time */
/* The same, and for the log how far deck C is before the room's beat (ms, below 0 = behind) and on which beat of the bar beside the room's (-2 .. 2) */
int  dc_sync_beside(const struct dc_sync *s, const struct dc_look *l, struct bm_grid *g, int *ms, int *beats);
#endif
