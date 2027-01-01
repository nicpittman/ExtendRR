/* browser_list.c -- ExtendRR: the song list, the rows. Makes the list of the place we are at (brw_v) out of the libraries: its songs, folders or names,
 * their texts, their order, and what the two columns say. Under g_lib_mx while it copies, on the menu thread.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "browser_in.h"
#include "chips.h"
#include "home.h"
#include "kept.h"
#include "favs.h"
#include "mine.h"
#include "../galaxy/galaxy.h"
#include "browser_own.h"



/* ------------------------------- strings ---------------------------------- */
static int sp_room(size_t n)                     /* 1 = so many more bytes fit */
{
    if (brl_spu + n <= brl_spc) return 1;
    size_t c = brl_spc ? brl_spc * 2 : 65536;
    while (c < brl_spu + n) c *= 2;
    char *p = realloc(brl_sp, c);
    if (!p) return 0;
    brl_sp = p; brl_spc = c;
    return 1;
}
static int sp_add(const char *u8, size_t n)
{
    if (!sp_room(LETTERS_ROOM(n))) return 0;
    size_t at = brl_spu;
    brl_spu += brw_font_text(brl_sp + at, LETTERS_ROOM(n), u8, n) + 1;
    return (int)at;
}
static int sp_put(const char *t)                 /* it is in our letters already */
{
    size_t n = strlen(t) + 1, at = brl_spu;
    if (!sp_room(n)) return 0;
    memcpy(brl_sp + at, t, n); brl_spu += n;
    return (int)at;
}
/* ------------------------------- the list --------------------------------- */
static struct item *it_new(int type, uint32_t key)
{
    if (brl_nit + 1 > brl_itcap) {
        uint32_t c = brl_itcap ? brl_itcap * 2 : 256;
        struct item *p = realloc(brl_it, c * sizeof *p);
        if (!p) return NULL;
        brl_it = p; brl_itcap = c;
    }
    struct item *it = &brl_it[brl_nit++];
    memset(it, 0, sizeof *it);
    it->type = (uint8_t)type; it->key = key;
    return it;
}
struct item *brw_item_new(int type, uint32_t key) { return it_new(type, key); }
int brw_text_add(const char *u8) { return sp_add(u8, strlen(u8)); }
void brl_add_track(const struct lib *l, uint32_t ti)
{
    const struct trk *t = &l->t[ti];
    struct item *it = it_new(I_TRACK, t->id);
    if (!it) return;
    it->name = (uint32_t)sp_add(l->pool + t->title, strlen(l->pool + t->title));
    it->artist = (uint32_t)sp_add(l->pool + t->artist, strlen(l->pool + t->artist));
    it->bpm_x100 = t->bpm_x100; it->secs = t->secs;
    it->stems = (uint8_t)brw_lib_has_stems(l, t->id);
    xrr_keys_text(l->pool + t->key, it->keyt, sizeof it->keyt);
}
const struct lib *brw_lib_of(int kind)
{
    for (int i = 0; i < MAX_LIBS; i++) if (g_lib[i] && g_lib[i]->kind == kind) return g_lib[i];
    return NULL;
}
unsigned brl_moving;                          /* UP NEXT: the song being moved, 0 = none */
struct brl_was brl_was;
/* A map search can have more matches than a history or tag list.
 * Reserve one more entry for the whole-stick row. */
brw_play brl_plays[(PLAY_MAX > FIND_KEEP ? PLAY_MAX : FIND_KEEP) + 1];
const brw_play *brw_plays(void) { return BOTH ? brl_plays : NULL; }
static void add_both(int n, const struct xrr_played *(*of)(int))
{
    for (int i = 0; i < n; i++) {
        const struct xrr_played *p = of(i);
        const char *nm = p->title[0] ? p->title : "Unknown song";
        int ti = -1;
        const struct lib *l = brw_hist_where(p, &ti);
        brl_plays[i] = (brw_play){ p->nr, p->at, (uint8_t)(l ? l->kind : p->kind), (uint8_t)(l ? 0 : brw_lib_of(p->kind) && !TAGS && !MY ? 2 : 1) };
        if (l) { brl_add_track(l, (uint32_t)ti); if (KEPT && brl_nit) brl_it[brl_nit - 1].artist = (uint32_t)sp_add(p->artist, strlen(p->artist)); }
        else {                                   /* as it was played or queued */
            struct item *it = it_new(I_TRACK, p->id);
            if (!it) break;
            it->name = (uint32_t)sp_add(nm, strlen(nm)); it->artist = (uint32_t)sp_add(p->artist, strlen(p->artist));
            it->bpm_x100 = (p->bpm_x10 & 0xffff) * 10; xrr_keys_text(p->key, it->keyt, sizeof it->keyt);
            if (!HIST) it->secs = (uint16_t)p->at;
        }
        if (brl_nit != (uint32_t)i + 1) break;     /* no memory */
    }
}
/* what a search in such a list found */
static void add_found(void)
{
    int kind; uint32_t id;
    for (int i = 0; i < FIND_KEEP && brw_find_both(i, &kind, &id); i++) {
        const struct lib *l = brw_lib_of(kind); const int ti = l ? brw_lib_find(l, id) : -1; const uint32_t k = brl_nit;
        if (ti < 0) continue;
        brl_plays[k] = (brw_play){ id * 2 + (kind == 3), 0, (uint8_t)kind, 0 };
        brl_add_track(l, (uint32_t)ti);
        if (brl_nit == k) break;                   /* no memory */
    }
}
const char *const brw_by_name[BY_N] = { "LIST ORDER", "TITLE", "ARTIST", "BPM", "KEY", "TIME", "RATING", "GENRE", "DATE ADDED", "ALBUM", "LABEL", "YEAR", "COLOR", "PLAY COUNT" };
/* what song ti has there: "8A", "4 stars"; of BPM: what a filter lets through */
void brw_words(const struct lib *l, uint32_t ti, int by, char *o, size_t cap)
{
    const struct trk *t = &l->t[ti];
    const char *u = l->pool + (by == BY_ARTIST ? t->artist : by == BY_GENRE ? t->genre : by == BY_ALBUM ? t->album : by == BY_LABEL ? t->label : t->title);
    struct brw_only q; char d[12];
    o[0] = 0;
    if (!brw_value(l, ti, by)) return;
    if (by == BY_KEY) xrr_keys_text(l->pool + t->key, o, cap);
    else if (by == BY_BPM) { brw_only_like(l, ti, by, &q); snprintf(o, cap, "%u to %u", (unsigned)(q.lo + 99) / 100, (unsigned)q.hi / 100); }
    else if (by == BY_RATING) snprintf(o, cap, "%u star%s", t->rating, t->rating == 1 ? "" : "s");
    else if (by == BY_DATE) { brw_day_text(t->added, d); snprintf(o, cap, "%s", d); }
    else if (by == BY_YEAR) snprintf(o, cap, "%u", t->year);
    else if (by == BY_COLOR) snprintf(o, cap, "%s", brw_color_name(t->color));
    else if (by == BY_PLAYS) snprintf(o, cap, "%u time%s", t->plays, t->plays == 1 ? "" : "s");
    else brw_font_text(o, cap, u, strlen(u));
}
static const struct pls *pl_find(const struct lib *l, uint32_t id)
{
    for (uint32_t i = 0; i < l->np; i++) if (l->pl[i].id == id) return &l->pl[i];
    return NULL;
}
/* the songs of the list in view as they come, NULL = not a list we put in order */
static const uint32_t *songs_in(const struct lib *l, struct brw_place *v, uint32_t *n)
{
    *n = 0;
    if (v->cat == C_TRACK) { *n = l->n; return l->by_title; }
    if (v->cat == C_MIX) return brw_mix_songs(l, n);
    if (v->cat == C_FIND) return brw_find_songs(l, n);
    if (v->cat == C_STEMS) { *n = l->nstem_trk; return l->stem_trk; }
    if (brw_place_by(v->cat)) { const struct brw_group *g = brw_group_find(l, v->cat, v->ctx, v->ctxname); if (g) { *n = g->cnt; v->ctx = g->v; return brw_group_songs(l, g); } }
    if (v->cat == C_PLAYLIST) { const struct pls *p = pl_find(l, v->ctx); if (p && p->cnt) { *n = p->cnt; return l->pl_trk + p->first; } }
    if (v->cat == C_ARTIST) for (uint32_t a = 0; a < l->na; a++) if (l->art[a].gid == v->ctx) { *n = l->art[a].cnt; return l->art_trk + l->art[a].first; }
    return NULL;
}
static const uint32_t *songs_of(const struct lib *l, uint32_t *n) { return songs_in(l, &V, n); }
const uint32_t *brw_songs_now(const struct lib *l, uint32_t *n) { return songs_of(l, n); }
/* the order a list of category cat gets now; *own: the one it comes in, *can: what it could be ordered by */
static struct brw_step step_for(const struct lib *l, const uint32_t *t, uint32_t n, int cat, int *own, unsigned *can)
{
    const struct brw_step s = brw_step[brl_sort.step[cat == C_MIX]];
    *own = cat == C_PLAYLIST || cat == C_MIX || cat == C_FIND ? BY_LIST : BY_TITLE;              /* TRACK and an artist's songs come by title */
    *can = (brw_has(l, t, n) & ~(1u << BY_LIST)) | 1u << *own;
    if (cat == C_ARTIST) *can &= ~(1u << BY_ARTIST);
    if (brw_place_by(cat) && cat != C_BPM && cat != C_DATE) *can &= ~(1u << brw_place_by(cat));  /* the same for all of them. 124 BPM is 123.5 to 124.4 */
    return *can >> s.by & 1 ? s : (struct brw_step){ (uint8_t)*own, 0 };                         /* no such thing here: as it comes */
}
uint32_t *brw_songs_at(const struct lib *l, struct brw_place *v, const uint32_t **t, uint32_t *n)
{
    const struct brw_only all = { 0 }; int own; unsigned can; uint32_t m, cut, *o = NULL;
    if (!(*t = songs_in(l, v, n)) || !*n) { *n = 0; return NULL; }
    const struct brw_step s = step_for(l, *t, *n, v->cat, &own, &can);
    struct brw_pick *p = s.by != own ? brw_pick(l, *t, *n, s, &all, &m, &cut) : NULL;
    if (p && (o = malloc((m + 1) * sizeof *o))) { for (uint32_t i = 0; i < m; i++) o[i] = p[i].ti; *t = o; *n = m; }
    free(p);
    return o;
}
/* the order and the filter the list in view gets now, into O: which songs, and where. NULL = all of them as they come */
static struct brw_pick *plan(const struct lib *l, const uint32_t *t, uint32_t n, uint32_t *m)
{
    uint32_t cut = 0; char what[40] = "";
    *m = 0;
    struct brw_step s = step_for(l, t, n, V.cat, &brl_sort.own, &brl_order.can);
    if (brl_sort.only.by) {                             /* still for this list, and its song still there? */
        int ti = brl_sort.src == V.src && brl_sort.cat == V.cat && brl_sort.ctx == V.ctx ? brw_lib_find(l, brl_sort.like) : -1;
        if (ti < 0 || !brw_only_like(l, (uint32_t)ti, brl_sort.only.by, &brl_sort.only)) brl_sort.only.by = 0;
        else brw_words(l, (uint32_t)ti, brl_sort.only.by, what, sizeof what);
    }
    struct brw_pick *p = s.by != brl_sort.own || brl_sort.only.by ? brw_pick(l, t, n, s.by == brl_sort.own ? brw_step[0] : s, &brl_sort.only, m, &cut) : NULL;
    if (!p) { *m = cut = n; brl_sort.only.by = 0; s = (struct brw_step){ (uint8_t)brl_sort.own, 0 }; }       /* as it comes; also when there is no memory */
    brl_order.by = s.by; brl_order.down = s.down; brl_order.only[0] = 0; brl_order.cut = (int)cut;
    const char *by = brl_sort.only.by == BY_DATE ? "ADDED" : brw_by_name[brl_sort.only.by];
    if (brl_sort.only.by && brl_sort.only.all) snprintf(brl_order.only, sizeof brl_order.only, "%s %s, %u ON USB%d", by, what, *m, V.src - 1);
    else if (brl_sort.only.by) snprintf(brl_order.only, sizeof brl_order.only, "%s %s, %u HERE", by, what, *m);
    return p;
}
/* Master Tempo off: "~8A" = heard as 8A at the tempo it will have */
static void heard(const struct lib *l, uint32_t ti, struct item *it)
{
    const int semis = brw_mix_head()->fit[it->cnt].semis;
    if (!semis) return;
    it->keyt[0] = '~';
    xrr_keys_shifted(l->pool + l->t[ti].key, semis, it->keyt + 1, sizeof it->keyt - 1);
}
/* a song's cnt is its place in the list as it comes: in BEST MATCHES why it fits is found by that, so there it is the place before the filters took some away */
static void add_list(const struct lib *l)
{
    uint32_t n, m; const uint32_t *t = songs_of(l, &n), *const all = t;
    if (!t) return;
    uint32_t *few = V.chips ? brw_chips_pick(l, t, &n) : NULL;       /* the filters on top go first */
    uint32_t *at = few && MIXES ? malloc(((size_t)n + 1) * sizeof *at) : NULL;
    for (uint32_t i = 0, k = 0; at && i < n; i++, k++) { while (all[k] != few[i]) k++; at[i] = k; }      /* few is all without some, in the same order */
    if (few && MIXES && !at) { free(few); return; }        /* no memory */
    if (few) t = few;
    struct brw_pick *p = plan(l, t, n, &m);
    for (uint32_t i = 0; i < m; i++) {
        const uint32_t k = brl_nit;
        brl_add_track(l, p ? p[i].ti : t[i]);
        if (brl_nit == k) break;                   /* no memory */
        brl_it[k].cnt = p ? p[i].at : i;
        if (at) brl_it[k].cnt = at[brl_it[k].cnt];
        if (MIXES) heard(l, p ? p[i].ti : t[i], &brl_it[k]);
    }
    free(p); free(few); free(at);
}
/* only the order changed: the same items to their new places, which takes a tenth of the time. 0 = make the list again */
int brl_shuffle(void)
{
    uint32_t n = 0, m; struct item *it = NULL; int done = 0;
    if (brl_sort.only.by || brl_order.only[0] || V.chips) return 0;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = g_lib_gen == brl_seen_gen ? brw_lib_of(V.src) : NULL;
    const uint32_t *t = l ? songs_of(l, &n) : NULL;
    if (t && n == brl_nit && (it = malloc(n * sizeof *it))) {
        struct brw_pick *p = plan(l, t, n, &m);
        for (uint32_t i = 0; i < n; i++) it[brl_it[i].cnt] = brl_it[i];
        for (uint32_t i = 0; i < n; i++) brl_it[i] = it[p ? p[i].at : i];
        free(p);
        brl_list_nr++; brl_dirty = done = 1;
    }
    pthread_mutex_unlock(&g_lib_mx);
    free(it);
    return done;
}
/* ----------------------------- the two columns ----------------------------- */
/* Settings list_middle and list_last: what stands in the wide column beside the title and in the narrow one at the end. BPM and KEY
 * always stay. Only what the reader keeps for every song anyway: no list and no song takes more to read. The words are looked up for the
 * eight songs on the screen, and only when others come there: a turn inside the screen asks for nothing, nor do ARTIST and TIME. */
static struct { uint8_t mid, last; } g_col = { BY_ARTIST, BY_TIME };         /* as set */
brw_cols brl_cols;                               /* as they are on the screen */
const char *brw_col_name(int by, int last) { return by == COL_COMMENT ? "COMMENT" : last && by == BY_DATE ? "ADDED" : last && by == BY_PLAYS ? "PLAYS" : brw_by_name[by]; }
static void cols_set(void)                       /* whenever a list is made: the menu and the list are never on the screen together */
{
    static const struct { const char *is; uint8_t by, last; } W[] = { { "album", BY_ALBUM }, { "label", BY_LABEL }, { "genre", BY_GENRE }, { "comment", COL_COMMENT },
        { "rating", BY_RATING, 1 }, { "year", BY_YEAR, 1 }, { "plays", BY_PLAYS, 1 }, { "date added", BY_DATE, 1 }, { "color", BY_COLOR, 1 } };
    char v[16];
    g_col.mid = BY_ARTIST; g_col.last = BY_TIME;
    if (xrr_cfg("list_middle", v, sizeof v)) for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (!W[i].last && !strcmp(v, W[i].is)) g_col.mid = W[i].by;
    if (xrr_cfg("list_last", v, sizeof v)) for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (W[i].last && !strcmp(v, W[i].is)) g_col.last = W[i].by;
}
static void col_words(const struct lib *l, uint32_t ti, int r)
{
    const uint32_t v = brl_cols.last == BY_TIME ? 0 : brw_value(l, ti, brl_cols.last);
    if (brl_cols.mid == COL_COMMENT) { const char *u = brw_comment(l, &l->t[ti]); brw_font_text(brl_cols.mid_is[r], sizeof brl_cols.mid_is[r], u, strlen(u)); }
    else if (brl_cols.mid != BY_ARTIST) brw_words(l, ti, brl_cols.mid, brl_cols.mid_is[r], sizeof brl_cols.mid_is[r]);
    if (v && brl_cols.last == BY_DATE) brw_words(l, ti, BY_DATE, brl_cols.last_is[r], sizeof brl_cols.last_is[r]);
    else if (v) snprintf(brl_cols.last_is[r], sizeof brl_cols.last_is[r], "%u", (unsigned)v);
}
/* BEST MATCHES, THIS SESSION and IN MEMORY have columns of their own. What a list goes by is always to be seen: ARTIST and TIME are back in their
 * place then, and anything else that has no column is in the middle one. The Original look says the order in a message, as ever */
void brl_cols_now(int shown)
{
    static struct { unsigned list; int top; uint8_t mid, last; } was;
    const int own = MIXES || HIST || KEPT;
    brl_cols.mid = own ? BY_ARTIST : g_col.mid; brl_cols.last = own ? BY_TIME : g_col.last;
    if (brl_pro && brl_order.can && !brl_order.only[0]) {
        if (brl_order.by == BY_ARTIST) brl_cols.mid = BY_ARTIST; else if (brl_order.by == BY_TIME) brl_cols.last = BY_TIME;
        else if (brl_order.by >= BY_RATING && brl_order.by != brl_cols.last) brl_cols.mid = brl_order.by;
    }
    if (!shown || (brl_cols.mid == BY_ARTIST && brl_cols.last == BY_TIME) || (was.list == brl_list_nr && was.top == V.top && was.mid == brl_cols.mid && was.last == brl_cols.last)) return;
    pthread_mutex_lock(&g_lib_mx);
    memset(brl_cols.mid_is, 0, sizeof brl_cols.mid_is); memset(brl_cols.last_is, 0, sizeof brl_cols.last_is);
    if (g_lib_gen == brl_seen_gen) {               /* else empty cells: the numbers mean other songs now, and the next tick makes the list again */
        was.list = brl_list_nr; was.top = V.top; was.mid = brl_cols.mid; was.last = brl_cols.last;
        for (int r = 0; r < BRW_ROWS; r++) {
            const int i = V.top + r, is = i < (int)brl_nit && brl_it[i].type == I_TRACK && !(BOTH && brl_plays[i].gone);
            const struct lib *l = is ? brw_lib_of(BOTH ? brl_plays[i].src : V.src) : NULL; const int ti = l ? brw_lib_find(l, brl_it[i].key) : -1;
            if (ti >= 0) col_words(l, (uint32_t)ti, r);
        }
    }
    pthread_mutex_unlock(&g_lib_mx);
}
/* the lists on the stick in view; the cursor's is number id, NULL = gone. Under g_lib_mx */
static const struct grp *hist_find(const struct lib *l, uint32_t id, const uint32_t **trk)
{
    const struct grp *h; uint32_t n = brw_hist_lists(l, &h, trk);
    for (uint32_t i = 0; i < n; i++) if (h[i].gid == id) return &h[i];
    return NULL;
}
int brl_hist_on_stick(void)
{
    const struct grp *h; const uint32_t *t;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(V.src); int n = l ? (int)brw_hist_lists(l, &h, &t) : 0;
    pthread_mutex_unlock(&g_lib_mx);
    return n;
}
int brl_stick_wait;                         /* the songs of that stick were asked for before it was read (2, 3): in as soon as it is, while nobody has turned away */
int brl_waits;                              /* our page says LOADING SONGS for that stick, instead of a list. The player's own list never comes for that */
struct brl_hand brl_hand;
static void put_down(void)                       /* the song being moved stays where it was */
{
    if (!brl_moving) return;
    brl_moving = 0; brl_msg_off(); brw_up_news(1);
}
/* build the current level's list; keep the cursor on item `want` when it is still there */
/* ---- the rows, a page for each level. All of it under the library's lock ---- */
/* Is what the view shows still there? If not it goes back to the nearest page that is, and *want is the row it came from (*have_want 1). Returns the
 * stick's library, NULL = this page needs none, or it has gone */
static const struct lib *still_there(int *have_want, uint32_t *want)
{
    const uint32_t *ht;
    const struct lib *l = V.lvl > L_SRC ? brw_lib_of(V.src) : NULL;
    if (MY && !brw_my_of(V.ctx)) { V.lvl = L_LIST; V.cur = 0; }
    if (V.cat == C_MY && V.lvl == L_LIST && !brw_my_count()) { V.lvl = L_SRC; V.cur = 0; *have_want = 0; }
    if (SKY && !l) { const int k = brw_sky_stick(V.src); if (k) { V.src = k; l = brw_lib_of(k); } }           /* the other one's stars stay */
    if (V.lvl > L_SRC && !l && !BOTH && !(V.cat == C_MY && V.lvl == L_LIST)) { V.lvl = L_SRC; V.cur = 0; *have_want = 1; *want = (uint32_t)V.src; }      /* stick gone; those lists have the other one's songs too */
    if (V.lvl == L_TRK && V.cat == C_STEMS && l && !l->nstem_trk) { V.lvl = L_CAT; V.cur = 0; *have_want = 0; }          /* the stems were switched off, or are of another stick */
    for (int again = 1; again; ) {
        again = 0;
        if (V.lvl == L_LIST && V.cat == C_PLAYLIST)                  /* folders still there? */
            while (V.nfold && !pl_find(l, V.fold[V.nfold - 1])) { V.nfold--; *have_want = 0; }
        if (V.lvl == L_TRK && V.cat != C_TRACK && V.cat != C_STEMS && !MIXES && !BOTH && !SKY) { /* playlist / artist / HISTORY list still there? */
            int ok = 0;
            if (V.cat == C_PLAYLIST) { const struct pls *p = pl_find(l, V.ctx); ok = p && !p->folder; }
            else if (V.cat == C_HIST) ok = hist_find(l, V.ctx, &ht) != NULL;
            else if (V.cat == C_FIND) ok = 1;
            else if (PLACE) ok = brw_group_find(l, V.cat, V.ctx, V.ctxname) != NULL;
            else for (uint32_t i = 0; i < l->na; i++) if (l->art[i].gid == V.ctx) ok = 1;
            if (!ok) { V.lvl = L_LIST; V.cur = 0; *have_want = 1; *want = V.ctx; again = 1; }
        }
    }
    return l;
}
static void page_sources(void)
{
#if UP_ROW
    if (brl_stick_wait && !brw_lib_of(brl_stick_wait) && brl_stick_state(brl_stick_wait) == RRP_STICK_LIBRARY) {
        for (int i = 0; i < 2; i++) brl_sticks[i] = brl_stick_state(i + 2);
        brl_waits = brl_stick_wait;
        return;
    }
    brw_home_rows();
#endif
    for (int kind = 2; kind <= 3; kind++) {
        const struct lib *s = brw_lib_of(kind);
#if UP_ROW
        const int state = brl_sticks[kind - 2] = brl_stick_state(kind);
        if (!s && state) {                   /* the player's own list has it, or has it already */
            char t[48]; snprintf(t, sizeof t, "USB%d  %s", kind - 1, state == RRP_STICK_BARE ? "no rekordbox library. PUSH: its folders" : state == RRP_STICK_BAD ? "library cannot be read. PUSH: stock list" : "loading songs");
            struct item *it = it_new(I_STOCK, (uint32_t)kind);
            if (it) { it->name = (uint32_t)sp_put(t); it->cnt = NO_CNT; }
        }
#endif
        if (!s) continue;
        struct item *it = it_new(I_SRC, (uint32_t)kind);
        if (it) { it->name = (uint32_t)sp_add(kind == 2 ? "USB1" : "USB2", 4); it->cnt = s->n; it->lists = s->lists; }
    }
    if (UP_ROW && brw_tag_on() && (brl_nit || brw_tag_count())) {
        struct item *it = it_new(I_UP, 1);
        if (it) { it->name = (uint32_t)sp_put(brl_cat[C_TAG]); it->cnt = (uint32_t)brw_tag_count(); it->artist = (uint32_t)brw_text_add(brw_home_says(C_TAG)); }
    }
    if (UP_ROW && (brl_nit || brw_up_count())) {
        struct item *it = it_new(I_UP, 0);
        if (it) { it->name = (uint32_t)sp_add(brl_cat[C_UP], strlen(brl_cat[C_UP])); it->cnt = (uint32_t)brw_up_count(); it->artist = (uint32_t)brw_text_add(brw_home_says(C_UP)); }
    }
}
static void page_ways(const struct lib *l, uint32_t nh)      /* nh: how many lists the stick's HISTORY has */
{
    for (int c = 0; c < C_N; c++) {
        if (!CAT_SHOWN(c, l, nh)) continue;
        struct item *it = it_new(I_CAT, (uint32_t)c);
        if (!it) break;
        it->name = (uint32_t)sp_add(brl_cat[c], strlen(brl_cat[c]));
        if (c == C_TRACK) it->cnt = l->n;
        else if (c == C_ARTIST) it->cnt = l->na;
        else if (c == C_MIX || c == C_FIND) it->cnt = NO_CNT;
        else if (brw_place_by(c)) it->cnt = brw_place_count(l, c);
        else if (c == C_STEMS) it->cnt = l->nstem_trk;
        else if (c == C_HIST) it->cnt = nh ? nh + (brw_hist_count() >= 0) : (uint32_t)brw_hist_count();
        else { it->cnt = l->listed; it->lists = l->lists; }
    }
}
static void page_lists(const struct lib *l, const struct grp *hl, uint32_t nh)
{
    if (V.cat == C_MY) for (int i = 0; i < brw_my_count(); i++) {
        struct item *it = it_new(I_PLAYLIST, brw_my(i)->id);
        if (!it) break;
        it->name = (uint32_t)sp_put(brw_my(i)->name); it->cnt = (uint32_t)brw_my(i)->n;
    } else if (V.cat == C_PLAYLIST) {
        uint32_t parent = V.nfold ? V.fold[V.nfold - 1] : 0;
        for (uint32_t i = 0; i < l->np; i++) {
            const struct pls *p = &l->pl[i];
            if (p->parent != parent) continue;
            struct item *it = it_new(p->folder ? I_FOLDER : I_PLAYLIST, p->id);
            if (!it) break;
            it->name = (uint32_t)sp_add(l->pool + p->name, strlen(l->pool + p->name));
            it->cnt = !p->folder ? p->cnt : p->counted ? p->songs : NO_CNT; if (p->folder && p->counted) it->lists = p->lists; it->stems = (uint8_t)brw_fav_is(l, p);
        }
    } else if (V.cat == C_HIST) {
        struct item *it = brw_hist_count() < 0 ? NULL : it_new(I_HIST, HIST_NOW);
        if (it) { it->name = (uint32_t)sp_add("THIS SESSION", 12); it->cnt = (uint32_t)brw_hist_count(); }
        for (uint32_t i = 0; i < nh; i++) {
            const char *nm = brw_hist_name(l, &hl[i]); char no[24];
            if (!nm[0]) { snprintf(no, sizeof no, "LIST %u", (unsigned)hl[i].gid); nm = no; }
            if (!(it = it_new(I_HIST, hl[i].gid))) break;
            it->name = (uint32_t)sp_add(nm, strlen(nm)); it->cnt = hl[i].cnt;
        }
    } else if (V.cat == C_FIND) {
        for (int i = 0; i < brw_find_words(); i++) {
            struct item *it = it_new(I_WORD, (uint32_t)i);
            if (!it) break;
            it->name = (uint32_t)sp_add(brw_find_word(i), strlen(brw_find_word(i))); it->cnt = NO_CNT;
        }
    } else if (PLACE) {
        const struct brw_group *g; const uint32_t n = brw_groups(l, V.cat, &g); char nm[64];
        for (uint32_t i = 0; i < n; i++) {
            struct item *it = it_new(I_GROUP, g[i].v);
            if (!it) break;
            brw_group_name(l, V.cat, &g[i], nm, sizeof nm);
            it->name = (uint32_t)sp_put(nm); it->cnt = g[i].cnt;
        }
    } else {
        for (uint32_t i = 0; i < l->na; i++) {
            const struct grp *g = &l->art[i];
            struct item *it = it_new(I_ARTIST, g->gid);
            if (!it) break;
            const char *nm = l->pool + g->name;
            it->name = (uint32_t)(nm[0] ? sp_add(nm, strlen(nm)) : sp_add("(no artist)", 11));
            it->cnt = g->cnt;
        }
    }
}
static void page_songs(const struct lib *l)
{
    const uint32_t *ht;
    if (FOUND) add_found();
    else if (SKY) { int src; const uint32_t id = xrr_gal_song ? brw_sky_song(&src) : 0; const struct lib *of = id ? brw_lib_of(src) : NULL; const int ti = of ? brw_lib_find(of, id) : -1; if (ti >= 0) { V.src = src; brl_add_track(of, (uint32_t)ti); } }
    else if (WHOLE || V.cat == C_PLAYLIST || V.cat == C_ARTIST || V.cat == C_FIND || V.cat == C_STEMS || PLACE) add_list(l);
    else if (HIST) add_both(brw_hist_count(), brw_hist);
    else if (KEPT) add_both(brw_kept_count(), brw_kept);
    else if (UP) add_both(brw_up_count(), brw_up);
    else if (TAGS) add_both(brw_tag_here(), brw_tag_at);
    else if (MY) add_both(brw_my_here(V.ctx), brw_my_at);
    else if (V.cat == C_HIST) {
        const struct grp *h = hist_find(l, V.ctx, &ht);
        for (uint32_t i = 0; h && i < h->cnt; i++) brl_add_track(l, ht[h->first + i]);
    }
    if (V.cat == C_FIND && brw_here_name() && (!BOTH || brl_nit < sizeof brl_plays / sizeof *brl_plays)) {        /* the way on to the whole stick */
        char t[32]; snprintf(t, sizeof t, "Search the whole USB%d", V.src == 3 ? 2 : 1);
        struct item *it = it_new(I_WIDE, 0);
        if (it) { it->name = (uint32_t)sp_put(t); it->cnt = NO_CNT; if (BOTH) brl_plays[brl_nit - 1] = (brw_play){ 1, 0, (uint8_t)V.src, 0 }; }
    }
}
/* Back to the row it was on, or the nearest that makes sense. Without the lock */
static void put_cursor(int have_want, uint32_t want)
{
    const int was = V.cur;                                           /* the nearest: a song may be there twice */
    if (have_want) for (int i = 0; i < (int)brl_nit; i++) if ((BOTH ? brl_plays[i].nr : brl_it[i].key) == want && (have_want != 2 || abs(i - was) < abs(V.cur - was))) { V.cur = i; have_want = 2; }
    if (!have_want || (have_want != 2 && MIXES)) V.cur = 0;          /* BEST MATCHES: it no longer fits: the best one */
    if (V.lvl == L_SRC && have_want != 2) {      /* the page opens on the stick, whatever stands above it */
        V.cur = -1;
        for (int i = 0; i < (int)brl_nit; i++) if ((brl_it[i].type == I_SRC || brl_it[i].type == I_STOCK) && (V.cur < 0 || (int)brl_it[i].key == V.src)) V.cur = i;
    }
    if (V.cur >= (int)brl_nit) V.cur = brl_nit ? (int)brl_nit - 1 : 0;
    if (V.cur < 0) V.cur = 0;
}

void brl_rebuild(int have_want, uint32_t want)
{
    const struct grp *hl = NULL; const uint32_t *ht;                 /* the stick's HISTORY lists */
    if (V.lvl != L_TRK || V.cat != brl_hand.cat || V.ctx != brl_hand.ctx) put_down();        /* whichever key led out of the list */
    const uint32_t on = brl_load && V.cur < (int)brl_nit ? brl_it[V.cur].key : 0;
    brl_nit = 0; brl_spu = 0; brl_list_nr++; brl_order.can = 0; brl_waits = 0;
    cols_set();
    pthread_mutex_lock(&g_lib_mx);
    brl_seen_gen = g_lib_gen;
    int k; xrr_keys_info(&k); brl_seen_keys = k;
    const struct lib *l = still_there(&have_want, &want);
    const uint32_t nh = l ? brw_hist_lists(l, &hl, &ht) : 0;
    if (V.lvl != L_TRK) { brl_sort.only.by = 0; V.chips = 0; }          /* the list was left. UP NEXT is only a visit */
    switch (V.lvl) {
    case L_SRC:  page_sources(); break;
    case L_CAT:  page_ways(l, nh); break;
    case L_LIST: page_lists(l, hl, nh); break;
    case L_TRK:  page_songs(l); break;
    }
    pthread_mutex_unlock(&g_lib_mx);
    put_cursor(have_want, want);
    if (V.lvl != L_TRK || !brl_nit || brl_it[V.cur].key != on) brl_load = 0;       /* the box is about another song now */
    brl_dirty = 1;
    xrr_log("BRW_VIEW level=%d src=%d cat=%d n=%u cur=%d '%.40s'", V.lvl, V.src, V.cat, brl_nit, V.cur, brl_nit ? brl_sp + brl_it[V.cur].name : "");
}
