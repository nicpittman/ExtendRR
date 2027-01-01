/* songinfo.c -- ExtendRR: draws one song in full, in both looks. See songinfo.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Everything has its place, so the eye finds the BPM where it was while the list goes by: the title's two
 * lines, the artist, then BPM, key and length. Below, what is known, one line under the other; the comment
 * last, on as many lines as there is room for, at most three. A song with a cover has it left of its title; the
 * place is kept until the cover is there. A song without one has the whole width.
 */
#include <stdio.h>
#include <string.h>
#include "songinfo.h"
#include "ui/pixel_font.h"              /* XZ Mods, build/xz (third_party/xz): the Original look's letters */

#define STEP 22                          /* from line to line */
/* a text on more lines: how many letters stand on the first, at most w wide, broken at a space if there is one */
static int cut(const char *t, int w, int (*wide)(const char *t))
{
    char a[128];
    int n = (int)strlen(t), space = 0, i;
    if (n >= (int)sizeof a) n = (int)sizeof a - 1;
    for (i = 0; i < n; i++) {
        a[i] = t[i]; a[i + 1] = 0;
        if (t[i] == ' ' && i) { space = i; continue; }
        if (wide(a) > w) return space ? space : i ? i : 1;
    }
    return n;
}
static const char *rest(const char *t, int n) { t += n; return t + strspn(t, " "); }
static void stars(const ui_surface *s, int x, int y, int n, uint16_t on, uint16_t off)   /* n of 5, 89 x 13; the others a dot */
{
    static const uint16_t STAR[13] = { 0x0040, 0x00e0, 0x00e0, 0x01f0, 0x1fff, 0x0ffe, 0x07fc, 0x03f8, 0x07fc, 0x07bc, 0x0f1e, 0x0c06, 0x0802 };
    for (int k = 0; k < 5; k++, x += 19) {
        if (k >= n) { ui_fill(s, x + 5, y + 5, 4, 4, off); continue; }
        for (int r = 0; r < 13; r++) for (int c = 0; c < 13; c++) if (STAR[r] >> (12 - c) & 1) ui_fill(s, x + c, y + r, 1, 1, on);
    }
}

#define ART 76                           /* two dots off each side: it stands between the edge and the line */
static void cover(const ui_surface *s, int x, int y, const song_info *i, uint16_t ground, uint16_t note)
{
    const int off = (COVER_PX - ART) / 2;
    if (!i->pic || x < 0 || y < 0 || x + ART > s->w || y + ART > s->h) {
        ui_fill(s, x, y, ART, ART, ground);
        ui_icon(s, x + (ART - ui_icon_w(UI_I_NOTE)) / 2, y + (ART - ui_icon_h(UI_I_NOTE)) / 2, UI_I_NOTE, note);
        return;
    }
    for (int r = 0; r < ART; r++) memcpy(s->px + (y + r) * s->w + x, i->px + (r + off) * COVER_PX + off, ART * 2);
}

#define STRIP 20                         /* the small waveform, at the very bottom: with it there is room for ALBUM, GENRE, RATING, one line of comment and IN */
static void strip(const ui_surface *s, int x, int y, int w, const song_info *i, uint16_t low, uint16_t high)
{
    for (int c = 0; c < w; c++) {
        int tall = 0, bright = 0, a = c * PREVIEW_W / w; const int e = (c + 1) * PREVIEW_W / w;
        if (i->strip == 2) do { const int v = i->col[a]; if ((v & 31) > tall) { tall = v & 31; bright = v >> 5; } } while (++a < e);
        tall = 1 + tall * (STRIP - 1) / 31;
        ui_fill(s, x + c, y + STRIP - tall, 1, tall, bright > 4 ? high : low);
    }
}

/* the playlists, as many names as fit into w and how many more there are: "Warm up, Late +2" */
static void in_lists(char *o, size_t cap, const song_info *i, int w, int (*wide)(const char *))
{
    for (int k = i->lists < 3 ? i->lists : 3; k; k--) {
        size_t n = 0; char more[16] = "";
        if (i->lists > k) snprintf(more, sizeof more, " +%d", i->lists - k);
        for (int q = 0; q < k; q++) n += (size_t)snprintf(o + n, cap - n, "%s%s", q ? ", " : "", i->in[q]);
        for (size_t c = strlen(i->in[0]); k == 1 && c > 1 && wide(o) + wide(more) > w; c--) snprintf(o, cap, "%.*s..", (int)c - 1, i->in[0]);
        snprintf(o + strlen(o), cap - strlen(o), "%s", more);
        if (wide(o) <= w) return;
    }
}

/* ------------------------------ professional ------------------------------ */
static int wide_m(const char *t) { return ui_text_w(&UI_M, t); }
static void name_m(const ui_surface *s, int x, int y, const char *t)
{
    ui_text(s, x, y + UI_M.cap - UI_S.cap, &UI_S, t, UI_GREY, UI_BLACK);
}
void songinfo_professional(const ui_surface *s, int x0, int y0, int w0, int h, const song_info *i)
{
    char a[128];
    int x = x0 + UI_PAD, w = w0 - 2 * UI_PAD, v = x + 66, side = i->art ? ART + UI_PAD : 0, tx = x + side, tw = w - side, n = cut(i->name, tw, wide_m), tight = h < 270, y = y0 + (tight ? 144 : 146);
    ui_fill(s, x0, y0, w0, h, UI_BLACK);
    if (i->art) cover(s, x, y0 + 4, i, UI_RGB(24, 26, 32), UI_DIM);
    snprintf(a, sizeof a, "%.*s", n, i->name);
    ui_text(s, tx, y0 + (i->name[n] ? 10 : 24), &UI_M, a, UI_WHITE, UI_BLACK);
    if (i->name[n]) ui_text_fit(s, tx, y0 + 32, tw, &UI_M, rest(i->name, n), UI_WHITE, UI_BLACK);
    ui_text_fit(s, tx, y0 + 58, tw, &UI_M, i->sub, UI_GREY, UI_BLACK);
    ui_fill(s, x, y0 + 84, w, 1, UI_LINE);
    if (!i->track) {
        if (i->num[0]) {
            int e = ui_text(s, x, y0 + 98, &UI_L, i->num, UI_WHITE, UI_BLACK) + 6;
            ui_text(s, e, y0 + 98 + UI_L.cap - UI_S.cap, &UI_S, i->unit, UI_GREY, UI_BLACK);
        } else ui_text_fit(s, x, y0 + 98, w, &UI_M, i->note, UI_WHITE, UI_BLACK);
        for (int k = 0; k < i->n; k++) ui_text_fit(s, x, y0 + 130 + k * STEP, w, &UI_M, i->line[k].text, UI_WHITE, UI_BLACK);
        return;
    }
    const char *const what[3] = { "BPM", "KEY", "TIME" }, *const val[3] = { i->bpm, i->keyt, i->time };
    for (int k = 0; k < 3; k++) {
        int at = x + k * (w / 3 + 6), room = (k < 2 ? w / 3 : x + w - at), low;
        if (!val[k][0]) continue;
        ui_text(s, at, y0 + 94, &UI_S, what[k], UI_GREY, UI_BLACK);
        low = ui_text_w(&UI_L, val[k]) > room;
        ui_text_fit(s, at, y0 + (low ? 114 : 110), room, low ? &UI_M : &UI_L, val[k], UI_WHITE, UI_BLACK);
    }
    if (i->type[0]) ui_text_right(s, x + w, y0 + 94, &UI_S, i->type, UI_WHITE, UI_BLACK);
    ui_fill(s, x, y0 + 138, w, 1, UI_LINE);
    for (int k = 0; k < i->n; k++, y += STEP) {
        name_m(s, x, y, i->line[k].what);
        ui_text_fit(s, v, y, x + w - v, &UI_M, i->line[k].text, UI_WHITE, UI_BLACK);
    }
    if (i->rating || i->color) {
        name_m(s, x, y, i->rating ? "RATING" : "COLOR");
        if (i->rating) { stars(s, v, y + 1, i->rating, UI_AMBER, UI_DIM); v += 96; }
        if (i->color) {                          /* its name only where there is room for all of it */
            ui_fill(s, v, y, UI_M.cap, UI_M.cap, i->rgb); v += UI_M.cap + UI_GAP;
            if (v + ui_text_w(&UI_M, i->color) <= x + w) ui_text(s, v, y, &UI_M, i->color, UI_WHITE, UI_BLACK);
        }
        y += STEP;
    }
    if (i->strip) { h -= STRIP + 2; strip(s, x, y0 + h + 1, w, i, UI_CYAN, UI_WHITE); }
    if (i->lists) h -= STEP;                     /* the last line is theirs, so nothing moves when they are found */
    if (i->lists > 0) {
        char l[160]; const int at = y0 + h - (i->strip ? -1 : 2); v = x + 28;
        in_lists(l, sizeof l, i, x + w - v, wide_m);
        name_m(s, x, at, "IN"); ui_text_fit(s, v, at, x + w - v, &UI_M, l, UI_WHITE, UI_BLACK);
    }
    const char *c = i->comment;
    if (y > y0 + 150 && !i->strip && !tight) y += 4;
    for (int k = 0; *c; k++, y += STEP, c = rest(c, n)) {
        if (y + UI_M.cap > y0 + h - 4) break;        /* no line left over the playlists */
        if (k == 2 || y + STEP + UI_M.cap > y0 + h - 6) { ui_text_fit(s, x, y, w, &UI_M, c, UI_GREY, UI_BLACK); break; }
        n = cut(c, w, wide_m); snprintf(a, sizeof a, "%.*s", n, c); ui_text(s, x, y, &UI_M, a, UI_GREY, UI_BLACK);
    }
}

/* -------------------------------- original -------------------------------- */
#define O_BG     UI_RGB(8, 11, 20)               /* as browser_original.c */
#define O_EDGE   UI_RGB(0, 150, 230)
#define O_TITLE  UI_RGB(255, 255, 255)
#define O_TEXT   UI_RGB(220, 228, 240)
#define O_DIM    UI_RGB(110, 120, 140)
#define O_VAL    UI_RGB(120, 210, 255)
#define O_ON     UI_RGB(90, 230, 120)
#define O_WARN   UI_RGB(255, 205, 60)
/* 5 x 7 letters, dots of z pixels; at most max letters: a longer text ends in two dots */
static int dots(const ui_surface *s, int x, int y, int z, const char *t, int max, uint16_t c)
{
    int n = (int)strlen(t);
    for (int i = 0; i < n && i < max; i++, x += 6 * z) {
        unsigned ch = n > max && i >= max - 2 ? '.' : (unsigned char)t[i];
        for (unsigned r = 0; r < 7; r++) {
            uint8_t bits = xz_pixel_font_row(ch, r);
            for (int k = 0; k < 5; k++) if (bits & (16 >> k)) ui_fill(s, x + k * z, y + (int)r * z, z, z, c);
        }
    }
    return x;
}
static int wide_o(const char *t) { return (int)strlen(t) * 12 - 2; }
void songinfo_original(const ui_surface *s, int x0, int y0, int w0, int h, const song_info *i)
{
    char a[128];
    int x = x0 + 12, w = w0 - 22, max = (w + 2) / 12, side = i->art ? ART + 12 : 0, tx = x + side, tmax = (w - side + 2) / 12, n = cut(i->name, w - side, wide_o), y = y0 + 148;
    ui_fill(s, x0, y0, w0, h, O_BG);
    if (i->art) cover(s, x, y0 + 3, i, UI_RGB(18, 26, 44), O_DIM);
    snprintf(a, sizeof a, "%.*s", n, i->name);
    dots(s, tx, y0 + (i->name[n] ? 10 : 24), 2, a, tmax, O_TITLE);
    if (i->name[n]) dots(s, tx, y0 + 32, 2, rest(i->name, n), tmax, O_TITLE);
    dots(s, tx, y0 + 58, 2, i->sub, tmax, O_VAL);
    ui_fill(s, x, y0 + 82, w, 1, O_EDGE);
    if (!i->track) {
        if (i->num[0]) { int u = dots(s, x, y0 + 96, 2, i->num, 11, O_TITLE) + 12; dots(s, u, y0 + 96, 2, i->unit, (x + w - u + 2) / 12, O_DIM); }
        else dots(s, x, y0 + 96, 2, i->note, max, O_TEXT);
        for (int k = 0; k < i->n; k++) dots(s, x, y0 + 96 + (k + 1) * STEP, 2, i->line[k].text, max, O_TEXT);
        return;
    }
    const char *const what[3] = { "BPM", "KEY", "TIME" }, *const val[3] = { i->bpm, i->keyt, i->time };
    static const int AT[3] = { 0, 102, 180 };
    for (int k = 0; k < 3; k++) {
        if (!val[k][0]) continue;
        dots(s, x + AT[k], y0 + 92, 2, what[k], 4, O_DIM);
        int z = strlen(val[k]) > 5 ? 2 : 3;
        dots(s, x + AT[k], y0 + (z == 3 ? 112 : 116), z, val[k], z == 3 ? 5 : 7, k == 1 ? O_ON : O_TITLE);
    }
    if (i->type[0]) { int z = 240 + wide_o(i->type) <= w ? 2 : 1; dots(s, x + w - (int)strlen(i->type) * 6 * z + z, y0 + (z == 2 ? 92 : 99), z, i->type, 5, O_TEXT); }
    ui_fill(s, x, y0 + 140, w, 1, O_EDGE);
    for (int k = 0; k < i->n; k++, y += STEP) { dots(s, x, y, 2, i->line[k].what, 6, O_DIM); dots(s, x + 84, y, 2, i->line[k].text, max - 7, O_TEXT); }
    if (i->rating || i->color) {
        int v = x + 84;
        dots(s, x, y, 2, i->rating ? "RATING" : "COLOR", 6, O_DIM);
        if (i->rating) { stars(s, v, y, i->rating, O_WARN, O_DIM); v += 99; }
        if (i->color) { ui_fill(s, v, y, 14, 14, i->rgb); if (v + 22 + wide_o(i->color) <= x + w) dots(s, v + 22, y, 2, i->color, 6, O_TEXT); }
        y += STEP;
    }
    if (i->strip) { h -= STRIP + 2; strip(s, x, y0 + h + 1, w, i, O_EDGE, O_TITLE); }
    const char *c = i->comment;
    if (y > y0 + 150 && !i->strip) y += 4;
    for (int k = 0; *c; k++, y += STEP, c = rest(c, n)) {
        if (y + 14 > y0 + h - 4) break;
        if (k == 2 || y + STEP + 14 > y0 + h - 6) { dots(s, x, y, 2, c, max, O_VAL); break; }
        n = cut(c, w, wide_o); snprintf(a, sizeof a, "%.*s", n, c); dots(s, x, y, 2, a, max, O_VAL);
    }
}

/* ------------------------- wide, both looks ------------------------------- *
 * The song beside its cover, in one block of 90 rows or more: title and artist on the left, the numbers on the right, the
 * rest under them. From 200 rows on the cover is twice as big, the title in large letters, the rest in two columns below. */
#define BIG (2 * ART)
volatile int songinfo_art = 2;
static const struct wide { uint16_t ground, line, title, sub, what, text, key, says, hole, note, star, dot; } WIDE[2] = {
    { UI_BLACK, UI_LINE, UI_WHITE, UI_GREY, UI_GREY, UI_WHITE, UI_WHITE, UI_GREY, UI_RGB(24, 26, 32), UI_DIM, UI_AMBER, UI_DIM },
    { O_BG, O_EDGE, O_TITLE, O_VAL, O_DIM, O_TEXT, O_ON, O_VAL, UI_RGB(18, 26, 44), O_DIM, O_WARN, O_DIM } };
enum { SMALL, PLAIN, LARGE };
static int wide_l(const char *t) { return ui_text_w(&UI_L, t); }
static int wide_ol(const char *t) { return (int)strlen(t) * 18 - 3; }
static int put(const ui_surface *s, int old, int size, int x, int y, int w, const char *t, uint16_t c)      /* at most w wide; returns the x after it */
{
    static const ui_font *const F[3] = { &UI_S, &UI_M, &UI_L };
    int z = size == LARGE ? 3 : 2;
    if (w < 24) return x;
    return old ? dots(s, x, y, z, t, (w + z) / (6 * z), c) : ui_text_fit(s, x, y, w, F[size], t, c, UI_BLACK);
}
void songinfo_type(song_info *i, const char *path)
{
    const char *e = strrchr(path, '.'); size_t n = e ? strlen(++e) : 0;
    if (!n || n >= sizeof i->type || strspn(e, "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ") != n) return;
    for (size_t k = 0; k <= n; k++) i->type[k] = (char)(e[k] >= 'a' && e[k] <= 'z' ? e[k] - 32 : e[k]);
}
static uint16_t blend(uint16_t a, uint16_t b) { return (uint16_t)((a & b) + (((a ^ b) & 0xf7de) >> 1)); }       /* half of each */
static void cover_big(const ui_surface *s, int x, int y, const song_info *i)      /* twice as wide and high, the dots between are halfway */
{
    const int off = (COVER_PX - ART) / 2;
    if (x < 0 || y < 0 || x + BIG > s->w || y + BIG > s->h) return;
    for (int r = 0; r < BIG; r++) {
        const uint16_t *a = i->px + (r / 2 + off) * COVER_PX + off, *b = r & 1 ? a + COVER_PX : a; uint16_t *o = s->px + (y + r) * s->w + x;
        for (int c = 0; c < ART; c++) { uint16_t v = blend(a[c], b[c]); o[2 * c] = v; o[2 * c + 1] = blend(v, blend(a[c + 1], b[c + 1])); }
    }
}
/* t on at most n lines; returns how many it took */
static int lines(const ui_surface *s, int old, int size, int x, int y, int w, int step, int n, const char *t, uint16_t c)
{
    int (*wide)(const char *) = old ? size == LARGE ? wide_ol : wide_o : size == LARGE ? wide_l : wide_m;
    char a[128]; int k = 0;
    for (; k < n && *t; k++, y += step) {
        int m = cut(t, w, wide);
        if (k == n - 1 || !t[m]) { put(s, old, size, x, y, w, t, c); return k + 1; }
        snprintf(a, sizeof a, "%.*s", m, t); put(s, old, size, x, y, w, a, c); t = rest(t, m);
    }
    return k;
}
static int mark(const ui_surface *s, const struct wide *c, int x, int y, int end, const song_info *i)      /* stars, then its colour */
{
    if (i->rating && x + 89 <= end) { stars(s, x, y, i->rating, c->star, c->dot); x += 96; }
    if (i->color && x + 14 <= end) { ui_fill(s, x, y, 14, 14, i->rgb); x += 14; }
    return x;
}
void songinfo_wide(const ui_surface *s, int x0, int y0, int w0, int h, const song_info *i)
{
    const struct wide *c = &WIDE[0];
    const char *const what[3] = { "BPM", "KEY", "TIME" }, *const val[3] = { i->bpm, i->keyt, i->time };
    static const int AT[3] = { 0, 122, 220 };
    int big = h >= 200, art = !i->art ? 0 : big && songinfo_art != 1 ? BIG : ART, x = x0 + 10, end = x0 + w0 - UI_PAD, tx = x + (art ? art + 14 : 0), y = y0 + (big ? 22 : 9), nx, ny, n;
    int right = big ? tx : end - 340, tw = (big ? end : right - 14) - tx, step = big ? 30 : 21;
    ui_fill(s, x0, y0, w0, h, c->ground);
    if (art == BIG && i->pic) cover_big(s, x, y0 + 12, i);
    else if (art) { ui_fill(s, x, y0 + (big ? 12 : (h - ART) / 2), art, art, c->hole); cover(s, x + (art - ART) / 2, y0 + (big ? 12 : (h - ART) / 2) + (art - ART) / 2, i, c->hole, c->note); }
    n = lines(s, 0, big ? LARGE : PLAIN, tx, y, tw, step, 2, i->name, c->title); y += n * step;
    put(s, 0, PLAIN, tx, y, tw, i->sub, c->sub); y += 21;
    if (!i->track) { put(s, 0, PLAIN, tx, y, tw, i->note[0] ? i->note : i->num, c->text); return; }
    ny = y0 + (big ? 112 : 7);
    for (int k = 0; k < 3; k++) {
        if (!val[k][0]) continue;
        nx = right + AT[k]; int gap = (k < 2 ? AT[k + 1] : 340) - AT[k];
        put(s, 0, SMALL, nx, ny, gap, what[k], c->what);
        put(s, 0, wide_l(val[k]) > gap - 8 ? PLAIN : LARGE, nx, ny + 17, gap - 8, val[k], k == 1 ? c->key : c->title);
    }
    if (i->type[0]) put(s, 0, SMALL, right + 290, ny, 50, i->type, c->text);
    if (!big) {                                      /* low: one line for each of the most useful, all of them short */
        const char *genre = "", *album = "";
        for (int k = 0; k < i->n; k++) { if (!strcmp(i->line[k].what, "GENRE")) genre = i->line[k].text; if (!strcmp(i->line[k].what, "ALBUM")) album = i->line[k].text; }
        if (y + 14 <= y0 + h - 4) put(s, 0, PLAIN, tx, y, tw, album, c->what);
        nx = mark(s, c, right, y0 + 51, end, i);
        if (*genre) put(s, 0, PLAIN, nx > right ? nx + 10 : right, y0 + 51, end - (nx > right ? nx + 10 : right), genre, c->text);
        put(s, 0, PLAIN, right, y0 + 72, end - right, i->comment, c->says);
        return;
    }
    ui_fill(s, x, y0 + 174, end - x, 1, c->line);
    int mid = x + (end - x) / 2 + 10, name = 66;
    y = y0 + 188;
    for (int k = 0; k < i->n && k < 3; k++, y += STEP) { put(s, 0, SMALL, x, y + UI_M.cap - UI_S.cap, name, i->line[k].what, c->what); put(s, 0, PLAIN, x + name, y, mid - 20 - x - name, i->line[k].text, c->text); }
    if ((i->rating || i->color) && y + 14 <= y0 + h) { put(s, 0, SMALL, x, y + UI_M.cap - UI_S.cap, name, i->rating ? "RATING" : "COLOR", c->what); mark(s, c, x + name, y, mid, i); }
    lines(s, 0, PLAIN, mid, y0 + 188, end - mid, STEP, i->lists ? 2 : 3, i->comment, c->says);          /* the third line is the playlists', so nothing moves when they are found */
    if (i->lists > 0) {
        char l[160]; in_lists(l, sizeof l, i, end - mid - 28, wide_m); y = y0 + 188 + 2 * STEP;
        put(s, 0, SMALL, mid, y + UI_M.cap - UI_S.cap, 28, "IN", c->what); put(s, 0, PLAIN, mid + 28, y, end - mid - 28, l, c->text);
    }
}
/* ------------------------- in a view: the text, its cover right of it ------------------------------- */
static const char *of(const song_info *i, const char *what) { for (int k = 0; k < i->n; k++) if (!strcmp(i->line[k].what, what)) return i->line[k].text; return ""; }
static void in_all(char *o, size_t cap, const song_info *i, int w, int old) { *o = 0; if (i->lists > 0) { snprintf(o, cap, "IN "); in_lists(o + 3, cap - 3, i, w - 34, old ? wide_o : wide_m); } }
void songinfo_deck(const ui_surface *s, int x0, int y0, int w0, int h, const song_info *i, int old, int side, int less)
{
    const struct wide *c = &WIDE[old = !!old]; char in[160];
    const char *const what[3] = { "BPM", "KEY", "TIME" }, *const val[3] = { i->bpm, i->keyt, i->time }, *genre = of(i, "GENRE"), *album = of(i, "ALBUM");
    const int less_h = h < 92, y1 = y0 + (less_h ? 5 : 7), y2 = y0 + (less_h ? 20 : 24), y3 = y0 + (less_h ? 45 : 51), y4 = y0 + (less_h ? 66 : 72);
    int wide = w0 >= 640, x = x0 + 10, end = x0 + w0 - UI_PAD, tend = end - (i->art ? ART + 14 : 0), right = end - side - 340, tw = (wide ? right - 14 : tend) - x, y = y0 + (less_h ? 6 : 9), nx, last = y0 + h - 16;
    ui_fill(s, x0, y0, w0, h, c->ground);
    if (i->art) { int at = y0 + (wide ? (h - ART) / 2 : 9); ui_fill(s, end - ART, at, ART, ART, c->hole); cover(s, end - ART, at, i, c->hole, c->note); }
    y += 21 * lines(s, old, PLAIN, x, y, tw, 21, 2, i->name, c->title);
    put(s, old, PLAIN, x, y, tw, i->sub, c->sub); y += 21;
    if (!i->track) { if (y <= last) put(s, old, PLAIN, x, y, tw, i->note[0] ? i->note : i->num, c->text); return; }
    if (wide) {
        static const int AT[4] = { 0, 122, 220, 340 };
        if (y <= last) put(s, old, PLAIN, x, y, tw, album, c->what);
        for (int k = 0; k < 3; k++) {
            if (!val[k][0]) continue;
            int gap = AT[k + 1] - AT[k] - 8 - (k == 2) * 42;
            put(s, old, SMALL, right + AT[k], y1, gap, what[k], c->what);
            put(s, old, (old ? wide_ol : wide_l)(val[k]) > gap ? PLAIN : LARGE, right + AT[k], y2, gap, val[k], k == 1 ? c->key : c->title);
        }
        if (i->type[0]) put(s, old, SMALL, right + 290, y1, 50, i->type, c->text);
        nx = mark(s, c, right, y3, tend, i); nx = nx > right ? nx + 10 : right;
        put(s, old, PLAIN, nx, y3, tend - nx, genre, c->text);
        in_all(in, sizeof in, i, tend - right - less, old);
        put(s, old, PLAIN, right, y4, tend - right - less, i->comment[0] ? i->comment : in, c->says);
        return;
    }
    /* a column: the numbers in one line, then as much as there are lines for, what helps to choose first */
    for (int k = 0, at = x; k < 3; k++) if (val[k][0]) { put(s, old, PLAIN, at, y, tend - at, val[k], k == 1 ? c->key : c->title); at += (old ? wide_o : wide_m)(val[k]) + 16; }
    y += 21;
    int left = y <= last ? (last - y) / 21 + 1 : 0;
#define BESIDE (i->art && y < y0 + 9 + ART + 4 ? ART + 14 : 0)
#define ROOM (end - x - BESIDE - (y + 21 > last ? less : 0))
    in_all(in, sizeof in, i, end - x - less, old);
    if ((genre[0] || i->rating || i->color) && left > 0) { nx = mark(s, c, x, y, x + ROOM, i); nx = nx > x ? nx + 10 : x; put(s, old, PLAIN, nx, y, x + ROOM - nx, genre, c->text); y += 21; left--; }
    if (i->comment[0] && left > 0) { int n = lines(s, old, PLAIN, x, y, end - x - BESIDE - less, 21, left > 3 ? left - 2 : left > 1 ? left - (in[0] != 0) : 1, i->comment, c->says); y += 21 * n; left -= n; }
    if (in[0] && left > 0) { put(s, old, PLAIN, x, y, ROOM, in, c->says); y += 21; left--; }
    if (album[0] && left > 0) put(s, old, PLAIN, x, y, ROOM, album, c->what);
#undef ROOM
#undef BESIDE
}
