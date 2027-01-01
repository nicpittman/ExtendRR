/* host_deckdemo_test.c -- ExtendRR: the songs of the deck demo (src/mods/deckdemo/dd_play.c, dd_song.c) with the real deckc/dc_sync.c, on an
 * engine and two decks that are only numbers. Do they come in on the bar and stay there? Is the volume always 0, and does
 * nobody ever ask for a way out? What happens to a song that cannot be used, that ends, and when deck 1 goes on to another?
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../src/mods/decks/xd_int.h"
#include "../src/platform/decks.h"
#include "../src/platform/media.h"

/* the race check: a volatile that is read or written whole is no race here (as in host_decks_test.c) */
#define TV(n) void __tsan_volatile_read##n(void *p) { (void)p; } void __tsan_volatile_write##n(void *p) { (void)p; } void __tsan_unaligned_volatile_read##n(void *p) { (void)p; } void __tsan_unaligned_volatile_write##n(void *p) { (void)p; }
TV(1) TV(2) TV(4) TV(8) TV(16)
static int checks, fails;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; if (!ok_) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct { double us; double beat; int play[2]; uint32_t bpm, song; int ways_in, ways, refuse; } W;
static volatile int g_need;              /* the reading thread asks for it too */
static struct { pthread_mutex_t m; char t[200000]; size_t n; } L = { PTHREAD_MUTEX_INITIALIZER, "", 0 };        /* two threads write the log */
static int logged(const char *what) { pthread_mutex_lock(&L.m); int y = !!strstr(L.t, what); pthread_mutex_unlock(&L.m); return y; }
static struct ex { int state, why, mt; double pos; int32_t tempo, bend, bend_now; double bend_at, load_at; uint32_t gen, len, bpm; float vol, most; int moved; double play_at; } X[2];
static int g_bad_song = -1, g_started;
long xrr_now_ms(void) { return (long)(W.us / 1000); }
int64_t xd_clock(void) { return (int64_t)W.us; }
void xrr_log(const char *f, ...)
{
    va_list a; va_start(a, f); pthread_mutex_lock(&L.m);
    if (L.n < sizeof L.t - 1000) { int k = vsnprintf(L.t + L.n, 900, f, a); L.n += (size_t)(k < 0 ? 0 : k > 899 ? 899 : k); L.t[L.n++] = '\n'; L.t[L.n] = 0; }
    pthread_mutex_unlock(&L.m); va_end(a);
}
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_set_affinity(unsigned long m) { return m == 2 ? 0 : -1; }
int xrr_thread_io_low(void) { return 0; }
int rrp_file_stat(const char *p, struct rrp_fst *o) { struct stat s; if (stat(p, &s)) return -1; memset(o, 0, sizeof *o); o->size = s.st_size; return 0; }
int rrp_deck_path(int d, char *p, size_t n) { snprintf(p, n, "/s/own%d.mp3", d); return 0; }
void xd_real_deck(int d, struct xd_real *o) { memset(o, 0, sizeof *o); o->needs = d == 0 && g_need; }
int xd_start(int n) { if (n && W.refuse) return W.refuse; g_started = n; for (int x = 0; x < 2 && n; x++) { memset(&X[x], 0, sizeof X[x]); X[x].state = XD_EMPTY; X[x].vol = 1; } return 0; }
int xd_ways(int w) { (void)w; W.ways++; return 0; }
int xd_out(int x, int w) { (void)x; (void)w; W.ways++; return 0; }
int xd_ways_in(void) { return W.ways_in; }
void xd_power_tick(long n) { (void)n; }
void xd_power(struct xd_power *o) { memset(o, 0, sizeof *o); o->seconds = 3; o->idle[0] = 380; o->left = 415; }
int xd_load_song(int x, const char *p, const struct xd_info *a) { struct ex *e = &X[x]; if (e->state == XD_PLAYING) return XD_W_BUSY; uint32_t g = e->gen + 1; float v = e->vol; memset(e, 0, sizeof *e); e->gen = g; e->vol = v; e->state = XD_LOADING; e->load_at = W.us; e->bpm = a ? a->bpm_x100 : 0; e->len = 420u * XD_RATE; e->why = a && g_bad_song == (int)a->id ? XD_W_FORMAT : 0; (void)p; return 0; }
int xd_eject(int x) { X[x].state = XD_EMPTY; return 0; }
int xd_play(int x, int on) { struct ex *e = &X[x]; if (on && e->state == XD_READY) { e->state = XD_PLAYING; e->play_at = W.us + 3000; } if (!on && e->state == XD_PLAYING) e->state = XD_READY; return 0; }
int xd_seek(int x, int32_t p) { X[x].pos = p; X[x].play_at = W.us + 35000; X[x].moved = 1; return 0; }          /* 35 ms until its sound is there */
int xd_bend(int x, int32_t b) { X[x].bend = b; X[x].bend_at = W.us + 120000; return 0; }                        /* the ring is played first */
int xd_tempo(int x, int32_t t) { X[x].tempo = t; return 0; }
int xd_master_tempo(int x, int on) { X[x].mt = on; return 0; }
int xd_volume(int x, float v) { X[x].vol = v; if (v > X[x].most) X[x].most = v; return 0; }
int xd_get(int x, struct xd_info *o) { struct ex *e = &X[x]; memset(o, 0, sizeof *o); o->state = (uint8_t)e->state; o->why = (uint8_t)e->why; o->gen = e->gen; o->len = e->len; o->pos = (int32_t)e->pos; o->tempo = e->tempo; o->bpm_x100 = e->bpm; o->loaded = 1000; o->master_tempo = (uint8_t)e->mt; return 0; }
int xd_where(int x, int32_t *p) { *p = (int32_t)X[x].pos; return X[x].state == XD_PLAYING && W.us >= X[x].play_at; }
#include "../src/mods/telemetry/tele_read.h"
static int g_known_asked; int tele_known(void) { g_known_asked++; return 1; } int tele_mix(struct tele_mix *o) { memset(o, 0, sizeof *o); o->cross = 640; return 0; }
#include "../src/mods/deckc/dc_song.h"
int dc_room_known(void) { return 1; }
void dc_room_get(int d, struct dc_room *o) { memset(o, 0, sizeof *o); o->plays = W.play[d]; o->loaded = 1; o->level = d ? 100 : 256; o->song = W.song + (unsigned)d; o->bpm = W.bpm; }
int dc_room_beat(int d, int32_t t, int64_t *q, uint32_t *bar) { (void)t; if (!W.play[d]) return -1; *q = (int64_t)(W.beat * 65536); *bar = (uint32_t)((int64_t)floor(W.beat) % 4) + 1; return 0; }
#include "../src/mods/decktest/dt_songs.h"
static char g_dir[200]; static int g_songs = 4;
static const uint32_t BPM[4] = { 12700, 12345, 6350, 9000 };
static const int BY[4] = { 37, -52, 0, 0 };           /* ms the DJ moved the beats by with GRID ADJUST: the first is at 230 with them, in every song */
int dt_songs(struct dt_pick *o, int most, uint32_t bpm) { (void)bpm; int n = g_songs < most ? g_songs : most; for (int i = 0; i < n; i++) { memset(&o[i], 0, sizeof o[i]); o[i].kind = 2; o[i].id = 100u + (unsigned)i; o[i].bpm_x100 = BPM[i]; o[i].secs = 420; snprintf(o[i].title, sizeof o[i].title, "Song %d", i); snprintf(o[i].path, sizeof o[i].path, "/stick/Contents/song%d.mp3", i); snprintf(o[i].anlz, sizeof o[i].anlz, "%s/%d/ANLZ0000.DAT", g_dir, i); strcpy(o[i].key, "8A"); } return n; }
const struct dt_pick *dt_song_turn(const struct dt_pick *p, int n, int turn) { return &p[turn % n]; }
#define pthread_attr_setstacksize(a, n) ((void)(a), (void)(n), 0)          /* the host's threads need more */
#include "../src/mods/deckdemo/dd_song.c"
#undef STEP_MS
#include "../src/mods/deckdemo/dd_play.c"
#include "../src/mods/practice/bm_grid.c"

static void be4(FILE *f, uint32_t v, int n) { while (n--) fputc((int)(v >> 8 * n & 255), f); }
static void files(int i, int damaged)                    /* a song of 7 minutes: 889 beats at 127 BPM, 63,000 columns */
{
    char p[300], path[64]; snprintf(path, sizeof path, "/Contents/song%d.mp3", i); uint32_t n = (uint32_t)strlen(path) + 1, beats = 420 * BPM[i] / 6000, cols = 63000;
    snprintf(p, sizeof p, "%s/%d", g_dir, i); mkdir(p, 0700);
    for (int ex = 0; ex < 2; ex++) {
        uint32_t body = ex ? 24 + 3 * cols : 24 + 8 * beats, pp = 16 + 2 * n; snprintf(p, sizeof p, "%s/%d/ANLZ0000.%s", g_dir, i, ex ? "2EX" : "DAT"); FILE *f = fopen(p, "wb");
        fwrite("PMAI", 1, 4, f); be4(f, 28, 4); be4(f, 28 + pp + body, 4); for (int k = 0; k < 4; k++) be4(f, 0, 4);
        fwrite("PPTH", 1, 4, f); be4(f, 16, 4); be4(f, pp, 4); be4(f, 2 * n, 4); for (uint32_t k = 0; k < n; k++) be4(f, (uint8_t)path[k], 2);
        fwrite(ex ? "PWV7" : "PQTZ", 1, 4, f); be4(f, 24, 4); be4(f, body, 4);
        if (ex) { be4(f, 3, 4); be4(f, cols, 4); be4(f, 0, 4); } else { be4(f, 0, 4); be4(f, 8, 2); be4(f, (uint16_t)BY[i], 2); be4(f, damaged == 1 ? 0xfffffff0u : beats, 4); }
        if (ex) for (uint32_t k = 0; k < cols * 3; k++) fputc((int)(k * 7 % 90), f);
        else for (uint32_t k = 0; k < beats; k++) { be4(f, k % 4 + 1, 2); be4(f, BPM[i], 2); be4(f, damaged == 2 && k == 40 ? 5 : (uint32_t)(230 - BY[i] + (int64_t)((uint64_t)k * 6000000 / BPM[i])), 4); }
        if (damaged == 3) fflush(f), ftruncate(fileno(f), 60);
        fclose(f);
    }
}
/* how far deck 3 + x is beside the room's bar, ms: from its real place, not from what the module believes */
static double beside(int x)
{
    struct ex *e = &X[x]; double beat = (e->pos / 44.1 - 230) * e->bpm / 6000000.0;
    if (e->mt && e->tempo) beat = ((e->pos - 1180.0 * e->tempo / 100000) / 44.1 - 230) * e->bpm / 6000000.0;
    double k = (double)W.bpm / (e->bpm * (1 + e->tempo / 100000.0)); k = k > 1.5 ? 2 : k < 0.7 ? 0.5 : 1;
    double off = beat * k - W.beat; off -= floor(off + 0.5);
    return off * 6000000.0 / W.bpm;
}
static void go(double ms)
{
    struct dc_look l;
    for (double end = W.us + ms * 1000; W.us < end; ) {
        W.us += 10000; W.beat += 10000.0 * W.bpm / 6e9 * (W.play[0] || W.play[1]);
        for (int x = 0; x < 2; x++) {
            struct ex *e = &X[x];
            if (W.us >= e->bend_at) e->bend_now = e->bend;
            if (e->state == XD_LOADING && W.us - e->load_at > 1200000) e->state = e->why ? XD_FAILED : XD_READY;
            if (e->state == XD_PLAYING && W.us >= e->play_at) { e->pos += 441 * (1 + e->tempo / 100000.0) * (1 + e->bend_now / 100000.0); if (e->pos >= e->len) e->state = XD_ENDED; }
            if (e->vol != 0 && e->state >= XD_READY) CHECK(0, "deck %d has a volume of %.2f", x + 3, e->vol);
        }
        if (dd_song_reading(0) || dd_song_reading(1)) usleep(300);       /* the reader is a real thread */
        room(xd_clock(), xrr_now_ms(), &l);
        for (int x = 0; x < 2; x++) step(x, &l, xrr_now_ms());
    }
}
static void fresh(double at_us) { dd_play_stop(); memset(&W, 0, sizeof W); g_need = 0; pthread_mutex_lock(&L.m); L.n = 0; L.t[0] = 0; pthread_mutex_unlock(&L.m); W.us = at_us; W.bpm = 12600; W.play[0] = 1; W.beat = 33.3; W.song = 7; memset(E, 0, sizeof E); memset(&S, 0, sizeof S); memset(&R, 0, sizeof R); R.ref = -1; xd_start(2); dd_play_want(4); X[0].vol = X[1].vol = 0; }

int main(void)
{
    struct dk_scene q; int f[2]; static struct dk_scene zero;
    snprintf(g_dir, sizeof g_dir, "%s/deckdemo-XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp"); if (!mkdtemp(g_dir)) return 1;
    for (int i = 0; i < 4; i++) files(i, 0);
    fresh(5e6); q = zero; pthread_mutex_lock(&dd_about_m); dd_play_scene(&q); pthread_mutex_unlock(&dd_about_m); CHECK(q.there[0] && q.there[1] && !q.song[2].loaded, "before the first step: two empty decks, drawn");
    go(12000);
    for (int x = 0; x < 2; x++) { CHECK(X[x].state == XD_PLAYING && E[x].time == DC_T_IN && fabs(beside(x)) < 3, "deck %d plays, %.1f ms beside the beat (%d)", x + 3, beside(x), E[x].time); CHECK(X[x].mt == 1, "with Master Tempo"); }
    double worst = 0; for (int i = 0; i < 1200; i++) { go(100); for (int x = 0; x < 2; x++) if (fabs(beside(x)) > worst) worst = fabs(beside(x)); } CHECK(worst < 6, "two minutes: at worst %.1f ms", worst);
    pthread_mutex_lock(&dd_about_m); q = zero; dd_play_scene(&q); const struct cdjv_deck *k = &q.song[2];
    CHECK(k->playing && k->nbeats == 889 && k->band_count == 63000 && k->have & CDJV_TITLE && !strcmp(k->title, "Song 0") && k->bpm_x100 > 12590 && k->bpm_x100 < 12610 && k->total_ms == 420000 && q.time[0] == DK_T_IN && !strcmp(k->key, "8A"), "the picture gets it: %u beats, %u columns, %u", k->nbeats, k->band_count, k->bpm_x100); pthread_mutex_unlock(&dd_about_m);
    dd_play_free(f); CHECK(f[0] == 38 && f[1] == 41, "what the processors have left: %d, %d", f[0], f[1]);
    W.bpm = 13100; go(8000); CHECK(fabs(beside(0)) < 4 && fabs(beside(1)) < 4, "deck 1's tempo was moved: %.1f and %.1f ms", beside(0), beside(1));
    W.beat += 17.4; W.song = 9; go(12000); CHECK(fabs(beside(0)) < 4 && fabs(beside(1)) < 4 && E[0].time == DC_T_IN, "another song on deck 1: %.1f and %.1f ms", beside(0), beside(1));
    W.play[0] = 0; go(5000); CHECK(X[0].state == XD_PLAYING, "deck 1 stops: decks 3 and 4 run on"); W.play[0] = 1; W.beat = 100.7; go(12000); CHECK(fabs(beside(0)) < 4 && E[0].time == DC_T_IN, "it plays again: in time again, %.1f ms", beside(0));
    dd_play_want(3); go(500); CHECK(X[1].state == XD_EMPTY && X[0].state == XD_PLAYING && !dd_about[1].bands, "three decks: deck 4 is empty, its memory given back"); pthread_mutex_lock(&dd_about_m); q = zero; dd_play_scene(&q); CHECK(q.there[0] && !q.there[1], "and not drawn"); pthread_mutex_unlock(&dd_about_m);
    dd_play_want(4); go(12000); CHECK(X[1].state == XD_PLAYING && E[1].time == DC_T_IN, "four again: deck 4 comes back");
    X[0].pos = X[0].len - 44100; go(1500); CHECK(X[0].state != XD_PLAYING, "a song ends"); go(12000); CHECK(X[0].state == XD_PLAYING && E[0].song.id != 103 && E[0].time == DC_T_IN, "the next one, and not the one of 90 BPM that cannot be brought into time: %u, state %d, time %d, %.1f ms, sync %d, room %d, off %d", E[0].song.id, X[0].state, E[0].time, beside(0), E[0].s.st, E[0].l.room, E[0].off);
    g_bad_song = 100; fresh(9e6); go(15000); CHECK(X[0].state == XD_PLAYING && X[1].state == XD_PLAYING && logged("cannot be used"), "a song that cannot be used: the next one"); g_bad_song = -1;
    /* the clock of the player begins again at the other end after 36 minutes */
    fresh(2147483648.0 - 9e6); go(30000); CHECK(fabs(beside(0)) < 3 && fabs(beside(1)) < 3 && E[0].s.quiet_us < E[0].s.was_us + 1000000, "over the end of the 32 bit clock: %.1f and %.1f ms", beside(0), beside(1));
    W.bpm = 12100; go(9000); CHECK(fabs(beside(0)) < 4, "and it still follows: %.1f ms", beside(0));
    /* files that are not right */
    for (int d = 1; d < 4; d++) { files(0, d); files(1, d); fresh(3e6); go(9000); CHECK(X[0].state == XD_PLAYING && !dd_about[0].nbeats, "damaged file %d: it plays without beats", d); pthread_mutex_lock(&dd_about_m); q = zero; dd_play_scene(&q); pthread_mutex_unlock(&dd_about_m); }
    files(0, 0); files(1, 0);
    g_need = 1; g_songs = 0; fresh(4e6); go(6000); CHECK(X[0].state == XD_PLAYING && !E[0].named, "no library: the song of deck 1");
    g_songs = 4; fresh(4e6); g_need = 1; go(3000); CHECK(dd_song_reading(0) && X[0].state == XD_READY, "the player needs the stick: the files wait"); g_need = 0; for (int i = 0; i < 40; i++) usleep(5000); go(9000); CHECK(E[0].time == DC_T_IN, "and then it comes in");
    W.play[0] = W.play[1] = 0; fresh(4e6); W.play[0] = 0; go(9000); CHECK(X[0].state == XD_PLAYING && X[0].tempo == 0, "nobody plays: they run by themselves");
    W.ways_in = XD_PHONES; CHECK(dd_play_loud() && dd_play_start() == XD_W_BUSY, "somebody has a way out: not with us"); W.ways_in = 0;
    g_known_asked = 0; CHECK(!dd_play_start() && dd_play_cross() == 640 && dd_play_cross() == 640 && g_known_asked == 1, "the crossfader is read, and the player's code looked at only once"); while (dd_play_stop()) usleep(1000);
    CHECK(!dd_play_stop() && !g_started && X[0].state == XD_EMPTY && !dd_about[0].bands && !dd_about[1].marks, "the end: all given back");
    CHECK(!W.ways, "xd_ways and xd_out were never called");
    for (int i = 0; i < 4; i++) { char p[300]; snprintf(p, sizeof p, "%s/%d/ANLZ0000.DAT", g_dir, i); unlink(p); snprintf(p, sizeof p, "%s/%d/ANLZ0000.2EX", g_dir, i); unlink(p); snprintf(p, sizeof p, "%s/%d", g_dir, i); rmdir(p); } rmdir(g_dir);
    printf("RESULT %s (%d checks, %d failed)\n", fails ? "FAILED" : "ALL_PASS", checks, fails);
    return fails != 0;
}
