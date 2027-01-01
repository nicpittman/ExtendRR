/* cdjview_hide.c -- ExtendRR: CDJ View without the BPM, the key or both (More > CDJ View > Hide, cdjview_hide).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * To mix by ear, or for a screen that is filmed. Only what is drawn: the phase meter, the zoom, Key match and all the helpers go on with the
 * numbers. In place of the BPM stands HIDDEN, so nobody takes it for a song without one; the place of the key stays empty. The tempo in
 * per cent stays. (Practice has its own rules for what it hides, and they come first.)
 */
#include <string.h>
#include "../../core/xrr.h"
#include "cdjview_draw.h"
#include "cdjview_hide.h"

static volatile int g_no;                        /* 1 = the BPM, 2 = the key */
void cdjv_hide_read(void)
{
    char v[16] = "";
    if (!xrr_cfg("cdjview_hide", v, sizeof v)) v[0] = 0;
    g_no = (strstr(v, "bpm") ? 1 : 0) | (strstr(v, "key") ? 2 : 0);
}
void cdjv_hide_deck(struct cdjv_deck *k)
{
    int no = g_no;
    k->no_bpm = no & 1;
    if (no & 2) k->have &= ~(uint32_t)CDJV_KEY;
}
