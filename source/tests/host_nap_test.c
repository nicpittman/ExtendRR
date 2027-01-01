/* host_nap_test.c -- the wait that another thread can end (src/platform/nap.h): no wake-up is lost, and it really sleeps.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rounds do what menu.c does: the sleeper reads the number, looks whether there is work, sleeps; the other one puts work
 * there and ends the sleep, at any point of that. A lost wake-up would show as a whole NAP_MS with work lying there.
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../src/platform/nap.h"

enum { ROUNDS = 4000, NAP_MS = 400 };
static int checks, bad;
#define CHECK(c, what) do { checks++; int ok_ = (c); if (!ok_) bad++; printf("%s %s\n", ok_ ? "PASS" : "FAIL", what); } while (0)
static long us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long)(t.tv_sec % 100000) * 1000000L + t.tv_nsec / 1000; }

static rrp_nap_t g_nap;
static int g_work, g_done;                       /* rounds put there; rounds seen */
static void spin(long n) { for (volatile long i = 0; i < n; i++) { } }

static void *key_thread(void *arg)
{
    unsigned r = 7; (void)arg;
    for (int i = 1; i <= ROUNDS; i++) {
        while (__atomic_load_n(&g_done, __ATOMIC_ACQUIRE) != i - 1) sched_yield();
        r = r * 1103515245u + 12345u; spin((long)(r >> 16) % 3000);
        __atomic_store_n(&g_work, i, __ATOMIC_RELEASE);
        rrp_nap_end(&g_nap);
    }
    return NULL;
}
static void *one_end(void *arg) { (void)arg; usleep(60 * 1000); rrp_nap_end(&g_nap); return NULL; }

int main(void)
{
    pthread_t th; long t;
#ifndef SYS_futex
    unsigned s0 = rrp_nap_seen(&g_nap); CHECK(rrp_nap(&g_nap, s0, 50) == 0, "NP0 no futex here: it says so at once, and the thread sleeps as before");
    printf("RESULT %s (%d checks, %d failures)\n", bad ? "FAIL" : "ALL_PASS", checks, bad); return bad != 0;
#endif
    unsigned seen = rrp_nap_seen(&g_nap); t = us();
    int slept = rrp_nap(&g_nap, seen, 50); t = us() - t;
    CHECK(slept == 1 && t >= 49000, "NP1 nobody comes: it sleeps the whole time");
    seen = rrp_nap_seen(&g_nap); rrp_nap_end(&g_nap); t = us();
    slept = rrp_nap(&g_nap, seen, NAP_MS); t = us() - t;
    CHECK(slept == 1 && t < NAP_MS * 500, "NP2 something came between looking and sleeping: no sleep");
    seen = rrp_nap_seen(&g_nap); pthread_create(&th, NULL, one_end, NULL); t = us();
    slept = rrp_nap(&g_nap, seen, 2000); t = us() - t; pthread_join(th, NULL);
    CHECK(slept == 1 && t >= 30000 && t < 1000000, "NP3 ended from another thread, long before its time");
    for (int i = 0; i < 1000; i++) rrp_nap_end(&g_nap);
    seen = rrp_nap_seen(&g_nap); t = us(); rrp_nap(&g_nap, seen, 50); t = us() - t;
    CHECK(t >= 49000, "NP4 a thousand keys while it was awake: the next sleep is a whole one");

    int late = 0, naps = 0; pthread_create(&th, NULL, key_thread, NULL);
    for (int got = 0; got < ROUNDS; ) {
        seen = rrp_nap_seen(&g_nap);
        int w = __atomic_load_n(&g_work, __ATOMIC_ACQUIRE);
        if (w != got) { got = w; __atomic_store_n(&g_done, got, __ATOMIC_RELEASE); continue; }
        t = us(); rrp_nap(&g_nap, seen, NAP_MS); naps++;
        if (us() - t >= NAP_MS * 1000L && __atomic_load_n(&g_work, __ATOMIC_ACQUIRE) != got) late++;
    }
    pthread_join(th, NULL);
    printf("     %d keys, %d sleeps, %d slept through one\n", ROUNDS, naps, late);
    CHECK(!late && naps > 100, "NP5 4000 keys at any moment of it: none is slept through");
    printf("RESULT %s (%d checks, %d failures)\n", bad ? "FAIL" : "ALL_PASS", checks, bad);
    return bad != 0;
}
