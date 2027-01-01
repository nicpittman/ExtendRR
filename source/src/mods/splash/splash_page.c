/* splash_page.c -- ExtendRR: the start animation PAGE TURN (splash_draw.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One beam of light, slanting like the cut in the R, crosses the screen from left to right, and what it has passed is something else:
 * first the name on black, then, when it comes again, the next screen. Only the band that it lights is worked out; what is before
 * and behind it stands on the plane already.
 */
#include <string.h>
#include "splash_draw.h"

typedef sp_eight eight;
#define BEHIND SPD_BEHIND
#define BEFORE SPD_BEFORE
#define EDGE  24                                 /* from what was to what is, before the beam's middle */
#define FROM  -60                                /* its middle on the last row, when it sets off and when it is through */
#define FAR   (SPD_W + (SPD_H * 700 >> 10) + BEHIND)
#define WARM  200                                /* so far before the second beam the blue letters begin to go white */
#define COLD  60                                 /* and so far from its middle a letter is all there */
static int at_row(int head, int y) { return head - ((SPD_H - 1 - y) * 700 >> 10); }
int spd_page_head(int t)
{
    return t < SPD_OPEN ? sp_lerp(FROM, FAR, sp_smooth(sp_part(t, 0, SPD_LOCK))) : sp_lerp(FROM, FAR, sp_smooth(sp_part(t, SPD_OPEN, SPD_PAGE_END)));
}
void spd_page_begin(spd *s)                      /* the beam on black, for each of the places its middle can have in the pattern of 8 x 8 */
{
    for (int d = -BEHIND; d < BEFORE; d++) {
        const int l = d < 0 ? (BEHIND + d) * (BEHIND + d) * 1024 / (BEHIND * BEHIND) : (BEFORE - 1 - d) * (BEFORE - 1 - d) * 1024 / ((BEFORE - 1) * (BEFORE - 1));
        for (int y = 0; y < 8; y++) for (int a = 0; a < 8; a++) s->page.beam[y][a][d + BEHIND] = sp_dithered(l * 1100 >> 10, l * 1700 >> 10, l * 2600 >> 10, sp_dither[y][(a + d) & 7]);
    }
}

static void span(uint32_t *m, int x0, int x1)
{
    int a = (x0 < 0 ? 0 : x0) >> 2; const int b = ((x1 > SPD_W ? SPD_W : x1) + 3) >> 2;
    while (a < b) { const int at = a & 31, n = b - a < 32 - at ? b - a : 32 - at; m[a >> 5] |= (n == 32 ? ~0u : (1u << n) - 1) << at; a += n; }
}
/* What is new: from where the beam was to where it is */
void spd_page_marks(spd *s)
{
    const spd_seen *n = s->now, *w = s->was;
    const int same = n->phase == w->phase, next = (w->phase == SPD_FOLDED && n->phase == SPD_NAMED) || (w->phase == SPD_NAMED && n->phase == SPD_OPENS);
    if (same && (n->phase == SPD_NAMED || n->head == w->head)) return;
    if (!same && !next) { memset(s->news, 0xff, sizeof s->news); for (int y = 0; y < SPD_H; y++) s->news[y][SPD_MARKS - 1] = 0xff; return; }
    const int a = w->phase == SPD_NAMED ? FROM : w->head, b = n->phase == SPD_NAMED ? FAR : n->head;
    for (int y = 0; y < SPD_H; y++) {
        const int name = n->phase == SPD_OPENS && y >= SPD_MY && y < SPD_MY + MARK_H;
        span(s->news[y], at_row(a, y) - BEHIND, at_row(b, y) + (name ? WARM + 8 : BEFORE));
    }
}
void spd_page_shows(const spd *s, int y, uint32_t *m) { span(m, 0, at_row(s->head, y) + EDGE); }      /* the next screen is there, in this row */

static eight least(eight v, uint16_t top) { const eight m = (eight)(v > top); return (m & top) | (v & ~m); }
static void lit(uint16_t *o, const uint16_t *beam, int n)      /* light on a picture: no colour gets over its top */
{
    for (; n >= 8; n -= 8, o += 8, beam += 8) {
        const eight c = *(const eight *)(const void *)o, b = *(const eight *)(const void *)beam;
        *(eight *)(void *)o = least((c >> 11) + (b >> 11), 31) << 11 | least((c >> 5 & 63) + (b >> 5 & 63), 63) << 5 | least((c & 31) + (b & 31), 31);
    }
    for (; n > 0; n--, o++, beam++) {
        const int r = (*o >> 11) + (*beam >> 11), g = (*o >> 5 & 63) + (*beam >> 5 & 63), b = (*o & 31) + (*beam & 31);
        *o = (uint16_t)((r > 31 ? 31 : r) << 11 | (g > 63 ? 63 : g) << 5 | (b > 31 ? 31 : b));
    }
}
/* The letters of a row between x0 and x1: behind the first beam, before the second. Near its middle they are white, and only partly there */
static void letters(const spd *s, int y, int at, int x0, int x1, uint16_t *o)
{
    static const eight STEP = { 0, 1, 2, 3, 4, 5, 6, 7 };
    const uint8_t *ink = s->mark[y - SPD_MY]; const eight white = (eight){ 0 } + 0xffff, blue = *(const eight *)(const void *)s->ink[y];
    const int second = s->phase == SPD_OPENS, warm = second ? WARM : BEHIND, a = x0 > SPD_MX ? (x0 - SPD_MX) / 8 : 0;
    for (int i = a; i * 8 < MARK_W && SPD_MX + i * 8 < x1; i++) {
        const uint8_t *k = ink + i * 8; uint32_t l, r; memcpy(&l, k, 4); memcpy(&r, k + 4, 4);
        if (!(l | r)) continue;
        const int x = SPD_MX + i * 8, far = second ? x - at : at - x - 7;      /* the nearest of them */
        if (far + 7 <= 0) continue;
        eight f = i * 8 < MARK_RR - 4 ? white : blue, all = (eight){ k[0], k[1], k[2], k[3], k[4], k[5], k[6], k[7] } * 547 >> 8;
        if (i == (MARK_RR - 4) / 8) for (int c = 0; c < ((MARK_RR - 4) & 7); c++) f[c] = 0xffff;
        if (far < warm) {                        /* each at its own distance; one on the other side has none */
            eight d = second ? (uint16_t)(x - at) + STEP : (uint16_t)(at - x) - STEP; d &= ~(eight)((sp_signed)d >> 15);
            f = sp_mix8(white, f, ((uint16_t)warm - least(d, (uint16_t)warm)) * (uint16_t)(32 * 1024 / warm) >> 10);
            all = all * (least(d, COLD) * 547 >> 10) >> 5;
        }
        eight *p = (eight *)(void *)(o + x); *p = sp_mix8(f, *p, all);
    }
}
/* Rows y .. y + h - 1, where m says so: a row at a time, from the first four to the last */
void spd_page_rows(const spd *s, int y, int h, uint16_t *px, uint32_t (*m)[SPD_MARKS])
{
    const int second = s->phase == SPD_OPENS;
    for (int j = 0; j < h; j++, px += SPD_W) {
        int k = 0, e = SPD_MARKS - 1; const int line = y + j, at = at_row(s->head, line);
        while (k < SPD_MARKS && !m[j][k]) k++;
        if (k == SPD_MARKS) continue;
        while (!m[j][e]) e--;
        const int x0 = (k * 32 + __builtin_ctz(m[j][k])) * 4, x1 = (e * 32 + 32 - __builtin_clz(m[j][e])) * 4;
        const uint16_t *pic = (second ? s->to : s->from) + line * SPD_W;
        const int mid = sp_in(at, x0, x1), past = sp_in(at + EDGE, x0, x1), b0 = sp_in(at - BEHIND, x0, x1), b1 = sp_in(at + BEFORE, x0, x1);
        const uint16_t *beam = s->page.beam[line & 7][at & 7] + BEHIND - at;      /* beam[x]: its light at x */
        if (second) {                            /* the next screen, then black */
            if (past > x0) memcpy(px + x0, pic + x0, (size_t)(past - x0) * 2);
            for (int x = mid; x < past; x++) px[x] = sp_mix(px[x], 0, (unsigned)(EDGE - (x - at)) * 32 / EDGE);
            if (past > b0) lit(px + b0, beam + b0, past - b0);
            if (b1 > past) memcpy(px + past, beam + past, (size_t)(b1 - past) * 2);
            if (x1 > (b1 > past ? b1 : past)) memset(px + (b1 > past ? b1 : past), 0, (size_t)(x1 - (b1 > past ? b1 : past)) * 2);
        } else {                                 /* black, then what the screen showed */
            if (b0 > x0) memset(px + x0, 0, (size_t)(b0 - x0) * 2);
            if (mid > b0) memcpy(px + b0, beam + b0, (size_t)(mid - b0) * 2);
            if (x1 > mid) memcpy(px + mid, pic + mid, (size_t)(x1 - mid) * 2);
            for (int x = mid; x < past; x++) px[x] = sp_mix(px[x], 0, (unsigned)(x - at) * 32 / EDGE);
            if (b1 > mid) lit(px + mid, beam + mid, b1 - mid);
        }
        if (line >= SPD_MY && line < SPD_MY + MARK_H) letters(s, line, at, x0, x1, px);
    }
}
