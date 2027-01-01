/* movie_int.h -- ExtendRR: what the files of src/mods/movies share.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_MOVIE_INT_H
#define XRR_MOVIE_INT_H
#include "movies.h"
#include "movie_file.h"

#define MOVIES_MOST 32                     /* films, and as many clips, each with those in the folders in it */
#define MOVIE_SUBS  6                      /* folders in MOVIES, and in CLIPS */
/* place: the frame it goes on with; cue: its cue point; bad: not NULL = it does not play, and why, in one line for the list. These two from two threads */
/* whole: a clip's bytes, as it is read whole; 0 = a film. dir: its folder */
struct movie_entry { char file[100], name[24]; uint32_t frames, whole; uint32_t place, cue; const char *bad; int dir; };
extern struct movie_entry movie_list_of[2 * MOVIES_MOST];      /* the rest is written once, at power-on, before anybody asks */
#define MOVIE_DAMAGED "Damaged: copy the file again, or convert it again"
void movie_path(int i, char *out, size_t n);
void movie_play_poll(void);                /* poll thread: starts what was asked for */
#endif
