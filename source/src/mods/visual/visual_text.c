/* visual_text.c -- ExtendRR: the visualiser, titles and numbers.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Text goes on the finished 800 x 480 picture, so it is sharp and never flows into the feedback of
 * a scene. Original: the repository's 5 x 7 font is drawn as round dots, like a lamp board. Professional: Inter
 * (visual_inter.c), as high as the dots, for all but title and artist: they are part of the picture and keep the dots.
 * A title shows for 8 s when its deck starts; the picture is darker behind it (visual_post.c).
 */
#include "visual_int.h"
#ifndef VIS_WEB
#include <stdio.h>
#include "../../platform/songfile.h"
#endif
#include "ui/pixel_font.h"                /* XZ Mods, MIT (third_party/xz) */

static uint16_t mix565(uint16_t a, uint16_t b, unsigned f)     /* f 0 .. 32: share of b */
{
    uint32_t x = (a | (uint32_t)a << 16) & 0x07e0f81fu, y = (b | (uint32_t)b << 16) & 0x07e0f81fu;
    x = ((x * (32 - f) + y * f) >> 5) & 0x07e0f81fu;
    return (uint16_t)(x | x >> 16);
}
static uint16_t to565(px_t c) { return (uint16_t)((c >> 8 & 0xf800u) | (c >> 5 & 0x7e0u) | (c >> 3 & 0x1fu)); }

static int narrow(unsigned ch, int *first)                     /* cells to go on by; first cell used */
{
    *first = 0;
    if (ch == '.' || ch == ':' || ch == '!' || ch == '|') { *first = 2; return 2; }
    if (ch == ',' || ch == ';' || ch == '\'') { *first = 1; return 3; }
    if (ch == '1') { *first = 1; return 4; }
    return ch == ' ' ? 3 : 6;
}
static int g_dots;                               /* title and artist are being written */
static const struct vis_font *face(int cell) { return !g_dots && cell > 0 && cell < VIS_CELLS && vis_inter[cell].cap ? &vis_inter[cell] : NULL; }
static int glyph(const struct vis_font *f, char ch) { int c = (unsigned char)ch; return (c < f->first || c > f->last ? f->last < '?' ? f->first : '?' : c) - f->first; }
static void inter_write(const struct vis_font *f, uint16_t *px, int x, int y, const char *t, uint16_t ink, unsigned light)
{
    for (; *t; t++) {
        int i = glyph(f, *t); const int8_t *b = f->box[i]; const uint8_t *q = f->ink + f->at[i];
        for (int r = 0; r < b[3]; r++, q += (b[2] + 1) / 2) {
            int py = y + b[1] + r;
            if (py < 0 || py >= VIS_H) continue;
            for (int k = 0; k < b[2]; k++) {
                int a = q[k / 2] >> (k & 1 ? 0 : 4) & 15, px0 = x + b[0] + k;
                if (!a || px0 < 0 || px0 >= VIS_W) continue;
                uint16_t *o = &px[py * VIS_W + px0];
                *o = mix565(*o, ink, (unsigned)a * light / 120);          /* 15 x 256 = all of it: 32 */
            }
        }
        x += f->w[i];
    }
}
int vis_text_w(const char *t, int cell)
{
    int n = 0, first;
    const struct vis_font *f = face(cell);
    if (f) { for (; *t; t++) n += f->w[glyph(f, *t)]; return n; }
    for (; *t; t++) n += narrow((unsigned char)*t, &first);
    return n ? (n - 1) * cell : 0;
}
/* cell: pixels from dot to dot. light 0 .. 256: how far the picture under a dot gives way. */
void vis_write(uint16_t *px, int x, int y, const char *t, int cell, px_t c, unsigned light)
{
    const struct vis_font *f = face(cell);
    if (f) { inter_write(f, px, x, y + (7 * cell - f->cap) / 2, t, to565(c), light); return; }
    uint8_t dot[16][16]; uint16_t ink = to565(c); int size = imin(cell > 4 ? cell - 1 : cell, 16);
    for (int j = 0; j < size; j++)
        for (int i = 0; i < size; i++) {                      /* a round dot, its edge by how much is covered */
            int dx = 2 * i + 1 - size, dy = 2 * j + 1 - size, w = (size * size + size - dx * dx - dy * dy) * 256 / (2 * size);
            dot[j][i] = (uint8_t)(((unsigned)iclamp(cell > 3 ? w : 256, 0, 256) * light) >> 11);
        }
    for (; *t; t++) {
        int first, adv = narrow((unsigned char)*t, &first);
        for (int r = 0; r < 7; r++) {
            unsigned bits = xz_pixel_font_row((unsigned char)*t, (unsigned)r);
            for (int k = 0; k < 5; k++) {
                if (!(bits & (16u >> k))) continue;
                int px0 = x + (k - first) * cell, py = y + r * cell;
                for (int j = 0; j < size; j++)
                    for (int i = 0; i < size; i++) {
                        if (px0 + i < 0 || px0 + i >= VIS_W || py + j < 0 || py + j >= VIS_H) continue;
                        uint16_t *q = &px[(py + j) * VIS_W + px0 + i];
                        *q = mix565(*q, ink, dot[j][i]);
                    }
            }
        }
        x += adv * cell;
    }
}

/* U+0100 .. U+017F without their marks */
static const char LATIN_A[] =
    "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiJjJjKkkLlLlLlL"
    "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
_Static_assert(sizeof LATIN_A == 129, "128 letters");
static unsigned fold(uint32_t u)                               /* -> font code; 0 = nothing for it */
{
    if (u < 32 || u == 127) return ' ';
    if (u < 127) return u;
    if (u >= 0x100 && u <= 0x17f) return (unsigned char)LATIN_A[u - 0x100];
    if (u >= 0xc0 && u <= 0xff && xz_pixel_font_has(u)) return (unsigned char)xz_pixel_font_latin1[u - 0xc0];
    if (u >= 0xff01 && u <= 0xff5e) return u - 0xfee0;
    if (u == 0xa0 || (u >= 0x2000 && u <= 0x200a) || u == 0x3000) return ' ';
    if (u >= 0x2010 && u <= 0x2015) return '-';
    if (u == 0x2018 || u == 0x2019 || u == 0xb4) return '\'';
    if (u == 0x201c || u == 0x201d || u == 0xab || u == 0xbb) return '"';
    return 0;
}
int vis_fold(char *out, size_t cap, const char *utf8)
{
    const unsigned char *s = (const unsigned char *)utf8; size_t n = 0; int shown = 0;
    for (int read = 0; *s && read < 512 && n + 1 < cap; read++) {
        uint32_t u = *s++; int more = u >= 0xf0 ? 3 : u >= 0xe0 ? 2 : u >= 0xc0 ? 1 : 0;
        if (u >= 0x80 && u < 0xc0) continue;
        if (more) u &= 0x3fu >> more;
        while (more-- && (*s & 0xc0) == 0x80) u = u << 6 | (*s++ & 63u);
        unsigned c = fold(u);
        if (!c || (c == ' ' && (!n || out[n - 1] == ' '))) continue;
        if (c != ' ') shown++;
        out[n++] = (char)c;
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
    return shown;
}
char *vis_num(char *p, uint32_t v)
{
    char t[10]; int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}

/* ------------------------------ what is written ------------------------------ */
static void line_of(uint16_t *px, const char *t, int y, int cell, px_t c, unsigned light, float s)
{
    int w = vis_text_w(t, cell), room = VIS_W - 48, x = (VIS_W - w) / 2;
    if (w > room) {                                           /* too long: it runs through, holding still at both ends */
        float way = (float)(w - room), len = way / 90;
        x = 24 - (int)(way * fclamp((s - 1.4f) / len, 0, 1));
    }
    vis_write(px, x, y, t, cell, c, light);
}
/* Which deck's title shows, and how strongly. Before visual_post.c, which darkens the picture under it. */
void vis_title_choose(const struct vis_state *s, struct vis_priv *p)
{
    float best = 0; int show = -1;
    for (int d = 0; d < vis_decks(s); d++) {
        const struct vis_deck *k = &s->deck[d]; const int v = vis_voice_of(p, d);
        if (v < 0 || p->m.d[v].w < 0.3f) { p->text_on[d] = 0; continue; }
        if (!p->text_on[d] || p->text_gen[d] != k->load_gen) { p->text_on[d] = 1; p->text_gen[d] = k->load_gen; p->text_at[d] = 0; }
        else p->text_at[d] += p->m.dt;
        float at = p->text_at[d], light = fsmooth(at / 0.8f) * (1 - fsmooth((at - 8) / 1.5f));
        int has = (k->have & VIS_TITLE && k->title && k->title[0]) || (k->have & VIS_ARTIST && k->artist && k->artist[0]);
        if (has && light > 0 && (show < 0 || p->text_at[d] < p->text_at[show])) { best = light; show = d; }     /* the newer one */
    }
    p->title = s->no_text ? -1 : show; p->title_light = p->title < 0 ? 0 : best;
}
void vis_titles(const struct vis_state *s, struct vis_priv *p, uint16_t *px)
{
    char t[96], a[96]; unsigned light = (unsigned)(p->title_light * 256);
    if (p->title < 0 || !light) return;
    g_dots = 1;
    const struct vis_deck *k = &s->deck[p->title]; const struct sig *g = vis_sig(p, p->title);
    int has = k->have & VIS_TITLE && k->title && vis_fold(t, sizeof t, k->title), by = k->have & VIS_ARTIST && k->artist && vis_fold(a, sizeof a, k->artist);
    const char *line = t;
#ifndef VIS_WEB
    char title[sizeof t + sizeof " [FLAC]" - 1];
    if (has && k->flac && k->file_type == RRP_FILE_FLAC) {
        snprintf(title, sizeof title, "%s [FLAC]", t);
        line = title;
    }
#endif
    int cell = has && vis_text_w(line, 6) > VIS_W - 48 ? 4 : 6, y = VIS_H - p->lift - 16 - (by ? 34 : 0) - 7 * cell;
    if (has) line_of(px, line, y, cell, px_mix(g->pale, 0xffffff, 140), light, p->text_at[p->title]);
    if (by) line_of(px, a, VIS_H - p->lift - 16 - 21, 3, g->hot, light, p->text_at[p->title]);
    g_dots = 0;
}
/* time is short, and it draws less often (visual_pace.h): "15/s", small and grey in the top right corner */
void vis_rate(const struct vis_state *s, uint16_t *px)
{
    char t[5] = "00/s"; const unsigned n = s->rate > 99 ? 99 : s->rate; t[0] = (char)('0' + n / 10); t[1] = (char)('0' + n % 10);      /* no snprintf: the Studio builds this without a library */
    const char *o = t + (n < 10);
    vis_write(px, VIS_W - 10 - vis_text_w(o, 2), 10, o, 2, RGB(154, 163, 173), 200);
}
/* how to leave and what the knob does, along the top on a darker band: for the first seconds */
void vis_hint(const struct vis_state *s, uint16_t *px)
{
    const char *t = s->hint_text ? s->hint_text : "TURN: picture   PUSH: tracks   INFO: settings   SHIFT + BACK: out";
    for (int i = 0; i < VIS_W * 34; i++) px[i] = mix565(px[i], 0, s->hint * 5u >> 6);
    vis_write(px, (VIS_W - vis_text_w(t, 2)) / 2, 10, t, 2, RGB(255, 255, 255), s->hint);
}
/* What the player would show in red over a deck, on a red band along the top: the picture hides the player's own */
void vis_alarm(const struct vis_state *s, uint16_t *px)
{
    for (int d = 0, y = 0; d < 2; d++) {
        char t[48] = "DECK 1: "; const char *m = s->deck[d].alarm; int n = 8;
        if (!m) continue;
        t[5] = (char)('1' + d);
        while (*m && n < (int)sizeof t - 1) t[n++] = *m++;             /* no library calls in here; the rest of t is 0 */
        for (int i = y * VIS_W; i < (y + VIS_ALARM_H) * VIS_W; i++) px[i] = 0xa000;
        vis_write(px, (VIS_W - vis_text_w(t, 3)) / 2, y + (VIS_ALARM_H - 21) / 2, t, 3, RGB(255, 255, 255), 256);
        y += VIS_ALARM_H;
    }
}
/* RING: BPM and key in the middle of the dial (x, y) */
void vis_dial_text(const struct vis_state *s, struct vis_priv *p, uint16_t *px, int x, int y)
{
    const struct vis_deck *k = &s->deck[p->voice[p->m.lead]]; const struct sig *g = &p->m.d[p->m.lead]; char t[16], key[9];
    int cell = p->m.share[0] * p->m.share[1] > 0.1f ? 6 : 8;       /* smaller when deck 2's spokes point in */
    unsigned light = (unsigned)(256 * fsmooth(p->m.w) * (p->fade_len > 0 ? fsmooth(p->fade * 2 - 1) : 1));
    if (s->no_text || !light) return;
    int has = k->have & VIS_KEY && k->key[0];
    if (k->have & VIS_BPM && k->bpm_x100 >= 1000 && k->bpm_x100 < 100000) {
        vis_num(t, (k->bpm_x100 + 50) / 100);
        vis_write(px, x - vis_text_w(t, cell) / 2, y - (has ? 5 : 7) * cell / 2 - (has ? 12 : 0), t, cell, px_mix(g->pale, 0xffffff, 120), light);
    }
    if (!has) return;
    memcpy(key, k->key, 8); key[8] = 0;
    if (vis_fold(t, sizeof t, key)) vis_write(px, x - vis_text_w(t, cell / 2) / 2, y + 7 * cell / 2 - 2, t, cell / 2, g->hot, light);
}
void vis_says(uint16_t *px, const char *big, const char *small)
{
    memset(px, 0, VIS_W * VIS_H * 2);
    vis_write(px, (VIS_W - vis_text_w(big, 4)) / 2, VIS_H / 2 - 32, big, 4, 0xffffff, 256);
    vis_write(px, (VIS_W - vis_text_w(small, 2)) / 2, VIS_H / 2 + 14, small, 2, RGB(154, 163, 173), 256);
}
