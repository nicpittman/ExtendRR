/* lizard.h -- ExtendRR: the Lizard button, for the MODS menu and VJ View.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_LIZARD_H
#define XRR_LIZARD_H
#include "../../ask/busy.h"          /* whether it is at work: for everybody */
int xrr_lizard_ready(void);               /* 1 = there is a recording and a way for it into the sound: the row can be switched */
int xrr_lizard_sounds(void);              /* 1 = it is to be heard at this moment */
const char *xrr_lizard_help(void);        /* why the row is grey, NULL = it is not, or the log says why */
#endif
