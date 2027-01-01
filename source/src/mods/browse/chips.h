/* chips.h -- ExtendRR: the filters on top of a song list (browser_chips.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef BRW_CHIPS_H_
#define BRW_CHIPS_H_
#include "browse_int.h"
#include "mixes.h"
#include "../../ui/ui.h"

#define CHIPS 4                                  /* the filters */
#define CHIP_DECK CHIPS                          /* BEST MATCHES has one more before them: the deck it is for; PUSH: the next one that has a song */
enum { CHIP_KEY = 1, CHIP_BPM = 2, CHIP_GENRE = 4, CHIP_NEW = 8 };       /* brw_v.chips: in its key or one that goes with it; near its BPM; of its genre; not played tonight */
#define BRW_CHIPS_H 32                           /* the row's height; the songs below are BRW_CHIPS_ROW high in place of 32, so there are as many as without it */
#define BRW_CHIPS_ROW 28
typedef struct brw_chiprow { unsigned on, can, none; int cur, deck, sky, decks; char text[CHIPS + 1][40]; } brw_chiprow;       /* none: off, and it would leave no song; decks: CHIP_DECK is there; cur: the knob is on this one, -1 = in the songs */
void brw_chips_draw(const ui_surface *s, int y, int w, const brw_chiprow *r);

/* the song they go by. deck -1: none is loaded */
struct brw_ref { int deck, key, kind; uint32_t id, bpm; char keyt[8], genre[64]; mix_ask m; };          /* m: the same for mix_judge */
void brw_mix_ref(struct brw_ref *r);             /* browser_mixes.c: that of BEST MATCHES. key: xrr_keys_index, -1 = not known; bpm x 100, as it is heard */

/* menu thread */
uint32_t *brw_chips_pick(const struct lib *l, const uint32_t *t, uint32_t *n);
int  brw_chips_turn(int d); int brw_chips_push(void); int brw_chips_back(void);          /* 1 = that was for the row */
const struct brw_ref *brw_chips_ref(void);       /* the song that counts, as the row has it */
int  brw_rested(void);                           /* this turn of the knob came after a rest: it may go over the top of a list to what is above */
void brw_chips_go(void);                         /* TRACK MARK, LIST MENU: there, or back to the songs */
void brw_chips_rest(void);                       /* the knob is with the songs again */
void brw_chips_open(void);
int  brw_chips_tick(long now);                   /* 1 = draw again */
void brw_chips_look(int pro);                    /* only the professional look has the row */
const brw_chiprow *brw_chips_row(void);          /* NULL: this list has none */
void brw_chips_news(void);                       /* browser.c: brw_v.chips changed: the list again, its cursor on the same song, else on the first one */

#endif
