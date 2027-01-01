/* host_bars_test.c -- ExtendRR: bar numbers on the player's waveforms (src/mods/bars/bars_draw.c), with checkers.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * player() draws a deck's ticks, waveform and playhead the way ui_PLAYMODE_Set does, column by column. Then every number
 * and line of ours must be at one of its red ticks, whatever the position, zoom, playhead or grid.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/bars/bars_draw.c"

static int pass, fails;
static void check(int ok, const char *what) { printf("%s %s\n", ok ? "PASS" : "FAIL", what); if (ok) pass++; else fails++; }
static uint32_t g_rng = 7;
static uint32_t rnd(uint32_t n) { g_rng = g_rng * 1664525u + 1013904223u; return (g_rng >> 8) % n; }

#define RED 0xf800
#define TICK 0xce59
#define WAVE 0x1b9d
static int col_of[2][BARS_W];                    /* the bar whose red tick is in this column, 0 = none */
static void player(uint16_t *px, int d, const struct bars_deck *b, int waves)
{
    int top = d * 136;
    memset(col_of[d], 0, sizeof col_of[d]);
    uint32_t bar = 0, seen = 0;
    for (int x = 0; x < BARS_W; x++) {
        int64_t i = (int64_t)x + b->from;
        if (i < 0) continue;
        uint32_t e = (uint32_t)((double)(b->zoom * (float)i) + .5), end = (uint32_t)((double)(b->zoom * (float)(i + 1)) + .5);
        int beat = 0, one = 0;
        for (; seen < e && seen < b->n; seen++) bar += b->beat[seen] == 1;
        for (; e < end && e < b->n; e++) if (b->beat[e]) { beat = b->beat[e]; one |= beat == 1; }
        if (one) { uint32_t n = bar; for (uint32_t k = seen; k < end && k < b->n; k++) n += b->beat[k] == 1; col_of[d][x] = (int)n; }
        for (int y = beat == 1 ? 0 : 4; beat && y < 14; y++) px[(top + y) * BARS_W + x] = beat == 1 ? RED : TICK;
        for (int y = 14; waves > 1 && y < 117; y++) { int v = 52 - abs(y - 65); px[(top + y) * BARS_W + x] = waves == 2 ? UI_RGB(0, v, 2 * v) : UI_RGB(v, v, v); }
        for (int y = 65 - (int)(i % 40); waves && y < 65 + (int)(i % 40); y++) px[(top + y) * BARS_W + x] = WAVE;
    }
    for (int y = 0; y < 132; y++) for (int x = b->head; x < b->head + 2; x++) px[(top + y) * BARS_W + x] = 0xffff;
}
static uint8_t *grid(uint32_t n, double every, double first, int lead)       /* exactly n bytes, so a read past them is caught */
{
    uint8_t *g = calloc(n, 1);
    int k = lead;
    for (double at = first; at < n; at += every, k++) g[(uint32_t)at] = (uint8_t)(k % 4 + 1);
    return g;
}
static uint16_t *g_px, *g_was;
static void clear(void) { memset(g_px, 0, BARS_W * BARS_H * 2); }

int main(void)
{
    static const float ZOOM[] = { .5f, 1, 1.5f, 2, 3, 4, 6, 8 };
    g_px = malloc(BARS_W * BARS_H * 2); g_was = malloc(BARS_W * BARS_H * 2);
    int lines = 1, only = 1, right = 1, line_top = 1, many = 0;
    for (int round = 0; round < 3000; round++) {
        struct bars_deck b[2]; struct bars_count c[2]; uint8_t *g[2];
        memset(c, 0, sizeof c); clear();
        for (int d = 0; d < 2; d++) {
            b[d].n = 3000 + rnd(60000);
            b[d].beat = g[d] = grid(b[d].n, 40 + rnd(110) + rnd(100) / 100.0, rnd(400), (int)rnd(4));
            b[d].zoom = ZOOM[rnd(8)]; b[d].head = rnd(2) ? 268 : 64 + (int)rnd(204);
            b[d].from = (int32_t)rnd((uint32_t)(b[d].n / b[d].zoom) + 400) - (rnd(3) ? b[d].head : 900);
            player(g_px, d, &b[d], 1 + round % 3);                     /* on black, and on the 3-band waveform's glow, blue or grey */
        }
        memcpy(g_was, g_px, BARS_W * BARS_H * 2);
        for (int d = 0; d < 2; d++) {
            int wrote = bars_draw(g_px, d, &b[d], &c[d]), found = 0;
            many += wrote;
            for (int x = 0; x < BARS_W; x++) {
                int n = col_of[d][x], top = d * 136, lit = 0, dark = 0;
                for (int y = 14; y < 117; y++) {
                    uint16_t was = g_was[(top + y) * BARS_W + x], is = g_px[(top + y) * BARS_W + x];
                    if (is != was && (was == WAVE || was == 0xffff)) line_top = 0;
                    lit += is != was; dark += is == was && was != WAVE && was != 0xffff;
                }
                if (c[d].total > 1 && (n ? dark : lit)) { lines = 0; if (fails++ < 3) printf("INFO round %d deck %d x %d bar %d lit %d dark %d zoom %g from %d\n", round, d, x, n, lit, dark, b[d].zoom, (int)b[d].from); fails--; }
                if (!n || x + 8 > BARS_W) continue;
                char t[8]; static uint16_t want[14 * 60]; ui_surface s = { want, 60, 14 };
                snprintf(t, sizeof t, "%d", n); memset(want, 0, sizeof want); ui_text(&s, 2, 1, &UI_S, t, UI_GREY, UI_BLACK);
                int w = ui_text_w(&UI_S, t), same = x + 5 + w <= BARS_W;
                for (int y = 0; same && y < 14; y++) for (int i = 0; i < w + 3; i++) {
                    int at = x + 2 + i;
                    if (at >= b[d].head && at < b[d].head + 2) { if (g_px[(top + y) * BARS_W + at] != 0xffff) only = 0; continue; }
                    if (g_px[(top + y) * BARS_W + at] != want[y * 60 + i]) same = 0;
                }
                found += same;
            }
            if (found < wrote) { right = 0; }
            for (int y = 0; y < BARS_H; y++) {                             /* the other deck and the rows below stay */
                int mine = y >= d * 136 && y < d * 136 + 117;
                if (!mine && memcmp(g_px + y * BARS_W, g_was + y * BARS_W, BARS_W * 2)) only = 0;
            }
            memcpy(g_was, g_px, BARS_W * BARS_H * 2);
        }
        for (int d = 0; d < 2; d++) free(g[d]);
    }
    check(lines, "3000 pictures: a line at every red tick and nowhere else");
    check(line_top, "the lines lie behind the waveform");
    check(right && many > 8000, "every number is its bar's, at its red tick");
    check(only, "the playhead stays on top; nothing outside the deck's own rows");

    /* a playing deck: counted from frame to frame = counted from the start; a jump and another grid too */
    struct bars_count run = { 0 }; int steady = 1, cached = 1;
    uint8_t *g = grid(60000, 75, 30, 0), *h = grid(60000, 75, 30, 2);
    struct bars_deck b = { g, 60000, 2, -268, 268 };
    for (int f = 0; f < 3000; f++) {
        struct bars_count fresh = { 0 };
        if (f == 1500) b.from = 200;
        if (f == 2000) b.beat = h;
        clear(); player(g_px, 0, &b, 0); memcpy(g_was, g_px, BARS_W * BARS_H * 2);
        bars_draw(g_px, 0, &b, &run); bars_draw(g_was, 0, &b, &fresh);
        if (memcmp(g_px, g_was, BARS_W * BARS_H * 2)) cached = 0;
        b.from += rnd(9);
    }
    check(cached, "while it plays, after a jump and with another grid: the same as counted anew");
    /* 1 3 5 .. or 1 5 9 .. when zoomed out, and always the same bars */
    for (int z = 0; z < 8; z++) for (int f = 0; f < 60; f++) {
        struct bars_count fresh = { 0 };
        b = (struct bars_deck){ g, 60000, ZOOM[z], 100 + f, 268 }; clear(); player(g_px, 0, &b, 0);
        int n = bars_draw(g_px, 0, &b, &fresh);
        if (n > BARS_W / 44 + 1 || (!n && ZOOM[z] >= 1)) steady = 0;       /* closer than 1 a bar is wider than the window */
    }
    check(steady, "zoomed out it leaves numbers out, so they never crowd");
    /* a cue flag beside the tick: the number gives way */
    b = (struct bars_deck){ g, 60000, 1, 30, 268 }; struct bars_count one = { 0 }, two = { 0 };
    clear(); player(g_px, 0, &b, 0); int before = bars_draw(g_px, 0, &b, &one);
    clear(); player(g_px, 0, &b, 0); int x = 0; while (!col_of[0][x]) x++;
    for (int y = 0; y < 10; y++) for (int i = -5; i < 6; i++) g_px[y * BARS_W + x + 8 + i] = 0x07e0;
    memcpy(g_was, g_px, BARS_W * BARS_H * 2); int after = bars_draw(g_px, 0, &b, &two);
    check(before == after + 1 && !memcmp(g_px + x + 2, g_was + x + 2, 24), "a cue flag keeps its place: that number is left out");
    /* nothing to draw */
    uint8_t *flat = calloc(500, 1); struct bars_count z = { 0 };
    clear(); memcpy(g_was, g_px, BARS_W * BARS_H * 2);
    b = (struct bars_deck){ flat, 500, 1, -100, 268 }; int nothing = bars_draw(g_px, 1, &b, &z);
    b.from = 900; nothing += bars_draw(g_px, 1, &b, &z); b.from = -2000; nothing += bars_draw(g_px, 1, &b, &z);
    check(!nothing && !memcmp(g_px, g_was, BARS_W * BARS_H * 2), "no grid, past the end or long before the start: untouched");
    free(flat); free(g); free(h); free(g_px); free(g_was);
    printf("RESULT %s (%d passed, %d failed)\n", fails ? "FAIL" : "ALL_PASS", pass, fails);
    return fails != 0;
}
