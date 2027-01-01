/* ui.c -- ExtendRR: drawing for everything on our plane (see ui.h, theme.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "ui.h"
#include <string.h>

typedef uint64_t __attribute__((may_alias)) four;      /* four pixels in one store */

#ifdef UI_SEEN                                    /* Studio: its tests ask where each text stands and whether it was cut */
void ui_seen_fill(const ui_surface *s, int x, int y, int w, int h);
void ui_seen_text(const ui_surface *s, int x, int y, int x1, const ui_font *f, const char *t, int cut);
#else
#define ui_seen_fill(...) ((void)0)
#define ui_seen_text(...) ((void)0)
#endif

void ui_fill(const ui_surface *s, int x, int y, int w, int h, uint16_t c)
{
    ui_seen_fill(s, x, y, w, h);
    int x1 = x + w > s->w ? s->w : x + w, y1 = y + h > s->h ? s->h : y + h;
    const uint64_t cc = c * 0x0001000100010001ull;
    if (x < 0) x = 0;
    if (x >= x1) return;
    for (int j = y < 0 ? 0 : y; j < y1; j++) {
        uint16_t *p = s->px + j * s->w + x, *e = s->px + j * s->w + x1;
        while (p < e && (uintptr_t)p & 7) *p++ = c;
        for (; e - p >= 16; p += 16) { four *q = (four *)p; q[0] = cc; q[1] = cc; q[2] = cc; q[3] = cc; }
        for (; e - p >= 4; p += 4) *(four *)p = cc;
        while (p < e) *p++ = c;
    }
}
void ui_outline(const ui_surface *s, int x, int y, int w, int h, int t, uint16_t c)
{
    ui_fill(s, x, y, w, t, c); ui_fill(s, x, y + h - t, w, t, c);
    ui_fill(s, x, y + t, t, h - 2 * t, c); ui_fill(s, x + w - t, y + t, t, h - 2 * t, c);
}

/* --------------------------------- text ---------------------------------- */
#define DOTS 127                              /* the font's "three dots" letter */
static int glyph(const ui_font *f, unsigned char ch)
{
    static const char FOLD[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";   /* 0xC0..0xFF */
    if (ch >= 0xc0) ch = (unsigned char)FOLD[ch - 0xc0];
    if (ch > f->last && ch >= 'a' && ch <= 'z') ch -= 32;
    if (ch < f->first || ch > f->last) ch = '?';
    return ch >= f->first && ch <= f->last ? ch - f->first : -1;
}
/* a, b mixed: n fifteenths of a */
static uint16_t mix(uint16_t a, uint16_t b, int n)
{
    int r = ((a >> 11) * n + (b >> 11) * (15 - n) + 7) / 15, g = ((a >> 5 & 63) * n + (b >> 5 & 63) * (15 - n) + 7) / 15;
    return (uint16_t)(r << 11 | g << 5 | ((a & 31) * n + (b & 31) * (15 - n) + 7) / 15);
}
static int put(const ui_surface *s, int x, int y, const ui_font *f, int g, const uint16_t ramp[16])
{
    const int8_t *b = f->box[g];
    const uint8_t *ink = f->ink + f->at[g];
    int x0 = x + b[0], y0 = y + b[1], w = b[2], stride = (w + 1) / 2;
    if (x0 < 0 || x0 + w > s->w) return x + f->w[g] + f->gap;      /* never half a letter */
    for (int j = 0; j < b[3]; j++, ink += stride) {
        if (y0 + j < 0 || y0 + j >= s->h) continue;
        uint16_t *p = s->px + (y0 + j) * s->w + x0;
        for (int i = 0; i < stride; i++, p += 2) {
            unsigned v = ink[i];
            if (v >> 4) p[0] = ramp[v >> 4];
            if (v & 15) p[1] = ramp[v & 15];
        }
    }
    return x + f->w[g] + f->gap;
}
static int run(const ui_surface *s, int x, int y, const ui_font *f, const char *t, int n, int dots, uint16_t fg, uint16_t bg)
{
    uint16_t ramp[16];
    int x0 = x;
    for (int i = 0; i < 16; i++) ramp[i] = mix(fg, bg, i);
    for (int i = 0; i < n && t[i]; i++) { int g = glyph(f, (unsigned char)t[i]); if (g >= 0) x = put(s, x, y, f, g, ramp); }
    if (dots && f->last >= DOTS) x = put(s, x, y, f, DOTS - f->first, ramp);
    ui_seen_text(s, x0, y, x, f, t, dots);
    (void)x0;
    return x;
}
int ui_text(const ui_surface *s, int x, int y, const ui_font *f, const char *t, uint16_t fg, uint16_t bg)
{
    return run(s, x, y, f, t, (int)strlen(t), 0, fg, bg);
}
int ui_text_w(const ui_font *f, const char *t)
{
    int w = 0;
    for (; *t; t++) { int g = glyph(f, (unsigned char)*t); if (g >= 0) w += f->w[g] + f->gap; }
    return w ? w - f->gap : 0;
}
int ui_text_fit(const ui_surface *s, int x, int y, int w, const ui_font *f, const char *t, uint16_t fg, uint16_t bg)
{
    int n = 0, used = 0, room = 0, dots = f->last >= DOTS ? f->w[DOTS - f->first] + f->gap : 0;
    for (int i = 0; t[i]; i++) {
        int g = glyph(f, (unsigned char)t[i]);
        if (g >= 0) used += f->w[g] + f->gap;
        if (used + dots <= w + f->gap) room = i + 1;       /* this many fit with the dots after them */
        if (used > w + f->gap) { while (room && t[room - 1] == ' ') room--; return run(s, x, y, f, t, room, 1, fg, bg); }
        n = i + 1;
    }
    return run(s, x, y, f, t, n, 0, fg, bg);
}
int ui_text_right(const ui_surface *s, int x, int y, const ui_font *f, const char *t, uint16_t fg, uint16_t bg)
{
    x -= ui_text_w(f, t);
    ui_text(s, x, y, f, t, fg, bg);
    return x;
}
void ui_caps(char *out, size_t n, const char *t)
{
    size_t i = 0;
    for (; n && t[i] && i < n - 1; i++) out[i] = (char)(t[i] >= 'a' && t[i] <= 'z' ? t[i] - 32 : t[i]);
    if (n) out[i] = 0;
}

/* where the unit starts ("ms" in "330 ms"), or NULL */
static const char *unit_of(const char *t)
{
    const char *u = strrchr(t, ' ');
    return u && u > t && u[-1] >= '0' && u[-1] <= '9' && ((u[1] >= 'a' && u[1] <= 'z') || u[1] == '%') ? u + 1 : NULL;
}
#define UNIT_GAP 5
int ui_value_w(const ui_font *f, const ui_font *uf, const char *t)
{
    const char *u = unit_of(t);
    if (!u) return ui_text_w(f, t);
    int w = 0;
    for (; t < u - 1; t++) w += f->w[glyph(f, (unsigned char)*t)] + f->gap;
    return w - f->gap + UNIT_GAP + ui_text_w(uf, u);
}
int ui_value(const ui_surface *s, int x, int y, const ui_font *f, const ui_font *uf, const char *t, uint16_t fg, uint16_t unit, uint16_t bg)
{
    const char *u = unit_of(t);
    if (!u) return ui_text(s, x, y, f, t, fg, bg);
    x = run(s, x, y, f, t, (int)(u - 1 - t), 0, fg, bg) - f->gap + UNIT_GAP;
    return ui_text(s, x, y + f->cap - uf->cap, uf, u, unit, bg);
}

/* --------------------------------- blocks -------------------------------- */
/* a corner of 3 px: its tip stays as it was, the two beside it are half */
static void corners(const ui_surface *s, int x, int y, int w, int h, uint16_t c, uint16_t bg)
{
    const uint16_t m = mix(c, bg, 9);
    for (int k = 0; k < 4; k++) {
        int cx = k & 1 ? x + w - 1 : x, cy = k & 2 ? y + h - 1 : y;
        ui_fill(s, cx, cy, 1, 1, bg);
        ui_fill(s, k & 1 ? cx - 1 : cx + 1, cy, 1, 1, m);
        ui_fill(s, cx, k & 2 ? cy - 1 : cy + 1, 1, 1, m);
    }
}
void ui_block(const ui_surface *s, int x, int y, int w, int h, uint16_t c, uint16_t bg)
{
    ui_fill(s, x, y, w, h, c);
    corners(s, x, y, w, h, c, bg);
}
void ui_ring(const ui_surface *s, int x, int y, int w, int h, uint16_t c, uint16_t bg)
{
    ui_outline(s, x, y, w, h, 1, c);
    ui_fill(s, x + 1, y + 1, w - 2, h - 2, bg);
    corners(s, x, y, w, h, c, bg);
}

/* --------------------------------- icons --------------------------------- */
/* one bit per pixel, the leftmost pixel is the highest of w bits */
static const struct { uint8_t w, h; uint32_t row[16]; } ICON[UI_I_N] = {
    /* the knob, seen from above, arrows both ways */
    [UI_I_TURN] = { 16, 15, { 0x07e0, 0x1ff8, 0x381c, 0x300c, 0x0000, 0x0000, 0x8001, 0xc003, 0xe007, 0xf00f, 0xe007, 0x300c, 0x381c, 0x1ff8, 0x07e0 } },
    /* pressed in: an arrow down onto it */
    [UI_I_PUSH] = { 16, 15, { 0x03c0, 0x03c0, 0x03c0, 0x03c0, 0x1ff8, 0x0ff0, 0x07e0, 0x03c0, 0x6186, 0x6006, 0x6006, 0x6006, 0x6006, 0x7ffe, 0x7ffe } },
    [UI_I_MORE] = { 9, 15, { 0x180, 0x1c0, 0x0e0, 0x070, 0x038, 0x01c, 0x00e, 0x007, 0x00e, 0x01c, 0x038, 0x070, 0x0e0, 0x1c0, 0x180 } },
    [UI_I_LESS] = { 9, 15, { 0x003, 0x007, 0x00e, 0x01c, 0x038, 0x070, 0x0e0, 0x1c0, 0x0e0, 0x070, 0x038, 0x01c, 0x00e, 0x007, 0x003 } },
    /* four stems as bars */
    [UI_I_STEMS] = { 18, 14, { 0x1c00, 0x1c00, 0x1c07, 0x1c07, 0x1c07, 0x1ce7, 0x1ce7, 0x39ce7, 0x39ce7, 0x39ce7, 0x39ce7, 0x39ce7, 0x39ce7, 0x39ce7 } },
    [UI_I_USB] = { 16, 16, { 0x0ff0, 0x0ff0, 0x0c30, 0x0db0, 0x0c30, 0x3ffc, 0x3ffc, 0x3ffc, 0x3ffc, 0x3ffc, 0x3ffc, 0x3ffc, 0x3ffc, 0x3ffc, 0x1ff8, 0x0ff0 } },
    [UI_I_FOLDER] = { 16, 13, { 0x7e00, 0xff00, 0xff80, 0xffff, 0xffff, 0xc003, 0xc003, 0xc003, 0xc003, 0xc003, 0xc003, 0xffff, 0xffff } },
    [UI_I_LIST] = { 16, 14, { 0xdfff, 0xdfff, 0x0000, 0x0000, 0xdfff, 0xdfff, 0x0000, 0x0000, 0xdfff, 0xdfff, 0x0000, 0x0000, 0xdfff, 0xdfff } },
    [UI_I_PERSON] = { 16, 15, { 0x03c0, 0x07e0, 0x0ff0, 0x0ff0, 0x0ff0, 0x07e0, 0x03c0, 0x0000, 0x0ff0, 0x3ffc, 0x7ffe, 0x7ffe, 0xffff, 0xffff, 0xffff } },
    /* two rings, one over the other: they go together */
    [UI_I_MIX] = { 22, 14, { 0x03f3f0, 0x07fff8, 0x0f3f3c, 0x1c1e0e, 0x383f07, 0x383f07, 0x303303, 0x303303, 0x383f07, 0x383f07, 0x1c1e0e, 0x0f3f3c, 0x07fff8, 0x03f3f0 } },
    [UI_I_NOTE] = { 14, 16, { 0x01ff, 0x0fff, 0x0fff, 0x0e07, 0x0c03, 0x0c03, 0x0c03, 0x0c03, 0x0c03, 0x0c03, 0x0c1f, 0x0c3f, 0x3c3f, 0x7c1e, 0x7c00, 0x3800 } },
    [UI_I_CLOCK] = { 16, 16, { 0x07e0, 0x1ff8, 0x3c3c, 0x718e, 0x6186, 0xe187, 0xc183, 0xc1f3, 0xc1f3, 0xc003, 0xe007, 0x6006, 0x700e, 0x3c3c, 0x1ff8, 0x07e0 } },
    [UI_I_DONE] = { 14, 10, { 0x0003, 0x0007, 0x000e, 0x001c, 0x0038, 0x1870, 0x1ce0, 0x0fc0, 0x0780, 0x0300 } },
    [UI_I_STAR] = { 16, 15, { 0x0180, 0x0180, 0x03c0, 0x03c0, 0x07e0, 0xffff, 0x7ffe, 0x3ffc, 0x1ff8, 0x0ff0, 0x1ff8, 0x1ff8, 0x3e7c, 0x381c, 0x300c } },
    [UI_I_PHONES] = { 16, 14, { 0x07e0, 0x1ff8, 0x3c3c, 0x700e, 0x6006, 0xe007, 0xc003, 0xf00f, 0xf81f, 0xf81f, 0xf81f, 0xf81f, 0xf81f, 0x700e } },
    [UI_I_FIND] = { 16, 16, { 0x0f80, 0x3fe0, 0x7070, 0x6030, 0xc018, 0xc018, 0xc018, 0xc018, 0x6030, 0x7070, 0x3ff8, 0x0fbc, 0x001e, 0x000f, 0x0007, 0x0002 } },
};
int ui_icon_w(ui_icon_id i) { return ICON[i].w; }
int ui_icon_h(ui_icon_id i) { return ICON[i].h; }
int ui_icon(const ui_surface *s, int x, int y, ui_icon_id i, uint16_t c)
{
    int w = ICON[i].w;
    if (x < 0 || y < 0 || x + w > s->w || y + ICON[i].h > s->h) return x + w;
    for (int j = 0; j < ICON[i].h; j++) {
        uint16_t *p = s->px + (y + j) * s->w + x;
        for (int k = 0; k < w; k++) if (ICON[i].row[j] >> (w - 1 - k) & 1) p[k] = c;
    }
    return x + w;
}

/* ----------------------------- shared parts ------------------------------ */
ui_ink ui_row(const ui_surface *s, int x, int y, int w, int h, ui_cursor cur, int available)
{
    int solid = cur == UI_SELECTED && available;
    uint16_t bg = solid ? UI_SELECT : UI_BLACK;
    ui_fill(s, x, y, w, h - 1, bg);
    ui_fill(s, x, y + h - 1, w, 1, UI_LINE);
    if (cur == UI_EDITING) ui_outline(s, x, y, w, h - 1, UI_OUTLINE, UI_AMBER);
    else if (cur == UI_SELECTED && !available) ui_outline(s, x, y, w, h - 1, 2, UI_GREY);
    if (solid) return (ui_ink){ bg, UI_BLACK, UI_BLACK };
    if (!available) return (ui_ink){ bg, cur == UI_SELECTED ? UI_GREY : UI_DIM, UI_DIM };
    return (ui_ink){ bg, UI_WHITE, UI_GREY };
}

void ui_lamp(const ui_surface *s, int x, int cy, ui_state st, ui_ink in)
{
    const int n = UI_LAMP;
    int dark = in.bg != UI_BLACK, y = cy - n / 2;
    switch (st) {
    case UI_ON: case UI_RUNS: ui_fill(s, x, y, n, n, dark ? in.text : UI_GREEN); break;
    case UI_OFF: ui_outline(s, x, y, n, n, 2, dark ? in.text : UI_GREY); break;
    case UI_NA: ui_fill(s, x + 1, cy - 1, n - 2, 2, in.sub); break;
    case UI_REFUSED:                          /* a cross, 3 px thick */
        for (int i = 0; i < n; i++) {
            int a = i < 1 ? 0 : i > n - 2 ? n - 3 : i - 1;
            ui_fill(s, x + a, y + i, 3, 1, dark ? in.text : UI_RED);
            ui_fill(s, x + n - 3 - a, y + i, 3, 1, dark ? in.text : UI_RED);
        }
        break;
    case UI_PLAIN: case UI_STOCK: break;
    }
}

int ui_pill(const ui_surface *s, int x, int y, int h, const char *t, ui_state st, ui_ink in)
{
    int dark = in.bg != UI_BLACK, w = ui_value_w(&UI_B, &UI_S, t) + 2 * UI_GAP, x0 = x - w, ph = h < UI_PILL_H + 2 ? h - 2 : UI_PILL_H, py = y + (h - ph) / 2;
    uint16_t fg = st == UI_STOCK || st == UI_OFF ? in.sub : in.text, bg = in.bg;
    if (st == UI_ON) { bg = dark ? UI_BLACK : UI_SELECT; fg = dark ? UI_WHITE : UI_BLACK; ui_block(s, x0, py, w, ph, bg, in.bg); }      /* ours, chosen: light, and dark on the light row */
    else if (st == UI_RUNS) {                              /* it does something now, on the chosen row too: there with a dark edge */
        if (dark) ui_block(s, x0 - 2, py - 1, w + 4, ph + 2, UI_BLACK, in.bg);
        bg = UI_GREEN; fg = UI_BLACK; ui_block(s, x0, py, w, ph, bg, dark ? UI_BLACK : in.bg);
    }
    else if (st == UI_OFF) ui_ring(s, x0, py, w, ph, in.sub, in.bg);
    ui_value(s, x0 + UI_GAP, y + (h - UI_B.cap) / 2, &UI_B, &UI_S, t, fg, fg, bg);
    return x0;
}

void ui_choose(const ui_surface *s, int x, int y, int h, uint16_t c)
{
    y += (h - 7) / 2 + 1;
    for (int i = 0; i < 6; i++) { ui_fill(s, x + i - (i > 4), y + i, 2, i < 5 ? 2 : 1, c); if (i < 5) ui_fill(s, x + 9 - i, y + i, 2, 2, c); }
}
#define SW_W 32
#define SW_H 16
int ui_switch(const ui_surface *s, int x, int y, int h, int on, ui_ink in)
{
    int dark = in.bg != UI_BLACK, x0 = x - SW_W, y0 = y + (h - SW_H) / 2;
    uint16_t off = in.sub, lit = on > 1 ? UI_GREEN : dark ? UI_BLACK : UI_SELECT, knob = on > 1 || !dark ? UI_BLACK : UI_WHITE;      /* 2: it runs now, green; 1: it is on, light */
    if (on > 1 && dark) ui_block(s, x0 - 2, y0 - 2, SW_W + 4, SW_H + 4, UI_BLACK, in.bg);      /* green is ON on the chosen row too: an edge parts it from the bright ground */
    if (on) { ui_block(s, x0, y0, SW_W, SW_H, lit, dark && on > 1 ? UI_BLACK : in.bg); ui_block(s, x - 13, y0 + 3, 10, SW_H - 6, knob, lit); }
    else { ui_ring(s, x0, y0, SW_W, SW_H, off, in.bg); ui_block(s, x0 + 3, y0 + 3, 10, SW_H - 6, off, in.bg); }
    const char *t = on ? "ON" : "OFF";
    x0 -= UI_GAP + ui_text_w(&UI_B, t);
    ui_text(s, x0, y + (h - UI_B.cap) / 2, &UI_B, t, on ? in.text : in.sub, in.bg);
    return x0;
}
int ui_button(const ui_surface *s, int x, int y, int h, const char *t, ui_ink in)
{
    int dark = in.bg != UI_BLACK, w = ui_text_w(&UI_B, t) + 2 * UI_GAP, x0 = x - w;
    uint16_t bg = dark ? UI_BLACK : in.bg;
    if (dark) ui_block(s, x0, y + 1, w, h - 2, bg, in.bg); else ui_ring(s, x0, y + 1, w, h - 2, UI_CYAN, bg);
    ui_text(s, x0 + UI_GAP, y + (h - UI_B.cap) / 2, &UI_B, t, dark ? UI_WHITE : UI_CYAN, bg);
    return x0;
}

int ui_edit_value(const ui_surface *s, int x, int y, int h, const char *t)
{
    int aw = ui_icon_w(UI_I_LESS), x0 = x - ui_value_w(&UI_B, &UI_S, t) - 2 * (aw + 2 * UI_GAP), ay = y + (h - ui_icon_h(UI_I_LESS)) / 2;
    ui_fill(s, x0, y, x - x0, h, UI_AMBER);
    ui_icon(s, x0 + UI_GAP, ay, UI_I_LESS, UI_BLACK);
    ui_value(s, x0 + aw + 2 * UI_GAP, y + (h - UI_B.cap) / 2, &UI_B, &UI_S, t, UI_BLACK, UI_BLACK, UI_AMBER);
    ui_icon(s, x - UI_GAP - aw, ay, UI_I_MORE, UI_BLACK);
    return x0;
}

void ui_deck(const ui_surface *s, int x, int y, int h, int deck) { ui_deck_as(s, x, y, UI_DECK_W, h, deck); }
void ui_deck_as(const ui_surface *s, int x, int y, int w, int h, int deck)
{
    const uint16_t c = xrr_deck_color(deck);
    const char t[2] = { (char)('1' + (deck & 3)), 0 };
    ui_fill(s, x, y, w, h, c);
    ui_text(s, x + (w - ui_text_w(&UI_B, t)) / 2, y + (h - UI_B.cap) / 2, &UI_B, t, UI_BLACK, c);
}

static void hint(char o[48], ui_icon_id icon, const char *key, const char *what)
{
    size_t n = 0;
    for (const char *k = key ? key : icon == UI_I_TURN ? "TURN" : "PUSH"; *k && n < 24; k++, n++) o[n] = *k;      /* a button's name as it is printed on the player */
    o[n++] = ':'; o[n++] = ' ';
    if (!strcmp(what, "MENU")) what = "menu";                              /* the first page, not the button */
    const int cap = what[0] >= 'A' && what[0] <= 'Z' && !(what[1] >= 'A' && what[1] <= 'Z');      /* Effects: effects. FX and EQ, CDJ View stay as they are written elsewhere */
    for (int first = cap; *what && n < 47; what++, first = 0) o[n++] = first ? (char)(*what + 32) : *what;
    o[n] = 0;
}
int ui_hint_w(ui_icon_id icon, const char *key, const char *what)
{
    char t[48];
    hint(t, icon, key, what);
    return ui_text_w(&UI_S, t);
}
int ui_hint_on(const ui_surface *s, int x, int y, ui_icon_id icon, const char *key, const char *what, uint16_t c, uint16_t bg)
{
    char t[48];
    hint(t, icon, key, what);
    return ui_text(s, x, y, &UI_S, t, c, bg) - UI_S.gap;
}
int ui_hint(const ui_surface *s, int x, int y, ui_icon_id icon, const char *key, const char *what, uint16_t c) { return ui_hint_on(s, x, y, icon, key, what, c, UI_BLACK); }

void ui_scroll(const ui_surface *s, int x, int y, int h, int top, int rows, int n)
{
    int k = n > rows ? h * rows / n : h, at = 0;
    if (k < 16) k = 16;
    if (n > rows) at = (h - k) * top / (n - rows);
    ui_fill(s, x, y, UI_SCROLL, at, UI_LINE);
    ui_fill(s, x, y + at, UI_SCROLL, k, UI_GREY);
    ui_fill(s, x, y + at + k, UI_SCROLL, h - at - k, UI_LINE);
}
int ui_window(int top, int cur, int rows, int n)
{
    if (cur < top + 1) top = cur - 1;
    if (cur > top + rows - 2) top = cur - rows + 2;
    if (top > n - rows) top = n - rows;
    return top < 0 ? 0 : top;
}
