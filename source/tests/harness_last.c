/* harness_last.c -- ExtendRR bench: harness mode `safety_net` (src/core/xrr_last.c), in the real library.
 * Included by harness.c after harness_arcade.c, whose ar_find() and whose player it uses. Every kind of fault, every refusal and
 * who had the signal before are tests/host_last_test.c's; here: off means the signals are untouched, and a fault inside the
 * library outside a guarded screen ends the process as before with its place on the stick. The guarded ones: harness_safety.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <signal.h>
#include <sys/wait.h>
#define LN_CRASH "/dev/shm/extendrr/cmedia/usb1/sda/ExtendRR_LOG/crash.txt"
static int ln_ours(void)                   /* how many of the five are not the default */
{
    static const int S[] = { SIGILL, SIGABRT, SIGBUS, SIGFPE, SIGSEGV }; struct sigaction a; int n = 0;
    for (int i = 0; i < 5; i++) n += !sigaction(S[i], NULL, &a) && a.sa_handler != SIG_DFL;
    return n;
}
static int ln_dies(void *fn, int how)      /* in a child: the library's own code falls (0), or a division by zero as ARM does it (1) */
{
    pid_t p = fork(); int st = 0;
    if (!p) { alarm(30); if (how) raise(SIGFPE); else ((int (*)(const char *, int))fn)((const char *)4, 0); _exit(9); }
    waitpid(p, &st, 0); return WIFSIGNALED(st) ? WTERMSIG(st) : 1000 + WEXITSTATUS(st);
}
static int ln_grep(const char *what) { char c[300]; snprintf(c, sizeof c, "grep -qE '%s' " LN_CRASH " 2>/dev/null", what); return system(c) == 0; }
#include "harness_safety.c"
static int last_mode(const char *mode)
{
    if (!strcmp(mode, "safety_falls")) return safety_falls();
    if (!strcmp(mode, "safety_ends")) return safety_ends();
    void *fn; fails = 0;
    cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); cv_cfg("off", "safety_net = off\n");
    system("echo x > /dev/shm/extendrr/cmedia/usb1/sda/ExtendRR.txt; rm -rf /dev/shm/extendrr/cmedia/usb1/sda/ExtendRR_LOG");
    int was = ln_ours();
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    fn = ar_find("xrr_cfg_on"); CV(fn != NULL, "LN0 it is in the library"); if (!fn) return 1;
    cv_play(1500);
    CV(ln_ours() == was && !CV_LOG("SAFETY_NET"), "LN1 off: no signal is touched, nothing is said");
    int a = ln_dies(fn, 0), b = ln_dies(fn, 1);
    CV(a == SIGSEGV && b == SIGFPE && !ln_grep("CRASH"), "LN2 off: a fault ends it, nothing is written");
    cv_cfg("off", "safety_net = on\n"); cv_play(3000);
    CV(ln_ours() == 5 && CV_LOG("SAFETY_NET on"), "LN3 on: five signals have our handler");
    int c = ln_dies(fn, 0), d = ln_dies(fn, 1);
    CV(c == a && d == b, "LN4 on: a fault ends it with the same signal");
    CV(ln_grep("CRASH signal 11 .*CALLS " XRR_LIB "\\+0x"), "LN5 the stick has the line, with places in the library");
    CV(ln_grep("CRASH signal 8 .divided by zero., sent"), "LN6 and the division by zero");
    CV(!CV_LOG("SAFETY_NET REFUSED"), "LN7 nothing refused");
    cv_cfg("off", "safety_net = off\n"); cv_play(1200);
    CV(ln_ours() == was && ln_dies(fn, 0) == a, "LN8 off again: the signals are as they were");
    system("grep -h CRASH " LN_CRASH " | sort -u | cut -c1-420 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
