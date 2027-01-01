/* look.h -- ExtendRR: how every box of a test looks. One width, the same places, the same letters.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   LINE  660 x 24, top edge   it works by itself: the screen that is measured has to be seen (left.h)
 *   STEP  660 x 128, top edge  the DJ's turn: one thing to do, large, with the decks in sight below it
 *   BOX   660 x 264, middle    questions, waiting for songs, results. Full check's keys: the same, only higher
 *   PAGE  760 x 452, middle    a table that has to fit into one photo: the deck test's result
 *
 *   the title      top left, small capitals: which test. Top right: how far it is and how long it still takes (left.h)
 *   the heading    one thing, large
 *   rows           what goes with it, one idea in each
 *   the foot       PUSH at the left, BACK at the right, always there and always in these words
 */
#ifndef XRR_TS_LOOK_H
#define XRR_TS_LOOK_H
#include "left.h"
#include "tests.h"

#define TL_W      TS_LINE_W
#define TL_H      264
#define TL_LOW_H  176                            /* the same box for up to two rows and no bar: no empty half */
#define TL_STEP_H 128
#define TL_X      ((800 - TL_W) / 2)
#define TL_Y      ((480 - TL_H) / 2)
#define TL_LOW_Y  ((480 - TL_LOW_H) / 2)
#define TL_PAD    18
#define TL_HEAD   44                             /* y of the heading */
#define TL_BODY   84                             /* y of the first row */
#define TL_IN     (TL_W - 2 * TL_PAD)
static inline int tl_foot(const ui_surface *s) { return s->h - 14 - UI_S.cap; }
static inline uint16_t tl_ink(int look, uint16_t plain) { return look == TG_OK ? UI_GREEN : look == TG_LOOK ? UI_AMBER : plain; }

static inline void tl_frame(const ui_surface *s, const char *title)
{
    ui_fill(s, 0, 0, s->w, s->h, UI_BLACK); ui_outline(s, 0, 0, s->w, s->h, UI_FRAME, UI_CYAN);
    ui_text(s, TL_PAD, 13, &UI_S, title, UI_CYAN, UI_BLACK);
    ui_fill(s, TL_PAD, 31, s->w - 2 * TL_PAD, 1, UI_LINE);
}
static inline void tl_right(const ui_surface *s, const char *t) { ui_text_right(s, s->w - TL_PAD, 13, &UI_S, t, UI_WHITE, UI_BLACK); }
static inline void tl_time(const ui_surface *s, int at, int of, int left_s, int waits) { char t[32]; ts_left(t, sizeof t, at, of, left_s, waits); ts_left_draw(s, s->w - TL_PAD, 13, t); }
static inline void tl_head(const ui_surface *s, const char *t, uint16_t c)       /* a long one a size smaller, never cut */
{
    int w = s->w - 2 * TL_PAD, big = ui_text_w(&UI_L, t) <= w;
    ui_text_fit(s, TL_PAD, TL_HEAD + (big ? 0 : 3), w, big ? &UI_L : &UI_M, t, c, UI_BLACK);
}
/* Row i of n: up to five are large, eight stand a little closer. look: TG_, a square of its colour before it, 0 = none */
static inline void tl_row(const ui_surface *s, int i, int n, int look, const char *t, uint16_t c)
{
    int big = n <= 5, y = TL_BODY + (big ? 24 : n <= 7 ? 19 : 17) * i, x = TL_PAD;
    if (look) { ui_fill(s, x, y + 2, 8, (big ? UI_R.cap : UI_S.cap) - 3, tl_ink(look, UI_GREY)); x += 18; }
    ui_text_fit(s, x, y, s->w - TL_PAD - x, big ? &UI_R : &UI_S, t, c, UI_BLACK);
}
static inline void tl_bar(const ui_surface *s, int y, int done, int of)
{
    int w = s->w - 2 * TL_PAD;
    if (of <= 0) return;
    ui_fill(s, TL_PAD, y, w, 5, UI_LINE); ui_fill(s, TL_PAD, y, w * (done < 0 ? 0 : done < of ? done : of) / of, 5, UI_GREY);
}
static inline void tl_keys(const ui_surface *s, const char *push, const char *back)       /* NULL or "" = that one does nothing here */
{
    int y = tl_foot(s);
    if (push && push[0]) ui_hint(s, TL_PAD, y, UI_I_PUSH, NULL, push, UI_WHITE);
    if (back && back[0]) ui_hint(s, s->w - TL_PAD - ui_hint_w(0, "BACK", back), y, 0, "BACK", back, UI_WHITE);
}
static inline void tl_saved(const ui_surface *s, const char *t) { ui_text_fit(s, TL_PAD, tl_foot(s) - 22, s->w - 2 * TL_PAD, &UI_S, t, !strncmp(t, "SAVED", 5) ? UI_GREEN : !strncmp(t, "NOT", 3) ? UI_AMBER : UI_GREY, UI_BLACK); }
#endif
