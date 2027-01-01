/* taglist_page.c -- ExtendRR: TAG LIST (taglist.h) in the song list: its two keys, its page, what it says.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   TAG TRACK        the song under the cursor goes on the tag list, or off it; on a playlist, an artist or a genre all of its songs go on
 *   TAG TRACK held   the same for UP NEXT, what TAG TRACK did before there was a tag list
 *   TAG LIST         the tag list, and once more back
 *   TAG LIST held    UP NEXT
 *   SHIFT + turn     on the page: the song under the cursor goes up or down
 *
 *   With no list open TAG TRACK is for the song on the deck (taglist_deck.c), and in the player's own list for the song there (upnext_stock.c).
 *
 * One press is one thing. TAG TRACK waits until it is let go or held for HOLD_MS. TAG LIST opens the list at once, as BROWSE does, and
 * goes on to UP NEXT when it is held. The key thread only counts and notes the time; the menu thread does the work, and the file is
 * another one's (taglist_file.c). MENU has all of it in words too.
 */
#include "taglist.h"
#include "browser_in.h"
#include "../../platform/input.h"

#define HOLD_MS 450
#define LIST_MS 650                              /* TAG LIST: it opened the list a moment ago */
#ifdef UI_BAR
#define HEAD_BG UI_BAR                           /* the title bar's ground */
#else
#define HEAD_BG UI_BLACK
#endif

int brw_tag_on(void) { char v[16]; return !(xrr_cfg("tag_list", v, sizeof v) && (!strcmp(v, "stock") || !strcmp(v, "up next"))); }
int xrr_brw_tags_on(void) { return brw_tag_on(); }       /* for the SHIFT sheet */

/* ---------------------------------- the keys --------------------------------- */
static struct { unsigned n, up; long at; } K[2];                 /* TAG TRACK, TAG LIST: presses so far; the last one that was let go; when the last one began. From the key thread */
static int g_state, g_why, g_on;                 /* taglist_file.c and tag_list, as the last tick found them: a picture shows one thing */
static unsigned g_wait[2];                       /* the press that is not decided yet, 0 = none */
void brw_tag_watch(unsigned id, unsigned op)
{
    const int k = id == RRP_KEY_TAGTRACK ? 0 : id == RRP_KEY_TAGLIST ? 1 : -1;
    if (k < 0) return;
    if (op == RRP_OP_DOWN) { __atomic_store_n(&K[k].at, xrr_now_ms(), __ATOMIC_RELEASE); __atomic_add_fetch(&K[k].n, 1, __ATOMIC_RELEASE); }
    else if (op == RRP_OP_UP || op == RRP_OP_CANCEL) __atomic_store_n(&K[k].up, __atomic_load_n(&K[k].n, __ATOMIC_ACQUIRE), __ATOMIC_RELEASE);
}
static unsigned pressed(int k) { return __atomic_load_n(&K[k].n, __ATOMIC_ACQUIRE); }
static int let_go(int k) { return pressed(k) != g_wait[k] || __atomic_load_n(&K[k].up, __ATOMIC_ACQUIRE) == g_wait[k]; }
static int held(int k, long now, long ms) { return now - __atomic_load_n(&K[k].at, __ATOMIC_ACQUIRE) >= ms; }

int brw_tag_held(void)
{
    const unsigned n = pressed(0);
    return __atomic_load_n(&K[0].up, __ATOMIC_ACQUIRE) == n ? 0 : xrr_now_ms() - __atomic_load_n(&K[0].at, __ATOMIC_ACQUIRE) >= HOLD_MS ? 1 : -1;
}

static int here(void) { return brw_v.lvl == L_TRK && brw_v.cat == C_TAG; }
static void say(int kind, const char *fmt, int n) { char t[48]; snprintf(t, sizeof t, fmt, n); brw_say(kind, t); }

/* the whole list in view */
static void tag_all(void)
{
    int n, put = 0, was = 0, full = 0; const char *text; const struct item *it = brw_items(&n, &text); const brw_play *p = brw_plays();
    for (int i = 0; i < n && !full; i++) {
        if (it[i].type != I_TRACK || (p && p[i].gone)) continue;
        const int r = brw_tag_song(p ? p[i].src : brw_v.src, it[i].key, 1);
        put += r == TAG_ADDED; was += r == TAG_REMOVED; full = r == TAG_FULL;
    }
    xrr_log("TAGLIST a whole list: %d added, %d were there%s", put, was, full ? ", and it is full" : "");
    if (full) say(M_WAIT, put ? "TAG LIST IS FULL: %d ADDED" : "TAG LIST IS FULL", put);
    else if (put) say(M_DONE, put == 1 ? "+ %d SONG TAGGED" : "+ %d SONGS TAGGED", put);
    else say(M_HINT, was ? "ALL SONGS ARE ALREADY TAGGED" : "NO SONGS HERE", 0);
    if (put) brw_find_used();
}
/* TAG TRACK, tapped */
static void tag(void)
{
    brw_more_off();
    if (brw_find_types()) { brw_find_rest(); brw_say(M_WAIT, "CHOOSE A SONG FIRST"); return; }
    int n; const char *text; const struct item *it = brw_items(&n, &text); const brw_play *p = brw_plays();
    const int c = brw_v.cur;
    if (brw_v.lvl == L_LIST && c < n && (it[c].type == I_PLAYLIST || it[c].type == I_ARTIST || it[c].type == I_GROUP)) {           /* all of it, as on the player */
        const struct brw_place was = brw_v; const uint32_t key = it[c].key;
        xrr_brw_push(); tag_all(); brw_v = was; brw_make(1, key);
        return;
    }
    if (brw_v.lvl != L_TRK || c >= n || it[c].type != I_TRACK) { brw_say(M_WAIT, "CHOOSE A SONG FIRST"); return; }
    if (!here() && p && p[c].gone) { brw_say(M_WAIT, "THE STICK WITH THIS SONG IS OUT"); return; }
    const int r = here() ? brw_tag_off(p[c].nr) ? TAG_REMOVED : TAG_NONE : brw_tag_song(p ? p[c].src : brw_v.src, it[c].key, 0);
    if (r == TAG_ADDED) { brw_say(M_DONE, "+ TAGGED"); brw_find_used(); }
    else if (r == TAG_REMOVED) brw_say(M_HINT, "REMOVED FROM TAG LIST");
    else if (r == TAG_FULL) say(M_WAIT, "TAG LIST IS FULL: %d SONGS", TAG_MAX);
}
int brw_tag_key(void)
{
    if (!brw_tag_on()) return 0;
    brw_tag_start();                             /* it was switched on just now */
    if (g_wait[0]) { g_wait[0] = 0; tag(); }     /* two quick ones: the first was a tap */
    if (!(g_wait[0] = pressed(0))) tag();        /* nobody watches the keys: there are only taps */
    return 1;
}
void brw_tag_list_key(void) { brw_tag_start(); g_wait[1] = pressed(1); }

/* is it saved: in words, and if that is trouble */
static const char *kept(int *bad)
{
    *bad = g_state >= TAGS_OUT;
    switch (g_state) {
    case TAGS_SAVED: return "SAVED";
    case TAGS_WAIT:  return "SAVING";
    case TAGS_OUT:   return "NOT SAVED: EXTENDRR STICK IS OUT";
    case TAGS_STUCK: return g_why == TAGW_FULL ? "NOT SAVED: STICK IS FULL" : g_why == TAGW_LOCKED ? "NOT SAVED: STICK IS LOCKED" : "NOT SAVED: STICK ERROR";
    case TAGS_LATER: return "NOT SAVED: NEWER TAG LIST ON THE STICK";
    case TAGS_MANY:  return "NOT SAVED: OTHER TAG LIST ON THE STICK";
    }
    return "";
}
int brw_tag_tick(long now)
{
    static int told;                             /* that it is not saved: once each time the page is opened, large */
    if (g_wait[0]) {
        if (let_go(0)) { g_wait[0] = 0; tag(); }
        else if (held(0, now, HOLD_MS)) { g_wait[0] = 0; brw_queue_song(); }
    }
    if (g_wait[1]) {
        if (let_go(1)) g_wait[1] = 0;
        else if (held(1, now, LIST_MS)) { g_wait[1] = 0; brw_own_go(C_UP); }
    }
    const int st = brw_tag_state(), why = brw_tag_why(), is = brw_tag_on(), other = st != g_state || why != g_why || is != g_on;
    g_state = st; g_why = why; g_on = is;
    if (!here() || g_state < TAGS_OUT) told = 0;
    else if (!told++) { int bad; brw_say(M_WAIT, kept(&bad)); }
    return brw_tag_news() | other;
}
void brw_tag_step(int d)
{
    int n; const char *text; brw_items(&n, &text); const brw_play *p = brw_plays();
    if (!d || !here() || !p || brw_v.cur >= n) return;
    const unsigned nr = p[brw_v.cur].nr;
    if (brw_tag_move(nr, d) < 0) return;
    brw_tag_news(); brw_make(1, nr);
}

/* ------------------------------- in the LIST MENU ------------------------------ */
void brw_tag_menu(int songs, void (*row)(int arg, const char *text, const char *val, int more))
{
    const int on = here(), up = brw_v.lvl == L_TRK && brw_v.cat == C_UP, n = brw_tag_count(); char t[24];
    if (songs && (on || up)) row(TAG_ROW_MOVE, "Move this song", "or SHIFT + TURN", 0);
    if (!brw_tag_on()) return;
    if (songs && !up) row(TAG_ROW_QUEUE, "To Up Next", "or HOLD TAG TRACK", 0);
    if (songs && !on) row(TAG_ROW_ALL, "Whole list to TAG LIST", "", 0);
    if (!up) row(TAG_ROW_UPNEXT, "Open Up Next", "or HOLD TAG LIST", 0);
    if (on && n) { snprintf(t, sizeof t, "%d song%s", n, n == 1 ? "" : "s"); row(TAG_ROW_SURE, "Clear TAG LIST", t, 1); }
}
const char *brw_tag_sure(void (*row)(int arg, const char *text, const char *val, int more))
{
    static char title[40];
    snprintf(title, sizeof title, "REMOVE ALL %d FROM THE TAG LIST?", brw_tag_count());
    row(TAG_ROW_NO, "No, keep them", "", 0);
    row(TAG_ROW_CLEAR, "Yes, clear the list", "", 0);
    return title;
}
void brw_tag_take(int arg)
{
    if (arg == TAG_ROW_ALL) tag_all();
    else if (arg == TAG_ROW_QUEUE) brw_queue_song();
    else if (arg == TAG_ROW_UPNEXT) brw_own_go(C_UP);
    else if (arg == TAG_ROW_MOVE) brw_move_go();
    else if (arg == TAG_ROW_CLEAR) { const int n = brw_tag_clear(); say(M_HINT, n == 1 ? "%d SONG REMOVED" : "%d SONGS REMOVED", n); }
}

/* --------------------------------- the picture --------------------------------- */
void brw_tag_head(const ui_surface *s, int x, int end, int h)
{
    static const char *const KEYS[] = { "TAG TRACK: remove", "SHIFT + TURN: move" };
    const int y = (h - UI_S.cap) / 2; int bad; const char *t = kept(&bad);
    x += 2 * UI_PAD;
    if (t[0] && x + ui_text_w(&UI_S, t) <= end) x = ui_text(s, x, y, &UI_S, t, bad ? UI_AMBER : UI_GREY, HEAD_BG) + 2 * UI_PAD;
    for (int i = 0; i < 2 && brw_tag_count() > i; i++) if (x + ui_text_w(&UI_S, KEYS[i]) <= end) x = ui_text(s, x, y, &UI_S, KEYS[i], UI_GREY, HEAD_BG) + 2 * UI_PAD;
}
const char *brw_tag_empty(void)
{
    return g_state == TAGS_OUT ? "TAG TRACK on a song: add it. The list is saved when the ExtendRR stick is in" : "TAG TRACK on a song: add it. The list is saved on the stick";
}
const char *brw_tag_place(int p) { return p == PLACE_TAGGED ? "TAG" : p == PLACE_ON + 2 ? "USB1" : p == PLACE_ON + 3 ? "USB2" : p == PLACE_OUT + 2 ? "USB1 OUT" : "USB2 OUT"; }
int brw_tag_mark(const ui_surface *s, int right, int y, int h, int place, uint16_t fg, uint16_t bg)
{
    const char *t = brw_tag_place(place); const int x = right - ui_text_w(&UI_S, t);
    ui_text(s, x, y + (h - UI_S.cap) / 2, &UI_S, t, fg, bg);
    return x;
}
