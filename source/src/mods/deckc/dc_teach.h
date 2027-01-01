/* dc_teach.h -- ExtendRR, deck 3: "Show me how", deck 3 for the first time, one step at a time.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * It works with the DJ's own songs and the real buttons, and deck 3 is in the headphones only for as long as it is on: the room
 * cannot hear a mistake. A step is over when it was done on the unit, and waits as long as that takes. BACK leaves.
 * dc_teach.c is the rule, numbers in and numbers out; dc_teach_page.c draws.
 */
#ifndef XRR_DC_TEACH_H
#define XRR_DC_TEACH_H
#include "dc_desk.h"

enum { TEACH_LOAD, TEACH_PLAY, TEACH_HEAR, TEACH_TIME, TEACH_FADER, TEACH_BASS, TEACH_OUT, TEACH_BACK, TEACH_STEPS };
enum teach_wait { TW_YOU, TW_LOADS, TW_FAILED, TW_BAR, TW_NOT_PLAYING, TW_THRU, TW_MIC, TW_LEFT, TW_SILENT, TW_LISTEN, TW_EARLY, TW_LATE, TW_CUE, TW_DOWN, TW_SIDE, TW_WAITS };    /* what is missing, which the page says */
#define TEACH_READ_MS 2500               /* so long a step stays at least: it wants to be read */
#define TEACH_DONE_MS 1200               /* and so long it says that it is done */
#define TEACH_TIME_MS 8000               /* two bars and more to hear that it is in time */

struct teach { uint8_t step, done, side, wait, right, one; };     /* side: whose buttons work deck 3; right: the crossfader's silent end; one: its volume is 1 = FADER 1, 2 = MIC EQ HI, 0 = the CROSSFADER */
struct teach_in {
    long ms; int8_t side;                /* -1 = no side's buttons are deck 3's */
    uint8_t x, coming, over;             /* enum dc_x; it waits for its bar; a list or the menu is over the page */
    uint8_t xf, pct, one; int16_t at;    /* its fader, enum dc_xf, as in dc_in; one: as in teach. With FADER 1 its bass is on LOW 1 */
    uint8_t time, cue;                   /* enum dc_time; its headphones CUE is on */
    int mixing, level;                   /* the headphones' knobs, 0 .. 1000 */
    int8_t low; int picks;               /* deck 3's bass; the knobs that do nothing yet, -1 = MIC is on, -2 = they do something else */
};
struct teach_run { struct teach t; uint8_t on, low; long since, ok, in; };          /* low: LOW 1 was all the way left; in: since when it is in time */
void teach_begin(struct teach_run *r, long ms);
int  teach_step(struct teach_run *r, const struct teach_in *in);                    /* 1 = that was the last one */
void teach_draw(uint16_t *px, const struct teach *t, const struct desk *k, const struct teach *was);          /* 800 x 480; was: what is on it, NULL = nothing yet */
#endif
