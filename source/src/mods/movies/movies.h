/* movies.h -- ExtendRR: films and clips from the stick over the whole screen. What the menu and the other modules ask.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * movies.c: which films there are, the setting. movie_play.c: a film runs. movies_page.c: the list in the menu. Others ask weakly.
 */
#ifndef XRR_MOVIES_H
#define XRR_MOVIES_H
#include "../../ask/busy.h"          /* whether it is at work: for everybody */
#include <stdint.h>
#include "../../ask/rows.h"          /* xrr_movie_count */

/* The folders: MOVIES, those in it, CLIPS, those in it. Each has its films in a row, from number `first` on, first those that play, by name */
struct movie_folder { char file[100], name[24]; const struct movie_folder *in; int clips, first, n; };      /* in: the one it lies in, or NULL; clips: it is for clips */
int  xrr_movie_folders(void);              /* CLIPS is not among them when clips are left out */
const struct movie_folder *xrr_movie_folder(int k);
const char *xrr_movie_name(int i);         /* a film: as it is written in it, UTF-8; a clip: its file's name, as in VJ View */
uint32_t xrr_movie_seconds(int i);         /* how long it is */
uint32_t xrr_movie_goes_on(int i);         /* second at which it goes on; 0 = from the start, a clip always. Known until power off */
const char *xrr_movie_bad(int i);          /* not NULL: it does not play. What is wrong and what helps, one line */
int  xrr_movie_start(int i);               /* 0 = it comes; else xrr_movie_why_it() */
const char *xrr_movie_why(void);           /* why none can start now; NULL = one can */
const char *xrr_movie_why_it(int i);       /* why this one can not: that, or it is bad, or a clip for which there is no room now */
#endif
