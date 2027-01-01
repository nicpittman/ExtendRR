/* host_gridcheck_test.c -- ExtendRR: host test of what the grid check says and when (src/mods/phrases/gridcheck.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player, the waveform's reader and the strip of the warnings are stand-ins; the song is a kick on every beat.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include "../src/mods/phrases/gridfit.c"
#include "../src/mods/phrases/gridcheck.c"

static int fails, checks;
#define CHECK(c, ...) do { checks++; int ok_ = !!(c); fails += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
enum { BEATS = 640, N = BEATS * 70 + 200 };              /* 128.57 BPM: a beat is 466.67 ms = 70 entries */
static uint8_t t_w[N * 3];
static struct { uint32_t state, id; int by, late_from, beats, wave, slow; } t_d[2];      /* slow: the grid's beats are longer than the song's, in 1/100000 */
static int t_on, t_held, t_holds, t_says, t_dones, t_reader, t_fresh; static struct xrr_warn t_last; static char t_words[2][64]; static const char *t_bad;
int  xrr_cfg_on(const char *k, int def) { return !strcmp(k, "warn_grid") ? t_on : def; }
void xrr_log(const char *f, ...) { (void)f; }
int  rrp_deck_rec(int d, uint32_t *state, int *kind, uint32_t *id) { *state = t_d[d].state; *kind = 1; *id = t_d[d].id; return 0; }
const char *cdjv_feed_check(void) { return t_bad; }
uint32_t cdjv_feed_grid(int d, struct cdjv_beat **to, uint32_t *room)
{
    uint32_t n = (uint32_t)t_d[d].beats; if (!n) return 0;
    if (n > *room) { *to = realloc(*to, n * sizeof **to); *room = n; }
    for (uint32_t i = 0; i < n; i++) { int64_t ms = (int64_t)i * 1400 * (100000 + t_d[d].slow) / 300000 + 200 + ((int)i >= t_d[d].late_from ? t_d[d].by : 0); (*to)[i] = (struct cdjv_beat){ ms < 0 ? 0 : (uint32_t)ms, (uint8_t)(i % 4 + 1), { 0, 0, 0 } }; }
    return n;
}
static int t_ready, t_grid, t_deck, t_plays, t_turned, t_by;
int  rrp_stock_grid(void) { return t_grid; }
int  rrp_stock_grid_ready(void) { return t_ready; }
int  rrp_stock_active_deck(void) { return t_deck; }
int  rrp_stock_grid_by(int d, int ms) { t_turned++; t_by = ms; if (d != t_deck || !t_grid) return -1; t_d[d].by += ms; return 0; }
int  rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { (void)d; *seen = 0; *o = (struct rrp_transport){ 1000, 300000, t_plays }; return 0; }
int  xrr_wave_hold(int d, struct xrr_wave_bands *o) { t_holds++; if (!t_d[d].wave) return -1; *o = (struct xrr_wave_bands){ t_w, N, 200, 1 }; t_held++; return 0; }
void xrr_wave_release(void) { t_held--; }
int  xrr_wave_reading(int d) { (void)d; return t_reader; }
int  xrr_wave_reader(void) { return 0; }
int  xrr_warn_say(const struct xrr_warn *w) { t_says++; t_fresh = 1; t_last = *w; snprintf(t_words[0], 64, "%s", w->words); snprintf(t_words[1], 64, "%s", w->plain ? w->plain : ""); return 1; }
void xrr_warn_done(const char *id) { (void)id; t_dones++; }
static int t_rule = 1;
int  xrr_screen_keys(void) { return t_rule; }
static long t_now = 1000;
static void run(long ms) { for (long e = t_now + ms; t_now < e; t_now += 100) xrr_gridcheck_tick(t_now); }
static int said(const char *w) { int r = t_fresh && !strcmp(t_words[0], w); if (t_fresh && !r) printf("INFO it said \"%s\"\n", t_words[0]); t_fresh = 0; return r; }
static void load(int d, int by, int from) { static uint32_t id = 100; t_d[d].state = 18; t_d[d].id = ++id; t_d[d].by = by; t_d[d].late_from = from; t_d[d].beats = BEATS; t_d[d].wave = 1; }
int main(void)
{
    for (int b = 0; b < BEATS; b++) for (int i = 0, a = 90; i < 25; i++, a = a * 92 / 100) t_w[(b * 70 + 30 + i) * 3] = (uint8_t)a;       /* the first kick at entry 30 = 200 ms */
    load(0, 60, 0); run(5000); CHECK(!t_says && !t_holds, "C1 off: nothing is asked, nothing is said");
    t_on = 1; run(800); CHECK(!t_says, "C2 on: first the grid has to stand still"); run(2000); CHECK(t_says == 1 && t_last.deck == 1 && t_last.grade == XRR_WARN_ATTENTION && t_last.ms, "C3 then it says it, of that deck, for some seconds");
    CHECK(!strncmp(t_words[0], "BEAT GRID ", 10) && abs(atoi(t_words[0] + 10) - 60) <= 7 && strstr(t_words[0], " MS LATE"), "C4 \"%s\"", t_words[0]); CHECK(strstr(t_words[1], "PUSH") && strlen(t_words[1]) <= 62, "C5 and what to press: \"%s\"", t_words[1]);
    int h = t_holds; run(60000); CHECK(t_says == 1 && t_holds == h, "C6 once, and it does not calculate again"); t_fresh = 0;
    for (int i = 0; i < 30; i++) { t_d[0].by -= 2; run(300); } CHECK(t_says == 1, "C7 while the DJ turns: nothing"); run(2000); CHECK(said("BEAT GRID FITS NOW") && t_last.grade == XRR_WARN_INFO, "C8 the grid is moved to its place: it says that it fits now");
    run(5000); CHECK(t_says == 2, "C9 once"); load(0, 0, 0); run(5000); CHECK(t_says == 2, "C10 a song whose grid fits: not a word");
    load(1, -50, 0); run(3000); CHECK(t_says == 3 && t_last.deck == 2 && strstr(t_words[0], " MS EARLY"), "C11 deck 2, lines before the kicks: \"%s\"", t_words[0]);
    int dn = t_dones; t_d[1].state = 1; run(1000); CHECK(t_dones == dn + 1, "C12 the song is gone: so is the word about it");
    load(1, 233, 0); run(3000); t_fresh = 0; CHECK(!strcmp(t_words[0], "BEAT GRID HALF A BEAT OFF") && strlen(t_words[1]) <= 62 && strstr(t_words[1], "SHIFT + MENU"), "C13 \"%s\": \"%s\"", t_words[0], t_words[1]);
    t_rule = 0; load(1, 233, 0); run(3000); CHECK(!strstr(t_words[1], "SHIFT") && strstr(t_words[1], "MENU: SNAP"), "C13b the keys are stock: \"%s\"", t_words[1]); t_rule = 1;
    load(1, 60, 400); run(3000); CHECK(!strncmp(t_words[0], "GRID ", 5) && strstr(t_words[0], " MS OFF FROM 3:") && strlen(t_words[0]) <= 28 && strlen(t_words[1]) <= 62, "C14 \"%s\": \"%s\"", t_words[0], t_words[1]);
    int s = t_says; load(0, 60, 0); t_d[0].wave = 0; t_reader = 1; run(90000); CHECK(t_says == s, "C15 the waveform is not there yet: it waits"); t_d[0].wave = 1; run(2000); CHECK(t_says == s + 1, "C16 and speaks when it is");
    load(0, 60, 0); t_d[0].wave = 0; t_reader = 0; run(70000); h = t_holds; run(20000); CHECK(t_says == s + 1 && t_holds == h, "C17 a song without one: it gives up, and asks no more");
    load(0, 60, 0); t_d[0].beats = 0; run(5000); CHECK(t_says == s + 1, "C18 no beat grid: nothing");
    t_ready = 1; load(0, 60, 0); run(3000); CHECK(!strncmp(t_words[1], "HOLD PUSH: moves it", 19) && strlen(t_words[1]) <= 62 && !t_turned, "R1 the player's knob is known, the deck stands: \"%s\", and nothing moves by itself", t_words[1]);
    t_grid = 1; run(200); CHECK(t_turned == 1 && abs(t_by + 60) <= 7 && !strncmp(t_words[0], "GRID MOVED ", 11) && strlen(t_words[0]) <= 28 && strlen(t_words[1]) <= 62, "R2 the knob is held, GRID ADJUST comes: the grid by %d ms, once: \"%s\": \"%s\"", t_by, t_words[0], t_words[1]);
    run(3000); CHECK(t_turned == 1 && !strcmp(t_words[0], "BEAT GRID FITS NOW") && !strcmp(t_words[1], "HOLD PUSH: done"), "R3 it listens again: fits (\"%s\")", t_words[0]); t_d[0].by += 40; run(3000); CHECK(t_turned == 1 && !strncmp(t_words[1], "TURN until", 10), "R4 the DJ turns too far: it says so, and does not turn against the hand (\"%s\")", t_words[1]);
    t_grid = 0; load(1, -50, 0); run(3000); CHECK(!strncmp(t_words[1], "DECK 2, then HOLD PUSH", 22) && strlen(t_words[1]) <= 62, "R5 the other deck: \"%s\"", t_words[1]); t_grid = 1; run(500); CHECK(t_turned == 1, "R6 GRID ADJUST for deck 1: deck 2's grid is not touched"); t_grid = 0; run(300); t_deck = 1; t_grid = 1; run(300); CHECK(t_turned == 2 && abs(t_by - 50) <= 7, "R7 DECK 2 and once more: by %d ms", t_by);
    t_grid = 0; run(3000); load(1, 60, 0); run(20000); t_grid = 1; run(500); CHECK(t_turned == 2, "R8 long after it was said a held knob is only that"); t_grid = 0; t_plays = 1; load(1, 60, 0); run(3000); CHECK(!strncmp(t_words[1], "HOLD PUSH, then TURN", 20), "R9 the deck plays: by hand (\"%s\")", t_words[1]); t_grid = 1; run(500); CHECK(t_turned == 2, "R10 and nothing moves"); t_grid = 0; t_plays = t_ready = t_deck = 0; t_d[1].state = 1; s = t_says - 1;
    t_ready = t_grid = t_plays = 0; load(0, 0, 0); t_d[0].slow = 160; run(3000); t_fresh = 0; CHECK(!strcmp(t_words[0], "BPM 128.57, GRID SAYS 128.37") && strstr(t_words[1], "rekordbox") && strlen(t_words[1]) <= 62 && t_last.grade == XRR_WARN_ATTENTION, "B1 the BPM is wrong, it says which it is: \"%s\": \"%s\"", t_words[0], t_words[1]);
    t_ready = t_grid = 1; h = t_turned; run(1000); CHECK(t_turned == h, "B2 and a held knob moves nothing then"); t_ready = t_grid = 0; t_d[0].slow = 0; run(3000); CHECK(said("BEAT GRID FITS NOW"), "B3 the right BPM: it fits");
    s = t_says - 1; CHECK(!t_held, "C19 every waveform was given back"); t_on = 0; run(1000); CHECK(!g_b && !g_ms, "C20 off: its memory is free");
    t_bad = "x"; t_on = 1; load(0, 60, 0); h = t_holds; run(5000); CHECK(t_says == s + 1 && t_holds == h, "C21 another firmware: it does nothing");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
