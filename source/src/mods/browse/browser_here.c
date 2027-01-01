/* browser_here.c -- ExtendRR: SEARCH in the list that is open: which songs those are.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * BROWSE held while a list is open searches in that list: a playlist, all playlists of a folder, an artist, a genre, BEST MATCHES,
 * HISTORY, TAG LIST or UP NEXT. Its songs are written down once, by stick and number, all of them, whatever filter is on. So the list may
 * change or the stick be read again meanwhile; a song that is not there any more is not found. From the decks BROWSE held searches
 * the whole stick, as always, and TRACK is the whole stick.
 *
 * TAG LIST, UP NEXT and THIS SESSION have songs of both sticks. What is found in them is a list like those (brw_play).
 *
 * The last few are kept, each under a number of its own, which is the place's ctx (brw_v.ctx; 0 = the whole stick): BACK may lead from a
 * search in one list to the search in another before it.
 */
#include <stdlib.h>
#include <string.h>
#include "browser_in.h"
#include "find.h"
#include "../galaxy/galaxy.h"

static struct here { struct brw_in *s; uint32_t n; unsigned nr; int both; char name[64]; } H[4];         /* nr 0: free */
static unsigned g_nr;

static struct here *now(void)
{
    for (int i = 0; brw_v.cat == C_FIND && brw_v.lvl >= L_LIST && brw_v.ctx && i < 4; i++) if (H[i].nr == brw_v.ctx) return &H[i];
    return NULL;
}
const char *brw_here_name(void) { const struct here *h = now(); return h ? h->name : NULL; }
int  brw_here_both(void) { const struct here *h = now(); return h && h->both; }

static struct here N;                            /* the one being written down */
static void put(int kind, uint32_t id) { N.s[N.n++] = (struct brw_in){ (uint8_t)kind, id }; }
static int room(uint32_t n) { return (N.s = malloc(((size_t)n + 1) * sizeof *N.s)) != NULL; }

/* is list p somewhere in folder id? */
static int under(const struct lib *l, const struct pls *p, uint32_t id)
{
    for (int deep = 0; p && p->parent && deep < 2 * MAXFOLD; deep++) {
        if (p->parent == id) return 1;
        const struct pls *up = NULL;
        for (uint32_t i = 0; i < l->np && !up; i++) if (l->pl[i].id == p->parent) up = &l->pl[i];
        p = up;
    }
    return 0;
}
/* every song of a folder once, in the order of its lists. Under g_lib_mx */
static int folder(const struct lib *l, uint32_t id)
{
    uint8_t *in = calloc((size_t)l->n / 8 + 1, 1);
    const int ok = in && room(l->n);
    for (uint32_t i = 0; ok && i < l->np; i++) {
        const struct pls *p = &l->pl[i];
        if (p->folder || !p->cnt || !under(l, p, id)) continue;
        for (uint32_t k = 0; k < p->cnt; k++) {
            const uint32_t ti = l->pl_trk[p->first + k];
            if (in[ti / 8] >> ti % 8 & 1) continue;
            in[ti / 8] |= (uint8_t)(1u << ti % 8); put(l->kind, l->t[ti].id);
        }
    }
    free(in);
    return ok;
}

unsigned brw_here_take(void)
{
    int n; const char *text, *name = ""; const struct item *it = brw_items(&n, &text); const brw_play *p = brw_plays(); const struct brw_place *v = &brw_v;
    int ok = 0;
    memset(&N, 0, sizeof N);
    if (brw_sky()) {                             /* on the map: what it shows */
        struct gal_who *w; const uint32_t m = brw_sky_songs(&w, &name, &N.both);
        ok = m && room(m); for (uint32_t i = 0; ok && i < m; i++) put(w[i].src, w[i].id);
        free(w);
    } else if (v->cat == C_FIND || v->cat == C_TRACK || v->lvl < L_LIST) return 0;
    else if (v->lvl == L_LIST) {
        if (v->cat != C_PLAYLIST || !v->nfold) return 0;
        name = v->crumb[v->nfold - 1];
        pthread_mutex_lock(&g_lib_mx);
        const struct lib *l = brw_lib_of(v->src);
        ok = l && folder(l, v->fold[v->nfold - 1]);
        pthread_mutex_unlock(&g_lib_mx);
    } else if (p) {                              /* of both sticks: only what can be loaded */
        name = v->cat == C_MY ? v->ctxname : v->cat == C_TAG ? "TAG LIST" : v->cat == C_UP ? "UP NEXT" : "THIS SESSION";
        ok = room((uint32_t)n); N.both = 1;
        for (int i = 0; ok && i < n; i++) if (it[i].type == I_TRACK && !p[i].gone) put(p[i].src, it[i].key);
    } else {
        name = v->cat == C_MIX || v->cat == C_STEMS ? brw_cat_name(v->cat) : v->ctxname;
        pthread_mutex_lock(&g_lib_mx);
        const struct lib *l = brw_lib_of(v->src); uint32_t m = 0;
        const uint32_t *t = l ? brw_songs_now(l, &m) : NULL;                     /* all of them, not only what a filter leaves */
        if (t) { ok = room(m); for (uint32_t i = 0; ok && i < m; i++) put(l->kind, l->t[t[i]].id); }
        pthread_mutex_unlock(&g_lib_mx);
        if (!t) { ok = room((uint32_t)n); for (int i = 0; ok && i < n; i++) if (it[i].type == I_TRACK) put(v->src, it[i].key); }        /* a list of HISTORY: it has no filter */
    }
    if (!ok || !N.n) { free(N.s); return 0; }
    snprintf(N.name, sizeof N.name, "%s", name);
    if (!++g_nr) g_nr = 1;
    N.nr = g_nr;
    free(H[g_nr % 4].s);                         /* the oldest */
    H[g_nr % 4] = N;
    xrr_log("BRW_FIND in '%.40s': %u songs", N.name, (unsigned)N.n);
    return g_nr;
}

/* under g_lib_mx */
int brw_here_find(const char *q, struct brw_find *o) { const struct here *h = now(); return h ? brw_find_in(h->s, h->n, h->nr, g_lib_gen, q, o) : -1; }
const uint32_t *brw_here_songs(const struct lib *l, const struct brw_find *f, uint32_t *n)
{
    static uint32_t ti[FIND_KEEP]; uint32_t m = 0; const struct here *h = now();
    for (uint32_t i = 0; h && i < f->n; i++) { const struct brw_in *s = &h->s[f->ti[i]]; const int t = s->kind == l->kind ? brw_lib_find(l, s->id) : -1; if (t >= 0) ti[m++] = (uint32_t)t; }
    *n = m;
    return ti;
}
int brw_here_song(const struct brw_find *f, uint32_t i, uint32_t *id) { const struct brw_in *s = &now()->s[f->ti[i]]; *id = s->id; return s->kind; }
