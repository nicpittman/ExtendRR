/* galaxy_lib.c -- ExtendRR: GALAXY, what is shown, copied out of the library (galaxy_in.h): both sticks or one, a folder with all below it, a playlist, or
 * songs that were written down.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * GALAXY's own thread, in idle time. The library is held for a few hundred songs at a time, so nobody waits for it; when it changes meanwhile, all
 * of it is thrown away and begun again. Nothing is allocated while it is held.
 *
 * Each song is on the map once: also when several playlists have it, and also when both sticks do. The same song on both sticks (title, artist, BPM and
 * length) is USB1's, and keeps USB2's number beside it (gal.twin). The playlists and the HISTORY of all of the stick say which songs go together,
 * whatever part of it is shown.
 */
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../../core/xrr.h"
#include "../browse/browser_sort.h"
#include "../browse/browse_more.h"
#include "galaxy_in.h"

#define HOLD  256                                /* songs looked at while the library is held */
#define MOST_LISTS 65000u                        /* folders and playlists, their numbers in 16 bits */

typedef struct {                                 /* one stick */
    const struct lib *l; int kind; uint32_t n, np;
    const struct grp *h; const uint32_t *ht; uint32_t nh;
    uint32_t *at;                                /* of each song there: its place on the map, from 1; 0 = it is not shown. While counting: 1 */
    uint16_t *top;                               /* of each folder and list: which of those right below what is shown leads there, from 1; 0 = none */
    gal_key *by;                                 /* the lists with a top, by it */
    uint32_t bys, tops, root;                    /* root: the folder they are below, 0 = the stick */
} stick;
static unsigned g_gen; static uint32_t g_looked;

static int let_in(void)                          /* the others, for a moment. 1 = still the same library */
{
    pthread_mutex_unlock(&g_lib_mx);
    usleep(50);
    pthread_mutex_lock(&g_lib_mx);
    g_looked = 0;
    return g_lib_gen == g_gen;
}
static int looked(uint32_t n) { return (g_looked += n) < HOLD || let_in(); }                 /* at so many more. The same */
static int hold(void) { pthread_mutex_lock(&g_lib_mx); g_looked = 0; return g_lib_gen == g_gen; }
static void let_go(void) { pthread_mutex_unlock(&g_lib_mx); }
static size_t room(const char *t) { size_t n = 1; for (; *t; t++) n += *t & 0x80 ? 2 : 1; return n; }      /* two bytes of another script become up to three letters of ours */
static int ticked(const struct gal_set *s, int src, uint32_t id) { for (uint32_t i = 0; s && i < s->n; i++) if (s->of[i].id == id && s->of[i].src == src) return 1; return !s; }

/* ------------------------------- what is shown ------------------------------ */
/* stick.top for all that is below folder id. No folder is gone into twice, so one that is inside itself has an end too */
static int below(stick *p, uint32_t id, const struct gal_set *only)
{
    const struct pls *l = p->l->pl; uint32_t todo = 0;       /* p->by: the folders still to look into */
    p->root = id;
    for (uint32_t i = 0; i < p->np; i++) if (l[i].parent == id && l[i].id != id && ticked(only, p->kind, l[i].id)) { p->top[i] = (uint16_t)++p->tops; if (l[i].folder) p->by[todo++].i = i; }
    if (!looked(p->np)) return 0;
    for (uint32_t k = 0; k < todo; k++) {
        const uint32_t f = p->by[k].i;
        for (uint32_t i = 0; i < p->np; i++) if (l[i].parent == l[f].id && !p->top[i] && l[i].id != id) { p->top[i] = p->top[f]; if (l[i].folder) p->by[todo++].i = i; }
        if (!looked(p->np)) return 0;
    }
    p->bys = 0;
    for (uint32_t i = 0; i < p->np; i++) if (p->top[i] && !l[i].folder && l[i].cnt) p->by[p->bys++] = (gal_key){ p->top[i], i };
    return looked(p->np);
}
static int list(stick *p, uint32_t i)            /* its songs are shown */
{
    const uint32_t *t = p->l->pl_trk + p->l->pl[i].first, n = p->l->pl[i].cnt;
    for (uint32_t k = 0; k < n; k++) p->at[t[k]] = 1;
    return looked(n + 1);
}
static int shown(stick *p, const struct gal_scope *s)        /* stick.at; 0 = the library changed */
{
    const int tree = s->src && (s->what == GS_STICK || s->what == GS_FOLDER);
    if (tree && !below(p, s->what == GS_FOLDER ? s->id : 0, s->set)) return 0;
    if (s->what == GS_STICK && !s->set) for (uint32_t i = 0; i < p->n; i++) p->at[i] = 1;
    else if (tree) { for (uint32_t k = 0; k < p->bys; k++) if (!list(p, p->by[k].i)) return 0; }
    else if (s->what == GS_LIST) { for (uint32_t i = 0; i < p->np; i++) if (p->l->pl[i].id == s->id && !p->l->pl[i].folder) return list(p, i); }
    else for (uint32_t k = 0; s->set && k < s->set->n; k++) {
        const int ti = s->set->of[k].src == p->kind ? brw_lib_find(p->l, s->set->of[k].id) : -1;
        if (ti >= 0) p->at[ti] = 1;
        if (!looked(4)) return 0;
    }
    return 1;
}
struct sums { uint32_t songs, lists, entries, hist, kids, longest; size_t text; };
static uint32_t here(const stick *p, const uint32_t *t, uint32_t n) { uint32_t m = 0; for (uint32_t k = 0; k < n; k++) m += p->at[t[k]] != 0; return m; }
static int counted(const stick *p, struct sums *c)
{
    for (uint32_t i = 0; i < p->n; i++) if (p->at[i]) { const struct trk *t = &p->l->t[i]; c->songs++; c->text += room(p->l->pool + t->title) + room(p->l->pool + t->artist); if (!looked(1)) return 0; }
    for (uint32_t i = 0; i < p->np; i++) {
        const struct pls *q = &p->l->pl[i]; const uint32_t m = q->folder ? 0 : here(p, p->l->pl_trk + q->first, q->cnt);
        if (m) { c->lists++; c->entries += m; c->text += room(p->l->pool + q->name); if (q->cnt > c->longest) c->longest = q->cnt; }
        if (p->top[i]) c->text += room(p->l->pool + q->name);
        if (!looked(1 + (q->folder ? 0 : q->cnt))) return 0;
    }
    for (uint32_t i = 0; i < p->nh; i++) { c->hist += p->h[i].cnt + 1; if (p->h[i].cnt > c->longest) c->longest = p->h[i].cnt; }
    c->kids += p->tops;
    return 1;
}

/* ------------------------------ onto the map -------------------------------- */
/* of the songs of the first stick, in g->a by title and artist: the one that this song of the second one is too, -1 = none */
static int twin(const gal *g, uint32_t firsts, const struct lib *l, const struct trk *t)
{
    const uint32_t what = pick_what(l->pool + t->title, l->pool + t->artist); uint32_t a = 0, b = firsts;
    while (a < b) { const uint32_t m = (a + b) / 2; if (g->a[m].k < what) a = m + 1; else b = m; }
    for (; what && a < firsts && g->a[a].k == what; a++) {
        const uint32_t i = g->a[a].i; const int longer = (int)g->lib.song[i].secs - (int)t->secs, faster = (int)g->song[i].bpm - (int)t->bpm_x100;
        if (!g->twin[i] && longer >= -2 && longer <= 2 && faster >= -5 && faster <= 5) return (int)i;
    }
    return -1;
}
static int songs(gal *g, stick *p, uint32_t firsts)
{
    const struct lib *l = p->l;
    g->src = p->kind;
    for (uint32_t i = 0; i < p->n; i++) if (p->at[i]) {
        const struct trk *t = &l->t[i]; const int is = firsts ? twin(g, firsts, l, t) : -1;
        if (is >= 0) { g->twin[is] = t->id; p->at[i] = (uint32_t)is + 1; }
        else { gal_add(g, t->id, l->pool + t->path, l->pool + t->title, l->pool + t->artist, l->pool + t->genre, t->bpm_x100, (int)t->keyn - 1, t->plays > 0); g->lib.song[g->n - 1].secs = t->secs; p->at[i] = g->n; }
        if (!looked(1)) return 0;
    }
    return 1;
}
static uint32_t places(const stick *p, const uint32_t *t, uint32_t n, uint32_t *v, int gaps)         /* of these songs on the map; gaps: also where one is not */
{
    uint32_t m = 0;
    for (uint32_t k = 0; k < n; k++) if (p->at[t[k]]) v[m++] = p->at[t[k]] - 1; else if (gaps) v[m++] = GAL_END;
    return m;
}
static int lists(gal *g, const stick *p, uint32_t *v)
{
    const struct lib *l = p->l;
    for (uint32_t i = 0; i < p->np; i++) {
        const struct pls *q = &l->pl[i]; const uint32_t *t = l->pl_trk + q->first, m = q->folder ? 0 : places(p, t, q->cnt, v, 0);
        if (m) gal_add_list(g, l->pool + q->name, v, m, brw_by_hand(l, t, q->cnt));
        if (!looked(1 + 2 * m)) return 0;
    }
    for (uint32_t i = 0; i < p->nh; i++) { gal_add_hist(g, v, places(p, p->ht + p->h[i].first, p->h[i].cnt, v, 1)); if (!looked(p->h[i].cnt)) return 0; }
    return 1;
}
/* gal_song.kid: which one of those right below. A song that is in several belongs to the smallest: that says the most about it, and none is lost in a larger one */
static int kids(gal *g, const stick *p, uint32_t *n, uint32_t *seen)         /* n: one for each, seen: one for each song on the map; both 0 */
{
    const struct lib *l = p->l;
    for (uint32_t i = 0; i < p->np; i++) if (p->top[i] && l->pl[i].parent == p->root) gal_add_kid(g, l->pool + l->pl[i].name, l->pl[i].id, l->pl[i].folder);       /* the tops were given out in this order */
    if (!looked(p->np)) return 0;
    for (int put = 0; put < 2; put++) for (uint32_t k = 0; k < p->bys; k++) {
        const struct pls *q = &l->pl[p->by[k].i]; const uint32_t top = p->by[k].k;
        for (uint32_t e = 0; e < q->cnt; e++) {
            const uint32_t at = p->at[l->pl_trk[q->first + e]]; if (!at) continue;
            if (!put) { if (seen[at - 1] != top) { seen[at - 1] = top; n[top]++; } }
            else { gal_song *s = &g->song[at - 1]; if (!s->kid || n[top] < n[s->kid]) s->kid = (uint16_t)top; }
        }
        if (!looked(q->cnt + 1)) return 0;
    }
    return 1;
}

static void done(stick *p) { for (int k = 0; k < 2; k++) { free(p[k].at); free(p[k].top); free(p[k].by); } }
static int copy(gal *g, const struct gal_scope *s, stick *p, unsigned *gen)
{
    struct sums c = { 0 }; int parts = 0, is; uint32_t *v = NULL, *n = NULL, *seen = NULL;
    pthread_mutex_lock(&g_lib_mx);
    *gen = g_gen = g_lib_gen; g_looked = 0;
    for (int kind = 2; kind <= 3; kind++) {
        const struct lib *l = !s->src || s->src == kind ? brw_lib_of(kind) : NULL;
        if (l && l->n) { stick *q = &p[parts++]; q->l = l; q->kind = kind; q->n = l->n; q->np = l->np < MOST_LISTS ? l->np : MOST_LISTS; q->nh = brw_hist_lists(l, &q->h, &q->ht); }
    }
    let_go();
    if (!parts) return GW_NONE;
    for (int k = 0; k < parts; k++) {
        p[k].at = calloc(p[k].n + 1, sizeof *p[k].at); p[k].top = calloc(p[k].np + 1, sizeof *p[k].top); p[k].by = malloc((p[k].np + 1) * sizeof *p[k].by);
        if (!p[k].at || !p[k].top || !p[k].by) return GW_ROOM;
    }
    is = hold();
    for (int k = 0; is && k < parts; k++) is = shown(&p[k], s) && counted(&p[k], &c);
    let_go();
    if (!is) return GW_WAIT;
    if (!c.songs) return GW_EMPTY;
    const int two = parts == 2 && s->what == GS_STICK; const uint32_t many = two ? 3 : c.kids;
    if (!gal_begin(g, c.songs, c.lists, c.entries, c.hist, c.text + 32) || (parts == 2 && !gal_two(g)) || (many && !gal_kids(g, many))) return GW_ROOM;
    is = hold();
    if (is) is = songs(g, &p[0], 0);
    let_go();
    if (is && parts == 2) {
        const uint32_t firsts = g->n;
        for (uint32_t i = 0; i < firsts; i++) g->a[i] = (gal_key){ g->lib.song[i].what, i };
        gal_sort(g->a, firsts);
        is = hold();
        if (is) is = songs(g, &p[1], firsts);
        let_go();
    }
    if (!is) return GW_WAIT;
    v = malloc((c.longest + 1) * sizeof *v); n = calloc(c.kids + 1, sizeof *n); seen = c.kids ? calloc(g->n + 1, sizeof *seen) : NULL;
    if (!v || !n || (c.kids && !seen)) { free(v); free(n); free(seen); return GW_ROOM; }
    if (c.kids) gal_sort(p[0].by, p[0].bys);
    is = hold();
    for (int k = 0; is && k < parts; k++) is = lists(g, &p[k], v);
    if (is && c.kids) is = kids(g, &p[0], n, seen);
    let_go();
    free(v); free(n); free(seen);
    if (!is) return GW_WAIT;
    if (two) {
        gal_add_kid(g, "USB1", 2, 0); gal_add_kid(g, "USB2", 3, 0); gal_add_kid(g, "ON BOTH STICKS", 0, 0);
        for (uint32_t i = 0; i < g->n; i++) g->song[i].kid = g->twin[i] ? 3 : g->song[i].src == 3 ? 2 : 1;
    }
    gal_end(g);
    return GW_READY;
}
int gal_copy(gal *g, const struct gal_scope *s, unsigned *gen)
{
    stick p[2]; memset(p, 0, sizeof p); memset(g, 0, sizeof *g);
    const int r = copy(g, s, p, gen);
    done(p);
    return r;
}
