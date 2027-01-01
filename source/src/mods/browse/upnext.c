/* upnext.c -- ExtendRR: UP NEXT, the songs to play next (upnext.h), and what the browser needs of it.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * An entry is kept like a song of HISTORY (setlist/history.h), with a copy of its texts, so it can be named while
 * its stick is gone. A song is the same when its number and its file's name are, on either stick.
 *
 * g_mx is held only to copy or to change the list, and nothing else is ever locked meanwhile: it may be taken
 * under g_lib_mx, never the other way round.
 */
#include "browse_int.h"
#include "upnext.h"
#include "brw_look.h"
#include "../setlist/history.h"

static struct xrr_played g_q[UP_MAX]; static int g_n;            /* in order; .at: its length in seconds */
static unsigned g_nr, g_gen;
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;

/* under g_mx */
static void changed(void) { __atomic_add_fetch(&g_gen, 1, __ATOMIC_RELEASE); }
static void put_at(int i, struct xrr_played s) { memmove(&g_q[i + 1], &g_q[i], (size_t)(g_n - i) * sizeof g_q[0]); g_q[i] = s; g_n++; changed(); }
static struct xrr_played take_at(int i) { struct xrr_played s = g_q[i]; memmove(&g_q[i], &g_q[i + 1], (size_t)(--g_n - i) * sizeof g_q[0]); changed(); return s; }
static int by_nr(unsigned nr) { for (int i = 0; i < g_n; i++) if (g_q[i].nr == nr) return i; return -1; }
static int by_song(uint32_t id, uint32_t file) { for (int i = 0; i < g_n; i++) if (g_q[i].id == id && g_q[i].file == file) return i; return -1; }

int xrr_upnext_take(unsigned nr)
{
    pthread_mutex_lock(&g_mx);
    int i = by_nr(nr), n;
    if (i >= 0) take_at(i);
    n = g_n;
    pthread_mutex_unlock(&g_mx);
    if (i >= 0) xrr_log("UPNEXT taken out: %d in the queue", n);
    return i >= 0;
}
unsigned xrr_upnext_changed(void) { return __atomic_load_n(&g_gen, __ATOMIC_ACQUIRE) + __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE); }

/* the first cap songs that can be loaded now */
static int ready(upnext_song *o, int cap)
{
    struct { unsigned nr; int kind; uint32_t id, file; } q[UP_MAX];
    struct { int kind; uint32_t id; } deck[DECKS_MOST] = { { 0, 0 } }; struct xdeck x;
    int n, k = 0;
    for (int d = 0; d < 2; d++) {
        uint32_t st = 0, id = 0; int kind = 0;
        if (rrp_deck_rec(d, &st, &kind, &id)) return 0;          /* just being changed: it may be the first one */
        if (!rrp_deck_bare(st)) { deck[d].kind = kind; deck[d].id = id; }
    }
    for (int d = 2; d < decks_now(); d++) if (xdeck_now(d, &x) && x.id) { deck[d].kind = x.kind; deck[d].id = x.id; }          /* before the library's lock */
    pthread_mutex_lock(&g_mx);
    n = g_n;
    for (int i = 0; i < n; i++) { q[i].nr = g_q[i].nr; q[i].kind = g_q[i].kind; q[i].id = g_q[i].id; q[i].file = g_q[i].file; }
    pthread_mutex_unlock(&g_mx);
    if (!n) return 0;
    pthread_mutex_lock(&g_lib_mx);
    for (int i = 0; i < n && k < cap; i++) {
        const struct xrr_played p = { .id = q[i].id, .file = q[i].file, .kind = (uint8_t)q[i].kind };
        int ti, on = 0; const struct lib *l = brw_hist_where(&p, &ti);
        for (int d = 0; l && d < DECKS_MOST; d++) on |= deck[d].kind == l->kind && deck[d].id == p.id;
        if (!l || on) continue;
        o[k++] = (upnext_song){ q[i].nr, l->kind, p.id };
    }
    pthread_mutex_unlock(&g_lib_mx);
    return k;
}
int xrr_upnext_first(upnext_song *s) { return ready(s, 1); }
int xrr_upnext_count(void) { upnext_song s[UP_MAX]; return ready(s, UP_MAX); }

/* ------------------------------- the browser ------------------------------ */
static int put_song(int kind, uint32_t id, int add_only, int *left)
{
    struct xrr_played s = { .id = id, .kind = (uint8_t)kind };
    int r = UP_NONE, ti;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(kind);
    if (l && (ti = brw_lib_find(l, id)) >= 0) {
        const struct trk *t = &l->t[ti];
        r = UP_FULL;
        s.file = xrr_history_file(l->pool + t->path); s.at = t->secs; s.bpm_x10 = (t->bpm_x100 + 5) / 10;
        snprintf(s.title, sizeof s.title, "%s", l->pool + t->title); snprintf(s.artist, sizeof s.artist, "%s", l->pool + t->artist); snprintf(s.key, sizeof s.key, "%s", l->pool + t->key);
    }
    pthread_mutex_unlock(&g_lib_mx);
    if (r == UP_NONE) return r;
    pthread_mutex_lock(&g_mx);
    int i = by_song(id, s.file);
    if (i >= 0) { if (!add_only) take_at(i); r = UP_REMOVED; }
    else if (g_n < UP_MAX) { if (!++g_nr) g_nr = 1; s.nr = g_nr; put_at(g_n, s); r = UP_ADDED; }
    *left = g_n;
    pthread_mutex_unlock(&g_mx);
    return r;
}
int brw_up_add(int kind, uint32_t id) { int n; return put_song(kind, id, 1, &n); }
int brw_up_clear(void)
{
    pthread_mutex_lock(&g_mx);
    int n = g_n;
    g_n = 0; if (n) changed();
    pthread_mutex_unlock(&g_mx);
    if (n) xrr_log("UPNEXT cleared: %d songs", n);
    return n;
}
int brw_up_tag(int kind, uint32_t id)
{
    int n = 0, r = put_song(kind, id, 0, &n);
    if (r != UP_NONE) xrr_log("UPNEXT %s: %d in the queue", r == UP_ADDED ? "added" : r == UP_REMOVED ? "taken out" : "full", n);
    return r;
}
int brw_up_title(int kind, uint32_t id, const char *utf8)
{
    int ti = -1, ok = 0;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(kind);
    if (l && (ti = brw_lib_find(l, id)) >= 0) { const char *t = l->pool + l->t[ti].title; ok = !*t || !strcmp(t, utf8); }
    pthread_mutex_unlock(&g_lib_mx);
    return ok;
}
int brw_up_move(unsigned nr, unsigned before)
{
    pthread_mutex_lock(&g_mx);
    int i = by_nr(nr), to = before ? by_nr(before) : g_n;
    if (i >= 0 && to >= 0 && i != to) { struct xrr_played s = take_at(i); put_at(to > i ? to - 1 : to, s); }
    pthread_mutex_unlock(&g_mx);
    return i >= 0 && to >= 0;
}

/* Browse worker: what counts as played is off. A song that is played now and queued after it counted stays: that
 * play is an old one. */
void brw_up_watch(void)
{
    static unsigned gen, seen;
    unsigned g = xrr_history_gen();
    if (g == gen) return;
    gen = g;
    struct xrr_played p[4]; int n = xrr_history(p, 4), off = 0; unsigned top = seen;       /* two decks, every 200 ms: never more than 2 */
    pthread_mutex_lock(&g_mx);
    for (int k = n - 1; k >= 0; k--) {
        if (p[k].nr <= seen) continue;
        if (p[k].nr > top) top = p[k].nr;
        for (int i = 0; i < g_n && p[k].id; i++) if (g_q[i].id == p[k].id && (p[k].file ? g_q[i].file == p[k].file : g_q[i].kind == p[k].kind)) { take_at(i); off++; break; }
    }
    int left = g_n;
    pthread_mutex_unlock(&g_mx);
    seen = top;
    if (off) xrr_log("UPNEXT %d played: %d left in the queue", off, left);
}

/* what the browser shows: a copy, in the order the DJ is about to make. Menu thread */
static struct xrr_played g_c[UP_MAX]; static int g_cn; static unsigned g_cgen = ~0u;
int brw_up_news(int again)
{
    if (!again && g_cgen == __atomic_load_n(&g_gen, __ATOMIC_ACQUIRE)) return 0;
    pthread_mutex_lock(&g_mx);
    g_cn = g_n; g_cgen = g_gen; memcpy(g_c, g_q, (size_t)g_n * sizeof g_c[0]);
    pthread_mutex_unlock(&g_mx);
    return 1;
}
int brw_up_count(void) { return g_cn; }
const struct xrr_played *brw_up(int i) { return &g_c[i]; }
int brw_up_find(unsigned nr) { for (int i = 0; i < g_cn; i++) if (g_c[i].nr == nr) return i; return -1; }
void brw_up_offer(unsigned nr, int to)
{
    int i = brw_up_find(nr);
    if (i < 0) return;
    struct xrr_played s = g_c[i];
    if (to >= g_cn) to = g_cn - 1;
    for (; i < to; i++) g_c[i] = g_c[i + 1];
    for (; i > to; i--) g_c[i] = g_c[i - 1];
    g_c[i] = s;
}
/* under g_lib_mx: xrr_upnext_first for the order on the screen */
static unsigned next_up(const brw_now *b)
{
    for (int q = 0, ti; q < g_cn; q++) {
        const struct lib *l = brw_hist_where(&g_c[q], &ti); int on = 0;
        for (int d = 0; l && d < DECKS_MOST; d++) on |= b->mark_kind[d] == l->kind && b->mark[d] == g_c[q].id;
        if (l && !on) return g_c[q].nr;
    }
    return 0;
}
void brw_up_rows(brw_now *b, unsigned gen)
{
    if (!g_cn) return;
    pthread_mutex_lock(&g_lib_mx);
    const unsigned next = next_up(b);
    for (int r = 0; r < BRW_ROWS && b->v->top + r < b->n; r++) {
        int i = b->v->top + r;
        const struct item *it = &b->it[i];
        if (b->up) { b->place[r] = (uint8_t)(b->up[i].nr == next ? PLACE_NEXT : i + 1); continue; }
        for (int q = 0; it->type == I_TRACK && q < g_cn; q++) {
            if (g_c[q].id != it->key || brw_gone(b, i)) continue;
            const struct lib *l = g_lib_gen == gen ? brw_lib_of(brw_src(b, i)) : NULL;      /* another library since: its numbers mean other songs */
            int ti = l ? brw_lib_find(l, it->key) : -1;
            if (ti >= 0 && g_c[q].file == xrr_history_file(l->pool + l->t[ti].path)) { b->place[r] = g_c[q].nr == next ? PLACE_NEXT : PLACE_QUEUED; break; }
        }
    }
    pthread_mutex_unlock(&g_lib_mx);
}
