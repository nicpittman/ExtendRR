/* dc_give.h -- ExtendRR, deck C: its song goes on on a real deck. What to do when, and nothing of the player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real deck has stopped and its fader is down. It gets the same song at the same tempo, starts a little further on when deck C
 * comes by there, and is brought to the same place while nobody hears it: a little faster or slower for a moment, never by a jump,
 * after which the player catches up as it likes. Only then the DJ is asked to push that fader up. As far as it opens, deck C goes
 * down in the room: together they are as loud as deck C was, whatever the crossfader says. Once the fader has that much, or if the
 * room did not hear deck C at all, the real deck has the song and deck C is empty again. Master Tempo is the same on both, or the key
 * would change. Whatever goes wrong before that, deck C just plays on, and the real deck is stopped if its fader is still down.
 */
#ifndef XRR_DC_GIVE_H
#define XRR_DC_GIVE_H
#include <stdint.h>

enum gv_state { GV_OFF, GV_LOADS, GV_PLACES, GV_WAITS, GV_ALIGNS, GV_THERE, GV_GOES, GV_DONE, GV_FAILED };
enum gv_why { GV_W_NONE, GV_W_LOAD, GV_W_TEMPO, GV_W_PLACE, GV_W_START, GV_W_TIME, GV_W_ENDED, GV_W_TAKEN, GV_W_OFF, GV_W_MT, GV_W_SOON };
struct gv_see {                  /* now. Places in samples at 44.1 kHz of the song, at the same moment */
    int64_t us;
    int32_t c, tempo;            /* deck C, and its tempo, thousandths of a % */
    int32_t pos;                 /* the real deck */
    int     c_plays, plays, song, level, off;    /* song: 1 = ours is on it, 0 = not yet, -1 = another one; level: its fader, 0 .. 256; off: the DJ or the guard calls it off */
    int     vol, mt_c, mt;       /* what the room would hear of deck C by its own fader alone, 0 .. 1000; Master Tempo of deck C, of the real deck */
};
struct gv_do { uint8_t load, tempo_set, place_set, press, mt_set; int32_t tempo, place; int on, mt; };       /* press: its PLAY key, on or off */
struct gv {
    int      st, why, tries, rounds, n, share;   /* share: so much of deck C's own volume the room hears, 0 .. 1000 */
    int32_t  at, base, set, off_by, d[24];       /* at: from where it starts; off_by: samples it is ahead of deck C at the last look */
    int32_t  lead;               /* us from the press to the sound */
    int64_t  since, until, full, quiet;
    int      started, mts;       /* by us: only then it is stopped by us; how often Master Tempo was asked for */
    int      unheard;            /* done while the room heard nothing of it */
};
void gv_begin(struct gv *g, int64_t us);
void gv_step(struct gv *g, const struct gv_see *s, struct gv_do *o);       /* every 5 ms */
#endif
