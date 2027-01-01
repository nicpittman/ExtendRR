/* stockscreen.c -- ExtendRR: which of its screens the player shows, in the log.
 *
 * One line at each change, with the last keys, how long ago they were and who had them: a stock page that nobody asked for says so by
 * itself then ("STOCK_SCREEN PLAY -> BROWSE, ours: list; BACK 140 ms before, went to the player; BROWSE 260 ms before, kept").
 * It only reads (platform/stockui.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include "../../core/xrr.h"
#include "../../platform/input.h"
#include "../../platform/stockui.h"
#include "stockscreen.h"

#define MAX_LINES 1000                            /* a session has some hundred */
#define OLD_MS    3000                            /* a key before the last one counts so long */

static const char *screen(int at)
{
    return at == 1 ? "PLAY" : at == 2 ? "BROWSE" : at == 3 ? "TAG LIST" : at == 4 ? "INFO" : at == 6 ? "UTILITY" : at == 10 ? "SERVICE" : at < 0 ? "unknown" : "another";
}
static const char *key(unsigned id, char *b, size_t n)
{
    static const struct { unsigned id; const char *name; } K[] = {
        { RRP_KEY_BROWSE, "BROWSE" }, { RRP_KEY_MENU, "MENU" }, { RRP_KEY_BACK, "BACK" }, { RRP_KEY_TAGLIST, "TAG LIST" }, { RRP_KEY_INFO, "INFO" },
        { RRP_KEY_KNOB, "the knob" }, { RRP_KEY_LOAD, "LOAD" }, { RRP_KEY_SHIFT, "SHIFT" }, { RRP_KEY_USB1, "USB 1" }, { RRP_KEY_USB2, "USB 2" } };
    for (unsigned i = 0; i < sizeof K / sizeof *K; i++) if (K[i].id == id) return K[i].name;
    snprintf(b, n, "key %04x", id);
    return b;
}

void stockscreen_tick(const char *ours, long now)
{
    static int was = -2, was_menu, was_box, lines;
    int at = rrp_stock_screen(), menu = rrp_stock_menu(), box = rrp_stock_box();
    if (at == was && menu == was_menu && box == was_box) return;
    if (was != -2 && lines < MAX_LINES) {
        char line[240], nm[16], as[16]; int n = snprintf(line, sizeof line, "STOCK_SCREEN %s%s -> %s%s", screen(was), was_menu ? " + its menu" : "", screen(at), menu ? " + its menu" : "");
        if (box > 0) n += snprintf(line + n, sizeof line - (size_t)n, ", its box %d", box);
        n += snprintf(line + n, sizeof line - (size_t)n, ", ours: %s", ours);
        for (unsigned k = 0; k < 3 && n < (int)sizeof line - 1; k++) {
            unsigned id; long when; int who = xrr_key_last(k, &id, &when);
            if (who < 0 || (k && now - when > OLD_MS)) break;
            n += snprintf(line + n, sizeof line - (size_t)n, "; %s %ld ms before, %s%s", key(id, nm, sizeof nm), now - when, who == 0 ? "kept" : "went to the player", who > 1 ? " as " : "");
            if (who > 1 && n < (int)sizeof line - 1) n += snprintf(line + n, sizeof line - (size_t)n, "%s", key((unsigned)who, as, sizeof as));
        }
        xrr_log("%s", line);
        if (++lines == MAX_LINES) xrr_log("STOCK_SCREEN %d lines: no more of them in this session", lines);
    }
    was = at; was_menu = menu; was_box = box;
}
