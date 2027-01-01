/* dd_int.h -- ExtendRR, the deck demo: decks 3 and 4 on the screen, with songs from the stick, on the real engine. Nothing of them is heard.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   dd_song.c   what rekordbox knows of the songs on decks 3 and 4: beats and waveform
 *   dd_play.c   a thread that loads songs there, starts them in time with the deck that plays and keeps them there
 *   dd_show.c   the picture: rows or upright waveforms, with three or four decks
 *   deckdemo.c  the setting, the keys, when it comes and goes
 */
#ifndef XRR_DD_INT_H
#define XRR_DD_INT_H
#include <pthread.h>
#include <stdint.h>
#include "../../ask/beatgrid.h"
#include "../decks/deck_scene.h"
#include "../decktest/dt_songs.h"

enum dd_layout { DD_ROWS4, DD_ROWS3, DD_UPRIGHT4, DD_UPRIGHT3, DD_LAYOUTS };
extern const char *const DD_NAME[DD_LAYOUTS];
static inline int dd_decks(int layout) { return layout == DD_ROWS4 || layout == DD_UPRIGHT4 ? 4 : 3; }

/* ---- dd_song.c ---- */
struct dd_about {                        /* of deck 3 + x. It comes a little later than the song and may never come */
    unsigned gen;                        /* another number for every song */
    struct bm_beat *beats; uint32_t nbeats;
    struct cdjv_beat *marks;             /* the same beats, as the painter wants them */
    uint8_t *bands; uint32_t nbands, norm;       /* low, mid, high, 150 a second */
    int soon;                            /* the files are still being read */
};
extern pthread_mutex_t dd_about_m;       /* hold it while you look into dd_about */
extern struct dd_about dd_about[2];
void dd_song_read(int x, const struct dt_pick *s, int (*wait)(void));    /* on a thread that ends by itself. wait(): 1 = not now, the player needs the stick */
void dd_song_drop(int x);
int  dd_song_reading(int x);
uint32_t dd_song_grid(int x, struct bm_grid *g);         /* a copy for the one thread that keeps time; good until the next call for x. -> beats */

/* ---- dd_play.c ---- */
int  dd_play_start(void);                /* 0 = it runs; else enum xd_why. Any one thread, as stop */
int  dd_play_stop(void);                 /* 0 = all given back; 1 = not yet, ask again */
void dd_play_want(int decks);            /* 3 or 4 */
int  dd_play_cross(void);                /* where the crossfader stands, 0 .. 1000; -1 = not known */
int  dd_play_loud(void);                 /* 1 = something could be heard: never by us, then the demo ends */
void dd_play_scene(struct dk_scene *q);  /* decks 3 and 4 into q; the pointers in it are good while dd_about_m is held: by the caller */
void dd_play_free(int free_pct[2]);      /* what each processor has left, %; -1 = not known yet */

/* ---- dd_show.c, CDJ View's thread ---- */
uint16_t *dd_show_open(void);            /* 800 x 480, or NULL */
void dd_show_draw(const struct cdjv_state *s, int layout, int zoom, int cross, int hint);          /* cross: 0 .. 1000, -1 = not known; hint: the keys instead of the numbers */
void dd_show_close(void);
#endif
