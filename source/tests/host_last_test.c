/* host_last_test.c -- ExtendRR: host test for the last line (src/core/xrr_last.c, setting safety_net).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every fault is a real one in a process of its own. Asked each time: does the process end exactly as it would have without
 * us, is the line in the log and on the stick, does it name the place, and is nothing written anywhere else.
 */
#define _GNU_SOURCE
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "../src/core/xrr.h"
#undef XRR_LOG
static char t_log[200];
#define XRR_LOG t_log
static int t_refuse;                               /* this call of sigaction is refused, 0 none */
static int t_calls, t_on = 1, t_mods = 1;
static int t_sigaction(int s, const struct sigaction *a, struct sigaction *o) { return ++t_calls == t_refuse ? (errno = EPERM, -1) : sigaction(s, a, o); }
#include "../src/core/xrr_guard.c"
static volatile int t_stuck, t_opens;               /* the stick in USB2 does not answer; so often a stick was asked */
static int t_open(const char *p, int flags) { __atomic_add_fetch(&t_opens, 1, __ATOMIC_SEQ_CST); while (__atomic_load_n(&t_stuck, __ATOMIC_SEQ_CST) && strstr(p, "/usb2/")) usleep(1000); return open(p, flags); }
#define LAST_OPEN t_open
#define sigaction(s, a, o) t_sigaction(s, a, o)
#include "../src/core/xrr_last.c"
#undef sigaction

/* the checkers must not take the signals themselves */
const char *__asan_default_options(void) { return "handle_segv=0:handle_sigbus=0:handle_sigfpe=0:handle_sigill=0:handle_abort=0:allow_user_segv_handler=1:detect_leaks=0"; }
static char T[120], ROOT[160], STICK[200], CRASH[260];
long xrr_now_ms(void) { return 12345; }
int xrr_mods_on(void) { return t_mods; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_cfg_on(const char *k, int def) { return !strcmp(k, "safety_net") ? t_on : def; }
const char *rrp_media_root(void) { return ROOT; }
int rrp_file_stat(const char *p, struct rrp_fst *o) { struct stat s; (void)o; return stat(p, &s) || !S_ISREG(s.st_mode) ? -1 : 0; }
void xrr_log(const char *f, ...) { va_list a; FILE *o = fopen(t_log, "a"); if (!o) return; va_start(a, f); vfprintf(o, f, a); fputc('\n', o); va_end(a); fclose(o); }

static int fails, checks;
static void check(int ok, const char *what) { checks++; if (!ok) fails++; printf("%s %s\n", ok ? "PASS" : "FAIL", what); fflush(stdout); }
static int has(const char *file, const char *word) { static char b[70000]; FILE *f = fopen(file, "r"); if (!f) return -1; size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; fclose(f); int c = 0; for (char *p = b; (p = strstr(p, word)); p++) c++; return c; }
static void write_to(const char *file, const char *s) { FILE *f = fopen(file, "w"); if (f) { fputs(s, f); fclose(f); } }
static void fresh(int stick)
{
    char c[1000]; snprintf(c, sizeof c, "rm -rf '%s'; mkdir -p '%s'", T, STICK); if (system(c)) exit(3);
    snprintf(c, sizeof c, "%s/%s", STICK, stick == 2 ? "RRMODS.txt" : "ExtendRR.txt"); if (stick) write_to(c, "safety_net = on\n");
    write_to(t_log, "a line from before\n");
}

static volatile int zero;
static __attribute__((noinline)) void f_null(void) { *(volatile int *)(uintptr_t)(zero + 16) = 1; }
static __attribute__((noinline)) void f_div(void) { raise(SIGFPE); }      /* what __aeabi_idiv0 does with x / 0 */
static void f_abort(void) { abort(); }
#ifdef __aarch64__
static void f_ill(void) { __asm__ volatile(".inst 0"); }
#else
static void f_ill(void) { __builtin_trap(); }
#endif
static void f_bus(void)
{
    char n[300]; snprintf(n, sizeof n, "%s/m", T); int fd = open(n, O_RDWR | O_CREAT, 0600); if (ftruncate(fd, 65536)) return;
    volatile char *p = mmap(NULL, 65536, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); if (ftruncate(fd, 0)) return; p[5] = 1;
}
static void *slow_th(void *x) { (void)x; usleep(300); f_div(); return NULL; }
static void f_two(void) { pthread_t t, u; pthread_create(&t, NULL, slow_th, NULL); pthread_create(&u, NULL, slow_th, NULL); pthread_join(t, NULL); pthread_join(u, NULL); }
static void *th(void *x) { (void)x; usleep(1000); f_null(); return NULL; }
static void f_thread(void) { pthread_t t; pthread_create(&t, NULL, th, NULL); pthread_join(t, NULL); }
static void f_many(void) { pthread_t t[6]; for (int i = 0; i < 6; i++) pthread_create(&t[i], NULL, th, NULL); for (int i = 0; i < 6; i++) pthread_join(t[i], NULL); }
static char said[300];
static void theirs(int s, siginfo_t *si, void *c) { (void)c; char b[60]; int n = snprintf(b, sizeof b, "theirs %d %lx\n", s, (unsigned long)si->si_addr), fd = open(said, O_WRONLY | O_CREAT, 0600); if (write(fd, b, (size_t)n)) {} _exit(77); }
static void set_theirs(void) { struct sigaction a; memset(&a, 0, sizeof a); a.sa_sigaction = theirs; a.sa_flags = SA_SIGINFO; sigaction(SIGSEGV, &a, NULL); }

/* what the process ended with: a signal, or 1000 + its code */
static int dies(void (*before)(void), void (*fault)(void), void (*after)(void))
{
    pid_t p = fork(); int st = 0;
    if (!p) { alarm(20); if (before) before(); xrr_doing("kart, 1 player", "ARCADE first picture"); poll(); if (after) after(); fault(); _exit(9); }
    waitpid(p, &st, 0); return WIFSIGNALED(st) ? WTERMSIG(st) : 1000 + WEXITSTATUS(st);
}
static void off(void) { t_on = 0; } static void mods_off(void) { t_mods = 0; }
static void off_later(void) { t_on = 0; poll(); } static void theirs_later(void) { set_theirs(); t_on = 0; poll(); }
static void pulled(void) { char c[300]; snprintf(c, sizeof c, "%s/ExtendRR.txt", STICK); unlink(c); }
static void link_log(void) { char c[300], d[200]; snprintf(d, sizeof d, "%s/flash", T); mkdir(d, 0755); snprintf(c, sizeof c, "%s/ExtendRR_LOG", STICK); if (symlink(d, c)) _exit(8); }
static void refuse6(void) { t_refuse = t_calls + 6 + zero; } static void refuse2(void) { t_refuse = t_calls + 2; } static void refuse8(void) { t_refuse = t_calls + 8; }
static void long_log(void) { FILE *f = fopen(t_log, "a"); for (int i = 0; i < 9000; i++) fprintf(f, "line %d of the log\n", i); fclose(f); }

/* the poll thread and a stick that does not answer. 0 = as it should be, else which step was not */
static long real_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
static int is_at(const char *path) { pthread_mutex_lock(&g_look); int is = !strcmp(g_path[g_use], path); pthread_mutex_unlock(&g_look); return is; }
static int polls(int n) { long t = real_ms(); while (n--) poll(); return (int)(real_ms() - t); }
static int stuck(void)
{
    char other[220], c[900]; snprintf(other, sizeof other, "%s/usb2/sdb1", ROOT);
    poll(); if (!is_at(STICK)) return 1;
    int n = t_opens; polls(80); usleep(50000); if (t_opens != n) return 2;      /* nothing came or went: no stick is touched */
    __atomic_store_n(&t_stuck, 1, __ATOMIC_SEQ_CST); snprintf(c, sizeof c, "rm -rf '%s'; mkdir -p '%s'; echo x > '%s/ExtendRR.txt'", STICK, other, other); if (system(c)) return 3;
    if (polls(80) > 1500 || !t_opens || is_at(other)) return 4;                  /* 20 s of polls go on */
    for (int i = 0; i < 6; i++) { snprintf(c, sizeof c, "mkdir -p '%s/usb1/x%d'", ROOT, i); if (system(c) || polls(8) > 1000) return 5; }
    pthread_mutex_lock(&g_look); int many = g_alive; pthread_mutex_unlock(&g_look); if (many != 3) return 6;      /* no more than 3 wait for it */
    __atomic_store_n(&t_stuck, 0, __ATOMIC_SEQ_CST); int i = 0;
    for (; i < 200; i++) { usleep(5000); poll(); if (is_at(other) && !__atomic_load_n(&g_alive, __ATOMIC_SEQ_CST)) break; }
    if (i == 200) return 7;
    snprintf(c, sizeof c, "rm -rf '%s'; mkdir -p '%s'", other, other); if (system(c)) return 8;      /* a stick without the file, which comes later: found all the same */
    for (i = 0; i < 200 && !is_at(""); i++) { usleep(5000); poll(); }
    if (i == 200) return 9;
    snprintf(c, sizeof c, "echo x > '%s/ExtendRR.txt'", other); if (system(c)) return 10;
    for (i = 0; i < 200; i++) { usleep(5000); poll(); if (is_at(other)) return 0; }
    return 11;
}
static int stuck_alone(void) { pid_t p = fork(); int st = 0; if (!p) { alarm(20); _exit(stuck()); } waitpid(p, &st, 0); return WIFSIGNALED(st) ? 1000 + WTERMSIG(st) : WEXITSTATUS(st); }

int main(void)
{
    static const struct { const char *name, *sign; void (*f)(void); int sig; } F[] = {
        { "nothing at that address", "CRASH signal 11", f_null, SIGSEGV }, { "a division by zero as the player has it", "CRASH signal 8", f_div, SIGFPE }, { "abort", "CRASH signal 6", f_abort, SIGABRT },
        { "a bad instruction", "CRASH signal", f_ill, 0 }, { "a file that got shorter", "CRASH signal", f_bus, 0 }, { "in another thread", "CRASH signal 11", f_thread, SIGSEGV }, { "in six threads at once", "CRASH signal 11", f_many, SIGSEGV }, { "in two threads, as a division has it", "CRASH signal 8", f_two, SIGFPE } };
    char m[200], t[300];
    snprintf(T, sizeof T, "%s/rr_last_%d", "/tmp", (int)getpid()); snprintf(ROOT, sizeof ROOT, "%s/media", T); snprintf(STICK, sizeof STICK, "%s/usb1/sda1", ROOT);
    snprintf(CRASH, sizeof CRASH, "%s/ExtendRR_LOG/crash.txt", STICK); snprintf(t_log, sizeof t_log, "%s/extendrr.log", T); snprintf(said, sizeof said, "%s/said", T);
    for (unsigned i = 0; i < sizeof F / sizeof *F; i++) {
        fresh(1); int was = dies(off, F[i].f, NULL);
        snprintf(m, sizeof m, "off, %s: ends with %d, nothing written", F[i].name, was); check(was < 1000 && (!F[i].sig || was == F[i].sig) && has(CRASH, "CRASH") < 0 && has(t_log, "CRASH") == 0, m);
        fresh(1); int now = dies(NULL, F[i].f, NULL);
        snprintf(m, sizeof m, "on, %s: ends the same way, one line in the log and on the stick", F[i].name); check(now == was && has(CRASH, F[i].sign) == 2 && has(t_log, F[i].sign) == 1 && has(CRASH, "a line from before") == 1, m);
        check(has(CRASH, "mods: kart, 1 player, ARCADE first picture") == 2, "  it says what the mod did");
#ifdef __linux__
        check(has(CRASH, "+0x") > 0 && has(CRASH, "CALLS") == 2, "  and where");
#endif
        if (i < 2) { snprintf(t, sizeof t, "grep -m1 CRASH '%s' | cut -c1-330", CRASH); fflush(stdout); if (system(t)) {} }
    }
    fresh(0); check(dies(NULL, f_null, NULL) == SIGSEGV && has(t_log, "CRASH signal 11") == 1 && has(CRASH, "") < 0, "no ExtendRR.txt anywhere: the log has it, nothing is written to a stick");
    fresh(2); check(dies(NULL, f_null, NULL) == SIGSEGV && has(CRASH, "CRASH signal 11") == 2, "a stick from before the name ExtendRR.txt: the line is there too");
    fresh(1); check(dies(NULL, f_null, pulled) == SIGSEGV && has(t_log, "CRASH signal 11") == 1 && has(CRASH, "") < 0, "the stick is gone since: nothing is written where it was");
    fresh(1); snprintf(t, sizeof t, "%s/flash/crash.txt", T); check(dies(link_log, f_null, NULL) == SIGSEGV && has(t, "") < 0 && has(t_log, "CRASH signal") == 1, "ExtendRR_LOG is a link to somewhere else: not followed");
    fresh(1); check(dies(mods_off, f_null, NULL) == SIGSEGV && has(CRASH, "") < 0 && has(t_log, "CRASH") == 0, "All mods off: nothing of ours");
    fresh(1); check(dies(NULL, f_null, off_later) == SIGSEGV && has(CRASH, "") < 0 && has(t_log, "CRASH signal") == 0 && has(t_log, "SAFETY_NET off") == 1, "switched off while it runs: nothing of ours");
    fresh(1); check(dies(set_theirs, f_null, NULL) == 1077 && has(said, "theirs 11 10") == 1 && has(CRASH, "CRASH signal 11") == 2, "somebody had a handler before us: it gets the same signal, with the same address, after our line");
    fresh(1); check(dies(NULL, f_null, theirs_later) == 1077 && has(said, "theirs 11 10") == 1 && has(CRASH, "") < 0, "somebody took it over after us: switching off leaves theirs");
    fresh(1); check(dies(refuse2, f_null, NULL) == SIGSEGV && has(t_log, "REFUSED") == 1 && has(CRASH, "") < 0, "refused while looking: nothing changed, said once");
    fresh(1); check(dies(refuse6, f_null, NULL) == SIGSEGV && has(t_log, "REFUSED") == 1 && has(CRASH, "") < 0, "refused at the first: nothing changed");
    fresh(1); check(dies(refuse8, f_div, NULL) == SIGFPE && has(t_log, "REFUSED") == 1 && has(CRASH, "") < 0, "refused in the middle: all given back");
    fresh(1); check(dies(long_log, f_null, NULL) == SIGSEGV && has(CRASH, "line 8999 of the log") == 1 && has(CRASH, "line 100 of") == 0 && has(CRASH, "CRASH signal 11") == 2, "a long log: its end goes along");
    check(dies(NULL, f_div, NULL) == SIGFPE && has(CRASH, "CRASH signal 11") >= 2 && has(CRASH, "CRASH signal 8") >= 2, "a second crash: added, the first stays");
    fresh(1); { int step = stuck_alone(); if (step) printf("     step %d\n", step); check(!step, "a stick that does not answer: the poll thread goes on, three threads wait for it at most, and when it answers it is known"); }
    snprintf(t, sizeof t, "rm -rf '%s'", T); if (system(t)) {}
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
