/* warn_int.h -- ExtendRR, warnings: what its files share (warn.h is for the others).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_WARN_INT_H
#define XRR_WARN_INT_H
#include <stdint.h>
#include "../../ask/warn.h"
#include "warn_text.h"

/* ---- warn_queue.c: what is said now ---- */
#define WQ_N 16
#define WQ_SEEN 1200                     /* ms: so long everybody sees it */
#define WQ_TURN 2500                     /* several that stay: so long each */
#define WQ_WAIT 15000                    /* its cause is gone and it still had no turn: too old now */
#define WQ_LISTED 6000                   /* over our song list a message of the player's is gone after this; EMERGENCY LOOP stays as long as it holds */
#define WQ_OLD  30000                    /* ours, for a time only, and there was no screen to show it on: no news any more */
struct wq_item {
    uint8_t used, player, grade, gone;   /* gone: its cause is over, but it has not been seen for WQ_SEEN */
    int8_t deck;                         /* 1, 2; 0 = none */
    short number; uint8_t what;          /* the player's */
    char id[12], words[64], plain[80];
    long at, until, off;                 /* since; over at (0 = when its cause is); gone since */
    int shown, most;                     /* ms on the screen; at most (0 = no limit) */
    unsigned gen;                        /* other for each new thing said */
};
struct wq { struct wq_item it[WQ_N]; int cur, stay; long since, last, film; unsigned gen; };      /* stay: this screen has no place of its own for a deck's error. film: WQ_NEW, new since then */
void wq_init(struct wq *q);
struct wq_item *wq_player(struct wq *q, long now, const struct warn_text *t, const char *words, int deck);
void wq_player_gone(struct wq *q, long now, int what, int number, int deck);
int  wq_say(struct wq *q, long now, const struct xrr_warn *w);       /* 0 = no place */
void wq_done(struct wq *q, long now, const char *id);
/* what shows now; *n: how many there are, *i: which of them (1 ..). Call it for every look. who: which can be shown now. Without WQ_ALL the player's own
 * picture is seen and says its own, so those count as seen. WQ_LIST: our song list, only what cannot wait (warn_text_now, and ours that
 * need something of you). WQ_NEW: the start animation runs, and only what needs something of you and is new ends it */
enum { WQ_NONE, WQ_OURS, WQ_ALL, WQ_NEW, WQ_LIST };
const struct wq_item *wq_pick(struct wq *q, long now, int who, int *i, int *n);
int  wq_ours(const struct wq *q);        /* how many of ours there are */
int  wq_unread(const struct wq *q);      /* 1 = the player has something that matters and was not on the screen for WQ_SEEN */

/* ---- warn_draw.c ---- */
#define WARN_W 800
#define WARN_LOW 24                      /* CDJ View's last line */
#define WARN_HIGH 36                     /* the top of every other screen of ours */
#define WARN_NOTE_W 536                  /* the player's own PLAY screen: the free strip between its waveforms */
#define WARN_NOTE_H 18
void warn_draw(uint16_t *px, int w, int h, const struct wq_item *it, int i, int n);
int  warn_draw_needs(int w, int h, const struct wq_item *it);           /* the width its texts want: for the tests */

/* ---- warn_watch.c: our own six ---- */
struct ww_deck { int known, loaded, loading, playing, level, looping, left_ms, total_ms, text, down; };       /* down: it is the fader. level 0 .. 256, text = the player's number over it */
struct ww_in {
    long now;
    struct ww_deck d[2];
    int decks;                           /* d was read for this look */
    int others;                          /* Deck 3 or 4 is heard */
    int helped;                          /* somebody has the next song (Radio, Automix, AUTO PLAY), or it is practice */
    int rec; long free_kb;               /* it records; room on that stick, -1 = not known */
    int level;                           /* the master's peak since the last look, dB with 21 = full scale; -99 = not known */
    int view, step; unsigned frames;     /* a view of ours shows; one picture every step ms; pictures so far */
};
enum { WW_NEXT, WW_ROOM, WW_RED, WW_STICK, WW_BUSY, WW_FADER, WW_N };
extern const char *const WW_KEY[WW_N];   /* the setting of each */
struct ww {
    long next_since; int next_said;
    int room_said;
    uint8_t red[40]; int red_at, red_n; long red_last; int red_up;
    long stick_since[2]; int stick_said[2];
    long busy_at; unsigned busy_frames; uint8_t busy[10]; int busy_i, busy_n; long busy_last;
    long fader_since[2]; int fader_said[2];
};
/* One look, 10 a second. on: bit WW_ for each that is wanted. say and done as in warn.h */
void ww_look(struct ww *w, const struct ww_in *in, unsigned on, int (*say)(const struct xrr_warn *), void (*done)(const char *id));
void ww_read(struct ww_in *in, long now, const int text[2], unsigned on);      /* reads what the wanted ones need */

#endif
