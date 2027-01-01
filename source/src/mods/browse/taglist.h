/* taglist.h -- ExtendRR: TAG LIST, our own list of songs that is still there after power off. For its own files and the song list's.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   tag_list = extendrr | up next | stock     up next: TAG TRACK and TAG LIST are for UP NEXT, as before it. stock: they are the player's, SHIFT + TAG LIST is UP NEXT (menu/keyrule.h).
 *
 * It is a third thing beside UP NEXT (upnext.h: what comes next, gone at power off) and the player's own tag list (on each stick, SHIFT +
 * TAG LIST), and never touches either. A song stays until the DJ takes it off: not when it was played, not when its stick is out.
 *
 *   taglist.c        the list in memory, and which song it is on the sticks that are in
 *   taglist_text.c   the list as text and back, with a check for every line
 *   taglist_file.c   its file on the stick with the mods, on a thread of its own
 *   taglist_page.c   the two keys, the page, what it says
 *   taglist_deck.c   TAG TRACK on the decks: the song that is loaded
 */
#ifndef BRW_TAGLIST_H
#define BRW_TAGLIST_H
#include "browse_int.h"
#include "brw_look.h"
#include "../setlist/history.h"
#include "../../ui/ui.h"

#define TAG_MAX 500
#ifndef TAG_FILE                         /* favs_as_tags.h has others: the same code keeps the favourites */
#define TAG_FILE   "taglist"
#define TAG_FIRST  "ExtendRR TAG LIST "
#define TAG_ABOUT  "# Your tag list."
#endif
/* A song is kept like one of HISTORY (setlist/history.h) with its texts, so it can be named while its stick is out. .at: its length in
 * seconds; .kind: the slot its stick was in last. It is the same song when the file's name is and its number, or else title and length:
 * on another export it may have another number */
typedef struct {                         /* a list on its way to the file or from it */
    uint32_t id; unsigned rev;           /* which list, 0 = none yet; how often it was changed */
    int n; struct xrr_played *song;      /* room for TAG_MAX */
    int whole, newer;                    /* read: nothing is missing in it; a later version wrote it, and it is left alone */
    uint32_t sum; int known;             /* read and whole: the sum of its text; exactly this was on a stick here before, see brw_tag_known */
} tag_set;
struct tag_state { uint32_t id, sum; unsigned rev; };            /* what is on a stick, to the letter. rev 0 = nothing */

/* ---- taglist.c. Any thread that may wait a moment: not the audio and not the key thread ---- */
enum { TAG_NONE, TAG_ADDED, TAG_REMOVED, TAG_FULL };
int  brw_tag_song(int kind, uint32_t id, int add_only);          /* the song goes on the list, or off it (add_only: TAG_REMOVED = it was there, and still is). Takes g_lib_mx */
int  brw_tag_off(unsigned nr);           /* 1 = it was there */
int  brw_tag_clear(void);                /* how many there were */
int  brw_tag_move(unsigned nr, int by);  /* so many places down, < 0 up; its place then, -1 = it is gone */
unsigned brw_tag_rev(uint32_t *id);      /* tag_set.rev and .id of the list as it is now */
int  brw_tag_get(tag_set *to);           /* a copy; how many */
void brw_tag_name_it(uint32_t id);       /* a list that has none gets this .id */
enum { TAG_SAME, TAG_OURS, TAG_THEIRS, TAG_BOTH, TAG_NOROOM };
int  brw_tag_meet(const tag_set *f);     /* a stick with this list is in: SAME; ours goes over it, and no song is lost by that; theirs is ours now, the same; songs of both are on it now, ours is newer; more than TAG_MAX together, nothing was done */
void brw_tag_kept(const struct tag_state *is, int on);           /* the list here has or had all of that. on 1 = a stick has it now, 0 = one may have it: it is being written, or something newer went over it */
int  brw_tag_known(const struct tag_state *is);                  /* 1 = that was said of it since power on */
/* the copy that the song list shows. Menu thread */
int  brw_tag_news(void);                 /* 1 = it changed since the last call */
int  brw_tag_count(void);
const struct xrr_played *brw_tag_at(int i);
int  brw_tag_here(void);                 /* under g_lib_mx: finds each song on the sticks that are in, for brw_hist_where; how many there are */
void brw_tag_rows(brw_now *b, unsigned gen);     /* which rows are on it, and on the list itself which stick each one is on; gen: as brw_up_rows */

/* ---- taglist_text.c ---- */
#define TAG_TEXT (256 * 1024)            /* the largest file */
size_t brw_tag_write(char *to, size_t cap, const tag_set *f);    /* 0 = no room */
int  brw_tag_read(const char *text, size_t n, tag_set *f);       /* any bytes at all; how many songs. !whole: those whose line is as it was written */
int  brw_tag_alike(const struct xrr_played *a, const struct xrr_played *b);      /* the same song */

/* ---- taglist_file.c ---- */
enum { TAGS_NEW, TAGS_SAVED, TAGS_WAIT, TAGS_OUT, TAGS_STUCK, TAGS_LATER, TAGS_MANY };      /* nothing was read yet; the stick has it; in a moment; no stick with the mods; the stick does not take it; a later version's file; TAG_NOROOM */
void brw_tag_start(void);                /* the thread, once. Not from the audio or key thread */
int  brw_tag_state(void);                /* any thread */
enum { TAGW_ERROR, TAGW_FULL, TAGW_LOCKED };
int  brw_tag_why(void);                  /* TAGS_STUCK: that */

/* ---- taglist_page.c. Menu thread, but for the first three ---- */
int  brw_tag_on(void);                   /* tag_list is not stock. Any thread but the audio thread */
void brw_tag_watch(unsigned id, unsigned op);    /* key thread, every key: only notes the time */
int  brw_tag_held(void);                 /* TAG TRACK, wherever it is: 1 = it is held, 0 = it was a tap, -1 = not clear yet */
int  brw_tag_key(void);                  /* TAG TRACK went down in our list: 1 = it is the tag list's, and a tick later it is clear if it is held */
void brw_tag_list_key(void);             /* TAG LIST went down, and its page opened or closed: held it goes on to UP NEXT */
int  brw_tag_tick(long now);             /* 1 = the list changed */
void brw_tag_step(int d);                /* SHIFT + turn on the page: the song under the cursor moves */
enum { TAG_ROW_ALL, TAG_ROW_QUEUE, TAG_ROW_UPNEXT, TAG_ROW_MOVE, TAG_ROW_SURE, TAG_ROW_NO, TAG_ROW_CLEAR };
void brw_tag_menu(int songs, void (*row)(int arg, const char *text, const char *val, int more));       /* its rows of the LIST MENU; songs: a list of songs is in view */
const char *brw_tag_sure(void (*row)(int arg, const char *text, const char *val, int more));           /* "Clear" was pushed: the rows that ask; the title */
void brw_tag_take(int arg);              /* PUSH on one of them */
void brw_tag_head(const ui_surface *s, int x, int end, int h);   /* the page's title bar from x on: is it saved, and what the keys do */
int  brw_tag_mark(const ui_surface *s, int right, int y, int h, int place, uint16_t fg, uint16_t bg);  /* PLACE_TAGGED, PLACE_ON .. at the end of a title's column; where it starts */
const char *brw_tag_empty(void);         /* the small line under TAGS_NONE */
const char *brw_tag_place(int place);     /* the same in words: "TAG", "USB1", "USB1 OUT" */

/* ---- taglist_deck.c: TAG TRACK with no list open. Browse worker, every 200 ms ---- */
void brw_tag_deck(void);

/* ---- browser.c, for the page ---- */
void brw_own_go(int cat);                /* to UP NEXT or the TAG LIST, unless it is there already; BACK leads to where the first of the two was opened */
void brw_queue_song(void);               /* the song under the cursor to UP NEXT, or off it */
#endif
