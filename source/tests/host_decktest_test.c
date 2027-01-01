/* host_decktest_test.c -- ExtendRR: the deck test as a whole (src/mods/decktest), with a clock, an engine and two decks that are only
 * numbers. It runs once on the player: each answer must be the right one, and each made-up fault must be caught by its own rule alone.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/mods/decks/xd_int.h"
#include "../src/platform/decks.h"
#include "../src/platform/input.h"
#include "../src/platform/media.h"
#include "../src/mods/telemetry/tele_read.h"
#include "../src/mods/deckc/deckc.h"
#include "../src/mods/decktest/dt_songs.h"
#include <dirent.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int checks, fails;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; if (!ok_) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---- the player and the engine as numbers ---- */
struct cfg { char key[24], val[24]; };
static struct {
    long now; struct cfg c[12]; int mods, list, warning, gone, noscreen, rests, rest, leads;
    struct { int playing, tempo_on, sync, rate; int32_t ahead_ms, left_ms, mt; uint32_t id; } d[2];
    uint32_t gap_us, close; int free[2]; uint64_t tot[2], idle[2];
    int hook, busy, refuse, ran, ways;
    struct { int state, why; int32_t ahead_ms, pos_ms; long ready_at, load_ms; uint32_t worst, wait_ms, gen; int hungry; } x[2];
    uint32_t late, least; int mb, fx, color, lit, down[2], picks, loads;
    int plays3, gate, keep; char strip[80];      /* Deck 3: it plays; what t3_gate says then; what the test still needs of it. The strip over our own list */
    int hear, hear_state, cross0; char saved[12]; int saves;
    int helps, back, pushed, wants;              /* helps: songs.c can do something for the songs, else it is the DJ alone */
    struct dt_show_ *none; int up; char log[262144]; size_t nlog;
} W;
static int (*g_keys)(unsigned, unsigned, unsigned, const uint8_t *), (*g_first)(unsigned, unsigned, unsigned, const uint8_t *);
long xrr_now_ms(void) { return W.now; }
void xrr_log(const char *f, ...) { va_list a; va_start(a, f); if (W.nlog < sizeof W.log - 2000) { W.nlog += (size_t)vsnprintf(W.log + W.nlog, 1900, f, a); W.log[W.nlog++] = '\n'; W.log[W.nlog] = 0; } va_end(a); }
static char *cfg(const char *k, int make) { for (int i = 0; i < 12; i++) { if (!strcmp(W.c[i].key, k)) return W.c[i].val; if (!W.c[i].key[0]) { if (!make) return NULL; strcpy(W.c[i].key, k); return W.c[i].val; } } return NULL; }
int xrr_cfg(const char *k, char *o, size_t n) { char *v = cfg(k, 0); if (!v || !v[0]) return 0; snprintf(o, n, "%s", v); return 1; }
int xrr_cfg_on(const char *k, int d) { char *v = cfg(k, 0); return !strcmp(k, "mods") ? W.mods : v && v[0] ? strcmp(v, "off") != 0 : d; }
int xrr_cfg_set(const char *k, const char *v) { snprintf(cfg(k, 1), 24, "%s", v); return 0; }
int xrr_page_open(void) { return 0; }
int rrp_stock_message(void) { return W.warning; }
const char *rrp_stock_elsewhere(void) { return W.list ? "a browse list is up" : NULL; }
int xrr_onkey_install(void) { return 0; }
void xrr_onkey_subscribe(xrr_onkey_fn f) { g_keys = f; }
int xrr_onkey_claim(xrr_onkey_fn f) { g_first = f; return 0; }
void *xrr_dj(void) { return NULL; }
int rrp_peek(uint32_t a, void *o, size_t n) { (void)a; (void)o; (void)n; return -1; }
int xrr_beatfx_on(void) { return W.fx; }
int tele_known(void) { return 1; }
int tele_mix(struct tele_mix *o) { memset(o, 0, sizeof *o); o->knob[0][KN_COLOR] = 500; o->knob[1][KN_COLOR] = (uint16_t)(W.color ? 900 : 500); o->cfx[0] = W.lit; o->knob[0][KN_FADER] = W.down[0] ? 0 : 1000; o->knob[1][KN_FADER] = W.down[1] ? 0 : 1000; o->cross = 500; return 0; }
/* Deck 3 (tests/deck3.c has its own test) */
#include "../src/ask/deck3.h"
int t3_gate(int who) { CHECK(who == T3_DECKS, "it asks for itself"); if (!W.plays3 || W.gate == T3_GO) { W.keep = T3_ENGINE; W.plays3 = 0; return T3_GO; } return W.gate; }
void t3_keep(int who, int what) { (void)who; W.keep = what; }
const char *t3_says(void) { return "Deck 3: its song returns."; }
/* our own song list and its strip */
#include "../src/ask/warn.h"
int xrr_menu_list_open(void) { return W.list; }
int xrr_warn_say(const struct xrr_warn *w) { snprintf(W.strip, sizeof W.strip, "%s / %s", w->words, w->plain); return 1; }
void xrr_warn_done(const char *id) { (void)id; W.strip[0] = 0; }
int xrr_stock_rest(int on) { return W.rest = on; }
int xrr_stock_resting(void) { return W.rests ? W.rest : -1; }
int xrr_fullcheck_leads(void) { return W.leads; }
long xrr_thread_background_nth(int i) { (void)i; return 0; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_set_affinity(unsigned long m) { (void)m; return 0; }
int savelog_start(void) { W.saves++; return 0; }
/* the songs (src/mods/tests/songs.c has its own test) */
#include "../src/mods/tests/songs.h"
static int so_bad(int d) { return !W.d[d].playing ? 1 : (W.wants & SO_MASTER && !W.d[d].tempo_on) || (W.wants & SO_TEMPO && W.d[d].rate < 500 && W.d[d].rate > -500) ? 2 : 0; }
void so_hold(int who, int w) { (void)who; if (W.wants && !w && W.pushed) W.d[0].rate = W.d[1].rate = 0; W.wants = w; if (!w) W.pushed = 0; }
void so_least(int32_t ms) { (void)ms; }
int so_keeps(int d, int32_t ms) { (void)ms; return W.helps && W.d[d].playing; }
int so_need(int32_t ms)
{
    int ok = 1;
    for (int d = 0; d < 2; d++) if (!W.d[d].playing) { ok = 0; if (W.pushed && !W.d[d].left_ms) { W.d[d].left_ms = 300000; W.d[d].ahead_ms = 17100; W.d[d].playing = 1; } } else if (W.d[d].left_ms < ms) { ok = 0; if (W.helps) { W.d[d].left_ms = 300000; W.back++; } }
    return ok;
}
int so_push(void) { int did = 0; if (W.helps && W.wants) for (int d = 0; d < 2; d++) if (so_bad(d)) { did = W.pushed = W.d[d].playing = W.d[d].tempo_on = 1; if (W.wants & SO_TEMPO) W.d[d].rate = 600; if (W.d[d].left_ms < 1000) W.d[d].left_ms = 300000; W.d[d].ahead_ms = 17100; } return did; }
int so_left_s(int w) { (void)w; return 6 * (so_bad(0) + so_bad(1)); }
void xrr_tests_ended(int test, const char *f, ...) { char t[160]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); xrr_log("TEST_END %d %s", test, t); }
#include "../src/mods/tests/need.h"               /* the real words, from the real table */
int so_say(struct so_say *o, int w)
{
    struct nd_in in; memset(&in, 0, sizeof in); in.wants = w;
    for (int d = 0; d < 2; d++) in.d[d] = (struct nd_deck){ W.d[d].playing ? ND_PLAYS : ND_STANDS, !W.d[d].playing ? ND_FINE : w & SO_MASTER && !W.d[d].tempo_on ? ND_NO_MASTER : w & SO_TEMPO && W.d[d].rate < 500 && W.d[d].rate > -500 ? ND_NO_TEMPO : ND_FINE, ND_NOTHING, W.helps ? ND_CAN_ALL : 0 };
    return nd_say(o, &in);
}
const char *savelog_text(void) { return W.saved; }
int rrp_deck_path(int d, char *p, size_t n) { snprintf(p, n, "/s/%d", d); return 0; }
int rrp_file_stat(const char *p, struct rrp_fst *o) { (void)p; (void)o; return W.gone ? -1 : 0; }
int rrp_deck_rec(int d, uint32_t *s, int *k, uint32_t *id) { *s = 18; *k = 2; *id = W.d[d].id; return 0; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { (void)seen; o->total_ms = 1000000; o->elapsed_ms = 1000000 - W.d[d].left_ms; o->playing = W.d[d].playing; return 0; }
int rrp_deck_status(int d, struct rrp_status *o) { memset(o, 0, sizeof *o); o->rate_x100 = (int16_t)W.d[d].rate; o->sync = (uint8_t)W.d[d].sync; return 0; }
int rrp_deck_tempo(int d, struct rrp_tempo *o) { (void)d; *o = (struct rrp_tempo){ 12000, 12000, 6, 1 }; return 0; }
/* the engine */
int xd_mem_left_mb(void) { return W.mb; }
int xd_start(int n) { if (n && W.refuse) return W.refuse; W.hook = n; if (n) W.ran = 1; return XD_OK; }
void xd_busy(int who, int on) { W.busy = on ? W.busy | who : W.busy & ~who; }
int xd_ways(int w) { (void)w; W.ways++; return XD_OK; }
int xd_out(int x, int w) { (void)x; (void)w; W.ways++; return XD_OK; }
int xd_load_path(int x, const char *p) { (void)p; W.loads++; W.x[x].gen++; W.x[x].ahead_ms = 0; W.x[x].pos_ms = 0; W.x[x].state = W.x[x].why ? XD_FAILED : XD_LOADING; W.x[x].ready_at = W.now + W.x[x].load_ms; return XD_OK; }
int xd_eject(int x) { W.x[x].state = XD_EMPTY; return XD_OK; }
int xd_play(int x, int on) { if (on && W.x[x].state == XD_READY) W.x[x].state = XD_PLAYING; else if (!on && W.x[x].state == XD_PLAYING) W.x[x].state = XD_READY; return XD_OK; }
int xd_tempo(int x, int32_t v) { (void)x; (void)v; return XD_OK; }
int xd_master_tempo(int x, int v) { (void)x; (void)v; return XD_OK; }
int xd_volume(int x, float v) { (void)x; (void)v; return XD_OK; }
int xd_eq(int x, float a, float b, float c) { (void)x; (void)a; (void)b; (void)c; return XD_OK; }
int xd_get(int x, struct xd_info *o)
{
    memset(o, 0, sizeof *o);
    if (x >= W.hook) return -1;
    if (W.x[x].state == XD_LOADING && W.x[x].load_ms >= 0 && W.now >= W.x[x].ready_at) W.x[x].state = XD_READY;
    o->state = (uint8_t)W.x[x].state; o->why = (uint8_t)W.x[x].why; o->gen = W.x[x].gen; o->len = 200 * XD_RATE; o->pos = W.x[x].pos_ms / 10 * (XD_RATE / 100); o->ahead = (uint32_t)W.x[x].ahead_ms / 10 * (XD_RATE / 100);
    return 0;
}
void xd_load_info(int x, struct xd_load_info *o)
{
    int there = W.x[x].state >= XD_READY && W.x[x].state <= XD_ENDED;
    *o = (struct xd_load_info){ there ? 8000000 : 0, 900, W.x[x].worst, W.x[x].wait_ms, there ? (uint32_t)W.x[x].load_ms : 0, W.x[x].hungry, x ? "FLAC" : "MP3" };
}
static struct { uint32_t gap, close, late; } g_since;        /* faults since the last look */
void xd_look(struct xd_diag *o)
{
    int plays = 0; for (int x = 0; x < W.hook; x++) plays |= W.x[x].state == XD_PLAYING;
    memset(o, 0, sizeof *o);
    o->calls = W.hook ? 7 : 0; o->blocks = plays ? 7 : 0; o->late = plays ? g_since.late : 0; o->least = g_since.late ? 0 : W.least;
    o->gap_us = g_since.gap ? g_since.gap : W.gap_us; o->gaps[1] = g_since.close; o->tempo_least[0] = o->tempo_least[1] = UINT32_MAX;
    memset(&g_since, 0, sizeof g_since);
}
void xd_real_deck(int d, struct xd_real *o) { *o = (struct xd_real){ W.d[d].ahead_ms / 10 * (XD_RATE / 100), W.d[d].tempo_on ? W.d[d].mt : -1, 1, W.d[d].playing, 0, 0 }; }
void xd_power_tick(long now) { (void)now; }
void xd_power(struct xd_power *o) { memset(o, 0, sizeof *o); }
/* deck C */
int xrr_deckc_hear(int how, int kind, uint32_t id) { (void)kind; (void)id; W.hear = how; W.hear_state = how == XRR_DC_STOP ? XRR_DC_NONE : how == XRR_DC_PHONES ? XRR_DC_COMES : W.hear_state; return 0; }
void xrr_deckc_now(struct xrr_deckc_now *o) { memset(o, 0, sizeof *o); o->state = W.hear_state; o->waits = W.hear == XRR_DC_XFADER && W.cross0; o->percent = 63; }
/* songs from the library */
int dt_is_flac(const char *p) { return strstr(p, ".flac") != NULL; }
int dt_songs(struct dt_pick *o, int most, uint32_t bpm) { (void)bpm; int n = W.picks < most ? W.picks : most; for (int i = 0; i < n; i++) { memset(&o[i], 0, sizeof o[i]); o[i].kind = 2 + (i & 1); o[i].id = 100u + (unsigned)i; snprintf(o[i].path, sizeof o[i].path, "/s/%d%s", i, i & 2 ? ".flac" : ".mp3"); } return n; }
const struct dt_pick *dt_song_turn(const struct dt_pick *p, int n, int turn) { return &p[turn % n]; }

static int t_open(const char *p, int f)          /* /proc/stat; nothing else of /proc is there */
{
    char b[300]; int fd[2];
    if (strncmp(p, "/proc", 5)) return (open)(p, f);
    if (strcmp(p, "/proc/stat")) return -1;
    snprintf(b, sizeof b, "cpu 0\ncpu0 %llu 0 0 %llu 0 0 0 0\ncpu1 %llu 0 0 %llu 0 0 0 0\n", (unsigned long long)(W.tot[0] - W.idle[0]), (unsigned long long)W.idle[0], (unsigned long long)(W.tot[1] - W.idle[1]), (unsigned long long)W.idle[1]);
    if (pipe(fd)) return -1;
    if (write(fd[1], b, strlen(b)) < 0) { }
    close(fd[1]);
    return fd[0];
}
#define open(p, f) t_open(p, f)
#define opendir(p) NULL
#define pthread_create(a, b, c, d) ((void)(a), (void)(c), (void)(d), 0)            /* the test calls dt_measure_look itself */
#include "../src/mods/decktest/dt_rules.c"
#include "../src/mods/decktest/dt_plan.c"
#include "../src/mods/decktest/dt_steps.c"
#undef UP
#undef DOWN
#include "../src/mods/decktest/dt_controls.c"
#include "../src/mods/decktest/dt_measure.c"
#undef there
#include "../src/mods/decktest/dt_player.c"
#include "../src/mods/decktest/dt_log.c"
#undef SHOW_MS
#include "../src/mods/decktest/dt_after.c"
#undef SLOW_MS
#include "../src/mods/decktest/decktest.c"
static struct dt_show g_seen;
int dt_show(const struct dt_show *s) { W.up = s && !W.noscreen; if (s) g_seen = *s; return W.up; }

/* ---- time goes by ---- */
static void (*g_fault)(void); static int g_in_what, g_in_decks;            /* called every 10 ms while that part plays */
static void go(long ms)
{
    for (long end = W.now + ms; W.now < end;) {
        W.now += 10;
        for (int c = 0; c < 2; c++) { W.tot[c] += 10; if ((long)(W.tot[c] / 10 % 100) < W.free[c]) W.idle[c] += 10; }
        for (int d = 0; d < 2; d++) if (W.d[d].playing && W.d[d].left_ms > 0) { W.d[d].left_ms -= 10; if (W.d[d].ahead_ms > W.d[d].left_ms) W.d[d].ahead_ms = W.d[d].left_ms; if (!W.d[d].left_ms) W.d[d].playing = 0; }
        for (int x = 0; x < 2; x++) { if (W.x[x].state >= XD_READY && W.x[x].ahead_ms < 6800) W.x[x].ahead_ms += 100; if (W.x[x].state == XD_PLAYING && (W.x[x].pos_ms += 10) >= 200000) W.x[x].state = XD_ENDED; }
        if (g_fault && dt_t.stage == DS_PLAY && dt_t.plan.p[dt_t.plan.at].what == g_in_what && dt_t.plan.p[dt_t.plan.at].decks == g_in_decks) g_fault();
        dt_measure_look(W.now);
        if (W.now % 250 == 0) decktest_poll();
    }
}
static void world(const char *what)
{
    if (dt_t.stage) { strcpy(cfg("decktest", 1), "off"); decktest_poll(); W.now += 250; decktest_poll(); dt_after_stop("bench"); }
    struct cfg keep[12]; memcpy(keep, W.c, sizeof keep); int ways = W.ways;
    memset(&W, 0, sizeof W); W.ways = ways; (void)keep;
    W.now = 1000000; W.mods = 1; W.gap_us = 1650; W.least = 83; W.free[0] = 40; W.free[1] = 50; W.mb = 203; W.rests = 1; W.picks = 6; strcpy(W.saved, "SAVED");
    for (int d = 0; d < 2; d++) { W.d[d].playing = W.d[d].tempo_on = 1; W.d[d].rate = 600; W.d[d].ahead_ms = 17100; W.d[d].left_ms = 900000; W.d[d].mt = 1736; W.d[d].id = 11u + (unsigned)d; }
    for (int x = 0; x < 2; x++) { W.x[x].load_ms = 1200; W.x[x].worst = 55; W.x[x].state = XD_EMPTY; }
    memset(&dt_t, 0, sizeof dt_t); strcpy(g_did, "off"); g_mine = g_key = 0; g_saving = 0; g_fault = NULL; memset(&g_seen, 0, sizeof g_seen);
    strcpy(cfg("view", 1), "player"); strcpy(cfg("vj_picture", 1), "ring"); strcpy(cfg("stock_covered", 1), "keep drawing");
    strcpy(cfg("decktest", 1), what);
}
static int key(unsigned id) { g_first(id, 0, RRP_OP_DOWN, NULL); int a = g_keys(id, 0, RRP_OP_DOWN, NULL); g_first(id, 0, RRP_OP_UP, NULL); g_keys(id, 0, RRP_OP_UP, NULL); return a; }
static int turn(int by) { uint8_t k[24] = { 0 }; memcpy(k + 12, &by, 4); g_first(RRP_KEY_KNOB, 0, RRP_OP_TURN, k); return g_keys(RRP_KEY_KNOB, 0, RRP_OP_TURN, k); }
static void test(const char *what) { world(what); go(4000); key(RRP_KEY_KNOB); go(500); }
static int said(const char *t) { return strstr(W.log, t) != NULL; }
/* a DJ who does what is asked for */
static void dj(void)
{
    static uint32_t next = 50;
    if (dt_t.stage != DS_PLAY && dt_t.stage != DS_LOAD) { W.fx = W.color = W.lit = 0; W.list = 0; return; }
    int c = dt_t.plan.p[dt_t.plan.at].what; long in = W.now - P.played;
    if (dt_t.stage != DS_PLAY) return;
    if (c == DT_FX) { W.fx = in > 3000; W.lit = in > 4000; W.color = in > 5000; }
    if (c == DT_LIST) {
        W.list = in > 2000 && in < 8000;
        if (W.list) turn(1);
        if (in == 9000) { W.d[1].playing = 0; W.d[1].id = next++; W.d[1].left_ms = 300000; W.d[1].ahead_ms = 100; }
        if (in > 9000 && W.d[1].ahead_ms < 17000) W.d[1].ahead_ms += 100;
        if (in == 11000) W.d[1].playing = 1;
    }
}
static long whole(void) { long t = W.now; while (dt_t.stage >= DS_WAIT && dt_t.stage <= DS_PLAY && W.now - t < 3000000) { dj(); go(10); } return W.now - t; }
/* the time that is left, at every look (while a hand is asked for, the box says how long it waits instead): it never rises, and is never far from what it really took. The DJ of this test is 25 s faster
 * at each of the two song lists than people were (31 to 46 s on the player) */
static void clock_test(const char *what, int leads)
{
    static struct { long at; int left; } c[4000]; int n = 0, up = 0; long end, off = 0, at = 0, total;
    world(what); W.leads = leads; go(4000); key(RRP_KEY_KNOB); go(500);
    for (long t = W.now; dt_t.stage >= DS_WAIT && dt_t.stage <= DS_PLAY && W.now - t < 1500000; ) { dj(); go(10); if (W.now % 250 == 0 && n < 4000 && !(g_seen.state == DT_GUIDE && g_seen.steps)) { c[n].at = W.now; c[n++].left = g_seen.left_s; } }
    end = W.now; total = (end - c[0].at) / 1000;
    for (int i = 0; i < n - 1; i++) { long d = labs((end - c[i].at) / 1000 - c[i].left); if (d > off) { off = d; at = (end - c[i].at) / 1000; } if (i) up += c[i].left > c[i - 1].left; }
    CHECK(n > 100 && !up && off <= total / 8 + (leads ? 3 : 53), "the time left, %s: %d looks, first %d s, it took %ld s, most off by %ld s when %ld s were left, it rose %d times", leads ? "for Full check" : "alone", n, c[0].left, total, off, at, up);
    CHECK(!leads || labs(xrr_decktest_takes() - c[0].left) <= 6, "what it says it will take: %d s, its first clock %d s", xrr_decktest_takes(), c[0].left);
}
static int word(int decks) { return dt_result(&dt_t.plan, decks, NULL); }
static const struct dt_part *the(int decks, int what) { return dt_find(&dt_t.plan, decks, what); }
static int given_back(void) { char v[24]; return !W.hook && !W.busy && xrr_cfg("view", v, 24) && !strcmp(v, "player") && xrr_cfg("vj_picture", v, 24) && !strcmp(v, "ring") && !W.rest && !strcmp(cfg("decktest", 0), "off"); }

/* ---- one fault at a time, in the part with 3 decks and the resting stock screen ---- */
static int f_n; static int32_t f_i;
static void f_gap(void) { if (!f_n++) g_since.gap = 3300; }
static void f_near(void) { if (!f_n++) { g_since.gap = 2600; g_since.close = 1; } }
static void f_near2(void) { if (f_n == 0 || f_n == 600) { g_since.gap = 2600; g_since.close = 1; } f_n++; }
static void f_real1(void) { if (W.d[0].ahead_ms > 3000) W.d[0].ahead_ms -= 15; }
static void f_real2(void) { if (W.d[1].ahead_ms > 6000) W.d[1].ahead_ms -= 15; }
static void f_mt1(void) { W.d[0].mt = 300; }
static void f_mt2(void) { W.d[1].mt = 60; }
static void f_late(void) { if (f_n++ < 30) g_since.late = 1; }
static void f_extra(void) { W.x[0].ahead_ms = f_n++ < 200 ? W.x[0].ahead_ms : W.x[0].ahead_ms > 2000 ? W.x[0].ahead_ms - 130 : 1900; }          /* the decoder adds 100 */
static void f_ring(void) { W.least = 9; }
static void f_core0(void) { W.free[0] = 0; }
static void f_core1(void) { W.free[1] = W.now / 1000 % 3 ? 50 : 2; }
static void f_mem(void) { W.mb = 60; }
static void f_end(void) { if (!f_n++) W.d[0].left_ms = 21500; }          /* test9: deck 1's song comes to its end while the part runs; 18 s later 3.5 s are left and decoded */
static void f_end_soon(void) { if (!f_n++) W.d[0].left_ms = 3000; }
static void f_seek(void) { if (!f_n++) W.d[0].ahead_ms = 300; else if (W.d[0].ahead_ms < 17100) W.d[0].ahead_ms += 100; }
static void fault(const char *what, void (*f)(void), int want, int rule)
{
    char t[96];
    test("quick"); g_in_what = DT_REST; g_in_decks = 3; f_n = 0; f_i = 0; g_fault = f;
    while (!the(3, DT_REST) && dt_t.stage) { dj(); go(10); }
    const struct dt_part *p = the(3, DT_REST);
    if (!p) { CHECK(0, "%s: the part never ended", what); return; }
    CHECK(p->a.word == want && p->a.rule == rule, "%s: %s by rule %d instead of %s by %d", what, DT_WORD[p->a.word], p->a.rule, DT_WORD[want], rule);
    for (int r = 0; r < DT_RULES; r++) if (r != rule && !(rule == DT_R_GAP && r == DT_R_CLOSE) && !(rule == DT_R_CLOSE && r == DT_R_GAP)) { int w = dt_word_of(r, p->v[r]); dt_number(t, sizeof t, r, p->v[r]); CHECK(w == DT_YES || w == DT_NONE, "%s: rule %d fired too: %s", what, r, t); }
    g_fault = NULL; W.free[0] = 40; W.free[1] = 50; W.least = 83; W.mb = 203; W.d[0].mt = W.d[1].mt = 1736; W.d[0].ahead_ms = W.d[1].ahead_ms = 17100; W.d[0].left_ms = W.d[1].left_ms = 900000; W.d[0].playing = 1;
    whole();
    CHECK(word(4) == DT_YES, "%s with 3 decks: 4 decks went on and got %s", what, DT_WORD[word(4)]);
    CHECK(given_back(), "%s: all given back", what);
}

int main(void)
{
    char v[24];
    decktest_init();
    /* the question */
    world("quick"); W.d[1].playing = 0; go(1000);
    CHECK(W.up && g_seen.state == DT_ASK && g_seen.real[0] == DT_READY && g_seen.real[1] == DT_SILENT && !W.ran && !strcmp(g_seen.side[1], "stopped") && !strcmp(g_seen.head, "Press PLAY on deck 2"), "it asks, says that deck 2 is stopped, and the one thing to do: %s, %s", g_seen.side[1], g_seen.head);
    key(RRP_KEY_KNOB); go(1000); CHECK(!W.ran, "PUSH does nothing before both play");
    W.d[1].playing = 1; W.d[0].tempo_on = 0; go(500); key(RRP_KEY_KNOB); go(500); CHECK(!W.ran && strstr(g_seen.side[0], "MASTER TEMPO"), "nor without Master Tempo: %s", g_seen.side[0]);
    W.d[0].tempo_on = 1; W.d[0].rate = 120; go(500); CHECK(g_seen.real[0] == DT_SLOW && strstr(g_seen.side[0], "+1.2 %, it has to be +6 %") && !strcmp(g_seen.head, "Move the TEMPO slider of deck 1 to +6 %"), "the tempo: %s, %s", g_seen.side[0], g_seen.head);
    W.d[0].rate = -600; W.d[1].left_ms = 40000; go(500); CHECK(g_seen.real[0] == DT_READY && g_seen.real[1] == DT_SHORT && strstr(g_seen.side[1], "0:3"), "deck 2 has too little left: %s", g_seen.side[1]);
    W.d[1].left_ms = 900000; go(500); CHECK(!W.ran && g_seen.real[1] == DT_READY, "both ready: it waits for PUSH"); 
    W.list = 1; go(500); CHECK(!W.up && !key(RRP_KEY_KNOB) && !key(RRP_KEY_BACK), "a list of the player's: no box, PUSH and BACK are the player's"); W.list = 0; go(500);
    key(RRP_KEY_KNOB); go(500); CHECK(W.ran && W.busy == XD_BY_TEST && said("DECKTEST QUICK: starts, 12 parts") && said("rule 1, longest time between two blocks: YES up to 2.40 ms, NO from 2.90 ms"), "PUSH: it runs, the limits are in the log first");
    CHECK(xrr_cfg("view", v, 24) && !strcmp(v, "cdj view") && !W.rest, "CDJ View is up, the stock screen draws");
    go(4000); CHECK(g_seen.state == DT_RUN && g_seen.left_s > 200 && g_seen.left_s < 330 && g_seen.part == 1 && g_seen.parts == 12, "the line: part %d of %d, %d s", g_seen.part, g_seen.parts, g_seen.left_s);
    key(RRP_KEY_KNOB); go(1000); CHECK(g_seen.big && strstr(g_seen.num[0][0], "1.65 ms") && !strcmp(g_seen.num[1][0], "17.1 s") && !strcmp(g_seen.num[6][0], "40 %"), "PUSH: the box with the numbers: %s, %s, %s", g_seen.num[0][0], g_seen.num[1][0], g_seen.num[6][0]);
    long ms = whole(); CHECK(ms > 200000 && ms < 420000, "QUICK took %ld s", ms / 1000);
    for (int n = 2; n <= 4; n++) CHECK(word(n) == DT_YES, "nothing wrong with %d decks: %s", n, DT_WORD[word(n)]);
    CHECK(the(2, DT_DRAW)->a.word == DT_YES && the(4, DT_LIST)->a.word == DT_YES && the(3, DT_FX)->a.word == DT_YES && the(4, DT_VJ)->a.word == DT_YES && dt_t.plan.n == 12, "every part has its answer, including VJ View with 4 decks");
    CHECK(given_back(), "the engine is out, the DJ's own screens and settings are back");
    CHECK(said("FLAC USB") && said("MP3 USB1") && said("DECKTEST_PART 3 DECKS, VJ VIEW, HEAVIEST: YES. all limits kept") && said("4 DECKS, VJ VIEW"), "both formats were used, the cases are in the log by their names");
    /* the controls, then the result on one screen */
    go(1000); CHECK(dt_t.stage == DS_CONTROLS && g_seen.state == DT_GUIDE && strstr(g_seen.head, "THRU"), "then the controls: %s. %s", g_seen.head, g_seen.text);
    uint8_t k[24] = { 0 }; int at = 1023; memcpy(k + 12, &at, 4);
    key(RRP_KEY_KNOB); go(500); at = 0; memcpy(k + 12, &at, 4); CHECK(!g_first(RRP_KEY_CROSSFADER, 0, RRP_OP_ANALOG, k), "the cross fader is not kept from the player"); at = 1023; memcpy(k + 12, &at, 4); g_first(RRP_KEY_CROSSFADER, 0, RRP_OP_ANALOG, k);
    go(500); CHECK(!strcmp(g_seen.count, "1023"), "its value live: %s", g_seen.count); go(3500);
    for (int i = 0; i < 5; i++) { key(RRP_KEY_BACK); go(500); }
    go(2000); CHECK(dt_t.stage == DS_DONE && g_seen.state == DT_RESULT && g_seen.extra[0].word == DT_YES && g_seen.extra[1].word == DT_YES && said("CROSSFADER (0x6016): 0 to 1023, steady"), "BACK leaves out one move at a time, then the result: stage %d", dt_t.stage);
    CHECK(W.saves == 1 && !strcmp(g_seen.line[DT_LINES - 1], "SAVED TO USB"), "the log went to the stick by itself: %s", g_seen.line[DT_LINES - 1]);
    CHECK(strstr(g_seen.line[0], "Stock screen paused: processor 1 has 40 % free, not 40 %") && strstr(g_seen.line[1], "CROSSFADER: 0 to 1023, steady"), "its lines: %s / %s", g_seen.line[0], g_seen.line[1]);
    CHECK(g_seen.cell[DT_LIST][0] == -1 && g_seen.cell[DT_LIST][2] == DT_YES && !strcmp(g_seen.num[0][1], "1.65 ms") && !strcmp(g_seen.num[3][2], "1736 "), "the table: %s, %s", g_seen.num[0][1], g_seen.num[3][2]);
    CHECK(g_seen.choices == 4 && !strcmp(g_seen.choice[1], "3 DECKS, 20 MINUTES") && !strcmp(g_seen.choice[3], "HEAR DECK 3"), "the choices: %d", g_seen.choices);
    /* HEAR DECK 3: only by choice, first the headphones */
    CHECK(turn(1) && turn(1) && turn(1), "the knob is ours on the result"); go(250); key(RRP_KEY_KNOB); go(500); CHECK(g_seen.state == DT_HEAR && !W.hear, "HEAR DECK 3 asks first");
    key(RRP_KEY_KNOB); go(500); CHECK(W.hear == XRR_DC_PHONES, "PUSH: the headphones"); key(RRP_KEY_KNOB); go(500); CHECK(W.hear == XRR_DC_PHONES && dt_t.stage == DS_HEAR, "before it plays there is no next step");
    W.hear_state = XRR_DC_PLAYS; go(500); key(RRP_KEY_KNOB); go(500); CHECK(W.hear == XRR_DC_PHONES && strstr(g_seen.todo[0], "speakers?"), "PUSH: it asks again: %s", g_seen.todo[0]); key(RRP_KEY_KNOB); go(500); CHECK(W.hear == XRR_DC_XFADER, "a second PUSH: the crossfader"); W.cross0 = 1; go(500); CHECK(strstr(g_seen.todo[1], "CROSSFADER all the way LEFT"), "it says what to do first: %s", g_seen.todo[1]); W.cross0 = 0; go(500); CHECK(strstr(g_seen.todo[1], "63 %"), "and how much is heard: %s", g_seen.todo[1]);
    key(RRP_KEY_BACK); go(500); CHECK(W.hear == XRR_DC_STOP && dt_t.stage == DS_DONE, "BACK: it stops, the result again"); CHECK(key(RRP_KEY_BACK), "BACK is ours"); go(2000); CHECK(!W.up && dt_t.stage == DS_IDLE && !key(RRP_KEY_BACK) && W.saves == 2, "and closes it; the log goes to the stick all the same: %d", W.saves);

    /* LONG: only what passed */
    int pass[2] = { dt_t.passed[0], dt_t.passed[1] };
    test("long"); CHECK(!dt_t.is_long && dt_t.stage >= DS_WAIT, "LONG without a QUICK that passed is QUICK");
    world("off"); go(1000); W.saves = 0; memcpy(dt_t.passed, pass, sizeof pass); strcpy(cfg("decktest", 1), "long"); go(1000); key(RRP_KEY_KNOB); go(500);
    CHECK(dt_t.is_long && dt_t.plan.n == 1 && dt_t.plan.p[0].decks == 4, "after it: LONG with 4 decks");
    for (int m = 0; m < 24 && dt_t.stage != DS_DONE; m++) { go(60000); if (m == 5) { W.d[0].id = 70; W.d[0].left_ms = 900000; for (W.d[0].ahead_ms = 100; W.d[0].ahead_ms < 17100; W.d[0].ahead_ms += 1000) go(250); } if (W.d[1].left_ms < 100000) W.d[1].left_ms = 900000; }
    CHECK(word(4) == DT_YES && said("DECKTEST_RESULT 4 DECKS, LONG: YES") && said("minute 19") && W.loads > 8, "20 minutes with a song loaded: %s", DT_WORD[word(4)]);
    go(2000); CHECK(W.saves == 1 && given_back(), "saved %d, given back %d (engine %d, busy %d, view %s, picture %s, rest %d, row %s)", W.saves, given_back(), W.hook, W.busy, cfg("view", 0), cfg("vj_picture", 0), W.rest, cfg("decktest", 0));
    world("off"); go(500); memcpy(dt_t.passed, pass, sizeof pass); strcpy(cfg("decktest", 1), "long"); go(1000); key(RRP_KEY_KNOB); go(700000); key(RRP_KEY_BACK); go(3000);
    CHECK(word(4) == DT_OPEN && g_seen.extra[1].word == DT_OPEN && strstr(g_seen.extra[1].why, "stopped: with BACK"), "LONG stopped after 11 minutes says nothing: %s", g_seen.extra[1].why);

    clock_test("quick", 0); clock_test("4 decks", 1);
    /* one fault at a time */
    fault("nothing", NULL, DT_YES, DT_RULES);
    fault("a gap of 3.3 ms", f_gap, DT_NO, DT_R_GAP); CHECK(said("3.30 ms between two blocks with 3 decks: the extra decks were sent away"), "sent away");
    fault("one block after 2.6 ms", f_near, DT_JUST, DT_R_GAP);
    fault("two blocks after 2.6 ms", f_near2, DT_NO, DT_R_CLOSE);
    fault("deck 1 runs dry", f_real1, DT_NO, DT_R_REAL1);
    fault("deck 2 down to 6 s", f_real2, DT_JUST, DT_R_REAL2);
    fault("Master Tempo 1 at 300 frames", f_mt1, DT_JUST, DT_R_TEMPO1);
    fault("Master Tempo 2 at 60 frames", f_mt2, DT_NO, DT_R_TEMPO2);
    fault("30 late blocks of deck 3", f_late, DT_NO, DT_R_LATE);
    fault("deck 3 with 1.9 s decoded", f_extra, DT_JUST, DT_R_EXTRA3);
    fault("deck 3 with 9 blocks ready", f_ring, DT_JUST, DT_R_RING);
    fault("processor 1 full", f_core0, DT_NO, DT_R_CPU0);
    fault("processor 2 nearly full every third second", f_core1, DT_JUST, DT_R_CPU1);
    fault("60 MB free", f_mem, DT_JUST, DT_R_MEMORY);
    fault("the song of deck 1 comes to its end (test9)", f_end, DT_YES, DT_RULES);
    fault("SEARCH on deck 1", f_seek, DT_YES, DT_RULES);
    /* the stick: from the load on */
    test("quick"); W.x[0].worst = 1500; whole(); CHECK(the(3, DT_DRAW)->a.word == DT_JUST && the(3, DT_DRAW)->a.rule == DT_R_STICK, "64 KB in 1.5 s");
    test("quick"); W.x[0].load_ms = 12000; whole(); CHECK(the(3, DT_DRAW)->a.word == DT_JUST && the(3, DT_DRAW)->a.rule == DT_R_READY, "ready after 12 s");
    test("quick"); W.x[0].load_ms = 14000; W.x[0].wait_ms = 12000; whole(); CHECK(the(3, DT_DRAW)->a.word == DT_JUST && the(3, DT_DRAW)->a.rule == DT_R_TURN, "it waited 12 s for its turn at the stick: rule %d", the(3, DT_DRAW)->a.rule);
    test("quick"); W.x[0].load_ms = -1; whole(); CHECK(the(3, DT_DRAW)->a.word == DT_NO && the(3, DT_DRAW)->a.rule == DT_R_READY && word(4) == DT_NO, "never ready: NO");
    test("quick"); W.x[0].load_ms = -1; W.x[0].wait_ms = 29000; whole(); CHECK(the(3, DT_DRAW)->a.word == DT_OPEN && strstr(the(3, DT_DRAW)->why, "the stick was busy ("), "never a turn at the stick: NOT KNOWN, %s", the(3, DT_DRAW)->why);
    test("quick"); W.x[1].why = XD_W_FORMAT; whole(); CHECK(word(3) == DT_YES && word(4) == DT_OPEN && strstr(the(4, DT_DRAW)->why, "MP3, AAC, FLAC"), "a song it cannot read: %s", the(4, DT_DRAW)->why);
    test("quick"); W.x[1].why = XD_W_MEMORY; whole(); CHECK(word(3) == DT_YES && word(4) == DT_NO && the(4, DT_DRAW)->a.rule == DT_R_MEMORY, "no memory for deck 4");

    /* conditions: once more, then not known */
    test("quick"); g_in_what = DT_REST; g_in_decks = 3; f_n = 0; g_fault = f_end_soon; while (!the(2, DT_REST)) go(10); while (!said("this part again, because deck 1 stopped") && W.now < 1200000) go(10);
    go(5000); CHECK(g_seen.state == DT_GUIDE && !strcmp(g_seen.head, "Press PLAY on deck 1") && !strcmp(g_seen.text, "Deck 1: stopped"), "the song ended: it waits and says what it needs: %s, %s", g_seen.head, g_seen.text);
    W.d[0].left_ms = 20000; W.d[0].playing = 1; go(2000); CHECK(!strcmp(g_seen.head, "Load a longer song on deck 1") && strstr(g_seen.text, " left"), "too little left: %s, %s", g_seen.head, g_seen.text);
    W.d[0].left_ms = 900000; W.d[0].id = 99; W.d[0].ahead_ms = 17100; whole(); CHECK(the(3, DT_REST)->a.word == DT_YES, "a song that ends is no fault: %s", DT_WORD[the(3, DT_REST)->a.word]);
    test("quick"); for (int i = 0; i < 2; i++) { while (dt_t.stage != DS_PLAY) go(10); go(2000); g_first(RRP_KEY_CUE, 1, RRP_OP_DOWN, NULL); go(500); } CHECK(the(2, DT_DRAW) && the(2, DT_DRAW)->a.word == DT_OPEN && strstr(the(2, DT_DRAW)->why, "button of a deck"), "a key, twice: NOT KNOWN");
    test("quick"); while (dt_t.stage != DS_PLAY) go(10); go(1000); W.d[1].rate = 0; go(1000); CHECK(said("again, because the tempo of deck 2 was changed"), "the tempo went back to 0"); go(1000); CHECK(strstr(g_seen.text, "+6 %") && !strcmp(g_seen.note, "Once more: the tempo of deck 2 was changed"), "and it says so: %s, %s", g_seen.text, g_seen.note);
    test("quick"); while (dt_t.stage != DS_PLAY) go(10); go(1000); W.d[0].sync = 1; W.d[0].rate = 320; go(1500); CHECK(said("DECKTEST deck 1: tempo 320/100 %, SYNC on") && !strcmp(g_seen.note, "Once more: SYNC changed the tempo of deck 1"), "SYNC moved it, nobody's hand: %s", g_seen.note);
    test("quick"); while (dt_t.stage != DS_PLAY) go(10); go(1000); W.list = 1; go(500); CHECK(said("again, because a list was open") && !W.up, "a list in the middle"); W.list = 0;
    test("quick"); { long t = W.now; while (dt_t.stage >= DS_WAIT && dt_t.stage <= DS_PLAY && W.now - t < 1500000) go(10); }          /* nobody turns an effect on */
    go(3000); { char t[40]; int left; for (int i = 0; i < DT_CONTROLS; i++) { key(RRP_KEY_BACK); go(500); } go(3000); CHECK(g_seen.state == DT_RESULT && dt_fair(&g_seen, 0, t, sizeof t, &left) == 3 && !strcmp(t, "3 of 5 parts passed") && left == -2 && g_seen.cell[DT_FX][1] == DT_LEFT, "what passed is said to have passed: %s", t); }
    CHECK(word(3) == DT_OPEN && !strcmp(the(3, DT_FX)->why, "no Beat FX was on") && !strcmp(the(4, DT_LIST)->why, "the song list was not scrolled") && the(3, DT_VJ)->a.word == DT_YES, "what was asked was not done: %s, %s", the(3, DT_FX)->why, the(4, DT_LIST)->why);

    /* a build whose CDJ View does not come up: that case was not measured, so nobody knows */
    test("quick"); { long t = W.now; while (dt_t.stage >= DS_WAIT && dt_t.stage <= DS_PLAY && W.now - t < 1500000) { strcpy(cfg("view", 1), "player"); dj(); go(10); } }
    CHECK(word(3) == DT_OPEN && word(4) == DT_OPEN && the(3, DT_DRAW) && !strcmp(the(3, DT_DRAW)->why, "CDJ View was not up") && !strcmp(the(3, DT_VJ)->why, "VJ View was not up"), "no CDJ View: 3 decks %s, %s", DT_WORD[word(3)], the(3, DT_DRAW) ? the(3, DT_DRAW)->why : "never ran");

    /* it looks after the songs itself */
    world("quick"); W.helps = 1; for (int d = 0; d < 2; d++) W.d[d].playing = W.d[d].tempo_on = W.d[d].rate = 0; go(5000); CHECK(!W.ran && !W.pushed && !strcmp(g_seen.push, "start both") && !strcmp(g_seen.head, "PUSH starts both songs") && strstr(g_seen.need, "Both decks are stopped."), "no song plays: the box says what PUSH does, and nothing starts by itself");
    key(RRP_KEY_KNOB); go(1000); CHECK(W.ran && W.d[0].playing && W.d[1].rate == 600, "one PUSH: the songs play, and it begins"); g_in_what = DT_REST; g_in_decks = 3; f_n = 0; g_fault = f_end_soon; whole(); g_fault = NULL;
    CHECK(said("this part again, because deck 1 stopped") && word(4) == DT_YES, "a song ends in the middle all the same: the next one is started, that part once more, %s", DT_WORD[word(4)]);
    world("off"); test("quick"); W.helps = 1; W.d[0].left_ms = 100000; W.d[1].left_ms = 130000; whole(); CHECK(word(4) == DT_YES && W.back >= 2 && !said("this part again"), "two songs that would have ended: kept going between the parts, %d times", W.back);
    test("quick"); W.helps = 1; for (int i = 0; i < 4; i++) { while (dt_t.stage != DS_PLAY) go(10); go(2000); g_first(RRP_KEY_PLAY, 0, RRP_OP_DOWN, NULL); W.d[0].playing = 0; go(9000); CHECK(!W.d[0].playing && g_seen.state == DT_GUIDE && g_seen.need[0], "a deck is stopped by hand: it waits and says so"); CHECK(key(RRP_KEY_KNOB), "PUSH is ours"); go(1000); }
    whole(); CHECK(word(4) == DT_YES, "four times stopped, four times PUSH: the test has its answer, %s", DT_WORD[word(4)]); go(1000); CHECK(!W.d[0].rate, "the songs are let go");

    /* DECK 3 plays: nothing is touched before the DJ has said yes (item 1) */
    world("quick"); W.plays3 = 1; W.gate = T3_WAIT; go(6000); CHECK(!W.ran && W.up && g_seen.state == DT_ASK, "Deck 3 plays: the test asks as ever, nothing is stopped"); key(RRP_KEY_KNOB); go(5000);
    CHECK(!W.ran && !W.busy && !W.up && W.plays3 && dt_t.stage == DS_ASK, "PUSH: now it is asked about Deck 3, and it still plays"); W.gate = T3_NOT; go(500); CHECK(!W.ran && W.plays3 && !dt_t.stage && given_back() && said("DECKTEST not started: not now, Deck 3 plays"), "not now: nothing was done");
    world("quick"); W.plays3 = 1; W.gate = T3_WAIT; go(4000); key(RRP_KEY_KNOB); go(2000); W.gate = T3_GO; go(1000); CHECK(W.ran && W.keep == T3_ENGINE, "yes: it begins without another PUSH"); whole(); go(1000); CHECK(dt_t.stage == DS_CONTROLS && W.keep == T3_QUIET, "the parts are over: no song comes back while the cross fader is moved for the controls"); for (int i = 0; i < DT_CONTROLS; i++) { key(RRP_KEY_BACK); go(500); } go(3000); CHECK(dt_t.stage == DS_DONE && W.keep == T3_NONE && !strcmp(g_seen.deck3, "Deck 3: its song returns."), "with the result it is given back, and the page says so: %s", g_seen.deck3); key(RRP_KEY_KNOB); go(500); CHECK(!W.up && !dt_t.stage, "PUSH closes the result as BACK does");
    world("4 decks"); W.leads = 1; W.plays3 = 1; W.gate = T3_WAIT; go(9000); CHECK(!W.ran, "for Full check it never begins over a Deck 3 that plays either");

    /* the hands (item 3): one thing at a time, and it stays until it is done */
    test("quick"); while (dt_t.stage != DS_IDLE && !(dt_t.stage == DS_PLAY && dt_t.plan.p[dt_t.plan.at].what == DT_FX)) { dj(); go(10); }
    W.fx = W.lit = W.color = 0; go(500); CHECK(g_seen.state == DT_GUIDE && !strcmp(g_seen.head, "Switch a BEAT FX on") && g_seen.steps == 4 && !g_seen.step && g_seen.waits && g_seen.left_s > 70, "the effects, 1: %s (%s), it waits %d s", g_seen.head, g_seen.text, g_seen.left_s);
    go(60000); W.fx = 1; go(500); CHECK(!strcmp(g_seen.head, "Press a COLOR FX button") && g_seen.ticks == 1 && g_seen.left_s > 70, "2 after a minute, and it has its own time again: %s, %d s", g_seen.head, g_seen.left_s);
    go(60000); W.lit = 3; go(500); CHECK(!strcmp(g_seen.head, "Turn a COLOR knob") && g_seen.ticks == 3, "3: %s", g_seen.head); W.color = 1; go(500); CHECK(!strcmp(g_seen.head, "Leave both effects on") && strstr(g_seen.count, " s") && !g_seen.waits, "4 counts: %s %s", g_seen.head, g_seen.count);
    go(15000); CHECK(g_seen.good && !strcmp(g_seen.head, "Done"), "and there is a tick to see: %s", g_seen.head); go(3000); CHECK(the(3, DT_FX) && the(3, DT_FX)->a.word == DT_YES, "2 minutes for it are fine, it is not NOT KNOWN");
    while (dt_t.stage != DS_PLAY || dt_t.plan.p[dt_t.plan.at].what != DT_LIST) go(10);
    W.fx = W.lit = W.color = 0; W.d[1].playing = W.d[0].playing = 1; go(500); CHECK(!strcmp(g_seen.head, "Open the song list") && g_seen.steps == 5, "the list, 1: %s", g_seen.head);
    W.list = 1; go(500); CHECK(W.up && g_seen.thin && !strcmp(g_seen.head, "Turn BROWSE") && strstr(W.strip, "TURN BROWSE / 0 of 15"), "with the list up the step is still there: %s", W.strip); CHECK(!key(RRP_KEY_KNOB) && !key(RRP_KEY_BACK), "and the keys are the list's");
    for (int i = 0; i < 20; i++) { turn(1); go(100); } go(500); CHECK(!strcmp(g_seen.head, "Turn DECK 2 down") && strstr(W.strip, "TURN DECK 2 DOWN"), "2 says which deck: %s", W.strip);
    W.down[1] = 1; go(500); CHECK(!strcmp(g_seen.head, "Load any song on DECK 2"), "3: %s", g_seen.head); go(60000); CHECK(dt_t.stage == DS_PLAY && W.up && g_seen.thin, "a minute in the list: it is still there");
    W.warning = 325; go(1500); CHECK(dt_t.stage == DS_PLAY && !W.up, "a message of the player's (LOAD LOCK): it waits, the test goes on"); W.warning = 0; go(500); CHECK(W.up, "and the step is back");
    W.d[1].playing = 0; W.d[1].id = 777; W.d[1].left_ms = 300000; W.d[1].sync = 1; W.list = 0; go(500); CHECK(!strcmp(g_seen.head, "Press PLAY on DECK 2") && strstr(g_seen.text, "SYNC OFF"), "4, with SYNC on it says what the player may say: %s", g_seen.text);
    W.d[1].playing = 1; W.d[1].ahead_ms = 17100; go(500); CHECK(!strcmp(g_seen.head, "Bring DECK 2 up") && !W.strip[0], "5: %s", g_seen.head); W.down[1] = 0; go(500); CHECK(!strcmp(g_seen.head, "Done") && g_seen.good, "all there: %s", g_seen.head);
    go(3000); CHECK(the(3, DT_LIST) && the(3, DT_LIST)->a.word == DT_YES, "done: %s", the(3, DT_LIST) ? the(3, DT_LIST)->why : "still at it");
    test("quick"); while (dt_t.stage != DS_IDLE && !(dt_t.stage == DS_PLAY && dt_t.plan.p[dt_t.plan.at].what == DT_FX)) { dj(); go(10); } W.fx = W.lit = W.color = 0; go(60000); while (dt_t.stage == DS_PLAY && dt_t.plan.p[dt_t.plan.at].what == DT_FX) go(10); go(1500);
    CHECK(!strcmp(g_seen.note, "Left out: no Beat FX was on"), "nobody does it: the next line says that it was left out: %s", g_seen.note);

    /* it ends at once */
    test("quick"); go(60000); CHECK(key(RRP_KEY_BACK), "BACK is ours"); go(250); CHECK(!W.hook && given_back() && said("RESULT 4 DECKS: NOT KNOWN. stopped: with BACK"), "BACK: over at the next turn, all given back"); go(2000); CHECK(g_seen.state == DT_RESULT && g_seen.cell[DT_DRAW][0] == DT_YES && g_seen.cell[DT_LIST][2] == DT_LEFT, "what was measured stays");
    CHECK(said("TEST_END 2 stopped: with BACK, part 4 of 12") && said("DECKTEST_PART 3 DECKS, CDJ VIEW, STOCK RESTS: NOT KNOWN. stopped: with BACK") && W.saves == 1, "one line says why and how far; the part that ran has its numbers in the log; saved %d: %s", W.saves, strstr(W.log, "DECKTEST_PART 3") ? strstr(W.log, "DECKTEST_PART 3") : W.log + (strlen(W.log) > 600 ? strlen(W.log) - 600 : 0));
    /* every other end puts the log on the stick too, once */
    static const struct { const char *what, *line; } E[] = { { "gone", "TEST_END 2 stopped: the stick is gone, part 4 of 12" }, { "warning", "TEST_END 2 stopped: the player has a warning, part 4 of 12" }, { "mods", "TEST_END 2 stopped: All mods are off, part 4 of 12" },
        { "row", "TEST_END 2 stopped: switched off, part 4 of 12" }, { "controls", "TEST_END 2 stopped in the controls: switched off, part 13 of 13" }, { "refused", "TEST_END 2 not started: this player's code is not the known one" } };
    for (int i = 0; i < 6; i++) {
        test("quick"); if (i < 4) go(60000); else if (i == 4) { whole(); go(3000); W.saves = 0; }
        if (i == 5) { world("quick"); W.refuse = XD_W_OFF; go(4000); key(RRP_KEY_KNOB); go(500); }
        if (!i) W.gone = 1; else if (i == 1) W.warning = 1; else if (i == 2) W.mods = 0; else if (i == 3) strcpy(cfg("decktest", 1), "off"); else if (i == 4) { CHECK(dt_t.stage == DS_CONTROLS && g_seen.waits && g_seen.left_s > 0 && g_seen.left_s <= 25 && g_seen.parts == 7, "a control: move %d of %d, it waits %d s", g_seen.part, g_seen.parts, g_seen.left_s); W.mods = 0; }
        go(3000); CHECK(said(i == 4 ? "TEST_END 2 stopped in the controls: All mods are off, part 12 of 12" : E[i].line) && W.saves == 1 && given_back(), "ended by %s: one line says so, the log is on the stick (saved %d)", E[i].what, W.saves);
    }
    test("quick"); go(60000); W.gone = 1; go(500); CHECK(given_back() && said("stopped: the stick is gone"), "the stick is pulled");
    test("quick"); go(60000); W.warning = 1; go(250); CHECK(given_back() && said("stopped: the player has a warning"), "the player has a warning: over"); go(1000); CHECK(!W.up, "and nothing of ours is over it");
    test("quick"); go(60000); W.mods = 0; go(500); CHECK(given_back() && said("stopped: All mods are off"), "All mods off");
    test("quick"); go(60000); strcpy(cfg("decktest", 1), "off"); go(500); CHECK(given_back() && said("stopped: switched off"), "the row to OFF");
    world("quick"); W.refuse = XD_W_OFF; go(4000); key(RRP_KEY_KNOB); go(500); CHECK(!W.hook && !W.up && !dt_t.stage && given_back() && said("not started: this player's code is not the known one"), "refused: said in the log, the row is OFF again");
    world("quick"); go(500); key(RRP_KEY_BACK); go(500); CHECK(!W.ran && !W.up && given_back(), "BACK at the question: not now");
    world("quick"); W.noscreen = 1; W.d[0].playing = 0; go(2000); CHECK(!W.ran, "no box to be had, one deck stands: it waits"); W.d[0].playing = 1; go(500); CHECK(W.ran && !key(RRP_KEY_BACK), "both play: it starts without a question");
    world("quick"); go(310000); CHECK(!W.ran && !W.up && given_back(), "nobody answers for 5 minutes: away");
    /* a build without the resting stock screen, without a library; and Full check in the lead */
    world("4 decks"); W.rests = 0; W.picks = 0; go(4000); key(RRP_KEY_KNOB); go(500); CHECK(said("starts, 9 parts"), "the word of the first version is QUICK; nothing can rest: 9 parts"); whole(); CHECK(word(4) == DT_YES && !the(3, DT_REST) && said("deck 3 as deck 1"), "the songs of decks 1 and 2");
    world("4 decks"); W.leads = 1; W.d[0].rate = 0; W.noscreen = 1; go(3000); CHECK(said("starts, 8 parts"), "Full check: nobody is asked for anything"); whole(); go(3000); CHECK(g_seen.state == DT_RESULT && g_seen.extra[1].word == DT_YES && !W.saves, "and it keeps the log itself: state %d, 4 decks %d, saved %d", g_seen.state, g_seen.extra[1].word, W.saves);
    CHECK(W.ways == 0, "no way out of the engine was ever asked for: xd_ways and xd_out were called %d times", W.ways);
    printf("RESULT %s (%d checks, %d failed)\n", fails ? "FAILED" : "ALL_PASS", checks, fails);
    return fails != 0;
}
