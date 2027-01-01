/* bars_draw.c -- ExtendRR: bar numbers and bar lines in the player's waveform window. No player calls.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rows of a deck, as the player draws them: 0-13 its beat ticks (the first of a bar red, from row 0) and, down
 * to row 9, its cue flags; 14-116 the waveform. A number stands right of its bar's red tick. A line goes down
 * from it through the waveform, only where nothing is drawn, so it lies behind: black, or the 3-band waveform's glow. A number that would touch a cue flag
 * is left out; the playhead stays on top.
 */
#include <string.h>
#include "bars_draw.h"
#include "../../ui/ui.h"

enum { DECK_ROWS = 136, CENTRE = 65, GLOW = 52, TICKS = 14, WAVE_END = 117, FLAGS = 10, PLAYHEAD = 2, APART = 44, RECOUNT = 10 };
#define LINE UI_RGB(92, 104, 132)

/* What lies behind a waveform in row y of a deck: black, wave.c's glow in either colour, or grey inside a loop
 * (third_party/xz, xz_layered_column). */
static int behind(uint16_t p, int y)
{
    int v = GLOW - (y < CENTRE ? CENTRE - y : y - CENTRE);
    return !p || p == UI_RGB(0, v, 2 * v) || p == UI_RGB(v, v, v) || p == 0x3186;
}

/* A whole count now and then: the grid can be moved while the track is on the deck. */
static uint32_t bars_before(struct bars_count *c, const struct bars_deck *b, uint32_t e)
{
    if (c->beat != b->beat || c->n != b->n || ++c->age >= RECOUNT) {
        uint32_t first = 0, last = 0, total = 0, before = 0;
        for (uint32_t i = 0; i < b->n; i++) {
            if (b->beat[i] != 1) continue;
            if (!total++) first = i;
            last = i; before += i < e;
        }
        *c = (struct bars_count){ b->beat, b->n, e, before, total, last - first, 0 };
        return before;
    }
    while (c->at < e) c->bars += b->beat[c->at++] == 1;
    while (c->at > e && c->bars) c->bars -= b->beat[--c->at] == 1;     /* another grid in the same place: never below none */
    if (c->at > e) c->beat = NULL;                                     /* count anew next time */
    return c->bars;
}

static int number(uint16_t *px, int top, int x, uint32_t n, int head)
{
    char t[8];
    int w, k = 7;
    t[k] = 0;
    do { t[--k] = (char)('0' + n % 10); n /= 10; } while (n && k);
    w = ui_text_w(&UI_S, t + k);
    int x0 = x + 2, x1 = x + 5 + w;                            /* with a column free on both sides */
    if (x1 > BARS_W) return 0;
    for (int y = 0; y < FLAGS; y++) {                          /* two lit columns side by side: a cue flag, no tick */
        const uint16_t *row = px + (top + y) * BARS_W;
        for (int i = x0; i < x1; i++)
            if (row[i] && row[i - 1] && (i < head || i > head + PLAYHEAD)) return 0;
    }
    uint16_t keep[TICKS][PLAYHEAD];
    int over = head >= 0 && head + PLAYHEAD <= BARS_W && head + PLAYHEAD > x0 && head < x1;
    for (int y = 0; over && y < TICKS; y++) memcpy(keep[y], px + (top + y) * BARS_W + head, sizeof keep[y]);
    const ui_surface s = { px, BARS_W, BARS_H };
    ui_fill(&s, x0, top, x1 - x0, TICKS, UI_BLACK);
    ui_text(&s, x + 4, top + 1, &UI_S, t + k, UI_GREY, UI_BLACK);
    for (int y = 0; over && y < TICKS; y++) memcpy(px + (top + y) * BARS_W + head, keep[y], sizeof keep[y]);
    return 1;
}

int bars_draw(uint16_t *px, int deck, const struct bars_deck *b, struct bars_count *c)
{
    int top = deck * DECK_ROWS, wrote = 0;
    double z = b->zoom, end = z * ((double)b->from + BARS_W) + .5, start = b->from > 0 ? z * b->from + .5 : 0;     /* as the player rounds */
    if (end < 1 || start >= b->n) return 0;
    uint32_t e = (uint32_t)start, to = end < b->n ? (uint32_t)end : b->n, n = bars_before(c, b, e), every = 1;
    if (c->total < 2) return 0;
    double apart = c->span / (double)(c->total - 1) / z;       /* columns from bar to bar, over the whole track: steady while it scrolls */
    while (apart * every < APART && every < 64) every *= 2;    /* 1 3 5 .. or 1 5 9 .. when zoomed out */
    for (; e < to; e++) {
        if (b->beat[e] != 1) continue;
        n++;
        double at = (e + .5) / z;                              /* the first column whose entries go past e */
        int x = (int)at - (at == (int)at) - b->from;
        if (x < 0 || x >= BARS_W) continue;
        if (apart >= 8) for (int y = TICKS; y < WAVE_END; y++) { uint16_t *p = &px[(top + y) * BARS_W + x]; if (behind(*p, y)) *p = LINE; }
        if ((n - 1) % every == 0) wrote += number(px, top, x, n, b->head);
    }
    return wrote;
}
