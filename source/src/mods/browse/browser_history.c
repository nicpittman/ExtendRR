/* browser_history.c -- ExtendRR: HISTORY in the MODS browser: the songs played since power on, newest first,
 * and which rows of the other lists are among them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What counts as played, and the list itself, is the set list's (setlist/history.h): memory only, nothing is
 * written. A build without it, or a player it does not know, has no HISTORY and no marks.
 *
 * Here a copy of that list, taken before g_lib_mx (never the other way round), and where each song is now: the
 * stick may be gone, or be in the other slot. A song is the same when its number and its file's name are. What
 * is there is shown and loaded as the library has it; the rest is shown as it was played, and does not load.
 * Menu thread.
 */
#include "browse_int.h"
#include "brw_look.h"
#include "../setlist/history.h"

/* setlist.c has the real ones */
__attribute__((weak)) unsigned xrr_history_gen(void) { return 0; }
__attribute__((weak)) int xrr_history(struct xrr_played *out, int cap) { (void)out; (void)cap; return 0; }

static struct xrr_played g_h[HIST_MAX]; static int g_n;
static unsigned g_gen;                           /* the one of g_h; 0 = nobody keeps a list */

int brw_hist_news(void)
{
    unsigned gen = xrr_history_gen();
    if (gen == g_gen) return 0;
    g_gen = gen; g_n = gen ? xrr_history(g_h, HIST_MAX) : 0;      /* one that comes in between is news again */
    return 1;
}
int brw_hist_count(void) { return g_gen ? g_n : -1; }
const struct xrr_played *brw_hist(int i) { return &g_h[i]; }

static int same(const struct xrr_played *p, const struct lib *l, const struct trk *t)
{
    if (p->file) return p->file == xrr_history_file(l->pool + t->path);
    return p->kind == l->kind && !strncmp(p->title, l->pool + t->title, sizeof p->title - 1);
}
const struct lib *brw_hist_where(const struct xrr_played *p, int *ti)
{
    for (int k = 0; k < 2; k++) {                /* its own slot first */
        const struct lib *l = p->kind == 2 || p->kind == 3 ? brw_lib_of(k ? 5 - p->kind : p->kind) : NULL;
        if (l && p->id && (*ti = brw_lib_find(l, p->id)) >= 0 && same(p, l, &l->t[*ti])) return l;
    }
    return NULL;
}

unsigned brw_hist_rows(const struct item *it, int n, int src, unsigned gen, const struct brw_play *mixed)
{
    unsigned out = 0; int locked = 0;
    const struct lib *l = NULL;
    for (int r = 0; r < n; r++) for (int i = 0; it[r].type == I_TRACK && i < g_n; i++) {
        if (g_h[i].id != it[r].key) continue;
        if (mixed && mixed[r].gone) break;
        if (!locked) { pthread_mutex_lock(&g_lib_mx); locked = 1; }
        l = g_lib_gen == gen ? brw_lib_of(mixed ? mixed[r].src : src) : NULL;      /* another library since: its numbers mean other songs */
        int ti = l ? brw_lib_find(l, it[r].key) : -1;
        if (ti >= 0 && same(&g_h[i], l, &l->t[ti])) { out |= 1u << r; break; }
    }
    if (locked) pthread_mutex_unlock(&g_lib_mx);
    return out;
}
