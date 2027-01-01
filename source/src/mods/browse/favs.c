/* favs.c -- ExtendRR: favourite playlists (favs.h): the list of them, and as text and back.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "favs_as_tags.h"
#include "taglist.c"
#include "taglist_text.c"

/* its name and the one of the folder it is in: there may be a "House" in two of them */
static uint32_t name_of(const struct lib *l, const struct pls *p)
{
    const char *in = ""; uint32_t h = 2166136261u;
    for (uint32_t i = 0; p->parent && i < l->np; i++) if (l->pl[i].id == p->parent) in = l->pool + l->pl[i].name;
    for (int k = 0; k < 2; k++, h = (h ^ '\n') * 16777619u) for (const char *t = k ? l->pool + p->name : in; *t; t++) h = (h ^ (uint8_t)*t) * 16777619u;
    return h ? h : 1;
}
/* as an entry of the tag list: .file is that, .at says if it is a list or a folder */
static void of_list(struct xrr_played *s, const struct lib *l, const struct pls *p)
{
    memset(s, 0, sizeof *s);
    s->kind = (uint8_t)l->kind; s->id = p->id; s->at = p->folder ? 2 : 1; s->bpm_x10 = 0;
    snprintf(s->title, sizeof s->title, "%s", l->pool + p->name); snprintf(s->key, sizeof s->key, "%s", p->folder ? "FOLDER" : "LIST");
    s->file = name_of(l, p);
}
int brw_fav_mark(const struct lib *l, const struct pls *p)
{
    struct xrr_played s; int r = FAV_FULL;
    of_list(&s, l, p);
    pthread_mutex_lock(&g_mx);
    const int i = by_song(&s);
    if (i >= 0) { take_at(i); changed(); r = FAV_REMOVED; }
    else if (put(&s)) { changed(); r = FAV_ADDED; }
    const int n = g_n;
    pthread_mutex_unlock(&g_mx);
    fav_log(" %s: %d", r == FAV_ADDED ? "one more" : r == FAV_REMOVED ? "one less" : "full", n);
    return r;
}
void brw_fav_off(unsigned nr) { brw_tag_off(nr); }
int brw_fav_is(const struct lib *l, const struct pls *p)
{
    struct xrr_played s;
    int i = 0;
    while (i < g_cn && strncmp(g_c[i].title, l->pool + p->name, sizeof g_c[i].title - 1)) i++;
    if (i == g_cn) return 0;                     /* none of that name: a stick may have a thousand lists */
    of_list(&s, l, p);
    for (; i < g_cn; i++) if (brw_tag_alike(&g_c[i], &s)) return 1;
    return 0;
}
const struct pls *brw_fav_where(int i, const struct lib **l)
{
    const struct xrr_played *f = &g_c[i]; const struct pls *best = NULL; int good = 0;
    for (int k = 0; k < 2; k++) {                /* its name in the same folder counts more than its number; its own slot first */
        const struct lib *x = f->kind == 2 || f->kind == 3 ? brw_lib_of(k ? 5 - f->kind : f->kind) : NULL;
        for (uint32_t p = 0; x && p < x->np; p++) {
            const struct pls *e = &x->pl[p];
            if ((e->folder ? 2u : 1u) != f->at || strncmp(x->pool + e->name, f->title, sizeof f->title - 1)) continue;
            const int g = 1 + (e->id == f->id) + 2 * (name_of(x, e) == f->file);
            if (g > good) { good = g; best = e; *l = x; }
        }
    }
    return best;
}
