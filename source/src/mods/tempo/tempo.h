/* tempo.h -- ExtendRR: what the tempo module tells the others.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
#ifndef XRR_TEMPO_H
#define XRR_TEMPO_H
/* The player's records name the four rows of the TEMPO RANGE button 6, 10, 16, 100, also while other
 * ranges are in force. The real range in % for such a name; the same number when the ranges are stock. */
int xrr_tempo_range(int name);
#endif
