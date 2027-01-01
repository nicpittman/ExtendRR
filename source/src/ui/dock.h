/* dock.h -- ExtendRR: the place under the two small decks, and one form for all that stands there.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The FX page, the sample pad, CATCH and the Groovebox have the rows from 290 on. Above them CDJ View and VJ View show both decks in little
 * (mods/cdjview/cdjview_top.c), the player's own screen its two waveforms: whatever is open, no deck goes out of sight.
 * From the top: whose pads they are at the left, the pages at the right, the open one underlined; the eight pads in one row, four and four, as
 * they lie on the unit; what there is to say about them; and the last line, with the way out at its right end. The FX page
 * (mods/beatx/fx_deck.c) has the same rows with its own code.
 */
#ifndef XRR_DOCK_H
#define XRR_DOCK_H
#include <string.h>
#include "ui.h"

#define DOCK_W      792                       /* divided by 8, as the display wants it; 800 would push CDJ View off the plane (display.c) */
#define DOCK_H      190
#define DOCK_X      4
#define DOCK_Y      290
#define DOCK_EDGE   8
#define DOCK_TILE   90                        /* a pad, and 8 to the next one */
#define DOCK_SIDE   384                       /* the four of one deck */
#define DOCK_TILE_Y 29
#define DOCK_FOOT   168                       /* the last line begins there */
#define DOCK_REST   UI_RGB(27, 35, 51)        /* the FX page's: a tile, one that stands out, whose pads they are */
#define DOCK_SLATE  UI_RGB(44, 61, 92)
#define DOCK_LIGHT  UI_RGB(223, 229, 238)

static inline int dock_side(int d) { return d ? DOCK_W - DOCK_EDGE - DOCK_SIDE : DOCK_EDGE; }      /* where that deck's four begin */
static inline int dock_tile(int p) { return dock_side(p > 3) + (p & 3) * (DOCK_TILE + 8); }
/* the ground and its two lines */
static inline void dock_clear(const ui_surface *s) { ui_fill(s, 0, 0, s->w, s->h, UI_BLACK); ui_fill(s, 0, 0, s->w, 1, DOCK_SLATE); ui_fill(s, 0, DOCK_FOOT - 1, s->w, 1, UI_LINE); }
/* at the top left: a title on its ground, or without one, grey; -> where the next one begins */
static inline int dock_chip(const ui_surface *s, int x, const char *t, int on, uint16_t c, uint16_t bg)
{
    int w = ui_text_w(&UI_S, t) + 14;
    if (on) { ui_block(s, x, 4, w, 19, bg, UI_BLACK); ui_text(s, x + 7, 8, &UI_S, t, c, bg); } else ui_text(s, x + 2, 8, &UI_S, t, UI_GREY, UI_BLACK);
    return x + w + 4;
}
/* at the top right: a page by its name, the open one underlined; a green mark: that one is not there, and something of it sounds. -> where it begins */
static inline int dock_page(const ui_surface *s, int right, const char *t, int open, int sounds)
{
    int x = ui_text_right(s, right, 8, &UI_S, t, open ? UI_WHITE : UI_GREY, UI_BLACK);
    if (open) ui_fill(s, x, 22, right - x, 2, UI_WHITE); else if (sounds) { ui_fill(s, x - 11, 10, 7, 7, UI_GREEN); x -= 11; }
    return x - 14;
}
/* the ground of a pad, soft corners; wait: a frame of that colour, it waits for something; 0 = none */
static inline void dock_pad(const ui_surface *s, int x, int y, int h, uint16_t bg, uint16_t wait)
{
    if (wait) { ui_block(s, x, y, DOCK_TILE, h, wait, UI_BLACK); ui_block(s, x + 2, y + 2, DOCK_TILE - 4, h - 4, bg, wait); }
    else if (bg == UI_BLACK) ui_ring(s, x, y, DOCK_TILE, h, DOCK_SLATE, UI_BLACK); else ui_block(s, x, y, DOCK_TILE, h, bg, UI_BLACK);
}
/* words in lines of w, cut between two of them, at most `most` lines; what is left over is in the last one, with dots. -> lines. s NULL: only count,
 * more than `most` = they do not fit */
static inline int dock_words(const ui_surface *s, int x, int y, int w, int step, int most, const ui_font *f, const char *t, uint16_t fg, uint16_t bg)
{
    char a[64]; int n = 0;
    while (*t && n < most) {
        size_t take = strlen(t), fits = 0;
        if (n < most - 1 && ui_text_w(f, t) > w) {
            for (size_t i = 1; i < take && i < sizeof a; i++) if (t[i] == ' ') { memcpy(a, t, i); a[i] = 0; if (ui_text_w(f, a) > w) break; fits = i; }
        }
        if (fits) { memcpy(a, t, fits); a[fits] = 0; if (s) ui_text(s, x, y, f, a, fg, bg); t += fits + 1; } else { if (!s && ui_text_w(f, t) > w) n = most; if (s) ui_text_fit(s, x, y, w, f, t, fg, bg); t += take; }
        n++; y += step;
    }
    return n;
}
#endif
