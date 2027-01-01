/* clip_int.h -- ExtendRR: films from the stick, what clip.c and clip_roll.c share.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Two places for a film: VJ View's and Rickroll's. A film is read, checked and given back by one thread of clip.c. Who uses it says
 * so (clip_take, clip_give), and it goes only when nobody does and the sound thread is out of it too.
 */
#ifndef XRR_CLIP_INT_H
#define XRR_CLIP_INT_H
#include "clip.h"
#include "clip_file.h"
#include "clip_show.h"
#include "clip_voice.h"

#ifndef CLIP_ROLL_MS
#define CLIP_ROLL_MS 30000                 /* of a film for Rickroll, at most */
#endif
struct film { struct clip_dec d; struct clip_file f; int broken; };      /* its bytes: clip.c's */
enum { CLIP_VIEW, CLIP_ROLL, CLIP_PLACES };
enum { CLIP_NONE, CLIP_LOADING, CLIP_READY, CLIP_BAD };

void clip_want(int place, int film);       /* that film of the list, -1 = none any more. Not from the key and the sound thread */
int  clip_state(int place, const char **why);            /* CLIP_...; why, for BAD: a few capitals. Of the film that is wanted now */
struct film *clip_take(int place);         /* NULL = not there now, and then no clip_give */
void clip_give(int place);
struct clip_voice *clip_voice(int place);
void clip_sounds(void);                    /* a voice was started: the sound thread has to look */
const uint32_t *clip_pixels(struct film *m, uint32_t frame);          /* the picture for that frame of sound; the view's thread */
void clip_roll_poll(void);
void clip_roll_begin(void);                /* power-on: is the player's code for a start as known */
int  clip_roll_runs(void);
enum { ROLL_SAYS_NOTHING, ROLL_SAYS_WAIT, ROLL_SAYS_ARMED, ROLL_SAYS_NO };
int  clip_roll_says(void);                 /* for the line on the screen */
int  clip_sound_way(void);                 /* poll thread, when a sound is wanted for the first time: 1 = there is a way in */
#endif
