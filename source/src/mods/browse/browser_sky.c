/* browser_sky.c -- ExtendRR: GALAXY from the song list: which songs the map shows, the level above them and the ones below.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The map shows where we are: in a list of songs those songs, on a row that holds songs all that is in it (a stick, a folder with all below
 * it, a playlist, an artist, a genre ..), and from anywhere else both sticks, or the one that is in; as rows the one that plays. A stick, a folder and a playlist are
 * looked up again whenever the map is made (gal_scope); any other list is written down once, as SEARCH in a list does it (browser_here.c).
 *
 *   up      a playlist, its folder, the folders that one is in, the stick, both sticks
 *   into    the folder or playlist that the chosen song's group is; closer: the same for a group of any kind, its songs are written down
 *   lists   some of the folders and playlists right below what is shown. Known until power off, for the last few folders
 *
 * Each map that was opened has a number, which is its place's ctx (brw_v.ctx): BACK may lead from a map over a list to the map before it.
 * Menu thread.
 */
#include <stdlib.h>
#include <string.h>
#include "browser_in.h"
#include "browse_more.h"
#include "chips.h"
#include "favs.h"
#include "find.h"
#include "home.h"
#include "mine.h"
#include "taglist.h"
#include "places.h"
#include "../setlist/history.h"
#include "../galaxy/galaxy.h"

#define MAPS 7                                   /* as many as there are side trips, and one */
#define DEEP 16                                  /* folders in folders */
#define NEARER 6                                 /* rows: so many times nearer to songs that are no folder and no playlist */
static struct sky { unsigned nr; struct gal_shown is; struct gal_scope from[NEARER]; int froms; } M[MAPS];      /* nr 0: free. is.s.set is counted once here. from: what was shown before PUSH, its set counted too; `is` is then a list that was written down, and each has one more part of the path */
static unsigned g_nr, g_open;                    /* g_open: the one that GALAXY has now */

static struct sky *now(void) { for (int i = 0; brw_v.cat == C_GAL && brw_v.ctx && i < MAPS; i++) if (M[i].nr == brw_v.ctx) return &M[i]; return NULL; }
static struct gal_set *kept(struct gal_set *s) { if (s) __atomic_add_fetch(&s->refs, 1, __ATOMIC_ACQ_REL); return s; }
static int has(const struct gal_set *s, uint32_t id) { for (uint32_t i = 0; i < s->n; i++) if (s->of[i].id == id) return 1; return 0; }
static const struct pls *find(const struct lib *l, uint32_t id) { for (uint32_t i = 0; id && i < l->np; i++) if (l->pl[i].id == id) return &l->pl[i]; return NULL; }

/* ------------------------------- in words ------------------------------- */
static void part(struct gal_shown *o, const char *t) { if (o->parts < GAL_PARTS) snprintf(o->part[o->parts++], GAL_PART, "%s", t); }
static void part_u8(struct gal_shown *o, const char *t) { if (o->parts < GAL_PARTS) { brw_font_text(o->part[o->parts], GAL_PART, t, strlen(t)); if (!o->part[o->parts][0]) snprintf(o->part[o->parts], GAL_PART, "(no name)"); o->parts++; } }
static void empty(struct gal_shown *o, const char *what, const char *how) { snprintf(o->none, sizeof o->none, "%s", what); snprintf(o->how, sizeof o->how, "%s", how); }
static const char *usb(int src) { return src == 3 ? "USB2" : "USB1"; }
static void folders_of(struct gal_shown *o, const struct lib *l, uint32_t id)        /* the folders that it is in, from the outside in, and itself */
{
    const struct pls *up[DEEP]; int n = 0;
    for (const struct pls *p = find(l, id); p && n < DEEP; p = find(l, p->parent)) up[n++] = p;
    while (n--) if (o->parts + n + 1 < GAL_PARTS) part_u8(o, l->pool + up[n]->name);         /* one more has room behind it */
}
/* path, groups and texts of a stick, a folder or a playlist. 0 = it is not there any more. Under g_lib_mx */
static int describe(struct gal_shown *o)
{
    const struct gal_scope *s = &o->s; const int two = brw_lib_of(2) && brw_lib_of(3); const struct lib *l = s->src ? brw_lib_of(s->src) : NULL; const uint32_t root = s->what == GS_FOLDER ? s->id : 0;
    if (s->what == GS_SONGS) { o->up = 1; return 1; }        /* written down, and its name with it */
    o->parts = o->folders = 0; o->up = 1;
    empty(o, "No songs on this stick", "Export songs to it in rekordbox");
    if (!s->src) { part(o, two ? "USB1 + USB2" : usb(brw_lib_of(3) ? 3 : 2)); o->folders = two; o->up = 0; return 1; }
    if (!l) return 0;
    part(o, usb(s->src));
    if (s->what == GS_LIST || root) { if (!find(l, s->id)) return 0; folders_of(o, l, s->id); }
    else if (s->what == GS_FOLDER) part(o, brw_cat_name(C_PLAYLIST));
    if (s->what == GS_LIST) { empty(o, "This playlist has no songs", "Add songs to it in rekordbox"); return 1; }
    if (s->what == GS_FOLDER) empty(o, "This folder has no songs", "Add playlists with songs to it in rekordbox");
    int kids = 0, folders = 0, on = 0; const struct pls *last = NULL;
    for (uint32_t i = 0; i < l->np; i++) if (l->pl[i].parent == root && l->pl[i].id != root) { kids++; folders += l->pl[i].folder != 0; if (s->set && has(s->set, l->pl[i].id)) { on++; last = &l->pl[i]; } }
    o->folders = s->what == GS_FOLDER ? kids > 0 : folders > 0 || s->set;
    if (s->set) {
        if (!on) return 0;
        if (on == 1) part_u8(o, l->pool + last->name); else { char t[32]; snprintf(t, sizeof t, "%d of %d lists", on, kids); part(o, t); }
        empty(o, "These lists have no songs", "MENU, Choose lists: choose others");
    } else if (s->what == GS_STICK) o->up = two;
    return 1;
}

/* ------------------------------ some of them ----------------------------- */
static struct { struct gal_scope of; struct gal_set *set; } T[8];           /* of.set NULL: which stick or folder; the last one chosen in is the first */
static int ticks_at(const struct gal_scope *s) { for (int i = 0; i < 8; i++) if (T[i].set && T[i].of.what == s->what && T[i].of.src == s->src && T[i].of.id == s->id) return i; return -1; }
static void ticks_keep(const struct gal_scope *s, struct gal_set *set)       /* NULL: all of it again */
{
    int i = ticks_at(s); if (i < 0) { if (!set) return; i = 7; }
    xrr_gal_set_drop(T[i].set);
    if (!set) { memmove(T + i, T + i + 1, (size_t)(7 - i) * sizeof *T); T[7].set = NULL; return; }
    memmove(T + 1, T, (size_t)i * sizeof *T);
    T[0].of = (struct gal_scope){ .what = s->what, .src = s->src, .id = s->id }; T[0].set = kept(set);
}
static void ticks_on(struct gal_scope *s, uint32_t child)    /* as they were chosen in this folder; child: only if it is one of them */
{
    const int i = s->what == GS_FOLDER || (s->what == GS_STICK && s->src) ? ticks_at(s) : -1;
    if (i >= 0 && (!child || has(T[i].set, child))) { s->set = kept(T[i].set); s->nr = s->set->nr; }
}

/* ------------------------------ where we are ----------------------------- */
static struct gal_who *L; static uint32_t g_n, g_room;       /* songs being written down */
static int room(uint32_t n) { free(L); g_n = 0; L = malloc(((size_t)n + 1) * sizeof *L); g_room = L ? n : 0; return L != NULL; }
static void put(int src, uint32_t id) { if (g_n < g_room) L[g_n++] = (struct gal_who){ (uint8_t)src, id }; }
static void played(int n, const struct xrr_played *(*of)(int)) { for (int i = 0; i < n; i++) { const struct xrr_played *p = of(i); int ti; const struct lib *l = brw_hist_where(p, &ti); if (l) put(l->kind, l->t[ti].id); } }
static void places(const struct lib *l, const uint32_t *t, uint32_t n) { if (room(n)) for (uint32_t i = 0; i < n; i++) put(l->kind, l->t[t[i]].id); }
static void mine(uint32_t id)                    /* one of MY PLAYLISTS, 0 = all of them */
{
    int all = 0; for (int i = 0; i < brw_my_count(); i++) if (!id || brw_my(i)->id == id) all += brw_my(i)->n;
    if (room((uint32_t)all)) for (int i = 0; i < brw_my_count(); i++) if (!id || brw_my(i)->id == id) played(brw_my_here(brw_my(i)->id), brw_my_at);
}
static void history(struct gal_shown *o, const struct lib *l, uint32_t id, const char *name)         /* a list of it, HIST_NOW, or 0 = all that the stick has, and without any THIS SESSION */
{
    const struct grp *h; const uint32_t *t; const uint32_t n = l ? brw_hist_lists(l, &h, &t) : 0; uint32_t all = 0;
    if (id == HIST_NOW || (!id && !n)) {
        o->s.src = 0; part(o, "THIS SESSION"); empty(o, "Nothing played yet", "Songs that were played appear here");
        const int k = brw_hist_count(); if (room(k > 0 ? (uint32_t)k : 0)) played(k, brw_hist);
        return;
    }
    part(o, usb(o->s.src)); part(o, brw_cat_name(C_HIST)); if (id) part(o, name); empty(o, "No songs in it", "Its songs are not in the library");
    for (uint32_t i = 0; i < n; i++) if (!id || h[i].gid == id) all += h[i].cnt;
    if (room(all)) for (uint32_t i = 0; i < n; i++) if (!id || h[i].gid == id) for (uint32_t k = 0; k < h[i].cnt; k++) put(l->kind, l->t[t[h[i].first + k]].id);
}
static void queue(struct gal_shown *o, int tags)
{
    char how[64]; const int n = tags ? brw_tag_here() : brw_up_count();
    o->s.src = 0; part(o, brw_cat_name(tags ? C_TAG : C_UP));
    snprintf(how, sizeof how, "%s", n ? "" : brw_home_says(tags ? C_TAG : C_UP)); empty(o, tags ? "TAG LIST is empty" : "UP NEXT is empty", how);
    if (room((uint32_t)n)) played(n, tags ? brw_tag_at : brw_up);
}
/* the songs on the screen, as filters and search leave them */
static void screen(struct gal_shown *o, const struct lib *l, const struct item *it, int n)
{
    const struct brw_place *v = &brw_v; const brw_play *p = brw_plays(); const brw_order *q = brw_order_now(); const int few = v->chips || (q && q->only[0]);
    if (p) o->s.src = 0; else part(o, usb(v->src));
    if (v->cat == C_PLAYLIST) { o->s.id = v->ctx; if (l) folders_of(o, l, v->ctx); }
    else if (v->cat == C_FIND) { if (brw_here_name()) part(o, brw_here_name()); part(o, brw_cat_name(C_FIND)); }
    else if (v->cat == C_HIST && v->ctx == HIST_NOW) part(o, "THIS SESSION");
    else { part(o, brw_cat_name(v->cat)); if (v->cat != C_TRACK && v->cat != C_MIX && v->cat != C_STEMS && v->cat != C_UP && v->cat != C_TAG) part(o, v->ctxname); }
    if (few) part(o, "filtered");
    if (few) empty(o, "No song passes the filters", "BACK, then BACK again: all songs"); else empty(o, "No songs in this list", "BACK: back to the list");
    if (room((uint32_t)n)) for (int i = 0; i < n; i++) if (it[i].type == I_TRACK && !(p && p[i].gone)) put(p ? p[i].src : v->src, it[i].key);
}
/* *o: the songs of the list, or of the row under the cursor. Under g_lib_mx */
static void here(struct gal_shown *o)
{
    int n; const char *text; const struct brw_place *v = &brw_v; const struct item *all = brw_items(&n, &text), *it = v->cur < n ? &all[v->cur] : NULL;
    const struct lib *l = brw_lib_of(v->src); const brw_order *q = brw_order_now(); const int few = v->chips || (q && q->only[0]), type = it ? it->type : -1; const uint32_t key = it ? it->key : 0;
    struct gal_scope *s = &o->s; memset(o, 0, sizeof *o); g_n = 0;
    s->what = GS_STICK; s->src = l && v->lvl > L_SRC ? (uint8_t)v->src : 0;
    if (v->lvl == L_TRK) {
        if (v->cat == C_TRACK && !few) return;
        if (v->cat == C_PLAYLIST && !few) { s->what = GS_LIST; s->id = v->ctx; return; }
        if (v->cat == C_FIND && !n) return;      /* no letters yet */
        s->what = GS_SONGS;
        if (v->cat == C_UP || v->cat == C_TAG) { queue(o, v->cat == C_TAG); return; }
        if (v->cat == C_HIST && !n) { history(o, l, v->ctx, v->ctxname); return; }
        if (v->cat == C_MY) { s->src = 0; part(o, brw_cat_name(C_MY)); part(o, v->ctxname); empty(o, "This playlist has no songs", "MENU on a song, Add to playlist"); mine(v->ctx); return; }
        screen(o, l, all, n);
        return;
    }
    if (type == I_SRC) { s->src = (uint8_t)key; ticks_on(s, 0); return; }
    if (type == I_FAV) for (int i = 0; i < brw_fav_count(); i++) {
        const struct lib *w; const struct pls *p = key == HOME_FAV + brw_fav_at(i)->nr ? brw_fav_where(i, &w) : NULL;
        if (p) { *s = (struct gal_scope){ .what = p->folder ? GS_FOLDER : GS_LIST, .src = (uint8_t)w->kind, .id = p->id }; ticks_on(s, 0); return; }
    }
    if (type == I_FOLDER || (!it && v->lvl == L_LIST && v->cat == C_PLAYLIST)) { s->what = GS_FOLDER; s->id = it ? key : v->nfold ? v->fold[v->nfold - 1] : 0; ticks_on(s, 0); return; }
    if (type == I_CAT && key == C_PLAYLIST) { s->what = GS_FOLDER; ticks_on(s, 0); return; }
    if (type == I_PLAYLIST && v->cat == C_PLAYLIST) { s->what = GS_LIST; s->id = key; return; }
    if (type == I_UP) { s->what = GS_SONGS; queue(o, key != 0); return; }
    if ((type == I_HOME && key == HOME_MY) || (type == I_PLAYLIST && v->cat == C_MY)) {
        s->what = GS_SONGS; s->src = 0; part(o, brw_cat_name(C_MY)); if (type == I_PLAYLIST) part(o, text + it->name);
        empty(o, type == I_PLAYLIST ? "This playlist has no songs" : "Your playlists have no songs", "MENU on a song, Add to playlist"); mine(type == I_PLAYLIST ? key : 0); return;
    }
    if (type == I_HOME && key == HOME_NOW) { s->what = GS_SONGS; history(o, NULL, HIST_NOW, ""); return; }
    if ((type == I_CAT && key == C_HIST) || type == I_HIST) { s->what = GS_SONGS; history(o, l, type == I_HIST ? key : 0, type == I_HIST ? text + it->name : ""); return; }
    if ((type == I_ARTIST || type == I_GROUP) && l) {
        s->what = GS_SONGS; part(o, usb(v->src)); part(o, brw_cat_name(v->cat)); part(o, text + it->name); empty(o, "No songs in it", "BACK: back to the list");
        if (type == I_ARTIST) { for (uint32_t a = 0; a < l->na; a++) if (l->art[a].gid == key) { places(l, l->art_trk + l->art[a].first, l->art[a].cnt); break; } }
        else { const struct brw_group *g = brw_group_find(l, v->cat, key, text + it->name); if (g) places(l, brw_group_songs(l, g), g->cnt); }
    }
}
static int above(struct gal_shown *o);
static void lets_go(struct sky *m) { while (m->froms) xrr_gal_set_drop(m->from[--m->froms].set); }
static void wider(struct gal_shown *o)           /* the name of the level above what is shown now */
{
    struct gal_shown a; o->wider[0] = 0;
    if (above(&a)) { if (a.parts) snprintf(o->wider, sizeof o->wider, "%s", a.part[a.parts - 1]); xrr_gal_set_drop(a.s.set); }
}
/* TRACK MARK, or PUSH on GALAXY: the map of where we are, brw_v is it. 0 = there is no stick */
int brw_sky_enter(void)
{
    struct gal_shown o; const struct lib *l; struct gal_who song = { 0, 0 }; int src; struct sky *m = &M[0];
    pthread_mutex_lock(&g_lib_mx);
    const int one = brw_lib_of(2) ? 2 : brw_lib_of(3) ? 3 : 0, both = one == 2 && brw_lib_of(3), plays = brw_chips_ref()->kind, ti = brw_v.lvl == L_TRK ? brw_song(&l) : -1;
    if (ti >= 0) song = (struct gal_who){ (uint8_t)l->kind, l->t[ti].id };
    if (one) here(&o);
    if (one && o.s.what == GS_STICK && !o.s.src && (!both || xrr_gal_rows())) o.s.src = (uint8_t)(both && brw_lib_of(plays) ? plays : one);      /* rows: the stick of what plays, with its folders. Both are one BACK away */
    if (one && o.s.what != GS_SONGS && !describe(&o)) { xrr_gal_set_drop(o.s.set); memset(&o, 0, sizeof o); o.s.src = both ? 0 : (uint8_t)one; describe(&o); }
    src = song.id ? song.src : o.s.src ? o.s.src : brw_lib_of(plays) ? plays : brw_lib_of(brw_v.src) ? brw_v.src : one;       /* of the chosen song, as soon as there is one */
    pthread_mutex_unlock(&g_lib_mx);
    if (!one) return 0;
    if (o.s.what == GS_SONGS) {
        o.up = 1; if (L) o.s.set = xrr_gal_set(L, g_n);
        if (!o.s.set) { o.parts = 0; o.s = (struct gal_scope){ .what = GS_STICK, .src = (uint8_t)src }; pthread_mutex_lock(&g_lib_mx); describe(&o); pthread_mutex_unlock(&g_lib_mx); }          /* no memory: the stick */
        else { o.s.nr = o.s.set->nr; if (g_n) empty(&o, "The stick with these songs is not inserted", "Insert the stick again"); }
    }
    free(L); L = NULL; g_room = 0;
    if (!++g_nr) g_nr = 1;
    for (int i = 0; i < MAPS; i++) if (M[i].nr < m->nr) m = &M[i];          /* the oldest */
    xrr_gal_set_drop(m->is.s.set); lets_go(m); m->nr = g_nr; m->is = o;
    brw_trip();
    brw_v.src = src; brw_v.cat = C_GAL; brw_v.lvl = L_TRK; brw_v.nfold = 0; brw_v.ctx = g_nr; brw_v.cur = brw_v.top = 0; brw_v.chips = 0;
    brw_trip_to();
    wider(&m->is); xrr_gal_open(&m->is); g_open = g_nr;
    if (song.id) xrr_gal_choose(song.src, song.id);
    xrr_log("BRW_GALAXY map %u: %s of USB %d, %u written down", g_nr, o.s.what == GS_SONGS ? "a list" : o.s.what == GS_LIST ? "a playlist" : o.s.what == GS_FOLDER ? "a folder" : "all", o.s.src ? o.s.src - 1 : 12, o.s.set ? (unsigned)o.s.set->n : 0u);
    brw_make(0, 0);
    return 1;
}

/* ------------------------------- on the map ------------------------------ */
/* the chosen song. After BACK to a map from before another one: that one comes on the screen again */
uint32_t brw_sky_song(int *src)
{
    struct sky *m = now(); *src = 0;
    if (!m) return 0;
    if (g_open != m->nr) { xrr_gal_open(&m->is); g_open = m->nr; }
    return xrr_gal_song(src);
}
int brw_sky_stick(int not)                       /* that one is gone: the other one, if its songs are on this map too. 0 = no. Under g_lib_mx */
{
    const struct sky *m = now(); const int other = 5 - not;
    return m && !m->is.s.src && brw_lib_of(other) ? other : 0;
}
static void show(struct gal_shown *o, const char *say)       /* o->s.set was counted for it */
{
    struct sky *m = now(); struct gal_set *was = m->is.s.set;
    m->is = *o; if (m->is.s.what != GS_SONGS) lets_go(m);
    wider(&m->is); xrr_gal_show(&m->is); xrr_gal_set_drop(was);
    if (say && !(xrr_gal_rows && xrr_gal_rows())) { char t[96]; snprintf(t, sizeof t, say, o->parts ? o->part[o->parts - 1] : ""); brw_say(M_HINT, t); }
    brw_dirty();
}
void brw_sky_news(void)                          /* the library changed: names, folders and sticks as they are now */
{
    struct sky *m = now(); if (!m) return;
    struct gal_shown o = m->is; int gone = 0;
    pthread_mutex_lock(&g_lib_mx);
    if (!describe(&o)) { gone = o.s.src && brw_lib_of(o.s.src); if (gone) { o.s = (struct gal_scope){ .what = GS_STICK, .src = o.s.src }; describe(&o); } }
    pthread_mutex_unlock(&g_lib_mx);
    if (gone) { show(&o, "LIST NOT ON THE STICK. SHOWN NOW: %s"); return; }
    kept(o.s.set); show(&o, NULL);
}
static int above(struct gal_shown *o)            /* *o: the level above it, its set counted; 0 = there is none */
{
    const struct sky *m = now(); if (!m || !m->is.up) return 0;
    const struct gal_scope s = m->is.s; struct gal_scope t = { .what = GS_STICK, .src = s.src };
    if (m->froms && m->from[m->froms - 1].what == GS_SONGS) { *o = m->is; o->parts--; o->s = m->from[m->froms - 1]; kept(o->s.set); return 1; }
    memset(o, 0, sizeof *o);
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = s.src ? brw_lib_of(s.src) : NULL; const int one = brw_lib_of(2) ? 2 : 3, two = brw_lib_of(2) && brw_lib_of(3);
    if (m->froms) { t = m->from[m->froms - 1]; kept(t.set); }
    else if (s.what == GS_SONGS) { if (s.id) t = (struct gal_scope){ .what = GS_LIST, .src = s.src, .id = s.id }; else if (!s.src && !two) t.src = (uint8_t)one; }
    else if (s.set) { t = s; t.set = NULL; t.nr = 0; }
    else if (s.what == GS_STICK) t.src = 0;
    else {
        const struct pls *p = l ? find(l, s.id) : NULL, *up = p ? find(l, p->parent) : NULL;
        if (up) { t.what = GS_FOLDER; t.id = up->id; }
        if (s.id) ticks_on(&t, s.id);
    }
    o->s = t; int is = describe(o);
    if (!is && s.src && l) { xrr_gal_set_drop(o->s.set); o->s = (struct gal_scope){ .what = GS_STICK, .src = s.src }; is = describe(o); }
    pthread_mutex_unlock(&g_lib_mx);
    if (!is) xrr_gal_set_drop(o->s.set);
    return is;
}
int brw_sky_up(void)                             /* HOLD BACK on the whole map. 1 = that is what it shows now */
{
    struct gal_shown o; const struct sky *m = now();
    if (!above(&o)) return 0;
    if (now()->froms) { struct sky *w = now(); xrr_gal_set_drop(w->from[--w->froms].set); show(&o, NULL); return 1; }
    if (m->is.s.set && m->is.s.what != GS_SONGS) { ticks_keep(&m->is.s, NULL); show(&o, "ALL OF %s"); } else show(&o, "ONE LEVEL UP: %s");
    return 1;
}
int brw_sky_above(char *o, size_t cap)           /* what that would be */
{
    struct gal_shown a; if (!above(&a)) return 0;
    snprintf(o, cap, "%s", a.part[a.parts - 1]); xrr_gal_set_drop(a.s.set);
    return 1;
}
int brw_sky_into(void)                           /* only what the chosen song's group is */
{
    struct gal_into g; struct gal_shown o; memset(&o, 0, sizeof o);
    if (!now() || !xrr_gal_group(&g)) return 0;
    o.s = (struct gal_scope){ .what = !g.id ? GS_STICK : g.folder ? GS_FOLDER : GS_LIST, .src = (uint8_t)g.src, .id = g.id };
    ticks_on(&o.s, 0);
    pthread_mutex_lock(&g_lib_mx); const int is = describe(&o); pthread_mutex_unlock(&g_lib_mx);
    if (!is) { xrr_gal_set_drop(o.s.set); return 0; }          /* gone just now */
    show(&o, "ONLY %s");
    return 1;
}
int brw_sky_closer(void)                         /* PUSH on the rows: only that of the chosen song. 0 = there is nothing closer */
{
    struct gal_set *set = NULL; struct sky *m = now(); struct gal_shown o; char name[GAL_PART];
    const int r = m && xrr_gal_closer ? xrr_gal_closer(&set, name, sizeof name) : 0;
    if (r == 1) return brw_sky_into();
    if (!r || m->froms == NEARER || m->is.parts == GAL_PARTS) { xrr_gal_set_drop(set); return 0; }
    m->from[m->froms] = m->is.s; kept(m->from[m->froms++].set);
    o = m->is; o.s = (struct gal_scope){ .what = GS_SONGS, .src = m->is.s.src, .nr = set->nr, .set = set }; o.up = 1; o.folders = 0;
    part(&o, name); empty(&o, "The stick with these songs is not inserted", "Insert the stick again");
    show(&o, NULL);
    return 1;
}
int brw_sky_wider(void) { return xrr_gal_rows && xrr_gal_rows() && brw_sky_up(); }           /* BACK on the rows */
void brw_sky_widest(void) { while (brw_sky_up()) { } }       /* HOLD BACK */
/* the playlist that is shown, as a place in the list: 1 = it is one */
int brw_sky_place(struct brw_place *v)
{
    const struct sky *m = now(); const struct pls *up[DEEP]; int n = 0;
    if (!m || m->is.s.what != GS_LIST) return 0;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(m->is.s.src); const struct pls *p = l ? find(l, m->is.s.id) : NULL; const int is = p != NULL;
    if (p) {
        v->src = l->kind; v->cat = C_PLAYLIST; v->lvl = L_TRK; v->ctx = p->id; v->nfold = 0; brw_font_text(v->ctxname, sizeof v->ctxname, l->pool + p->name, strlen(l->pool + p->name));
        for (p = find(l, p->parent); p && n < MAXFOLD; p = find(l, p->parent)) up[n++] = p;
        while (n--) { v->fold[v->nfold] = up[n]->id; brw_font_text(v->crumb[v->nfold], sizeof v->crumb[0], l->pool + up[n]->name, strlen(l->pool + up[n]->name)); v->nfold++; }
    }
    pthread_mutex_unlock(&g_lib_mx);
    return is;
}

/* ------------------------- LIST MENU, Choose lists ------------------------ */
static struct kid { uint32_t id, songs; uint8_t on; char name[40]; } *K; static int g_kids;          /* what is right below, in the order of the tree */
static int below(const struct gal_scope *s, const struct lib *l, struct kid *to)             /* how many. Under g_lib_mx */
{
    const uint32_t root = s->what == GS_FOLDER ? s->id : 0; int n = 0;
    for (uint32_t i = 0; i < l->np; i++) {
        const struct pls *p = &l->pl[i]; if (p->parent != root || p->id == root) continue;
        if (to) { struct kid *k = &to[n]; k->id = p->id; k->songs = !p->folder ? p->cnt : p->counted ? p->songs : NO_CNT; k->on = s->set && has(s->set, p->id); brw_font_text(k->name, sizeof k->name, l->pool + p->name, strlen(l->pool + p->name)); }
        n++;
    }
    return n;
}
static const struct gal_scope *tree(void) { const struct sky *m = now(); return m && m->is.s.src && (m->is.s.what == GS_STICK || m->is.s.what == GS_FOLDER) ? &m->is.s : NULL; }
int brw_sky_lists(char *o, size_t cap)           /* there are some to choose from; which are shown now */
{
    const struct gal_scope *s = tree(); if (!s) return 0;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(s->src); const int n = l ? below(s, l, NULL) : 0;
    pthread_mutex_unlock(&g_lib_mx);
    if (s->set) snprintf(o, cap, "%u of %d", (unsigned)s->set->n, n); else snprintf(o, cap, "all %d", n);
    return n > 1;
}
int brw_sky_lists_open(void)                     /* how many rows: all of it, then each of them */
{
    const struct gal_scope *s = tree(); int n = 0; free(K); K = NULL; g_kids = 0;
    if (!s) return 0;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(s->src);
    if (l && (n = below(s, l, NULL)) && (K = calloc((size_t)n, sizeof *K))) g_kids = below(s, l, K);
    pthread_mutex_unlock(&g_lib_mx);
    return g_kids ? g_kids + 1 : 0;
}
void brw_sky_lists_row(int i, char text[40], char val[40], uint8_t *on)
{
    const struct gal_scope *s = tree(); text[0] = val[0] = 0; *on = 0;
    if (!s || i > g_kids) return;
    if (!i) { snprintf(text, 40, "%s", s->what == GS_STICK ? "The whole stick" : "All of them"); snprintf(val, 40, "%d lists", g_kids); *on = !s->set; return; }
    const struct kid *k = &K[i - 1]; snprintf(text, 40, "%s", k->name[0] ? k->name : "(no name)"); if (k->songs != NO_CNT) snprintf(val, 40, "%u song%s", (unsigned)k->songs, k->songs == 1 ? "" : "s"); *on = k->on;
}
void brw_sky_lists_push(int i)                   /* the first PUSH: only that one. The next ones: this one too, or no more. None left: all of them */
{
    const struct gal_scope *s = tree(); struct gal_shown o; int n = 0;
    if (!s || i > g_kids) return;
    memset(&o, 0, sizeof o); o.s = (struct gal_scope){ .what = s->what, .src = s->src, .id = s->id };
    if (i) K[i - 1].on ^= 1; else for (int k = 0; k < g_kids; k++) K[k].on = 0;
    for (int k = 0; k < g_kids; k++) n += K[k].on;
    if (n && !(n == g_kids && s->what == GS_FOLDER) && room((uint32_t)n)) {
        for (int k = 0; k < g_kids; k++) if (K[k].on) put(s->src, K[k].id);
        if ((o.s.set = xrr_gal_set(L, g_n))) o.s.nr = o.s.set->nr;
        free(L); L = NULL; g_room = 0;
    }
    ticks_keep(&o.s, o.s.set);
    pthread_mutex_lock(&g_lib_mx); const int is = describe(&o); pthread_mutex_unlock(&g_lib_mx);
    if (is) show(&o, NULL); else xrr_gal_set_drop(o.s.set);
}

/* ------------------------------ for SEARCH ------------------------------- */
/* SEARCH in this list, on the map: the songs that it shows. They belong to the caller. 0 = all of a stick, or of both: not a list */
uint32_t brw_sky_songs(struct gal_who **of, const char **name, int *both)
{
    const struct sky *m = now(); uint32_t n = 0; *of = NULL;
    if (!m || (m->is.s.what == GS_STICK && !m->is.s.set)) return 0;
    const struct gal_scope *s = &m->is.s; *name = m->is.part[m->is.parts - 1]; *both = !s->src;
    if (s->what == GS_SONGS) { if (room(s->set->n)) for (uint32_t i = 0; i < s->set->n; i++) put(s->set->of[i].src, s->set->of[i].id); }
    else {
        pthread_mutex_lock(&g_lib_mx);
        const struct lib *l = brw_lib_of(s->src); uint8_t *in = l && room(l->n) ? calloc((size_t)l->n / 8 + 1, 1) : NULL; const uint32_t root = s->what == GS_FOLDER ? s->id : 0;
        for (uint32_t i = 0; in && i < l->np; i++) {
            const struct pls *p = &l->pl[i]; uint32_t child = p->id; int is = s->what == GS_LIST && p->id == s->id;
            if (p->folder || !p->cnt) continue;
            for (int deep = 0; !is && s->what != GS_LIST && p && deep < DEEP; deep++) { child = p->id; if (p->parent == root) is = !s->set || has(s->set, child); p = is || p->parent == root ? NULL : find(l, p->parent); }
            p = &l->pl[i];
            for (uint32_t k = 0; is && k < p->cnt; k++) { const uint32_t ti = l->pl_trk[p->first + k]; if (!(in[ti / 8] >> ti % 8 & 1)) { in[ti / 8] |= (uint8_t)(1u << ti % 8); put(l->kind, l->t[ti].id); } }
        }
        free(in);
        pthread_mutex_unlock(&g_lib_mx);
    }
    n = g_n; *of = L; L = NULL; g_n = g_room = 0;
    return n;
}
