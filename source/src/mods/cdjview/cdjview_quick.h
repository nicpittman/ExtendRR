/* cdjview_quick.h -- ExtendRR: the line of quick settings at the foot of CDJ View and VJ View (cdjview_quick.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_CDJVIEW_QUICK_H
#define XRR_CDJVIEW_QUICK_H
#include <stdint.h>
#include "../../ask/view.h"          /* xrr_cdjview_quick_back */

#define CDJV_QUICK 12                      /* rows it can hold */
enum { CDJV_Q_VALUE, CDJV_Q_OFF, CDJV_Q_ON };                /* one of several values; a switch */
struct cdjv_quick {
    uint8_t n, at;                         /* rows, 0 = the line is closed; the chosen one */
    struct { uint8_t kind; char label[16], value[15]; } row[CDJV_QUICK];       /* capitals */
};

int cdjv_classic(void);                    /* cdjview.c: CDJ View is chosen, without waveforms */
const char *cdjv_quick_hint(void);        /* which key opens the line now, in words */
extern const int cdjv_quick_built;         /* 1 = this build has the menu's table, so there is a line */
void cdjv_parts(void);                     /* cdjview.c: read the view's settings now */
int  cdjv_push_ours(void);                 /* the same for its push: a line that is up takes turns only */
int  cdjv_knob_ours(void);                 /* cdjview.c: neither the MODS menu nor a mod's box has it. Any thread */
int  cdjv_quick_key(unsigned id, unsigned op, int shift, const uint8_t *b);    /* the key thread, before the view's own keys: 1 = the line's */
int  cdjv_quick_tap(void);                 /* INFO in VJ View, key thread: opens and closes it. 0 = it cannot open now */
void cdjv_quick_get(struct cdjv_quick *q);                   /* the view's thread, with every picture; q: what it got the last time */
#endif
