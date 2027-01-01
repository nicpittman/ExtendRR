/* host_prof_test.c -- ExtendRR: what the PROF_AUDIO and PROF_SCREEN lines tell (src/mods/prof/prof.c): every write of the sound and every picture
 * once, in the line of its own time, also when a performance test ran in between and while the sound adds at the same moment.
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#define HOST_U32
#include <stdint.h>
#include <sys/syscall.h>
#include <unistd.h>
static long t_wall = 1000000, t_own;                      /* the clock and the sound thread's own time, us: they go on when a test says so */
static long t_syscall(long nr, int clock, void *to)
{
    int32_t *t = to; long us = clock == 1 ? __atomic_load_n(&t_wall, __ATOMIC_RELAXED) : __atomic_load_n(&t_own, __ATOMIC_RELAXED);
    (void)nr; t[0] = (int32_t)(us / 1000000); t[1] = (int32_t)(us % 1000000) * 1000; return 0;
}
#include "host.h"
#undef syscall                                            /* host.h leaves them all out */
#define syscall t_syscall
#include "../src/abi/rr108.h"
int xrr_call_hook_plain(uint32_t site, uint32_t callee, void *fn) { (void)site; (void)callee; (void)fn; return -1; }
int xrr_cfg(const char *k, char *o, size_t n) { (void)k; (void)o; (void)n; return 0; }
void xrr_code_lock(void) {}
void xrr_code_note(uint32_t at, const char *what) { (void)at; (void)what; }
void xrr_code_unlock(void) {}
void xrr_stock_rest_count(unsigned *drawn, unsigned *rested) { *drawn = 0; *rested = 0; }
int xrr_screen_watch(void (*f)(uint32_t, uint32_t, uint32_t, uint32_t)) { (void)f; return -1; }
static int t_hang, t_skip, t_wrote; static long t_gives = 64;
int xrr_sound_skip(void) { const int s = t_skip; t_skip = 0; return s; }
long xrr_sound_write(void *pcm, const void *buf, unsigned long frames)
{
    (void)pcm; (void)buf; (void)frames; __atomic_fetch_add(&t_wrote, 1, __ATOMIC_RELAXED);
    while (__atomic_load_n(&t_hang, __ATOMIC_ACQUIRE)) usleep(100);
    return t_gives;
}
static void picture(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { (void)a; (void)b; (void)c; (void)d; }
#undef PH_SET
#define PH_SET ((uintptr_t)picture)
#undef PROF_UPD_FN
#define PROF_UPD_FN ((uintptr_t)picture)
#include "../src/mods/prof/prof.c"
void xrr_wave_prof_enable(int on) { (void)on; }
int xrr_wave_prof(struct xrr_wave_prof *o) { memset(o, 0, sizeof *o); return -1; }

static void writes(int n) { for (int i = 0; i < n; i++) aw((void *)1, NULL, 64); }
static void pictures(int n) { for (int i = 0; i < n; i++) { w_set(0, 0, 0, 0); w_upd(0, 0, 0, 0); } }
/* the last line of its kind: how many, and how many a second */
static int last_line(const char *kind, const char *form, unsigned *n, unsigned *fps)
{
    *n = *fps = 0;
    for (int i = h_nlog - 1; i >= 0 && i > h_nlog - 250; i--) if (!strncmp(h_log[i % 256], kind, strlen(kind))) return sscanf(h_log[i % 256], form, n, fps);
    return 0;
}
#define SOUND(n, f) last_line("PROF_AUDIO", "PROF_AUDIO %*d s: %u writes, %u frames/s", n, f)
#define SCREEN(n, f) last_line("PROF_SCREEN", "PROF_SCREEN %*d s: PLAY screen %u frames, avg %*u.%*u ms max %*u.%*u ms; update %u", n, f)

static int t_stop; static unsigned long t_written;
static void *sound(void *a) { (void)a; while (!__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE)) { aw((void *)1, NULL, 64); __atomic_fetch_add(&t_written, 1, __ATOMIC_RELAXED); } return NULL; }
static void *screen(void *a) { (void)a; while (!__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE)) pictures(1); return NULL; }

/* a block that took so much of the thread's own time and so long altogether */
static void one(void *pcm, long own, long wall) { __atomic_fetch_add(&t_own, own, __ATOMIC_RELAXED); __atomic_fetch_add(&t_wall, wall, __ATOMIC_RELAXED); aw(pcm, NULL, 64); }
static void *blocks(void *a)                              /* all of a block belongs together: half of it is Beat FX */
{
    (void)a;
    for (long i = 0; !__atomic_load_n(&t_stop, __ATOMIC_ACQUIRE); i++) { long us = 2 * (100 + i * 7919 % 400); xrr_span_put(SP_BFX, (unsigned)us / 2, 0); one((void *)1, us, 1451); __atomic_fetch_add(&t_written, 1, __ATOMIC_RELAXED); }
    return NULL;
}
static void closely(void)                                 /* the steps of 25 us, the longest blocks, the guard */
{
    static struct xrr_prof_near n; char t[160]; void *const A = (void *)1, *const B = (void *)2;
    xrr_span_use(1); one(A, 600, 1451); one(A, 600, 1451); xrr_prof_near(&n);
    for (int i = 0; i < 100; i++) one(A, 610, 1451);
    xrr_span_put(SP_BFX, 300, 0); xrr_span_put(SP_CFX, 120, 0); one(A, 1200, 1500); one(A, 1500, 2600);
    xrr_prof_near(&n);
    snprintf(t, sizeof t, "N1 102 blocks in their steps of 25 us (%u, %u, %u, %u), %u close, %u late, %u gaps", n.blocks, n.step[24], n.step[48], n.step[60], n.close, n.late, n.gaps);
    CHECK(n.blocks == 102 && n.step[24] == 100 && n.step[48] == 1 && n.step[60] == 1 && n.close == 2 && n.late == 1 && n.gaps == 1 && n.gap_us == 2600 && n.us == 100 * 610 + 2700, t);
    CHECK(n.n == XRR_PROF_LONG && n.top[0].us == 1500 && n.top[1].us == 1200 && n.top[2].us == 610 && n.top[9].us == 610, "N2 the ten longest, the longest first");
    CHECK(n.top[1].part[PT_BEATFX] == 300 && n.top[1].part[PT_COLOR] == 120 && !n.top[0].part[PT_BEATFX] && n.part[PT_BEATFX] == 300, "N3 and what of ours ran in them");
    snprintf(t, sizeof t, "N4 kept from working: %u us in the longest block, %u in another", n.top[0].waited_us, n.top[2].waited_us); CHECK(n.top[0].waited_us == 1100 && n.top[2].waited_us == 841 && n.waited_us == 1100, t);
    CHECK(n.clocks >= 5 * n.blocks && n.clocks <= 7 * n.blocks, "N5 how often the clock was read for it");
    xrr_prof_near(&n); CHECK(!n.blocks && !n.n && !n.us && !n.gap_us, "N6 each look begins anew"); one(A, 700, 1451); xrr_prof_near(&n); CHECK(n.n == 1 && n.top[0].us == 700, "N7 also the longest ones");
    xrr_prof_guard(1300); one(A, 1290, 1451); CHECK(!xrr_prof_guarded(), "N8 the guard: below its limit"); one(A, 1310, 1451); one(A, 600, 1451); CHECK(xrr_prof_guarded(), "N9 one block over it, and it stays so");
    xrr_prof_guard(1300); CHECK(!xrr_prof_guarded(), "N10 set anew"); one(A, 600, 2500); CHECK(xrr_prof_guarded(), "N11 or one that came late"); xrr_prof_guard(0); one(A, 1400, 1451); CHECK(!xrr_prof_guarded(), "N12 no guard");
    xrr_prof_near(&n); for (int i = 0; i < 200; i++) { one(A, 500, 1400); one(B, 100, 51); } xrr_prof_near(&n);
    snprintf(t, sizeof t, "N13 two outputs in turn: %u blocks for 200, the longest %u us", n.blocks, n.top[0].us); CHECK(n.blocks >= 199 && n.blocks <= 201 && n.top[0].us == 600 && n.waited_us < 1500, t);
    pthread_t s; unsigned long told = 0; int torn = 0; for (int i = 0; i < 12; i++) one(A, 400, 1451); xrr_prof_near(&n); t_written = 0; t_stop = 0;
    pthread_create(&s, NULL, blocks, NULL);
    const long until = xrr_now_ms() + 20000;      /* a busy computer gives the writer no turn for a while: it goes on until both have worked, 20 s at most */
    for (int i = 0; i < 3000 || (xrr_now_ms() < until && __atomic_load_n(&t_written, __ATOMIC_RELAXED) < 2000); i++) { if (i >= 3000) usleep(200); xrr_prof_near(&n); told += n.blocks; for (int k = 0; k < n.n; k++) torn += n.top[k].part[PT_BEATFX] * 2 != n.top[k].us || (k && n.top[k].us > n.top[k - 1].us); }
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELEASE); pthread_join(s, NULL); xrr_prof_near(&n); told += n.blocks; xrr_span_use(0);
    snprintf(t, sizeof t, "N14 looked at again and again while it writes: %lu written, %lu told, %d torn", t_written, told, torn); CHECK(told == t_written && told > 1000 && !torn, t);
    one(A, 1400, 1451); xrr_prof_near(&n); CHECK(!n.blocks, "N15 no test, nothing is counted");
}

int main(void)
{
    unsigned n, f; char t[160];
    g_audio = 1; g_every = 1000; g_last_ms = xrr_now_ms();
    writes(100); pictures(20); later(1000); prof_poll();
    SOUND(&n, &f); CHECK(n == 100 && f > 6000 && f <= 6400, "P1 100 writes of 64 frames in a second");
    SCREEN(&n, &f); CHECK(n == 20 && f == 20, "P2 20 pictures and 20 updates");

    xrr_span_use(1);                                      /* a performance test for 10 s */
    for (int k = 0; k < 40; k++) { writes(1000); pictures(250); later(250); prof_poll(); }
    xrr_span_use(0);
    writes(100); pictures(20); later(1000); prof_poll();
    int got = SOUND(&n, &f); snprintf(t, sizeof t, "P3 the first line after it: its own second and nothing of the test (%u writes, %u frames/s)", n, f); CHECK(got == 2 && n == 100 && f <= 6400, t);
    SCREEN(&n, &f); snprintf(t, sizeof t, "P4 and the pictures too (%u)", n); CHECK(n == 20 && f == 20, t);

    struct xrr_prof_count a, b; xrr_prof_count(&a); xrr_span_use(1); writes(123); pictures(7); prof_poll(); xrr_prof_count(&b); xrr_span_use(0);
    CHECK(b.writes - a.writes == 123 && b.play_frames - a.play_frames == 7, "P5 the headroom test's own counts go on through all of it");
    t_gives = -32; writes(3); t_gives = -5; writes(2); t_gives = 64; later(1000); prof_poll();
    CHECK(log_has("underruns 3, other errors 2 (last -5)"), "P6 underruns and errors");

    /* the guard has just prepared the output: the pair's other block stays out, one time (sound.c) */
    const int wrote = t_wrote; t_skip = 1; const long left = aw_second((void *)2, NULL, 64), next = aw_second((void *)2, NULL, 64); t_skip = 1; const long first = aw_first((void *)1, NULL, 64);
    CHECK(left == 64 && next == 64 && first == 64 && !t_skip && t_wrote - wrote == 2, "P9 after a prepare one block is left out, and only before the next read");

    /* a sound output that stands still: the poll thread goes on, it waits for nothing of the sound's */
    pthread_t s, p; __atomic_store_n(&t_hang, 1, __ATOMIC_RELEASE); t_stop = 0; pthread_create(&s, NULL, sound, NULL); usleep(20000);
    int before = h_nlog; pictures(5); later(1000); prof_poll(); xrr_prof_count(&b);
    CHECK(h_nlog > before && SCREEN(&n, &f) && n == 5, "P7 the sound's write hangs: the screen's line still comes, with its pictures");
    __atomic_store_n(&t_hang, 0, __ATOMIC_RELEASE); __atomic_store_n(&t_stop, 1, __ATOMIC_RELEASE); pthread_join(s, NULL);

    /* the sound and the screen add while the lines are made: not one write is lost or told twice */
    later(1000); prof_poll(); t_written = 0; __atomic_store_n(&t_stop, 0, __ATOMIC_RELEASE);
    pthread_create(&s, NULL, sound, NULL); pthread_create(&p, NULL, screen, NULL);
    unsigned long told = 0;
    for (int i = 0; i < 400; i++) { int was = h_nlog; later(1000); prof_poll(); if (h_nlog != was && SOUND(&n, &f)) told += n; if (i % 20 == 0) usleep(1000); }
    __atomic_store_n(&t_stop, 1, __ATOMIC_RELEASE); pthread_join(s, NULL); pthread_join(p, NULL);
    later(1000); prof_poll(); SOUND(&n, &f); told += n;
    snprintf(t, sizeof t, "P8 401 lines while the sound writes: %lu written, %lu told", t_written, told); CHECK(told == t_written && told > 400, t);
    closely();
    RESULT();
}
