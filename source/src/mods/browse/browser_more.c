/* browser_more.c -- ExtendRR: what the knob does in the song list besides going up and down: the jump and the LIST MENU.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The jump (knob held, as in the player's own list): a turn goes to the next letter that has something, or, in a list by BPM, key,
 * month .. to the next of those; a list in no order goes on by whole screens. A large sign shows where it is. PUSH, BACK or a
 * few seconds without a turn end it.
 *
 * The LIST MENU (MENU, where the player has its sort menu): the search, the jump, every order with its two ends, the songs like the
 * one under the cursor as a place of their own, the whole list to UP NEXT, and the player's own list for what only that one has.
 *
 * Also here: which songs on the screen are in a key that goes with the song that plays.
 */
#include <string.h>
#include "browser_in.h"
#include "../galaxy/galaxy.h"
#include "taglist.h"
#include "places.h"
#include "chips.h"
#include "home.h"
#include "mine.h"
#include "../../platform/stockkey.h"
#include "../../ui/ui_write.h"
#include "../../ask/listen.h"
#include "../../ask/menu.h"
#pragma weak xrr_listen_start
#pragma weak xrr_listen_here
XRR_MAY_LACK(xrr_listen_start); XRR_MAY_LACK(xrr_listen_here);      /* ask/listen.h */

#define JUMP_MS 4000                             /* without a turn for so long: over */
static brw_panel P;
static int g_kind;                               /* PAN_JUMP, PAN_MENU or PAN_WRITE; the search is browser_find.c's */
static long g_jump_at;

static void news(void) { brw_dirty(); }
void brw_more_off(void) { if (g_kind) { g_kind = 0; news(); } }
static int g_my;                                 /* the row of mine_page.c that was opened from the LIST MENU */
static int g_level;                              /* the LIST MENU: A_FIND, or the A_ of the list it opened */

/* ---------------------------------- jump ----------------------------------- */
enum { J_PAGE, J_NAME, J_ARTIST, J_VALUE };
static struct { int how, by; const struct lib *l; } J;
/* what entry i has in common with its neighbours; equal numbers belong together. Under g_lib_mx */
static uint32_t mark(const struct item *it, const char *text, int i)
{
    if (J.how == J_PAGE) return (uint32_t)(i / BRW_ROWS);
    if (J.how == J_VALUE) {
        const int ti = J.l ? brw_lib_find(J.l, it[i].key) : -1; uint32_t v = ti < 0 ? 0 : brw_value(J.l, (uint32_t)ti, J.by);
        return J.by == BY_BPM ? (v + 50) / 100 : J.by == BY_DATE ? v / 32 : J.by == BY_TIME ? v / 60 + (v != 0) : v;
    }
    for (const char *t = text + (J.how == J_ARTIST ? it[i].artist : it[i].name); *t; t++) {
        int c = brw_find_letter((unsigned char)*t);
        if (c > ' ') return c <= '9' ? '0' : (uint32_t)c;        /* all digits together */
        if (c == 0 && *t == '?') return '?';
    }
    return '?';
}
static void mark_text(const struct item *it, const char *text, int i, char *o, size_t cap)
{
    if (J.how == J_PAGE) { snprintf(o, cap, "%d", i + 1); return; }
    const uint32_t m = mark(it, text, i);
    if (J.how != J_VALUE) { snprintf(o, cap, "%s", m == '0' ? "0-9" : m == '?' ? "OTHER" : ""); if (!*o) { o[0] = (char)m; o[1] = 0; } return; }
    char w[40]; const int ti = J.l ? brw_lib_find(J.l, it[i].key) : -1;
    if (!m || ti < 0) snprintf(o, cap, "NONE");
    else if (J.by == BY_BPM) snprintf(o, cap, "%u", (unsigned)m);
    else if (J.by == BY_TIME) snprintf(o, cap, "%u MIN", (unsigned)m - 1);
    else if (J.by == BY_DATE) snprintf(o, cap, "%s", brw_month_text(m, w));
    else { brw_words(J.l, (uint32_t)ti, J.by, w, sizeof w); snprintf(o, cap, "%.*s", (int)cap - 1, w); }
}
/* what the list in view can be jumped by */
static void how(void)
{
    const brw_order *o = brw_order_now(); const struct brw_place *v = &brw_v;
    J.how = J_PAGE; J.by = 0;
    if (v->lvl == L_LIST) { if (v->cat == C_ARTIST || v->cat == C_GENRE || v->cat == C_ALBUM || v->cat == C_LABEL) J.how = J_NAME; }
    else if (v->lvl == L_TRK && o) {
        if (o->by == BY_TITLE) J.how = J_NAME; else if (o->by == BY_ARTIST) J.how = J_ARTIST;
        else if (o->by != BY_LIST) { J.how = J_VALUE; J.by = o->by; }
    }
}
/* the first entry of the next group (d > 0), or of this one, or if it stands there already of the one before */
static int next_from(const struct item *it, const char *text, int n, int i, int d)
{
    const uint32_t m = mark(it, text, i);
    if (d > 0) { int k = i; while (k < n && mark(it, text, k) == m) k++; return k < n ? k : i; }
    if (!i) return 0;
    if (mark(it, text, i - 1) != m) i--;
    const uint32_t q = mark(it, text, i);
    while (i && mark(it, text, i - 1) == q) i--;
    return i;
}
static void sign(const struct item *it, const char *text, int n)
{
    static const char *const WHAT[BY_N] = { [BY_BPM] = "tempo", [BY_KEY] = "key", [BY_TIME] = "minute", [BY_RATING] = "stars", [BY_GENRE] = "genre", [BY_DATE] = "month", [BY_ALBUM] = "album",
        [BY_LABEL] = "label", [BY_YEAR] = "year", [BY_COLOR] = "color", [BY_PLAYS] = "count" };
    const int i = brw_v.cur;
    mark_text(it, text, i, P.big, sizeof P.big);
    P.before[0] = P.after[0] = 0;
    int k = next_from(it, text, n, i, 1); if (k != i) mark_text(it, text, k, P.after, sizeof P.after);
    k = i; while (k && mark(it, text, k - 1) == mark(it, text, i)) k--;
    if (k) mark_text(it, text, k - 1, P.before, sizeof P.before);
    P.what = J.how == J_PAGE ? "page" : J.how == J_VALUE ? WHAT[J.by] ? WHAT[J.by] : "group" : "letter";
}
static void jump(int d)
{
    int n; const char *text; const struct item *it = brw_items(&n, &text);
    if (!n) { brw_more_off(); return; }
    pthread_mutex_lock(&g_lib_mx);
    J.l = brw_lib_of(brw_v.src);
    how();
    int c = brw_v.cur, times = d >= 20 || d <= -20 ? 4 : d >= 10 || d <= -10 ? 2 : 1;
    while (d && times--) c = next_from(it, text, n, c, d);
    brw_v.cur = c; brw_v.top = c < BRW_ROWS / 2 ? 0 : c - 1;     /* the row before it stays in view, to see that something begins here */
    if (brw_v.top > n - BRW_ROWS) brw_v.top = n > BRW_ROWS ? n - BRW_ROWS : 0;
    if (c < brw_v.top) brw_v.top = c;
    sign(it, text, n);
    pthread_mutex_unlock(&g_lib_mx);
    g_jump_at = xrr_now_ms();
    news();
}
void brw_jump_go(void)
{
    int n; const char *text; brw_items(&n, &text);
    if (brw_find_types() || brw_v.lvl < L_LIST) return;
    if (n <= BRW_ROWS) { brw_say(M_HINT, "THE WHOLE LIST IS ON THE SCREEN"); return; }
    g_kind = PAN_JUMP; jump(0);
}

/* -------------------------------- LIST MENU --------------------------------- */
enum { A_FIND, A_JUMP, A_SORT, A_LIKE, A_ADD, A_CLEAR, A_STOCK, A_ORDER, A_PLACE, A_INFO, A_ONLY, A_MIX, A_FITS, A_TAG, A_TAGSURE, A_CHIPS, A_FAV, A_LISTEN, A_HERE, A_MY, A_MYOPEN, A_MAIN, A_SKY, A_GROUP, A_COLOUR, A_INTO, A_UP, A_LISTS, A_LOOK, A_KNOB };
#define MOST 24
static struct { uint8_t what, arg, more, on; char text[40], val[40]; } M[MOST];
static int g_n, g_cur, g_top; static const char *g_title;
static struct dest { uint8_t cat; uint32_t v; } g_to[MOST];
XRR_MAY_LACK(xrr_brw_leave);        /* menu.c: our list closes; 1 = it will */
XRR_MAY_LACK(xrr_brw_main);                   /* menu.c: the menu opens, and BACK there leads back here */

static void row(int what, int arg, const char *text, const char *val, int more, int on)
{
    if (g_n >= MOST) return;
    M[g_n].what = (uint8_t)what; M[g_n].arg = (uint8_t)arg; M[g_n].more = (uint8_t)more; M[g_n].on = (uint8_t)on;
    snprintf(M[g_n].text, sizeof M[0].text, "%s", text); snprintf(M[g_n].val, sizeof M[0].val, "%s", val);
    g_n++;
}
static void open_(int level, const char *title) { g_level = level; g_title = title; g_n = g_cur = g_top = 0; }

/* how the two ends of an order are called */
static const char *ends(int by, int down)
{
    switch (by) {
    case BY_BPM: case BY_TIME: return down ? "high to low" : "low to high";
    case BY_RATING: return down ? "best first" : "best last";
    case BY_DATE: case BY_YEAR: return down ? "newest first" : "oldest first";
    case BY_PLAYS: return down ? "most played first" : "least played first";
    case BY_KEY: return "1A to 12B";
    case BY_LIST: return brw_v.cat == C_MIX ? "best first" : brw_v.cat == C_FIND ? "best match first" : "original order";
    }
    return by == BY_COLOR ? "" : "A to Z";
}
static void menu_sort(void)
{
    const brw_order *o = brw_order_now();
    open_(A_SORT, "SORT BY");
    for (int i = 0; o && i < BRW_STEPS; i++) {
        if (!(o->can >> brw_step[i].by & 1)) continue;
        const int on = o->by == brw_step[i].by && o->down == brw_step[i].down;
        if (on) g_cur = g_n;
        row(A_ORDER, i, brw_by_name[brw_step[i].by], ends(brw_step[i].by, brw_step[i].down), 0, on);
    }
}
static int on_sort(void) { return g_kind == PAN_MENU && g_n && (g_level == A_SORT || (g_level == A_FIND && M[g_cur].what == A_SORT)); }      /* BEAT < and > */
static void menu_like(void)
{
    static const struct { uint8_t by, cat; } GO[] = { { BY_ARTIST, C_ARTIST }, { BY_ALBUM, C_ALBUM }, { BY_GENRE, C_GENRE }, { BY_KEY, C_KEY }, { BY_BPM, C_BPM }, { BY_LABEL, C_LABEL },
        { BY_YEAR, C_YEAR }, { BY_RATING, C_RATING }, { BY_COLOR, C_COLOR }, { BY_DATE, C_DATE } };
    open_(A_LIKE, "MORE LIKE THIS SONG");
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l; const int ti = brw_song(&l);
    if (ti >= 0 && (l->t[ti].keyn || l->t[ti].bpm_x100)) row(A_FITS, 0, "Songs that fit", "key and BPM, best first", 1, 0);
    for (unsigned k = 0; ti >= 0 && k < sizeof GO / sizeof *GO; k++) {
        char w[40], d[12];
        const uint32_t v = GO[k].cat == C_ARTIST ? brw_value(l, (uint32_t)ti, BY_ARTIST) : brw_place_value(l, (uint32_t)ti, GO[k].cat);
        if (!v) continue;
        if (GO[k].by == BY_BPM) snprintf(w, sizeof w, "%u", (unsigned)v);
        else if (GO[k].by == BY_DATE) snprintf(w, sizeof w, "%s", brw_month_text(v, d));
        else brw_words(l, (uint32_t)ti, GO[k].by, w, sizeof w);
        g_to[g_n] = (struct dest){ GO[k].cat, v };
        row(A_PLACE, g_n, brw_by_name[GO[k].by], w, 1, 0);
    }
    pthread_mutex_unlock(&g_lib_mx);
}
static void tag_row(int arg, const char *text, const char *val, int more) { row(more ? A_TAGSURE : A_TAG, arg, text, val, more, 0); }
static void menu_sure(void) { open_(A_TAGSURE, ""); g_title = brw_tag_sure(tag_row); }
static void my_row(int arg, const char *text, const char *val, int more, int on) { row(more ? A_MYOPEN : A_MY, arg, text, val, more, on); }
static int g_names;                              /* the list of names that is open, for BACK out of the letters */
static void menu_my(int arg) { int c = 0; g_names = arg; open_(A_MYOPEN, ""); g_title = brw_my_open(arg, my_row, &c); g_cur = c; }
static int g_bare;                               /* the first one was made while the list was still being read */
static void menu_top(void)
{
    int n; const char *text; const struct item *it = brw_items(&n, &text); char t[40];
    const brw_order *o = brw_order_now(); const int trk = brw_v.lvl == L_TRK && n, up = brw_v.cat == C_UP && brw_v.lvl == L_TRK, q = brw_up_count();
    g_bare = !n;
    open_(A_FIND, "LIST MENU");
    if (brw_sky()) {                             /* the map: first what is nearest there, which songs it shows */
        struct gal_into g; if (xrr_gal_group(&g)) { snprintf(t, sizeof t, "%.39s", g.name); row(A_INTO, 0, !g.id ? "Only this stick" : g.folder ? "Only this folder" : "Only this playlist", t, 0, 0); }
        if (brw_sky_above(t, sizeof t)) row(A_UP, 0, "One level up", t, 0, 0);
        row(A_LOOK, 0, "Look", xrr_gal_look_says(), 0, 0);
        row(A_KNOB, 0, "Knob", xrr_gal_updown() ? "up and down" : "left and right", 0, 0);
        if (brw_sky_lists(t, sizeof t)) row(A_LISTS, 0, "Choose lists", t, 1, 0);
    }
    if (trk && o) { snprintf(t, sizeof t, "%s", brw_by_name[o->by]); row(A_SORT, 0, "Sort by", t, 1, 0); }
    row(A_FIND, 0, "Search", "by letters", 1, 0);
    if (n > BRW_ROWS && brw_v.lvl >= L_LIST) row(A_JUMP, 0, "Jump", "or HOLD PUSH", 1, 0);
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l; const int ti = trk ? brw_song(&l) : -1;
    pthread_mutex_unlock(&g_lib_mx);
    if (ti >= 0) { snprintf(t, sizeof t, "%.30s", text + it[brw_v.cur].name); row(A_LIKE, 0, "More like it", t, 1, 0); }
    if (trk && o) { char w[64]; brw_only_words(w, sizeof w); if (w[0]) { snprintf(t, sizeof t, "%.39s", w); row(A_ONLY, 0, o->only[0] ? "Show again" : "Fewer songs", t, 0, 0); } }
    if (brw_mix_for()) { snprintf(t, sizeof t, "deck %d", brw_mix_for()); row(A_MIX, 0, "Matches for", t, 0, 0); }
    if (trk) row(A_INFO, 0, "Cover and details", "or INFO", 0, brw_info_shown());
    if (trk && !up) {
        const int room = UP_MAX - q;
        if (room <= 0) snprintf(t, sizeof t, "full");
        else snprintf(t, sizeof t, n > room ? "the first %d" : n == 1 ? "%d song" : "%d songs", n > room ? room : n);
        row(A_ADD, 0, "Whole list to Up Next", t, 0, 0);
    }
    if (q > 0) { snprintf(t, sizeof t, "%d song%s", q, q == 1 ? "" : "s"); row(A_CLEAR, 0, "Clear Up Next", t, 0, 0); }
    row(A_STOCK, 0, "Stock list", "Tag List, Hot Cue Bank", 1, 0);
    /* The rows so far are test11's, each as many turns down as there. A newer row goes below them (host_mine_test.c, O1), first those that no button has */
    int on;
    brw_my_menu(trk, my_row);
    if (ti >= 0 && xrr_listen_start && xrr_listen_here && xrr_listen_here(0)) row(A_LISTEN, 0, "Preview", "or HOLD CUE/LOOP CALL >", 0, 0);
    if (brw_home_can_mark(&on)) row(A_FAV, 0, "Favourite", on ? "remove from the opening page" : "add to the opening page", 0, on);
    brw_tag_menu(trk, tag_row);
    if (brw_v.cat != C_FIND && (brw_v.lvl == L_TRK ? brw_v.cat != C_TRACK && n : brw_v.lvl == L_LIST && brw_v.cat == C_PLAYLIST && brw_v.nfold)) row(A_HERE, 0, "Search in this list", "or HOLD BROWSE", 1, 0);
    if (brw_chips_row()) row(A_CHIPS, 0, "Filters", brw_galaxy() ? "or HOLD TRACK MARK" : "or TRACK MARK", 0, brw_v.chips != 0);
    if (xrr_brw_main) row(A_MAIN, 0, "Main menu", "or HOLD MENU", 1, 0);
    if (brw_galaxy()) row(A_SKY, 0, brw_sky() ? "Back to the list" : brw_cat_name(C_GAL), "or TRACK MARK", 0, 0);
    if (brw_sky()) { row(A_GROUP, 0, xrr_gal_rows && xrr_gal_rows() ? "Arrange by" : "Groups", xrr_gal_says(0), 0, 0); row(A_COLOUR, 0, "Colour", xrr_gal_says(1), 0, 0); }
}
void brw_menu_go(void)
{
    if (g_kind == PAN_MENU) { brw_more_off(); return; }
    brw_find_rest();
    menu_top();
    g_kind = PAN_MENU; news();
}
/* the player's own list, for what ours cannot do; 0 = not from here */
static void stock(void)
{
    const int can = rrp_stock_can_open(RRP_OPEN_LIST);
    if (can < 0 || !xrr_brw_leave || (can && rrp_stock_open(RRP_OPEN_LIST))) { brw_say(M_FAIL, "NOT FROM THIS SCREEN. USE TAG LIST"); return; }
    xrr_log("BRW_STOCK the player's own list was asked for (%s)", can ? "its key" : "it is there");
    xrr_brw_leave("the stock list");
}
void brw_stock_go(void) { stock(); }
static void go_place(int k)
{
    const struct dest to = g_to[k]; const struct brw_group *g = NULL; const struct lib *l;
    uint32_t id = 0, ctx = 0; int kind = 0; char name[64] = "";
    pthread_mutex_lock(&g_lib_mx);
    const int ti = brw_song(&l);
    if (ti >= 0) {
        id = l->t[ti].id; kind = l->kind;
        if (to.cat == C_ARTIST) {
            for (uint32_t a = 0; a < l->na && !name[0]; a++) for (uint32_t i = 0; i < l->art[a].cnt; i++) if (l->art_trk[l->art[a].first + i] == (uint32_t)ti) {
                ctx = l->art[a].gid; const char *u = l->pool + l->art[a].name; brw_font_text(name, sizeof name, u, strlen(u)); break;
            }
        } else if ((g = brw_group_find(l, to.cat, to.v, NULL))) { ctx = g->v; brw_group_name(l, to.cat, g, name, sizeof name); }
    }
    pthread_mutex_unlock(&g_lib_mx);
    if (!name[0]) return;
    brw_trip();
    brw_v.src = kind; brw_v.cat = to.cat; brw_v.nfold = 0; brw_v.ctx = ctx; brw_v.lvl = L_TRK; brw_v.top = 0; brw_v.chips = 0;
    snprintf(brw_v.ctxname, sizeof brw_v.ctxname, "%s", name);
    brw_trip_to();
    brw_make(1, id);
}
/* BEST MATCHES for the song under the cursor */
static void go_fits(void)
{
    const struct lib *l; uint32_t id = 0; int kind = 0;
    pthread_mutex_lock(&g_lib_mx);
    const int ti = brw_song(&l);
    if (ti >= 0) { id = l->t[ti].id; kind = l->kind; }
    pthread_mutex_unlock(&g_lib_mx);
    if (!id) return;
    brw_trip();
    brw_v.src = kind; brw_v.cat = C_MIX; brw_v.nfold = 0; brw_v.ctx = id; brw_v.lvl = L_TRK; brw_v.top = 0; brw_v.chips = 0;
    brw_trip_to();
    brw_mix_open(kind, id);
    brw_make(0, 0);
}
static void take(void)
{
    if (g_level == A_LISTS) { brw_sky_lists_push(g_cur); news(); return; }     /* it stays open, and the map follows */
    const int what = M[g_cur].what, arg = M[g_cur].arg;
    if (what == A_LISTS) { open_(A_LISTS, "CHOOSE LISTS"); if (!(g_n = brw_sky_lists_open())) brw_more_off(); news(); return; }
    if (what == A_SORT || what == A_LIKE || what == A_TAGSURE || what == A_MYOPEN) {
        if (what == A_MYOPEN) { if (g_level == A_FIND) g_my = arg; menu_my(arg); }
        else if (what == A_SORT) menu_sort(); else if (what == A_LIKE) menu_like(); else menu_sure();
        if (!g_n) brw_more_off();                /* the list has changed under it: there is nothing to choose */
        news(); return;
    }
    brw_more_off();
    if (what == A_FIND) brw_find_go();
    else if (what == A_LISTEN) { if (!xrr_listen_start()) brw_say(M_WAIT, "NO PREVIEW NOW"); }
    else if (what == A_FAV) brw_home_mark();
    else if (what == A_HERE) brw_find_here();
    else if (what == A_SKY) brw_sky_go();
    else if (what == A_INTO) brw_sky_into();
    else if (what == A_UP) brw_sky_up();
    else if (what == A_LOOK) { xrr_gal_look(); brw_dirty(); }
    else if (what == A_KNOB) { xrr_cfg_set("galaxy_knob", xrr_gal_updown() ? "left and right" : "up and down"); brw_dirty(); }
    else if (what == A_GROUP || what == A_COLOUR) { xrr_gal_next(what == A_COLOUR); brw_dirty(); }
    else if (what == A_CHIPS) { brw_chips_rest(); brw_chips_go(); }
    else if (what == A_JUMP) brw_jump_go();
    else if (what == A_ORDER) brw_order_by(brw_step[arg].by, brw_step[arg].down);
    else if (what == A_PLACE) go_place(arg);
    else if (what == A_FITS) go_fits();
    else if (what == A_INFO) { brw_info_next(); brw_dirty(); }
    else if (what == A_ONLY) xrr_brw_only();
    else if (what == A_MIX) brw_mix_turn();
    else if (what == A_ADD) brw_queue_list();
    else if (what == A_CLEAR) brw_queue_none();
    else if (what == A_STOCK) stock();
    else if (what == A_MAIN) xrr_brw_main();
    else if (what == A_TAG) brw_tag_take(arg);
    else if (what == A_MY) brw_my_take(arg);
}

/* ------------------------------- a name, written ---------------------------- */
static struct { struct ui_write w; char title[48]; const char *(*done)(const char *); } W;
void brw_write_go(const char *title, const char *t, const char *(*done)(const char *name))
{
    snprintf(W.title, sizeof W.title, "%s", title); W.done = done;
    ui_write_start(&W.w, t);
    g_kind = PAN_WRITE; news();
}
int brw_write_jump(int d)
{
    if (g_kind != PAN_WRITE) return 0;
    if (d && ui_write_jump(&W.w, d)) news();
    return 1;
}
static void write_push(void)
{
    if (ui_write_push(&W.w) > 0) {
        const char *name = ui_write_name(&W.w), *bad = name[0] ? W.done(name) : "ENTER AT LEAST ONE LETTER";
        if (bad) brw_say(M_WAIT, bad); else brw_more_off();
    }
    news();
}

/* ---------------------------------- keys ----------------------------------- */
int brw_more_turn(int d)
{
    if (!g_kind || !d) return g_kind != 0;
    if (g_kind == PAN_WRITE) { if (ui_write_turn(&W.w, d > 0 ? 1 : -1, d >= 10 || d <= -10)) news(); return 1; }
    if (g_kind == PAN_JUMP) { jump(d); return 1; }
    int c = g_cur + (d > 0 ? 1 : -1) * (d >= 10 || d <= -10 ? 2 : 1);
    c = c < 0 ? 0 : c >= g_n ? g_n - 1 : c;
    if (c != g_cur) { g_cur = c; news(); }
    return 1;
}
int brw_more_push(void)
{
    if (!g_kind) return 0;
    if (g_kind == PAN_WRITE) write_push(); else if (g_kind == PAN_JUMP || !g_n) brw_more_off(); else take();
    return 1;
}
int brw_more_back(void)
{
    if (!g_kind) return 0;
    if (g_kind == PAN_WRITE) { if (!ui_write_back(&W.w)) { g_kind = PAN_MENU; menu_my(g_names); g_cur = 0; if (!g_n) brw_more_off(); } news(); return 1; }
    if (g_kind == PAN_MENU && g_level != A_FIND) {
        const int was = g_level, up = was == A_MYOPEN ? brw_my_up() : -1;
        if (up >= 0) { menu_my(up); g_cur = 0; news(); return 1; }
        menu_top();
        for (int i = 0; i < g_n; i++) if (M[i].what == was && (was != A_MYOPEN || M[i].arg == g_my)) g_cur = i;
        news();
    } else brw_more_off();
    return 1;
}

/* the library was read again: what is offered by numbers of the old one goes, the sign says what is there now */
void brw_more_reload(void)
{
    if (g_kind == PAN_WRITE || (g_kind == PAN_MENU && g_level != A_FIND)) brw_more_off();
    else if (g_kind == PAN_MENU) {               /* the first one: made again, the cursor on the same row */
        const int was = g_n ? M[g_cur].what : -1, arg = g_n ? M[g_cur].arg : 0;      /* both: the rows of the playlists and of the TAG LIST are one kind each */
        menu_top();
        for (int i = 0; i < g_n; i++) if (M[i].what == was && M[i].arg == arg) g_cur = i;
        news();
    }
    else if (g_kind == PAN_JUMP) jump(0);
}

const brw_panel *brw_pan(void)
{
    if (g_kind) {
        P.kind = g_kind;
        if (g_kind == PAN_JUMP) return &P;
        if (g_kind == PAN_WRITE) { P.title = W.title; P.write = &W.w; P.n = 0; return &P; }
        if (g_cur < g_top) g_top = g_cur;
        if (g_cur >= g_top + PAN_ROWS - 1) g_top = g_cur - (PAN_ROWS - 2);
        if (g_top > g_n - (PAN_ROWS - 1)) g_top = g_n - (PAN_ROWS - 1);
        if (g_top < 0) g_top = 0;
        P.title = g_title; P.sub = g_level != A_FIND; P.beat = on_sort(); P.n = g_n; P.cur = g_cur; P.top = g_top;
        for (int r = 0; r < PAN_ROWS - 1 && g_top + r < g_n; r++) {
            if (g_level == A_LISTS) { brw_sky_lists_row(g_top + r, P.row[r].text, P.row[r].val, &P.row[r].on); P.row[r].more = 0; continue; }
            snprintf(P.row[r].text, sizeof P.row[0].text, "%s", M[g_top + r].text); snprintf(P.row[r].val, sizeof P.row[0].val, "%s", M[g_top + r].val);
            P.row[r].more = M[g_top + r].more; P.row[r].on = M[g_top + r].on;
        }
        return &P;
    }
    if (!brw_find_types()) return NULL;
    brw_find_pan(&P);
    return &P;
}

/* ------------------------------ the key that fits ----------------------------- */
static struct { int key; long at; } g_plays = { -1, 0 };         /* of the song others are judged against, -1 = not known */
static int deck_key(int d, int *plays)
{
    struct rrp_transport tr; uint32_t seen; char t[8];
    if (rrp_deck_transport(d, &tr, &seen)) return -1;
    *plays = tr.playing;
    return xrr_keys_deck(d, t, sizeof t) ? -1 : xrr_keys_index(t);
}
unsigned brw_fits(const struct item *it, int n)
{
    unsigned out = 0;
    if (g_plays.key < 0) return 0;
    for (int r = 0; r < n && r < BRW_ROWS; r++) {
        const int k = it[r].type == I_TRACK ? xrr_keys_index(it[r].keyt) : -1, rel = k < 0 ? -1 : mix_relation(g_plays.key, k, 0);
        if (rel >= 0 && rel <= MIX_DOWN) out |= 1u << r | (rel == MIX_SAME ? 1u << (r + 8) : 0);
    }
    return out;
}

/* BEAT < and >: the order before or after the one in force, of those this list can have; round at the ends. The menu stays open */
static void beats(int d)
{
    const brw_order *o = brw_order_now(); const int in = g_level == A_SORT; int i = 0;
    if (!o || !d || !on_sort()) return;
    while (i < BRW_STEPS && (brw_step[i].by != o->by || brw_step[i].down != o->down)) i++;
    if (i == BRW_STEPS) return;
    for (int n = d > 0 ? d : -d; n > 0; n--) do i = (i + (d > 0 ? 1 : BRW_STEPS - 1)) % BRW_STEPS; while (!(o->can >> brw_step[i].by & 1));
    brw_order_by(brw_step[i].by, brw_step[i].down);
    if (in) menu_sort(); else menu_top();        /* Sort by is its first row */
    g_kind = PAN_MENU; news();
}
int brw_more_tick(long now)
{
    const unsigned w = brw_keys_take(now);
    const int sky = brw_sky(), n = brw_keys_beats();
    if (sky && !on_sort()) { if (n) { brw_more_off(); brw_sky_best(n); } } else beats(n);
    brw_keys_beat(sky || on_sort());
    const int rows = sky && xrr_gal_rows && xrr_gal_rows();
    if (w & BK_TOP && rows && brw_sky_wider()) { brw_more_off(); brw_sky_widest(); }
    else if (w & BK_TOP) { brw_more_off(); if (sky && xrr_gal_near(-9)) brw_dirty(); else if (!sky || !brw_sky_up()) { if (sky) brw_say(M_HINT, ""); brw_first(0); } }
    if (w & (BK_USB1 | BK_USB2)) { brw_more_off(); brw_first(w & BK_USB1 ? 2 : 3); }
    if (w & BK_FIND) brw_find_go();
    if (w & BK_HERE) brw_find_here();
    if (w & BK_MARKED) { brw_more_off(); if (sky) { xrr_gal_next(0); brw_dirty(); } else brw_chips_go(); }
    else if (w & BK_MARK) { brw_more_off(); if (brw_galaxy()) brw_sky_go(); else brw_chips_go(); }
    if (w & BK_TAB) brw_sky_tab(0);
    if (w & BK_TAB2 && brw_sky_tab(1) && brw_tag_on()) brw_tag_list_key();                 /* held on: UP NEXT */
    if (w & BK_MENU && !brw_sky_tab(3)) brw_menu_go();
    if (w & BK_MAIN && xrr_brw_main) { brw_more_off(); xrr_brw_main(); }
    if (w & BK_JUMP && rows) { brw_more_off(); if (!(w & BK_AGAIN)) brw_sky_closer(); }
    else if (w & BK_JUMP && sky) { brw_more_off(); if (xrr_gal_near(1)) brw_dirty(); else { struct gal_into g; if (!(w & BK_AGAIN) && xrr_gal_group(&g) == 2) brw_sky_into(); } }        /* as near as it gets, and pressed once more */
    else if (w & BK_JUMP) { if (g_kind != PAN_JUMP) { brw_more_off(); brw_jump_go(); } else brw_more_off(); }
    if (g_kind == PAN_JUMP && now - g_jump_at > JUMP_MS) brw_more_off();
    if (g_kind == PAN_MENU && g_level == A_FIND && g_bare) { int n; const char *t; brw_items(&n, &t); if (n) brw_more_reload(); }      /* its songs are here now, and so are their rows */
    brw_find_tick(now);
    if (now - g_plays.at < 500) return 0;
    g_plays.at = now;
    int p[2] = { 0, 0 }, k[DECKS_MOST] = { deck_key(0, &p[0]), deck_key(1, &p[1]) }, first = -1, same = 1; const int was = g_plays.key; unsigned play = 0; struct xdeck x;
    for (int d = 0; d < decks_now(); d++) {
        if (d < 2) { if (!p[d]) continue; }
        else if (!xdeck_now(d, &x) || !x.playing || (x.level <= 8 && (p[0] || p[1]))) continue;          /* only in the headphones: it is what is being tried against the others */
        else k[d] = xrr_keys_index(x.key);
        play |= 1u << d; if (first < 0) first = d; same &= k[d] == k[first];
    }
    g_plays.key = !play ? -1 : same ? k[first] : k[brw_mix_newest(play)];
    return was != g_plays.key;
}
