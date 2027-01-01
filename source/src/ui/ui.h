/* ui.h -- ExtendRR: drawing for everything on our plane (looks: theme.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Draws into an off-screen RGB565 picture; platform/display.c copies it to fb1. No
 * allocation, no floating point, no state: any thread that owns its picture may draw.
 * Everything is clipped to the picture.
 */
#ifndef XRR_UI_H
#define XRR_UI_H
#include <stddef.h>
#include "theme.h"

typedef struct { uint16_t *px; int w, h; } ui_surface;

typedef struct {
    uint8_t first, last;                      /* characters it has; without lower case, capitals stand in */
    uint8_t cap, h, gap;                      /* cap height, down to the lowest letter, space between letters */
    const uint8_t *w; const uint16_t *at;     /* per letter: width, where its ink starts */
    const int8_t (*box)[4]; const uint8_t *ink;       /* the part with ink: left, top below the cap line, width, height; 4 bits per pixel */
} ui_font;
/* Inter (tools/gen_ui_font.py), every digit as wide as the next. S: help, hints, headings. R: rows of the menu. B, bold: values, titles.
 * M: songs and names in a list. L, bold: a number to read from afar. LOGO: the letters of ExtendRR only. */
extern const ui_font UI_S, UI_R, UI_B, UI_M, UI_L, UI_LOGO;

void ui_fill(const ui_surface *s, int x, int y, int w, int h, uint16_t c);
void ui_outline(const ui_surface *s, int x, int y, int w, int h, int t, uint16_t c);
void ui_block(const ui_surface *s, int x, int y, int w, int h, uint16_t c, uint16_t bg);     /* filled, soft corners; bg: around it */
void ui_ring(const ui_surface *s, int x, int y, int w, int h, uint16_t c, uint16_t bg);      /* its outline, one pixel, bg inside too */

/* Text: y is the top of the capitals; bg is the colour already under it (edges are mixed
 * once per call). Latin-1 letters lose their accents. Each returns the x after the text. */
int  ui_text(const ui_surface *s, int x, int y, const ui_font *f, const char *t, uint16_t fg, uint16_t bg);
int  ui_text_w(const ui_font *f, const char *t);
/* at most w pixels wide: a longer text ends in three dots */
int  ui_text_fit(const ui_surface *s, int x, int y, int w, const ui_font *f, const char *t, uint16_t fg, uint16_t bg);
/* ends at x; returns where it starts */
int  ui_text_right(const ui_surface *s, int x, int y, const ui_font *f, const char *t, uint16_t fg, uint16_t bg);
void ui_caps(char *out, size_t n, const char *t);   /* ASCII capitals */
/* A value in f; a unit after its last space ("330 ms", "50 %") smaller, in uf, on the same line. */
int  ui_value(const ui_surface *s, int x, int y, const ui_font *f, const ui_font *uf, const char *t, uint16_t fg, uint16_t unit, uint16_t bg);
int  ui_value_w(const ui_font *f, const ui_font *uf, const char *t);

/* Small pictures, one colour each. */
typedef enum { UI_I_TURN, UI_I_PUSH, UI_I_MORE, UI_I_LESS, UI_I_STEMS, UI_I_USB, UI_I_FOLDER, UI_I_LIST, UI_I_PERSON, UI_I_NOTE, UI_I_MIX, UI_I_CLOCK, UI_I_DONE, UI_I_FIND, UI_I_STAR, UI_I_PHONES, UI_I_N } ui_icon_id;
int  ui_icon_w(ui_icon_id i);
int  ui_icon_h(ui_icon_id i);
int  ui_icon(const ui_surface *s, int x, int y, ui_icon_id i, uint16_t c);   /* returns the x after it */

/* ---- parts every view shares ---- */
typedef struct { uint16_t bg, text, sub; } ui_ink;    /* the colours to draw a row's content with */
/* A row's ground for the cursor and state, with the line under it (inside h). Content stays 6 px inside. */
ui_ink ui_row(const ui_surface *s, int x, int y, int w, int h, ui_cursor cur, int available);
/* The state square, UI_LAMP wide, centred on cy. On a solid bar (in.bg) it is drawn in in.text. */
void ui_lamp(const ui_surface *s, int x, int cy, ui_state st, ui_ink in);
/* A row's value in UI_B, ending at x, the block UI_PILL_H high and centred in h. On a solid bar the
 * block turns black, so on and off keep their shapes there. In a low row the block is h - 2. Returns where it starts. */
#define UI_PILL_H 22
int  ui_pill(const ui_surface *s, int x, int y, int h, const char *t, ui_state st, ui_ink in);
/* The sign for "there is a choice": an open arrow down, UI_CHOOSE_W wide, in the middle of h. */
#define UI_CHOOSE_W 11
void ui_choose(const ui_surface *s, int x, int y, int h, uint16_t c);
/* A switch and its word, ending at x; and something to do, as a button. Both 2 lower than h. Each returns where it starts. */
int  ui_switch(const ui_surface *s, int x, int y, int h, int on, ui_ink in);
int  ui_button(const ui_surface *s, int x, int y, int h, const char *t, ui_ink in);
/* A value being changed: black on solid amber between arrows, ending at x, as high as h. Returns where it starts. */
int  ui_edit_value(const ui_surface *s, int x, int y, int h, const char *t);
/* A deck as a solid block with its number, UI_DECK_W x h. deck: 0 .. 3. */
#define UI_DECK_W 14
void ui_deck_as(const ui_surface *s, int x, int y, int w, int h, int deck);       /* so wide */
void ui_deck(const ui_surface *s, int x, int y, int h, int deck);
/* A key and what it does, in words: "Push: select". The knob by its icon id, else the key's name. Returns the x after it. */
int  ui_hint(const ui_surface *s, int x, int y, ui_icon_id icon, const char *key, const char *what, uint16_t c);
int  ui_hint_on(const ui_surface *s, int x, int y, ui_icon_id icon, const char *key, const char *what, uint16_t c, uint16_t bg);     /* not on black: a title bar */
int  ui_hint_w(ui_icon_id icon, const char *key, const char *what);
/* Which part of n rows is shown: draws its ground too. */
void ui_scroll(const ui_surface *s, int x, int y, int h, int top, int rows, int n);
/* First row to show so that the cursor, and one row past it, is in view. */
int  ui_window(int top, int cur, int rows, int n);

#endif
