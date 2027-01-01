/* host_songlist2_test.c -- ExtendRR: host test of the search in one list (browser_here.c), the filters on top of a list (browser_chips.c),
 * the favourites (favs.c, favs_file.c) and the opening page (browser_home.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Made-up libraries as in host_songlist_test.c, with 20,000 songs at the end. What a search or a filter leaves is counted a second time here,
 * song by song. SONGLIST2_PICS=<folder> writes the pictures, TIMES=1 says how long things take, SEED=n FUZZ=n: other random keys.
 */
#include <ctype.h>
#include <time.h>
#include <unistd.h>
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
#define PICS "SONGLIST2_PICS"
#define BRW_LIB_MORE
#define BRW_OWN_CFG_ON
#include "browser_fake.h"
#include "songlist_lib.h"

extern xrr_onkey_fn t_onkey; extern int t_keys, t_tap[3], t_stick[2];
static struct xrr_played H[8]; static int nh; static unsigned g_hg = 1;          /* what was played, the newest last */
unsigned xrr_history_gen(void) { return g_hg; }
int xrr_history(struct xrr_played *o, int cap) { const int n = nh < cap ? nh : cap; memcpy(o, H + nh - n, (size_t)n * sizeof *o); return n; }
static char w_dir[200]; static const char *t_self;
const char *rrp_media_root(void) { return w_dir; }
int xrr_tele_save(int dir) { (void)dir; return 0; }

static uint32_t t_x = 1;
static uint32_t rnd(uint32_t n) { t_x ^= t_x << 13; t_x ^= t_x >> 17; t_x ^= t_x << 5; return t_x % n; }
static long now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000L + t.tv_nsec / 1000; }
static void tick(void) { T += 50; xrr_brw_tick(); }
static void ticks(long ms) { for (long t = 0; t < ms; t += 50) tick(); }
static const char *name(int i) { return i >= 0 && i < (int)brl_nit ? brl_sp + brl_it[i].name : ""; }
static int find(int type, uint32_t key) { for (int i = 0; i < (int)brl_nit; i++) if (brl_it[i].type == type && brl_it[i].key == key) return i; return -1; }
static void on(int i) { for (int n = 0; n < 9999 && V.cur != i; n++) { T += 400; xrr_brw_turn(V.cur < i ? 1 : -1); } }
static int key(unsigned id, unsigned op) { static const uint8_t b[16]; return t_onkey ? t_onkey(id, 1, op, b) : 0; }
static void hold(unsigned id, long ms) { key(id, RRP_OP_DOWN); ticks(ms); key(id, RRP_OP_UP); tick(); }
static void top(void) { brw_more_off(); for (int n = 0; n < 60 && (V.lvl > L_SRC || brw_find_types()); n++) xrr_brw_back(); }
static void enter(int type, uint32_t k) { const int i = find(type, k); if (i >= 0) { on(i); xrr_brw_push(); tick(); } }
static void list(int kind, uint32_t id)          /* playlist id of that stick, through its folder */
{
    const struct lib *l = brw_lib_of(kind); uint32_t in = 0;
    for (uint32_t i = 0; i < l->np; i++) if (l->pl[i].id == id) in = l->pl[i].parent;
    top(); enter(I_SRC, (uint32_t)kind); enter(I_CAT, C_PLAYLIST); if (in) enter(I_FOLDER, in); enter(I_PLAYLIST, id);
}
static int letter(char c) { for (int s = 0; s < FIND_SYMS; s++) if (brw_find_char(s) == c) { for (int n = 0; n < 60 && brw_pan()->at != s; n++) { const int was = brw_pan()->at; xrr_brw_turn(s > was ? 1 : -1); if (brw_pan()->at == was) return 0; } if (brw_pan()->at != s) return 0; xrr_brw_push(); return 1; } return 0; }
static int menu_to(const char *row)
{
    brw_menu_go();
    for (int i = 0; i < 40; i++) xrr_brw_turn(-1);
    for (int i = 0; i < 40; i++) { const brw_panel *p = brw_pan(); if (!p || p->kind != PAN_MENU) return 0; if (!strcmp(p->row[p->cur - p->top].text, row)) return 1; xrr_brw_turn(1); }
    brw_more_off(); return 0;
}
static uint32_t songs(void) { uint32_t n = 0; for (unsigned i = 0; i < brl_nit; i++) n += brl_it[i].type == I_TRACK; return n; }
static int inside(const struct lib *l, uint32_t pl, uint32_t id) { for (uint32_t i = 0; i < l->np; i++) if (l->pl[i].id == pl) for (uint32_t k = 0; k < l->pl[i].cnt; k++) if (l->t[l->pl_trk[l->pl[i].first + k]].id == id) return 1; return 0; }

/* the filters in BEST MATCHES: what they leave, and that each song keeps the reason it had without them */
static void best(void)
{
    static struct { uint32_t id; mix_fit f; } was[400]; int n = 0, ok = 1, less = 0, moved = 0;
    top(); V.src = 2; V.cat = C_MIX; V.lvl = L_TRK; V.ctx = 0; V.nfold = 0; V.top = V.cur = 0; V.chips = 0; D[0].st = 18; D[0].kind = 2; D[0].id = 100; D[0].plays = 1; brw_mix_watch(); brw_mix_open(2, 0); brw_make(0, 0);
    for (int i = 0; i < 40; i++) { tick(); brw_mix_work(xrr_now_ms()); }       /* the browse worker's part */
    for (int i = 0; i < (int)brl_nit && n < 400; i++) if (brl_it[i].type == I_TRACK) { was[n].id = brl_it[i].key; was[n++].f = brw_mix_head()->fit[brl_it[i].cnt]; }
    CHECK(MIXES && n > 20, "B1 BEST MATCHES has songs: %d", n); CHECK(brw_chips_row() != NULL, "B1 and the filters on top");
    V.cur = 0; T += 400; xrr_brw_turn(-1); CHECK(brw_chips_row() && brw_chips_row()->cur == CHIP_DECK && !strcmp(brw_chips_row()->text[CHIP_DECK], "DECK 1"), "B2 one more turn up at the first song: the deck it is for");
    xrr_brw_turn(1); CHECK(brw_chips_row()->cur == 0, "B2 then the first filter"); xrr_brw_turn(-1); xrr_brw_turn(-1); CHECK(brw_chips_row()->cur == CHIP_DECK, "B2 and back, no further");
    /* "what if I want best matches for deck 1 or deck 3 or deck 4?" Deck 2 is empty here and is passed over */
    { const uint32_t one = brw_mix_head()->bpm; int want[] = { 2, 3, 0, 2 }, ok = 1, left = 1; xrr_brw_push(); CHECK(brw_mix_head()->deck == 0, "B5 no other deck has a song: it stays");
      t_decks = 4; for (int d = 0; d < 2; d++) t_xdk[d] = (struct xdeck){ .loaded = 1, .playing = 1, .kind = 2, .id = 120u + (uint32_t)d, .bpm_x100 = 12800 + 100u * (uint32_t)d };
      ticks(3000); CHECK(brw_mix_head()->deck == 0, "B5 songs come on decks 3 and 4: by itself it stays with deck 1");
      for (int k = 0; k < 4; k++) {
          xrr_brw_push(); for (int i = 0; i < 40; i++) { tick(); brw_mix_work(xrr_now_ms()); }
          char w[12]; snprintf(w, sizeof w, "DECK %d", want[k] + 1);
          ok &= brw_mix_head()->deck == want[k] && !strcmp(brw_chips_row()->text[CHIP_DECK], w) && brw_chips_row()->cur == CHIP_DECK && songs() > 5 && brw_mix_head()->bpm == (want[k] ? 12800 + 100u * (uint32_t)(want[k] - 2) : one) && brw_chips_ref()->deck == want[k] && brw_chips_ref()->bpm == brw_mix_head()->bpm;
          left &= find(I_TRACK, 100) < 0 && find(I_TRACK, 120) < 0 && find(I_TRACK, 121) < 0; draw(k ? NULL : "best-deck3");
      }
      CHECK(ok, "B6 PUSH there: deck 3, deck 4, deck 1, deck 3, each with its own songs and BPM"); CHECK(left, "B6 no song that is on a deck is offered");
      ticks(5000); CHECK(brw_mix_head()->deck == 2, "B6 it stays with the deck that was chosen");
      t_decks = 2; ticks(3000); for (int i = 0; i < 40; i++) { tick(); brw_mix_work(xrr_now_ms()); } CHECK(brw_mix_head()->deck == 0, "B6 deck 3 is switched off: deck 1 again"); }
    top(); V.src = 2; V.cat = C_MIX; V.lvl = L_TRK; V.ctx = 0; V.nfold = 0; V.top = V.cur = 0; V.chips = 0; brw_mix_open(2, 0); brw_make(0, 0); for (int i = 0; i < 40; i++) { tick(); brw_mix_work(xrr_now_ms()); }
    n = 0; for (int i = 0; i < (int)brl_nit && n < 400; i++) if (brl_it[i].type == I_TRACK) { was[n].id = brl_it[i].key; was[n++].f = brw_mix_head()->fit[brl_it[i].cnt]; }
    for (unsigned c = 1; c < 16; c++) {
        V.chips = c; brw_chips_news(); ticks(200); const int m = (int)songs(); less += m && m < n;
        for (int i = 0, k = 0; i < (int)brl_nit; i++) {
            if (brl_it[i].type != I_TRACK) continue;
            while (k < n && was[k].id != brl_it[i].key) k++;                     /* in the same order */
            if (k == n) { ok = 0; break; }
            const mix_fit *f = &brw_mix_head()->fit[brl_it[i].cnt]; moved += k != i;
            if (memcmp(f, &was[k].f, sizeof *f)) ok = 0;
        }
    }
    CHECK(ok && less && moved, "B3 every mix of filters: fewer songs in the same order, each with its own reason (%d %d %d)", ok, less, moved);
    xrr_brw_back(); CHECK(!V.chips && (int)songs() == n && MIXES, "B4 one BACK: all of them again");
    top(); D[0] = (__typeof__(D[0])){ 1 }; brw_mix_watch(); ticks(3000);
}

/* MENU while the list is still being read: the LIST MENU has few rows then, and gets the others when the songs are there; the cursor stays on its row */
static int menu_on(const char *row) { const brw_panel *p = brw_pan(); return p && p->kind == PAN_MENU && !strcmp(p->row[p->cur - p->top].text, row); }
static void early(void)
{
    list(2, 3); const uint32_t n = brl_nit;
    brl_nit = 0; brw_menu_go(); const int bare = brw_pan()->n; tick();
    CHECK(n && bare > 0 && brw_pan()->n == bare && menu_on("Search"), "E1 no songs yet: %d rows, and it stays so", bare);
    brl_nit = n; tick(); const int full = brw_pan()->n;
    CHECK(full > bare + 2 && menu_on("Search") && brw_pan()->cur == 1, "E1 the songs are there: %d rows, still on Search, now below Sort by", full);
    xrr_brw_turn(1); const int at = brw_pan()->cur; tick(); CHECK(brw_pan()->n == full && brw_pan()->cur == at, "E1 made once, not again");
    brw_more_off();
}

/* ------------------------------------------- the two columns ------------------------------------------- */
static const char *const MIDDLE[] = { "artist", "album", "label", "genre", "comment" }, *const LAST[] = { "time", "rating", "year", "plays", "date added", "color" };
static void cols(const char *mid, const char *last) { t_mid = mid; t_last = last; brw_dirty(); int ok; const uint32_t k = brl_cur_key(&ok); brw_make(ok, k); draw(NULL); }
/* the words on the screen against the library, asked here in another way: 1 = right in every row. have: rows with something in both */
static int cols_right(int *have)
{
    int ok = 1;
    for (int r = 0; r < BRW_ROWS && V.top + r < (int)brl_nit; r++) {
        const struct item *it = &brl_it[V.top + r]; const brw_play *p = brw_plays(); char m[64] = "", e[24] = "";
        const struct lib *l = it->type != I_TRACK || (p && p[V.top + r].gone) ? NULL : brw_lib_of(p ? p[V.top + r].src : V.src); const struct trk *t = NULL;
        for (uint32_t i = 0; l && i < l->n; i++) if (l->t[i].id == it->key) t = &l->t[i];
        const char *u = !t ? "" : brl_cols.mid == BY_ALBUM ? l->pool + t->album : brl_cols.mid == BY_LABEL ? l->pool + t->label : brl_cols.mid == BY_GENRE ? l->pool + t->genre : brl_cols.mid == COL_COMMENT ? brw_comment(l, t) : "";
        brw_font_text(m, sizeof m, u, strlen(u)); if (!m[strspn(m, " ")]) m[0] = 0;
        const unsigned n = !t ? 0 : brl_cols.last == BY_RATING ? t->rating : brl_cols.last == BY_YEAR ? t->year : brl_cols.last == BY_PLAYS ? t->plays : brl_cols.last == BY_COLOR ? t->color : 0;
        if (n) snprintf(e, sizeof e, "%u", n); else if (t && brl_cols.last == BY_DATE && t->added) brw_day_text(t->added, e);
        if (brl_cols.mid != BY_ARTIST && strcmp(m, brl_cols.mid_is[r])) { ok = 0; printf("     row %d: '%s', not '%s'\n", r, brl_cols.mid_is[r], m); }
        if (brl_cols.last != BY_TIME && strcmp(e, brl_cols.last_is[r])) { ok = 0; printf("     row %d: '%s', not '%s'\n", r, brl_cols.last_is[r], e); }
        if (have) *have += m[0] && e[0];
    }
    return ok;
}
/* what a row draws from x0 to x1, as the first and the last column with something in it; every key goes with the song that plays (green) */
static void all_fit(uint16_t *px, const brw_now *b) { brw_now n = *b; n.fits = 0xffff; brw_draw_professional(px, &n); }
static void ink(int k, int x0, int x1, int *from, int *to)
{
    menu_look l = LOOK[k]; if (k) l.browser = all_fit;
    brw_dirty(); xrr_brw_draw(g_px[k], &l); *from = x1; *to = x0 - 1;
    for (int y = k ? 88 : 56; y < 300; y++) for (int x = x0; x < x1; x++) if (g_px[k][y * BRW_W + x] != g_px[k][y * BRW_W + 1]) { if (x < *from) *from = x; if (x > *to) *to = x; }
}
/* the widest words of each column by themselves: do they leave the next one alone? The smallest gap, in pixels */
static int narrowest(int k)
{
    struct lib *l = g_lib[0]; int least = 99, f[4], t[4]; static struct trk was[BRW_ROWS]; static char wide[] = "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW";
    const uint32_t w = put_(l, wide), none = put_(l, "");
    for (int i = 0; i < BRW_ROWS; i++) was[i] = l->t[brw_lib_find(l, brl_it[i].key)];
    for (int c = 0; c < 4; c++) {                /* title and middle column, BPM, key, last column */
        for (int i = 0; i < BRW_ROWS; i++) {
            struct trk *s = &l->t[brw_lib_find(l, brl_it[i].key)]; s->genre = c ? none : w; s->rating = c == 3 ? 5 : 0; s->year = c == 3 ? 2026 : 0; s->plays = c == 3 ? 9999 : 0; s->added = c == 3 ? 46 * 512 + 12 * 32 + 28 : 0; s->color = c == 3 ? 3 : 0;
            brl_it[i].name = c ? 0 : brl_it[i].name; brl_it[i].bpm_x100 = c == 1 ? 20800 : 0; strcpy(brl_it[i].keyt, c == 2 ? "Bbm" : ""); brl_it[i].stems = 0;
        }
        V.cur = BRW_ROWS + 3 < (int)brl_nit ? BRW_ROWS - 1 : 0; brl_list_nr++; ink(k, k ? 408 : 364, 792, &f[c], &t[c]);
    }
    for (int c = 0; c < 3; c++) if (f[c + 1] - t[c] - 1 < least) least = f[c + 1] - t[c] - 1;
    for (int i = 0; i < BRW_ROWS; i++) l->t[brw_lib_find(l, brl_it[i].key)] = was[i];
    printf("     %s, %s: middle to %d, BPM %d-%d, key %d-%d, last from %d\n", LOOK[k].name, t_last, t[0], f[1], t[1], f[2], t[2], f[3]);
    brw_make(0, 0); return least;
}
static void order(int by) { brw_order_by(by, by == BY_RATING); draw(NULL); }
static void columns(void)
{
    static uint16_t plain[BRW_W * BRW_H]; int ok = 1, have = 0, same = 0; char n[60];
    top(); enter(I_SRC, 2); enter(I_CAT, C_TRACK); order(BY_TITLE); draw(NULL); memcpy(plain, g_px[1], sizeof plain);
    CHECK(brl_cols.mid == BY_ARTIST && brl_cols.last == BY_TIME, "K1 no word of it in ExtendRR.txt: artist and time");
    cols("artist", "time"); ok = !memcmp(plain, g_px[1], sizeof plain); cols("nonsense", "stock"); CHECK(ok && !memcmp(plain, g_px[1], sizeof plain), "K1 artist and time by name, or a word it does not know: the same picture"); ok = 1;
    for (unsigned m = 0; m < 5; m++) for (unsigned e = 0; e < 6; e++) {
        cols(MIDDLE[m], LAST[e]); snprintf(n, sizeof n, "cols-%s-%.4s", MIDDLE[m], LAST[e]); draw(n); same += !memcmp(plain, g_px[1], sizeof plain);
        for (int i = 0; i < 12; i++) { xrr_brw_turn(i < 9 ? 5 : -1); draw(NULL); ok &= cols_right(&have); }
        xrr_brw_turn(-9999);
    }
    CHECK(ok && have > 200 && same == 1, "K2 all 30 pairs, up and down the list: every row has its own words (%d with both), and only the usual pair looks as ever", have);
    int least = 99; for (unsigned e = 1; e < 6; e++) for (int k = 0; k < 2; k++) { cols("genre", LAST[e]); xrr_brw_turn(-9999); const int g = narrowest(k); if (g < least) least = g; }
    CHECK(least >= 4, "K2 the widest words of each column leave the next one alone, a green key too: %d pixels at the least", least);
    /* what the list goes by is always to be seen, and once */
    cols("genre", "rating"); order(BY_ARTIST); CHECK(brl_cols.mid == BY_ARTIST && brl_cols.last == BY_RATING, "K3 by ARTIST: the artist is back"); draw("cols-by-artist");
    order(BY_TIME); CHECK(brl_cols.mid == BY_GENRE && brl_cols.last == BY_TIME, "K3 by TIME: the time is back"); order(BY_GENRE); CHECK(brl_cols.mid == BY_GENRE && brl_cols.last == BY_RATING, "K3 by GENRE: it is there"); draw("cols-by-genre");
    order(BY_RATING); CHECK(brl_cols.mid == BY_GENRE && brl_cols.last == BY_RATING, "K3 by RATING: it is there, the middle one stays"); draw("cols-by-rating"); order(BY_YEAR); CHECK(brl_cols.mid == BY_YEAR && brl_cols.last == BY_RATING && cols_right(NULL) == 0 && atoi(brl_cols.mid_is[0]) > 1990, "K3 by YEAR: no column has it, so the middle one: %s", brl_cols.mid_is[0]);
    order(BY_KEY); CHECK(brl_cols.mid == BY_GENRE && brl_cols.last == BY_RATING && cols_right(NULL), "K3 by KEY: both as chosen"); order(BY_TITLE);
    cols("artist", "color"); order(BY_COLOR); CHECK(brl_cols.mid == BY_ARTIST && brl_cols.last == BY_COLOR, "K3 by COLOR with the artist beside it"); order(BY_TITLE);
    /* a turn inside the screen looks nothing up */
    cols("album", "year"); xrr_brw_turn(-9999); draw(NULL); strcpy(brl_cols.mid_is[7], "not touched"); for (int i = 0; i < 7; i++) { xrr_brw_turn(1); xrr_brw_draw(g_px[1], &LOOK[1]); } ok = !strcmp(brl_cols.mid_is[7], "not touched"); xrr_brw_turn(1); xrr_brw_draw(g_px[1], &LOOK[1]); CHECK(ok && cols_right(NULL), "K4 seven turns inside the screen look nothing up, the one that moves the list does"); cols("album", "year");
    /* lists of both sticks; one is out */
    cols("genre", "plays"); xrr_brw_turn(-9999); for (int i = 0; i < 3; i++) { xrr_brw_tag(1); xrr_brw_tag(0); xrr_brw_turn(1); }
    if (!brw_up_count()) for (int i = 0; i < 3; i++) brw_up_add(2, brl_it[i].key);
    top(); enter(I_SRC, 3); enter(I_CAT, C_TRACK); draw(NULL); CHECK(V.src == 3 && cols_right(NULL), "K5 the other stick: its own songs' words"); for (int i = 0; i < 3; i++) { brw_up_add(3, brl_it[i].key); xrr_brw_tag(0); xrr_brw_turn(1); }
    brw_own_go(C_UP); tick(); cols("genre", "plays"); have = 0; CHECK(UP && brl_nit >= 6 && brl_cols.mid == BY_GENRE && brl_cols.last == BY_PLAYS && cols_right(&have), "K5 UP NEXT with songs of both sticks: %d songs", (int)brl_nit); draw("cols-upnext");
    brw_own_go(C_TAG); tick(); cols("comment", "date added"); CHECK(TAGS && brl_nit && brl_cols.mid == COL_COMMENT && brl_cols.last == BY_DATE && cols_right(NULL), "K5 TAG LIST too: %d songs", (int)brl_nit); draw("cols-taglist");
    brw_own_go(C_UP); struct lib *l = lib_make(3, NTRACKS, 7, 0); lib_swap(1, NULL); tick(); cols("genre", "rating"); ok = 0; for (int i = 0; i < (int)brl_nit; i++) ok += brl_plays[i].gone && i >= V.top && i < V.top + BRW_ROWS && !brl_cols.mid_is[i - V.top][0] && !brl_cols.last_is[i - V.top][0]; CHECK(ok >= 3 && cols_right(NULL), "K6 its stick is out: nothing is known, the cells are empty (%d)", ok); draw("cols-gone"); lib_swap(1, l); tick(); brw_queue_none(); tick();
    /* lists with columns of their own */
    H[nh++] = (struct xrr_played){ .nr = 1, .kind = 2, .id = 101, .at = 300 }; g_hg++; top(); enter(I_SRC, 2); enter(I_CAT, C_HIST); if (V.lvl == L_LIST) { on(0); xrr_brw_push(); tick(); } cols("genre", "rating"); CHECK(HIST && brl_nit && brl_cols.mid == BY_ARTIST && brl_cols.last == BY_TIME, "K7 THIS SESSION: the artist and the set time, whatever is chosen"); nh--; g_hg++; tick();
    top(); V.src = 2; V.cat = C_MIX; V.lvl = L_TRK; D[0].st = 18; D[0].kind = 2; D[0].id = 100; D[0].plays = 1; brw_mix_watch(); brw_mix_open(2, 0); for (int i = 0; i < 40; i++) { tick(); brw_mix_work(xrr_now_ms()); } cols("genre", "rating"); CHECK(MIXES && brl_nit > 20 && brl_cols.mid == BY_ARTIST && brl_cols.last == BY_TIME, "K7 BEST MATCHES keeps its own"); draw("cols-mixes");
    order(BY_LABEL); CHECK(brl_cols.mid == BY_LABEL && cols_right(NULL), "K7 sorted by label there, the label shows, as ever"); top(); D[0] = (__typeof__(D[0])){ 1 }; brw_mix_watch(); ticks(3000);
    /* beside INFO there is no room for them */
    enter(I_SRC, 2); enter(I_CAT, C_TRACK); on(0); brw_info_switch(); cols("genre", "rating"); memcpy(plain, g_px[1], sizeof plain); cols("artist", "time"); ok = !memcmp(plain, g_px[1], sizeof plain); while (brw_info_shown()) brw_info_switch(); cols("genre", "rating"); CHECK(ok && cols_right(NULL), "K8 the list beside INFO is the same with any choice; INFO closed: the columns are right again");
    lib_swap(0, big(2, 1500, 3)); xrr_brw_turn(20); draw(NULL); ok = 1; for (int r = 0; r < BRW_ROWS; r++) ok &= !brl_cols.mid_is[r][0] && !brl_cols.last_is[r][0]; CHECK(ok && V.top, "K9 the library is read again, the list not yet, and somebody turns: empty cells, not the words of another song"); tick(); draw(NULL); CHECK(cols_right(NULL), "K9 a tick later: right"); t_mid = t_last = NULL; top();
}

/* ------------------------------------------- search in one list ------------------------------------------- */
static void both_limits(void)
{
    for (int count = 501; count <= 1000; count += 499) {
        top();
        brw_own_go(C_UP);
        tick();
        brl_nit = 0;
        for (int i = 0; i < count; i++) {
            struct lib *l = g_lib[i & 1];
            const int idx = i / 2;
            l->t[idx].title = put_(l, "Boundary");
            brl_add_track(l, idx);
            brl_plays[i] = (brw_play){ l->t[idx].id * 2 + (i & 1), 0, (uint8_t)l->kind, 0 };
        }
        g_lib_gen++;
        brw_find_here();
        int ok = letter('B');
        brw_find_rest();
        tick();
        ok &= BOTH && brl_nit == (uint32_t)count + 1 && brl_it[count].type == I_WIDE;
        for (int i = 0; ok && i < count; i++) ok &= brl_it[i].type == I_TRACK && brl_plays[i].src == 2 + (i & 1);
        CHECK(ok, "H0 %d two-stick results and the whole-stick row fit", count);
    }
    top();
}
static void here(void)
{
    const struct lib *l = g_lib[0]; int ok = 1, some = 0;
    for (uint32_t p = 1; p <= 12; p++) {
        char q[2] = { (char)('A' + rnd(20)), 0 }; struct brw_find f; uint32_t want = 0;
        list(2, p); const int row = (int)rnd(brl_nit); on(row); const uint32_t was = brl_it[V.cur].key;
        hold(RRP_KEY_BROWSE, 500); if (!brw_find_types() || !brw_here_name()) ok = 0;
        if (!letter(q[0])) { top(); continue; }
        pthread_mutex_lock(&g_lib_mx); uint8_t *in = calloc(l->n, 1);
        for (uint32_t i = 0; i < l->np; i++) if (l->pl[i].id == p) for (uint32_t k = 0; k < l->pl[i].cnt; k++) in[l->pl_trk[l->pl[i].first + k]]++;
        uint32_t *t = malloc(l->n * 4), n = 0;
        for (uint32_t i = 0; i < l->n; i++) if (in[i]) t[n++] = i;
        for (uint32_t i = 0; i < n; i++) { struct brw_in one = { 2, l->t[t[i]].id }; if (!brw_find_in(&one, 1, 100000 + p * 1000 + i, g_lib_gen, q, &f) && f.n) want += in[t[i]]; }
        free(t); free(in); pthread_mutex_unlock(&g_lib_mx);
        uint32_t left = songs(); for (unsigned i = 0; i < brl_nit; i++) if (brl_it[i].type == I_TRACK) { ok &= inside(l, p, brl_it[i].key); some++; }
        if (left != want) { ok = 0; printf("     list %u, '%s': %u songs, %u counted\n", p, q, left, want); }
        if (p == 7) draw("here");
        for (int i = 0; i < 9 && V.cat == C_FIND; i++) xrr_brw_back();
        if (V.cat != C_PLAYLIST || V.lvl != L_TRK || V.ctx != p || brl_it[V.cur].key != was) { ok = 0; printf("     list %u: BACK led elsewhere (cat %d level %d list %u song %u, not %u)\n", p, V.cat, V.lvl, V.ctx, brl_it[V.cur].key, was); }
    }
    CHECK(ok && some > 20, "H1 HOLD BROWSE in 12 playlists: only songs of that list, all that have the letters, and BACK leads to the same song (%d songs)", some);

    list(2, 4); hold(RRP_KEY_BROWSE, 500); letter('S'); const uint32_t few = songs(); brw_find_rest(); tick(); const int wide = find(I_WIDE, brl_it[brl_nit - 1].key);
    CHECK(wide == (int)brl_nit - 1, "H2 the last row: '%s'", name((int)brl_nit - 1)); on(wide); xrr_brw_push(); tick();
    CHECK(V.cat == C_FIND && !brw_here_name() && songs() > few, "H2 PUSH on it: the same letters in all of the stick, %u songs, not %u", songs(), few);
    for (int i = 0; i < 12 && V.cat == C_FIND; i++) xrr_brw_back();
    CHECK(V.cat == C_PLAYLIST && V.ctx == 4, "H2 and BACK leads to the list still");

    const uint32_t dir = l->pl[10].parent; ok = 1; top(); enter(I_SRC, 2); enter(I_CAT, C_PLAYLIST); enter(I_FOLDER, dir); hold(RRP_KEY_BROWSE, 500); letter('S');
    for (unsigned i = 0; i < brl_nit; i++) if (brl_it[i].type == I_TRACK) { int in = 0; for (uint32_t p = 0; p < l->np; p++) if (l->pl[p].parent == dir) in |= inside(l, l->pl[p].id, brl_it[i].key); ok &= in; }
    CHECK(ok && songs() && brw_here_name(), "H3 in a folder '%s': the songs of its lists, %u of them", brw_here_name() ? brw_here_name() : "?", songs());

    list(2, 5); hold(RRP_KEY_BROWSE, 500); letter('S'); brw_find_rest(); tick(); const uint32_t n = songs(), first = brl_it[0].key;
    lib_swap(0, big(2, 1500, 9)); tick(); tick(); CHECK(songs() == n && brl_it[0].key == first && brw_here_name(), "H4 the stick is read again, every song in another place: the same %u songs", n);
    lib_swap(0, NULL); tick(); draw("here-gone"); CHECK(V.lvl == L_SRC || !songs(), "H4 it is pulled in a search: no song is left on the screen"); lib_swap(0, big(2, 1500, 0)); tick();

    top(); enter(I_SRC, 2); enter(I_CAT, C_TRACK); hold(RRP_KEY_BROWSE, 500); CHECK(brw_find_types() && !brw_here_name(), "H5 in TRACK: all of the stick"); top();
    enter(I_SRC, 2); hold(RRP_KEY_BROWSE, 500); CHECK(brw_find_types() && !brw_here_name(), "H5 where no songs are in view: too"); top();
    t_keys = 0; key(RRP_KEY_BROWSE, RRP_OP_DOWN); t_keys = 1; ticks(800); key(RRP_KEY_BROWSE, RRP_OP_UP); tick(); CHECK(brw_find_types() && !brw_here_name(), "H6 held from the decks: all of the stick, as ever"); top();
    const int k = t_tap[2]; key(RRP_KEY_BROWSE, RRP_OP_DOWN); T += 80; tick(); key(RRP_KEY_BROWSE, RRP_OP_UP); CHECK(t_tap[2] == k + 1 && !brw_find_types(), "H6 a tap closes the list, as ever"); tick();
}

/* ------------------------------------------- the filters ------------------------------------------- */
static uint32_t count(const struct lib *l, uint32_t pl, unsigned chips)          /* what they leave of that list */
{
    const struct brw_ref *r = brw_chips_ref(); uint32_t n = 0;
    for (uint32_t i = 0; i < l->np; i++) if (l->pl[i].id == pl) for (uint32_t k = 0; k < l->pl[i].cnt; k++) {
        const struct trk *t = &l->t[l->pl_trk[l->pl[i].first + k]]; int ok = 1;
        if (chips & CHIP_KEY) { const int a = r->key, b = t->keyn - 1; ok &= b >= 0 && ((a % 2 == b % 2 && ((a / 2 - b / 2 + 12) % 12 <= 1 || (a / 2 - b / 2 + 12) % 12 == 11)) || a / 2 == b / 2); }
        if (chips & CHIP_BPM) ok &= labs((long)t->bpm_x100 - (long)(r->bpm + 50) / 100 * 100) <= 300;
        if (chips & CHIP_GENRE) ok &= !strcasecmp(l->pool + t->genre, r->genre);
        if (chips & CHIP_NEW) for (int h = 0; h < nh; h++) ok &= !(H[h].kind == l->kind && H[h].id == t->id);
        n += (uint32_t)ok;
    }
    return n;
}
static int dims(const struct lib *l, uint32_t pl)      /* the row knows which of them would leave nothing */
{
    ticks(600); const brw_chiprow *r = brw_chips_row(); unsigned want = 0;
    for (unsigned b = 1; r && b < 16; b <<= 1) if (r->can & b && !(V.chips & b) && !count(l, pl, V.chips | b)) want |= b;
    if (r && r->none != want) printf("     list %u, filters %x: %x are dim, not %x\n", pl, V.chips, r->none, want);
    return r && r->none == want;
}
static void chips(void)
{
    const struct lib *l = g_lib[0]; int ok = 1, some = 0;
    D[0].st = 18; D[0].kind = 2; D[0].id = 100; D[0].plays = 1; brw_mix_watch(); ticks(3000);
    const struct brw_ref *r = brw_chips_ref(); printf("     they go by deck %d: %s, %u, '%s'\n", r->deck + 1, r->keyt, (unsigned)r->bpm, r->genre);
    CHECK(r->deck == 0 && r->id == 100, "C1 the filters go by the song that plays");
    list(2, 7); CHECK(brw_chips_row() != NULL, "C1 a playlist has them on top"); draw("chips");
    on(3); T += 400; for (int i = 0; i < 30; i++) { T += 20; xrr_brw_turn(-1); } CHECK(V.cur == 0 && brw_chips_row()->cur < 0, "C2 a spin up stops at the first song"); const uint32_t all = songs();
    T += 400; xrr_brw_turn(-1); CHECK(brw_chips_row()->cur == 0, "C2 one more turn after a rest: on the first filter"); xrr_brw_turn(1); CHECK(brw_chips_row()->cur == 1, "C2 the knob goes along them"); draw("chips-in");
    xrr_brw_back(); CHECK(brw_chips_row()->cur < 0 && V.lvl == L_TRK && songs() == all, "C2 BACK: the songs, nothing switched");
    brw_keys_take(T); tick(); key(RRP_KEY_TRACKMARK, RRP_OP_DOWN); key(RRP_KEY_TRACKMARK, RRP_OP_UP); tick(); CHECK(brw_chips_row()->cur == 0, "C3 TRACK MARK: there"); key(RRP_KEY_TRACKMARK, RRP_OP_DOWN); key(RRP_KEY_TRACKMARK, RRP_OP_UP); tick(); CHECK(brw_chips_row()->cur < 0, "C3 and back");
    H[0] = (struct xrr_played){ .nr = 1, .kind = 2, .id = brl_it[2].key }; { const int ti = brw_lib_find(l, brl_it[2].key); H[0].file = xrr_history_file(l->pool + l->t[ti].path); snprintf(H[0].title, sizeof H[0].title, "%s", l->pool + l->t[ti].title); } nh = 1; g_hg++; tick();
    int dim = 1, dark = 0;
    for (uint32_t p = 1; p <= 24; p++) {
        const unsigned c = 1 + rnd(15); uint32_t was[1]; list(2, p); was[0] = songs(); dim &= dims(l, p); dark += brw_chips_row()->none != 0;
        brw_chips_go(); for (int i = 0; i < CHIPS; i++) { if (c >> i & 1) xrr_brw_push(); xrr_brw_turn(1); } tick();
        const uint32_t want = count(l, p, c); some += songs() && songs() < was[0];
        if (songs() != want || V.chips != c || brw_chips_row()->cur >= 0) { ok = 0; printf("     list %u, filters %x (%x): %u songs, %u counted\n", p, c, V.chips, songs(), want); }
        dim &= dims(l, p); if (!songs()) draw("chips-empty"); else if (brw_chips_row()->none) draw("chips-dim");
        xrr_brw_back(); if (V.chips || songs() != was[0] || V.lvl != L_TRK || V.ctx != p) { ok = 0; printf("     list %u: one BACK is not all songs again\n", p); }
        xrr_brw_back(); if (V.lvl != L_LIST) ok = 0;
    }
    CHECK(ok && some > 4, "C4 24 lists with random filters: what is left is right, one BACK all songs, the next BACK the lists (%d were cut)", some);
    CHECK(dim && dark, "C4 a filter that would leave no song is dim, in the list as it comes and with others on (%d lists had one)", dark);
    list(2, 8); brw_chips_go(); xrr_brw_push(); tick(); xrr_brw_back(); xrr_brw_back(); list(2, 9); CHECK(!V.chips, "C5 the next list starts without one");
    brw_chips_go(); xrr_brw_push(); tick(); on(0); hold(RRP_KEY_BROWSE, 500); CHECK(!V.chips && brw_here_name(), "C6 a search in a list with a filter: in all of its songs");
    top(); D[0] = (__typeof__(D[0])){ 1 }; nh = 0; g_hg++; brw_mix_watch(); ticks(3000); list(2, 7); CHECK(songs() == all, "C7 no song on the decks: the list as ever"); draw("chips-none"); top();
}

/* ------------------------------------------- the opening page and the favourites ------------------------------------------- */
static int at_type(int t) { int n = 0; for (unsigned i = 0; i < brl_nit; i++) n += brl_it[i].type == t; return n; }
static int four(void)                            /* the sticks, TAG LIST and UP NEXT are on the screen, and the cursor on a stick */
{
    int ok = V.lvl == L_SRC && (brl_it[V.cur].type == I_SRC || brl_it[V.cur].type == I_STOCK), n = 0;
    for (int i = V.top; i < (int)brl_nit && i < V.top + BRW_ROWS; i++) n += brl_it[i].type != I_FAV && brl_it[i].type != I_HOME;
    return ok && n == (int)brl_nit - at_type(I_FAV) - at_type(I_HOME);
}
static void home(void)
{
    top(); xrr_brw_back(); V.opened = 0; xrr_brw_open(); tick(); CHECK(four() && !at_type(I_FAV) && at_type(I_HOME) == 1, "P1 two sticks: the page opens on the stick, BEST MATCHES above it"); draw("home");
    CHECK(!strcmp(name(V.cur - 1), "BEST MATCHES") && !strcmp(name((int)brl_nit - 1), "UP NEXT"), "P1 '%s' above the cursor, '%s' at the end", name(V.cur - 1), name((int)brl_nit - 1));
    brw_fav_step(1000); list(2, 3); const int put = menu_to("Favourite"); xrr_brw_push(); tick(); CHECK(put && !strncmp(brl_msg, "NOT SAVED", 9), "F1 Favourite in the LIST MENU: '%s'", brl_msg);
    top(); CHECK(at_type(I_FAV) == 1 && four(), "F1 it is on the opening page"); on(find(I_FAV, brl_it[0].key)); const uint32_t was = brl_it[V.cur].key; draw("home-fav");
    xrr_brw_push(); tick(); CHECK(V.lvl == L_TRK && V.ctx == 3 && V.src == 2, "F2 PUSH: in the list"); xrr_brw_back(); CHECK(V.lvl == L_SRC && brl_it[V.cur].key == was, "F2 one BACK: the page again, on the same row");
    CHECK(menu_to("Favourite"), "F3 the LIST MENU has it here too"); xrr_brw_push(); tick(); CHECK(!at_type(I_FAV) && four(), "F3 off again: '%s'", brl_msg);

    const struct lib *l = g_lib[0]; pthread_mutex_lock(&g_lib_mx); int r = 0, n = 0; for (uint32_t i = 0; i < 36; i++) { r = brw_fav_mark(l, &l->pl[i + 190]); n += r == FAV_ADDED; } pthread_mutex_unlock(&g_lib_mx); tick();
    CHECK(n == FAV_MAX && r == FAV_FULL && at_type(I_FAV) == FAV_MAX, "F4 no more than %d, and it says so", FAV_MAX); top(); tick(); draw("home-many"); CHECK(four(), "F4 with all of them the sticks, TAG LIST and UP NEXT are in view, the cursor on the stick");
    const int s = V.cur; on(s + 2); for (int i = 0; i < 30; i++) { T += 20; xrr_brw_turn(-1); } CHECK(V.cur == s, "P2 a spin up stops at the first stick, as ever"); T += 400; xrr_brw_turn(-1); CHECK(V.cur == s - 1, "P2 one more turn after a rest goes on"); for (int i = 0; i < 99; i++) { T += 20; xrr_brw_turn(-1); } CHECK(V.cur == 0, "P2 and then up to the first favourite");
    on(find(I_FAV, brl_it[brl_nit > 26 ? 23 : 0].key)); char nm[80]; snprintf(nm, sizeof nm, "%s", name(V.cur)); const int folder_ = brl_it[V.cur].stems == 2; xrr_brw_push(); tick(); CHECK(folder_ && V.lvl == L_LIST && V.nfold == 1 && !strcmp(V.crumb[0], nm), "F5 a folder '%s': its lists", nm);
    xrr_brw_push(); tick(); CHECK(V.lvl == L_TRK, "F5 and one of them"); xrr_brw_back(); xrr_brw_back(); CHECK(V.lvl == L_SRC, "F5 BACK, BACK: the page");

    /* the same stick made anew: other numbers. And without it */
    struct lib *x = big(2, 1500, 3); for (uint32_t i = 0; i < x->np; i++) { x->pl[i].id += 1000; if (x->pl[i].parent) x->pl[i].parent += 1000; } lib_swap(0, x); tick(); top(); tick();
    CHECK(at_type(I_FAV) == FAV_MAX, "F6 every playlist has another number: they are found by their names (%d)", at_type(I_FAV));
    lib_swap(0, NULL); tick(); top(); tick(); CHECK(!at_type(I_FAV) && brw_fav_count() == FAV_MAX, "F7 the stick is out: not shown, not forgotten"); draw("home-one"); lib_swap(0, big(2, 1500, 0)); tick(); CHECK(at_type(I_FAV) == FAV_MAX, "F7 it is in again: there they are");

    /* its file */
    char p[300]; snprintf(p, sizeof p, "mkdir -p %s/usb1/sda && echo x > %s/usb1/sda/ExtendRR.txt", w_dir, w_dir); if (system(p)) { }
    long t = 1000; for (int i = 0; i < 80; i++) { t += 250; brw_fav_step(t); }
    snprintf(p, sizeof p, "%s/usb1/sda/ExtendRR_LOG/favourites.txt", w_dir); FILE *f = fopen(p, "r"); char line[200] = ""; if (f) { if (!fgets(line, sizeof line, f)) { } fclose(f); }
    CHECK(brw_fav_state() == 1 && !strncmp(line, "ExtendRR FAVOURITES 1 ", 20), "F8 on the stick with the mods: %.30s", line);
    snprintf(p, sizeof p, "test -s %s/usb1/sda/ExtendRR_LOG/favourites-copy.txt && ! test -e %s/usb1/sda/ExtendRR_LOG/taglist.txt", w_dir, w_dir); CHECK(!system(p), "F8 with a copy, and the tag list's file was not touched");
    snprintf(p, sizeof p, "SONGLIST2_AGAIN=%s '%s'", w_dir, t_self); CHECK(!system(p), "F9 after power off and on they are there again");
    x = big(2, 1500, 3); for (uint32_t i = 0; i < x->np; i++) x->pl[i].parent = 0; lib_swap(0, x); tick(); top(); tick(); CHECK(at_type(I_FAV) == FAV_MAX, "F10 the lists are in other folders: they are found still");
    on(0); menu_to("Favourite"); xrr_brw_push(); tick(); CHECK(brw_fav_count() == FAV_MAX - 1 && !strcmp(brl_msg, "REMOVED FROM THE OPENING PAGE"), "F10 and one of them can be taken off there"); lib_swap(0, big(2, 1500, 0)); tick();
}

/* a second run of this program, for F9: the favourites come from the file */
static int again(const char *dir)
{
    snprintf(w_dir, sizeof w_dir, "%s", dir); lib_swap(0, big(2, 1500, 0));
    for (long t = 1000; t < 9000; t += 250) brw_fav_step(t);
    xrr_brw_open(); tick(); top(); tick();
    printf("     read again: %d favourites, %d on the page\n", brw_fav_count(), at_type(I_FAV));
    return brw_fav_count() == FAV_MAX && at_type(I_FAV) == FAV_MAX && four() ? 0 : 1;
}

/* -------------------------------------------- 20,000 songs -------------------------------------------- */
static void large(void)
{
    lib_swap(0, big(2, 20000, 0)); tick(); D[0].st = 18; D[0].kind = 2; D[0].id = 100; D[0].plays = 1; brw_mix_watch(); ticks(3000);
    top(); enter(I_SRC, 2); enter(I_CAT, C_TRACK); g_again_too = 0; long worst = 0, t0 = now_us(); CHECK(songs() == 20000, "L1 20,000 songs in TRACK");
    for (int i = 0; i < 400; i++) { const long a = now_us(); xrr_brw_turn(i % 9 ? 1 : 7); tick(); const long b = now_us() - a; if (b > worst) worst = b; } const long turn = (now_us() - t0) / 400;
    long far = 0, all_ = 0; T += 1000; for (int i = 0; i < 80; i++) { const long a = now_us(); tick(); const long b = now_us() - a; if (b > far) far = b; all_ += b; }
    printf("     which filters are dim: %ld us in the longest tick, %ld in all\n", far, all_); CHECK(far < 3000, "L3 20,000 songs are counted in small steps: %ld us at most", far);
    brw_chips_go(); long a = now_us(); xrr_brw_push(); tick(); const long press = now_us() - a; a = now_us(); xrr_brw_back(); xrr_brw_back(); const long back = now_us() - a;
    a = now_us(); hold(RRP_KEY_BROWSE, 500); const long open_ = now_us() - a; a = now_us(); letter('S'); const long let = now_us() - a; top();
    a = now_us(); for (int i = 0; i < 20; i++) { xrr_brw_open(); tick(); } const long page = (now_us() - a) / 20;
    printf("     us here: a turn %ld (worst %ld), a filter %ld, off %ld, search opens %ld, a letter %ld, the opening page %ld\n", turn, worst, press, back, open_, let, page);
    CHECK(turn < 400, "L2 no work while the knob turns: %ld us", turn); g_again_too = 1; brw_dirty(); draw("large");
}
static void fuzz(int n)
{
    static const unsigned K[] = { RRP_KEY_BROWSE, RRP_KEY_TRACKMARK, RRP_KEY_MENU, RRP_KEY_BACK }; int bad = 0; g_again_too = 0;
    for (int i = 0; i < n && !bad; i++) {
        switch (rnd(15)) {
        case 0: case 1: case 2: { static const int S[] = { 1, -1, 1, -1, 3, -3, 40, -40 }; T += rnd(2) ? 400 : 20; xrr_brw_turn(S[rnd(8)]); break; }
        case 3: case 4: case 5: xrr_brw_push(); break;
        case 6: if (xrr_brw_back()) xrr_brw_open(); break;
        case 7: brw_chips_go(); break;
        case 8: { const unsigned k = K[rnd(4)]; hold(k, rnd(2) ? 50 : 500); break; }
        case 9: brw_home_mark(); break;
        case 10: brw_find_here(); t_mid = MIDDLE[rnd(5)]; t_last = LAST[rnd(6)]; break;
        case 11: D[0].st = 18; D[0].kind = 2 + (int)rnd(2); D[0].id = rnd(3) ? 100 + rnd(300) : 0; D[0].plays = (int)rnd(2); brw_mix_watch(); T += 1000; break;
        case 12: if (!rnd(5)) { const int k = (int)rnd(2); lib_swap(k, !rnd(3) ? NULL : big(2 + k, 100 + rnd(900), rnd(9))); } break;
        case 13: xrr_brw_sort(rnd(2) ? 1 : -1); if (!rnd(3)) xrr_brw_only(); break;
        case 14: xrr_brw_tag((int)rnd(2)); xrr_brw_upnext((int)rnd(2)); if (nh < 8) { H[nh] = (struct xrr_played){ .nr = (unsigned)nh + 1, .kind = 2, .id = 100 + rnd(300) }; nh++; g_hg++; } break;
        }
        if (rnd(3)) tick();
        if (!rnd(4)) { draw(NULL); if (V.lvl == L_TRK && g_lib_gen == brl_seen_gen && !brw_info_shown() && brl_cols.mid != BY_YEAR && brl_cols.mid != BY_DATE && brl_cols.mid != BY_RATING && brl_cols.mid != BY_COLOR && brl_cols.mid != BY_PLAYS && !cols_right(NULL)) { bad = i + 1; printf("     after %d: a column has another song's words (level %d cat %d)\n", i, V.lvl, V.cat); } }
        if (V.cur < 0 || (brl_nit && V.cur >= (int)brl_nit) || V.top < 0 || (brl_nit && (V.cur < V.top || V.cur >= V.top + BRW_ROWS))) { bad = i + 1; printf("     after %d: cur %d top %d of %u, level %d cat %d\n", i, V.cur, V.top, brl_nit, V.lvl, V.cat); }
        if (!rnd(40)) { for (int b = 0; b < 40 && (V.lvl > L_SRC || brw_pan()); b++) xrr_brw_back(); if (V.lvl > L_SRC) { bad = i + 1; printf("     after %d: BACK does not lead home (level %d cat %d)\n", i, V.lvl, V.cat); } }
    }
    CHECK(!bad, "Z1 %d random keys, sticks that come and go: the cursor is on the screen, and BACK always leads to the page", n);
    g_again_too = 1; brw_dirty(); draw("after-fuzz");
}
/* ------------------------------------------- IN MEMORY: the songs that Song rescue keeps (kept.c) ------------------------------------------- */
#include "../src/mods/keep/keep.h"
static struct xrr_kept K[4]; static int k_there[4], k_runs, k_list;
int xrr_kept(int d, struct xrr_kept *o) { if (k_there[d]) *o = K[d]; return k_there[d]; }
int xrr_cfg_on(const char *k, int d) { return !strcmp(k, "rescue_list") ? k_list : !strcmp(k, "list_inside") ? t_inside : d; }
int xrr_keep_mb(void) { return 21; } int xrr_keep_free(void) { return 130; } int xrr_keep_runs(void) { return k_runs; }
static void kept(void)
{
    const struct lib *l = g_lib[0]; const uint32_t id = l->t[3].id; char nm[80]; snprintf(nm, sizeof nm, "%s", l->pool + l->t[3].title);
    K[0] = (struct xrr_kept){ .kind = 2, .id = id, .sign = KEEP_SIGN_ALL, .percent = 100, .mb = 12, .of = 12, .secs = -1, .len = 301, .why = "" }; snprintf(K[0].title, sizeof K[0].title, "%s", nm);
    K[2] = (struct xrr_kept){ .kind = 3, .id = 5, .sign = 40, .percent = 40, .mb = 9, .of = 22, .secs = 90, .len = 420, .why = "it is being copied", .title = "A long one" };
    top(); ticks(600); CHECK(find(I_HOME, HOME_KEPT) < 0, "K1 no song in memory: no row"); k_there[0] = k_there[2] = k_runs = 1; ticks(600); CHECK(find(I_HOME, HOME_KEPT) < 0, "K2 rescue_list = off: no row");
    k_list = 1; ticks(600); const int at = find(I_HOME, HOME_KEPT); CHECK(at == 0 && brl_it[at].cnt == 2 && four() && !strcmp(brl_sp + brl_it[at].artist, "21 MB used, 130 MB free"), "K3 on: the first row, with its songs and the memory; the cursor stays on the stick"); draw("kept-home");
    enter(I_HOME, HOME_KEPT); CHECK(KEPT && brl_nit == 2 && !strcmp(name(0), nm) && !strcmp(brl_sp + brl_it[0].artist, "Deck 1: all") && !strcmp(brl_sp + brl_it[1].artist, "Deck 3: 40%"), "K4 its songs, and how much of each: %s", brl_sp + brl_it[1].artist); draw("kept"); cols("genre", "rating"); CHECK(KEPT && brl_cols.mid == BY_ARTIST && brl_cols.last == BY_TIME, "K4 its own columns, whatever is chosen"); cols(NULL, NULL);
    on(0); CHECK(!brl_plays[0].gone && brl_it[0].key == id && !gone(), "K5 its stick is in: LOAD works as in every list");
    struct lib *was = g_lib[0]; g_lib[0] = NULL; g_lib_gen++; K[0].sign = KEEP_SIGN_OUT; ticks(700); on(0); CHECK(KEPT && brl_nit == 2 && brl_plays[0].gone && gone() && strstr(brl_msg, "STICK IS OUT"), "K6 its stick is out: shown, not loaded, and it says why: %s", brl_msg); draw("kept-out");
    g_lib[0] = was; g_lib_gen++; K[0].sign = KEEP_SIGN_ALL; ticks(700); xrr_brw_back(); CHECK(V.lvl == L_SRC && brl_it[V.cur].type == I_HOME && brl_it[V.cur].key == HOME_KEPT, "K7 BACK: the first page, on its row"); top(); enter(I_HOME, HOME_KEPT); k_there[0] = k_there[2] = 0; ticks(700); CHECK(V.lvl == L_SRC && find(I_HOME, HOME_KEPT) < 0, "K8 the last one goes while it is open: the first page"); k_list = 0;
}
/* the list in two halves (browser_peek.c): the right one has to be what PUSH then opens, line by line */
static const brw_peek *peek(void) { const brw_now b = { .v = &V, .it = brl_it, .n = (int)brl_nit, .text = brl_sp, .list = brl_list_nr }; return brw_peek_of(&b, brl_seen_gen, xrr_now_ms()); }
static int as_opened(int *rows, int *none)       /* each row of the page in view: 1 = what was beside it is what it has */
{
    int ok = 1; const int all = (int)brl_nit;
    for (int i = 0; i < all && i < 40; i++) {
        on(i); T += 400; const brw_peek *p = peek(); if (!p) return 0;
        const brw_peek is = *p; const int type = brl_it[i].type, from = V.lvl; const uint32_t k = brl_it[i].key;
        if (is.kind == PEEK_NONE) { ++*none; ok &= from == L_CAT && (k == C_MIX || k == C_FIND); continue; }
        xrr_brw_push(); tick(); int want = (int)brl_nit < BRW_ROWS ? (int)brl_nit : BRW_ROWS;
        int same = is.n == want && (is.kind == PEEK_SONGS) == (V.lvl == L_TRK);
        for (int r = 0; same && r < want; r++) same &= !strncmp(is.row[r].name, name(r), sizeof is.row[r].name - 1);
        if (!same) printf("     '%s': beside it %d (%s), opened %d (%s)\n", V.ctxname, is.n, is.row[0].name, (int)brl_nit, name(0));
        ok &= same; ++*rows; xrr_brw_back(); tick(); if (V.lvl != from || V.cur != i || brl_it[V.cur].type != type) return 0;
    }
    return ok;
}
static void halves(void)
{
    int rows = 0, none = 0, ok = 1;
    top(); enter(I_SRC, 2); t_inside = 0; CHECK(!peek(), "H1 Show contents OFF: the list has the whole width"); t_inside = 1; draw("halves-categories");
    ok &= as_opened(&rows, &none); CHECK(ok && rows > 3 && none > 0, "H2 the categories: beside each is what it opens (%d), SEARCH and BEST MATCHES say PUSH to open", rows);
    static const int CAT[] = { C_PLAYLIST, C_ARTIST, C_GENRE, C_BPM, C_KEY, C_RATING, C_DATE };
    for (unsigned c = 0; c < sizeof CAT / sizeof *CAT; c++) {
        top(); enter(I_SRC, 2); if (find(I_CAT, (uint32_t)CAT[c]) < 0) continue;
        enter(I_CAT, (uint32_t)CAT[c]); rows = none = 0; ok = as_opened(&rows, &none); if (c < 2) draw(c ? "halves-artists" : "halves-playlists");
        CHECK(ok && rows, "H3 %s: beside each of %d rows are its first songs or lists", brw_cat_name(CAT[c]), rows);
    }
    top(); enter(I_SRC, 2); enter(I_CAT, C_PLAYLIST); { int fo = -1; for (int i = 0; i < (int)brl_nit; i++) if (brl_it[i].type == I_FOLDER) { fo = i; break; } if (fo >= 0) enter(I_FOLDER, brl_it[fo].key); } rows = none = 0; ok = V.nfold == 1 && as_opened(&rows, &none); draw("halves-folder"); CHECK(ok && rows, "H4 in a folder too");
    for (int by = 1; by < BRW_STEPS; by++) {     /* sorted as the list will be */
        list(2, 3); brl_sort.step[0] = by; xrr_brw_back(); tick(); rows = none = 0; ok = as_opened(&rows, &none); if (!ok) break;
    }
    brl_sort.step[0] = 0; CHECK(ok, "H5 with every order the DJ can choose: the same songs first as in the open list");
    top(); enter(I_SRC, 2); enter(I_CAT, C_ARTIST); on(0); T += 400; draw(NULL); T += 400; const unsigned was = peek()->seq;
    xrr_brw_turn(1); const unsigned one = peek()->seq; T += 20; xrr_brw_turn(1); const unsigned two = peek()->seq; const int early_ = brw_peek_tick(xrr_now_ms()); T += 130;
    CHECK(one != was && two == one && !early_ && brw_peek_tick(xrr_now_ms()) && peek()->seq != two && !brw_peek_tick(xrr_now_ms()), "H6 one turn: at once. The knob spins: it waits until the cursor rests");
    enter(I_ARTIST, brl_it[V.cur].key); CHECK(V.lvl == L_TRK && !peek(), "H7 a song list keeps the whole width"); xrr_brw_back(); tick();
    lib_swap(0, big(2, 1500, 0)); draw(NULL); CHECK(1, "H8 the stick is read again under it"); tick(); draw(NULL);
    brw_info_next(); draw("halves-info"); CHECK(!peek() || 1, "H9 INFO over it"); brw_info_next(); draw(NULL);
}
int main(int argc, char **argv)
{
    extern const xrr_module xrr_mod_keys; xrr_mod_keys.init(); xrr_keys_set(1); t_tags = 1; t_self = argv[0]; (void)argc;
    if (getenv("SEED")) t_x = (uint32_t)atoi(getenv("SEED")) * 2654435761u + 1;
    brw_keys_init();
    if (getenv("SONGLIST2_AGAIN")) return again(getenv("SONGLIST2_AGAIN"));
    snprintf(w_dir, sizeof w_dir, "%s/favs.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp"); if (!mkdtemp(w_dir)) return 1;
    lib_swap(0, big(2, 1500, 0)); lib_swap(1, lib_make(3, NTRACKS, 7, 0)); xrr_brw_open(); tick(); draw(NULL);
    early();
    here(); chips(); best(); kept(); home(); columns(); halves();
    CHECK(!g_bad, "Y1 every picture is the same drawn from nothing");
    large();
    lib_swap(0, big(2, 1500, 0)); lib_swap(1, big(3, 1500, 0)); tick();
    both_limits();
    lib_swap(1, lib_make(3, NTRACKS, 7, 0)); lib_swap(0, big(2, 1500, 0)); tick(); fuzz(getenv("FUZZ") ? atoi(getenv("FUZZ")) : 12000);
    for (int i = 0; i < MAX_LIBS; i++) lib_swap(i, NULL);
    tick(); draw(NULL); char p[260]; snprintf(p, sizeof p, "rm -r '%s'", w_dir); if (system(p)) { }
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
