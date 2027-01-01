/* host_mine_test.c -- ExtendRR: host test of the DJ's own playlists (mine.c, mine_file.c, mine_page.c): with the keys, as a DJ makes them,
 * and what is on the stick afterwards. That a power cut costs nothing is the tag list's code and test (host_taglist_test.c); the saving
 * beside a hand that never rests, and the stick pulled in the middle of it: mine_race.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * MINE_PICS=<folder> writes the pictures, SEED=n FUZZ=n: other random keys.
 */
#include <unistd.h>
#include "../src/mods/browse/browse_int.h"
#include "../src/mods/browse/brw_look.h"
#include "../src/platform/input.h"
#include "../src/platform/media.h"
#include "../src/mods/browse/browser_mixes.c"
#include "../src/mods/browse/browser.c"
#include "../src/mods/browse/browser_list.c"
#include "../src/mods/browse/browser_press.c"
#include "mixlist_tracks.h"
#define PICS "MINE_PICS"
#define BRW_LIB_MORE
#include "browser_fake.h"
#include "songlist_lib.h"

extern int t_tag_state;
static struct xrr_played H[40]; static int nh; static unsigned g_hg = 1;         /* what was played, the newest first */
unsigned xrr_history_gen(void) { return g_hg; }
int xrr_history(struct xrr_played *o, int cap) { const int n = nh < cap ? nh : cap; memcpy(o, H, (size_t)n * sizeof *o); return n; }
static char w_dir[200], w_usb[300]; static const char *t_self; static long t_file = 1000;
const char *rrp_media_root(void) { return w_dir; }
int xrr_tele_save(int dir) { (void)dir; return 0; }
static uint32_t t_x = 1;
static uint32_t rnd(uint32_t n) { t_x ^= t_x << 13; t_x ^= t_x >> 17; t_x ^= t_x << 5; return t_x % n; }
static void tick(void) { T += 50; xrr_brw_tick(); }
static const char *name(int i) { return i >= 0 && i < (int)brl_nit ? brl_sp + brl_it[i].name : ""; }
static int find(int type, uint32_t key) { for (int i = 0; i < (int)brl_nit; i++) if (brl_it[i].type == type && brl_it[i].key == key) return i; return -1; }
static void on(int i) { for (int n = 0; n < 9999 && V.cur != i; n++) { T += 400; xrr_brw_turn(V.cur < i ? 1 : -1); } }
static void top(void) { brw_more_off(); for (int n = 0; n < 60 && (V.lvl > L_SRC || brw_find_types()); n++) xrr_brw_back(); }
static void enter(int type, uint32_t k) { const int i = find(type, k); if (i >= 0) { on(i); xrr_brw_push(); tick(); } }
static void list(int kind, uint32_t id)
{
    const struct lib *l = brw_lib_of(kind); uint32_t in = 0;
    for (uint32_t i = 0; i < l->np; i++) if (l->pl[i].id == id) in = l->pl[i].parent;
    top(); enter(I_SRC, (uint32_t)kind); enter(I_CAT, C_PLAYLIST); if (in) enter(I_FOLDER, in); enter(I_PLAYLIST, id);
}
static const char *under(void) { const brw_panel *p = brw_pan(); return p && p->kind == PAN_MENU ? p->row[p->cur - p->top].text : ""; }
static int to(const char *row)                   /* the panel's cursor on that row */
{
    for (int i = 0; i < 40; i++) xrr_brw_turn(-1);
    for (int i = 0; i < 40; i++) { if (!strcmp(under(), row)) return 1; xrr_brw_turn(1); }
    return 0;
}
static int press_(const char *row) { const int ok = to(row); if (ok) { xrr_brw_push(); tick(); } return ok; }
static int menu(const char *row) { brw_menu_go(); if (press_(row)) return 1; brw_more_off(); return 0; }
static void mine_page(void) { top(); T += 400; enter(I_HOME, HOME_MY); }
static int row_of(const char *nm) { for (int i = 0; i < brw_my_count(); i++) if (!strcmp(brw_my(i)->name, nm)) return i; return -1; }
static void open_mine(const char *nm) { mine_page(); const int i = row_of(nm); if (i >= 0) enter(I_PLAYLIST, brw_my(i)->id); }
static void steps(long ms) { for (long e = t_file + ms; t_file < e; ) brw_my_step(t_file += 250); tick(); }
static int sh(const char *fmt, ...) { char c[900], a[700]; va_list v; va_start(v, fmt); vsnprintf(a, sizeof a, fmt, v); va_end(v); snprintf(c, sizeof c, "cd '%s' && %s", w_dir, a); return !system(c); }
static int count_type(int t) { int n = 0; for (unsigned i = 0; i < brl_nit; i++) n += brl_it[i].type == t; return n; }
static struct lib *stick(int kind, struct lib *l) { snprintf(l->dir, sizeof l->dir, "%s/usb%d/sda", w_dir, kind - 1); return l; }
#define LOGS "usb1/sda/ExtendRR_LOG/"
#include "../src/ui/ui_write.h"
#include "mine_race.h"
#include "mine_two.h"

/* a name with the knob: from where it stands to each letter, then to DONE */
static void type_(const char *t)
{
    for (; *t; t++) {
        const int k = *t == ' ' ? 36 : *t >= 'A' ? *t - 'A' : *t - '0' + 26;
        for (int i = 0; i < 60; i++) xrr_brw_turn(-1);
        for (int i = -1; i < k; i++) xrr_brw_turn(1);
        xrr_brw_push();
    }
}
static void end_(void) { for (int i = 0; i < 6; i++) xrr_brw_sort(-1); xrr_brw_push(); tick(); }
static int writes(void) { const brw_panel *p = brw_pan(); return p && p->kind == PAN_WRITE; }
static const char *so_far(void) { return writes() ? brw_pan()->write->t : ""; }

static void made(void)
{
    top(); tick(); CHECK(find(I_HOME, HOME_MY) < 0, "M1 no playlist: no row on the opening page");
    list(2, 4); const uint32_t s0 = brl_it[0].key, s1 = brl_it[1].key, s2 = brl_it[2].key;
    xrr_brw_tag(0); on(1); xrr_brw_tag(0); on(2); xrr_brw_tag(0); brw_own_go(C_TAG); tick();
    CHECK(TAGS && brl_nit == 3, "M1 three songs on the TAG LIST"); draw("tags"); brw_menu_go(); to("Make a playlist of it"); draw("menu"); xrr_brw_push();
    CHECK(!strcmp(under(), "PLAYLIST 1"), "M2 Make a playlist of it: the first name is '%s'", under()); draw("names"); xrr_brw_back(); CHECK(!strcmp(under(), "Make a playlist of it"), "M2 BACK: the LIST MENU, same row"); xrr_brw_push();
    CHECK(press_("WARM UP") && !strcmp(brl_msg, "IN MY PLAYLISTS: WARM UP, 3 SONGS"), "M2 '%s'", brl_msg); draw("made"); CHECK(TAGS && brl_nit == 3 && brw_tag_count() == 3, "M2 the TAG LIST is still in view and keeps its songs");
    open_mine("WARM UP"); CHECK(MY && brl_nit == 3 && brl_it[0].key == s0 && brl_it[2].key == s2, "M3 on the opening page, MY PLAYLISTS, WARM UP: the three in their order"); draw("open");
    xrr_brw_sort(1); CHECK(brl_it[0].key == s1 && brl_it[1].key == s0 && V.cur == 1, "M3 SHIFT + turn moves the song, the cursor goes with it"); xrr_brw_sort(-1); CHECK(brl_it[0].key == s0 && V.cur == 0, "M3 and back");
    xrr_brw_sort(-1); CHECK(brl_it[0].key == s0, "M3 not past the end");
    menu("Move this song"); CHECK(brl_moving && !strcmp(brl_msg, "TURN TO MOVE, PUSH TO SET"), "M3b Move this song in the LIST MENU: in the hand"); xrr_brw_turn(1); CHECK(brl_it[1].key == s0 && V.cur == 1 && brl_moving, "M3b TURN moves it"); xrr_brw_back(); CHECK(!brl_moving && brl_it[0].key == s0 && V.cur == 0 && MY, "M3b BACK: where it was"); tick();
    xrr_brw_tag(0); tick(); CHECK(brw_tag_count() == 2 && brl_nit == 3, "M4 TAG TRACK means the TAG LIST here too"); xrr_brw_tag(0); tick(); CHECK(brw_tag_count() == 3, "M4 and again");
    on(1); CHECK(menu("Remove from the playlist") && brl_nit == 2 && brl_it[1].key == s2 && V.cur == 1, "M5 take a song off: '%s'", brl_msg);
    xrr_brw_back(); CHECK(V.lvl == L_LIST && V.cat == C_MY && !strcmp(name(V.cur), "WARM UP") && brl_it[V.cur].cnt == 2, "M5 BACK: MY PLAYLISTS"); draw("mine"); xrr_brw_back(); CHECK(V.lvl == L_SRC && brl_it[V.cur].key == HOME_MY, "M5 BACK: the page, on that row"); draw("home");

    list(2, 5); on(3); const uint32_t s3 = brl_it[3].key; brw_menu_go(); press_("Add to playlist"); CHECK(!strcmp(under(), "WARM UP"), "A1 Add to playlist: '%s', the last one used, is under the cursor", under()); draw("add"); xrr_brw_push(); tick();
    CHECK(!strcmp(brl_msg, "+ WARM UP") && V.cur == 3 && brw_my(0)->n == 3, "A1 PUSH: '%s', and the list stays where it is", brl_msg);
    menu("Add to playlist"); draw("add-in"); xrr_brw_push(); tick(); CHECK(!strcmp(brl_msg, "ALREADY IN WARM UP") && brw_my(0)->n == 3, "A2 once more: '%s'", brl_msg);
    menu("Add to playlist"); press_("New playlist"); CHECK(!strcmp(under(), "PLAYLIST 1"), "A3 New playlist: names"); xrr_brw_back(); CHECK(!strcmp(under(), "New playlist"), "A3 BACK: one step, not all"); xrr_brw_push(); press_("WARM UP 2");
    CHECK(brw_my_count() == 2 && row_of("WARM UP 2") == 1 && brw_my(1)->n == 1, "A3 a name that is taken gets a number"); open_mine("WARM UP 2"); CHECK(MY && brl_nit == 1 && brl_it[0].key == s3, "A3 with the song in it");
    CHECK(menu("Rename playlist") && press_("CLOSING") && !strcmp(V.ctxname, "CLOSING") && MY && row_of("CLOSING") == 1, "A4 another name: '%s'", brl_msg);
    menu("Rename playlist"); CHECK(!strcmp(under(), "Write a name"), "A6 for another name the cursor is on '%s'", under()); xrr_brw_push(); CHECK(writes() && !strcmp(so_far(), "CLOSING"), "A6 the letters, with the name it has"); draw("write");
    for (int i = 0; i < 7; i++) xrr_brw_back(); CHECK(writes() && !so_far()[0], "A6 BACK takes them away, one by one"); end_(); CHECK(writes() && !strcmp(V.ctxname, "CLOSING"), "A6 no letter is no name: '%s'", brl_msg);
    type_("WARM UP"); end_(); CHECK(writes() && !strcmp(so_far(), "WARM UP") && !strcmp(V.ctxname, "CLOSING"), "A6 a name that is taken: '%s', and the letters stay", brl_msg); draw("write-taken"); type_(" 7"); end_();
    CHECK(!writes() && !strcmp(V.ctxname, "WARM UP 7") && row_of("WARM UP 7") == 1 && MY, "A6 written: '%s'", brl_msg);
    menu("Rename playlist"); xrr_brw_push(); xrr_brw_turn(1); for (int i = 0; i < 9; i++) xrr_brw_back(); xrr_brw_back(); CHECK(!writes() && !strcmp(under(), "Write a name"), "A6 BACK with none left: the names again"); xrr_brw_back(); xrr_brw_back(); CHECK(!strcmp(V.ctxname, "WARM UP 7") && MY, "A6 and out, nothing changed");
    menu("Delete playlist"); CHECK(!strcmp(under(), "No, keep it"), "A5 Delete asks, and stands on No"); draw("delete"); xrr_brw_push(); CHECK(brw_my_count() == 2, "A5 No: kept"); menu("Delete playlist"); press_("Yes, delete it");
    CHECK(brw_my_count() == 1 && V.cat == C_MY && V.lvl == L_LIST, "A5 Yes: '%s', and the other playlists are in view", brl_msg);

    list(3, 2); on(0); const uint32_t other = brl_it[0].key; menu("Add to playlist"); xrr_brw_push(); tick(); open_mine("WARM UP"); CHECK(brl_nit == 4 && brl_it[3].key == other && brl_plays[3].src == 3, "B1 a song of the other stick in the same playlist");
    on(3); xrr_brw_load(0); CHECK(t_kind == 3 && t_id == other, "B1 it loads from there"); lib_swap(1, NULL); tick(); CHECK(brl_nit == 4 && brl_plays[3].gone && strcmp(name(3), ""), "B2 that stick is out: '%s' is still in it", name(3)); draw("stick-out");
    t_id = 0; xrr_brw_load(0); CHECK(!t_id, "B2 and does not load: '%s'", brl_msg);
    for (int i = 0; i < 6; i++) { const struct trk *t = &g_lib[0]->t[20 + i * 7]; H[5 - i] = (struct xrr_played){ .nr = (unsigned)i + 1, .at = (uint32_t)i * 300, .id = t->id, .kind = 2, .file = xrr_history_file(g_lib[0]->pool + t->path) }; }
    nh = 6; g_hg++; tick(); top(); tick(); enter(I_HOME, HOME_NOW); CHECK(HIST && brl_nit == 6, "B3 THIS SESSION"); menu("Make a playlist of it"); CHECK(!strcmp(under(), "SET 1"), "B3 the first name is '%s'", under()); xrr_brw_push(); tick(); draw("set");
    open_mine("SET 1"); CHECK(brl_nit == 6 && brl_it[0].key == g_lib[0]->t[20].id && brl_it[5].key == g_lib[0]->t[55].id, "B3 the set of tonight, from the first song to the last");
    top(); enter(I_SRC, 2); enter(I_CAT, C_TRACK); menu("Make a playlist of it"); xrr_brw_push(); tick(); CHECK(brw_my_of(brl_it ? brw_my(2)->id : 0)->n == MY_MOST, "B4 1,500 songs: the first %d, and it says so: '%s'", MY_MOST, brl_msg);
    lib_swap(1, stick(3, lib_make(3, NTRACKS, 7, 0))); tick();
}
static void files(void)
{
    steps(4000); CHECK(brw_my_state() == TAGS_OUT, "F1 no stick with the mods"); mine_page(); tick(); CHECK(!strncmp(brl_msg, "NOT SAVED", 9), "F1 '%s'", brl_msg); draw("not-saved");
    sh("mkdir -p usb1/sda usb2/sda && echo x > usb1/sda/ExtendRR.txt"); steps(12000);
    CHECK(brw_my_state() == TAGS_SAVED && sh("head -1 " LOGS "playlists.txt | grep -q '^ExtendRR PLAYLISTS 1 ' && cmp " LOGS "playlists.txt " LOGS "playlists-copy.txt"), "F2 saved, twice");
    CHECK(sh("! ls " LOGS " | grep -v '^playlists'"), "F2 nothing else is in the folder"); if (!sh("[ $(ls " LOGS "playlists | wc -l) -eq 3 ]")) sh("ls " LOGS "playlists");
    CHECK(sh("[ $(ls " LOGS "playlists | wc -l) -eq 3 ] && head -1 " LOGS "'playlists/WARM UP.m3u8' | grep -q '^#EXTM3U$'"), "F3 three files for the computer");
    CHECK(sh("[ $(grep -c '^../../Contents/' " LOGS "'playlists/WARM UP.m3u8') -eq 3 ] && [ $(grep -c '^# on the other stick: ' " LOGS "'playlists/WARM UP.m3u8') -eq 1 ]"), "F3 the way to 3 songs of this stick, and the one of the other by name");
    CHECK(sh("cp -R " LOGS "playlists before && touch -t 200001010000 " LOGS "playlists/*"), "-"); lib_swap(1, stick(3, lib_make(3, NTRACKS, 7, 0))); tick(); steps(9000); CHECK(sh("[ -z \"$(find " LOGS "playlists -name '*.m3u8' -newer before)\" ]"), "F4 a stick is read again: nothing is written that is there");
    sh("echo mine > " LOGS "playlists/own.m3u8; echo x > " LOGS "playlists/readme.txt"); mine_page(); on(row_of("SET 1")); menu("Rename playlist"); press_("PEAK TIME"); on(2); menu("Delete playlist"); press_("Yes, delete it"); steps(12000);
    CHECK(sh("cd " LOGS "playlists && [ -f 'PEAK TIME.m3u8' ] && [ -f 'WARM UP.m3u8' ] && [ -f own.m3u8 ] && [ -f readme.txt ] && [ $(ls | wc -l) -eq 4 ]"), "F5 another name and one deleted: their files go, others stay");
    char p[600]; snprintf(p, sizeof p, "MINE_AGAIN='%s' '%s'", w_dir, t_self); CHECK(!system(p), "F6 power off and on: they are there again");
    sh("rm -r before; mv usb1/sda away"); steps(9000); list(2, 5); on(9); menu("Add to playlist"); to("WARM UP"); xrr_brw_push(); tick(); CHECK(!strncmp(brl_msg, "NOT SAVED", 9) && brw_my(0)->n == 5, "F7 the stick is pulled: '%s', the song is in it", brl_msg);
    sh("mv away usb1/sda"); steps(12000); CHECK(sh("[ $(grep -c '^../../Contents/' " LOGS "'playlists/WARM UP.m3u8') -eq 4 ]"), "F7 it is in again: saved, for the computer too");
}
static int again(const char *dir)
{
    snprintf(w_dir, sizeof w_dir, "%s", dir); lib_swap(0, stick(2, big(2, 1500, 0))); steps(9000); xrr_brw_open(); tick(); open_mine("WARM UP");
    printf("     read again: %d playlists, '%s' with %u songs\n", brw_my_count(), V.ctxname, brl_nit);
    return brw_my_count() == 2 && brl_nit == 4 && row_of("PEAK TIME") >= 0 ? 0 : 1;
}
static void most(void)
{
    int n = brw_my_count(); list(2, 4);
    for (; n < 20; n++) { on(n % (int)brl_nit); menu("Add to playlist"); if (!strcmp(under(), "")) break; if (!press_("New playlist")) press_("PLAYLIST 1"); else xrr_brw_push(); tick(); }
    CHECK(brw_my_count() == MY_LISTS, "N1 no more than %d: '%s'", MY_LISTS, brl_msg); top(); T += 400; tick(); draw("home-many"); int seen = 0; for (int i = V.top; i < (int)brl_nit && i < V.top + BRW_ROWS; i++) seen += brl_it[i].type == I_SRC || brl_it[i].type == I_UP;
    CHECK(seen == 4 && brl_it[V.cur].type == I_SRC && count_type(I_HOME) == 3, "N1 USB1, USB2, TAG LIST and UP NEXT are in view, the cursor on the stick"); mine_page(); draw("mine-many");
    for (int i = 0; i < 700 && brw_my(0)->n < MY_MOST; i++) brw_my_song(brw_my(0)->id, 2, 100 + (uint32_t)i), brw_my_news();
    CHECK(brw_my_song(brw_my(0)->id, 2, 1300) == MY_FULL && brw_my(0)->n == MY_MOST, "N2 no more than %d songs in one", MY_MOST); steps(12000);
    CHECK(brw_my_state() == TAGS_SAVED && sh("[ $(grep -c '^../../Contents/' " LOGS "'playlists/WARM UP.m3u8') -ge 498 ]"), "N2 all of them saved");
}
/* the LIST MENU everywhere: the rows of test11 first, in its order, so each is as many turns down as there; the newer ones below */
static void order(void)
{
    static const char *const OLD[] = { "Sort by", "Search", "Jump", "More like it", "Fewer songs", "Show again", "Matches for", "Cover and details", "Whole list to Up Next", "Clear Up Next", "Stock list" };
    int bad = 0, newer = 0;
    for (int at = 0; at < 11; at++) {
        top(); T += 400;
        switch (at) {
        case 1: enter(I_SRC, 2); break;
        case 2: enter(I_SRC, 2); enter(I_CAT, C_TRACK); break;
        case 3: enter(I_SRC, 2); enter(I_CAT, C_PLAYLIST); break;
        case 4: list(2, 5); break;
        case 5: list(2, 5); xrr_brw_upnext(0); break;                    /* there is an UP NEXT to clear */
        case 6: brw_own_go(C_UP); break;
        case 7: brw_own_go(C_TAG); break;
        case 8: mine_page(); break;
        case 9: open_mine("WARM UP"); break;
        case 10: enter(I_HOME, HOME_NOW); break;
        }
        tick(); brw_menu_go(); for (int i = 0; i < 40; i++) xrr_brw_turn(-1);
        int last = -1, below = 0; const brw_panel *p = brw_pan();
        for (int i = 0; p && i < p->n; i++, xrr_brw_turn(1)) {
            int k = -1; p = brw_pan();
            for (int o = 0; o < 11; o++) if (!strcmp(under(), OLD[o])) k = o;
            if (k < 0) below++; else if (below || k <= last) { bad++; printf("     list %d: '%s' is too far down\n", at, under()); } else last = k;
        }
        if (last != 10) { bad++; printf("     list %d: no Stock list\n", at); }
        newer += below; brw_more_off();
    }
    CHECK(!bad && newer > 20, "O1 LIST MENU: the rows of test11 are where they were, on all lists; %d newer ones stand below them", newer); top();
}
static void fuzz(int n)
{
    int bad = 0; g_again_too = 0;
    for (int i = 0; i < n && !bad; i++) {
        switch (rnd(12)) {
        case 0: case 1: case 2: { static const int S[] = { 1, -1, 1, -1, 3, -3, 40, -40 }; T += rnd(2) ? 400 : 20; xrr_brw_turn(S[rnd(8)]); break; }
        case 3: case 4: case 5: xrr_brw_push(); break;
        case 6: if (xrr_brw_back()) xrr_brw_open(); break;
        case 7: { static const char *const W[] = { "Add to playlist", "Make a playlist of it", "Rename playlist", "Delete playlist", "Remove from the playlist" }; menu(W[rnd(5)]); break; }
        case 8: if (rnd(2)) mine_page(); else xrr_brw_sort(rnd(2) ? 1 : -3); break;
        case 9: if (!rnd(5)) { const int k = (int)rnd(2); lib_swap(k, !rnd(3) ? NULL : stick(2 + k, big(2 + k, 100 + rnd(900), rnd(9)))); } break;
        case 10: xrr_brw_tag(0); if (!rnd(4)) xrr_brw_upnext((int)rnd(2)); break;
        case 11: if (!rnd(9)) { if (rnd(2)) sh("mv usb1/sda away 2>/dev/null"); else sh("mv away usb1/sda 2>/dev/null"); } brw_my_step(t_file += 1000); break;
        }
        if (rnd(3)) tick();
        if (!rnd(4)) draw(NULL);
        if (V.cur < 0 || (brl_nit && V.cur >= (int)brl_nit) || V.top < 0 || (brl_nit && (V.cur < V.top || V.cur >= V.top + BRW_ROWS))) { bad = i + 1; printf("     after %d: cur %d top %d of %u, level %d cat %d\n", i, V.cur, V.top, brl_nit, V.lvl, V.cat); }
        if (!rnd(40)) { for (int b = 0; b < 40 && (V.lvl > L_SRC || brw_pan()); b++) xrr_brw_back(); if (V.lvl > L_SRC) { bad = i + 1; printf("     after %d: BACK does not lead home (level %d cat %d)\n", i, V.lvl, V.cat); } }
    }
    CHECK(!bad, "Z1 %d random keys, sticks that come and go: the cursor is on the screen, and BACK always leads to the page", n);
    sh("mv away usb1/sda 2>/dev/null"); steps(90000); CHECK(brw_my_state() == TAGS_SAVED, "Z2 and at the end it is saved");
}
int main(int argc, char **argv)
{
    extern const xrr_module xrr_mod_keys; xrr_mod_keys.init(); xrr_keys_set(1); t_tags = 1; t_self = argv[0]; (void)argc; (void)w_usb;
    if (getenv("SEED")) t_x = (uint32_t)atoi(getenv("SEED")) * 2654435761u + 1;
    if (getenv("MINE_AGAIN")) return again(getenv("MINE_AGAIN"));
    if (getenv("MINE_NIGHT")) return night(getenv("MINE_NIGHT"), getenv("MINE_DO"));
    snprintf(w_dir, sizeof w_dir, "%s/mine.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp"); if (!mkdtemp(w_dir)) return 1;
    lib_swap(0, stick(2, big(2, 1500, 0))); lib_swap(1, stick(3, lib_make(3, NTRACKS, 7, 0))); xrr_brw_open(); tick(); draw(NULL);
    made(); order(); files(); most(); two_sticks(); same_row(); searches();
    CHECK(!g_bad, "Y1 every picture is the same drawn from nothing");
    fuzz(getenv("FUZZ") ? atoi(getenv("FUZZ")) : 4000);
    race(getenv("RACE") ? atoi(getenv("RACE")) : 500);
    for (int i = 0; i < MAX_LIBS; i++) lib_swap(i, NULL);
    tick(); draw(NULL); char p[260]; snprintf(p, sizeof p, "rm -r '%s'", w_dir); if (system(p)) { }
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
