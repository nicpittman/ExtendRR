/* host_inject_test.c -- ExtendRR: the injector's call (src/loader/inject_call.h) against a target that is only played here: what no real one does
 * on demand. The straight way and the crashes run on a real ARM kernel too (not part of this folder); here are the failures in between.
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#define RBP_INJECT_TEST 1
enum { PTRACE_ATTACH = 1, PTRACE_DETACH, PTRACE_CONT, PTRACE_GETREGS, PTRACE_SETREGS, PTRACE_PEEKDATA, PTRACE_POKEDATA };
struct user_regs { unsigned long uregs[18]; };
#define STOP(sig) (((sig) << 8) | 0x7f)        /* as waitpid says it */
#define TOP 0x7ef03bb0UL
#define PID 2659

static struct user_regs R;                     /* the target's registers now */
static unsigned MEM[1024];                     /* its stack from TOP - 4096 up */
static long now;
static struct { long at; int status; unsigned long pc, sp, r0; } ev[8];      /* what it does by itself, after so many ms of running */
static int n_ev, i_ev, stopped, attached, stop_wish, stop_deaf, poke_fails_at, peek_fails, pokes, conts[8], n_cont, detached, sigs[8], n_sig, setregs_fails;
static long run_from;
static unsigned long pcs[600];                 /* where it stands at the first, second ... attach; 0 = as before */
static int n_pc, i_pc, held;                   /* held: attached so many times */
static int getregs_fails, cont_fails, detach_fails, back_fails;       /* refused so many times; back_fails: the registers, once the call has begun */
static long dies_at;                           /* the player is gone from then on */
static unsigned long call_cpsr;                /* what the call was started with */
#define SVC_AT 0x2ac940a0UL                    /* the one system call in its code */

static long ms_of(long sec, long nsec);        /* rbp_inject.c's own arithmetic on the player's clock */
static long h_ms(void) { return ms_of(now / 1000, now % 1000 * 1000000); }
static long begun;
static void h_nap(void) { if (++now - begun > 400000) { fprintf(stderr, "FAIL it waits for ever\nRESULT FAIL\n"); _exit(1); } }
static int stop_now(int status) { stopped = 1; return status ? PID : 0; }
static int h_wait(pid_t pid, int *status)
{
    (void)pid;
    if (dies_at && now >= dies_at) { *status = 9; return PID; }
    if (stopped) return 0;
    if (i_ev < n_ev && now - run_from >= ev[i_ev].at) {
        *status = ev[i_ev].status;
        if (ev[i_ev].pc || ev[i_ev].sp) { R.uregs[15] = ev[i_ev].pc == 1 ? 0 : ev[i_ev].pc; if (ev[i_ev].sp) R.uregs[13] = ev[i_ev].sp; R.uregs[0] = ev[i_ev].r0; }
        i_ev++;
        return stop_now(*status);
    }
    if (stop_wish && !stop_deaf) { stop_wish = 0; *status = STOP(SIGSTOP); return stop_now(1); }
    return 0;
}
static int h_signal(pid_t pid, int sig) { (void)pid; if (n_sig < 8) sigs[n_sig++] = sig; if (sig == SIGSTOP) stop_wish = 1; if (sig == SIGCONT) stop_wish = 0; return 0; }
static long h_ptrace(int what, pid_t pid, void *addr, void *data)
{
    unsigned long a = (unsigned long)addr;
    if (pid != PID) { errno = ESRCH; return -1; }
    if (what == PTRACE_ATTACH) { attached = 1; held++; stop_wish = 1; run_from = now; if (i_pc < n_pc) R.uregs[15] = pcs[i_pc++]; return 0; }
    if (!attached || !stopped) { errno = ESRCH; return -1; }
    switch (what) {
    case PTRACE_CONT: if (cont_fails && !--cont_fails) { errno = EIO; return -1; } if (n_cont < 8) conts[n_cont++] = (int)(long)data; stopped = 0; run_from = now; return 0;
    case PTRACE_DETACH: if (detach_fails) { detach_fails--; errno = EIO; return -1; } detached++; attached = stopped = 0; return 0;
    case PTRACE_GETREGS: if (getregs_fails && !--getregs_fails) { errno = EIO; return -1; } *(struct user_regs *)data = R; return 0;
    case PTRACE_SETREGS: if (back_fails && n_cont) { back_fails--; errno = EIO; return -1; } if (setregs_fails) { setregs_fails--; errno = EIO; return -1; } if (!n_cont) call_cpsr = ((struct user_regs *)data)->uregs[16]; R = *(struct user_regs *)data; return 0;
    case PTRACE_PEEKDATA: if (a - (TOP - 4096) >= 4096) { if (a < 0x1000 || a >= 0xffff0000UL) { errno = EIO; return -1; } errno = 0; return a == SVC_AT ? (long)(int)0xef000000 : (long)(int)0xe1a07000; }      /* its code */
        if (peek_fails) { errno = EIO; return -1; } errno = 0; return (long)(int)MEM[(a - (TOP - 4096)) / 4];
    case PTRACE_POKEDATA: if (++pokes == poke_fails_at) { errno = EIO; return -1; } MEM[(a - (TOP - 4096)) / 4] = (unsigned)(unsigned long)data; return 0;
    }
    return -1;
}
#include "../src/loader/rbp_inject.c"

static int fails;
static void ok(int good, const char *what) { fprintf(stderr, "%s %s\n", good ? "PASS" : "FAIL", what); fails += !good; }
static struct user_regs first;
static void fresh(void)
{
    memset(&R, 0, sizeof R); memset(ev, 0, sizeof ev); memset(conts, -1, sizeof conts); memset(sigs, 0, sizeof sigs);
    for (int i = 0; i < 1024; i++) MEM[i] = 0xa0000000u + (unsigned)i;
    for (int i = 0; i < 18; i++) R.uregs[i] = 0x100UL + (unsigned long)i;
    R.uregs[ARM_sp] = TOP; R.uregs[ARM_pc] = 0x2ac940a4UL; first = R;
    getregs_fails = cont_fails = detach_fails = back_fails = 0; dies_at = 0; now = begun = 1000; n_pc = i_pc = held = 0; call_cpsr = 0; n_ev = i_ev = attached = stop_wish = stop_deaf = poke_fails_at = peek_fails = pokes = n_cont = detached = n_sig = setregs_fails = 0; stopped = 0;
}
static int untouched(void)
{
    for (int i = 0; i < 1024; i++) if (MEM[i] != 0xa0000000u + (unsigned)i) return 0;
    return !memcmp(&R, &first, sizeof R);
}
static void event(long at, int status, unsigned long pc, unsigned long sp, unsigned long r0) { ev[n_ev].at = at; ev[n_ev].status = status; ev[n_ev].pc = pc; ev[n_ev].sp = sp; ev[n_ev++].r0 = r0; }
#define CALL_SP ((((TOP - 2048) & ~7UL) - 256) & ~7UL)
static const char *so = "/dev/shm/extendrr/extendrr_v1.2.0-test16.so";
static int call(void) { struct user_regs o; h_ptrace(PTRACE_GETREGS, PID, NULL, &o); return call_dlopen(PID, &o, 0x2b10bae4UL, so); }
/* A new target, held; then what it does or refuses from there on; then the call. An event with pc 1 stands for pc 0. */
#define THEN(...) do { fresh(); rc = take_hold(PID); __VA_ARGS__; if (!rc) rc = call(); } while (0)

int main(void)
{
    int rc;
    if (!freopen("/dev/null", "w", stdout)) return 1;
    THEN(event(100, STOP(SIGSEGV), 1, CALL_SP, 0x43d5fa0));
    ok(rc == 0 && untouched() && detached == 1 && n_cont == 1 && conts[0] == 0, "J1 the straight way: every register and every word of memory as before, let go once");

    THEN(poke_fails_at = 6);
    ok(rc == 1 && untouched() && detached == 1 && n_cont == 0 && pokes == 6 + 5, "J2 the sixth word cannot be written: the five before it are put back, nothing was started");
    THEN(peek_fails = 1);
    ok(rc == 1 && untouched() && detached == 1 && pokes == 0, "J3 what stands there cannot be read: nothing is written at all");
    THEN(event(50, STOP(SIGALRM), 0x2b000000UL, 0x7ef00000UL, 7); event(60, STOP(SIGSEGV), 1, CALL_SP, 0x43d5fa0));
    ok(rc == 0 && untouched() && n_cont == 2 && conts[1] == SIGALRM, "J4 a signal of the player's own during the call is given on to it and is not the end of the call");
    THEN(event(50, STOP(SIGTSTP), 0, 0, 0); event(60, STOP(SIGSEGV), 1, CALL_SP, 0x43d5fa0));
    ok(rc == 0 && untouched() && conts[1] == 0, "J5 a stop signal during the call is held back: nothing may freeze the player");
    THEN(event(50, STOP(SIGSEGV), 0x2b123450UL, CALL_SP - 64, 0x43d5fa0));
    ok(rc == 4 && untouched() && detached == 1, "J6 a crash somewhere else, with something in r0 that looks like a handle: not a success, the thread is put back");
    THEN(event(50, STOP(SIGSEGV), 1, CALL_SP - 40, 0x43d5fa0));
    ok(rc == 4 && untouched(), "J7 a jump to 0 from inside the call (the stack is not where dlopen leaves it): not a success");
    THEN(event(50, STOP(SIGSEGV), 1, CALL_SP, 0));
    ok(rc == 2 && untouched() && detached == 1, "J8 dlopen says no: told as that");
    THEN();
    ok(rc == 5 && untouched() && detached == 1 && sigs[0] == SIGSTOP && now < 1000 + CALL_MS + 200, "J9 a call that hangs: stopped after CALL_MS, put back, let go");
    THEN(stop_deaf = 1; event(CALL_MS + 1, STOP(SIGSEGV), 1, CALL_SP, 0x43d5fa0));
    ok(rc == 0 && untouched() && sigs[0] == SIGSTOP && sigs[n_sig - 1] == SIGCONT && !stop_wish, "J10 it returns just as it is asked to stop: a success, and that stop signal is taken back, or the whole player freezes");
    THEN(stop_deaf = 1; event(CALL_MS + 60000, STOP(SIGSEGV), 1, CALL_SP, 0x43d5fa0));
    ok(untouched() && detached == 1 && now > 1000 + CALL_MS + 59000, "J11 it hangs and does not even stop: we stay until it does, and put it back then");
    THEN(event(50, 9, 0, 0, 0));               /* killed by signal 9 */
    ok(rc == 1 && detached == 0, "J12 the player is gone: told, nothing more is done to it");
    THEN(setregs_fails = 1);
    ok(rc == 1 && untouched() && detached == 1 && n_cont == 0, "J13 the registers cannot be set: put back and let go, nothing was started");

    fresh(); stop_deaf = 1; event(ATTACH_MS + 5000, STOP(SIGSTOP), 0, 0, 0); rc = take_hold(PID);
    ok(rc == -1 && untouched() && detached == 1 && now > 1000 + ATTACH_MS + 4000, "J14 it does not stop for the attach: untouched, and let go when it does");
    fresh(); event(0, STOP(SIGCHLD), 0, 0, 0); rc = take_hold(PID);
    ok(rc == 0 && conts[0] == SIGCHLD && stopped, "J15 another signal comes before our stop: given on, and we wait for our own");
    /* The player's clock counts from power-on. After 1,000,000 s (11.6 days) the injector's began again at 0 */
#define LATE(before) (now = begun = 1000000000L - (before))
    fresh(); LATE(3000); rc = take_hold(PID); if (!rc) rc = call();
    ok(rc == 5 && untouched() && detached == 1 && now < begun + CALL_MS + 200, "J16 a call that hangs while the clock passes 1,000,000 s: stopped after CALL_MS as ever");
    fresh(); LATE(2000); stop_deaf = 1; event(ATTACH_MS + 5000, STOP(SIGSTOP), 0, 0, 0); rc = take_hold(PID);
    ok(rc == -1 && untouched() && detached == 1 && now > begun + ATTACH_MS + 4000 && now < begun + ATTACH_MS + 5200, "J17 the same for the attach");
    fresh(); LATE(50); event(100, STOP(SIGSEGV), 1, CALL_SP, 0x43d5fa0); rc = take_hold(PID); if (!rc) rc = call();
    ok(rc == 0 && untouched() && now < begun + 300, "J18 and a good call at that moment is a good call");

    /* only our own trap is the end of the call */
    THEN(event(50, STOP(SIGSEGV), 0x100, CALL_SP, 0x43d5fa0));
    ok(rc == 4 && untouched() && detached == 1, "J19 a crash at address 0x100 with the stack where dlopen leaves it: not a success");
    THEN(event(50, STOP(SIGSEGV), 4, CALL_SP, 0x43d5fa0));
    ok(rc == 4 && untouched(), "J20 nor one at address 4");

    /* where it stands when we take it */
#define HOLD(...) do { struct user_regs o; fresh(); __VA_ARGS__; rc = hold_at_rest(PID, &o); same = !memcmp(&o, &R, sizeof o) && pokes == 0 && !n_cont; first = R; } while (0)
    int same;
    HOLD();
    ok(rc == 0 && same && held == 1 && !detached && stopped, "J21 it stands behind a system call: taken at once");
    HOLD(pcs[0] = SVC_AT; n_pc = 1);
    ok(rc == 0 && same && held == 1, "J22 or at one that the kernel is about to start again: the same");
    HOLD(pcs[0] = 0x10190; pcs[1] = 0x33d1e8; pcs[2] = SVC_AT + 4; n_pc = 3);
    ok(rc == 0 && same && held == 3 && detached == 2 && stopped && R.uregs[15] == SVC_AT + 4, "J23 in the middle of something, twice: let go each time, untouched, and taken where it stands at a system call");
    HOLD(R.uregs[16] |= 0x20; pcs[0] = SVC_AT + 4; n_pc = 1);
    ok(rc == 0 && held > 100, "J24 in Thumb code the same word is no system call");
    HOLD(pcs[0] = 0xffff0fc8UL; pcs[1] = 0; pcs[2] = SVC_AT + 4; n_pc = 3);
    ok(rc == 0 && same && held == 3, "J25 in the kernel's page, or nowhere: that cannot be read, so it is asked again");
    HOLD(pcs[0] = 0x10190; n_pc = 1; R.uregs[16] = 0x600fdb30UL);
    ok(rc == 0 && same && held > 100 && detached == held - 1 && now >= begun + REST_MS && now < begun + REST_MS + 50, "J26 it never rests: after REST_MS it goes on as it always did");
    event(100, STOP(SIGSEGV), 1, CALL_SP, 0x43d5fa0); rc = call();
    ok(rc == 0 && untouched() && call_cpsr == (0x600fdb30UL & ~0x0700fc20UL) && R.uregs[16] == 0x600fdb30UL, "J27 and dlopen starts as ARM code also when the thread was in Thumb code: only for the call");
    HOLD(stop_deaf = 1; event(ATTACH_MS + 10, 9, 0, 0, 0));
    ok(rc == -1 && !detached, "J28 it does not stop and then ends: told, as without this");
    /* something is refused after the call was begun. getregs_fails, cont_fails: which one of them, counted from 1 */
#define GOOD event(100, STOP(SIGSEGV), 1, CALL_SP, 0x43d5fa0)
    THEN(GOOD; back_fails = 5);
    ok(rc == 0 && untouched() && detached == 1, "J29 the registers are refused five times: asked again, put back, let go; never left at address 0");
    THEN(GOOD; back_fails = 9000);
    ok(rc == 0 && untouched() && detached == 1 && now > 1000 + 9000, "J30 for nine seconds: we stay with it, and put it back then");
    THEN(GOOD; back_fails = 100000; dies_at = 3000);
    ok(rc == 1 && !detached && now < 3100, "J31 the player ends meanwhile: told, and we do not ask for ever");
    THEN(GOOD; getregs_fails = 2);
    ok(rc == 1 && untouched() && detached == 1, "J32 what it did cannot be read: no success, put back and let go all the same");
    THEN(event(50, STOP(SIGALRM), 0x2b000000UL, 0x7ef00000UL, 7); cont_fails = 2);
    ok(rc == 1 && untouched() && detached == 1, "J33 it cannot be sent on in the middle of the call: the same");
    THEN(cont_fails = 1; setregs_fails = 0);
    ok(rc == 1 && untouched() && detached == 1 && n_cont == 0, "J34 the call cannot be started: the same");
    THEN(GOOD; detach_fails = 3);
    ok(rc == 0 && untouched() && detached == 1, "J35 the letting go is refused three times: asked again");
    THEN(GOOD; poke_fails_at = (int)(strlen(so) + 4) / 4 + 2);
    { int other = 0; for (int i = 0; i < 1024; i++) other += MEM[i] != 0xa0000000u + (unsigned)i;
      ok(rc == 0 && !memcmp(&R, &first, sizeof R) && detached == 1 && other == 1, "J36 one word of the path stays below its stack, where nobody reads: the library is in, so it is a success, and the thread goes on"); }
    fprintf(stderr, fails ? "RESULT FAIL (%d)\n" : "RESULT ALL_PASS\n", fails);
    return fails != 0;
}
