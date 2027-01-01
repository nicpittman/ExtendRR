/* radio_lib.c -- ExtendRR: RR Radio reads the stick's songs and playlists out of the browser's library.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The library is locked for a few hundred songs at a time, so the browser never waits; if it changes meanwhile, the
 * reading starts again.
 */
#include "../browse/browser_sort.h"
#include "../setlist/history.h"
#include "radio_int.h"

#define HOLD 256

static int let_in(unsigned gen)                  /* the others, for a moment. 1 = still the same library */
{
    pthread_mutex_unlock(&g_lib_mx);
    usleep(50);
    pthread_mutex_lock(&g_lib_mx);
    return g_lib_gen == gen;
}
static int copy(pick_lib *to, int kind, unsigned *gen)       /* 1 = done, 0 = no songs or no memory, -1 = it changed */
{
    uint32_t lists = 0, entries = 0, n = 0, np = 0;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(kind);
    *gen = g_lib_gen;
    if (l) { n = l->n; np = l->np; for (uint32_t i = 0; i < np; i++) if (!l->pl[i].folder && l->pl[i].cnt) { lists++; entries += l->pl[i].cnt; } }
    pthread_mutex_unlock(&g_lib_mx);
    if (!n) return 0;
    if (!pick_begin(to, n, lists, entries)) { xrr_log("SONGS no memory for a copy of %u", (unsigned)n); return 0; }
    pthread_mutex_lock(&g_lib_mx);
    int same = g_lib_gen == *gen;                /* then l is still there: it is freed only with a new number */
    for (uint32_t i = 0; same && i < n; i++) {
        const struct trk *t = &l->t[i]; const char *p = l->pool;
        pick_add(to, t->id, p + t->path, p + t->title, p + t->artist, p + t->genre, t->bpm_x100, (int)t->keyn - 1, t->rating, t->plays > 0);
        if (i % HOLD == HOLD - 1) same = let_in(*gen);
    }
    for (uint32_t i = 0; same && i < np; i++) {
        const struct pls *p = &l->pl[i];
        if (!p->folder && p->cnt) pick_add_list(to, p->id, l->pl_trk + p->first, p->cnt, brw_by_hand(l, l->pl_trk + p->first, p->cnt));
        if (i % 16 == 15) same = let_in(*gen);
    }
    pthread_mutex_unlock(&g_lib_mx);
    if (!same) return -1;
    pick_end(to);
    return 1;
}
int radio_lib_read(pick_lib *to, int kind, unsigned *gen)
{
    long t0 = xrr_now_ms(); int rc = -1;
    memset(to, 0, sizeof *to);
    for (int i = 0; i < 3 && rc < 0; i++) { rc = copy(to, kind, gen); if (rc != 1) pick_free(to); }
    if (rc == 1) xrr_log("SONGS copied from USB%d: %u, %u playlists, %d genres, %u KB, %ld ms", kind - 1, (unsigned)to->n, (unsigned)to->lists, to->genres,
                         (unsigned)((to->cap * (sizeof *to->song + 8) + to->lcap * sizeof *to->list + to->ecap * 4) / 1024), xrr_now_ms() - t0);
    return rc == 1;
}

void radio_lib_names(int kind, uint32_t id, char *title, char *artist, size_t n)
{
    char t[200] = "", a[200] = "";
    if (xrr_browse_track(kind, id, t, a, sizeof t)) t[0] = a[0] = 0;
    brw_font_text(title, n, t, strlen(t)); brw_font_text(artist, n, a, strlen(a));
}
void radio_lib_past(pick_lib *l, int kind, pick_past *a)
{
    struct xrr_played *h = malloc(HIST_MAX * sizeof *h);
    int n = h ? xrr_history(h, HIST_MAX) : 0;
    for (int i = n - 1; i >= 0; i--) {
        if ((int)(h[i].nr - a->seen) <= 0) continue;
        int s = h[i].kind == kind ? pick_find(l, h[i].id) : -1, k = 0;
        uint32_t what = s < 0 ? pick_what(h[i].title, h[i].artist) : l->song[s].what;
        while (k < a->nheard && a->heard[k] != what) k++;
        if (k == a->nheard) pick_heard(l, a, what);
    }
    if (n > 0) a->seen = h[0].nr;
    free(h);
}
