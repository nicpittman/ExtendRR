/* deck_look.h -- ExtendRR: CDJ View with three or four decks: what its rows and its upright columns have in common.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DECK_LOOK_H
#define XRR_DECK_LOOK_H
#include "../cdjview/cdjview_upright.h"
#include "../cdjview/cdjview_file.h"
#include "deck_scene.h"

struct dk_head {                         /* everything about a song but its waveforms */
    uint8_t n, solid, active, how, care, bad, strong, phones, play, red, master, sync, fits, slip, flac, msg, tenth, cross, silent;       /* cross: its volume is the cross fader, 1 + how far open in %;  how: WAVE_HEARD ..; solid: under a side's buttons; play: 1 stands, 2 plays; msg: word is the player's own, it goes first */
    int8_t fader; int16_t level, bar;    /* the fader it is on, -1 = none; bar: 0 .. 1000 behind say, -1 = none */
    char word[28], key[9], pitch[12], bpm[8], time[12], say[24], sub[24], loop[12], title[80], artist[80];
};
const struct cdjv_deck *dk_deck(const struct cdjv_state *s, const struct dk_scene *q, int i);          /* i 0, 1: the player's decks; 2, 3: decks 3, 4 */
void dk_head_of(const struct cdjv_state *s, const struct dk_scene *q, int i, struct dk_head *v);       /* all but title and artist */
void dk_names(const struct cdjv_state *s, const struct cdjv_deck *k, struct dk_head *v, int font, int title_w, int artist_w);

int  dk_only_time(const struct dk_head *a, const struct dk_head *b);     /* nothing but the digits of the time differs: most pictures */
int  dk_time(struct cv *v, int x, int y, int font, const struct dk_head *d);       /* 04:42 and the small tenth, y = top of the digits; -> x after; v NULL: only that */

void dk_number(struct cv *v, int x, int y, int w, int h, const struct dk_head *d);
void dk_air(struct cv *v, int x, int y, int h, const struct dk_head *d);           /* the fader, 5 wide, red as far as it is open */
void dk_play(struct cv *v, int x, int y, int play);                                 /* 12 x 14 */
void dk_phones(struct cv *v, int x, int y, uint16_t c);
void dk_bpm(struct cv *v, int x, int y, int w, int h, int font, const struct dk_head *d);
void dk_say(struct cv *v, int x, int y, int w, int h, const struct dk_head *d);     /* what the hand does now */
static inline uint16_t dk_word_ink(const struct dk_head *d) { return d->bad ? T_MEM : d->care == DK_GOOD ? T_OK : d->care == DK_CARE ? T_WARN : T_DIM; }

void dk_bottom(const struct cdjv_state *s, const struct dk_scene *q, struct cdjv_canvas *c, struct cdjv_state *last, char keys[40], int full);        /* the Beat FX line, and the key that brings the other decks */
void dk_changed(struct cdjv_canvas *c, int x, int y, int w, int h);
#endif
