/* rows.h -- ExtendRR: the few single questions that the menu asks a feature about one of its rows, pages or files.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The answers are in the folder of the feature that a name begins with. One that is not in every build is asked weakly (XRR_MAY_LACK).
 * What a row shows and does is not here: live.h, live_row.
 */
#ifndef XRR_ROWS_H
#define XRR_ROWS_H
#include <stddef.h>

/* ---- one row: why not, or what there is to say about it now ---- */
/* Few words for the menu why view 1 (CDJ View) or 2 (VJ View) cannot be switched on; NULL = it can */
const char *xrr_cdjview_why(int view);
const char *xrr_radio_help(int row);                         /* radio.h RR_: in place of the row's own help, NULL = that one. Until the next call */
const char *xrr_arcade_why(void);         /* why it can not be opened now, in a few words for the menu; NULL = it can */
int  xrr_automix_brings(void);                   /* 1 = the next song comes from it; 2 = it only puts it on the other deck (MANUAL): nobody else is to bring one, and none starts by itself; 0 = it is off, or only waits, or has none. Any thread, no waiting */
int xrr_keep_says(char *text, unsigned n);       /* why a song would not play on without its stick, both decks as one line, up to 96 letters. 0 = there is nothing to say */
int  xrr_movie_count(void);                /* what is in the folders MOVIES and CLIPS together; known once the module has begun. Any thread */
int  pf_graphics(void);                          /* mods/profile, the graphics chip: 1 = this build has the part, 2 = and it is switched on */
const char *cdjv_feed_says(int msg, int *bad);            /* mods/cdjview: our words for the player's text over a deck, any thread; bad: something went wrong. NULL = no text, or an unknown one */
int  xrr_roll_key_on(void);                /* SHIFT + MASTER arms it now, for the sheet of SHIFT too */
int xrr_deck4_on(void);                          /* Deck 4 is on: asked weakly. Any thread, takes no lock */
/* Playhead: <0 not available; else *left = 1 when the playhead is (or will be) left. */
int   xrr_screen_playhead_info(int *left);

/* ---- is its page, or its place, in this build ---- */
int xrr_term_there(void);                        /* mods/terminal: the menu has its row */
int  ts_live_there(void);                        /* mods/tests: the live log is in this build */
int  xrr_monitor_there(void);                      /* the monitor's row is there */
int      xrr_gal_there(void) __attribute__((weak));          /* mods/galaxy: the setting is on */

/* ---- Save log: what goes on the stick beside the log. A thread that may wait for the stick ---- */
int  fp_sheet(char *b, size_t n) __attribute__((weak));          /* mods/tests/fingerprint.c: its lines and what only the stick itself can say, as text: its length */
/* The session so far as a new file session-N.rrt in the open folder dir (ExtendRR_LOG on the stick with the mods).
 * 1 = written, 0 = there is nothing to save (never switched on), -1 = failed, and nothing of it is left behind if the
 * stick still answers. Takes up to a few seconds; from a thread that may wait for the stick. */
int xrr_tele_save(int dir);
#endif
