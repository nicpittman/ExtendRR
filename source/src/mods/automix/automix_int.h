/* automix_int.h -- ExtendRR: between the parts of AUTOMIX. automix.c runs it (thread, keys, what it does to the player),
 * automix_song.c chooses the songs, automix_win.c draws the window; mix_*.c are the sums and the order of things.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef AUTOMIX_INT_H
#define AUTOMIX_INT_H
#include "automix.h"
#include "mix_run.h"

/* ---- automix_song.c: automix's thread only ---- */
struct am_song { int kind, hand; uint32_t id; unsigned wish; char title[64], key[8], why[40]; uint32_t bpm; int keyn, brief; };        /* id 0 = none; hand: somebody loaded it; wish: out of UP NEXT; bpm x 100; keyn: mx_clash; brief: a kind of music with short mixes */
void am_by(int radio);                           /* who chooses: 1 = Radio's page, 0 = Automix's own setting */
int  am_songs(int kind);                         /* the songs of this stick, else of the other one; again whenever they changed. 1 = there are some */
void am_songs_free(void);
void am_plays(int deck, int kind, uint32_t id, int reach, int by_hand);          /* this one plays now; reach 1/100 % */
int  am_next(struct am_song *s, int reach, uint32_t heard);          /* 1, 0 = there is none, -1 = not now, its stick has just been pulled out. The next song: UP NEXT, then as Radio's page says, or the list and BEST MATCHES. heard: BPM x 100 of what plays, 0 = not known. 1 = there is one */
int  am_stale(const struct am_song *s);          /* 1 = what is wanted has changed since it was chosen: a setting, or something in UP NEXT now */
void am_not(const struct am_song *s);            /* passed over, or cannot be loaded */
void am_name(int kind, uint32_t id, struct am_song *s);          /* title, key and BPM of a song */

/* ---- automix_win.c ---- */
enum { AMW_CYAN, AMW_GREEN, AMW_AMBER, AMW_WHITE };
#define AM_ROWS 7
struct am_win {                                  /* all in our letters; compared as a whole, so clear it first */
    int colour, bar, filled, tick[3];            /* bar: 0 none, 1 one colour, 2 the two decks; filled and tick in 1/1000 */
    int from, green;                             /* from: "1 to 2" stands before main, 0 no, 1 / 2 = the old song's deck; green: main is */
    int rows, row; char chip[AM_ROWS][20];       /* what the knob chooses from, 0 = nothing; the chosen one; their words */
    int decks;                                   /* 1 = pic is shown */
    struct am_pic { uint8_t knob[4], now[4], mine, up, down; } pic[2];         /* HI, MID, LOW and the fader of a deck, 0..255: as they stand, and as they are heard; a bit for each: the hand has it in this mix; Automix moves it now, up or down */
    char sign[10], head[36], right[28],                              /* head: what it does and when; right: the same on the line */ word[8], main[64], side[40], does[40],          /* does: what Automix moves next, or not */ foot[48], out[36], now[64], brief[24], key[24];  /* for the line: sign, now, brief in place of word and main, key */
    int hold, turn;                              /* so far, in 1/1000, SHIFT + SYNC is held to switch it off; the narrow line shows its key now */
};
int  am_window(const struct am_win *w, int line);        /* NULL = none. line: only the one line (radio/radio_card.h). 1 = it can be seen now */
int  am_covers(void);                            /* 1 = on this screen there is no room for the window without lying over a deck's digits */
#endif
