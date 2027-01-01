/* host_tagpage_test.c -- ExtendRR: the page TAG LIST in our song list and its two keys (src/mods/browse/taglist_page.c, taglist.c, and
 * what they need of browser.c). Its file: host_taglist_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Made-up libraries. TAGPAGE_PICS=<folder> writes the pictures (raw RGB565, 800 x 310); SEED=n FUZZ=n: other random keys, and how many.
 */
#include <ctype.h>
#include <time.h>
#include "../src/mods/browse/browse_int.h"
#include "../src/mods/browse/brw_look.h"
#include "../src/platform/input.h"
#include "../src/platform/media.h"
#include "../src/mods/browse/browser_mixes.c"
#include "../src/mods/browse/browser.c"
#include "../src/mods/browse/browser_list.c"
#include "../src/mods/browse/browser_press.c"
#include "../src/mods/browse/find.h"
#include "mixlist_tracks.h"
#define PICS "TAGPAGE_PICS"
#define BRW_LIB_MORE
#include "browser_fake.h"
#include "songlist_lib.h"
#include "../src/platform/stockui.h"
#include "../src/ask/warn.h"
#include "../src/mods/pagelights/pagelights.h"

extern xrr_onkey_fn t_onkey; extern int t_keys, t_tap[3], t_left, t_stock, t_can, t_stick[2], t_tag_state, t_tag_why;
int xrr_brw_tags_on(void);
unsigned xrr_history_gen(void) { return 1; }
int xrr_history(struct xrr_played *o, int cap) { (void)o; (void)cap; return 0; }

static uint32_t t_x = 1;
static uint32_t rnd(uint32_t n) { t_x ^= t_x << 13; t_x ^= t_x >> 17; t_x ^= t_x << 5; return t_x % n; }
static void tick(void) { T += 50; xrr_brw_tick(); }
static const char *name(int i) { return i < (int)brl_nit ? brl_sp + brl_it[i].name : ""; }
static uint32_t cur(void) { return V.cur < (int)brl_nit ? brl_it[V.cur].key : 0; }
static void on(int i) { xrr_brw_turn(-9999); if (V.cur < i) xrr_brw_turn(i - V.cur); while (V.cur > i) { T += 400; xrr_brw_turn(-1); } }      /* a spin up stops at the first stick (home.h) */
static void top(void) { brw_more_off(); for (int i = 0; i < 40 && (V.lvl > L_SRC || brw_find_types()); i++) xrr_brw_back(); }
static int find(uint32_t key) { for (int i = 0; i < (int)brl_nit; i++) if (brl_it[i].key == key) return i; return -1; }
static void enter(uint32_t key) { on(find(key)); xrr_brw_push(); }
static void cat(int kind, int c) { top(); enter((uint32_t)kind); enter((uint32_t)c); tick(); }
static int msg(const char *t) { return !strcmp(brl_msg, t); }
static void key(unsigned id, unsigned op) { static const uint8_t b[16]; if (t_onkey) t_onkey(id, 1, op, b); }
/* the two keys as the menu passes them on: on the press */
static void down(unsigned id) { key(id, RRP_OP_DOWN); if (id == RRP_KEY_TAGTRACK) xrr_brw_tag(0); else xrr_brw_upnext(0); }
static void hold(unsigned id, long ms) { down(id); for (long t = 0; t < ms; t += 50) tick(); key(id, RRP_OP_UP); tick(); }
static void tap(unsigned id) { hold(id, 100); }
#define TRACK_ RRP_KEY_TAGTRACK
#define LIST_ RRP_KEY_TAGLIST
static int menu_to(const char *row)              /* the LIST MENU's cursor on that row */
{
    for (int i = 0; i < 40; i++) xrr_brw_turn(-1);
    for (int i = 0; i < 40; i++) { const brw_panel *p = brw_pan(); if (!p || p->kind != PAN_MENU) return 0; if (!strcmp(p->row[p->cur - p->top].text, row)) return 1; xrr_brw_turn(1); }
    return 0;
}
static int menu_has(const char *row) { brw_menu_go(); int r = menu_to(row); brw_more_off(); return r; }
static int tags(void) { static struct xrr_played o[TAG_MAX]; tag_set f = { .song = o }; return brw_tag_get(&f); }
static int queue(void) { brw_up_news(0); return brw_up_count(); }
static int twice(void) { for (int i = 0; i < brw_tag_count(); i++) for (int k = 0; k < i; k++) if (brw_tag_alike(brw_tag_at(i), brw_tag_at(k))) return 1; return 0; }

static void keys_test(void)
{
    cat(2, C_TRACK); draw("songs");
    on(3); const uint32_t a = cur(); tap(TRACK_); CHECK(tags() == 1 && !queue() && msg("+ TAGGED"), "K1 TAG TRACK: + TAGGED, and nothing on UP NEXT"); draw("tagged");
    tap(TRACK_); CHECK(tags() == 0 && msg("REMOVED FROM TAG LIST"), "K2 once more: removed"); draw("removed");
    down(TRACK_); CHECK(tags() == 0, "K3 while it is pressed nothing is decided"); for (int i = 0; i < 10; i++) tick(); CHECK(queue() == 1 && msg("ADDED TO UP NEXT"), "K3 held: UP NEXT, before it is let go"); for (int i = 0; i < 20; i++) tick(); key(TRACK_, RRP_OP_UP); tick(); CHECK(tags() == 0 && queue() == 1, "K4 and only once, and not the tag list too"); draw("queued");
    hold(TRACK_, 600); CHECK(queue() == 0 && msg("REMOVED FROM UP NEXT"), "K5 held once more: off UP NEXT");
    down(TRACK_); key(TRACK_, RRP_OP_UP); down(TRACK_); key(TRACK_, RRP_OP_UP); tick(); CHECK(tags() == 0, "K6 two taps faster than the menu looks: on and off");
    down(TRACK_); key(TRACK_, RRP_OP_UP); for (int i = 0; i < 30; i++) tick(); CHECK(tags() == 1, "K7 a tap is a tap, however late it is looked at"); tap(TRACK_);
    on(5); tap(TRACK_); on(3); tap(TRACK_); on(9); tap(TRACK_); cat(3, C_TRACK); on(2); const uint32_t b = cur(); tap(TRACK_); CHECK(tags() == 4 && brw_tag_at(3)->id == b && brw_tag_at(3)->kind == 3 && brw_tag_at(1)->id == a, "K8 songs of both sticks, in the order they came"); draw("other-stick");
    /* the list */
    cat(2, C_PLAYLIST); xrr_brw_push(); tick(); on(1); const struct brw_place was = V; const uint32_t at = cur();
    tap(LIST_); CHECK(TAGS && brl_nit == 4 && brl_it[1].key == a && brl_plays[3].src == 3 && !brl_plays[3].gone, "K9 TAG LIST: the list"); draw("list");
    { char turn[24], push[24]; xrr_brw_shift_says(turn, push); CHECK(!strcmp(turn, "move the song"), "K10 the sheet under SHIFT says what turning does"); }
    tap(LIST_); CHECK(V.lvl == was.lvl && V.cat == was.cat && V.cur == was.cur && cur() == at, "K11 once more: back where it was");
    tap(LIST_); xrr_brw_back(); CHECK(V.lvl == was.lvl && V.cat == was.cat && cur() == at, "K12 BACK does the same");
    hold(LIST_, 900); CHECK(UP, "K13 held: UP NEXT"); draw("upnext-empty"); xrr_brw_back(); CHECK(V.lvl == was.lvl && V.cat == was.cat && cur() == at, "K14 and BACK is one step, to where it was");
    hold(LIST_, 900); tap(LIST_); CHECK(TAGS, "K15 from UP NEXT to the tag list"); tap(LIST_); CHECK(V.lvl == was.lvl && cur() == at, "K16 and back where it all began");
    /* load, remove */
    tap(LIST_); on(3); xrr_brw_load(1); CHECK(t_id == b && t_kind == 3 && t_deck == 1, "K17 LOAD 2 on a song of the other stick"); on(0); xrr_brw_load(0); CHECK(t_kind == 2 && t_deck == 0 && t_id == brl_it[0].key && tags() == 4, "K18 LOAD 1 too, and a song that was loaded stays on the list");
    on(1); tap(TRACK_); CHECK(tags() == 3 && find(a) < 0 && msg("REMOVED FROM TAG LIST") && V.cur == 1, "K19 TAG TRACK there takes it off, the cursor stays"); draw("list-off");
    hold(TRACK_, 600); CHECK(queue() == 1 && tags() == 3, "K20 held there: to UP NEXT, and it stays tagged"); hold(TRACK_, 600);
    /* move */
    on(0); const uint32_t first = cur(); const uint32_t second = brl_it[1].key; xrr_brw_sort(1); CHECK(brl_it[0].key == second && brl_it[1].key == first && V.cur == 1, "K21 SHIFT + turn: the song goes down, the cursor with it"); draw("moved"); xrr_brw_sort(5); CHECK(V.cur == 2 && cur() == first, "K22 not past the end"); xrr_brw_sort(-9); CHECK(V.cur == 0 && cur() == first && brl_it[1].key == second, "K23 and to the top again");
    top(); CHECK(find(1) > 0 && !strcmp(name(find(1)), "TAG LIST") && brl_it[find(1)].cnt == 3, "K24 the list has a row under SONGS, with how many"); draw("rows"); enter(1); CHECK(TAGS, "K25 PUSH opens it"); xrr_brw_back(); CHECK(V.lvl == L_SRC && cur() == 1, "K26 BACK: on its row again");
    /* all of a playlist */
    cat(2, C_PLAYLIST); int p = -1; for (int i = 0; i < (int)brl_nit && p < 0; i++) if (brl_it[i].type == I_PLAYLIST && brl_it[i].cnt > 2 && brl_it[i].cnt < 60) p = i;
    if (p >= 0) { const int n = tags(), c = (int)brl_it[p].cnt; on(p); const uint32_t k = cur(); tap(TRACK_); CHECK(tags() > n && tags() <= n + c && V.lvl == L_LIST && cur() == k && !twice(), "K27 a playlist: all of it, none twice, and it stays there"); const int m = tags(); tap(TRACK_); CHECK(tags() == m && msg("ALL SONGS ARE ALREADY TAGGED"), "K28 once more: nothing is taken off"); }
    else CHECK(0, "K27 no playlist to try");
    top(); on(0); tap(TRACK_); CHECK(msg("CHOOSE A SONG FIRST"), "K29 on a stick's row: said");
}
static void menu_test(void)
{
    cat(2, C_TRACK); on(20); const uint32_t k = cur(); const int n = tags();
    CHECK(menu_has("To Up Next") && menu_has("Open Up Next") && menu_has("Whole list to TAG LIST") && !menu_has("Clear TAG LIST"), "M1 the LIST MENU has the rows of it");
    brw_menu_go(); menu_to("To Up Next"); draw("menu"); xrr_brw_push(); tick(); CHECK(queue() == 1 && brw_up(0)->id == k && tags() == n, "M2 to UP NEXT from there");
    brw_menu_go(); menu_to("Open Up Next"); xrr_brw_push(); tick(); CHECK(UP, "M3 UP NEXT from there"); CHECK(!menu_has("To Up Next") && !menu_has("Open Up Next"), "M4 where these rows are not"); xrr_brw_back(); CHECK(V.cat == C_TRACK && cur() == k, "M5 and back");
    tap(LIST_); CHECK(menu_has("Clear TAG LIST") && menu_has("Move this song") && !menu_has("Whole list to TAG LIST"), "M6 on the list itself: clear, move");
    { on(0); const uint32_t first = cur(), next = brl_it[1].key; brw_menu_go(); menu_to("Move this song"); xrr_brw_push(); tick(); CHECK(!brw_pan() && brl_moving && msg("TURN TO MOVE, PUSH TO SET"), "M6b Move this song: it is in the hand, as in UP NEXT"); draw("hand");
      xrr_brw_turn(1); tick(); CHECK(brl_moving && brl_it[0].key == next && brl_it[1].key == first && V.cur == 1 && msg("TURN TO MOVE, PUSH TO SET"), "M6c TURN moves it"); t_id = 0; xrr_brw_push(); tick(); CHECK(!brl_moving && !brl_msg[0] && !t_id && cur() == first && V.cur == 1, "M6d PUSH sets it down and loads nothing");
      brw_menu_go(); menu_to("Move this song"); xrr_brw_push(); xrr_brw_turn(-1); xrr_brw_turn(1); xrr_brw_turn(-1); CHECK(V.cur == 0 && cur() == first, "M6e back up"); CHECK(!xrr_brw_back() && !brl_moving && V.cur == 1 && cur() == first && brl_it[0].key == next && TAGS, "M6f BACK: where it was picked up, and still in the list");
      brw_menu_go(); menu_to("Move this song"); xrr_brw_push(); tap(LIST_); CHECK(!brl_moving && !TAGS, "M6g TAG LIST with one in the hand: down, and out of the list"); tap(LIST_); on(1); xrr_brw_sort(-1); CHECK(cur() == first && V.cur == 0, "M6h as it was"); }
    brw_menu_go(); menu_to("Clear TAG LIST"); draw("menu-list"); xrr_brw_push(); const brw_panel *p = brw_pan(); CHECK(p && p->kind == PAN_MENU && !strcmp(p->row[p->cur - p->top].text, "No, keep them") && tags() == n, "M7 clear asks first, and the knob is on No"); draw("clear");
    xrr_brw_push(); tick(); CHECK(tags() == n && TAGS, "M8 No: all there"); brw_menu_go(); menu_to("Clear TAG LIST"); xrr_brw_push(); xrr_brw_back(); tick(); CHECK(tags() == n, "M9 BACK: all there"); brw_more_off();
    brw_menu_go(); menu_to("Clear TAG LIST"); xrr_brw_push(); menu_to("Yes, clear the list"); xrr_brw_push(); tick(); CHECK(tags() == 0 && TAGS && !brl_nit && queue() == 1, "M10 Yes: empty, and UP NEXT is as it was"); draw("empty");
    t_tag_state = 3; tick(); draw("empty-out"); t_tag_state = 1; CHECK(!menu_has("Clear TAG LIST"), "M11 nothing to clear, no row"); tap(LIST_);
    brw_menu_go(); menu_to("Whole list to TAG LIST"); xrr_brw_push(); tick(); CHECK(tags() == TAG_MAX && strstr(brl_msg, "TAG LIST IS FULL"), "M12 1,500 songs: 500 of them, and it says that full"); draw("full");
    tap(LIST_); CHECK((int)brl_nit == tags(), "M13 all of them in the list"); on(499); draw("list-500");
}
static void sticks_test(void)
{
    brw_tag_clear(); cat(2, C_TRACK); on(4); tap(TRACK_); on(6); tap(TRACK_); cat(3, C_TRACK); on(1); tap(TRACK_); on(8); tap(TRACK_); tap(LIST_); on(2); const uint32_t k = cur(); draw("both");
    lib_swap(1, NULL); tick(); CHECK(brl_nit == 4 && brl_plays[2].gone == 1 && !brl_plays[0].gone && cur() == k, "S1 a stick goes out: its songs stay, marked"); draw("one-out"); t_id = 0; xrr_brw_load(0); CHECK(!t_id && msg("THE STICK WITH THIS SONG IS OUT"), "S2 LOAD says why not"); draw("one-out-load");
    xrr_brw_sort(-1); CHECK(V.cur == 1 && cur() == k, "S3 it can be moved"); hold(TRACK_, 600); CHECK(queue() == 1 && tags() == 4, "S4 but not queued"); tap(TRACK_); CHECK(tags() == 3 && find(k) < 0, "S5 and taken off");
    lib_swap(0, NULL); tick(); CHECK(brl_nit == 3 && brl_plays[0].gone && brl_plays[2].gone, "S6 both out: the list is there"); draw("both-out"); top(); CHECK(find(1) >= 0, "S7 and its row, without any stick"); draw("rows-out"); enter(1); CHECK(TAGS && brl_nit == 3, "S8 it opens");
    lib_swap(1, big(3, 1500, 1)); tick(); CHECK(brl_nit == 3 && !brl_plays[0].gone && brl_plays[0].src == 3, "S9 the first stick in the other slot, read anew: its songs are there"); on(0); t_id = 0; xrr_brw_load(1); CHECK(t_id && t_kind == 3, "S10 and load from it"); draw("other-slot");
    lib_swap(0, big(2, 7400, 0)); tick(); tap(LIST_);
    /* opened from the decks */
    xrr_brw_open(); xrr_brw_upnext(1); tick(); CHECK(TAGS, "S11 TAG LIST on the decks: the list"); CHECK(xrr_brw_back() == 1, "S12 BACK closes our list again"); xrr_brw_open(); xrr_brw_upnext(1); tick(); CHECK(xrr_brw_upnext(0) == 1, "S13 and so does TAG LIST");
    top();
}
/* TAG TRACK with no list open */
int xrr_tag_deck_key(void);
static int t_play = 1, t_active; static char t_words[40], t_plain[80]; static int t_side;
int rrp_stock_play_screen(void) { return t_play; }
int rrp_stock_active_deck(void) { return t_active; }
int xrr_warn_say(const struct xrr_warn *w) { snprintf(t_words, sizeof t_words, "%s", w->words); snprintf(t_plain, sizeof t_plain, "%s", w->plain ? w->plain : ""); t_side = w->deck; if (strlen(w->words) > 28 || strlen(t_plain) > 62) { fails++; printf("FAIL too long for a message: %s / %s\n", w->words, t_plain); } return 1; }
static int t_hands; static uint32_t t_on3;       /* the hands are on deck 3, with this song */
int xrr_deckc_hands_song(int *kind, uint32_t *id) { *kind = 3; *id = t_on3; return t_hands; }
static void deck_test(void)
{
    brw_tag_clear(); cat(3, C_TRACK); on(7); const uint32_t k = cur(); char want[70]; snprintf(want, sizeof want, "%.62s", name(7)); top();
    brw_tag_deck(); D[0].st = 1; D[0].id = 0; D[1].st = 5; D[1].id = k; D[1].kind = 3; t_active = 1;
    CHECK(xrr_tag_deck_key() == 1 && !tags(), "D1 TAG TRACK on the decks is ours; the key thread only notes it"); brw_tag_deck(); tick(); CHECK(tags() == 1 && brw_tag_at(0)->id == k && brw_tag_at(0)->kind == 3 && !strcmp(t_words, "+ TAGGED") && !strcmp(t_plain, want) && t_side == 2, "D2 the song on deck 2: '%s', '%s'", t_words, t_plain);
    brw_tag_deck(); CHECK(tags() == 1, "D3 once"); xrr_tag_deck_key(); brw_tag_deck(); CHECK(tags() == 0 && !strcmp(t_words, "REMOVED FROM TAG LIST"), "D4 once more takes it off: '%s'", t_words);
    t_active = 0; xrr_tag_deck_key(); brw_tag_deck(); CHECK(tags() == 0 && !strcmp(t_words, "NO SONG TO TAG") && t_side == 1, "D5 DECK 1/2 was pressed, and deck 1 is empty: '%s'", t_words);
    D[0].st = 5; D[0].id = 77; D[0].kind = 1; xrr_tag_deck_key(); brw_tag_deck(); CHECK(tags() == 0 && !strcmp(t_words, "CANNOT TAG THIS SONG"), "D6 a song that is not from a stick: '%s'", t_words);
    t_hands = 1; t_on3 = k; xrr_tag_deck_key(); brw_tag_deck(); CHECK(tags() == 1 && brw_tag_at(0)->id == k && !strcmp(t_words, "+ TAGGED") && t_side == 3, "D6b the hands are on deck 3: its song, and the message says 3"); xrr_tag_deck_key(); brw_tag_deck();
    t_on3 = 0; xrr_tag_deck_key(); brw_tag_deck(); CHECK(!tags() && !strcmp(t_words, "NO SONG TO TAG") && t_side == 3, "D6c and it is empty: 3 again"); t_hands = 0;
    t_play = 0; CHECK(!xrr_tag_deck_key(), "D7 another page of the player's: its key"); t_play = -1; CHECK(!xrr_tag_deck_key(), "D8 not known which page: its key"); t_play = 1;
    t_tags = 0; brw_tag_deck(); CHECK(!xrr_tag_deck_key(), "D9 tag_list = stock: its key"); t_tags = 1; brw_tag_deck(); D[0].id = D[1].id = 0; D[0].st = D[1].st = 1;
}
static void off_test(void)
{
    const int n = tags(); t_tags = 0; cat(2, C_TRACK); on(11); const int q = queue(); tap(TRACK_); CHECK(tags() == n && queue() == q + 1 && msg("ADDED TO UP NEXT"), "O1 tag_list = stock: TAG TRACK is for UP NEXT, at once"); draw("off");
    tap(LIST_); CHECK(UP, "O2 and TAG LIST opens it"); tap(LIST_); CHECK(!menu_has("Open Up Next") && !menu_has("Whole list to TAG LIST"), "O3 no rows of it in the LIST MENU"); top(); CHECK(find(1) < 0, "O4 nor under SONGS"); CHECK(!xrr_brw_tags_on(), "O5 nor on the sheet under SHIFT"); t_tags = 1; tick(); CHECK(tags() == n, "O6 on again: the list is as it was");
}
static void fuzz(int most)
{
    int bad = 0, libs = 0; brw_tag_clear(); xrr_brw_open();
    for (int i = 0; i < most && !bad; i++) {
        const uint32_t what = rnd(24); if (getenv("SHOW") && i > atoi(getenv("SHOW"))) printf("%d: %u  lvl %d cat %d rows %u\n", i, what, V.lvl, V.cat, brl_nit);
        switch (what) {
        case 0: case 1: case 2: xrr_brw_turn((int)rnd(9) - 4); break;
        case 3: case 4: case 5: tap(TRACK_); break;
        case 6: hold(TRACK_, 300 + rnd(500)); break;
        case 7: case 8: tap(LIST_); break;
        case 9: hold(LIST_, 300 + rnd(700)); break;
        case 10: case 11: xrr_brw_push(); break;
        case 12: case 13: xrr_brw_back(); break;
        case 14: xrr_brw_sort((int)rnd(5) - 2); break;
        case 15: brw_menu_go(); break;
        case 16: xrr_brw_load((int)rnd(2)); break;
        case 17: down(rnd(2) ? TRACK_ : LIST_); if (rnd(2)) key(rnd(2) ? TRACK_ : LIST_, RRP_OP_UP); break;
        case 18: if (!rnd(30)) { const int s = (int)rnd(2); lib_swap(s, rnd(4) ? big(2 + s, 200 + 300 * rnd(3), rnd(3)) : NULL); libs++; } break;
        case 19: if (!rnd(20)) brw_tag_clear(); break;
        case 20: t_tag_state = (int)rnd(7); t_tag_why = (int)rnd(3); break;
        case 21: if (!rnd(40)) t_tags = !t_tags; break;
        case 22: xrr_brw_upnext(1); break;
        default: tick();
        }
        if (V.cur < 0 || (brl_nit && V.cur >= (int)brl_nit) || (TAGS && brl_nit > TAG_MAX)) bad = 1;
        if (!(i % 50)) bad |= twice();
        tick(); if (TAGS) { if ((int)brl_nit != brw_tag_count()) bad = 2; for (int k = 0; k < (int)brl_nit && !bad; k++) if (brl_plays[k].nr != brw_tag_at(k)->nr) bad = 3; }
        if (!rnd(6)) draw(NULL);
        if (bad) printf("     step %d: %d, %u rows, %d songs, msg %s, tags %d\n", i, bad, brl_nit, brw_tag_count(), brl_msg, t_tags);
    }
    t_tags = 1; CHECK(!bad, "Z1 %d random keys, %d sticks in and out: the page is the list, none twice", most, libs);
}

/* which buttons light for what the list shows; the lamps themselves: host_pagelights_test.c */
static void lamps_test(void)
{
    top(); CHECK(xrr_brw_page() == PL_BROWSE, "L1 the first page, with both sticks on it: BROWSE alone");
    enter(2); CHECK(xrr_brw_page() == (PL_BROWSE | PL_USB1), "L2 the stick in USB 1: BROWSE and USB 1"); enter(C_TRACK); CHECK(xrr_brw_page() == (PL_BROWSE | PL_USB1), "L3 its songs too");
    cat(3, C_PLAYLIST); CHECK(xrr_brw_page() == (PL_BROWSE | PL_USB2), "L4 the playlists of USB 2: BROWSE and USB 2");
    cat(3, C_TRACK); brw_info_switch(); CHECK(brw_info_shown() && xrr_brw_page() == (PL_BROWSE | PL_USB2 | PL_INFO), "L5 the details over them: INFO as well");
    tap(LIST_); CHECK(TAGS && xrr_brw_page() == (PL_TAGLIST | PL_INFO), "L6 and over TAG LIST"); for (int i = 0; i < 3 && brw_info_shown(); i++) brw_info_switch();
    CHECK(!brw_info_shown() && xrr_brw_page() == PL_TAGLIST, "L7 TAG LIST: that lamp alone, its songs are of both sticks"); tap(LIST_); CHECK(xrr_brw_page() == (PL_BROWSE | PL_USB2), "L8 back in the list: as before");
    brw_info_switch(); const unsigned rows = brl_nit; brl_nit = 0; const int none = xrr_brw_page(); brl_nit = rows;
    CHECK(none == (PL_BROWSE | PL_USB2) && xrr_brw_page() == (PL_BROWSE | PL_USB2 | PL_INFO), "L11 no row, no details on the screen: INFO is dark, though it is switched on");
    cat(3, C_FIND); const unsigned found = brl_nit; brl_nit = 5; const int letters = xrr_brw_page(); brl_nit = found; CHECK(brw_find_types() && brw_info_shown() && letters == (PL_BROWSE | PL_USB2), "L12 nor are they under the letters of SEARCH"); while (brw_info_shown()) brw_info_switch(); cat(3, C_TRACK);
    hold(LIST_, 900); CHECK(UP && xrr_brw_page() == PL_TAGLIST, "L9 UP NEXT: TAG LIST's lamp"); xrr_brw_back();
    cat(2, C_HIST); const struct brw_place was = V; V.cat = C_HIST; V.ctx = HIST_NOW; V.lvl = L_TRK; CHECK(HIST && xrr_brw_page() == PL_BROWSE, "L10 the songs of this session, of both sticks: BROWSE, no stick"); V = was; top();
}

int main(void)
{
    extern const xrr_module xrr_mod_keys; xrr_mod_keys.init(); xrr_keys_set(1);
    if (getenv("SEED")) t_x = (uint32_t)atoi(getenv("SEED")) * 2654435761u + 1;
    t_tags = 1; brw_keys_init(); g_again_too = 1;
    lib_swap(0, big(2, 1500, 0)); lib_swap(1, big(3, 700, 0)); xrr_brw_open(); tick(); draw("open");
    keys_test(); menu_test(); lamps_test(); sticks_test(); deck_test(); off_test();
    CHECK(!g_bad, "Y1 every picture is the same drawn from nothing");
    fuzz(getenv("FUZZ") ? atoi(getenv("FUZZ")) : 20000);
    CHECK(!g_bad, "Y2 also those of the random keys");
    for (int i = 0; i < MAX_LIBS; i++) lib_swap(i, NULL);
    tick(); T += 70000; tick(); draw(NULL);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
