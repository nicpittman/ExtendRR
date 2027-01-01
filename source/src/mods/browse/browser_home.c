/* browser_home.c -- ExtendRR: the opening page of the song list: what a DJ looks for first, above the sticks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   the favourites (favs.h)      marked in the LIST MENU
 *   IN MEMORY                    the songs Song rescue keeps (kept.h), while there are some. The very first row
 *   MY PLAYLISTS                 the DJ's own (mine.h), once there is one
 *   THIS SESSION                 what was played since power on, once there is something
 *   SONGS WITH STEMS             of each stick that has some (../stems), with the setting on
 *   BEST MATCHES                 for the song that plays: its key and BPM. One step up from the stick, always
 *   GALAXY                       the sticks as a map (../galaxy/galaxy.h), with the setting on
 *   USB1, USB2, TAG LIST, UP NEXT         as ever: the page opens on the stick, and these four are always in view
 *
 * Each of the new rows leads to a place that is also below its stick; BACK there leads back to the page. What a row says beside its name is known
 * already, nothing is looked up for it.
 */
#include <string.h>
#include "browser_in.h"
#include "chips.h"
#include "favs.h"
#include "home.h"
#include "kept.h"
#include "mine.h"
#include "taglist.h"
#include "upnext.h"
#include "../../ask/rows.h"

static struct item *row(int type, uint32_t key, const char *name, uint32_t cnt, const char *says)
{
    struct item *it = brw_item_new(type, key);
    if (!it) return NULL;
    it->cnt = cnt; it->name = (uint32_t)brw_text_add(name); it->artist = says && says[0] ? (uint32_t)brw_text_add(says) : 0;
    return it;
}
void brw_home_rows(void)
{
    char t[64]; const struct pls *had[FAV_MAX]; int n = 0;
    if (brw_kept_count()) { brw_kept_says(t, sizeof t); row(I_HOME, HOME_KEPT, "IN MEMORY", (uint32_t)brw_kept_count(), t); }      /* also with no stick in: just then it matters */
    if (!brw_lib_of(2) && !brw_lib_of(3)) return;
    for (int i = 0; i < brw_fav_count(); i++) {
        const struct lib *l; const struct pls *p = brw_fav_where(i, &l); struct item *it;
        for (int k = 0; k < n && p; k++) if (had[k] == p) p = NULL;             /* marked twice, before and after its folder got another name */
        if (p) had[n++] = p;
        if (p && (it = row(I_FAV, HOME_FAV + brw_fav_at(i)->nr, l->pool + p->name, !p->folder ? p->cnt : p->counted ? p->songs : NO_CNT, l->kind == 3 ? "USB2" : "USB1"))) { it->stems = p->folder ? 2 : 1; if (p->folder && p->counted) it->lists = p->lists; }
    }
    if (brw_my_count()) { uint32_t songs = 0; for (int i = 0; i < brw_my_count(); i++) songs += (uint32_t)brw_my(i)->n; brw_my_says(t, sizeof t); row(I_HOME, HOME_MY, brw_cat_name(C_MY), songs, t); }
    if (brw_hist_count() > 0) { snprintf(t, sizeof t, "last: %.50s", brw_hist(0)->title); row(I_HOME, HOME_NOW, "THIS SESSION", (uint32_t)brw_hist_count(), t); }
    for (int kind = 2; kind <= 3; kind++) { const struct lib *l = brw_lib_of(kind); if (l && l->nstem_trk) row(I_HOME, kind == 2 ? HOME_STEMS : HOME_STEMS2, brw_cat_name(C_STEMS), l->nstem_trk, kind == 2 ? "USB1" : "USB2"); }
    const struct brw_ref *r = brw_chips_ref();
    if (r->deck < 0) snprintf(t, sizeof t, "load a song first");
    else if (r->bpm) snprintf(t, sizeof t, "for deck %d: %s%s%u BPM", r->deck + 1, r->keyt, r->keyt[0] ? ", " : "", (unsigned)(r->bpm + 50) / 100);
    else snprintf(t, sizeof t, "for deck %d", r->deck + 1);
    row(I_HOME, HOME_MIX, brw_cat_name(C_MIX), NO_CNT, t);
    if (xrr_gal_there && xrr_gal_there()) row(I_HOME, HOME_GAL, brw_cat_name(C_GAL), NO_CNT, "all your songs on one page");
}
const char *brw_home_says(int cat)
{
    static char t[64];
    const int up = cat == C_UP, n = up ? brw_up_count() : brw_tag_count();
    if (!n) return up ? brw_tag_on() ? "HOLD TAG TRACK to add" : "TAG TRACK to add" : "TAG TRACK to add";
    if (!up) return "";
    snprintf(t, sizeof t, "next: %.50s", brw_up(0)->title);
    return t;
}

void brw_home_push(const struct item *it)
{
    struct brw_place to = brw_v; int ok = 0;
    if (it->type == I_HOME && it->key == HOME_GAL) { brw_sky_go(); return; }
    to.nfold = 0; to.ctx = 0; to.cur = to.top = 0; to.chips = 0; to.lvl = L_TRK;
    pthread_mutex_lock(&g_lib_mx);
    if (it->type == I_FAV) {
        for (int i = 0; i < brw_fav_count() && !ok; i++) {
            const struct lib *l; const struct pls *p = it->key == HOME_FAV + brw_fav_at(i)->nr ? brw_fav_where(i, &l) : NULL; const char *nm = p ? l->pool + p->name : "";
            if (!p) continue;
            to.src = l->kind; to.cat = C_PLAYLIST; ok = 1;
            if (p->folder) { to.lvl = L_LIST; to.fold[0] = p->id; brw_font_text(to.crumb[0], sizeof to.crumb[0], nm, strlen(nm)); to.nfold = 1; }
            else { to.ctx = p->id; brw_font_text(to.ctxname, sizeof to.ctxname, nm, strlen(nm)); }
        }
    } else if (it->key == HOME_KEPT) { to.cat = C_HIST; to.ctx = HIST_KEPT; snprintf(to.ctxname, sizeof to.ctxname, "IN MEMORY"); ok = 1; }
    else if (it->key == HOME_MY) { to.cat = C_MY; to.lvl = L_LIST; ok = 1; }
    else if (it->key == HOME_STEMS || it->key == HOME_STEMS2) { to.src = it->key == HOME_STEMS ? 2 : 3; to.cat = C_STEMS; const struct lib *l = brw_lib_of(to.src); ok = l && l->nstem_trk; }
    else {
        const struct brw_ref *r = brw_chips_ref();
        if (it->key == HOME_MIX && brw_lib_of(r->kind)) to.src = r->kind;        /* the stick the song came from */
        if (!brw_lib_of(to.src)) to.src = brw_lib_of(2) ? 2 : 3;
        ok = brw_lib_of(to.src) != NULL;
        to.cat = it->key == HOME_MIX ? C_MIX : C_HIST;
        if (to.cat == C_HIST) { to.ctx = HIST_NOW; snprintf(to.ctxname, sizeof to.ctxname, "THIS SESSION"); }
    }
    pthread_mutex_unlock(&g_lib_mx);
    if (!ok) return;                             /* gone just now: the next tick shows it */
    brw_trip(); brw_v = to; brw_trip_to();
    if (to.cat == C_MIX) brw_mix_open(to.src, 0);
    brw_make(0, 0);
}
void brw_home_stems(int src) { brw_home_push(&(struct item){ .type = I_HOME, .key = src == 3 ? HOME_STEMS2 : HOME_STEMS }); }
int brw_home_wall(int d, int c)
{
    int n, s = 0; const char *text; const struct item *it = brw_items(&n, &text);
    while (s < n && (it[s].type == I_HOME || it[s].type == I_FAV)) s++;
    if (d >= 0 || c >= s || brw_v.cur < s) return c;
    return brw_v.cur == s && d > -8 && brw_rested() ? s - 1 : s;
}
int brw_home_tick(void) { return brw_fav_news(); }

/* the playlist or folder that a mark would be for; *nr: it is that favourite, on the page itself. Under g_lib_mx */
static const struct pls *marked(const struct lib **l, unsigned *nr)
{
    *nr = 0;
    int n; const char *text; const struct item *it = brw_items(&n, &text); const struct brw_place *v = &brw_v; uint32_t id = 0;
    if (v->lvl == L_SRC && v->cur < n && it[v->cur].type == I_FAV) {
        for (int i = 0; i < brw_fav_count(); i++) if (it[v->cur].key == HOME_FAV + brw_fav_at(i)->nr) { *nr = brw_fav_at(i)->nr; return brw_fav_where(i, l); }
        return NULL;
    }
    if (v->cat != C_PLAYLIST) return NULL;
    if (v->lvl == L_TRK) id = v->ctx;
    else if (v->lvl == L_LIST && v->cur < n) id = it[v->cur].key;
    *l = id ? brw_lib_of(v->src) : NULL;
    for (uint32_t i = 0; *l && i < (*l)->np; i++) if ((*l)->pl[i].id == id) return &(*l)->pl[i];
    return NULL;
}
int brw_home_can_mark(int *on)
{
    const struct lib *l; unsigned nr;
    pthread_mutex_lock(&g_lib_mx);
    const struct pls *p = marked(&l, &nr);
    *on = p && (nr || brw_fav_is(l, p));
    pthread_mutex_unlock(&g_lib_mx);
    return p != NULL;
}
void brw_home_mark(void)
{
    const struct lib *l; int r = FAV_NONE; unsigned nr;
    pthread_mutex_lock(&g_lib_mx);
    const struct pls *p = marked(&l, &nr);
    if (nr) { brw_fav_off(nr); r = FAV_REMOVED; }
    else if (p) r = brw_fav_mark(l, p);
    pthread_mutex_unlock(&g_lib_mx);
    if (r == FAV_NONE) return;
    brw_tag_start();
    const int st = brw_fav_state();
    if (r == FAV_FULL) brw_say(M_WAIT, "FAVOURITES ARE FULL");
    else if (r == FAV_REMOVED) brw_say(M_HINT, "REMOVED FROM THE OPENING PAGE");
    else if (st >= TAGS_OUT) brw_say(M_WAIT, st == TAGS_OUT ? "NOT SAVED: EXTENDRR STICK IS OUT" : "FAVOURITE ADDED, BUT NOT SAVED");
    else brw_say(M_DONE, "ADDED TO THE OPENING PAGE");
}
