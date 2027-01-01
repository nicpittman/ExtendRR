/* host_joglog_test.c -- ExtendRR: src/mods/jog/joglog.c with random keys on one thread and its poll on another, for the
 * address, undefined-behaviour and race checkers. Every spin has one speed of its own, so a line with two speeds, or with
 * the other deck's sign, shows an event that landed in the wrong record.
 *
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/core/xrr.h"
#include <time.h>
static int t_state[2], g_debug = 1; static long g_lines_, g_bad, g_spins; static volatile int g_stop;
static int t_playing(void *dj, int d) { (void)dj; (void)d; return 1; }
static int t_spin(void *dj, int d) { (void)dj; return __atomic_load_n(&t_state[d], __ATOMIC_RELAXED) >= 2; }
static int t_spin2(void *dj, int d) { (void)dj; int s = __atomic_load_n(&t_state[d], __ATOMIC_RELAXED); return s == 2 || s == 3; }
static uintptr_t t_at(uintptr_t a) { return a == A_DJ_ISPLAYING ? (uintptr_t)t_playing : a == A_DJ_ISSPINNING ? (uintptr_t)t_spin : a == A_DJ_ISSPINNING2 ? (uintptr_t)t_spin2 : 0; }
#undef CALL
#define CALL(t, a) ((t)t_at(a))
long xrr_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
int xrr_cfg_on(const char *k, int d) { (void)k; (void)d; return __atomic_load_n(&g_debug, __ATOMIC_RELAXED); }
void *xrr_dj(void) { return &g_debug; }
int xrr_onkey_install(void) { return 0; }
void xrr_onkey_subscribe(xrr_onkey_fn f) { (void)f; }
int rrp_peek(uint32_t a, void *o, size_t n) { (void)a; (void)o; (void)n; return -1; }
void xrr_log(const char *f, ...)
{
    char s[900]; va_list ap; va_start(ap, f); int n = vsnprintf(s, sizeof s, f, ap); va_end(ap);
    if (n > 700) { g_bad++; printf("BAD %d characters\n", n); }
    if (strncmp(s, "JOGSPIN ", 8)) return;
    int deck, first = 0; char *c = strstr(s, "x 1000"); g_lines_++;
    if (sscanf(s, "JOGSPIN %*d deck %d", &deck) != 1 || !c) { g_bad++; puts(s); return; }
    char *end = strchr(c, ';');
    for (c += 6; c < end;) { int ms, v, k; if (sscanf(c, " %d:%d%n", &ms, &v, &k) != 2) { g_bad++; break; } if (!first) first = v; if (v != first || (v > 0) != (deck == 1)) { g_bad++; puts(s); break; } c += k; }
}
#define SPINS 1000000                    /* the limit is the bench's business */
#include "../src/mods/jog/joglog.c"
static void *poller(void *a) { (void)a; for (int i = 0; !__atomic_load_n(&g_stop, __ATOMIC_ACQUIRE); i++) { joglog_poll(); usleep(300); if (i % 900 == 899) __atomic_store_n(&g_debug, !g_debug, __ATOMIC_RELAXED); } return NULL; }
int main(int argc, char **argv)
{
    int seconds = argc > 1 ? atoi(argv[1]) : 5; unsigned r = 3; float v[2] = { 1, -1 }; pthread_t t; long t0 = xrr_now_ms(); uint8_t k[40] = { 0 };
    pthread_create(&t, NULL, poller, NULL);
    while (xrr_now_ms() - t0 < seconds * 1000) {
        int d = rand_r(&r) & 1, what = rand_r(&r) % 60; unsigned op = 4, id = RRP_KEY_JOG;
        if (what == 0) { id = RRP_KEY_JOGTOUCH; op = 0; }
        if (what == 1) { id = RRP_KEY_JOGTOUCH; op = 2; v[d] = (float)(rand_r(&r) % 7000 + 1000) / 1000 * (d ? -1 : 1); g_spins++; }
        memcpy(k + JOG_KEY_SPEED, &v[d], 4);
        jl_key(id, (unsigned)d + 1, op, k);
        __atomic_store_n(&t_state[d], what == 0 ? 1 : what == 1 ? d + 2 : what == 2 ? 0 : what == 3 && t_state[d] ? 4 : t_state[d], __ATOMIC_RELAXED);
        if (what > 40) usleep(rand_r(&r) % 3000);
    }
    __atomic_store_n(&g_stop, 1, __ATOMIC_RELEASE); pthread_join(t, NULL);
    int bad = g_bad || g_lines_ < 20;
    printf("%s JH1 %ld times let go, %ld lines, %ld wrong\n", bad ? "FAIL" : "PASS", g_spins, g_lines_, g_bad);
    printf("RESULT %s\n", bad ? "FAIL" : "ALL_PASS");
    return bad;
}
