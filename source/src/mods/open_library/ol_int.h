/* ol_int.h -- ExtendRR, Open Library: for its own files only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   open_library.c  the thread: which deck wants a waveform, and when to stop
 *   ol_tags.c       title and artist out of a song's file
 *   ol_bands.c      from sound to the three bands
 *   ol_side.c       our analysis file on the ExtendRR stick
 */
#ifndef OL_INT_H
#define OL_INT_H
#include "../listen/ls_read.h"
#include "../phrases/gridnew.h"

/* ---- ol_bands.c ---- */
#define OL_PER_S 150                             /* columns a second, as PWV7 */
#define OL_MOST_S 3600u                          /* a longer song gets none: 1.6 MB is enough for a deck */
struct ol_low { float b0, b1, b2, a1, a2, z[2][2]; };          /* one filter of second order, for left and right */
struct ol_bands {
    uint8_t *b; uint32_t n, room;                /* n columns of 3 bytes */
    uint32_t step, in;                           /* sound frames for a column, and so many are in the one that is being made */
    struct ol_low low, over, under, high;
    float peak[3], sum[3];
};
int  ol_bands_open(struct ol_bands *o, uint32_t rate);         /* 0; 44100 or 48000 */
int  ol_bands_add(struct ol_bands *o, const int16_t *x, int n);  /* left and right. 0; -1 = no memory; 1 = too long */
void ol_bands_end(struct ol_bands *o);           /* the last column, if half of it is there */
void ol_bands_free(struct ol_bands *o);

/* ---- ol_tags.c ---- */
#define OL_TEXT 160
struct ol_tags { char title[OL_TEXT], artist[OL_TEXT]; };      /* UTF-8, "" = not in the file */
void ol_tags_read(struct ls_file *f, struct ol_tags *o);

/* ---- ol_side.c. The format: its first lines ---- */
#define OL_PRINT 32
#define OL_FOLDER "ExtendRR_ANALYSIS"
#ifndef OL_FILES
#define OL_FILES 1000                            /* so many are kept */
#endif
enum { OL_SAVED, OL_SAVE_FULL, OL_SAVE_LOCKED, OL_SAVE_MANY, OL_SAVE_FAILED };
int ol_print(struct ls_file *f, uint8_t print[OL_PRINT]);      /* which song it is, by its content: 0 */
struct ol_song { uint8_t *bands; uint32_t count, ms; int has_grid; struct grid_new grid; };         /* has_grid: it was looked for with this method. It may be NONE */
int ol_side_read(int root, const uint8_t print[OL_PRINT], struct ol_song *o);         /* root: the stick's, open. 0 = there, o->bands for free() */
int ol_side_save(int root, const uint8_t print[OL_PRINT], const struct ol_song *o);
#endif
