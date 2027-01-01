/* host_power_test.c -- ExtendRR: which threads count as left over time (src/core/xrr_cpu.c, src/mods/decks/xd_power.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Over an evening more threads get idle time only than there are places for them, one after the other. A new one takes the place of one that
 * has ended, and the end of one is not taken off what the others used. Real threads and the kernel's own numbers, so on Linux only.
 */
#ifndef __linux__
#include <stdio.h>
int main(void) { printf("RESULT ALL_PASS (0 checks: threads as Linux has them)\n"); return 0; }
#else
#include "host.h"
#undef uint32_t
#undef syscall                                     /* the real ones here: the threads and what they are given are what it is about */
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
int xrr_cfg_on(const char *k, int d) { (void)k; return d; }
#define slurp cpu_slurp
#include "../src/core/xrr_cpu.c"
#undef slurp
#include "../src/mods/decks/xd_power.c"

static volatile int g_go; static long g_tid;
static void *shortly(void *none) { (void)none; xrr_thread_background("T"); return NULL; }
static void *stays(void *none) { (void)none; xrr_thread_background("T"); xrr_thread_background("T"); __atomic_store_n(&g_tid, (long)syscall(SYS_gettid), __ATOMIC_SEQ_CST); while (!g_go) usleep(1000); return NULL; }
static int places_of(long tid) { int n = 0; for (int i = 0; i < NBACK; i++) n += xrr_thread_background_nth(i) == tid; return n; }
int main(void)
{
    pthread_t t, last;
    for (int i = 0; i < 40; i++) { pthread_create(&t, NULL, shortly, NULL); pthread_join(t, NULL); usleep(2000); }
    pthread_create(&last, NULL, stays, NULL); while (!__atomic_load_n(&g_tid, __ATOMIC_SEQ_CST)) usleep(1000);
    CHECK(places_of(g_tid) == 1, "P1 40 threads came and went: the 41st is counted, and once");
    struct seen s; look(&s); int there = 0; for (int i = 0; i < BACKS; i++) there += s.tid[i] == g_tid; CHECK(there == 1, "P2 and Deck 3 looks at it");
    g_go = 1; pthread_join(last, NULL);

    struct seen a = { .tid = { 11, 12, 13 }, .back = { 500, 900, 70 } }, b = { .tid = { 11, 12, 13 }, .back = { 530, 0, 90 } };
    CHECK(back_since(&b, &a) == 50, "P3 the second one has ended: what the two others used is counted all the same");
    b.tid[1] = 14; b.back[1] = 4000; CHECK(back_since(&b, &a) == 50, "P4 a new one in its place: from the next look on");
    a = b; b.back[1] += 25; CHECK(back_since(&b, &a) == 25, "P5 and then it is");
    RESULT();
}
#endif
