/* host_order_test.c -- ExtendRR: host test of the order, the filter and the load box of a song list in the MODS
 * browser, and of the playlists in its info panel, on made-up libraries that come and go.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * That each order is right is host_sort_test.c's job; here it is what the DJ sees: the cursor, the headings, the words,
 * what goes on with the filter on. ORDER_PICS=<folder> writes the pictures.
 */
#include "../src/mods/browse/browse_int.h"
#include "../src/mods/browse/brw_look.h"
#include "../src/mods/browse/browser_mixes.c"
#include "../src/mods/browse/browser.c"
#include "../src/mods/browse/browser_list.c"
#include "../src/mods/browse/browser_press.c"
#include "mixlist_tracks.h"
#define PICS "ORDER_PICS"
#include "browser_fake.h"

unsigned xrr_history_gen(void) { return 1; }
int xrr_history(struct xrr_played *o, int cap)   /* two songs of USB1 were played */
{
    for (int i = 0; i < 2 && i < cap; i++) { memset(&o[i], 0, sizeof o[i]); o[i].nr = 2 - (unsigned)i; o[i].at = 300; o[i].id = 101 + (uint32_t)i; o[i].kind = 2; snprintf(o[i].title, sizeof o[i].title, "%s", TRACKS[1 + i].title); }
    return 2;
}

/* ---------------------------------- helpers -------------------------------- */
static void tick(void) { T += 50; xrr_brw_tick(); }
static const char *name(int i) { return i < (int)brl_nit ? brl_sp + brl_it[i].name : ""; }
static uint32_t cur(void) { return V.cur < (int)brl_nit ? brl_it[V.cur].key : 0; }
static void on(int i) { xrr_brw_turn(-9999); if (V.cur < i) xrr_brw_turn(i - V.cur); while (V.cur > i) { T += 400; xrr_brw_turn(-1); } }      /* a spin up stops at the first stick (home.h) */
static void top(void) { while (V.lvl > L_SRC) xrr_brw_back(); }
static int find(uint32_t key) { for (int i = 0; i < (int)brl_nit; i++) if (brl_it[i].key == key) return i; return -1; }
static void enter(uint32_t key) { on(find(key)); xrr_brw_push(); }
static void list(int kind, int cat, uint32_t id) { top(); enter((uint32_t)kind); enter((uint32_t)cat); if (cat != C_TRACK) enter(id); tick(); }
static void at_list(void) { for (int i = 0; i < 30; i++) xrr_brw_sort(-1); }                /* its own order again */
static void sort_by(int by, int down) { at_list(); for (int i = 0; i < 30 && (brl_order.by != by || brl_order.down != down); i++) xrr_brw_sort(1); }
static void on_song(uint32_t key) { on(find(key)); }
static const struct trk *trk(uint32_t id) { const struct lib *l = brw_lib_of(V.src); return &l->t[brw_lib_find(l, id)]; }
static const song_info *panel(void) { const brw_now b = { .v = &V, .it = brl_it, .n = (int)brl_nit, .text = brl_sp, .list = brl_list_nr }; return brw_info_of(&b, brl_seen_gen); }
#define I (*panel())
/* what song i shows in the column of the artist */
static const char *value(int i) { static char w[40]; int was = V.cur; on(i); draw(NULL); snprintf(w, sizeof w, "%s", brl_cols.mid_is[i - V.top]); on(was); return w; }
static void hush(void) { brl_msg[0] = 0; brl_say_nr++; }
static int msg(const char *t) { return !strcmp(brl_msg, t); }

/* a library with the reader's title order, and playlists: Warm Up (songs 0..29, the third one twice), Late (every 4th), Closing (every 9th), and one in a folder */
static int by_name(const void *a, const void *b)
{
    const struct lib *l = g_lib[1]; uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    int c = strcasecmp(l->pool + l->t[x].title, l->pool + l->t[y].title); return c ? c : x < y ? -1 : 1;
}
static int by_artist(const void *a, const void *b)
{
    const struct lib *l = g_lib[1]; int c = strcasecmp(l->pool + l->t[*(const uint32_t *)a].artist, l->pool + l->t[*(const uint32_t *)b].artist);
    return c ? c : by_name(a, b);
}
static struct lib *bag(int kind, uint32_t n, uint32_t songs)
{
    struct lib *l = lib_make(kind, n, 0, 0), *keep = g_lib[1]; uint32_t k = 0;
    static const char *const NAME[4] = { "Warm Up", "Late", "Closing", "Sunday, outside" };
    g_lib[1] = l; qsort(l->by_title, n, 4, by_name); g_lib[1] = keep;
    l->pl_trk = realloc(l->pl_trk, (size_t)n * 4 * 4 + 400);
    for (int p = 0; p < 4; p++) {
        l->pl[p] = (struct pls){ .id = 10 + (uint32_t)p, .name = put_(l, NAME[p]), .first = k, .order = (uint32_t)p };
        for (uint32_t i = 0; i < n; i += p == 0 ? 1 : p == 1 ? 4 : p == 2 ? 9 : 40) { if (p == 0 && i == songs) break; l->pl_trk[k++] = i; if (p == 0 && i == 6) l->pl_trk[k++] = 2; }
        l->pl[p].cnt = k - l->pl[p].first;
    }
    l->np = 4;
    g_lib[1] = l; for (uint32_t i = 0; i < n; i++) l->art_trk[i] = l->by_title[i];
    qsort(l->art_trk, n, 4, by_artist); g_lib[1] = keep;
    l->art = realloc(l->art, n * sizeof *l->art); l->na = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t a = l->t[l->art_trk[i]].artist;
        if (!i || strcmp(l->pool + a, l->pool + l->art[l->na - 1].name)) { l->art[l->na] = (struct grp){ l->na + 1, a, i, 0 }; l->na++; }
        l->art[l->na - 1].cnt++;
    }
    brw_ranks(l);
    return l;
}
static int sorted(int by, int down)              /* the rows on the screen, by the numbers the test itself knows */
{
    long was = -1;
    for (int i = 0; i < (int)brl_nit; i++) {
        const struct trk *t = trk(brl_it[i].key);
        long v = by == BY_BPM ? (long)t->bpm_x100 : by == BY_KEY ? t->keyn : by == BY_TIME ? t->secs : by == BY_RATING ? t->rating : by == BY_COLOR ? t->color : t->added;
        if (!v) v = down ? -0x7fffffff : 0x7fffffff;
        if (i && (down ? v > was : v < was)) return 0;
        was = v;
    }
    return 1;
}
static int count(int kind, uint32_t like, int by, uint32_t first, uint32_t cnt, int all)      /* how many are like it, in a playlist or on the stick */
{
    const struct lib *l = brw_lib_of(kind); const struct trk *w = trk(like); int n = 0;
    for (uint32_t i = 0; i < (all ? l->n : cnt); i++) {
        const struct trk *t = &l->t[all ? i : l->pl_trk[first + i]];
        n += by == BY_KEY ? t->keyn == w->keyn : by == BY_GENRE ? !strcmp(l->pool + t->genre, l->pool + w->genre) : by == BY_ARTIST ? !strcmp(l->pool + t->artist, l->pool + w->artist)
           : by == BY_BPM ? t->bpm_x100 && labs((long)t->bpm_x100 - (long)((w->bpm_x100 + 50) / 100 * 100)) <= 300 : 0;
    }
    return n;
}

static int t_stop;
static void *t_reader(void *u) { (void)u; for (unsigned n = 1; !__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE); n++) { lib_swap(0, n % 5 ? lib_make(2, 40 + n % 30, n, n % 3 == 0) : NULL); usleep(300); } return NULL; }

int main(void)
{
    char w[96], a[24], b[24]; int ok;
    lib_swap(0, bag(2, 200, 30)); lib_swap(1, lib_make(3, 60, 7, 0)); xrr_brw_open(); draw(NULL);

    /* ------------------------------- the order ------------------------------ */
    list(2, C_PLAYLIST, 10);
    CHECK(brl_order.by == BY_LIST && brl_sort.own == BY_LIST && brl_it[0].key == 100 && brl_it[7].key == 102, "O1 a playlist comes in its own order"); draw("list");
    char seen[400] = ""; at_list();
    for (int i = 0; i < 20; i++) { snprintf(w, sizeof w, "%s%s%s ", i ? "" : "", brw_by_name[brl_order.by], brl_order.down ? "-" : ""); if (!strstr(seen, w)) strcat(seen, w); xrr_brw_sort(1); }
    CHECK(!strcmp(seen, "LIST ORDER TITLE ARTIST BPM BPM- KEY TIME TIME- RATING- RATING GENRE DATE ADDED- DATE ADDED ALBUM COLOR "), "O2 the knob goes: %s", seen);
    xrr_brw_sort(1); CHECK(brl_order.by == BY_COLOR && !brl_order.down, "O2 it stops at the end");
    ok = 1; for (int i = 0; i < BRW_STEPS; i++) if (brw_step[i].by >= BY_BPM && brw_step[i].by != BY_GENRE && brw_step[i].by != BY_ALBUM && brl_order.can >> brw_step[i].by & 1) { sort_by(brw_step[i].by, brw_step[i].down); ok &= sorted(brl_order.by, brl_order.down) && brl_nit == 31; }
    CHECK(ok, "O3 every order by a number, every song still there");
    at_list(); on(10); uint32_t k = cur(); xrr_brw_turn(3); xrr_brw_turn(-3); ok = 1;
    for (int i = 0; i < 12; i++) { int row = V.cur - V.top; xrr_brw_sort(1); ok &= cur() == k; if (V.top > 0 && V.top < (int)brl_nit - ROWS) ok &= V.cur - V.top == row; draw(NULL); }
    at_list(); CHECK(ok && cur() == k && V.cur == 10, "O4 the cursor stays on its song, and the song in its row");
    on(7); ok = cur() == 102; sort_by(BY_KEY, 0); at_list(); CHECK(ok && V.cur == 7, "O4 a song that is there twice: still the second one"); on(2); sort_by(BY_BPM, 1); at_list(); CHECK(V.cur == 2, "O4 and still the first");
    sort_by(BY_BPM, 0); draw("bpm"); sort_by(BY_GENRE, 0); draw("genre"); CHECK(brl_cols.mid == BY_GENRE && !strcmp(value(0), "Breaks"), "O5 an order without a column: its values stand where the artist was");
    sort_by(BY_RATING, 1); draw("rating"); CHECK(!strcmp(value(0), "5 stars") && !value(30)[0], "O5 stars in words, and none is empty");
    sort_by(BY_DATE, 1); draw("date"); { char d[12]; brw_day_text(trk(brl_it[0].key)->added, d); CHECK(!strcmp(value(0), d) && d[0] == '2', "O5 the day, newest first: %s", value(0)); }
    sort_by(BY_KEY, 0); draw("key"); list(2, C_TRACK, 0); CHECK(brl_order.by == BY_KEY && brl_nit == 200 && sorted(BY_KEY, 0), "O6 the order stays for the next list");
    at_list(); CHECK(brl_order.by == BY_TITLE && brl_sort.step[0] == 0 && !(brl_order.can & 1), "O6 TRACK comes by title: that is its first order"); draw("track");
    ok = 1; for (int i = 1; i < (int)brl_nit; i++) ok &= strcasecmp(name(i - 1), name(i)) <= 0; CHECK(ok, "O6 and so it is");
    list(2, C_PLAYLIST, 10); CHECK(brl_order.by == BY_LIST, "O6 a playlist then comes in its own order again");
    sort_by(BY_TITLE, 0); CHECK(brl_sort.step[0] == 1, "O7 a playlist by title"); list(2, C_ARTIST, 5); CHECK(brl_order.by == BY_TITLE && !(brl_order.can >> BY_ARTIST & 1), "O7 an artist's songs: by title, not by artist");
    xrr_brw_turn(5); xrr_brw_sort(1); CHECK(brl_order.by == BY_BPM, "O7 the next one there is BPM");
    list(2, C_TRACK, 0); at_list();
    top(); hush(); xrr_brw_sort(1); CHECK(msg("OPEN A SONG LIST FIRST") && V.lvl == L_SRC, "O8 on the sources it says what to do"); xrr_brw_only(); CHECK(msg("OPEN A SONG LIST FIRST"), "O8 the filter too");
    enter(2); enter(C_HIST); k = cur(); if (V.lvl == L_LIST) xrr_brw_push(); hush(); xrr_brw_sort(1); CHECK(HIST && msg("CANNOT SORT THIS LIST") && !brl_order.can, "O8 HISTORY keeps its own order"); xrr_brw_only(); CHECK(msg("NO FILTER IN THIS LIST"), "O8 and has no filter"); draw("history");
    ok = strlen("CANNOT SORT THIS LIST") <= 24 && strlen("SORT BY KEY OR BPM FIRST") <= 24; CHECK(ok, "O8 the messages fit");

    /* ------------------------------- the filter ----------------------------- */
    list(2, C_PLAYLIST, 10); hush(); xrr_brw_only(); CHECK(msg("SORT BY KEY OR BPM FIRST") && !brl_order.only[0], "F1 in list order there is nothing to go by");
    sort_by(BY_TITLE, 0); hush(); xrr_brw_only(); CHECK(msg("SORT BY KEY OR BPM FIRST"), "F1 by title neither"); draw("hint"); xrr_brw_sort(1); CHECK(!brl_msg[0], "F1 another order: the hint is gone"); sort_by(BY_TITLE, 0); xrr_brw_only(); xrr_brw_back(); CHECK(!brl_msg[0] && V.lvl == L_LIST, "F1 BACK: gone too"); list(2, C_PLAYLIST, 10); sort_by(BY_TIME, 0); hush(); xrr_brw_only(); CHECK(msg("SORT BY KEY OR BPM FIRST"), "F1 by time neither");
    static const int BY[] = { BY_KEY, BY_BPM, BY_ARTIST, BY_GENRE };
    static const char *const BOX[] = { "KEY 8A, %d %s", "BPM 121 to 127, %d %s", "ARTIST Ilse Morrow, %d %s", "GENRE Deep House, %d %s" }, *const PUSH[] = { "only 8A", "only 121 to 127", "only Ilse Morrow", "only Deep House" };
    for (int i = 0; i < 4; i++) {
        sort_by(BY[i], 0); on_song(100); xrr_brw_shift(1); draw(i ? NULL : "shift"); int p = !strcmp(brl_order.push, "load and close"); xrr_brw_shift_says(a, b); p &= !strcmp(a, "sort") && !strcmp(b, "load and close"); brw_only_words(w, sizeof w); p &= !strcmp(w, PUSH[i]); xrr_brw_shift(0);
        const struct pls *l = pl_find(brw_lib_of(2), 10); int here = count(2, 100, BY[i], l->first, l->cnt, 0), all = count(2, 100, BY[i], 0, 0, 1);
        xrr_brw_only(); draw(i ? NULL : "here"); snprintf(w, sizeof w, BOX[i], here, "HERE");
        CHECK(p && (int)brl_nit == here && !strcmp(brl_order.only, w) && cur() == 100, "F2 step 1, \"%s\": %s", PUSH[i], brl_order.only);
        if (BY[i] == BY_KEY) { ok = 1; for (int q = 1; q < here; q++) ok &= !brl_it[q].bpm_x100 || brl_it[q].bpm_x100 >= brl_it[q - 1].bpm_x100; CHECK(ok, "F2 one key: by BPM"); }
        uint32_t first[40]; for (int q = 0; q < here && q < 40; q++) first[q] = brl_it[q].key;
        only_says(w, sizeof w); ok = !strcmp(w, "the same on USB1"); xrr_brw_only(); draw(i ? NULL : "stick");
        /* on the stick a song counts once, in the list a song may be there twice */
        int twice = 0; for (int q = 0; q < here && q < 40; q++) for (int z = 0; z < q; z++) twice += first[q] == first[z];
        for (int q = 0; q < here && q < 40; q++) ok &= first[q] == brl_it[q].key;
        snprintf(w, sizeof w, BOX[i], all + twice, "ON USB1");
        CHECK(ok && !strcmp(brl_order.only, w) && (int)brl_nit == all + twice && brl_order.cut == here && cur() == 100, "F3 step 2, the ones of this list still on top: %s", brl_order.only);
        only_says(w, sizeof w); ok = !strcmp(w, "all songs"); xrr_brw_only(); CHECK(ok && brl_nit == 31 && !brl_order.only[0] && cur() == 100 && brl_order.by == BY[i], "F4 step 3: all songs again, the cursor on the same one");
    }
    sort_by(BY_KEY, 0); on_song(100); xrr_brw_only(); xrr_brw_only(); xrr_brw_turn(99999); ok = brl_it[V.cur].cnt == BRW_ELSEWHERE; ok &= xrr_brw_back() == 0; CHECK(ok && V.lvl == L_TRK && brl_nit == 31 && cur() == 100, "F5 BACK takes it off; from a song of another list to the one it began with");
    CHECK(xrr_brw_back() == 0 && V.lvl == L_LIST, "F5 and only then BACK goes up"); xrr_brw_push();
    sort_by(BY_KEY, 0); on_song(100); xrr_brw_only(); xrr_brw_turn(2); k = cur(); xrr_brw_sort(1); CHECK(!brl_order.only[0] && brl_nit == 31 && brl_order.by == BY_TIME && cur() == k, "F6 another order takes it off, the cursor stays");
    sort_by(BY_KEY, 0); on_song(120); hush(); only_says(w, sizeof w); xrr_brw_only(); CHECK(trk(120)->keyn == 0 && !w[0] && msg("THIS SONG HAS NO KEY") && brl_nit == 31, "F7 a song without a key: it says so"); draw("nokey"); xrr_brw_turn(1); CHECK(!brl_msg[0], "F7 on the next song that is gone"); on_song(122); sort_by(BY_BPM, 0); hush(); xrr_brw_only(); CHECK(!trk(cur())->bpm_x100 && msg("THIS SONG HAS NO BPM"), "F7 or without a BPM");
    list(2, C_TRACK, 0); sort_by(BY_KEY, 0); on_song(100); xrr_brw_only(); only_says(w, sizeof w); ok = !strcmp(w, "all songs"); xrr_brw_only(); CHECK(ok && !brl_order.only[0] && brl_nit == 200, "F8 in TRACK two steps: it is the whole stick already");
    list(2, C_PLAYLIST, 10); sort_by(BY_BPM, 1); on_song(100); xrr_brw_only(); xrr_brw_only(); ok = 1; for (int q = 1; q < (int)brl_nit; q++) if (q != brl_order.cut) ok &= brl_it[q].bpm_x100 <= brl_it[q - 1].bpm_x100; CHECK(ok && brl_order.down, "F9 down: also in the filter"); xrr_brw_back();

    /* what goes on in a filtered list */
    sort_by(BY_KEY, 0); on_song(100); xrr_brw_only(); xrr_brw_only(); on(brl_order.cut + 2); k = cur(); t_id = 0; xrr_brw_load(1); CHECK(t_deck == 1 && t_id == k && t_kind == 2 && brl_order.only[0] && cur() == k, "F10 LOAD 2: that song, and the filter stays");
    brw_up_tag(2, 0); xrr_brw_tag(1); CHECK(msg("ADDED TO UP NEXT") && brl_order.only[0], "F10 SHIFT + TAG TRACK too"); draw("tagged"); unsigned n = brl_nit;
    xrr_brw_upnext(0); ok = UP && !brl_order.can; xrr_brw_upnext(0); CHECK(ok && brl_order.only[0] && brl_nit == n && cur() == k, "F10 to UP NEXT and back: as it was"); xrr_brw_tag(1);
    lib_swap(0, lib_turn(bag(2, 200, 30), 5)); tick(); CHECK(brl_order.only[0] && brl_nit == n && cur() == k, "F11 the library is read again: the filter and the cursor stay");
    draw(NULL); lib_swap(0, bag(2, 80, 30)); tick(); CHECK(brl_order.only[0] && brl_nit < n, "F11 a smaller one: fewer songs"); draw(NULL);
    lib_swap(0, NULL); tick(); CHECK(V.lvl == L_SRC && !brl_order.can, "F12 the stick is pulled: back to the sources"); draw(NULL); xrr_brw_only(); xrr_brw_sort(1);
    lib_swap(0, bag(2, 200, 30)); tick(); list(2, C_PLAYLIST, 10); CHECK(!brl_order.only[0] && brl_nit == 31 && brl_order.by == BY_KEY, "F12 it comes back: no filter, the order as before");
    on_song(100); xrr_brw_only(); { struct lib *l = bag(2, 200, 30); l->t[0].keyn = 0; lib_swap(0, l); } tick(); CHECK(!brl_order.only[0] && brl_nit == 31, "F13 its song has no key any more: no filter");

    /* ------------------------------ the load box ---------------------------- */
    draw(NULL); on(4); k = cur(); t_id = 0; D[0].st = D[1].st = 18; D[0].id = D[1].id = 9999; D[0].kind = D[1].kind = 2;
    for (int p = 0; p < 2; p++) { D[p].plays = 1; D[!p].plays = 0; t_id = 0; xrr_brw_push(); CHECK(!brl_load && t_id == k && t_deck == !p && !xrr_brw_close(), "L0 one deck plays: PUSH loads the other, the list stays"); }
    t_id = 0; xrr_brw_go(); xrr_brw_push(); int cl = xrr_brw_close(); D[0].id = k; CHECK(t_id == k && !cl && xrr_brw_close() && !xrr_brw_close(), "L0 with SHIFT it closes, once the deck has the song"); D[0].id = 9999;
    D[0].st = 1; D[1].plays = 0; t_id = 0; xrr_brw_push(); CHECK(!brl_load && t_id == k && t_deck == 0, "L0 none plays, deck 1 is empty: deck 1"); D[0].st = 18; D[0].plays = D[1].plays = 1; draw(NULL); t_id = 0; hush();
    xrr_brw_push(); CHECK(brl_load == 1 && !t_id && !brl_msg[0], "L1 PUSH on a song: the box, on deck 1"); draw("load");
    xrr_brw_push(); CHECK(!brl_load && t_id == k && t_deck == 0 && msg("LOADING ON DECK 1"), "L1 PUSH again: deck 1"); draw(NULL);
    xrr_brw_push(); xrr_brw_turn(1); CHECK(brl_load == 2 && cur() == k, "L2 the knob: deck 2, the list stays"); draw("load2"); xrr_brw_turn(5); xrr_brw_push(); CHECK(t_deck == 1 && t_id == k && !brl_load, "L2 PUSH: deck 2");
    xrr_brw_push(); xrr_brw_turn(1); xrr_brw_turn(-1); CHECK(brl_load == 1, "L2 and back"); t_id = 0; CHECK(xrr_brw_back() == 0 && !brl_load && !t_id && V.lvl == L_TRK, "L3 BACK closes it, nothing else");
    xrr_brw_push(); xrr_brw_load(1); CHECK(!brl_load && t_deck == 1 && t_id == k, "L4 LOAD 2 while it is open: at once");
    xrr_brw_push(); xrr_brw_sort(1); CHECK(!brl_load, "L5 another key closes it"); sort_by(BY_KEY, 0); on(29); draw(NULL); xrr_brw_push(); draw("loadlow"); xrr_brw_back(); draw(NULL);
    on(4); xrr_brw_push(); lib_swap(0, bag(2, 200, 30)); tick(); CHECK(brl_load == 1, "L6 the library is read again: it stays"); lib_swap(0, NULL); tick(); CHECK(!brl_load, "L6 its stick is pulled: it is gone"); draw(NULL);
    lib_swap(0, bag(2, 200, 30)); tick(); top(); enter(2); enter(C_HIST); if (V.lvl == L_LIST) xrr_brw_push(); draw(NULL); xrr_brw_push(); CHECK(HIST && brl_load == 1, "L7 HISTORY has it too"); xrr_brw_back();
    while (V.lvl > L_CAT) xrr_brw_back(); enter(C_MIX); draw(NULL); hush(); xrr_brw_push(); CHECK(!brl_load, "L8 BEST MATCHES without a song: PUSH opens no box");

    /* a stick without keys, one without BPM, one with neither: the hint names what is there */
    for (int k = 0; k < 4; k++) {
        static const char *const SAY[4] = { "SORT BY KEY OR BPM FIRST", "SORT BY BPM FIRST", "SORT BY KEY FIRST", "SORT BY ARTIST FIRST" };
        struct lib *l = bag(2, 200, 30); for (uint32_t i = 0; i < l->n; i++) { if (k & 1) l->t[i].keyn = 0; if (k & 2) l->t[i].bpm_x100 = 0; }
        lib_swap(0, l); tick(); list(2, C_PLAYLIST, 10); xrr_brw_sort(-20); while (brl_order.by != BY_LIST) xrr_brw_sort(-1); hush(); xrr_brw_only(); CHECK(msg(SAY[k]) && strlen(brl_msg) <= 24, "M1 %s", brl_msg);
    }
    { static const uint8_t BY[5] = { BY_KEY, BY_BPM, BY_RATING, BY_GENRE, BY_DATE }; int all = 0;       /* a song without the value the list is sorted by */
      lib_swap(0, bag(2, 200, 30)); tick(); list(2, C_PLAYLIST, 10);
      for (int k = 0; k < 5; k++) { sort_by(BY[k], 0); for (int i = 0; i < (int)brl_nit; i++) { on(i); only_says(w, sizeof w); if (w[0]) continue; char want[40]; snprintf(want, sizeof want, "THIS SONG HAS NO %s", BY[k] == BY_DATE ? "DATE" : brw_by_name[BY[k]]); xrr_brw_only(); if (!msg(want) || brl_order.only[0] || strlen(want) > 24) all = -99; all++; break; } }
      CHECK(all >= 3, "M2 a song without the value: it says which one is missing, in %d orders", all); }

    /* ------------------------------- playlists ------------------------------ */
    list(2, C_PLAYLIST, 11); xrr_brw_sort(-20); at_list(); xrr_browser_info_tap(); tick(); draw(NULL); on_song(100); draw(NULL); CHECK(I.lists == -1, "P1 not while the knob turns");
    for (int i = 0; i < 4; i++) { tick(); draw(NULL); } CHECK(I.lists == -1, "P1 nor right after"); for (int i = 0; i < 4; i++) tick(); draw("panel");
    CHECK(I.lists == 4 && !strcmp(I.in[0], "Warm Up") && !strcmp(I.in[1], "Closing") && !strcmp(I.in[2], "Sunday, outside"), "P2 the cursor rests: %d playlists, %s, %s, %s; the one in view comes last", I.lists, I.in[0], I.in[1], I.in[2]);
    sort_by(BY_KEY, 0); on_song(100); xrr_brw_only(); xrr_brw_only(); for (int i = 0; i < 9; i++) { tick(); draw(NULL); } draw("panelstick"); sort_by(BY_GENRE, 0); draw("panelgenre"); CHECK(!strcmp(I.sub, "Ilse Morrow"), "P3 by genre the panel still says the artist: %s", I.sub);
    lib_swap(0, bag(2, 200, 30)); T += 400; brw_info_lists(T); CHECK(1, "P4 the library changed in between"); tick(); draw(NULL); xrr_browser_info_tap(); xrr_browser_info_tap(); tick(); draw(NULL);

    /* ------------------------------ the first look -------------------------- */
    list(2, C_PLAYLIST, 10); at_list(); xrr_brw_draw(g_px[0], &LOOK[0]); on(3); hush(); xrr_brw_push(); CHECK(!brl_load && msg("LOAD 1 OR 2 TO LOAD"), "X1 Original: PUSH as before"); xrr_brw_sort(3); CHECK(brl_order.by == BY_TITLE && msg("BY TITLE"), "X1 its order changes, in words"); sort_by(BY_KEY, 0); on_song(100); xrr_brw_only(); CHECK(brl_order.only[0] && msg(brl_order.only), "X1 the filter too: %s", brl_msg); xrr_brw_back(); CHECK(!brl_order.only[0] && msg("BY KEY"), "X1 and that it is off");
    CHECK(!g_bad, "D1 every picture is the same drawn from nothing"); LOOK[1].reset();

    /* ---------------------------- all of it at once -------------------------- */
    unsigned r = 9; int moves = 0, wrong = 0; g_bad = 0;
    for (int i = 0; i < 12000; i++) {
        r = r * 1103515245u + 12345; unsigned v = r >> 16; uint32_t was = cur(); int trks = V.lvl == L_TRK && brl_order.can && brl_nit;
        switch (v % 16) {
        case 0: case 1: xrr_brw_sort(v & 64 ? 1 : -1); if (trks && cur() != was) wrong++; moves++; break;
        case 2: case 3: { int o = brl_only_on() && brl_sort.only.all, e = trks && brl_it[V.cur].cnt == BRW_ELSEWHERE; xrr_brw_only(); if (trks && cur() != was && !(o && e)) wrong++; } break;
        case 4: xrr_brw_push(); break;
        case 5: if (v % 48 == 5) { if (xrr_brw_back()) xrr_brw_open(); } break;
        case 6: xrr_brw_load(v >> 8 & 1); break;
        case 7: xrr_brw_shift(v >> 8 & 1); break;
        case 8: if (v % 128 == 8) xrr_browser_info_tap(); break;
        case 9: if (v % 64 == 9) lib_swap(v >> 9 & 1, v >> 10 & 1 ? NULL : v >> 9 & 1 ? lib_make(3, 60, 7, v >> 11 & 1) : bag(2, 40 + v % 200, 30)); break;
        case 10: if (v % 64 == 10) xrr_brw_upnext(0); break;
        case 11: xrr_brw_tag(v >> 9 & 1); break;
        case 12: brw_up_watch(); break;
        default: xrr_brw_turn((int)(v >> 8) % 9 - 4);
        }
        tick(); g_again_too = i % 8 == 0; xrr_brw_draw(g_px[1], &LOOK[1]); if (g_again_too) { memset(g_again, 0x5a, sizeof g_again); brw_reset_professional(); xrr_brw_draw(g_again, &LOOK[1]); if (memcmp(g_again, g_px[1], sizeof g_again)) g_bad++; }
        if (V.top < 0 || V.cur < 0 || (brl_nit && V.cur >= (int)brl_nit)) wrong++;
    }
    CHECK(moves > 1000 && !wrong && !g_bad, "Z1 12,000 keys, sticks that come and go: the cursor never leaves its song (%d), the pictures are right (%d)", wrong, g_bad);
    /* the reader on its own thread, as on the player: what the race checker looks at */
    pthread_t rd; lib_swap(0, lib_make(2, NTRACKS, 0, 0)); lib_swap(1, NULL); tick(); draw(NULL); pthread_create(&rd, NULL, t_reader, NULL); wrong = 0;
    for (int i = 0; i < 4000; i++) {
        if (V.lvl < L_TRK && i % 3 == 0) { top(); xrr_brw_turn(-9); xrr_brw_turn(1); xrr_brw_push(); xrr_brw_push(); }
        if (i % 2) xrr_brw_sort(i % 40 < 20 ? 1 : -1); else if (i % 5 == 0) xrr_brw_only(); else xrr_brw_turn(i % 7 - 3);
        if (i % 97 == 0) xrr_browser_info_tap();
        tick(); xrr_brw_shift(i % 11 == 0); xrr_brw_draw(g_px[1], &LOOK[1]); if (brl_nit && V.cur >= (int)brl_nit) wrong++;
    }
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELEASE); pthread_join(rd, NULL); CHECK(!wrong, "Z2 4,000 keys while the reader changes the library underneath");
    lib_swap(0, NULL); lib_swap(1, NULL); tick();
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
