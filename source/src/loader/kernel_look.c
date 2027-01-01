/* kernel_look.c -- ExtendRR: does the player's kernel keep the fast registers over a signal? A test on itself, nothing else.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For the injector. A gentler way to bring a library in would stand on one promise of the kernel: a program that is interrupted by a signal gets
 * every register back as it was, the 32 fast ones (VFP, NEON) and their status word too, also when it goes on on the other core. This program
 * tries that on itself some thousand times: it fills the registers, sends itself a signal, spoils them all in the handler, moves to the other
 * core there, and compares what comes back. It also looks at how the kernel lays them down on the stack.
 *
 * It asks the player nothing and sends it nothing: the only process it knows is its own, and the only files it makes are its two in our own
 * folder in RAM. Only a private test stick has it, in the place of the look at the flash (autoexec.in.sh, storage_look.c), started after the
 * player runs, behind everything else (nice 19). Its lines are taken into the log by the library (core/xrr_storage.c). It ends by itself, but where
 * it is built with the 3D chip's arithmetic: then it waits for the Tests page to ask for that, up to 6 hours. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "bare/svc.h"

#ifndef LOOK_FOLDER
#define LOOK_FOLDER "/dev/shm/extendrr/"
#endif
#define OUT LOOK_FOLDER "storage.txt"
enum { ROUNDS = 4000, MOST_MS = 20000, REST_EVERY = 50, WINCH = 28, URG = 23, USR2 = 12 };
enum { NR_access = 33, NR_kill = 37, NR_rt_sigprocmask = 175, NR_sched_setaffinity = 241, NR_getcpu = 345 };
enum { REGSPACE = 232, SIGMASK = 104, VFP_MAGIC = 0x56465001, VFP_SIZE = 288 };       /* struct ucontext and vfp_sigframe of Linux 3.0, ARM */

struct regs { uint64_t d[32]; uint32_t fpscr; };
void kl_round(const struct regs *in, struct regs *out, int pid, int sig);      /* fills all of them, sends the signal, writes down what is there afterwards */
void kl_spoil(void); void kl_back(void);
__asm__(".text\n.arm\n.fpu neon\n.align 2\n.globl kl_round\n.type kl_round, %function\nkl_round:\n"
        " push {r4-r8, lr}\n mov r4, r0\n mov r5, r1\n vldmia r4!, {d0-d15}\n vldmia r4!, {d16-d31}\n ldr r6, [r4]\n vmsr fpscr, r6\n"
        " mov r0, r2\n mov r1, r3\n mov r7, #37\n svc #0\n"
        " vmrs r6, fpscr\n vstmia r5!, {d0-d15}\n vstmia r5!, {d16-d31}\n str r6, [r5]\n pop {r4-r8, pc}\n"
        ".globl kl_back\n.type kl_back, %function\nkl_back:\n mov r7, #173\n svc #0\n"
        ".globl kl_spoil\n.type kl_spoil, %function\nkl_spoil:\n"
        " vmov.i8 q0, #0xa5\n vmov q1, q0\n vmov q2, q0\n vmov q3, q0\n vmov q4, q0\n vmov q5, q0\n vmov q6, q0\n vmov q7, q0\n"
        " vmov q8, q0\n vmov q9, q0\n vmov q10, q0\n vmov q11, q0\n vmov q12, q0\n vmov q13, q0\n vmov q14, q0\n vmov q15, q0\n"
        " mov r0, #0\n vmsr fpscr, r0\n bx lr\n");

static char g_out[2000]; static unsigned g_n;
static void say(const char *s) { while (*s && g_n < sizeof g_out - 1) g_out[g_n++] = *s++; }
static void num(long v) { char d[16]; int n = 0; if (v < 0) { say("-"); v = -v; } do d[n++] = (char)('0' + v % 10); while ((v /= 10)); while (n) { char c[2] = { d[--n], 0 }; say(c); } }
static void hex(uint32_t v) { for (int i = 28; i >= 0; i -= 4) { char c[2] = { "0123456789abcdef"[v >> i & 15], 0 }; say(c); } }
static long now_ms(void) { int32_t t[2] = { 0, 0 }; svc4(NR_clock_gettime, 1, (long)t, 0, 0); return t[0] * 1000L + t[1] / 1000000; }
static void rest(int ms) { int32_t t[2] = { ms / 1000, ms % 1000 * 1000000 }; svc4(NR_nanosleep, (long)t, 0, 0, 0); }
static unsigned core(void) { unsigned c = 9; svc4(NR_getcpu, (long)&c, 0, 0, 0); return c; }

static int differ(const void *a, const void *b, unsigned words) { const uint32_t *x = a, *y = b; while (words--) if (*x++ != *y++) return 1; return 0; }
static struct regs g_in, g_back; static volatile uint32_t g_frame[6];
static volatile long g_came, g_laid_wrong, g_mark_wrong, g_moved;
static void handler(int sig, void *info, void *uc)
{
    const uint32_t *w = (const uint32_t *)((const char *)uc + REGSPACE); const unsigned was = core();
    (void)sig; (void)info;
    g_came++;
    g_frame[0] = w[0]; g_frame[1] = w[1]; g_frame[2] = w[2 + 64]; g_frame[3] = w[2 + 66]; g_frame[4] = w[2 + 67]; g_frame[5] = w[2 + 68];      /* mark, size, status word, and the state of the unit */
    if (w[0] != VFP_MAGIC || w[1] != VFP_SIZE) g_mark_wrong++;
    else if (differ(w + 2, g_in.d, 64) || w[2 + 64] != g_in.fpscr) g_laid_wrong++;
    uint32_t other = was ? 1 : 2; svc4(NR_sched_setaffinity, 0, 4, (long)&other, 0);
    if (core() != was) g_moved++;
    kl_spoil();
}
static void mask_now(uint32_t m[2]) { m[0] = m[1] = 0; svc4(NR_rt_sigprocmask, 0, 0, (long)m, 8); }

#ifdef CHIP_SUM
/* The second half: chip_sum.c, the 3D chip's arithmetic. It lies in this program, and only when the Tests page asks for it (chip.run) it is written into our
 * folder in RAM, started as a process of its own, and ended from here if it has not come back after 40 s, or at once when the page says stop. */
extern const char kl_chip[], kl_chip_end[];
__asm__(".section .rodata\n.balign 4\n.globl kl_chip\nkl_chip:\n.incbin \"" CHIP_SUM "\"\n.globl kl_chip_end\nkl_chip_end:\n.byte 0\n.text\n");
#define HERE LOOK_FOLDER "chip.here"
#define ASKS LOOK_FOLDER "chip.run"
#define INFO LOOK_FOLDER "chip.info"
#define PLAYS LOOK_FOLDER "chip.plays"
#define STOP LOOK_FOLDER "chip.stop"
#define TEXT LOOK_FOLDER "chip.txt"
#define PROG LOOK_FOLDER "chip_sum"
enum { CHIP_MS = 40000, PLAYS_MS = 72000, GIVE_MS = 3000, WAIT_H = 6 };
static int there(const char *f) { return !svc4(NR_access, (long)f, 0, 0, 0); }
static int puts_down(const char *name, const char *p, long n, int mode)
{
    const int f = open(name, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, mode);
    if (f < 0) return -1;
    while (n > 0) { const long w = write(f, p, n); if (w <= 0) break; p += w; n -= w; }
    close(f);
    return n ? -1 : 0;
}
static void ends(const char *how, long v)
{
    const int f = open(TEXT, O_WRONLY | O_APPEND | O_NOFOLLOW | O_CLOEXEC);
    g_n = 0; say("CHIP_SUM end "); say(how); num(v); say("\n");
    if (f >= 0) { write(f, g_out, g_n); close(f); }
}
static void one_run(int how)
{
    static char *const PLAY_ARG[] = { (char *)PROG, (char *)"4", 0 }, *const ENV[] = { 0 };
    char *const *arg = PLAY_ARG; static char *const ONLY[] = { (char *)PROG, (char *)"1", 0 }, *const INFO_ARG[] = { (char *)PROG, (char *)"--info", 0 };
    int st = 0, playing = how == 2; const long t0 = now_ms(), limit = playing ? PLAYS_MS : CHIP_MS; long r = 0; int killed = 0;
    if (how == 0) arg = ONLY; else if (how == 1) arg = INFO_ARG;
    unlink(TEXT); unlink(PROG);
    if (puts_down(TEXT, "", 0, 0600)) return;
    if (puts_down(PROG, kl_chip, kl_chip_end - kl_chip, 0700)) { ends("not started, error ", 0); unlink(PROG); return; }
    const long pid = svc4(NR_fork, 0, 0, 0, 0);
    if (!pid) { svc4(NR_execve, (long)PROG, (long)arg, (long)ENV, 0); svc4(NR_exit_group, 127, 0, 0, 0); }
    if (pid < 0) { ends("not started, error ", pid); unlink(PROG); return; }
    while (!(r = svc4(NR_wait4, pid, (long)&st, 1 /* do not wait */, 0))) {
        const long went = now_ms() - t0;
        if (!killed && (went > limit || there(STOP))) { killed = went > limit ? 1 : 2; svc4(NR_kill, pid, 9, 0, 0); }
        if (killed && went > limit + GIVE_MS) break;
        rest(100);
    }
    unlink(PROG); unlink(STOP);
    if (!r) ends("it does not go away: the driver holds it, ms ", now_ms() - t0);
    else if (killed) ends(killed == 1 ? "stopped, the chip did not answer, ms " : "stopped by hand, ms ", now_ms() - t0);
    else if (st & 127) ends("it ended with signal ", st & 127);
    else ends("code ", st >> 8 & 255);
}
static void waits(void)
{
    const long t0 = now_ms();
    unlink(ASKS); unlink(INFO); unlink(PLAYS); unlink(STOP); unlink(HERE);
    if (puts_down(HERE, "", 0, 0600)) return;
    while (now_ms() - t0 < WAIT_H * 3600000L) {
        rest(500);
        if (there(INFO)) { unlink(INFO); one_run(1); }
        else if (there(PLAYS)) { unlink(PLAYS); one_run(2); }
        else if (there(ASKS)) { unlink(ASKS); one_run(0); }
    }
    unlink(HERE);
}
#endif

static int looks(void);
int main(void)
{
    const int no = looks();
#ifdef CHIP_SUM
    waits();
#endif
    return no;
}
static int looks(void)
{
    const long t0 = now_ms(); long n = 0, wrong = 0, status = 0, masks = 0; const int pid = (int)svc4(NR_getpid, 0, 0, 0, 0);
    struct { void *h; unsigned long flags; void *back; uint32_t mask[2]; } a = { (void *)handler, 0x04000004ul /* RESTORER, SIGINFO */, (void *)kl_back, { 1u << (URG - 1) | 1u << (WINCH - 1), 0 } };
    uint32_t mine[2] = { 1u << (USR2 - 1), 0 }, is[2];
    unlink(OUT); unlink(OUT ".tmp");
    if (svc4(NR_rt_sigaction, WINCH, (long)&a, 0, 8) || svc4(NR_rt_sigaction, URG, (long)&a, 0, 8) || svc4(NR_rt_sigprocmask, 2, (long)mine, 0, 8)) { say("KERNEL refused: no handler to be had\n"); goto end; }
    for (; n < ROUNDS && now_ms() - t0 < MOST_MS; n++) {
        for (int i = 0; i < 32; i++) g_in.d[i] = 0x0123456789abcdefull * (uint64_t)(n * 32 + i + 1);
        g_in.fpscr = (uint32_t)(n & 3) << 22 | (uint32_t)(n >> 2 & 15) << 28 | (n & 64 ? 0x10u : 0);        /* rounding, flags, one sticky bit */
        memset(&g_back, 0, sizeof g_back);
        kl_round(&g_in, &g_back, pid, n & 1 ? URG : WINCH);
        wrong += differ(g_in.d, g_back.d, 64); status += g_in.fpscr != g_back.fpscr;
        mask_now(is); masks += is[0] != mine[0] || is[1] != mine[1];
        if (n % REST_EVERY == REST_EVERY - 1) rest(1);
    }
    say("KERNEL rounds "); num(n); say(", signals "); num(g_came); say(", registers wrong "); num(wrong); say(", status word wrong "); num(status); say(", signal mask wrong "); num(masks);
    say(", continued on the other core "); num(g_moved); say("\nKERNEL frame mark "); hex(g_frame[0]); say(" size "); num((long)g_frame[1]); say(" at "); num(REGSPACE); say(", mark wrong "); num(g_mark_wrong);
    say(", laid down wrong "); num(g_laid_wrong); say(", state "); hex(g_frame[3]); say(" "); hex(g_frame[4]); say(" "); hex(g_frame[5]); say("\n");
    say(n && g_came == n && !wrong && !status && !masks && !g_mark_wrong && !g_laid_wrong ? g_moved ? "KERNEL result: as expected\n" : "KERNEL result: as expected, but it never changed cores\n" : "KERNEL result: NOT as expected\n");
end:
    say("KERNEL end after "); num(now_ms() - t0); say(" ms\n");
    const int o = open(OUT ".tmp", O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (o < 0) return 1;
    unsigned at = 0; while (at < g_n) { const long w = write(o, g_out + at, g_n - at); if (w <= 0) break; at += (unsigned)w; }
    close(o);
    return at == g_n && !rename(OUT ".tmp", OUT) ? 0 : 1;
}
