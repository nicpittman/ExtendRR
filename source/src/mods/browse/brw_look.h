/* brw_look.h -- ExtendRR: what our song list hands to a look of the menu (../../ask/look.h), which turns it into pixels and words.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * browser.c keeps what is true; browser_original.c and browser_professional.c draw it. Everything here runs on the menu thread.
 */
#ifndef XRR_BRW_LOOK_H
#define XRR_BRW_LOOK_H
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include "../../ask/look.h"
#include "../../ask/dc_line.h"
#include "browse.h"
#include "mixes.h"
#include "songinfo.h"

enum { L_SRC, L_CAT, L_LIST, L_TRK };
enum { C_TRACK, C_PLAYLIST, C_ARTIST, C_MIX, C_HIST, C_FIND, C_GENRE, C_KEY, C_BPM, C_ALBUM, C_LABEL, C_YEAR, C_RATING, C_COLOR, C_DATE, C_STEMS,
       C_N, C_UP = C_N, C_TAG, C_MY, C_GAL };                    /* C_MIX: BEST MATCHES, C_HIST: HISTORY, lists of tracks; C_FIND: SEARCH; C_GENRE .. C_DATE: places.h; C_UP: UP NEXT, beside the sticks and not one of theirs; C_MY: MY PLAYLISTS (mine.h); C_TAG: TAG LIST, the same (taglist.h); C_GAL: GALAXY, a list of the one song that is chosen on the map (../galaxy/galaxy.h) */
enum { I_SRC, I_CAT, I_FOLDER, I_PLAYLIST, I_ARTIST, I_TRACK, I_HIST, I_UP, I_GROUP, I_WORD, I_STOCK, I_WIDE, I_HOME, I_FAV };       /* I_GROUP: a genre, a key ..; I_WORD: a search from before; I_STOCK: a stick only the player's own list can show; I_WIDE: the last row of a search in one list: the whole stick; I_HOME, I_FAV: of the first page (home.h) */
#define HIST_KEPT 0xfffffffeu                /* of HISTORY, as a place to go to: the songs in memory (kept.h) */
#define HIST_NOW 0xffffffffu                 /* of HISTORY: THIS SESSION; any other: the number of a list on the stick */
enum { M_HINT, M_DONE, M_WAIT, M_FAIL };     /* what a message is about */
#define BRW_ROWS 8
#define MAXFOLD 8
struct brw_place {
    int opened;                              /* opened at least once (keep the place between opens) */
    int lvl, src, cat;                       /* src = device kind 2 / 3 */
    uint32_t fold[MAXFOLD]; int nfold;       /* playlist folder path (ids) */
    char crumb[MAXFOLD][64];                 /* their names (Latin-1) */
    uint32_t ctx; char ctxname[64];          /* tracks of: playlist id / artist group id / HISTORY list (TRACK: 0) */
    int cur, top;
    unsigned chips;                          /* the filters that are on, CHIP_* (chips.h): they are of this list and go with it */
};
struct item {
    uint8_t type;
    uint32_t key;                            /* src kind / category / playlist id / artist id / HISTORY list / track id */
    uint32_t name, artist;                   /* offsets into text (Latin-1) */
    union { uint32_t bpm_x100, lists; };     /* a stick, PLAYLISTS, a folder: the playlists in it (cnt: its songs) */
    uint32_t cnt;                            /* tracks or children, NO_CNT = nothing to say */
    uint16_t secs;
    char keyt[6];
    uint8_t stems;                           /* d30 step 10 (d): the stick has stems for the track (../stems) */
};
#define NO_CNT 0xffffffffu
/* browser_counts.c: what a row says at its end, "12 playlists | 1,840 songs"; small: INFO is open, only the number; "" = nothing */
void brw_count_words(const struct item *it, int small, char *o, size_t cap);
typedef struct brw_mix {                     /* BEST MATCHES: what the list is for */
    int song;                                /* 1 = for a song of the list, not for a deck's */
    int deck;                                /* the deck whose track it is; -1 = neither deck has one */
    int plays, other;                        /* that deck plays; the number of the next deck that has a song (PUSH changes over), 0 = no other one */
    char keyt[6]; uint32_t bpm;              /* its key and its BPM x 100 now; "" / 0 = unknown */
    int reach;                               /* tempo change the next deck allows, % */
    int mtoff;                               /* Master Tempo is off on one of them: the keys are as heard */
    int wait;                                /* it is just being made */
    const char *genre;                       /* the family of its genre; "" = unknown */
    const mix_fit *fit;                      /* how a song fits, by its item's cnt */
} brw_mix;
typedef struct brw_play {                    /* THIS SESSION and UP NEXT: of each item */
    unsigned nr; uint32_t at;                /* setlist/history.h; at: only of THIS SESSION */
    uint8_t src, gone;                       /* the stick it is on now; 1 = its stick is not in, 2 = that stick does not have it */
} brw_play;
typedef struct {                             /* a song list's order and filter (browser_sort.h) */
    uint8_t by, down;                        /* BY_*, as it is on the screen */
    uint8_t shift;                           /* SHIFT is held: say what the knob does now */
    unsigned can;                            /* bit BY_x: the knob goes there */
    int cut;                                 /* the songs from this one on are not in this list, but elsewhere on the stick */
    char only[80];                           /* the filter: "KEY 8A, 12 HERE"; "" = none */
    char push[64];                           /* what SHIFT + push does: "only 8A"; "" = nothing. Only while SHIFT is held */
} brw_order;
typedef struct {                             /* a song list's two columns that can be chosen: settings list_middle and list_last (browser.c, cols_now) */
    uint8_t mid, last;                       /* what they show now, BY_* or COL_COMMENT. BY_ARTIST and BY_TIME: the item has it itself */
    char mid_is[BRW_ROWS][64], last_is[BRW_ROWS][12];        /* anything else: what each row of the screen has there, "" = nothing; stars and color as a number */
} brw_cols;
/* What lies over the list while the knob does something else (browser_find.c, browser_more.c); browser_panel.c draws it for both looks */
enum { PAN_NONE, PAN_FIND, PAN_JUMP, PAN_MENU, PAN_WRITE };
#define PAN_ROWS 8
typedef struct {
    int kind;
    /* PAN_FIND: the letters, along the bottom */
    const char *word; uint64_t can; int at;  /* what is typed; which letters can follow (find.h); the one under the knob, -1 = SONGS */
    unsigned found; int last;                /* songs so far; there are searches from before */
    const char *all;                         /* it goes through one list: the button for all of the stick, at = -2 is on it; NULL = it does already */
    /* PAN_JUMP: where the list is, and the place before and after it, "" = none */
    char big[24], before[24], after[24]; const char *what;
    /* PAN_MENU */
    const char *title; int n, cur, top, sub; /* sub: a list opened from it. PAN_WRITE has the title too */
    const struct ui_write *write;            /* PAN_WRITE: the name so far (ui/ui_write.h) */
    int beat;                                /* BEAT < and > change the order now */
    struct { char text[40], val[40]; uint8_t more, on; } row[PAN_ROWS];          /* those on the screen; more: it opens another list; on: it is so now */
} brw_panel;
void brw_panel_draw(uint16_t *px, const brw_panel *p);
#define PAN_FIND_ROWS 2                      /* the letters cover so many rows of the list */
#define BRW_INFO_X 500                       /* the list ends here, the panel is the rest */
typedef struct brw_now {
    const struct brw_place *v;
    const struct item *it; int n; const char *text;
    const char *msg; int msgkind;            /* "" = none */
    const int *mark_kind; const uint32_t *mark;      /* [DECKS_MOST]: what is loaded on each deck (kind 0 = nothing) */
    unsigned list, say;                      /* count up when the list / the message changes */
    const brw_mix *mix;                      /* NULL: another list */
    const brw_play *hist;                    /* THIS SESSION; NULL: another list */
    const brw_play *up;                      /* UP NEXT; NULL: another list */
    int moving;                              /* there: the song under the cursor is being moved */
    uint8_t place[BRW_ROWS];                 /* the song in row r of the screen is in UP NEXT: PLACE_*, on UP NEXT itself also its place 1..99; 0 = it is not */
    unsigned played;                         /* bit r: the song in row r of the screen was played since power on; not on THIS SESSION itself */
    const song_info *info;                   /* INFO: the row under the cursor in full; NULL: off */
    const struct brw_peek *peek;             /* browser_peek.h: what is inside the row under the cursor, on the right half; NULL: it is not there */
    const brw_order *order;                  /* NULL: not a song list, or one with an order of its own */
    const brw_cols *cols;                    /* a song list's middle and last column */
    int load;                                /* PUSH on a song: the box LOAD DECK 1 .. load_decks is open, with the cursor on this one; one more: MATCHES FOR the other deck (BEST MATCHES); BRW_LOAD_HEAR: on its first line, PREVIEW; 0 = it is not */
#define BRW_LOAD_HEAR (-1)
    int load_hear;                           /* that line is there */
    int load_decks;                          /* 2, 3 or 4: the decks that are shown */
    int load_off;                            /* 3 of them, and Deck 4 in grey after them */
    unsigned load_air;                       /* bit d: deck d is on air, its line says so */
    const brw_panel *pan;                    /* over it all; NULL = nothing */
    unsigned fits;                           /* bit r: the key of the song in row r goes with the song that plays (bit r + 8: it is the same key) */
    const brw_play *tags;                    /* TAG LIST; NULL: another list */
    const struct brw_chiprow *chips;         /* chips.h: the filters on top of the list; NULL: it has none */
    const char *in;                          /* SEARCH goes through one list: its name; NULL: the whole stick */
    const brw_play *both;                    /* found in a list of both sticks; NULL: another list */
    unsigned tagged;                         /* bit r: the song in row r is on it; not on TAG LIST itself */
    int left;                                /* the deck that the left side works, ask/dc_sign.h */
    unsigned listen;                         /* the song under the cursor is heard in the headphones: xrr_listen_mark, 0 = it is not */
    int loads;                               /* 2, 3: no list, that stick is still being read; 0 = no */
} brw_now;
const song_info *brw_info_of(const brw_now *b, unsigned gen);     /* gen: the g_lib_gen the list is from */
int  brw_info_full(uint16_t *px, const brw_now *b);               /* over the song map, which has no room beside it: 1 = it is there now */
const char *brw_cat_name(int cat);
extern const char *const brw_by_name[];           /* an order's name, by BY_* */
const char *brw_col_name(int by, int last);       /* the same over a column; last: over the last one, where a long name has no room */
static inline const brw_play *brw_play_of(const brw_now *b, int i) { return b->hist ? &b->hist[i] : b->up ? &b->up[i] : b->tags ? &b->tags[i] : b->both ? &b->both[i] : NULL; }
static inline int brw_gone(const brw_now *b, int i) { const brw_play *p = brw_play_of(b, i); return p && p->gone; }
static inline int brw_src(const brw_now *b, int i) { const brw_play *p = brw_play_of(b, i); return p ? p->src : b->v->src; }
/* NEXT: the song that goes in next, the one xrr_upnext_first (upnext.h) gives to the others. No other word or number stands for it */
enum { PLACE_QUEUED = 100, PLACE_NEXT, PLACE_TAGGED = 110, PLACE_ON = 110, PLACE_OUT = 120 };      /* TAG LIST: on it; on TAG LIST itself + 2 or 3: on that stick, or it was and is not in */
static const uint8_t UP_SIGN[5][4] = { { 0, 0, 14, 2 }, { 0, 5, 14, 2 }, { 0, 10, 7, 2 }, { 9, 11, 8, 2 }, { 12, 8, 2, 8 } };      /* a queued song's sign, x y w h: three lines and a plus */
#define UP_SIGN_W 17
#define UP_SIGN_H 16
void brw_up_rows(brw_now *b, unsigned gen);      /* fills in place; gen: as brw_info_of */
static inline int brw_decks(const brw_now *b, int i)      /* item i is on deck 1 (bit 0), deck 2 (bit 1), deck 3 (bit 2) .. */
{
    int src = brw_src(b, i), on = 0;
    if (b->it[i].type != I_TRACK || brw_gone(b, i)) return 0;
    for (int d = 0; d < DECKS_MOST; d++) if (b->mark_kind[d] == src && b->mark[d] == b->it[i].key) on |= 1 << d;
    return on;
}
/* The place in front of the title has room for two numbers: deck 1's and deck 2's, each always where it is. Deck 3 and 4 take a free one. With three
 * or more at once all are narrower. -> the number's left edge from the first one's, *w its width; step: from one number to the next, full: a number */
static inline int brw_deck_at(int on, int d, int step, int full, int *w)
{
    int n = 0, before = 0;
    for (int i = 0; i < DECKS_MOST; i++) if (on >> i & 1) { n++; before += i < d; }
    *w = full;
    if (n > 2) { *w = (step + full) / n - 1; return before * (step + full) / n; }
    return (d < 2 ? d : on & 1 || (d == 3 && on >> 2 & 1) ? 1 : 0) * step;
}
#define UP_NONE_YET "NOTHING UP NEXT"      /* UP NEXT without a song, for both looks */
#define UP_HOW "TAG TRACK on a song adds it"
#define TAGS_NONE "NOTHING TAGGED YET"
#define HIST_NONE "NOTHING PLAYED YET"       /* HISTORY without a song, for both looks */
#define HIST_WHEN "A song counts once it was heard for 20 seconds"
/* the small line under EMPTY, for both looks; NULL = none */
static inline const char *brw_hist_empty(const struct brw_place *v) { return v->cat != C_HIST || v->lvl < L_LIST ? NULL : v->lvl == L_LIST ? "No history found on this stick" : "Its songs are not in the library"; }
static inline void brw_hist_time(uint32_t s, char *o, size_t n)      /* set time, from the first song: "5:42", "1:12:58" */
{
    if (s >= 3600) snprintf(o, n, "%u:%02u:%02u", (unsigned)s / 3600, (unsigned)s / 60 % 60, (unsigned)s % 60);
    else snprintf(o, n, "%u:%02u", (unsigned)s / 60, (unsigned)s % 60);
}
/* BEST MATCHES, for both looks */
const char *brw_mix_why(const mix_fit *f);       /* what there is to know beside key and tempo: between two keys, half the tempo, or the best reason, "SAME PLAYLIST" .. "KEY + BPM" */
void brw_mix_tempo(const mix_fit *f, char *o, size_t n);          /* in percent: "+1.3", "0.0", "?" */
void brw_mix_bpm(uint32_t bpm_x100, char *o, size_t n);           /* "124.0", "?" */
void brw_mix_empty(const brw_mix *m, char big[32], char small[64]);       /* why there is no track on the list */

void brw_draw_original(uint16_t *px, const brw_now *b);
void brw_draw_professional(uint16_t *px, const brw_now *b);
void brw_reset_professional(void);
#endif
