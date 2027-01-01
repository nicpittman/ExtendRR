/* demo_int.h -- ExtendRR: demo mode, what its files share (demo.c has what it is).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * All but demo.c is pure drawing: no keys, no log, no setting is changed, no player address. The tests draw the whole tour
 * on a computer with it.
 */
#ifndef XRR_DEMO_INT_H
#define XRR_DEMO_INT_H
#include <stddef.h>
#include <stdint.h>
#include "../cdjview/cdjview_draw.h"
#include "demo_song.h"

#define DM_W 800
#define DM_H 480
#define DM_FOOT 22                        /* the line at the bottom that is always there */
#define DM_BAR 62                         /* above it for the first seconds: what this is */

/* ---- demo_scenes.c: the tour ---- */
enum { DM_TITLE, DM_CDJ, DM_FX, DM_VJ, DM_GAME, DM_CARD, DM_END };
enum { DM_ZOOMS = 1, DM_EARS = 2, DM_PADS = 4, DM_FADES = 8 };       /* how: the zoom changes; no tempo shows; the pads' effects one by one; the faders move a lot */
struct dm_scene {
    uint8_t kind, what, extra, how;       /* what: CDJV_ layout, VIS_ picture, game, PG_ page */
    uint8_t s, bar;                       /* seconds (a card: for each of its rows, in tenths); the made-up songs start at this bar, 0 = they go on */
    const char *module, *key, *val;       /* left out unless this module runs; what PUSH switches on beside the view */
    const char *name, *says;
};
extern const struct dm_scene DM_SCENE[];
extern const int DM_SCENES;
uint32_t dm_scene_ms(int i);              /* 0 = not in this build */

/* ---- demo_show.c: a picture of it ---- */
struct dm_show {
    uint16_t out[DM_W * DM_H];
    struct dm_song song;
    struct cdjv_state s;                  /* what the scene shows of the decks */
    void *room; int kind;                 /* the scene's own canvas, and for which kind it is; NULL: none yet */
    int at; long since, now, music;       /* the scene; when it came; the last picture; when the songs were at bar */
    int bar, mine, began, row;            /* mine: the songs are the made-up ones */
    uint32_t total;
};
void dm_show_start(struct dm_show *d, long now);
void dm_show_go(struct dm_show *d, int by, long now);       /* so many scenes on, or back */
/* the next picture in out, from what the decks do; after the last scene the first. 0 = it is drawn; -1 = nothing can be shown at all (no memory) */
int  dm_show_draw(struct dm_show *d, const struct cdjv_state *real, long now);
void dm_show_end(struct dm_show *d);
int  dm_show_row(const struct dm_show *d);                  /* a card: which row of settings.h's table is lit now, else -1 */

/* ---- demo_cards.c: pages of text ---- */
void dm_card(uint16_t *px, int page, int row, const char *title, const struct cdjv_state *now, int fresh);      /* row: the lit one, counted from 0 on this page; fresh: px holds something else */
int  dm_card_rows(int page);
int  dm_card_at(int page, int row);       /* its number in the table of settings.h */
void dm_bar(uint16_t *px, int y, const char *name, const char *says);     /* DM_BAR high */
void dm_foot(uint16_t *px, int at, int of, const char *name, const char *push, int permille);

/* ---- demo_art.c: the first and the last picture, with the arcade's brushes ---- */
size_t dm_art_bytes(void);
uint16_t *dm_art(void *room, int last, uint32_t ms, const struct cdjv_state *s);

/* ---- demo_play.c: a game that plays itself ---- */
#define DM_GAMES 6
size_t dm_game_bytes(void);
/* NULL = it does not run with this music (no song that can be read, or it is about to end) */
uint16_t *dm_game(void *room, int game, int first, const struct cdjv_state *s, long now);
#endif
