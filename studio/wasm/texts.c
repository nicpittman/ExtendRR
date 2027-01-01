/* Where every text stands on the pictures drawn with src/ui (built with -DUI_SEEN), for the tests: a text is there until all of it
 * is painted over, in one go or in parts. One that is only partly painted over counts as cut.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
#include <stdio.h>
#include <string.h>
#include "../../source/src/ui/ui.h"

#define N 160
static struct seen { const void *px; int x, y, w, h, wide, cut; unsigned gone; char t[100]; } g_t[N];      /* gone: a bit for each row painted over */
static int g_n;

void ui_seen_fill(const ui_surface *s, int x, int y, int w, int h)
{
    int k = 0;
    for (int i = 0; i < g_n; i++) {
        struct seen t = g_t[i];
        int right = t.x + t.w, low = t.y + t.h, wide = x <= t.x && x + w >= right, high = y <= t.y && y + h >= low;
        if (t.px == s->px && x < right && x + w > t.x && y < low && y + h > t.y && (wide || high)) {
            if (wide && high) continue;
            if (wide) for (int row = 0; row < t.h; row++) t.gone |= (unsigned)(t.y + row >= y && t.y + row < y + h) << row;
            else if (x <= t.x) { t.w = right - x - w; t.x = x + w; } else if (x + w >= right) t.w = x - t.x;
            if (t.gone == (1u << t.h) - 1) continue;
            t.cut = 1;
        }
        g_t[k++] = t;
    }
    g_n = k;
}
void ui_seen_text(const ui_surface *s, int x, int y, int x1, const ui_font *f, const char *t, int cut)
{
    if (!t[0] || g_n == N) return;
    struct seen *e = &g_t[g_n++];
    int blank = 0;
    for (size_t n = strlen(t); n && t[n - 1] == ' '; n--) blank += f->w[' ' - f->first] + f->gap;
    x1 -= f->gap;
    *e = (struct seen){ s->px, x, y, x1 - blank - x, f->cap < 31 ? f->cap : 31, s->w, cut || x < 0 || x1 > s->w || y < 0 || y + f->cap > s->h, 0, "" };
    snprintf(e->t, sizeof e->t, "%s", t);
}
__attribute__((export_name("studio_texts"))) int studio_texts(void) { return g_n; }
/* "picture's width|x|y|w|height of a capital|1 = cut|the text as it was asked for" */
__attribute__((export_name("studio_text"))) const char *studio_text(int i)
{
    static char o[160];
    const struct seen *t = &g_t[i];
    snprintf(o, sizeof o, "%d|%d|%d|%d|%d|%d|%s", t->wide, t->x, t->y, t->w, t->h, t->cut, t->t);
    return o;
}
