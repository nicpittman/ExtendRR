/* screens.h -- ExtendRR: whose screens the player shows, the setting `start` (screens.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * start = extendrr (default): CDJ View in place of the PLAY screen, and MENU there opens the menu of ExtendRR.
 * start = stock: the player's own screens, whatever `view` and `browser` say. The mods work all the same, SHIFT + MENU opens the menu.
 * In the menu it is the row All screens, which changes it at once.
 */
#ifndef XRR_SCREENS_H
#define XRR_SCREENS_H
#include <string.h>
#include "../core/xrr.h"

/* THE SWITCH for the song list: 1 = `start = extendrr` without a `browser` line has BROWSE open our list, since it has what the
 * player's list has. With it goes `browser = mods` in config/ExtendRR.txt. */
#define START_LIST 1

static inline int screens_extendrr(void) { char v[16]; return !xrr_cfg("start", v, sizeof v) || strcmp(v, "stock") != 0; }
static inline int screens_list(void)       /* what BROWSE opens at the start: 1 = our list */
{
    char v[16];
    if (!screens_extendrr()) return 0;
    return xrr_cfg("browser", v, sizeof v) ? !strcmp(v, "mods") : START_LIST;
}

/* Menu thread, when `start` was changed while the player runs: the view goes with it. 1 = it was changed */
int screens_follow(void);
/* Menu thread: a view that is on now is the one to come back to */
void screens_seen(void);
#endif
