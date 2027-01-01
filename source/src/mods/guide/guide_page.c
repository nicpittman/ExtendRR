/* guide_page.c -- ExtendRR: MODS menu > More > Guide: the page (see guide.h, ask/page.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Three steps: the chapters, what a chapter has, the text. TURN moves or scrolls, PUSH opens and in a text goes on to the next one, BACK
 * goes one step back. It opens again where it was. Opened from a row of the menu (xrr_guide_at) it shows that text, and BACK leaves it:
 * the place where one was reading stays as it was. The lines are made for the width there is, so none can be too long.
 */
#include <stdio.h>
#include <string.h>
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "../../ask/page.h"
#include "../../ask/settings.h"
#include "guide.h"

#define LINES   140
#define WORDS   110                              /* letters in a line on the screen */
#define MAX_CH  16
#define MAX_EN  40
#define TOP     22                               /* below the line that says where we are; 28 over the whole screen */

enum { CHAPTERS, ENTRIES, TEXT };
static struct place { int view, ch, en, top, line; } N, D, *P = &N;      /* ch: a chapter of the list; en: an entry of the chapter; top: of the list on the screen; line: of the text */
static int g_ask = -1;                           /* xrr_guide_at: this entry */

/* ---- what there is, by its place in the table ---- */
static int g_ch[MAX_CH], g_nch, g_en[MAX_EN], g_nen;
static void entries(const char *chapter)
{
    g_nen = 0;
    for (int e = 0; xrr_guide_text[e].chapter && g_nen < MAX_EN; e++) if (!strcmp(xrr_guide_text[e].chapter, chapter) && guide_there(e)) g_en[g_nen++] = e;
}
static void chapters(void)                       /* one without a text is not there */
{
    g_nch = 0;
    for (int c = 0; xrr_guide_chapters[c].name && g_nch < MAX_CH; c++) { entries(xrr_guide_chapters[c].name); if (g_nen) g_ch[g_nch++] = c; }
}
static void enter(int ch) { P->ch = ch < 0 ? 0 : ch >= g_nch ? g_nch - 1 : ch; if (g_nch) entries(xrr_guide_chapters[g_ch[P->ch]].name); else g_nen = 0; if (P->en >= g_nen) P->en = g_nen ? g_nen - 1 : 0; }

/* ---- a text as lines ---- */
enum { L_TEXT, L_HEAD, L_KEY, L_MORE, L_WAY, L_DIM, L_GAP };      /* KEY: the first `bold` letters are the button; MORE: goes on below it */
static struct { uint8_t kind, bold; char t[WORDS]; } L[LINES];
static int g_n, g_w, g_see = 1;                  /* lines; the width they were made for, 0 = make them; how many can be seen */
static page_pen g_pen; static const page_pen *Q = &g_pen;      /* the last one it was drawn with */

static void put(int kind, int bold, const char *t, int n)
{
    if (g_n >= LINES) return;
    L[g_n].kind = (uint8_t)kind; L[g_n].bold = (uint8_t)bold;
    snprintf(L[g_n].t, WORDS, "%.*s", n, t); g_n++;
}
static int loud(void) { return Q->w > 400 ? PEN_TEXT : PEN_VALUE; }      /* the button: its cap is enough where all is large */
#define CAP_IN 5                                 /* a button stands on a slate cap, like a key: so much of it left and right of the word */
static void button(char *b, size_t cap, const char *t, int bold) { snprintf(b, cap, "%.*s", bold && t[bold - 1] == ':' ? bold - 1 : bold, t); }
static int inset(void) { return Q->w > 400 ? 20 : 12; }
static int wide(int kind, int bold, const char *t)       /* how wide it is on the screen */
{
    char b[WORDS];
    if (kind != L_KEY) return Q->text_w(kind == L_DIM ? PEN_SMALL : PEN_TEXT, t) + (kind == L_MORE ? inset() : 0);
    button(b, sizeof b, t, bold);
    return Q->text_w(loud(), b) + 2 * CAP_IN + 6 + Q->text_w(PEN_TEXT, t + (t[bold] == ' ' ? bold + 1 : bold));
}
static void wrap(int kind, int bold, const char *t, int room)
{
    while (*t) {
        int fits = 0, end = 0; char b[WORDS];
        for (int i = 0; ; i++) {
            if ((t[i] && t[i] != ' ') || (kind == L_KEY && i < bold)) continue;
            if (i >= WORDS) break;
            snprintf(b, sizeof b, "%.*s", i, t);
            if (wide(kind, bold, b) > room && fits) break;
            fits = 1; end = i;
            if (!t[i]) break;
        }
        if (!end) end = (int)strcspn(t, " ") < WORDS ? (int)strcspn(t, " ") : WORDS - 1;
        put(kind, kind == L_KEY ? bold : 0, t, end);
        t += end; while (*t == ' ') t++;
        if (kind == L_KEY) { kind = L_MORE; bold = 0; }
    }
}
static void part(const char *head, const char *text)     /* "* BUTTON: what it does" or plain words, a line each */
{
    char t[480]; int first = 1;
    for (const char *p = text; p; ) {
        if (!guide_line(&p, t, sizeof t) || !t[0]) continue;
        if (first && g_n) put(L_GAP, 0, "", 0);
        if (first && head) put(L_HEAD, 0, head, (int)strlen(head));
        first = 0;
        char *colon = strstr(t, ": ");
        if (t[0] != '*' || !colon) { wrap(L_TEXT, 0, t, Q->w - 10); continue; }
        int bold = (int)(colon - t) - 2;
        memmove(t, t + 2, (size_t)bold); memmove(t + bold, colon + 1, strlen(colon));      /* "BUTTON what it does" */
        wrap(L_KEY, bold, t, Q->w - 10);
    }
}
static void ways(const char *rows)               /* where its settings are, what they say now, and what else there is */
{
    char t[480], v[40]; int first = 1;
    for (int k = 0, r; (r = guide_row(rows, k)) != -1; k++) {
        if (r < 0) continue;
        if (first) { put(L_GAP, 0, "", 0); put(L_HEAD, 0, "IN THE MENU", 11); first = 0; }
        guide_path(r, t, sizeof t);
        wrap(L_WAY, 0, t, Q->w - 10);
        if (set_door(r) || set_usable(r) <= 0 || set_kind(r) == ROW_DO || set_kind(r) == ROW_OPEN) continue;
        set_text(r, -1, v, sizeof v);
        size_t w = (size_t)snprintf(t, sizeof t, "Now: %s", v);
        for (int c = 0, n = set_max(r) ? 0 : set_choices(r); c < n && w + 44 < sizeof t; c++) { set_text(r, c, v, sizeof v); w += (size_t)snprintf(t + w, sizeof t - w, "%s%s", c ? ", " : ".  There is: ", v); }
        wrap(L_DIM, 0, t, Q->w - 10);
    }
}
static void make(void)
{
    const guide_entry *g = &xrr_guide_text[g_en[P->en]];
    g_n = 0; g_w = Q->w;
    part(NULL, g->what); part("USE IT", g->use); part("OFF AND OUT", g->out); ways(g->rows);
}

/* ---- keys ---- */
static int to(int *at, int d, int last)
{
    int go = *at + d; go = go > last ? last : go; go = go < 0 ? 0 : go;
    if (go == *at) return 0;
    *at = go; return 1;
}
static int page_turn(int d, int fast)
{
    if (P->view == TEXT) return to(&P->line, d * (fast ? 6 : 2), g_n - g_see);
    if (fast) d *= 3;
    if (P->view == ENTRIES) return to(&P->en, d, g_nen - 1);
    return to(&P->ch, d, g_nch - 1);
}
static int page_push(void)
{
    if (!g_nch) return 0;
    if (P->view == CHAPTERS) { P->en = P->top = 0; enter(P->ch); P->view = ENTRIES; return 1; }
    if (P->view == TEXT) {                       /* the next one, also over the end of a chapter */
        if (P->en + 1 < g_nen) P->en++; else if (P->ch + 1 < g_nch) { P->en = 0; enter(P->ch + 1); } else return 0;
    }
    P->view = TEXT; P->line = 0; g_w = 0;
    return 1;
}
static int page_back(void)
{
    if (P == &D || P->view == CHAPTERS) return 0;
    P->view--; P->top = 0;
    return 1;
}
int xrr_guide_at(int row) { g_ask = guide_for(row); return g_ask >= 0; }
static void page_open(void)
{
    g_w = 0;
    chapters();
    P = &N;
    if (g_ask >= 0) for (int c = 0; c < g_nch; c++) if (!strcmp(xrr_guide_chapters[g_ch[c]].name, xrr_guide_text[g_ask].chapter)) {
        P = &D; memset(&D, 0, sizeof D); D.view = TEXT; D.ch = c; entries(xrr_guide_chapters[g_ch[c]].name);
        for (int e = 0; e < g_nen; e++) if (g_en[e] == g_ask) D.en = e;
    }
    g_ask = -1;
    enter(P->ch);
}
static void page_close(void) { P = &N; }
static void page_keys(const char *w[3])
{
    int last = P->ch + 1 >= g_nch && P->en + 1 >= g_nen;
    w[0] = !g_nch ? NULL : P->view != TEXT ? "choose" : g_n > g_see ? "scroll" : NULL;
    w[1] = !g_nch ? NULL : P->view != TEXT ? "open" : last ? NULL : "next";
    w[2] = P == &D || P->view == CHAPTERS ? "back" : P->view == TEXT ? "topics" : "chapters";
}

/* ---- drawing ---- */
static ui_surface S;
static int top_line(const char *a, const char *b, int at, int n)         /* where we are. Returns the ground's first line below it */
{
    char t[24]; const page_pen *p = Q; int y = p->y + 2;
    snprintf(t, sizeof t, "%d of %d", at, n);
    p->text(p->x + p->w - p->text_w(PEN_SMALL, t), y, PEN_SMALL, t, p->c[PC_DIM], p->c[PC_BG]);
    int x = a ? p->text(p->x, y, PEN_SMALL, a, p->c[PC_DIM], p->c[PC_BG]) + 6 : p->x;
    if (a) x = p->text(x, y, PEN_SMALL, ">", p->c[PC_DIM], p->c[PC_BG]) + 6;
    p->text(x, y, PEN_SMALL, b, p->c[PC_TEXT], p->c[PC_BG]);
    y = p->y + (p->w > 400 ? TOP + 6 : TOP);
    p->fill(p->x, y - 5, p->w, 1, p->c[PC_LINE]);
    return y;
}
static void its_button(int e, char *o, size_t n)                         /* the first button a text asks the table for, "* {=Search}: ": what to press, without opening it */
{
    char t[480]; const char *p = xrr_guide_text[e].use, *colon;
    o[0] = 0;
    while (p) {
        const char *raw = p[0] == '[' ? strchr(p, ']') + 2 : p;
        if (!guide_line(&p, t, sizeof t) || strncmp(raw, "* {=", 4) || !(colon = strstr(t, ": "))) continue;
        snprintf(o, n, "%.*s", (int)(colon - t) - 2, t + 2);
        return;
    }
}
static void list(int y, int n, int cur, int *top, int side)               /* side: a word about each, from there on; 0 = none, but the button at the right, as the menu has it */
{
    const page_pen *p = Q; const int big = p->w > 400, h = big ? 28 : 21, rows = (p->y + p->h - y) / h, bar = n > rows, w = p->w - (bar ? UI_SCROLL + 5 : 0);
    *top = ui_window(*top, cur, rows, n);
    for (int i = 0; i < rows && *top + i < n; i++) {
        int k = *top + i, at = y + i * h, c = p->cap(PEN_TEXT), c2 = p->cap(PEN_SMALL);
        ui_ink in = ui_row(&S, p->x - 6, at, w + 6, h, k == cur ? UI_SELECTED : UI_IDLE, 1);
        int x = p->text(p->x, at + (h - 1 - c) / 2, PEN_TEXT, side ? xrr_guide_chapters[g_ch[k]].name : xrr_guide_text[g_en[k]].title, in.text, in.bg);
        if (side) p->text(p->x + side, at + (h - 1 - c2) / 2, PEN_SMALL, xrr_guide_chapters[g_ch[k]].what, in.sub, in.bg);
        else {
            char b[40]; its_button(g_en[k], b, sizeof b);
            int right = p->x + w - 8 - p->text_w(PEN_SMALL, b);
            if (right > x + 10) p->text(right, at + (h - 1 - c2) / 2, PEN_SMALL, b, in.sub, in.bg);
        }
    }
    if (bar) ui_scroll(&S, p->x + p->w - UI_SCROLL, y, rows * h - 2, *top, rows, n);
}
static int side(void)
{
    int w = 0;
    for (int c = 0; c < g_nch; c++) { int n = Q->text_w(PEN_TEXT, xrr_guide_chapters[g_ch[c]].name); if (n > w) w = n; }
    return w + (Q->w > 400 ? 30 : 12);
}
static void draw_text(int y)
{
    const page_pen *p = Q; const int h = p->w > 400 ? 23 : 18, cap = p->cap(PEN_TEXT); const uint16_t bg = p->c[PC_BG], fg = p->c[PC_TEXT], dim = p->c[PC_DIM];
    char b[WORDS];
    g_see = (p->y + p->h - y - 4) / h;
    if (g_w != p->w) { make(); if (P->line > g_n - g_see) P->line = g_n > g_see ? g_n - g_see : 0; }
    for (int i = 0; i < g_see && P->line + i < g_n; i++) {
        int k = P->line + i, at = y + 4 + i * h, low = at + cap - p->cap(PEN_SMALL), x = p->x;
        const char *t = L[k].t;
        switch (L[k].kind) {
        case L_GAP:  break;
        case L_HEAD: p->text(x, low, PEN_SMALL, t, dim, bg); break;
        case L_DIM:  p->text(x, at, PEN_SMALL, t, dim, bg); break;
        case L_WAY:  p->text(x, at, PEN_TEXT, t, fg, bg); break;
        case L_MORE: p->text(x + inset(), at, PEN_TEXT, t, fg, bg); break;
        case L_KEY:
            button(b, sizeof b, t, L[k].bold);
            p->fill(x, at - 3, p->text_w(loud(), b) + 2 * CAP_IN, cap + 6, p->c[PC_LINE]);
            x = p->text(x + CAP_IN, at, loud(), b, fg, p->c[PC_LINE]) + CAP_IN + 6;
            p->text(x, at, PEN_TEXT, t + L[k].bold + (t[L[k].bold] == ' '), fg, bg); break;
        default:     p->text(x, at, PEN_TEXT, t, fg, bg);
        }
    }
    if (g_n > g_see) ui_scroll(&S, p->x + p->w - UI_SCROLL, y, g_see * h, P->line, g_see, g_n);
}
static void draw(const page_pen *p)
{
    g_pen = *p; S = (ui_surface){ p->px, p->stride, p->y + p->h };
    if (!g_nch) { p->text(p->x, p->y + 8, PEN_TEXT, "Nothing to say in this build", p->c[PC_DIM], p->c[PC_BG]); return; }
    const char *ch = xrr_guide_chapters[g_ch[P->ch]].name;
    if (P->view == CHAPTERS) list(top_line(NULL, "Guide", P->ch + 1, g_nch), g_nch, P->ch, &P->top, side());
    else if (P->view == ENTRIES) list(top_line(NULL, ch, P->en + 1, g_nen), g_nen, P->en, &P->top, 0);
    else draw_text(top_line(ch, xrr_guide_text[g_en[P->en]].title, P->en + 1, g_nen));
}
static const char *page_row(void) { return !g_nch ? "" : P->view == CHAPTERS ? xrr_guide_chapters[g_ch[P->ch]].name : g_nen ? xrr_guide_text[g_en[P->en]].title : ""; }
const menu_page xrr_guide_page = { "Guide", page_open, page_close, page_turn, page_push, page_back, NULL, page_keys, draw, NULL, NULL, NULL, NULL, page_row };
