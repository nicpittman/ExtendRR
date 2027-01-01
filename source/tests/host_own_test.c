/* host_own_test.c -- ExtendRR: how much memory is ours for sure (src/mods/lookinside/li_own.c), held against what this test really used.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define _GNU_SOURCE
#include "../src/mods/lookinside/li_size.h"
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int checks, fails;
#define CHECK(c, what) do { int ok_ = (c); checks++; if (!ok_) { fails++; printf("FAIL %s\n", what); } } while (0)
#define MB (1024u * 1024)
static char t_fixed[16 * MB], t_begin[3 * MB] = "x";      /* the first has room from the start, the second lies in the file */
static struct li_own A, B0;
static int look(void) { return li_own(&A); }
static int near_kb(unsigned is, unsigned want) { return is + 64 >= want && is <= want + 64; }      /* a page or two at the ends */
static void *looks(void *arg) { for (int i = 0; i < 300; i++) { struct li_own o; if (li_own(&o) <= 0) return arg; } return NULL; }
int main(void)
{
    CHECK(look() > 0 && A.program_kb > 0 && (int)(A.program_kb + A.fixed_kb) == look(), "O1 it can be measured, and the sum is the sum");
    CHECK(A.program_kb < 64 * 1024 && A.fixed_kb < 8 * 1024, "O2 and is not all there is room for"); B0 = A;
    memset(t_fixed + 5 * MB, 1, 4 * MB); look(); CHECK(near_kb(A.fixed_kb, B0.fixed_kb + 4096), "O3 of the fixed memory only what is used: 4 of 16 MB"); B0 = A;
    { char *p = malloc(8 * MB); CHECK(p != NULL, "room"); memset(p, 1, 8 * MB); look(); CHECK(near_kb(A.fixed_kb, B0.fixed_kb) && near_kb(A.program_kb, B0.program_kb), "O4 what is borrowed is not in it, as the page says"); CHECK(p[4 * MB] == 1, "used"); free(p); }
    memset(t_begin, 2, sizeof t_begin); look(); CHECK(A.program_kb >= 3 * 1024 && near_kb(A.fixed_kb, B0.fixed_kb), "O5 what lies in the file counts as program");
    { pthread_t t[4]; void *why; for (int i = 0; i < 4; i++) CHECK(!pthread_create(&t[i], NULL, looks, &t[i]), "a thread"); for (int i = 0; i < 4; i++) { pthread_join(t[i], &why); CHECK(!why, "O6 four at once"); } }
    { struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); for (int i = 0; i < 100; i++) look(); clock_gettime(CLOCK_MONOTONIC, &b); printf("one look: %ld us, %d KB\n", (long)((b.tv_sec - a.tv_sec) * 1000000 + (b.tv_nsec - a.tv_nsec) / 1000) / 100, look()); }
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return !!fails;
}
