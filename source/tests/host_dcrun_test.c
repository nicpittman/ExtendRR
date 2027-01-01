/* host_dcrun_test.c -- ExtendRR: deck C with all its threads at once (deckc.c, dc_keys.c, dc_song.c, dc_show.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For the race checker first of all: the thread that keeps it in time, the one that reads the song's files, the player's keys,
 * the menu's thread that draws and loads, the deck test's calls, and the poll thread that switches it on and off, without rest.
 * The engine is a stand-in here; the real one runs with its own threads in host_decks_test.c. Then the promises: in "headphones"
 * nobody ever asks for a way to the speakers, and "off" leaves no thread and no hook.
 */
#if !defined(__ARM_NEON)
#include <stdio.h>
int main(void) { printf("RESULT ALL_PASS (0 checks: the extra decks' code is for ARM with NEON)\n"); return 0; }
#else
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "../src/mods/browse/browse_int.h"
#define DL_ON_MOST 4000                          /* a loop is left after 4 s of calm each time; that it waits longer after a bad try: host_dcladder_test.c */
#include "../src/mods/deckc/deckc_int.h"
#include "../src/ask/menu.h"
#include "../src/platform/input.h"
#include "../src/platform/stockui.h"
/* deckc.c is in here; its other files are built beside it, with the player's 32-bit numbers as they are (no address is kept in one) */
static int fails, checks;
#define CHECK(c, msg) do { checks++; if (c) printf("PASS %s\n", msg); else { fails++; printf("FAIL %s\n", msg); } fflush(stdout); } while (0)
#include "host_dcrun_clock.h"
static int t_mt_said[2];                         /* the log's lines for MASTER TEMPO of deck 3: off, on */
static int t_load_said[2];
void xrr_log(const char *f, ...) { char b[400]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); if (!strncmp(b, "MASTER_TEMPO deck 3: o", 22)) __atomic_add_fetch(&t_mt_said[!strcmp(b + 21, "on")], 1, __ATOMIC_SEQ_CST);
    if (!strncmp(b, "DECKC_LOAD_TIME deck=", 21)) __atomic_add_fetch(&t_load_said[b[21] == '4'], 1, __ATOMIC_SEQ_CST);
    if (getenv("DCRUN_TRACE")) fprintf(stderr, "[DCRUN-TRACE] %s\n", b); }
/* Words that threads share on purpose are volatile (tools/test_host.sh, tsan-distinguish-volatile) */
#define TV(n) void __tsan_volatile_read##n(void *p) { (void)p; } void __tsan_volatile_write##n(void *p) { (void)p; } void __tsan_unaligned_volatile_read##n(void *p) { (void)p; } void __tsan_unaligned_volatile_write##n(void *p) { (void)p; }
TV(1) TV(2) TV(4) TV(8) TV(16)
#include "../src/mods/deckc/deckc.c"
#include "../src/mods/deckc/dc_orders.c"
#include "../src/mods/deckc/dc_relief.c"
#include "../src/mods/deckc/dc_box.h"
#include "../src/mods/decks/deck_scene.h"

static unsigned rnd(unsigned *s) { *s = *s * 1103515245u + 12345u; return *s >> 8; }
static volatile int g_stop, g_moves[5];

/* ---- the core ---- */
static pthread_mutex_t t_m = PTHREAD_MUTEX_INITIALIZER;
static char t_set[16] = "off", t_test[16] = "off", t_load[16] = "off", t_fader[16] = "left"; static int t_offs; static volatile int t_vinyl;
static void set_fader(const char *v) { pthread_mutex_lock(&t_m); snprintf(t_fader, sizeof t_fader, "%s", v); pthread_mutex_unlock(&t_m); }
static void set(const char *v) { pthread_mutex_lock(&t_m); snprintf(t_set, sizeof t_set, "%s", v); pthread_mutex_unlock(&t_m); }
static char t_stock[8] = "strip"; static void set_stock(const char *v) { pthread_mutex_lock(&t_m); snprintf(t_stock, sizeof t_stock, "%s", v); pthread_mutex_unlock(&t_m); }
static char t_decks[16] = "3 decks"; static void set_decks(int n) { pthread_mutex_lock(&t_m); snprintf(t_decks, sizeof t_decks, "%d decks", n); pthread_mutex_unlock(&t_m); }
static volatile int t_auto[2], t_busy;           /* the settings automix and radio; Automix still has the decks */
int xrr_cfg(const char *k, char *o, size_t n)
{
    pthread_mutex_lock(&t_m); const char *v = !strcmp(k, "deckc") ? t_set : !strcmp(k, "deckc_stock") ? t_stock : !strcmp(k, "decktest") ? t_test : !strcmp(k, "headroom") ? t_load : !strcmp(k, "deckc_fader") ? *t_fader ? t_fader : NULL : !strcmp(k, "deckc_hand") ? (char *)"tap" : !strcmp(k, "deckc_decks") ? t_decks : !strcmp(k, "deckc_vinyl") ? t_vinyl ? "both sides" : "this side" : !strcmp(k, "automix") ? t_auto[0] ? "on" : "off" : !strcmp(k, "radio") ? t_auto[1] ? "on" : "off" : NULL;
    if (v) snprintf(o, n, "%s", v);
    pthread_mutex_unlock(&t_m); return v != NULL;
}

static volatile int t_teach_on;
static volatile int t_mods = 1;
static volatile int t_cueoff;
int rrp_deck_status(int d, struct rrp_status *o) { (void)d; memset(o, 0, sizeof *o); return RRP_TR_CODE; }
int xrr_cfg_on(const char *k, int def) { return !strcmp(k, "mods") ? t_mods : !strcmp(k, "deckc_cueoff") ? t_cueoff : !strcmp(k, "deckc_teach") ? t_teach_on : !strcmp(k, "automix") ? t_auto[0] : !strcmp(k, "radio") ? t_auto[1] : def; }
int xrr_automix_deck(int d) { (void)d; return t_busy; }
int xrr_cfg_set(const char *k, const char *v) { if (!strcmp(k, "deckc_teach")) t_teach_on = strcmp(v, "off") != 0; if (!strcmp(k, "automix") || !strcmp(k, "radio")) t_auto[*k == 'r'] = strcmp(v, "off") != 0; if (!strcmp(k, "deckc_decks")) set_decks(v[0] == '4' ? 4 : 3); if (!strcmp(k, "deckc")) { set(v); __atomic_add_fetch(&t_offs, 1, __ATOMIC_SEQ_CST); } return 0; }
int xrr_mods_on(void) { return t_mods; }
static volatile int t_computer; int rrp_computer_mode(void) { return t_computer; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_io_low(void) { return 0; }
int xrr_thread_set_affinity(unsigned long m) { (void)m; return 0; }
static xrr_onkey_fn t_key;
int xrr_onkey_install(void) { return 0; }
int xrr_onkey_claim(xrr_onkey_fn f) { t_key = f; return 0; }
/* LISTEN has CUE/LOOP CALL > in our list (../src/ask/listen.h): 0 = the list is not there, 1 = the key is held, 2 = a short press */
static int t_listen;
int xrr_listen_waits(int *w, unsigned id, unsigned ch, unsigned op, int sh) { (void)ch; (void)sh; if (id != RRP_KEY_CALLNEXT) return 0; if (op == RRP_OP_DOWN) return *w = t_listen != 0; if (!*w) return 0; *w = 0; return t_listen; }

/* ---- the engine: one song, its states, and what was asked of the mixer ---- */
static pthread_mutex_t e_m = PTHREAD_MUTEX_INITIALIZER;
static struct { struct xd_info i; int on, ways, want; int64_t at, ready; int32_t to, bend; double part; int bad, cycles, loads, plays; uint32_t gap; float fader, vol; int heard, jumps; int hold, hold_want; int32_t hold_at; int64_t hold_by; } X_[DC_OURS];         /* one for deck 3, one for deck 4 */
#define X X_[0]
#define E_IN pthread_mutex_lock(&e_m)
#define E_OUT pthread_mutex_unlock(&e_m)
static void h_drop(int x), h_new(int x);
static volatile int t_tight, t_cut, t_nomem;     /* t_tight: two songs do not fit */
static volatile int t_noloop, t_round = 1000, t_mb = 200;  /* there is no emergency loop to go into; one round, ms; memory */
static void e_run(int x)                          /* e_m is held */
{
    int64_t now = xd_clock();
    if (X_[x].i.state == XD_LOADING && now > X_[x].ready) { X_[x].i.state = (t_tight && X_[!x].i.state >= XD_LOADING) || X_[x].i.id == 13 ? XD_FAILED : XD_READY; X_[x].i.why = X_[x].i.id == 13 ? XD_W_FORMAT : X_[x].i.state == XD_FAILED ? XD_W_MEMORY : 0; X_[x].i.len = 200 * XD_RATE; X_[x].i.loaded = 1000; }
    if (X_[x].i.state == XD_PLAYING) { double go = (double)(now - X_[x].at) * 0.0441 * (100000 + X_[x].i.tempo + X_[x].bend) / 100000 + X_[x].part; X_[x].i.pos += (int32_t)go; X_[x].part = go - (int32_t)go; if (X_[x].i.pos > (int32_t)X_[x].i.len) X_[x].i.state = XD_ENDED; }
    if (X_[x].hold && X_[x].i.pos >= X_[x].hold_at) { if (X_[x].hold_want == XD_AT_END) X_[x].hold = 0; else { X_[x].i.pos -= t_round * 441 / 10; X_[x].hold++; } }
    if (X_[x].hold && X_[x].hold_want == XD_NOW && now > X_[x].hold_by) X_[x].hold = 0;
    X_[x].at = now; X_[x].i.out = (uint8_t)X_[x].want;
}
int xd_hold(int x) { E_IN; e_run(x); int rc = t_noloop & 1 << x ? XD_W_NOT_YET : X_[x].i.state != XD_PLAYING ? XD_W_BUSY : XD_OK; if (!rc && !X_[x].hold) { X_[x].hold = 1; X_[x].hold_want = XD_STAY; X_[x].hold_at = X_[x].i.pos; X_[x].i.pos -= t_round * 441 / 10; if (X_[x].i.pos < 0) X_[x].i.pos = 0; } E_OUT; return rc; }
int xd_hold_on(int x, struct xd_hold_look *o) { E_IN; e_run(x); const int on = X_[x].hold; E_OUT; if (o) *o = (struct xd_hold_look){ on ? 64 : 0, on, on ? t_round : 0 }; return on != 0; }
int xd_hold_go(int x, int how) { E_IN; e_run(x); const int on = X_[x].hold; if (on && X_[x].hold_want != XD_NOW) { X_[x].hold_want = how; X_[x].hold_by = xd_clock() + 200000; } E_OUT; return on ? XD_OK : XD_W_BUSY; }
static volatile int t_less; void xd_hold_less(int x) { __atomic_fetch_or(&t_less, 1 << x, __ATOMIC_SEQ_CST); }
static int loads(void) { E_IN; int n = X.loads; E_OUT; return n; }                   /* the song is loaded on another thread */
static int room_has(int x) { E_IN; int r = X_[x].i.state == XD_PLAYING && X_[x].want & XD_MIX && X_[x].fader > 0; E_OUT; return r; }
             /* a deck was taken away while it still had its song: the engine would cut it and keep the memory */
int xd_start(int n)
{
    if (n > 1 && t_nomem) return XD_W_MEMORY;
    E_IN; if (n && !X.on) X.cycles++;
    for (int x = 0; x < DC_OURS; x++) {
        const int on = n > x;
        if (!on && n && X_[x].on && X_[x].i.state != XD_EMPTY) t_cut++;
        if (n && x && on == X_[x].on) continue;
        if (n && !x && n > 1 && X.on) continue;          /* deck 4 comes beside it: nothing of deck 3 changes */
        if (n == 1 && !x && X_[1].on) { X_[1].on = 0; X_[1].want = 0; if (X_[1].i.state != XD_EMPTY) t_cut++; X_[1].i.state = XD_OFF; break; }
        X_[x].on = on; if (!on) X_[x].want = 0;
        memset(&X_[x].i, 0, sizeof X_[x].i); X_[x].i.state = on ? XD_EMPTY : XD_OFF;
    }
    if (!n) X.ways = 0;
    E_OUT; return XD_OK;
}
int xd_ways(int w) { E_IN; X.ways = w; X.want &= w; X_[1].want &= w; E_OUT; return XD_OK; }
int xd_ways_in(void) { E_IN; int w = X.ways; E_OUT; return w; }
int xd_out(int x, int w) { E_IN; int rc = w & ~X.ways ? XD_W_OFF : XD_OK; if (rc) { if (w & (XD_DECK1 | XD_DECK2 | XD_MIX)) X_[x].bad++; } else X_[x].want = w; E_OUT; return rc; }
int xd_fader(int x, float v) { E_IN; if (v > X_[x].fader + .2f || (v && v < X_[x].fader - .2f)) X_[x].jumps++; X_[x].fader = v; if (v > 0 && X_[x].want & XD_MIX && X_[x].i.state == XD_PLAYING) X_[x].heard++; E_OUT; return 0; }
int xd_squeezed(int x) { return 1000; }
int xd_get(int x, struct xd_info *o) { E_IN; e_run(x); *o = X_[x].i; E_OUT; return 0; }
int xd_where(int x, int32_t *p) { E_IN; e_run(x); *p = X_[x].i.pos; int r = X_[x].i.state == XD_PLAYING; E_OUT; return r; }
int xd_load_song(int x, const char *path, const struct xd_info *a) { E_IN; X_[x].hold = 0; if (!X_[x].on || strncmp(path, "/", 1)) { E_OUT; return XD_W_OFF; } int w = X_[x].want; h_new(x); X_[x].i = *a; X_[x].want = w; X_[x].i.state = XD_LOADING; X_[x].i.gen = (uint32_t)++X_[x].loads; X_[x].ready = xd_clock() + 30000; E_OUT; return 0; }
int xd_eject(int x) { E_IN; h_new(x); X_[x].hold = 0; memset(&X_[x].i, 0, sizeof X_[x].i); X_[x].i.state = X_[x].on ? XD_EMPTY : XD_OFF; E_OUT; return 0; }
int xd_play(int x, int on) { E_IN; e_run(x); if (on && (X_[x].i.state == XD_READY || X_[x].i.state == XD_ENDED)) { X_[x].i.state = XD_PLAYING; X_[x].plays++; } if (!on && X_[x].i.state == XD_PLAYING) X_[x].i.state = XD_READY; if (!on && X_[x].hold) { X_[x].hold = 0; X_[x].i.pos = X_[x].hold_at; } E_OUT; return 0; }
int xd_seek(int x, int32_t p) { E_IN; e_run(x); h_drop(x); X_[x].hold = 0; X_[x].i.pos = p; E_OUT; return 0; }
int xd_bend(int x, int32_t t) { E_IN; e_run(x); X_[x].bend = t; E_OUT; return 0; }
int xd_tempo(int x, int32_t t) { E_IN; e_run(x); X_[x].i.tempo = t; E_OUT; return 0; }
int xd_master_tempo(int x, int on) { E_IN; X_[x].i.master_tempo = (uint8_t)on; E_OUT; return 0; }
int xd_volume(int x, float v) { E_IN; X_[x].vol = v; E_OUT; return 0; }
void xd_worker_prio(void) { }
int xd_mem_left_mb(void) { return t_mb; }
static uint32_t t_gap;
static uint32_t t_late;
static volatile int t_least;                     /* of the blocks that wait; 0 = nobody says */
void xd_look(struct xd_diag *o) { memset(o, 0, sizeof *o); o->late = __atomic_exchange_n(&t_late, 0, __ATOMIC_SEQ_CST); o->tempo_least[0] = o->tempo_least[1] = 9999; o->gap_us = (uint32_t)__atomic_exchange_n(&t_gap, 1600, __ATOMIC_SEQ_CST); o->blocks = t_least ? 100 : 0; o->least = (uint32_t)t_least; }
static volatile int t_copies, t_needs, t_alone;            /* deck 1 is short of sound; it plays from memory, its stick is gone (3 = KEEP_ALONE) */
void xd_real_deck(int d, struct xd_real *o) { memset(o, 0, sizeof *o); o->ahead = -1; o->needs = d == 0 && t_needs; }
int xrr_keep_state(int d) { return d == 0 && t_alone ? 3 : d == 1 && t_copies; }
static int beats_here(void) { struct cdjv_deck k; memset(&k, 0, sizeof k); dc_song_pin(0, &k); int n = (int)k.nbeats; dc_song_unpin(); return n; }
static volatile int t_left = 500; static int t_sec; static long t_tick;            /* one thread at a time: deck C's own */
void xd_power_tick(long now) { if (now - t_tick > 60) { t_tick = now; __atomic_add_fetch(&t_sec, 1, __ATOMIC_SEQ_CST); } }
void xd_power(struct xd_power *o) { memset(o, 0, sizeof *o); o->seconds = __atomic_load_n(&t_sec, __ATOMIC_SEQ_CST); o->left = t_left; }

#include "host_dcrun_hop.h"

/* ---- the player's decks: deck 1 plays, deck 2 is somewhere ---- */
int dc_room_known(void) { return 1; }
static int t_level[2] = { 256, 0 }, t_plays[2] = { 1, 0 };
static int t_gaps;                               /* so often a deck that plays was seen as empty while it was being read */
static int t_bpm = 12800; static volatile int t_grid = 1;          /* the beats of the deck asked for are known */
static volatile int t_itself; static volatile unsigned t_rec = 40;            /* deck 1 has this song, deck 2 the next one */
void dc_room_get(int d, struct dc_room *o) { int was = DS.room[d].loaded; memset(o, 0, sizeof *o); if (was && !DS.room[d].loaded) t_gaps++; o->loaded = 1; o->song = ((t_rec + (uint32_t)d) ^ 2u << 28) | 1u << 31; o->plays = __atomic_load_n(&t_plays[d], __ATOMIC_SEQ_CST); o->level = __atomic_load_n(&t_level[d], __ATOMIC_SEQ_CST); o->bpm = (uint32_t)__atomic_load_n(&t_bpm, __ATOMIC_SEQ_CST); o->range = d ? 16 : 10; o->itself = (uint8_t)t_itself; }
int dc_room_beat(int d, int32_t t, int64_t *q, uint32_t *bar) { (void)d; (void)t; if (!t_grid) return -1; int64_t v = xd_clock() * 12800 / 91553; *q = v; *bar = (uint32_t)(v / 65536 % 4) + 1; return 0; }
int32_t dc_room_offset(int d) { (void)d; return 0; }
int dc_phones(int *m, int *l) { *m = 500; *l = 500; return 0; }
static int t_cross = 512, t_thru = 1;               /* it rests in the middle */
static void cross(int v) { __atomic_store_n(&t_cross, v, __ATOMIC_SEQ_CST); }
int dc_stock_wave(int *h, int *z) { *h = 268; *z = 512; return 1; }
static volatile int t_cue = -1, t_knobs; int dc_room_cue(int d) { return t_cue < 0 ? d : t_cue; }
int dc_room_knobs(int d, int low, int high) { (void)d; (void)low; (void)high; return t_knobs; }
static volatile int t_master, t_lock, t_act;     /* the MASTER, LOAD LOCK, the player's deck in hand (0 or 1) */
int dc_room_master(void) { return t_master; }
int dc_room_lock(void) { return t_lock; }
static volatile int t_curve; int dc_room_isolator(void) { return t_curve; }     /* the player's EQ curve */
int dc_room_active(void) { return t_act; }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = 18; *kind = 2; *id = t_rec + (uint32_t)d; return 0; }
int rrp_deck_mix(int d, struct rrp_mix *m) { memset(m, 0, sizeof *m); m->level = (uint16_t)__atomic_load_n(&t_level[d], __ATOMIC_SEQ_CST); m->low = m->mid = m->high = 128; m->fader = 1023; return 0; }
static volatile int t_rule = 1;
int xrr_screen_keys(void) { return t_rule; }
int xrr_inline_hook(uint32_t a, uint32_t w0, uint32_t w1, void *f, void **o) { (void)a; (void)w0; (void)w1; (void)f; (void)o; return -1; }
int xrr_call_hook_plain(uint32_t a, uint32_t to, void *f) { (void)a; (void)to; (void)f; return -1; }
int dc_room_cross(int *thru) { *thru = __atomic_load_n(&t_thru, __ATOMIC_SEQ_CST); return __atomic_load_n(&t_cross, __ATOMIC_SEQ_CST); }

/* ---- the library: two songs, one of them with rekordbox's analysis; a third is not a song ---- */
pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER;
static char t_dir[64]; static struct lib t_lib; static struct trk t_trk[3];
static char t_pool[400];
static volatile int t_stick = 1; const struct lib *brw_lib_of(int k) { return k == 2 && t_stick ? &t_lib : NULL; }
int brw_lib_find(const struct lib *l, uint32_t id) { for (uint32_t i = 0; i < l->n; i++) if (l->t[i].id == id) return (int)i; return -1; }
int rrp_file_stat(const char *p, struct rrp_fst *o) { struct stat s; memset(o, 0, sizeof *o); if (stat(p, &s)) return -1; o->size = s.st_size; return 0; }
static void be4(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static uint32_t in_pool(const char *t) { uint32_t at = (uint32_t)t_lib.used; strcpy(t_pool + at, t); t_lib.used += strlen(t) + 1; return at; }
static void library(void)
{
    static uint8_t f[8000]; char p[128]; unsigned n = 28, beats = 400, l; const char *song = "/a.wav";
    snprintf(t_dir, sizeof t_dir, "/tmp/dcrun%d", (int)getpid()); mkdir(t_dir, 0700);
    memcpy(f, "PMAI", 4); be4(f + 4, 28);
    l = (unsigned)strlen(song); memcpy(f + n, "PPTH", 4); be4(f + n + 4, 16); be4(f + n + 8, 16 + 2 * (l + 1)); be4(f + n + 12, 2 * (l + 1)); for (unsigned i = 0; i < l; i++) f[n + 16 + 2 * i + 1] = (uint8_t)song[i]; n += 16 + 2 * (l + 1);
    memcpy(f + n, "PQTZ", 4); be4(f + n + 4, 24); be4(f + n + 8, 24 + 8 * beats); be4(f + n + 20, beats); n += 24;
    for (unsigned i = 0; i < beats; i++, n += 8) { f[n + 1] = (uint8_t)(i % 4 + 1); f[n + 2] = 12600 >> 8; f[n + 3] = 12600 & 255; be4(f + n + 4, 50 + i * 476); }
    { unsigned t = n; memcpy(f + n, "PCOB", 4); be4(f + n + 4, 24); n += 24; for (int i = 0; i < 2; i++, n += 56) { memcpy(f + n, "PCPT", 4); be4(f + n + 4, 28); be4(f + n + 8, 56); f[n + 28] = 1; be4(f + n + 32, i ? 5000 : 20000); } be4(f + t + 8, n - t); }        /* two memory cues */
    be4(f + 8, n);
    snprintf(p, sizeof p, "%s/ANLZ0000.DAT", t_dir); FILE *o = fopen(p, "wb"); fwrite(f, 1, n, o); fclose(o);
    snprintf(t_lib.dir, sizeof t_lib.dir, "%s", t_dir); t_lib.kind = 2; t_lib.n = 3; t_lib.t = t_trk; t_lib.pool = t_pool; t_lib.used = 1;
    uint32_t a = in_pool("/a.wav"), an = in_pool("/ANLZ0000.DAT"), one = in_pool("First"), two = in_pool("Second"), no = in_pool("Not a song");
    t_trk[0] = (struct trk){ .id = 11, .path = a, .title = one, .anlz = an, .bpm_x100 = 12600 }; t_trk[1] = (struct trk){ .id = 12, .path = a, .title = two, .bpm_x100 = 12500 }; t_trk[2] = (struct trk){ .id = 13, .path = a, .title = no, .anlz = an };
}

/* ---- the menu and the screen ---- */
static const rrp_view *volatile t_note;
static volatile int t_ours;                      /* our own song list is open */
int xrr_page_open(void) { return t_ours; }
int xrr_menu_list_open(void) { return t_ours; }
static volatile int t_over;                      /* a box has the screen: a test's, the menu's own. A note is under it */
int xrr_note(const rrp_view *v, int changed) { (void)changed; t_note = v; return v && !t_over; }
int xrr_note_shows(const rrp_view *v) { return v && t_note == v && !t_over && !t_ours; }
int xrr_knob_taken(void) { return t_over; }
int xrr_note_mine(const rrp_view *v) { return !t_note || t_note == v; }
int rrp_stock_message(void) { return 0; }
static volatile int t_list; const char *rrp_stock_elsewhere(void) { return t_list ? "a list" : NULL; } int rrp_stock_screen(void) { return t_list ? 2 : 1; } int rrp_stock_menu(void) { return 0; }
int xrr_cdjview_lent(void) { return 0; }
static volatile int t_view, t_vj;                /* CDJ View is on the screen, VJ View */
static volatile int t_says[2]; int rrp_stock_deck_message(int d) { return t_says[d]; }
static int px_is(int x, int y) { const rrp_view *v = t_note; if (!v || !v->see) return 0; v->render(); return v->px[y * v->w + x]; }          /* the see-through one: 0 = the player's own is seen */
int xrr_cdjview_shows_any(void) { return t_view || t_vj; }
int xrr_cdjview_info(int *m) { *m = t_vj ? 3 : 0; return 0; }
static volatile int t_on_strip; int xrr_deck3_shown(void) { return t_on_strip; }          /* dc_scene.c: VJ View has it on its strip or among its decks */
static volatile int t_nolib;                     /* the library is not read yet */
int xrr_browse_track(int kind, uint32_t id, char *t, char *a, size_t n) { (void)kind; if (t_nolib) return -1; snprintf(t, n, "Song %u", (unsigned)id); snprintf(a, n, "Somebody"); return 0; }
static __thread unsigned b_seed;
static volatile uint32_t t_pick;
int xrr_brw_pick(int *k, uint32_t *id) { *k = 2; *id = t_pick ? t_pick : 11 + rnd(&b_seed) % 3; return 1; }
void xrr_brw_note(int good, const char *t) { static char last[60]; (void)good; snprintf(last, sizeof last, "%s", t); }
static void (*volatile t_to)(int, uint32_t);     /* asked by a key, answered on the menu's thread, as browse/upnext_stock.c does it */
int xrr_upnext_stock_pick(void (*to)(int, uint32_t)) { if (!to) return 0; t_to = to; if (getenv("DCRUN_TRACE")) fprintf(stderr, "[DCRUN-PICK] callback %p\n", (void *)to); return 1; }
void xrr_deckc_stock_cancel(void) { t_to = NULL; }
/* the painters: one colour from all they are given, so that a half picture is seen */
#include "../src/mods/deckc/dc_board.h"
#include "../src/mods/deckc/dc_face.h"
#include "../src/mods/deckc/dc_mixer.h"
static struct desk g_desk; static pthread_mutex_t g_dm = PTHREAD_MUTEX_INITIALIZER; static struct teach t_teach; static int t_mixers, t_pages;
static void desk_put(const struct desk *d) { pthread_mutex_lock(&g_dm); g_desk = *d; pthread_mutex_unlock(&g_dm); }
static struct desk desk_now(void) { pthread_mutex_lock(&g_dm); struct desk d = g_desk; pthread_mutex_unlock(&g_dm); return d; }
#define t_desk desk_now()                 /* the last picture, which comes a moment after the words that desk_says() waits for (dc_show.c): UNTIL() */
static void one(uint16_t *px, int w, int h, unsigned s) { for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) px[y * CDJV_W + x] = (uint16_t)s; }
static volatile int t_box[2], t_foot[2], t_sees; int rrp_fb1_sees(void) { return t_sees; }
void swap_foot(uint16_t *px, int x, const struct cdjv_state *st, const struct cdjv_deck *k, const struct desk *d, int which, struct swap_keep *q) { (void)st; (void)k; (void)q; (void)d; one(px + SWAP_FOOT_Y * CDJV_W + x, SWAP_FOOT_W, SWAP_FOOT_H, 0); t_foot[which - 2]++; }
void swap_clock(uint16_t *px, int x, const struct cdjv_deck *k, const struct desk *d, int which) { (void)d; (void)which; one(px + SWAP_CLOCK_Y * CDJV_W + x + SWAP_CLOCK_X, SWAP_CLOCK_W, SWAP_CLOCK_H, k->elapsed_ms | 1); }
void face_row(struct cv *v, int x, int y, int w, int h, const struct desk *k) { desk_put(k); one(v->px + y * CDJV_W + x, w, h, 0x5555); }
int  swap_says(const struct desk *k) { return k->care || k->next[0]; }
void swap_line(uint16_t *px, int x, int y, int h, const struct desk *k) { (void)k; one(px + y * CDJV_W + x, SWAP_LANE, h, 0x7777); }
void swap_draw(uint16_t *px, int y, int h, int hd, const struct cdjv_state *st, const struct cdjv_deck *k, const struct desk *d, int which, struct swap_keep *q)
{
    unsigned s = (unsigned)d->next[0] + (unsigned)d->d[which].title[0]; (void)hd; (void)st; (void)q; desk_put(d);
    for (uint32_t i = 0; i < k->nbeats; i++) s += k->beats[i].ms;
    one(px + y * CDJV_W, SWAP_W, h, s | 1); t_box[which - 2]++;
}
void strip_draw(uint16_t *px, int x, int y, int hd, const struct cdjv_state *st, const struct cdjv_deck *k, const struct desk *d, struct cdjv_peaks *q)
{
    unsigned s = (unsigned)d->next[0] + (unsigned)d->d[2].title[0]; (void)x; (void)y; (void)hd; (void)st; (void)q; desk_put(d);
    for (uint32_t i = 0; i < k->nbeats; i++) s += k->beats[i].ms;
    one(px, STRIP_W, STRIP_H, s);
}
void face_next(struct cv *v, int x, int y, int w, int h, const struct desk *d) { (void)x; (void)y; desk_put(d); one(v->px, w, h, (unsigned)d->next[1]); }
int mixer_draw(uint16_t *px, const struct desk *k, const struct desk *was, struct cdjv_rect r[6]) { (void)was; desk_put(k); one(px, MIXER_W, mixer_h(desk_decks(k)), (unsigned)++t_mixers); r[0] = (struct cdjv_rect){ 0, 0, MIXER_W, (int16_t)mixer_h(desk_decks(k)) }; return 1; }
void teach_draw(uint16_t *px, const struct teach *is, const struct desk *k, const struct teach *was) { (void)was; t_teach = *is; desk_put(k); one(px, CDJV_W, CDJV_H, (unsigned)++t_pages); }
static int g_torn;
/* DCRUN_SEED=<number>: other chance numbers for "everything at once" */
#define SEED (getenv("DCRUN_SEED") ? (unsigned)atoi(getenv("DCRUN_SEED")) * 7919u : 0u)
static void *menu_thread(void *a)
{
    unsigned s = 7 + SEED; b_seed = 77; (void)a;
    while (!g_stop) {
        const rrp_view *v = t_note;
        if (v) { v->render(); for (unsigned i = 1; i < (unsigned)(v->w * v->h); i++) if (v->px[i] != v->px[0]) { if (!g_torn++) printf("     half a picture: %d x %d, from row %u on it is another one\n", v->w, v->h, i / (unsigned)v->w); break; } }
        if (rnd(&s) % 20 == 0) { xrr_deckc_list_load((int)(rnd(&s) & 1)); g_moves[1]++; }
        void (*to)(int, uint32_t) = t_to; if (to) { t_to = NULL; to(2, 11 + rnd(&b_seed) % 3); }
        (void)xrr_deckc_back(); if (rnd(&s) % 200 == 0) t_view = !t_view;
        static struct dc_seen e; unsigned sum = 0; dc_seen_get(&e);           /* CDJ View draws it */
        dc_song_pin(0, &e.k); for (uint32_t i = 0; i < e.k.nbeats; i++) sum += e.k.beats[i].ms; dc_song_unpin(); if (e.k.nbeats && !sum && !g_torn++) printf("     beats without a time: %u\n", (unsigned)e.k.nbeats);
        usleep(4000);
    }
    return NULL;
}
/* ---- the keys ---- */
static void *key_thread(void *a)
{
    static const unsigned K[] = { RRP_KEY_PLAY, RRP_KEY_PLAY, RRP_KEY_CUE, RRP_KEY_VINYL, RRP_KEY_MASTERTEMPO, RRP_KEY_LOAD, RRP_KEY_DECKSELECT, RRP_KEY_BACK, 0x4110, RRP_KEY_SYNC,
        RRP_KEY_HOTCUE, RRP_KEY_BEATLOOP, RRP_KEY_BEATJUMP, RRP_KEY_PAD1, RRP_KEY_PAD1 + 1, RRP_KEY_PAD1 + 2, RRP_KEY_PAD4, RRP_KEY_LOOPIN, RRP_KEY_LOOPOUT, RRP_KEY_RELOOP, RRP_KEY_CALLNEXT, RRP_KEY_CALLPREV }; unsigned s = 3 + SEED; b_seed = 5; (void)a;
    while (!g_stop) {
        uint8_t b[32] = { 0 }; unsigned id = K[rnd(&s) % (rnd(&s) % 3 ? 10 : sizeof K / sizeof *K)], ch = 1 + rnd(&s) % 2, sh = rnd(&s) % 2; float v = (float)(int)(rnd(&s) % 200) / 100.f - 1.f;
        if (!t_key) { usleep(1000); continue; }
        if (sh) t_key(RRP_KEY_SHIFT, ch, RRP_OP_DOWN, b);
        t_key(id, ch, RRP_OP_DOWN, b); if ((id == RRP_KEY_DECKSELECT || id == RRP_KEY_SYNC) && rnd(&s) % 8 == 0) usleep(800000);          /* held: the mixer, the hand-over */
        t_key(id, ch, RRP_OP_UP, b);
        if (sh) t_key(RRP_KEY_SHIFT, ch, RRP_OP_UP, b);
        memcpy(b + RRP_KEY_TEMPO_AT, &v, 4); t_key(RRP_KEY_TEMPO, ch, RRP_OP_ANALOG, b);
        memset(b, 0, sizeof b); memcpy(b + JOG_KEY_SPEED, &v, 4); t_key(RRP_KEY_JOG, ch, RRP_OP_TURN, b);
        g_moves[0]++; usleep(rnd(&s) % 6000);
        if (rnd(&s) % 5 == 0) cross((int)(rnd(&s) % 3) * 500);
        if (rnd(&s) % 90 == 0) { t_auto[rnd(&s) & 1] = 1; t_busy = 1; } else if (rnd(&s) % 20 == 0) t_busy = 0;
        if (rnd(&s) % 60 == 0) __atomic_store_n(&t_thru, rnd(&s) % 4 != 0, __ATOMIC_SEQ_CST);
        if (rnd(&s) % 40 == 0) { int d = (int)(rnd(&s) & 1); __atomic_store_n(&t_level[d], rnd(&s) & 1 ? 256 : 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_plays[d], (int)(rnd(&s) & 1), __ATOMIC_SEQ_CST); }
    }
    return NULL;
}
/* ---- the deck test ---- */
static int g_asked;
static void *test_thread(void *a)
{
    unsigned s = 11 + SEED; struct xrr_deckc_now w; (void)a;
    while (!g_stop) {
        int r = (int)(rnd(&s) % 60);
        if (r == 0) { if (!xrr_deckc_hear(XRR_DC_PHONES, 2, 11)) g_asked++; } else if (r == 1) xrr_deckc_hear(XRR_DC_MASTER, 0, 0); else if (r == 4) xrr_deckc_hear(XRR_DC_XFADER, 0, 0); else if (r < 4) xrr_deckc_hear(XRR_DC_STOP, 0, 0);
        xrr_deckc_now(&w); if (memchr(w.say, 0, sizeof w.say) == NULL && !g_torn++) printf("     a word without an end\n");
        g_moves[2]++; usleep(12000);
    }
    xrr_deckc_hear(XRR_DC_STOP, 0, 0);
    return NULL;
}
/* deck 3's own thread works meanwhile: its fields are read with its lock */
#define LK(x) ({ dc_lock(0); __typeof__(x) v_ = (x); dc_unlock(); v_; })
static float faded(void) { E_IN; float f = X.fader; E_OUT; return f; }
static void polls(int ms) { for (; ms > 0; ms -= 10) { deckc_poll(); usleep(10000); } }
/* it comes about, and soon: a busy machine gets its time */
#define UNTIL(c) ({ int ok_ = 0; for (int n_ = 0; n_ < 300 && !(ok_ = (c)); n_++) polls(10); ok_; })
#define WANT(c, msg) CHECK(UNTIL(c), msg)
#define SIGN_SYNC() ({ struct dc_seen e_; dc_seen_get(&e_); (e_.k.have & CDJV_SYNC) && e_.k.sync; })          /* the SYNC sign of deck 3 in CDJ View */
static void jog_step(int s, float speed) { uint8_t b[32] = { 0 }; memcpy(b + JOG_KEY_SPEED, &speed, 4); t_key(RRP_KEY_JOG, (unsigned)s + 1, RRP_OP_TURN, b); }
static int says(int why) { struct dc_more m = { 0, 0, 0, 0 }; struct dc_words w; dc_lock(0); dc_words(&D3.h, &D3.in, &m, &w); int r = D3.h.why == why && w.warn; dc_unlock(); return r; }
static void key(unsigned id, int s) { uint8_t b[32] = { 0 }; t_key(id, (unsigned)s + 1, RRP_OP_DOWN, b); t_key(id, (unsigned)s + 1, RRP_OP_UP, b); }
#define TAPS_TO(d_) do { for (int t_ = 0; t_ < 4 && (!t_ || xrr_deckc_hand() != (d_)); t_++) { key(RRP_KEY_DECKSELECT, -1); polls(60); } } while (0)
static int is_down(int ms);
static int32_t dc_t(uint32_t bpm, uint32_t room) { int32_t t = 0; int k2; dc_sync_match(room, bpm, &t, &k2); return t; }
static void comes_in(void);
/* Automix mixes decks 1 and 2, and ours go on beside it, with 3 decks as with 4. Only the deck test and Automix take each other's decks */
static int ways_now(void) { E_IN; int w = X.ways; E_OUT; return w; }
static int loud(void) { E_IN; int r = X.i.state == XD_PLAYING && X.fader > 0.4f && X.want & XD_MIX; E_OUT; return r; }
static void only_one(void)
{
    struct xrr_deckc_now w; struct xd_info i = { 0 }; char v[16];
    #define SET_TO(what) (xrr_cfg("deckc", v, sizeof v) && !strcmp(v, what))
    set("off"); is_down(6000); CHECK(!xrr_deckc_apart(), "G9 no extra deck: nothing is said to be beside Automix");
    t_auto[0] = t_busy = 1; polls(60); set("mix"); set_fader("left"); cross(0); polls(700);
    CHECK(t_auto[0] && dk_state == UP && xrr_deckc_apart() && !says(DC_W_AUTO_OFF), "G9 Automix is on, Deck 3 is switched on: both run, and Automix is told that its decks are its own");
    for (int n = 0; n < 20 && i.state != XD_READY; n++) { xrr_deckc_list_load(0); polls(300); xd_get(0, &i); }          /* one of the three in the list is no song */
    key(RRP_KEY_PLAY, 0); polls(300); for (int c = 0; c <= 600; c += 50) { cross(c); polls(30); } polls(60); CHECK(loud(), "G9 and Deck 3 is heard beside it");
    t_auto[0] = 0; polls(60); t_auto[1] = 1; polls(400); CHECK(loud() && t_auto[1] && !DS.stopped_at && !says(DC_W_AUTO_WAITS), "G9 Radio is switched on while the room hears Deck 3: both go on, nobody waits");
    cross(0); polls(200); CHECK(dk_state == UP && !DS.stopped_at && SET_TO("mix") && t_auto[1], "G9 Deck 3 faded out: it stays on, and so does Radio");
    set_decks(4); polls(400); set_decks(3); polls(400); CHECK(dk_state == UP && SET_TO("mix") && t_auto[1], "G9 4 decks and back to 3 while Radio is on: Deck 3 stays, Radio stays (playtest 18c: both sides switched the other off)");
    /* its song leaves the hands where they are, a LOAD of the DJ's takes them back */
    key(RRP_KEY_VINYL, 0); polls(100); if (LK(D3.side) != 0) { key(RRP_KEY_VINYL, 0); polls(100); }
    const int had = LK(D3.side) == 0; t_itself = 1; t_rec += 10; polls(200); const int kept = LK(D3.side) == 0; t_itself = 0; t_rec += 10; polls(200);
    CHECK(had && kept, "G9 Automix loads its next song on deck 1: the left side stays on Deck 3"); CHECK(LK(D3.side) == -1, "G9 the DJ loads one there: the side is deck 1's again"); t_rec -= 20; polls(100);
    /* a channel of deck 1 or 2 is what they cannot share */
    t_auto[1] = 0; set("off"); is_down(6000); set_fader("empty"); set("mix"); polls(700); CHECK(ways_now() == (XD_PHONES | XD_DECK1 | XD_DECK2) && !xrr_deckc_apart(), "G9 EMPTY FADER: Deck 3 needs a channel of deck 1 or 2");
    t_auto[0] = 1; WANT(ways_now() == (XD_PHONES | XD_MIX) && xrr_deckc_apart(), "G9 with Automix on it has its side's own FADER instead"); CHECK(dk_state == UP && SET_TO("mix") && t_auto[0], "G9 and nothing was switched off");
    t_auto[0] = 0; WANT(ways_now() == (XD_PHONES | XD_DECK1 | XD_DECK2), "G9 Automix off: EMPTY FADER again");
    /* SHIFT + SYNC is Automix's, wherever the hands are */
    set_fader("left"); polls(100); xrr_deckc_list_load(0); polls(300); if (LK(D3.side) != 0) { key(RRP_KEY_VINYL, 0); polls(100); }
    { uint8_t b[32] = { 0 }; t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, b); const int its = LK(D3.side) == 0, took = t_key(RRP_KEY_SYNC, 1, RRP_OP_DOWN, b) | t_key(RRP_KEY_SYNC, 1, RRP_OP_UP, b); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, b); polls(60);
      CHECK(its && !took && !says(DC_W_NOT_HERE), "G9 SHIFT + SYNC with the hands on Deck 3 goes to Automix, not to a line that says NOT ON DECK 3"); }
    /* the deck test has the decks for itself */
    t_busy = 0; CHECK(!xrr_deckc_hear(XRR_DC_PHONES, 2, 11), "G9 the deck test asks for it"); polls(700); CHECK(!xrr_deckc_apart(), "G9 then the decks are the test's"); t_auto[0] = 1; polls(60); xrr_deckc_now(&w); CHECK(w.state == XRR_DC_ENDED && !strcmp(w.say, "AUTOMIX WAS SWITCHED ON"), "G9 and is told when Automix takes it away");
    CHECK(SET_TO("mix") && t_auto[0], "G9 the DJ's own Deck 3 stays switched on for afterwards"); xrr_deckc_hear(XRR_DC_STOP, 0, 0); set("off"); is_down(6000);
    set("mix"); polls(700); CHECK(dk_state == UP && t_auto[0], "G9 both in one moment, as from the file at power-on: both run"); t_auto[0] = 0; polls(40);
    #undef SET_TO
}
/* its song goes on on a real deck: SYNC held. What the thread does with the player is host_dcgive_test.c's; here it is a stand-in */
static volatile int m_st, m_busy, m_share = 1000, m_deck = -1, m_off, m_begun, m_small, m_quiet, m_why, m_of /* which of ours gives */; static uint32_t m_id; static int32_t m_tempo;
int dc_move_unheard(void) { return m_quiet; }
int dc_move_begin(int d, int kind, uint32_t id, int32_t tempo) { (void)kind; m_tempo = tempo; m_why = 0; if (m_small) return DC_G_RANGE; m_begun++; m_of = D.n; m_deck = d; m_id = id; m_busy = 1; m_off = 0; m_share = 1000; m_st = GV_LOADS; return DC_G_OK; }
void dc_move_off(void) { m_off = 1; m_st = GV_FAILED; m_share = 1000; m_busy = 0; }
int dc_move_busy(void) { return m_busy && D.n == m_of; }
int dc_move_any(void) { return m_busy; }
int dc_move_share(void) { return D.n != m_of ? 1000 : m_share; }
int dc_move_now(int *d, int *why) { *d = m_deck < 0 ? 0 : m_deck; *why = m_off ? GV_W_OFF : m_why; return D.n != m_of ? GV_OFF : m_st; }
void dc_move_seen(void) { if (!m_busy && D.n == m_of) { m_st = GV_OFF; m_share = 1000; } }
static const char *word(void);
static void sync_key(int down) { uint8_t b[32] = { 0 }; t_key(RRP_KEY_SYNC, 1, down ? RRP_OP_DOWN : RRP_OP_UP, b); }
static void sync_once(void) { sync_key(1); UNTIL(!LK(D3.h.sync_at)); polls(60); sync_key(0); }
static void sync_held(void) { sync_once(); if (LK(D3.h.give_until)) sync_once(); }          /* it asks first, unless something is in the way or it is on its way already */
static int state3(void) { struct xd_info i = { 0 }; xd_get(0, &i); return i.state; }
static void deck_held(void) { uint8_t b[32] = { 0 }; t_key(RRP_KEY_DECKSELECT, 0, RRP_OP_DOWN, b); UNTIL(!LK(D3.h.deck_at)); polls(60); t_key(RRP_KEY_DECKSELECT, 0, RRP_OP_UP, b); polls(60); }
static int in_time(int ms) { for (; ms > 0; ms -= 20) { polls(20); dc_lock(0); int t = dc_sync_time(&D3.s, &D3.l, &D3.g); dc_unlock(); if (t == DC_T_IN || t == DC_T_BEAT) return 1; } return 0; }          /* on a beat of the MASTER: which one is the hand's, as on decks 1 and 2. The clock of this test jumps; what that did to the sound is put right in real time */
/* only the deck test and the lesson wait for the bar */
static void comes_in(void) { polls(60); for (int n = 0; n < 400 && LK(D3.s.st) == DC_S_COMING; n++) polls(20); polls(200); }         /* to the bar without a jump of the clock: only so it lies as it would */
static void on_bar(void) { polls(150); for (int n = 0; n < 100 && LK(D3.s.st) == DC_S_COMING; n++) { later(100); polls(20); } polls(60); }
static void song_on_3(void) { struct xd_info i = { 0 }; for (int n = 0; n < 20 && (i.state != XD_READY || i.id != 11); n++) { xrr_deckc_list_load(0); polls(300); xd_get(0, &i); } }
static void through(int a, int z) { for (int c = a; a < z ? c <= z : c >= z; c += a < z ? 50 : -50) { cross(c); polls(20); } polls(60); }
static void hand_over(void)
{
    struct xd_info i = { 0 }; uint8_t b[32] = { 0 };
    set("off"); polls(900); CHECK(!t_key(RRP_KEY_SYNC, 1, RRP_OP_DOWN, b) && !t_key(RRP_KEY_SYNC, 1, RRP_OP_UP, b), "G14 deck 3 is off: SYNC is the player's");
    __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST); __atomic_store_n(&t_plays[1], 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[0], 256, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[1], 0, __ATOMIC_SEQ_CST);
    set("mix"); set_fader("left"); polls(700); t_needs = 1; song_on_3(); int none = beats_here(); t_alone = 1; for (int n = 0; n < 100 && !beats_here(); n++) usleep(10000);
    CHECK(!none && beats_here() == 400, "G14 a deck is short of sound: its stick is left to it. It plays from memory, its stick is gone: deck 3 gets its beats all the same, for it has to take over now"); t_needs = t_alone = 0;
    CHECK(!t_key(RRP_KEY_SYNC, 2, RRP_OP_DOWN, b) && !t_key(RRP_KEY_SYNC, 2, RRP_OP_UP, b), "G14 the right side's SYNC stays the player's");
    #define dk_watch(t) (!strcmp(word(), t))
    #define SET_(x, v) __atomic_store_n(&x, v, __ATOMIC_SEQ_CST)
    sync_key(1); WANT(dk_watch("HOLD SYNC: THIS SONG TO DECK 2?"), "G14 SYNC goes down: a quarter of a second later the line says what holding it does, and with which deck"); sync_key(0); polls(900); CHECK(!m_begun, "G14 let go before that: it moves nothing");
    sync_held(); WANT(!m_begun && dk_watch("FIRST: PLAY DECK 3"), "G14 held, but it stands: nothing to give");
    polls(60); key(RRP_KEY_PLAY, 0); UNTIL(state3() == XD_PLAYING); dc_lock(0); int st = D3.s.st; dc_unlock(); (void)st;
    on_bar(); SET_(t_thru, 1); through(500, 0); through(0, 1000); polls(100);
    /* what is in the way is said, one thing at a time, and nothing is changed */
    SET_(t_plays[1], 1); polls(100); sync_held(); WANT(dk_watch("FIRST: STOP DECK 2, FADER 2 DOWN"), "G14 both decks play: it says which one has to stop"); CHECK(!m_begun && state3() == XD_PLAYING && faded() == 1.f && LK(D3.side) == 0, "G14 and changes nothing");
    SET_(t_plays[1], 0); SET_(t_level[1], 128); polls(100); sync_held(); WANT(dk_watch("FIRST: FADER 2 ALL THE WAY DOWN"), "G14 deck 2 stands with its fader up: the fader first"); SET_(t_level[1], 0); polls(100);
    m_small = 1; sync_held(); WANT(dk_watch("FIRST: A LARGER TEMPO RANGE ON DECK 2"), "G14 deck 2 cannot go that fast: said before anything is loaded"); CHECK(m_tempo == dc_t(12600, 12800), "G14 the tempo asked about is deck 3's"); m_small = 0;
    t_stick = 0; sync_held(); WANT(dk_watch("THE STICK IS OUT: DECK 3 KEEPS THE SONG"), "G14 the stick is out: no deck can load it, deck 3 keeps it"); t_stick = 1; CHECK(!m_begun && state3() == XD_PLAYING && faded() == 1.f && LK(D3.side) == 0, "G14 all that touched nothing");
    t_lock = 1; polls(150); sync_once(); WANT(!m_begun && dk_watch("HOLD SYNC AGAIN: THIS SONG TO DECK 2"), "G14 held for 0.7 s: it only asks"); later(DC_ASK_MS + 200); polls(60); sync_once(); CHECK(!m_begun, "G14 held again too late: it asks again"); sync_once(); CHECK(m_begun == 1 && m_deck == 1 && m_id == 11, "G14 held twice: deck 2 is asked to take song 11, also with LOAD LOCK on and a song on it, for deck 2 stands"); t_lock = 0;
    WANT(dk_watch("SONG MOVES TO DECK 2: LEAVE FADER 2 DOWN"), "G14 the line says to wait");
    int taps = 0; for (int n = 0; n < 3; n++) { taps += t_key(RRP_KEY_DECKSELECT, 0, RRP_OP_DOWN, b) != 0; t_key(RRP_KEY_DECKSELECT, 0, RRP_OP_UP, b); polls(30); } if (LK(D3.h.side) != 0) key(RRP_KEY_VINYL, 0);
    CHECK(taps && m_busy && m_begun == 1 && !m_off && state3() == XD_PLAYING, "G14 DECK 1/2 three times meanwhile: only the hands move, never the song");
    m_st = GV_THERE; WANT(dk_watch("NOW PUSH FADER 2 UP: DECK 2 TAKES OVER"), "G14 in time: now the fader");
    t_knobs = 1; WANT(dk_watch("LOW 2 ALL THE WAY LEFT, THEN FADER 2 UP"), "G14 deck 3 has no bass: LOW 2 first, or the bass comes with the fader"); t_knobs = 2; WANT(dk_watch("TRIM AND EQ 2 TO THE MIDDLE, THEN FADER 2 UP"), "G14 TRIM or EQ of deck 2 are somewhere: said before it is heard"); t_knobs = 0; UNTIL(dk_watch("NOW PUSH FADER 2 UP: DECK 2 TAKES OVER"));
    sync_key(1); polls(60); sync_key(0); polls(100); CHECK(m_busy && m_begun == 1 && !m_off, "G14 SYNC tapped meanwhile: nothing changes");
    m_st = GV_GOES; m_share = 400; WANT(faded() > 0.39f && faded() < 0.41f && dk_watch("FADER 2 FURTHER UP: DECK 2 TAKES OVER"), "G14 deck 3 goes down as far as the fader comes up");
    sync_held(); WANT(dk_watch("FADER 2 IS ALREADY UP. DOWN: CANCEL"), "G14 held once more while the room hears both: only the fader decides"); CHECK(m_busy && !m_off, "G14 and it goes on");
    m_share = 0; m_st = GV_DONE; m_busy = 0;
    WANT(state3() == XD_EMPTY && LK(D3.side) == -1 && faded() == 0 && m_st == GV_OFF && !strncmp(word(), "SONG IS ON DECK 2.", 18), "G14 done: it says where the song is, deck 3 is empty, the left side is deck 1's again");
    CHECK(t_key(RRP_KEY_PLAY, 1, RRP_OP_DOWN, b) == 1, "G14 a PLAY on the left in the next moments does not stop deck 1, which the room may hear"); t_key(RRP_KEY_PLAY, 1, RRP_OP_UP, b); CHECK(!t_key(RRP_KEY_PLAY, 2, RRP_OP_DOWN, b), "G14 PLAY 2 is deck 2's at once"); t_key(RRP_KEY_PLAY, 2, RRP_OP_UP, b); later(4000); polls(60); CHECK(!t_key(RRP_KEY_PLAY, 1, RRP_OP_DOWN, b), "G14 after that PLAY 1 is the player's"); t_key(RRP_KEY_PLAY, 1, RRP_OP_UP, b);
    song_on_3(); CHECK(state3() == XD_READY && LK(D3.h.side) == 0 && faded() == 0, "G14 the next song: deck 3 takes it as ever, unheard");
    key(RRP_KEY_PLAY, 0); on_bar(); sync_held(); UNTIL(m_begun == 2); polls(50); sync_key(1); WANT(dk_watch("HOLD SYNC: CANCEL, DECK 3 PLAYS ON"), "G14 pressed again meanwhile: the line says what holding it does now"); UNTIL(!LK(D3.h.sync_at)); sync_key(0); WANT(m_begun == 2 && m_off && dk_watch("CANCELLED: DECK 3 PLAYS ON"), "G14 held once more: called off, said so"); CHECK(state3() == XD_PLAYING && LK(D3.side) == 0, "G14 deck 3 plays on in the same hands");
    /* what can go wrong on the way, each with its reason */
    static const struct { int why; const char *say; } F[] = { { GV_W_LOAD, "DECK 2 DID NOT LOAD IT: DECK 3 PLAYS ON" }, { GV_W_TEMPO, "FIRST: A LARGER TEMPO RANGE ON DECK 2" }, { GV_W_TAKEN, "DECK 2 WAS USED: DECK 3 PLAYS ON" }, { GV_W_MT, "FIRST: MASTER TEMPO OF DECK 2 AS ON DECK 3" }, { GV_W_TIME, "NOT MOVED TO DECK 2: DECK 3 PLAYS ON" }, { GV_W_SOON, "FADER 2 MOVED TOO EARLY: DECK 3 PLAYS ON" } };
    int all = 1; for (unsigned n = 0; n < sizeof F / sizeof *F; n++) { polls(80); sync_held(); m_why = F[n].why; m_st = GV_FAILED; m_busy = 0; if (!UNTIL(dk_watch(F[n].say)) || state3() != XD_PLAYING || LK(D3.h.side) != 0) { all = 0; printf("    %d: %s\n", F[n].why, word()); } }
    CHECK(all, "G14 it does not work: each reason in words, deck 3 plays on in the same hands");
    /* its fader is down: only the headphones have it, and deck 2 takes it without a fader */
    through(1000, 0); polls(200); if (state3() != XD_PLAYING) { song_on_3(); key(RRP_KEY_PLAY, 0); on_bar(); }
    int was = m_begun; sync_held(); CHECK(m_begun == was + 1, "G14 heard only in the headphones: the song can go to deck 2 as well"); m_quiet = 1; m_share = 0; m_st = GV_DONE; m_busy = 0; WANT(dk_watch("SONG IS ON DECK 2. RAISE FADER 2") && state3() == XD_EMPTY, "G14 deck 2 has it, unheard: it says how the room gets it");
    song_on_3(); key(RRP_KEY_PLAY, 0); on_bar(); t_cue = 0; sync_held(); m_share = 0; m_st = GV_DONE; m_busy = 0; WANT(dk_watch("SONG IS ON DECK 2. CUE 2: HEADPHONES"), "G14 and with CUE 2 off, how the headphones get it back"); t_cue = -1; m_quiet = 0;
    #undef dk_watch
    #undef SET_
    cross(512); set("off"); polls(900);
}
/* The keys of 25 December 2026: SHIFT + LOAD, LOAD LOCK, DECK 1/2, SYNC, and what is not there yet */
static int keep(unsigned id, unsigned ch) { uint8_t b[32] = { 0 }; int k = t_key(id, ch, RRP_OP_DOWN, b); return k & t_key(id, ch, RRP_OP_UP, b); }
static int shifted(unsigned id, unsigned ch) { uint8_t b[32] = { 0 }; t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, b); int k = keep(id, ch); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, b); return k; }
static int desk_says(const char *w);
static void new_keys(void)
{
    struct xd_info i = { 0 }; int k, all;
    set("off"); is_down(6000); t_view = t_vj = 0; t_list = 0; __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST); __atomic_store_n(&t_plays[1], 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[0], 256, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[1], 0, __ATOMIC_SEQ_CST); t_master = 0;
    /* 2: SHIFT + LOAD in our list switches it on */
    char v[16]; /* with Automix on too: G9 */
    for (int n = 0; n < 12 && i.id != 11; n++) { set("off"); is_down(6000); int l = loads(); xrr_deckc_list_load(0); for (int m = 0; m < 40 && loads() == l; m++) polls(100); polls(300); xd_get(0, &i); }
    xrr_cfg("deckc", v, sizeof v); E_IN; int ways = X.ways; E_OUT; CHECK(!strcmp(v, "mix") && i.state == XD_READY && ways == (XD_PHONES | XD_MIX) && LK(D3.side) == 0 && faded() == 0 && xrr_deckc_shows() == 3, "G21 accepted load from our list: MIX, Deck 3 visible, and no room audio before the fader safety action");
    /* Finish any outstanding stand-in reply from earlier key traffic. */
    t_to = NULL;
    /* stock first use, a refused load and an explicit reveal */
    set("off"); is_down(6000); CHECK(xrr_deckc_shows() == 2 && !t_to, "G21a OFF again: two visible decks and no pending stock request");
    k = shifted(RRP_KEY_LOAD, 1); CHECK(k && t_to && xrr_deckc_shows() == 2, "G21a stock list's first SHIFT + LOAD is captured but reveals nothing yet");
    if (t_to) { void (*to)(int, uint32_t) = t_to; t_to = NULL; to(2, 13); }
    WANT(state3() == XD_FAILED && xrr_deckc_shows() == 2, "G21a a first decode failure returns to two visible decks and never starts room audio");
    CHECK(faded() == 0, "G21a failed first load: the extra-deck fader remains at its safe zero");
    const int accepted = loads(); k = shifted(RRP_KEY_LOAD, 1); if (t_to) { void (*to)(int, uint32_t) = t_to; t_to = NULL; to(2, 11); }
    WANT(loads() > accepted && xrr_deckc_shows() == 3, "G21a the next accepted stock load reveals Deck 3");
    CHECK(faded() == 0 && !room_has(0), "G21a accepted load: no extra-deck audio before its safety action");
    set("off"); is_down(6000); CHECK(xrr_deckc_shows() == 2, "G21a OFF hides Deck 3 again");
    const int before_show = loads(); k = xrr_deckc_show(4); CHECK(!k && xrr_deckc_shows() == 4 && loads() == before_show && !room_has(0), "G21a explicit 4 shows an empty layout, loads nothing and starts no audio");
    set("off"); is_down(6000); CHECK(xrr_deckc_shows() == 2 && xrr_deckc_show(2) != 0, "G21a Number of decks 2 is the only use of 2: extra decks are OFF again");
    k = shifted(RRP_KEY_LOAD, 1); CHECK(k && t_to && xrr_deckc_shows() == 2, "G21a a pending stock request still shows only two decks");
    t_mods = 0; polls(30); if (t_to) { void (*to)(int, uint32_t) = t_to; t_to = NULL; to(2, 11); }
    polls(300); CHECK(xrr_deckc_shows() == 2 && loads() == before_show && !room_has(0), "G21a All mods OFF also cancels a stock answer that arrives late");
    CHECK(!shifted(RRP_KEY_LOAD, 1) && !t_to, "G21a All mods OFF: the stock list gets its own first SHIFT + LOAD");
    t_mods = 1; polls(50);
    /* 1: LOAD LOCK */
    set_decks(3); set("mix"); polls(400);
    xrr_deckc_list_load(0); polls(500);
    key(RRP_KEY_PLAY, 0); comes_in(); t_lock = 1; polls(150); int l = loads(); k = shifted(RRP_KEY_LOAD, 1); if (t_to) { void (*to)(int, uint32_t) = t_to; t_to = NULL; to(2, 11); } polls(100); xd_get(0, &i);
    CHECK(k && loads() == l && i.state == XD_PLAYING && !strcmp(word(), "DECK 3 PLAYS: LOAD LOCK IS ON"), "G22 LOAD LOCK is on and it plays, only in the headphones: a second song is refused, and it says why");
    t_lock = 0; polls(150); shifted(RRP_KEY_LOAD, 1); if (t_to) { void (*to)(int, uint32_t) = t_to; t_to = NULL; to(2, 11); } polls(300); xd_get(0, &i); CHECK(loads() == l + 1 && i.state == XD_READY, "G22 LOAD LOCK off: the next one comes");
    CHECK(!keep(RRP_KEY_LOAD, 1) && LK(D3.side) == 0, "G22 plain LOAD 1 is the player's, and the hands stay where they are until deck 1 really has a new song");
    /* HOLD SHIFT + LOAD takes the song off; the list is open or not */
    { uint8_t b[32] = { 0 }; t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, b); int c = loads(); t_key(RRP_KEY_LOAD, 1, RRP_OP_DOWN, b); if (t_to) { void (*to)(int, uint32_t) = t_to; t_to = NULL; to(2, 11); } polls(1000); t_key(RRP_KEY_LOAD, 1, RRP_OP_UP, b); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, b);
      xd_get(0, &i); CHECK(loads() >= c && i.state == XD_EMPTY && LK(D3.side) < 0 && !strcmp(word(), "DECK 3 IS EMPTY NOW"), "G22 HOLD SHIFT + LOAD 1: the song is off deck 3, the left side is deck 1's");
      shifted(RRP_KEY_LOAD, 1); if (t_to) { void (*to)(int, uint32_t) = t_to; t_to = NULL; to(2, 11); } polls(1500); xd_get(0, &i); CHECK(i.state == XD_READY && LK(D3.side) == 0, "G22 tapped again: a song is there, and stays");
      { t_list = 1; const int on = shifted(RRP_KEY_BACK, 0), let_1 = LK(D3.side) < 0; t_list = 0; key(RRP_KEY_VINYL, 0); polls(50); const int again = LK(D3.side) == 0, ours = shifted(RRP_KEY_BACK, 0), let_2 = LK(D3.side) < 0; key(RRP_KEY_VINYL, 0); polls(50);
        CHECK(!on && let_1 && again && ours && let_2 && LK(D3.side) == 0, "G22b SHIFT + BACK lets go of deck 3; over the player's list the press goes on and closes that too, on the decks it stays here"); } l = loads() - 1; }
    /* 5: what is not there yet: every key of the left side, none reaches deck 1; the right side is the player's */
    static const unsigned HAS[] = { RRP_KEY_SHIFT, RRP_KEY_JOG, RRP_KEY_TEMPO, RRP_KEY_LOAD, RRP_KEY_PLAY, RRP_KEY_CUE, RRP_KEY_SYNC, RRP_KEY_MASTERTEMPO, RRP_KEY_JOGTOUCH };
    all = 1; int right = 0, tried = 0; for (unsigned id = 0x4100; id < 0x4400; id++) { int has = id >> 8 == 0x42 && id != RRP_KEY_TRACKFWD && id != RRP_KEY_TRACKREV; for (unsigned n = 0; n < sizeof HAS / sizeof *HAS; n++) has |= id == HAS[n]; if (has) continue; tried++;
        if (!keep(id, 1)) { all = 0; printf("    %x passes\n", id); } if (!shifted(id, 1) && id != RRP_KEY_VINYL) { all = 0; printf("    SHIFT + %x passes\n", id); } if (LK(D3.h.side) != 0) { keep(RRP_KEY_VINYL, 1); } if (id == RRP_KEY_TEMPORANGE) shifted(id, 1); if (keep(id, 2)) { right = 1; printf("    %x of the right side is taken\n", id); } }
    CHECK(all && !right && tried > 500, "G23 pads, loops, CALL, TRACK SEARCH of the left side never reach deck 1, those of the right side always deck 2");
    {   uint8_t b[32] = { 0 }; int got[4][2]; static const int IS[4] = { 1, 2, 2, 0 };
        for (int n = 0; n < 4; n++) { t_listen = IS[n]; const unsigned ch = n == 2 ? 2 : 1; got[n][0] = t_key(RRP_KEY_CALLNEXT, ch, RRP_OP_DOWN, b); got[n][1] = t_key(RRP_KEY_CALLNEXT, ch, RRP_OP_UP, b); }
        CHECK(!got[0][0] && !got[0][1] && !got[1][0] && got[1][1] && !got[2][0] && !got[2][1] && got[3][0] && got[3][1], "G23b CALL > in our list: held it is LISTEN's, a short press is deck 3's when it is let go, the right side's is deck 2's"); }
    polls(300); keep(RRP_KEY_TEMPORANGE, 1); CHECK(!strcmp(word(), "NOT ON DECK 3 YET"), "G23 and a key that is not there yet says so"); polls(250); CHECK(t_note && t_note->h == STRIP_H && !strcmp(t_desk.next, "Not on deck 3 yet") && t_desk.left == 3, "G23 on the strip, beside LEFT SIDE = DECK 3");
    /* VINYL: 3 and 1; with SHIFT and on the right the player's */
    int v3 = keep(RRP_KEY_VINYL, 1) && LK(D3.h.side) == -1, v1 = !shifted(RRP_KEY_VINYL, 1) && !keep(RRP_KEY_VINYL, 2) && LK(D3.h.side) == -1; CHECK(v3 && v1, "G23c VINYL 1: from deck 3 to deck 1; there SHIFT + VINYL is the player's, and VINYL 2 always");
    v1 = keep(RRP_KEY_VINYL, 1) && LK(D3.h.side) == 0; v3 = !shifted(RRP_KEY_VINYL, 1) && LK(D3.h.side) == 0; CHECK(v1 && v3, "G23c again: deck 3; SHIFT + VINYL there is the player's too: its VINYL is deck 3's as well (dc_turn.c)");
    { uint8_t z[32] = { 0 }; int as[3]; for (int n = 0; n < 3; n++) { t_act = n < 2; t_list = n == 1; polls(60); if (LK(D3.h.side) != 0) keep(RRP_KEY_VINYL, 1); as[n] = t_key(RRP_KEY_VINYL, 1, RRP_OP_DOWN, z); as[n] |= t_key(RRP_KEY_VINYL, 1, RRP_OP_UP, z) == 1 ? 0 : 1 << 30; }
      t_act = 0; t_list = 0; polls(60); if (LK(D3.h.side) != 0) keep(RRP_KEY_VINYL, 1);
      CHECK(as[0] == XRR_KEY_AS(RRP_KEY_DECKSELECT) && as[1] == 1 && as[2] == 1 && LK(D3.h.side) == 0, "G23d VINYL to deck 1 with DECK 1/2 on 2: the player gets one press of DECK 1/2; not in its lists, and not when that is on 1"); }
    /* 3: DECK 1/2 */
    later(4000); polls(60); t_act = 0; polls(60); CHECK(keep(RRP_KEY_DECKSELECT, 0) && LK(D3.side) == -1, "G24 DECK 1/2 on deck 3, the player's deck in hand is 1: back to 1, the player does not hear of it"); WANT(t_desk.row && t_desk.left == 1 && t_desk.act == 1 && t_desk.d[2].rest && !t_desk.d[0].rest && t_note && t_note->h == STRIP_H, "G24 the boxes, 1 is light, deck 3 is dimmed");
    CHECK(!keep(RRP_KEY_DECKSELECT, 0) && LK(D3.side) == -1, "G24 again: that is the player's own 1 to 2"); t_act = 1; WANT(t_desk.row && t_desk.act == 2, "G24 the boxes: 2");
    CHECK(keep(RRP_KEY_DECKSELECT, 0) && LK(D3.side) == 0, "G24 again: deck 3"); WANT(t_desk.row && t_desk.left == 3 && t_desk.d[0].rest && !t_desk.d[2].rest, "G24 the boxes: 3, and deck 1 is dimmed"); later(3000); WANT(!t_desk.row && t_desk.left == 3, "G24 the boxes go, the sign stays");
    CHECK(!shifted(RRP_KEY_DECKSELECT, 0) && LK(D3.side) == 0, "G24 SHIFT + DECK 1/2 is stock"); CHECK(!keep(RRP_KEY_DECKSELECT, 0) && LK(D3.side) == -1, "G24 on deck 3 with 2 in the player's hand: 3 to 1 goes to the player as well, so that it stands on 1"); t_act = 0; keep(RRP_KEY_VINYL, 1); polls(60);
    xd_get(0, &i); CHECK(LK(D3.side) == 0 && i.state == XD_READY && i.id == 11 && loads() == l + 1 && !m_busy, "G24 all that moved no song");
    /* 4: SYNC is the MASTER */
    sync_key(1); polls(60); sync_key(0); polls(60); CHECK(!strcmp(word(), "SYNC OFF: THE TEMPO IS YOURS") && LK(D3.in.sync) == DC_SY_OFF, "G25 it stands, SYNC tapped: off, as on decks 1 and 2"); sync_key(1); polls(60); sync_key(0); polls(60); CHECK(!strcmp(word(), "SYNC ON: WITH MASTER (1)") && LK(D3.in.sync) == DC_SY_ON, "G25 and once more: on"); key(RRP_KEY_PLAY, 0); comes_in(); CHECK(in_time(15000) && LK(D3.ref) == 0, "G25 PLAY: in time with deck 1, the MASTER"); WANT(SIGN_SYNC(), "G25 and CDJ View's deck 3 has the SYNC sign");
    jog_step(0, 3.f); polls(30); jog_step(0, 3.f); polls(30); sync_key(1); polls(60); sync_key(0); polls(60); sync_key(1); polls(60); sync_key(0); polls(60); CHECK(!strcmp(word(), "SYNC ON: WITH MASTER (1)") && desk_says("SYNC on: with MASTER (1)") && UNTIL(!t_desk.care), "G25 nudged away, SYNC off and on: it says that it is in sync again, and with whom"); CHECK(in_time(8000), "G25 and it is");
    { uint8_t b[32] = { 0 }; float t = 0.f; memcpy(b + RRP_KEY_TEMPO_AT, &t, 4); t_key(RRP_KEY_TEMPO, 1, RRP_OP_ANALOG, b); t = 0.1f; memcpy(b + RRP_KEY_TEMPO_AT, &t, 4); k = t_key(RRP_KEY_TEMPO, 1, RRP_OP_ANALOG, b); } polls(100); xd_get(0, &i); int32_t own = i.tempo; CHECK(k && own != dc_t(12600, 12800) && !strcmp(word(), "SYNC OFF: THE TEMPO IS YOURS"), "G25 its slider: its own tempo, and SYNC is off"); WANT(!SIGN_SYNC(), "G25 and the sign is gone");
    sync_key(1); polls(60); sync_key(0); for (int n = 0; n < 100 && i.tempo != dc_t(12600, 12800); n++) { polls(100); xd_get(0, &i); } CHECK(i.tempo == dc_t(12600, 12800) && in_time(15000), "G25 SYNC: MASTER's tempo and beat again");
    /* the MASTER moves to deck 2 */
    __atomic_store_n(&t_plays[1], 1, __ATOMIC_SEQ_CST); polls(400); CHECK(LK(D3.ref) == 0, "G26 deck 2 plays too: still with the MASTER"); t_master = 1; polls(700); CHECK(LK(D3.ref) == 1 && !strcmp(word(), "SYNC ON: WITH MASTER (2)"), "G26 deck 2 becomes the MASTER: deck 3 follows that one"); xd_get(0, &i); CHECK(i.state == XD_PLAYING && in_time(20000), "G26 without a stop");
    __atomic_store_n(&t_plays[1], 0, __ATOMIC_SEQ_CST); polls(200); sync_key(1); polls(60); sync_key(0); polls(60); sync_key(1); polls(60); sync_key(0); polls(60); xd_get(0, &i); CHECK(i.state == XD_PLAYING && !strncmp(word(), "MASTER (2) STOPPED", 18), "G26 the MASTER stands, deck 1 plays: no guess, it says so and plays on");
    key(RRP_KEY_CUE, 0); polls(200); key(RRP_KEY_PLAY, 0); polls(100); xd_get(0, &i); CHECK(i.state == XD_PLAYING && LK(D3.s.st) != DC_S_COMING && !strncmp(word(), "MASTER (2) STOPPED", 18), "G26 PLAY then: it starts at once and says why not in time");
    key(RRP_KEY_CUE, 0); polls(100); t_master = 0; t_grid = 0; polls(300); key(RRP_KEY_PLAY, 0); polls(100); xd_get(0, &i); CHECK(i.state == XD_PLAYING && LK(D3.s.st) != DC_S_COMING && i.tempo == dc_t(12600, 12800), "G26 the MASTER's beats are not known: at once, at its tempo"); t_grid = 1;
    /* SHIFT + LOAD once it is off again */
    set("off"); is_down(6000); later(60000); polls(40); CHECK(shifted(RRP_KEY_LOAD, 2) && shifted(RRP_KEY_LOAD, 1), "G27 switched off, a minute later: SHIFT + LOAD still never goes to deck 1 or 2"); t_to = NULL; polls(80); CHECK(t_note && t_note->h == DC_LINE_H && !strcmp(t_desk.next, "Extra decks are off. MENU: Number of decks"), "G27 and a line says what it is");
    t_view = 1; shifted(RRP_KEY_LOAD, 1); polls(80); CHECK(t_note && t_note->h == DC_LINE_H && t_note->y > 400, "G27 over CDJ View too"); t_view = 0; later(5000); polls(80); CHECK(!t_note, "G27 and it goes"); CHECK(!keep(RRP_KEY_LOAD, 1), "G27 plain LOAD is the player's");
}
/* bass and highs on MIC EQ LOW and HI */
static _Atomic float t_knob[2] = { 0.9f, 0.1f }; static _Atomic unsigned t_nknob[2]; static _Atomic int t_micoff = 1, t_fxeq = 1, t_lent, t_riser;          /* FX EQ is on, as delivered */
int xrr_mic_knob_get(int high, xrr_mic_knob *k) { k->v = t_knob[high]; k->events = t_nknob[high]; k->odd = 0; k->riser = t_riser && t_lent < 2; return 0; }
int xrr_fxeq_info(int *l, int *h, int *off) { *l = *h = 0; *off = t_micoff; return t_fxeq && !t_lent ? 0 : -1; }
void xrr_fxeq_lend(int d) { t_lent = d; }
static _Atomic float t_eqs[2][3] = { { 1, 1, 1 }, { 1, 1, 1 } }; static _Atomic int t_neq;
#define t_eq t_eqs[0]
int xd_eq(int x, float b, float m, float h) { t_eqs[x][0] = b; t_eqs[x][1] = m; t_eqs[x][2] = h; t_neq++; return XD_OK; }
static _Atomic int t_isos[2]; int xd_isolator(int x, int on) { t_isos[x] = on; return XD_OK; }
static void turn(int high, float v) { t_knob[high] = v; t_nknob[high]++; polls(60); }
static const char *word(void) { static struct dc_words w; struct dc_more m = { 0, 0, 0, 0 }; dc_lock(0); dc_words(&D3.h, &D3.in, &m, &w); dc_unlock(); return w.say; }
static void mic_eq(void)
{
    struct xd_info i = { 0 };
    set("off"); polls(900); t_neq = 0; turn(0, 0.f); CHECK(!t_neq, "G13 deck 3 is off: nobody asks for the knobs");
    set("mix"); set_fader("left"); polls(900);
    t_curve = 1; int iso = UNTIL(t_isos[0] == 1); t_curve = 0; iso &= UNTIL(t_isos[0] == 0); CHECK(iso, "G12b the player's EQ curve goes to ISOLATOR and back: deck 3's knobs follow it");
    turn(0, 0.5f); turn(0, 0.f); CHECK(t_eq[0] == 1.f, "G13 no song on it: the knob does nothing yet");
    for (int n = 0; n < 20 && (i.state != XD_READY || i.id != 11); n++) { xrr_deckc_list_load(0); polls(300); xd_get(0, &i); }
    CHECK(t_eq[0] == 0.f && t_eq[2] == 1.f && LK(D3.in.low) == -100, "G13 a new song begins without its bass, the highs as in the song");
    turn(0, 0.f); turn(0, 0.5f); CHECK(t_eq[0] == 1.f && !strcmp(word(), "DECK 3: BASS AS IN THE SONG"), "G13 from the left end up to the middle: the bass is there");
    i.state = XD_EMPTY; for (int n = 0; n < 20 && (i.state != XD_READY || i.id != 11); n++) { xrr_deckc_list_load(0); polls(300); xd_get(0, &i); }
    CHECK(t_eq[0] == 0.f && LK(D3.picks) & DC_EQ_LOW, "G13 the next song: without it again, wherever the knob is");
    turn(0, 0.8f); CHECK(t_eq[0] == 0.f && !strcmp(word(), "MIC EQ LOW: FIRST ALL THE WAY LEFT"), "G13 a knob that was somewhere: nothing changes, and the line says what to do");
    turn(0, 0.f); CHECK(t_eq[0] == 0.f && t_eq[1] == 1.f && t_eq[2] == 1.f && !strcmp(word(), "DECK 3: BASS OFF"), "G13 all the way left: the bass is gone, the rest stays");
    turn(1, 0.45f); turn(1, 0.55f); turn(1, 1.f); CHECK(t_eq[2] == 2.f && !strcmp(word(), "DECK 3: HIGHS 200 %"), "G13 HI all the way right: twice the highs");
    turn(1, 0.5f); CHECK(t_eq[2] == 1.f, "G13 and back in the middle: as in the song");
    t_micoff = 0; turn(0, 0.5f); turn(0, 0.8f); CHECK(t_eq[0] == 0.f, "G13 MIC is on and its EQ is turned: deck 3's bass does not come back by itself");
    t_micoff = 1; polls(60); turn(0, 0.7f); CHECK(t_eq[0] == 0.f && strstr(word(), "MIC EQ LOW"), "G13 MIC off again: still not");
    turn(0, 0.f); turn(0, 0.24f); CHECK(t_eq[0] > 0.2f && t_eq[0] < 0.3f, "G13 only where it was left the knob has it again");
    CHECK(t_fxeq && t_lent, "G13 all this with FX EQ on, as delivered: with deck 3 on the knobs are deck 3's"); turn(0, 0.f); t_riser = 1; turn(0, 0.6f); CHECK(t_eq[0] == 0.f, "G13 with RISER on they are the riser's"); t_riser = 0;
    set("off"); polls(900); set("mix"); polls(900); CHECK(t_eq[0] == 1.f, "G13 switched off and on: as in the song until one is loaded"); t_riser = 1; i.state = XD_EMPTY; for (int n = 0; n < 20 && (i.state != XD_READY || i.id != 11); n++) { xrr_deckc_list_load(0); polls(300); xd_get(0, &i); } CHECK(t_eq[0] == 1.f, "G13 the knobs are the riser's: who could not bring the bass in has it from the start"); t_riser = 0; set("off"); polls(900); CHECK(!t_lent, "G13 deck 3 off: FX EQ has its knobs back");
}
/* deck 3 as a row or a column of CDJ View: what the painters are told (they have their own test, host_deckview_test.c) */
#define xrr_deck3_shown scene_shown
#include "../src/mods/deckc/dc_scene.c"
#undef xrr_deck3_shown
static struct desk t_three; static struct cdjv_deck t_song; static int t_big, t_drawn;
int three_draw(const struct cdjv_state *s, const struct cdjv_deck *song, const struct desk *k, int big, struct cdjv_canvas *c) { (void)s; t_three = *k; t_song = *song; t_big = big; t_drawn++; c->priv[0] = 7; return 3; }
int vj_look(struct vj_seen *w, const struct desk *k, int decks, long now) { (void)w; (void)k; (void)decks; (void)now; return 0; }          /* VJ View's strip: host_vjdecks_test.c */
void vj_strip_draw(uint16_t *px, const struct desk *k, int decks, const struct vj_seen *w, int line, long now) { (void)px; (void)k; (void)decks; (void)w; (void)line; (void)now; }
static void scene(void)
{
    static struct cdjv_state s; static struct cdjv_canvas c; struct xd_info i = { 0 }; const struct desk_deck *d = &t_three.d[2];
    s.layout = CDJV_VERTICAL; s.deck[0].have = CDJV_MIX | CDJV_TITLE; s.deck[0].title = "Mine"; s.deck[0].level = 256; s.deck[0].loaded = s.deck[0].playing = 1; s.show = 1;
    set("off"); polls(900); c.priv[0] = 5; CHECK(xrr_deck3_draw(&s, &c) < 0 && c.priv[0] == 5 && !scene_shown(), "G12 deck 3 is off: CDJ View draws what it always does, nothing is touched");
    set("mix"); set_fader("left"); polls(700); xrr_deckc_show(3); c.priv[1] = 9; CHECK(xrr_deck3_draw(&s, &c) == 3 && !c.priv[1] && scene_shown() && d->state == DS_EMPTY && !strcmp(d->title, "NO SONG") && strstr(t_three.next, "SHIFT + LOAD 1"), "G12 explicitly revealed, no song: three decks all the same, the third is empty and says how to fill it");
    CHECK(t_big == 1 && t_three.d[0].state == DS_AIR && t_three.d[0].level == 1000 && !strcmp(t_three.d[0].title, "Mine") && t_three.d[1].state == DS_EMPTY, "G12 decks 1 and 2 as CDJ View has them");
    for (int n = 0; n < 20 && (i.state != XD_READY || i.id != 11); n++) { xrr_deckc_list_load(0); polls(300); xd_get(0, &i); }
    xrr_deck3_draw(&s, &c); CHECK(d->state == DS_READY && d->hand && t_big == 2 && !strcmp(d->title, "First") && (strstr(t_three.next, "PLAY 1: start Deck 3") || (LK(D3.known) & DC_KN_PLAY && !t_three.next[0])), "G12 a song on it: READY, it is the large one, and PLAY of its side comes next");
    key(RRP_KEY_PLAY, 0); polls(100); xrr_deck3_draw(&s, &c); int soon = d->state == DS_SOON; comes_in(); int n = xrr_deck3_draw(&s, &c);
    CHECK(!soon && n == 3 && d->play == 2 && t_song.nbeats == 400, "G12 PLAY: it runs at once, with its beats");
    int32_t at = 0; for (n = 0; n < 60 && (!xd_where(0, &at) || at <= 0); n++) polls(100);
    CHECK(in_time(15000), "G12 it is in time");
    xrr_deck3_draw(&s, &c); uint32_t was = t_song.pos_smp; usleep(20000); xrr_deck3_draw(&s, &c); CHECK(t_song.pos_smp > was, "G12 its place is this moment's, not that of deck 3's last look");
    if (d->state != DS_PHONES) printf("    state %d cue %d level %d next %s\n", d->state, d->cue, d->level, t_three.next);
    CHECK(d->state == DS_PHONES && d->cue == 1 && !d->level, "G12 HEADPHONES: nobody else hears it");
    for (int x = 500; x >= 0; x -= 100) { cross(x); polls(20); } xrr_deck3_draw(&s, &c); polls(60); xrr_deck3_draw(&s, &c); CHECK((strstr(t_three.next, "CROSSFADER right") || (LK(D3.known) & DC_KN_ROOM && !t_three.next[0])), "G12 the crossfader was at its silent end: now the other way");
    for (int x = 0; x <= 600; x += 100) { cross(x); polls(20); } polls(60); xrr_deck3_draw(&s, &c); CHECK(d->state == DS_AIR && d->level > 400 && d->fader.now == d->level && !d->fader.pick, "G12 IN THE MIX, as loud as the crossfader is open");
    /* the mixer */
    t_view = 1; polls(100); CHECK(!t_note, "G15 CDJ View has deck 3 in its picture: nothing lies over it");
    deck_held(); WANT(t_note && t_note->w == MIXER_W && t_note->h == mixer_h(3) && t_desk.d[2].state == DS_AIR, "G15 DECK 1/2 held: the mixer, with deck 3 in it"); CHECK(LK(D3.h.side) == 0, "G15 the hands stay on deck 3"); n = t_drawn; CHECK(xrr_deck3_draw(&s, &c) == 3 && t_drawn > n && scene_shown(), "G15 it is a small panel: CDJ View goes on under it");
    /* test15, 26 December: the mixer was open while a test had its box over it. VJ View gave way to CDJ View, and that stayed black for 50 seconds */
    { static struct cdjv_canvas fresh; uint8_t z[32] = { 0 };
      CHECK(xrr_deck3_draw(&s, &fresh) == 3 && xrr_deck3_draw(&s, &fresh) == 3, "G31 the mixer is open and CDJ View has a new picture: that is drawn, never left black");
      t_over = 1; WANT(!DS.page && xrr_deck3_draw(&s, &c) == 3, "G31 another mod's box hides the mixer: CDJ View draws, for it is what one sees");
      int took = t_key(RRP_KEY_KNOB, 0, RRP_OP_DOWN, z) + t_key(RRP_KEY_KNOB, 0, RRP_OP_UP, z); polls(60); CHECK(!took, "G31 PUSH is for that box");
      t_over = 0; WANT(DS.page == DC_PAGE_MIXER && t_note && t_note->h == mixer_h(3), "G31 the box goes: the mixer is there again"); }
    key(RRP_KEY_BACK, 0); WANT(!t_note && !DS.mixer && xrr_deck3_draw(&s, &c) == 3, "G15 BACK closes it too, and CDJ View draws again");
    t_over = 1; deck_held(); CHECK(!DS.mixer, "G31 DECK 1/2 held under a box: the mixer does not open where nobody sees it"); t_over = 0; polls(60);
    t_view = 0; deck_held(); WANT(t_note && t_note->h == mixer_h(3), "G15 the same key over the stock screen"); __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST);
    WANT(t_desk.d[0].play == 2 && !strncmp(t_desk.d[0].title, "Song ", 5) && t_desk.d[0].fader.there, "G15 decks 1 and 2 are read from the player there, with their titles");
    { uint8_t z[32] = { 0 }; t_key(RRP_KEY_DECKSELECT, 0, RRP_OP_DOWN, z); t_key(RRP_KEY_DECKSELECT, 0, RRP_OP_UP, z); polls(100); CHECK(DS.mixer && LK(D3.h.side) == -1, "G15 tapped over the mixer: it stays, the hands go on"); if (LK(D3.h.side) < 0) key(RRP_KEY_VINYL, 0); }
    deck_held(); WANT(t_note && t_note->h == STRIP_H && !DS.mixer, "G15 held once more: closed, the strip is back");
    uint8_t b[32] = { 0 }; CHECK(!t_key(RRP_KEY_TAGTRACK, 0, RRP_OP_DOWN, b) && !t_key(RRP_KEY_TAGTRACK, 0, RRP_OP_UP, b) && !DS.mixer, "G15 TAG TRACK is not deck 3's any more");
    t_list = 1; deck_held(); CHECK(!DS.mixer, "G15 over a list it does not come"); t_list = 0; t_ours = 1; deck_held(); CHECK(!DS.mixer, "G15 nor over ours"); t_ours = 0;
    deck_held(); WANT(DS.mixer, "G15 there again"); cross(0); set("off"); polls(900); n = xrr_deck3_draw(&s, &c); CHECK(n < 0 && !scene_shown() && !DS.mixer && !DS.page && !t_note, "G12 switched off: two decks again, no mixer"); CHECK(!t_key(RRP_KEY_DECKSELECT, 0, RRP_OP_DOWN, b) && !t_key(RRP_KEY_DECKSELECT, 0, RRP_OP_UP, b), "G15 and DECK 1/2 is as it always was");
}
/* "Show me how": from nothing to the last step, with deck 3 switched off before, and never a way into the room */
static int step_at(int step, int done) { for (int n = 0; n < 60; n++) { if (LK(D3.teach.on) && LK(D3.teach.t.step) == step && LK(D3.teach.t.done) == done) return 1; polls(100); } return 0; }
static void teach(void)
{
    struct xd_info i = { 0 }; int ok = 1, bad = X.bad, heard = X.heard; uint8_t b[32] = { 0 };
    set("off"); polls(900); cross(500); t_teach_on = 1; polls(900); E_IN; int ways = X.ways; E_OUT;
    CHECK(LK(D3.teach.on) && dk_mode == DC_PHONES && ways == XD_PHONES && t_note && t_note->h == CDJV_H && t_teach.step == TEACH_LOAD, "G16 Show me how: deck 3 is on, in the headphones only, and the page is there");
    for (int n = 0; n < 20 && (i.state != XD_READY || i.id != 11); n++) { xrr_deckc_list_load(0); polls(300); xd_get(0, &i); }
    ok &= step_at(TEACH_PLAY, 0); CHECK(ok, "G16 a song is on deck 3: the next step");
    key(RRP_KEY_PLAY, 0); polls(60); E_IN; int mute = X.vol == 0; E_OUT; CHECK(LK(D3.s.st) == DC_S_COMING && mute, "G16 PLAY in the lesson waits for the bar, as its page says"); for (int n = 0; n < 100 && LK(D3.teach.t.step) == TEACH_PLAY; n++) polls(100); ok = step_at(TEACH_HEAR, 0) && step_at(TEACH_TIME, 0); for (int n = 0; n < 30 && LK(D3.teach.t.step) == TEACH_TIME; n++) polls(1000); ok &= step_at(TEACH_FADER, 0); if (!ok) printf("    step %d wait %d done %d time %d mode %d\n", LK(D3.teach.t.step), LK(D3.teach.t.wait), LK(D3.teach.t.done), LK(dc_sync_time(&D3.s, &D3.l, &D3.g)), dk_mode);
    CHECK(ok, "G16 PLAY, MIXING is where it is heard, it is in time: on to the fader");
    for (int x = 500; x >= 0; x -= 100) { cross(x); polls(20); } for (int x = 0; x <= 700; x += 100) { cross(x); polls(20); } E_IN; ok = X.fader == 0 && X.heard == heard && !(X.want & XD_MIX); E_OUT; if (!ok || LK(D3.teach_pct) <= 50) printf("    fader %.2f heard %d want %d, page %d %%, state %d\n", X.fader, X.heard, X.want, LK(D3.teach_pct), LK(D3.teach_xf));
    CHECK(ok && LK(D3.teach_pct) > 50, "G16 the crossfader shows on the page and goes nowhere");
    ok = step_at(TEACH_BASS, 0); CHECK(ok && LK(D3.in.low) == -100, "G16 the bass is off"); t_knob[0] = 0; t_nknob[0]++; polls(60); t_knob[0] = 0.5f; t_nknob[0]++; polls(60);
    ok = step_at(TEACH_OUT, 0); CHECK(ok && LK(D3.in.low) == 0, "G16 MIC EQ LOW left, then up: its bass is there"); for (int x = 700; x >= 0; x -= 100) { cross(x); polls(20); } ok = step_at(TEACH_BACK, 0); CHECK(ok, "G16 the crossfader all the way back: on to the last");
    key(RRP_KEY_VINYL, 0); for (int n = 0; n < 80 && t_teach_on; n++) { later(100); polls(50); }
    polls(300); CHECK(!t_teach_on && !LK(D3.teach.on) && dk_mode == DC_MIX && !strcmp(t_set, "mix") && X.bad == bad && faded() == 0, "G16 all done: deck 3 stays on, on MIX and silent there until its fader was down once");
    set("off"); polls(900); t_teach_on = 1; polls(900); ok = LK(D3.teach.on); key(RRP_KEY_BACK, 0); polls(900); CHECK(ok && !LK(D3.teach.on) && !t_teach_on && dk_state == DOWN && !t_note, "G16 BACK leaves it, and deck 3 is off as before");
}
/* somebody else shows deck C: the box stays away, a message comes; and he gets all there is to show */
static void shown_elsewhere(void)
{
    struct xd_info i = { 0 };
    set("mix"); set_fader("left"); polls(700); for (int n = 0; n < 20 && (i.state != XD_READY || i.id != 11); n++) { xrr_deckc_list_load(0); polls(300); xd_get(0, &i); }
    key(RRP_KEY_PLAY, 0); later(4000); polls(400); CHECK(t_note && t_note->h == STRIP_H && t_note->y == STRIP_Y, "G10 the strip is there");
    set_stock("swap"); polls(200); CHECK(t_note && t_note->w == SWAP_W && t_note->h == SWAP_H && t_note->y == SWAP_Y && !t_note->x && t_box[0] && !t_box[1], "G10b the other way: Deck 3 has the place of deck 1"); polls(200);
    dc_lock(0); const int side = dc_decks[0].h.side; dc_decks[0].h.side = -1; dc_unlock(); polls(120); CHECK(!t_note || t_note->h == DC_LINE_H, "G10c the left side is deck 1's: the stock screen, at most the line"); dc_lock(0); dc_decks[0].h.side = side; dc_unlock(); polls(200); CHECK(t_note && t_note->h == SWAP_H, "G10d and Deck 3 again");
    t_sees = 1; polls(300); CHECK(t_note && t_note->see && t_note->w == CDJV_W && t_note->h == CDJV_H && t_foot[0] && !t_foot[1], "G10g with a see-through layer the words at the bottom are Deck 3's too");
    CHECK(px_is(300, 60) && px_is(100, 312) == 0x0020 && px_is(399, 479) == 0x0020 && !px_is(750, 20) && !px_is(100, 200) && !px_is(500, 400), "G10h Deck 3's panels have no hole, for our black is not the see-through one; Beat FX and deck 2 are the player's");
    /* DECK 1/2 and VINYL: the panels are there with the next picture, also while the row of boxes is there; the view stays the same */
    const rrp_view *up = t_note; dc_lock(0); const int hd = dc_decks[0].h.side; dc_decks[0].h.side = -1; dc_decks[0].side = -1; dc_unlock(); polls(120); CHECK(!t_note || (!px_is(300, 40) && !px_is(100, 330)), "G10i back on deck 1: nothing of Deck 3 is left");
    dc_lock(0); dc_decks[0].h.side = dc_decks[0].side = hd; dc_decks[0].h.tap_at = xrr_now_ms(); dc_unlock(); polls(120);
    CHECK(t_note == up && px_is(300, 40) && px_is(100, 330) && px_is(300, 150) == 0x5555, "G10j DECK 1/2 to Deck 3: its panels are there within 120 ms, with the row of boxes; up to 18c the row was alone for 2.5 s");
    later(3000); polls(200); CHECK(t_note == up && px_is(300, 40) && px_is(300, 150) != 0x5555, "G10j then the row goes, and the view is the same: no other mode of the display unit");
    t_says[0] = 1; polls(120); CHECK(!t_note || !px_is(300, 60), "G10k the player has a message on deck 1: it is seen"); t_says[0] = 0; t_says[1] = 1; polls(120); CHECK(t_note == up && px_is(300, 60), "G10k on deck 2: Deck 3 stays, up to 18c it went, too"); t_says[1] = 0;
    t_sees = 0; polls(200);
    t_list = 1; polls(100); CHECK(!t_note || t_note->w != SWAP_W, "G10e not over a list"); t_list = 0; set_stock("strip"); polls(200); CHECK(t_note && t_note->h == STRIP_H, "G10f the strip again"); t_view = 1; polls(100); CHECK(!t_note, "G10 a layout with three decks shows it: the box stays away");
    static struct dc_seen e; int is = dc_seen_get(&e) && e.is; pthread_mutex_lock(&dc_about_m); dc_waveform(0, &e.k, dc_about[0].gen); uint32_t beats = e.k.nbeats; pthread_mutex_unlock(&dc_about_m);
    CHECK(is && !strcmp(e.desk.d[2].title, "First") && e.k.playing && e.desk.d[2].hand && beats == 400 && e.k.bpm_own_x100 == 12600 && e.k.pitch_x100 == 158 && e.desk.d[2].cue == 1 && !e.desk.d[2].level, "G10 it gets the song, the beats, the tempo, who works it and who hears it");
    /* plain = ours, SHIFT = stock for MENU, BROWSE, TAG LIST, INFO, TRACK MARK: deck C keeps none of them, also not while it is in hand */
    static const unsigned RULE[] = { RRP_KEY_MENU, RRP_KEY_BROWSE, RRP_KEY_TAGLIST, RRP_KEY_INFO, RRP_KEY_TRACKMARK, RRP_KEY_KNOB }; int kept = 0; uint8_t none[32] = { 0 };
    for (int sh = 0; sh < 2; sh++) {
        if (sh) t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, none);
        for (unsigned n = 0; n < sizeof RULE / sizeof *RULE; n++) for (unsigned ch = 0; ch < 3; ch++) kept |= t_key(RULE[n], ch, RRP_OP_DOWN, none) | t_key(RULE[n], ch, RRP_OP_UP, none);
        if (sh) t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, none);
    }
    CHECK(!kept, "G11 the keys of the key rule go past deck C, with SHIFT and without");
    t_view = 0; t_list = 1; later(4000); polls(80); CHECK(!t_note, "G10 a list: nothing"); key(0x4110, 0); polls(80); CHECK(t_note && t_note->h == DC_LINE_H && t_desk.care, "G10 a message comes on the line at the bottom of it"); later(4000); polls(80); CHECK(!t_note, "G10 and goes"); t_list = 0; polls(80); CHECK(t_note && t_note->h == STRIP_H, "G10 the list is gone: the strip again");
    t_vj = 1; polls(80); CHECK(t_note && t_note->h == STRIP_H && t_note->y > 400, "G10 over VJ View it is at the bottom while its buttons are in hand");
    t_on_strip = 1; polls(80); CHECK(!t_note, "G10 not while VJ View has it on its own strip or among its decks"); t_on_strip = 0; polls(80); CHECK(t_note && t_note->h == STRIP_H, "G10 VJ View without them: at the bottom again"); t_vj = 0;
    set("off"); is_down(6000);
}
/* the clock begins again: a message goes away in its time, the look at the beats goes on, and a step of the wheel is a step */
static void over_the_wrap(void)
{
    struct xd_info i, j; char t[160];
    while (xd_clock() < T_WRAP - 400000) polls(20);
    key(0x4110, 0); int early = xd_clock() < T_WRAP; jog_step(0, 1.f); polls(50); CHECK(early && says(DC_W_NOT_HERE), "G8 a message, just before the clock begins again");
    while (xd_clock() < T_WRAP + 3000000) polls(50);
    dc_lock(0); int64_t us = D3.l.us, quiet = D3.s.quiet_us, late = xrr_now_ms() - D3.in.ms; dc_unlock();
    CHECK(!says(DC_W_NOT_HERE), "G8 three seconds after it the message is gone"); CHECK(us > T_WRAP && us > quiet && late >= 0 && late < 1000, "G8 it still corrects: the time it looks at went on, and is the keys' time");
    key(RRP_KEY_CUE, 0); polls(100); xd_seek(0, 441000); polls(60); xd_get(0, &i); CHECK(i.state == XD_READY, "G8 CUE: it stands");
    clock_before(5); jog_step(0, 0); usleep(8000); jog_step(0, 1.f); polls(80); xd_get(0, &j);
    snprintf(t, sizeof t, "G8 a step of the wheel over that moment moves the song by a step (%d samples)", (int)(j.pos - i.pos)); CHECK(j.pos >= i.pos && j.pos - i.pos < 4000, t);
}
/* The guard stops its song (24 December 2026, on the player): it stays on, says why, PLAY starts it again, and the room hears nothing by that */
static int desk_says(const char *w) { int ok = 0; for (int n = 0; n < 20 && !ok; n++) { polls(40); struct dc_seen e; dc_seen_get(&e); ok = strstr(e.desk.next, w) != NULL; } return ok; }
static void stopped_by_the_guard(void)
{
    struct xd_info i = { 0 }; uint8_t b[32] = { 0 }; int offs = t_offs;
    t_view = 0; set("mix"); set_fader("left"); cross(500); polls(900); for (int n = 0; n < 20 && i.state != XD_READY; n++) { xrr_deckc_list_load(0); polls(300); xd_get(0, &i); }
    polls(700); xd_get(0, &i); int32_t at = dc_t(i.bpm_x100, 12800); CHECK(i.state == XD_READY && i.tempo == at && i.master_tempo == 0, "G18 it stands: it has the tempo of the deck that plays already, before PLAY (1.6 %: no Master Tempo)");
    __atomic_store_n(&t_bpm, 13800, __ATOMIC_SEQ_CST); polls(900); xd_get(0, &i); at = dc_t(i.bpm_x100, 13800); CHECK(i.tempo == at && i.master_tempo == 1 && i.pos == 0, "G18 that deck's slider goes up by 10 BPM: the same here, now with Master Tempo, and it stands where it stood");
    __atomic_store_n(&t_plays[0], 0, __ATOMIC_SEQ_CST); polls(900); xd_get(0, &i); CHECK(i.tempo == 0 && !i.master_tempo, "G18 that deck stops: its own tempo again"); __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST); polls(900); xd_get(0, &i); CHECK(i.tempo == at, "G18 and on again");
    key(RRP_KEY_PLAY, 0); polls(300); xd_get(0, &i); CHECK(i.state == XD_PLAYING && i.tempo == at, "G18 PLAY"); comes_in(); cross(0); polls(60); cross(700); polls(100); CHECK(faded() > 0.5f, "G18 the room hears it");
    int bad = X.bad; __atomic_store_n(&t_late, 21, __ATOMIC_SEQ_CST); polls(900); CHECK(xd_hold_on(0, NULL), "G19 21 blocks late while it plays: it loops"); __atomic_store_n(&t_late, 21, __ATOMIC_SEQ_CST); polls(300); UNTIL((xd_get(0, &i), i.state == XD_READY && faded() == 0));
    CHECK(i.state == XD_READY && dk_state == UP && !DS.stopped_at && t_offs == offs && dc_mode_now() == DC_MIX && faded() == 0, "G19 and 21 more while it loops: the song is paused and out of the master, and deck 3 stays on");
    CHECK(desk_says("Deck 3 paused: too much at once. PLAY 1 restarts it"), "G19 it says why, and which button");
    t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, b); int mine = t_key(RRP_KEY_LOAD, 1, RRP_OP_DOWN, b); t_key(RRP_KEY_LOAD, 1, RRP_OP_UP, b); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, b); t_to = NULL; CHECK(mine, "G19 SHIFT + LOAD is deck 3's as before");
    key(RRP_KEY_PLAY, 0); comes_in(); xd_get(0, &i); CHECK(i.state == XD_PLAYING && !LK(D3.halted_at) && faded() == 0, "G19 PLAY 1: it plays again, the crossfader still stands open, the room hears nothing");
    cross(900); polls(100); CHECK(faded() == 0, "G19 the crossfader further up: nothing"); cross(0); polls(60); cross(700); polls(100); CHECK(faded() > 0.5f && X.bad == bad, "G19 all the way left once: from there on it opens"); cross(0); polls(60);
    __atomic_store_n(&t_late, 20, __ATOMIC_SEQ_CST); polls(2300); xd_get(0, &i); CHECK(i.state == XD_PLAYING, "G19 20 late in two seconds: not a stop, the limit is where it was");
    for (int k = 0; k < 6; k++) { key(RRP_KEY_PLAY, 0); polls(330); } polls(300); xd_get(0, &i); CHECK(dk_state == UP && !LK(D3.halted_at) && !DS.stopped_at && i.state == XD_PLAYING, "G19 PLAY 1 six times in two seconds: it plays, no fault");
    /* it goes off by itself: the same button may not load over deck 1 or 2 */
    key(RRP_KEY_CUE, 0); polls(100); __atomic_store_n(&t_gap, 9000, __ATOMIC_SEQ_CST); polls(400); CHECK(DS.stopped_at && t_offs == offs + 1, "G20 a gap in the sound while it only stands there: off, as ever");
    t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, b); mine = t_key(RRP_KEY_LOAD, 1, RRP_OP_DOWN, b); t_key(RRP_KEY_LOAD, 1, RRP_OP_UP, b); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, b); CHECK(mine, "G20 SHIFT + LOAD does not go to deck 1 then");
    CHECK(is_down(6000), "G20 it is gone"); CHECK(!t_to, "G20 a stopped load leaves no stock request behind"); __atomic_store_n(&t_bpm, 12800, __ATOMIC_SEQ_CST); set("off"); polls(100);
}
static int is_down(int ms) { for (; ms > 0; ms -= 20) { polls(20); later(400); E_IN; int on = X.on; E_OUT; if (!on && dk_state == DOWN && !__atomic_load_n(&g_threads, __ATOMIC_SEQ_CST)) return 1; } return 0; }

#include "host_dcrun_left.h"
#include "host_dcrun_pads.h"
#include "host_dcrun_cue.h"
#include "host_dcrun_back.h"
#include "host_dcrun_heard.h"
#include "host_dcrun_keep.h"
#include "host_dcrun_page.h"
#include "host_dcrun_own.h"
#include "host_dcrun_four.h"
#include "host_dcrun_channel.h"
#include "host_dcrun_off.h"
#include "host_dcrun_lights.h"
#include "host_dcrun_busy.h"
/* DCRUN_ONLY=back runs one part alone, for a quick look while building it; the whole test takes six minutes */
static void everything_at_once(void)
{
    struct xrr_deckc_now w; pthread_t th[4]; char t[300]; unsigned s = 7 + SEED;
    /* everything at once */
    pthread_create(&th[0], NULL, key_thread, NULL); pthread_create(&th[1], NULL, menu_thread, NULL); pthread_create(&th[2], NULL, test_thread, NULL); pthread_create(&th[3], NULL, strip_thread, NULL);
    static const char *V[] = { "off", "headphones", "mix", "headphones", "mix", "mix" };
    static const char *F[] = { "left", "right", "empty", "fader", "mic knobs" };
    for (int i = 0; i < 40; i++) { set(V[rnd(&s) % 6]); if (rnd(&s) % 4 == 0) set_fader(F[rnd(&s) % 5]); if (rnd(&s) % 5 == 0) set_decks(3 + (int)(rnd(&s) % 2)); if (rnd(&s) % 9 == 0) __atomic_store_n(&t_gap, 9000, __ATOMIC_SEQ_CST); if (rnd(&s) % 3 == 0) later(4000); polls(80 + (int)(rnd(&s) % 300)); }
    g_stop = 1; for (int i = 0; i < 4; i++) pthread_join(th[i], NULL);
    snprintf(t, sizeof t, "G5 all threads for %d s: %d keys, %d songs from the list, %d looks of the deck test (%d times asked), %d starts, %d loads, %d times playing; no picture or word half done", 40 * 230 / 1000, g_moves[0], g_moves[1], g_moves[2], g_asked, X.cycles, loads(), X.plays);
    CHECK(X.cycles > 3 && loads() > 5 && X.plays > 2 && g_asked > 1 && !g_torn, t);
    set("off"); CHECK(is_down(6000) && !t_four, "G6 off: the engine is let go, all threads are gone, deck 4 too"); set_decks(3); for (int i = 0; i < 100 && dc_song_reading(0); i++) usleep(10000);
    /* a gap or a key in the last moment: the line that says why Deck 3 went stands for its time, also when it is off. Nothing else may, and it goes by itself */
    { const long now = xrr_now_ms(); const int why = (DS.stopped_at && now - DS.stopped_at < 10000) || (DS.off_at && now - DS.off_at < DC_WHY_MS); if (t_note) printf("     a note of %d rows, %s\n", t_note->h, why ? "it says why" : "without a reason");
      CHECK(!t_note || why, "G6 what is still on the screen says why Deck 3 went"); later(60000); polls(80); }
    xrr_deckc_now(&w); if (dc_song_reading(0) || dc_about[0].beats || t_note || w.state != XRR_DC_NONE) printf("     reads %d, beats %d, note %d, state %d, deck 4 beats %d\n", dc_song_reading(0), dc_about[0].beats != NULL, !!t_note, w.state, dc_about[1].beats != NULL);
    CHECK(!dc_song_reading(0) && !dc_about[0].beats && !dc_about[1].beats && !t_note && w.state == XRR_DC_NONE, "G6 the files' reader too; no beats held, nothing on the screen");
}
#include "host_dcrun_shown.h"
#include "host_dcrun_asleep.h"
static int only(const char *what)
{
    static const struct { const char *n; void (*f)(void); } P[] = { { "beside", only_one }, { "new_keys", new_keys }, { "back", comes_back }, { "left", left_side }, { "around", left_around }, { "heard", heard }, { "keep", kept }, { "page", hidden_page }, { "scene", scene }, { "pads", pads }, { "teach", teach }, { "own", own_knobs }, { "cue", own_cue }, { "four", four_decks }, { "channel", channels }, { "empty", empty_cue_sides }, { "off", switched_off }, { "lights", side_lights }, { "busy", busy }, { "shown", which_decks }, { "elsewhere", shown_elsewhere }, { "every", everything_at_once }, { "asleep", asleep } };
    clock_before(6000); library(); deckc_init(); polls(50);
    for (unsigned i = 0; i < sizeof P / sizeof *P; i++) if (!strcmp(what, P[i].n)) P[i].f();
    printf("RESULT ONLY %s (%d checks, %d failures)\n", what, checks, fails);
    return fails != 0;
}
int main(void)
{
    int rc = left_refused(); if (rc) return rc;
    if (getenv("DCRUN_ONLY")) return only(getenv("DCRUN_ONLY"));
    char t[180]; pthread_t th[4]; unsigned s = 21; struct xrr_deckc_now w;
    clock_before(6000); library(); CHECK(!deckc_init(), "G1 the module starts"); polls(50); CHECK(!X.on && !g_threads && t_key, "G1 off: no engine or extra-deck thread; SHIFT + LOAD routing is installed");
    CHECK(xrr_deckc_shows() == 2 && xrr_deckc_ready() && !DS.ever, "G1 cold boot: two visible decks, ready in the background, no legacy reveal");
    /* in the headphones, as the hand does it */
    set("mix"); polls(700); xrr_deckc_list_load(0); polls(300); uint8_t b[32] = { 0 };
    CHECK(loads() == 1 && LK(D3.side) == 0, "G2 on, and our list loads a song on deck 3: the left side works it"); key(RRP_KEY_PLAY, 0); polls(400);
    { struct xd_info i; xd_get(0, &i); CHECK(i.state == XD_PLAYING && i.tempo == 1587, "G2 PLAY 1 plays it, 126 at the tempo of 128"); } CHECK(LK(D3.beats) == 400, "G2 with its beats from the analysis file"); over_the_wrap(); key(RRP_KEY_PLAY, 0); polls(300);
    __atomic_store_n(&t_gap, 9000, __ATOMIC_SEQ_CST); polls(400); CHECK(xd_hold_on(0, NULL) && !LK(D3.halted_at) && !DS.stopped_at && t_offs == 0, "G3 a gap of 9 ms while it plays: it loops, nothing is paused"); set("off"); is_down(3000);
    CHECK(X.bad == 0, "G4 nobody asked for a way to the speakers");
    /* the crossfader */
    set("mix"); polls(700); xrr_deckc_list_load(0); polls(300); key(RRP_KEY_PLAY, 0); polls(300); cross(700); polls(100); cross(300); polls(100);
    { E_IN; int ok = X.i.state == XD_PLAYING && X.ways == (XD_PHONES | XD_MIX) && X.want == (XD_PHONES | XD_MIX) && !X.heard && X.fader == 0; E_OUT; CHECK(ok, "G7 mix, on the crossfader: it plays, the crossfader is moved about in the middle, the room hears nothing"); }
    cross(0); polls(100); cross(600); polls(100); { E_IN; int ok = X.heard && X.fader > 0.4f && X.fader < 0.6f && X.want == (XD_PHONES | XD_MIX); E_OUT; CHECK(ok, "G7 after its silent end it works"); }
    cross(1000); polls(100); { E_IN; int ok = X.fader == 1 && X.want == (XD_PHONES | XD_MIX); E_OUT; CHECK(ok, "G7 open to the end: the headphones keep it, its CUE is on"); }
    __atomic_store_n(&t_thru, 0, __ATOMIC_SEQ_CST); polls(100); { E_IN; int ok = X.fader == 0; E_OUT; CHECK(ok, "G7 the switch leaves THRU: out of the master"); } __atomic_store_n(&t_thru, 1, __ATOMIC_SEQ_CST); cross(0); polls(60); cross(800); polls(60);
    set_fader("empty"); polls(200); { E_IN; int ok = X.ways == (XD_PHONES | XD_DECK1 | XD_DECK2) && !(X.want & XD_MIX); E_OUT; CHECK(ok, "G7 the setting goes to EMPTY DECK while it plays: out of the master, the other way is in"); }
    set_fader("left"); cross(500); polls(300); cross(0); polls(60); cross(700); polls(60); __atomic_store_n(&t_gap, 9000, __ATOMIC_SEQ_CST); polls(400); CHECK(xd_hold_on(0, NULL) && faded() > 0, "G7 a gap while the room hears it: it loops, still on the crossfader"); polls(500); __atomic_store_n(&t_gap, 9000, __ATOMIC_SEQ_CST); polls(400); cross(900); polls(100);
    { CHECK(faded() == 0 && LK(D3.halted_at) && X.bad == 0, "G7 another gap while it loops: it is paused, and the crossfader does not bring it back"); set("off"); is_down(3000); }
    stopped_by_the_guard();
    only_one(); shown_elsewhere(); scene(); mic_eq(); teach(); hand_over(); new_keys(); same_moment(); painter(); called_off(); slip_loop(); pads(); cues(); song_start(); kept(); at_once(); cues_snap(); own_cue(); left_side(); left_around(); left_lesson(); lesson_ends_in_the_gap(); comes_back(); heard(); hidden_page(); own_knobs(); four_decks(); channels(); empty_cue_sides(); side_lights(); busy(); switched_off();
    which_decks(); everything_at_once();
    { char p[128]; snprintf(p, sizeof p, "%s/ANLZ0000.DAT", t_dir); unlink(p); rmdir(t_dir); }
    left_after();
    CHECK(!t_gaps, "G17 the thread that hands the song over never sees a deck half read");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
#endif
