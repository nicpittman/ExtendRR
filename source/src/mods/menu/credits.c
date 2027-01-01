/* credits.c -- ExtendRR: MODS menu > More > Credits: who made this, and whose work is in it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of page.h: only to read. PUSH goes on to the whole licence (GNU GPL 3), then to those of the work of others, and back to the
 * names; TURN scrolls, a quick turn goes from heading to heading. Nothing closes it but BACK. The names are those of README.md (Credits) and THIRD_PARTY_NOTICES.md; whoever is added there is
 * added here. The product's own name is XRR_PRODUCT in core/xrr.h and nowhere else.
 */
#include <stdio.h>
#include <string.h>
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "licence_text.h"
#include "../../ask/page.h"

#define BY    "Nic Pittman (pco2.io),"
#define BUILT "built on RRMODS by Johan Li and contributors"
static const char *const WHO[][2] = {
    { "Asis Aziz (asis2-debug)", "noise riser" },
    { "XZ Mods by OpticMystic", "library, waveform" },
    { "dr_flac by David Reid", "FLAC files" },
    { "TJpgDec by ChaN", "covers" },
    { "doomgeneric, id Software", "DOOMRR" },
    { "Inter, JetBrains Mono", "fonts" },
    { "Claude, Codex, Ergo, Kimi", "help with development" },
};
#define N_WHO ((int)(sizeof WHO / sizeof *WHO))

/* ---- the licences: 0 = the names, 1 = ours, 2 = those of the work of others ---- */
#define MOST 1700                                /* lines: the narrow menu needs the most, 1,250 for ours */
#define LONG 150                                 /* letters in a line on the screen */
static struct { uint16_t part, at; uint8_t n; } L[MOST];         /* a line: letters `at` to at + n of a part; n = 0: a gap */
static int g_view, g_n, g_w, g_top, g_see = 1;   /* g_w: the width the lines were made for, 0 = make them */
static const licence_part *text(void) { return g_view == 2 ? xrr_licences_other : xrr_licence; }
static int letters(char kind) { return kind == 'H' ? PEN_VALUE : PEN_TEXT; }
static void line(int part, int at, int n) { if (g_n < MOST) { L[g_n].part = (uint16_t)part; L[g_n].at = (uint16_t)at; L[g_n].n = (uint8_t)n; g_n++; } }
static void make(const page_pen *p)
{
    const int space = p->text_w(PEN_TEXT, "a a") - p->text_w(PEN_TEXT, "aa"), room = p->w - UI_SCROLL - 10;
    g_n = 0; g_w = p->w;
    for (int k = 0; text()[k].text; k++) {
        const char *t = text()[k].text; const int pen = letters(text()[k].kind); int from = 0, end = 0, w = 0; char b[LONG];
        if (g_n && L[g_n - 1].n && text()[k].kind != 'T') line(k, 0, 0);
        for (int at = 0; t[at]; ) {              /* a word at a time: its width is the sum, there is no kerning */
            int n = (int)strcspn(t + at, " "), wide;
            snprintf(b, sizeof b, "%.*s", n, t + at); wide = p->text_w(pen, b);
            if (end > from && (w + space + wide > room || at + n - from >= LONG)) { line(k, from, end - from); from = at; w = 0; }
            if (!w && wide > room) {             /* an address that is longer than a line: it goes on in the next one */
                while (n > 1 && p->text_w(pen, b) > room) b[--n] = 0;
                line(k, at, n); from = end = at += n; continue;
            }
            w += (w ? space : 0) + wide; end = at + n; at = end + (t[end] == ' ');
        }
        if (end > from) line(k, from, end - from);
        if (text()[k].kind == 'T') line(k, 0, 0);
    }
    if (g_top > g_n - g_see) g_top = g_n > g_see ? g_n - g_see : 0;
}
static void draw_licence(const page_pen *p)
{
    const ui_surface s = { p->px, p->stride, p->y + p->h }; const int h = p->w > 400 ? 23 : 18; const uint16_t bg = p->c[PC_BG];
    int y = p->y + (p->w > 400 ? 28 : 22), last; char b[LONG];
    if (g_w != p->w) make(p);
    g_see = (p->y + p->h - y - 4) / h; last = g_n - g_see;
    snprintf(b, sizeof b, "%d %%", last > 0 ? g_top * 100 / last : 100);
    p->text(p->x + p->w - p->text_w(PEN_SMALL, b), p->y + 2, PEN_SMALL, b, p->c[PC_DIM], bg);
    p->text(p->x, p->y + 2, PEN_SMALL, g_view == 1 ? "The licence of " XRR_PRODUCT ": GNU GPL 3 or later" : "The licences of the work of others in it", p->c[PC_DIM], bg);
    p->fill(p->x, y - 5, p->w, 1, p->c[PC_LINE]);
    for (int i = 0; i < g_see && g_top + i < g_n; i++) {
        const int k = g_top + i; const licence_part *a = &text()[L[k].part];
        if (!L[k].n) continue;
        snprintf(b, sizeof b, "%.*s", L[k].n, a->text + L[k].at);
        p->text(p->x, y + 4 + i * h - (p->cap(letters(a->kind)) - p->cap(PEN_TEXT)), letters(a->kind), b, p->c[a->kind == 'S' ? PC_DIM : PC_TEXT], bg);
    }
    if (g_n > g_see) ui_scroll(&s, p->x + p->w - UI_SCROLL, y, g_see * h, g_top, g_see, g_n);
}

/* ---- keys ---- */
static void to(int view) { g_view = view; g_top = 0; g_w = 0; }
static void page_open(void) { to(0); }
static int page_turn(int d, int fast)            /* fast: from heading to heading */
{
    int at = g_top + d * 2, last = g_n > g_see ? g_n - g_see : 0;
    if (!g_view) return 0;
    if (fast) for (at = g_top + d; at > 0 && at < last && !(L[at].n && text()[L[at].part].kind == 'H'); at += d) { }
    at = at < 0 ? 0 : at > last ? last : at;
    if (at == g_top) return 0;
    g_top = at; return 1;
}
static int page_push(void) { to((g_view + 1) % 3); return 1; }
static int page_back(void) { if (!g_view) return 0; to(0); return 1; }
static void keys(const char *w[3]) { w[0] = g_view ? "scroll" : NULL; w[1] = g_view == 0 ? "read the licence" : g_view == 1 ? "the others" : "the names"; w[2] = g_view ? "credits" : "back"; }
static void draw(const page_pen *p)
{
    if (g_view) { draw_licence(p); return; }
    const uint16_t bg = p->c[PC_BG]; const int cap = p->cap(PEN_TEXT), small = p->cap(PEN_SMALL); int half = 0;
    int y = p->y + 4, x = p->text(p->x, y, PEN_VALUE, XRR_PRODUCT, p->c[PC_TEXT], bg), left = p->y + p->h - 4;
    p->text(x + 10, y + p->cap(PEN_VALUE) - small, PEN_SMALL, XRR_VERSION, p->c[PC_DIM], bg);
    y += p->cap(PEN_VALUE) + 12;
    if (p->text_w(PEN_SMALL, BY " " BUILT) <= p->w) { p->text(p->x, y, PEN_SMALL, BY " " BUILT, p->c[PC_TEXT], bg); y += small; }
    else { p->text(p->x, y, PEN_SMALL, BY, p->c[PC_TEXT], bg); p->text(p->x, y + small + 8, PEN_SMALL, BUILT, p->c[PC_TEXT], bg); y += 2 * small + 8; }
    y += 12; p->fill(p->x, y, p->w, 1, p->c[PC_LINE]); y += 12;
    left -= small;                               /* the last line stands at the bottom; what PUSH does is in the foot */
    int step = (left - 12 - y) / N_WHO;
    if (step > cap + 16) step = cap + 16;
    for (int i = 0; i < N_WHO; i++) { int w = p->text_w(PEN_SMALL, WHO[i][0]); if (w > half) half = w; }
    half += p->x + (p->w > 400 ? 40 : 16);
    for (int i = 0; i < N_WHO; i++, y += step) {
        p->text(p->x, y, PEN_SMALL, WHO[i][0], p->c[PC_TEXT], bg);
        p->text(half, y, PEN_SMALL, WHO[i][1], p->c[PC_DIM], bg);
    }
    p->text(p->x, left, PEN_SMALL, "Free software: GNU GPL 3 or later. No warranty", p->c[PC_DIM], bg);
}
const menu_page xrr_credits_page = { "Credits", page_open, NULL, page_turn, page_push, page_back, NULL, keys, draw, NULL, NULL };
