/* dc_song.h -- ExtendRR, deck C: the song that was picked, its beats and its waveform. And the player's decks as deck C sees them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DC_SONG_H
#define XRR_DC_SONG_H
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include "../decks/xd_hop.h"
#include "../../ask/beatgrid.h"
#include "../cdjview/cdjview_draw.h"

/* ---- dc_song.c: from the library and rekordbox's analysis on the stick ---- */
struct dc_song {
    int      kind; uint32_t id, bpm_x100, secs;              /* stick (2 USB1, 3 USB2) and its number there */
    char     title[96], artist[64], key[8], path[512], anlz[512];    /* UTF-8; files with their whole path, anlz "" = none */
};
enum { DC_MEMS = 16, DC_SONGS = 2 };
/* What rekordbox knows of it. It comes a little later than the song and may never come: then there is no "in time" and no waveform */
struct dc_about {
    unsigned gen;                        /* another number for every song */
    struct bm_beat *beats; uint32_t nbeats;
    struct cdjv_beat *marks;             /* the same beats, as the waveform's painter wants them */
    uint8_t *bands; uint32_t nbands, norm;       /* low, mid, high, 150 a second (PWV7) */
    uint8_t *tint; uint32_t ntint; int small;    /* the same as the player's own screen has it, cdjv_deck.stock (dc_tint.c); small: behind it is stock_whole */
    struct xd_cue cues[XD_CUES]; uint32_t ncues; /* its hot cues, A to H; how many are set */
    unsigned cue_turn;                   /* another number when one of them comes, goes or is set */
    int32_t mem[DC_MEMS]; int nmem;      /* its memory cues, frames, in the order of the song */
    int32_t cue_at;                      /* the cue point */
    uint8_t gone;                        /* hot cues the DJ has deleted, 1 << i: they do not come from the stick again */
    struct cdjv_cue hot[XD_CUES + DC_MEMS + 1]; uint32_t nmarks;         /* all of them for the painter: the hot cues that are set first (ncues), the memory cues, the cue point */
};
/* Hold it while you look into dc_about, for no longer than a copy takes: the thread that keeps it in time holds the keys' lock when it asks for this one */
extern pthread_mutex_t dc_about_m;
extern struct dc_about dc_about[];               /* one for each of ours: 0 = deck 3. x below says the same */

int  dc_song_find(int kind, uint32_t id, struct dc_song *o);             /* 0 = found; takes the library's lock */
int  dc_song_gone(int kind, uint32_t id);        /* 1 = its stick is out, a real deck cannot load it. Does not wait: 0 while somebody reads the library */
/* Reads it on a thread of its own, which ends by itself. wait(): 1 = not now, a deck of the player needs the stick; any thread */
void dc_song_read(int x, const struct dc_song *s, int (*wait)(void));
void dc_song_cue(int x, int i, int32_t at);     /* hot cue i is at this frame now, < 0 = it is gone. Only until the next song: nothing is written to the stick */
void dc_song_cues(int x, const struct xd_cue c[XD_CUES], int all);              /* right after dc_song_read: these are set. all: and no others, whatever the stick says */
void dc_song_point(int x, int32_t at);          /* the cue point, for the painter */
int  dc_mem_read(const uint8_t *f, uint32_t n, int32_t *at, int most);   /* dc_mem.c: the memory cues of a whole ANLZ0000.EXT or .DAT that is this song's; how many */
uint8_t *dc_tint_read(const uint8_t *f, size_t n, uint32_t *count, int *small);          /* dc_tint.c: the colours of a whole ANLZ0000.EXT that is this song's, to be freed; NULL = it has none */
void dc_song_drop(int x);                 /* no song any more; what is being read comes to nothing */
/* Its beats, for the thread that keeps it in time. A grid stays good until the next dc_song_grid */
/* CDJ View's painter, which only gets time that is left over: the song's beats, columns and marks stay where they are from pin to unpin, without
 * the lock. One painter at a time. One that fell in between keeps one song's columns until the next pin, and nobody waits for it */
struct cdjv_deck;
void dc_song_pin(int x, struct cdjv_deck *k);
void dc_song_unpin(void);
int  dc_song_reading(int x);              /* the files are still being read */
int  dc_song_grid(int x, struct bm_grid *g);    /* number of beats, 0 = none (yet) */

/* ---- dc_room.c: a deck of the player that plays ---- */
struct dc_room {
    int      plays, loaded, level;       /* level 0 .. 256: channel and cross fader */
    uint32_t song;                       /* another number for every song */
    uint32_t bpm;                        /* x 100, as it is heard; 0 = no beats */
    int32_t  tempo; int mt;              /* % x 1000; Master Tempo is on */
    uint8_t  range;                      /* its TEMPO slider from the middle to the end, %; 0 = not known */
    uint8_t  itself;                     /* no hand loaded that song: Automix, Radio or Autoplay did */
};
int  dc_room_known(void);                /* 1 = the functions used are the known ones */
void dc_room_get(int deck, struct dc_room *o);                           /* everything but the place; about every 50 ms */
/* Where it is now, as beats. mt_tempo: its tempo if Master Tempo is on, else 0. 0 = read */
int  dc_room_beat(int deck, int32_t mt_tempo, int64_t *q16, uint32_t *bar);
int32_t dc_room_offset(int deck);        /* ms the player adds to every beat of that song, for the log */
int  dc_phones(int *mixing, int *level); /* the headphones' knobs, 0 .. 1000. 0 = read */
int  dc_stock_wave(int *head, int *zoom_q8);                                /* the stock screen's waveforms: the playhead's column, and entries (150 a second) to a column x 256. 1 = read */
int  dc_room_cue(int deck);               /* its PHONES CUE: 0, 1; 2 = not to be read */
int  dc_room_knobs(int deck, int low, int high);          /* 0 = a song sounds there as on deck C with this bass and these highs (dc_in); 1 = its LOW should be off, 2 = TRIM or an EQ knob is somewhere else */
int  dc_room_master(void);               /* the MASTER deck: 0, 1; -1 = none, or not to be read */
int  dc_room_snap(int deck);             /* QUANTIZE of that side, in eighths of a beat as xd_hop.h has it: 0 = off, 1, 2, 4, 8 */
enum { DC_ACUE_OFF = 0, DC_ACUE_MEMORY = 1 };
int  dc_room_cuelevel(void);             /* AUTO CUE LEVEL, also while AUTO CUE is off: MEMORY or dB */
int  dc_room_autocue(void);              /* AUTO CUE: OFF, MEMORY = the first memory cue, else its level in dB, below 0 */
void dc_room_awake(void);                /* the screen saver and the auto standby count from now, as with a key */
int  dc_room_isolator(void);             /* the player's EQ curve is on ISOLATOR. Only read, never set */
int  dc_room_lock(void);                 /* the player's LOAD LOCK is on. Read anew every time: My Settings on a stick change it */
int  dc_room_active(void);               /* the deck the player's DECK 1/2 stands on: 0, 1; -1 = not to be read */
int  dc_room_cross(int *thru);           /* the crossfader, 0 = left .. 1000 = right, -1 = not to be read. thru: it does nothing to decks 1 and 2 */
#endif
