/* host_decks_test.c -- ExtendRR: host test of src/mods/decks, the extra decks' engine (files, threads, commands, EQ).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A song's file is somebody else's data and is read inside the player: so broken ones by the thousand. Then the whole
 * engine with its three threads, an audio thread and another one that gives commands without rest; the songs are WAV
 * files whose samples say their own place, so every block that comes out can be checked. The player's MP3 decoder and tempo
 * engine are stand-ins here; the real ones ran with these files in the real program.
 */
#if !defined(__ARM_NEON)
#include <stdio.h>
int main(void) { printf("RESULT ALL_PASS (0 checks: the extra decks' code is for ARM with NEON)\n"); return 0; }
#else
#include <arm_neon.h>
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_WCHAR
#include "../third_party/dr_libs/dr_flac.h"
#include "host.h"
/* For the race test the words that threads share on purpose are volatile, and ThreadSanitizer is told to look past those
 * (tsan-distinguish-volatile, tools/test_host.sh): so it checks that everything else is only touched after a proper hand-over. */
#define TV(n) void __tsan_volatile_read##n(void *p) { (void)p; } void __tsan_volatile_write##n(void *p) { (void)p; } void __tsan_unaligned_volatile_read##n(void *p) { (void)p; } void __tsan_unaligned_volatile_write##n(void *p) { (void)p; }
TV(1) TV(2) TV(4) TV(8) TV(16)
#include "../src/mods/decks/xd_int.h"
#include "../src/platform/decks.h"

/* ---- the core and the platform ---- */
static volatile int g_in, g_refuse;
#include "host_decks_mixer.h"                       /* the player's mixer: two channels, the headphones, and which update runs now */
int xrr_patch_all(const xrr_patch *p, int n)
{
    int s = p->slot == MIXCH_SLOT_UPDATE ? 1 : p->slot == HPCH_SLOT_UPDATE ? 2 : 0;
    if (n != 1 || g_refuse == 1 || g_refuse == s + 1 || (uintptr_t)t_slot[s] != p->expect) return -1;
    g_in += strstr(p->what, "back") ? -1 : 1;
    t_slot[s] = (t_fn)p->fn;
    return 0;
}
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_thread_io_low(void) { return 0; }
int xrr_thread_set_affinity(unsigned long m) { (void)m; return 0; }
static uint32_t g_word;
/* a deck of the player, as xd_real_deck looks for it: the reader's place, what it has ready, the song's length */
static struct { int state; uint32_t pos, ahead, len; struct rrp_transport t; } g_real;
static int t_word(uint32_t a, uint32_t *v)
{
    if (a == (uintptr_t)&g_word) { *v = g_word; return 0; }
    if (!__atomic_load_n(&g_real.state, __ATOMIC_ACQUIRE)) return -1;
    *v = a == PE_CELL ? 0x100000 : a == 0x100000 + PE_PLAYERS ? 0x200000 : a == 0x200000 || a == 0x200004 ? 0x300000 : a == 0x300000 + PLAYER_PCMREADER ? 0x400000 : a == 0x400000 ? PCMR_VPTR
       : a == 0x400000 + PCMR_POSITION ? g_real.pos : a == 0x400000 + PCMR_AHEAD ? g_real.ahead : a == 0x400000 + PCMR_FILE ? 0x500000 : a == 0x500000 + PCMR_FILE_INFO ? 0x600000 : a == 0x600000 + PCMR_INFO_LENGTH ? g_real.len : 0;
    return 0;
}
int rrp_peek(uint32_t a, void *o, size_t n) { if (n == 4) return t_word(a, o); for (size_t i = 0; i < n / sizeof(uint32_t); i++) if (t_word(a + 4 * i, (uint32_t *)o + i)) return -1; return 0; }
long xrr_thread_background_nth(int i) { (void)i; return 0; }
static volatile int g_busy;                         /* a real deck loads: the stick is its own */
/* D8c changes the simulated transport while the reader checks disk priority.
 * Only state and playing change after the workers start. */
int rrp_deck_rec(int d, uint32_t *s, int *k, uint32_t *i)
{
    (void)d;
    int state = __atomic_load_n(&g_real.state, __ATOMIC_ACQUIRE);
    *s = g_busy ? 7 : state ? (uint32_t)state : 1;
    *k = 0; *i = 0;
    return 0;
}
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *s)
{
    (void)d; (void)s;
    if (!__atomic_load_n(&g_real.state, __ATOMIC_ACQUIRE)) return 1;
    o->elapsed_ms = g_real.t.elapsed_ms;
    o->total_ms = g_real.t.total_ms;
    o->playing = __atomic_load_n(&g_real.t.playing, __ATOMIC_ACQUIRE);
    return 0;
}
#undef A_MASTERCH_UPDATE
#define A_MASTERCH_UPDATE ((uintptr_t)t_update)
#undef MASTERCH_UPDATE_W0
#define MASTERCH_UPDATE_W0 (*(uint32_t *)(uintptr_t)t_update)
/* ---- the MP3 decoder: takes whatever it is fed, gives a frame for each ---- */
static int g_fed;
static int m_init(void) { return 0; } static void *m_new(const char *a, int *e) { (void)a; (void)e; return malloc(8); } static int m_param(void *h, int a, long b, double c) { (void)h; (void)a; (void)b; (void)c; return 0; }
static int m_ok(void *h) { (void)h; g_fed = 0; return 0; } static int m_format(void *h, long a, int b, int c) { (void)h; (void)a; (void)b; (void)c; return 0; } static void m_free(void *h) { free(h); }
static int m_feed(void *h, const uint8_t *p, size_t n) { static volatile int sink; int s = 0; (void)h; for (size_t i = 0; i < n; i++) s += p[i]; sink = s; g_fed++; return 0; }
static int m_decode(void *h, int64_t *num, uint8_t **au, size_t *by) { static uint8_t pcm[4608]; (void)h; (void)num; if (!g_fed) return -10; g_fed--; *au = pcm; *by = sizeof pcm; return 0; }
#undef PLT_MPG_INIT
#undef PLT_MPG_NEW
#undef PLT_MPG_PARAM
#undef PLT_MPG_FORMAT0
#undef PLT_MPG_FORMAT
#undef PLT_MPG_OPEN_FEED
#undef PLT_MPG_FEED
#undef PLT_MPG_DECODE
#undef PLT_MPG_DELETE
#undef XD_MP3_CODE
#define PLT_MPG_INIT m_init
#define PLT_MPG_NEW m_new
#define PLT_MPG_PARAM m_param
#define PLT_MPG_FORMAT0 m_ok
#define PLT_MPG_FORMAT m_format
#define PLT_MPG_OPEN_FEED m_ok
#define PLT_MPG_FEED m_feed
#define PLT_MPG_DECODE m_decode
#define PLT_MPG_DELETE m_free
static uint32_t g_word = 1;
#define XD_MP3_CODE { (uintptr_t)&g_word, 1 }
static volatile int g_slow;                         /* the stick: this many ms for each read */
static volatile int g_pull;                         /* pulled out, once so many pieces more are read; 1 = now */
static volatile int xd_grow_hold;
int xrr_cfg_on(const char *key, int def) { return !strcmp(key, "deckc_stream_flac") ? xd_grow_hold : def; }
static ssize_t t_read(int fd, void *p, size_t n) { if (g_slow) later(g_slow); if (g_pull == 1) { errno = EIO; return -1; } if (g_pull) g_pull--; return (read)(fd, p, n); }
#ifdef __linux__                                    /* by its name: the race checker takes fstat of a file that the reader thread opens for a race */
static int fd_stat(int fd, struct stat *b) { char p[32]; snprintf(p, sizeof p, "/proc/self/fd/%d", fd); return stat(p, b); }
#else
#define fd_stat fstat
#endif
static int file_open(const char *path) { struct stat a, b; int n = 0; if (stat(path, &a)) return -1; for (int fd = 3; fd < 256; fd++) n += !fd_stat(fd, &b) && a.st_ino == b.st_ino && a.st_dev == b.st_dev; return n; }
#define read(f, p, n) t_read(f, p, n)
#define XD_TEST_HOOKS
#include "../src/mods/decks/xd_file.c"
#undef read
#include "host_aac.h"
#include "../src/mods/decks/xd_dec.c"
#include "../src/mods/decks/xd_rate.c"
#include "../src/mods/decks/xd_load.c"
#include "../src/mods/decks/xd_stems.c"
#include "../src/mods/decks/xd_mix.c"
#include "../src/mods/decks/xd_hop_grid.c"
#include "../src/mods/decks/xd_hop.c"
#include "../src/mods/decks/xd_hand.c"
#include "../src/mods/decks/xd_hold.c"
#include "../src/mods/decks/xd_hop_ask.c"
#define V_SLOTS engine_v_slots
#include "../src/mods/decks/xd_engine.c"
#include "../src/mods/decks/xd_join.c"
#include "../src/mods/decks/xd_out.c"
#define slurp power_slurp
#define look power_look
#include "../src/mods/decks/xd_power.c"
#undef slurp
#undef look
/* ---- xd_tempo.c: whole frames, speed 1 or 2 ---- */
static int t_vj, t_film; int xrr_cdjview_guest_on(void) { return t_vj; } int xrr_movie_on(void) { return t_film; }          /* VJ View, a film: open */
int xd_tempo_known(void) { return 1; }
int xd_tempo_make(struct xd_tempo *t) { t->mgr = 1; return 0; }
/* The player's Master Tempo begins slowly after a new place: for g_mt_ms a block takes a little longer than it lasts */
static volatile int g_mt_ms, g_mt_stop; static int64_t g_mt_from;
static int64_t s_clock(void);
void xd_tempo_new_song(struct xd_tempo *t) { (void)t; g_mt_from = s_clock(); }
void xd_tempo_set(struct xd_tempo *t, float v, int mt) { t->speed = v; t->mt = mt && v != 1.f; }
int xd_tempo_settling(const struct xd_tempo *t) { return t->mt && g_mt_ms && s_clock() - g_mt_from < g_mt_ms * 1000; }
int xd_tempo_waiting(uint32_t m) { (void)m; return -1; }
void xd_worker_prio(void) { }
int xd_tempo_run(struct xd_tempo *t, xd_f2 *o) { if (g_mt_stop) return 0; if (xd_tempo_settling(t)) usleep(600); t->read(t->who, t->pos, o, XD_BLOCK); t->pos += XD_BLOCK; return 1; }
void xd_vary_way(struct xd_tempo *t, xd_f2 *o, float a, float b) { (void)t; (void)a; (void)b; memset(o, 0, XD_BLOCK * sizeof *o); }       /* no hand on the wheel in this test: host_hand_test.c has the real one */

/* ---- files ---- */
static int p_one(uint32_t f) { return (int)(f % 32000) + 1; }        /* a frame's left sample; right: how many of those before */
static void wav(const char *path, uint32_t frames, int bits)
{
    unsigned char h[44] = "RIFF....WAVEfmt \x10\0\0\0\1\0\2\0\x44\xac\0\0\0\0\0\0\4\0\x10\0data"; unsigned n = (unsigned)(frames * 2 * bits / 8); FILE *f = fopen(path, "wb");
    h[34] = (unsigned char)bits; memcpy(h + 40, &n, 4); fwrite(h, 1, 44, f);
    for (uint32_t i = 0; i < frames; i++) { int v[2] = { p_one(i), (int)(i / 32000) + 1 }; for (int c = 0; c < 2; c++) for (int b = 0; b < bits / 8; b++) { int s = v[c] * (1 << (bits - 16)); fputc(s >> 8 * b & 255, f); } }
    fclose(f);
}
static unsigned g_seed = 1; static unsigned rnd(void) { g_seed = g_seed * 1103515245u + 12345u; return g_seed >> 8; }
static int try_file(const uint8_t *p, uint32_t n)    /* as the engine does it: opened while it comes in, read here and there */
{
    static struct xd_dec d; static xd_f2 out[1152]; volatile uint32_t got = 0; int why = XD_W_BUSY, reads = 0;
    uint8_t *m = malloc(n); memcpy(m, p, n);
    for (int i = 0; i < 4 && why == XD_W_BUSY; i++) { got = i == 3 ? n : n / 4 * (uint32_t)(i + 1); why = xd_dec_open(&d, m, n, &got); }
    if (why == XD_OK) {
        got = n; xd_dec_scan(&d);
        for (int i = 0; i < 40; i++) { uint32_t at = i < 8 ? (uint32_t)i * 1152 : d.frames ? rnd() % (d.frames + 2000) : 0; int k = xd_dec_read44(&d, at, out, 1152); if (k > 0) reads++; if (k > 1152 || k < XD_BROKEN) { printf("    %d frames from %lu\n", k, (unsigned long)at); fails++; } }
        xd_dec_close(&d);
    }
    free(m);
    return reads;
}
static uint8_t g_f[1600000];
static uint32_t slurp(const char *p) { FILE *f = fopen(p, "rb"); uint32_t n = f ? fread(g_f, 1, sizeof g_f, f) : 0; if (f) fclose(f); return n; }
static uint32_t mp3(int tag)                         /* 128 kbit/s frames of nothing, after a tag */
{
    uint32_t n = 0;
    if (tag) { memcpy(g_f, "ID3\3\0\0\0\0\7\x68", 10); memset(g_f + 10, 0, 1000); n = 1010; }
    for (int i = 0; i < 300; i++) { memset(g_f + n, i & 255, 417); memcpy(g_f + n, "\xff\xfb\x90\x00", 4); if (!i) { memset(g_f + n + 4, 0, 32); memcpy(g_f + n + 36, "Xing", 4); } n += 417; }
    return n;
}
static void broken(const char *what, uint32_t n, int rounds)
{
    static uint8_t keep[sizeof g_f]; int some = 0; char t[90];
    memcpy(keep, g_f, n);
    for (int r = 0; r < rounds; r++) {
        uint32_t m = r & 1 ? n : 64 + rnd() % (n - 64);
        for (int k = 1 + (int)(rnd() % 12); k--; ) { uint32_t at = rnd() % (rnd() & 1 ? 120 : m); if (at < m) g_f[at] = (uint8_t)(rnd() & 3 ? rnd() : 255); }
        some += try_file(g_f, m) > 0;
        memcpy(g_f, keep, n);
    }
    snprintf(t, sizeof t, "D2 %s, broken in %d ways (%d still play)", what, rounds, some); CHECK(some > 0, t);
}

/* NEXT-003 / OpenDeck's playable-first pattern: a growing FLAC must not have to
 * finish downloading before the start can be decoded, and a missing suffix is
 * not its end. These tests use only files made here; the reference code is not included. */
static uint8_t *g_b; static uint32_t g_acc; static int g_nacc;
static void bits(uint32_t v, int n) { for (int i = n - 1; i >= 0; i--) { g_acc = g_acc << 1 | (v >> i & 1); if (++g_nacc == 8) { *g_b++ = (uint8_t)g_acc; g_acc = 0; g_nacc = 0; } } }
static uint8_t crc8(const uint8_t *p, size_t n) { uint8_t c = 0; while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = (uint8_t)(c & 0x80 ? c << 1 ^ 7 : c << 1); } return c; }
static uint16_t crc16(const uint8_t *p, size_t n) { uint16_t c = 0; while (n--) { c ^= (uint16_t)(*p++ << 8); for (int i = 0; i < 8; i++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x8005 : c << 1); } return c; }
static uint32_t flac_blocks(void)
{
    g_b = g_f; memcpy(g_b, "fLaC", 4); g_b += 4;
    bits(0x80, 8); bits(34, 24); bits(4096, 16); bits(4096, 16); bits(0, 24); bits(0, 24);
    bits(44100, 20); bits(1, 3); bits(15, 5); bits(0, 4); bits(64 * 4096, 32); for (int i = 0; i < 16; i++) bits(0, 8);
    for (uint32_t b = 0; b < 64; b++) {
        uint8_t *f = g_b;
        bits(0x3ffe, 14); bits(0, 2); bits(12, 4); bits(9, 4); bits(1, 4); bits(4, 3); bits(0, 1); bits(b, 8);
        bits(crc8(f, (size_t)(g_b - f)), 8);
        for (int c = 0; c < 2; c++) {
            bits(2, 8);
            for (int i = 0; i < 4096; i++) { uint32_t v = (uint32_t)(c ? -(int)(b * 4096 + i + 1) : (int)(b * 4096 + i + 1)); bits(v & 0xffff, 16); }
        }
        bits(crc16(f, (size_t)(g_b - f)), 16);
    }
    g_nacc = 0; g_acc = 0;
    return (uint32_t)(g_b - g_f);
}

static void *growing_feed(void *a)
{
    volatile uint32_t *got = a;
    usleep(10000); __atomic_store_n(got, 42 + 256 * 1024, __ATOMIC_RELEASE);
    return NULL;
}
static void *blocked_read(void *a)
{
    struct xd_dec *d = a;
    static xd_f2 out[1152];
    int rc = xd_dec_read(d, 24 * 4096, out, 1152);
    return (void *)(intptr_t)rc;
}
static int until(int x, int st, int ms);
static void growing_flac(void)
{
    const char *made = getenv("XD_GROW_FLAC");
    uint32_t n = made ? slurp(made) : flac_blocks(); volatile uint32_t got = 65536;

    struct xd_dec *d = &xd_deck[0].d;
    CHECK(xd_dec_open(d, g_f, n, &got) == XD_W_BUSY, "L0 by default a partial FLAC waits for the complete file");
    struct xd_feed *channel = &xd_deck[0].feed;
    d->feed = channel;
    int rc = xd_dec_open(d, g_f, n, &got);
    CHECK(rc == XD_OK && !d->whole && d->lib, "L1 a FLAC opens after metadata and 64 KB, not the whole file");
    if (rc != XD_OK) return;
    static xd_f2 out[1152]; rc = xd_dec_read(d, 0, out, 1152);
    CHECK(rc == 1152 && out[0].l == 1.f / 32768 && out[1151].l == 1152.f / 32768, "L2 the beginning decodes before the rest is read");
    xd_dec_end(&xd_deck[0]);
    rc = xd_dec_read(d, 0, out, 1152);
    CHECK(rc == 1152 && out[0].l == 1.f / 32768, "L3 after the stick fails, the sound already here still plays");
    rc = xd_dec_read(d, 4096 * 23, out, 1152);
    CHECK(rc <= 0, "L3 after the stick fails, the unavailable suffix gives no sound");
    xd_deck[0].feed.stop = 0;
    pthread_t stuck; pthread_create(&stuck, NULL, blocked_read, d);
    usleep(20000); xd_dec_end(&xd_deck[0]);
    void *answer = NULL; pthread_join(stuck, &answer);
    CHECK((intptr_t)answer <= 0, "L3 failure wakes a read already waiting at the frontier");
    xd_dec_close(d);
    xd_deck[0].feed.stop = 0;

    got = 65536;
    CHECK(xd_dec_open(d, g_f, n, &got) == XD_OK, "L4 a fresh decoder opens for the rest of a growing file");
    got = n; xd_dec_scan(d);
    CHECK(d->whole && fl_seek(d, 0, DRFLAC_SEEK_END), "L4 a seek to the exact end of a complete file is allowed");
    rc = xd_dec_read(d, 4096 * 23, out, 1152);
    float want = (4096.0f * 23 + 1 - 65536) / 32768.f;
    CHECK(d->whole && rc == 1152 && fabsf(out[0].l - want) < 0.00001f, "L4 the last block arrives exactly when the rest of the file is here");
    xd_dec_close(d);

    const uint32_t cover = 2 * 1024 * 1024, added = 4 + cover;
    uint8_t *whole = malloc(n), *with_cover = calloc(1, n + added);
    memcpy(whole, g_f, n);
    memcpy(with_cover, whole, 42);
    with_cover[42] = 6; with_cover[43] = (uint8_t)(cover >> 16); with_cover[44] = (uint8_t)(cover >> 8); with_cover[45] = (uint8_t)cover;
    memset(with_cover + 46, 0xa5, cover); with_cover[42 + added] = 0x80;
    memcpy(with_cover + 42 + added, whole + 42, n - 42);
    got = 42 + added + 65536;
    CHECK(xd_dec_open(d, with_cover, n + added, &got) == XD_OK && xd_dec_read(d, 0, out, 1152) == 1152 && out[0].l == 1.f / 32768,
          "L5 a 2 MB picture is skipped without waiting for the whole file");
    xd_dec_close(d); free(with_cover);

    /* OpenDeck's Growing pattern: a forward seek may wait for the frontier,
     * rather than searching by halves through bytes that are not there. */

    xd_deck[0].feed.stop = 0;
    got = 65536;
    CHECK(xd_dec_open(d, whole, n, &got) == XD_OK, "L6 a partial file opens for a forward seek");
    CHECK(xd_dec_read(d, 12 * 4096, out, 1152) == XD_NOT_YET, "L6 a stalled source yields to the other deck without reporting EOF");
    pthread_t feed; pthread_create(&feed, NULL, growing_feed, (void *)&got);
    rc = xd_dec_read(d, 12 * 4096, out, 1152);
    pthread_join(feed, NULL);
    if (rc == XD_NOT_YET) rc = xd_dec_read(d, 12 * 4096, out, 1152);
    if (rc == XD_NOT_YET) {
        got = n;
        rc = xd_dec_read(d, 12 * 4096, out, 1152);
    }
    CHECK(rc == XD_BROKEN || (rc == 1152 && out[0].l == (12.f * 4096 + 1 - 65536) / 32768),
          "L6 a forward seek either lands on its own sample or is refused, never plays the wrong place");
    xd_dec_end(&xd_deck[0]); xd_dec_close(d); free(whole);

    /* Full reader/decoder path, not just callbacks: READY before a slowly
     * arriving FLAC has finished reading. The engine still owns disk priority. */
    char path[64]; snprintf(path, sizeof path, "/tmp/xd_grow_%d.flac", (int)getpid());
    FILE *f = fopen(path, "wb"); fwrite(g_f, 1, n, f); fclose(f);
    xd_grow_hold = 1; g_slow = 8;
    CHECK(xd_start(1) == XD_OK && xd_load_path(0, path) == XD_OK, "L7 a slowly read FLAC begins loading");
    struct xd_load_info info; int early = 0;
    for (int i = 0; i < 800; i++) {
        xd_load_info(0, &info);
        struct xd_info deck_info; xd_get(0, &deck_info);
        if ((deck_info.state == XD_READY || deck_info.state == XD_PLAYING) && info.ready_ms && xd_deck[0].song) { early = info.bytes < xd_deck[0].f.size; break; }
        usleep(5000);
    }
    CHECK(early, "L7 the real reader and decoder are ready before the file is complete");
    struct xd_info current;
    CHECK(!xd_get(0, &current) && current.file_type == RRP_FILE_FLAC, "L7 the open decoder publishes the FLAC type");
    /* Hold the old reader at the frontier until we have inspected the new request. */
    int requested = xd_load_path(0, path) == XD_OK;
    CHECK(requested && !xd_get(0, &current) && current.state == XD_LOADING && current.file_type == RRP_FILE_UNKNOWN,
          "L8 a pending load cannot inherit the previous song's file type");
    g_slow = 0; xd_grow_hold = 0;
    CHECK(requested && until(0, XD_READY, 5000) && !xd_deck[0].d.feed &&
          xd_deck[0].f.got == n, "L8 turning streaming off takes effect on the next load without restarting the engine");
    xd_start(0); for (int i = 0; i < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); i++) usleep(5000);
    CHECK(!__atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE), "L7 closing wakes every worker; no decoder remains");
    unlink(path);
}

static char g_path[2][64];

static volatile int g_stop, g_wrong, g_right;
static void *audio(void *a)
{
    (void)a;
    while (!g_stop) {
        for (int x = 0; x < g_decks; x++) {          /* what is about to be taken */
            struct xd_deck *k = &xd_deck[x]; uint32_t o = k->out;
            if (!k->play || __atomic_load_n(&k->in, __ATOMIC_ACQUIRE) == o || k->ring[o % XD_AHEAD].turn != __atomic_load_n(&k->turn, __ATOMIC_ACQUIRE)) continue;
            struct xd_block *b = &k->ring[o % XD_AHEAD]; int bad = 0;
            for (int i = 0; i < XD_BLOCK; i++) {
                int32_t p = b->pos + i; float l = p < 0 || p >= 200000 ? 0 : p_one((uint32_t)p) / 32768.f, r = p < 0 || p >= 200000 ? 0 : (p / 32000 + 1) / 32768.f;
                if (b->s[i].l != l || b->s[i].r != r) bad = 1;
            }
            if (bad) g_wrong = g_wrong + 1; else g_right = g_right + 1;
        }
        t_round(64);
        usleep(300);
    }
    return NULL;
}
static int state(int x) { struct xd_info i; xd_get(x, &i); return i.state; }
static int until(int x, int st, int ms) { while (ms > 0 && state(x) != st) { usleep(5000); ms -= 5; } return state(x) == st; }
static double level(struct xd_eq *e, double hz)     /* dB of a tone through the EQ */
{
    double in = 0, out = 0; xd_f2 x[XD_BLOCK];
    for (int b = 0; b < 1500; b++) { for (int i = 0; i < XD_BLOCK; i++) x[i].l = x[i].r = (float)(0.25 * sin(2 * M_PI * hz * (b * XD_BLOCK + i) / 44100)); if (b >= 800) for (int i = 0; i < XD_BLOCK; i++) in += x[i].l * x[i].l; xd_eq_run(e, x); if (b >= 800) for (int i = 0; i < XD_BLOCK; i++) out += x[i].l * x[i].l; }
    return 10 * log10(out / in);
}
/* Where the sound goes. No audio thread here: every block is asked for by hand, and looked at */
static xd_f2 g_c[XD_BLOCK];                         /* deck C's block in this round */
static void blocks(int n) { while (n--) { while (xd_deck[0].play && xd_deck[0].in == xd_deck[0].out && !xd_deck[0].made_all) usleep(500); t_round(64); memcpy(g_c, xd_deck[0].now, sizeof g_c); } }
static int is(const xd_f2 *a, const xd_f2 *b) { return !memcmp(a, b, sizeof g_c); }
static const xd_f2 *strip(void) { static xd_f2 s[XD_BLOCK]; for (int i = 0; i < XD_BLOCK; i++) s[i] = (xd_f2){ g_c[i].l * STRIP_GAIN, g_c[i].r * STRIP_GAIN }; return s; }      /* as loud as a deck with TRIM in the middle */
static void where_it_goes(void)
{
    struct xd_info i; int ok, k;
    static const xd_f2 none[XD_BLOCK];
    t_fader[0] = t_fader[1] = 1; t_plays[0] = t_plays[1] = 1; t_cue[0] = t_cue[1] = 0;

    CHECK(xd_start(1) == XD_OK && xd_ways_in() == 0 && g_in == 1, "O1 the engine alone: one hook, no way out");
    CHECK(xd_out(0, XD_PHONES) == XD_W_OFF && xd_out(0, XD_DECK2) == XD_W_OFF, "O1 without a way out nothing can be sent there");
    g_word = 2; CHECK(xd_ways(XD_PHONES) == XD_W_OFF && xd_ways(XD_DECK1) == XD_W_OFF && g_in == 1, "O1 the player's code is another one: refused, nothing changed"); g_word = 1;
    CHECK(xd_ways(XD_PHONES) == XD_OK && g_in == 2 && t_slot[1] == t_channel && xd_out(0, XD_DECK2) == XD_W_OFF && xd_out(0, XD_DECK1 | XD_PHONES) == XD_W_OFF, "O2 headphones only: the channels' update stays the player's, and a deck's place is refused");
    xd_load_path(0, g_path[0]); for (k = 0; k < 600 && state(0) != XD_READY; k++) { t_round(64); usleep(5000); }
    CHECK(state(0) == XD_READY && xd_out(0, XD_PHONES) == XD_OK, "O2 a song is there");
    blocks(4); ok = is(t_ears, none) && is(t_pre[0], t_own[0]) && is(t_pre[1], t_own[1]); CHECK(ok, "O2 it stands: not a bit in the headphones, not a bit in the channels");
    xd_play(0, 1); blocks(8); ok = 1; for (k = 0; k < 200; k++) { blocks(1); ok &= is(t_ears, strip()) && !is(g_c, none) && is(t_pre[0], t_own[0]) && is(t_pre[1], t_own[1]); }
    CHECK(ok, "O2 it plays: the headphones have exactly its blocks, both channels exactly their own");
    t_cue[1] = 1; ok = 1; for (k = 0; k < 50; k++) { blocks(1); for (int s = 0; s < XD_BLOCK; s++) if (t_ears[s].l != t_own[1][s].l + strip()[s].l) ok = 0; } t_cue[1] = 0; CHECK(ok, "O2 with CUE on for deck 2: that and it, added");
    CHECK(xd_out(0, 0) == XD_OK, "O2 out of the headphones"); blocks(8); CHECK(is(t_ears, none) && !is(g_c, none), "O2 and they are silent, while it plays on");
    g_word = 2; CHECK(xd_ways(XD_PHONES | XD_DECK1 | XD_DECK2) == XD_W_OFF && xd_ways_in() == XD_PHONES && g_in == 2, "O3 only the channels' code is another one: the headphones stay"); g_word = 1;
    CHECK(xd_ways(XD_PHONES | XD_DECK1 | XD_DECK2) == XD_OK && g_in == 3 && xd_out(0, XD_DECK1 | XD_DECK2) == XD_W_RANGE && xd_out(0, XD_DECK2 | XD_PHONES) == XD_OK, "O3 the way into a deck's place, one deck at a time");
    ok = 1; for (k = 0; k < 100; k++) { blocks(1); ok &= is(t_pre[1], t_own[1]) && is(t_pre[0], t_own[0]) && !xd_seat(1); } xd_get(0, &i);
    CHECK(ok && i.out == XD_PHONES, "O3 fader up and deck 2 plays: it waits, the room hears deck 2");
    t_fader[1] = 0; blocks(1); ok = xd_seat(1) == 0; blocks(3); xd_get(0, &i); CHECK(ok && xd_seat(1) == 1 && i.out == (XD_PHONES | XD_DECK2) && !t_step, "O3 fader at zero, and what was on its way there too: it has the place");
    ok = 1; for (k = 0; k < 30; k++) { blocks(1); ok &= is(t_ears, strip()) && is(t_pre[1], g_c) && is(t_out[1], none) && is(t_pre[0], t_own[0]); } CHECK(ok, "O3 fader still down: the headphones have it, the room not yet, deck 1 is untouched");
    t_fader[1] = 1; blocks(8); ok = 1; for (k = 0; k < 100; k++) { blocks(1); ok &= is(t_out[1], g_c) && is(t_ears, strip()) && !memcmp((char *)t_entry[1] + ROUTE_SOUND, &(uintptr_t){ (uintptr_t)t_own[1] }, sizeof(uintptr_t)); } CHECK(ok, "O3 fader up: the room hears exactly it, and the headphones keep it, as a deck with CUE; the table is the player's between the blocks");
    t_cue[1] = 1; blocks(8); ok = 1; for (k = 0; k < 50; k++) { blocks(1); ok &= is(t_ears, g_c); } CHECK(ok, "O3 the CUE button of deck 2 as well: once, not twice"); t_cue[1] = 0; blocks(8);
    CHECK(xd_out(0, XD_DECK2) == XD_OK, "O3 its own CUE off"); blocks(8); ok = 1; for (k = 0; k < 50; k++) { blocks(1); ok &= is(t_ears, none) && is(t_out[1], g_c); } CHECK(ok, "O3 out of the headphones, and the room hears it as before"); xd_out(0, XD_DECK2 | XD_PHONES); blocks(8);
    CHECK(xd_load_path(0, g_path[1]) == XD_W_BUSY && state(0) == XD_PLAYING, "O4 LOAD while the room hears it: refused");
    CHECK(xd_out(0, XD_PHONES) == XD_OK, "O4 asked back"); ok = 1; for (k = 0; k < 100; k++) { blocks(1); ok &= is(t_out[1], g_c); } CHECK(ok && xd_seat(1) == 1, "O4 with the fader up it stays");
    t_fader[1] = 0; blocks(4); t_fader[1] = 1; blocks(4); CHECK(xd_seat(1) == 0 && is(t_out[1], t_own[1]) && !t_step, "O4 through zero and up again: the old song is back");
    xd_play(0, 0); blocks(8); t_plays[1] = 0; blocks(2); xd_out(0, XD_DECK2); blocks(8); CHECK(xd_seat(1) == 0 && !t_step, "O5 both silent, but the fader is up: not yet, or PLAY would be heard with nothing touched"); t_fader[1] = 0; blocks(8); CHECK(xd_seat(1) == 1, "O5 at zero it is"); t_fader[1] = 1; blocks(8);
    xd_play(0, 1); t_plays[1] = 1; blocks(8); CHECK(xd_ways(XD_PHONES) == XD_W_BUSY && g_in == 3 && xd_start(0) == XD_W_BUSY && xd_count() == 0, "O6 off while the room hears it: the place is not given back under an open fader");
    ok = 1; for (k = 0; k < 20; k++) { t_round(64); ok &= is(t_out[1], none); } CHECK(ok && xd_start(0) == XD_W_BUSY, "O6 it is silent, and deck 2 does not jump in");
    t_fader[1] = 0; for (k = 0; k < 4; k++) t_round(64); CHECK(xd_start(0) == XD_OK && !g_in && t_slot[0] == t_update && t_slot[1] == t_channel && t_slot[2] == t_phones && !t_step, "O6 fader at zero: all three hooks are out again");
    t_fader[1] = 1; for (k = 0; k < 4; k++) t_round(64); CHECK(is(t_out[1], t_own[1]), "O6 and deck 2 is as it was");
    for (int w = 0; w < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); w++) usleep(5000);
    t_slot[1] = t_fade; CHECK(xd_start(1) == XD_OK && xd_ways(XD_PHONES | XD_DECK1 | XD_DECK2) == XD_W_OFF && t_slot[1] == t_fade, "O7 a hook in the channels that nobody knows: refused, and it stays as it is");
    t_automix = 1; CHECK(xd_ways(XD_PHONES | XD_DECK1 | XD_DECK2) == XD_OK && t_slot[1] != t_fade, "O7 it is Automix's: ours goes on top of it"); k = t_faded; t_round(64); CHECK(t_faded == k + 2 && is(t_out[1], t_own[1]), "O7 and it still runs for both channels");
    CHECK(xd_ways(XD_PHONES) == XD_OK && t_slot[1] == t_fade && xd_start(0) == XD_OK && !g_in, "O7 ours goes, Automix's stays"); t_slot[1] = t_channel;
    for (int w = 0; w < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); w++) usleep(5000);
    CHECK(xd_start(1) == XD_OK && xd_ways(XD_PHONES | XD_DECK1 | XD_DECK2) == XD_OK && xd_ways(XD_PHONES) == XD_OK && t_slot[1] == t_fade && xd_start(0) == XD_OK, "O8 Automix was not used yet: its hook goes in first, so it can start later"); t_slot[1] = t_channel; t_automix = 0;
    for (int w = 0; w < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); w++) usleep(5000);
}
#include "host_decks_join.h"
#include "host_decks_start.h"
#include "host_decks_views.h"
/* The test player, deck test of 24 Dec: a song of 181 s, all of it decoded, 11.4 s before its end. That was taken for a deck that starves */
static void real_deck(void)
{
    struct xd_real r; const uint32_t S = XD_RATE;
    g_real.state = 18; g_real.t = (struct rrp_transport){ 169700, 181100, 1 }; g_real.pos = 169700 * 441 / 10; g_real.ahead = 113 * S / 10; g_real.len = 1811 * S / 10;
    xd_real_deck(0, &r); CHECK(r.loaded && r.playing && r.at_end && !r.needs && r.ahead == (int32_t)(113 * S / 10), "D0 all but 0.1 s of the player's song is decoded: that is its end, the stick is free");
    g_real.len = 0; xd_real_deck(0, &r); CHECK(r.at_end && !r.needs, "D0 its length in frames is not known, its time is: the same");
    g_real.len = 1811 * S / 10; g_real.t.elapsed_ms = 60000; g_real.pos = 60 * S; g_real.ahead = 3 * S; xd_real_deck(0, &r); CHECK(!r.at_end && r.needs, "D0 3 s decoded in the middle of the song: it needs the stick");
    g_real.ahead = 15 * S; xd_real_deck(0, &r); CHECK(!r.at_end && !r.needs, "D0 15 s: it does not");
    g_real.t.elapsed_ms = 178000; g_real.pos = 178 * S; g_real.ahead = 0; xd_real_deck(0, &r); CHECK(!r.at_end && r.needs, "D0 nothing decoded, 3.1 s before the end: it needs it");
    g_real.state = 7; xd_real_deck(0, &r); CHECK(r.needs, "D0 it loads: it needs it"); g_real.state = 0;
}
/* A place just behind where the window begins: what Master Tempo looks back on is not in it. No audio thread here */
static void just_behind(void)
{
    struct xd_info i; int heard = 0, tries = 0; char t[120], path[64]; snprintf(path, sizeof path, "/tmp/xd_host_%d_long.wav", (int)getpid());
    wav(path, 30 * 44100, 16); CHECK(xd_start(1) == XD_OK && xd_load_path(0, path) == XD_OK && until(0, XD_READY, 8000), "D15 a song of 30 s"); xd_play(0, 1);
    for (int mt = 0; mt < 2; mt++) for (int k = 0; k < 6; k++, tries++) {
        xd_tempo(0, mt * 3000); xd_master_tempo(0, mt); xd_seek(0, k & 1 ? 200000 : 900000); for (int j = 0; j < 400; j++) { t_round(64); usleep(500); }
        int32_t to = (int32_t)xd_deck[0].from + 300 + 1400 * k; xd_seek(0, to); int j = 0;
        for (; j < 100; j++) { t_round(64); usleep(500); }           /* it is there now, or waits there */
        xd_get(0, &i); int32_t was = i.pos; for (; j < 1500; j++) { t_round(64); usleep(500); xd_get(0, &i); if (i.pos > was + 2000) break; }
        heard += j < 1500 && was >= to;
    }
    unlink(path);
    snprintf(t, sizeof t, "D15 a step back to just behind the beginning of what is decoded: %d of %d are heard", heard, tries); CHECK(heard == tries, t);
    xd_play(0, 0); for (int w = 0; w < 100 && xd_start(0); w++) { t_round(64); usleep(5000); }
}

/* What a song needs of the memory goes back as soon as it is off the deck, not when the next one comes. In MB as the system counts them; the Mac
 * does not count pages that were given back this way, so there only what the deck itself says */
static double resident(void)
{
#ifdef __linux__
    FILE *f = fopen("/proc/self/statm", "r"); long all = 0, r = 0; if (f) { if (fscanf(f, "%ld %ld", &all, &r) != 2) r = 0; fclose(f); } return (double)r * (double)sysconf(_SC_PAGESIZE) / 1048576;
#else
    return 0;
#endif
}
/* the deck has let go of everything: what the reader did before is seen from here on */
static int let_go(int x) { pthread_mutex_lock(&xd_m); int w = xd_deck[x].want; pthread_mutex_unlock(&xd_m); return !w && __atomic_load_n(&xd_deck[x].phase, __ATOMIC_ACQUIRE) == XD_P_NONE; }
static int none_left(int x, double was, double most) { for (int k = 0; k < 200 && !let_go(x); k++) usleep(5000); usleep(20000); let_go(x); return !xd_deck[x].f.p && !xd_deck[x].d.at && !xd_deck[x].d.kind && resident() - was < most; }
static void gives_back(void)
{
    struct xd_info i; char t[160], path[64], small[64]; snprintf(path, sizeof path, "/tmp/xd_host_%d_30.wav", (int)getpid()); snprintf(small, sizeof small, "/tmp/xd_host_%d_1.wav", (int)getpid());
    wav(path, 120 * 44100, 16); wav(small, 44100, 16); for (int w = 0; w < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); w++) usleep(5000);          /* 20.2 MB, 0.2 MB */
    CHECK(xd_start(1) == XD_OK && xd_load_path(0, small) == XD_OK && until(0, XD_READY, 8000), "D16 on");
    { int empty = 0, came = 0; for (int k = 0; k < 40; k++) {          /* asked for, the reader opens the file, it is read: the deck counts as empty at no moment, or deckc.c takes the side back that the DJ has just given it */
        xd_eject(0); for (int w = 0; w < 400 && !let_go(0); w++) usleep(5000);
        xd_load_path(0, small); const long from = xrr_now_ms(); int st; do { st = state(0); empty += st == XD_EMPTY || !xrr_xd_in_use(); } while (st < XD_READY && xrr_now_ms() - from < 4000);
        came += st == XD_READY; }
      snprintf(t, sizeof t, "D17 a song that comes: LOADING until it can be played, never EMPTY (%d looks), %d of 40 came", empty, came); CHECK(!empty && came == 40, t); }
    xd_eject(0); none_left(0, 0, 9999); double was = resident();
    xd_load_path(0, path); CHECK(until(0, XD_READY, 9000), "D16 a file of 20 MB"); for (int w = 0; w < 800 && xd_deck[0].f.got < xd_deck[0].f.size; w++) usleep(5000); double full = resident() - was;
    xd_play(0, 1); for (int j = 0; j < 200; j++) { t_round(64); usleep(500); } xd_eject(0); int ok = none_left(0, was, 1.5); snprintf(t, sizeof t, "D16 taken off while it plays: %.1f MB before, %.1f after", full, resident() - was); CHECK(ok && state(0) == XD_EMPTY, t);
    int large_ready = xd_load_path(0, path) == XD_OK && until(0, XD_READY, 9000);
    int small_ready = xd_load_path(0, small) == XD_OK && until(0, XD_READY, 9000);
    double held = resident() - was;
    snprintf(t, sizeof t, "D16 short replacement: large ready %d, small ready %d, %u bytes, %.1f MB above baseline",
             large_ready, small_ready, (unsigned)xd_deck[0].f.size, held);
    CHECK(large_ready && small_ready && xd_deck[0].f.size < 200000 && held < 8, t);
    g_slow = 800; xd_load_path(0, path); ok = until(0, XD_FAILED, 9000); g_slow = 0; ok &= none_left(0, was, 1.5); xd_get(0, &i); CHECK(ok && i.state == XD_FAILED && i.why == XD_W_SLOW, "D16 a song that failed holds nothing, and goes on saying why");
    CHECK(xd_load_path(0, path) == XD_OK && until(0, XD_READY, 9000), "D16 the next one comes all the same"); xd_start(0); for (int w = 0; w < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); w++) usleep(5000); CHECK(none_left(0, was, 1.5), "D16 off with a song on it: nothing left"); unlink(path); unlink(small);
}
int main(void)
{
    real_deck();
    char t[120]; uint32_t n; struct xd_info i; pthread_t th;
    for (int f = 0; f < 2; f++) snprintf(g_path[f], sizeof g_path[f], "/tmp/xd_host_%d_%d.wav", (int)getpid(), f);
    views();
    if (getenv("XD_STARTS")) { wav(g_path[0], 200000, 16); starts(); unlink(g_path[0]); RESULT(); }
    /* files */
    for (int b = 16; b <= 32; b += 8) {
        static struct xd_dec d; static xd_f2 o[1152]; wav(g_path[0], 20000, b); n = slurp(g_path[0]); volatile uint32_t got = n; int ok = xd_dec_open(&d, g_f, n, &got) == XD_OK && d.frames == 20000 && d.whole;
        for (uint32_t at = 0; ok && at < 20000; at += 1000) { ok = xd_dec_read(&d, at, o, 1000) == 1000; for (uint32_t k = 0; k < 1000; k++) if (o[k].l != p_one(at + k) / 32768.f) ok = 0; }
        snprintf(t, sizeof t, "D1 WAV %d bit: every sample is its own", b); CHECK(ok && xd_dec_read(&d, 20000, o, 10) == 0, t); xd_dec_close(&d);
    }
    n = mp3(1); { static struct xd_dec d; volatile uint32_t got = 5000; int ok = xd_dec_open(&d, g_f, n, &got) == XD_OK && !d.whole && d.at[0] == 1010 + 417; got = n; xd_dec_scan(&d); CHECK(ok && d.whole && d.nat == 299 && d.frames == 299 * 1152, "D1 MP3: behind the tag, without the encoder's own frame, and all frames once the file is here"); xd_dec_close(&d); }
    growing_flac();
    for (int last = 0; last < 2; last++) {        /* AAC, while it comes in from the stick; the table first, or at the end */
        const struct m4a m = { 1500, last ? 48000 : 44100, 2, last, 0, 21, 3000, 0, 2, 0 }; uint8_t *b = m4a_make(&m, &n); static struct xd_dec d; static xd_f2 o[1152]; volatile uint32_t got = 0; uint32_t opened = 0, at = 0; int ok = 1, waits = 0, rc = XD_W_BUSY;
        memcpy(g_f, b, n); free(b);
        while (ok && rc == XD_W_BUSY) { got = got + 8192 > n ? n : got + 8192; rc = xd_dec_open(&d, g_f, n, &got); if (rc == XD_OK) opened = got; ok = rc == XD_OK || (rc == XD_W_BUSY && got < n); }
        while (ok && at < 1500 * 1024) {
            const int k = xd_dec_read(&d, at, o, 700);
            if (k == XD_NOT_YET) { ok = got < n; waits++; got = got + 8192 > n ? n : got + 8192; continue; }
            ok = k > 0; for (int j = 0; j < k; j++) if (o[j].l != AAC_SOUND(at + (uint32_t)j) / 32768.f || o[j].r != o[j].l) ok = 0;
            at += (uint32_t)(k > 0 ? k : 0);
        }
        for (int j = 0; ok && j < 300; j++) { const uint32_t x = rnd() % (1500 * 1024); ok = xd_dec_read(&d, x, o, 64) > 0 && o[0].l == AAC_SOUND(x) / 32768.f; }
        snprintf(t, sizeof t, "D1 AAC, its table %s: every sample is its own, and after 300 jumps", last ? "at the end" : "first");
        CHECK(ok && d.whole && d.frames == 1500 * 1024 && d.rate == (last ? 48000u : 44100u) && !xd_dec_read(&d, 1500 * 1024, o, 10) && (last ? opened > n - 16384 && !waits : opened < 40000 && waits > 10) && !strcmp(xd_dec_format(&d), "AAC"), t); xd_dec_close(&d);
    }
    int many = getenv("XD_FEW") ? 300 : 3000;
    wav(g_path[0], 48000, 16); n = slurp(g_path[0]); g_f[24] = 0x80; g_f[25] = 0xbb;
    { static struct xd_dec d; static xd_f2 a[44100], o[1152]; volatile uint32_t got = n; uint32_t m = 0; int ok = xd_dec_open(&d, g_f, n, &got) == XD_OK && d.rate == 48000 && xd_dec_len44(&d) == 44100;
      while (ok && m < 44100) { int k = xd_dec_read44(&d, m, a + m, 1152 < 44100 - m ? 1152 : (int)(44100 - m)); if (k <= 0) ok = 0; else m += (uint32_t)k; }
      for (uint32_t i = 1000; ok && i < 28000; i++) if (fabs(a[i].l * 32768 - (1 + i * 160.0 / 147)) > 0.02) ok = 0;     /* the samples are a ramp: it has to be the same ramp, faster */
      for (int j = 0; ok && j < 50; j++) { uint32_t at = rnd() % 43000; int k = xd_dec_read44(&d, at, o, 1000); if (k != 1000 || memcmp(o, a + at, sizeof *o * 1000)) ok = 0; }
      CHECK(ok && xd_dec_read44(&d, 44100, o, 10) == 0, "D1 WAV at 48 kHz: one second is 44100 frames, at the right pitch, and the same after a jump"); xd_dec_close(&d); }
    { const struct m4a m = { 300, 44100, 2, 0, 0, 7, 0, 0, 2, 0 }; uint32_t k = n; memcpy(g_f + 800000, g_f, k); uint8_t *b = m4a_make(&m, &n); memcpy(g_f, b, n); free(b); broken("AAC", n, many); n = k; memcpy(g_f, g_f + 800000, n); }
    broken("WAV at 48 kHz", n > 90000 ? 90000 : n, many);
    n = mp3(1); broken("MP3", n, many); n = mp3(1); for (uint32_t i = 1010, k = 0; k < 300; k++, i += 384) { memmove(g_f + i, g_f + 1010 + k * 417, 384); g_f[i + 2] = 0x94; n = i + 384; } broken("MP3 at 48 kHz", n, many);
    wav(g_path[0], 20000, 16); n = slurp(g_path[0]); broken("WAV", n, many);
    memcpy(g_f, "FORM\0\0\0\0AIFFCOMM\0\0\0\x12\0\2\0\0\x4e\x20\0\x10\x40\x0e\xac\x44\0\0\0\0\0\0SSND\0\0\0\0\0\0\0\0\0\0\0\0", 54); broken("AIFF", 80054, many);
    if ((n = getenv("XD_FLAC") ? slurp(getenv("XD_FLAC")) : 0)) broken("FLAC", n, many);
    /* the EQ */
    { static struct xd_eq e; static const float G[3] = { 0.25f, 1, 1 }, H[3] = { 1, 0.5f, 2 }; float one[3] = { 1, 1, 1 }; xd_f2 x[XD_BLOCK], y[XD_BLOCK]; int same = 1;
      xd_eq_set(&e, one); for (int b = 0; b < 50; b++) { for (int k = 0; k < XD_BLOCK; k++) x[k] = y[k] = (xd_f2){ (float)rnd() / 1e7f, (float)rnd() / 1e7f }; xd_eq_run(&e, x); same &= !memcmp(x, y, sizeof x); }
      CHECK(same, "D3 EQ in the middle: not one bit changes");
      xd_eq_set(&e, G); double a = level(&e, 40), b = level(&e, 3000); xd_eq_set(&e, H); double c = level(&e, 40), d = level(&e, 1000), h = level(&e, 14000);
      snprintf(t, sizeof t, "D3 bass 1/4: %.1f dB at 40 Hz, %.1f at 3 kHz; mid 1/2, high 2: %.1f at 40, %.1f at 1 kHz, %.1f at 14 kHz", a, b, c, d, h);
      CHECK(fabs(a + 12) < 0.6 && fabs(b) < 0.3 && fabs(c) < 0.3 && fabs(d + 6) < 0.8 && fabs(h - 6) < 0.8, t);
      xd_eq_set(&e, one); level(&e, 100); for (int k = 0; k < XD_BLOCK; k++) x[k] = y[k] = (xd_f2){ 0.5f, -0.5f }; xd_eq_run(&e, x); CHECK(!memcmp(x, y, sizeof x), "D3 back in the middle: out of the way again"); }
    { static struct xd_eq e; static const float Z[3] = { 0, 0, 0 }, ONE[3] = { 1, 1, 1 }, B[3] = { 0, 1, 1 }, M[3] = { 1, 0, 1 }, H[3] = { 1, 1, 0 }, LOUD[3] = { 1, 1, 2 }, HZ[] = { 40, 100, 284, 400, 1000, 2500, 4650, 8000, 14000 }; xd_f2 x[XD_BLOCK], y[XD_BLOCK]; double most = -200, v; int ok = 1;
      xd_eq_set(&e, Z); for (int i = 0; i < 9; i++) { v = level(&e, HZ[i]); if (v > most) most = v; }
      snprintf(t, sizeof t, "D3b EQUALIZER, all three knobs left: as before, some of the song stays (at most %.1f dB)", most); CHECK(most > -40 && most < -3, t);
      e.iso = 1; most = -200; for (int i = 0; i < 9; i++) { v = level(&e, HZ[i]); if (v > most) most = v; }
      snprintf(t, sizeof t, "D3b the player is on ISOLATOR, all three knobs left: silence (at most %.1f dB)", most); CHECK(!(most > -120), t);
      xd_eq_set(&e, B); double b0 = level(&e, 60), b1 = level(&e, 1000), b2 = level(&e, 12000); xd_eq_set(&e, M); double m0 = level(&e, 60), m1 = level(&e, 1150), m2 = level(&e, 14000); xd_eq_set(&e, H); double h0 = level(&e, 60), h1 = level(&e, 1000), h2 = level(&e, 14000);
      snprintf(t, sizeof t, "D3b one knob left cuts its band and leaves the others: LOW %.1f %.1f %.1f, MID %.1f %.1f %.1f, HI %.1f %.1f %.1f", b0, b1, b2, m0, m1, m2, h0, h1, h2);
      CHECK(b0 < -40 && fabs(b1) < 0.5 && fabs(b2) < 0.5 && fabs(m0) < 0.5 && m1 < -25 && fabs(m2) < 0.5 && fabs(h0) < 0.5 && fabs(h1) < 0.5 && h2 < -40, t);
      xd_eq_set(&e, LOUD); v = level(&e, 14000); CHECK(fabs(v - 6) < 0.5, "D3b full right is +6 dB on ISOLATOR too");
      xd_eq_set(&e, ONE); level(&e, 100); for (int i = 0; i < 50; i++) { for (int k = 0; k < XD_BLOCK; k++) x[k] = y[k] = (xd_f2){ (float)rnd() / 1e7f, (float)rnd() / 1e7f }; xd_eq_run(&e, x); ok &= !memcmp(x, y, sizeof x); }
      CHECK(ok, "D3b ISOLATOR with the knobs in the middle: not one bit changes");
      float last = 0, step = 0; int at = 0; e.iso = 0; xd_eq_set(&e, ONE);
      for (int b = 0; b < 400; b++) { if (b == 100) e.iso = 1; if (b == 150) xd_eq_set(&e, Z); if (b == 200) xd_eq_set(&e, ONE); if (b == 250) xd_eq_set(&e, B); if (b == 300) e.iso = 0; if (b == 350) e.iso = 1;
          for (int k = 0; k < XD_BLOCK; k++, at++) x[k].l = x[k].r = (float)(0.25 * sin(2 * M_PI * 100 * at / 44100)); xd_eq_run(&e, x);
          for (int k = 0; k < XD_BLOCK; k++) { float d = fabsf(x[k].l - last); if (d > step) step = d; last = x[k].l; } }
      snprintf(t, sizeof t, "D3b the curve and the knobs changed while it plays: no click (largest step %.4f, the tone's own is 0.0036)", step); CHECK(step < 0.02f, t); }
    /* the engine */
    wav(g_path[0], 200000, 16); wav(g_path[1], 200000, 24);
    g_refuse = 1; CHECK(xd_start(1) == XD_W_OFF && !xd_threads && !xd_run && xd_get(0, &i) == -1, "D4 the output's function is not stock: no threads, no decks"); g_refuse = 0;
    CHECK(xd_load_path(0, g_path[0]) == XD_W_OFF && xd_play(0, 1) == XD_W_OFF, "D4 commands to a deck that is not there are refused");
    pthread_create(&th, NULL, audio, NULL);
    CHECK(xd_start(1) == XD_OK && xd_get(0, &i) == 0 && i.state == XD_EMPTY && xd_get(1, &i) == -1 && xd_play(0, 1) == XD_W_NO_SONG, "D5 one deck: empty, the other one is not there, PLAY says no song");
    g_busy = 1; xd_load_path(0, g_path[0]); usleep(200000); { struct xd_load_info l; xd_load_info(0, &l); CHECK(state(0) == XD_LOADING && !l.bytes && l.wait_ms > 100 && !l.read_ms, "D6 a real deck loads: not one byte is read, and it counts as waiting for its turn"); } g_busy = 0;
    CHECK(until(0, XD_READY, 3000) && !xd_get(0, &i) && i.len == 200000 && i.pos == 0 && i.gen, "D6 then it loads, and stands at its start");
    int r0 = g_right; xd_play(0, 1); usleep(300000); xd_get(0, &i); CHECK(i.state == XD_PLAYING && i.pos > 1000 && g_right > r0, "D7 it plays");
    xd_seek(0, 150000); usleep(100000); xd_get(0, &i); CHECK(i.pos >= 150000, "D7 a jump while it plays");
    CHECK(until(0, XD_ENDED, 5000), "D7 it ends by itself at the end"); xd_seek(0, 0); xd_play(0, 1); usleep(50000); CHECK(state(0) == XD_PLAYING, "D7 and starts again from the start");
    xd_play(0, 0); usleep(400000); { uint32_t in = xd_deck[0].in; int at = 1; for (int k = 0; k < 15; k++) { xd_seek(0, 20000 + 4000 * k); usleep(60000); xd_get(0, &i); at &= i.pos == 20000 + 4000 * k; }
        in = xd_deck[0].in - in; printf("INFO %u blocks made for 15 places\n", in); CHECK(at && in >= 15 && in < 15 * (XD_AHEAD / 6 + 8) + XD_AHEAD, "D7b SEARCH held while it stands: at every place, and a small part of the ring made for each");
        usleep(400000); CHECK(xd_deck[0].in - xd_deck[0].out >= XD_AHEAD, "D7b and when it stops the rest is made");
        int r = g_right; xd_seek(0, 60000); usleep(60000); xd_seek(0, 64000); usleep(20000); xd_play(0, 1); usleep(200000); xd_get(0, &i); CHECK(i.state == XD_PLAYING && i.pos > 66000 && g_right > r, "D7b PLAY right after it: at once, from there"); }
    xd_seek(0, 0); usleep(50000);
    CHECK(xd_seek(0, 200000) == XD_W_RANGE && xd_tempo(0, -100000) == XD_W_RANGE && xd_volume(0, NAN) == XD_W_RANGE && xd_volume(0, 4) == XD_OK && xd_eq(0, 1, 3, 1) == XD_W_RANGE && xd_out(0, XD_MIX) == XD_W_OFF && xd_fader(0, 1.01f) == XD_W_RANGE && xd_out(0, 0) == XD_OK && xd_give(0, 0) == XD_W_NOT_YET, "D8 values out of range are refused; nothing goes out while no way is there");
    CHECK(!xrr_deck4_on() && !xd_four(1) && xrr_deck4_on() && !xd_four(0) && !xrr_deck4_on(), "D8b Deck 4 is asked for and may come, and the others know; it goes, and they know that too");
    t_vj = 1; CHECK(!xd_four(1) && xrr_deck4_on() && !xrr_vj_four_playing(), "D8c VJ View can run with a fourth deck available");
    __atomic_store_n(&g_real.t.playing, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&g_real.state, 18, __ATOMIC_RELEASE);
    xd_deck[0].play = xd_deck[1].play = 1;
    CHECK(xrr_vj_four_playing(), "D8c all four playing: the picture is held back");
    xd_busy(XD_BY_TEST, 1);
    CHECK(!xrr_vj_four_playing(), "D8c the Deck test measures the actual picture");
    xd_busy(XD_BY_TEST, 0);
    __atomic_store_n(&g_real.t.playing, 0, __ATOMIC_RELEASE);
    CHECK(!xrr_vj_four_playing(), "D8c one stopped: the picture comes back");
    __atomic_store_n(&g_real.state, 0, __ATOMIC_RELEASE);
    xd_deck[0].play = xd_deck[1].play = 0;
    xd_four(0); t_vj = 0; t_film = 1; CHECK(xd_four(1) && strstr(xd_four(1), "FILM") && !xrr_deck4_on(), "D8d nor with a film"); t_film = 0;
    CHECK(xd_start(2) == XD_OK && xd_load_path(1, "/tmp/none.wav") == XD_OK && until(1, XD_FAILED, 1000) && !xd_get(1, &i) && i.why == XD_W_NO_SONG, "D9 deck 4 beside it; a file that is not there");
    g_slow = 800; xd_load_path(1, g_path[1]); { struct xd_load_info l; int ok = until(1, XD_FAILED, 9000) && !xd_get(1, &i) && i.why == XD_W_SLOW; xd_load_info(1, &l); CHECK(ok && l.worst_ms >= 800 && l.wait_ms < 100, "D9 the stick needs 0.8 s for each 64 KB: too slow, and not for want of a turn"); } g_slow = 0;
    xd_seek(0, 0); xd_play(0, 1); usleep(30000); g_pull = 1; { int g = g_right, w = g_wrong; usleep(200000); CHECK(state(0) == XD_PLAYING && g_right > g + 20 && g_wrong == w, "D13 the stick is pulled out while it plays: the song is in memory, it goes on"); }
    xd_load_path(1, g_path[1]); CHECK(until(1, XD_FAILED, 2000), "D13 the next song: no");
    g_pull = 4; xd_load_path(1, g_path[1]); { int ok = until(1, XD_FAILED, 3000) && !xd_get(1, &i) && i.why == XD_W_STICK; CHECK(ok && state(0) == XD_PLAYING, "D13 pulled out in the middle of the file: it says so, the other one plays on"); } g_pull = 0;
    { char p[64]; snprintf(p, sizeof p, "/tmp/xd_half_%d.wav", (int)getpid()); wav(p, 2000000, 16); g_slow = 5; xd_load_path(1, p); int ok = until(1, XD_READY, 5000) && !xd_get(1, &i) && i.loaded < 1000; int had = file_open(p); g_pull = 1; for (int w = 0; w < 200 && file_open(p); w++) usleep(5000); xd_get(1, &i);
      CHECK(ok && had == 1 && !file_open(p) && state(1) == XD_READY && i.why == XD_W_STICK && i.loaded < 1000 && !xd_loads(&i), "D13 pulled out when it could play already: what is here stays, it counts as loaded no further, and no file stays open on that stick"); g_pull = g_slow = 0; unlink(p); let_go(1); }
    { char p[64]; snprintf(p, sizeof p, "/tmp/xd_stop_%d.wav", (int)getpid()); struct xd_info two = { .kind = 2 }; wav(p, 2000000, 16); g_slow = 5; xd_load_song(1, p, &two); int ok = until(1, XD_READY, 5000) && !xd_get(1, &i) && i.loaded < 1000 && file_open(p) == 1; xd_stick_goes(3); usleep(100000); int other = file_open(p);
      xd_stick_goes(2); int ms = 0; for (; ms < 1000 && file_open(p); ms += 5) usleep(5000); xd_get(1, &i); printf("INFO USB STOP: Deck 3's file closed after %d ms\n", ms);
      CHECK(ok && other == 1 && ms < 200 && state(1) == XD_READY && i.why == XD_W_STICK && i.loaded < 1000, "D13 USB STOP while it loads: its file is closed at once, what is here stays; the other stick's USB STOP changes nothing");
      xd_load_song(1, p, &two); xd_stick_goes(2); int none = until(1, XD_FAILED, 2000) && !file_open(p); g_slow = 0; xd_load_song(1, p, &two); ok = until(1, XD_READY, 5000); for (int w = 0; w < 400 && file_open(p); w++) usleep(5000); xd_stick_goes(2); usleep(50000); xd_get(1, &i);
      CHECK(none && ok && i.loaded == 1000 && !i.why && state(1) == XD_READY, "D13 a load asked for just then opens nothing; the next one is a new load, and a song that is here as a whole does not notice"); unlink(p); let_go(1); }
    { char big[64]; snprintf(big, sizeof big, "/tmp/xd_big_%d.wav", (int)getpid()); FILE *f = fopen(big, "wb"); int ok = f && !ftruncate(fileno(f), (off_t)(XD_MAX_MB + 1) * 1048576); if (f) fclose(f); xd_load_path(1, big); ok = ok && until(1, XD_FAILED, 1000) && !xd_get(1, &i) && i.why == XD_W_TOO_BIG; unlink(big); let_go(1); CHECK(ok && !xd_deck[1].f.p, "D13 a file of 97 MB: too big, nothing of it is read or kept"); }
    CHECK(xrr_xd_in_use() == 1, "D11 a song is there: in use");
    xd_eject(0); xd_eject(1); CHECK(until(0, XD_EMPTY, 2000) && until(1, XD_EMPTY, 2000) && !xrr_xd_in_use(), "D11 both decks empty: not in use");
    xd_busy(XD_BY_STRIP, 1); xd_busy(XD_BY_TEST, 1); xd_busy(XD_BY_TEST, 0); CHECK(xrr_xd_in_use() == 1, "D11 a strip is on the screen: in use, also when the test ended"); xd_busy(XD_BY_STRIP, 0);
    CHECK(!xrr_xd_in_use() && xd_load_path(0, g_path[0]) == XD_OK && xrr_xd_in_use() == 1 && until(0, XD_READY, 3000), "D11 in use from the moment a song is asked for"); xd_play(0, 1);
    CHECK(xd_load_path(1, g_path[1]) == XD_OK && until(1, XD_READY, 3000), "D9 and then a good one"); xd_play(1, 1);
    for (int k = 0; k < (getenv("XD_FEW") ? 250 : 1200); k++) {
        int x = (int)(rnd() & 1);
        if (rnd() % 3 == 0) { xd_ways((int)(rnd() % 4) * 4 | (int)(rnd() & 1)); xd_out(x, (int)(rnd() % 9)); t_fader[rnd() & 1] = (float)(rnd() % 3) / 2; t_cue[rnd() & 1] = (int)(rnd() & 1); t_plays[rnd() & 1] = (int)(rnd() & 1); }
        switch (rnd() % 9) { case 0: xd_load_path(x, g_path[rnd() & 1]); break; case 1: xd_eject(x); break; case 2: case 3: xd_seek(x, (int32_t)(rnd() % 199000)); break; case 4: xd_play(x, (int)(rnd() & 1)); break; case 5: xd_eq(x, (rnd() % 20) / 10.f, 1, 1); break; case 6: xd_volume(x, (rnd() % 10) / 10.f); break; case 7: xd_get(x, &i); break; default: xd_play(x, 1); }
        usleep(rnd() % 6000);
        if (k % 100 == 99) { int off = xd_start(0), n = xd_count(); if (off == XD_W_BUSY) { t_fader[0] = t_fader[1] = 0; for (int w = 0; w < 100 && xd_start(0); w++) usleep(5000); off = xd_start(0); } CHECK(off == XD_OK && n == 0 && !g_in, "D10 off in the middle of it"); for (int w = 0; w < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); w++) usleep(5000); int rc = xd_start(2); if (__atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE) != 3 || rc) { CHECK(0, "D10 and on again"); } xd_load_path(0, g_path[0]); xd_load_path(1, g_path[1]); }
    }
    snprintf(t, sizeof t, "D10 commands without rest: %d blocks came out right, %d wrong", (int)g_right, (int)g_wrong); CHECK(!g_wrong && g_right > 500, t);
    struct xd_diag o; usleep(50000); xd_look(&o); CHECK(o.calls > 0 && o.cost_us == 0, "D11 the counters");
    CHECK(!t_step, "D10 no place ever changed hands with a sound and an open fader");
    t_fader[0] = t_fader[1] = 0; usleep(50000); xd_ways(0); usleep(20000); CHECK(xd_start(0) == XD_OK, "D12 off"); for (int w = 0; w < 600 && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE); w++) usleep(5000);
    CHECK(!__atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE) && !g_in && !xd_deck[0].f.p && !xd_deck[1].f.p && !xd_deck[0].d.kind, "D12 all threads gone, the hook out, no file held, no decoder open");
    g_stop = 1; pthread_join(th, NULL); where_it_goes(); in_the_master(); starts(); just_behind(); gives_back(); unlink(g_path[0]); unlink(g_path[1]);
    RESULT();
}
#endif
