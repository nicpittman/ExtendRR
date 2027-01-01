/* ui_write.h -- ExtendRR: a name written with the knob (ui_write.c). Profiles and playlists have it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * As the letters of the song search: the knob goes along the letters, PUSH takes one, BACK takes one away, and all the way to the
 * left is the button that ends it. SHIFT + TURN goes to that button, A, N, 0 and the signs at once.
 */
#ifndef UI_WRITE_H
#define UI_WRITE_H
#include "ui.h"

#define UI_WRITE_MOST 20                         /* letters in a name */
#define UI_WRITE_SYMS 41                         /* A .. Z, 0 .. 9, the space, - & + ' : each may be in the name of a file */
#define UI_WRITE_END (-1)                        /* the knob is on the button */
struct ui_write { char t[UI_WRITE_MOST + 1]; int at; };

void ui_write_start(struct ui_write *w, const char *t);          /* with this name in it: what cannot be written is left out. "" = none yet */
int  ui_write_turn(struct ui_write *w, int d, int fast);         /* 1 = it moved */
int  ui_write_jump(struct ui_write *w, int d);
int  ui_write_push(struct ui_write *w);          /* 1 = the button; 0 = a letter went in; -1 = it is full */
int  ui_write_back(struct ui_write *w);          /* 1 = the last letter is gone; 0 = there was none: leave */
const char *ui_write_name(const struct ui_write *w);             /* without blanks at its ends; valid until the next call */
/* From y down, w pixels wide (from 360): the name so far, then the button with its word and the letters. Returns the y below it */
int  ui_write_draw(const ui_surface *s, int x, int y, int w, const struct ui_write *in, const char *end, int can);
#endif
