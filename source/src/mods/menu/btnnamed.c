/* btnnamed.c -- ExtendRR: a button by what it does (see btnnamed.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "../../ask/btnnamed.h"
#include "buttons.h"
#include "../../ask/settings.h"

static int works(const btn *b)
{
    int i, st;
    if (!btn_there(b)) return 0;
    if (!b->set || (i = btn_row(b)) < 0) return 1;
    st = set_state(i, -1);
    return st != SET_NA && st != SET_OFF && st != SET_STOCK;
}
int btn_named(const char *does, char *o, size_t n)
{
    const btn *off = NULL, *second = NULL;            /* second: SHIFT + CUE/LOOP CALL is another way to a page, named only where it is the one way */
    o[0] = 0;
    for (int i = 0; i < btn_n; i++) {
        if (strcmp(btn_all[i].what, does)) continue;
        if (works(&btn_all[i]) && btn_all[i].set && !strcmp(btn_all[i].set, "call_keys")) { if (!second) second = &btn_all[i]; continue; }
        if (works(&btn_all[i])) { btn_text(&btn_all[i], o, n); return 1; }
        if (!off) off = &btn_all[i];
    }
    if (second) { btn_text(second, o, n); return 1; }
    if (off) btn_text(off, o, n);
    return off ? 0 : -1;
}
