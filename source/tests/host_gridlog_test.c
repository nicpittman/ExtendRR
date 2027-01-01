/* host_gridlog_test.c -- ExtendRR: host test of what is written about the beat grids, and when (src/mods/phrases/gridlog.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player, the waveform's reader and the log are stand-ins; the thread and both methods are real. The song is a kick on every beat.
 */
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/syscall.h>
#define syscall(nr, id, t) ((void)(nr), (void)(id), (void)(t), 0L)
#define LOOK_MS  2
#define STILL_MS 30
#define GIVE_MS  400
#define QUIET_MS 250
#include "../src/mods/phrases/gridfit.c"
#include "../src/mods/phrases/gridlog.c"

static int fails, checks;
#define CHECK(c, ...) do { checks++; int ok_ = !!(c); fails += !ok_; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
enum { BEATS = 640, N = BEATS * 70 + 200 };              /* 128.57 BPM: a beat is 466.67 ms = 70 entries */
static uint8_t t_w[N * 3];
static pthread_mutex_t M = PTHREAD_MUTEX_INITIALIZER;
static struct { uint32_t state, id; int by, beats, wave, hand; } t_d[2]; static struct xd_info t_x[2];
static int t_debug, t_rec, t_plays, t_held, t_holds, t_lines, t_low, t_reader; static char t_log[40][768]; static const char *t_bad;
#define L(x) do { pthread_mutex_lock(&M); x; pthread_mutex_unlock(&M); } while (0)
int  xrr_cfg_on(const char *k, int def) { return !strcmp(k, "debug") ? t_debug : def; }
long xrr_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
void xrr_log(const char *f, ...) { va_list a; va_start(a, f); L(vsnprintf(t_log[t_lines++ % 40], 768, f, a)); va_end(a); }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
void xrr_thread_background(const char *w) { (void)w; L(t_low++); }
int  rrp_deck_rec(int d, uint32_t *s, int *kind, uint32_t *id) { L(*s = t_d[d].state; *kind = 3; *id = t_d[d].id); return 0; }
int  rrp_stock_records(void) { int r; L(r = t_rec); return r; }
int  rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { (void)d; *seen = 0; L(*o = ((struct rrp_transport){ 1000, 300000, t_plays })); return 0; }
int32_t dc_room_offset(int d) { int r; L(r = t_d[d].hand); return r; }
int  xd_get(int x, struct xd_info *o) { *o = t_x[x]; return 0; }
const char *cdjv_feed_check(void) { return t_bad; }
uint32_t cdjv_feed_grid(int d, struct cdjv_beat **to, uint32_t *room)
{
    uint32_t n; int by; L(n = (uint32_t)t_d[d].beats; by = t_d[d].by); if (!n) return 0;
    if (n > *room) { *to = realloc(*to, n * sizeof **to); *room = n; }
    for (uint32_t i = 0; i < n; i++) (*to)[i] = (struct cdjv_beat){ (uint32_t)((int64_t)i * 1400 / 3 + 200 + by), (uint8_t)(i % 4 + 1), { 0, 0, 0 } };
    return n;
}
int  xrr_wave_hold(int d, struct xrr_wave_bands *o) { int w; L(w = t_d[d].wave; t_holds++; t_held += w); if (!w) return -1; *o = (struct xrr_wave_bands){ t_w, N, 200, 1 }; return 0; }
void xrr_wave_release(void) { L(t_held--); }
int  xrr_wave_reading(int d) { (void)d; return 0; }
int  xrr_wave_reader(void) { return t_reader; }
static void run(int ms) { for (long e = xrr_now_ms() + ms; xrr_now_ms() < e;) { xrr_gridlog_tick(xrr_now_ms()); usleep(1000); } }
static void load(int d, int by, int hand) { static uint32_t id = 100; L(t_d[d].state = 18; t_d[d].id = ++id; t_d[d].by = by; t_d[d].hand = hand; t_d[d].beats = BEATS; t_d[d].wave = 1); }
static int holds(void) { int n; L(n = t_holds); return n; }
static int lines(void) { int n; L(n = t_lines); return n; }
static const char *last(void) { static char s[768]; L(memcpy(s, t_log[(t_lines + 39) % 40], 768)); printf("INFO %s\n", s); return s; }
static int wait_for(int n) { for (int k = 0; k < 200 && lines() < n; k++) run(20); return lines() == n; }
int main(void)
{
    const char *s; char song[24] = "", again[24] = "";
    for (int b = 0; b < BEATS; b++) for (int i = 0, a = 90; i < 25; i++, a = a * 92 / 100) t_w[(b * 70 + 30 + i) * 3] = (uint8_t)a;       /* the first kick at entry 30 = 200 ms */
    struct bm_beat *x = malloc(BEATS * sizeof *x); for (uint32_t i = 0; i < BEATS; i++) x[i] = (struct bm_beat){ (uint16_t)(i % 4 + 1), 12857, i * 1400 / 3 + 160 };
    load(0, 60, 0); run(100); xrr_gridlog_beats(2, x, BEATS, 0); xrr_gridlog_bands(2, t_w, N);
    CHECK(!t_lines && !t_low && !t_holds && !g_in[2].ms, "G1 debug = off: no thread, nothing is read, copied or written");
    t_debug = 1; CHECK(wait_for(1) && t_low == 1, "G2 debug = on: one line, from a thread that only gets idle time"); s = last();
    CHECK(strstr(s, "GRIDLOG deck 1 song ") == s && strstr(s, "640 beats at 128.57, moved by hand 0 ms") && strstr(s, "check: move -") && strstr(s, "line: move -") && strstr(s, ", sure, by itself yes") && strlen(s) < 600, "G3 what each would do, and how sure");
    sscanf(s, "GRIDLOG deck 1 song %8s", song); run(120); CHECK(lines() == 1, "G4 once for a load");
    load(1, 60, -12); CHECK(wait_for(2), "G5 the same song on deck 2, moved by hand"); s = last(); sscanf(s, "GRIDLOG deck 2 song %8s", again);
    CHECK(strlen(song) == 8 && !strcmp(song, again) && strstr(s, "by hand -12 ms") && strstr(s, "by itself no"), "G6 the same number; a grid the DJ moved is left alone");
    CHECK(wait_for(3) && !strncmp(s = last(), "GRIDLOG so far: 2 loads, 2 measured, 1 songs;", 45) && strstr(s, "both move the same 2, sure 2, by itself 1"), "G7 all decks stand: the sums"); run(400); CHECK(lines() == 3, "G8 once");
    L(t_plays = 1); load(0, 0, 0); CHECK(wait_for(4) && strstr(s = last(), "check: fits | line: fits") && strstr(s, "by itself no"), "G9 a grid that fits"); run(400); CHECK(lines() == 4, "G10 while a deck plays there are no sums");
    L(t_rec = 1); load(0, 60, 0); run(150); int h = holds(); run(100); CHECK(lines() == 4 && holds() == h, "G11 the player records: nothing is measured"); L(t_rec = 0); CHECK(wait_for(5), "G12 and after it the song that is still there"); last();
    L(t_rec = 1); load(0, 60, 0); run(60); L(t_d[0].state = 1); run(60); L(t_rec = 0); run(60); CHECK(lines() == 5, "G13 one that came and went while it recorded: no line");
    L(t_d[1].state = 7); load(0, 60, 0); run(100); CHECK(lines() == 5, "G14 the other deck loads: it waits"); L(t_d[1].state = 1); CHECK(wait_for(6), "G15 and measures then"); last();
    xrr_gridlog_beats(2, x, BEATS, 37); xrr_gridlog_bands(2, t_w, N); CHECK(wait_for(7) && !strncmp(s = last(), "GRIDLOG deck 3 song ", 20) && strstr(s, "by hand 37 ms") && strstr(s, "line: move +4") && strstr(s, song), "G16 deck 3: its line, with the same number");
    xrr_gridlog_beats(3, x, BEATS, 0); xrr_gridlog_bands(3, t_w, N); CHECK(wait_for(8) && !strncmp(last(), "GRIDLOG deck 4 ", 15), "G17 deck 4 as well");
    xrr_gridlog_beats(2, x, BEATS, 0); xrr_gridlog_beats(2, x, BEATS, 0); xrr_gridlog_beats(4, x, BEATS, 0); xrr_gridlog_beats(1, x, BEATS, 0); xrr_gridlog_bands(4, t_w, N); run(60); CHECK(lines() == 8, "G18 beats without a waveform: no line, no deck that is not there");
    t_x[0].state = XD_LOADING; load(0, 60, 0); run(100); CHECK(lines() == 8, "G19 an extra deck loads: it waits"); t_x[0].state = 0; CHECK(wait_for(9), "G20 and measures then");
    load(1, 0, 0); L(t_d[1].beats = 0); CHECK(wait_for(10) && !strcmp(last(), "GRIDLOG deck 2: no beat grid"), "G21 a song without beats is said once"); run(500); CHECK(lines() == 10, "G22 and only once");
    L(t_plays = 0); CHECK(wait_for(11), "G23 the sums again"); s = last(); CHECK(strstr(s, "10 loads, 8 measured, 1 songs") && strstr(s, "1 it recorded") && strstr(s, "1 no beats"), "G24 with what was left out, and why");
    load(0, 60, 0); wait_for(12); t_debug = 0; run(100); for (int k = 0; k < 500 && GET(g_runs); k++) usleep(2000);
    CHECK(!GET(g_runs) && lines() == 13 && !strncmp(last(), "GRIDLOG so far: ", 16) && !g_b && !g_ms && !t_held, "G25 debug goes off: the sums, the thread is gone, its memory is free, every waveform given back");
    int bad = 0; for (int k = 0; k < 40; k++) bad += strstr(t_log[k], "not ") || strstr(t_log[k], "NOT ") || strstr(t_log[k], "FAIL"); CHECK(!bad, "G25b no line looks like a fault to the log (LOG_FAULTS in xrr_core.c)");
    t_bad = "x"; t_debug = 1; run(100); CHECK(lines() == 14 && strstr(last(), "GRIDLOG_REFUSED") && !GET(g_runs), "G26 another firmware: it says so once and does nothing");
    free(x); for (int d = 0; d < DECKS; d++) { free(g_in[d].ms); free(g_in[d].bands); }
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
