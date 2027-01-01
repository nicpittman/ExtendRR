/* cdjview_which.c -- ExtendRR: which screen is on, the setting `view`.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   view = cdj view (default) / vj view / player. One setting for all of them, so there is always exactly one on.
 *   start = stock: player at power-on, whatever `view` says (ask/screens.h).
 *   cdjview_layout and vj_picture say how each looks. They keep their value while it is off, and changing them
 *   switches nothing on.
 *
 * ExtendRR.txt had another way before: cdjview = double / single and visualiser = <picture> each switched a view on.
 * They still do (cdjview = on: as CDJ View looks by itself). They are only read, never written: what they ask for is put into the settings above, once at the
 * start and again when the file changes. Both on at the start: VJ View, which was in front then too. A `view` line
 * that names one of the two decides; view = player does not switch an older line off, start = stock does.
 */
#include "../../core/xrr.h"
#include "../../ask/screens.h"
#include "cdjview_which.h"
#include "../../core/features.h"

static const char *const NAME[] = { "player", "cdj view", "vj view" };

XRR_MAY_LACK(xrr_left_out);      /* core/features.h */
static int named(const char *v) { return !strncmp(v, "cdj", 3) ? VIEW_CDJ : !strncmp(v, "vj", 2) ? VIEW_VJ : VIEW_PLAYER; }      /* cdj and cdjview are fine too */
int cdjv_view(void)
{
    char v[24];
    if (!xrr_mods_on()) return VIEW_PLAYER;
    if (!xrr_cfg("view", v, sizeof v)) return screens_extendrr() && !xrr_cfg("cdjview", v, sizeof v) && !xrr_cfg("visualiser", v, sizeof v) ? VIEW_CDJ : VIEW_PLAYER;      /* an older file: it says it below */
    int is = named(v);
    if (is == VIEW_VJ && xrr_left_out && xrr_left_out("visualiser")) is = VIEW_CDJ;      /* leave_out in ExtendRR.txt: there is no VJ View */
    if (strcmp(v, NAME[is])) cdjv_view_say(is);          /* the menu knows the full names only */
    return is;
}
void cdjv_view_say(int view) { xrr_cfg_set("view", NAME[view]); }

int cdjv_view_old(int start, int now)
{
    static const char *const OLD[] = { "cdjview", "visualiser" }, *const LOOK[] = { "cdjview_layout", "vj_picture" };
    static char was[2][16] = { "off", "off" };
    char v[16], x[16];
    int on[2], news[2], own = start && now != VIEW_PLAYER;
    for (int i = 0; i < 2; i++) {
        int there = xrr_cfg(OLD[i], v, sizeof v);
        if (!there || !xrr_cfg_on(OLD[i], 1)) snprintf(v, sizeof v, "off");
        else if (!i && !strcmp(v, "both")) snprintf(v, sizeof v, "double");
        else if (xrr_cfg_on(OLD[i], 0) || !strcmp(v, "both")) snprintf(v, sizeof v, i ? "auto" : "stacked");
        on[i] = strcmp(v, "off") != 0; news[i] = there && strcmp(v, was[i]);      /* the line is gone: a newer file, that says nothing */
        snprintf(was[i], sizeof was[i], "%s", v);
        if (on[i] && news[i] && !(own && xrr_cfg(LOOK[i], x, sizeof x))) xrr_cfg_set(LOOK[i], v);
    }
    if (start && !screens_extendrr()) return -1;
    if (own) { if (on[0] || on[1]) xrr_log("CDJVIEW_OLD cdjview or visualiser is on in ExtendRR.txt, but its view line decides: %s", NAME[now]); return -1; }
    if (start && on[0] && on[1]) xrr_log("CDJVIEW_OLD cdjview and visualiser are both on in ExtendRR.txt, one screen at a time: VJ View. SCREEN in the menu changes it");
    if (news[1] && on[1]) return VIEW_VJ;
    if (news[0] && on[0]) return VIEW_CDJ;
    if ((news[0] && now == VIEW_CDJ) || (news[1] && now == VIEW_VJ)) return on[1] ? VIEW_VJ : on[0] ? VIEW_CDJ : VIEW_PLAYER;      /* switched off */
    return -1;
}
