/* doomgeneric.h -- ExtendRR: the few functions that the Doom sources (third_party/doomgeneric) want from whoever runs them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DOOMGENERIC_H
#define XRR_DOOMGENERIC_H
#include <stdint.h>
void D_DoomMain(void);                    /* everything up to the first picture */
void doomgeneric_Tick(void);              /* d_main.c: at least one step of the game, and a picture */
void DG_SleepMs(uint32_t ms);
uint32_t DG_GetTicksMs(void);
void DG_SetWindowTitle(const char *title);
#endif
