/* gal_draw.h -- ExtendRR: GALAXY, the screen (gal_draw.c, gal_names.c). It draws what it is given and asks nobody anything.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_GAL_DRAW_H
#define XRR_GAL_DRAW_H
#include <stdio.h>
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "../../ask/full.h"
#include "gal_board.h"
#include "gal_space.h"
#include "galaxy.h"

#define GV_Y 30                                  /* the map begins here, under the title */
typedef struct {
    const gal *g; const gal_land *l; const gal_space *sp;        /* sp: space with nebulae and stars (gal_sky.c); NULL: land in the sea, or titles */
    const gal_board *bd; int rows, first;        /* rows: the look is GAL_ROWS (gal_page.c), bd its rows, NULL = not there yet; first: it is open for the first time ever */
    const char *push, *back;                     /* rows: what PUSH and BACK do now, "only Techno", "all of USB1"; NULL = nothing */
    int level, next[4];                          /* how near, a place in GAL_Z; the songs one step to the left, right, up and down, -1 = none */
    int sel, nth;                                /* the chosen song and which best it is, from 1; -1 = none */
    int colour, names;                           /* GAL_FIT ..; the titles are the picture, without land */
    gal_cam cam; int moves;                      /* moves: the view is on its way, draw it the quick way */
    int deck;                                    /* whose song it is about, 0 .. 3, -1 = none */
    const int *route; int routes;                /* tonight, the first one first: places in g->song; those of another stick are left out */
    uint32_t read, of;                           /* waveforms read so far, and songs; equal = all */
    int tab, folders;                            /* the grouping that is wanted: its map may still be on its way; FOLDERS is one of them here */
    const char *wait, *how;                      /* there is no map: this in its place, and a smaller line below it, "" = none; NULL = there is */
    const char (*part)[GAL_PART]; int parts;     /* what is shown, as a path: "USB1", "Techno", "Warm Up" */
    int up, into;                                /* there is a level above it, for HOLD BACK; the chosen song's group is a folder or a playlist, for HOLD PUSH */
    int hear;                                    /* that box has PREVIEW first; load = -1: the cursor is on it */
    int load, loads, off, listen;                   /* the box LOAD TO DECK 1 .. loads with the cursor on this one, 0 = closed; the song is in the headphones */
    int updown;                                  /* TURN is up and down, SHIFT + TURN left and right */
    const char *msg; int msgkind;                /* browse/brw_look.h M_ */
    const fm_deck *decks; int ndecks;
} gal_view;
typedef struct { uint16_t px[GV_W * GV_H]; const void *l; gal_cam cam; int ok; } gal_back;      /* the land as it was drawn last; l: another one is another picture */

void gal_draw(uint16_t *px, const gal_view *v, gal_back *b);                 /* 800 x 480 */
/* "USB1 > Techno > Warm Up, 38 songs" in w pixels: what is too much goes out of the middle, first folders, then letters of the last name. songs < 0: not known yet. How wide it is */
int  gal_path(const char (*part)[GAL_PART], int parts, int songs, const ui_font *f, int w, char *o, size_t cap);
#define GP_H 20                                  /* its line, the first one of the map */
int  gal_path_w(const gal_view *v);              /* so much of it is taken, nothing else is written there */
int  gal_near_x(const gal_view *v);              /* and from here on: the dots that say how near, and the keys for it */
void gal_colours(const gal *g, int colour, uint32_t *rgb);                   /* for gal_land_tint; GAL_FIT: as light */
int gal_families(const gal *g);                  /* so many genres have a colour, the biggest; the others are grey */
extern const char *const gal_by_name[], *const gal_colour_name[];

/* gal_names.c: what is written on the map */
enum { NM_HERE, NM_CHOSEN, NM_ISLE, NM_NEXT, NM_MARK, NM_SONG, NM_KEEP };           /* KEEP: nothing is written here, it is kept free */
const char *gal_where(const gal *g);             /* what a place on the map means, in one line */
typedef struct { int16_t x, y, w; uint8_t kind, h, two; int i; char t[GAL_NAME]; } gal_name;    /* i: the song, or the island; two: where its second line begins, 0 = it has one */
#define NAMES_MOST 90
int  gal_names(const gal_view *v, gal_name *n);  /* how many; those that matter most first, none over another */
void gal_title(const char *t, char *o, size_t cap);          /* a title without "(Original Mix)" */
uint32_t gal_dot(const gal_view *v, uint32_t i); /* a song's colour on the map, 0xRRGGBB */
/* gal_page.c, the look GAL_ROWS */
#define GAL_TABS 4                               /* one below each of the four buttons above the screen, from the left */
extern const char *const gal_tab_key[], *const gal_tab_name[]; extern const int gal_tab_by[];
void gal_page(const ui_surface *s, const gal_view *v);       /* 0 .. GAL_FOOT */
int  gal_page_y(const gal_view *v);
const char *gal_page_again(int tab, const char **key);       /* what the button of the field that is lit does, and which that is; NULL: none is lit */
void gal_legend(const ui_surface *s, const gal_view *v, int r, int y, uint16_t bg);          /* what the colour means, ending at r */
/* gal_sky.c */
void gal_sky(const ui_surface *s, const gal_view *v, gal_back *b);
int  gal_is_star(const gal_view *v, uint32_t i);
int  gal_sky_names(const gal_view *v, gal_name *n);          /* where it writes what, as gal_names; to be checked (host_galaxy_test.c) */
uint32_t gal_mist_of(const gal *g, int isle);    /* the colour of a group's nebula */
void gal_mist(const gal *g, int colour, uint32_t *rgb);      /* for gal_space_make: with GAL_FIT that of its group, else what the colour means */
#endif
