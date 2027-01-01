/* autosave.h -- ExtendRR: log and telemetry are saved by themselves while nothing plays (autosave.c). Only with telemetry = on.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_AUTOSAVE_H
#define XRR_AUTOSAVE_H

/* poll thread, every round. plays: a deck plays (or nobody knows). act: any number that changes with a key and with a song that is
 * loaded. news: how much there is to save */
void xrr_autosave_poll(long now, int plays, unsigned act, unsigned news);
void xrr_autosave_halt(void);            /* a key was pressed: what is being written now is given up at once. Any thread, never waits */

#endif
