/* splash_rows.c -- ExtendRR: the pixels of one picture of the start animation (splash_draw.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Column by column inside a strip of SPD_STRIP rows: what a column is gets decided once, then it runs down with the shortest loop there
 * is for that. Row by row, every pixel had to ask again, and that took five times as long: some 40 ms a picture on the player
 * (tools/splash_cost.sh). The cost goes with what is lit; black costs nothing.
 */
#include <string.h>
#include "splash_draw.h"
#include "../../ui/ui.h"

#define ALWAYS static inline __attribute__((always_inline))
typedef sp_four four;
typedef sp_eight eight;
static uint16_t half(uint16_t a, uint16_t b) { return (uint16_t)((a & b) + (((a ^ b) & 0xf7de) >> 1)); }

/* The colours a column can have, at r rows from the axis */
typedef struct { const uint16_t *pic; int p, step; const uint16_t *ink; int ip, istep; uint32_t core, out; int k, kstep; } hue;
static uint32_t wide(uint16_t c) { return (c | (uint32_t)c << 16) & 0x07e0f81fu; }
static uint16_t slim(uint32_t v) { return (uint16_t)(v | v >> 16); }
static void hue_of(const spd *s, int x, const uint16_t *pic, hue *q)
{
    q->pic = pic + s->sx[x]; q->p = s->pos[x]; q->step = s->stp[x];
    q->ink = s->ink[0] + (s->col[x] & 7); q->ip = s->ip[x]; q->istep = s->istep[x];
    q->core = wide(s->core[s->bar[x]]); q->out = wide(s->out[s->bar[x]]); q->k = s->wk[x]; q->kstep = s->wstep[x];
}
ALWAYS uint16_t at(const hue *q, int r, const int is, const int end)      /* end: at the picture's first or last line */
{
    if (is == SPD_PIC || is == SPD_PIC2) {
        int p = q->p + r * q->step;
        if (end) p = sp_in(p, 0, SPD_H * 65536 - 1 - q->step / 2);
        const uint16_t c = q->pic[(p >> 16) * SPD_W];
        return is == SPD_PIC ? c : half(c, q->pic[((p + q->step / 2) >> 16) * SPD_W]);
    }
    if (is == SPD_BLUE) return q->ink[((q->ip + r * q->istep) >> 16) * 8];
    if (is == SPD_WAVE) { const unsigned a = (unsigned)sp_in((q->k - (r < 0 ? -r : r) * q->kstep) >> 8, 0, 32); return slim(((q->core * a + q->out * (32u - a)) >> 5) & 0x07e0f81fu); }
    return 0xffff;
}
ALWAYS void put(uint16_t *o, uint16_t c, unsigned w) { *o = w >= 32 ? c : sp_mix(c, *o, w); }

/* The picture turns into the waveform: u of 32 of its colours, w of all that */
ALWAYS void melt(const hue *q, unsigned u, unsigned w, int r, int b, uint16_t *o)
{
    const uint16_t *pic = q->pic; const int p = q->p, step = q->step, k = q->k, kstep = q->kstep; const uint32_t core = q->core, out = q->out;
    for (; r < b; r++, o += SPD_W) {
        const unsigned a = (unsigned)sp_in((k - (r < 0 ? -r : r) * kstep) >> 8, 0, 32);
        const uint32_t v = ((core * a + out * (32u - a)) >> 5) & 0x07e0f81fu, z = wide(pic[((p + r * step) >> 16) * SPD_W]);
        put(o, slim(((v * u + z * (32 - u)) >> 5) & 0x07e0f81fu), w);
    }
}
/* One column, from edge to edge, as far as it is in this strip: rows a .. b - 1 from the axis; o: its pixel in row a. of: 32 = all of it */
ALWAYS void walk(const spd *s, const spd_edge *e, int n, const hue *q, unsigned of, int a, int b, uint16_t *o, const int is)
{
    int r = a, ink = 0;
    for (int i = 0; i <= n && r < b; i++) {
        const int first = i < n ? e[i].at - e[i].soft / 2 : 0, to = i < n ? sp_in((first + 7) >> 4, a, b) : b;      /* even until here */
        const unsigned w = (unsigned)ink * of >> 5;
        if (!w) { if (to > r) { o += (to - r) * SPD_W; r = to; } }
        else if (is == SPD_WAVE) while (r < to) {      /* its colours change slowly: one for an even row and the next, wherever the strip begins */
            const uint16_t c = at(q, r & ~1, is, 0);
            put(o, c, w); o += SPD_W;
            if (!(r++ & 1) && r < to) { put(o, c, w); o += SPD_W; r++; }
        }
        else if (w >= 32) for (; r < to; r++, o += SPD_W) *o = at(q, r, is, 0);
        else for (; r < to; r++, o += SPD_W) *o = sp_mix(at(q, r, is, 0), *o, w);
        if (i == n) break;
        const int soft = e[i].soft, end = sp_in((first + soft + 7) >> 4, a, b), by = (int)s->per[soft] * (e[i].ink - ink);      /* 1/65536 of ink for each 1/16 pixel */
        for (; r < end; r++, o += SPD_W) put(o, at(q, r, is, 1), (unsigned)(ink + ((r * 16 + 8 - first) * by >> 16)) * of >> 5);
        ink = e[i].ink;
    }
}
static void column(const spd *s, int x, int is, const hue *q, unsigned of, int a, int b, uint16_t *o)
{
    const spd_edge *e = s->part[x]; const int n = s->n[x];
    switch (is) {
    case SPD_PIC:  walk(s, e, n, q, of, a, b, o, SPD_PIC); break;
    case SPD_PIC2: walk(s, e, n, q, of, a, b, o, SPD_PIC2); break;
    case SPD_BLUE: walk(s, e, n, q, of, a, b, o, SPD_BLUE); break;
    case SPD_WAVE: walk(s, e, n, q, of, a, b, o, SPD_WAVE); break;
    default:       walk(s, e, n, q, of, a, b, o, SPD_WHITE);
    }
}
/* The next screen shines through a letter: u of 32 of it over ink or over black, in one go and without reading what was there */
ALWAYS void lit(const hue *q, unsigned u, int r, int b, uint16_t *o, const int is)      /* is: SPD_NOTHING = black */
{
    const uint32_t white = is == SPD_WHITE ? wide(0xffff) * (32 - u) : 0;
    const uint16_t *pic = q->pic, *ink = q->ink; const int step = q->step, istep = q->istep; int p = q->p + r * step, ip = q->ip + r * istep;
    for (; r < b; r++, o += SPD_W, p += step) {
        uint32_t under = white;
        if (is == SPD_BLUE) { under = wide(ink[(ip >> 16) * 8]) * (32 - u); ip += istep; }
        *o = slim(((wide(pic[(p >> 16) * SPD_W]) * u + under) >> 5) & 0x07e0f81fu);
    }
}
/* The whole column of a letter that opens. Its first and its last row may lie half outside the picture: they are looked up inside it, and only
 * the rows between them go without a look (tests/host_splash_test.c, fences) */
static void through(const spd *s, int x, const hue *q, int a, int b, uint16_t *o)
{
    const spd_edge *e = s->part[x]; const int n = s->n[x], is = s->is[x], high = s->high[x], top = (-high + 15) >> 4, end = high >> 4; const unsigned u = s->ow[x];
    if (a < top) { put(o, at(q, a, SPD_PIC, 1), u * (unsigned)(high & 15) >> 4); o += (top - a) * SPD_W; a = top; }
    if (b > end) { put(o + (end - a) * SPD_W, at(q, end, SPD_PIC, 1), u * (unsigned)(high & 15) >> 4); b = end; }
    int r = a, ink = 0;
    for (int i = 0; i <= n && r < b; i++) {
        const int first = i < n ? e[i].at - e[i].soft / 2 : 0, to = i < n ? sp_in((first + 7) >> 4, a, b) : b, past = i < n ? sp_in((first + e[i].soft + 7) >> 4, a, b) : b;
        if (to > r) {
            uint16_t *l = o + (r - a) * SPD_W;
            if (!ink) lit(q, u, r, to, l, SPD_NOTHING);
            else if (ink < 32) for (int k = r; k < to; k++, l += SPD_W) *l = sp_mix(at(q, k, SPD_PIC, 0), sp_mix(is == SPD_BLUE ? at(q, k, SPD_BLUE, 0) : 0xffff, 0, (unsigned)ink), u);
            else if (is == SPD_BLUE) lit(q, u, r, to, l, SPD_BLUE); else lit(q, u, r, to, l, SPD_WHITE);
            r = to;
        }
        if (i == n) break;
        const int by = (int)s->per[e[i].soft] * (e[i].ink - ink);
        for (; r < past; r++) o[(r - a) * SPD_W] = sp_mix(at(q, r, SPD_PIC, 0), sp_mix(is == SPD_BLUE ? at(q, r, SPD_BLUE, 0) : 0xffff, 0, (unsigned)(ink + ((r * 16 + 8 - first) * by >> 16))), u);
        ink = e[i].ink;
    }
}

/* Only the picture, all of the column's width: most of the screen at the beginning and at the end. o: its first pixel in this strip */
static void end_of(const spd *s, const uint16_t *pic, int x, int j, int two, unsigned part, uint16_t *o)
{
    const int step = s->stp[x], p = sp_in(s->pos[x] + (j - SPD_AXIS) * step, 0, SPD_H * 65536 - 1 - step / 2);
    const uint16_t c = pic[(p >> 16) * SPD_W + s->sx[x]];
    put(o, two ? half(c, pic[((p + step / 2) >> 16) * SPD_W + s->sx[x]]) : c, part * 2);
}
ALWAYS void sheet(const spd *s, const uint16_t *pic, int x, int y, int h, uint16_t *o, const int two)
{
    const int first = s->top[x], last = s->bot[x], step = s->stp[x];
    int j = y, n = h;
    if (first >= y) { end_of(s, pic, x, first, two, 16u - (unsigned)(-s->high[x] & 15), o + (first - y) * SPD_W); j = first + 1; }
    if (last < y + h) { end_of(s, pic, x, last, two, (unsigned)((s->high[x] - 1) & 15) + 1, o + (last - y) * SPD_W); n = last - y; }
    n -= j - y; o += (j - y) * SPD_W;
    if (n <= 0) return;
    int p = s->pos[x] + (j - SPD_AXIS) * step;
    const uint16_t *of = pic + s->sx[x];
#define LINE(P) (two ? half(of[((P) >> 16) * SPD_W], of[(((P) + step / 2) >> 16) * SPD_W]) : of[((P) >> 16) * SPD_W])
    for (; n >= 4; n -= 4, o += 4 * SPD_W, p += 4 * step) {
        o[0] = LINE(p); o[SPD_W] = LINE(p + step); o[2 * SPD_W] = LINE(p + 2 * step); o[3 * SPD_W] = LINE(p + 3 * step);
    }
    for (; n > 0; n--, o += SPD_W, p += step) *o = LINE(p);
#undef LINE
}

/* Two of them side by side in the picture too, in one go: both by the first one's place, which is less than a pixel off */
typedef uint32_t __attribute__((may_alias, aligned(2))) two16;
static int pair(const spd *s, const uint16_t *pic, int x, int y, int h, uint16_t *o)
{
    const int is = s->is[x];
    if (x & 1 || x > SPD_W - 2 || is != s->is[x + 1] || s->over[x + 1] || s->cov[x + 1] != 16 || s->sx[x + 1] != s->sx[x] + 1) return 0;
    int from = s->top[x] > s->top[x + 1] ? s->top[x] : s->top[x + 1], to = s->bot[x] < s->bot[x + 1] ? s->bot[x] : s->bot[x + 1];      /* where both are whole */
    from = from + 1 > y ? from + 1 : y; to = to < y + h ? to : y + h;
    if (from > to) return 0;
    for (int i = 0; i < 2; i++) {                /* the ends, each by itself */
        const int a = s->top[x + i], b = s->bot[x + i];
        for (int j = a > y ? a : y; j < from; j++) end_of(s, pic, x + i, j, is == SPD_PIC2, j > a ? 16 : 16u - (unsigned)(-s->high[x + i] & 15), o + (j - y) * SPD_W + i);
        for (int j = to; j <= b && j < y + h; j++) end_of(s, pic, x + i, j, is == SPD_PIC2, j < b ? 16 : (unsigned)((s->high[x + i] - 1) & 15) + 1, o + (j - y) * SPD_W + i);
    }
    const int step = s->stp[x]; int p = s->pos[x] + (from - SPD_AXIS) * step, n = to - from;
    const uint16_t *of = pic + s->sx[x];
    o += (from - y) * SPD_W;
#define LINE(P) (*(const two16 *)(of + ((P) >> 16) * SPD_W))
    if (is == SPD_PIC) {
        for (; n >= 4; n -= 4, o += 4 * SPD_W, p += 4 * step) {
            *(two16 *)o = LINE(p); *(two16 *)(o + SPD_W) = LINE(p + step); *(two16 *)(o + 2 * SPD_W) = LINE(p + 2 * step); *(two16 *)(o + 3 * SPD_W) = LINE(p + 3 * step);
        }
        for (; n > 0; n--, o += SPD_W, p += step) *(two16 *)o = LINE(p);
    } else for (; n > 0; n--, o += SPD_W, p += step) { const uint32_t a = LINE(p), b = LINE(p + step / 2); *(two16 *)o = (a & b) + (((a ^ b) & 0xf7def7deu) >> 1); }
#undef LINE
    return 1;
}

/* The screen, the waveform, the name: a column is one of them, or on its way from one to the next, then the second lies over the first */
static void columns(const spd *s, const uint16_t *pic, int y, int h, uint16_t *px, const uint32_t *any)
{
    for (int x = 0; x < SPD_W; x++) {
        if (!(any[x >> 7] >> (x >> 2 & 31) & 1)) { x |= 3; continue; }      /* these four are as they were */
        const int is = s->is[x], over = s->over[x], cov = s->cov[x];
        if (!is || s->bot[x] < y || s->top[x] >= y + h) continue;
        if (is <= SPD_PIC2 && !over && cov == 16) { if (pair(s, pic, x, y, h, px + x)) x++; else if (is == SPD_PIC) sheet(s, pic, x, y, h, px + x, 0); else sheet(s, pic, x, y, h, px + x, 1); continue; }
        hue q; hue_of(s, x, pic, &q);
        const int from = s->top[x] > y ? s->top[x] : y, to = s->bot[x] + 1 < y + h ? s->bot[x] + 1 : y + h;
        uint16_t *o = px + (from - y) * SPD_W + x;
        if (is <= SPD_PIC2 && over == SPD_WAVE) {      /* it stands from -high to high */
            const int a = SPD_AXIS + ((-s->high[x] + 15) >> 4), b = SPD_AXIS + (s->high[x] >> 4), r = a > y ? a : y, e = b < y + h ? b : y + h;
            if (e > r) melt(&q, s->ow[x], (unsigned)cov * 2, r - SPD_AXIS, e - SPD_AXIS, px + (r - y) * SPD_W + x);
            continue;
        }
        if (s->phase == SPD_OPENS && over) { through(s, x, &q, from - SPD_AXIS, to - SPD_AXIS, o); continue; }
        column(s, x, is, &q, (unsigned)cov * 2, from - SPD_AXIS, to - SPD_AXIS, o);
        if (over) column(s, x, over, &q, (unsigned)cov * s->ow[x] >> 4, from - SPD_AXIS, to - SPD_AXIS, o);
    }
}

/* What is under everything, where something is new: the light along the axis, or black */
static void under_row(const spd *s, int y, uint16_t *o, const uint32_t *m)
{
    const int f = sp_glow(s->light, y);
    if (!f) { if (m[0] | m[1] | m[2] | m[3] | m[4] | m[5] | m[6]) memset(o, 0, SPD_W * 2); return; }
    const four (*t)[256] = s->shine[y & 7];
    for (int w = 0; w < SPD_MARKS; w++) for (uint32_t b = m[w]; b; b &= b - 1) { const int i = w * 32 + __builtin_ctz(b); *(four *)(void *)(o + i * 4) = t[i & 1][f * s->fall[i] >> 12]; }
}
static void name_row(const spd *s, int y, uint16_t *o, const uint32_t *m)
{
    const int j = y - SPD_MY;
    if (j < 0 || j >= MARK_H) return;
    const uint8_t *ink = s->mark[j]; const eight white = (eight){ 0 } + 0xffff, blue = *(const eight *)(const void *)s->ink[y];
    o += SPD_MX;
    for (int i = 0; i * 8 < MARK_W; i++) {
        const int g = SPD_MX / 4 + i * 2;
        if (!(m[g >> 5] >> (g & 31) & 1 || m[(g + 1) >> 5] >> ((g + 1) & 31) & 1)) continue;
        const uint8_t *k = ink + i * 8; uint32_t l, r; memcpy(&l, k, 4); memcpy(&r, k + 4, 4);
        if (!(l | r)) continue;                  /* no ink here */
        eight *p = (eight *)(void *)(o + i * 8), f = i * 8 < MARK_RR - 4 ? white : blue;
        if (i == (MARK_RR - 4) / 8) for (int c = 0; c < ((MARK_RR - 4) & 7); c++) f[c] = 0xffff;
        if ((l & r) == 0x0f0f0f0fu) *p = f;      /* 15: nothing but ink */
        else *p = sp_mix8(f, *p, (eight){ k[0], k[1], k[2], k[3], k[4], k[5], k[6], k[7] } * 547 >> 8);      /* k * 32 / 15 */
    }
    if (!s->glint) return;
    const int mid = s->glint - 68 + (j * 700 >> 10);             /* a glint along the slant of the cut, over the two R only */
    for (int c = mid - 21 > MARK_RR ? mid - 21 : MARK_RR; c < mid + 22 && c < MARK_W; c++) {
        const int g = (SPD_MX + c) >> 2;
        if (ink[c] && m[g >> 5] >> (g & 31) & 1) o[c] = sp_mix(0xffff, o[c], (unsigned)(sp_smooth((22 - (c < mid ? mid - c : c - mid)) * 1024 / 22) * 20 >> 10) * ink[c] / 15);
    }
}
/* The playhead: a line that ends softly, and cold light beside it */
static void head_row(const spd *s, int y, uint16_t *o)
{
    const int cx = SPD_MX + s->head / 16, dy = y < SPD_AXIS ? SPD_AXIS - y : y - SPD_AXIS, hh = SPD_TALL * s->headk >> 10;
    const int most = dy < 120 ? (120 - dy) * 1024 / 120 * s->headk >> 11 : 0;
    if (most > 8) for (int x = cx - SPD_HALO < 0 ? 0 : cx - SPD_HALO; x < cx + SPD_HALO + 2 && x < SPD_W; x++) {
        const int dx = x < cx ? cx - x : x > cx ? x - cx - 1 : 0, l = s->away[dx] * most >> 16;
        if (l <= 8) continue;
        const uint16_t c = o[x], more = s->cold[sp_dither[y & 7][x & 7] >> 1][l >> 2];
        if (!c) { o[x] = more; continue; }
        const int r = (c >> 11) + (more >> 11), g = (c >> 5 & 63) + (more >> 5 & 63), b = (c & 31) + (more & 31);
        o[x] = (uint16_t)((r > 31 ? 31 : r) << 11 | (g > 63 ? 63 : g) << 5 | (b > 31 ? 31 : b));
    }
    if (dy < hh) for (int x = cx; x < cx + 2; x++) if (x >= 0 && x < SPD_W) o[x] = sp_mix(0xffff, o[x], (unsigned)sp_in((hh - dy) * 32 / 40, 0, 32));
}
static void words(const spd *s, int y, int h, uint16_t *px)      /* small and quiet: the name is what one sees */
{
    static const char T[] = "WELCOME TO";
    const ui_surface u = { px, SPD_W, h };
    ui_font f = UI_S; f.gap = 7;
    if (SPD_WORDS + 24 >= y && SPD_WORDS < y + h) ui_text(&u, (SPD_W - ui_text_w(&f, T)) / 2, SPD_WORDS - y, &f, T, sp_mix(UI_GREY, 0, (unsigned)s->words), 0);
}
static void darker(const spd *s, int y, int h, uint16_t *px)      /* what is on the plane goes dark, an eighth at a time */
{
    const int k = 8 - s->dark;
    if (!s->to || !k) { memset(px, 0, (size_t)h * SPD_W * 2); return; }
    const uint16_t *of = s->to + y * SPD_W;
    if (k == 8) { memcpy(px, of, (size_t)h * SPD_W * 2); return; }
    for (int i = 0; i < h * SPD_W; i += 8) {
        const eight v = *(const eight *)(const void *)(of + i); eight o = { 0 };
        if (k & 4) o += (v >> 1) & 0x7bef;
        if (k & 2) o += (v >> 2) & 0x39e7;
        if (k & 1) o += (v >> 3) & 0x18e3;
        *(eight *)(void *)(px + i) = o;
    }
}
void spd_rows(const spd *s, int y, int h, uint16_t *px, uint32_t (*m)[SPD_MARKS])
{
    uint32_t any[SPD_MARKS] = { 0 }, all = 0;
    if (s->phase == SPD_DONE) { memcpy(px, s->to + y * SPD_W, (size_t)h * SPD_W * 2); memset(m, 0xff, (size_t)h * sizeof *m); for (int j = 0; j < h; j++) m[j][SPD_MARKS - 1] = 0xff; return; }
    const int page = s->kind == SPD_PAGE && s->phase != SPD_NAMED;
    for (int j = 0; j < h; j++) {
        uint32_t row[SPD_MARKS] = { 0 }; const uint32_t *shows = s->shows;
        if (page && s->phase == SPD_OPENS) { spd_page_shows(s, y + j, row); shows = row; }
        for (int w = 0; w < SPD_MARKS; w++) { const uint32_t b = s->news[y + j][w] | (s->phase == SPD_OPENS ? m[j][w] & shows[w] : 0); m[j][w] = b; any[w] |= b; all |= b; }
    }
    if (!all) return;
    if (s->phase == SPD_DARKENS) { darker(s, y, h, px); return; }
    if (page) spd_page_rows(s, y, h, px, m);
    else if (s->phase != SPD_NAMED && s->kind == SPD_EXPLODE) spd_point_rows(s, y, h, px, m);
    else {
        for (int j = 0; j < h; j++) under_row(s, y + j, px + j * SPD_W, m[j]);
        if (s->phase == SPD_NAMED) for (int j = 0; j < h; j++) name_row(s, y + j, px + j * SPD_W, m[j]);
        else columns(s, s->phase == SPD_OPENS ? s->to : s->from, y, h, px, any);
    }
    if (s->headk && !page) for (int j = 0; j < h; j++) head_row(s, y + j, px + j * SPD_W);
    if (s->words) words(s, y, h, px);
}
