/* cdjview_file.h -- ExtendRR: [FLAC] beside a loaded song's title, only with CDJV_X_FILE and CDJV_FLAC.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Render-only helpers. The title itself is never changed. Call the _w form first: it returns the width the
 * title may use after the badge and a 5-pixel gap are reserved. No file, setting or allocation is touched.
 */
#ifndef CDJVIEW_FILE_H
#define CDJVIEW_FILE_H
#include "cdjview_int.h"

static inline int cdjv_file_on(const struct cdjv_state *s, const struct cdjv_deck *k)
{
    return (s->extra16 & CDJV_X_FILE) && k->loaded && (k->have & CDJV_FLAC) && k->file_type == RRP_FILE_FLAC;
}
static inline int cdjv_file_room(int on, int w)
{
    return w - (on ? cv_chip(NULL, 0, 0, 0, "[FLAC]", 0, 0) + 5 : 0);
}
static inline int cdjv_file_title_w(const struct cdjv_state *s, const struct cdjv_deck *k, int w)
{
    return cdjv_file_room(cdjv_file_on(s, k), w);
}
static inline int cdjv_file_chip_w(int on, int short_form)
{
    return on ? cv_chip(NULL, 0, 0, 0, short_form ? "[F]" : "[FLAC]", 0, 0) : 0;
}
static inline int cdjv_file_chip(struct cv *v, int right, int y, int h, int on)
{
    right -= cdjv_file_chip_w(on, 0);
    if (v && on) cv_chip(v, right, y, h, "[FLAC]", T_TEXT, 0);
    return right - (on ? 5 : 0);
}
#endif
