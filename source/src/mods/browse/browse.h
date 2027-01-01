/* browse.h -- ExtendRR: public interface of the browse module (src/mods/browse).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Live controls for the MODS menu: safe to call from the menu thread. Nothing is
 * saved: a power-off (or the next stick insert for Color FX) brings back ExtendRR.txt.
 */
#ifndef XRR_BROWSE_H
#define XRR_BROWSE_H
#include <stddef.h>
#include <stdint.h>
#include "../../platform/display.h"

/* Browser probe (d16): running? and a screenshot of fb0 (+ fb1) after delay_ms. */
int   xrr_browse_running(void);
int   xrr_browse_capture(long delay_ms);
/* Tracks parsed from the sticks' exports (USB1 + USB2). */
/* d18 MODS browser (browser.c). Called only from the menu thread, which owns
 * the view: open, knob turn (delta), push, BACK (1 = close it), LOAD to deck
 * 0/1, tick (1 = redraw needed), draw into BRW_W x BRW_H RGB565. */
#define BRW_W 800
#define BRW_H 310
void  xrr_brw_open(void);
void  xrr_brw_turn(int d);
void  xrr_brw_push(void);
void  xrr_brw_sort(int d);                /* SHIFT + turn: the next order of a song list, or the one before; one step a call */
void  xrr_brw_only(void);                 /* LIST MENU: only songs like this one, in this list, on the whole stick, all again */
void  xrr_brw_go(void);                   /* SHIFT + push, SHIFT + LOAD: the push or load that follows also closes the list */
int   xrr_brw_close(void);                /* 1, once: it is on its way, close now */
void  xrr_brw_shift(int held);            /* SHIFT is held or not: before every xrr_brw_tick */
int   xrr_brw_shift_says(char turn[24], char push[24]);     /* what those two do now, "" = nothing; 0 = the song list was never open */
int   xrr_brw_back(void);
void  xrr_brw_load(int deck);
void  xrr_brw_tag(int shift);              /* TAG TRACK: with SHIFT the song under the cursor goes to UP NEXT, or out of it */
int   xrr_brw_upnext(int opened);          /* a key for UP NEXT: goes there, and pressed again back; opened: xrr_brw_open was just called for it. 1 = close the browser, as xrr_brw_back */
int   xrr_brw_page(void);                  /* menu thread: the buttons that light for what is on it, PL_ (../pagelights/pagelights.h) */
int   xrr_brw_tick(void);
void  xrr_brw_kept(int open);              /* every time round, the browser open or not: a LOAD that waits for its deck (platform/load_hand.h) */
/* INFO tapped while the browser is on the screen: its info panel goes on or off a moment later. 1 = done, the
 * browser stays and the press is not the player's. Any thread; other modules declare it weak. */
int   xrr_browser_info_tap(void);
/* SHIFT + TAG TRACK in the player's own browser (upnext_stock.c): the song under its cursor goes to UP NEXT, or out of
 * it. _key: on the press, key thread; 1 = its list of songs is on the screen, so press and release are ours; 0 = the
 * player's. _tick: menu thread, every time round; does it and says so. Other modules declare them weak. */
int   xrr_upnext_stock_key(void);
void  xrr_upnext_stock_tick(void);
/* Deck C (../deckc). The song under the cursor of our list, and a word on it there; menu thread. And of the player's own
 * list, as SHIFT + TAG TRACK takes it: to() gets it on the menu thread, id 0 = it is not certain which one. Key thread;
 * 0 = no list of songs is on the screen */
int   xrr_brw_pick(int *kind, uint32_t *id);
void  xrr_brw_note(int good, const char *text);
int   xrr_upnext_stock_pick(void (*to)(int kind, uint32_t id));
void  xrr_deckc_stock_cancel(void);         /* OFF: forget only the extra-deck request, not UP NEXT */
struct menu_look;                    /* ask/look.h */
void  xrr_brw_draw(uint16_t *px, const struct menu_look *look);

/* d30 step 10 (d): the stock browser (any thread but the audio thread). 1 = a browse list is on
 * screen and the row under its cursor is a track whose title belongs only to tracks with a
 * stems bank on that stick (CDJMODS/index.json; stems = on); 0 = a list is on screen, no
 * stems mark; -1 = no stock browse list on screen. */
int   xrr_brw_stock_stems(void);
int   xrr_brw_stem_songs(void);          /* any thread but the key thread: songs with stems on the sticks; -1 = no song list of ours, or stems = off */
void  xrr_brw_stems(void);               /* menu thread, right after xrr_brw_open: SONGS WITH STEMS; BACK closes the list */

/* The file of a cover: dir = the stick (struct lib's dir), cover = brw_cover's text, both copied out from under
 * g_lib_mx first. 0 = out holds the absolute path of an existing file in that stick's PIONEER/Artwork, every
 * link resolved; -1 = none. It reads the stick: not from the audio or a drawing thread, and not under g_lib_mx. */
int   xrr_browse_cover(const char *dir, const char *cover, char *out, size_t cap);
int   xrr_browse_preview(const char *dir, const char *anlz, char *out, size_t cap);      /* the same for its analysis file */
int   xrr_browse_loads(void);    /* 1 = a deck is loading: leave the stick to the player */
/* d34: the analysis file (absolute ANLZ0000.DAT path) of the track at source, from the stick's
 * export; 0 = found, -1 = not in the stick's library (folder track), -2 = no library of that
 * stick (not read yet, or no export), -3 = the same while a library is being read (this one, or one before it). */
int   xrr_browse_anlz(const char *source, char *out, size_t cap);
/* title and artist of track id on device kind (2 = USB1, 3 = USB2; a deck's load record), UTF-8,
 * cut to cap. 0 = found, -1 = not in a library read so far. Any thread. */
int   xrr_browse_track(int kind, uint32_t id, char *title, char *artist, size_t cap);
int   xrr_brw_tags_on(void);              /* TAG LIST is there: for the SHIFT sheet */
int   xrr_tag_deck_key(void);             /* key thread, TAG TRACK: 1 = the press is ours, for the song on the deck */
void  xrr_brw_stick(int kind);            /* menu thread: this stick first */
void  xrr_brw_stay(void);                 /* menu thread: the next load leaves the list open */
int   xrr_brw_knob_down(void);            /* key thread: a turn now is up and down */
int   xrr_brw_whole(void);                /* menu thread: the song map has the whole screen */
int   xrr_brw_where(int *lvl, int *cat, int *rows);        /* how wide the list is, 0 = no room for a line, -1 = a box over it has the knob */
int  brw_find_types(void);                       /* the knob chooses letters */
#endif
