/* ls_int.h -- ExtendRR, LISTEN: for its own files only (listen.c, ls_run.c, ls_file.c, ls_dec.c, ls_place.c, ls_out.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   listen.c    the key, what the row says
 *   ls_run.c    the thread: a song from the press to the end of it
 *   ls_file.c   a song's file, read in small pieces, and only while no deck needs the stick
 *   ls_dec.c    from a place in the file to sound: MP3, AAC, FLAC, WAV, AIFF
 *   ls_place.c  where to begin, and 8 bars on or back
 *   ls_out.c    the ring, and from it into the headphones
 */
#ifndef LS_INT_H
#define LS_INT_H
#include <stdint.h>
#include <stddef.h>
#include "ls_read.h"

enum { LS_RATE = 44100, LS_BLOCK = 64 };

/* ---- ls_place.c ---- */
struct ls_place { uint32_t ms, *beat, n, from; int chorus; };                /* the song's length; its beats, ms << 3 | beat of the bar; the one all steps go by */
void     ls_place_read(struct ls_place *p, const char *dat, ls_may may);           /* dat: the song's ANLZ0000.DAT, "" = none */
void     ls_place_free(struct ls_place *p);
uint32_t ls_place_start(struct ls_place *p);
uint32_t ls_place_step(const struct ls_place *p, uint32_t at, int n);

/* ---- ls_out.c ---- */
enum { LS_OUT_OFF, LS_OUT_RUNS, LS_OUT_ENDS };
#define LS_RING  262144u                         /* frames: 6 s, 1 MB */
#define LS_START 8192u                           /* so many before anything is heard */
int  ls_out_known(void);                         /* the program has the known code there */
int  ls_out_in(void);                            /* our place in the headphones' way: 0 = it is there */
int  ls_out_away(void);                          /* and gone again: 0 */
int  ls_out_fresh(void);                         /* the ring empty, for a new place: 0; -1 = no memory, or it still sounds */
uint32_t ls_out_room(void);                      /* frames at 44100, all three */
uint32_t ls_out_ready(void);
uint32_t ls_out_played(void);
void ls_out_put(const int16_t *x, int n, uint32_t rate);
void ls_out_run(unsigned press);
int  ls_out_stop(void);                          /* fades out: 0 = silent now */
/* The ring is one run's at a time: the one before may still be on its way out */
int  ls_out_take(void);                         /* 1 = it is yours until ls_out_give. LISTEN waits up to half a second for it, the other one not at all */
void ls_out_give(void);                          /* silent, and given back */
int  ls_out_mixing(void);                        /* why the DJ may hear nothing: 1 = MIXING is at MASTER, 2 = LEVEL is at 0, 0 = neither */

/* ---- ls_run.c. For the menu's thread, any may let go ---- */
enum { ST_NONE, ST_OPENS, ST_SOUNDS, ST_WAITS, ST_END, ST_NOT };
struct ls_view { int state, why; uint32_t at, ms; };                         /* ms in the song, its length */
#define LS_HOLD_MS 450                           /* as every other held key of the list */
int  ls_is_hold(unsigned press);                 /* listen.c */
extern int ls_turns;                             /* steps of 8 bars that are asked for */
int  ls_run_ask(unsigned press, const char *dir, const char *path, const char *dat, uint32_t secs);          /* 0; 1 = can not; -1 = ask again */
void ls_run_view(struct ls_view *v);
void ls_run_told(void);                          /* why it could not is said now */
void ls_let_go(unsigned press);                  /* that press, not one that came since */
#endif
