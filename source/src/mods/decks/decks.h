/* decks.h -- ExtendRR: the extra decks, 3 and 4, for the screen and the controls.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's own two decks are platform/decks.h. An extra deck is ours from the file to the sound: x = 0 is
 * deck 3, x = 1 is deck 4. Everything here may be called from any thread but the audio thread, never waits for
 * the stick or for the audio thread, and is cheap enough for every frame. A command is taken now and done a
 * moment later: PLAY, volume, EQ and out in the next block (1.5 ms); tempo, bend and Master Tempo once the sound
 * that was made ahead is played (about 0.1 s); LOAD when the song is there. Look at xd_get to see it done.
 *
 * Positions are frames of the song at 44100 a second, whatever the file has.
 */
#ifndef XRR_DECKS_H
#define XRR_DECKS_H
#include <stddef.h>
#include <stdint.h>
#include "../../platform/songfile.h"
#include "../../ask/rows.h"          /* xrr_deck4_on */

#define XD_MAX  2
#define XD_RATE 44100
#define XD_BLOCK 64                              /* frames the engine makes at once */

enum xd_state {
    XD_OFF,                              /* this extra deck does not exist: switched off, or no room for it */
    XD_EMPTY,
    XD_LOADING,                          /* no sound yet: `loaded` says how far */
    XD_READY,                            /* stands at pos, PLAY starts at once. The rest of the song may still be coming in */
    XD_PLAYING,
    XD_ENDED,                            /* played to its last frame */
    XD_FAILED                            /* `why` says so; LOAD or EJECT leaves it */
};
enum xd_why {
    XD_OK,
    XD_W_OFF,                            /* the engine is not running */
    XD_W_NO_SONG,                        /* no such song on that stick, or this deck is empty */
    XD_W_FORMAT,                         /* a file that cannot be decoded, or is no song */
    XD_W_TOO_BIG,                        /* larger than what may be kept in memory */
    XD_W_MEMORY,                         /* the player needs its memory itself */
    XD_W_STICK,                          /* pulled out, or a read failed */
    XD_W_SLOW,                           /* the stick or the processor cannot keep up */
    XD_W_BUSY,                           /* not now: the deck plays (LOAD), or the last command is not done yet */
    XD_W_RANGE,                          /* a value outside what is allowed, or not a number */
    XD_W_NOT_YET                         /* this build has no such command */
};
enum xd_out {                            /* bits: where its sound goes */
    XD_NOWHERE, XD_PHONES = 1,           /* in the headphones, as a deck with CUE */
    XD_MIX = 2,                          /* a channel of its own in the master (xd_join.c), as loud as a deck with TRIM in the middle; xd_fader is its fader, 0 after every LOAD */
    XD_DECK1 = 4, XD_DECK2 = 8           /* into that deck's own channel, in place of its own song, which may still run: TRIM, EQ, Color FX,
                                            fader and CUE are then the player's own, and volume and EQ here stay at 1. One of the two at a time */
};

struct xd_info {
    uint8_t  state, why;                 /* enum xd_state, enum xd_why */
    uint8_t  out;                        /* enum xd_out as it is now: a deck's place is taken and given back only at fader zero or in silence */
    uint8_t  master_tempo;
    uint8_t  stick_goes;                 /* USB STOP: it plays on from memory, and nobody may hold a file of that stick open */
    uint8_t  file_type;                     /* ../platform/songfile.h, from the decoder; unknown until it opens */
    int      kind; uint32_t id;          /* the song: stick (2 USB1, 3 USB2) and its rekordbox number; 0, 0 = none */
    char     title[96], artist[64];      /* UTF-8 */
    char     anlz[256];                  /* its analysis file (…/ANLZ0000.DAT) for waveform, beats and phrases; "" = none */
    uint32_t bpm_x100;                   /* of the song, without the tempo; 0 = unknown */
    uint32_t len;                        /* frames; 0 = not known yet */
    int32_t  pos;                        /* what is heard now; below 0 = before the first frame */
    uint32_t loaded;                     /* of 1000: how much of the song is in memory */
    uint32_t ahead;                      /* frames that are decoded and wait after pos */
    int32_t  tempo;                      /* % x 1000: 1200 = +1.2 % */
    float    volume, bass, mid, high;    /* 1 = as recorded, 0 = gone. Volume up to 4 (+12 dB: TRIM x fader), the others up to 2 */
    float    peak;                       /* loudest sample of the last block, before volume */
    uint32_t gen;                        /* another number for every song loaded: ask for the texts and the waveform again */
};

/* how many extra decks run now: 0, 1 or 2 */
int xd_count(void);
/* 1 while an extra deck has a song (also one that loads or failed), or somebody has it busy: what needs the processor or
 * the screen for itself, such as Radio, makes way. Any thread, takes no lock. The other modules call it weakly. */
int xrr_xd_in_use(void);
enum { XD_BY_TEST = 1, XD_BY_STRIP = 2 };        /* the deck test runs; a strip of deck 3 or 4 is on the screen */
void xd_busy(int who, int on);
/* A film and Deck 4 exclude each other. The Deck test and demo use their own decks. */
int xrr_vj_four_playing(void);                   /* live decks, excluding the Deck test. Any thread, takes no lock */
const char *xd_four(int on);
/* 0 = read; -1 = no such deck (out is cleared, state XD_OFF) */
int xd_get(int x, struct xd_info *out);
/* 1 = its song is still being read from the stick. One that broke off (stick gone or too slow, memory short) plays on with what is here and reads no more, though `loaded` stays under 1000 */
static inline int xd_loads(const struct xd_info *x) { return x->loaded < 1000 && (x->state == XD_LOADING || (x->state > XD_LOADING && x->state <= XD_PLAYING && !x->why)); }

/* ---- commands: XD_OK = taken, else why not ---- */
int xd_load_song(int x, const char *path, const struct xd_info *about);     /* its number, texts and tempo from `about`, or NULL. Not while it plays in a deck's place */
int xd_eject(int x);
int xd_play(int x, int on);
int xd_seek(int x, int32_t pos);                    /* also while it plays; it clicks if it is heard: the caller fades first */
int xd_bend(int x, int32_t tempo);                  /* % x 1000 on top of the tempo for as long as it is not 0: the jog wheel's push */
/* The hand on the record while it plays: the song runs at `speed` times its own, both ways, and gets there within the time a ramp of `ms` from the song's speed to
 * a stand would need for it (0 = at once). on = 0: back to the song's speed in the same way. xd_hand.c. No lock: the key thread calls it. XD_W_BUSY = it stands */
int xd_wheel(int x, int on, float speed, int ms);
int xd_wheel_leads(int x);                          /* 1 = the hand leads, or it is not back at the song's speed yet */
void xd_wheel_look(int x, uint32_t *missing, int *ahead);        /* for the log: blocks that were not there under a hand since the song came; how many are kept ahead for it now */
int xd_tempo(int x, int32_t tempo);                 /* % x 1000, -100000 < tempo <= 100000 */
int xd_master_tempo(int x, int on);
int xd_out(int x, int where);                       /* enum xd_out bits. XD_W_OFF = that way is not there, see xd_ways */
/* Which ways out there are at all, for every extra deck: XD_PHONES, XD_MIX, XD_DECK1 | XD_DECK2, together or 0. Not asked for = not one word
 * of the player's is changed for it. After xd_start; XD_W_OFF = the player's code is not the known one; XD_W_BUSY = a place
 * is not given back yet, ask again (also xd_start(0)). */
int xd_ways(int ways);
int xd_ways_in(void);
int xd_seat(int deck);                              /* who plays in the place of deck 0 / 1: 0 = the player's deck itself, else x + 1 */
/* The emergency loop (xd_hold.c): the last 16 bars that were heard go round, or as many as are there (8, 4, 2, 1, half of one), out of finished sound: no decoding, no
 * Master Tempo. It begins with the next block and stays on the beat; volume, EQ and out work as always, another tempo changes its pitch, jumps, loops and the
 * wheel have to wait until it has let go (XD_W_BUSY). xd_seek, xd_play(x, 0) and another song end it. XD_W_NOT_YET = less than two beats were heard so
 * far; XD_W_MEMORY = there was no room for it at LOAD */
int xd_hold(int x);
struct xd_hold_look { int beats, rounds, ms; };      /* of one round, 0 = the song's beats are not known; the round that is heard; how long one is */
int xd_hold_on(int x, struct xd_hold_look *o);       /* 1 = it loops. o may be NULL */
enum xd_hold_way { XD_STAY, XD_AT_END, XD_NOW };     /* the song goes on after the last bar of the loop, with not a frame between, as soon as a round ends; or within a quarter of a second, from the place that is heard then */
int xd_hold_go(int x, int how);
void xd_hold_less(int x);                            /* memory is short: half as much is kept from now on */
int xd_volume(int x, float v);                      /* 0 .. 4; the sound is held below 2 */
int xd_fader(int x, float v);                       /* 0 .. 1, for XD_MIX alone: the headphones do not follow it. Takes about 50 ms */
int xd_squeezed(int x);                             /* 1000 = all of it fits into the master; less = it was turned down so far since the last look (one reader) */
int xd_eq(int x, float bass, float mid, float high);
int xd_isolator(int x, int on);                     /* 1 = its EQ cuts as the player's ISOLATOR, 0 silences a band; 0 = as its EQUALIZER */
/* The frame of the song that is taken next, as the player says it of its own decks (getPlayingPosition). 1 = it runs, and
 * from where it was last sent; 0 = not (yet). For whoever keeps it in time: no lock, a few words read */
int xd_where(int x, int32_t *pos);
/* Read-only stems worker snapshots: identity, source path and actual cue frames. */
int xd_song_snapshot(int x, struct xd_info *info, char *path, size_t n);
int xd_stems_reader(int x);                         /* 1 work-ahead, 2 Master Tempo; 0 not in xd_hop_read */
#define XD_STEM_CUES 10                        /* CUE, hot A-H, slip background */
int xd_song_cues(int x, uint32_t frame[XD_STEM_CUES]);
/* ---- the processor (xd_power.c) ----
 * What a core has left is what nobody used AND half of what the threads used that only ever get left over time: CDJ View,
 * VJ View and the library reader (xrr_thread_background). They are always slower first, and while an extra deck
 * has a song VJ View draws half as many pictures, CDJ View only when xrr_xd_short() says so. The extra decks work on XD_CORE alone: the player draws its screen on the other one,
 * which with two songs takes 65 % of it. All in thousandths of a core, over the last second */
#define XD_CORE 1
struct xd_power {
    int seconds;                         /* how many were measured since the first call; 0 = nothing known yet */
    int idle[2], back, left;             /* nobody, on each core. On XD_CORE: left over time that was used; idle, half of that, and what the extra decks use themselves */
    int cost[5], costs;                  /* the extra decks: reading, decoding, working ahead, Master Tempo, in the audio thread; all of it */
};
void xd_power_tick(long now);            /* any one thread, as often as it likes: once a second it measures */
void xd_power(struct xd_power *o);
/* Deck 0/1 of the player goes on with this song from the same sample, and this extra deck is empty. The caller has
 * made sure that the player's deck is silent and stopped. Until the player's deck has the sound this one plays on and
 * takes every command but LOAD and EJECT. XD_EMPTY = done; if it could not be done it just goes on, and `why` says so. */
int xd_give(int x, int deck);
int  xrr_xd_short(void);                  /* their core is short of time: measured once a second, with a gap between short and enough */
void xd_stick_goes(int kind);             /* USB STOP: nothing more is read of that stick, and its files are closed */

/* For the measurements and the clip: any thread but the audio thread */
int  xd_mem_left_mb(void);      /* what the player has left. Any thread */
int  xd_start(int decks);                        /* 0 .. XD_MAX extra decks from now on; 0 = let go of everything. XD_OK or why */
int  xd_load_path(int x, const char *path);      /* xd_load for a file by its name */
#endif
