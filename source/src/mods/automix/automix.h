/* automix.h -- ExtendRR: public interface of AUTOMIX (src/mods/automix).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_AUTOMIX_H
#define XRR_AUTOMIX_H
#include "../../ask/busy.h"          /* whether it is at work: for everybody */
#include <stddef.h>
#include <stdint.h>
#include "../../ask/rows.h"          /* xrr_automix_brings */

int  xrr_automix_start(void);                    /* keys, thread and hook, once; for Radio, which is this engine with another choice of songs. 0 = there, -1 = not on this firmware */
/* for the waveforms: where it is going to do something on this deck, ms from the song's beginning, and a short word for it: MIX, CUT,
 * START on the song that plays, IN where the next one comes in. 0 = nothing is planned there now. Any thread, no waiting */
int  xrr_automix_mark(int deck, uint32_t *ms, const char **word);
/* a line for the menu, in place of the help of the row Automix (radio: of the row Radio): what is missing, or what it does
 * now; NULL = the row's own */
const char *xrr_automix_help(int radio);
#endif
