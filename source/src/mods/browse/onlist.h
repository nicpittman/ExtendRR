/* onlist.h -- ExtendRR: the song list while it is on the screen: where the cursor is, and a word in it (PREVIEW, listen/). Menu thread.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_BROWSE_ONLIST_H
#define XRR_BROWSE_ONLIST_H
#include "browse.h"
#include "library.h"
#include "brw_look.h"

extern struct brw_place brw_v;                   /* where we are */

void brw_say(int kind, const char *text);        /* M_* */

int  brw_song(const struct lib **l);             /* the song under the cursor, its place in *l; -1 = none. Under g_lib_mx */

#endif
