/* host_corestart_test.c -- ExtendRR: the start of the core (xrr_init in src/core/xrr_core.c) with and without the thread that everything needs, the poll
 * thread. Until December 2026 it was started last and nobody looked whether it had: the log said CORE_READY with every hook in and nothing behind them.
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#include "host.h"
#include <sys/wait.h>
static char t_path[64];
#undef XRR_LOG
#undef XRR_CONFIG
#define XRR_LOG t_path
#define XRR_CONFIG "/nowhere/config"
static void *t_nobody;
#undef A_MM_INSTANCE
#define A_MM_INSTANCE ((uintptr_t)&t_nobody)
static int t_no_thread, t_begun, t_polls, t_early, t_done;
static int t_create(pthread_t *t, const pthread_attr_t *a, void *(*f)(void *), void *x) { return t_no_thread ? EAGAIN : pthread_create(t, a, f, x); }
static int slow_init(void) { __atomic_store_n(&t_begun, 1, __ATOMIC_SEQ_CST); usleep(600000); __atomic_store_n(&t_done, 1, __ATOMIC_SEQ_CST); return 0; }      /* longer than a round of the poll thread */
static void count(void) { if (!__atomic_load_n(&t_done, __ATOMIC_SEQ_CST)) __atomic_store_n(&t_early, 1, __ATOMIC_SEQ_CST); __atomic_add_fetch(&t_polls, 1, __ATOMIC_SEQ_CST); }
static int t_computer, t_told = -1;
int rrp_computer_mode(void) { return __atomic_load_n(&t_computer, __ATOMIC_SEQ_CST); }
static void told(int on) { __atomic_store_n(&t_told, on, __ATOMIC_SEQ_CST); }
static const xrr_module t_mod = { .name = "slow", .def_on = 1, .init = slow_init, .poll = count, .all = told };
#define HOST_MODULES &t_mod, NULL
void rrp_stocktext_read(void) {}
void xrr_at_ready(void) {}
#define COMPUTER_MS 60
#define pthread_create t_create
#include "host_core.h"
#undef pthread_create

static int said(const char *w)
{
    char b[4096]; FILE *f = fopen(t_path, "r"); if (!f) return 0;
    const size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0; return strstr(b, w) != NULL;
}
static int start(int without)                     /* in a process of its own: the core starts once */
{
    int st = 0; pid_t p; unlink(t_path); fflush(stdout);
    if (!(p = fork())) {
        t_no_thread = without; xrr_init(); const int ready = xrr_core_ready(), n = xrr_module_count();
        for (int i = 0; i < 2000 && !without && !__atomic_load_n(&t_polls, __ATOMIC_SEQ_CST); i++) usleep(10000);
        if (without) usleep(400000);
        const int polls = __atomic_load_n(&t_polls, __ATOMIC_SEQ_CST), early = __atomic_load_n(&t_early, __ATOMIC_SEQ_CST);
        _exit((ready ? 1 : 0) | (n ? 2 : 0) | (t_begun ? 4 : 0) | (polls ? 8 : 0) | (early ? 16 : 0));
    }
    waitpid(p, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : 99;
}
/* A computer takes the player and lets go: every module hears of it from the core, one wrong reading is none, and the setting stays */
static int waits(int *w, int is) { for (int i = 0; i < 300; i++) { if (__atomic_load_n(w, __ATOMIC_SEQ_CST) == is) return 1; usleep(10000); } return 0; }
static int computer(void)
{
    int st = 0; pid_t p; unlink(t_path); fflush(stdout);
    if (!(p = fork())) {
        xrr_init(); int ok = 0; for (int i = 0; i < 2000 && !__atomic_load_n(&t_polls, __ATOMIC_SEQ_CST); i++) usleep(10000);
        __atomic_store_n(&t_computer, -1, __ATOMIC_SEQ_CST); usleep(400000); ok |= xrr_mods_on() && t_told == -1;
        __atomic_store_n(&t_computer, 1, __ATOMIC_SEQ_CST); ok |= (waits(&t_told, 0) && !xrr_mods_on() && xrr_cfg_on("mods", 1)) << 1;
        __atomic_store_n(&t_computer, 0, __ATOMIC_SEQ_CST); ok |= (waits(&t_told, 1) && xrr_mods_on()) << 2;
        _exit(ok);
    }
    waitpid(p, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : 99;
}
int main(void)
{
    snprintf(t_path, sizeof t_path, "/tmp/corestart-%d.log", (int)getpid());
    int is = start(0);
    CHECK(is == (1 | 2 | 4 | 8) && said("MODULE slow ON") && said(" CORE_READY\n"), "Q1 as ever: the modules start, the core says it is ready, the poll thread calls them");
    CHECK(!(is & 16), "Q2 and not before every module's init is over, however long that takes");
    is = start(1);
    CHECK(!said("CORE_READY") && !(is & 1), "Q3 no poll thread to be had: the log does not say ready, so the loader does not say loaded");
    CHECK(!(is & 6) && !said("MODULE"), "Q4 and no module is started: nothing of the player is changed");
    CHECK(said("CORE_REFUSED no thread"), "Q5 the log says why");
    is = computer();
    CHECK(is & 1, "Q6 the player cannot say whether a computer works it: nothing changes");
    CHECK(is & 2 && said("COMPUTER works the player now") && said("ALL_MODS OFF"), "Q7 a computer works it: every module is told that all mods are off, and the setting stays on");
    CHECK(is & 4 && said("COMPUTER has let go"), "Q8 it lets go: all as before, by itself");
    unlink(t_path);
    RESULT();
}
