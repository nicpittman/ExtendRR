/* wave_quick.h -- ExtendRR: the player's own waveform without its lock, setting wave_quick (wave_quick.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_WAVE_QUICK_H
#define XRR_WAVE_QUICK_H
extern volatile int wave_quick_want, wave_quick_have;
void wave_quick_apply(void);
/* Screen task, before each column of the player's: it is not inside that function now */
static inline void wave_quick_here(void) { if (wave_quick_want != wave_quick_have) wave_quick_apply(); }
void wave_quick_poll(void);            /* poll thread */
#endif
