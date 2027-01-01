/* fx_draw.h -- ExtendRR: what the small FX page (fx_draw.c) and the full one (fx_full.c) both draw with.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_FX_DRAW_H
#define XRR_FX_DRAW_H
#include "../../ui/ui.h"
#include "fx_chain.h"
#include "fx_page.h"

static inline int fxd_chain(const struct fx_show *v) { return v->tile >= FXT_N; }
const char *fxd_name(const struct fx_show *v, char *n, size_t cap);      /* what is on the controls */
const struct fx_def *fxd_def(const struct fx_show *v);                   /* the effect of ours BEAT goes through choices for, or NULL */
const char *fxd_beat(const struct fx_show *v);                           /* what BEAT stands at, NULL = it is not used */
int  fxd_gate(const struct fx_show *v);                                  /* which pattern TRANS GATE has, -1 = it is not on */
int  fxd_beat_for(const struct fx_show *v, char *keeps, size_t cap);     /* a chain: whose BEAT is, 2 = both; what the other one keeps */
int  fxd_lit(const struct fx_show *v, int i);                            /* this tile sounds */
int  fxd_set(const struct fx_show *v, int i);                            /* it is on the controls, sounding or not */
int  fxd_count(const struct fx_show *v);                                 /* how many are on, the Color FX too */
void fxd_names(const struct fx_show *v, char *o, size_t cap);            /* "ECHO + TRANS GATE + COLOR NOISE" */
int  fxd_tile_at(const struct fx_show *v, int i);                        /* the first or the second effect on the controls, by the name it was chosen by; -1 = none */
int  fxd_part(const struct fx_show *v, int c);                           /* how much of this one, percent; 100 = all of it */
struct fx_join fxd_join(const struct fx_show *v, int i);                 /* what a push on this tile does */
const char *fxd_push(const struct fx_show *v, int i, char *o, size_t cap);         /* in words, for one that is not on */
void fxd_mark(const ui_surface *s, int x, int y, uint16_t c);            /* the small sign of a stock effect */
#define FXD_MARK 5
#define FXD_REST  UI_RGB(27, 35, 51)     /* a tile; one that stands out; frames and small words; what is chosen among some */
#define FXD_SLATE UI_RGB(44, 61, 92)
#define FXD_FRAME UI_RGB(154, 163, 173)
#define FXD_WAITS "LEVEL/DEPTH to 0 first"           /* NOISE RISER, until the knob was there once */
#define FXD_TURN "To hear %s turn COLOR 1 or 2"             /* both are in the middle */
#define FXD_ENDS(v) ((v)->ends == FXW_ECHO + 1 ? "Let go: the song is back" : "Then the song plays on in time")      /* while a way out is played */
#define FXD_LIGHT UI_RGB(223, 229, 238)
void fxd_dial(const ui_surface *s, int cx, int cy, int percent, uint16_t c);
void fxd_knob(const ui_surface *s, int cx, int cy, int r, const ui_font *f, int percent, uint16_t c);      /* the same, as large as wanted */
void fxd_ring(const ui_surface *s, int cx, int cy, int r, int from, int to, uint16_t c);      /* only its ring, filled between two places, percent of the way round */
int  fxd_by_color(const struct fx_show *v);                              /* fx_deck.c: what plays now, or would with the tile the cursor is on, is played with the COLOR knobs alone */
const char *fxd_way_says(const struct fx_show *v);                       /* fx_deck.c: the cursor is on CUT, ECHO OUT or BACKSPIN: what its pad does now, or why it does nothing */
int  fxd_unturned(const struct fx_show *v);                              /* fx_deck.c: a COLOR FX is on and both COLOR knobs are in the middle: nothing is heard of it */
void fxd_steps(const ui_surface *s, int x, int y, int w, int h, const struct fx_show *v, int pick, uint16_t c);
void fxd_now(struct fx_show *o);                                         /* what the page shows now, any thread */

extern uint16_t fx_full_px[];                                            /* fx_full.c, 800 x 480 */
void fx_full_page(void);
static inline int fxd_tiles_of(const struct fx_show *v, int c, const struct fx_guest_bank **g) { *g = c >= FXT_BTN ? &v->btn : c >= FXT_SNAP ? &v->snap : &v->guest; return (c - FXT_GUEST) % FXB_N; }      /* c from FXT_GUEST on: whose tile, and which */
int  fxd_calls(const struct fx_show *v, int cell);                       /* fx_deck.c: a tile to be pressed next: it goes with the one that is held, or a snapshot is kept there */
int  fxd_tile_is(const struct fx_show *v, int cell);                     /* fx_deck.c: FXG_ON it sounds, FXG_ARMED, FXG_IDLE, FXG_CANNOT */
void fx_deck_page(const struct fx_show *v, uint16_t *px);                /* fx_deck.c: the page WITH DECKS, as large as the small one */
void fx_swap_page(const struct fx_show *v, uint16_t *px);                /* fx_swap.c: both of them while SHIFT is held: the banks of the effect buttons */
void fx_all_page(const struct fx_show *v, uint16_t *px);                 /* fx_all.c: the one with ALL EFFECTS in sight, as large */
/* what both draw alike, fx_deck.c */
int  fxd_banks(const struct fx_show *v, struct fx_bank *b);              /* the banks as they are now, each with its name */
const char *fxd_tile_name(const struct fx_show *v, int c, char *o, size_t cap);
int  fxd_tile_set(const struct fx_show *v, int c);                       /* what FX ON/OFF switches on, how it ends, the pattern it has */
int  fxd_whose(const ui_surface *s, const struct fx_show *v, int room);  /* at the top left: whose pads they are, at most so wide. -> where it ends */
void fxd_foot(const ui_surface *s, const struct fx_show *v, int plus);   /* the last line. plus: a tile in sight goes with what is on */
const char *fxd_who(const struct fx_show *v, int d);     /* who has the pads of that side, NULL = the page */
int  fxd_tile(const ui_surface *s, const struct fx_show *v, int i, int c, int y);      /* a large tile, the i-th of its bank, at that height. -> it goes with what is on, and says so */
void fxd_words(const ui_surface *s, int x, int y, int w, int h, const char *t, int below, uint16_t c, uint16_t bg);
int  fxd_goes_with(const struct fx_show *v, int c);                      /* it is not on, and can join what is */
void fx_sign_say(int page, int on, int color, int changed);                /* fx_sign.c: the line for as long as an effect is on behind a closed page */
#endif
