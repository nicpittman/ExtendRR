/* galaxy.h -- ExtendRR: GALAXY, the songs as a map, as a place in our song list. Setting galaxy = off | on | stars | islands | names.
 *
 * on: the song map, a row for each group, with the four buttons above the screen for how it is arranged (gal_page.c). The others are its looks from
 * before: stars, land in the sea, titles; they have the keys that they had
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What it shows is what the song list was at: both sticks, one, a folder, a playlist, any other list (gal_scope). ../browse/browser_sky.c says so.
 * ../browse/browser.c treats the map as a list of one song, the chosen one: so PUSH, LOAD, TAG TRACK, INFO and LISTEN do what they do in every
 * list. The jogs stay with their decks. All of it on the menu's thread. Weak: a test of the list alone needs none of this.
 */
#ifndef XRR_GALAXY_H
#define XRR_GALAXY_H
#include <stddef.h>
#include <stdint.h>
#include "../../ask/rows.h"          /* xrr_gal_there */
struct brw_ref;

/* songs, or folders and playlists, by their stick and number. Written once, then only read; whoever keeps it counts */
struct gal_who { uint8_t src; uint32_t id; };
struct gal_set { int refs; unsigned nr; uint32_t n; struct gal_who of[]; };              /* nr: another one for each */
enum { GS_STICK, GS_FOLDER, GS_LIST, GS_SONGS };
struct gal_scope {
    uint8_t what, src;                           /* GS_; the stick, 2 or 3, 0 = both of them */
    uint32_t id;                                 /* FOLDER: which, 0 = all playlists. LIST: which */
    unsigned nr; struct gal_set *set;            /* SONGS: these. STICK, FOLDER: only these of what is right below it; NULL and 0 = all of it */
};
#define GAL_PARTS 10
#define GAL_PART  64
struct gal_shown {
    struct gal_scope s;
    int parts; char part[GAL_PARTS][GAL_PART];   /* its path, "USB1", "Techno", "Warm Up", in our letters */
    int folders, up;                             /* FOLDERS is one of the groupings; there is a level above it */
    char none[48], how[64];                      /* when it is empty: what is, and how it is filled */
    char wider[GAL_PART];                        /* the name of the level above it, "" = there is none */
};

struct gal_set *xrr_gal_set(const struct gal_who *of, uint32_t n) __attribute__((weak));         /* a copy of these, counted once. NULL = no memory */
void     xrr_gal_set_drop(struct gal_set *s) __attribute__((weak));      /* counted once less. NULL may be */
void     xrr_gal_open(const struct gal_shown *what) __attribute__((weak));       /* the map comes on the screen. It counts what->s.set itself. NULL: as it was, the list had only been closed */
void     xrr_gal_show(const struct gal_shown *what) __attribute__((weak));       /* something else on the map that is open; the chosen song stays chosen */
void     xrr_gal_choose(int src, uint32_t id) __attribute__((weak));     /* after xrr_gal_open: this song is chosen, not the best one */
int      xrr_gal_tick(long now, const struct brw_ref *plays, int covered) __attribute__((weak));         /* 1 = draw again, 2 = and another song is chosen. covered: a box or a menu lies over the map */
uint32_t xrr_gal_song(int *src) __attribute__((weak));       /* the chosen one's number on its stick, 0 = none yet */
int      xrr_gal_walked(void) __attribute__((weak));         /* somebody has chosen a song here, since it was opened */
struct gal_into { int src, folder; uint32_t id; char name[GAL_PART]; };
int      xrr_gal_group(struct gal_into *o) __attribute__((weak));        /* the folder or playlist right below what is shown that the chosen song is in; id 0: all of stick src. 0 = none; 2 = and the groups are those */
/* 1 = another song is chosen; draw again in any case */
int      xrr_gal_turn(int d, int shift) __attribute__((weak));           /* the knob: to the song beside it, left or right, with SHIFT up or down; the other way round with xrr_gal_updown. d as the knob says it, +-1, 10, 20 */
int      xrr_gal_updown(void) __attribute__((weak));         /* setting galaxy_knob: 1 = TURN is up and down, and SHIFT + TURN left and right */
void     xrr_gal_look(void) __attribute__((weak));           /* the rows, or the stars, until power off or as the menu keeps its settings */
const char *xrr_gal_look_says(void) __attribute__((weak));   /* "rows", "stars" .. */
int      xrr_gal_best(int d) __attribute__((weak));          /* BEAT < and >: the one that follows best, then the next best */
int      xrr_gal_near(int d) __attribute__((weak));          /* one level nearer (1) or further away (-1), -9 = all of the map; 1 = it was, 0 = there is none */
void     xrr_gal_next(int colour) __attribute__((weak));     /* the next grouping; or the next meaning of the colours */
/* ---- the look with rows only (galaxy = on) ---- */
int      xrr_gal_rows(void) __attribute__((weak));           /* 1 = that is the look: PUSH is nearer, BACK is wider */
int      xrr_gal_tab(int k) __attribute__((weak));           /* the button above the screen, 0 .. 3 from the left: arrange the songs like that. 0 = they are, the button does what it always does */
int      xrr_gal_lit(void) __attribute__((weak));            /* which of the four that is now, -1 = none */
/* PUSH: only the row of the chosen song. 0 = every song has its name already, or there is no map: PUSH loads. 1 = the folder or playlist of xrr_gal_group.
 * 2 = these songs, *set is counted once for the caller, and what they are called */
int      xrr_gal_closer(struct gal_set **set, char *name, size_t cap) __attribute__((weak));
const char *xrr_gal_says(int colour) __attribute__((weak));  /* the one that is chosen now */
uint32_t *xrr_gal_list(uint32_t *n, char *name, size_t cap) __attribute__((weak));       /* the songs of the chosen one's stick, the best first, from the chosen one on, for RR Radio's THIS LIST: free() it. NULL = none */
struct gal_ask_box { int on, n, hear, off; };    /* PUSH asks: LOAD TO DECK 1 .. n, the cursor on `on`; 0 = it is closed. hear: PREVIEW before them, on = -1.
                                                  * off: Deck n + 1 after them, in grey */
void     xrr_gal_draw(uint16_t *px, const char *msg, int kind, struct gal_ask_box box, int listen) __attribute__((weak));      /* 800 x 480 */
#define GAL_FOOT 374                             /* the map ends here; below it the chosen song, the decks and the keys */
#endif
