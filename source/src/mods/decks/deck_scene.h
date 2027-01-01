/* deck_scene.h -- ExtendRR: what the screens show of decks 1 to 4. One scene for the player's own screen and for CDJ View.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DECK_SCENE_H
#define XRR_DECK_SCENE_H
#include "../../ui/deckcolor.h"
#include "../cdjview/cdjview_draw.h"
#include "../cdjview/cdjview_hands.h"
#include "deck_hands.h"

/* An extra deck against the music in the room */
enum dk_time { DK_T_NONE, DK_T_IN, DK_T_BEAT, DK_T_AHEAD, DK_T_BEHIND, DK_T_TEMPO, DK_T_SOON };
struct dk_scene {
    struct cdjv_deck song[4];            /* 0, 1: the player's own decks; 2, 3: decks 3 and 4 */
    struct dh_box box[2];
    int8_t   view[2], on[2], next;       /* deck_rule.h, deck_hands.h */
    uint8_t  there[2];                   /* deck 3 / 4 has a song, or one is on its way */
    uint8_t  load[2];                    /* 0 .. 100: how much of it is there */
    uint8_t  time[2], soon[2];           /* enum dk_time; DK_T_SOON: beats until it starts */
    uint8_t  tip[2];                     /* no side shows it: say which key does */
    uint8_t  fits[4];                    /* its key goes with the tempo master's */
    struct cdjv_hands hands;             /* the same in decks 0 .. 3, how far each is open, and what was moved last */
    int16_t  cross;                      /* the cross fader is deck 3's volume: how far it is open, 1 .. 1001; 0 = it is not */
    uint8_t  silent;                     /* a demo: nothing of decks 3 and 4 is heard, so no red bar and no headphones sign for them */
    const char *foot;                    /* then the last line says this, and foot2 at its end */
    char     foot2[40];
};
static inline uint16_t dk_deck_color(int i) { return xrr_deck_color(i); }
/* view[], on[] and side[] as hands has them */
void dk_hands(struct dk_scene *q, const uint8_t side[2], const int fader[2]);
static inline int dk_fader_of(const struct dk_scene *q, int x) { return q->on[0] == x ? 0 : q->on[1] == x ? 1 : -1; }

enum { DK_PLAIN, DK_GOOD, DK_CARE };
/* two words on how deck 3 + x stands: LOADING, NOT PLAYING, STARTS IN 3, IN TIME ...; -> DK_* */
int  dk_status(const struct dk_scene *q, int x, char *out, unsigned cap);
void dk_clock(char out[12], const struct cdjv_deck *k, char *tenth);              /* what is left of it, "04:42" and the tenth */
extern const uint16_t DK_PHONES[14];     /* the headphones sign, 16 x 14 */

/* The box on the player's own screen */
enum { DK_NO_BOX, DK_LEFT, DK_RIGHT, DK_BOTH, DK_STRIP, DK_BOXES };
#define DK_BOX_W   400
#define DK_BOX_H   168
#define DK_STRIP_W 532
#define DK_STRIP_H 17
void dk_box_draw(uint16_t *px, int which, const struct dk_scene *q);

/* CDJ View with three or four decks instead of two screens, as upright columns (the setting "vertical", the start value) or as rows; the changed parts are in c->rect. -> how many */
int  dk_rows_draw(const struct cdjv_state *s, const struct dk_scene *q, struct cdjv_canvas *c);
int  dk_columns_draw(const struct cdjv_state *s, const struct dk_scene *q, struct cdjv_canvas *c);

#endif
