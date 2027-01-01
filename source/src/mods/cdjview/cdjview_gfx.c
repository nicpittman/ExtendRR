/* cdjview_gfx.c -- ExtendRR: CDJ View, rectangles, marks and text.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Text at CDJ View's sizes, in Inter (cdjview_inter.c, made by tools/gen_cdj_inter.py), mixed with what is there.
 *
 * The font has ASCII; the Latin-1 letters become their base letter. cv_fit() also
 * folds Latin Extended-A (ā č ł ő š ž ...), typographic quotes, dashes and spaces, full-width ASCII
 * and combining accents (names written on a Mac). Anything else (Cyrillic, Greek, CJK, emoji) has no
 * glyph: each run of it becomes one mark of three dots, never a row of '?'.
 */
#include "cdjview_int.h"
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#endif

#ifdef CDJV_GUARD
void (*cv_saw)(const struct cv *v, int x, int y, int w, int h, const char *t);        /* a test looks on: each text and its box, or, with t NULL, an area that is filled */
#define SAW(x, y, w, h, t) do { if (cv_saw) cv_saw(v, x, y, w, h, t); } while (0)
#else
#define SAW(x, y, w, h, t) ((void)0)
#endif

/* n points of one colour, two at a time where it goes: a third of the instructions, and all layouts are full of these */
typedef uint32_t __attribute__((may_alias)) pair;
static void run(uint16_t *p, int n, uint16_t c)
{
    const uint32_t two = c | (uint32_t)c << 16;
    if (n > 0 && (uintptr_t)p & 2) { *p++ = c; n--; }
    for (; n >= 8; n -= 8, p += 8) { pair *q = (pair *)(void *)p; q[0] = two; q[1] = two; q[2] = two; q[3] = two; }
    while (n-- > 0) *p++ = c;
}

void cv_rect(struct cv *v, int x, int y, int w, int h, uint16_t c)
{
    int x1 = x + w, y1 = y + h;
    if (x < v->x0) x = v->x0;
    if (y < v->y0) y = v->y0;
    if (x1 > v->x1) x1 = v->x1;
    if (y1 > v->y1) y1 = v->y1;
    if (x >= x1 || y >= y1) return;
    SAW(x, y, x1 - x, y1 - y, NULL);
    v->n += (uint32_t)((x1 - x) * (y1 - y));
    for (; y < y1; y++) run(v->px + y * CDJV_W + x, x1 - x, c);
}

void cv_behind(struct cv *v, int x, int y, int w, int h, uint16_t c)
{
    for (int j = y < v->y0 ? v->y0 : y; j < y + h && j < v->y1; j++)
        for (int i = x < v->x0 ? v->x0 : x; i < x + w && i < v->x1; i++)
            if (v->px[j * CDJV_W + i] == T_LANE) { v->px[j * CDJV_W + i] = c; v->n++; }
}

void cv_chosen(struct cv *v, int x, int y, int w, int h) { const int small = h < 60; for (int i = small ? 1 : 2; i < (small ? 3 : 5); i++) cv_frame(v, x + i, y + i, w - 2 * i, h - 2 * i, T_INK); }
void cv_frame(struct cv *v, int x, int y, int w, int h, uint16_t c)
{
    cv_rect(v, x, y, w, 2, c); cv_rect(v, x, y + h - 2, w, 2, c);
    cv_rect(v, x, y + 2, 2, h - 4, c); cv_rect(v, x + w - 2, y + 2, 2, h - 4, c);
}

void cv_tri(struct cv *v, int x, int y, int half, int h, int dir, uint16_t c)
{
    for (int j = 0; j < h; j++) { int k = j * half / h; cv_rect(v, x - k, y + dir * j, 2 * k + 2, 1, c); }
}

uint16_t cv_mix(uint16_t a, uint16_t b, unsigned f)
{
    unsigned g = 256 - f;
    return (uint16_t)(((((a >> 11) & 31) * g + ((b >> 11) & 31) * f) >> 8) << 11 |
                      ((((a >> 5) & 63) * g + ((b >> 5) & 63) * f) >> 8) << 5 | (((a & 31) * g + (b & 31) * f) >> 8));
}

/* a = a and f / 32 of b, n points; b lies one point or one row beside a and is still as it was: back = from the last one on. Twelve instructions for a point; with NEON
 * the same numbers, eight at a time */
static uint32_t apart(uint16_t c) { return (c | (uint32_t)c << 16) & 0x07e0f81fu; }
static uint16_t part_of(uint16_t a, uint16_t b, unsigned f) { uint32_t m = (apart(a) * (32 - f) + apart(b) * f + 0x02008010u) >> 5 & 0x07e0f81fu; return (uint16_t)(m | m >> 16); }
static void mix_run(uint16_t *a, const uint16_t *b, int n, unsigned f, int back)
{
    int i = 0;
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    const uint16x8_t low = vdupq_n_u16(31), mid = vdupq_n_u16(63); const uint16_t g = (uint16_t)(32 - f), h = (uint16_t)f;
    for (; n - i >= 8; i += 8) {
        uint16_t *p = a + (back ? n - i - 8 : i); const uint16x8_t s = vld1q_u16(p), t = vld1q_u16(b + (p - a));
        const uint16x8_t r = vrshrq_n_u16(vmlaq_n_u16(vmulq_n_u16(vshrq_n_u16(s, 11), g), vshrq_n_u16(t, 11), h), 5);
        const uint16x8_t e = vrshrq_n_u16(vmlaq_n_u16(vmulq_n_u16(vandq_u16(vshrq_n_u16(s, 5), mid), g), vandq_u16(vshrq_n_u16(t, 5), mid), h), 5);
        const uint16x8_t l = vrshrq_n_u16(vmlaq_n_u16(vmulq_n_u16(vandq_u16(s, low), g), vandq_u16(t, low), h), 5);
        vst1q_u16(p, vsliq_n_u16(vsliq_n_u16(l, e, 5), r, 11));
    }
#endif
    for (; i < n; i++) { const int q = back ? n - 1 - i : i; if (a[q] != b[q]) a[q] = part_of(a[q], b[q], f); }
}
void cv_slide(struct cv *v, int x, int y, int w, int h, int by, int up)
{
    int x1 = x + w, y1 = y + h; const unsigned f = (unsigned)(by < 0 ? -by : by);
    if (x < v->x0) x = v->x0;
    if (y < v->y0) y = v->y0;
    if (x1 > v->x1) x1 = v->x1;
    if (y1 > v->y1) y1 = v->y1;
    if (!f || f > 32 || x >= x1 || y >= y1) return;
    w = x1 - x; h = y1 - y; v->n += (uint32_t)(w * h);
    uint16_t *p = v->px + y * CDJV_W + x;
    if (!up) { for (; h; h--, p += CDJV_W) if (by > 0) mix_run(p, p + 1, w - 1, f, 0); else mix_run(p + 1, p, w - 1, f, 1); return; }
    for (int i = 1; i < h; i++) if (by > 0) mix_run(p + (h - i) * CDJV_W, p + (h - i - 1) * CDJV_W, w, f, 0); else mix_run(p + (i - 1) * CDJV_W, p + i * CDJV_W, w, f, 0);
}

/* ------------------------------- glyphs ----------------------------------- */
#define DOTS 127                           /* the font's three dots */
/* place in the font, -1 = not in it (the number sizes have no letters) */
static int glyph_at(const struct cv_font *f, unsigned ch)
{
    if (ch == (unsigned)CV_GAP) ch = DOTS;
    return ch >= f->first && ch <= f->last ? (int)ch - f->first : -1;
}
static void glyph(struct cv *v, int x, int y, const struct cv_font *f, int g, uint16_t c)
{
    int w = f->box[g][2], h = f->box[g][3], stride = (w + 1) / 2;
    const uint8_t *row = f->px + f->at[g];
    x += f->box[g][0]; y += f->box[g][1];
    for (int j = 0; j < h; j++, row += stride) {
        if (y + j < v->y0 || y + j >= v->y1) continue;
        uint16_t *p = v->px + (y + j) * CDJV_W + x;
        for (int i = 0; i < w; i++) {
            unsigned a = (row[i / 2] >> (4 - i % 2 * 4) & 15) * 17u;
            if (!a || x + i < v->x0 || x + i >= v->x1) continue;
            p[i] = a == 255 ? c : cv_mix(p[i], c, a); v->n++;
        }
    }
}

static int adv(const struct cv_font *f, unsigned ch) { int g = glyph_at(f, ch); return g < 0 ? 0 : f->w[g] + f->gap; }

int cv_text(struct cv *v, int x, int y, const char *t, int font, uint16_t c)
{
    const struct cv_font *f = &cv_inter[font];
    SAW(x, y, cv_text_w(t, font), f->cap, t);
    for (; *t; t++) {
        int g = glyph_at(f, (unsigned char)*t);
        if (g >= 0) glyph(v, x, y, f, g, c);
        x += adv(f, (unsigned char)*t);
    }
    return x;
}
int cv_text_w(const char *t, int font)
{
    const struct cv_font *f = &cv_inter[font];
    int n = 0;
    for (; *t; t++) n += adv(f, (unsigned char)*t);
    return n ? n - f->gap : 0;
}
int cv_text_h(int font) { return cv_inter[font].cap; }
void cv_text_mid(struct cv *v, int x, int y, int w, int h, const char *t, int font, uint16_t c)
{
    cv_text(v, x + (w - cv_text_w(t, font) + 1) / 2, y + (h - cv_text_h(font)) / 2, t, font, c);
}

int cv_chip(struct cv *v, int x, int y, int h, const char *t, uint16_t c, int filled)
{
    int w = cv_text_w(t, T_CHIP) + 10;
    if (!h) return w;
    if (filled) cv_rect(v, x, y, w, h, c); else cv_frame(v, x, y, w, h, c);
    cv_text(v, x + 5, y + (h - cv_text_h(T_CHIP)) / 2, t, T_CHIP, filled ? T_INK : c);
    return w;
}

/* -------------------------------- UTF-8 ----------------------------------- */
static const char LATIN_1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";       /* U+00C0..U+00FF */
_Static_assert(sizeof LATIN_1 == 65, "64 letters");
static const char EXT_A[] =                                     /* U+0100..U+017F */
    "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiJjJjKkkLlLlLlL"
    "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
_Static_assert(sizeof EXT_A == 129, "128 letters");

/* one character -> font code; 0 = leave out, CV_GAP = no glyph */
static unsigned fold(uint32_t u)
{
    if (u >= 32 && u < 127) return u;
    if (u < 32 || u == 127) return ' ';
    if (u >= 0xff01 && u <= 0xff5e) return u - 0xfee0;
    if (u >= 0x100 && u <= 0x17f) return (unsigned char)EXT_A[u - 0x100];
    if (u >= 0x218 && u <= 0x21b) return (unsigned char)"SsTt"[u - 0x218];
    if ((u >= 0x300 && u <= 0x36f) || (u >= 0x200b && u <= 0x200f) || u == 0xad || u == 0xfe0f || u == 0xfeff) return 0;
    if ((u >= 0x2000 && u <= 0x200a) || u == 0xa0 || u == 0x202f || u == 0x3000) return ' ';
    if (u >= 0x2010 && u <= 0x2015) return '-';
    switch (u) {
    case 0x2018: case 0x2019: case 0x201a: case 0x2032: case 0xb4: return '\'';
    case 0x201c: case 0x201d: case 0x201e: case 0x2033: case 0xab: case 0xbb: return '"';
    case 0xb7: case 0x2022: case 0x2026: return '.';
    case 0xd7: return 'x';
    }
    if (u >= 0xc0 && u <= 0xff) return (unsigned char)LATIN_1[u - 0xc0];
    return (unsigned)CV_GAP;
}

int cv_fit(char *out, size_t cap, const char *utf8, size_t max, int font, int width)
{
    const struct cv_font *f = &cv_inter[font];
    const unsigned char *s = (const unsigned char *)utf8;
    size_t n = 0, i = 0;
    int shown = 0, gap = 0, w = 0, cut = 0;                     /* w: with the gap after the last one */
    while (i < max && s[i]) {
        uint32_t u = s[i]; int k = u < 0x80 ? 1 : (u & 0xe0) == 0xc0 ? 2 : (u & 0xf0) == 0xe0 ? 3 : (u & 0xf8) == 0xf0 ? 4 : 0;
        if (!k) { i++; u = 0xfffd; }
        else {
            if (k > 1) u &= 0xffu >> (k + 1);
            i++;
            for (int j = 1; j < k; j++, i++) {
                if (i >= max || (s[i] & 0xc0) != 0x80) { u = 0xfffd; break; }
                u = u << 6 | (s[i] & 63u);
            }
        }
        unsigned c = fold(u);
        if (!c || (c == ' ' && !n)) continue;
        if (c == (unsigned)CV_GAP) {                            /* one mark per run, also across its spaces */
            gap = 1;
            size_t m = n;
            while (m && out[m - 1] == ' ') m--;
            if (m && out[m - 1] == CV_GAP) { w -= (int)(n - m) * adv(f, ' '); n = m; continue; }
        } else if (c != ' ') shown = 1;
        int a = adv(f, c);
        if (n + 3 >= cap || w + a - f->gap > width) { cut = 1; break; }
        w += a; out[n++] = (char)c;
    }
    if (cut) {
        int dots = 2 * adv(f, '.');
        while (n && (w + dots - f->gap > width || out[n - 1] == ' ' || out[n - 1] == '.')) w -= adv(f, (unsigned char)out[--n]);
        out[n++] = '.'; out[n++] = '.';
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
    return shown || !gap;
}
