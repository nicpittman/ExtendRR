/* busy.h -- ExtendRR: who of us has the screen, the pads, the keys or the sound at this moment.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Many features may be on at once, and each has to keep out of the way of the one that is at work. They ask here and include nothing of each
 * other. Each answer is a word or two of memory in the feature's own folder, written behind the name. A build may lack any of them: ask weakly
 * (XRR_MAY_LACK). Any thread, unless it says something else.
 */
#ifndef XRR_BUSY_H
#define XRR_BUSY_H

/* ---- mods/practice: beatmatching ---- */
/* 1 = a round is on: it has the keys that other mods want too */
int  xrr_practice_on(void);
/* 1 = a round runs without the BPM and tempo numbers: another screen that has them leaves them out */
int  xrr_practice_hides(void);
/* 1 = it asks whether Radio, Automix or the arcade may go off: no other window now, PUSH and BACK are its */
int  xrr_practice_asks(void);

/* ---- the whole screen: mods/arcade, mods/demo, mods/movies ---- */
int  xrr_arcade_on(void);                  /* 1 = open, also while another screen covers it */
int  xrr_demo_shows(void);                 /* it has the screen: a warning at the bottom may be covered, one at the top not. Any thread */
int  xrr_movie_on(void);                   /* one is on the screen, or on its way there */
int  xrr_movie_reads(void);                /* it needs the stick now: who only copies for later waits */

/* ---- the pads and the place at the bottom: mods/samples, mods/groove, mods/stems; the pads of the FX page: mods/beatx ---- */
int  xrr_samples_pads(int d);             /* 1 = the pads of deck 0/1 are samples now: nobody else may use or light them. Any thread */
int  xrr_samples_docks(void);             /* its panel is at the bottom: CDJ View and VJ View put both decks above it */
int  xrr_samples_back(void);              /* 1 = this press of BACK (its thread, while it is being handed out) is the panel's: CDJ View does not say how to leave */
int  xrr_sleep_covers(void) __attribute__((weak));      /* the screen saver: 2 = its picture is up or wanted, 1 = the screen is black, 0 = neither. Any thread */
int  xrr_samples_out(void);               /* 1 = this press of SHIFT + BACK (the same) gives the pads back: the view stays */
int  xrr_groove_pads(int d);              /* 1 = the pads of deck 0/1 are the groovebox's now: nobody else may use or light them. Any thread */
int  xrr_groove_on(void);                 /* it sounds, or waits for a song. Any thread */
int  xrr_groove_docks(void);              /* its panel is at the bottom: CDJ View and VJ View put both decks above it */
int  xrr_groove_back(void);               /* 1 = this press of BACK (its thread, while it is being handed out) is the groovebox's: CDJ View stays */
int  xrr_stems_pads(int d);                               /* 1 = the pads of deck 0/1 are stems, and nobody lies over them */
int  xrr_stems_docks(void);                               /* for CDJ View and VJ View: both decks go above it */
int  xrr_stems_back(void);                                /* 1 = this press of BACK (its thread, while it is handed out) is the page's: the view stays */
/* the state of deck d (on = stems mode, muted mask, bypass) */
void sct_state(int d, int *on, unsigned *muted, int *bypass);
int  xrr_fxpage_pads(int d);                         /* 1 = that side's pads are effects now, for others who use pads or light them */
int  xrr_fxpage_active(void);                        /* FX page with its pad controls up, including a side just returned to stock */
int  xrr_fxpage_takes(int d, unsigned id);            /* at a press without SHIFT, for other claims: this pad or mode key is the page's, whichever claim comes first. A pad is so with SHIFT too */

/* ---- the decks: mods/automix; the button SHIFT + INFO: mods/lizard ---- */
int  xrr_automix_on(void);                       /* 1 = Automix or Radio is on, also while a hand has the mix */
int  xrr_automix_deck(int deck);                 /* 1 = it uses this deck: its fade and what comes next there. Any thread, no waiting */
int  xrr_lizard_on(void);                  /* 1 = SHIFT + INFO is the button now */
int  xrr_clip_count(void);                 /* films in the folder CLIPS; known once the module has begun. Any thread */
#endif
