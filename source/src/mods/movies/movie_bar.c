/* movie_bar.c -- ExtendRR: the bar along the bottom of a film (movie_bar.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * White, greys and the dark slate of the player's own screens, no colour. On the left what the film does and the time, on the right how long
 * it is, between them the line of the whole film: what is over is light, the needle is where it is, the small triangle under it is the cue
 * point. The last line says whose PLAY, CUE and wheels are, for the hands have to know that before they press: a deck's tile is light when they
 * are the film's, and only an outline when the deck has a song: then they are the film's with SHIFT.
 *
 * Pure: it draws on the finished picture, on the view's thread. 84 rows are darkened, about a sixth of the screen, and only while it shows.
 */
#include <stdio.h>
#include <string.h>
#include "movie_bar.h"
#include "../clip/clip_file.h"
#include "../../ask/visual_draw.h"
#include "../visual/vis_text.h"

#define TOP   (VIS_H - MB_H)
#define SIDE  24                           /* free on both sides */
#define MID   (TOP + 30)                   /* the middle of the upper line */
#define FOOT  (TOP + 58)                   /* the last line's first row */
#define WHITE RGB(255, 255, 255)
#define GREY  RGB(176, 184, 192)           /* UI_GREY of ui/theme.h */
#define DIM   RGB(116, 124, 136)           /* UI_DIM */
#define SLATE RGB(16, 18, 22)

static uint16_t in565(px_t c) { return (uint16_t)((c >> 8 & 0xf800u) | (c >> 5 & 0x7e0u) | (c >> 3 & 0x1fu)); }
static void box(uint16_t *px, int x0, int y0, int x1, int y1, px_t c, int part)      /* part 0 .. 256: how much of c, the rest is what is there */
{
    uint32_t in = in565(c), f = (uint32_t)part >> 3; in = (in | in << 16) & 0x07e0f81fu;
    for (int y = imax(y0, 0); y < imin(y1, VIS_H); y++) for (uint16_t *q = px + y * VIS_W + imax(x0, 0), *end = px + y * VIS_W + imin(x1, VIS_W); q < end; q++) {
        uint32_t a = (*q | (uint32_t)*q << 16) & 0x07e0f81fu;
        a = (a * (32 - f) + in * f) >> 5 & 0x07e0f81fu; *q = (uint16_t)(a | a >> 16);
    }
}
static void arrow(uint16_t *px, int x, int way, int part)     /* 11 wide, 20 high, its middle is MID */
{
    for (int i = 0; i < 11; i++) { int half = way > 0 ? 10 - i * 10 / 11 : 1 + i * 10 / 11; box(px, x + i, MID - half, x + i + 1, MID + half, WHITE, part); }
}
static void sign(uint16_t *px, int state, int part)           /* what it does, 22 wide */
{
    if (state == MB_STANDS) { box(px, SIDE + 2, MID - 10, SIDE + 8, MID + 10, WHITE, part); box(px, SIDE + 13, MID - 10, SIDE + 19, MID + 10, WHITE, part); }
    else if (state == MB_PLAYS) for (int i = 0; i < 18; i++) { int half = 10 - i * 10 / 18; box(px, SIDE + 2 + i, MID - half, SIDE + 3 + i, MID + half, WHITE, part); }
    else { int way = state == MB_BACK ? -1 : 1; arrow(px, SIDE, way, part); arrow(px, SIDE + 11, way, part); }
}
void movie_clock(char *o, size_t n, uint32_t s, int hours)
{
    if (hours || s >= 3600) snprintf(o, n, "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
    else snprintf(o, n, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
}
void movie_bar_words(const struct movie_bar *b, char *decks, char *keys, size_t n)
{
    char t[16]; movie_clock(t, sizeof t, b->cue / CLIP_RATE, b->whole / CLIP_RATE >= 3600);
    if (b->state == MB_LOADS) decks[0] = 0;
    else if (b->set) snprintf(decks, n, "Cue point set: %s", t);
    else snprintf(decks, n, "%s", !b->song[0] && !b->song[1] ? "[1][2]" : b->song[0] && b->song[1] ? "SHIFT + (1)(2)" : b->song[0] ? "[2]  SHIFT + (1)" : "[1]  SHIFT + (2)");
    if (b->state != MB_LOADS && !b->set) snprintf(decks + strlen(decks), n - strlen(decks), "  WHEEL, PLAY, CUE");
    snprintf(keys, n, "%sBACK: end the film", b->state == MB_LOADS ? "" : b->stands ? "TURN: 10 s   PUSH: play   " : "TURN: 10 s   PUSH: pause   ");
}
/* The words with their decks' tiles: [1] = light, its controls are the film's; (1) = only its outline: the song's, with SHIFT the film's */
static void tiled(uint16_t *px, int x, const char *t, px_t ink, int part)
{
    while (*t) {
        char w[64]; int n = 0;
        if ((*t == '[' || *t == '(') && t[1] && t[2]) {
            int on = *t == '['; w[0] = t[1]; w[1] = 0; t += 3;
            box(px, x, FOOT - 3, x + 20, FOOT + 17, GREY, part); if (!on) box(px, x + 1, FOOT - 2, x + 19, FOOT + 16, SLATE, part);
            vis_write(px, x + (20 - vis_text_w(w, 2)) / 2, FOOT, w, 2, on ? SLATE : GREY, (unsigned)part); x += 24;
            continue;
        }
        while (*t && *t != '[' && *t != '(' && n < (int)sizeof w - 1) w[n++] = *t++;
        w[n] = 0; vis_write(px, x, FOOT, w, 2, ink, (unsigned)part); x += vis_text_w(w, 2);
    }
}
void movie_bar_draw(uint16_t *px, const struct movie_bar *b)
{
    int part = iclamp(b->light, 0, 256), hours = b->whole / CLIP_RATE >= 3600; char at[16], all[16], decks[96], keys[96];
    if (!part) return;
    box(px, 0, TOP, VIS_W, VIS_H, SLATE, part * 27 / 32); box(px, 0, TOP, VIS_W, TOP + 1, DIM, part / 2);
    movie_bar_words(b, decks, keys, sizeof decks);
    tiled(px, SIDE, decks, b->set ? WHITE : GREY, part);
    vis_write(px, VIS_W - SIDE - vis_text_w(keys, 2), FOOT, keys, 2, GREY, (unsigned)part);
    if (!b->whole) { vis_write(px, SIDE, MID - 10, "LOADING", 3, WHITE, (unsigned)part); return; }
    sign(px, b->state, part);
    movie_clock(at, sizeof at, b->at / CLIP_RATE, hours); movie_clock(all, sizeof all, b->whole / CLIP_RATE, hours);
    int left = SIDE + 36, wide = vis_text_w(hours ? "0:00:00" : "00:00", 4), right = VIS_W - SIDE - vis_text_w(all, 3);
    vis_write(px, left, MID - 14, at, 4, WHITE, (unsigned)part); vis_write(px, right, MID - 10, all, 3, GREY, (unsigned)part);
    int x0 = left + wide + 22, x1 = right - 22, w = x1 - x0, x = x0 + (int)((uint64_t)imin((int)b->at, (int)b->whole) * (unsigned)w / b->whole), c = x0 + (int)((uint64_t)b->cue * (unsigned)w / b->whole);
    box(px, x0, MID - 3, x1, MID + 3, DIM, part / 2); box(px, x0, MID - 3, x, MID + 3, GREY, part);
    box(px, x - 3, MID - 13, x + 4, MID + 9, SLATE, part); box(px, x - 1, MID - 12, x + 2, MID + 8, WHITE, part);
    for (int i = 0; i < 7; i++) box(px, c - i, MID + 11 + i, c + i + 1, MID + 12 + i, b->set ? WHITE : GREY, part);
}
