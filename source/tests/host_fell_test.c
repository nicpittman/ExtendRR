/* host_fell_test.c -- ExtendRR: host test for guarded screens (src/core/xrr_guard.c with xrr_last.c, setting safety_net).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every fault is a real one, in a thread of a process of its own, with a second thread that counts on as the sound would. Asked:
 * is it caught when it may be, does the thread go on after the section with its registers, floating-point numbers and signal mask,
 * is the feature over; and does the process end as it would without us whenever it may not be caught. In the player's library, as
 * ARM code and with the real screens: tests/harness_safety.c.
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
#include "../src/core/xrr_guard.c"
#undef STACK
#include "../src/core/xrr_last.c"

const char *__asan_default_options(void) { return "handle_segv=0:handle_sigbus=0:handle_sigfpe=0:handle_sigill=0:handle_abort=0:allow_user_segv_handler=1:detect_leaks=0:detect_stack_use_after_return=0:use_sigaltstack=0"; }
static int t_on = 1;
long xrr_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
int xrr_mods_on(void) { return 1; }
void xrr_thread_tag(const char *a, const char *b) { (void)a; (void)b; }
int xrr_cfg_on(const char *k, int def) { return !strcmp(k, "safety_net") ? t_on : def; }
const char *rrp_media_root(void) { return "/nowhere"; }
int rrp_file_stat(const char *p, struct rrp_fst *o) { (void)p; (void)o; return -1; }
void xrr_log(const char *f, ...) { va_list a; FILE *o = fopen(t_log, "a"); if (!o) return; va_start(a, f); vfprintf(o, f, a); fputc('\n', o); va_end(a); fclose(o); }

static int fails, checks;
static void check(int ok, const char *what) { checks++; if (!ok) fails++; printf("%s %s\n", ok ? "PASS" : "FAIL", what); fflush(stdout); }
static int has(const char *word) { static char b[70000]; FILE *f = fopen(t_log, "r"); if (!f) return -1; size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; fclose(f); int c = 0; for (char *p = b; (p = strstr(p, word)); p++) c++; return c; }

static volatile int zero, ran, inner; static volatile unsigned long beats;
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER, far_ = PTHREAD_MUTEX_INITIALIZER;
static __attribute__((noinline)) void f_write(void *a) { (void)a; ran++; *(volatile int *)(uintptr_t)(zero + 16) = 1; }
static __attribute__((noinline)) void f_read(void *a) { (void)a; ran++; zero = *(volatile int *)(uintptr_t)(zero + 16); }
static __attribute__((noinline)) void f_div(void *a) { (void)a; ran++; raise(SIGFPE); }      /* what __aeabi_idiv0 does with x / 0 */
#ifdef __arm__
static __attribute__((noinline)) void f_div2(void *a) { (void)a; ran++; zero = 5 / zero; }
#endif
__attribute__((noinline, no_sanitize_address)) static int deep_(volatile int *p) { volatile int room[60]; room[0] = *p; return zero ? 0 : deep_(room) + room[1]; }
static void f_stack(void *a) { (void)a; ran++; volatile int one = 1; zero = deep_(&one); }
static __attribute__((noinline)) void f_jump(void *a) { (void)a; ran++; ((void (*)(void))(uintptr_t)(zero + 64))(); ran += 100; }
static void f_hang(void *a) { (void)a; ran++; for (volatile unsigned i = 0; !zero; i++) { } }
static void f_locked(void *a) { pthread_mutex_lock(&mx); f_write(a); }
static void f_abort_(void *a) { (void)a; ran++; abort(); }
static void f_fine(void *a) { ran++; if (a) *(int *)a = 7; }
static void f_nested(void *a) { inner = xrr_guarded("inner", f_write, a); ran += 100; }
static void f_other(void *a);
static void f_sleep(void *a) { (void)a; ran++; usleep(700000); }

enum { CAUGHT = 1, ENDS = 2 };
struct one { const char *what; void (*f)(void *); int how, sig; const char *says; void (*before)(void); };
static void outside(void) { pthread_mutex_lock(&mx); xrr_guard_outer(&mx); }
static void outside2(void) { pthread_mutex_lock(&mx); }
static void *holder(void *a) { (void)a; pthread_mutex_lock(&far_); usleep(3000000); return NULL; }
static void other_holds(void) { pthread_t t; pthread_create(&t, NULL, holder, NULL); usleep(50000); }
static void net_off(void) { t_on = 0; poll(); }
static void second(void) { if (xrr_guarded("first", f_write, NULL) != 1) _exit(5); }
static void *sound(void *a) { (void)a; for (;;) { beats++; usleep(500); } return NULL; }
static void *polls(void *a) { (void)a; for (;;) { usleep(20000); poll(); } return NULL; }
static void f_other(void *a) { (void)a; pthread_t t; pthread_create(&t, NULL, (void *(*)(void *))(uintptr_t)f_write, NULL); pthread_join(t, NULL); }      /* a thread that has no guard falls while this one is in one */
static void *screen(void *arg)                    /* _exit code: 0 as it should be, else which check */
{
    const struct one *o = arg; sigset_t was, now, one; volatile double keep = 1.5; volatile int reg = 4711, x = 0; unsigned long b;
    sigemptyset(&one); sigaddset(&one, SIGUSR1); pthread_sigmask(SIG_BLOCK, &one, NULL); pthread_sigmask(SIG_SETMASK, NULL, &was);
    if (o->before) o->before();
    int r0 = xrr_guarded("fine", f_fine, (void *)&x); if (r0 || x != 7) _exit(10);
    int n = ran, r = xrr_guarded("screen", o->f, NULL);
    if (o->how == ENDS) _exit(11);
    if (r != (o->how == CAUGHT)) _exit(12);
    if (o->how == CAUGHT) {
        if (!xrr_fell("screen") || xrr_fell("fine") || ran != n + 1) _exit(13);
        if (xrr_guarded("screen", f_fine, NULL) != 1 || ran != n + 1) _exit(14);      /* never called again */
        if (xrr_guarded("fine", f_fine, NULL) != 0 || ran != n + 2) _exit(15);         /* the others are */
    }
    pthread_sigmask(SIG_SETMASK, NULL, &now); for (int s = 1; s < 32; s++) if (sigismember(&was, s) != sigismember(&now, s)) _exit(16);
    if (keep != 1.5 || reg != 4711) _exit(17);
    b = beats; usleep(100000); if (beats < b + 20) _exit(18);                          /* the sound goes on */
    char *m = malloc(100000); if (!m) _exit(19);
    memset(m, 1, 100000); free(m);                                                    /* and so does the heap */
    _exit(0); return NULL;
}
static int run_(const struct one *o)               /* a signal, or 1000 + exit code */
{
    pid_t p = fork(); int st = 0;
    if (!p) {
        pthread_t a, b, c; pthread_attr_t at; alarm(30); poll();
        pthread_create(&a, NULL, sound, NULL); pthread_create(&b, NULL, polls, NULL); usleep(60000);
        pthread_attr_init(&at); pthread_attr_setstacksize(&at, 256 * 1024); pthread_create(&c, &at, screen, (void *)(uintptr_t)o); pthread_join(c, NULL); _exit(9);
    }
    waitpid(p, &st, 0); return WIFSIGNALED(st) ? WTERMSIG(st) : 1000 + WEXITSTATUS(st);
}
int main(void)
{
    static const struct one O[] = {
        { "a wild write", f_write, CAUGHT, 0, "CAUGHT: screen", NULL }, { "a wild read", f_read, CAUGHT, 0, "CAUGHT: screen", NULL },
        { "a division by zero as ARM has it", f_div, CAUGHT, 0, "CAUGHT: screen", NULL },
#ifdef __arm__
        { "a division by zero in C", f_div2, CAUGHT, 0, "CAUGHT: screen", NULL },
#endif
        { "a full stack", f_stack, CAUGHT, 0, "CAUGHT: screen", NULL }, { "a jump to nowhere", f_jump, CAUGHT, 0, "CAUGHT: screen", NULL },
        { "an endless loop", f_hang, CAUGHT, 0, "HANGS", NULL }, { "a wild write, the display's lock held outside", f_write, CAUGHT, 0, "CAUGHT: screen", outside },
        { "a wild write while another thread has a lock", f_write, CAUGHT, 0, "CAUGHT: screen", other_holds },
        { "one that only waits", f_sleep, 0, 0, NULL, NULL },
        { "a lock taken inside", f_locked, ENDS, SIGSEGV, "NOT CAUGHT, it holds a lock", NULL }, { "a lock taken before that nobody named", f_write, ENDS, SIGSEGV, "NOT CAUGHT, it holds a lock", outside2 },
        { "abort()", f_abort_, ENDS, SIGABRT, "NOT CAUGHT, the program gave up by itself", NULL }, { "the second one", f_write, ENDS, SIGSEGV, "NOT CAUGHT, the second one", second },
        { "another thread without a guard", f_other, ENDS, SIGSEGV, "NOT CAUGHT, not in a guarded screen", NULL }, { "the safety net is off", f_write, ENDS, SIGSEGV, NULL, net_off } };
    char m[300]; snprintf(t_log, sizeof t_log, "/tmp/rr_fell_%d.log", (int)getpid());
    for (unsigned i = 0; i < sizeof O / sizeof *O; i++) {
        unlink(t_log); xrr_log("start"); int e = run_(&O[i]), want = O[i].how == ENDS ? O[i].sig : 1000;
        int ok = e == want && (!O[i].says ? has("CAUGHT") == 0 : has(O[i].says) >= 1);
        if (O[i].how == CAUGHT) ok &= has("; CAUGHT") == 1 && has("NOT CAUGHT") == 0;
        snprintf(m, sizeof m, "%s: %s", O[i].what, O[i].how == CAUGHT ? "caught; over, the rest goes on" : O[i].how ? "not caught: ends as without us" : "left alone"); check(ok, m);
        if (!ok) { printf("INFO ended with %d, wanted %d; ", e, want); fflush(stdout); snprintf(m, sizeof m, "tail -2 %s | cut -c1-300", t_log); if (system(m)) {} }
    }
    { static const struct one N = { "nested", f_nested, CAUGHT, 0, NULL, NULL }; unlink(t_log); xrr_log("start"); int e = run_(&N); check(e == 1000 && has("CAUGHT: screen") == 1 && has("CAUGHT: inner") == 0, "a section inside a section: the outer one falls as a whole"); }
    unlink(t_log);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
