/* host_own_test.c -- ExtendRR: how much memory is ours for sure (src/mods/lookinside/li_own.c), held against what this test really used.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define _GNU_SOURCE
#include "../src/mods/lookinside/li_size.h"
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <time.h>
#include <unistd.h>

static int checks, fails;
#define CHECK(c, what) do { int ok_ = (c); checks++; if (!ok_) { fails++; printf("FAIL %s\n", what); } } while (0)
#define MB (1024u * 1024)
static char t_fixed[16 * MB], t_begin[3 * MB] = "x";      /* the first has room from the start, the second lies in the file */
static struct li_own A, B0;
static int look(void) { return li_own(&A); }
static int near_kb(unsigned is, unsigned want) { return is + 64 >= want && is <= want + 64; }      /* a page or two at the ends */
/* What the kernel's own list of pages says of our fixed memory. More can be in use than we touched: some computers hand it out in large pieces */
static unsigned kernel_kb(void)
{
    extern char __bss_start[], _end[]; uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE), a = ((uintptr_t)__bss_start + page - 1) / page; unsigned n = 0; uint64_t e;
    int fd = open("/proc/self/pagemap", O_RDONLY | O_CLOEXEC); if (fd < 0) return 0;
    for (; a * page < (uintptr_t)_end; a++) n += pread(fd, &e, sizeof e, (off_t)(a * sizeof e)) == sizeof e && e >> 63;
    close(fd); return n * (unsigned)(page / 1024);
}
static int fixed_ok(const char *at) { unsigned k = kernel_kb(); int ok = k && near_kb(A.fixed_kb, k); if (!ok) printf("%s: fixed %u KB, the kernel says %u, program %u\n", at, A.fixed_kb, k, A.program_kb); return ok; }
static void *looks(void *arg) { for (int i = 0; i < 300; i++) { struct li_own o; if (li_own(&o) <= 0) return arg; } return NULL; }
int main(void)
{
    prctl(PR_SET_THP_DISABLE, 1, 0, 0, 0);       /* no large pages where the kernel lets us say so: the player has none */
    CHECK(look() > 0 && A.program_kb > 0 && (int)(A.program_kb + A.fixed_kb) == look(), "O1 it can be measured, and the sum is the sum");
    CHECK(A.program_kb < 64 * 1024 && A.fixed_kb < 8 * 1024, "O2 and is not all there is room for"); B0 = A;
    memset(t_fixed + 5 * MB, 1, 4 * MB); look(); CHECK(A.fixed_kb + 64 >= B0.fixed_kb + 4096 && fixed_ok("O3"), "O3 of the fixed memory only what is used: 4 of 16 MB"); B0 = A;
    { char *p = malloc(8 * MB); CHECK(p != NULL, "room"); memset(p, 1, 8 * MB); look(); CHECK(fixed_ok("O4") && near_kb(A.program_kb, B0.program_kb), "O4 what is borrowed is not in it, as the page says"); CHECK(p[4 * MB] == 1, "used"); free(p); }
    memset(t_begin, 2, sizeof t_begin); look(); CHECK(A.program_kb >= 3 * 1024 && fixed_ok("O5"), "O5 what lies in the file counts as program");
    { pthread_t t[4]; void *why; for (int i = 0; i < 4; i++) CHECK(!pthread_create(&t[i], NULL, looks, &t[i]), "a thread"); for (int i = 0; i < 4; i++) { pthread_join(t[i], &why); CHECK(!why, "O6 four at once"); } }
    { struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); for (int i = 0; i < 100; i++) look(); clock_gettime(CLOCK_MONOTONIC, &b); printf("one look: %ld us, %d KB\n", (long)((b.tv_sec - a.tv_sec) * 1000000 + (b.tv_nsec - a.tv_nsec) / 1000) / 100, look()); }
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return !!fails;
}
