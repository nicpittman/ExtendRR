/* host_songlist_test.c -- ExtendRR: host test of what makes our song list stand in for the player's own: the search, the places
 * (GENRE, KEY, BPM ..), the jump, the LIST MENU, the player's keys in it and the way over to the player's list.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Made-up libraries, the big one with 7,400 songs and 226 playlists. SONGLIST_PICS=<folder> writes the pictures (raw RGB565, 800 x 310),
 * with TIMES set it says how long things take here, SEED=n FUZZ=n: other random keys, and how many.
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
#define PICS "SONGLIST_PICS"
#define BRW_LIB_MORE
#include "browser_fake.h"
#include "songlist_lib.h"

extern xrr_onkey_fn t_onkey; extern int t_keys, t_tap[3], t_left, t_stock, t_can, t_stick[2];
unsigned xrr_history_gen(void) { return 1; }
int xrr_history(struct xrr_played *o, int cap) { (void)o; (void)cap; return 0; }

/* ---------------------------------- helpers -------------------------------- */
static uint32_t t_x = 1;
static uint32_t rnd(uint32_t n) { t_x ^= t_x << 13; t_x ^= t_x >> 17; t_x ^= t_x << 5; return t_x % n; }
static long now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000L + t.tv_nsec / 1000; }
static void tick(void) { T += 50; xrr_brw_tick(); }
static const char *name(int i) { return i < (int)brl_nit ? brl_sp + brl_it[i].name : ""; }
static uint32_t cur(void) { return V.cur < (int)brl_nit ? brl_it[V.cur].key : 0; }
static void on(int i) { if (i < 0) { printf("FAIL: a row that is looked for is not in the list (level %d, %u rows, waits %d)\n", (int)V.lvl, (unsigned)brl_nit, brl_waits); exit(1); } xrr_brw_turn(-9999); if (V.cur < i) xrr_brw_turn(i - V.cur); while (V.cur > i) { T += 400; xrr_brw_turn(-1); } }      /* a spin up stops at the first stick (home.h) */
static void top(void) { brw_more_off(); while (V.lvl > L_SRC || brw_find_types()) xrr_brw_back(); }
static int find(uint32_t key) { for (int i = 0; i < (int)brl_nit; i++) if (brl_it[i].key == key) return i; return -1; }
static void enter(uint32_t key) { on(find(key)); xrr_brw_push(); }
static void cat(int kind, int c) { top(); enter((uint32_t)kind); enter((uint32_t)c); tick(); }
static int msg(const char *t) { return !strcmp(brl_msg, t); }
static const brw_panel *pan(void) { return brw_pan(); }
/* the knob to that letter, as a hand would; 0 = it does not go there */
static int letter(char c)
{
    int s = 0; while (s < FIND_SYMS && brw_find_char(s) != c) s++;
    for (int n = 0; n < 60 && pan()->at != s; n++) { int was = pan()->at; xrr_brw_turn(s > was ? 1 : -1); if (pan()->at == was) return 0; }
    if (pan()->at != s) return 0;
    xrr_brw_push();
    return 1;
}
static int type(const char *w) { for (; *w; w++) if (!letter(*w)) return 0; return 1; }
static int key(unsigned id, unsigned op) { static const uint8_t b[16]; return t_onkey ? t_onkey(id, 1, op, b) : 0; }
/* a tap as the menu passes it on, a hold: the menu thread comes by meanwhile */
static void tap(unsigned id) { int k = t_tap[0], b = t_tap[1]; key(id, RRP_OP_DOWN); T += 60; tick(); key(id, RRP_OP_UP); if (t_tap[0] > k) xrr_brw_push(); if (t_tap[1] > b) xrr_brw_back(); tick(); }
static void hold(unsigned id, long ms) { int k = t_tap[0] + t_tap[1]; key(id, RRP_OP_DOWN); for (long t = 0; t < ms; t += 50) tick(); key(id, RRP_OP_UP); CHECK(t_tap[0] + t_tap[1] == k || ms < 400, "   a hold of %ld ms is no tap", ms); tick(); }
static int menu_to(const char *row)              /* the LIST MENU's cursor on that row */
{
    for (int i = 0; i < 40; i++) xrr_brw_turn(-1);
    for (int i = 0; i < 40; i++) { const brw_panel *p = pan(); if (!p || p->kind != PAN_MENU) return 0; if (!strcmp(p->row[p->cur - p->top].text, row)) return 1; xrr_brw_turn(1); }
    return 0;
}

/* -------------------------------- the letters ------------------------------- */
static void letters(void)
{
    static const struct { const char *in, *out; } W[] = {
        { "Caf\xc3\xa9", "Caf\xe9" }, { "\xc5\x81\xc3\xb3" "d\xc5\xba", "L\xf3" "dz" }, { "\xd0\x9d\xd0\xbe\xd1\x87\xd1\x8c", "Noch" }, { "\xce\x91\xce\xb8\xce\xae\xce\xbd\xce\xb1", "Athina" },
        { "\xe2\x80\x9cQuote\xe2\x80\x9d \xe2\x80\x93 It\xe2\x80\x99s\xe2\x80\xa6", "\"Quote\" - It's..." }, { "e\xcc\x81", "e" }, { "Hi \xf0\x9f\x8e\xa7", "Hi " }, { "\xe3\x81\x95\xe3\x81\x8f\xe3\x82\x89", "sakura" },
        { "\xe1\xba\xa4m", "Am" } };
    int ok = 1; char o[200];
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        size_t n = brw_font_text(o, sizeof o, W[i].in, strlen(W[i].in));
        if (strcmp(o, W[i].out) || n != strlen(o)) { ok = 0; printf("     '%s' became '%s', not '%s'\n", W[i].in, o, W[i].out); }
    }
    CHECK(ok, "A1 names in other alphabets are spelt so that they can be read and found");
    ok = 1;
    for (int k = 0; k < 20000; k++) {            /* any bytes at all: it ends, and it stays inside */
        char in[40]; const size_t n = rnd(40), cap = 1 + rnd(130); char *x = malloc(cap);
        for (size_t i = 0; i < n; i++) in[i] = (char)(rnd(3) ? 0x80 + rnd(128) : rnd(256));
        const size_t w = brw_font_text(x, cap, in, n);
        if (w >= cap || x[w]) ok = 0;
        free(x);
    }
    CHECK(ok, "A2 broken text of any kind: never more than there is room for");
}

/* -------------------------------- the search -------------------------------- */
static uint32_t found(const struct lib *l, const char *q) { struct brw_find f; return brw_find(l, g_lib_gen, q, &f) ? 0 : f.found; }
static void engine(const struct lib *l)
{
    int can = 1, sub = 1, uniq = 1, walks = 0;
    for (int w = 0; w < 60; w++) {
        char q[FIND_MOST + 2] = ""; struct brw_find f;
        for (int n = 0; n < 9; n++) {
            if (brw_find(l, g_lib_gen, q, &f)) { can = 0; break; }
            const uint64_t may = f.can; const uint32_t was = f.found; uint32_t *seen = calloc(l->n, 4);
            for (uint32_t i = 0; i < f.n; i++) uniq &= !seen[f.ti[i]]++;
            free(seen);
            if (f.likely >= 0 && !(may >> f.likely & 1)) can = 0;
            for (int s = 0; s < 36; s++) {       /* a letter is offered exactly if it leaves songs */
                char t[FIND_MOST + 3]; snprintf(t, sizeof t, "%s%c", q, brw_find_char(s));
                const uint32_t left = found(l, t);
                if ((may >> s & 1) ? !left : left && *q && q[strlen(q) - 1] != ' ') { if (can) printf("     '%s' then '%c': %u songs, offered %d\n", q, brw_find_char(s), left, (int)(may >> s & 1)); can = 0; }
                if (*q && left > was) sub = 0;
            }
            if (!may) break;
            int s = 0; do s = (int)rnd(37); while (!(may >> s & 1));
            size_t k = strlen(q); q[k] = brw_find_char(s); q[k + 1] = 0; walks++;
        }
    }
    CHECK(can, "B1 %d letters typed at random: every letter offered leaves songs, and inside a word every letter that does is offered", walks);
    CHECK(sub && uniq, "B2 a letter more never finds more, and no song is there twice");
}
static void search(void)
{
    cat(2, C_FIND);
    CHECK(brw_find_types() && pan() && pan()->kind == PAN_FIND && !pan()->word[0] && V.lvl == L_LIST && !brl_nit, "B3 SEARCH: the letters, no search from before"); draw("search-empty");
    CHECK(type("MID"), "B4 M, I, D can be typed"); draw("search-mid");
    CHECK(V.lvl == L_TRK && V.cat == C_FIND && brl_nit && strstr(name(0), "Midnight"), "B4 '%s' is the first of %d", name(0), brl_nit);
    const int n = (int)brl_nit; xrr_brw_back(); CHECK(!strcmp(pan()->word, "MI") && (int)brl_nit >= n && brw_find_char(pan()->at) == 'D', "B5 BACK takes a letter away, and the knob is on it");
    xrr_brw_push(); for (int i = 0; i < 60; i++) xrr_brw_turn(-1); CHECK(pan()->at == -1, "B6 all the way to the left: SONGS"); draw("search-songs");
    xrr_brw_push(); CHECK(!brw_find_types() && !pan() && V.lvl == L_TRK && (int)brl_nit == n, "B6 PUSH: the songs, without the letters"); draw("search-list");
    xrr_brw_turn(1); const uint32_t want = cur(); xrr_brw_load(1); CHECK(t_id == want && t_deck == 1 && t_kind == 2, "B7 LOAD 2 loads the one under the cursor");
    xrr_brw_sort(1); CHECK(brl_order.by == BY_TITLE, "B8 the songs found go in another order like every list"); xrr_brw_sort(-1);
    xrr_brw_back(); CHECK(brw_find_types() && !strcmp(pan()->word, "MID"), "B9 BACK: the letters again, as they were");
    for (int i = 0; i < 3; i++) xrr_brw_back();
    CHECK(brw_find_types() && !pan()->word[0] && brl_nit == 1 && brl_it[0].type == I_WORD && !strcmp(name(0), "MID"), "B10 without a letter: the last search is there"); draw("search-last");
    for (int i = 0; i < 60; i++) xrr_brw_turn(-1);
    xrr_brw_push(); CHECK(!brw_find_types(), "B10 PUSH on LAST: the list of them"); xrr_brw_push(); CHECK(V.lvl == L_TRK && (int)brl_nit == n, "B10 PUSH: that search once more");
    top(); cat(2, C_FIND); CHECK(type("NEVER") == 0 && pan()->found, "B11 what no song has cannot be typed"); top();
    /* two words, in any order, of different texts */
    cat(2, C_FIND); type("NIGHT MARA"); CHECK(brl_nit >= 1, "B12 two words: %u songs, '%s'", brl_nit, name(0)); draw("search-two"); top();
    /* one song left: LOAD takes it, no further push */
    cat(2, C_FIND); int one = 0;
    for (int i = 0; i < 24 && brw_find_types() && !one; i++) { if (pan()->at < 0) break; xrr_brw_push(); one = brl_nit == 1; }
    if (one) { t_id = 0; const uint32_t k = brl_it[0].key; xrr_brw_load(0); CHECK(t_id == k && !brw_find_types(), "B13 only one song left: LOAD 1 loads it at once"); }
    top();
    cat(2, C_FIND); type("A"); t_id = 0; xrr_brw_load(0); CHECK(!t_id && !brw_find_types() && msg("CHOOSE A SONG, THEN LOAD"), "B14 many left: LOAD goes into the songs, and loads none"); top();
    /* the stick is read again, and goes, while letters are chosen */
    cat(2, C_FIND); type("MI"); const int was = (int)brl_nit; lib_swap(0, big(2, 7400, 1)); tick(); CHECK(brw_find_types() && (int)brl_nit == was && !strcmp(pan()->word, "MI"), "B15 the stick is read again: the same letters, the same songs"); draw("search-reread");
    lib_swap(0, NULL); tick(); CHECK(V.lvl == L_SRC && !pan(), "B16 the stick is pulled: the sticks"); xrr_brw_turn(1); xrr_brw_push(); draw(NULL);
    lib_swap(0, big(2, 7400, 0)); tick(); top();
}

/* --------------------------------- the places -------------------------------- */
static void places(void)
{
    static const int C[] = { C_GENRE, C_KEY, C_BPM, C_ALBUM, C_LABEL, C_YEAR, C_RATING, C_COLOR, C_DATE };
    for (unsigned k = 0; k < sizeof C / sizeof *C; k++) {
        const struct lib *l = g_lib[0]; const struct brw_group *g; int ok = 1; uint32_t sum = 0, real = 0;
        pthread_mutex_lock(&g_lib_mx);
        const uint32_t n = brw_groups(l, C[k], &g);
        uint8_t *seen = calloc(l->n, 1);
        for (uint32_t i = 0; i < n; i++) {
            const uint32_t *t = brw_group_songs(l, &g[i]); sum += g[i].cnt; real += g[i].v != 0;
            if (!g[i].cnt || (!g[i].v && i != n - 1)) ok = 0;
            for (uint32_t s = 0; s < g[i].cnt; s++) { ok &= !seen[t[s]]++ && brw_place_value(l, t[s], C[k]) == g[i].v; }
        }
        free(seen);
        ok &= sum == l->n && real == brw_place_count(l, C[k]);
        pthread_mutex_unlock(&g_lib_mx);
        cat(2, C[k]); char f[40]; snprintf(f, sizeof f, "place-%d", C[k]); draw(f);
        ok &= V.lvl == L_LIST && brl_nit == n && brl_it[0].type == I_GROUP;
        on((int)(n / 2)); const uint32_t key = cur(), cnt = brl_it[V.cur].cnt; char nm[64]; snprintf(nm, sizeof nm, "%s", name(V.cur)); const int at = V.cur;
        xrr_brw_push(); ok &= V.lvl == L_TRK && brl_nit == cnt && !strcmp(V.ctxname, nm);
        lib_swap(0, big(2, 7400, 1 + k)); tick(); ok &= V.lvl == L_TRK && brl_nit == cnt && !strcmp(V.ctxname, nm);       /* its number is another one now */
        xrr_brw_back(); ok &= V.lvl == L_LIST && V.cur == at; (void)key;
        CHECK(ok, "C%u %s: %u of them, every song in one, as many as the row says; read again it is still '%s'", k + 1, brw_cat_name(C[k]), n, nm);
    }
    lib_swap(0, big(2, 7400, 0)); tick(); top();
    struct lib *bare = lib_make(2, 30, 0, 0); for (uint32_t i = 0; i < bare->n; i++) { bare->t[i].rating = 0; bare->t[i].color = 0; bare->t[i].added = 0; }
    lib_swap(0, bare); tick(); top(); enter(2);
    int none = 1; for (int i = 0; i < (int)brl_nit; i++) none &= brl_it[i].key != C_RATING && brl_it[i].key != C_COLOR && brl_it[i].key != C_DATE && brl_it[i].key != C_LABEL && brl_it[i].key != C_YEAR;
    CHECK(none && find(C_GENRE) >= 0, "C10 what no song of the stick has is no category: %u rows", brl_nit); draw("categories-few");
    lib_swap(0, big(2, 7400, 0)); tick(); top(); enter(2); draw("categories"); on(99); draw("categories-end");
}

/* ----------------------------- the jump, the menu ---------------------------- */
static void jumps(void)
{
    cat(2, C_TRACK); while (brl_order.by != BY_TITLE) xrr_brw_sort(brl_order.by < BY_TITLE ? 1 : -1);
    on(0); hold(RRP_KEY_KNOB, 600); CHECK(pan() && pan()->kind == PAN_JUMP, "D1 the knob held: the jump"); draw("jump");
    int ok = 1, steps = 0; char last = 0;
    for (;; steps++) {
        const int c = V.cur; xrr_brw_turn(1);
        if (V.cur == c || steps > 60) break;
        char f = (char)toupper((unsigned char)name(V.cur)[0]), b = (char)toupper((unsigned char)name(V.cur - 1)[0]);
        if (brw_find_letter((unsigned char)f) == brw_find_letter((unsigned char)b) && isalpha((unsigned char)f)) ok = 0;
        if (f == 'M' && !last) { draw("jump-m"); last = f; }
    }
    CHECK(ok && steps > 15 && steps <= 40, "D2 every turn is the first song of the next letter: %d turns through 7,400 songs", steps);
    const int at = V.cur; xrr_brw_turn(-1); CHECK(V.cur < at, "D3 and back"); xrr_brw_push(); CHECK(!pan() && V.lvl == L_TRK, "D3 PUSH ends it, the song under the cursor stays");
    hold(RRP_KEY_KNOB, 600); T += 5000; tick(); CHECK(!pan(), "D4 nobody turns: it goes by itself");
    /* by BPM */
    while (brl_order.by != BY_BPM) xrr_brw_sort(1);
    on(0); brw_jump_go(); xrr_brw_turn(1); xrr_brw_turn(1); draw("jump-bpm"); CHECK(!strcmp(pan()->what, "tempo") && atoi(pan()->big) > 60, "D5 sorted by BPM: from one BPM to the next, %s, %s, %s", pan()->before, pan()->big, pan()->after); xrr_brw_back(); CHECK(!pan() && V.lvl == L_TRK, "D5 BACK ends only the jump");
    /* every order */
    ok = 1;
    for (int k = 0; k < BRW_STEPS; k++) {
        if (!(brl_order.can >> brw_step[k].by & 1)) continue;
        brw_order_by(brw_step[k].by, brw_step[k].down); on(0); brw_jump_go(); int n = 0;
        while (n < 9999) { int c = V.cur; xrr_brw_turn(1); if (c == V.cur) break; n++; if (!pan()->big[0]) ok = 0; }
        while (n-- > -5) xrr_brw_turn(-1);
        if (V.cur) { ok = 0; printf("     by %s: back at %d\n", brw_by_name[brw_step[k].by], V.cur); }
        draw(NULL); brw_more_off();
    }
    CHECK(ok, "D6 in every order: to the end and back to the first song");
    brw_order_by(brl_sort.own, 0);
    cat(2, C_ARTIST); brw_jump_go(); xrr_brw_turn(1); xrr_brw_turn(1); CHECK(pan() && !strcmp(pan()->what, "letter"), "D7 the artists too: %s", pan()->big); draw("jump-artist"); brw_more_off();
}
static void menus(void)
{
    cat(2, C_TRACK); on(12);
    tap(RRP_KEY_MENU); CHECK(pan() && pan()->kind == PAN_MENU, "E1 MENU: the LIST MENU"); draw("menu");
    CHECK(menu_to("Sort by"), "E2 Sort by"); xrr_brw_push(); draw("menu-sort"); CHECK(pan()->n > 10, "E2 every order: %d", pan()->n);
    const uint32_t song = cur(); CHECK(menu_to("DATE ADDED"), "E3 DATE ADDED"); xrr_brw_push(); CHECK(!pan() && brl_order.by == BY_DATE && brl_order.down && cur() == song, "E3 the newest first, the cursor on its song"); draw("by-date");
    tap(RRP_KEY_MENU); xrr_brw_push(); CHECK(pan()->row[pan()->cur - pan()->top].on, "E4 the menu knows it: the cursor is on the order in force"); xrr_brw_back(); CHECK(pan() && !strcmp(pan()->title, "LIST MENU"), "E4 BACK: one step"); xrr_brw_back(); CHECK(!pan() && V.lvl == L_TRK, "E4 BACK: the list");
    tap(RRP_KEY_MENU); menu_to("More like it"); xrr_brw_push(); draw("menu-like"); CHECK(menu_to("GENRE"), "E5 songs of its genre"); char w[48]; snprintf(w, sizeof w, "%s", pan()->row[pan()->cur - pan()->top].val);
    xrr_brw_push(); CHECK(V.cat == C_GENRE && V.lvl == L_TRK && !strcmp(V.ctxname, w) && cur() == song, "E5 GENRE > %s, on the same song", w); draw("genre"); xrr_brw_turn(3); xrr_brw_back(); CHECK(V.cat == C_TRACK && V.lvl == L_TRK && cur() == song, "E6 BACK: the list it came from, on the song");
    tap(RRP_KEY_MENU); menu_to("More like it"); xrr_brw_push(); menu_to("ARTIST"); xrr_brw_push(); CHECK(V.cat == C_ARTIST && V.lvl == L_TRK && cur() == song, "E7 ARTIST > %s", V.ctxname); xrr_brw_back(); CHECK(V.cat == C_TRACK && cur() == song, "E7 and back");
    tap(RRP_KEY_MENU); menu_to("Search"); xrr_brw_push(); CHECK(brw_find_types(), "E8 Search"); type("SUN"); xrr_brw_back(); xrr_brw_back(); xrr_brw_back(); xrr_brw_back(); CHECK(V.cat == C_TRACK && V.lvl == L_TRK && cur() == song, "E8 BACK out of an empty search: where it was asked for");
    /* the queue */
    cat(2, C_PLAYLIST); enter(3); const int n = (int)brl_nit; tap(RRP_KEY_MENU); menu_to("Whole list to Up Next"); xrr_brw_push(); CHECK(brw_up_count() == (n < 99 ? n : 99) && brl_msg[0], "E9 the whole list to UP NEXT: %d, '%s'", brw_up_count(), brl_msg); draw("queued");
    tap(RRP_KEY_MENU); menu_to("Clear Up Next"); xrr_brw_push(); CHECK(!brw_up_count(), "E10 and all off again");
    xrr_brw_back(); on(find(3)); xrr_brw_tag(0); CHECK(brw_up_count() == n && V.lvl == L_LIST && cur() == 3, "E11 TAG TRACK on a playlist: all of it, and the cursor stays"); xrr_brw_tag(0); CHECK(brw_up_count() == n && msg("ALL SONGS ARE ALREADY IN UP NEXT"), "E11 again: nothing is there twice"); brw_queue_none();
    #define WHOLE() (menu_to("Whole list to Up Next") ? pan()->row[pan()->cur - pan()->top].val : "-")
    cat(2, C_TRACK); tap(RRP_KEY_MENU); CHECK(!strcmp(WHOLE(), "the first 99"), "E11 a list longer than the queue: it says how many (%s)", WHOLE()); xrr_brw_push(); CHECK(brw_up_count() == 99, "E11 and so it is"); tick();
    tap(RRP_KEY_MENU); CHECK(!strcmp(WHOLE(), "full"), "E11 no room left: it says so"); xrr_brw_push(); CHECK(brw_up_count() == 99 && !strncmp(brl_msg, "UP NEXT IS FULL", 15), "E11 and adds none: %s", brl_msg); brw_queue_none();
    /* the info panel, for those who do not know of INFO */
    tap(RRP_KEY_MENU); CHECK(menu_to("Cover and details"), "E11 Cover and details"); const int was = brw_info_shown(); xrr_brw_push(); CHECK(!pan() && brw_info_shown() != was, "E11 is INFO"); draw("menu-info"); while (brw_info_shown() != was) brw_info_switch(); tick();
    /* the menu is about the list it was asked for */
    cat(2, C_TRACK); tap(RRP_KEY_MENU); xrr_brw_upnext(0); CHECK(!pan() && V.cat == C_UP, "E11 SHIFT + TAG LIST with the menu open: UP NEXT, and the menu goes"); tap(RRP_KEY_MENU); CHECK(!menu_to("Sort by"), "E11 the queue has its own order: no Sort by"); brw_more_off(); xrr_brw_upnext(0); CHECK(V.cat == C_TRACK, "E11 and back");
    /* a song is being moved in the queue, and another key leads out of it */
    cat(2, C_TRACK); for (int i = 0; i < 3; i++) { xrr_brw_tag(0); xrr_brw_turn(1); } on(400); xrr_brw_upnext(0); tap(RRP_KEY_MENU); CHECK(menu_to("Move this song"), "E11 UP NEXT has the row Move this song"); xrr_brw_push(); CHECK(brl_moving && msg("TURN TO MOVE, PUSH TO SET"), "E11 a song is being moved"); xrr_brw_turn(1);
    tap(RRP_KEY_MENU); menu_to("More like it"); xrr_brw_push(); menu_to("GENRE"); xrr_brw_push(); CHECK(V.cat == C_GENRE && !brl_moving && brw_up_count() == 3, "E11 More like it leads out of the queue: it stays where it was"); on(300); tick(); tick(); brw_queue_none(); tick();
    /* the player's own list */
    t_left = t_stock = 0; tap(RRP_KEY_MENU); menu_to("Stock list"); draw("menu-stock"); xrr_brw_push(); CHECK(t_left == 1 && t_stock == 1, "E12 the player's own list: its key is pressed and ours goes");
    t_can = -1; tap(RRP_KEY_MENU); menu_to("Stock list"); xrr_brw_push(); CHECK(t_left == 1 && msg("NOT FROM THIS SCREEN. USE TAG LIST"), "E12 where that cannot be: it says so and stays"); t_can = 1;
    top();
}
static void sticks(void)
{
    top(); t_stick[1] = RRP_STICK_BARE; tick(); on(2); draw("bare-stick");         /* row 0 is BEST MATCHES */
    CHECK(brl_nit == 4 && brl_it[2].type == I_STOCK && strstr(name(2), "no rekordbox library"), "G1 a stick without a library has a row: '%s'", name(2));
    t_left = t_stock = 0; xrr_brw_push(); CHECK(t_left == 1 && t_stock == 1, "G2 PUSH: the player's own list, which has its folders");
    tap(RRP_KEY_SRC_FIRST + 3); CHECK(V.lvl == L_SRC && brl_it[V.cur].type == I_STOCK, "G3 USB 2: on that row");
    t_stick[1] = RRP_STICK_BAD; tick(); CHECK(strstr(name(2), "cannot be read") != NULL, "G4 a damaged library: '%s'", name(2)); t_stick[1] = RRP_STICK_LIBRARY; tick(); CHECK(strstr(name(2), "loading songs") != NULL, "G4 one that is being read: '%s'", name(2));
    on(2); t_left = t_stock = 0; xrr_brw_push(); CHECK(!t_left && !t_stock && brl_waits == 3 && !brl_nit && V.lvl == L_SRC, "G4 PUSH on it: our page waits for its songs, the player's own list does not come"); draw("loading");
    xrr_brw_turn(1); xrr_brw_push(); tick(); CHECK(brl_waits == 3 && !t_left && !t_stock, "G4 the knob does nothing there"); CHECK(!xrr_brw_back() && !brl_waits && V.lvl == L_SRC && brl_nit && brl_it[V.cur].type == I_STOCK, "G4 BACK: the start page, on that row"); tick(); CHECK(!brl_waits, "G4 and it stays there");
    lib_swap(1, lib_make(3, NTRACKS, 7, 0)); tick(); CHECK(brl_it[2].type == I_SRC, "G5 then it is there"); draw("two-sticks");
    cat(2, C_TRACK); tap(RRP_KEY_SRC_FIRST + 3); CHECK(V.lvl == L_CAT && V.src == 3, "G6 USB 2 from anywhere: what it has"); tap(RRP_KEY_SRC_FIRST + 2); CHECK(V.lvl == L_CAT && V.src == 2, "G6 USB 1");
    lib_swap(1, NULL); t_stick[1] = 0; tick(); tap(RRP_KEY_SRC_FIRST + 3); CHECK(V.lvl == L_SRC && msg("NO STICK WITH SONGS IN USB2"), "G7 no stick there: it says so");
    t_stick[1] = RRP_STICK_LIBRARY; tick(); tap(RRP_KEY_SRC_FIRST + 3); CHECK(V.lvl == L_SRC && brl_waits == 3, "G8 pressed while it is being read: our page, and it says so");
    lib_swap(1, lib_make(3, 20, 5, 0)); tick(); CHECK(V.lvl == L_CAT && V.src == 3 && !brl_msg[0], "G8 it is read: in, by itself (level %d, stick %d)", V.lvl, V.src);
    lib_swap(1, NULL); tick(); tap(RRP_KEY_SRC_FIRST + 3); xrr_brw_back(); lib_swap(1, lib_make(3, 20, 5, 0)); tick(); CHECK(V.lvl == L_SRC, "G8 somebody turned away meanwhile: nothing moves by itself");
    lib_swap(1, NULL); t_stick[1] = RRP_STICK_BARE; tick(); t_left = t_stock = 0; tap(RRP_KEY_SRC_FIRST + 3); CHECK(V.lvl == L_SRC && brl_it[V.cur].type == I_STOCK && !t_left && !t_stock, "G8 a stick that only the player can show: on its row, and only a PUSH there leaves ours");
    t_stick[1] = RRP_STICK_LIBRARY; tick(); tap(RRP_KEY_SRC_FIRST + 3); CHECK(brl_waits == 3, "G9 it waits"); t_stick[1] = RRP_STICK_BAD; tick(); CHECK(!brl_waits && brl_nit, "G9 it cannot be read after all: the start page says so"); t_stick[1] = 0; tick();
    xrr_brw_back(); lib_swap(0, NULL); t_stick[0] = RRP_STICK_LIBRARY; V.lvl = L_SRC; xrr_brw_open(); CHECK(brl_waits == 2, "G10 opened while the only stick is read: LOADING SONGS at once"); lib_swap(0, lib_make(2, NTRACKS, 7, 0)); tick(); CHECK(!brl_waits && V.lvl == L_CAT && V.src == 2, "G10 then its songs, by themselves");
    lib_swap(0, NULL); t_stick[1] = RRP_STICK_LIBRARY; xrr_brw_open(); CHECK(!brl_waits && brl_nit >= 2, "G11 both are read: the start page has a row for each"); lib_swap(0, big(2, 7400, 0)); t_stick[0] = t_stick[1] = 0; tick();
}
/* SONGS WITH STEMS: a row on the opening page and one below the stick, only where there are some; and the list that the Stems page opens */
static void stems_give(struct lib *l, uint32_t n) { free(l->stem_trk); l->stem_trk = n ? malloc(n * 4) : NULL; l->nstem_trk = n; for (uint32_t i = 0; i < n; i++) l->stem_trk[i] = l->by_title[i * 3]; g_lib_gen++; }
static void stems_(void)
{
    top(); tick(); CHECK(find(HOME_STEMS) < 0 && find(HOME_STEMS2) < 0, "J1 no song has stems: no row");
    enter(2); CHECK(find(C_STEMS) < 0, "J1 and none below the stick");
    top(); xrr_brw_open(); xrr_brw_stems(); CHECK(msg("NO SONGS WITH STEMS ON THE STICKS") && V.cat != C_STEMS, "J1 the Stems page asks all the same: it says so");
    stems_give(g_lib[0], 5); top(); tick(); int i = find(HOME_STEMS);
    CHECK(i >= 0 && !strcmp(name(i), "SONGS WITH STEMS") && brl_it[i].cnt == 5, "J2 five have some: a row on the opening page with the number"); draw("stems-home");
    enter(HOME_STEMS); brw_order_by(BY_TITLE, 0); tick(); int ok = V.lvl == L_TRK && V.cat == C_STEMS && brl_nit == 5; for (uint32_t k = 0; ok && k < 5; k++) ok = brl_it[k].key == g_lib[0]->t[g_lib[0]->by_title[k * 3]].id;
    CHECK(ok, "J3 PUSH: those five, by title"); draw("stems-list");
    brw_order_by(BY_BPM, 0); tick(); CHECK(brw_order_now() && brw_order_now()->by == BY_BPM && brl_nit == 5, "J4 they can be put in another order, as any list"); brw_order_by(BY_TITLE, 0); tick();
    CHECK(!xrr_brw_back() && V.lvl == L_SRC && brl_it[V.cur].key == HOME_STEMS, "J5 BACK: the opening page, on that row");
    cat(2, C_STEMS); CHECK(V.lvl == L_TRK && brl_nit == 5, "J6 below the stick as well"); CHECK(!xrr_brw_back() && V.lvl == L_CAT && brl_it[V.cur].key == C_STEMS, "J6 BACK: what the stick has");
    cat(2, C_TRACK); xrr_brw_open(); xrr_brw_stems(); CHECK(V.cat == C_STEMS && brl_nit == 5, "J7 from the Stems page: at once"); CHECK(xrr_brw_back() == 1 && V.cat == C_TRACK, "J7 BACK closes it, and the list is where it was");
    xrr_brw_open(); xrr_brw_stems(); xrr_brw_open(); CHECK(V.cat == C_STEMS && !xrr_brw_back(), "J8 opened with BROWSE afterwards: BACK is an ordinary one");
    lib_swap(1, big(3, 300, 0)); stems_give(g_lib[1], 2); top(); tick(); CHECK(find(HOME_STEMS) >= 0 && find(HOME_STEMS2) == find(HOME_STEMS) + 1, "J9 both sticks have some: a row for each"); enter(HOME_STEMS2); CHECK(V.src == 3 && brl_nit == 2, "J9 the second one's");
    stems_give(g_lib[1], 0); tick(); CHECK(V.lvl == L_CAT && V.src == 3, "J10 switched off while it is open: back to the stick, no empty list"); lib_swap(1, NULL); stems_give(g_lib[0], 0); top(); tick();
}
static void keys_(void)
{
    cat(2, C_PLAYLIST); enter(3); on(4);
    hold(RRP_KEY_BACK, 600); CHECK(V.lvl == L_CAT && V.src == 2, "H1 BACK held: the top. One stick: what it has");
    tap(RRP_KEY_BACK); CHECK(V.lvl == L_SRC, "H2 a tap is BACK as always"); tap(RRP_KEY_KNOB); CHECK(V.lvl == L_CAT, "H2 and PUSH as always");
    t_keys = 0; const int k = t_tap[0]; CHECK(!key(RRP_KEY_KNOB, RRP_OP_DOWN) && !key(RRP_KEY_KNOB, RRP_OP_UP) && !key(RRP_KEY_MENU, RRP_OP_DOWN) && !key(RRP_KEY_BACK, RRP_OP_DOWN) && t_tap[0] == k, "H3 our list is not on the screen: every key is the player's");
    key(RRP_KEY_BROWSE, RRP_OP_DOWN); t_keys = 1; for (int i = 0; i < 16; i++) tick(); CHECK(brw_find_types(), "H4 BROWSE held: the list opens, and then SEARCH"); key(RRP_KEY_BROWSE, RRP_OP_UP); top();
    key(RRP_KEY_SHIFT, RRP_OP_DOWN); CHECK(!key(RRP_KEY_KNOB, RRP_OP_DOWN) && !key(RRP_KEY_MENU, RRP_OP_DOWN), "H5 with SHIFT they are not ours"); key(RRP_KEY_KNOB, RRP_OP_UP); key(RRP_KEY_SHIFT, RRP_OP_UP);
    key(RRP_KEY_KNOB, RRP_OP_DOWN); t_keys = 0; CHECK(key(RRP_KEY_KNOB, RRP_OP_UP), "H6 closed while the knob is down: its release does not reach the player alone"); t_keys = 1;
}

/* --------------------------------- random keys ------------------------------- */
static int t_sounds;                             /* a bit for each deck that goes on, or stands, with its song in memory and its stick out */
int xrr_keep_sounds(int d, int *kind, uint32_t *id) { if (!(t_sounds >> d & 1)) return -1; *kind = 2; *id = 77; return 100; }
/* a deck comes into any state it can be in: empty, unloaded, loading, a song that stands or plays, no file, and its stick gone while it stands or plays */
static void any_deck(int d)
{
    static const uint8_t ST[] = { 1, 6, 7, 18, 18, 19, 6, 6 }, PLAYS[] = { 0, 0, 0, 0, 1, 0, 0, 1 }; const uint32_t i = rnd(8);
    D[d].st = ST[i]; D[d].kind = 2 + (int)rnd(2); D[d].id = 1 + rnd(60); D[d].plays = PLAYS[i]; t_sounds = (t_sounds & ~(1 << d)) | (i > 5) << d;
}
static int cuts(void) { const int d = free_deck(); return d >= 0 && D[d].plays; }          /* PUSH would take a deck that is heard, without asking */
static void fuzz(int n)
{
    int bad = 0;
    static const unsigned K[] = { RRP_KEY_KNOB, RRP_KEY_BACK, RRP_KEY_BROWSE, RRP_KEY_MENU, RRP_KEY_SRC_FIRST + 2, RRP_KEY_SRC_FIRST + 3 };
    g_again_too = 0;
    for (int i = 0; i < n && !bad; i++) {
        switch (rnd(23)) {
        case 0: case 1: case 2: case 3: case 4: { static const int D[] = { 1, -1, 1, -1, 5, -5, 12, -12, 25, -25, 400, -400 }; xrr_brw_turn(D[rnd(12)]); break; }
        case 5: case 6: case 7: case 8: xrr_brw_push(); break;
        case 9: case 10: if (xrr_brw_back()) xrr_brw_open(); break;
        case 11: xrr_brw_load((int)rnd(2)); break;
        case 12: xrr_brw_tag((int)rnd(2)); break;
        case 13: xrr_brw_sort(rnd(2) ? 1 : -1); break;
        case 14: xrr_brw_only(); break;
        case 15: brw_menu_go(); break;
        case 16: brw_jump_go(); break;
        case 17: xrr_brw_upnext((int)rnd(2)); break;
        case 18: { unsigned k = K[rnd(6)]; if (rnd(2)) tap(k); else { key(k, RRP_OP_DOWN); for (int t = 0; t < 16; t++) tick(); key(k, RRP_OP_UP); } break; }
        case 19: xrr_browser_info_tap(); break;
        case 20: if (!rnd(6)) { const int k = (int)rnd(2); lib_swap(k, !rnd(4) ? NULL : rnd(2) ? lib_make(2 + k, 1 + rnd(60), rnd(30), (int)rnd(2)) : big(2 + k, 100 + rnd(900), rnd(9))); t_stick[k] = (int)rnd(4); } break;
        case 22: any_deck((int)rnd(2)); if (cuts()) { bad = i + 1; printf("     after %d: PUSH takes a deck that plays (%u %u, kept %d)\n", i, D[0].st, D[1].st, t_sounds); } break;
        case 21: if (!rnd(9)) xrr_brw_open(); T += rnd(6000); break;
        }
        if (rnd(3)) tick();
        if (!rnd(4)) draw(NULL);
        if (V.cur < 0 || (brl_nit && V.cur >= (int)brl_nit) || V.top < 0 || (brl_nit && (V.cur < V.top || V.cur >= V.top + BRW_ROWS))) { bad = i + 1; printf("     after %d: cur %d top %d of %u, level %d cat %d\n", i, V.cur, V.top, brl_nit, V.lvl, V.cat); }
        const brw_panel *p = pan(); if (p && p->kind == PAN_MENU && (p->cur < p->top || p->cur >= p->n)) { bad = i + 1; printf("     after %d: menu '%s' cur %d top %d of %d, level %d cat %d, %u items\n", i, p->title, p->cur, p->top, p->n, V.lvl, V.cat, brl_nit); }
    }
    CHECK(!bad, "Z1 %d random keys, sticks that come and go, decks in any state: the cursor is always on the screen, and PUSH never takes a deck that plays", n);
    g_again_too = 1; brw_dirty(); draw("after-fuzz");
}

/* --------------------------- a LOAD while the deck is loading ------------------------- */
static struct { int n, deck, bad; char words[64], plain[80]; } g_told;
int xrr_warn_say(const struct xrr_warn *w)
{
    g_told.n++; g_told.deck = w->deck; g_told.bad |= strlen(w->words) > 28 || strlen(w->plain) > 62;
    snprintf(g_told.words, sizeof g_told.words, "%s", w->words); snprintf(g_told.plain, sizeof g_told.plain, "%s", w->plain); return 1;
}
static void kept_press(void)
{
    top(); cat(2, C_TRACK); on(5); const uint32_t k = cur(); D[0].st = 7; D[0].kind = 2; D[0].id = 3; t_id = 0;
    xrr_brw_load(0); CHECK(t_id == k && rrp_load_waits() && msg("YOUR SONG IS NEXT ON DECK 1"), "P1 LOAD on a deck that is loading: kept, and it says so ('%s')", brl_msg);
    for (int i = 0; i < 140; i++) tick(); CHECK(msg("YOUR SONG IS NEXT ON DECK 1"), "P2 as long as it waits"); xrr_brw_turn(3); CHECK(cur() != k && rrp_load_waits(), "P2b the list goes on meanwhile"); draw("load-kept");
    D[0].st = 18; t_result[0] = RRP_LOAD_ASKED; tick(); int a = msg("LOADING YOUR SONG ON DECK 1"); t_result[0] = RRP_LOAD_THERE; tick(); CHECK(a && msg("LOADED ON DECK 1"), "P3 then it is loaded, and that is said too");
    static const struct { int r; const char *t; } E[] = { { RRP_LOAD_OTHER, "DECK 2 HAS ANOTHER SONG. LOAD AGAIN" }, { RRP_LOAD_LATE, "DECK 2 TOOK TOO LONG. LOAD AGAIN" }, { RRP_LOAD_OUT, "THE STICK WITH THIS SONG IS OUT" }, { RRP_LOAD_NOT, "DECK 2 DID NOT LOAD THE SONG. TRY AGAIN" }, { RRP_LOAD_NO_FILE, "DECK 2: FILE NOT FOUND. INSERT THE STICK AGAIN" } };
    int ok = 1; for (unsigned i = 0; i < sizeof E / sizeof *E; i++) { D[1].st = 7; xrr_brw_load(1); t_result[1] = E[i].r; tick(); if (!msg(E[i].t)) { ok = 0; printf("     %d: '%s'\n", E[i].r, brl_msg); } draw(NULL); }
    CHECK(ok, "P4 or it comes to nothing: why, each in its own words");
    const int lvl = V.lvl; xrr_brw_load(1); xrr_brw_back(); CHECK(!rrp_load_waits() && msg("LOAD 2 CANCELLED") && V.lvl == lvl, "P5 BACK takes the press back and does nothing else"); xrr_brw_back(); CHECK(V.lvl != lvl, "P5b the next BACK is a BACK");
    cat(2, C_TRACK); ok = 1; g_told.n = 0;
    for (unsigned i = 0; i < sizeof E / sizeof *E; i++) { D[1].st = 7; xrr_brw_load(1); xrr_brw_kept(0); const int none = !g_told.n; t_result[1] = RRP_LOAD_ASKED; xrr_brw_kept(0); t_result[1] = E[i].r; xrr_brw_kept(0); xrr_brw_kept(0); ok &= none && g_told.n == 1 && g_told.deck == 2 && !g_told.bad; g_told.n = 0; }
    CHECK(ok && !strcmp(g_told.words, "YOUR SONG DID NOT LOAD"), "P6 the list is closed: once on the line for messages ('%s', '%s')", g_told.words, g_told.plain);
    D[1].st = 7; xrr_brw_load(1); t_result[1] = RRP_LOAD_ASKED; xrr_brw_kept(0); t_result[1] = RRP_LOAD_THERE; xrr_brw_kept(0); t_result[1] = RRP_LOAD_NOT; xrr_brw_kept(0); CHECK(!g_told.n, "P7 it is loaded: nothing to say there"); t_result[1] = 0;
    D[0].st = D[1].st = 1; D[0].id = D[1].id = 0; D[0].kind = D[1].kind = 0; tick(); top();
}

static void times(void)
{
    static const char *const W[] = { "", "S", "SU", "SUN", "SUN R", "A", "THE" }; struct brw_find f; long t;
    brw_find_drop(); t = now_us(); brw_find(g_lib[0], g_lib_gen, "", &f); printf("TIME first look at 7,400 songs %ld us\n", now_us() - t);
    for (unsigned i = 0; i < 7; i++) { t = now_us(); for (int k = 0; k < 20; k++) brw_find(g_lib[0], g_lib_gen, W[i], &f); printf("TIME search '%s' %ld us, %u songs\n", W[i], (now_us() - t) / 20, f.found); }
    top(); t = now_us(); enter(2); printf("TIME categories %ld us\n", now_us() - t);
    for (int c = C_FIND + 1; c < C_N; c++) { top(); enter(2); on(find((uint32_t)c)); t = now_us(); xrr_brw_push(); printf("TIME %s %ld us, %u rows\n", brw_cat_name(c), now_us() - t, brl_nit); }
    top(); enter(2); on(0); t = now_us(); xrr_brw_push(); printf("TIME TRACK %ld us\n", now_us() - t);
    t = now_us(); for (int i = 0; i < 100; i++) { xrr_brw_turn(1); xrr_brw_draw(g_px[1], &LOOK[1]); } printf("TIME one row on, with the drawing %ld us\n", (now_us() - t) / 100);
    brw_jump_go(); t = now_us(); for (int i = 0; i < 20; i++) { xrr_brw_turn(1); xrr_brw_draw(g_px[1], &LOOK[1]); } printf("TIME one letter on %ld us\n", (now_us() - t) / 20); brw_more_off();
}

/* USB STOP: the player empties both load records, and the decks go on from memory (31 December 2026). PUSH on a song of the other stick must not take one for free */
static void kept_decks(void)
{
    __typeof__(D[0]) was[2] = { D[0], D[1] }; int is[6];
    for (int d = 0; d < 2; d++) { D[d].st = 6; D[d].id = 1; D[d].plays = 1; }
    t_sounds = 3; is[0] = free_deck();
    D[1].plays = 0; t_sounds = 1; is[1] = free_deck(); t_sounds = 3; is[2] = free_deck();
    D[0].plays = 0; is[3] = free_deck(); t_sounds = 1; is[4] = free_deck(); t_sounds = 0; is[5] = free_deck();
    CHECK(is[0] == FREE_NONE, "KD1 both play on without their stick: neither is free, it asks");
    CHECK(is[1] == 1 && is[2] == 1, "KD2 one plays on: the other one is free, empty or with a song that stands");
    CHECK(is[3] == -1 && is[4] == 1 && is[5] == 0, "KD3 both stand with their songs: it asks; one is really empty: that one; both are: the first");
    D[0] = was[0]; D[1] = was[1];
}
int main(void)
{
    extern const xrr_module xrr_mod_keys; xrr_mod_keys.init(); xrr_keys_set(1);
    if (getenv("SEED")) t_x = (uint32_t)atoi(getenv("SEED")) * 2654435761u + 1;
    brw_keys_init();
    letters();
    lib_swap(0, big(2, 1500, 0)); pthread_mutex_lock(&g_lib_mx); engine(g_lib[0]); pthread_mutex_unlock(&g_lib_mx);
    lib_swap(0, big(2, 7400, 0)); xrr_brw_open(); tick(); draw("open");
    if (getenv("TIMES")) times();
    search(); places(); jumps(); menus(); sticks(); stems_(); keys_(); kept_press(); kept_decks();
    CHECK(!g_bad, "Y1 every picture is the same drawn from nothing");
    fuzz(getenv("FUZZ") ? atoi(getenv("FUZZ")) : 15000);
    for (int i = 0; i < MAX_LIBS; i++) lib_swap(i, NULL);
    tick(); T += 70000; tick(); draw(NULL);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
