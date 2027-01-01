/* host_history_test.c -- ExtendRR: host test of HISTORY in the MODS browser (browser_history.c) and of the marks
 * on played songs, with both looks, on made-up libraries that come and go.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Which songs count is host_setlist_test.c's job; here a list is made up. The last part does it all at once on
 * three threads, for ThreadSanitizer. HIST_PICS=<folder> writes the pictures.
 */
#include <stdarg.h>
#include <time.h>
#include "../src/mods/browse/browse_int.h"
#include "../src/mods/browse/brw_look.h"
#include "../src/mods/browse/browser_mixes.c"
#include "../src/mods/browse/browser.c"
#include "../src/mods/browse/browser_list.c"
#include "../src/mods/browse/browser_press.c"
#include "mixlist_tracks.h"
#define PICS "HIST_PICS"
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
static void play(int kind, uint32_t id, uint32_t song, uint32_t at)      /* song: which one it is, whatever its number */
{
    struct xrr_played p = { .nr = ++t_nr, .at = at, .id = id, .bpm_x10 = 1255, .kind = (uint8_t)kind }; char f[80];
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
static const char *name(int i) { return brl_sp + brl_it[i].name; }
/* the cursor on category c, from wherever it is on that page */
static void on_cat(int c) { for (int i = 0; i < (int)brl_nit; i++) if (brl_it[i].type == I_CAT && (int)brl_it[i].key == c) { xrr_brw_turn(-99); while (V.cur < i) xrr_brw_turn(1); return; } xrr_brw_turn(99); }
static void hist(void) { while (V.lvl > L_SRC) xrr_brw_back(); xrr_brw_turn(-99); xrr_brw_push(); on_cat(C_HIST); xrr_brw_push(); }
static void tracks(void) { while (V.lvl > L_SRC) xrr_brw_back(); xrr_brw_turn(-99); xrr_brw_push(); xrr_brw_push(); }
static unsigned marks(void) { int n = (int)brl_nit - V.top; return brw_hist_rows(brl_it + V.top, n < ROWS ? n : ROWS, V.src, brl_seen_gen, NULL); }
/* the title's pixels of one row: the played songs are to be grey, in both looks */
static int grey_title(int k, int row, uint16_t c)
{
    int n = 0, x0 = k ? 42 : 32, x1 = k ? 260 : 280, y0 = 54, rh = 32;
    if (k && brw_chips_row()) { y0 += BRW_CHIPS_H; rh = BRW_CHIPS_ROW; }
    for (int y = y0 + row * rh; y < y0 + (row + 1) * rh && y < BRW_H; y++)
        for (int x = x0; x < x1; x++) if (g_px[k][y * BRW_W + x] == c) n++;
    return n;
}
static const song_info *info(void)
{
    const brw_now b = { &V, brl_it, (int)brl_nit, brl_sp, brl_msg, brl_msg_k, g_mark_kind, g_mark, brl_list_nr, brl_say_nr, MIXES ? brw_mix_head() : NULL, HIST ? brl_plays : NULL };
    return brw_info_of(&b, brl_seen_gen);
}
static int clear_strip(int k, int x0, int x1)
{
    for (int y = 54; y < 54 + 8 * 32; y++) for (int x = x0; x < x1; x++) if (g_px[k][y * BRW_W + x] != g_px[k][y * BRW_W + 1]) return 0;
    return 1;
}

#ifdef BRW_LIB_MORE
#define T_LIB(k, n, s, h) lib_hist(lib_make(k, n, s, 0), h, 4)
/* the lists the player keeps on the stick */
static void on_stick(void)
{
    static song_info was; int ok;
    lib_swap(1, NULL); lib_swap(0, lib_hist(lib_make(2, NTRACKS, 0, 0), 12, 5)); tick(); while (V.lvl > L_SRC) xrr_brw_back(); xrr_brw_push(); on_cat(C_HIST);
    CHECK(!strcmp(name(V.cur), "HISTORY") && brl_it[V.cur].cnt == 13, "J1 the stick has 12 lists: HISTORY says 13, with this session"); xrr_brw_push();
    CHECK(V.lvl == L_LIST && brl_nit == 13 && !strcmp(name(0), "THIS SESSION") && (int)brl_it[0].cnt == t_n && !strcmp(name(1), "HISTORY 012") && !strcmp(name(2), "HISTORY 011"), "J1 PUSH: this session first, then the newest"); draw("lists");
    CHECK(!strcmp(name(11), "LIST 2") && !strcmp(name(12), "HISTORY 001"), "J2 one without a name: its number"); xrr_brw_turn(99); draw("lists-end");
    xrr_brw_push(); draw("list-empty"); CHECK(V.lvl == L_TRK && !HIST && !brl_nit, "J3 a list whose songs are all gone: empty, and it says why"); xrr_brw_load(0); xrr_brw_turn(3); xrr_brw_push(); CHECK(V.lvl == L_TRK, "J3 no key does harm there");
    xrr_brw_back(); CHECK(V.lvl == L_LIST && V.cur == 12, "J3 BACK: the lists, on the same one");
    xrr_brw_turn(-99); xrr_brw_push(); CHECK(HIST && (int)brl_nit == t_n, "J4 this session is what it was"); draw(NULL); xrr_brw_back(); CHECK(V.lvl == L_LIST && !V.cur, "J4 BACK: the lists"); play(2, 109, 9, 90000); tick(); CHECK((int)brl_it[0].cnt == t_n, "J4 a song counts while they are open: one more");

    /* one list open, and the player writes its history */
    xrr_brw_turn(9); CHECK(!strcmp(name(V.cur), "HISTORY 004"), "J5 on number 4"); xrr_brw_push();
    ok = V.lvl == L_TRK && brl_nit == 7; static const uint32_t W4[7] = { 1, 5, 6, 1, 8, 9, 10 }; for (int i = 0; i < 7; i++) ok &= brl_it[i].key == 100 + W4[i] && !strcmp(name(i), TRACKS[W4[i]].title);
    CHECK(ok, "J5 its songs in the order they were played, one of them twice"); xrr_brw_turn(3); xrr_brw_load(1); CHECK(t_deck == 1 && t_kind == 2 && t_id == 101, "J5 LOAD 2 loads the one under the cursor");
    if (!info()) xrr_browser_info_tap(); tick(); was = *info(); unsigned m = marks(); draw("list-info"); CHECK(!strcmp(was.name, TRACKS[1].title) && m == 0x74, "J6 INFO, and ticks on what was played since power on (songs 6, 8, 9 and 10: %x)", m);
    lib_swap(0, lib_hist(lib_turn(lib_make(2, NTRACKS, 0, 0), 11), 13, 1)); tick(); draw(NULL); const song_info *i = info();
    ok = V.lvl == L_TRK && !HIST && V.ctx == 4 && brl_nit == 7 && !strcmp(V.ctxname, "HISTORY 004"); for (int k = 0; k < 7; k++) ok &= brl_it[k].key == 100 + W4[k] && !strcmp(name(k), TRACKS[W4[k]].title);
    CHECK(ok, "J7 read again, a list more and every song at another place in the table: the same list, still open");
    CHECK(V.cur == 3 && brl_it[3].key == 101, "J7 the cursor: on the same of the two"); CHECK(marks() == m, "J7 the ticks: the same (%x)", marks());
    CHECK(i && i->seq != was.seq && !strcmp(i->name, was.name) && !strcmp(i->sub, was.sub) && !strcmp(i->bpm, was.bpm) && !strcmp(i->time, was.time) && i->n == was.n && !strcmp(i->line[0].text, was.line[0].text) && i->rating == was.rating && !strcmp(i->comment, was.comment), "J7 INFO: still open, the same song, read from the new library");
    xrr_brw_back(); CHECK(V.cur == 10 && !strcmp(name(1), "HISTORY 013"), "J7 BACK: number 4, which is one further down now"); draw("lists-info");
    brw_play mixed[2] = {{ .src = 2 }, { .src = 2, .gone = 1 }};
    struct item same_id[2] = {{ .type = I_TRACK, .key = 109 }, { .type = I_TRACK, .key = 109 }};
    CHECK(brw_hist_rows(same_id, 2, 0, brl_seen_gen, mixed) == 1, "J7 a mixed list marks only the matching song on the present stick");
    CHECK(info() && !strcmp(info()->name, "HISTORY 004") && !strcmp(info()->sub, "HISTORY") && !strcmp(info()->num, "7"), "J8 INFO of a list: %s tracks", info()->num);
    lib_swap(0, lib_hist(lib_make(2, NTRACKS, 0, 0), 14, 1)); tick(); CHECK(V.cur == 11 && !strcmp(info()->name, "HISTORY 004"), "J8 read again with the lists open: the cursor and INFO stay on it");
    xrr_brw_turn(-10); xrr_brw_push(); CHECK(V.ctx == 14 && brl_nit == 1, "J9 the newest, one song"); lib_swap(0, lib_hist(lib_make(2, NTRACKS, 0, 0), 14, 3)); tick(); CHECK(V.ctx == 14 && brl_nit == 3 && !V.cur && brl_it[0].key == 114, "J9 it grows while it is open: at the end, the cursor stays");

    /* it goes */
    lib_swap(0, lib_hist(lib_make(2, NTRACKS, 0, 0), 9, 3)); tick(); CHECK(V.lvl == L_LIST && !V.cur && brl_nit == 10, "J10 the open list is gone: up to the lists, at the top"); draw(NULL);
    xrr_brw_turn(3); xrr_brw_push(); lib_swap(0, lib_make(2, NTRACKS, 0, 0)); tick(); CHECK(V.lvl == L_LIST && brl_nit == 1 && !strcmp(name(0), "THIS SESSION"), "J11 the whole history is gone, or damaged: this session is left"); draw("lists-gone");
    CHECK(info() && !strcmp(info()->unit, "SONGS PLAYED"), "J11 INFO of it: %s", info()->unit); xrr_brw_back(); CHECK(V.lvl == L_CAT && V.cat == C_HIST && !strcmp(info()->unit, "SONGS PLAYED"), "J11 BACK: the categories, on HISTORY");
    lib_swap(0, lib_hist(lib_make(2, NTRACKS, 0, 0), 5, 3)); tick(); CHECK(!strcmp(name(V.cur), "HISTORY") && !strcmp(info()->num, "6") && !strcmp(info()->unit, "LISTS"), "J12 and there again: %s %s", info()->num, info()->unit); draw("row-lists");
    xrr_brw_push(); xrr_brw_turn(1); xrr_brw_push(); lib_swap(0, NULL); tick(); CHECK(V.lvl == L_SRC && !brl_nit, "J13 the stick is pulled while its list is open: no library"); draw(NULL);
    lib_swap(0, lib_hist(lib_make(2, NTRACKS, 0, 0), 1000, 3)); tick(); unsigned g = t_gen; __atomic_store_n(&t_gen, 0, __ATOMIC_RELEASE); tick(); xrr_brw_push(); on_cat(C_HIST);
    CHECK(!strcmp(name(V.cur), "HISTORY") && brl_it[V.cur].cnt == 1000, "J14 nobody keeps a session, but the stick has lists: HISTORY is there"); xrr_brw_push(); CHECK(brl_nit == 1000 && !strcmp(name(0), "HISTORY 1000"), "J14 only those"); xrr_brw_turn(500); draw("lists-1000");
    lib_swap(0, lib_make(2, NTRACKS, 0, 0)); tick(); draw("no-history"); CHECK(V.lvl == L_LIST && !brl_nit && !info(), "J15 those go too while they are open: it says so"); xrr_brw_back(); CHECK(V.lvl == L_CAT && !strcmp(name(4), "SEARCH"), "J15 BACK: no HISTORY any more");
    __atomic_store_n(&t_gen, g, __ATOMIC_RELEASE); tick(); if (info()) { xrr_browser_info_tap(); } tick();
}
#else
#define T_LIB(k, n, s, h) lib_make(k, n, s, 0)
static void on_stick(void) { printf("     the stick's own lists: not here, this version's library does not read them\n"); }
#endif

static volatile int t_stop;
static void *t_worker(void *u) { (void)u; for (unsigned n = 1; !__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE); n++) { lib_swap((int)(n >> 1 & 1), n % 5 ? T_LIB(2 + (int)(n >> 1 & 1), 40 + n % 30, n % 4, 1 + n % 7) : NULL); usleep(300); } return NULL; }
static void *t_set(void *u) { (void)u; for (unsigned n = 1; !__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE); n++) { play(2 + (int)(n & 1), 100 + n % 50, n % 50 + n % 4, n); usleep(500); } return NULL; }

int main(void)
{
    extern const xrr_module xrr_mod_keys; xrr_mod_keys.init(); xrr_keys_set(1);
    lib_swap(0, lib_make(2, NTRACKS, 0, 0));
    xrr_brw_open(); tick();
    const int no_hist = (int)brl_nit; CHECK(V.lvl == L_CAT && !strcmp(name(4), "SEARCH"), "K1 nobody keeps a history: no such row, the list as it was"); draw("none");
    t_gen = 1; tick(); CHECK((int)brl_nit == no_hist + 1 && !strcmp(name(4), "HISTORY") && brl_it[4].cnt == 0, "K2 now somebody does: HISTORY, 0 tracks");
    on_cat(C_HIST); draw("row"); xrr_brw_push(); draw("empty"); CHECK(HIST && !brl_nit, "K3 nothing played: it says what counts");
    xrr_brw_load(0); CHECK(!t_id && brl_msg_k == M_WAIT, "K3 LOAD: nothing to load"); xrr_brw_push(); xrr_brw_turn(3); draw(NULL);

    play(2, 103, 3, 0); T += 5000; tick(); CHECK(brl_nit == 1 && !strcmp(name(0), TRACKS[3].title) && brl_plays[0].at == 0, "K4 the first song appears while the list is open"); draw(NULL);
    play(2, 101, 1, 252); play(3, 101, 8, 4521); play(2, 105, 5, 4893); tick();
    CHECK(brl_nit == 4 && !strcmp(name(0), TRACKS[5].title) && !strcmp(name(1), TRACKS[8].title) && !strcmp(name(3), TRACKS[3].title), "K5 the newest first");
    CHECK(V.cur == 3 && brl_plays[V.cur].nr == 1, "K5 and the cursor stays on its song when others come in above it");
    CHECK(brl_plays[1].gone == 1 && !brl_plays[0].gone, "K6 stick 2 is not in: its song is still named, and greyed"); draw("gone");
    xrr_brw_turn(-2); t_id = 0; xrr_brw_load(0); CHECK(!t_id && !strcmp(brl_msg, "THE STICK WITH THIS SONG IS OUT"), "K6 LOAD: '%s', and the player is not asked", brl_msg); draw(NULL);
    lib_swap(1, lib_make(3, NTRACKS, 7, 0)); tick(); CHECK(!brl_plays[1].gone && brl_plays[1].src == 3 && !strcmp(name(1), TRACKS[8].title), "K7 stick 2 comes: number 101 is another song there than on stick 1"); draw("both");
    xrr_brw_load(1); CHECK(t_id == 101 && t_kind == 3 && t_deck == 1, "K7 LOAD 2 loads it from its own stick");
    D[1].st = 18; D[1].kind = 3; D[1].id = 101; T += 400; tick(); const brw_now b = { .v = &V, .it = brl_it, .hist = brl_plays, .mark_kind = g_mark_kind, .mark = g_mark };
    CHECK(brw_decks(&b, 1) == 2 && !brw_decks(&b, 2), "K8 the deck's mark is on that one, not on number 101 of stick 1"); draw("decks"); D[1].st = 1; D[1].id = 0;
    xrr_brw_turn(1); xrr_brw_load(0); CHECK(t_id == 101 && t_kind == 2, "K8 and LOAD 1 on the other loads that one");

    /* the other slot, another stick */
    lib_swap(1, NULL); lib_swap(0, lib_make(2, NTRACKS, 7, 0)); tick();
    CHECK(!brl_plays[1].gone && brl_plays[1].src == 2 && brl_plays[0].gone == 2, "K9 stick 2 in slot 1: its song loads from there; stick 1's songs are not on it"); draw("other-slot");
    xrr_brw_turn(-99); xrr_brw_load(0); CHECK(!strcmp(brl_msg, "NOT IN THE STICK'S LIBRARY"), "K9 LOAD: '%s'", brl_msg);
    lib_swap(0, NULL); tick(); draw("all-gone"); CHECK(HIST && brl_nit == 4 && brl_plays[0].gone && brl_plays[1].gone && brl_plays[2].gone && brl_plays[3].gone, "K10 every stick pulled while looking: the list stays, all of it greyed");
    xrr_brw_back(); CHECK(V.lvl == L_SRC && !brl_nit, "K10 BACK: no library"); draw(NULL);
    lib_swap(0, lib_make(2, NTRACKS, 0, 0)); lib_swap(1, lib_make(3, NTRACKS, 7, 0)); tick(); hist(); CHECK(HIST && brl_nit == 4 && !brl_plays[0].gone && !brl_plays[1].gone && !brl_plays[3].gone, "K11 both back where they were: all as before");
    play(2, 0, 11, 5000); tick(); CHECK(brl_plays[0].gone == 2 && !strcmp(name(0), TRACKS[11].title), "K12 a song from a folder, without a number: named, not loaded");
    play(2, 101, 1, 5400); tick(); CHECK(brl_nit == 6 && brl_it[0].key == 101 && brl_it[4].key == 101 && brl_plays[0].at == 5400 && brl_plays[4].at == 252, "K13 the same song twice: two rows, each with its time");
    xrr_brw_turn(-99); xrr_brw_turn(4); play(2, 107, 7, 6000); tick(); CHECK(V.cur == 5 && brl_plays[5].at == 252, "K13 and the cursor knows which of the two it is on"); draw("twice");

    /* INFO */
    xrr_browser_info_tap(); tick(); xrr_brw_turn(-99); draw("info"); CHECK(info() && !strcmp(info()->line[0].what, "HEARD") && !strcmp(info()->line[0].text, "1:40:00 SET TIME") && !strcmp(info()->line[1].what, "ALBUM"), "K14 INFO: when it was played, then the album: '%s'", info()->line[1].text);
    lib_swap(1, NULL); tick(); xrr_brw_turn(-99); while (brl_plays[V.cur].gone != 1) xrr_brw_turn(1); draw("info-gone"); CHECK(!strcmp(info()->line[1].text, "STICK IS OUT") && !info()->time[0] && !info()->rating, "K14 of a song that is gone: what the history knows, and that its stick is not in");
    xrr_brw_back(); draw("info-row"); CHECK(!strcmp(info()->name, "HISTORY") && !strcmp(info()->num, "7") && !strcmp(info()->unit, "SONGS PLAYED"), "K14 of the row: %s %s", info()->num, info()->unit);
    xrr_browser_info_tap(); tick();

    /* the marks */
    tracks(); draw("marks"); CHECK(marks() == (1u << 1 | 1u << 3 | 1u << 5 | 1u << 7), "K15 the other lists: a tick on what was played, and only on that (rows %x)", marks());
    V.top = 0; V.cur = 0; draw(NULL);
    CHECK(grey_title(0, 1, UI_RGB(110, 120, 140)) > 4 && grey_title(0, 0, UI_RGB(110, 120, 140)) == 0, "K15 original: a played row's name is grey, an unplayed one's is not");
    CHECK(grey_title(1, 1, UI_DIM) > 4 && grey_title(1, 0, UI_DIM) == 0, "K15 professional: a played row's name is grey, an unplayed one's is not");
    play(2, 100, 0, 6100); CHECK(tick() && (marks() & 1), "K15 a song counts while the list is open: its tick comes"); draw(NULL);
    D[0].st = 18; D[0].kind = 2; D[0].id = 101; T += 400; tick(); draw("marks-deck"); D[0].st = 1; D[0].id = 0; T += 400; tick(); draw(NULL);
    lib_swap(0, lib_make(2, NTRACKS, 9, 0)); CHECK(!marks(), "K16 read again, the list not yet: no tick from the new numbers"); tick(); CHECK(!marks(), "K16 another stick in the slot: its songs have none"); draw(NULL);
    lib_swap(0, lib_make(2, NTRACKS, 0, 0)); tick(); CHECK((marks() & 0xff) == (1u | 1u << 1 | 1u << 3 | 1u << 5 | 1u << 7), "K16 the first one again: they are back"); draw(NULL);

    /* full, and the widest */
    for (uint32_t i = 0; i < 230; i++) play(2 + (int)(i & 1), 100 + i % NTRACKS, i % NTRACKS + (i & 1 ? 7 : 0), 7000 + 200 * i);
    hist(); tick(); draw("full"); CHECK(brl_nit == HIST_MAX && brl_plays[0].at == 7000 + 200 * 229, "K17 230 more: the last 200");
    uint32_t wide = (uint32_t)sp_add("WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", 40);
    for (int i = 0; i < 8; i++) { brl_it[i].name = brl_it[i].artist = wide; brl_it[i].bpm_x100 = 20800; strcpy(brl_it[i].keyt, i & 1 ? "Bbm" : "10A"); brl_plays[i].at = 86399; brl_it[i].stems = i & 1; brl_plays[i].gone = 0; }
    V.cur = 0; V.top = 0; brl_list_nr++; draw("widest");
    CHECK(clear_strip(1, 404, 412) && clear_strip(1, 548, 556) && clear_strip(1, 620, 631) && clear_strip(1, 679, 690) && clear_strip(0, 360, 368) && clear_strip(0, 640, 652) && clear_strip(0, 688, 694), "K18 with the widest words and 23:59:59 the columns never touch");
    CHECK(!g_bad, "K19 every picture is the same whether it is drawn over the last one or from nothing");

    on_stick(); CHECK(!g_bad, "K19 the same for the stick's lists");

    /* what it costs in a large library */
    g_again_too = 0; lib_swap(1, NULL); lib_swap(0, lib_make(2, 20000, 0, 0)); tick(); tracks();
    struct timespec a, z; clock_gettime(CLOCK_MONOTONIC, &a); for (int i = 0; i < 20000; i++) marks(); clock_gettime(CLOCK_MONOTONIC, &z);
    printf("     the ticks of 8 rows against 200 songs: %.1f us (here)\n", ((z.tv_sec - a.tv_sec) * 1e6 + (z.tv_nsec - a.tv_nsec) * 1e-3) / 20000);

    pthread_t th[2]; pthread_create(&th[0], NULL, t_worker, NULL); pthread_create(&th[1], NULL, t_set, NULL);
    unsigned r = 3; int n = 0; for (int i = 0; i < 3000; i++) { r = r * 1103515245u + 12345; tick(); unsigned w = r >> 16; if (w % 5 == 0) xrr_brw_push(); else if (w % 11 == 0) { if (xrr_brw_back()) xrr_brw_open(); } else if (w % 13 == 0) xrr_brw_load(0); else if (w % 17 == 0) hist(); else xrr_brw_turn((int)(w % 21) - 10); if (i % 3 == 0) { xrr_brw_draw(g_px[i & 1], &LOOK[i & 1]); n++; } }
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELEASE); pthread_join(th[0], NULL); pthread_join(th[1], NULL);
    CHECK(n == 1000, "K20 both sticks come and go, songs are played and the knob turned, all at once: still here");
    lib_swap(0, NULL); lib_swap(1, NULL);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
