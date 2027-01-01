/* samples.h -- ExtendRR: the sample pad, for the MODS menu, the pad lights and VJ View.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_SAMPLES_H
#define XRR_SAMPLES_H
#include "../../ask/beatgrid.h"      /* smp_beat_ok, smp_next_bar */
#include "../../ask/busy.h"          /* whether it is at work: for everybody */
#include <stddef.h>
#include <stdint.h>
#include "../../platform/display.h"


/* the sign on the screen (smp_sign.c); all on the menu's thread */
int  xrr_samples_turn(void);              /* has it changed since the last look? 0 = no, 1 = draw it again, 2 = another size or place, or it came or went */
const rrp_view *xrr_samples_sign(void);   /* the sign alone, where nothing else of ours is on the plane; NULL = no pads are samples */
int  xrr_samples_show(const rrp_view *v); /* in place of rrp_fb1_show: v, and the sign as a line at its edge while there is one */

/* the row in the menu */
enum { SMP_ROW_OFF, SMP_ROW_ON, SMP_ROW_MISSING, SMP_ROW_REFUSED };
int  xrr_samples_row(char *text, size_t n);      /* its value in words, and which of these it is */
const char *xrr_samples_help(void);       /* what it has to say right now, NULL = its line in settings.c */

/* For the SHIFT sheet, the setups and the Stems page */
int ctc_page(void);                       /* CATCH has the page. Any thread */
void smp_options(void);                                    /* the settings, read again now: the page after a change, and the poll thread */
#endif
