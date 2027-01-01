/* host_mixlist_test.c -- ExtendRR: host test of the MODS browser's list BEST MATCHES (browser.c,
 * browser_mixes.c) with both looks, on a made-up library and two made-up decks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What fits and in which order is host_mixes_test.c's and host_best_test.c's; here: which deck, what is left out, when the list
 * changes, the lock, the drawing. MIX_PICS=<folder> writes the pictures as raw RGB565, 800 x 310.
 */
#include <stdarg.h>
#include <time.h>
#include "../src/mods/browse/browse_int.h"
#include "../src/mods/browse/brw_look.h"

/* each time the library's lock is let go (by the menu or the worker, not in radio_lib.c) the test may change the library */
static void (*t_between)(void);
static double now_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e6 + t.tv_nsec * 1e-3; }
static int t_unlock(pthread_mutex_t *m)
{
    int r = pthread_mutex_unlock(m);
    if (t_between) t_between();
    return r;
}
#define pthread_mutex_unlock t_unlock
#include "../src/mods/browse/browser_mixes.c"
#include "../src/mods/browse/browser.c"
#include "../src/mods/browse/browser_list.c"
#include "../src/mods/browse/browser_press.c"
#undef pthread_mutex_unlock

static int fails, checks;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; fails += !ok_; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)

/* --------------------------------- the player ------------------------------ */
static _Atomic long T = 100000;                  /* the worker looks at it too */
static struct { uint32_t st, id; int kind, plays, tr, trc; struct rrp_tempo t; char path[600]; } D[2];       /* tr: transport's, trc: tempo's return value */
static int t_load[2], t_loads;
long xrr_now_ms(void) { return T; }
int xrr_browse_track(int kind, uint32_t id, char *title, char *artist, size_t cap) { (void)kind; (void)id; (void)title; (void)artist; (void)cap; return -1; }
/* what was played since power on: host_history_test.c has the real thing */
static struct xrr_played H[3]; static int nh;
unsigned xrr_history_gen(void) { return (unsigned)nh; }
int xrr_history(struct xrr_played *o, int cap) { memcpy(o, H, sizeof *H * (size_t)(nh < cap ? nh : cap)); return nh; }
int xrr_tempo_range(int name) { return name; }
void xrr_log(const char *f, ...) { char o[4000]; va_list a; va_start(a, f); vsnprintf(o, sizeof o, f, a); va_end(a); }
int  xrr_cfg_on(const char *k, int def) { (void)k; return def; }
int  xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
int  xrr_inline_hook(uint32_t a, uint32_t b, uint32_t c, void *f, void **o) { (void)a; (void)b; (void)c; *o = f; return 0; }
int  xrr_call_hook_plain(uint32_t a, uint32_t b, void *f) { (void)a; (void)b; (void)f; return -1; }
int  rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = D[d].st; *kind = D[d].kind; *id = D[d].id; return 0; }
int  rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *s) { *s = 0; o->elapsed_ms = 1; o->playing = D[d].plays; return D[d].tr; }
int  rrp_deck_tempo(int d, struct rrp_tempo *o) { if (!D[d].trc) *o = D[d].t; return D[d].trc; }
int  rrp_deck_path(int d, char *p, size_t n) { snprintf(p, n, "%s", D[d].path); return D[d].path[0] ? 0 : -1; }
int  rrp_load_id(int d, int k, uint32_t id, const char *t) { (void)t; t_load[0] = k; t_load[1] = (int)id; t_loads = d + 1; return 1; }
static int t_shows = 2, t_side = -1; int xrr_deckc_shows(void) { return t_shows; } void xrr_deckc_list_load(int side) { t_side = side; } static const char *t_four; const char *xrr_deckc_four_why(void) { return t_four; }      /* decks 3 and 4 */
int  rrp_load_hand(int d, int k, uint32_t id, const char *t) { return rrp_load_id(d, k, id, t); }
int  rrp_load_result(int d, uint32_t *id) { (void)d; (void)id; return 0; }
void rrp_load_go(void) { } int rrp_load_waits(void) { return 0; } int rrp_load_drop(void) { return 0; }

/* --------------------------------- a library ------------------------------- */
struct lib *g_lib[MAX_LIBS]; pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER; volatile unsigned g_lib_gen;
int brw_lib_has_stems(const struct lib *l, uint32_t id) { (void)l; return id % 7 == 3; }
int brw_lib_find(const struct lib *l, uint32_t id) { return l && id >= 100 && id - 100 < l->n ? (int)id - 100 : -1; }       /* ids are 100, 101, ..; the real one halves its way */
#include "mixlist_tracks.h"
static uint32_t put(struct lib *l, const char *t)
{
    size_t n = strlen(t) + 1; uint32_t at = (uint32_t)l->used;
    if (l->used + n > l->cap) l->pool = realloc(l->pool, l->cap = (l->used + n) * 2);
    memcpy(l->pool + at, t, n); l->used += n;
    return at;
}
/* two playlists: one vibe (the first eight songs), and a set: the places of these songs next to each other */
static const uint32_t SET[] = { 6, 12, 5, 0, 13, 4, 15, 20, 21, 22 };
static struct lib *lib_make(int kind, uint32_t n)        /* TRACKS again and again up to n, with other BPMs */
{
    struct lib *l = calloc(1, sizeof *l); char p[80];
    l->kind = kind; snprintf(l->dir, sizeof l->dir, "/media/usb%d/sda1", kind - 1);
    l->n = n; l->t = calloc(n, sizeof *l->t); l->by_title = calloc(n, 4);
    for (uint32_t i = 0; i < n; i++) {
        const struct track *s = &TRACKS[i % NTRACKS];
        snprintf(p, sizeof p, "/Contents/%u.mp3", i);
        l->t[i] = (struct trk){ .id = 100 + i, .title = put(l, s->title), .artist = put(l, s->artist), .key = put(l, s->key), .path = put(l, p), .genre = put(l, i < 8 ? "Techno" : i % 3 ? "House" : ""), .bpm_x100 = s->bpm ? s->bpm + i / NTRACKS % 90 * 7 : 0, .secs = 300 };
        l->t[i].keyn = (uint8_t)(xrr_keys_index(s->key) + 1);
        l->by_title[i] = i;
    }
    l->np = 2; l->pl = calloc(2, sizeof *l->pl); l->pl_trk = malloc(sizeof SET + 8 * 4);
    l->pl[0] = (struct pls){ .id = 1, .name = put(l, "Vibe"), .first = 0, .cnt = 8 }; l->pl[1] = (struct pls){ .id = 2, .name = put(l, "Set"), .first = 8, .cnt = sizeof SET / 4 };
    for (uint32_t i = 0; i < 8; i++) l->pl_trk[i] = i;
    memcpy(l->pl_trk + 8, SET, sizeof SET);
    return l;
}
static void lib_drop(struct lib *l) { free(l->pl); free(l->pl_trk); free(l->t); free(l->by_title); free(l->pool); free(l); }
static uint32_t id_of(const char *title) { for (uint32_t i = 0; i < NTRACKS; i++) if (!strcmp(TRACKS[i].title, title)) return 100 + i; printf("no '%s'\n", title); exit(2); }

/* ---------------------------------- helpers -------------------------------- */
static void deck(int d, int kind, const char *title, uint32_t bpm, int plays)     /* a track on a deck; NULL: nothing */
{
    D[d].trc = 0; D[d].t.range = 6; D[d].t.master_tempo = 1; D[d].plays = plays; D[d].tr = title ? 0 : RRP_TR_RANGE;
    D[d].st = title ? 18 : 1; D[d].id = title ? id_of(title) : 0; D[d].kind = title ? kind : 0; D[d].path[0] = 0;
    D[d].t.own = title ? TRACKS[D[d].id - 100].bpm : 0; D[d].t.bpm = title ? bpm ? bpm : D[d].t.own : 0;
    if (title) snprintf(D[d].path, sizeof D[d].path, "/media/usb%d/sda1/Contents/%u.mp3", kind - 1, D[d].id - 100);
    brw_mix_watch();
}
static int g_works = 1;                          /* 0: the worker has something else to do */
static int ticks(long ms) { int n = 0; for (long e = T + ms; T < e; T += 50) { if (g_works && T % 200 == 0) brw_mix_work(T); n += xrr_brw_tick(); } return n; }
static const char *title_at(int i) { return i < (int)brl_nit ? brl_sp + brl_it[i].name : "(none)"; }
static int at(const char *title) { for (uint32_t i = 0; i < brl_nit; i++) if (brl_it[i].key == id_of(title)) return (int)i; return -1; }
#define FIT(i) g_got.fit[brl_it[i].cnt]
static void again(void) { xrr_brw_open(); ticks(300); }      /* BROWSE; the worker comes by every 200 ms */
/* the cursor on category c, from wherever it is on that page */
static void on_cat(int c) { for (int i = 0; i < (int)brl_nit; i++) if (brl_it[i].type == I_CAT && (int)brl_it[i].key == c) { xrr_brw_turn(-99); while (V.cur < i) xrr_brw_turn(1); return; } xrr_brw_turn(99); }
static void enter(void)                          /* BROWSE, USB1, the last category */
{
    while (V.opened && V.lvl > L_SRC) xrr_brw_back();
    xrr_brw_open(); if (V.lvl == L_SRC) { xrr_brw_turn(-9); xrr_brw_push(); }
    on_cat(C_MIX); xrr_brw_push(); ticks(300);
}
static void other(void) { xrr_brw_push(); xrr_brw_turn(9); xrr_brw_push(); ticks(300); }     /* PUSH, MATCHES FOR the other deck */
static int g_left_side; int xrr_deckc_sign(void) { return g_left_side; }
static const menu_look LOOK[2] = { { .name = "original", .browser = brw_draw_original }, { .name = "professional", .browser = brw_draw_professional, .reset = brw_reset_professional } };
static uint16_t g_px[2][BRW_W * BRW_H], g_again[BRW_W * BRW_H];
static int g_bad;                                /* pictures that depend on what was drawn before */
static void draw(const char *file)
{
    for (int k = 0; k < 2; k++) {
        xrr_brw_draw(g_px[k], &LOOK[k]);
        memcpy(g_again, g_px[k], sizeof g_again);
        if (LOOK[k].reset) LOOK[k].reset();
        xrr_brw_draw(g_again, &LOOK[k]);
        if (memcmp(g_again, g_px[k], sizeof g_again)) { g_bad++; printf("     %s: drawn again it differs\n", LOOK[k].name); }
        const char *to = getenv("MIX_PICS"); char n[600];
        if (!to || !file) continue;
        snprintf(n, sizeof n, "%s/%s-%s.raw", to, file, LOOK[k].name);
        FILE *o = fopen(n, "wb"); if (o) { fwrite(g_px[k], 2, BRW_W * BRW_H, o); fclose(o); }
    }
}
/* in the rows, is this strip of columns only ground (one colour per line of pixels)? */
/* the first song: right up is the row of the filters, one down from there */
static void top(void) { xrr_brw_turn(-99); T += 400; xrr_brw_tick(); xrr_brw_turn(-1); brw_chips_rest(); }
static int clear_strip(int k, int x0, int x1)
{
    for (int y = k ? 54 + BRW_CHIPS_H : 54, end = k ? y + 8 * BRW_CHIPS_ROW : y + 8 * 32; y < end; y++) for (int x = x0; x < x1; x++) if (g_px[k][y * BRW_W + x] != g_px[k][y * BRW_W + 1]) return 0;
    return 1;
}
/* the title's pixels of one row: a played song is grey in BEST MATCHES too */
static int grey_title(int k, int row, uint16_t c)
{
    int n = 0, x0 = k ? 42 : 32, x1 = k ? 260 : 280, y0 = 54, rh = 32;
    if (k && brw_chips_row()) { y0 += BRW_CHIPS_H; rh = BRW_CHIPS_ROW; }
    for (int y = y0 + row * rh; y < y0 + (row + 1) * rh && y < BRW_H; y++)
        for (int x = x0; x < x1; x++) if (g_px[k][y * BRW_W + x] == c) n++;
    return n;
}

/* every relation with everything else a row can say, in the widest words; then the list as it was */
static int worst_rows(void)
{
    static const int GAP[2][6][2] = { { { 284, 296 }, { 428, 440 }, { 488, 500 }, { 641, 646 }, { 706, 718 }, { 791, 792 } }, { { 265, 269 }, { 405, 409 }, { 521, 522 }, { 585, 594 }, { 657, 667 }, { 789, 791 } } };
    int ok = 1; uint32_t wide = (uint32_t)sp_add("WWWWWWWWWWWWWWWWWWWWWWWWWWWWWW", 30);
    for (int c = 0; c < MIX_RELS * 45; c++) {
        mix_fit *f = &g_got.fit[c % 8]; struct item *it = &brl_it[c % 8];
        *f = (mix_fit){ .tempo = -1604, .rel = (uint8_t)(c / 45), .off = (int8_t)(c % 3 * 40 - 40), .beat = (uint8_t)(c / 3 % 3), .same = (uint8_t)(c / 9 % 5) };
        it->name = it->artist = wide; it->bpm_x100 = 20800; it->cnt = (uint32_t)c % 8; strcpy(it->keyt, "~Bbm");
        if (c % 8 != 7 && c != MIX_RELS * 45 - 1) continue;
        brl_list_nr++; draw(c == 23 ? "widest" : NULL);
        for (int k = 0; k < 2; k++) for (int g = 0; g < 6; g++) if (!clear_strip(k, GAP[k][g][0], GAP[k][g][1])) { if (ok < 9) printf("     %s: something at x %d, rows up to %d\n", LOOK[k].name, GAP[k][g][0], c); ok = 0; }
    }
    brw_mix_open(2, 0); ticks(600);
    return ok;
}
/* what WHY can say has room */
static int why_fits(void)
{
    int ok = 1;
    for (int c = 0; c < 11; c++) {
        const mix_fit f = { .same = (uint8_t)(c < 5 ? c : 0), .rel = c == 5 ? MIX_NOKEY : MIX_SAME, .nobpm = c == 6, .beat = (uint8_t)(c == 7 ? MIX_HALF : c == 8 ? MIX_DOUBLE : MIX_X1), .off = (int8_t)(c == 9 ? 30 : c == 10 ? -30 : 0) };
        const char *w = brw_mix_why(&f);
        if (ui_text_w(&UI_S, w) > 120) { ok = 0; printf("     '%s' is %d wide\n", w, ui_text_w(&UI_S, w)); }
    }
    return ok;
}

/* the worker as it really is, beside the menu: decks, tempo, the stick and the list change all the time */
static _Atomic int g_stop, g_rounds;
static void *work(void *x) { while (!g_stop) { brw_mix_work(T); g_rounds++; usleep(200); } return x; }
static void lib_new(uint32_t n)
{
    struct lib *l = n ? lib_make(2, n) : NULL, *old;
    pthread_mutex_lock(&g_lib_mx); old = g_lib[0]; g_lib[0] = l; __atomic_add_fetch(&g_lib_gen, 1, __ATOMIC_RELEASE); pthread_mutex_unlock(&g_lib_mx);
    if (old) lib_drop(old);
}
static int both_at_once(void)
{
    static const char *const ON[] = { "Paper Lanterns", "Undertow", "Glasshouse", "Untagged Demo 7" };
    pthread_t th; int ok = 1, full = 0; uint32_t r = 5;
    lib_new(3000); deck(1, 0, NULL, 0, 0); deck(0, 2, ON[0], 0, 1);
    pthread_create(&th, NULL, work, NULL);
    for (int i = 0; i < 1500; i++) {
        r = r * 1103515245u + 12345; const uint32_t k = r >> 16;
        if (k % 41 == 0) lib_new(k % 3 ? 500 + k % 3000 : 0);
        if (k % 13 == 0) deck((int)(k >> 4) % 2, 2, ON[k >> 5 & 3], 0, 1);
        if (k % 7 == 0) D[0].t.bpm = 12000 + k % 900;
        if (k % 17 == 0) enter();
        if (k % 19 == 0) other();
        if (k % 5 == 0) xrr_brw_sort(k & 32 ? 1 : -1);
        if (k % 23 == 0) xrr_brw_only();
        xrr_brw_turn((int)(k % 9) - 4);
        for (int was = g_rounds, w = 0; i % 2 && g_rounds == was && w < 200; w++) usleep(100);      /* every other time it gets its turn */
        ticks(200); xrr_brw_draw(g_px[1], &LOOK[1]);
        for (uint32_t s = 0; MIXES && s < brl_nit; s++) ok &= brl_it[s].cnt < KEEP && FIT(s).rel < MIX_RELS && FIT(s).same <= BEST_LIST;
        full += MIXES && brl_nit > 20;
    }
    lib_new(3000); deck(0, 2, ON[0], 0, 1); deck(1, 0, NULL, 0, 0); ticks(2000); enter();
    int right = 0; for (int i = 0; i < 4000 && !right; i++) { usleep(1000); ticks(50); right = MIXES && brl_nit > 100 && !g_wait && brw_mix_head()->deck == 0 && brw_mix_head()->bpm == 12400 && at("Paper Lanterns") < 0; }
    g_stop = 1; pthread_join(th, NULL);
    printf("     %d rounds of the worker, a full list %d times of 1500; rows whole %d, in the end right %d: %u rows for deck %d at %d\n", g_rounds, full, ok, right, brl_nit, brw_mix_head()->deck, brw_mix_head()->bpm);
    return ok && right && full > 300;
}
static void swap_lib(void) { static int n; if (++n % 2 == 0 && n < 5) { struct lib *old = g_lib[0]; g_lib[0] = lib_make(2, 3000 - (uint32_t)n); g_lib_gen++; lib_drop(old); } }

int main(void)
{
    extern const xrr_module xrr_mod_keys; xrr_mod_keys.init(); xrr_keys_set(1);
    g_lib[0] = lib_make(2, NTRACKS); g_lib[1] = lib_make(3, NTRACKS); g_lib_gen++;
    deck(0, 0, NULL, 0, 0); deck(1, 0, NULL, 0, 0);

    /* nothing on the decks */
    xrr_brw_open(); xrr_brw_push(); draw("categories");
    CHECK(brl_nit > 4 && !strcmp(title_at(3), "BEST MATCHES") && brl_it[3].cnt == NO_CNT, "Y1 the fourth category is BEST MATCHES");
    enter(); draw("empty");
    CHECK(V.lvl == L_TRK && V.cat == C_MIX && !brl_nit && brw_mix_head()->deck == -1 && !brw_mix_head()->wait, "Y2 nothing on a deck: an empty list that says so");
    xrr_brw_push(); xrr_brw_load(0); CHECK(!t_loads && !strcmp(brl_msg, "CHOOSE A SONG, THEN LOAD 1"), "Y2 PUSH and LOAD there do nothing");

    /* deck 1 plays: 8A, 124 */
    deck(0, 2, "Paper Lanterns", 0, 1); ticks(900); CHECK(!brl_nit, "Y3 a track was loaded: not yet, it could be passing by");
    ticks(700); draw("one-deck");
    const brw_mix *h = brw_mix_head();
    CHECK(h->deck == 0 && h->plays && !h->other && !strcmp(h->keyt, "8A") && h->bpm == 12400 && h->reach == 6 && !h->mtoff && !strcmp(h->genre, "TECHNO"), "Y3 a second later the list is for deck 1: 8A, 124.0, techno, up to 6 %%");
    int sorted = 1; for (uint32_t i = 1; i < brl_nit; i++) sorted &= FIT(i).cost >= FIT(i - 1).cost;
    CHECK(sorted && brl_nit > 8 && at("Paper Lanterns") < 0 && at("Glasshouse") == 0, "Y4 %u tracks, best first, without the one that plays; first '%s'", brl_nit, title_at(0));
    CHECK(!strcmp(brw_mix_why(&FIT(at("Glasshouse"))), "SAME PLAYLIST") && !strcmp(brw_mix_why(&FIT(at("The Long Way Round"))), "CLOSE IN A SET") && !strcmp(brw_mix_why(&FIT(at("Salt Flats"))), "KEY + BPM"), "Y4 the reasons: a playlist of one kind, next to it in a set, key and BPM alone");
    int a = at("Glasshouse"), b = at("Untagged Demo 7"), c = at("Field Recording");
    CHECK(b > a && c > b && c == (int)brl_nit - 1 && FIT(b).rel == MIX_NOKEY && FIT(c).nobpm && at("White Label B2") < 0, "Y5 no key: further down, no BPM: at the end; neither known: not listed");
    CHECK(FIT(at("Low Tide")).beat == MIX_HALF && FIT(at("Night Bus Home")).rel == MIX_BOOST, "Y6 62 BPM at half time, and the energy boost, are listed as such");
    xrr_brw_turn(1000); draw("last"); xrr_brw_turn(-1000);
    CHECK(worst_rows(), "Y7 both looks: with every relation, reason, SHARP / FLAT / HALF, the widest key, BPM and tempo and long names the columns never touch");
    CHECK(why_fits(), "Y7 every reason has room in its column");

    /* deck 3: which deck the left side works stands in the title, in both states, and nothing is left of it afterwards */
    {   static uint16_t none[BRW_W * BRW_H]; int in[4] = { 0 }, out[4] = { 0 }, again_ = 0; ticks(5000); draw(NULL); memcpy(none, g_px[1], sizeof none);
        for (int l = 1; l < 4; l += 2) { g_left_side = l; T += 20; while (xrr_brw_tick()) { again_++; T += 20; } draw(l == 3 ? "left-3" : "left-1"); for (int i = 0; i < BRW_W * BRW_H; i++) if (g_px[1][i] != none[i]) { if (i / BRW_W < 30 && i % BRW_W > 500) in[l]++; else out[l]++; } }
        g_left_side = 0; T += 20; int told = xrr_brw_tick(); draw(NULL);
        CHECK(in[1] > 200 && in[3] > 1500 && !out[1] && !out[3] && again_ >= 2 && told && !memcmp(none, g_px[1], sizeof none), "Y7 deck 3 on: LEFT SIDE = DECK 1 or 3 in the title, drawn at once, in no other place, and gone with it (%d and %d px, %d and %d elsewhere, %d ticks, %d)", in[1], in[3], out[1], out[3], again_, told); }

    /* sort, filter, played */
    CHECK(brl_order.can & 1u << BY_KEY && brl_order.by == BY_LIST, "Y7 it can be put in order; it opens with the best first"); brl_order.shift = 1; draw("shift"); brl_order.shift = 0;
    uint32_t best = brl_it[0].key; xrr_brw_sort(1); CHECK(brl_order.by == BY_BPM && !strcmp(title_at(0), "Low Tide") && FIT(0).beat == MIX_HALF && FIT(brl_nit - 1).nobpm && brl_it[V.cur].key == best, "Y7 by BPM: every song keeps how it fits, the cursor its song"); draw("by-bpm");
    while (brl_order.by != BY_KEY) xrr_brw_sort(1);
    xrr_brw_turn(-99); while (strcmp(brl_it[V.cur].keyt, "8A")) xrr_brw_turn(1);
    xrr_brw_only(); draw("only-8a"); int all8 = brl_nit > 3; for (uint32_t i = 0; i < brl_nit; i++) all8 &= !strcmp(brl_it[i].keyt, "8A") && FIT(i).rel == MIX_SAME;
    CHECK(all8 && brl_order.only[0], "Y7 only 8A: %u of them", brl_nit); xrr_brw_only(); CHECK(!brl_order.only[0] && brl_nit > 12, "Y7 once more: all again, there is nothing beyond this list");
    ticks(1000); CHECK(brl_order.by == BY_KEY, "Y7 and the order stays while it is on the screen"); xrr_brw_back(); xrr_brw_push(); ticks(300); CHECK(brl_order.by == BY_LIST && brl_it[0].key == best, "Y7 opened again: the best first");
    H[0] = (struct xrr_played){ .nr = 1, .kind = 2, .id = best }; snprintf(H[0].title, sizeof H[0].title, "%s", TRACKS[best - 100].title); nh = 1; again(); CHECK(brl_it[brl_nit - 1].key == best || brl_it[brl_nit - 2].key == best, "Y7 played tonight: at the end");
    {   int p = at(TRACKS[best - 100].title), top = p > 6 ? p - 6 : 0, pr, ur;
        V.top = top; V.cur = top == p ? top + 1 : top; draw(NULL); pr = p - top; ur = pr ? 0 : 1;
        CHECK(grey_title(0, pr, UI_RGB(110, 120, 140)) > 4 && grey_title(0, ur, UI_RGB(110, 120, 140)) == 0, "Y7 original: a played song in BEST MATCHES is grey");
        CHECK(grey_title(1, pr, UI_DIM) > 4 && grey_title(1, ur, UI_DIM) == 0, "Y7 professional: a played song in BEST MATCHES is grey"); }
    H[0].kind = 3; H[0].id = 0; strcpy(H[0].title, TRACKS[best - 100].title); strcpy(H[0].artist, TRACKS[best - 100].artist); again(); CHECK(brl_it[0].key != best, "Y7 also when it was played from the other stick"); nh = 0; again(); CHECK(brl_it[0].key == best, "Y7 and back");

    /* load from the list: the row stays, with its mark; the export is written again */
    top(); xrr_brw_turn(2); char was[80]; snprintf(was, sizeof was, "%s", title_at(2)); unsigned n = brl_nit;
    xrr_brw_load(1); CHECK(t_loads == 2 && t_load[0] == 2 && (uint32_t)t_load[1] == id_of(was), "Y8 LOAD 2 loads the track under the cursor ('%s')", was);
    deck(1, 2, was, 0, 0); g_lib_gen++; ticks(2000);
    CHECK(brl_nit == n && V.cur == 2 && !strcmp(title_at(2), was) && g_mark[1] == id_of(was) && brw_mix_head()->deck == 0 && brw_mix_head()->other, "Y8 it stays on its row with the deck mark, also when the library is read again; the list stays for deck 1, which plays");
    draw("loaded");
    t_loads = 0; xrr_brw_push(); CHECK(t_loads == 2 && !brl_load, "Y9 deck 1 plays: PUSH loads deck 2 at once");
    /* both play: the box */
    D[1].plays = 1; ticks(3000); CHECK(brw_mix_head()->deck == 0 && V.cur == 2, "Y9 deck 2 starts too: the list on screen stays deck 1's");
    xrr_brw_push(); draw("box"); CHECK(brl_load == 1, "Y9 PUSH: the box, on LOAD DECK 1"); xrr_brw_turn(1); CHECK(brl_load == 2, "Y9 one on: deck 2"); xrr_brw_turn(5); draw("box-other"); CHECK(brl_load == 3, "Y9 the last line is MATCHES FOR the other deck");
    xrr_brw_back(); CHECK(!brl_load && V.lvl == L_TRK, "Y9 BACK closes it"); t_loads = 0; xrr_brw_push(); xrr_brw_push(); CHECK(t_loads == 1 && !brl_load, "Y9 PUSH, PUSH: deck 1");
    /* 3 and 4 decks: the box has them all, and MATCHES FOR stays its last line */
    for (t_shows = 3; t_shows <= 4; t_shows++) for (int to = 1; to <= t_shows; to++) {
        t_loads = 0; t_side = -1; xrr_brw_push(); const int first = brl_load; xrr_brw_turn(-9); const int low = brl_load; xrr_brw_turn(9); const int high = brl_load; if (to == 1) draw(t_shows == 3 ? "box-3" : "box-4"); xrr_brw_turn(-9); xrr_brw_turn(to - 1); xrr_brw_push();
        CHECK(first == 3 && low == 1 && high == t_shows + 1 && !brl_load && t_loads == (to < 3 ? to : 0) && t_side == (to < 3 ? -1 : to - 3), "Y9b %d decks: PUSH asks, on deck 3 as 1 and 2 play; line %d is LOAD DECK %d (box on %d, %d to %d; deck %d, side %d)", t_shows, to, to, first, low, high, t_loads, t_side);
    }
    /* 3 decks: Deck 4 stands there in grey, and PUSH on it says how to get it */
    t_shows = 3; t_four = "DECK 4 IS OFF"; t_loads = 0; t_side = -1; xrr_brw_push(); draw("box-off"); { const int first = brl_load; xrr_brw_turn(9); const int high = brl_load; xrr_brw_turn(-1); xrr_brw_push();
      CHECK(first == 3 && high == 5 && !brl_load && !t_loads && t_side < 0 && strstr(brl_msg, "DECK 4 IS OFF"), "Y9g 3 decks: Deck 4 is there and off, MATCHES FOR below it; PUSH loads nothing and says why (box on %d, to %d, '%s')", first, high, brl_msg); }
    xrr_brw_push(); xrr_brw_push(); CHECK(t_side == 0 && !brl_load, "Y9h Deck 3 as before"); t_four = NULL;
    t_shows = 4; D[1].plays = 0; t_loads = 0; xrr_brw_push(); CHECK(brl_load == 2 && !t_loads, "Y9c deck 2 is free: with 4 decks it asks all the same, on deck 2"); xrr_brw_back(); t_shows = 2; xrr_brw_push(); CHECK(t_loads == 2 && !brl_load, "Y9d with 2 decks it loads there at once, as ever");
    t_shows = 4; D[1].plays = 1; xrr_brw_push(); xrr_brw_turn(-9); xrr_brw_turn(3); t_shows = 2; t_side = -1; t_loads = 0; xrr_brw_push(); CHECK(!t_loads && t_side < 0 && !brl_load, "Y9e the extra decks went while the box was open on deck 4: nothing is loaded"); ticks(300);
    { const int was_at = V.cur, bad = g_bad; t_shows = 4; for (int k = 0; k < BRW_ROWS; k++) { xrr_brw_turn(-99); xrr_brw_turn(k); draw(NULL); xrr_brw_push(); draw(NULL); xrr_brw_back(); draw(NULL); } CHECK(g_bad == bad, "Y9f the longest box stays within the rows on every one of them, and leaves nothing behind"); t_shows = 2; xrr_brw_turn(-99); xrr_brw_turn(was_at); }
    /* both play: opened again: the one loaded last */
    again(); CHECK(brw_mix_head()->deck == 1 && V.cur == 0 && at(was) < 0 && at("Paper Lanterns") < 0, "Y9 opened again: for deck 2, loaded last; both decks' tracks are left out");
    xrr_brw_push(); xrr_brw_turn(9); xrr_brw_push(); CHECK(!brl_nit && brw_mix_head()->wait && brw_mix_head()->deck == 0, "Y10 MATCHES FOR: at once empty, LOOKING, for deck 1"); draw("looking");
    ticks(300); CHECK(brl_nit > 8 && !brw_mix_head()->wait && brw_mix_head()->deck == 0 && V.cur == 0, "Y10 and there they are; the title says for which deck");
    draw("message"); D[0].plays = 0; ticks(5000); CHECK(brw_mix_head()->deck == 0 && !brw_mix_head()->plays, "Y10 it stays although deck 1 stopped");
    D[0].plays = 1; other(); D[1].plays = 0; ticks(3000); CHECK(brw_mix_head()->deck == 1, "Y10 the same again: deck 2");
    again(); CHECK(brw_mix_head()->deck == 0, "Y11 opened again with one deck playing: that one");
    g_works = 0; D[0].plays = 0; D[1].plays = 1; ticks(3000); CHECK(brw_mix_head()->deck == 0 && brl_nit > 8, "Y11 deck 1 stops, deck 2 plays, but the worker has other things to do: the old list, under its own title"); g_works = 1;
    ticks(300); CHECK(brw_mix_head()->deck == 1 && V.cur == 0, "Y11 then it changes over by itself");
    D[1].plays = 0; ticks(3000); CHECK(brw_mix_head()->deck == 1 && !brw_mix_head()->plays, "Y11 nothing plays: it stays"); draw("stopped");

    /* for a song of the list, not for a deck: Songs that fit */
    brw_mix_open(2, id_of(was)); ticks(600); CHECK(brw_mix_head()->song && !brw_mix_head()->other && brl_nit > 8 && at(was) < 0, "Y11 for a song of the list: what fits it, without itself"); draw("song"); n = brl_nit;
    D[0].plays = 1; ticks(3000); CHECK(brw_mix_head()->song && brl_nit == n && brw_mix_other() < 0, "Y11 the decks change nothing there"); D[0].plays = 0;
    brw_mix_open(2, 0x7fffffff); ticks(600); CHECK(!brl_nit && !brw_mix_head()->wait && !brw_mix_head()->bpm, "Y11 a song that is gone: an empty list"); draw("song-gone"); again(); CHECK(!brw_mix_head()->song, "Y11 opened again: for a deck");

    /* the tempo slider */
    deck(0, 2, "Paper Lanterns", 0, 1); deck(1, 0, NULL, 0, 0); again(); xrr_brw_turn(3); uint32_t id = brl_it[3].key; int before = FIT(3).tempo;
    for (int i = 0; i < 40; i++) { D[0].t.bpm += 10; ticks(100); }
    CHECK(brw_mix_head()->bpm == 12400, "Y12 the slider moves: the list holds still");
    ticks(1700); CHECK(brw_mix_head()->bpm == 12800 && brl_it[V.cur].key == id && FIT(V.cur).tempo > before, "Y12 it stops at 128.0: tempo changes and order anew, the cursor on the same track");
    xrr_brw_turn(-99); xrr_brw_turn(at("Undertow")); D[0].t.bpm = 12200; ticks(3000); CHECK(at("Undertow") < 0 && V.cur == 0, "Y12 back to 122.0: the track under the cursor (131.0) is out of reach now: the cursor is on the best one");
    D[0].t.bpm = 12800; ticks(3000); xrr_brw_turn(-99);
    D[0].t.bpm += 4; ticks(3000); CHECK(brw_mix_head()->bpm == 12800, "Y12 0.04 BPM is no change");
    D[0].trc = RRP_TR_MOVING; D[0].tr = RRP_TR_MOVING; ticks(3000); CHECK(brw_mix_head()->bpm == 12800 && brw_mix_head()->plays, "Y13 a record caught in an update: as before"); D[0].tr = 0;
    D[0].trc = RRP_TR_CODE; ticks(3000); CHECK(brw_mix_head()->bpm == 12400 && brw_mix_head()->reach == 6 && !brw_mix_head()->mtoff, "Y13 the player's tempo cannot be read: the library's BPM, 6 %%, Master Tempo taken as on"); D[0].trc = 0;
    ticks(3000); n = brl_nit; D[1].t.range = 16; ticks(3000); CHECK(brw_mix_head()->reach == 16 && brl_nit > n, "Y14 the other deck at +-16 %%: %u tracks instead of %u", brl_nit, n);
    D[1].t.range = 100; ticks(3000); CHECK(brw_mix_head()->reach == 16, "Y14 WIDE counts as 16 %%"); D[1].t.range = 6;

    /* Master Tempo off */
    D[0].t.master_tempo = D[1].t.master_tempo = 0; D[0].t.bpm = 12400; ticks(3000); draw("mt-off");
    int moved = -1, off = -1; for (uint32_t i = 0; i < brl_nit; i++) { if (FIT(i).semis && moved < 0) moved = (int)i; if (FIT(i).off && off < 0) off = (int)i; }
    CHECK(brw_mix_head()->mtoff && moved >= 0 && brl_it[moved].keyt[0] == '~' && off >= 0, "Y15 Master Tempo off: '%s' is heard as %s", title_at(moved), moved >= 0 ? brl_it[moved].keyt : "?");
    D[0].t.master_tempo = D[1].t.master_tempo = 1;

    /* notations, missing key, folder track, other stick */
    for (int k = 0; k < 4; k++) { xrr_keys_set(k); ticks(100); if (k == 2) { ticks(3000); draw("classic"); } CHECK(!strcmp(brw_mix_head()->keyt, k == 2 ? "Am" : k == 3 ? "1m" : "8A") && brl_it[0].keyt[0], "Y16 notation %s: %s, first row %s", (const char *[]){ "off", "camelot", "classic", "openkey" }[k], brw_mix_head()->keyt, brl_it[0].keyt); }
    xrr_keys_set(1);
    deck(1, 2, "Glasshouse", 0, 0); D[0].plays = 0; D[0].t.master_tempo = 0; again(); other(); ticks(5000); draw("notes"); deck(1, 0, NULL, 0, 0);
    deck(0, 2, "Paper Lanterns", 22000, 1); g_lib[0]->n = 22; g_lib_gen++; again(); draw("nothing");      /* without the one that has no BPM */
    CHECK(!brl_nit && brw_mix_head()->deck == 0 && !brw_mix_head()->wait, "Y16 nothing fits: an empty list that says what was looked for");
    g_lib[0]->n = NTRACKS; g_lib_gen++;
    deck(0, 2, "Untagged Demo 7", 0, 1); again(); draw("no-key");
    CHECK(!brw_mix_head()->keyt[0] && brl_nit > 8 && FIT(0).rel == MIX_NOKEY && FIT(0).tempo <= 100, "Y17 no key on the deck: by BPM and what they share");
    deck(0, 2, "White Label B2", 0, 1); again(); draw("unknown"); CHECK(!brl_nit && brw_mix_head()->deck == 0, "Y17 neither key nor BPM: empty, and it says why");
    deck(0, 2, "Paper Lanterns", 0, 1); strcpy(D[0].path, "/media/usb1/sda1/other/song.mp3"); again(); CHECK(!brw_mix_head()->keyt[0] && brw_mix_head()->bpm == 12400 && !brw_mix_head()->genre[0] && !FIT(0).same, "Y18 a folder track with the number of a library track: not taken for it, neither its key nor its genre nor its playlists");
    D[0].st = 7; again(); CHECK(!strcmp(brw_mix_head()->keyt, "8A") && FIT(0).same, "Y18 but while it loads the file name is still the last track's: the number counts");
    deck(0, 3, "Paper Lanterns", 0, 1); again(); CHECK(!strcmp(brw_mix_head()->keyt, "8A") && at("Paper Lanterns") < 0 && FIT(0).same == BEST_LIST, "Y19 the deck plays from USB2, a copy of this stick: the same song is left out here too, and its playlists here count");
    lib_drop(g_lib[1]); g_lib[1] = NULL; g_lib_gen++; ticks(3000); CHECK(V.lvl == L_TRK && !brw_mix_head()->keyt[0] && brw_mix_head()->bpm == 12400, "Y19 that stick is pulled: BPM alone");
    xrr_brw_back(); CHECK(V.lvl == L_CAT && V.cur == C_MIX, "Y20 BACK: the categories, on BEST MATCHES");

    /* large, and changed under the worker */
    lib_drop(g_lib[0]); g_lib[0] = lib_make(2, 3000); g_lib_gen++; deck(0, 2, "Paper Lanterns", 0, 1); t_between = swap_lib; enter(); t_between = NULL;
    ticks(300); CHECK(brl_nit > 50 && brl_seen_gen == g_lib_gen, "Y21 the library is replaced twice meanwhile: right in the end, %u songs", brl_nit);
    lib_drop(g_lib[0]); g_lib[0] = lib_make(2, 20000); g_lib_gen++; ticks(400);
    double fast = 1e9; for (int i = 0; i < 10; i++) { brw_mix_open(2, 0); double t = now_us(); brw_mix_work(T); t = now_us() - t; if (t < fast) fast = t; }
    xrr_brw_back(); T += LEFT_MS; brw_mix_work(T); enter(); double t = now_us(); g_lib_gen++; brw_mix_work(T); t = now_us() - t; ticks(300);
    CHECK(brl_nit > 190 && brl_nit <= KEEP, "Y22 20,000 tracks: the worker takes %.1f ms here with the copy of the library, %.1f ms after that; %u rows", t / 1000, fast / 1000, brl_nit); draw("big");
    t = now_us(); brl_rebuild(0, 0); t = now_us() - t; CHECK(t < 20000, "Y22 the menu's part, making the rows: %.0f us here", t);
    g_works = 0; CHECK(both_at_once(), "Y22 the menu and the worker at once, while stick, decks, tempo and order change: every row whole, right in the end"); g_works = 1;
    lib_new(0); ticks(300); CHECK(V.lvl == L_SRC, "Y23 the stick is pulled: back to the sources");
    CHECK(!g_bad, "Y24 every picture is the same whether it is drawn over the last one or from nothing");
    T += LEFT_MS + 1; brw_mix_work(T);           /* for the leak checker: the copy is gone when nobody looks */
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
