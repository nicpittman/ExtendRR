/* browser_in.h -- ExtendRR: the song list, for its own files only (browser.c, browser_find.c, browser_more.c, browser_keys.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * browser.c keeps the list and the place in it. The search, the jump and the LIST MENU stand beside it and say what is to be on the
 * screen with these. Menu thread, except where it says so.
 */
#ifndef BROWSER_IN_H
#define BROWSER_IN_H
#include "browser_sort.h"
#include "brw_look.h"
#include "browse.h"
#include "onlist.h"

/* ---- browser.c ---- */
const struct item *brw_items(int *n, const char **text);         /* the list on the screen */
const brw_play *brw_plays(void);                 /* of each item, on THIS SESSION, UP NEXT and TAG LIST; NULL: another list */
struct item *brw_item_new(int type, uint32_t key);               /* one more row for the list being made, NULL = no memory; and a text for it (UTF-8) */
int  brw_text_add(const char *u8);
void brw_make(int have_want, uint32_t want);     /* the list of brw_v again; the cursor on item want, or on the first one */
void brw_move_go(void);                          /* "Move this song": the one under the cursor is in the hand, TURN moves it, PUSH sets it down */
void brw_dirty(void);                            /* the picture changed */
unsigned brw_list_nr(void);                      /* another number: brw_items are others, or in other places */
const brw_order *brw_order_now(void);            /* NULL: the list has an order of its own */
void brw_order_by(int by, int down);
void brw_words(const struct lib *l, uint32_t ti, int by, char *o, size_t cap);          /* what song ti has there: "8A", "4 stars" */
void brw_queue_list(void);                       /* the whole list goes to UP NEXT */
void brw_queue_none(void);
void brw_only_words(char *o, size_t cap);        /* what "only songs like this" (xrr_brw_only) does now; "" = nothing */
int  brw_mix_for(void);                          /* BEST MATCHES can be for another deck's song: the next one, 1 to 4; 0 = no */
int  brw_mix_turn(void);                         /* and now it is; 0 = no other deck has a song */
void brw_first(int kind);                        /* the top of the list: the sticks, or with kind (2, 3) or only one stick in what that one has */
/* A side trip: BACK at the place it goes to leads back here. brw_trip: before brw_v is changed */
void brw_trip(void);
void brw_trip_to(void);                          /* and after it, once brw_v is that place */
int  brw_trip_back(void);                        /* 1 = we are back */
void brw_trip_none(void);

int  brw_galaxy(void);                           /* the setting is on: there is one */
int  brw_sky(void);                              /* GALAXY is what is open (../galaxy/galaxy.h) */
void brw_sky_best(int d);                        /* BEAT < and > there */
int  brw_sky_tab(int k);                         /* galaxy = on: the button above the screen, 0 .. 3 from the left. 1 = it arranges the songs, 0 = it does what it always does */
int  brw_sky_tabs(void);                         /* 2: BROWSE would arrange them now, 4: TAG LIST would */
void brw_sky_go(void);                           /* TRACK MARK: there, or back to the list; the song stays chosen */
/* ---- browser_sky.c: which songs it shows ---- */
int  brw_sky_enter(void);                        /* the map of the list in view, or of the row under the cursor; brw_v is it. 0 = there is no stick */
uint32_t brw_sky_song(int *src);                 /* the chosen song and its stick, 0 = none yet */
int  brw_sky_stick(int not);                     /* that stick is gone: another one whose songs are on this map, 0 = none. Under g_lib_mx */
void brw_sky_news(void);                         /* the library changed */
int  brw_sky_up(void); int brw_sky_above(char *o, size_t cap);               /* one level up: 1 = it is; and what that would be */
int  brw_sky_into(void);                         /* only the folder or playlist that the chosen song's group is */
int  brw_sky_closer(void); int brw_sky_wider(void); void brw_sky_widest(void);   /* galaxy = on: PUSH, BACK and HOLD BACK. 1 = it is, 0 = there is nothing closer or wider */
int  brw_sky_place(struct brw_place *v);         /* 1 = one playlist is shown: that is its place */
int  brw_sky_lists(char *o, size_t cap); int brw_sky_lists_open(void);       /* LIST MENU, Choose lists: 1 = there are some; and how many rows */
void brw_sky_lists_row(int i, char text[40], char val[40], uint8_t *on); void brw_sky_lists_push(int i);
struct gal_who; uint32_t brw_sky_songs(struct gal_who **of, const char **name, int *both);        /* for SEARCH in this list */
void brw_info_next(void);                                /* INFO */

/* ---- browser_here.c: SEARCH in the list that is open ---- */
struct brw_find;
const uint32_t *brw_songs_now(const struct lib *l, uint32_t *n);             /* browser.c: the list in view as it comes, without filter and order; NULL: not one that we put in order. Under g_lib_mx */
unsigned brw_here_take(void);                    /* the list in view, written down: brw_v.ctx of a search in it; 0 = there is none, or it is all of the stick */
const char *brw_here_name(void);                 /* of a search in one list: that list's name; NULL: the whole stick */
int  brw_here_both(void);                        /* what is found may be of either stick */
int  brw_here_find(const char *q, struct brw_find *o);                       /* find.h; this and the next two under g_lib_mx */
const uint32_t *brw_here_songs(const struct lib *l, const struct brw_find *f, uint32_t *n);
int  brw_here_song(const struct brw_find *f, uint32_t i, uint32_t *id);      /* number i of what was found: its stick */

/* browser.c: the songs of place v as they would come when it is opened. Returns memory to free, or NULL where *t is the library's own. Under g_lib_mx */
uint32_t *brw_songs_at(const struct lib *l, struct brw_place *v, const uint32_t **t, uint32_t *n);

/* ---- browser_find.c: SEARCH ---- */
void brw_find_go(void);                          /* the whole stick, from anywhere; from a list it is a side trip */
void brw_find_here(void);                        /* in the list in view; once more, or where there is none: the whole stick */
void brw_find_wide(void);                        /* the same letters in the whole stick */
int  brw_find_both(int i, int *kind, uint32_t *id);      /* brw_here_both(): song i, 0 = there are no more. Under g_lib_mx */
void brw_find_enter(void);                       /* its category was opened */
int  brw_find_turn(int d); int brw_find_push(void); int brw_find_back(void);             /* 1 = that was for the search */
int  brw_find_load(void);                        /* LOAD while letters are chosen: 1 = done with, 0 = the one song there is may go */
void brw_find_rest(void);                        /* the letters go, the songs stay */
void brw_find_used(void);                        /* a song of it was loaded or queued: the search is worth keeping */
const uint32_t *brw_find_songs(const struct lib *l, uint32_t *n);            /* under g_lib_mx */
int  brw_find_words(void); const char *brw_find_word(int i);      /* the last searches, the newest first */
void brw_find_word_push(int i);
void brw_find_again(void);                       /* BACK led to a search from before another one: brw_v says which */
void brw_find_pan(brw_panel *p);
void brw_find_tick(long now);

/* ---- browser_more.c: the jump, the LIST MENU, the key that fits ---- */
int  brw_more_turn(int d); int brw_more_push(void); int brw_more_back(void);             /* 1 = that was for one of them */
void brw_more_off(void);                         /* the list changes under it */
void brw_more_reload(void);
/* A name written with the knob (ui/ui_write.h), over the list. done: does what it is for; NULL = that was it, else why it cannot be: the letters stay */
void brw_write_go(const char *title, const char *t, const char *(*done)(const char *name));
int  brw_write_jump(int d);                      /* SHIFT + TURN there: 1 = it was for the letters */
void brw_jump_go(void);
void brw_menu_go(void);
void brw_stock_go(void);                         /* the player's own list opens and ours goes */
const brw_panel *brw_pan(void);                  /* what lies over the list; NULL = nothing */
int  brw_mix_newest(unsigned of);                /* the same of these decks, bit d; extra ones too */
unsigned brw_fits(const struct item *it, int n); /* brw_now.fits */
int  brw_more_tick(long now);                    /* 1 = draw again */

/* ---- browser_keys.c: keys that are only ours while the list is open ---- */
enum { BK_JUMP = 1, BK_TOP = 2, BK_MENU = 4, BK_FIND = 8, BK_USB1 = 16, BK_USB2 = 32, BK_HERE = 64, BK_MARK = 128, BK_MAIN = 256, BK_MARKED = 512, BK_AGAIN = 1024, BK_TAB = 2048, BK_TAB2 = 4096 };      /* AGAIN, with JUMP: the knob is still down from the one before */
void brw_keys_fresh(void);                       /* the list opens: what was asked for before is old */
unsigned brw_keys_take(long now);                /* what was asked for since the last call */
void brw_keys_beat(int on);                      /* BEAT < and > are ours now: the LIST MENU stands on Sort by, or its list is open */
void brw_keys_mark(int on);                      /* TRACK MARK is ours now: the list in view has filters (browser_chips.c). 2: with GALAXY, where a press counts when it is let go (BK_MARK) and holding it is BK_MARKED */
void brw_keys_sky(int on);                       /* 1 and brw_sky_tabs: GALAXY is what is open: the knob held goes on coming nearer, pressed and turned it goes the other way, as with SHIFT */
int  brw_keys_beats(void);                       /* steps since the last call: BEAT > +1, BEAT < -1 */

#endif
