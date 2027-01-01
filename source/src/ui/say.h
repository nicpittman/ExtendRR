/* say.h -- ExtendRR: how any module puts a word, a line or a box on the screen, and asks whether there is room. Nothing here needs the menu:
 * it only shows them, because it owns the plane (src/mods/menu/menu_says.c).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Any thread, cheap: it is only noted, the menu's thread draws it. Who goes first: the menu and the song list, the splash, a word, a box, a line, a note.
 * What was covered is back afterwards. Where a build may lack the menu (Studio, host tests): XRR_MAY_LACK(name), and ask first.
 */
#ifndef XRR_SAY_H
#define XRR_SAY_H
#include <stddef.h>
#include "../platform/display.h"

/* ---- a word, gone 1.5 s after the last call; never over the menu or the song list ---- */
void xrr_say(const char *t);                     /* "JUMP -16", up to 8 characters */
void xrr_say_deck(int d, const char *t);         /* the same, said of deck d (0 / 1): CDJ View has room for its name */
void xrr_say_fx_time(int value, int pct);        /* over the stock Beat FX beat number: "<value> ms" (pct 0) or "<value> %" (pct 1) */
void xrr_say_brake(int decks, int v);            /* vinyl brake time; decks: bit 0 deck 1, bit 1 deck 2; v 0..255 */
int  xrr_say_ok(void);                           /* 1 = words can be shown */
int  xrr_said(char *t, size_t cap);              /* the word that is up: -1 = none, 0 = no deck's, 1 / 2 / 3 = deck 1's, 2's, both. CDJ View shows it itself */

/* ---- a box over the player's screen ----
 * v (display.h; it stays valid) says where, how big and who draws it, on the menu's thread. Say it again at least once a second, changed = 1 to have it
 * drawn again; NULL, or 1.5 s without a word, and it goes. One mod at a time. 0 = no box: use a word */
int  xrr_box(const rrp_view *v, int changed);
int  xrr_box_up(void);                           /* one is wanted now: its keys go first */
int  xrr_box_is(const rrp_view *v);              /* it is this one: 0 = another mod has the place now */

/* ---- a line: the same, lower. Boxes go first, and xrr_box_up does not count it. One mod at a time ---- */
int  xrr_line(const rrp_view *v, int changed);

/* ---- a note: a line that is only read; it does not take the knob ----
 * 1 = it is what shows, or is about to. The one there keeps the place, but for one that goes first (one_place.h). So before a NULL ask xrr_note_mine:
 * the note there may be another mod's by now */
int  xrr_note(const rrp_view *v, int changed);
int  xrr_note_mine(const rrp_view *v);           /* it is this one, or the place is free */
int  xrr_note_shows(const rrp_view *v);          /* it is on the screen at this moment and nothing lies over it. Wanted is not seen: who takes a key for it asks this */

/* ---- is there room? ---- */
int  xrr_page_open(void);                        /* 1 = the menu or our song list is open */
int  xrr_knob_taken(void);                       /* a box or a line is up: the browse knob, turned or pushed, is that mod's. A view over the whole screen gets each key
                                                  * before all others (xrr_onkey_claim), so it has to ask this first */
#endif
