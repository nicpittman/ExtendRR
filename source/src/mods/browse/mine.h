/* mine.h -- ExtendRR: playlists of the DJ's own, made on the player. MY PLAYLISTS in the song list.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * "Make a playlist of it" and "Add to playlist" in the LIST MENU. The TAG LIST and its keys know nothing of them.
 *
 *   mine.c         the playlists in memory. One list of songs, and each song says which playlist it is in: so it is the tag list's code once
 *                  more (mine_as_tags.h), with all it does when the power goes or two sticks have two lists
 *   mine_file.c    ExtendRR_LOG/playlists.txt and playlists-copy.txt; and for the computer ExtendRR_LOG/playlists/WARM UP.m3u8, one for each
 *   mine_page.c    the rows of the LIST MENU, the ready names, what it says
 * Nothing is written into the player's library.
 */
#ifndef BRW_MINE_H
#define BRW_MINE_H
#include "browse_int.h"
#include "../setlist/history.h"
#include "../../ui/ui.h"
#include "brw_look.h"

#define MY_LISTS 16                      /* more only when two sticks came together */
#define MY_MOST  500                     /* songs in one of them */
#define MY_SONGS 1500                    /* in all */
struct brw_mine { uint32_t id; int n; char name[24]; };          /* id: 1 .. 65535 */
enum { MY_NONE, MY_ADDED, MY_THERE, MY_FULL };

/* ---- mine.c: any thread that may wait a moment ---- */
uint32_t brw_my_new(const char *name);   /* its id; 0 = there are MY_LISTS */
void brw_my_name(uint32_t id, const char *name);
void brw_my_drop(uint32_t id);
int  brw_my_song(uint32_t id, int kind, uint32_t song);          /* a song of a stick to its end. Takes g_lib_mx */
int  brw_my_copy(uint32_t id, const struct xrr_played *p);       /* one whose stick is out, as another list has it */
int  brw_my_off(unsigned nr);            /* the song with that xrr_played.nr; 1 = it was there */
int  brw_my_move(unsigned nr, int by);   /* so many places down in its playlist, < 0 up; 0 = it stays */
/* the copy that the song list shows: menu thread */
int  brw_my_news(void);                  /* 1 = something changed since the last call */
int  brw_my_count(void);
const struct brw_mine *brw_my(int i);
const struct brw_mine *brw_my_of(uint32_t id);                   /* NULL = it is gone */
int  brw_my_here(uint32_t id);           /* its songs are brw_my_at() now, found on the sticks that are in; how many. Under g_lib_mx */
const struct xrr_played *brw_my_at(int i);                       /* .bpm_x10: the lower half of it, the upper one is the playlist */
int  brw_my_has(uint32_t id, const struct xrr_played *p);        /* that song is in it */

/* ---- mine_file.c ---- */
void brw_my_step(long now);              /* by the tag list's thread */
int  brw_my_state(void);                 /* TAGS_* of taglist.h */
int  brw_my_why(void);

/* ---- mine_page.c: menu thread ---- */
typedef void (*brw_my_row)(int arg, const char *text, const char *val, int more, int on);
void brw_my_menu(int songs, brw_my_row row);                     /* its rows of the LIST MENU; more: brw_my_open(arg) */
const char *brw_my_open(int arg, brw_my_row row, int *cur);      /* a list opened from there: its rows, its title, where the cursor is */
int  brw_my_up(void);                    /* BACK in one of those: the arg of the one before it, -1 = the LIST MENU */
void brw_my_take(int arg);               /* PUSH on a row without more */
int  brw_my_tick(long now);              /* 1 = something changed */
void brw_my_step_song(int d);            /* SHIFT + turn in a playlist: the song moves */
void brw_my_says(char *o, size_t cap);   /* their names, for the opening page */
void brw_my_head(const ui_surface *s, int x, int end, int h);    /* the title bar of a playlist from x on */
void brw_my_out(brw_now *b);             /* the rows whose stick is out say so */
#endif
