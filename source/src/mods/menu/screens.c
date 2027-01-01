/* screens.c -- ExtendRR: the row All screens, ExtendRR or STOCK (screens.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * At power-on cdjview_which.c and menu.c read `start` themselves. Here is only the change while the player runs: STOCK puts the view
 * away, ExtendRR brings back the one that was on. The song list goes with it in menu.c (cfg_follow). `view`, `browser` and all others
 * keep working on their own: with STOCK a view can still be switched on under Screen.
 */
#include <stdio.h>
#include "../../ask/screens.h"
#include "../../ask/settings.h"

static char g_view[16] = "cdj view";             /* the last one that was on */

static int view_row(void) { for (int i = 0; i < set_count(); i++) if (!strcmp(set_at(i)->key, "view")) return i; return -1; }
void screens_seen(void)
{
    char v[16];
    if (xrr_cfg("view", v, sizeof v) && strcmp(v, "player")) snprintf(g_view, sizeof g_view, "%s", v);
}
int screens_follow(void)
{
    static int was = -1;
    int is = screens_extendrr(), first = was < 0, row = view_row();
    if (is == was) return 0;
    was = is;
    if (first) return 0;
    int rc = row < 0 || set_usable(row) <= 0 ? -1 : set_apply(row, !is ? 0 : !strncmp(g_view, "vj", 2) ? 2 : 1);
    set_forget();
    xrr_log("SCREENS %s, view rc=%d", is ? XRR_PRODUCT : "STOCK", rc);
    return 1;
}
