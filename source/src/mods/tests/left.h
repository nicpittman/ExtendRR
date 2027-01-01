/* left.h -- ExtendRR: how far a test is and how long it still takes, the same words at the same place in every test's box.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * "5 of 6 . 3:20 left" at the right end of the box's title, or of its one line. The clock is honest: it stands while the test waits, what
 * the songs still need counts (songs.h so_left_s), and a step that is done again counts again. Where a hand sets the pace there is no
 * end to count to: "12 of 40 . it waits 0:45", for the key it asks for.
 */
#ifndef XRR_TS_LEFT_H
#define XRR_TS_LEFT_H
#include "../../ui/ui.h"
#include <stdio.h>
#include <string.h>

#define TS_DOT '\267'                            /* no letter of our fonts: drawn here */
/* of 0: no "n of m". s < 0: no time. waits: so long it waits, not so long it takes */
static inline void ts_left(char *o, size_t cap, int at, int of, int s, int waits)
{
    char n[28] = "", t[28] = "";
    if (of > 0) snprintf(n, sizeof n, "%d of %d", at, of);
    if (s == 0) s = 1;                           /* it still runs */
    if (s > 0) snprintf(t, sizeof t, waits ? "it waits %d:%02d" : "%d:%02d left", s / 60 % 1000, s % 60);
    snprintf(o, cap, "%s%s%s", n, n[0] && t[0] ? "\267" : "", t);
}
static inline int ts_left_w(const char *t)
{
    const char *dot = strchr(t, TS_DOT); char n[28];
    if (!dot) return ui_text_w(&UI_S, t);
    snprintf(n, sizeof n, "%.*s", (int)(dot - t), t);
    return ui_text_w(&UI_S, n) + 15 + ui_text_w(&UI_S, dot + 1);
}
/* Ends at right; returns where it begins */
static inline int ts_left_draw(const ui_surface *s, int right, int y, const char *t)
{
    const char *dot = strchr(t, TS_DOT); char n[28]; int x = right - ts_left_w(t);
    if (!dot) { ui_text(s, x, y, &UI_S, t, UI_WHITE, UI_BLACK); return x; }
    snprintf(n, sizeof n, "%.*s", (int)(dot - t), t);
    int at = ui_text(s, x, y, &UI_S, n, UI_GREY, UI_BLACK);
    ui_fill(s, at + 6, y + UI_S.cap / 2 - 1, 3, 3, UI_GREY);
    ui_text(s, right - ui_text_w(&UI_S, dot + 1), y, &UI_S, dot + 1, UI_WHITE, UI_BLACK);
    return x;
}
/* The small form of every test's box: one line at the top of the screen, of one width, so that its right end is the same everywhere: the
 * time, PUSH, and BACK, which stops the test there too (BUTTON-RULES 1 and 8). Returns where the words before it have to end */
#define TS_LINE_W 660
#define TS_LINE_H 24
static inline int ts_line_end(const ui_surface *s, int y, const char *left, const char *push, const char *back)
{
    int r = TS_LINE_W - 8;
    if (back[0]) { r -= ui_hint_w(0, "BACK", back); ui_hint(s, r, y, 0, "BACK", back, UI_GREY); r -= 12; }
    if (push[0]) { r -= ui_hint_w(UI_I_PUSH, NULL, push); ui_hint(s, r, y, UI_I_PUSH, NULL, push, UI_GREY); r -= 12; }
    if (left[0]) r = ts_left_draw(s, r, y, left) - 12;
    return r;
}
#endif
