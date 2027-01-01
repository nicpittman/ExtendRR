/* licence_text.h -- ExtendRR: the licences as the Credits page shows them (licence_text.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_LICENCE_TEXT_H
#define XRR_LICENCE_TEXT_H
typedef struct licence_part { char kind; const char *text; } licence_part;       /* 'H' a heading, 'S' a smaller one, 'T' a paragraph; the last one is 0 */
extern const licence_part xrr_licence[];         /* ours: the GNU GPL 3, whole */
extern const licence_part xrr_licences_other[];  /* of the work of others in it */
#endif
