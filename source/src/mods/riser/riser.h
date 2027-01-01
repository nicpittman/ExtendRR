/* riser.h -- ExtendRR: public interface of the RISER module (src/mods/riser).
 *
 * Copyright (C) 2026 Nic Pittman. The riser is by asis2-debug (PR #10).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A mic EQ knob (MIC OFF) as a noise wash with its own hall, into the master.
 */
#ifndef XRR_RISER_H
#define XRR_RISER_H

int xrr_riser_there(void);                       /* 1 = it can be switched on while the player runs */
int xrr_riser_low(void);                         /* 1 = it is on MIC EQ LOW (riser_knob = lo), 0 = on MIC EQ HI */
/* Does the knob play right now, and if not, why? Any thread. -1 = switched off */
enum { RISER_WORKS, RISER_MIC_IN_USE, RISER_NOT_MASTER, RISER_CENTRE_ONCE };
int xrr_riser_why(void);

#endif
