/* dc_mixer.h -- ExtendRR, decks 3 and 4: the mixer of all decks as a small panel at the lower edge. Numbers in, a picture out.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The same panel over the stock screen and over CDJ View, which goes on above it. One row for each deck, all volumes in one scale. It answers three
 * questions from a step away: what does the room hear, how loud, and which control on the unit changes it. An EQ is only named where it is not in
 * the middle. Decks 1 and 2 show the unit's own mixer and are never moved from here.
 * Up to test15 this was the whole screen, with every knob and fader drawn as on the unit: ugly, and not ergonomic.
 */
#ifndef XRR_DC_MIXER_H
#define XRR_DC_MIXER_H
#include "dc_desk.h"
#define MIXER_KEY "HOLD DECK 1/2"        /* opens and closes it, as long as deck 3 is on */
enum { MIXER_W = 792, MIXER_X = 4, MIXER_HEAD = 26, MIXER_ROW = 34, MIXER_FOOT = 26 };          /* narrower than the screen, so CDJ View keeps the plane and its picture runs on */
static inline int mixer_h(int decks) { return MIXER_HEAD + MIXER_ROW * decks + MIXER_FOOT; }     /* 154 with three, 188 with four */
/* px: 800 to a row, drawn at its top left. was: what is on it, NULL = nothing yet. rect[6]: what changed; -> how many */
int mixer_draw(uint16_t *px, const struct desk *k, const struct desk *was, struct cdjv_rect rect[6]);
#endif
