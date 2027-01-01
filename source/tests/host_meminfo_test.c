/* host_meminfo_test.c -- the memory that is left (src/platform/meminfo.h), with the figures of a real player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include "../src/platform/meminfo.h"

static int fails, checks;
#define CHECK(x, ...) do { int ok_ = (x); checks++; if (!ok_) fails++; printf("%s ", ok_ ? "PASS" : "FAIL"); printf(__VA_ARGS__); putchar('\n'); } while (0)

int main(void)
{
    /* the first log of a player with v1.2.0: free 6, cache 110, buffers 130 MB, and 1 MB of the cache is /dev/shm */
    static const char PLAYER[] = "MemTotal:         506128 kB\nMemFree:            6144 kB\nBuffers:          133120 kB\nCached:           112640 kB\n"
                                 "SwapCached:            0 kB\nActive:           301000 kB\nInactive:         120000 kB\nMapped:            40000 kB\nShmem:              1024 kB\n";
    unsigned long fr = 0, left = rrp_mem_left_mb(PLAYER, &fr);
    CHECK(left == 245 && fr == 6, "free 6, cache 110, buffers 130 MB, 1 MB of it /dev/shm: %lu MB left (%lu MB free, for the log)", left, fr);
    CHECK(rrp_mem_left_mb("MemFree: 6144 kB\nSwapCached: 9999 kB\nCached: 112640 kB\n", NULL) == 116, "no Buffers line: free and cache; SwapCached is not Cached");
    CHECK(rrp_mem_left_mb("MemFree: 6144 kB\nBuffers: 0 kB\nCached: 1024 kB\nShmem: 4096 kB\n", NULL) == 6, "more /dev/shm than cache: never less than what is free");
    CHECK(rrp_mem_left_mb("", &fr) == 0 && fr == 0, "nothing to read: 0");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
