/* doom_int.h -- ExtendRR: the Doom program, between its own files.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_DOOM_INT_H
#define XRR_DOOM_INT_H
#include "doom_share.h"
extern struct doom_share *g_share;
void doom_fail(const char *why) __attribute__((noreturn));      /* the player's side shows it */
void doom_look_after(void);
long doom_real_ms(void);
void doom_nap(long ms);
void doom_wad_read(int fd);               /* all of it into memory, in small pieces; closes it */
void doom_screen_wanted(void);            /* before a step: was the last picture taken? If not, the next one is not drawn */
#endif
