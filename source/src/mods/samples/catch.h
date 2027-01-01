/* catch.h -- ExtendRR: CATCH, for the sample pad. See ctc_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Weak: a build or a test without catch.c is the sample pad as it was, so whoever calls one of these asks first whether it is there.
 */
#ifndef XRR_CATCH_H
#define XRR_CATCH_H
#include <stdint.h>
#include "../../ui/ui.h"
#ifdef CTC_HOME
#define CTC_WEAK
#else
#define CTC_WEAK __attribute__((weak))
#endif

int  ctc_known(void) CTC_WEAK;            /* this player can do it. If not, the sample pad is as it was without it */
void ctc_options(void) CTC_WEAK;          /* the settings again */
int  ctc_on(void) CTC_WEAK;               /* empty pads catch now */
void ctc_turn(int on) CTC_WEAK;           /* the small thread, every 25 ms */
/* key thread */
int  ctc_press(int p, int shifted) CTC_WEAK;          /* a pad goes down: 1 = it was for a loop */
void ctc_let_go(int p) CTC_WEAK;
int  ctc_beat_key(int up, unsigned op) CTC_WEAK;      /* BEAT < or >: 1 = a pad is held, so it is the length */
int  ctc_end_all(void) CTC_WEAK;          /* 1 = there was something to end */
int  ctc_page(void) CTC_WEAK;             /* 1 = the page CATCH: all eight pads are loops; 0 = SAMPLES. Any thread */
void ctc_page_opens(int sounds) CTC_WEAK; /* the pads open: the page of last time, the first time SAMPLES if there are sounds */
void ctc_page_turn(void) CTC_WEAK;        /* the other one */
int  ctc_hidden(int d) CTC_WEAK;          /* loops that sound but whose pads are sounds on this page, a bit each */
int  ctc_sounding(int d) CTC_WEAK;        /* loops of this side that sound or are about to: a bit for each of its pads */
/* sound thread */
void ctc_mix(float *lr, int n, float vol) CTC_WEAK;
int  ctc_idle(void) CTC_WEAK;
/* LED thread */
int  ctc_lit(int p, long ms) CTC_WEAK;    /* -1 = no loop on it, else its light now */
int  ctc_plays(int p) CTC_WEAK;           /* its loop is heard now: the pad is green, like its tile */
/* menu thread */
int  ctc_field(const ui_surface *s, int x, int y, int w, int h, int p, int mine) CTC_WEAK;          /* 1 = it has drawn the pad */
int  ctc_cell(int p, char *name, unsigned n) CTC_WEAK;        /* for the thin line: 0 = not a loop; 1 silent, 2 sounds, 3 waits */
const char *ctc_foot(int wide) CTC_WEAK;      /* what the panel's foot says about loops, NULL = nothing of it */
unsigned ctc_look(void) CTC_WEAK;         /* another number = something to draw */
void ctc_sign(const ui_surface *s, int x, int y, int w, int h, int decks) CTC_WEAK;                 /* what sounds (bit 0 deck 1, bit 1 deck 2), and how to end it */
#endif
