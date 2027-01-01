/* pf_save.h -- ExtendRR: "Find savings", what its files share (pf_save.c, pf_load.c, pf_cal.c, pf_run.c, profile.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_PF_SAVE_H
#define XRR_PF_SAVE_H
#include "pf.h"
#include "pf_rank.h"
#include "../../ask/rows.h"          /* pf_graphics */

/* its parts. ALL takes the graphics chip only when that part is in the build and its own setting is on (gfxtest/gfxtest.h) */
enum { PA_SWITCHES = 1, PA_SOUND = 2, PA_LOAD = 4, PA_FACTS = 8, PA_GRAPHICS = 16, PA_ALL = 31 };
int  pf_saves_takes(int parts, int *steps);      /* s */
void pf_saves(int parts);                        /* all of it, on the profile's thread */
void pf_saves_first(int parts);                  /* before it starts: what the first of its steps needs, so that there is no moment in between */
int  pf_saves_wants(void);                       /* what so_hold gets this moment: SO_ */
void pf_saves_poll(int over);                    /* poll thread, with every look, also when nothing runs */

/* ---- pf_run.c, for its steps ---- */
int  pf_ready(int ms);                           /* 0 = two songs play and have so long to go; 1 = all ends; -1 = nobody brought two songs */
/* PN_NOW = this moment counts; else why not (pf.h). One look never says no: a second one, 20 ms later, has to say the same, and decks that cannot be read
 * are asked for a second. detail (may be NULL): what was read, for the log */
int  pf_not_now(char *detail, size_t n);
const char *pf_why(int why);                     /* in words, for the result: "A song has ended" */
void pf_shows(int step, const char *what);
void pf_waits(int why);
void pf_at(int s);                               /* so far it is */
void pf_line(int bad, const char *fmt, ...) __attribute__((format(printf, 2, 3)));       /* of the result */
void pf_in_one(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void pf_end_song(void);
int  pf_stopped(void);
int  pf_quick(void);
/* 1 = a gap in the sound does not end everything, it is only noted: what makes it is taken away at once by whoever said so. Its answer: there was one since the last call */
int  pf_soft(int on);

/* ---- pf_load.c: work for the sound that nobody hears ---- */
enum { LD_SWEEP = 1, LD_ECHO = 2, LD_SPACE = 4, LD_RISER = 8, LD_GROOVE = 16 };
int  pf_load(int what, uint32_t guard_us);       /* 0 = that much, and nothing else, is added from now on; 0 for `what` takes all away. -1 = no memory for it, or this build has not got it; -2 = not on this player */
enum { D3_OFF, D3_LOADS, D3_PLAYS, D3_NO_ROOM, D3_NO_SONG, D3_REFUSED };
int  pf_deck3(int on);                           /* any thread; done by the poll thread. How it is */
void pf_deck3_poll(int over);

/* ---- pf_cal.c ---- */
void pf_cache(void);                             /* how long a read takes just below and above half a megabyte */
#endif
