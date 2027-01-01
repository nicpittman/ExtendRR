/* songinfo.h -- ExtendRR: one song in full (INFO), for the MODS browser and for any view that wants it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * browser_info.c fills a song_info in, songinfo.c draws it into any part of any picture. A song_info holds
 * copies only, nothing of the library: it stays right when a stick is read again or pulled. With its cover it
 * is 14 KB: keep it static, not on a stack.
 */
#ifndef XRR_SONGINFO_H
#define XRR_SONGINFO_H
#include "../../ui/ui.h"
#include "cover.h"
#include "preview.h"

extern volatile int songinfo_art;                /* song_art: 0 no covers, 1 always small, 2 large where there is room */

typedef struct {                             /* "" / 0 / NULL = not known: it is left out */
    unsigned seq;                            /* counts up when it changes */
    int track;                               /* 0: a folder, an artist, a stick .. */
    char name[128], sub[96];                 /* title and artist; else its name and what it is */
    char bpm[8], keyt[6], time[8], type[6];  /* type: the file's, "FLAC". The list's info only */
    char num[12]; const char *unit; char note[40];       /* not a song: how many of what, or in words */
    int n; struct { const char *what; char text[96]; } line[3];       /* WHY (BEST MATCHES), ALBUM, GENRE */
    int rating; const char *color; uint16_t rgb;         /* 1..5; the colour's name and itself */
    char comment[256];
    int lists; char in[3][40];               /* the playlists it is in: how many, and the first names. -1: none, or not looked up yet; 0: nobody asks */
    uint32_t of[5];                          /* what it was filled from (browser_info.c) */
    unsigned art; int pic;                   /* it has a cover (cover.h); and here it is: */
    unsigned wave; int strip;                /* it has a small waveform (preview.h): 0 none, 1 its place is kept, 2 and here it is: */
    uint8_t col[PREVIEW_W];
    uint16_t px[COVER_PX * COVER_PX];
} song_info;                                 /* text: Latin-1, as our fonts have it */

/* The song on a deck, for a view: 0 and 1 are the player's, 2 and 3 the ones that ../deckc adds. Keep one song_info for each deck, all 0 to begin with, and call this for it
 * now and then (every 50 ms or slower; it is cheap when nothing changed): 0 = no song there, 1 = as before,
 * 2 = it changed: draw it again. BPM and key are the song's own, not as it plays now. A song the library does not
 * have: its file's name. The thread that draws; it takes g_lib_mx, so not from a key or audio thread. */
int xrr_browser_deck_info(int deck, song_info *i);

/* type from the end of the file's name: "FLAC". Nothing where that is no word of 5 letters at most */
void songinfo_type(song_info *i, const char *path);

/* Draws i into x, y, w, h of s, its ground too; at least 280 x 256. No allocation, no lock, no state: any
 * thread that owns its picture. The two looks of the menu (look.h). */
void songinfo_professional(const ui_surface *s, int x, int y, int w, int h, const song_info *i);
void songinfo_original(const ui_surface *s, int x, int y, int w, int h, const song_info *i);
/* The same song across the screen: at least 640 x 92; from 640 x 250 on with a big cover and all there is to say. old: the Original look */
void songinfo_wide(const ui_surface *s, int x, int y, int w, int h, const song_info *i);
/* The song in a box over a view: the text, and right of it its cover; without one the text has that room. From 640 wide on in a row, at least 87
 * high; narrower in a column, at least 280 x 113. side: so much is kept for covers in a row, so the numbers of two songs stand one under the
 * other. less: so much of the last line belongs to somebody else, at its right end */
void songinfo_deck(const ui_surface *s, int x, int y, int w, int h, const song_info *i, int old, int side, int less);

#endif
