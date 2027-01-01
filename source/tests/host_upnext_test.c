/* host_upnext_test.c -- ExtendRR: host test of UP NEXT (upnext.c) and of its list and marks in the MODS browser,
 * with both looks, on made-up libraries that come and go.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * When a song counts as played is host_setlist_test.c's job; here that list is made up. The last part does it all at
 * once on four threads, for ThreadSanitizer. UP_PICS=<folder> writes the pictures.
 */
#include <stdarg.h>
#include "../src/mods/browse/browse_int.h"
#include "../src/mods/browse/brw_look.h"
#include "../src/mods/browse/browser_mixes.c"
#include "../src/mods/browse/browser.c"
#include "../src/mods/browse/browser_list.c"
#include "../src/mods/browse/browser_press.c"
#include "../src/mods/browse/upnext.c"
#include "mixlist_tracks.h"
#define PICS "UP_PICS"
#include "browser_fake.h"

/* ------------------------- the set list's part, made up --------------------- */
static struct xrr_played t_h[HIST_MAX]; static int t_n; static unsigned t_gen, t_nr;      /* the oldest first */
static pthread_mutex_t t_mx = PTHREAD_MUTEX_INITIALIZER;
unsigned xrr_history_gen(void) { return __atomic_load_n(&t_gen, __ATOMIC_ACQUIRE); }
int xrr_history(struct xrr_played *o, int cap)
{
    pthread_mutex_lock(&t_mx); int n = t_n < cap ? t_n : cap;
    for (int i = 0; i < n; i++) o[i] = t_h[t_n - 1 - i];
    pthread_mutex_unlock(&t_mx); return n;
}
static void play(int kind, uint32_t id, uint32_t song)           /* song: which one it is, whatever its number */
{
    struct xrr_played p = { .nr = ++t_nr, .at = t_nr * 200, .id = id, .bpm_x10 = 1255, .kind = (uint8_t)kind }; char f[80];
    const struct track *s = &TRACKS[song % NTRACKS];
    snprintf(f, sizeof f, "/media/usb9/sda1/Contents/x/%u.mp3", (unsigned)song); p.file = id ? xrr_history_file(f) : 0;
    snprintf(p.title, sizeof p.title, "%s", s->title); snprintf(p.artist, sizeof p.artist, "%s", s->artist); snprintf(p.key, sizeof p.key, "%s", s->key);
    pthread_mutex_lock(&t_mx);
    if (t_n == HIST_MAX) memmove(t_h, t_h + 1, sizeof t_h[0] * (size_t)--t_n);
    t_h[t_n++] = p;
    pthread_mutex_unlock(&t_mx); __atomic_add_fetch(&t_gen, 1, __ATOMIC_RELEASE);
}

/* ---------------------------------- helpers -------------------------------- */
static int tick(void) { T += 50; return xrr_brw_tick(); }
static const char *name(int i) { return i < (int)brl_nit ? brl_sp + brl_it[i].name : ""; }
static const char *song(int i) { return TRACKS[i % NTRACKS].title; }
static void top(void) { while (V.lvl > L_SRC || brl_moving) xrr_brw_back(); }
static void tracks(int kind) { top(); xrr_brw_turn(-99); while (brl_it[V.cur].key != (uint32_t)kind) xrr_brw_turn(1); xrr_brw_push(); xrr_brw_turn(-99); xrr_brw_push(); }
/* the cursor on category c, from wherever it is on that page */
static void on_cat(int c) { for (int i = 0; i < (int)brl_nit; i++) if (brl_it[i].type == I_CAT && (int)brl_it[i].key == c) { xrr_brw_turn(-99); while (V.cur < i) xrr_brw_turn(1); return; } xrr_brw_turn(99); }
static void pick(void) { if (brl_moving) xrr_brw_push(); else brw_move_go(); }        /* the LIST MENU's row, and PUSH then */
static void queue(void) { top(); xrr_brw_turn(99); xrr_brw_push(); }
static void on(int i) { xrr_brw_turn(-999); xrr_brw_turn(i); }
static void deck(int d, int kind, uint32_t id, uint32_t st) { D[d].st = st; D[d].kind = kind; D[d].id = id; T += 250; }
static int t_next, t_nexts;                      /* NEXT on UP NEXT's own screen is not what the other modules get / how often compared */
static const uint8_t *places(void)
{
    static brw_now b; upnext_song s;
    b = (brw_now){ .v = &V, .it = brl_it, .n = (int)brl_nit, .hist = HIST ? brl_plays : NULL, .up = UP ? brl_plays : NULL, .mark_kind = g_mark_kind, .mark = g_mark };
    brw_up_rows(&b, brl_seen_gen);
    unsigned first = xrr_upnext_first(&s) ? s.nr : 0, on = 0;
    for (int i = 0; UP && i < BRW_ROWS; i++) if (b.place[i] == PLACE_NEXT) on = brl_plays[V.top + i].nr;
    if (UP && !brl_moving && brl_nit <= BRW_ROWS && brl_seen_gen == g_lib_gen) { t_nexts++; if (on != first) t_next++; }
    return b.place;
}
/* a digit: that place; q: queued; N: NEXT */
static int is(const uint8_t *p, const char *want) { for (int i = 0; i < BRW_ROWS; i++) if (p[i] != (want[i] == 'q' ? PLACE_QUEUED : want[i] == 'N' ? PLACE_NEXT : want[i] - '0')) return 0; return 1; }
/* the queue, as another module sees it: the numbers of the songs in it, a letter for the stick */
static const char *order(void)
{
    static char o[1200]; int at = 0; o[0] = 0;
    for (int i = 0; i < g_n; i++) at += snprintf(o + at, sizeof o - (size_t)at, "%s%c%u", i ? " " : "", g_q[i].kind == 2 ? 'a' : 'b', (unsigned)g_q[i].id);
    return o;
}
static const song_info *info(void)
{
    const brw_now b = { &V, brl_it, (int)brl_nit, brl_sp, brl_msg, brl_msg_k, g_mark_kind, g_mark, brl_list_nr, brl_say_nr, MIXES ? brw_mix_head() : NULL, HIST ? brl_plays : NULL, UP ? brl_plays : NULL };
    return brw_info_of(&b, brl_seen_gen);
}
static int clear_strip(int k, int r, int x0, int x1)
{
    for (int y = 54 + r * 32; y < 54 + r * 32 + 30; y++) for (int x = x0; x < x1; x++) if (g_px[k][y * BRW_W + x] != g_px[k][y * BRW_W + 1]) return 0;
    return 1;
}
#define SAID(t) (!strcmp(brl_msg, t))

/* ------------------------------ all at once -------------------------------- */
static volatile int t_stop; static unsigned t_took;
static void *t_worker(void *u) { (void)u; for (unsigned n = 1; !__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE); n++) { lib_swap((int)(n >> 1 & 1), n % 5 ? lib_make(2 + (int)(n >> 1 & 1), 40 + n % 30, n % 4, 0) : NULL); brw_up_watch(); usleep(300); } return NULL; }
static void *t_set(void *u) { (void)u; for (unsigned n = 1; !__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE); n++) { play(2 + (int)(n & 1), 100 + n % 50, n % 50 + n % 4); usleep(700); } return NULL; }
static void *t_auto(void *u)
{
    (void)u; unsigned was = 0;
    for (unsigned n = 1; !__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE); n++) {
        upnext_song s; unsigned c = xrr_upnext_changed();
        if (xrr_upnext_first(&s) && (!s.nr || s.id < 100 || (s.kind != 2 && s.kind != 3))) __atomic_store_n(&t_took, ~0u, __ATOMIC_RELEASE);
        else if (n % 7 == 0 && xrr_upnext_take(s.nr) && t_took != ~0u) __atomic_add_fetch(&t_took, 1, __ATOMIC_RELEASE);
        if (xrr_upnext_count() > UP_MAX || c < was) __atomic_store_n(&t_took, ~0u, __ATOMIC_RELEASE);
        was = c; usleep(200);
    }
    return NULL;
}

int main(void)
{
    extern const xrr_module xrr_mod_keys; xrr_mod_keys.init(); xrr_keys_set(1);
    upnext_song s = { 0 }; unsigned c, nr;
    t_gen = 1; brw_up_watch();
    xrr_brw_open(); tick(); CHECK(V.lvl == L_SRC && !brl_nit, "U1 no stick, nothing queued: no row, NO LIBRARY as before"); draw("no-stick");
    lib_swap(0, lib_make(2, NTRACKS, 0, 0)); xrr_brw_open(); CHECK(V.lvl == L_CAT && V.src == 2, "U1 one stick: BROWSE still goes straight in");
    CHECK((int)brl_nit > C_FIND && strcmp(name((int)brl_nit - 1), "UP NEXT"), "U1 the stick's own list has no such row"); xrr_brw_back(); CHECK(V.lvl == L_SRC && brl_nit == 3 && !strcmp(name(2), "UP NEXT") && !brl_it[2].cnt && V.cur == 1, "U1 BACK: the stick, and UP NEXT below it with 0 (BEST MATCHES is above it)"); draw("sources");
    xrr_brw_turn(1); xrr_brw_push(); draw("empty"); CHECK(UP && !brl_nit && !xrr_upnext_first(&s) && !xrr_upnext_count(), "U2 it is empty and says how to fill it");
    xrr_brw_push(); xrr_brw_turn(3); xrr_brw_load(0); CHECK(!t_id && SAID("CHOOSE A SONG, THEN LOAD 1"), "U2 no key does harm there"); xrr_brw_tag(1); CHECK(SAID("CHOOSE A SONG FIRST"), "U2 SHIFT + TAG TRACK neither"); draw(NULL);
    xrr_brw_back(); CHECK(V.lvl == L_SRC && V.cur == 2, "U2 BACK: the sources, on UP NEXT"); lib_swap(1, lib_make(3, NTRACKS, 7, 0)); tick(); CHECK(brl_nit == 4 && !strcmp(name(2), "USB2") && !strcmp(name(3), "UP NEXT") && V.cur == 3, "U2 the other stick comes: UP NEXT is last, and still under the cursor"); draw("sources-2");

    /* add, and take out again */
    xrr_brw_tag(1); CHECK(SAID("CHOOSE A SONG FIRST") && !g_n, "U3 on a stick or a folder: nothing is queued"); tracks(2); on(4); c = xrr_upnext_changed(); xrr_brw_tag(1);
    CHECK(SAID("ADDED TO UP NEXT") && brl_msg_k == M_DONE && !strcmp(order(), "a104") && is(places(), "0000N000"), "U3 SHIFT + TAG TRACK: '%s', and NEXT in its row", brl_msg); CHECK(xrr_upnext_changed() != c, "U3 other modules see a change"); draw("added");
    on(11); xrr_brw_tag(1); on(2); xrr_brw_tag(1); xrr_brw_turn(1); draw("marks"); CHECK(!strcmp(order(), "a104 a111 a102"), "U3 in the order they were chosen: %s", order()); CHECK(is(places(), "00q0N000"), "U3 the first says NEXT, the others have the sign: no number");
    xrr_brw_tag(0); CHECK(SAID("ADDED TO UP NEXT") && g_n == 4, "U3 TAG TRACK alone does the same: '%s'", brl_msg); xrr_brw_tag(0); CHECK(SAID("REMOVED FROM UP NEXT") && !strcmp(order(), "a104 a111 a102"), "U3 and once more: off again"); draw(NULL);
    on(4); xrr_brw_tag(1); CHECK(SAID("REMOVED FROM UP NEXT") && brl_msg_k == M_HINT && !strcmp(order(), "a111 a102") && is(places(), "00q00000"), "U4 once more: '%s', another one is next", brl_msg); draw("removed"); xrr_brw_tag(1); CHECK(!strcmp(order(), "a111 a102 a104"), "U4 and again: at the end now");
    tracks(3); CHECK(is(places(), "00000000"), "U5 stick 2 has numbers 102, 104 and 111 too, but other songs: no mark there"); on(4); xrr_brw_tag(1); CHECK(!strcmp(order(), "a111 a102 a104 b104"), "U5 number 104 of stick 2 is a song of its own"); draw(NULL);
    t_id = 0; CHECK(xrr_upnext_count() == 4 && xrr_upnext_first(&s) && s.kind == 2 && s.id == 111, "U5 the first one, for whoever loads it");

    /* the list */
    queue(); CHECK(UP && brl_nit == 4 && !strcmp(name(0), song(11)) && !strcmp(name(3), song(4 + 7)), "U6 the list has them all");
    CHECK(!strcmp(name(1), song(2)) && !strcmp(name(2), song(4)) && brl_plays[3].src == 3 && brl_it[3].key == 104 && is(places(), "N2340000"), "U6 in order, of both sticks: NEXT, then their places"); draw("list");
    on(3); xrr_brw_load(1); CHECK(t_deck == 1 && t_kind == 3 && t_id == 104, "U6 LOAD 2 loads the one under the cursor from its own stick"); CHECK(g_n == 4, "U6 and it stays in the queue");

    D[0].st = D[1].st = 18; D[0].id = D[1].id = 9999; D[0].plays = 1; on(1); t_id = 0; xrr_brw_push(); CHECK(!brl_moving && t_deck == 1 && t_id == 102 && g_n == 4, "U6b PUSH loads it on the deck that is free, as in every list, and it is not moved"); memset(D, 0, sizeof D); brl_load = 0; T += 9000; tick();

    /* a song that is on deck 3 is not the next one, and has deck 3's number in the lists */
    t_decks = 3; t_xdk[0] = (struct xdeck){ .loads = 1, .kind = 2, .id = 111 }; T += 250; tick();
    CHECK(xrr_upnext_count() == 3 && xrr_upnext_first(&s) && s.id == 102 && is(places(), "1N340000"), "U6c deck 3 has the first one: the second is NEXT, for the list and for whoever loads it"); draw("deck3");
    { const brw_now q = { .v = &V, .it = brl_it, .n = (int)brl_nit, .up = brl_plays, .mark = g_mark, .mark_kind = g_mark_kind }; CHECK(brw_decks(&q, 0) == 4 && !brw_decks(&q, 1), "U6d it has deck 3's number"); }
    t_xdk[0].kind = 3; T += 250; tick(); CHECK(xrr_upnext_count() == 4 && is(places(), "N2340000"), "U6e that number of the other stick is another song");
    { unsigned none, there, off; brw_fits(brl_it, 0); T += 600; tick(); none = brw_fits(brl_it, (int)brl_nit); snprintf(t_xdk[0].key, sizeof t_xdk[0].key, "%s", brl_it[1].keyt); t_xdk[0].playing = 1; T += 600; tick(); there = brw_fits(brl_it, (int)brl_nit);
      t_decks = 2; T += 600; tick(); off = brw_fits(brl_it, (int)brl_nit); t_decks = 3; CHECK(!none && there >> 1 & 1 && !off, "U6g only deck 3 plays: the keys that go with it are green (%x), and none once it is off", there); }
    t_decks = 2; t_xdk[0].kind = 2; T += 250; tick(); CHECK(xrr_upnext_count() == 4 && is(places(), "N2340000") && !g_mark[2], "U6f deck 3 is off: as before");

    /* another order */
    on(0); pick(); CHECK(brl_moving && SAID("TURN TO MOVE, PUSH TO SET"), "U7 Move this song in the LIST MENU picks it up: '%s'", brl_msg); draw("pick"); T += 60000; tick(); CHECK(brl_msg[0], "U7 that stays there as long as it takes");
    xrr_brw_turn(2); draw("move"); CHECK(V.cur == 2 && !strcmp(name(2), song(11)) && !strcmp(name(0), song(2)) && !strcmp(order(), "a111 a102 a104 b104"), "U7 the knob shows the new order, the queue is as it was"); xrr_upnext_first(&s); CHECK(s.id == 111, "U7 also for the others");
    pick(); CHECK(!brl_moving && !brl_msg[0] && !strcmp(order(), "a102 a104 a111 b104") && V.cur == 2, "U7 PUSH sets it down: %s", order()); draw("moved");
    pick(); xrr_brw_turn(-9); draw(NULL); CHECK(V.cur == 0 && !strcmp(name(0), song(11)), "U8 up to the top"); CHECK(xrr_brw_back() == 0 && !brl_moving && V.cur == 2 && !strcmp(order(), "a102 a104 a111 b104") && !strcmp(name(2), song(11)) && UP, "U8 BACK: where it was, and still in the list"); draw(NULL);
    pick(); xrr_brw_turn(99); pick(); CHECK(!strcmp(order(), "a102 a104 b104 a111"), "U8 to the very end"); on(3); pick(); xrr_brw_turn(-99); pick(); CHECK(!strcmp(order(), "a111 a102 a104 b104") && V.cur == 0, "U8 and to the very top"); on(1); pick(); pick(); CHECK(!strcmp(order(), "a111 a102 a104 b104"), "U8 picked up and set down again: nothing changes");

    /* SHIFT + turn moves it at once, as in TAG LIST and MY PLAYLISTS */
    { char turn[24], push[24]; const char *was = "a111 a102 a104 b104";
      xrr_brw_shift_says(turn, push); CHECK(!strcmp(turn, "move the song"), "U8b the sheet under SHIFT says so: '%s'", turn);
      on(0); xrr_brw_sort(1); CHECK(!strcmp(order(), "a102 a111 a104 b104") && V.cur == 1 && !brl_moving && !brl_msg[0], "U8b SHIFT + TURN: one place down, and the cursor goes with it: %s", order()); draw(NULL);
      xrr_brw_sort(1); xrr_brw_sort(1); CHECK(!strcmp(order(), "a102 a104 b104 a111") && V.cur == 3, "U8b down to the end"); xrr_brw_sort(1); CHECK(!strcmp(order(), "a102 a104 b104 a111") && V.cur == 3, "U8b and no further");
      xrr_brw_sort(-1); CHECK(!strcmp(order(), "a102 a104 a111 b104") && V.cur == 2, "U8b one up"); xrr_brw_sort(-9); CHECK(!strcmp(order(), was) && V.cur == 0, "U8b quickly: to the top, %s", order());
      on(1); pick(); xrr_brw_sort(1); CHECK(brl_moving && V.cur == 2 && !strcmp(order(), was), "U8b with one in the hand it moves that one, and PUSH still sets it down"); xrr_brw_back(); CHECK(!brl_moving && !strcmp(order(), was), "U8b BACK: where it was"); draw(NULL); }

    /* somebody else changes it meanwhile */
    on(1); pick(); xrr_brw_turn(1); xrr_upnext_first(&s); CHECK(xrr_upnext_take(s.nr) && !xrr_upnext_take(s.nr), "U9 the first is taken while one is being moved; only once"); tick(); draw("move-taken");
    CHECK(brl_moving && brl_nit == 3 && V.cur == 1 && !strcmp(name(1), song(2)) && !strcmp(name(0), song(4)), "U9 the list follows, the song stays in the hand and between the same two"); xrr_upnext_take(brl_plays[2].nr); pick(); CHECK(brl_moving, "U9 the one below it is taken, and PUSH before the list has caught up: not yet"); tick(); pick(); CHECK(!brl_moving && !strcmp(order(), "a104 a102"), "U9 then it is: %s", order());
    tracks(3); on(4); xrr_brw_tag(1); queue(); on(1); pick(); xrr_brw_turn(1); xrr_upnext_first(&s); xrr_upnext_take(s.nr); pick(); CHECK(!brl_moving && !strcmp(order(), "b104 a102"), "U9 a song further up is taken, and PUSH at once: right away");  tick(); tracks(2); on(4); xrr_brw_tag(1); queue(); on(2); pick(); xrr_brw_turn(-2); pick(); on(2); pick(); xrr_brw_turn(-1); pick(); CHECK(!strcmp(order(), "a104 a102 b104"), "U9 %s", order());
    on(2); pick(); xrr_brw_turn(-1); nr = brl_moving; xrr_upnext_take(nr); pick(); CHECK(!strcmp(order(), "a104 a102"), "U10 the one in the hand is taken: PUSH does nothing"); tick(); CHECK(!brl_moving && !brl_msg[0] && brl_nit == 2, "U10 then it is gone from the list"); draw(NULL);
    on(0); pick(); xrr_brw_turn(1); xrr_brw_tag(1); CHECK(!brl_moving && !strcmp(order(), "a102") && SAID("REMOVED FROM UP NEXT"), "U10 SHIFT + TAG TRACK with one in the hand: it goes out"); draw("one");
    D[0].st = D[1].st = 18; D[0].id = D[1].id = 9999; D[0].plays = D[1].plays = 1; xrr_brw_push(); CHECK(!brl_moving && (brl_load == 1 || SAID("LOAD 1 OR 2 TO LOAD")), "U10 a single song is not moved, PUSH loads it"); xrr_brw_back(); memset(D, 0, sizeof D); xrr_brw_tag(1); CHECK(!g_n && !brl_nit && UP, "U10 and out: empty"); draw(NULL);

    /* loaded and played */
    tracks(2); for (int i = 0; i < 4; i++) { on(i); xrr_brw_tag(1); } CHECK(!strcmp(order(), "a100 a101 a102 a103"), "U11 four songs");
    deck(0, 2, 100, 7); tick(); CHECK(xrr_upnext_first(&s) && s.id == 101 && xrr_upnext_count() == 3 && g_n == 4, "U11 the first is being loaded: the next one is first, the queue keeps it"); deck(0, 2, 100, 18); T += 400; tick(); draw("loaded"); brw_up_watch(); CHECK(g_n == 4 && is(places(), "qNqq0000"), "U11 loaded: still in it, the deck's number is beside it, and the song after it says NEXT");
    deck(0, 2, 106, 18); tick(); brw_up_watch(); CHECK(xrr_upnext_first(&s) && s.id == 100 && g_n == 4, "U12 another song instead, without playing it: it is first again");
    deck(0, 2, 100, 18); deck(1, 2, 100, 18); CHECK(xrr_upnext_first(&s) && s.id == 101, "U13 on both decks: passed over once"); play(2, 100, 0); brw_up_watch(); tick(); CHECK(!strcmp(order(), "a101 a102 a103") && is(places(), "0Nqq0000"), "U13 it counts as played: off, and only that one"); draw("played");
    deck(1, 3, 101, 18); CHECK(xrr_upnext_first(&s) && s.id == 101 && s.kind == 2, "U13 number 101 of the other stick on a deck: that is another song");
    on(0); xrr_brw_tag(1); brw_up_watch(); tick(); brw_up_watch(); CHECK(!strcmp(order(), "a101 a102 a103 a100"), "U14 played, and queued again while it still plays: it stays"); play(2, 106, 6); brw_up_watch(); CHECK(g_n == 4, "U14 another song counts: it stays"); play(2, 100, 0); brw_up_watch(); CHECK(!strcmp(order(), "a101 a102 a103"), "U14 heard again: off");
    play(2, 103, 3); play(3, 102, 9); brw_up_watch(); CHECK(!strcmp(order(), "a101 a102"), "U15 two at once: one off, number 102 of the other stick changes nothing"); play(2, 0, 1); brw_up_watch(); CHECK(g_n == 2, "U15 a song without a number: nothing");
    t_h[t_n - 1].id = 101; t_h[t_n - 1].kind = 2; t_h[t_n - 1].nr = ++t_nr; t_gen++; brw_up_watch(); CHECK(!strcmp(order(), "a102"), "U15 the player did not say which file it was: number and stick"); deck(0, 0, 0, 1); deck(1, 0, 0, 1); tick();

    /* sticks that come and go */
    tracks(3); on(5); xrr_brw_tag(1); on(6); xrr_brw_tag(1); queue(); CHECK(!strcmp(order(), "a102 b105 b106"), "U16 one song of stick 1, two of stick 2"); lib_swap(0, NULL); CHECK(xrr_upnext_first(&s) && s.id == 105 && s.kind == 3 && xrr_upnext_count() == 2, "U16 stick 1 is pulled: passed over at once"); tick(); draw("gone");
    CHECK(UP && brl_nit == 3 && brl_plays[0].gone == 1 && !strcmp(name(0), song(2)) && brl_it[0].secs == 202 && is(places(), "1N300000"), "U16 it keeps its place, named and grey"); on(0); t_id = 0; xrr_brw_load(0); CHECK(!t_id && SAID("THE STICK WITH THIS SONG IS OUT"), "U16 LOAD: '%s'", brl_msg);
    xrr_browser_info_tap(); tick(); draw("gone-info"); CHECK(info() && !strcmp(info()->line[0].what, "LOAD") && !strcmp(info()->line[0].text, "STICK IS OUT") && info()->n == 1, "U16 INFO says so too"); xrr_brw_turn(1); CHECK(!strcmp(info()->line[0].what, "ALBUM"), "U16 INFO of one that is there: no word of when it was heard"); draw("info");
    top(); on(9); CHECK(!strcmp(info()->name, "UP NEXT") && !strcmp(info()->sub, "THE SONGS TO PLAY NEXT") && !strcmp(info()->num, "3") && !strcmp(info()->unit, "TRACKS"), "U16 INFO of the row: %s %s", info()->num, info()->unit); draw("info-row"); xrr_browser_info_tap(); tick(); xrr_brw_push();
    on(0); pick(); xrr_brw_turn(1); pick(); CHECK(!strcmp(order(), "b105 a102 b106"), "U17 one without its stick can be moved"); lib_swap(1, lib_make(3, NTRACKS, 0, 0)); tick(); CHECK(brl_plays[1].src == 3 && !brl_plays[1].gone && brl_plays[0].gone == 2, "U17 its stick in the other slot: it loads from there; the other stick's are not on it"); draw("other-slot");
    CHECK(xrr_upnext_first(&s) && s.id == 102 && s.kind == 3 && xrr_upnext_count() == 1, "U17 for the others too"); on(1); xrr_brw_load(0); CHECK(t_kind == 3 && t_id == 102, "U17 LOAD: from slot 2"); on(0); xrr_brw_load(0); CHECK(SAID("NOT IN THE STICK'S LIBRARY"), "U17 LOAD: '%s'", brl_msg);
    tracks(3); CHECK(is(places(), "00N00000"), "U17 its mark is in that slot's list"); play(3, 102, 2); brw_up_watch(); CHECK(!strcmp(order(), "b105 b106"), "U17 played from there: off");
    lib_swap(1, NULL); tick(); CHECK(V.lvl == L_SRC && brl_nit == 1 && brl_it[0].type == I_UP, "U18 every stick pulled: UP NEXT is still there"); draw("only-row"); xrr_brw_open(); CHECK(V.lvl == L_SRC, "U18 BROWSE does not go into it by itself"); xrr_brw_push(); CHECK(UP && brl_nit == 2 && !xrr_upnext_first(&s) && !xrr_upnext_count(), "U18 nothing to load"); on(0); xrr_brw_tag(1); CHECK(!strcmp(order(), "b106"), "U18 but one can take it out"); xrr_brw_tag(1); tick(); draw(NULL); xrr_brw_back(); CHECK(!brl_nit && V.lvl == L_SRC, "U18 empty, and BACK: NO LIBRARY again");

    /* the library is read again, and a stick changes under it */
    lib_swap(0, lib_make(2, NTRACKS, 0, 0)); lib_swap(1, lib_make(3, NTRACKS, 7, 0)); tick(); tracks(2); on(3); xrr_brw_tag(1); on(6); xrr_brw_tag(1); lib_swap(0, lib_turn(lib_make(2, NTRACKS, 0, 0), 5)); CHECK(is(places(), "00000000"), "U19 read again, the list not yet: no mark from the new numbers"); tick(); CHECK(is(places(), "000N00q0") && V.cur == 6, "U19 then as before"); queue(); CHECK(!strcmp(name(0), song(3)) && !strcmp(name(1), song(6)), "U19 the queue is what it was");
    lib_swap(0, lib_make(2, NTRACKS, 9, 0)); tick(); CHECK(brl_plays[0].gone == 2 && !xrr_upnext_first(&s) && !strcmp(name(0), song(3)), "U19 another stick in the slot, with those numbers: not its songs"); tracks(2); CHECK(is(places(), "00000000"), "U19 and no mark in its list"); lib_swap(0, lib_make(2, NTRACKS, 0, 0)); tick(); CHECK(is(places(), "000N00q0"), "U19 the first one again");

    /* marks in the other lists */
    play(2, 103, 3); play(2, 109, 9); tick(); top(); on(0); xrr_brw_push(); on_cat(C_HIST); CHECK(!strcmp(name(V.cur), "HISTORY"), "U20 HISTORY"); xrr_brw_push(); while (V.lvl != L_TRK) xrr_brw_push(); CHECK(HIST && is(places(), "0N000N0q"), "U20 songs of this session that are queued again have their marks there, as often as they were played"); draw("history"); on(0); xrr_brw_tag(1); CHECK(!strcmp(order(), "a103 a106 a109"), "U20 and SHIFT + TAG TRACK works there: %s", order()); brw_up_watch(); CHECK(!strcmp(order(), "a106"), "U20 what counted before the look at it is off");
    D[0].plays = 1; deck(0, 2, 100, 18); T += 400; brw_mix_watch(); top(); on(0); xrr_brw_push(); xrr_brw_turn(-99); xrr_brw_turn(3); CHECK(!strcmp(name(V.cur), "BEST MATCHES"), "U21 BEST MATCHES"); xrr_brw_push(); brw_mix_work(T); tick(); on(1); xrr_brw_tag(1); CHECK(MIXES && g_n == 2 && places()[1] == PLACE_QUEUED, "U21 the same there"); draw("mixes"); if (!info()) xrr_browser_info_tap(); tick(); draw("mixes-info"); xrr_browser_info_tap(); tick(); D[0].plays = 0; deck(0, 0, 0, 1);

    /* full, and the widest */
    while (g_n) xrr_upnext_take(g_q[0].nr);
    lib_swap(0, lib_make(2, 200, 0, 0)); tick(); tracks(2); for (int i = 0; i < UP_MAX; i++) { on(i); xrr_brw_tag(1); } CHECK(g_n == UP_MAX && SAID("ADDED TO UP NEXT"), "U22 99 songs"); on(150); xrr_brw_tag(1); CHECK(g_n == UP_MAX && SAID("UP NEXT IS FULL") && brl_msg_k == M_WAIT, "U22 one more: '%s'", brl_msg); draw("full"); on(98); xrr_brw_tag(1); CHECK(g_n == UP_MAX - 1 && SAID("REMOVED FROM UP NEXT"), "U22 taking out works"); on(150); xrr_brw_tag(1); CHECK(g_n == UP_MAX && g_q[98].id == 250, "U22 then there is room");
    queue(); CHECK(brl_nit == UP_MAX, "U22 the list has 99"); on(0); pick(); xrr_brw_turn(99); draw("full-move"); CHECK(V.cur == 98 && brl_it[98].key == 100, "U22 from the first place to the last"); pick(); CHECK(g_q[98].id == 100 && g_q[0].id == 101 && g_n == UP_MAX, "U22 there it is"); CHECK(xrr_upnext_count() == UP_MAX, "U22 all of them can be loaded");
    uint32_t wide = (uint32_t)sp_add("WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", 40);
    for (int i = 91; i < 99; i++) { brl_it[i].name = brl_it[i].artist = wide; brl_it[i].bpm_x100 = 20800; strcpy(brl_it[i].keyt, i & 1 ? "Bbm" : "10A"); brl_it[i].stems = i & 1; }
    brl_list_nr++; draw("widest"); int ok = 1; for (int r = 0; r < 7; r++) ok &= clear_strip(1, r, 402, 411) && clear_strip(0, r, 354, 366); CHECK(ok, "U23 with the widest words the mark touches neither the title nor the artist");
    CHECK(!g_bad, "U24 every picture is the same whether it is drawn over the last one or from nothing");

    /* closed and opened */
    on(4); pick(); xrr_brw_turn(3); xrr_brw_open(); CHECK(UP && !brl_moving && !brl_msg[0] && brl_it[4].key == g_q[4].id && brl_it[7].key == g_q[7].id, "U25 closed with one in the hand: opened again, nothing was moved");

    /* its own key */
    tracks(2); on(20); CHECK(xrr_brw_upnext(0) == 0 && UP && !V.cur && V.top == 0, "U26 its key, from another list: UP NEXT, at the top"); draw("key"); on(3); lib_swap(0, lib_turn(lib_make(2, 200, 0, 0), 9)); tick(); CHECK(xrr_brw_upnext(0) == 0 && V.lvl == L_TRK && V.cat == C_TRACK && brl_it[V.cur].key == 120, "U26 once more: back on the same song, the library read again meanwhile"); xrr_brw_upnext(0); CHECK(!xrr_brw_back() && V.cat == C_TRACK && brl_it[V.cur].key == 120, "U26 BACK does the same"); draw(NULL);
    xrr_brw_open(); xrr_brw_upnext(1); CHECK(UP, "U27 from the player's screen: the browser opens there"); pick(); xrr_brw_turn(1); CHECK(brl_moving && xrr_brw_upnext(0) == 1 && !brl_moving, "U27 once more: closes it, a song in the hand goes back"); xrr_brw_open(); CHECK(V.cat == C_TRACK && brl_it[V.cur].key == 120, "U27 BROWSE then opens the list where it was"); xrr_brw_upnext(1); CHECK(xrr_brw_back() == 1, "U27 BACK closes it too"); xrr_brw_open(); xrr_brw_upnext(1); xrr_brw_open(); CHECK(V.cat == C_TRACK, "U27 closed some other way: BROWSE, the same");
    queue(); CHECK(xrr_brw_upnext(1) == 0 && UP, "U28 it was left in UP NEXT itself: there"); xrr_brw_back(); CHECK(V.lvl == L_SRC, "U28 BACK: the sources"); xrr_brw_upnext(0); lib_swap(0, NULL); tick(); xrr_brw_back(); CHECK(V.lvl == L_SRC, "U28 the stick went meanwhile: the sources"); tracks(3); xrr_brw_upnext(0); lib_swap(1, NULL); tick(); xrr_brw_back(); CHECK(V.lvl == L_SRC && brl_it[0].type == I_UP, "U28 and from a list of that stick"); lib_swap(0, lib_make(2, 200, 0, 0)); lib_swap(1, lib_make(3, NTRACKS, 7, 0)); tick(); CHECK(!g_bad, "U28 every picture still the same from nothing");

    /* NEXT is one song, everywhere: whatever is loaded, queued, moved, pulled */
    lib_swap(0, lib_make(2, NTRACKS, 0, 0)); lib_swap(1, lib_make(3, NTRACKS, 7, 0)); tick(); while (g_n) xrr_upnext_take(g_q[0].nr); t_nexts = t_next = 0; unsigned w = 5;
    for (int i = 0; i < 6; i++) brw_up_tag(2 + (i & 1), 100 + (uint32_t)i);
    for (int i = 0; i < 3000; i++) {
        w = w * 1103515245u + 12345; unsigned v = w >> 16;
        if (v % 5 == 0) deck((int)(v >> 4 & 1), 2 + (int)(v >> 5 & 1), 100 + (v >> 6) % 7, v >> 9 & 1 ? 18 : 1);
        if (v % 7 == 0 && g_n < 7) brw_up_tag(2 + (int)(v >> 4 & 1), 100 + (v >> 6) % 7);
        if (v % 11 == 0 && g_n > 1) brw_up_move(g_q[(v >> 4) % (unsigned)g_n].nr, 0);
        if (v % 61 == 0) lib_swap((int)(v >> 3 & 1), g_lib[v >> 3 & 1] ? NULL : lib_make(2 + (int)(v >> 3 & 1), NTRACKS, v >> 3 & 1 ? 7 : 0, 0));
        T += 250; tick(); if (!UP) queue(); places();
    }
    CHECK(t_nexts > 2000 && !t_next, "U28b NEXT on the screen is the song the other modules get: compared %d times, %d times another", t_nexts, t_next);
    deck(0, 0, 0, 1); deck(1, 0, 0, 1); lib_swap(0, lib_make(2, 200, 0, 0)); lib_swap(1, lib_make(3, NTRACKS, 7, 0)); tick();

    g_again_too = 0; pthread_t th[3]; pthread_create(&th[0], NULL, t_worker, NULL); pthread_create(&th[1], NULL, t_set, NULL); pthread_create(&th[2], NULL, t_auto, NULL);
    unsigned r = 3; int n = 0; for (int i = 0; i < 4000; i++) { r = r * 1103515245u + 12345; tick(); unsigned w = r >> 16; if (w % 5 == 0) xrr_brw_push(); else if (w % 11 == 0) { if (xrr_brw_back()) xrr_brw_open(); } else if (w % 13 == 0) xrr_brw_load(0); else if (w % 3 == 0) xrr_brw_tag(1); else if (w % 17 == 0 && !brl_moving) queue(); else if (w % 19 == 0) { if (xrr_brw_upnext(w >> 9 & 1)) xrr_brw_open(); } else xrr_brw_turn((int)(w % 21) - 10); if (i % 4 == 0) { xrr_brw_draw(g_px[i >> 2 & 1], &LOOK[i >> 2 & 1]); n++; } }
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELEASE); for (int i = 0; i < 3; i++) pthread_join(th[i], NULL);
    CHECK(n == 1000 && t_took != ~0u, "U29 sticks come and go, songs are played, another module takes songs and the DJ does everything at once: still in order (%u taken)", t_took);
    ok = g_n <= UP_MAX; for (int i = 0; i < g_n; i++) for (int k = 0; k < i; k++) ok &= g_q[i].nr != g_q[k].nr && !(g_q[i].id == g_q[k].id && g_q[i].file == g_q[k].file); CHECK(ok, "U29 no song is in it twice (%d in it)", g_n);
    lib_swap(0, NULL); lib_swap(1, NULL);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
