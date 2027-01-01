/* cdjview.h -- ExtendRR: public interface of CDJ View (src/mods/cdjview).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Live controls for the MODS menu: safe to call from the menu thread. Nothing is
 * saved: a power-off (or the next stick insert) brings back ExtendRR.txt.
 */
#ifndef XRR_CDJVIEW_H
#define XRR_CDJVIEW_H
#include <stdint.h>
#include "../../ask/view.h"          /* which view shows, and is there room: for everybody */
#include "../../ask/rows.h"          /* xrr_cdjview_why */


/* Another picture for the whole screen, on CDJ View's thread and by its rules, in place of CDJ View.
 * The three calls come from that thread only. open: its 800 x 480 RGB565 pixels, or NULL (no memory);
 * draw: a new picture, about 20 times a second, all of it; close: after the plane has let go of it. */
struct cdjv_state;
struct cdjv_guest { const char *name; uint16_t *(*open)(void); void (*draw)(const struct cdjv_state *s, long now); void (*close)(void); const char *(*fell)(void); uint32_t (*rows)(void); int (*step)(void); int over; };
/* over: 1 = lent, it lies over the player's lists and pages too, and only a message of the player's takes it away */
/* step(), may be NULL: ms from one look to the next that are enough for it now, asked after draw(); it can make them fewer, never more. 0 = as they are */
/* rows(), may be NULL: asked after draw(), which strips of CDJV_STRIP rows draw() made anew, bit 0 the top one; 0 = none, the picture stands and
 * nothing is copied (a copy of all of it costs more than most pictures) */
#define CDJV_STRIP 60
/* name: also what its guard is called (xrr_guard.h). fell(), may be NULL: draw() fell and is over until power off. Give back keys and
 * lights, touch nothing else, no close() comes; the answer is its name for people, or NULL */
/* draw() has to show msg of a deck whose msg_bad is set: the player's own red text is under the picture. Not while xrr_warn_tells(2, 0):
 * then the strip of src/mods/warn lies over the picture and says it, as it says everything else of the player's. */
int   xrr_warn_tells(int what, int msg) __attribute__((weak));
int   xrr_cdjview_guest(const struct cdjv_guest *g);      /* it is there from now on, view = vj view shows it. <0 = asked for and refused, the log says why. Once, at the start */
/* A picture for a while, in place of whatever is on, the player's own screen too (RR Arcade). NULL, SHIFT + BACK, SHIFT +
 * BROWSE or another screen chosen in the menu ends it, and what is on then is back. No setting knows of it. 0 = done, <0 =
 * refused, the log says why. Any thread for NULL, the poll thread for the rest; any thread once xrr_cdjview_ready() was 0 */
int   xrr_cdjview_lend(const struct cdjv_guest *g);
int   xrr_cdjview_ready(void);            /* its thread runs from now on, so a picture can be lent at once: 0 = yes. The poll thread */
int   xrr_cdjview_seen(void);             /* ms from draw()'s now to the middle of the time its picture is seen, as measured over the last ones */
int   xrr_cdjview_guest_on(void);         /* it is on, also while another screen is up */
/* SHIFT + BACK leaves the view that shows, SHIFT + BROWSE brings it back (cdjview.c does both, for a guest too).
 * Is this guest's picture on the screen now? For its own keys. Any thread */
int   xrr_cdjview_shows(const struct cdjv_guest *g);
/* Is a lent picture still over the player's screen? As shows, but also while this thread gets no time: until the poll thread has taken the
 * picture away, or for 3 s if it could not. A key that the player gets then does something nobody sees */
int   xrr_cdjview_covers(const struct cdjv_guest *g);
/* Its settings in the last line (cdjview_quick.c; is it open: ask/view.h). tick: the menu's thread, with every tick while the menu is closed */
void  xrr_cdjview_quick_tick(long now);
void  xrr_cdjview_quick_show(int row);    /* the menu is about to close for it: once a view with that row (settings.h) shows, the line opens on it. The menu's thread */
unsigned xrr_cdjview_pace(int *step);     /* pictures drawn so far; *step: a new one every so many ms, if there is time for it. Any thread */
int   xrr_cdjview_asks(int *now);         /* ms from one picture to the next as cdjview_fps asks for it; *now, may be NULL: with what stems and extra decks take from it. Any thread */
/* Smooth waveform, for a deck that CDJ View's own feed does not know (../deckc/dc_scene.c): d 2, 3; us: cdjv_us() when its place was read. The view's thread */
struct cdjv_deck;
void  xrr_cdjview_smooth(int d, struct cdjv_deck *k, uint32_t us);
long  xrr_cdjview_hint(long now);         /* ms the picture still names the way out, SHIFT + BACK: 0 = no longer. The view's thread */
/* INFO was tapped: 1 = a view shows, and it now shows the loaded songs in full, VJ View its settings, or no longer (cdjview_info.c); 0 = the tap is the player's. The key thread */
int   xrr_cdjview_info_tap(void);

#endif
