/* host_testpage_run_test.c -- ExtendRR: the tests of the Tests page and the performance profile (src/mods/tests, src/mods/profile) with
 * the player as numbers and time twenty times as fast: begun and stopped at any moment, by BACK, USB STOP, the setting, All mods, a song
 * that ends, a deck that loads, a sound that comes late. After every one the DJ's own settings must be back, no box may be up, no key
 * kept. Also as a race check: the menu's thread, the key thread, the poll thread and the profile's own.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/core/xrr.h"
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <time.h>
#include "../src/platform/computer.h"
#include "../src/platform/decks.h"
#include "../src/platform/input.h"
#include "../src/platform/stockui.h"
#include "../src/mods/decktest/decktest_box.h"
#include "../src/mods/fullcheck/fullcheck.h"
#include "../src/mods/headroom/headroom_box.h"
#include "../src/ask/menu.h"
#include "../src/ask/savelog.h"
#include "../src/ask/settings.h"
#include "../src/ask/prof.h"
#include "../src/mods/wave/wave.h"
#include "read_box.h"
#include "../src/mods/profile/pf.h"

static _Atomic int checks, fails;                 /* also on the poll thread */
static char t_log[1 << 20]; static size_t t_at; static void real_ms(int ms);      /* TP_LOG=1: a check that fails shows the end of the log */
#define CHECK(c, what) do { int ok_ = (c); checks++; if (!ok_) { fails++; printf("FAIL %s\n", what); if (getenv("TP_LOG")) { real_ms(3); fputs(t_log + (t_at > 1500 ? t_at - 1500 : 0), stdout); } fflush(stdout); } } while (0)
#define SET(v, to) __atomic_store_n(&(v), to, __ATOMIC_RELEASE)
#define GET(v) __atomic_load_n(&(v), __ATOMIC_ACQUIRE)
long xrr_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return ((long)(t.tv_sec % 1000000) * 1000 + t.tv_nsec / 1000000) * FAST; }
static void real_ms(int ms) { struct timespec t = { ms / 1000, ms % 1000 * 1000000L }; nanosleep(&t, NULL); }
static pthread_mutex_t t_mx = PTHREAD_MUTEX_INITIALIZER;
void xrr_log(const char *f, ...) { va_list a; va_start(a, f); pthread_mutex_lock(&t_mx); if (t_at < sizeof t_log - 600) { t_at += (size_t)vsnprintf(t_log + t_at, 500, f, a); t_at = strlen(t_log); t_log[t_at++] = '\n'; t_log[t_at] = 0; } pthread_mutex_unlock(&t_mx); va_end(a); }
static int logged(const char *s) { pthread_mutex_lock(&t_mx); int y = strstr(t_log, s) != NULL; pthread_mutex_unlock(&t_mx); return y; }
static void log_clear(void) { pthread_mutex_lock(&t_mx); t_at = 0; t_log[0] = 0; pthread_mutex_unlock(&t_mx); }
static int until(const char *s, int ms) { for (; ms > 0; ms -= 5) { if (logged(s)) return 1; real_ms(5); } return logged(s); }

/* ---- settings ---- */
static struct { const char *k; char v[24]; } C[] = { { "view", "cdj view" }, { "cdjview_layout", "single" }, { "vj_picture", "lasers" }, { "demo", "when idle" }, { "practice", "off" }, { "tests", "off" }, { "inject_audit", "off" }, { "profile", "off" }, { "find_savings", "off" }, { "headroom", "off" }, { "decktest", "off" }, { "fullcheck", "off" }, { "stock_covered", "off" }, { "reverb_rest", "on" }, { "screen_rest", "on" }, { "wave_quick", "off" }, { "stems4", "off" }, { "tests_scale", "200" }, { "profile_scale", "200" } };
enum { NC = sizeof C / sizeof *C };
static int t_wave = 1, t_mods = 1;
int xrr_cfg(const char *k, char *o, size_t n) { int y = 0; pthread_mutex_lock(&t_mx); for (int i = 0; i < NC; i++) if (!strcmp(C[i].k, k)) { snprintf(o, n, "%s", C[i].v); y = 1; } pthread_mutex_unlock(&t_mx); return y; }
int xrr_cfg_set(const char *k, const char *v) { int y = -1; pthread_mutex_lock(&t_mx); for (int i = 0; i < NC; i++) if (!strcmp(C[i].k, k)) { snprintf(C[i].v, sizeof C[i].v, "%s", v); y = 0; } pthread_mutex_unlock(&t_mx); if (!strcmp(k, "mods")) { SET(t_mods, !strcmp(v, "on")); y = 0; } return y; }
int xrr_cfg_on(const char *k, int d) { char b[24]; return (!strcmp(k, "reverb_rest") || !strcmp(k, "screen_rest") || !strcmp(k, "wave_quick") || !strcmp(k, "stems4")) && xrr_cfg(k, b, sizeof b) ? !strcmp(b, "on") : d; }
static int t_modules = 2, t_reverb;
int xrr_module_count(void) { return t_modules; }   /* 2: the waveform is not there, so its saving is refused */
const char *xrr_module_state(int i, int *st) { *st = 1; return i == 2 ? "wave" : i ? "screen_rest" : "reverb_rest"; }
int xrr_reverb_rest(unsigned *a, unsigned *b) { (void)a; (void)b; return GET(t_reverb); }
static int is(const char *k, const char *v) { char b[24] = ""; xrr_cfg(k, b, sizeof b); return !strcmp(b, v); }
int xrr_mods_on(void) { return GET(t_mods); }
int xrr_wave_info(int *on) { *on = GET(t_wave); return 0; }
int xrr_wave_look(void) { return GET(t_wave); }
int xrr_wave_pick(void) { return GET(t_wave); }
const char *xrr_wave_word(int k) { return k ? "3-BAND" : "STOCK"; }
int wave_look_named(const char *w, int other) { return !strcmp(w, "3-band") ? 1 : other; }
int xrr_wave_set(int on) { SET(t_wave, on); return 0; }
int xrr_module_switch(const char *n, int *on) { (void)n; *on = 0; return 0; }
static setting S_[] = { { "", "", "headroom", "off|run" }, { "", "", "decktest", "off|3 decks|4 decks" }, { "", "", "profile", "off|run" }, { "", "", "fullcheck", "off|run" }, { "", "", "cdjview_layout", "stacked|double|single|vertical" }, { "", "", "vj_picture", "auto|aurora|lasers|clip" }, { "", "", "find_savings", "off|all|switches|load|sound|facts|graphics" } };
int set_count(void) { return 7; }
int set_choices(int i) { int n = 1; for (const char *c = S_[i].choices; *c; c++) n += *c == '|'; return n - (i == 5); }      /* no film on the stick: CLIP is no choice */
const setting *set_at(int i) { return &S_[i]; }
int set_apply(int i, int k) { const char *c = S_[i].choices; char v[24]; for (; k > 0; k--) c = strchr(c, '|') + 1; snprintf(v, sizeof v, "%.*s", (int)strcspn(c, "|"), c); return xrr_cfg_set(S_[i].key, v); }

/* ---- the player ---- */
static int t_plays = 2, t_loads, t_gap = 1500, t_stuck, t_nostick, t_computer; static unsigned t_writes;
static int t_unlucky, t_looks, t_unread, t_menu, t_song = 7;      /* every so many looks one finds the values moving; it always does; the menu is open; which song */
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen)
{
    const int every = GET(t_unlucky);
    if (GET(t_unread) || (every && __atomic_add_fetch(&t_looks, 1, __ATOMIC_ACQ_REL) % every == 0)) { *seen = 2; return RRP_TR_MOVING; }
    *seen = 0; memset(o, 0, sizeof *o); o->playing = d < GET(t_plays); return 0;
}
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = d && GET(t_loads) ? 7 : 18; *kind = 2; *id = (uint32_t)(GET(t_song) + d); return 0; }
static int t_helps, t_wants, t_pushed;           /* songs.c, which has its own test: PUSH may start the songs; what the tests want of it now */
#include "../src/mods/tests/songs.h"
void so_hold(int who, int w) { static int has[SO_N]; int all = 0; has[who] = w; for (int i = 0; i < SO_N; i++) all |= has[i]; SET(t_wants, all); if (!all) SET(t_pushed, 0); }
int so_need(int32_t ms) { (void)ms; if (GET(t_plays) < 2 && GET(t_pushed)) SET(t_plays, 2); return GET(t_plays) >= 2; }
int so_push(void) { if (GET(t_plays) >= 2 || !GET(t_helps) || !GET(t_wants)) return 0; SET(t_pushed, 1); SET(t_plays, 2); return 1; }
static int t_places, t_place_ok = 1; int so_place(int what) { static int n; if (n++ & 1) { __atomic_fetch_add(&t_places, what == SO_BACK, __ATOMIC_ACQ_REL); return GET(t_place_ok) == 2 ? what == SO_NOTE ? 1 : -1 : GET(t_place_ok) ? 1 : -1; } return 0; }
static int t_page; void so_page(void) { __atomic_fetch_add(&t_page, 1, __ATOMIC_ACQ_REL); }
int so_say(struct so_say *o, int w) { (void)w; memset(o, 0, sizeof *o); if (GET(t_plays) >= 2) return 0; strcpy(o->head, "No song plays"); strcpy(o->line, "PUSH loads and starts two songs"); if (GET(t_helps)) strcpy(o->push, "start songs"); return 1; }
int rrp_stock_message(void) { return 0; }
const char *rrp_stock_elsewhere(void) { return NULL; }
int rrp_computer_mode(void) { return GET(t_computer); }
int xrr_page_open(void) { return GET(t_menu); }
int xrr_stock_rest(int on) { return on; }          /* another part's: the player's screen can rest */
void ts_live_tick(void) {}
/* every picture is read while t_watch is on: what the DJ sees of "5 of 6 . 3:20 left" */
static struct { long at; int there; struct rb_left l; } t_seen[4000]; static int t_seens, t_watch;
static int t_after, t_after_small;               /* boxes while the parts after the screens run, with a word of which one; those that were only a line */
static void after(const rrp_view *v) { struct pf_show p; pf_look(&p); if (p.part >= PF_PIECES && p.part < PF_OVER && p.now[0]) { __atomic_fetch_add(&t_after, 1, __ATOMIC_ACQ_REL); if (v->h < 100) __atomic_fetch_add(&t_after_small, 1, __ATOMIC_ACQ_REL); } }
static void seen(const rrp_view *v)
{
    int n = GET(t_seens); struct rb_pic p = { v->px, v->w, v->h };
    if (!GET(t_watch) || n >= (int)(sizeof t_seen / sizeof *t_seen)) return;
    t_seen[n].at = xrr_now_ms(); t_seen[n].there = rb_left(&p, &t_seen[n].l); SET(t_seens, n + 1);
}
int so_left_s(int w) { (void)w; return GET(t_plays) >= 2 ? 0 : 6; }
int xrr_headroom_takes(void) { return 2; }
int xrr_decktest_takes(void) { return 2; }
static const void *t_view; int xrr_box(const rrp_view *v, int c) { SET(t_view, (const void *)v); if (v && c) { v->render(); seen(v); after(v); } return v != NULL; }
static xrr_onkey_fn t_key; int xrr_onkey_install(void) { return 0; } void xrr_onkey_subscribe(xrr_onkey_fn f) { SET(t_key, f); }
int xrr_prof_start(void) { return 0; }
void xrr_prof_count(struct xrr_prof_count *o) { memset(o, 0, sizeof *o); o->writes = __atomic_add_fetch(&t_writes, 1000, __ATOMIC_RELAXED); o->max_gap_us = 1600; }
void xrr_prof_fine(struct xrr_prof_fine *o) { memset(o, 0, sizeof *o); o->blocks = 5500; o->us = 5500 * 600; o->longest_us = 900; o->step[6] = 5500; o->gap_us = 1600; o->pics = 160; o->wall_us = 160 * 20000; o->own_us = 160 * 15000; o->updates = 160; o->update_us = 160 * 3000; o->columns = 80000; o->timed = 100; o->player_us = 900; o->ours_us = 300; }
uint32_t xrr_prof_gap(void) { return (uint32_t)GET(t_gap); }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
void xrr_thread_background(const char *a) { (void)a; }
int xrr_thread_io_low(void) { return 0; }
static int t_led; int xrr_leds_install(void) { return 0; } void xrr_led_set(unsigned id, int m, int p, long f) { (void)id; (void)p; (void)f; SET(t_led, m); }
void fc_grade(struct fc_answer *a, int g, const char *f, ...) { va_list v; va_start(v, f); a->grade = g; vsnprintf(a->text, sizeof a->text, f, v); va_end(v); }
static int t_stick; int fc_stick_start(void) { SET(t_stick, 0); return GET(t_stuck); } void fc_stick_stop(void) { SET(t_stick, 9); }
int fc_stick_done(struct fc_answer *a) { if (__atomic_add_fetch(&t_stick, 1, __ATOMIC_ACQ_REL) < 3) return 0; fc_grade(a, FC_GOOD, "USB 1 21.4 MB/s"); return 1; }
int fc_stick_found(int k, int *u, int *m, int *l, int *b) { *u = 1; *m = 214; *l = 9; *b = 1500; return !k; }
static int t_saves, t_puts, t_saving; static char t_said[40];
int savelog_start(void) { __atomic_fetch_add(&t_saves, 1, __ATOMIC_ACQ_REL); SET(t_saving, 3); return 0; }
const char *savelog_text(void) { return __atomic_load_n(&t_saving, __ATOMIC_ACQUIRE) > 0 && __atomic_sub_fetch(&t_saving, 1, __ATOMIC_ACQ_REL) > 0 ? "SAVING" : GET(t_nostick) ? "NO STICK" : "SAVED"; }
int savelog_put(const char *n, const char *t) { CHECK(strstr(t, "PROFILE_BEGIN") && strstr(t, "PROFILE_END"), "the file has its beginning and its end"); __atomic_fetch_add(&t_puts, 1, __ATOMIC_ACQ_REL); snprintf(t_said, sizeof t_said, "%s-1.txt", n); return 0; }
const char *savelog_put_said(int *st) { *st = GET(t_nostick) ? -1 : 1; return t_said; }

#include "../src/mods/tests/tests.h"
extern const xrr_module xrr_mod_tests, xrr_mod_profile;
static int t_mhz = 990;                          /* the clock of this moment; 0 = it could not be told */
/* the pieces, short: each asks whether to go on, as the real ones */
static void piece(const char *n) { for (int i = 0; i < 4 && !pf_go_on(); i++) { usleep(20000); pf_say("%s nr=%d", n, i); } }
void pf_pieces(struct pf_found *f) { f->mhz = 996; piece("PROFILE_PIECE"); }
void pf_effects(struct pf_found *f) { snprintf(f->effect, sizeof f->effect, "PITCH"); f->effect_us = 210; pf_now("Effect", 14, 34, "PITCH"); piece("PROFILE_EFFECT"); piece("PROFILE_EFFECT"); }
void pf_memory(struct pf_found *f) { f->copy_mb = 300; piece("PROFILE_MEMORY"); }
int xrr_thread_set_affinity(unsigned long m) { (void)m; return 0; }
unsigned long xrr_thread_affinity(void) { return 2; }
int pf_mhz(void) { return GET(t_mhz); }
void pf_cache(void) { pf_say("PROFILE_CACHE read128_ns=10.0 read384_ns=12.0 read768_ns=80.0"); }
int rrp_deck_path(int d, char *p, size_t n) { snprintf(p, n, "/A Song Nobody May See.%s", d ? "FLAC" : "mp3"); return 0; }
int xrr_beatfx_on(void) { return 0; }
#ifndef FINDSAVE
int pf_load(int what, unsigned us) { (void)what; (void)us; return 0; }
int pf_deck3(int on) { (void)on; return 0; }
void pf_deck3_poll(int over) { (void)over; }
#endif

/* ---- the older tests, as they talk to the box ---- */
static void older_polls(void)
{
    static int hr, dt; struct hr_box h; struct dt_show d;
    memset(&h, 0, sizeof h); memset(&d, 0, sizeof d);
    if (is("headroom", "run")) {
        if (!hr) { h.state = HR_ASK; if (xrr_tests_headroom(&h) == -1) hr = 1; }
        else if (hr < 8) { h.state = HR_RUN; h.left_s = (8 - hr + 3) / 4; h.at = hr++; h.of = 7; snprintf(h.what, sizeof h.what, "cdj view"); xrr_tests_headroom(&h); }
        else { h.state = HR_RESULT; h.cpu = 1; h.idle[0] = 22; h.idle[1] = 40; h.mb = 219; xrr_tests_headroom(&h); xrr_cfg_set("headroom", "off"); }
    } else hr = 0;
    if (!is("decktest", "off")) {
        if (!dt) { d.state = DT_ASK; if (xrr_tests_decktest(&d) == -1) dt = 1; }
        else if (dt < 8) { d.state = DT_RUN; d.left_s = (8 - dt + 3) / 4; d.part = dt++; d.parts = 7; d.decks = 3; snprintf(d.text, sizeof d.text, "deck 3"); xrr_tests_decktest(&d); }
        else { d.state = DT_RESULT; d.extra[0].word = DT_YES; d.extra[1].word = DT_JUST; xrr_tests_decktest(&d); xrr_cfg_set("decktest", "off"); }
    } else dt = 0;
}
static int t_end;
static void *poll_thread(void *a) { (void)a; while (!GET(t_end)) { older_polls(); xrr_mod_profile.poll(); xrr_mod_tests.poll(); usleep(250000); } return NULL; }
static int tap(unsigned id)                      /* -> 1 = it was kept from the player */
{
    static const uint8_t K[40]; xrr_onkey_fn f = GET(t_key);
    int a = f(id, 0, RRP_OP_DOWN, K), b = f(id, 0, RRP_OP_UP, K);
    CHECK(a == b, "a key is kept whole or not at all");
    return a;
}
static int kept(unsigned id) { for (int i = 0; i < 300; i++) { if (tap(id)) return 1; real_ms(10); } return 0; }      /* once the box is up; a busy computer needs a while */
static int idle(int ms)                          /* until nothing of ours is up or at work */
{
    for (; ms > 0; ms -= 5) { if (!GET(t_view) && is("tests", "off") && is("profile", "off") && is("find_savings", "off") && is("headroom", "off") && is("decktest", "off") && !pf_busy()) return 1; real_ms(5); }
    return 0;
}
static int own_back(void) { return is("view", "cdj view") && is("cdjview_layout", "single") && is("vj_picture", "lasers") && is("demo", "when idle") && is("practice", "off") && is("stock_covered", "off") && is("reverb_rest", "on") && is("screen_rest", "on") && is("wave_quick", "off") && GET(t_wave) == 1; }
static void back_to_start(void) { SET(t_plays, 2); SET(t_loads, 0); SET(t_gap, 1500); SET(t_mods, 1); SET(t_computer, 0); SET(t_nostick, 0); }
static int close_all(void) { for (int i = 0; i < 40 && !idle(20); i++) tap(RRP_KEY_BACK); return idle(3000); }

static void watch(int on) { if (on) { real_ms(30); SET(t_seens, 0); } SET(t_watch, on); if (!on) real_ms(30); }      /* off: the picture that was just being read is done */
/* note 18 of the playtest of test11: how far it is, and the time that is left, in every picture of every test */
static void clocks(void)
{
    static const uint8_t ONE[] = { TS_SCREEN, TS_SOUND, TS_LIGHTS, TS_STICK, TS_PROFILE }; char t[200];
    for (unsigned i = 0; i < sizeof ONE; i++) {
        int none = 0, up = 0, of = ONE[i] == TS_PROFILE ? 11 : ONE[i] == TS_LIGHTS ? 8 : 0, wrong = 0;
        watch(1); int ran = !ts_start(ONE[i], 1) && until("TEST_END", 60000); watch(0);
        for (int k = 0; k < GET(t_seens) - (ONE[i] == TS_LIGHTS || ONE[i] == TS_PROFILE); k++) { none += !t_seen[k].there || t_seen[k].l.s < 1; if (k) up += t_seen[k].l.s > t_seen[k - 1].l.s; wrong += t_seen[k].l.of != of || t_seen[k].l.at > of; }
        snprintf(t, sizeof t, "K1 %s: %d pictures, %d without the time, it rose %d times, %d with a wrong count; first '%s', last '%s'", ts_name[ONE[i]], GET(t_seens), none, up, wrong, t_seen[0].l.text, t_seen[GET(t_seens) > 1 ? GET(t_seens) - 2 : 0].l.text);
        CHECK(ran && GET(t_seens) > 0 && none <= 1 && !up && wrong <= 1, t); if (getenv("TP_LOG")) printf("     %s\n", t); close_all(); log_clear();
    }
    watch(1); int ran = !ts_start(TS_ALL, 0) && until("TEST_END Run all: done", 90000), n, none = 0, up = 0, six = 0, was = 0, back = 0; watch(0); n = GET(t_seens);
    while (n && !t_seen[n - 1].there) n--;       /* the result */
    for (int k = 0; k < n; k++) {
        const struct rb_left *l = &t_seen[k].l; none += !t_seen[k].there || l->s < 1; if (k) up += l->s > t_seen[k - 1].l.s + 1;
        if (l->of == 6) { six |= 1 << l->at; back += l->at < was; was = l->at; }
    }
    snprintf(t, sizeof t, "K2 run all: %d pictures, %d without the time, it rose %d times, tests seen %x, first '%s', last '%s'", n, none, up, six, t_seen[0].l.text, t_seen[n ? n - 1 : 0].l.text);
    CHECK(ran && n > 20 && !none && !up && !back && (six & 0x3e) == 0x3e && t_seen[0].l.s > 120, t); if (getenv("TP_LOG")) printf("     %s\n", t); close_all(); log_clear();
    /* the songs stop: the clock stands, and says what they need too */
    CHECK(!ts_start(TS_PROFILE, 1) && until("PROFILE_STEP nr=3 ", 20000), "K3 the profile again"); SET(t_plays, 0); real_ms(200); watch(1); xrr_onkey_fn f = GET(t_key); (void)f; real_ms(900); watch(0);
    n = GET(t_seens); snprintf(t, sizeof t, "K4 no song plays: the time stands still ('%s' .. '%s', %d pictures)", n ? t_seen[0].l.text : "", n ? t_seen[n - 1].l.text : "", n); CHECK(n <= 2 && !logged("PROFILE_STEP nr=5 "), t);
    tap(RRP_KEY_BACK); CHECK(until("TEST_END Performance profile: stopped with BACK, 3 of 11 screens", 3000) && until("TESTS_SAVED SAVED TO USB: the log and profile-1.txt", 5000), "K5 BACK while it waits: the log says so, and is on the stick");
    SET(t_plays, 2); close_all(); log_clear();
}
static void usual(void)
{
    struct ts_result r;
    { static const char ALL[] = "auto|aurora|lasers|party|pulsar|kaleido|tunnel|terrain|swarm|ring|wormhole|vortex|prism|nebula|ripple|hyper|hive|julia|crystal|clip"; const char *few = S_[5].choices; int n = 0, s;      /* as settings.c has them */
      S_[5].choices = ALL; s = pf_takes(&n); CHECK(n == 27 && !logged("PROFILE_NO_ROOM") && s >= 300 && s < 390, "R0 with all pictures of VJ View none is left out of the profile, and it takes about 6 minutes, as the menu says");
      S_[5].choices = few; pf_takes(&n); CHECK(n == 11, "R0 two pictures: eleven steps"); }
    CHECK(!ts_start(TS_PROFILE, 1) && until("PROFILE_BEGIN form=1", 2000) && !logged("PROFILE asks"), "R1 the profile, from the page");
    CHECK(until("PROFILE_END how=\"done\" steps=11 of=11", 60000) && until("TESTS_SAVED SAVED TO USB: the log and profile-1.txt", 2000), "R2 to its end: three of the player's, four layouts, its screen at rest and not, two pictures; saved");
    if (!GET(t_after) || GET(t_after_small) > 1) printf("     %d boxes in those parts, %d of them only a line\n", GET(t_after), GET(t_after_small));
    CHECK(GET(t_after) > 0 && GET(t_after_small) <= 1, "R2a the parts after the screens: a large box that says which one runs, not a line over a picture that stands (test15)");
    CHECK(logged("PROFILE_SAVINGS reverb_rest=on screen_rest=on wave_quick=refused reverb_rests_now=0") && logged("PROFILE_STEP nr=2 name=\"THE PLAYER ALONE, OUR SAVINGS OFF\"") && logged("PROFILE_SAVED name=\"the player alone\" busy0=") && own_back(), "R2b which savings are on, the player without them, and each is as it was");
    ts_result(TS_PROFILE, &r); CHECK(r.grade != TG_NONE && r.text[0] && own_back(), "R3 the page has its result, the DJ's own settings are back");
    CHECK(kept(RRP_KEY_BACK) && idle(3000) && !tap(RRP_KEY_BACK), "R4 BACK closes it, the next one is the player's");
    CHECK(logged("PROFILE_CLOCK mhz=996 low=990 high=990 how=\"measured\" heat=\"not measured\"") && logged("Processor speed: 990 MHz, always the same"), "R5 the clock is measured, the heat is not, and it says so"); log_clear();
    SET(t_mhz, 0); CHECK(!ts_start(TS_PROFILE, 1) && until("PROFILE_CLOCK mhz=996 low=0 high=0", 60000) && until("Processor speed: 996 MHz\"", 2000), "R5b no clock while the screens ran: what the pieces say"); close_all(); SET(t_mhz, 990); log_clear();
    CHECK(!ts_start(TS_ALL, 0) && until("TEST_END Run all: done", 90000), "R6 all of them");
    static const uint8_t ORDER[] = { TS_STICK, TS_SCREEN, TS_SOUND, TS_HEADROOM, TS_DECKTEST, TS_PROFILE };
    for (unsigned i = 0; i < sizeof ORDER; i++) { ts_result(ORDER[i], &r); CHECK(r.grade == TG_OK || r.grade == TG_LOOK, "R7 each has a result"); }
    int saves = GET(t_saves); CHECK(until("TESTS_SAVED SAVED TO USB", 3000), "R8 saved"); (void)saves; CHECK(close_all() && own_back(), "R9 and all is given back"); log_clear();
    SET(t_plays, 0); CHECK(!ts_start(TS_ALL, 0) && until("TESTS_RESULT Performance profile: not tested. it needs two songs", 60000) && until("TEST_END Run all: done", 4000), "R10 no songs: what needs them is left out, and it ends"); close_all(); log_clear();
    CHECK(!ts_start(TS_PROFILE, 1) && until("PROFILE_END how=\"no two songs\" steps=0", 60000), "R11 the profile without songs: the rest of it"); close_all(); log_clear();
    xrr_cfg_set("profile", "run"); SET(t_helps, 1); CHECK(until("PROFILE asks", 2000) && kept(RRP_KEY_KNOB) && until("PROFILE_STEP nr=1 ", 20000) && GET(t_plays) == 2, "R11b one PUSH: the songs play and it runs"); close_all(); real_ms(60); CHECK(GET(t_plays) == 2 && !GET(t_wants), "R11c they play on, and nobody holds them any more"); log_clear();
    CHECK(!ts_start(TS_PROFILE, 1) && until("PROFILE_STEP nr=2 ", 20000), "R11d two songs play"); SET(t_plays, 1); real_ms(600); CHECK(!logged("PROFILE_END") && GET(t_plays) == 1, "R11e one stops in the middle: it waits"); CHECK(kept(RRP_KEY_KNOB) && until("PROFILE_STEP nr=4 ", 20000) && !logged("PROFILE_END"), "R11f PUSH, and it goes on"); close_all(); SET(t_helps, 0); back_to_start(); log_clear();
    CHECK(!ts_start(TS_LIGHTS, 0) && until("TESTS start Lights", 2000), "R12 lights"); until("TESTS lights lit", 8000); CHECK(kept(RRP_KEY_BACK) && until("TESTS_RESULT Lights: LOOK AT THIS. not all four lit up", 2000) && GET(t_led) == XRR_LED_STOCK, "R13 BACK says no; the lights are the player's"); close_all(); log_clear();
    SET(t_nostick, 1); CHECK(!ts_start(TS_SOUND, 0) && until("TESTS_SAVED NOT SAVED: no stick with ExtendRR.txt", 8000), "R14 no stick: said so"); close_all(); back_to_start(); log_clear();
    xrr_cfg_set("profile", "run"); CHECK(until("PROFILE asks", 2000), "R15 not from the page: it asks"); CHECK(kept(RRP_KEY_BACK) && until("PROFILE not started", 1000) && !logged("PROFILE_BEGIN") && idle(2000), "R16 BACK: not now"); log_clear();
    xrr_cfg_set("tests", "all"); real_ms(100); CHECK(!logged("TESTS start") && kept(RRP_KEY_KNOB) && until("TESTS start all", 1000), "R17 the same for all, PUSH starts"); CHECK(close_all() && own_back(), "R18"); log_clear();
}
/* one single BACK as soon as the log says that it began: kept, and it ends */
static void at_once(void)
{
    static const struct { uint8_t test; const char *began, *ended; } W[] = {
        { TS_PROFILE, "PROFILE_BEGIN", "PROFILE_END how=\"stopped\"" }, { TS_ALL, "TESTS start all", "TEST_END Run all: stopped " }, { TS_SCREEN, "TESTS start Screen speed", "TEST_END Screen speed: stopped with BACK, 0:" },
        { TS_SOUND, "TESTS start Sound path", "TEST_END Sound path: stopped with BACK, 0:" }, { TS_LIGHTS, "TESTS start Lights", "TEST_END Lights: stopped with BACK, 0:0" } };
    for (unsigned i = 0; i < 4 * sizeof W / sizeof *W; i++) {
        const int k = i % (sizeof W / sizeof *W); char t[100];
        int began = !ts_start(W[k].test, 1) && until(W[k].began, 3000), took = tap(RRP_KEY_BACK), ended = until(W[k].ended, 3000), clear = close_all() && own_back();
        snprintf(t, sizeof t, "S%u one BACK at once at %s: began %d, kept %d, ended %d, given back %d", i, W[k].began, began, took, ended, clear);
        CHECK(began && took && ended && clear, t);
        log_clear();
    }
    static const struct { uint8_t first; const char *done; uint8_t then; const char *began, *ended; } B[] = {      /* over a result that is still up */
        { TS_SCREEN, "TESTS_RESULT Screen speed", TS_PROFILE, "PROFILE_BEGIN", "PROFILE_END how=\"stopped\"" }, { TS_PROFILE, "PROFILE_END how=\"done\"", TS_SOUND, "TESTS start Sound path", "TEST_END Sound path: stopped with BACK" },
        { TS_ALL, "TEST_END Run all: done", TS_PROFILE, "PROFILE_BEGIN", "PROFILE_END how=\"stopped\"" }, { TS_PROFILE, "PROFILE_END how=\"done\"", TS_ALL, "TESTS start all", "TEST_END Run all: stopped " } };
    for (unsigned i = 0; i < sizeof B / sizeof *B; i++) {
        char t[120]; int first = !ts_start(B[i].first, 1) && until(B[i].done, 90000); real_ms(60); log_clear();
        int up = GET(t_view) != NULL, began = !ts_start(B[i].then, 1) && until(B[i].began, 3000); real_ms(i & 1 ? 0 : 40);
        int took = tap(RRP_KEY_BACK), ended = until(B[i].ended, 3000), clear = close_all() && own_back();
        snprintf(t, sizeof t, "T%u one BACK at %s over an older result: done %d, up %d, began %d, kept %d, ended %d, given back %d", i, B[i].began, first, up, began, took, ended, clear);
        CHECK(first && up && began && took && ended && clear, t);
        log_clear();
    }
    /* both words in the file: one question, and after its answer the other */
    idle(3000); xrr_cfg_set("profile", "run"); xrr_cfg_set("tests", "all"); int n = 0;
    for (; n < 3000 && !GET(t_view); n++) real_ms(1);
    real_ms(60); CHECK(kept(RRP_KEY_BACK), "U1 a question"); real_ms(60);
    CHECK(is("profile", "off") != is("tests", "off"), "U2 BACK answers only that one");
    CHECK(kept(RRP_KEY_BACK) && idle(3000) && !logged("TESTS start") && !logged("PROFILE_BEGIN"), "U3 then the other, and BACK again: nothing has begun"); log_clear();
    for (int i = 0; i < 12; i++) {               /* USB STOP while it is still beginning: never lost */
        ts_start(TS_PROFILE, 1); for (int n = 0; n < 400 && !GET(t_view); n++) real_ms(1);
        tap(RRP_KEY_USBSTOP); CHECK(until("TEST_END Performance profile: stopped by USB STOP, ", 3000) && !logged("TESTS_SAVED") && until("TESTS_SAVED SAVED TO USB", 3000), "S USB STOP in the first moment: nothing is written at once, a little later its stick is still in"); close_all(); log_clear();
    }
}
/* PUSH and BACK both close a result, and neither starts anything */
static void closes(void)
{
    static const uint8_t ALLT[] = { TS_PROFILE, TS_SCREEN, TS_SOUND, TS_LIGHTS, TS_STICK, TS_ALL }; char t[120];
    for (unsigned i = 0; i < sizeof ALLT; i++) for (int k = 0; k < 2; k++) {
        unsigned id = k ? RRP_KEY_BACK : RRP_KEY_KNOB; const char *name = ALLT[i] == TS_ALL ? "Run all" : ts_name[ALLT[i]];
        int began = !ts_start(ALLT[i], 1) && until("TEST_END", 90000), saved = until("TESTS_SAVED", 5000), took, gone; real_ms(60); log_clear();
        took = kept(id); gone = idle(2000) && !GET(t_view); real_ms(80);
        snprintf(t, sizeof t, "C1 %s: %s closes the result (ended %d, saved %d, kept %d, gone %d)", name, k ? "BACK" : "PUSH", began, saved, took, gone);
        CHECK(began && took && gone && !logged("start") && !logged("BEGIN") && !tap(id), t); close_all(); log_clear();
    }
}
/* Deck 3 plays: "run all" asks before it takes it, the profile leaves it alone */
static int t_deck3; int xrr_deckc_plays(void) { return GET(t_deck3) == 1; } int xrr_deckc_there(void) { return GET(t_deck3) != 0; } int xrr_deckc_kept(void) { return 0; }
int xrr_tests_deck3(void) __attribute__((weak));
static void with_deck3(void)
{
    log_clear(); SET(t_deck3, 1); CHECK(!ts_start(TS_ALL, 0) && !until("TESTS start all", 400) && GET(t_view) && xrr_tests_deck3 && !xrr_tests_deck3(), "D1 Deck 3 plays: run all asks first, and has taken nothing");
    CHECK(kept(RRP_KEY_BACK) && idle(2000) && !logged("TESTS start all") && GET(t_deck3) == 1, "D2 BACK: not now"); log_clear();
    CHECK(!ts_start(TS_ALL, 0) && !until("TESTS start all", 300) && kept(RRP_KEY_KNOB) && !until("TESTS start all", 60) && xrr_tests_deck3 && xrr_tests_deck3() == 2, "D3 PUSH: Deck 3 may go, and the test waits until it has"); SET(t_deck3, 0);
    CHECK(until("TESTS start all", 2000), "D4 it is gone: run all begins"); CHECK(close_all() && xrr_tests_deck3 && !xrr_tests_deck3(), "D5 and nothing is needed any more"); log_clear();
    SET(t_deck3, 1); CHECK(!ts_start(TS_PROFILE, 1) && until("PROFILE_STEP nr=2 ", 20000) && !logged("TEST_DECK3") && xrr_tests_deck3 && !xrr_tests_deck3(), "D6 the profile measures with Deck 3 playing, as ever: no question"); close_all(); log_clear();
    for (int i = 0; i < 3; i++) { static const uint8_t S[] = { TS_SCREEN, TS_SOUND, TS_STICK }; CHECK(!ts_start(S[i], 1) && until("TESTS start", 3000) && !logged("TEST_DECK3"), "D7 the small tests leave it alone"); close_all(); log_clear(); }
    SET(t_deck3, 0);
}
static void any_moment(int rounds)
{
    static const uint8_t WHAT[] = { TS_PROFILE, TS_ALL, TS_PROFILE, TS_STICK, TS_SCREEN, TS_SOUND, TS_LIGHTS, TS_ALL };
    for (int r = 0; r < rounds; r++) {
        int what = WHAT[rand() % sizeof WHAT], how = rand() % 9; char t[120];
        real_ms(rand() % 20); ts_start(what, 1); real_ms(rand() % (rand() % 3 ? 600 : 4000));
        switch (how) {
        case 0: case 1: case 2: tap(RRP_KEY_BACK); break;
        case 3: CHECK(!tap(RRP_KEY_USBSTOP), "USB STOP is the player's"); break;
        case 4: SET(t_mods, 0); real_ms(60); break;
        case 5: SET(t_plays, rand() % 2); real_ms(rand() % 500); break;
        case 6: SET(t_gap, 9000); real_ms(60); break;
        case 7: xrr_cfg_set(what == TS_PROFILE ? "profile" : "tests", "off"); real_ms(60); break;
        case 8: SET(t_loads, 1); real_ms(rand() % 100); SET(t_loads, 0); if (rand() & 1) { SET(t_computer, 1); real_ms(60); } break;
        }
        if (rand() & 1) tap(RRP_KEY_KNOB);
        back_to_start();
        int ok = close_all(), own_ = own_back(), kept = tap(RRP_KEY_BACK) + tap(RRP_KEY_KNOB), users = GET(xrr_span_users);
        snprintf(t, sizeof t, "A%d %s ended by %d: idle %d, own %d, keys kept %d, clocks %d", r, what == TS_ALL ? "all" : ts_name[what], how, ok, own_, kept, users);
        CHECK(ok && own_ && !kept && !users && GET(t_led) == XRR_LED_STOCK, t);
        if (fails > 5) break;
        log_clear();
    }
}
#ifndef FINDSAVE
/* Speed for stems: every deck that plays is in it, and the box says which (playtest 18c: "only tested 2 decks, even though I have 4 playing") */
#include "../src/mods/decks/decks.h"
#include "../src/mods/tests/speed.h"
#include "../src/mods/tests/look.h"
static volatile int t_xd[2]; int xd_get(int x, struct xd_info *o) { memset(o, 0, sizeof *o); o->state = (uint8_t)GET(t_xd[x & 1]); return 0; }
static void which_decks_it_was(void)
{
    char l[SP_LINES][96]; int wide = 0;
    #define L(i, t) (!strcmp(l[i], t))
    SET(t_xd[0], XD_PLAYING); SET(t_xd[1], XD_PLAYING); SET(t_plays, 2); log_clear();
    int n = sp_decks(0, l); CHECK(n == 2 && L(0, "Measured while decks 1, 2, 3 and 4 play") && L(1, "Decks 3 and 4: stems are off there. Menu, Stems: ON + 3/4"), "H4 four decks play: all four are in it, and where stems are off");
    CHECK(!ts_start(TS_STEMS, 0) && until("TESTS_RESULT Speed for stems: OK. ", 20000) && logged("million sums a second to spare, with decks 1, 2, 3 and 4") && logged("STEMS_SPEED songs=4 ") && logged("STEMS_SPEED measured with decks 1, 2, 3 and 4 playing, stems on 3 and 4 off"), "H4 the result and the log say four"); close_all(); log_clear();
    xrr_cfg_set("stems4", "on"); n = sp_decks(0, l); CHECK(n == 1, "H4 ON + 3/4: nothing more to say"); xrr_cfg_set("stems4", "off");
    CHECK(!ts_start(TS_STEMS, 0) && until("TESTS start Speed for stems", 3000), "H5 and again"); SET(t_xd[1], XD_READY); CHECK(until("TESTS_RESULT Speed for stems: OK. ", 20000) && logged("with decks 1, 2 and 3"), "H5 deck 4 is stopped meanwhile: the result is that of the other three");
    n = sp_decks(1, l); CHECK(n == 3 && L(0, "Measured while decks 1, 2 and 3 play") && L(1, "Not in it: deck 4 stopped") && L(2, "Deck 3: stems are off there. Menu, Stems: ON + 3/4"), "H5 and why deck 4 is not in it"); close_all(); log_clear();
    SET(t_xd[0], XD_OFF); SET(t_xd[1], XD_EMPTY); SET(t_plays, 1); n = sp_decks(0, l); CHECK(n == 2 && L(0, "Measured while deck 1 plays") && L(1, "Not in it: deck 2 stopped, deck 3 is off, deck 4 has no song"), "H6 one deck, and what the others do");
    SET(t_plays, 0); n = sp_decks(0, l); CHECK(n == 2 && strstr(l[0], "No deck plays"), "H6 none");
    for (int m = 0; m < 81; m++) { int k = m; for (int x = 0; x < 2; x++, k /= 3) SET(t_xd[x], k % 3 == 0 ? XD_OFF : k % 3 == 1 ? XD_PLAYING : XD_READY); SET(t_plays, k % 3); n = sp_decks(m & 1, l); for (int i = 0; i < n; i++) { int w = ui_text_w(&UI_R, l[i]); if (w > wide) { wide = w; printf("INFO %d px: %s\n", w, l[i]); } } }
    CHECK(wide > 0 && wide <= TL_IN, "H7 each line fits into the box"); SET(t_plays, 2); SET(t_xd[0], XD_OFF); SET(t_xd[1], XD_OFF);
    #undef L
}
#else
static void which_decks_it_was(void) {}
#endif
/* The hardware check: here only the speed for stems, the others need the player. And the quick check */
static void the_hardware(void)
{
    CHECK(!ts_start(TS_INJECT, 0) && ts_from_audit_page() && !ts_from_audit_page(), "H0 only one audit per request");
    CHECK(!ts_start(TS_SCREEN, 0) && !ts_from_audit_page() && ts_from_page(1), "H0b another card cannot authorise an audit");
    xrr_cfg_set("tests", "off");
    xrr_cfg_set("inject_audit", "off");
    log_clear(); CHECK(!ts_start(TS_HARD, 1) && until("TESTS start hardware", 3000) && until("STEMS_SPEED songs=", 60000), "H1 the hardware check starts what is here");
    /* The speed log precedes the hardware check's cleanup, which clears
     * the request setting. Wait for that cleanup before starting another card. */
    CHECK(until("TEST_END Hardware check: done", 20000) && close_all() && own_back(), "H2 it ends by itself and leaves nothing behind"); log_clear();
    CHECK(!ts_start(TS_CHIPSUM, 3) && until("TESTS_RESULT Chip arithmetic: not tested. its helper is not there", 3000),
          "H1b without the external helper the OpenCL card refuses and claims no GPU result");
    CHECK(until("TEST_END Chip arithmetic: done", 3000) && close_all() && own_back(), "H1b the refused card releases the test page"); log_clear();
    CHECK(!ts_start(TS_QUICK, 1) && until("TESTS start quick check", 3000) && until("TEST_END Quick check", 90000) && !logged("STEMS_SPEED"), "H3 the quick check, without the hardware's part"); close_all(); log_clear();
    which_decks_it_was();
}
int main(int argc, char **argv)
{
    pthread_t th;
    srand(argc > 2 ? (unsigned)atoi(argv[2]) : 3);
    CHECK(!xrr_mod_tests.init() && !xrr_mod_profile.init(), "R0 both are there");
    pthread_create(&th, NULL, poll_thread, NULL);
    clocks(); usual(); closes(); the_hardware(); with_deck3(); at_once(); any_moment(argc > 1 ? atoi(argv[1]) : 40);
    SET(t_end, 1); pthread_join(th, NULL);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails ? 1 : 0;
}
