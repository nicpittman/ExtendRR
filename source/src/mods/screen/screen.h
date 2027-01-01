/* screen.h -- ExtendRR: PLAY screen playhead position (d31; refresh rate removed in d32).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Live controls for the MODS menu: safe to call from any thread. A change is only
 * asked for here; the GUI thread applies it between two frames. Nothing is saved:
 * a power-off brings back ExtendRR.txt.
 */
#ifndef XRR_SCREEN_H
#define XRR_SCREEN_H
#include "../../ask/rows.h"          /* xrr_screen_playhead_info */

int   xrr_screen_set_playhead(int left);
/* For the 3-band column hook (wave.c): counts which thread draws the PLAY screen. */
void  xrr_screen_column_seen(void);

#endif
