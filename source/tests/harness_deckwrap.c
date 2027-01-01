/* harness_deckwrap.c -- ExtendRR tests: deck C while the player's 32-bit clock begins again (mode deckc_wrap).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A long has 32 bits on the player: microseconds in one begin again at the other end 35.8 minutes after power-on, and then
 * every 71.6 minutes. A Mac hides that. Here the library's own ARM code runs with a clock that starts shortly before that
 * moment, and deck C plays over it: it must go on correcting, open and close with the crossfader, and be stopped by its guard. */
#include <stdarg.h>
#include <dlfcn.h>
static int32_t dw_shift;                         /* seconds, only for the monotonic clock as the library reads it */
/* Side by side every mode has a pair of processors (tools/bench_mode.sh): the player's processor 0 or 1 -> its own, -1 = the numbers as they are */
static int dw_cpu(int which)
{
    static int cpu[2] = { -2, -2 };
    if (cpu[1] == -2) { const char *a = getenv("BENCH_CPU0"), *b = getenv("BENCH_CPU1"); int on = a && b && *a && *b; cpu[0] = on ? atoi(a) : -1; cpu[1] = on ? atoi(b) : -1; }
    return cpu[which];
}
long syscall(long nr, ...)                       /* the library's calls bind here, as those of ioctl() do */
{
    static long (*real)(long, ...); long a[6]; va_list ap;
    va_start(ap, nr); for (int i = 0; i < 6; i++) a[i] = va_arg(ap, long); va_end(ap);
    if (!real) real = (long (*)(long, ...))dlsym(RTLD_NEXT, "syscall");
    if ((nr == 241 || nr == 242) && dw_cpu(1) >= 0 && a[1] >= 4 && a[2]) {      /* sched_setaffinity, sched_getaffinity */
        uint32_t big[4] = { 0 }, *m = (uint32_t *)a[2];
        if (nr == 241) { for (int c = 0; c < 2; c++) if (*m >> c & 1) big[dw_cpu(c) / 32 & 3] |= 1u << dw_cpu(c) % 32; return real(nr, a[0], (long)sizeof big, (long)big, 0L, 0L, 0L); }
        long got = real(nr, a[0], (long)sizeof big, (long)big, 0L, 0L, 0L); if (got <= 0) return got;
        *m = 0; for (int c = 0; c < 2; c++) if (big[dw_cpu(c) / 32 & 3] >> dw_cpu(c) % 32 & 1) *m |= 1u << c;
        return 4;
    }
    long rc = real(nr, a[0], a[1], a[2], a[3], a[4], a[5]);
    if (nr == 263 && a[0] == 1 && !rc && dw_shift) *(int32_t *)a[1] += dw_shift;
    return rc;
}
#define DW_AT 2147                               /* 2^31 microseconds are 2147.48 seconds */
static double dw_now(void) { int32_t t[2] = { 0, 0 }; syscall(263, 1, t); return t[0] + t[1] / 1e9 - 2147.483648; }     /* seconds since it began again */
static void dw_clock(int before) { dw_shift = 0; dw_shift = DW_AT - before - (int32_t)(dw_now() + 2147.483648); }
static int dw_until(double t) { int early = dw_now() < t; while (dw_now() < t) usleep(20000); return early; }

/* deck 1 is pushed forward a little, as a hand on the wheel does it: deck C has to come after it by itself */
static int dw_comes_after(int ms)
{
    dq_put(0, dq_pos(0) + ms * 441 / 10, 1); usleep(600000); dq_count(); usleep(900000); int off = dq.late_us;
    usleep(6000000); int ok = dq_intime(6000, 5000);
    printf("    deck 1 pushed %d ms at %.1f s: up to %.1f ms off just after it\n", ms, dw_now() - 13.5, off / 1000.0);
    return ok && off > abs(ms) * 500;
}
static void deckc_wrap(void)
{
    struct xrr_deckc_now w; unsigned m;
    if (!dq_hear || !dq_now) return;
    cv_ic[0][IC_XF_SIDE / 4] = cv_ic[1][IC_XF_SIDE / 4] = 0; cv_cross(0.5f); dq_fresh();
    MCHECK(dq_hear(XRR_DC_PHONES, 2, 303) == 0 && dq_state(XRR_DC_PLAYS, 25000, &w), "DW1 deck C plays, in the headphones"); usleep(3000000);
    MCHECK(dw_comes_after(30) && dw_now() < 0, "DW2 before the clock begins again: deck 1 is pushed 30 ms, deck C comes after it");
    MCHECK(dw_until(1.0), "DW3 it plays while the clock begins again"); dq_now(&w);
    MCHECK(w.state == XRR_DC_PLAYS && w.in_time == 1 && !DLOG("DECKC STOPPED"), "DW4 it plays on and is in time, and the guard saw no gap");
    MCHECK(dw_comes_after(30), "DW5 after it: deck 1 is pushed 30 ms, deck C still comes after it"); MCHECK(dw_comes_after(-30), "DW6 and the other way");
    dq_put(0, dq_pos(0), 1.01); cv_stat[0][5] = 14145; usleep(6000000); MCHECK(dq_intime(6000, 5000) && !dq_bar, "DW7 deck 1's slider goes to +1 %: it follows and lies on the beats");
    m = dq.master; MCHECK(dq_hear(XRR_DC_XFADER, 0, 0) == 0, "DW8 on the crossfader"); usleep(1000000); cv_cross(0.7f); usleep(1000000); dq_now(&w);
    MCHECK(w.waits && dq.master == m, "DW9 it was not at its silent end yet: the master is the two decks bit for bit");
    cv_cross(0); usleep(500000); cv_cross(0.8f); usleep(1000000); dq_now(&w); MCHECK(w.fader == 3 && dq.master > m && dq.left == 0, "DW10 from the silent end it opens");
    cv_cross(0); usleep(600000); m = dq.master; usleep(1000000); MCHECK(dq.master == m, "DW11 and closes: bit for bit again"); cv_cross(0.8f); usleep(600000); dq.hold = 1300;
    MCHECK(dq_state(XRR_DC_ENDED, 4000, &w) && !strncmp(w.say, "A GAP OF ", 9) && dq_gone(6000), "DW12 a gap: the guard ends it, all hooks are out"); dq_hear(XRR_DC_STOP, 0, 0);
}
