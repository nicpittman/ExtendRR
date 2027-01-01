/* host_keepstress_test.c -- ExtendRR: a small world of two decks, two USB ports and hasty hands around src/mods/keep.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Not written by the owner of keep, and not built on host_keep_test.c. The real keep.c and keep_core.c run here as they are; what they
 * call in the system (open, read, mmap, locks, threads, sleep, the clock) is played. All threads are fibers with one clock that is not
 * the real one: a minute of a set takes milliseconds, each run with the same SEED is the same, and any atomic access of keep's may be the
 * place where another thread comes in between. Checked all the time:
 *   - each byte the deck gets, against the song of the stick it was loaded from; a short read only where the stock player has one too
 *   - memory: nobody reads or writes what was given back; how long an old song's memory stays; nothing left at the end
 *   - files: closed once, and none of ours open on a stick that was stopped or pulled
 *   - never worse than stock: what a stock player would have done at that moment (loop of 4 beats if more than 5.0 s are decoded, more
 *     than 3.0 s from 120 BPM on, else silence), against what is heard here
 * Environment: NOERR=1 (no stick with single bad reads), SEED, ROUNDS, SECONDS (real, 0 = no end), TRACE=1 (says everything), ST_FAST=1 (no comparison of bytes; for a look at one seed).
 */
#define _GNU_SOURCE
#include <time.h>
#include <ucontext.h>
#include <poll.h>
#include <stdint.h>
typedef uint32_t w32;                            /* the real one: host.h makes uint32_t as wide as a pointer */
static void st_clock(struct timespec *t);
static long real_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000L; }
#define clock_gettime(which, t) (st_clock(t), 0)
#include "host.h"
/* ---- where the player's things are: pointers have 8 bytes here ---- */
#undef LIS_FILE
#define LIS_FILE 0x338u
#undef LIS_PATH
#define LIS_PATH 8u
#undef PCMR_FILE
#define PCMR_FILE 8u
#undef WAV_STREAM_OFF
#define WAV_STREAM_OFF 8u
#undef READER_FILE
#define READER_FILE 0x698u
#undef PE_CELL
#define PE_CELL ((uintptr_t)&w_pe)
#undef PE_PLAYERS
#define PE_PLAYERS 16
#undef USM_PLAYER
#define USM_PLAYER 0x400u
#undef UIP_EMRESULT
#define UIP_EMRESULT ((uintptr_t)w_answer)
#undef LIS_READ
#define LIS_READ ((uintptr_t)w_read)
#undef LIS_D0
#define LIS_D0 ((uintptr_t)w_d0)
#undef DJIF_CELL
#define DJIF_CELL ((uintptr_t)&w_dj)
#undef DJ_EMLOOP
#define DJ_EMLOOP ((uintptr_t)w_emloop)
#undef EMLOOP_BEATS
#define EMLOOP_BEATS ((uintptr_t)w_beats)
#if __has_include("../src/mods/keep/keep_rescue.h")
#define PIECEWISE 1                              /* the version that keeps songs in pieces, any of them, in one store (keep-r4 on); before that: whole songs and windows, a map for each */
#undef DJ_BEATLOOP
#define DJ_BEATLOOP ((uintptr_t)w_beatloop)
#undef DJ_LOOPCUT
#define DJ_LOOPCUT ((uintptr_t)w_loopcut)
#undef DJ_LOOPEXIT
#define DJ_LOOPEXIT ((uintptr_t)w_loopexit)
#undef DJ_SAVELOOP
#define DJ_SAVELOOP ((uintptr_t)w_saveloop)
#undef DJ_SAVECLEAR
#define DJ_SAVECLEAR ((uintptr_t)w_saveclear)
#ifndef ST_REAL
#define FAR_BEHIND 0x18000u
#define KP_STORE  64u
#define KP_NEAR   4u
#define KP_BACK   3u
#define KP_ENOUGH 1u
#define ONE_SONG  32u
#define LONG_SONG 16u
#define SECOND    8u
#endif
#endif
#ifndef ST_REAL                                  /* small songs: more than 2 MB is a long one, with a window of 1 MB (a version without windows keeps its own limits) */
#define ONE_MB    2u
#define WINDOW_MB 1u
#define KP_WINDOW 1048576u
#define PAGES_FAR 96                             /* KB of file the player holds on each side of the place it decodes */
#else
#define PAGES_FAR 3072
#endif
static uintptr_t w_pe, w_dj = 77; static uint16_t w_beats[2] = { 4, 1 };
static int w_loopexit(uintptr_t dj, int deck, int x), w_saveclear(uintptr_t dj, int deck), w_saveloop(uintptr_t dj, int deck, const w32 *cue);
static int w_read(void *s, void *buf, int n); static void *w_d0(void *s); static void w_answer(uintptr_t pl, int looping, int done); static int w_emloop(uintptr_t dj, int deck); static int w_beatloop(uintptr_t dj, int deck, const uint16_t *n, int on, int x); static int w_loopcut(uintptr_t dj, int deck, int half);

/* ------------------------------ chance, words, faults ------------------------------ */
static uint64_t g_rng; static int g_trace, g_fast; static long g_seed, g_round;
static w32 rnd(w32 n) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 7; g_rng ^= g_rng << 17; return n ? (w32)((g_rng >> 32) % n) : 0; }
static int64_t vt = 100000000;                   /* the clock, us */
static int g_rec_is = -1;                         /* keepload.c: 0 or 1 = it does not or does record, whatever the clock says */
static int64_t st_records(void) { return g_rec_is >= 0 ? g_rec_is : vt / 240000000 % 3 == 1 ? vt % 240000000 + 1 : 0; }      /* the player records, always to USB2: 4 minutes of every 12. How long already, us */
static char t_line[64][220]; static unsigned t_n; static long n_again, n_other, n_halted;
static void needed_again(int deck);              /* the same song on the same deck: its memory was due, and is not now */
static void note(const char *f, ...)
{
    char *b = t_line[t_n++ % 64]; int n = snprintf(b, 40, "%9.3f ", (double)(vt % 100000000000ll) / 1e6);
    va_list a; va_start(a, f); vsnprintf(b + n, 220 - (size_t)n, f, a); va_end(a);
    n_again += strstr(b, "again, with the same file") != NULL; n_other += strstr(b, "another file of that name") != NULL; n_halted += strstr(b, "stops copying") != NULL;
    if (strstr(b, "the same song again")) needed_again(atoi(strstr(b, "deck ") + 5) - 1);
    if (g_trace) printf("%s\n", b);
}
enum { X_BYTES, X_SHORT, X_FREED, X_FILE, X_STREAM, X_SILENT, X_SOONER, X_SHORTER, X_REFUSED, X_STARVED, X_LEFT, X_OPEN, X_TWICE, X_STUCK, X_LATE, X_LATE2, X_OLDLOOP, X_OWNLOOP, X_DEAF, X_N };
static const struct { const char *name, *bad; } X[X_N] = {
    { "wrong byte", "WRONG SOUND" }, { "short read where the stick is fine", "MUSIC STOPS" }, { "memory used after it was given back", "PLAYER CRASHES" },
    { "a file closed twice or not ours", "PLAYER CRASHES" }, { "a deleted stream written to", "PLAYER CRASHES" },
    { "silence where stock loops", "MUSIC STOPS" }, { "silence sooner than stock", "MUSIC STOPS" }, { "a loop shorter than stock", "WORSE THAN STOCK" },
    { "the emergency loop was refused, stock's was not", "MUSIC STOPS" }, { "silence with a good stick in", "MUSIC STOPS" },
    { "memory, places or files left over", "LEAK" }, { "our file open on a stick 10 s after it was stopped", "USB STOP HANGS" }, { "an answer missing or given twice", "HANGS" }, { "a thread of the player waits for ever", "HANGS" }, { "memory held for more than 2 s after another song or eject, with good sticks", "MEMORY LATE" }, { "the same after USB STOP, a pull or switching off", "MEMORY LATE" },
    { "a loop we set begins in the next song", "LOOPS FOR NO REASON" }, { "the song's own saved loop taken away", "CUE LOST" }, { "a read that failed counts as sound", "MUSIC STOPS" } };
static long x_n[X_N];
static void fault(int x, const char *f, ...)
{
    char b[300]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a);
    if (g_trace) printf("!!!!!!!!! %s: %s\n", X[x].name, b);
    if (x_n[x]++ >= 2) return;
    printf("FAULT [%s] %s: %s   (SEED=%ld round %ld)\n", X[x].bad, X[x].name, b, g_seed, g_round);
    if (!g_trace) for (unsigned i = t_n > 26 ? t_n - 26 : 0; i < t_n; i++) printf("    %s\n", t_line[i % 64]);
}
static long n_loads, n_reads, n_bytes, n_pulls, n_stops, n_seeks, n_back, n_sets, n_kept, n_kept_long, n_stock, n_looped, n_jump_dry, n_copyloss, n_copyloss_past, n_dead_kept, n_unmuted, n_left_loop, n_maps, n_early, n_revived, n_far, n_round, n_exit;
static double w_lost_s;

/* ------------------------------ fibers ------------------------------ */
enum { F_HAND, F_STICK, F_PAGE1, F_PAGE2, F_POLL, F_WORKER, F_WORKER2, F_DECK3, F_REC, F_N };      /* the last two: keepload.c */
static struct fiber { ucontext_t c; int64_t wake; int on, tie; void *(*fn)(void *); void *arg; } fib[F_N]; static int cur = F_HAND;
static unsigned g_prob = 64; static long n_switches;
static void flow(void);
static void st_yield(int64_t us)
{
    fib[cur].wake = vt + (us > 0 ? us : 0); fib[cur].tie = (int)rnd(1000);
    int b = -1;
    for (int i = 0; i < F_N; i++) if (fib[i].on && (b < 0 || fib[i].wake < fib[b].wake || (fib[i].wake == fib[b].wake && fib[i].tie < fib[b].tie))) b = i;
    if (fib[b].wake > vt) { vt = fib[b].wake; flow(); }
    if (b != cur) { int was = cur; cur = b; n_switches++; swapcontext(&fib[was].c, &fib[b].c); }
}
static void st_point(void) { if (!rnd(g_prob)) st_yield(rnd(4) ? rnd(300) : rnd(6000)); }
static void st_enter(void) { struct fiber *f = &fib[cur]; f->fn(f->arg); f->on = 0; st_yield(0); abort(); }
static void st_start(int i, void *(*fn)(void *), void *arg)
{
    enum { STACK = 262144 }; struct fiber *f = &fib[i]; if (f->on) abort();
    getcontext(&f->c); f->c.uc_stack.ss_sp = malloc(STACK); f->c.uc_stack.ss_size = STACK; f->c.uc_link = NULL; f->fn = fn; f->arg = arg; f->on = 1; f->wake = vt;
    makecontext(&f->c, st_enter, 0);
}
static void st_clock(struct timespec *t) { t->tv_sec = (time_t)(vt / 1000000); t->tv_nsec = (long)(vt % 1000000) * 1000; }
static int st_thread(pthread_t *t, const void *a, void *(*fn)(void *), void *arg) { (void)a; memset(t, 0, sizeof *t); st_start(fib[F_WORKER].on ? F_WORKER2 : F_WORKER, fn, arg); return 0; }
static struct { void *m; int who; } g_locks[8]; static int64_t w_lock_us;
static int st_lock(void *m)
{
    int i = 0; while (g_locks[i].m && g_locks[i].m != m) i++;
    g_locks[i].m = m; int64_t t0 = vt;
    while (g_locks[i].who) { st_yield(20 + rnd(60)); if (vt - t0 > 120000000) { fault(X_STUCK, "fiber %d waits for a lock", cur); abort(); } }
    g_locks[i].who = cur + 1; if (cur < F_WORKER && vt - t0 > w_lock_us) w_lock_us = vt - t0;
    st_point(); return 0;
}
static int st_unlock(void *m) { int i = 0; while (g_locks[i].m != m) i++; if (g_locks[i].who != cur + 1) abort(); g_locks[i].who = 0; st_point(); return 0; }

/* ------------------------------ sticks and files ------------------------------ */
struct stick { int id, here, us, err, hang, gen; int64_t busy, hung; };   /* gen: a file that was open stays dead when its stick comes back; us: for 64 KB; err: of 10000 reads; hang: of 10000 reads, 5 to 30 s */
static struct stick g_stick[2]; static int g_ids, g_gen; static int64_t g_bad_until;      /* a stick that hangs or crawls was in until then */
                              /* the one in USB1, the one in USB2 */
struct hd { int used, id, port, song, ours, gen; int64_t at, cached; };     /* an open file */
static struct hd g_h[48];
#ifndef ST_REAL
static const int64_t SIZE[] = { 0, 1, 1023, 1024, 4096, 65535, 65536, 65537, 12288 * 40, 300001, 777777, 1048576, 1500001, 2097151, 2097152, 2097153, 3000003, 5242880, 5242881, 0x7ffffffell, 0x7fffffffll, 0x100000400ll };
#else
static const int64_t SIZE[] = { 9000001, 36700160, 63504000, 207360000, 31457280, 52428811, 109051903, 109051904, 109051905, 134217728, 200000001, 312000000
#ifdef KEEPLOAD                                  /* keepload.c's own: 40 and 95 MB. Not for the stress test, whose seeds stand for its songs */
    , 41943040, 99614720
#endif
    };
#endif
#define SONGS ((int)(sizeof SIZE / sizeof *SIZE))
#define GOOD  (SONGS > 12 ? 8 : 0)               /* from here on they are songs */
static uint64_t mix(uint64_t x) { x *= 0x9E3779B97F4A7C15ull; x ^= x >> 29; x *= 0xBF58476D1CE4E5B9ull; return x ^ x >> 32; }
static void truth(uint8_t *b, int id, int song, int64_t at, int64_t n)
{
    uint64_t base = mix((uint64_t)id << 20 | (uint64_t)song);
    while (n > 0) { uint64_t w = mix(base + (uint64_t)(at >> 3)); int o = (int)(at & 7), m = 8 - o; if (m > n) m = (int)n; if (m == 8) memcpy(b, &w, 8); else memcpy(b, (uint8_t *)&w + o, (size_t)m); b += m; at += m; n -= m; }
}
static struct hd *h_of(long fd, int ours, const char *what)
{
    if (fd < 3 || fd >= 48 || !g_h[fd].used || g_h[fd].ours != ours) { fault(X_FILE, "%s of %ld", what, fd); return NULL; }
    return &g_h[fd];
}
static int h_new(int id, int port, int song, int ours) { for (int i = 3; i < 48; i++) if (!g_h[i].used) { g_h[i] = (struct hd){ 1, id, port, song, ours, g_stick[port].gen, 0, 0 }; return i; } fault(X_LEFT, "48 files are open"); abort(); }
static int h_here(const struct hd *h) { return g_stick[h->port].here && g_stick[h->port].gen == h->gen; }
static int64_t h_get(struct hd *h, void *p, int64_t n)                          /* one read of the kernel's: bytes, or -1 */
{
    struct stick *s = &g_stick[h->port]; int64_t left = SIZE[h->song] - h->at, at = h->at; int id = h->id;
    if (left <= 0) return 0;
    if (n > left) n = left;
    if (h->ours && h->port == 1 && st_records() > 60000000) fault(X_FILE, "the copy reads USB2, %.0f s into a recording", (double)st_records() / 1e6);      /* one read may hang for half a minute */
    if (!h_here(h)) { st_yield(rnd(4) ? 100 : rnd(200000)); if (at + n <= h->cached && rnd(2)) goto good; return -1; }
    int64_t from = s->busy > vt ? s->busy : vt, take = 150 + s->us * n / 65536; int bad = s->err && rnd(10000) < (w32)s->err;
    if (s->hang && rnd(10000) < (w32)s->hang) { take += 5000000 + rnd(25000000); s->hung = from + take + 1000000; if (g_bad_until < from + 2 * take + 1000000) g_bad_until = from + 2 * take + 1000000; }      /* keep sleeps as long as a read took */
    s->busy = from + take; int64_t until = from + take;
    while (vt < until) { st_yield(until - vt < 300000 ? until - vt : 300000); if (!h_here(h)) break; }      /* one that hangs ends when the stick is out */
    if (bad) return -1;
    if (!h_here(h)) { if (rnd(3)) return -1; n = n / 4096 * rnd(4096) / 4096 * 4096; if (!n) return -1; }      /* it went in the middle of this one */
good:
    if (!g_fast) truth(p, id, h->song, at, n);
    h->at = at + n; if (h->cached < h->at + 131072) h->cached = h->at + 131072;
    return n;
}
static int st_dup(int fd) { struct hd *h = h_of(fd, 0, "dup"); if (!h) return -1; int n = h_new(h->id, h->port, h->song, 1); g_h[n].gen = h->gen; return n; }
static int st_fileno(FILE *f) { long i = (struct hd *)f - g_h; return h_of(i, 0, "fileno") ? (int)i : -1; }
static int st_open(const char *p, int flags, ...)
{
    int fd = -1; (void)flags; st_yield(50 + rnd(400));
    { int port, song; if (sscanf(p, "/usb%d/song%d", &port, &song) == 2) {         /* by its name: whatever stick is in there now, all have the same names and sizes */
        if (!g_stick[port].here) return -1;
        if (port == 1 && st_records() > 60000000) fault(X_FILE, "it looks for a song on USB2, %.0f s into a recording", (double)st_records() / 1e6);
        return h_new(g_stick[port].id, port, song, 1); } }
    if (sscanf(p, "/proc/self/fd/%d", &fd) != 1) { fault(X_FILE, "open %s", p); return -1; }
    struct hd *h = h_of(fd, 1, "open"); if (!h) return -1;
    if (!h_here(h) && rnd(2)) return -1;
    int n = h_new(h->id, h->port, h->song, 1); g_h[n].gen = h->gen; return n;
}
static int st_access(const char *p, int how) { int port, song; (void)how; st_yield(20 + rnd(100)); return sscanf(p, "/usb%d/song%d", &port, &song) == 2 && g_stick[port].here ? 0 : -1; }
static int st_close(int fd) { struct hd *h = h_of(fd, 1, "close"); st_point(); if (h) h->used = 0; return 0; }
static int st_fclose(FILE *f) { long i = (struct hd *)f - g_h; struct hd *h = h_of(i, 0, "fclose"); st_point(); if (h) h->used = 0; return 0; }
static long st_lseek(int fd, long to, int how) { struct hd *h = h_of(fd, 1, "lseek"); if (!h) return -1; return h->at = how == SEEK_END ? SIZE[h->song] : to; }

/* ------------------------------ memory: given back is never used again here, so any use is seen ------------------------------ */
struct map { uint8_t *p; size_t n; int live; int64_t free_at; const char *why; };
#ifdef PIECEWISE
static const size_t g_store_size =
#ifdef ST_REAL
    2048u * 65536u;
#else
    64u * 65536u;
#endif
static uint8_t *g_store_at;
#else
static const size_t g_store_size = 0; static uint8_t *g_store_at;
#endif
static struct map g_map[4096]; static int g_nmap; static int64_t w_free_us[8]; static double t_free_us[8]; static long c_free[8]; static size_t g_held, w_held;
static const char *const WHY[4] = { "another song or eject", "USB STOP or pulled, not kept", "switched off", "memory low or other" };
static w32 g_calm = 3000000;                     /* how long between two things that happen to a stick, at most */
static w32 g_drag = 12; static int64_t g_next, g_job_at; static void (*g_job)(void);      /* g_job: what the stick hand does next, and when */
static void freed(int w, int64_t since);
static void *st_mmap(void *a, size_t n, int prot, int flags, int fd, long off)
{
    (void)a; (void)prot; (void)flags; (void)fd; (void)off; st_point();
    void *p = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0); if (p == MAP_FAILED) abort();
    if (g_nmap == 4096) { int j = 0; for (int i = 0; i < g_nmap; i++) if (g_map[i].live) g_map[j++] = g_map[i]; else munmap(g_map[i].p, g_map[i].n); g_nmap = j; }
    g_map[g_nmap++] = (struct map){ p, n, 1, 0, 0 };
    if (g_store_size) { g_store_at = p; return p; }
    g_held += n; if (g_held > w_held) w_held = g_held; n_maps++;
    return p;
}
static struct map *map_of(const void *p, size_t n) { for (int i = g_nmap - 1; i >= 0; i--) if ((const uint8_t *)p >= g_map[i].p && (const uint8_t *)p + n <= g_map[i].p + g_map[i].n) return &g_map[i]; return NULL; }
static int st_munmap(void *p, size_t n)
{
    struct map *m = map_of(p, n); st_point();
    if (!m || !m->live || m->p != p || m->n != n) { fault(X_FREED, "munmap of what is not there"); return -1; }
    m->live = 0; g_held -= n; madvise(p, n, MADV_DONTNEED);
    for (int w = 0; w < 4; w++) if (m->why == WHY[w]) freed(w, m->free_at);
    return 0;
}
static void freed(int w, int64_t since)
{
        int64_t us = vt - since; int bad = g_prob < 80 || g_drag < 12;      /* then every step of keep's takes longer than on any player */
        for (int i = 0; i < 2; i++) bad |= g_stick[i].us > 40000 || vt < g_stick[i].hung;
        note("memory given back %.0f ms after: %s", (double)us / 1000, WHY[w]);
        if (!bad && us > 2000000 && since > g_bad_until) fault(w ? X_LATE2 : X_LATE, "%.1f s after: %s", (double)us / 1e6, WHY[w]);
        for (int j = w; j < 8; j += 4) if (j < 4 || (!bad && since > g_bad_until)) { if (us > w_free_us[j]) w_free_us[j] = us; t_free_us[j] += (double)us; c_free[j]++; }
}
#ifdef PIECEWISE
/* one store; memory stands behind a place of it from the first write to madvise. A place has one use at a time, so a map for each use */
static struct { int live, why; int64_t free_at; } g_place[4096];
static void freed(int w, int64_t since);
static int place_of(const void *p, size_t n) { return g_store_at && (const uint8_t *)p >= g_store_at && (const uint8_t *)p + n <= g_store_at + g_store_size ? (int)(((const uint8_t *)p - g_store_at) / 65536) : -1; }
static int st_madvise(void *p, size_t n, int how)
{
    int i = place_of(p, n); (void)how; st_point(); if (i < 0) { fault(X_FREED, "madvise of what is not ours"); return -1; }
    if (g_place[i].live) { g_place[i].live = 0; g_held -= 65536; if (g_place[i].why) freed(g_place[i].why - 1, g_place[i].free_at); }
    g_place[i].why = 0; madvise(p, n, MADV_DONTNEED); return 0;
}
static void st_fill(int i) { if (!g_place[i].live) { g_place[i].live = 1; g_place[i].why = 0; g_held += 65536; if (g_held > w_held) w_held = g_held; n_maps++; } }
#endif
static void due(void *p, int why) { struct map *m = p ? map_of(p, 1) : NULL; if (m && m->live && !m->why) { m->why = WHY[why]; m->free_at = vt; } }      /* from now on nobody needs it */
static int live(const void *p, size_t n, const char *what)
{
#ifdef PIECEWISE
    int i = place_of(p, n); if (i >= 0) { if (g_place[i].live) return 1; fault(X_FREED, "%s, given back", what); return 0; }
#endif
    struct map *m = map_of(p, n); if (m && m->live) return 1; fault(X_FREED, "%s, %s", what, m ? "given back" : "nowhere"); return 0; }
static int g_woken;                              /* the pipe that wakes the keeper */
static ssize_t st_put(int fd, const void *p, size_t n) { (void)p; if (fd != 901) fault(X_FILE, "write to %d", fd); g_woken = 1; st_point(); return (ssize_t)n; }
static int st_poll(struct pollfd *p, int n, int ms) { (void)p; (void)n; int64_t t = vt + ms * 1000ll; do st_yield(t - vt < 1000 ? t - vt : 1000); while (!g_woken && vt < t); return g_woken; }
static long st_syscall(long nr, ...) { va_list a; va_start(a, nr); if (nr == 359) { int *p = va_arg(a, int *); p[0] = 900; p[1] = 901; va_end(a); return 0; } va_end(a); return -1; }
static ssize_t st_get(int fd, void *p, size_t n)
{
    if (fd == 900) { g_woken = 0; return 1; }
    struct hd *h = h_of(fd, 1, "read"); if (!h) { errno = EBADF; return -1; }
    static uint8_t b[65536]; if (n > sizeof b) n = sizeof b;
    int64_t r = h_get(h, b, (int64_t)n);
    if (r <= 0) { errno = EIO; return r; }
    for (int64_t i = 0; i < r; i += 8192) { size_t m = (size_t)(r - i < 8192 ? r - i : 8192); if (map_of((uint8_t *)p + i, m) && !live((uint8_t *)p + i, m, "the worker writes to a copy")) break; if (!g_fast) memcpy((uint8_t *)p + i, b + i, m); st_point(); }
    return (ssize_t)r;
}
static void st_slow(void) { if (rnd(g_drag)) st_point(); else st_yield(rnd(2500)); }      /* a page thread that has to wait in the middle of a copy */
static void st_copy(void *to, const void *from, size_t n)
{
#ifdef PIECEWISE
    int i = place_of(to, n);                     /* the reader puts a piece in, nobody may be in there */
    if (i >= 0) { if (g_place[i].live) fault(X_FREED, "place %d is written over", i); st_fill(i); for (size_t j = 0; j < n; j += 8192) { memcpy((uint8_t *)to + j, (const uint8_t *)from + j, n - j < 8192 ? n - j : 8192); st_point(); } return; }
    if (place_of(from, n) < 0) { memcpy(to, from, n); return; }
#endif
    for (size_t i = 0; i < n; i += 4096) { size_t m = n - i < 4096 ? n - i : 4096; if (live((const uint8_t *)from + i, m, "a deck reads a copy")) memcpy((uint8_t *)to + i, (const uint8_t *)from + i, m); st_slow(); }
}
static int st_same(const void *a, const void *b, size_t n)
{
    for (size_t i = 0; i < n; i += 4096) { size_t m = n - i < 4096 ? n - i : 4096; if (!live((const uint8_t *)b + i, m, "a deck compares with a copy")) return 0; int r = memcmp((const uint8_t *)a + i, (const uint8_t *)b + i, m); if (r) return r; st_slow(); }
    return 0;
}

/* ------------------------------ keep itself ------------------------------ */
#define IN_STOCK ((int)(g_round & 1))              /* every other round: it goes on with all mods off */
static int g_set = 1, g_all = 1, g_memory = 245, g_deck3;
#define usleep(us)              st_yield(us)
#define open                    st_open
#define access                  st_access
#define dup                     st_dup
#define read(fd, p, n)          st_get(fd, p, n)
#define close(fd)               st_close(fd)
#define fclose(f)               st_fclose(f)
#define fileno(f)               st_fileno(f)
#define lseek(fd, to, how)      st_lseek(fd, (long)(to), how)
#define mmap                    st_mmap
#define munmap                  st_munmap
#ifdef PIECEWISE
#define madvise                 st_madvise
#define write(fd, p, n)         st_put(fd, p, n)
#define poll(p, n, ms)          st_poll(p, n, ms)
#undef syscall
#define syscall                 st_syscall
#endif
#define memcpy                  st_copy
#define memcmp                  st_same
#define pthread_mutex_lock(m)   st_lock(m)
#define pthread_mutex_unlock(m) st_unlock(m)
#define pthread_create          st_thread
#define pthread_detach(t)       (void)0
#define xrr_log                 note
#define __atomic_load_n(p, o)                     (st_point(), __atomic_load_n(p, o))
#define __atomic_store_n(p, v, o)                 (st_point(), __atomic_store_n(p, v, o))
#define __atomic_exchange_n(p, v, o)              (st_point(), __atomic_exchange_n(p, v, o))
#define __atomic_compare_exchange_n(p, e, v, w, a, b) (st_point(), __atomic_compare_exchange_n(p, e, v, w, a, b))
#define KEEP_LEAVING 1
#include "keep_layout.h"                         /* where the player's own load writes the stick */
#include "../src/mods/keep/keep_core.c"
#undef GET
#undef SET
#undef ADD
#if __has_include("../src/mods/keep/keep_find.h")
#include "../src/mods/keep/keep_find.c"
#undef GET
#undef SET
#endif
#if __has_include("../src/mods/keep/keep_limit.h")
#include "../src/mods/keep/keep_limit.c"
#undef GET
#undef SET
#endif
#include "../src/mods/keep/keep.c"
#if __has_include("../src/mods/keep/keep_stop.h")          /* keep_stop.c: what is said at USB STOP, and the log; nothing of it touches the copy */
void ku_pressed(int deck, int kind, int how) { (void)deck; (void)kind; (void)how; }
void ku_released(void) { }
void ku_goes(int kind, int pulled) { (void)kind; (void)pulled; }
void ku_look(long now) { (void)now; }
#endif
#if __has_include("../src/mods/keep/keep_sign.h")
int xrr_keep_talks(void) { return 2; }           /* keep_sign.c and keep_jump.c: nothing of them touches the copy */
void xrr_keep_keys(int on) { (void)on; }
void ks_poll(void) { }
#endif
#ifdef PIECEWISE
#undef GET
#undef SET
#undef LO
#undef HI
#include "../src/mods/keep/keep_rescue.c"
#undef madvise
#undef write
#undef poll
#endif
#undef usleep
#undef open
#undef access
#undef dup
#undef read
#undef close
#undef fclose
#undef fileno
#undef lseek
#undef mmap
#undef munmap
#undef memcpy
#undef memcmp
#undef pthread_mutex_lock
#undef pthread_mutex_unlock
#undef pthread_create
#undef pthread_detach
#undef xrr_log
#undef __atomic_load_n
#undef __atomic_store_n
#undef __atomic_exchange_n
#undef __atomic_compare_exchange_n

/* ------------------------------ the player ------------------------------ */
#define PAGE  12288
#define NEAREST 8820                             /* frames: TimeStretchFGPR::operate asks PcmReader::isReady */
#define MOST_S 17.6                              /* a deck decodes so far ahead, and keeps as much behind */
struct lis { uintptr_t vt; char path[0x316]; uint8_t pad[0x380 - 8 - 0x316]; };
#define L_POS(s)  (*(int64_t *)((char *)(s) + LIS_POS))
#define L_LEN(s)  (*(int64_t *)((char *)(s) + LIS_LEN))
#define L_FILE(s) (*(void **)((char *)(s) + LIS_FILE))
#define L_SEEK(s) (*((uint8_t *)(s) + LIS_SEEK))
static struct lis g_pool[3]; static int g_pool_used[3];                          /* few: an address comes back at once as another song's */
static struct deck {
    uintptr_t player[64], reader[8], owner[0x700 / 8], file[8]; uint8_t page[0x760], ui[0x40]; int state;
    struct lis *s; int id, gen, port, song, stop, ended, dead, page_dead; int64_t len;           /* its stream; dead: the page thread has had a short read */
    int64_t plo, phi; double play, dec, back, bps; int bpm, playing, loop;       /* pages it has; bytes: heard now, decoded up to, decoded from; loop: beats, 0 = none */
    int64_t last, silent, seek_at, left_alone; int said, kept, asked, whole, jumped, end, muted, answered;
    int stock_loops, mute; int64_t stock_silent; int64_t cue;
    int sav, sav_own, sav_load, load, far; int32_t sav_in, sav_out; int64_t ui_at; w32 hot[8];       /* the engine's saved loop: 1 = there is one; is it the song's own; set for which load; it runs now */
} D[2];
static uintptr_t w_players[2], w_engine[4];

/* what the test wants to know about a song of keep's */
static int kept_now(const struct kp_song *c) { return c && c->state == KP_COPY && !c->gone; }
static int whole_now(const struct kp_song *c) { return c && c->state == KP_WHOLE; }
#ifdef PIECEWISE
static int some_of(const struct kp_song *c) { return c && c->held > 0; }
static void due_song(const struct kp_song *c, int why)
{
    if (!c || !some_of(c)) return;
    const struct kp_song *owner = c->share ? c->share : c;
    if (owner->borrowers > (c->share ? 1 : 0)) return;      /* shared pieces are due only when this is the last deck using them */
    if (c->share && owner->stream && !owner->closed) return;   /* the borrower goes, and the owner's own deck still plays it */
    for (unsigned n = 0; n < owner->pieces; n++) if (owner->at[n] && g_place[owner->at[n] - 1].live && !g_place[owner->at[n] - 1].why) { g_place[owner->at[n] - 1].why = why + 1; g_place[owner->at[n] - 1].free_at = vt; }
}
static void needed_again(int d)
{
    for (int i = 0; i < KP_SONGS; i++) if (kp_songs[i].used && kp_songs[i].stream && kp_songs[i].deck == d)
        for (unsigned n = 0; n < kp_songs[i].pieces; n++) if (kp_songs[i].at[n]) g_place[kp_songs[i].at[n] - 1].why = 0;
}
static double reach(struct kp_song *c, double play) { return kept_now(c) ? (double)kp_end(c) * 65536 : 0 * play; }
#else
static int some_of(const struct kp_song *c) { return c && c->p; }
static void due_song(const struct kp_song *c, int why) { if (c) due(c->p, why); }
static void needed_again(int d) { (void)d; }
static double reach(struct kp_song *c, double play)                              /* how far a copy goes on from where the deck plays */
{
    if (!kept_now(c) || !c->p) return 0;
#ifdef WIN
    if (c->ring) return play >= (double)LO(c->win) * KP_PIECE ? (double)HI(c->win) * KP_PIECE : 0;
#endif
    (void)play; return (double)c->got;
}
#endif
static struct lis *lis_new(int port, int song)
{
    if (!g_stick[port].here) return NULL;
    int i = (int)rnd(3); while (g_pool_used[i]) i = (i + 1) % 3;
    struct lis *s = &g_pool[i]; const uint8_t *b = (const uint8_t *)s;
    if (s->vt) for (size_t j = 0; j < sizeof *s; j++) if (b[j] != 0xdd) { fault(X_STREAM, "at %zu", j); break; }
    memset(s, 0, sizeof *s); g_pool_used[i] = 1; s->vt = LIS_VPTR; L_FILE(s) = &g_h[h_new(g_stick[port].id, port, song, 0)]; L_LEN(s) = SIZE[song]; snprintf((char *)s + LIS_PATH, 60, "/usb%d/song%d", port, song);
    return s;
}
static int w_read(void *s, void *buf, int n)                                     /* LocalInputStream::read, 0x364a8 */
{
    struct hd *h = L_FILE(s); if (!h) return 0;
    if (!h->used || h->ours) { fault(X_FILE, "the player reads a file that was closed"); return 0; }
    if (L_SEEK(s)) { h->at = L_POS(s); L_SEEK(s) = 0; }
    uint8_t b[PAGE]; int64_t r = h_get(h, b, n < PAGE ? n : PAGE); if (r < 0) r = 0;
    if (r && !g_fast) memcpy(buf, b, (size_t)r);
    L_POS(s) += r;
    return (int)r;
}
static void *w_d0(void *s) { struct hd *h = L_FILE(s); if (h) { if (!h->used || h->ours) fault(X_FILE, "the player closes a file that was closed"); h->used = 0; } memset(s, 0xdd, sizeof(struct lis)); g_pool_used[(struct lis *)s - g_pool] = 0; return s; }
static double ahead_s(const struct deck *k) { return k->s && k->bps > 0 && k->dec > k->play ? (k->dec - k->play) / k->bps : 0; }
static int at_end(const struct deck *k) { return k->dec >= (double)k->len; }
/* without a tempo getBeatWidthSample 0x7af40 answers -45 and stock has no loop either (a song without a grid counts as 120) */
static int stock_would_loop(const struct deck *k) { double a = ahead_s(k); return k->bpm && (a > 5.0 || (k->bpm >= 12000 && a > 3.0)); }
static int beat(const struct deck *k) { return k->bpm ? (int)(44100ll * 6000 / k->bpm) : 0; }
static int emergency(struct deck *k, int beats)                                  /* the player's own: 1 = it loops */
{
    if (!k->playing || !stock_would_loop(k)) return 0;
    int64_t n = (int64_t)beats * beat(k);
    if (n > (int64_t)(ahead_s(k) * 44100)) return 0;                              /* refused without a word */
    k->loop = beats; n_looped++; return 1;
}
static int w_emloop(uintptr_t dj, int deck)
{
    struct deck *k = &D[deck]; if (dj != 77) abort();
    int r = emergency(k, w_beats[0]); note("deck %d: the emergency loop, %d beats, %.2f s ahead: %s", deck + 1, w_beats[0], ahead_s(k), r ? "loops" : "refused");
    return 0;
}
static int w_beatloop(uintptr_t dj, int deck, const uint16_t *n, int on, int x)  /* the beat loop of the pads: any length that fits */
{
    struct deck *k = &D[deck]; (void)on; (void)x; if (dj != 77 || n[1] != 1) abort();
    int fits = k->playing && beat(k) && (int64_t)n[0] * beat(k) + NEAREST <= (int64_t)(ahead_s(k) * 44100);      /* else it stands still before its end */
    note("deck %d: a beat loop, %d beats, %.2f s ahead: %s", deck + 1, n[0], ahead_s(k), fits ? "loops" : "refused");
    if (fits) { k->loop = n[0]; n_looped++; if (k->stock_loops && !k->jumped && n[0] < 4) fault(X_SHORTER, "deck %d: %d beats, stock had 4", deck + 1, n[0]); }
    return 0;
}
static int w_loopcut(uintptr_t dj, int deck, int half) { if (dj != 77 || half != 1) abort(); D[deck].loop /= 2; return 0; }
static int w_loopexit(uintptr_t dj, int deck, int x) { struct deck *k = &D[deck]; if (dj != 77 || x) abort(); note("deck %d: its loop is left at %.1f s", deck + 1, k->play / k->bps); n_exit++; k->loop = k->far = 0; return 0; }
static int w_saveclear(uintptr_t dj, int deck) { struct deck *k = &D[deck]; if (dj != 77) abort(); if (k->sav && k->sav_own) fault(X_OWNLOOP, "deck %d: cleared", deck + 1); k->sav = 0; return 0; }
static int w_saveloop(uintptr_t dj, int deck, const w32 *cue)
{
    struct deck *k = &D[deck]; const uint32_t *w = (const uint32_t *)cue; if (dj != 77) abort();
    if (k->sav && k->sav_own) fault(X_OWNLOOP, "deck %d: another one in its place", deck + 1);
    k->sav = 1; k->sav_own = 0; k->sav_load = k->load; k->sav_in = (int32_t)((int64_t)w[CUE_FROM / 4] * 441 / 10); k->sav_out = (int32_t)((int64_t)w[CUE_TO / 4] * 441 / 10); n_far++;
    note("deck %d: a loop is set from %.1f to %.1f s, it is at %.1f", deck + 1, k->sav_in / 44100.0, k->sav_out / 44100.0, k->play / k->bps); return 0;
}
static void w_answer(uintptr_t pl, int looping, int done) { if (looping == 1 && done == 1) D[U8(pl, UIP_CHANNEL) - 1].answered++; }
/* the time that has gone by, for both decks */
static void flow(void)
{
    for (int d = 0; d < 2; d++) {
        struct deck *k = &D[d]; double dt = (double)(vt - k->last) / 1e6; k->last = vt;
        if (!k->s || k->state != 18 || dt <= 0) continue;
        if (k->ui_at && vt >= k->ui_at) { k->ui_at = 0; k->sav = k->sav_own = !rnd(5); k->sav_load = k->load; k->sav_in = (int32_t)(rnd(200) * 44100); k->sav_out = k->sav_in + 176400; }      /* the song's cues have come: the player sets its own loop, or takes the one there away */
        double can = (double)(k->phi * PAGE), most = k->play + MOST_S * k->bps;
        if (can > (double)k->len) can = (double)k->len;
        if (can > most) can = most;
        if (k->dead && k->dec >= can && k->dec < (double)k->len) {      /* the decoder has asked and got -1: it sleeps till somebody takes that away */
#ifdef READER_TOLD
            int32_t *told = (int32_t *)(void *)((char *)k->file + READER_TOLD);      /* its file reader tells it once for a song */
            if (!k->mute) { if (*told == PCMR_NOREAD) fault(X_DEAF, "deck %d", d + 1); *told = PCMR_NOREAD; }
#endif
            k->mute = PCMR_NOREAD;
        }
        if (k->dec < can && !k->mute) { k->dec += 20 * k->bps * dt; if (k->dec > can) k->dec = can; }
        { int64_t at = (int64_t)k->dec; __atomic_store_n((int64_t *)(void *)(k->page + PBS_AT), at, __ATOMIC_RELAXED); }      /* where the decoder reads next */
        if (!k->playing || k->loop) { k->silent = 0; continue; }
        double to = k->play + k->bps * dt;
        if (k->sav && !k->far && k->play < k->sav_in / 44100.0 * k->bps && to >= k->sav_in / 44100.0 * k->bps) {
            if (k->sav_load != k->load) fault(X_OLDLOOP, "deck %d", d + 1);
            if (k->sav_own) k->sav = k->sav_own = 0; else { k->far = 1; n_looped++; note("deck %d: the set loop begins", d + 1); }      /* the song's own: let it pass, it is the player's affair */
        }
        if (k->far && to >= k->sav_out / 44100.0 * k->bps && to + NEAREST / 44100.0 * k->bps <= k->dec) {      /* the way back: 2.2 s are there, the rest is read again if it is not decoded any more */
            double in = k->sav_in / 44100.0 * k->bps; n_round++; to = k->play = in;
            if (in < k->back) { k->back = in; k->dec = in + 2.2 * k->bps; }
        }
        if (at_end(k) ? to <= k->dec : to + NEAREST / 44100.0 * k->bps <= k->dec) { k->play = to; k->silent = 0; k->said = 0; if (k->back < to - MOST_S * k->bps) k->back = to - MOST_S * k->bps; continue; }
        if (at_end(k)) k->play = k->dec;                                         /* before that the engine stands still where it is, 0.2 s before the end of what is decoded */
        if (at_end(k)) { k->playing = 0; k->end = 1; continue; }
        if (!k->silent) k->silent = vt;
        if (k->said || vt - k->silent < 500000) continue;
        k->said = 1;
        const struct stick *s = &g_stick[k->port]; int in = s->here && s->gen == k->gen;
        note("deck %d is silent (kept %d whole %d jumped %d dead %d stick in %d)", d + 1, k->kept, k->whole, k->jumped, k->dead, in);
        if (k->kept) {
            if (!k->whole && k->jumped) n_jump_dry++;
            else if (k->stock_loops) fault(X_SILENT, "deck %d, kept (%s), %.1f s after the stick went, stream %s", d + 1, k->whole ? "whole" : "window", (double)(vt - k->stock_silent) / 1e6, k->dead ? "dead" : "alive");
            else if (k->silent + 50000 < k->stock_silent) fault(X_SOONER, "deck %d by %.2f s", d + 1, (double)(k->stock_silent - k->silent) / 1e6);
            else n_dead_kept++;
        } else if (in && !k->dead && s->us <= 40000 && !s->hang && vt - k->seek_at > 3000000) fault(X_STARVED, "deck %d", d + 1);
    }
}
static void wire(int d)
{
    struct deck *k = &D[d]; uint32_t size = PAGE;
    if (k->page_dead) for (size_t i = 0; i < sizeof k->page; i++) if (k->page[i] != 0xdd) { fault(X_STREAM, "its page stream, at %zu", i); break; }
    if (k->page_dead) for (size_t i = 0; i < sizeof k->file; i++) if (((uint8_t *)k->file)[i] != 0xdd) { fault(X_STREAM, "its file reader, at %zu", i); break; }
    k->page_dead = 0; memset(k->page, 0, sizeof k->page); memcpy(k->page + PBS_PAGE, &size, 4);
    *(uintptr_t *)(k->page + PBS_SOURCE) = (uintptr_t)k->s; *(uintptr_t *)k->page = PAGE_STREAM_VPTR; k->page[KL_PAGE_TRACK + KL_TRACK_KIND] = (uint8_t)(2 + k->port);
    memset(k->file, 0, sizeof k->file); k->file[WAV_STREAM_OFF / 8] = (uintptr_t)k->page; *(uintptr_t *)((char *)k->owner + READER_FILE) = (uintptr_t)k->file;
    k->reader[0] = PCMR_VPTR; k->reader[PCMR_FILE / 8] = (uintptr_t)k->owner; k->player[PLAYER_PCMREADER / 8] = (uintptr_t)k->reader;
    w_players[d] = (uintptr_t)k->player; k->ui[UIP_CHANNEL] = (uint8_t)(d + 1);
}
#ifndef PBS_STATE
#define PBS_STATE 0x74cu
#endif
static void set_word(struct deck *k, int v) { memcpy(k->page + PBS_STATE, &v, 4); }
static int word_of(const struct deck *k) { int v; memcpy(&v, k->page + PBS_STATE, 4); return v; }
static void *page_thread(void *x)                                                /* PageBufferedInputStream::run, 0x37790 */
{
    int d = (int)(intptr_t)x; struct deck *k = &D[d]; static uint8_t buf[2][PAGE], real[2][PAGE];
    for (;;) {
        if (k->stop || !k->s) { k->ended = 1; st_yield(700 + rnd(300)); continue; }
        if (k->dead && !word_of(k)) { k->dead = 0; n_revived++; note("deck %d: its page thread reads again", d + 1); }
        int64_t last = (k->len + PAGE - 1) / PAGE, at = (int64_t)k->dec / PAGE, top = at + PAGES_FAR * 1024 / PAGE, low = at - PAGES_FAR * 1024 / PAGE, p;
        if (top > last) top = last;
        if (low < 0) low = 0;
        if (at < k->plo || at > k->phi) { k->plo = k->phi = at; }                 /* a jump */
        while (k->phi - k->plo > 2 * PAGES_FAR * 1024 / PAGE) { if (at - k->plo > k->phi - at) k->plo++; else k->phi--; }
        int ahead = k->phi < top, behind = k->plo > low, back;
        if (k->dead || (!ahead && !behind)) { st_yield(k->dead ? 100000 : 8000 + rnd(4000)); continue; }
        back = !ahead || (behind && k->phi - at > at - k->plo); p = back ? k->plo - 1 : k->phi;
        struct lis *s = k->s; int64_t pos = p * PAGE; int want = (int)(k->len - pos < PAGE ? k->len - pos : PAGE), song = k->song, id = k->id;
        const struct stick *t = &g_stick[k->port]; int64_t lo = k->plo, hi = k->phi;
        if (pos != L_POS(s)) L_SEEK(s) = 1;
        L_POS(s) = pos; int r = h_read(s, buf[d], PAGE); n_reads++;
        if (r > want) fault(X_BYTES, "deck %d: %d bytes of %d", d + 1, r, want);
        if (L_POS(s) != pos + r) fault(X_BYTES, "deck %d: the place is %ld, not %ld", d + 1, (long)L_POS(s), (long)(pos + r));
        if (r > 0 && !g_fast) { truth(real[d], id, song, pos, r); n_bytes += r; if (memcmp(real[d], buf[d], (size_t)r)) { int i = 0; while (real[d][i] == buf[d][i]) i++; fault(X_BYTES, "deck %d song %d at %ld", d + 1, song, (long)pos + i); } }
        if (r != want) {
            note("deck %d: page %ld is short (%d of %d): its page thread is through", d + 1, (long)p, r, want);
            if (t->here && t->gen == k->gen && !t->err && L_FILE(s)) fault(X_SHORT, "deck %d at %ld: %d of %d", d + 1, (long)pos, r, want);
            k->dead = 1; set_word(k, -1); continue;                              /* +0x74c: -1 = it reads no more. Whoever sets it to 0 brings it back */
        }
        if (k->plo == lo && k->phi == hi) { if (back) k->plo--; else k->phi++; }
        if (!rnd(3)) st_yield(rnd(400));
    }
    return NULL;
}
/* what keep asks about the player */
int rrp_peek(uint32_t a, void *o, size_t n)
{
    static const uint32_t W[][2] = { KEEP_SAVED_CODE }; st_point();
    for (unsigned i = 0; n == 4 && i < sizeof W / sizeof *W; i++) if (W[i][0] == a) { *(uint32_t *)o = W[i][1]; return 0; }      /* the player's code */
    if (n == 4) n = sizeof(uintptr_t); if (a < 0x10000000u || a >> 40 == 0xdddddd) return -1; memcpy(o, (void *)a, n); return 0; }      /* what is not there cannot be read, as on the unit */
int rrp_stock_records(void) { return st_records() != 0; }
int rrp_deck_rec(int d, uint32_t *state, int *kind, uint32_t *id) { *state = (uint32_t)D[d].state; *kind = 2 + D[d].port; *id = (uint32_t)(D[d].id * 100 + D[d].song); st_point(); return 0; }      /* a song of a stick, as in its library */
int rrp_deck_path(int d, char *o, size_t n) { struct lis *s = D[d].s; st_point(); if (!s) return -1; snprintf(o, n, "%s", (const char *)s + LIS_PATH); return 0; }
int rrp_media_kind(const char *p) { return !strncmp(p, "/usb0/", 6) ? 2 : !strncmp(p, "/usb1/", 6) ? 3 : 0; }
static int64_t g_d3_size, g_d3_got;               /* keepload.c: the file an extra deck reads, and how far; -1 = it is there and has none */
int xd_mem_left_mb(void) { return g_memory < 0 ? -1 : g_memory - (int)((g_held + (g_d3_size > 0 ? g_d3_got : 0)) >> 20); }
int xd_count(void) { return g_deck3; }
int xd_get(int x, struct xd_info *o) { (void)x; memset(o, 0, sizeof *o); if (g_d3_size) { o->state = g_d3_size < 0 ? XD_EMPTY : g_d3_got < g_d3_size ? XD_LOADING : XD_PLAYING; o->loaded = g_d3_size < 0 ? 0 : (uint32_t)(g_d3_got * 1000 / g_d3_size); return 0; }
    o->state = XD_PLAYING; o->loaded = g_deck3 > 1 && vt / 1000000 % 3 == 0 ? 500 : 1000; return 0; }
void xd_real_deck(int d, struct xd_real *o)
{
    const struct deck *k = &D[d]; memset(o, 0, sizeof *o);
    if (k->state == 7) { o->needs = 1; return; }
    if (k->state != 18) return;
    o->loaded = 1; o->playing = k->playing; o->ahead = (int32_t)(ahead_s(k) * 44100); o->at_end = at_end(k); o->needs = !o->at_end && o->ahead < 441000;
}
static int32_t in_frames(const struct deck *k, double bytes) { double f = k->bps > 0 ? bytes / k->bps * 44100 : 0; return f > 2e9 ? 2000000000 : (int32_t)f; }      /* a file of 4 GB has 1.07e9 */
int kp_sure(int d) { st_point(); return in_frames(&D[d], D[d].dec > D[d].play ? D[d].dec : D[d].play); }
int kp_ahead(int d) { st_point(); return (int)(ahead_s(&D[d]) * 44100); }
int kp_sleeps(int d) { st_point(); return D[d].mute == PCMR_NOREAD; }
int kp_decode(int d) { st_point(); int was = D[d].mute == PCMR_NOREAD; if (was) D[d].mute = 0; return was; }
int kp_plays(int d) { st_point(); return D[d].playing; }
int kp_beat_frames(int d) { return beat(&D[d]); }
uint32_t kp_which(int d) { st_point(); return D[d].s ? (uint32_t)D[d].load + 1u : 0; }      /* another number for each load */
int kp_place(int d) { st_point(); return in_frames(&D[d], D[d].play); }
int kp_frames(int d) { return in_frames(&D[d], (double)D[d].len); }
int kp_frame_of(int d, uintptr_t page, uint32_t byte, uint32_t size) { (void)page; (void)size; return in_frames(&D[d], (double)byte); }
int kp_start(int d, int32_t from, int32_t to, int *kind) { int b = beat(&D[d]); int32_t at = b ? to / b * b : -1; st_point(); *kind = b && at >= from; return *kind ? at : -1; }      /* the latest beat */
int kp_loop(int d, int32_t *in, int32_t *out) { const struct deck *k = &D[d]; if (k->far) { *in = k->sav_in; *out = k->sav_out; return 1; } if (!k->loop) return 0; *in = in_frames(k, k->play); *out = *in + k->loop * beat(k); return 1; }
int rrp_deck_status(int d, struct rrp_status *o) { memset(o, 0, sizeof *o); o->master = d == 0; for (int c = 0; c < 8; c++) o->hot[c].in_ms = D[d].hot[c]; return 0; }
uint32_t kp_byte_of(int d, uintptr_t page, int32_t frame, uint32_t size) { (void)page; double b = frame / 44100.0 * D[d].bps; return frame <= 0 ? 0 : b >= (double)size ? size : (uint32_t)b; }
int kp_saved(int d, int32_t *in, int32_t *out) { const struct deck *k = &D[d]; st_point(); *in = k->sav_in; *out = k->sav_out; return k->sav; }
int kp_long(int d, int32_t from, int32_t to, int beats, uint32_t ms[2])
{
    int b = beat(&D[d]); int64_t end = b ? (int64_t)(to / b) * b : 0, in = end - (int64_t)beats * b; st_point();
    if (!b || in < 441 || in - 353 < from) return 0;
    ms[0] = (uint32_t)(in * 10 / 441) - 8; ms[1] = (uint32_t)(end * 10 / 441) - 8; return 1;
}
void xrr_warn_done(const char *id) { (void)id; }
int xrr_thread_set_affinity(unsigned long m) { (void)m; return 0; }
int xrr_warn_say(const struct xrr_warn *w) { note("says: deck %d %s", w->deck, w->words); return 1; }
int xrr_mods_on(void) { return g_all; }
int xrr_cfg_on(const char *k, int def) { (void)def; return !strcmp(k, "rescue_stock") ? IN_STOCK : !strcmp(k, "rescue_share") ? g_set : !strcmp(k, "keep_songs") ? g_set : 0; }
int xrr_patch_all(const xrr_patch *p, int n) { (void)p; (void)n; return 0; }
static int g_stock_called[2], g_pulled;
static int s_unload(uint32_t m, int d);
static void s_mute(uint32_t p, int on, int kind) { (void)kind; D[U8(p, UIP_CHANNEL) - 1].muted = on; }
static int s_emloop(int d) { (void)d; return 0; }
int xrr_inline_hook(uint32_t t, uint32_t a, uint32_t b, void *fn, void **o) { (void)a; (void)b; (void)fn; *o = t == USM_UNLOAD ? (void *)s_unload : t == PLSK_MUTE ? (void *)s_mute : (void *)s_emloop; return 0; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; } int xrr_thread_io_low(void) { return 0; } void xrr_thread_background(const char *w) { (void)w; }

/* ------------------------------ hands ------------------------------ */
static int g_busy[2];                                                            /* one load or eject at a time for each deck, as the player does */
static struct kp_song *copy_of(const struct lis *s) { for (int i = 0; i < KP_SONGS; i++) if (s && kp_songs[i].stream == (uintptr_t)s) return &kp_songs[i]; return NULL; }
static void out(int d)                                                           /* the old reader goes, before the new file is opened */
{
    struct deck *k = &D[d]; struct lis *s = k->s; if (!s) { k->state = 6; return; }
    k->state = 7; st_yield(rnd(3000));
    k->ended = 0; k->stop = 1; int64_t t0 = vt; while (!k->ended) { st_yield(500); if (vt - t0 > 300000000) { fault(X_STUCK, "the page thread of deck %d does not end", d + 1); abort(); } }
    struct kp_song *c = copy_of(s); due_song(c, 0);
    h_d0(s); memset(k->page, 0xdd, sizeof k->page); memset(k->file, 0xdd, sizeof k->file); k->page_dead = 1;      /* the file reader goes after its stream */
    k->s = NULL; k->kept = k->whole = k->jumped = k->playing = k->loop = k->far = k->dead = k->mute = k->end = k->said = 0; k->silent = 0; k->state = 6;
}
static void eject(int d) { while (g_busy[d]) st_yield(1000); g_busy[d] = 1; note("deck %d: eject", d + 1); out(d); g_busy[d] = 0; }
static void load(int d, int port, int song, int play, int fast)
{
    struct deck *k = &D[d]; while (g_busy[d]) st_yield(1000);
    g_busy[d] = 1; n_loads++; out(d); k->state = 7; st_yield(rnd(3000));
    struct lis *s = lis_new(port, song);
    note("deck %d: load song %d (%ld bytes) from USB%d%s%s", d + 1, song, (long)SIZE[song], port + 1, s ? "" : ": no stick", play ? ", play" : "");
    if (!s) { k->state = 6; g_busy[d] = 0; return; }
    static const int BPS[] = { 40000, 40000, 100000, 176400 }, BPM[] = { 7000, 9000, 11500, 11999, 12000, 12800, 13400, 17400, 0 };
    k->id = g_stick[port].id; k->gen = g_stick[port].gen; k->port = port; k->song = song; k->len = SIZE[song]; k->bps = BPS[rnd(4)]; if ((double)k->len / k->bps * 44100 > 9e8) k->bps = 176400;      /* 2 GB are 3.4 hours of WAV; as an MP3 it would run past what in_frames can say, and the place would be the end */
    k->bpm = BPM[rnd(9)]; k->plo = k->phi = 0; k->play = k->dec = k->back = 0; k->cue = 0; k->last = vt; k->seek_at = vt; k->ended = 0; k->s = s; wire(d); { int z = 0; memcpy(k->page + 0x74c, &z, 4); } k->stop = 0; k->load++; k->ui_at = vt + 1 + rnd(400000);
    for (int c = 0; c < 8; c++) k->hot[c] = rnd(3) ? (w32)((double)k->len / k->bps * rnd(1000)) : RRP_NO_MS;
    st_yield(fast ? rnd(20000) : 60000 + rnd(200000));
    k->state = 18; k->playing = play; k->last = vt; g_busy[d] = 0;
}
static void jump(int d, int64_t to)
{
    struct deck *k = &D[d]; if (!k->s || k->state != 18 || to < 0 || to >= k->len) return;
    n_seeks++; k->seek_at = vt; k->end = 0; k->silent = 0; k->said = 0;
    k->far = 0;
    if (k->kept && k->loop) { k->jumped = 1; n_left_loop++; }                     /* the emergency loop comes once, as on a stock player */
    k->loop = 0;
    if ((double)to >= k->back && (double)to < k->dec) { k->play = (double)to; if ((k->kept || k->asked) && ahead_s(k) < 6) k->jumped = 1; return; }      /* the DJ goes close to the end of what is decoded */
    if (g_calm > 300000) note("deck %d: jumps to %ld", d + 1, (long)to);
    if (k->kept || k->asked) k->jumped = 1;                                      /* asked: the stick goes in this very moment */
    k->play = k->dec = k->back = (double)to;
}
/* USB STOP held, or the stick gone: the manager asks each deck with a song of that port */
static uint8_t g_mgr[2][0x440];
static int s_unload(uint32_t m, int d)                                           /* what stock does then */
{
    (void)m; struct deck *k = &D[d]; g_stock_called[d]++; n_stock++;
    if (!g_pulled) return 0;                                                     /* USB STOP: the deck is emptied, see below */
    int could = k->playing && stock_would_loop(k) && 4ll * beat(k) <= (int64_t)(ahead_s(k) * 44100), r = emergency(k, w_beats[0]);
    note("deck %d: stock emergency loop, %d beats, %.2f s ahead: %s", d + 1, w_beats[0], ahead_s(k), r ? "loops" : "no");
    if (could && !r) fault(X_REFUSED, "deck %d: %d beats of %d frames with %.2f s", d + 1, w_beats[0], beat(k), ahead_s(k));
    if (r && w_beats[0] < 4) fault(X_SHORTER, "deck %d: %d beats", d + 1, w_beats[0]);
    return 0;
}
static int64_t w_open_us;
static void ask(int port, int id, int pulled)
{
    for (int d = 0; d < 2; d++) {
        struct deck *k = &D[d]; while (g_busy[d]) st_yield(1000);                /* the player's own order: a load is through first */
        if (!k->s || k->port != port) continue;
        g_busy[d] = 1;                                                           /* a load that comes now waits for this answer */
        uint8_t *g = g_mgr[d]; memset(g, 0, sizeof g_mgr[d]); g[USM_STEP + d] = 1; *(uintptr_t *)(g + USM_KIND) = (uintptr_t)(2 + port); *(uintptr_t *)(g + USM_PLAYER + 8 * d) = (uintptr_t)k->ui;
        struct kp_song *c = copy_of(k->s); double got = reach(c, k->play); int was = k->kept, had = kept_now(c) && some_of(c);
#ifdef PIECEWISE
        *(uintptr_t *)(g + USM_STATE) = pulled ? USM_PULLED : 4;
#endif

        if (!was) { k->stock_loops = pulled && k->playing && stock_would_loop(k); k->stock_silent = vt + (pulled ? (int64_t)((ahead_s(k) - (at_end(k) ? 0 : NEAREST / 44100.0)) * 1e6) : 0); if (k->silent && k->silent < k->stock_silent) k->stock_silent = k->silent; }      /* it had stopped before anybody was asked */                 /* USB STOP empties a stock deck at once */
        int a = k->answered, b = g_stock_called[d]; g_pulled = pulled; double ahead = ahead_s(k), play = k->play; int64_t t0 = vt;
        k->asked = 1; h_unload((uint32_t)(uintptr_t)g, d); k->asked = 0;
        if (vt - t0 > 1000000) fault(X_STUCK, "the manager's question took %.1f s", (double)(vt - t0) / 1e6);
        if (g_stock_called[d] == b) {
            if (g[USM_STEP + d] != 2 || k->answered != a + 1) fault(X_TWICE, "deck %d: step %d, %d answers", d + 1, g[USM_STEP + d], k->answered - a);
            c = copy_of(k->s); k->kept = 1; k->whole = whole_now(c); if (!was) { n_kept++; if (!k->whole) n_kept_long++; k->left_alone = rnd(4) ? vt + 100000000 : 0; }      /* most are heard to their end */
            note("deck %d is kept (%s), %.2f s ahead, stream %s", d + 1, k->whole ? "whole" : "window", ahead, k->dead ? "dead" : "alive");
            if (k->muted) { n_unmuted++; }
        } else {
            if (!was) k->jumped = 0;
            if (k->answered != a) fault(X_TWICE, "deck %d: stock and ours", d + 1);
            if (was) fault(X_SILENT, "deck %d was kept and is not any more", d + 1);
            if (c && c->stream == (uintptr_t)k->s) due_song(c, 1);
            if (had) { n_copyloss++; if (got > play + 2 * k->bps && k->playing) { n_copyloss_past++; w_lost_s += (got - play) / k->bps - ahead; } }
            if (!pulled) { g_busy[d] = 0; if (k->playing && !k->muted) n_unmuted++; note("deck %d: USB STOP empties it", d + 1); g_busy[d] = 1; out(d); }
        }
        g_busy[d] = 0;
    }
    /* now the stick may be unmounted: is a file of ours open on it, or one of a deck that stays? */
    int64_t t0 = vt; int n, hung = 0; char who[200];
    do {
        n = 0; who[0] = 0; hung |= vt < g_stick[port].hung;                      /* a stick that hangs: stock waits for its own read then */
        for (int i = 3; i < 48; i++) if (g_h[i].used && g_h[i].id == id) { int kept = 0; for (int d = 0; d < 2; d++) kept |= D[d].s && D[d].kept && L_FILE(D[d].s) == &g_h[i]; if (g_h[i].ours || kept) { n++; snprintf(who + strlen(who), sizeof who - strlen(who), " %s song %d", g_h[i].ours ? "ours" : "a kept deck's", g_h[i].song); } }
        if (n) st_yield(1000);
    } while (n && vt - t0 < 40000000);
    if (hung) return;
    if (vt - t0 > w_open_us) w_open_us = vt - t0;
    if (vt - t0 > 10000000) n_early++;
    if (n) fault(X_OPEN, "%d files:%s", n, who);
}
static void put(int port, int id)                                                /* a stick goes in: one we know, or another one */
{
    static const int US[] = { 3000, 3000, 8000, 8000, 30000, 110000 }; struct stick *s = &g_stick[port];
    if (s->us > 40000 || vt < s->hung) g_bad_until = s->hung > vt + 2000000 ? s->hung : vt + 2000000;
    s->id = id ? id : ++g_ids; s->gen = ++g_gen; s->us = US[rnd(6)]; s->err = rnd(6) || getenv("NOERR") ? 0 : 20 + (int)rnd(200); s->hang = rnd(8) ? 0 : 30; s->busy = s->hung = 0; s->here = 1;
    note("USB%d: stick %d is in (%d us, errors %d, hangs %d)", port + 1, s->id, s->us, s->err, s->hang);
}
static void *stick_hand(void *none)
{
    (void)none;
    for (;;) {
        int port = (int)rnd(2); struct stick *s = &g_stick[port]; g_next = vt + (rnd(4) ? rnd(g_calm) : rnd(80000)); while (vt < g_next) { if (g_job) { if (vt < g_job_at) st_yield(g_job_at - vt); else { g_job(); g_job = NULL; } } else st_yield(g_next - vt < 50000 ? g_next - vt : 50000); }
        if (!s->here) { n_back++; put(port, rnd(2) ? s->id : 0); continue; }
        switch (rnd(10)) {
        case 0: case 1: case 2: {                                                /* pulled */
            n_pulls++; note("USB%d: PULLED", port + 1); s->here = 0; int id = s->id; st_yield(rnd(3) ? 50000 + rnd(700000) : rnd(3000000)); ask(port, id, 1); break; }
        case 3: case 4: {                                                        /* USB STOP: pressed, held, unmounted; or let go too soon */
            n_stops++; note("USB%d: STOP pressed", port + 1); int hold = rnd(5) != 0, id = s->id;
            for (int d = 0; d < 2; d++) h_mute((uint32_t)(uintptr_t)D[d].ui, 1, 2 + port);
            st_yield(hold ? 700000 + rnd(500000) : rnd(600000));
            if (hold) { note("USB%d: STOP", port + 1); ask(port, id, 0); s->here = 0; st_yield(rnd(400000)); }
            for (int d = 0; d < 2; d++) h_mute((uint32_t)(uintptr_t)D[d].ui, 0, 2 + port);
            break; }
        case 5: g_set = 0; st_yield(rnd(3) ? rnd(700000) : rnd(12000000)); g_set = 1; n_sets++; break;
        case 6: if (!rnd(3)) { g_all = 0; st_yield(rnd(3000000)); g_all = 1; n_sets++; } break;
        case 7: { static const int M[] = { 130, 90, 83, 82, 81, 60, 49, 30, -1 }; g_memory = rnd(3) ? 245 : M[rnd(9)]; note("memory: %d MB", g_memory); break; }
        case 8: g_deck3 = (int)rnd(3); break;
        default: break;
        }
    }
    return NULL;
}
static void *poll_thread(void *none) { int was = 1; (void)none; for (;;) { int on = g_set && (g_all || IN_STOCK); if (was && !on) for (int i = 0; i < KP_SONGS; i++) if (kp_songs[i].stream && !kp_songs[i].gone) due_song(&kp_songs[i], 2); if (was != on) note("keep_songs: %s", on ? "on" : "off"); was = on; keep_poll(); st_yield(250000); } return NULL; }
static int empty(char *why, size_t n)
{
    int maps = 0, files = 0, used = 0;
#ifdef PIECEWISE
    for (int i = 0; i < 4096; i++) maps += g_place[i].live;
#endif
    for (int i = 0; i < g_nmap; i++) maps += g_map[i].live && g_map[i].n != g_store_size; for (int i = 3; i < 48; i++) files += g_h[i].used; for (int i = 0; i < KP_SONGS; i++) used += kp_songs[i].used;
    snprintf(why, n, "%d copies, %d files, %d places", maps, files, used); return !maps && !files && !used;
}
static void round_of_a_set(void)
{
    int ops = 25 + (int)rnd(90), hasty = !rnd(6), frantic = !hasty && !rnd(5); g_prob = hasty && rnd(2) ? 5 : rnd(3) ? 80 : rnd(2) ? 12 : 1000; g_calm = frantic ? 300000 : rnd(3) ? 25000000 : 3000000; g_drag = frantic ? 2 : 12; if (frantic) ops *= 6;
    for (int i = 0; i < ops; i++) {
        int d = (int)rnd(2); struct deck *k = &D[d]; w32 r = rnd(20);
        if (k->kept && vt < k->left_alone) goto rest;
        if (frantic && i % 60 == 0) { for (int e = 0; e < 2; e++) if (!g_stick[e].here) put(e, 0); g_memory = 245; g_next = vt + 15000000; for (int e = 0; e < 2; e++) load(e, (int)rnd(2), GOOD + (int)rnd(SONGS - GOOD - 3), 1, 0); int64_t w = 4000000 + rnd(8000000); g_next = vt + w; st_yield(w); continue; }      /* time to copy them first */
        if (frantic && r < 19 && k->s) { jump(d, (int64_t)(rnd(1000000) / 1e6 * (double)k->len)); st_yield(rnd(60000)); continue; }      /* all over the song, while everything else happens too */
        if (hasty && r < 14) { load(d, (int)rnd(2), (int)rnd(SONGS), rnd(4) != 0, 1); st_yield(rnd(3) ? rnd(120000) : rnd(400000)); continue; }
        if (r < 6 || !k->s) { int port = (int)rnd(2), song = (int)rnd(SONGS); if (!rnd(6) && D[!d].s) { port = D[!d].port; song = D[!d].song; } if (k->kept && rnd(3)) goto rest; load(d, port, song, rnd(4) != 0, !rnd(4)); }
        else if (r == 6) eject(d);
        else if (r == 7) { k->playing = !k->playing && k->s && k->state == 18; note("deck %d: %s", d + 1, k->playing ? "play" : "pause"); }
        else if (r < 11) jump(d, (int64_t)(rnd(1000000) / 1e6 * (double)k->len));
        else if (r < 14) { if (!k->cue) k->cue = (int64_t)k->play; jump(d, k->cue); }
        else if (r < 16) jump(d, (int64_t)(k->play - k->bps * rnd(8)));          /* a loop, a beat jump, a scratch back */
rest:
        st_yield(rnd(3) ? rnd(700000) : rnd(12000000));
    }
}
/* The same few seconds again and again: a copy is there, the deck reads all over the song, and just then one thing happens */
static void job_off(void) { g_set = 0; st_yield(rnd(3) ? 400000 : rnd(300000)); g_set = 1; }
static void job_low(void) { g_memory = 40; st_yield(1500000); g_memory = 245; }
static void job_pull(void) { int port = (int)rnd(2), id = g_stick[port].id; g_stick[port].here = 0; st_yield(rnd(300000)); ask(port, id, 1); }
static void job_back(void) { int port = (int)rnd(2), id = g_stick[port].id; g_stick[port].here = 0; st_yield(rnd(300000)); ask(port, id, 1); st_yield(rnd(4000000)); put(port, rnd(4) ? id : 0); g_stick[port].us = 3000; g_stick[port].err = g_stick[port].hang = 0; }
static void job_load(void) { load(0, (int)rnd(2), GOOD + (int)rnd(SONGS - GOOD - 3), 1, 1); load(0, 1, GOOD + (int)rnd(SONGS - GOOD - 3), 1, 1); }
static void job_none(void) { }
static void good_sticks(void) { for (int e = 0; e < 2; e++) { put(e, 0); g_stick[e].us = 3000; g_stick[e].err = g_stick[e].hang = 0; } g_memory = 245; g_deck3 = 0; g_set = g_all = 1; g_next = vt + 60000000; }
static void one_thing(int kind)
{
    static void (*const JOB[])(void) = { job_off, job_low, job_pull, job_load, job_none, job_back };
    good_sticks(); g_prob = rnd(2) ? 80 : 12; g_drag = 2;
    for (int d = 0; d < 2; d++) load(d, d, GOOD + (int)rnd(SONGS - GOOD - 3), 1, 1);
    for (int i = 0; i < 100 && !(xrr_keep_state(0) >= KEEP_ALL && xrr_keep_state(1) >= KEEP_ALL); i++) st_yield(100000);
    g_job = JOB[kind]; g_job_at = vt + rnd(200000);
    for (int64_t t = vt; vt - t < 700000; ) { int d = (int)rnd(2); st_yield(rnd(20000)); jump(d, (int64_t)(rnd(1000000) / 1e6 * (double)D[d].len)); }
    while (g_job) st_yield(20000);
    if (kind == 5) { for (int d = 0; d < 2; d++) if (D[d].s && D[d].state == 18) D[d].playing = 1; g_next = vt + 400000000; st_yield(60000000 + rnd(240000000)); }      /* and now the song goes on, in peace */
}
/* A place in kp_songs is given to the other deck while the page thread of the first is still in a long read with it */
static void place_again(void)
{
    good_sticks(); g_prob = 80; g_drag = 2; g_memory = 60;
    load(1, 1, GOOD + 4, 1, 1); st_yield(400000); load(0, 0, GOOD + 4, 1, 1); st_yield(400000);      /* no memory: deck 2 has place 0, deck 1 has place 1 */
    g_memory = 245; g_stick[0].us = 60000;
    int64_t t = vt; while (vt - t < 9300000) { st_yield(100000); jump(1, (int64_t)(rnd(1000000) / 1e6 * (double)D[1].len)); }
    g_stick[1].us = 6000000 + (int)rnd(9000000); jump(1, D[1].len * 3 / 4); jump(1, 0);              /* deck 2 is in there now, for a second or two */
    int64_t back = g_stick[1].busy; g_job = job_off; g_job_at = (back > vt ? back : vt) - 330000 + rnd(330000);
    for (t = vt; vt < g_job_at + 500000 || vt - t < 1000000; ) { st_yield(rnd(15000)); if (D[0].plo * PAGE < D[0].len / 2) jump(0, (int64_t)(rnd(300000) / 1e6 * (double)D[0].len)); }
    while (g_job) st_yield(20000);
}
int main(void)
{
    const char *e; long rounds = (e = getenv("ROUNDS")) ? atol(e) : 1000000, secs = (e = getenv("SECONDS")) ? atol(e) : 50, t0 = real_ms(); int64_t v0 = vt;
    g_seed = (e = getenv("SEED")) ? atol(e) : 1; g_trace = getenv("TRACE") != NULL; g_fast = getenv("ST_FAST") != NULL; g_rng = mix((uint64_t)g_seed + 77);
    setvbuf(stdout, NULL, _IOLBF, 0); const char *only = getenv("ONLY");        /* place, one or set: only this part */
#ifdef READER_TOLD
    kp_hears = kf_hears;
#endif
    w_pe = (uintptr_t)w_engine; w_engine[PE_PLAYERS / 8] = (uintptr_t)w_players;
    fib[F_HAND].on = 1; put(0, 0); put(1, 0); for (int d = 0; d < 2; d++) { wire(d); D[d].state = 6; D[d].stop = 1; }
    st_start(F_PAGE1, page_thread, (void *)0); st_start(F_PAGE2, page_thread, (void *)1); st_start(F_POLL, poll_thread, NULL); st_start(F_STICK, stick_hand, NULL);
    for (g_round = 0; g_round < rounds && !(secs && real_ms() - t0 > secs * 1000); g_round++) {
        if (only && !strcmp(only, "place")) place_again(); else if (only && !strcmp(only, "one")) one_thing((int)rnd(6));
        else if (!only && g_round % 4 == 3) for (int i = 0; i < 12; i++) { if (i % 3) one_thing((int)rnd(6)); else place_again(); } else round_of_a_set();
        eject(0); eject(1); char why[80]; int64_t t = vt; while (!empty(why, sizeof why) && vt - t < 120000000) st_yield(20000);      /* a read may hang for 30 s */
        if (!empty(why, sizeof why)) { fault(X_LEFT, "%s, two minutes after both decks were emptied", why); break; }
    }
    printf("%ld rounds in %.1f s: %.1f hours of sets; %ld loads, %ld jumps, %ld pulls, %ld USB STOP, %ld sticks in, %ld times off and on; %ld pages, %ld MB compared; %ld changes of thread\n",
           g_round, (double)(real_ms() - t0) / 1000, (double)(vt - v0) / 3.6e9, n_loads, n_seeks, n_pulls, n_stops, n_back, n_sets, n_reads, n_bytes >> 20, n_switches);
    printf("long loops set %ld times, %ld times back to their beginning; loops of ours left for the rest of the song: %ld; a stick was in again with the same song %ld times, with another one of that name %ld times\n", n_far, n_round, n_exit, n_again, n_other);
    printf("stick gone: %ld decks kept (%ld with a part), %ld the stock way; %ld emergency loops; %ld copies on their way thrown away, %ld of them reached past the place it played (%.0f s of sound more than decoded, on average)\n",
           n_kept, n_kept_long, n_stock, n_looped, n_copyloss, n_copyloss_past, n_copyloss_past ? w_lost_s / (double)n_copyloss_past : 0);
    printf("a deck kept with a part, DJ jumps out of it: silent %ld times; kept, stock would not have looped either, silent later: %ld; muted or not muted the wrong way at USB STOP: %ld; page threads brought back: %ld\n", n_jump_dry, n_dead_kept, n_unmuted, n_revived);
    for (int w = 0; w < 4; w++) if (c_free[w]) printf("memory given back after %-30s %6ld times, on average %6.0f ms, longest %7.0f ms; with good sticks only %6.0f and %7.0f ms\n", WHY[w], c_free[w], t_free_us[w] / (double)c_free[w] / 1000, (double)w_free_us[w] / 1000, c_free[w + 4] ? t_free_us[w + 4] / (double)c_free[w + 4] / 1000 : 0, (double)w_free_us[w + 4] / 1000);
    printf("%ld copies begun, most held at once %.1f MB; our files on a stick that goes: open for at most %.0f ms (%ld times over 10 s); longest wait of a player thread for our lock %.1f ms\n", n_maps, (double)w_held / 1048576, (double)w_open_us / 1000, n_early, (double)w_lock_us / 1000);
    for (int x = 0; x < X_N; x++) { char b[120]; snprintf(b, sizeof b, "never: %s (%ld)", X[x].name, x_n[x]); CHECK(!x_n[x], b); }
    CHECK(!g_round || (n_maps && n_kept && n_again), "songs were copied, decks were kept, sticks came back: the test has seen something");
    RESULT();
}
