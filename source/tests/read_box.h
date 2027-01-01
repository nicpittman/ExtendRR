/* read_box.h -- ExtendRR bench: reads the line "5 of 6 . 3:20 left" (src/mods/tests/left.h) off a picture of the screen, letter by
 * letter with the font's own ink. So a test sees what the DJ sees, not what the code meant to show.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_READ_BOX_H
#define XRR_READ_BOX_H
#include "../src/ui/ui.h"
#include <stdio.h>
#include <string.h>

struct rb_pic { const uint16_t *px; int w, h; };
/* letter g with its top at y, its left at x, exactly in white or grey on black: its ink, 0 = it is not that letter */
static int rb_letter(const struct rb_pic *p, int x, int y, int g)
{
    static uint16_t ramp[2][16]; static const uint16_t FG[2] = { UI_WHITE, UI_GREY };
    if (!ramp[0][15]) for (int c = 0; c < 2; c++) for (int n = 0; n < 16; n++) ramp[c][n] = (uint16_t)((((FG[c] >> 11) * n + 7) / 15) << 11 | (((FG[c] >> 5 & 63) * n + 7) / 15) << 5 | ((FG[c] & 31) * n + 7) / 15);
    const int8_t *b = UI_S.box[g]; const uint8_t *ink = UI_S.ink + UI_S.at[g]; int stride = (b[2] + 1) / 2, x0 = x + b[0], y0 = y + b[1];
    if (x0 < 0 || y0 < 0 || x0 + b[2] > p->w || y0 + b[3] > p->h) return 0;
    for (int c = 0; c < 2; c++) {
        int n = 0, same = 1;
        for (int j = 0; j < b[3] && same; j++) for (int i = 0; i < b[2] && same; i++) {
            unsigned v = ink[j * stride + i / 2]; v = i & 1 ? v & 15 : v >> 4;
            same = p->px[(y0 + j) * p->w + x0 + i] == ramp[c][v]; n += v > 0;
        }
        if (same && n) return n;
    }
    return 0;
}
static int rb_word(const struct rb_pic *p, int x, int y, const char *t) { for (; *t; t++) { int g = *t - 32; if (g && !rb_letter(p, x, y, g)) return 0; x += UI_S.w[g] + UI_S.gap; } return 1; }
static int rb_wide(const char *t) { int w = 0; for (; *t; t++) w += UI_S.w[*t - 32] + UI_S.gap; return w - UI_S.gap; }
static int rb_there(const struct rb_pic *p, const char *t) { for (int y = 0; y + 15 < p->h; y++) for (int x = 0; x + 24 < p->w; x++) if (rb_word(p, x, y, t)) return 1; return 0; }
/* what stands at that height from x to end; the dot of left.h is '.' */
static void rb_read(const struct rb_pic *p, int x, int end, int y, char *o, size_t cap)
{
    size_t n = 0; int last = x;
    while (x < end && n + 2 < cap) {
        int best = -1, most = 0, dot = 1;
        for (int g = 1; g < 95; g++) { int k = rb_letter(p, x, y, g); if (k > most) { most = k; best = g; } }
        for (int j = 0; j < 3 && x + 4 < p->w; j++) { for (int i = 0; i < 3; i++) dot &= p->px[(y + UI_S.cap / 2 - 1 + j) * p->w + x + i] == UI_GREY; dot &= !p->px[(y + UI_S.cap / 2 - 1 + j) * p->w + x + 3]; }
        if (dot && most <= 9) best = '.' - 32;
        if (best < 0) { x++; continue; }
        if (x - last > 2 && n && o[n - 1] != ' ') o[n++] = ' ';
        o[n++] = (char)(best + 32); x += dot && most <= 9 ? 3 : UI_S.w[best] + UI_S.gap; last = x;
    }
    o[n] = 0;
}
struct rb_left { int at, of, s, waits, x, y; char text[80]; };      /* at, of 0: it says none; s -1: no time */
/* 1 = the line is on the picture. x, y: where it ends, and its height */
static int rb_left(const struct rb_pic *p, struct rb_left *o)
{
    memset(o, 0, sizeof *o); o->s = -1;
    for (int y = 0; y + 15 < p->h; y++) for (int x = 0; x + 24 < p->w; x++) {
        int w = 0, m, s; char *t;
        if (!rb_word(p, x, y, "left") && !(w = rb_word(p, x, y, "it waits "))) continue;
        o->waits = w; o->y = y;
        rb_read(p, x > 150 ? x - 150 : 0, x + (w ? 110 : 26) < p->w ? x + (w ? 110 : 26) : p->w, y, o->text, sizeof o->text);
        t = strstr(o->text, w ? "it waits " : "left"); if (!t) return 0;
        if (w) { char *e = t + 9; while (*e == ':' || (*e >= '0' && *e <= '9')) e++; *e = 0; }      /* the frame beside it is no letter */
        o->x = x + rb_wide(t);
        char *c = strchr(o->text, 0);            /* the last ':' that belongs to it */
        if (!w) c = t;
        while (c > o->text && *c != ':') c--;
        if (*c != ':') return 0;
        for (m = 0, s = 0; c > o->text && c[-1] >= '0' && c[-1] <= '9'; c--) { }
        if (sscanf(c, "%d:%d", &m, &s) == 2) o->s = m * 60 + s;
        if ((t = strstr(o->text, " of "))) { char *f = t; while (f > o->text && f[-1] >= '0' && f[-1] <= '9') f--; if (sscanf(f, "%d of %d", &o->at, &o->of) != 2) o->at = o->of = 0; }
        return 1;
    }
    return 0;
}
#endif
