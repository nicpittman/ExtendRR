/* gal_board.h -- ExtendRR: the song map as rows (gal_board.c): which song's name stands where, and the way from one to the next. Pure code.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Each group is a lane: a folder, a key, a playlist, a genre. In all of them left is slower and right is faster, so what stands above one another
 * has the same tempo. Only some songs have room for their name; the bar at the foot of a lane is bright where most of them are. A single group is cut into steps
 * of tempo instead, and those are the lanes. gal_song.y: its lane, gal_song.x: where it is in it, 0 .. GB_W - 1.
 */
#ifndef XRR_GAL_BOARD_H
#define XRR_GAL_BOARD_H
#include "gal.h"

#define GB_X     178                             /* left of it the names of the lanes */
#define GB_W     612
#define GB_H     284                             /* all lanes */
#define GB_ROWS  13                              /* so many lanes, and rows; two more where the best next songs need them */
#define GB_STRIP 2                               /* the bar below each lane */
#define GB_NEXT  5                               /* the best next songs that have a number */
#define GB_FULL  52                              /* a single group of so many songs: each has its name */
#define GB_NAMES 100
#define GB_ASIDE 140                             /* pixels: so far to the side is still above or below */
#define GB_BADGE 19                              /* a number or a deck before the name */

typedef struct { char name[GAL_NAME]; uint32_t n; uint8_t row, rows; } gb_lane;              /* n: its songs; row: its first one of `rows` */
typedef struct { uint32_t i; int16_t x, w; uint8_t lane, row, next; char t[44]; } gb_name;   /* the song; from GB_X on; next: 1 .. GB_NEXT, 0 = none of those */
typedef struct {
    gb_lane lane[GB_ROWS]; int lanes, rows, row_h;
    gb_name name[GB_NAMES]; int names;           /* in the order one reads: row after row, from the left */
    int steps, all, cols;                        /* the lanes are steps of tempo; every song has its name; steps: so many side by side */
    int here, here_lane;                         /* the tempo of what plays: from the left, -1 = there is none; steps: its lane */
    struct { int16_t x; uint16_t bpm; } tick[12]; int ticks;
    uint8_t bar[GB_ROWS][GB_W];                  /* how many of its songs are near this tempo, 255 = the most */
} gal_board;

void gb_make(gal_board *b, gal *g, int whole);   /* after gal_centre. whole: a single group is a lane all the same */
int  gb_y(const gal_board *b, int row);          /* the top of this row, from the first one */
int  gb_over(const gal_board *b, const gb_name *a, const gb_name *n);       /* one lies on the other */
int  gb_name_of(const gal_board *b, int song);   /* its place in name[], -1 = it has none */
int  gb_step(const gal_board *b, const gal *g, int song, int d);         /* the knob: d names on. The same song: there is none */
int  gb_row(const gal_board *b, const gal *g, int song, int d, int x);   /* d lines down, each time the name nearest to x, from the left. A line that has none less than GB_ASIDE from there is passed, as long as another one has */
int  gb_x(const gal_board *b, const gal *g, int song);                   /* where its name begins */
#endif
