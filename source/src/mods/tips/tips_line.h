/* tips_line.h -- ExtendRR: one line of "what does this key do", for a screen that has its own (tips_draw.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_TIPS_LINE_H
#define XRR_TIPS_LINE_H
#include <stdint.h>
#include "../../ui/ui.h"

#define TL_FADE  5                       /* its steps, coming and going */
#define TL_ITEMS 4
struct tips_line { int n; struct { char key[24], what[60]; } it[TL_ITEMS]; };
int  tips_line_w(const struct tips_line *l);
void tips_line_draw(const ui_surface *s, int x, int y, const struct tips_line *l, uint16_t ground, int step);      /* step 0 .. TL_FADE */

#endif
