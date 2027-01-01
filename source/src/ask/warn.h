/* warn.h -- ExtendRR: one place for everything that has to be said while a screen of ours is up (src/mods/warn).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's own messages come here by themselves. A part of ours that has something to say asks with xrr_warn_say. There is one
 * strip and one queue: never two boxes over each other, never over the time left or a waveform. Order: the player's errors, the
 * player's warnings (EMERGENCY LOOP), our errors, our warnings, then what is only good to know. The newest that nobody has seen yet
 * comes first, and several that stay take turns.
 *
 * Say something only when it is real and new: once for each time it happens, gone when its cause is gone, nothing in ordinary use.
 */
#ifndef XRR_WARN_H
#define XRR_WARN_H

enum { XRR_WARN_INFO,                    /* good to know: white, goes away by itself */
       XRR_WARN_ATTENTION,               /* amber, stays while it holds */
       XRR_WARN_ERROR };                 /* red */
struct xrr_warn {
    const char *id;                      /* up to 11 letters, your own: the same id again changes what is there, the same words again only keep it */
    int grade, deck;                     /* deck: 1 .. 4, 0 = none */
    const char *words;                   /* few and in capitals, at most 28: "RACERR STOPPED" */
    const char *plain;                   /* one short sentence, what it means or what to do, at most 62 letters; NULL = none */
    int ms;                              /* shown for so long, then it is over: say it once. 0 = until xrr_warn_done */
};
/* 1 = it shows, or waits for its turn (nobody misses it: at least 1.2 s). 0 = it does not: warnings are off, or there is no room. Show it your own way
 * then. Any thread but the audio thread, no waiting. */
int  xrr_warn_say(const struct xrr_warn *w);
void xrr_warn_done(const char *id);
/* "I have the next song": for so many ms nobody says that nothing is loaded. For Automix, deck C and the like. Any thread */
void xrr_warn_next(int ms);

/* ---- for the views and the menu ---- */
/* The player shows this message now, and a screen of ours that covers it tells it: 1. 0 = a question, a box that waits, a number we do
 * not know, or warnings are off: the player's own picture has to be seen, and its keys are its own. what: 0 = the bar along the
 * top, 1 = the box in the middle (platform/stockui.h), 2 = the decks' errors, for a whole picture like VJ View (msg does not matter): it need not
 * draw them itself. Any thread */
int  xrr_warn_tells(int what, int msg);
int  xrr_warn_unread(void);              /* the player says something that matters, and it was not there long enough to be read: the start animation waits */
int  xrr_warn_notes(void);               /* one of ours stands on the player's own PLAY screen now, in the line of the menu's notes */

#endif
