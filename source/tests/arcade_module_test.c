/* arcade_module_test.c -- ExtendRR: RR Arcade inside CDJ View: opening, every way out, and any keys at any moment.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The real arcade.c and cdjview.c with their own thread, a key thread and a poll thread, and a made-up player around them.
 * Time runs SPEED times as fast. tests/arcade_module_test.sh builds it, for the memory checkers and for the race checker.
 */
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include "../src/core/xrr.h"
#include "../src/core/xrr_guard.h"
#include "../src/core/xrr_last.h"
#include "../src/platform/display.h"
#include "../src/platform/input.h"
#include "../src/platform/media.h"
#include "../src/mods/cdjview/cdjview.h"
#include "../src/mods/cdjview/cdjfeed.h"
#include "../src/mods/cdjview/cdjview_zoom.h"
#include "../src/mods/arcade/arcade_mod.h"
#include "../src/mods/arcade/arc_slider.h"
#include "../src/mods/arcade/arc_score.h"
#include "../src/ask/padlights.h"
#include "../tools/arcade_song.h"
#undef usleep
#undef calloc
#undef free

#define SPEED 5
extern const xrr_module xrr_mod_arcade, xrr_mod_cdjview;
static int g_bad_; static long g_checks;
#define g_bad __atomic_load_n(&g_bad_, __ATOMIC_RELAXED)
#define CHECKS __atomic_load_n(&g_checks, __ATOMIC_RELAXED)
#define CHECK(c, ...) do { __atomic_add_fetch(&g_checks, 1, __ATOMIC_RELAXED); if (!(c) && __atomic_add_fetch(&g_bad_, 1, __ATOMIC_RELAXED) < 15) { printf("  BAD line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
/* race checker: gcc hands plain volatile accesses to these, so the project's flags count as what they are used as */
#ifdef TSAN
#define V(n) void __tsan_volatile_read##n(void *p) { (void)p; } void __tsan_volatile_write##n(void *p) { (void)p; } void __tsan_unaligned_volatile_read##n(void *p) { (void)p; } void __tsan_unaligned_volatile_write##n(void *p) { (void)p; }
void __tsan_volatile_read1(void *p); void __tsan_volatile_write1(void *p);
V(1) V(2) V(4) V(8) V(16)
#endif

/* ---- the made-up core and player ---- */
static struct { int elsewhere, menu, mods, view, no_mem, plane, stall, stuck, extra, stands; } T = { 0, 0, 1, 0, 0, 0, 0, 0, 0, 0 };      /* extra: decks 3 and 4 are on and play. stands: the poll thread does not come round */
#define GET(x) __atomic_load_n(&T.x, __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&T.x, v, __ATOMIC_RELEASE)
long xrr_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (t.tv_sec % 100000) * 1000L * SPEED + t.tv_nsec / (1000000L / SPEED); }
int t_usleep(unsigned us) { struct timespec t = { us / SPEED / 1000000, (long)(us / SPEED % 1000000) * 1000 }; nanosleep(&t, NULL); return 0; }
static size_t g_mem, g_most;
void *t_calloc(size_t n, size_t s) { if (GET(no_mem)) return NULL; size_t b = n * s, *p = calloc(1, b + 16); *p = b; __atomic_add_fetch(&g_mem, b, __ATOMIC_RELAXED); return p + 2; }
void t_free(void *p) { if (!p) return; size_t *q = (size_t *)p - 2; __atomic_sub_fetch(&g_mem, *q, __ATOMIC_RELEASE); free(q); }
static pthread_mutex_t g_lk = PTHREAD_MUTEX_INITIALIZER; static char g_log[64][200]; static unsigned g_nlog;
void xrr_log(const char *f, ...) { va_list a; va_start(a, f); pthread_mutex_lock(&g_lk); vsnprintf(g_log[g_nlog++ % 64], 200, f, a); pthread_mutex_unlock(&g_lk); va_end(a); }
static int said(const char *t) { int r = 0; pthread_mutex_lock(&g_lk); for (int i = 0; i < 64; i++) r |= strstr(g_log[i], t) != NULL; pthread_mutex_unlock(&g_lk); return r; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
void xrr_thread_background(const char *w) { (void)w; }
int16_t ka_coats = 12; static int g_coats_set, g_coats_sets;      /* the colours of RACERR's cars: 35 in the settings */
static char g_set[24] = "40, -90", g_line[60]; static int g_lines, g_line_is;      /* tap_timing: the setting, and what was asked to go to the stick */
int16_t tap_timing, tap_learnt;             /* TAPRR's, which is not here: arcade.c keeps them */
int xrr_cfg(const char *k, char *o, size_t n) { if (!strcmp(k, "race_colours")) { snprintf(o, n, "35"); return 1; } if (strcmp(k, "tap_timing")) return 0; snprintf(o, n, "%s", g_set); return 1; }
int savelog_line(const char *k, const char *v, const char *was) { pthread_mutex_lock(&g_lk); snprintf(g_line, sizeof g_line, "%s = %s was %s", k, v, was); g_lines++; pthread_mutex_unlock(&g_lk); return 0; }
int savelog_line_busy(void) { return __atomic_load_n(&g_line_is, __ATOMIC_RELAXED); }
static int lines(const char *t) { pthread_mutex_lock(&g_lk); int n = !t || !strcmp(g_line, t) ? g_lines : -1; pthread_mutex_unlock(&g_lk); return n; }
int xrr_cfg_on(const char *k, int d) { (void)k; return d; }
int xrr_cfg_set(const char *k, const char *v)
{
    if (!strcmp(k, "race_colours")) { __atomic_store_n(&g_coats_set, atoi(v), __ATOMIC_RELEASE); __atomic_add_fetch(&g_coats_sets, 1, __ATOMIC_RELEASE); }
    if (!strcmp(k, "tap_timing")) { pthread_mutex_lock(&g_lk); snprintf(g_set, sizeof g_set, "%s", v); pthread_mutex_unlock(&g_lk); }
    return 0;
}
int xrr_mods_on(void) { return GET(mods); }
int xrr_xd_in_use(void) { return GET(extra); }
int xrr_deck4_on(void) { return GET(extra); }
int xrr_xd_short(void) { return GET(extra); }
int xrr_poll_stuck(void) { return GET(stands); }
void cdjv_stock_tick(long now, int want) { (void)now; (void)want; }      /* cdjstock.c: the player's own waveforms, nothing to do with a guest */
/* the net under the drawing is tested by itself (host_fell_test, safety_falls): here nothing falls */
int xrr_guarded(const char *name, void (*fn)(void *), void *arg) { (void)name; fn(arg); return 0; }
int xrr_fell(const char *name) { (void)name; return 0; }
static padl_lend_fn g_lights; int padl_lend(padl_lend_fn fn) { __atomic_store_n(&g_lights, fn, __ATOMIC_RELEASE); return 0; }
const char *volatile xrr_fell_title;
const char *volatile xrr_last_what, *volatile xrr_last_step;
static char g_page[80];                     /* what the arcade says it is doing: "pong, 1 player, level 2: count". Read as a crash would read it, while it may be written */
__attribute__((no_sanitize_thread)) static int page(const char *t)
{
    const char *volatile *what = &xrr_last_what; const char *w = *what; size_t n = 0, k = strlen(t);
    while (w && n < sizeof g_page - 1 && w[n]) { g_page[n] = w[n]; n++; }
    g_page[n] = 0; return n >= k && !memcmp(g_page + n - k, t, k);
}
static xrr_onkey_fn g_claim[4]; static int g_nclaim;
int xrr_onkey_install(void) { return 0; }
int xrr_onkey_claim(xrr_onkey_fn f) { int n = __atomic_load_n(&g_nclaim, __ATOMIC_ACQUIRE); for (int i = 0; i < n; i++) if (g_claim[i] == f) return 0; if (n == 4) return -1; g_claim[n] = f; __atomic_store_n(&g_nclaim, n + 1, __ATOMIC_RELEASE); return 0; }
void xrr_say(const char *t) { (void)t; }
void xrr_say_deck(int d, const char *t) { (void)d; (void)t; }
int xrr_page_open(void) { return GET(menu); }
int xrr_box_up(void) { return 0; }
int rrp_stock_message(void) { return GET(elsewhere) == 1; }
int rrp_stock_line(void) { return GET(elsewhere) == 1; }
int rrp_stock_box(void) { return 0; }
int rrp_stock_deck_message(int d) { (void)d; return 0; }
int rrp_stock_active_deck(void) { return 0; }
int rrp_deck_rec(int deck, uint32_t *state, int *kind, uint32_t *id) { (void)deck; (void)state; (void)kind; (void)id; return -1; }      /* no deck loads: only DOOMRR asks, and it is not in this one */
int rrp_stock_grid(void) { return 0; }
const char *rrp_stock_elsewhere(void) { int e = GET(elsewhere); return e ? e == 1 ? "a warning" : "a list" : NULL; }
const char *rrp_stock_elsewhere_but(int (*told)(int, int)) { (void)told; return rrp_stock_elsewhere(); }
int rrp_fb1_base_show(const rrp_view *v) { SET(plane, v->px != NULL); return 0; }
static uint32_t g_seen;
int rrp_fb1_base_rects(const rrp_rect *r, int n) { (void)r; __atomic_add_fetch(&g_seen, (uint32_t)n, __ATOMIC_RELAXED); return 0; }
void rrp_fb1_base_hide(void) { SET(plane, 0); }
uint16_t *rrp_fb1_far(const uint16_t *px, int may) { (void)px; (void)may; return NULL; }      /* only DoomRR asks, and it is not in this test's arcade */
void rrp_fb1_far_drew(int from, int to) { (void)from; (void)to; }
void rrp_fb1_far_end(void) { }
int rrp_fb1_base_hide_try(void) { if (GET(stall) == 2) return -1; SET(plane, 0); return 0; }      /* stall 2: and the plane is busy */
void sct_state(int d, int *on, unsigned *m, int *b) { (void)d; *on = 0; *m = 0; *b = 0; }
int xrr_wave_info(int *on) { *on = 1; return 0; }
int cdjv_view(void) { return GET(view); }
void cdjv_view_say(int v) { SET(view, v); }
int cdjv_view_old(int s, int n) { (void)s; (void)n; return -1; }
int cdjv_draw(const struct cdjv_state *s, struct cdjv_canvas *c) { (void)s; (void)c; return 0; }
int cdjv_foot_free(const struct cdjv_state *s) { (void)s; return 1; }
/* the zoom is not what is tested here */
void cdjv_zoom_fill(struct cdjv_state *s, int step, int *at) { }
int  cdjv_zoom_read(const char *word, int layout) { return 0; }
void cdjv_zoom_says(char *t, size_t cap, int step) { if (cap) *t = 0; }
const char *cdjv_zoom_word(int step) { return ""; }
const char *cdjv_feed_check(void) { return NULL; }
int cdjv_feed_knows(int m) { (void)m; return 1; }
void cdjv_feed_done(void) {}
static int g_game;                          /* the game has its memory; the view's thread only */
static size_t g_own;                        /* the game's bytes, all of them together */
void *t_calloc2(size_t n, size_t s) { void *p = t_calloc(n, s); g_game = p != NULL; if (p) { g_own += n * s; if (g_own > g_most) g_most = g_own; } return p; }
void t_free2(void *p) { g_game = 0; if (p) g_own -= ((size_t *)p - 2)[0]; t_free(p); }
void cdjv_info(int shown, int layout, int show, long now) { (void)now; (void)layout; (void)show; CHECK(!shown || !g_game, "the info box over a game"); }
int cdjv_info_up(void) { return 0; }
void cdjv_info_done(void) {}
struct cdjv_canvas *cdjv_top(int can, int three) { (void)can; (void)three; return NULL; }      /* cdjview_top.c: the FX page is not here */
void cdjv_top_free(void) {}
void cdjv_top_lost(void) {}
int  cdjv_top_extra(void) { return 0; }
int  cdjv_top_zoom(int layout, int step) { (void)layout; return step; }
void cdjv_hide_read(void) {}      /* cdjview_hide.c */
void cdjv_hide_deck(struct cdjv_deck *k) { (void)k; }
const int cdjv_quick_built = 1; const char *cdjv_quick_hint(void) { return "TURN: quick"; } int xrr_wave_reader(void) { return 0; }
int cdjv_quick_key(unsigned id, unsigned op, int shift, const uint8_t *b) { (void)id; (void)op; (void)shift; (void)b; return 0; }
void cdjv_quick_get(struct cdjv_quick *q) { memset(q, 0, sizeof *q); }
void cdjv_quick_over(const struct cdjv_quick *q, const char *name, uint16_t *px) { (void)q; (void)name; (void)px; CHECK(!g_game, "CDJ View's settings over a game"); }
static int tap_info(void) { return xrr_cdjview_shows_any(); }
void cdjv_feed_forget(void) {}
void cdjv_plan_feed(struct cdjv_state *s) { (void)s; }      /* cdjview_plan.c: where Automix will mix */
static struct made_song g_song; static long g_from; static int g_alarm; static uint32_t g_looks;
void cdjv_feed(struct cdjv_state *s, long now)      /* deck 1 plays a made-up song, round and round */
{
    memset(s, 0, sizeof *s); __atomic_add_fetch(&g_looks, 1, __ATOMIC_RELAXED);
    struct cdjv_deck *k = &s->deck[0]; uint32_t end = (uint32_t)((uint64_t)g_song.nbands * 20 / 3), at = (uint32_t)((now - g_from) % (long)end);
    k->have = CDJV_PLAY | CDJV_POS | CDJV_ELAPSED | CDJV_TOTAL | CDJV_BPM | CDJV_MIX | CDJV_WAVE | CDJV_GRID | CDJV_TITLE; k->loaded = k->playing = 1; k->level = 256; k->load_gen = 7;
    k->elapsed_ms = at; k->total_ms = end + 60000; k->pos_smp = (uint32_t)((uint64_t)at * 441 / 10); k->bpm_x100 = g_song.bpm_x100; k->title = g_song.title;
    k->bands = g_song.bands; k->band_count = g_song.nbands; k->beats = (const struct cdjv_beat *)(const void *)g_song.beats; k->nbeats = g_song.nbeats;
    if (__atomic_load_n(&g_alarm, __ATOMIC_RELAXED)) { k->have |= CDJV_MSG; k->msg_bad = 1; memcpy(k->msg, "E-8302 SONG IS NOT READY", 25); }
}
int rrp_file_stat(const char *p, struct rrp_fst *o) { struct stat s; if (stat(p, &s) || !S_ISREG(s.st_mode)) return -1; memset(o, 0, sizeof *o); o->size = s.st_size; return 0; }
static char g_root[200];
const char *rrp_media_root(void) { return g_root; }

/* ---- the panel and what the player hears of it; key thread only ---- */
static struct { int32_t last, sum; int first, down[8], ours[8], held[8], speed; uint16_t count; } D[2];
static const unsigned ID[8] = { 0x4101, 0x4102, 0x4117, 0x4118, 0x4119, 0x411a, RRP_KEY_JOGTOUCH, RRP_KEY_SHIFT };
static long g_pads, g_player, g_kept; static uint32_t g_r = 1;
static unsigned rnd(unsigned n) { g_r = g_r * 1664525u + 1013904223u; return (g_r >> 8) % n; }
/* The player's own screen, moved by the keys that reach it: 1 PLAY, 2 the list. BACK on PLAY opens the list, as on the real one */
static int g_screen = 1, g_moves;
static void screen(unsigned id, unsigned op)
{
    int to = g_screen;
    if (op == RRP_OP_TURN && id == RRP_KEY_KNOB) g_moves += g_screen == 2;      /* another line of the list */
    if (op != RRP_OP_DOWN) return;
    if (id == RRP_KEY_BACK || id == RRP_KEY_BROWSE) to = g_screen == 2 ? 1 : 2;
    else if (id == RRP_KEY_TAGLIST) to = 3; else if (id == RRP_KEY_INFO) to = 4; else if (id == RRP_KEY_MENU) to = 6;
    else if (id >= RRP_KEY_SRC_FIRST && id <= RRP_KEY_SRC_LAST) to = 2;
    else if (id == RRP_KEY_KNOB || id == RRP_KEY_TAGTRACK || id == RRP_KEY_DECKSELECT) g_moves++;
    if (to != g_screen) { g_screen = to; g_moves++; }
}
static int send(unsigned id, unsigned ch, unsigned op, int32_t step, float speed, int32_t count)      /* as the core's h_onkey: claims, other modules, the player */
{
    uint32_t mem[10]; uint8_t *key = (uint8_t *)mem, was[40]; uint16_t id16 = (uint16_t)id; int kept = 0;
    memset(mem, 0x5a, sizeof mem); memcpy(key + 8, &id16, 2); key[10] = (uint8_t)ch; key[11] = (uint8_t)op; memcpy(key + 12, &step, 4); memcpy(key + 16, &speed, 4); memcpy(key + 20, &count, 4); memcpy(was, key, 40);
    for (int i = 0, n = __atomic_load_n(&g_nclaim, __ATOMIC_ACQUIRE); i < n; i++) kept |= g_claim[i](id, ch, op, key);
    int mine = ch >= 1 && ch <= 2 && (id == RRP_KEY_JOG || id == RRP_KEY_JOGTOUCH || id == RRP_KEY_TEMPO || id == 0x4101 || id == 0x4102 || (id >= 0x4117 && id <= 0x411a));
    CHECK(!kept || mine || ((id >> 8 == 0x42 || id >> 8 == 0x02) && id != RRP_KEY_TRACKFWD && id != RRP_KEY_TRACKREV), "key %04x was kept", id);      /* the games' keys and those around the screen, no other */
    CHECK(!memcmp(key, was, 20) && !memcmp(key + 24, was + 24, 16) && (id == RRP_KEY_JOG || !memcmp(key + 20, was + 20, 4)), "key %04x was changed", id);
    if (kept) { g_kept++; return 1; }
    screen(id, op);
    g_player++; if (id >= 0x4117 && id <= 0x411a) g_pads++;      /* another module, such as Beat Jump, sees only what the player sees */
    if (id != RRP_KEY_JOG) return 0;
    int32_t c, d; memcpy(&c, key + 20, 4); unsigned k = ch - 1;
    if (D[k].first) { D[k].first = 0; D[k].last = c; } else {
        d = c - D[k].last; if (abs(d) > 0xff7f) d = d > 0 ? d - 65534 : d + 65536;
        D[k].last = c; D[k].sum += d;
        CHECK(d == step || (d == step + 2 && step < 0) || (d == 0 && speed == 0), "deck %u: a turn of %d moved the music by %d", ch, step, d);
    }
    D[k].speed = speed != 0;
    return 0;
}
static int wheel(int d, int step, int moving) { D[d].count = (uint16_t)(D[d].count + step); return send(RRP_KEY_JOG, (unsigned)d + 1, RRP_OP_TURN, step, moving ? 1.f : 0.f, D[d].count); }
static int press(int d, int b, int down)
{
    int kept = send(ID[b], (unsigned)d + 1, down ? RRP_OP_DOWN : RRP_OP_UP, 0, 0, 0);
    if (down) D[d].ours[b] = kept; else CHECK(kept == D[d].ours[b], "deck %d key %d: down for one side, up for the other", d, b);
    if (!kept) D[d].down[b] = down;
    D[d].held[b] = down;
    return kept;
}
static int tap(int d, int b) { int k = press(d, b, 1); press(d, b, 0); return k; }
static int key(unsigned id) { int k = send(id, 0, RRP_OP_DOWN, 0, 0, 0); k |= send(id, 0, RRP_OP_UP, 0, 0, 0); return k; }

/* ---- the poll thread ---- */
static volatile int g_stop;
static void *poll_thread(void *a) { (void)a; while (!__atomic_load_n(&g_stop, __ATOMIC_ACQUIRE)) { xrr_mod_cdjview.poll(); xrr_mod_arcade.poll(); t_usleep(250000); } return NULL; }
static void ms(int n) { t_usleep((unsigned)n * 1000); }
static int until(int (*f)(void), int most) { long a = xrr_now_ms(); while (!f()) { if (xrr_now_ms() - a > most) return 0; ms(5); } return 1; }
static int ours(void) { return xrr_arcade_on() && GET(plane) && tap(0, 1); }          /* CUE is kept: it is up and has the keys */
/* The view reads TAPRR's timing in tell(NULL) before it frees the game.
 * Wait for that read to finish before setting up the next game. */
static int gone(void) { return !xrr_arcade_on() && !__atomic_load_n(&g_mem, __ATOMIC_ACQUIRE); }
static int free_keys(void) { return !tap(0, 0) && !tap(1, 3) && !wheel(1, 3, 1) && !wheel(1, 0, 0); }
#define SOON (SLOW * 1500)
#ifndef SLOW
#define SLOW 1
#endif
static void open_it(void) { CHECK(!xrr_arcade_open(), "it does not open"); CHECK(until(ours, SOON), "it is not up after a while"); }

static void ways_out(void)
{
    static const unsigned OUT[] = { RRP_KEY_LOAD, 0x0201, 0x0204, RRP_KEY_USBSTOP, RRP_KEY_INFO, RRP_KEY_BROWSE, RRP_KEY_TAGLIST, RRP_KEY_MENU };
    CHECK(free_keys(), "keys are kept before it was ever opened");
    for (int view = 0; view < 2; view++) {
        SET(view, view); ms(700);
        open_it(); int moves = g_moves; press(0, 7, 1); CHECK(key(RRP_KEY_BACK) && g_moves == moves, "SHIFT + BACK reached the player: its list is open now"); CHECK(free_keys(), "after SHIFT + BACK the keys are not the player's at once"); press(0, 7, 0);
        ms(400); CHECK(GET(view) == view && !xrr_arcade_on(), "SHIFT + BACK: the view before is %d, not %d", GET(view), view); CHECK(GET(plane) == view, "the view before is not back");
        open_it(); press(0, 7, 1); CHECK(key(RRP_KEY_BROWSE), "SHIFT + BROWSE was not kept, as CDJ View does"); CHECK(free_keys(), "after SHIFT + BROWSE the keys are not the player's at once"); press(0, 7, 0);
        ms(400); CHECK(GET(view) == view && !xrr_arcade_on() && GET(plane) == view, "SHIFT + BROWSE: the view before is %d, not %d", GET(view), view);
        open_it(); CHECK(!tap_info(), "INFO would open CDJ View's box over a game"); key(RRP_KEY_LOAD); ms(300);
        for (unsigned i = 0; i < sizeof OUT / sizeof *OUT; i++) { open_it(); int k = key(OUT[i]); CHECK(!k, "key %04x did not reach the player", OUT[i]); CHECK(free_keys(), "after key %04x the keys are not the player's at once", OUT[i]); ms(300); }
    }
    SET(view, 0); ms(500); CHECK(until(gone, SOON), "%zu bytes left", g_mem);
    open_it(); int p = press(0, 0, 1), q = press(1, 6, 1); wheel(1, 40, 1); CHECK(p && q, "PLAY and the touch are not kept");
    SET(elsewhere, 1); ms(SLOW * 400); CHECK(!GET(plane), "a warning is covered"); CHECK(!tap(0, 1) && !tap(1, 2), "keys are kept under a warning");
    int32_t at = D[1].sum; CHECK(wheel(1, 30, 1), "a wheel that still turns was let go"); press(0, 0, 0); press(1, 6, 0); wheel(1, 5, 0); CHECK(D[1].sum == at, "leaving moved the music by %d", D[1].sum - at);
    CHECK(!D[0].down[0] && !D[1].down[6], "a press the game saw reached the player"); CHECK(!wheel(1, 12, 1) && D[1].sum == at + 12, "the wheel is not back"); wheel(1, 0, 0);
    SET(elsewhere, 0); CHECK(until(ours, SOON), "it is not back after the warning");
    SET(elsewhere, 1); ms(SLOW * 400); key(RRP_KEY_LOAD); SET(elsewhere, 0); ms(SLOW * 900); CHECK(!xrr_arcade_on() && free_keys(), "LOAD under a warning, and it comes back");
    CHECK(!xrr_arcade_open(), "it does not open"); key(RRP_KEY_USBSTOP); ms(SLOW * 900); CHECK(!xrr_arcade_on() && free_keys(), "USB STOP before it is up, and it opens"); open_it();
    SET(menu, 1); ms(20); CHECK(free_keys(), "keys are kept while the MODS menu is open"); SET(menu, 0);
    CHECK(until(ours, SOON), "no keys after the menu"); SET(menu, 1); xrr_arcade_close(); CHECK(!xrr_arcade_on() && free_keys(), "CLOSED, and it is still there"); SET(menu, 0); ms(SLOW * 700); CHECK(until(gone, SOON), "%zu bytes left", g_mem);
    CHECK(!xrr_arcade_open(), "refused"); xrr_arcade_close(); ms(SLOW * 900); CHECK(!xrr_arcade_on() && free_keys(), "CLOSED before it was up, and it opens"); open_it();
    CHECK(until(ours, SOON), "no keys after the menu"); SET(mods, 0); ms(SLOW * 700); CHECK(free_keys() && !xrr_arcade_on(), "All mods off, and it is still there"); CHECK(xrr_arcade_open() < 0, "it opens with all mods off"); SET(mods, 1);
    ms(300); SET(no_mem, 1); CHECK(!xrr_arcade_open(), "refused"); ms(SLOW * 900); CHECK(free_keys() && !xrr_arcade_on() && !GET(plane), "without memory it keeps the keys"); SET(no_mem, 0);
    SET(elsewhere, 2); CHECK(!xrr_arcade_open(), "refused"); ms(SLOW * 400 + 4000); CHECK(!xrr_arcade_on(), "it still waits for the screen"); SET(elsewhere, 0); ms(SLOW * 700); CHECK(!xrr_arcade_on() && free_keys(), "it turned up long after it was asked for");
    open_it(); SET(elsewhere, 1); ms(50000); CHECK(xrr_arcade_on(), "it did not wait"); SET(elsewhere, 0); CHECK(until(ours, SOON), "it is not back after 50 s");
    SET(elsewhere, 1); ms(SLOW * 400 + 62000); CHECK(!xrr_arcade_on(), "covered for a minute, and it still waits"); SET(elsewhere, 0); ms(SLOW * 700); CHECK(!xrr_arcade_on() && free_keys(), "it is back after a minute");
    open_it(); SET(view, 1); ms(SLOW * 900); CHECK(!xrr_arcade_on() && free_keys() && GET(plane), "another screen was chosen, and the game is still there"); SET(view, 0); ms(SLOW * 700);
    SET(extra, 1); CHECK(!xrr_arcade_why(), "extra decks are a reason: %s", xrr_arcade_why()); open_it(); CHECK(until(ours, SOON), "with decks 3 and 4 on it does not stay"); key(RRP_KEY_LOAD); ms(300); SET(extra, 0);
    SET(stands, 9); CHECK(xrr_arcade_open() < 0 && xrr_arcade_why() && !strcmp(xrr_arcade_why(), "STOPPED. RESTART"), "nobody is there to open it, and it does not say so"); SET(stands, 0); ms(400); CHECK(!xrr_arcade_on() && free_keys(), "refused, and it comes later");
    SET(mods, 0); CHECK(xrr_arcade_why() && strstr(xrr_arcade_why(), "MODS"), "all mods off is not said"); SET(mods, 1); ms(300);
    open_it(); __atomic_store_n(&g_alarm, 1, __ATOMIC_RELAXED); ms(200); __atomic_store_n(&g_alarm, 0, __ATOMIC_RELAXED); key(RRP_KEY_LOAD);
    CHECK(until(gone, SOON), "%zu bytes left", g_mem);
}

/* ---- every key in every state: the player's screen moves only by a key that closes the arcade first ---- */
static const char *g_want; static int on_page(void) { return xrr_arcade_on() && GET(plane) && page(g_want); }
static int is(const char *t, int most) { g_want = t; return until(on_page, most); }
static void looks(void) { uint32_t a = __atomic_load_n(&g_looks, __ATOMIC_RELAXED); long t = xrr_now_ms(); ms(100); while (__atomic_load_n(&g_looks, __ATOMIC_RELAXED) - a < 3 && xrr_now_ms() - t < SOON * 2) ms(5); }      /* the view has had a key, also on a busy computer: two pushes in one picture are one */
static void push(void) { key(RRP_KEY_KNOB); looks(); }
static void turn_(int n) { send(RRP_KEY_KNOB, 0, RRP_OP_TURN, n, 0, 0); looks(); }
static const struct { const char *page; int asks; } STATE[] = { { "list", 0 }, { "start page", 0 }, { "start page", 1 }, { "start page", 2 }, { "choose a song", 0 }, { "count", 0 }, { "plays", 0 }, { "pause", 0 }, { "result", 0 } };
static int go_to(int s)
{
    if (xrr_arcade_on()) { press(0, 7, 1); key(RRP_KEY_BACK); press(0, 7, 0); }
    CHECK(until(gone, SOON), "%zu bytes left", g_mem); g_screen = 1;
    CHECK(!xrr_arcade_open() && is("list", SOON), "it does not open"); looks();
    if (s == 0) return 1;
    turn_(s == 4 ? 2 : 1);                                     /* the toy; for a song: the one that must have one */
    for (int i = 0; i < (s < 4 ? 1 + STATE[s].asks : s == 4 ? 3 : 4); i++) push();
    if (s == 4) { turn_(1); push(); }
    if (s >= 6) CHECK(is("plays", SOON + 2500), "the toy does not start");
    if (s == 7) { key(RRP_KEY_BACK); looks(); }
    if (s == 8) { tap(0, 3); ms(900); }
    return is(STATE[s].page, SOON);
}
static void every_key(void)
{
    static uint16_t all[600]; int n = 0; long tried = 0, closed = 0;
    for (unsigned hi = 0; hi < 256; hi++) { static const uint8_t HI[] = { 0x02, 0x04, 0x08, 0x41, 0x42, 0x43, 0x44, 0x50, 0x60, 0x80 }; if (!memchr(HI, (int)hi, sizeof HI)) continue; for (unsigned lo = 0; lo < (hi == 0x02 || hi == 0x42 || hi == 0x41 || hi == 0x43 ? 0x30u : 0x20u); lo++) all[n++] = (uint16_t)(hi << 8 | lo); }
    for (int s = 0; s < (int)(sizeof STATE / sizeof *STATE); s++) {
        int there = go_to(s); CHECK(there, "state %d (%s) is not reached: \"%s\"", s, STATE[s].page, g_page); if (!there) continue;
        int song = s == 4;
        for (int sh = 0; sh < 2; sh++) for (int i = 0; i < n; i++) for (unsigned op = 0; op < 5; op += op == 0 ? 4 : 1) {      /* DOWN with its HOLD and UP; TURN */
            unsigned id = all[i], ch = id >> 8 == 0x41 || id >> 8 == 0x43 || id >> 8 == 0x50 ? 1 + (i & 1) : 0; if (id == RRP_KEY_SHIFT || id == RRP_KEY_JOG || id == RRP_KEY_JOGTOUCH) continue;
            if (!xrr_arcade_on() || !page(STATE[s].page) || GET(view)) { SET(view, 0); if (!go_to(s)) { CHECK(0, "state %d is not reached again after key %04x op %u%s: \"%s\", arcade %d, plane %d", s, i ? all[i - 1] : 0, op, sh ? " with SHIFT" : "", g_page, xrr_arcade_on(), GET(plane)); return; } }
            int moves = g_moves; if (sh) press(1, 7, 1);
            int k = send(id, ch, op, op == RRP_OP_TURN ? 1 : 0, 0, 0), h = k, u = k; if (op == RRP_OP_DOWN) { if (!k) h = send(id, ch, RRP_OP_HOLD, 0, 0, 0); u = send(id, ch, RRP_OP_UP, 0, 0, 0); }
            if (sh) press(1, 7, 0);
            tried++; int here = xrr_arcade_on(); closed += !here;
            CHECK(k == h && k == u, "%s: key %04x: down for one side, up for the other", STATE[s].page, id);
            CHECK(g_moves == moves || !here || (song && rrp_close_key(id)), "%s: %skey %04x op %u moved the player's screen, and the arcade is still over it", STATE[s].page, sh ? "SHIFT + " : "", id, op);
            if (sh && id == RRP_KEY_BACK && op == RRP_OP_DOWN) CHECK(!here && k, "%s: SHIFT + BACK does not give the decks back", STATE[s].page);
            if (g_moves != moves && here) { g_screen = 1; }
            ms(id >> 8 == 0x42 || id >> 8 == 0x02 || k ? 60 : 1);
        }
    }
    key(RRP_KEY_LOAD); if (xrr_arcade_on()) { press(0, 7, 1); key(RRP_KEY_BACK); press(0, 7, 0); } g_screen = 1; SET(view, 0);
    CHECK(until(gone, SOON), "%zu bytes left", g_mem);
    /* BACK goes one step each time, then out; the player never sees one of them */
    int moves = g_moves, steps = 0; go_to(6); static const char *const WAY[] = { "pause", "start page", "start page", "start page", "list" };
    for (int i = 0; i < 5; i++, steps++) { key(RRP_KEY_BACK); looks(); ms(50); CHECK(page(WAY[i]), "BACK %d: \"%s\", not %s", i, g_page, WAY[i]); }
    key(RRP_KEY_BACK); CHECK(until(gone, SOON) && g_moves == moves, "BACK in the list of games: the player's screen moved, or it is still open");
    printf("  %ld presses and turns of %d keys in %d states, %ld closed it\n", tried, n, (int)(sizeof STATE / sizeof *STATE), closed);
}

/* the TEMPO sliders are the game's while it runs, and the song keeps its tempo; after it a slider does nothing until it is back (arc_slider.h) */
static int toy_tempo, toy_is;
#define GETS(x) __atomic_load_n(&(x), __ATOMIC_RELAXED)
static void tempo_(void)
{
    struct arc_slider a; memset(&a, 0, sizeof a);
    CHECK(!arc_slider_keep(&a, .1f, 0) && !arc_slider_keep(&a, .2f, 0), "no game: the player's");
    CHECK(arc_slider_keep(&a, .3f, 1) && arc_slider_keep(&a, .9f, 1), "a game runs: kept");
    CHECK(arc_slider_keep(&a, .8f, 0) && arc_slider_keep(&a, .25f, 0) && !arc_slider_keep(&a, .205f, 0) && !arc_slider_keep(&a, .6f, 0), "after it: kept until it is back at 0.2");
    CHECK(arc_slider_keep(&a, .0f, 1) && !arc_slider_keep(&a, .61f, 0), "past it in one jump: back");
    memset(&a, 0, sizeof a); CHECK(arc_slider_keep(&a, -.5f, 1) && arc_slider_keep(&a, .5f, 1) && arc_slider_keep(&a, 0, 0) && !arc_slider_keep(&a, -.5f, 0), "never seen before the game: where it was first");
    CHECK(until(gone, SOON), "?"); go_to(6); ms(60); CHECK(GETS(toy_is) == ARC_TEMPO_STILL, "nothing moved: %d", GETS(toy_is));
    CHECK(send(0x4109, 1, 5, 0, .5f, 0), "the song's own slider went on to the player"); ms(100); CHECK(GETS(toy_is) == ARC_TEMPO_FREE && GETS(toy_tempo) == 500, "deck 1's: %d, %d", GETS(toy_is), GETS(toy_tempo));
    CHECK(send(0x4109, 2, 5, 0, -.25f, 0), "?"); ms(100); CHECK(GETS(toy_is) == ARC_TEMPO_FREE && GETS(toy_tempo) == -250, "deck 2's, moved last: %d, %d", GETS(toy_is), GETS(toy_tempo));
    send(0x4109, 2, 5, 0, 7e9f, 0); send(0x4109, 2, 0, 0, 1.f, 0); ms(100); CHECK(GETS(toy_tempo) == -250, "nonsense was taken: %d", GETS(toy_tempo));
    send(0x4109, 1, 5, 0, .8f, 0);
    press(0, 7, 1); key(RRP_KEY_BACK); press(0, 7, 0); CHECK(until(gone, SOON), "?"); ms(60);
    CHECK(send(0x4109, 1, 5, 0, .7f, 0) && !send(0x4109, 1, 5, 0, .5f, 0) && !send(0x4109, 1, 5, 0, .7f, 0), "after the game: nothing until it is back, then the player's");
}
/* a game on the pads: they are lit, dark while pressed and for a moment after, then lit again; and the player's own whenever it does not run */
static int lights(int d) { uint32_t c[4] = { 0 }; padl_lend_fn f = __atomic_load_n(&g_lights, __ATOMIC_ACQUIRE); int m = f ? f(d, c) : -1; if (m >= 0) for (int p = 0; p < 4; p++) CHECK(c[p] == 0x101010u * (uint32_t)(p + 1), "pad %d: colour %06x", p, c[p]); return m; }
static void pad_lights_(void)
{
    CHECK(until(gone, SOON) && lights(0) == -1 && lights(1) == -1, "the lights are taken with nothing open");
    for (int s = 0; s < 4; s++) { go_to(s); CHECK(lights(0) == -1, "the lights are taken on page %d", s); }
    go_to(6); ms(60); CHECK(lights(0) == 15 && lights(1) == -1, "one player plays: %d and %d", lights(0), lights(1));
    for (int p = 0; p < 4; p++) if (p != 1) {      /* PAD 2 ends the toy */
        press(0, 2 + p, 1); int a = lights(0); ms(400); int b = lights(0); press(0, 2 + p, 0); ms(1); int c = lights(0); CHECK(a == (15 & ~(1 << p)) && b == a && c == 15, "pad %d: %d on the press, %d while held, %d let go", p + 1, a, b, c);
        tap(0, 2 + p); a = lights(0); ms(120); b = lights(0); CHECK(a == (15 & ~(1 << p)) && b == 15, "pad %d, a quick tap: %d, and then %d", p + 1, a, b);
    }
    SET(elsewhere, 1); ms(SLOW * 900); CHECK(lights(0) == -1, "a warning is up, and the pads are still the game's"); SET(elsewhere, 0); ms(SLOW * 400);
    go_to(6); key(RRP_KEY_BACK); ms(150); CHECK(lights(0) == -1, "pause: %d", lights(0)); go_to(8); CHECK(lights(0) == -1, "the result: %d", lights(0));
    go_to(6); press(0, 7, 1); key(RRP_KEY_BACK); press(0, 7, 0); CHECK(lights(0) == -1, "SHIFT + BACK, and the lights are not the player's at once"); CHECK(until(gone, SOON), "%zu bytes left", g_mem);
}

/* the view's thread gets no time: as long as its picture is on the screen the keys are the game's, or BACK opens the player's list unseen. Once
 * the poll thread took the picture away they are the player's; and they are not kept for ever if it can not */
static int stuck(void) { return GET(stuck); }
static void late_(void)
{
    CHECK(until(gone, SOON), "?");
    for (int busy = 1; busy < 3; busy++) {
        go_to(6); ms(60); int moves = g_moves, kept = 0, lost = 0; SET(stall, busy); CHECK(until(stuck, SOON), "the view goes on"); long a = xrr_now_ms();
        while (GET(plane) && xrr_now_ms() - a < 2000) {
            int k = key(RRP_KEY_BACK) & tap(0, 0) & wheel(1, 3, 1); if (k) kept++; else if (GET(plane)) lost++;      /* it may be taken away in between */
            wheel(1, 0, 0); ms(20);
        }
        long took = xrr_now_ms() - a;
        CHECK(kept > 5 && !lost, "the view is late: %d times all kept, %d times not, with the picture on the screen", kept, lost);
        CHECK(g_moves - moves <= (busy == 1), "the player's screen moved %d times under the picture", g_moves - moves);
        if (busy == 1) CHECK(took < SLOW * 1500, "the picture was not taken away in %ld ms", took); else ms(1600);
        CHECK(free_keys(), "%s, and the keys are kept", busy == 1 ? "the picture is gone" : "no look for more than three seconds");
        g_screen = 1; SET(stall, 0); CHECK(until(ours, SOON), "it is not back");
        press(0, 7, 1); key(RRP_KEY_BACK); press(0, 7, 0); CHECK(free_keys() && until(gone, SOON), "?");
    }
    g_screen = 1;
}
/* how much is copied to the screen: strips of 60 rows in three seconds. A game: all 8, 20 times a second; pages: arc_shell_rows */
static int strips(int state) { go_to(state); ms(1500); uint32_t a = __atomic_load_n(&g_seen, __ATOMIC_RELAXED); ms(3000); return (int)(__atomic_load_n(&g_seen, __ATOMIC_RELAXED) - a); }
static void copies_(void)
{
    int list = strips(0), ask = strips(2), song = strips(4), plays = strips(6), pause = strips(7), end = strips(8);
    printf("  strips copied in 3 s (480 = all of every picture): list %d, start page %d, song %d, game %d, pause %d, result %d\n", list, ask, song, plays, pause, end);
    CHECK(list > 20 && list < 230 && ask > 20 && ask < 260 && pause > 20 && pause < 290, "a page: too few or too many");
    CHECK(song > 15 && song < 75 && end > 15 && end < 75, "a page that stands");
    CHECK(plays > pause, "a game is not copied all the time");
    press(0, 7, 1); key(RRP_KEY_BACK); press(0, 7, 0); CHECK(until(gone, SOON), "?"); g_screen = 1;
}
static void mk(const char *a, const char *b, const char *text) { char p[500]; snprintf(p, sizeof p, "%s%s", a, b); FILE *f = fopen(p, "w"); if (f) { fputs(text, f); fclose(f); } }
static int text(const char *a, const char *b, char *o, size_t n) { char p[500]; snprintf(p, sizeof p, "%s%s", a, b); FILE *f = fopen(p, "r"); size_t k = f ? fread(o, 1, n - 1, f) : 0; o[k] = 0; if (f) fclose(f); return f != NULL; }
int arcade_file_read(char *t, size_t cap); int arcade_file_save(const char *t, size_t n);
#define SC "/ExtendRR_LOG/scores.txt"
static void files(void)
{
    char a[230], b[230], p[600], got[400]; snprintf(a, sizeof a, "%s/usb1/sda1", g_root); snprintf(b, sizeof b, "%s/usb2/sdb1", g_root);
    snprintf(p, sizeof p, "mkdir -p '%s' '%s/PIONEER/rekordbox'", a, b); CHECK(!system(p), "no folders");
    CHECK(arcade_file_save("x", 1) == -2 && !arcade_file_read(got, 100), "saved without a mod stick");
    mk(b, "/PIONEER/rekordbox/export.pdb", "music"); CHECK(arcade_file_save("x", 1) < 0, "saved on a stick without ExtendRR.txt");
    snprintf(p, sizeof p, "test ! -e '%s/ExtendRR_LOG'", b); CHECK(!system(p), "a folder on a stick without ExtendRR.txt");
    mk(b, "/ExtendRR.txt", "x"); CHECK(!arcade_file_save("both\n", 5) && text(b, SC, got, 99) && !strcmp(got, "both\n"), "a mod stick with music on it: not saved");
    CHECK(text(b, "/PIONEER/rekordbox/export.pdb", got, 99) && !strcmp(got, "music"), "the music was touched");
    mk(a, "/ExtendRR.txt", "keep me"); CHECK(arcade_file_save("x", 1) == -3 && !arcade_file_read(got, 400), "two mod sticks, and it took one"); CHECK(said("two sticks"), "the log does not say why");
    snprintf(p, sizeof p, "rm '%s/ExtendRR.txt'", b); CHECK(!system(p) && !arcade_file_save("one\n", 4) && text(a, SC, got, 99) && !strcmp(got, "one\n"), "not saved: %s", got);
    CHECK(arcade_file_read(got, 400) == 4 && !memcmp(got, "one\n", 4), "not read");
    mk(a, "/ExtendRR_LOG/scores.new1", "somebody else's"); CHECK(!arcade_file_save("two\n", 4) && text(a, SC, got, 99) && !strcmp(got, "two\n"), "not saved again");
    CHECK(text(a, "/ExtendRR_LOG/scores.new1", got, 99) && !strcmp(got, "somebody else's"), "a file that was there was written over"); CHECK(!text(a, "/ExtendRR_LOG/scores.new2", got, 99), "the new file is left over");
    for (int i = 1; i < 10; i++) { char half[40]; snprintf(half, sizeof half, "/ExtendRR_LOG/scores.new%d", i); mk(a, half, "half"); }
    CHECK(!arcade_file_save("nine\n", 5) && text(a, SC, got, 99) && !strcmp(got, "nine\n"), "nine halves left by nine pulled sticks: the scores can still be saved");
    mk(g_root, "/secret", "s"); snprintf(p, sizeof p, "cd '%s/ExtendRR_LOG' && rm scores.txt && ln -s ../../../secret scores.txt", a); CHECK(!system(p), "no link");
    CHECK(!arcade_file_read(got, 400), "read through a link"); CHECK(!arcade_file_save("three\n", 6) && text(g_root, "/secret", got, 99) && !strcmp(got, "s"), "written through a link");
    CHECK(text(a, SC, got, 99) && !strcmp(got, "three\n"), "the link is still there"); CHECK(text(a, "/ExtendRR.txt", got, 99) && !strcmp(got, "keep me"), "ExtendRR.txt was touched");
    snprintf(p, sizeof p, "cd '%s' && mv ExtendRR_LOG away && ln -s away ExtendRR_LOG", a); CHECK(!system(p) && arcade_file_save("x", 1) < 0 && text(a, "/away/scores.txt", got, 99) && !strcmp(got, "three\n"), "the folder is a link, and it went there");
    snprintf(p, sizeof p, "cd '%s' && rm ExtendRR_LOG && mv away ExtendRR_LOG", a); CHECK(!system(p), "no way back");
    if (geteuid()) { snprintf(p, sizeof p, "chmod 555 '%s/ExtendRR_LOG'", a); CHECK(!system(p) && arcade_file_save("four\n", 5) < 0 && text(a, SC, got, 99) && !strcmp(got, "three\n"), "a stick that can not be written lost its scores"); snprintf(p, sizeof p, "chmod 755 '%s/ExtendRR_LOG'", a); CHECK(!system(p), "chmod"); }
    /* the text: all of it back, in order; any damage makes it empty, and never more */
    static struct arc_scores s, t; static char buf[ARC_SCORE_TEXT], was[ARC_SCORE_TEXT]; uint32_t r = 5, own = 0, wrong = 0, keep = 0, songs = 0;
    for (int i = 0; i < 700; i++) { struct arc_best e; memset(&e, 0, sizeof e); snprintf(e.game, sizeof e.game, "g%d", i % 7); r = r * 1103515245u + 12345u; e.who = (uint8_t)(i % 3); e.level = (uint8_t)(i % 6); e.record = (uint8_t)(i % 4); e.song = i % 12 ? r | 1 : 0; e.score = (int32_t)(r >> 1) % 2000000000 * (i % 9 ? 1 : -1); e.less = i % 7 == 3; e.keep = i % 50 != 7; arc_score_add(&s, &e); }
    for (uint32_t i = 0; i < s.n; i++) { keep += s.best[i].keep; songs += s.best[i].song != 0; }
    size_t n = arc_score_text(&s, buf, sizeof buf); memcpy(was, buf, n); CHECK(!arc_score_read(&t, buf, n) && t.n == keep && n < sizeof buf - 60, "%zu bytes, %u of %u", n, t.n, keep);
    for (uint32_t i = 0; i < s.n; i++) if (s.best[i].keep) wrong += memcmp(&s.best[i], &t.best[own++], sizeof s.best[0]) != 0;
    CHECK(songs == ARC_SONG_BESTS && s.n == songs + 7 && !wrong && !t.unsaved && s.unsaved, "scores as text and back: %u songs, %u, %u wrong", songs, s.n, wrong);
    for (int i = 0; i < 20000; i++) { size_t k = n; for (int j = 0; j <= i % 5; j++) { r = r * 1103515245u + 12345u; size_t at = (r >> 8) % n; buf[at] = (char)(i % 2 ? buf[at] ^ (1 << (r & 7)) : (char)(r >> 3)); } if (i % 3 == 0) k = (r >> 5) % n; memset(&t, 0, sizeof t); int same = k == n && !memcmp(buf, was, n), rc = arc_score_read(&t, buf, k); CHECK(same ? !rc : (rc == -1 || !k) && !t.n, "a damaged file gave %u scores", t.n); if (i % 5 == 4) memcpy(buf, was, n); }
    /* the one not played for longest goes, scores without a song stay */
    memset(&s, 0, sizeof s); struct arc_best e; memset(&e, 0, sizeof e); strcpy(e.game, "tap"); e.keep = 1; e.score = 5; arc_score_add(&s, &e); int32_t v; for (uint32_t i = 1; i <= 200; i++) { e.song = i; arc_score_add(&s, &e); } e.song = 1; e.score = 3; CHECK(!arc_score_add(&s, &e), "3 beats 5"); e.song = 201; arc_score_add(&s, &e);
    e.song = 1; CHECK(arc_score_best(&s, &e, &v) && v == 5, "the song just played went"); e.song = 2; CHECK(!arc_score_best(&s, &e, &v), "the oldest song is still there"); e.song = 0; CHECK(arc_score_best(&s, &e, &v) && s.n == 201, "a score without a song went");
    snprintf(p, sizeof p, "rm -rf '%s'", g_root); CHECK(!system(p), "rm");
}

struct toy { int t; };
static void toy_start(void *g, int p, int l, uint32_t sd) { (void)g; (void)p; (void)l; (void)sd; }
static int toy_step(void *g, const struct arc_input in[2], const struct arc_music *m) { (void)g; (void)m; __atomic_store_n(&toy_tempo, in[0].tempo, __ATOMIC_RELAXED); __atomic_store_n(&toy_is, in[0].tempo_is, __ATOMIC_RELAXED); return in[0].down & ARC_PAD2 ? ARC_OVER : ARC_RUNS; }
static void toy_draw(const void *g, struct arc_canvas *c, const struct arc_music *m) { (void)g; (void)c; (void)m; while (GET(stall)) { SET(stuck, 1); t_usleep(5000); } SET(stuck, 0); }      /* no time for the view, however long */
static void toy_result(const void *g, struct arc_result *r) { (void)g; r->score[0] = 77; r->winner = 0; r->line = "x"; }
static const uint32_t TOY_LIGHT[4] = { 0x101010, 0x202020, 0x303030, 0x404040 };
const struct arc_game arc_toy = { .pad_light = TOY_LIGHT, .slider = 1, .id = "toy", .name = "TOY", .how = "x", .state_bytes = 4, .full = 1, .start = toy_start, .step = toy_step, .draw = toy_draw, .result = toy_result };
const struct arc_game arc_toy_song = { .id = "toy-song", .name = "SONG", .how = "x", .state_bytes = 4, .full = 1, .start = toy_start, .step = toy_step, .draw = toy_draw, .result = toy_result, .level2 = 1, .song = ARC_SONG_MUST };
static void saving_(void)
{
    char a[230], p[600], got[900]; snprintf(a, sizeof a, "%s/usb1/sda1", g_root); snprintf(p, sizeof p, "mkdir -p '%s'", a); CHECK(!system(p), "mkdir");
    open_it(); wheel(0, 45, 1); wheel(0, 0, 0); looks(); for (int i = 0; i < 4; i++) { tap(0, 0); looks(); } CHECK(is("plays", SOON + 2500), "the toy does not start"); ms(100);          /* TOY, one player, normal, start; the stick comes only now, with older scores */
    static struct arc_scores s; struct arc_best e; memset(&e, 0, sizeof e); strcpy(e.game, "pong"); e.who = 1; e.score = 11; e.keep = 1; arc_score_add(&s, &e); strcpy(e.game, "toy"); e.level = 1; e.score = 99; arc_score_add(&s, &e); static char t[ARC_SCORE_TEXT]; arc_score_text(&s, t, sizeof t);
    mk(a, "/ExtendRR.txt", "x"); snprintf(p, sizeof p, "mkdir '%s/ExtendRR_LOG'", a); CHECK(!system(p), "mkdir"); mk(a, SC, t);
    tap(0, 3); ms(900); CHECK(text(a, SC, got, sizeof got) && !strcmp(got, t), "written without SAVE SCORES"); tap(0, 5); ms(SLOW * 1500);
    CHECK(text(a, SC, got, sizeof got) && strstr(got, "pong 1 0 0 - 11\n") && strstr(got, "toy 1 1 0 - 99\n"), "scores that were on the stick are lost:\n%s", got); CHECK(said("scores saved"), "it was not saved");
    key(RRP_KEY_LOAD); CHECK(until(gone, SOON), "%zu bytes left", g_mem); snprintf(p, sizeof p, "rm -rf '%s'", g_root); CHECK(!system(p), "rm");
}

static void anything(int seconds)
{
    static const unsigned OTHER[] = { 0x4104, 0x4109, 0x4112, 0x4115, 0x4206, 0x4207, 0x4408, 0x4310, 0x0202, 0x0208, 0x8002 };
    long end = xrr_now_ms() + seconds * 1000L * SPEED, n = 0, up = 0, pl = g_player, ke = g_kept;
    while (xrr_now_ms() < end && !g_bad) {
        int d = (int)rnd(2); n++; up += xrr_arcade_on();
        switch (rnd(10)) {
        case 0: case 1: case 2: { int b = (int)rnd(8); press(d, b, !D[d].held[b]); break; }
        case 3: { int o = (int)rnd(150); if (o < 11) send(OTHER[o], o > 6 ? 0 : (unsigned)d + 1, rnd(3), 1, 0, (int)rnd(1024)); break; }
        case 4: if (!rnd(6)) xrr_arcade_open(); break;
        case 5: if (!rnd(600)) SET(elsewhere, (int)rnd(3)); else if (!rnd(20)) SET(elsewhere, 0); break;
        case 6: if (!rnd(400)) SET(menu, 1); else if (!rnd(10)) SET(menu, 0); if (!rnd(1500)) SET(mods, 0); else if (!rnd(30)) SET(mods, 1); if (!rnd(800)) SET(view, (int)rnd(2)); break;
        default: wheel(d, (int)rnd(80) - 40, rnd(5) != 0);
        }
        ms((int)rnd(12));
    }
    SET(elsewhere, 0); SET(menu, 0); SET(mods, 1); SET(view, 0);
    for (int d = 0; d < 2; d++) for (int b = 0; b < 8; b++) if (D[d].held[b]) press(d, b, 0);
    key(RRP_KEY_LOAD); ms(50); if (xrr_arcade_on()) { press(0, 7, 1); key(RRP_KEY_BACK); press(0, 7, 0); g_screen = 1; }      /* LOAD does not close it while a song is chosen (g_loads) */
    for (int i = 0; i < 2; i++) for (int d = 0; d < 2; d++) wheel(d, 0, 0);
    CHECK(until(gone, SOON * 2), "%zu bytes are left, open %d", g_mem, xrr_arcade_on());
    for (int d = 0; d < 2; d++) { for (int b = 0; b < 8; b++) CHECK(!D[d].down[b], "deck %d key %d is stuck at the player", d, b); int32_t at = D[d].sum; CHECK(!wheel(d, 50, 1) && D[d].sum == at + 50 && !wheel(d, 0, 0), "deck %d: the wheel is not the player's", d); }
    printf("  %ld events, open for %ld %% of them, %ld kept, %ld to the player, %u pictures\n", n, up * 100 / (n ? n : 1), g_kept - ke, g_player - pl, __atomic_load_n(&g_seen, __ATOMIC_RELAXED) / 8);
}

static const char *g_say; static int line_is(void) { return lines(g_say) > 0; }
/* What a player chose in the race goes into the settings, once, and only after the arcade was closed */
static int coats_kept(void) { return __atomic_load_n(&g_coats_sets, __ATOMIC_ACQUIRE) == 1; }
static void colours_(void)
{
    CHECK(until(gone, SOON), "?"); CHECK(ka_coats == 35 && !__atomic_load_n(&g_coats_sets, __ATOMIC_ACQUIRE), "from the settings: %d, written %d times without a change", ka_coats, g_coats_sets);
    open_it(); __atomic_store_n(&ka_coats, 52, __ATOMIC_RELEASE); ms(SLOW * 1500); CHECK(!__atomic_load_n(&g_coats_sets, __ATOMIC_ACQUIRE), "written while the arcade is open");
    __atomic_store_n(&g_line_is, 1, __ATOMIC_RELAXED); xrr_arcade_close(); CHECK(until(gone, SOON), "?"); ms(600); CHECK(!__atomic_load_n(&g_coats_sets, __ATOMIC_ACQUIRE), "written while another line is"); __atomic_store_n(&g_line_is, 0, __ATOMIC_RELAXED);
    g_say = "race_colours = 52 was 52"; CHECK(until(coats_kept, SOON) && until(line_is, SOON) && __atomic_load_n(&g_coats_set, __ATOMIC_ACQUIRE) == 52, "kept %d times, %d", g_coats_sets, g_coats_set); ms(SLOW * 1500); CHECK(coats_kept(), "written again and again");
}

static void in_and_out(int timing, int learnt) { __atomic_store_n(&tap_timing, (int16_t)timing, __ATOMIC_RELEASE); __atomic_store_n(&tap_learnt, (int16_t)learnt, __ATOMIC_RELEASE); open_it(); looks(); key(RRP_KEY_LOAD); CHECK(until(gone, SOON), "%zu bytes left", g_mem); }
static void hands_(void)      /* TAPRR's TIMING and what it learnt: read at the start, written after a game if it is news, one line at a time */
{
    int tt = __atomic_load_n(&tap_timing, __ATOMIC_ACQUIRE), tl = __atomic_load_n(&tap_learnt, __ATOMIC_ACQUIRE);
    CHECK(tt == 40 && tl == -90, "read as %d, %d", tt, tl);
    in_and_out(40, -90); in_and_out(40, -96); ms(600); CHECK(lines(NULL) == 0, "written, and nothing is new: %s", g_line);
    in_and_out(40, -60); g_say = "tap_timing = 40, -60 was 40, -60"; CHECK(until(line_is, SOON) && !strcmp(g_set, "40, -60"), "not kept: %s", g_line);
    __atomic_store_n(&g_line_is, 1, __ATOMIC_RELAXED); in_and_out(-35, 0); ms(900); CHECK(lines(NULL) == 1, "written while another line is: %s", g_line);
    __atomic_store_n(&g_line_is, 0, __ATOMIC_RELAXED); g_say = "tap_timing = -35, 0 was -35, 0"; CHECK(until(line_is, SOON) && lines(NULL) == 2, "not kept: %s", g_line);
}

int main(int argc, char **argv)
{
    int sec = argc > 1 ? atoi(argv[1]) : 20, bad; pthread_t th; snprintf(g_root, sizeof g_root, "/tmp/arcade_module.%d", (int)getpid());
    setvbuf(stdout, NULL, _IOLBF, 0);
    files(); printf("%s M1 the score file (%ld checks)\n", g_bad ? "FAIL" : "PASS", CHECKS); bad = g_bad;
    song_make(&g_song, 0); g_from = xrr_now_ms(); D[0].first = D[1].first = 1; D[0].count = 65000; D[1].count = 300;
    CHECK(!xrr_mod_cdjview.init() && !xrr_mod_arcade.init(), "a module refused");
    pthread_create(&th, NULL, poll_thread, NULL);
    hands_(); printf("%s M10 what TAPRR learnt stays (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", CHECKS); bad = g_bad;
    ways_out(); printf("%s M2 every way out (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", CHECKS); bad = g_bad;
    every_key(); printf("%s M5 every key in every state (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", CHECKS); bad = g_bad;
    pad_lights_(); printf("%s M6 the pads' lights (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", CHECKS); bad = g_bad;
    tempo_(); printf("%s M7 the TEMPO sliders (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", CHECKS); bad = g_bad;
    late_(); printf("%s M8 the view gets no time (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", CHECKS); bad = g_bad;
    copies_(); printf("%s M9 what is copied (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", CHECKS); bad = g_bad;
    saving_(); printf("%s M4 SAVE SCORES, on a stick that came later (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", CHECKS); bad = g_bad;
    colours_(); printf("%s M11 the colours of the race's cars stay (%ld checks)\n", g_bad > bad ? "FAIL" : "PASS", CHECKS); bad = g_bad;
    for (int s = 0; s < 3; s++) { g_r = (uint32_t)s * 77 + 5; anything(sec / 3 + 1); }
    printf("%s M3 anything at any moment, %d s (%ld checks); most memory %zu bytes of %d\n", g_bad > bad ? "FAIL" : "PASS", sec, CHECKS, g_most, 1 << 20);
    CHECK(g_most <= 1 << 20, "too much memory");
    __atomic_store_n(&g_stop, 1, __ATOMIC_RELEASE); pthread_join(th, NULL);
    if (g_bad) { pthread_mutex_lock(&g_lk); for (unsigned i = g_nlog > 20 ? g_nlog - 20 : 0; i < g_nlog; i++) printf("    log: %s\n", g_log[i % 64]); }
    return g_bad != 0;
}
