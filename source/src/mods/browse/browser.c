/* browser.c -- ExtendRR: the MODS browser (d18, read only).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * An XZ-style "modern" library browser on the RR's own screen, drawn by the
 * menu module on fb1 (800 x 310 from the top-left corner, opaque, so the deck
 * strip below stays visible). Opened with BROWSE when the MODS menu's
 * "Browser" is set to MODS. Everything here runs on the menu thread.
 *
 * Levels: source (USB1 / USB2) -> category (TRACK, PLAYLIST, ARTIST, BEST MATCHES) ->
 * list (playlist folders and playlists, or artists) -> tracks. BEST MATCHES goes straight to
 * tracks: those that go with what plays, best first (browser_mixes.c, best.c). HISTORY has THIS SESSION: the
 * songs played since power on, of both sticks, the newest first (browser_history.c), and below it the lists
 * the player keeps on this stick, the newest first, each in the order it was played. Without those: straight
 * into THIS SESSION.
 * A song list goes by any column, and by stars, genre and the day a song was added (SHIFT + turn, browser_sort.c),
 * and shows only the songs like the one under the cursor (SHIFT + push): here, then on the whole stick, then all
 * again. The order is for every such list until power off; BEST MATCHES has one of its own
 * and opens with the best first, HISTORY and UP NEXT keep theirs.
 * The opening page has more above the sticks (browser_home.c), the favourites first. Beside the sticks: UP NEXT, the songs to play next (upnext.c), of both. SHIFT + TAG TRACK on a song puts it
 * there, and once more takes it out; every list marks it, and the one that goes in next says NEXT. There SHIFT + turn moves the song under the
 * cursor, as in TAG LIST and MY PLAYLISTS. In all three "Move this song" in the LIST MENU picks it up: the knob moves it, PUSH sets it down and
 * BACK leaves it where it was. PUSH alone loads, as in every list.
 * Columns: TITLE | ARTIST | BPM | KEY | TIME, and "1" / "2" in front of a
 * track that is on deck 1 / 2. ARTIST and TIME can show something else (cols_now).
 *
 * Data: the library snapshots made by browse.c (browse_int.h). The current
 * list is copied out under g_lib_mx (titles turned into the font's Latin-1,
 * letters.c), so drawing and loading need no lock. When a
 * library is re-read (the player rewrites export.pdb after each load) the list
 * is built again and the cursor stays on the same item by id (of a song that is there twice: the nearest);
 * if the playlist, artist or HISTORY list is gone, the view steps up a level.
 *
 * How it looks: browser_original.c, browser_professional.c (brw_look.h).
 *
 * INFO shows the row under the cursor beside the list: browser_info.c.
 *
 * Loading: LOAD 1 / 2 on a track loads it through the player's own
 * load-by-id path (platform/decks.c rrp_load_id, proven in d17), as does PUSH, PUSH as in the player's own list: the
 * first one opens a box with the two decks. So the player's own
 * checks (playing deck, LOAD LOCK) still apply and show their stock message. A deck that is loading takes it when it has
 * finished: the press is kept (platform/load_hand.h), and is over with BACK.
 */
#include "browser_in.h"
#include "chips.h"
#include "deckfoot.h"
#include "home.h"
#include "kept.h"
#include "mine.h"
#include "../galaxy/galaxy.h"
#include "browser_peek.h"
#include "../../ask/menu.h"
#include "../../ask/listen.h"
#include "../deckc/deckc.h"
#include "browser_own.h"

XRR_MAY_LACK(rrp_media_state);       /* ../../platform/media.h; not in every host test */
XRR_MAY_LACK(xrr_listen_start);
XRR_MAY_LACK(xrr_listen_here);
XRR_MAY_LACK(xrr_listen_turn);
XRR_MAY_LACK(xrr_listen_tick);
XRR_MAY_LACK(xrr_listen_mark);       /* ask/listen.h */
XRR_MAY_LACK(xrr_deckc_list_load);       /* ../deckc/dc_keys.c */

const char *const brl_cat[] = { "TRACK", "PLAYLIST", "ARTIST", "BEST MATCHES", "HISTORY", "SEARCH", "GENRE", "KEY", "BPM", "ALBUM", "LABEL", "YEAR", "RATING", "COLOR", "DATE ADDED", "SONGS WITH STEMS", [C_MY] = "MY PLAYLISTS", [C_UP] = "UP NEXT", [C_TAG] = "TAG LIST", [C_GAL] = "SONG MAP" };
int brl_stick_state(int kind) { return rrp_media_state ? rrp_media_state(kind) : 0; }








const char *brw_cat_name(int cat) { return brl_cat[cat]; }
struct brw_place brw_v;
struct item *brl_it; uint32_t brl_nit, brl_itcap;
char *brl_sp; size_t brl_spu, brl_spc;
unsigned brl_seen_gen; int brl_seen_keys = -1;
char brl_msg[48]; static long g_msg_ms; int brl_msg_k;
static uint32_t g_mark[DECKS_MOST]; static int g_mark_kind[DECKS_MOST];   /* each deck: id loaded (kind 0 = none) */
long brl_mark_ms;
int brl_dirty;
unsigned brl_list_nr, brl_say_nr;           /* count up when the list / the message changes (the drawing compares them) */
int brl_load;                       /* look.h, brw_now.load */
int brl_goes, brl_closes; uint32_t brl_close_id;    /* SHIFT: the load that comes closes the list; deck + 1 and song of that load */
int brl_keeps;                      /* a bit for each deck: its last LOAD was kept, and nobody has heard yet what came of it */
int brl_sticks[2];                  /* rrp_media_state, as the list of sticks shows it */
int brl_pro;                        /* the look has a box for it, and shows the order in its headings */
brw_order brl_order;                      /* of the list in view, if it has one of ours */
struct brl_sort brl_sort;
void brl_scroll(void)
{
    if (V.cur < V.top) V.top = V.cur;
    if (V.cur >= V.top + ROWS) V.top = V.cur - ROWS + 1;
    if (V.lvl == L_SRC && V.cur >= (int)brl_nit - ROWS) V.top = (int)brl_nit - ROWS;          /* the sticks, TAG LIST and UP NEXT stay in view */
    if (V.top > (int)brl_nit - ROWS) V.top = (int)brl_nit - ROWS;
    if (V.top < 0) V.top = 0;
}
void brl_say(int kind, const char *fmt, int a)
{
    snprintf(brl_msg, sizeof brl_msg, fmt, a);
    g_msg_ms = xrr_now_ms(); brl_msg_k = kind; brl_say_nr++; brl_dirty = 1;
}
void brl_say_name(int kind, const char *fmt, const char *name) { brl_say(kind, "", 0); snprintf(brl_msg, sizeof brl_msg, fmt, name); }
void brl_msg_off(void) { if (brl_msg[0]) { brl_msg[0] = 0; brl_say_nr++; brl_dirty = 1; } }
uint32_t brl_cur_key(int *ok) { *ok = V.cur < (int)brl_nit; return !*ok ? 0 : BOTH ? brl_plays[V.cur].nr : brl_it[V.cur].key; }
unsigned brl_up_below(void) { return V.cur + 1 < (int)brl_nit ? brl_plays[V.cur + 1].nr : 0; }       /* UP NEXT: the next song's, 0 = the last one is under the cursor */
/* GALAXY: another song is chosen there. No log line and no search for the cursor: the knob may be spinning */
static void sky_song(void)
{
    brl_nit = 0; brl_spu = 0; brl_list_nr++; brl_load = 0; V.cur = V.top = 0; brl_dirty = 1;
    pthread_mutex_lock(&g_lib_mx);
    int src; const uint32_t id = brw_sky_song(&src); const struct lib *l = id ? brw_lib_of(src) : NULL; const int ti = l ? brw_lib_find(l, id) : -1;
    if (ti >= 0) { V.src = src; brl_add_track(l, (uint32_t)ti); }
    pthread_mutex_unlock(&g_lib_mx);
}
int brw_galaxy(void) { return xrr_gal_there && xrr_gal_there(); }
int brw_sky(void) { return SKY && xrr_gal_tick; }
int xrr_brw_whole(void) { return brw_sky(); }
void brw_sky_best(int d) { if (xrr_gal_best(d)) sky_song(); brl_dirty = 1; }
static int sky_bare(void) { return brw_sky() && xrr_gal_rows && xrr_gal_rows() && !brl_load && !brw_pan() && !brw_info_shown(); }       /* nothing lies over the rows */
int brw_sky_tabs(void) { const int lit = sky_bare() ? xrr_gal_lit() : -2; return lit == -2 ? 0 : (lit != 0) * 2 + (lit != 1) * 4; }
int brw_sky_tab(int k) { if (!sky_bare() || !xrr_gal_tab(k)) return 0; brl_dirty = 1; return 1; }
int brl_load_decks(void) { return !xrr_deckc_list_load ? 2 : xrr_deckc_offers ? xrr_deckc_offers() : decks_now(); }      /* PUSH on a song: so many decks are in the box */
/* its first line: PREVIEW. The box begins there only while both decks play and Deck 3 or 4 was not used yet: browser_press.c */
int brl_load_hear(void) { return xrr_listen_start && xrr_listen_here && xrr_listen_here(0); }
/* 3 decks: LOAD DECK 4 stands there in grey, and PUSH says how to get it */
int brl_load_off(void) { return brl_load_decks() == 3 && xrr_deckc_four_why && xrr_deckc_four_why(); }
static unsigned load_air(void) { return brl_load && brw_foot_air ? brw_foot_air() : 0; }          /* the box says which decks the room hears */
int brl_load_other(void) { return !brw_sky() && MIXES && brw_mix_head()->other ? brl_load_decks() + brl_load_off() + 1 : 0; }      /* and its last line in BEST MATCHES */
/* the queue changed, or again: it is shown as it is; a song that is being moved stays under the cursor and above the same one */
int brl_up_news(int again)
{
    unsigned below = brl_moving ? brl_up_below() : 0;
    if (!brw_up_news(again)) return 0;
    if (brl_moving) {
        int me = brw_up_find(brl_moving), at = below ? brw_up_find(below) : UP_MAX;
        if (me < 0) { brl_moving = 0; brl_msg[0] = 0; brl_say_nr++; }
        else brw_up_offer(brl_moving, at < 0 ? V.cur : at - (me < at));
    }
    if (UP || V.lvl == L_SRC) { int ok; uint32_t want = brl_cur_key(&ok); brl_rebuild(ok, want); brl_scroll(); }
    return brl_dirty = 1;                          /* the marks */
}

/* ---------------------------- order and filter ---------------------------- */
/* is the list in view one of ours to put in order? Else says why not */
static int may_order(const char *own)
{
    brl_load = 0;
    if (V.lvl != L_TRK) brl_say(M_HINT, "OPEN A SONG LIST FIRST", 0);
    else if (brl_order.can) return brl_nit != 0;
    else brl_say(M_HINT, own, 0);
    return 0;
}
/* the list again, in the new order: the cursor stays on its song, and the song in its row of the screen */
static void reorder(void)
{
    int ok, row = V.cur - V.top; uint32_t want = brl_cur_key(&ok), at = ok ? brl_it[V.cur].cnt : 0;
    const long t = xrr_now_ms();
    if (brl_msg_k != M_FAIL) brl_msg_off();            /* what it said to do is done */
    if (!brl_sort.only.by && at == BRW_ELSEWHERE) { want = brl_sort.like; at = brl_sort.at; }     /* not in this list: back to the song it began with */
    if (!brl_shuffle()) brl_rebuild(ok, want);
    for (int i = 0; i < (int)brl_nit; i++) if (brl_it[i].key == want && brl_it[i].cnt == at) { V.cur = i; break; }
    V.top = V.cur - row; brl_scroll();
    if (!brl_pro) brl_say_name(M_HINT, brl_order.only[0] ? "%s" : brl_order.down ? "BY %s, DOWN" : "BY %s", brl_order.only[0] ? brl_order.only : brw_by_name[brl_order.by]);      /* no headings there that show it */
    xrr_log("BRW_ORDER %s%s, filter %s: %u items in %ld ms", brw_by_name[brl_order.by], brl_order.down ? " down" : "", brl_order.only[0] ? brw_by_name[brl_sort.only.by] : "off", brl_nit, xrr_now_ms() - t);
}
unsigned brw_list_nr(void) { return brl_list_nr; }
int brl_only_on(void) { return brl_order.can && brl_order.only[0]; }
void brl_only_off(void) { brl_sort.only.by = 0; V.chips = 0; reorder(); }       /* one press: all songs */
void brw_chips_news(void)
{
    int ok; const uint32_t was = brl_cur_key(&ok);
    if (brl_sort.only.all) brl_sort.only.by = 0;
    brl_load = 0; reorder();
    if (!ok || brl_cur_key(&ok) != was) V.cur = V.top = 0;
    brl_dirty = 1;
}

/* SHIFT + turn in UP NEXT: so many places on, at once. With one in the hand the knob moves that one, as without SHIFT */
static void up_step(int d)
{
    if (brl_moving) { xrr_brw_turn(d); return; }
    int to = V.cur + d;
    if (to < 0) to = 0;
    if (to >= (int)brl_nit) to = (int)brl_nit - 1;
    if (!ON_SONG || to == V.cur) return;
    const unsigned nr = brl_plays[V.cur].nr, before = to < V.cur ? brl_plays[to].nr : to + 1 < (int)brl_nit ? brl_plays[to + 1].nr : 0;
    if (brw_up_move(nr, before)) brl_up_news(1);             /* else one of the two is gone just now: the next tick shows it */
}
void xrr_brw_sort(int d)
{
    if (brw_write_jump(d)) return;
    if (brw_sky()) { if (brl_load || brw_pan()) xrr_brw_turn(d); else if (xrr_gal_turn(d, 1)) sky_song(); brl_dirty = 1; return; }
    if (TAGS) { brw_tag_step(d); return; }
    if (MY) { brw_my_step_song(d); return; }
    if (UP) { up_step(d); return; }
    if (!d || !may_order("CANNOT SORT THIS LIST")) return;
    int i = 0;
    while (brw_step[i].by != brl_order.by || brw_step[i].down != brl_order.down) i++;
    do i += d > 0 ? 1 : -1; while (i >= 0 && i < BRW_STEPS && !(brl_order.can >> brw_step[i].by & 1));
    if (i < 0 || i >= BRW_STEPS) return;
    brl_sort.step[V.cat == C_MIX] = brw_step[i].by == brl_sort.own ? 0 : i;    /* the list's own: then every list comes as it is */
    brl_sort.only.by = 0;
    reorder();
}

#define LOAD_GO "load and close"         /* SHIFT + push on a song */
/* what "only songs like this" of the LIST MENU does now, in words; "" = nothing */
static void only_says(char *o, size_t cap)
{
    char w[40]; o[0] = 0;
    if (!brl_order.can || !ON_SONG) return;
    if (brl_only_on()) { if (brl_sort.only.all || WHOLE) snprintf(o, cap, "all songs"); else snprintf(o, cap, "the same on USB%d", V.src - 1); return; }
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = g_lib_gen == brl_seen_gen ? brw_lib_of(V.src) : NULL;
    int ti = l ? brw_lib_find(l, brl_it[V.cur].key) : -1; struct brw_only q;
    if (ti >= 0 && brw_only_like(l, (uint32_t)ti, brl_order.by, &q)) { brw_words(l, (uint32_t)ti, brl_order.by, w, sizeof w); snprintf(o, cap, "only %s", w); }
    pthread_mutex_unlock(&g_lib_mx);
}
void xrr_brw_only(void)
{
    if (!may_order("NO FILTER IN THIS LIST")) return;
    if (brl_only_on()) {
        if (brl_sort.only.all || WHOLE) { brl_sort.only.by = 0; reorder(); } else { brl_sort.only.all = 1; V.chips = 0; reorder(); }
        return;
    }
    if (brl_order.by == BY_LIST || brl_order.by == BY_TITLE || brl_order.by == BY_TIME) {        /* no filter for these: what this list has instead */
        const int key = brl_order.can >> BY_KEY & 1, bpm = brl_order.can >> BY_BPM & 1, art = brl_order.can >> BY_ARTIST & 1;
        brl_say(M_HINT, key && bpm ? "SORT BY KEY OR BPM FIRST" : key ? "SORT BY KEY FIRST" : bpm ? "SORT BY BPM FIRST" : art ? "SORT BY ARTIST FIRST" : "NO FILTER IN THIS LIST", 0);
        return;
    }
    char w[64]; only_says(w, sizeof w);
    if (!w[0] && brl_seen_gen != __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE)) return;        /* just read again: the next tick shows it */
    if (!w[0]) { brl_say_name(M_WAIT, "THIS SONG HAS NO %s", brl_order.by == BY_DATE ? "DATE" : brw_by_name[brl_order.by]); return; }
    brl_sort.only = (struct brw_only){ brl_order.by, 0, 0, 0 };
    brl_sort.like = brl_it[V.cur].key; brl_sort.at = brl_it[V.cur].cnt; brl_sort.src = V.src; brl_sort.cat = V.cat; brl_sort.ctx = V.ctx;
    reorder();
}
void xrr_brw_shift(int held)
{
    if (brl_order.shift == (held != 0)) return;
    brl_order.shift = held != 0; brl_dirty = 1;
}
int xrr_brw_shift_says(char turn[24], char push[24])
{
    snprintf(turn, 24, "%s", SKY ? xrr_gal_updown && xrr_gal_updown() ? "left, right" : "up, down" : (TAGS || MY || UP) && brl_nit > 1 ? "move the song" : V.lvl == L_TRK && brl_order.can && brl_nit ? "sort" : "");
    snprintf(push, 24, "%s", V.lvl == L_TRK && brl_nit ? LOAD_GO : "");
    return V.opened;
}
void brw_only_words(char *o, size_t cap)
{
    only_says(o, cap);
    if (!o[0] && V.lvl == L_TRK && brl_order.can && (brl_order.by == BY_LIST || brl_order.by == BY_TITLE || brl_order.by == BY_TIME)) snprintf(o, cap, "%s", brl_order.can >> BY_KEY & 1 ? "sort by key or BPM first" : "");
}

/* ------------------------------- side trips ------------------------------- */
/* from a list to the search, to a genre or to the songs that fit, from there on to the next, and back the same way: only from the very place it went to */
static struct trip { struct brw_place v, to; int ok; uint32_t key; } g_trip[6];
static int g_trips;
int brl_at_trip(void)                         /* we are where the last one went to */
{
    const struct brw_place *to = &g_trip[g_trips ? g_trips - 1 : 0].to;
    return g_trips && V.cat == to->cat && (V.cat == C_FIND || (V.lvl == to->lvl && (V.lvl < L_TRK || V.ctx == to->ctx) && V.nfold == to->nfold && (V.src == to->src || V.cat == C_GAL)));         /* a map may have both sticks */
}
/* or in a list below it: a favourite folder was opened from the page, and a list in it */
static int below_trip(void)
{
    const struct brw_place *to = &g_trip[g_trips ? g_trips - 1 : 0].to;
    return g_trips && to->lvl == L_LIST && to->nfold && V.cat == to->cat && V.src == to->src && V.lvl >= L_LIST && V.nfold >= to->nfold && V.fold[to->nfold - 1] == to->fold[to->nfold - 1];
}
void brw_trip(void)
{
    if (!brl_at_trip() && !below_trip()) g_trips = 0;            /* that way was left */
    if (g_trips == (int)(sizeof g_trip / sizeof *g_trip)) memmove(g_trip, g_trip + 1, (size_t)--g_trips * sizeof *g_trip);
    struct trip *t = &g_trip[g_trips++];
    t->key = brl_cur_key(&t->ok); t->v = t->to = V;
}
void brw_trip_to(void) { g_trip[g_trips - 1].to = V; }
void brw_trip_none(void) { g_trips = 0; }
int brw_trip_back(void)
{
    if (!g_trips) return 0;
    const int fits = MIXES && V.ctx;             /* Songs that fit: it took the place of what BEST MATCHES had */
    const struct trip *t = &g_trip[--g_trips];
    V = t->v; brl_moving = 0; brw_find_again();
    if (MIXES && (fits || V.ctx)) { brw_mix_open(V.src, V.ctx); V.top = 0; }
    brl_rebuild(t->ok, t->key); brl_scroll();
    return 1;
}

/* ------------------------- for the files beside it -------------------------- */
const struct item *brw_items(int *n, const char **text) { *n = (int)brl_nit; *text = brl_sp; return brl_it; }
void brw_make(int have_want, uint32_t want) { brl_rebuild(have_want, want); brl_scroll(); }
void brw_say(int kind, const char *t) { if (*t) brl_say_name(kind, "%s", t); else brl_msg_off(); }
void brw_dirty(void) { brl_dirty = 1; }
const brw_order *brw_order_now(void) { return V.lvl == L_TRK && brl_order.can ? &brl_order : NULL; }
int brw_song(const struct lib **l)
{
    if (!ON_SONG || (BOTH && brl_plays[V.cur].gone)) return -1;
    *l = g_lib_gen == brl_seen_gen ? brw_lib_of(BOTH ? brl_plays[V.cur].src : V.src) : NULL;
    return *l ? brw_lib_find(*l, brl_it[V.cur].key) : -1;
}
void brw_order_by(int by, int down)
{
    if (!may_order("CANNOT SORT THIS LIST")) return;
    int i = 0;
    while (i < BRW_STEPS && (brw_step[i].by != by || brw_step[i].down != down)) i++;
    if (i == BRW_STEPS || !(brl_order.can >> by & 1)) return;
    brl_sort.step[V.cat == C_MIX] = by == brl_sort.own ? 0 : i;
    brl_sort.only.by = 0;
    reorder();
}
static void to_top(int kind)                     /* kind 0: the sticks */
{
    brl_load = 0; brw_trip_none(); brl_was.by = 0;
    V.lvl = kind ? L_CAT : L_SRC; V.nfold = 0; V.ctx = 0; V.top = 0;
    const uint32_t want = kind ? 0 : (uint32_t)V.src;
    if (kind) V.src = kind;
    brl_rebuild(!kind, want); brl_scroll();
}
void brw_first(int kind)
{
    brl_stick_wait = 0;
    pthread_mutex_lock(&g_lib_mx);
    const int one = brw_lib_of(2) && !brw_lib_of(3) ? 2 : brw_lib_of(3) && !brw_lib_of(2) ? 3 : 0, there = !kind || brw_lib_of(kind);
    pthread_mutex_unlock(&g_lib_mx);
    if (there) { to_top(kind ? kind : one); return; }
    const int state = brl_stick_state(kind);
    if (state == RRP_STICK_LIBRARY || state == RRP_STICK_NONE) brl_stick_wait = kind;
    to_top(0);                                   /* LOADING SONGS, or the start page: a stick without a library has a row there, and only a PUSH on that is the player's list */
    if (brl_waits) return;
    for (int i = 0; i < (int)brl_nit; i++) if (brl_it[i].type == I_STOCK && brl_it[i].key == (uint32_t)kind) { V.cur = i; return; }
    if (state != RRP_STICK_LIBRARY) brl_say(M_WAIT, "NO STICK WITH SONGS IN USB%d", kind - 1);
}
static void stick_came(void)                     /* the tick, after a library was taken over */
{
    const int kind = brl_stick_wait;
    if (!kind) return;
    pthread_mutex_lock(&g_lib_mx); const int is = brw_lib_of(kind) != NULL; pthread_mutex_unlock(&g_lib_mx);
    if (is) { brw_first(kind); brl_msg[0] = 0; brl_say_nr++; xrr_log("BRW_STICK USB%d is read: its songs", kind - 1); }
}
void brw_queue_list(void)
{
    int put = 0, full = 0, was = 0;
    for (int i = 0; i < (int)brl_nit && !full; i++) {
        if (brl_it[i].type != I_TRACK || (BOTH && brl_plays[i].gone)) continue;
        const int r = brw_up_add(BOTH ? brl_plays[i].src : V.src, brl_it[i].key);
        put += r == UP_ADDED; full = r == UP_FULL; was += r == UP_REMOVED;
    }
    brl_up_news(0);
    char t[48];
    if (full && !put) { brl_say(M_WAIT, "UP NEXT IS FULL", 0); return; }
    snprintf(t, sizeof t, full ? "UP NEXT IS FULL: %d ADDED" : !put && was ? "ALL SONGS ARE ALREADY IN UP NEXT" : "%d ADDED TO UP NEXT", put);
    brl_say_name(full ? M_WAIT : M_DONE, "%s", t);
    if (put) brw_find_used();
}
void brw_queue_none(void)
{
    const int n = brw_up_clear();
    if (brl_moving) brl_moving = 0;
    brl_up_news(0);
    brl_say(M_HINT, "%d REMOVED FROM UP NEXT", n);
}

/* TRACK MARK: from a list to GALAXY and back. The song stays the chosen one, both ways */
static int cursor_to(int kind, uint32_t id)      /* 1 = it is in this list */
{
    for (int i = 0; V.lvl == L_TRK && i < (int)brl_nit; i++) {
        if (brl_it[i].type != I_TRACK || brl_it[i].key != id || (BOTH ? brl_plays[i].gone || brl_plays[i].src != kind : V.src != kind)) continue;
        V.cur = i; brl_scroll(); xrr_log("BRW_GALAXY back in the list, cur=%d '%s'", i, brl_sp + brl_it[i].name); return 1;
    }
    return 0;
}
void brw_sky_go(void)
{
    brl_load = 0; brl_dirty = 1;
    if (brl_moving) return;                          /* a song is in the hand: PUSH or BACK first */
    if (!brw_sky()) { if (!brw_sky_enter()) brl_say(M_WAIT, "NO STICK WITH SONGS", 0); return; }
    struct brw_place list = V; int kind; const uint32_t id = brw_sky_song(&kind); const int walked = xrr_gal_walked(), one = brw_sky_place(&list) && list.src == kind;
    if (brl_at_trip()) brw_trip_back(); else { V.lvl = L_SRC; V.top = 0; brl_rebuild(1, HOME_GAL); brl_scroll(); }
    if (!id || cursor_to(kind, id) || !walked) return;       /* nobody has chosen a song there: just back */
    brw_trip();                                  /* not in that list, or it was no list of songs: the playlist that was shown, or all songs of its stick, and BACK there leads to where it was */
    if (one) V = list; else { V.src = kind; V.cat = C_TRACK; V.nfold = 0; V.ctx = 0; }
    V.lvl = L_TRK; V.top = 0; V.chips = 0;
    brw_trip_to(); brl_rebuild(1, id);
    if (!cursor_to(kind, id)) { brl_sort.only.by = 0; brl_rebuild(1, id); brl_scroll(); }
}

void brl_was_back(void) { V = brl_was.v; brl_was.by = 0; brw_find_again(); brl_rebuild(brl_was.ok, brl_was.key); brl_scroll(); }

/* --------------------------------- API ------------------------------------ */
int xrr_brw_page(void)
{
    const int usb = V.lvl == L_SRC || V.cat >= C_N || BOTH ? 0 : V.src == 2 ? PL_USB1 : V.src == 3 ? PL_USB2 : 0;      /* the stick in the line at the top; a list of both sticks has none */
    const int info = brw_info_shown() && V.cur < (int)brl_nit && !brw_find_types();      /* as they are drawn: not without a row, nor under the letters of SEARCH */
    return (UP || TAGS ? PL_TAGLIST : PL_BROWSE | usb) | (info ? PL_INFO : 0);         /* they lie over the list: both light, as in stock */
}
void xrr_brw_stick(int kind) { brw_first(kind); }
static int only_one_loads(void)                  /* no songs yet, and one stick is being read: that one */
{
    pthread_mutex_lock(&g_lib_mx); const int any = brw_lib_of(2) || brw_lib_of(3); pthread_mutex_unlock(&g_lib_mx);
    const int a = brl_stick_state(2) == RRP_STICK_LIBRARY, b = brl_stick_state(3) == RRP_STICK_LIBRARY;
    return any || a == b ? 0 : a ? 2 : 3;
}
int brl_stay, brl_stemgo;                     /* stemgo: the Stems page opened the list for this one: BACK closes it */
void xrr_brw_stay(void) { brl_stay = 1; }
void xrr_brw_open(void)
{
    brl_stick_wait = 0;
    brl_load = 0;
    brl_goes = brl_closes = brl_stemgo = 0;
    if ((UP || TAGS) && brl_was.by && !brl_stay) brl_was_back();   /* closed there: BROWSE opens the list where it was */
    brl_stay = 0;
    brw_keys_fresh(); brw_chips_open(); brw_more_off(); brw_find_rest();       /* a search that was left half way: its songs */
    if (brw_sky()) {
        /* Reopening BROWSE after a set should show the whole library. TRACK MARK
         * within the list still opens a map of the selected folder or playlist. */
        brw_sky_widest();
        xrr_gal_open(NULL);
    }
    int ok; uint32_t k = brl_cur_key(&ok);
    if (!V.opened) { memset(&V, 0, sizeof V); V.opened = 1; V.lvl = L_SRC; ok = 0; }
    brw_hist_news(); brw_up_news(1); brw_tag_news(); brw_my_news(); brw_home_tick(); brl_moving = 0;
    if (MIXES && brw_mix_open(V.src, V.ctx)) { ok = 0; V.top = 0; brl_sort.step[1] = brl_sort.only.by = 0; }              /* for another track: from the top */
    brl_rebuild(ok, k);
    int s = 0;
    while (s < (int)brl_nit && (brl_it[s].type == I_HOME || brl_it[s].type == I_FAV)) s++;
    if (V.lvl == L_SRC && s < (int)brl_nit && brl_it[s].type == I_SRC && (s + 1 == (int)brl_nit || brl_it[s + 1].type != I_SRC)) { V.src = (int)brl_it[s].key; V.lvl = L_CAT; brl_rebuild(0, 0); }   /* one stick: straight in */
    brl_msg[0] = 0; brl_say_nr++; brl_mark_ms = 0;
    const int first = V.lvl == L_SRC ? only_one_loads() : 0;
    if (first) brw_first(first);
    { uint32_t x; rrp_load_result(0, &x); rrp_load_result(1, &x); }   /* d18c: results from before this open are stale */
    brw_info_taken();                    /* INFO presses from before this open are stale */
    brl_scroll();
    if (brw_sky()) brw_sky_news();       /* the sticks may be others by now */
    xrr_log("BRW_OPEN level %d, %u items, cursor %d", V.lvl, brl_nit, V.cur);
}

void xrr_brw_stems(void)
{
    int src = 0;
    pthread_mutex_lock(&g_lib_mx);
    for (int k = 0; k < 3 && !src; k++) { const struct lib *l = brw_lib_of(k ? k + 1 : V.src); if (l && l->nstem_trk) src = l->kind; }
    pthread_mutex_unlock(&g_lib_mx);
    if (!src) { brw_say(M_HINT, "NO SONGS WITH STEMS ON THE STICKS"); return; }
    if (V.lvl == L_TRK && V.cat == C_STEMS) { brl_stemgo = !brl_at_trip(); return; }              /* it stands there already */
    brw_home_stems(src); brl_stemgo = 1;
}

void xrr_brw_turn(int d)
{
    if (d && !brl_waits) brl_stick_wait = 0;
    if (!d || (xrr_listen_turn && xrr_listen_turn(d)) || brw_more_turn(d) || brw_find_turn(d) || (!brl_load && brw_chips_turn(d)) || !brl_nit) return;
    if (brl_load) {
        const int n = brl_load_other() ? brl_load_other() : brl_load_decks() + brl_load_off(), to = (brl_load == BRW_LOAD_HEAR ? 0 : brl_load) + d;
        brl_load = to < 1 ? brl_load_hear() ? BRW_LOAD_HEAR : 1 : to > n ? n : to; brl_dirty = 1; return;
    }
    if (brw_sky()) { if (xrr_gal_turn(d, 0)) sky_song(); brl_dirty = 1; return; }
    if (!strncmp(brl_msg, "THIS SONG", 9)) brl_msg_off();                      /* the next one is another song */
    if (brl_moving && !UP) { xrr_brw_sort(d); return; }                      /* TAG LIST, MY PLAYLISTS: it moves there and then, as with SHIFT */
    int c = V.cur + d;
    if (V.lvl == L_SRC) c = brw_home_wall(d, c);
    if (c < 0) c = 0;
    if (c >= (int)brl_nit) c = (int)brl_nit - 1;
    if (c == V.cur) return;
    if (brl_moving) { brw_up_offer(brl_moving, c); brl_rebuild(1, brl_moving); }
    V.cur = c; brl_scroll(); brl_dirty = 1;
}

/* BEST MATCHES for another track: the best one is on top again */
static void mix_new(void) { V.top = 0; brl_sort.step[1] = brl_sort.only.by = 0; brl_rebuild(0, 0); brl_scroll(); }
int brl_mix_other(void)
{
    if (brw_mix_other() < 0) return 0;
    mix_new();
    return 1;
}
int brw_mix_for(void) { return V.lvl == L_TRK && MIXES && brw_mix_head()->other ? brw_mix_head()->other : 0; }
int  brw_mix_turn(void) { return brl_mix_other(); }

int xrr_brw_tick(void)
{
    long now = xrr_now_ms();
    int k; xrr_keys_info(&k);
    if (brl_seen_gen != __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE) || k != brl_seen_keys) {
        int ok; uint32_t want = brl_cur_key(&ok);
        unsigned was = brl_seen_gen;
        brl_rebuild(ok, want); brl_scroll();
        if (brw_sky() && was != brl_seen_gen) brw_sky_news();
        brw_more_reload();
        if (was != brl_seen_gen) stick_came();
        if (was != brl_seen_gen) xrr_log("BRW_RELOAD library changed: level %d, %u items, cursor %d", V.lvl, brl_nit, V.cur);
    }
    if (V.lvl == L_SRC && UP_ROW && (brl_stick_state(2) != brl_sticks[0] || brl_stick_state(3) != brl_sticks[1])) { int ok; uint32_t want = brl_cur_key(&ok); brl_rebuild(ok, want); brl_scroll(); }
    if (brw_more_tick(now)) brl_dirty = 1;
    const int decks = brw_chips_tick(now), favs = brw_home_tick();
    if (decks | favs) { if (V.lvl == L_SRC || (favs && V.lvl == L_LIST)) { int ok; uint32_t want = brl_cur_key(&ok); brl_rebuild(ok, want); brl_scroll(); } brl_dirty = 1; }
    if (brw_sky()) { const int r = xrr_gal_tick(now, brw_chips_ref(), brl_load || brw_pan()); if (r == 2) sky_song(); brl_dirty |= r != 0; }
    if (brw_hist_news()) {
        int ok; uint32_t want = brl_cur_key(&ok);
        if (HIST || V.lvl == L_CAT || V.lvl == L_SRC || (V.lvl == L_LIST && V.cat == C_HIST)) { brl_rebuild(ok, want); brl_scroll(); }
        brl_dirty = 1;                             /* the marks */
    }
    if (brw_kept_tick(now) && (KEPT || V.lvl == L_SRC)) { int ok; uint32_t want = brl_cur_key(&ok); if (KEPT && !brw_kept_count()) { V.lvl = L_SRC; ok = 0; } brl_rebuild(ok, want); brl_scroll(); }
    brl_up_news(0);
    if (brw_tag_tick(now)) { if (UP || TAGS || V.lvl == L_SRC) { int ok; uint32_t want = brl_cur_key(&ok); brl_rebuild(ok, want); brl_scroll(); } brl_dirty = 1; }
    if (brw_my_tick(now)) { if (V.cat == C_MY || V.lvl == L_SRC) { int ok; uint32_t want = brl_cur_key(&ok); brl_rebuild(ok, want); brl_scroll(); } brl_dirty = 1; }
    int m = MIXES ? brw_mix_tick(now) : 0;
    if (m == 2) mix_new();
    else if (m) { int ok; uint32_t want = brl_cur_key(&ok); brl_rebuild(ok, want); brl_scroll(); }
    for (int d = 0; d < 2; d++) {                /* d18c: report each deck's load result */
        uint32_t lid = 0; int r = rrp_load_result(d, &lid);
        if (r) brl_load_says(d, r);
    }
    if (now - brl_mark_ms >= 200) {
        brl_mark_ms = now;
        for (int d = 0; d < DECKS_MOST; d++) {
            uint32_t st = 0, id = 0; int kind = 0; struct xdeck x;
            if (d > 1) { if (d < decks_now() && xdeck_now(d, &x) && x.id) kind = x.kind, id = x.id; }
            else if (rrp_deck_rec(d, &st, &kind, &id) || !id || rrp_deck_bare(st)) kind = 0, id = 0;
            if (kind != g_mark_kind[d] || id != g_mark[d]) { g_mark_kind[d] = kind; g_mark[d] = id; brl_dirty = 1; }
        }
    }
    for (int i = brw_info_taken(); i > 0; i--) { /* INFO */
        if (brw_sky_tab(2)) { }                  /* the song map: arranged by playlist */
        else if (!brl_nit) brl_say(M_HINT, "NOTHING TO SHOW", 0);
        else { brw_info_next(); brl_dirty = 1; }
    }
    if (brw_info_cover() | brw_info_lists(now) | brw_peek_tick(now)) brl_dirty = 1;
    if (brl_moving && !UP) { int ok; if (brl_cur_key(&ok) != brl_moving || !ok) { brl_moving = 0; brl_dirty = 1; } }       /* it was taken off the list */
    if (rrp_load_waits() && !strncmp(brl_msg, KEPT_SAYS, 9)) g_msg_ms = now;               /* it stands as long as the press waits */
    if (brl_msg[0] && now - g_msg_ms > 4000 && !brl_moving) { brl_msg[0] = 0; brl_say_nr++; brl_dirty = 1; }
    static int left; if (deck_sign_now() != left) { left = deck_sign_now(); brl_dirty = 1; }
    static unsigned air; if (load_air() != air) { air = load_air(); brl_dirty = 1; }
    if (xrr_listen_tick && xrr_listen_tick(V.lvl == L_TRK && !brw_pan() && V.cur < (int)brl_nit && brl_it[V.cur].type == I_TRACK)) brl_dirty = 1;
    int d = brl_dirty; brl_dirty = 0;
    return d;
}

/* for the tips (../tips/tips.c), menu thread: which page this is, how many rows it has, and how wide its headings are; 0 = no line fits this look, -1 = PUSH and the knob mean something else now */
static int g_width, g_has;               /* how wide the list is, beside what stands on its right; its rows */
int xrr_brw_where(int *lvl, int *cat, int *rows)
{
    *lvl = V.lvl; *cat = V.cat; *rows = g_has;
    return brl_load || brl_moving || brl_msg_k == M_WAIT ? -1 : !brl_pro || brw_sky() ? 0 : g_width;
}

void brw_info_next(void) { brw_info_switch(); }
void xrr_brw_draw(uint16_t *px, const struct menu_look *look)
{
    int rows = (int)brl_nit - V.top;
    brw_now b = { &V, brl_it, (int)brl_nit, brl_sp, brl_msg, brl_msg_k, g_mark_kind, g_mark, brl_list_nr, brl_say_nr, MIXES ? brw_mix_head() : NULL, HIST ? brl_plays : NULL, UP ? brl_plays : NULL, brl_moving != 0 };
    b.tags = TAGS ? brl_plays : NULL; b.both = FOUND || MY || KEPT ? brl_plays : NULL; b.in = brw_here_name();
    if (V.lvl == L_TRK && UP_ROW) { brw_up_rows(&b, brl_seen_gen); if (brw_tag_on()) brw_tag_rows(&b, brl_seen_gen); if (MY) brw_my_out(&b); }
    if (V.lvl == L_TRK && rows > 0) b.played = brw_hist_rows(brl_it + V.top, rows < ROWS ? rows : ROWS, V.src, brl_seen_gen, BOTH ? brl_plays + V.top : NULL);
    b.pan = brw_pan();
    if (V.lvl == L_TRK && !MIXES && UP_ROW) b.fits = brw_fits(brl_it + V.top, rows < ROWS ? rows : ROWS);
    b.info = b.pan && b.pan->kind == PAN_FIND ? NULL : brw_info_of(&b, brl_seen_gen);
    brl_pro = look->browser != brw_draw_original;
    b.peek = brl_pro && !brw_sky() ? brw_peek_of(&b, brl_seen_gen, xrr_now_ms()) : NULL;
    g_width = b.info ? BRW_INFO_X : b.peek ? BRW_PEEK_X : BRW_W; g_has = b.n;
    brw_chips_look(brl_pro);
    b.chips = brw_chips_row();
    if (V.lvl == L_TRK && brl_order.can) { b.order = &brl_order; if (brl_order.shift && brl_nit) snprintf(brl_order.push, sizeof brl_order.push, "%s", LOAD_GO); }
    if (V.lvl == L_TRK) brl_cols_now(!b.info);       /* beside INFO there is no room for them, and the panel has it all */
    b.cols = &brl_cols;
    b.load = brl_load; b.load_decks = brl_load_decks(); b.load_off = brl_load_off(); b.load_hear = brl_load_hear(); b.load_air = load_air(); b.left = deck_sign_now();
    if (xrr_listen_mark) b.listen = xrr_listen_mark();
    b.loads = brl_waits;
    if (brw_sky()) {                             /* the whole screen; what lies over a list lies over it too */
        xrr_gal_draw(px, brl_msg, brl_msg_k, (struct gal_ask_box){ brl_load, brl_load_decks(), b.load_hear, b.load_off }, b.listen != 0);
        if (b.pan) brw_panel_draw(px, b.pan);
        else if (b.info && brw_info_full(px, &b)) { const ui_surface s = { px, BRW_W, 480 }; ui_fill(&s, 0, 30, BRW_W, 2, UI_BLACK); ui_fill(&s, 0, BRW_H, BRW_W, GAL_FOOT - BRW_H, UI_BLACK); }     /* down to the chosen song's line */
        brw_reset_professional();
        return;
    }
    look->browser(px, &b);
}
