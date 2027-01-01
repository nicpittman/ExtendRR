/* host_sound_test.c -- ExtendRR: host test of the sound guard (src/mods/sound/sound.c): an output that stands is started again.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The kernel's side is a small model of it: a write of a dead output waits until its time is over (-5) or until somebody stops the
 * output (-77); after that only a prepare brings it back. Two threads as on the player: the sound thread, and the guard's.
 */
#include "host.h"
#define SOUND_TEST
#define STATIC static
enum { RUN, DEAD, SETUP };
static _Atomic int k_state, k_drops, k_prepares, k_writes, k_heals = 1, k_eio_ms = 400, k_busy, k_fd_link = 1;
static pthread_mutex_t k_mx = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t k_cv = PTHREAD_COND_INITIALIZER;
static long ms(void) { return xrr_now_ms(); }
static long k_link(const char *p, char *to, size_t n)
{
    int fd = atoi(p + 14); const char *t = fd == 9 ? "/dev/snd/pcmC0D0p" : fd == 12 ? "/dev/snd/pcmC0D0c" : fd == 11 ? "/dev/snd/midiC0D0" : fd == 10 ? "/media/usb1/a song.mp3" : NULL;
    if (!t || !k_fd_link) return -1;
    size_t l = strlen(t); memcpy(to, t, l < n ? l : n); return (long)l;
}
static int k_wrong;
/* The ring of the second half (loop): two blocks, inputs and outputs linked. A period is P_MS. The chip plays block `hw` of it while the loop makes the next.
 * A write starts the devices if they are prepared, and so does a read; a block that is written to where the chip plays already is torn (r_torn) */
#define P_MS 12
static _Atomic int r_on, r_state = SETUP, r_torn, r_starts, r_stuck; static long r_t0, r_in, r_out[2];     /* r_state: SETUP, RUN, DEAD, or 3 = prepared */
static long r_hw(void) { return r_state == RUN ? (ms() - r_t0) / P_MS : 0; }
static void r_go(void) { if (r_state == 3) { r_state = RUN; r_t0 = ms(); r_starts++; } }
static int r_prep(void) { pthread_mutex_lock(&k_mx); int rc = r_state == RUN ? -16 : 0; if (!rc) { r_state = 3; r_in = r_out[0] = r_out[1] = 0; } pthread_cond_broadcast(&k_cv); pthread_mutex_unlock(&k_mx); return rc; }
static int r_wait(void)                                  /* a dead one: 10 s, then -5; a stopped one: -77 */
{
    struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_sec += 10; int rc = 0;
    while (r_state == DEAD && !rc) rc = pthread_cond_timedwait(&k_cv, &k_mx, &t);
    return r_state == DEAD ? -5 : r_state == SETUP ? -77 : 0;
}
static int r_read(void)
{
    pthread_mutex_lock(&k_mx); r_go(); if (r_state == DEAD) r_stuck = 1; int rc = r_state == RUN ? 0 : r_wait(); pthread_mutex_unlock(&k_mx);
    while (!rc && r_hw() <= r_in) { usleep(300); if (r_state != RUN) return -77; }
    if (!rc) r_in++;
    return rc;
}
static long r_write(int which, long n)
{
    pthread_mutex_lock(&k_mx); int rc = r_state == RUN || r_state == 3 ? 0 : r_wait();
    if (!rc) { if (r_state == RUN && ((r_hw() ^ r_out[which]) & 1) == 0) r_torn++; r_out[which]++; r_go(); }
    pthread_mutex_unlock(&k_mx); return rc ? rc : n;
}
static int k_drop(int fd)
{
    if (r_on) { pthread_mutex_lock(&k_mx); r_state = SETUP; pthread_cond_broadcast(&k_cv); pthread_mutex_unlock(&k_mx); return 0; }
    pthread_mutex_lock(&k_mx); if (fd != 9 && fd != 12) k_wrong++; k_drops++; k_state = SETUP; pthread_cond_broadcast(&k_cv); pthread_mutex_unlock(&k_mx); return 0;
}
static long k_writei(void *p, const void *b, unsigned long n)
{
    (void)b; long r = (long)n;
    if (r_on) return r_write(p == (void *)2, r);
    pthread_mutex_lock(&k_mx); k_writes++;
    if (k_state == DEAD) {
        struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_nsec += k_eio_ms % 1000 * 1000000L; t.tv_sec += k_eio_ms / 1000 + t.tv_nsec / 1000000000L; t.tv_nsec %= 1000000000L;
        while (k_state == DEAD && !pthread_cond_timedwait(&k_cv, &k_mx, &t)) { }
        r = k_state == DEAD ? -5 : -77;
    } else if (k_state == SETUP) r = -77;
    pthread_mutex_unlock(&k_mx);
    if (r > 0) usleep(1000);
    return r;
}
static int k_prepare(void *p)
{
    (void)p; if (r_on) return r_prep();
    pthread_mutex_lock(&k_mx); int rc = k_state == SETUP ? 0 : -16;      /* a running one cannot be prepared: EBUSY */
    k_prepares++; if (!rc) k_state = k_heals ? RUN : DEAD; if (!k_heals && !rc && k_busy) k_busy--; pthread_mutex_unlock(&k_mx); return rc;
}
#define PCM_DROP(fd) k_drop(fd)
#define PCM_PREPARE(fd) ((void)(fd), r_on ? r_prep() : k_prepare(NULL))
#define LINK_OF(p, to, n) k_link(p, to, n)
#define WRITEI(p, b, n) k_writei(p, b, n)
#define PREPARE(p) k_prepare(p)
#define SELF() 77
static int k_told; void xrr_stands_at(const char *tag, int tid, const char *story) { if (tid == 77) __atomic_fetch_add(&k_told, 1, __ATOMIC_SEQ_CST); xrr_log("%s thread %d %s", tag, tid, story); }
#include "../src/mods/sound/sound.c"
static int t_end;
static void *guard(void *n) { (void)n; while (!GET(t_end)) { usleep(LOOK_MS * 1000); look((uint32_t)ms()); } return NULL; }
static long put(void) { char b[8]; return xrr_sound_write((void *)1, b, 64); }
/* The player's loop, once: read, read, make the block, write, write; prof.c asks for the skip. An error of a read or a write: from the top, without a prepare */
static int loop(int die_at)                              /* die_at: 1 before the reads, 2 before the first write, 3 before the second, 4 while the block is made */
{
    char b[8];
    if (die_at == 1) { pthread_mutex_lock(&k_mx); r_state = DEAD; pthread_mutex_unlock(&k_mx); }
    if (r_read()) return -1;
    usleep(P_MS * 1000 / 3);
    if (die_at == 2 || die_at == 4) { pthread_mutex_lock(&k_mx); r_state = DEAD; pthread_mutex_unlock(&k_mx); }
    if (die_at == 4) usleep(90 * 1000);                  /* the block itself took so long: the thread stands in neither a read nor a write */
    xrr_sound_skip(); if (xrr_sound_write((void *)1, b, 64) != 64) return -1;
    if (die_at == 3) { pthread_mutex_lock(&k_mx); r_state = DEAD; pthread_mutex_unlock(&k_mx); }
    if (!xrr_sound_skip() && xrr_sound_write((void *)2, b, 64) != 64) return -1;
    return 0;
}
/* A busy computer gives a thread no turn for some blocks, and that looks like a torn one: each part may be tried TRIES times. A real fault is there every time */
#define TRIES 4
/* It dies there: how long until the loop has gone round 20 times again; torn: blocks of the last 20 */
static long dies(int where, int *torn)
{
    long at = ms(); while (ms() - at < WELL_MS + 300) loop(0);          /* well for so long: the next hole is a first one */
    at = ms(); loop(where);
    for (int good = 0; good < 20 && ms() - at < 8000; ) good = loop(0) ? 0 : good + 1;
    r_torn = 0; for (int i = 0; i < 20; i++) loop(0);
    *torn = r_torn; return ms() - at - 40 * P_MS;
}
static long dies_well(int where, int *torn) { long away = 0; for (int i = 0; i < TRIES; i++) if ((away = dies(where, torn)) < 200 && *torn <= 1) break; return away; }
static void die(void) { pthread_mutex_lock(&k_mx); k_state = DEAD; pthread_mutex_unlock(&k_mx); }
int main(void)
{
    pthread_t t; long r = 0, at;
    SET(g_on, 1); pthread_create(&t, NULL, guard, NULL);
    for (int i = 0; i < 300; i++) if ((r = put()) != 64) break;
    CHECK(r == 64 && !k_drops && !k_prepares && !log_has("SOUND"), "S1 a sound that runs: every block goes through as it is, nothing is stopped");
    die(); at = ms(); r = put(); at = ms() - at;
    CHECK(r == 64 && at >= STALL_MS && at < 140, "S2 the output stands: it plays on after less than 140 ms, and the player hears of no error");
    printf("     the hole was %ld ms\n", at);
    CHECK(k_drops == 2 && !k_wrong && k_prepares == 1, "S3 only the sound devices were stopped, both of them, and prepared once");
    for (int i = 0; i < 60; i++) if ((r = put()) != 64) break;
    CHECK(r == 64 && log_has("SOUND_STOOD") && log_has("SOUND_BACK") && xrr_sound_stops(NULL, NULL) == 1, "S4 then all is as before, and the log has both lines");
    k_heals = 0; die(); int d0 = k_drops; at = ms();
    while (ms() - at < 1200) put();
    int tries = (k_drops - d0) / 2;
    CHECK(tries >= 3 && tries <= 7, "S5 it does not come back: tried again and again, each time after a longer wait"); printf("     %d tries in 1.2 s\n", tries);
    k_heals = 1; at = ms(); while ((r = put()) != 64 && ms() - at < 5000) { }
    for (int i = 0; i < 40; i++) r = put();
    CHECK(r == 64, "S6 and when it can, it plays again");
    k_fd_link = 0; k_eio_ms = 120; die(); r = put(); k_fd_link = 1;
    CHECK(r == -5 || r == 64, "S7 no device to be found: the player gets its own error, and nothing hangs");
    r = put(); for (int i = 0; i < 20; i++) r = put();
    CHECK(r == 64, "S8 the next one brings it back");
    int d2 = k_drops; for (int i = 0; i < 400; i++) { if (i == 200) { later(0x80000000l - 200); } r = put(); if (r != 64) break; }
    CHECK(r == 64 && k_drops == d2, "S10 the clock jumps by weeks while the sound runs: nothing is stopped");
    CHECK(!__atomic_load_n(&k_told, __ATOMIC_SEQ_CST) && !log_has("SOUND_SILENT"), "S11 so far the thread always came back with a next block: not a word of silence");
    d2 = k_drops; usleep(2600 * 1000); int once = __atomic_load_n(&k_told, __ATOMIC_SEQ_CST); r = put(); usleep(60 * 1000);
    CHECK(once == 1 && r == 64 && k_drops > d2 && k_drops - d2 <= 14 && log_has("writes again after"), "S12 no new block for 2.6 s and no write under way: the devices are started again, each time after a longer wait; the log says once where the thread stands, and when it goes on");
    r_on = 1;
    for (int n = 0; n < TRIES; n++) { k_drop(0); r_prep(); r_torn = r_starts = 0; for (int i = 0; i < 40; i++) loop(0); if (r_torn <= 1 && r_starts == 1) break; }
    CHECK(r_torn <= 1 && r_starts == 1, "S13 the player's loop as it is: its first read starts the devices, and each block is there before the chip comes to it"); printf("     %d of 80 torn\n", r_torn);
    int torn; long away;
    unsigned told_was = xrr_sound_stops(NULL, NULL); away = dies_well(1, &torn);
    CHECK(r_stuck && away < 200 && xrr_sound_stops(NULL, NULL) > told_was, "S14 a read of the inputs stands, no write is under way: the devices are started again, too"); printf("     %ld ms\n", away);
    CHECK(torn <= 1, "S15 and no block after it is torn"); printf("     %d of 40 torn\n", torn);
    away = dies_well(2, &torn);
    CHECK(away < 200 && torn <= 1, "S16 the first write stood: the same, no block after it is torn"); printf("     %ld ms, %d of 40 torn\n", away, torn);
    away = dies_well(3, &torn);
    CHECK(away < 200 && torn <= 1, "S17 the second write stood: the same"); printf("     %ld ms, %d of 40 torn\n", away, torn);
    away = dies_well(4, &torn);
    CHECK(away < 300 && torn <= 1, "S18 the block took 90 ms to make, and the devices were made ready meanwhile: no block after it is torn"); printf("     %ld ms, %d of 40 torn\n", away, torn);
    r_on = 0; k_state = RUN;
    /* sound_guard = off while the sound runs on, then on again: nothing stood, so nothing may be stopped */
    SET(g_on, 0); for (int i = 0; i < 100; i++) put();
    unsigned stood_was = xrr_sound_stops(NULL, NULL); long quiet = xrr_now_ms();
    SET(g_on, 1); look((uint32_t)quiet);
    CHECK(xrr_sound_stops(NULL, NULL) == stood_was, "S19 switched on again before its first block: a sound that runs is not stopped");
    SET(g_on, 0); die(); int d1 = k_drops; r = put();
    CHECK(r == -5 && k_drops == d1, "S9 sound_guard = off: as the player does it");
    SET(t_end, 1); pthread_join(t, NULL);
    RESULT();
}
