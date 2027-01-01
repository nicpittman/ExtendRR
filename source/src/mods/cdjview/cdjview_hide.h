/* cdjview_hide.h -- ExtendRR: CDJ View without the BPM, the key or both (cdjview_hide.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_CDJVIEW_HIDE_H
#define XRR_CDJVIEW_HIDE_H
struct cdjv_deck;
void cdjv_hide_read(void);                       /* the setting, now */
void cdjv_hide_deck(struct cdjv_deck *k) __attribute__((weak));      /* the last thing before a deck is drawn, when all else has read its numbers */
#endif
