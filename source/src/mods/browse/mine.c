/* mine.c -- ExtendRR: playlists of the DJ's own (mine.h): in memory, and as text and back.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "mine_as_tags.h"
#include "taglist.c"
#include "taglist_text.c"

/* ---- under g_mx ---- */
static int name_at(uint32_t list) { for (int i = 0; i < g_n; i++) if (MY_LIST(&g_q[i]) == list && MY_NAME(&g_q[i])) return i; return -1; }
static int songs_in(uint32_t list, int *names) { int n = 0; *names = 0; for (int i = 0; i < g_n; i++) { const int nm = MY_NAME(&g_q[i]); *names += nm; n += !nm && MY_LIST(&g_q[i]) == list; } return n; }

uint32_t brw_my_new(const char *name)
{
    struct xrr_played s = { .kind = 2 }; int names;
    snprintf(s.title, sizeof s.title, "%s", name); snprintf(s.key, sizeof s.key, "NAME");
    pthread_mutex_lock(&g_mx);
    songs_in(0, &names);
    uint32_t id = names < MY_LISTS ? ((uint32_t)xrr_now_ms() * 2654435761u >> 16) ^ (g_rev & 0xff) : 0;
    while (names < MY_LISTS && (!(id &= 0xffff) || name_at(id) >= 0)) id++;
    s.bpm_x10 = id << 16; s.file = id;
    if (id && put(&s)) changed(); else id = 0;
    pthread_mutex_unlock(&g_mx);
    xrr_log(id ? " '%s' made" : " '%s' not made: there are enough", name);
    return id;
}
void brw_my_name(uint32_t id, const char *name)
{
    pthread_mutex_lock(&g_mx);
    const int i = name_at(id);
    if (i >= 0) { snprintf(g_q[i].title, sizeof g_q[i].title, "%s", name); changed(); }
    pthread_mutex_unlock(&g_mx);
    xrr_log(" one is '%s' now", name);
}
void brw_my_drop(uint32_t id)
{
    int n = 0, was;
    pthread_mutex_lock(&g_mx);
    was = g_n;
    for (int i = 0; i < g_n; i++) if (MY_LIST(&g_q[i]) != id) g_q[n++] = g_q[i];
    g_n = n;
    if (n != was) changed();
    pthread_mutex_unlock(&g_mx);
    xrr_log(" one deleted: %d songs of it", was - n - (was > n));
}

static int add(uint32_t id, struct xrr_played *s)
{
    int r = MY_NONE, names;
    s->bpm_x10 = (s->bpm_x10 & 0xffff) | id << 16;
    pthread_mutex_lock(&g_mx);
    if (name_at(id) < 0) r = MY_NONE;
    else if (by_song(s) >= 0) r = MY_THERE;
    else if (songs_in(id, &names) >= MY_MOST || g_n - names >= MY_SONGS || !put(s)) r = MY_FULL;
    else { r = MY_ADDED; changed(); }
    pthread_mutex_unlock(&g_mx);
    return r;
}
int brw_my_song(uint32_t id, int kind, uint32_t song)
{
    struct xrr_played s = { .kind = (uint8_t)kind }; int ti = -1;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(kind);
    if (l && (ti = brw_lib_find(l, song)) >= 0) {
        const struct trk *t = &l->t[ti];
        of_song(&s, l, t); s.bpm_x10 = (t->bpm_x100 + 5) / 10;
        snprintf(s.artist, sizeof s.artist, "%s", l->pool + t->artist); snprintf(s.key, sizeof s.key, "%s", l->pool + t->key);
    }
    pthread_mutex_unlock(&g_lib_mx);
    return ti < 0 ? MY_NONE : add(id, &s);
}
int brw_my_copy(uint32_t id, const struct xrr_played *p) { struct xrr_played s = *p; return p->id && p->file ? add(id, &s) : MY_NONE; }
int brw_my_off(unsigned nr) { return brw_tag_off(nr); }
int brw_my_move(unsigned nr, int by)
{
    pthread_mutex_lock(&g_mx);
    const int from = by_nr(nr), d = by > 0 ? 1 : -1; int i = from;
    const struct xrr_played s = g_q[from < 0 ? 0 : from];
    for (int left = from < 0 ? 0 : by * d; left > 0; left--) {   /* past the next one of the same playlist: others may stand between */
        int k = i + d;
        while (k >= 0 && k < g_n && (MY_LIST(&g_q[k]) != MY_LIST(&s) || MY_NAME(&g_q[k]))) k += d;
        if (k < 0 || k >= g_n) break;
        i = k;
    }
    if (from >= 0 && i != from) {
        if (d > 0) memmove(&g_q[from], &g_q[from + 1], (size_t)(i - from) * sizeof g_q[0]); else memmove(&g_q[i + 1], &g_q[i], (size_t)(from - i) * sizeof g_q[0]);
        g_q[i] = s; changed();
    }
    pthread_mutex_unlock(&g_mx);
    return from >= 0 && i != from;
}

/* ---- the copy, menu thread ---- */
static struct brw_mine g_m[64]; static int g_mn; static unsigned g_mgen = ~0u;
static uint16_t g_in[MY_MOST]; static int g_inn;

const struct brw_mine *brw_my_of(uint32_t id) { for (int i = 0; i < g_mn; i++) if (g_m[i].id == id) return &g_m[i]; return NULL; }
int brw_my_count(void) { return g_mn; }
const struct brw_mine *brw_my(int i) { return &g_m[i]; }
int brw_my_news(void)
{
    brw_tag_news();
    if (g_mgen == g_cgen) return 0;
    g_mgen = g_cgen; g_mn = 0;
    for (int names = 1; names >= 0; names--) for (int i = 0; i < g_cn; i++) {    /* the names first; a song whose playlist has lost its name is not lost with it */
        const uint32_t id = MY_LIST(&g_c[i]); struct brw_mine *m = (struct brw_mine *)brw_my_of(id);
        if (MY_NAME(&g_c[i]) != names || !id) continue;
        if (!m && g_mn < (int)(sizeof g_m / sizeof *g_m)) { m = &g_m[g_mn++]; m->id = id; m->n = 0; snprintf(m->name, sizeof m->name, "%.23s", names ? g_c[i].title : "NO NAME"); }
        if (m && !names) m->n++;
    }
    return 1;
}
int brw_my_here(uint32_t id)
{
    brw_tag_here(); brw_my_news();
    g_inn = 0;
    for (int i = 0; i < g_cn && g_inn < MY_MOST; i++) if (MY_LIST(&g_c[i]) == id && !MY_NAME(&g_c[i])) g_in[g_inn++] = (uint16_t)i;
    return g_inn;
}
const struct xrr_played *brw_my_at(int i) { return &g_c[g_in[i]]; }
int brw_my_has(uint32_t id, const struct xrr_played *p)
{
    struct xrr_played s = *p;
    s.bpm_x10 = id << 16;
    for (int i = 0; i < g_cn; i++) if (g_c[i].file == s.file && brw_tag_alike(&g_c[i], &s)) return 1;
    return 0;
}
