/* inject_call.h -- rbp_inject's one call in the player's main thread, and the way back out of it.
 * Part of RRFX. Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR). License: GPL-3.0-or-later (see LICENSE).
 *
 * The sequence is the one that every release since RRFX v1.0.16 has used on real players: stop the main thread, write the
 * library's path far below its stack pointer, dlopen(path, RTLD_NOW) with 0 as the return address, wait for the trap at 0,
 * put every register back, let go. What is new (December 2026) is what happens when it does not go like that:
 *  - every wait has an end. A call that hangs is stopped after CALL_MS and the thread goes back to where it was;
 *  - only the trap we set up counts as the end of the call: SIGSEGV, at address 0, with the stack where dlopen leaves it;
 *  - a signal of the player's own that comes meanwhile is given on to it, and the call goes on;
 *  - a crash inside the call is told apart and never reported as a success. The thread goes back to where it was;
 *  - what stood in the target's memory where the path goes is put back, also when writing it failed half way.
 * After a hang or a crash the library is half loaded: the loader's marker stays, and only a power-off cleans that up.
 *
 * NEVER leave while the target is still ours in the middle of a call. When a tracer goes away its target runs on by itself: it would
 * then return to address 0 and take the player down. So this waits for as long as it takes to get the thread back. The one
 * who must not wait is the loader: rbp_inject.c runs this in a process of its own and goes home without it (say_end).
 * The two waits without an end (wait_for(pid, &status, -1)) stay as they are: a thread that does not even stop sits deep in the kernel, nobody can change
 * its registers there, so letting go could only end in address 0, while staying costs one sleeping process and gives the thread back the moment it stops.
 *
 * All system calls go through the h_ functions: tests/host_inject_test.c puts a target of its own there. */
#ifndef RBP_INJECT_CALL_H
#define RBP_INJECT_CALL_H

#ifndef ATTACH_MS
#define ATTACH_MS 5000                         /* the main thread stops within milliseconds, unless it waits for a disk */
#endif
#ifndef CALL_MS
#define CALL_MS 20000                          /* on the player: about 0.1 s for all modules (19-v1.2.0-test14, 41680 to 41787 ms) */
#endif
#ifndef STOP_MS
#define STOP_MS 3000
#endif
#ifndef REST_MS
#define REST_MS 1000                           /* so long it is asked again until it stands at a system call. In 41 of 41 starts on players it did at once */
#endif
#define WORDS (SO_PATH_CAP / 4)
#define SVC 0xef000000UL                       /* svc #0: every system call of the player's C library */
#define THUMB_BITS 0x0700fc20UL                /* in cpsr: Thumb, Jazelle, and where in an IT block */

enum { ENDED = -1, NOTHING = 0, STOPPED = 1 };

/* Until the target stops, ends, or the time is over; ms < 0 = for as long as it takes. */
static int wait_for(pid_t pid, int *status, long ms)
{
    long t0 = h_ms();
    for (;;) {
        int r = h_wait(pid, status);
        if (r == pid) return WIFSTOPPED(*status) ? STOPPED : ENDED;
        if (r < 0) return ENDED;
        if (ms >= 0 && h_ms() - t0 >= ms) return NOTHING;
        h_nap();
    }
}

static int is_stop(int sig) { return sig == SIGSTOP || sig == SIGTSTP || sig == SIGTTIN || sig == SIGTTOU; }
static int is_crash(int sig) { return sig == SIGSEGV || sig == SIGBUS || sig == SIGILL || sig == SIGFPE || sig == SIGABRT || sig == SIGTRAP; }

static int let_go(pid_t pid)
{
    if (h_ptrace(PTRACE_DETACH, pid, NULL, NULL) != 0) { printf("RESULT=DETACH_FAILED errno=%d\n", errno); return -1; }
    printf("RBP_INJECT=detached\n");
    return 0;
}

static long held_from;                         /* when the thread stopped for us */
/* Attach, and wait for our own SIGSTOP. Another signal can come first: it is the player's and is given on. */
static int take_hold(pid_t pid)
{
    int status = 0, r;
    long t0 = h_ms();
    if (h_ptrace(PTRACE_ATTACH, pid, NULL, NULL) != 0) { printf("RESULT=ATTACH_FAILED errno=%d\n", errno); return -1; }
    for (;;) {
        long left = ATTACH_MS - (h_ms() - t0);
        r = wait_for(pid, &status, left > 0 ? left : 0);
        if (r == NOTHING) {                    /* nothing was changed yet. The loader goes on; we stay to let the thread go as soon as it stops */
            printf("RESULT=ATTACH_TIMEOUT\n");
            say_end(1);
            while ((r = wait_for(pid, &status, -1)) == STOPPED && WSTOPSIG(status) != SIGSTOP) h_ptrace(PTRACE_CONT, pid, NULL, (void *)(long)WSTOPSIG(status));
            if (r == STOPPED) h_ptrace(PTRACE_DETACH, pid, NULL, NULL);
            return -1;
        }
        if (r == ENDED) { printf("RESULT=TARGET_ENDED status=%d\n", status); return -1; }
        if (WSTOPSIG(status) == SIGSTOP) { held_from = h_ms(); return 0; }
        printf("RBP_INJECT=gave_on signal=%d\n", WSTOPSIG(status));
        if (h_ptrace(PTRACE_CONT, pid, NULL, (void *)(long)WSTOPSIG(status)) != 0) { printf("RESULT=TARGET_ENDED errno=%d\n", errno); return -1; }
    }
}

/* Does it stand at a system call (behind it, or at it when the kernel is about to start it again)? The call uses d0 to d7, d16 to d31 and the flags
 * of the floating point unit, as every C function may, and they are not put back. At a system call nobody misses them: all of the player's are in
 * functions of its C library, and whoever called those counts on none of them. In the middle of a calculation they would be missed.
 * Putting them back is no way: the player's kernel has PTRACE_SETVFPREGS, but it can lose what it is given (it restores the mark "this processor has
 * them already", so with two processors the thread may go on with the old ones; mended in Linux 4.12). */
static int at_system_call(pid_t pid, const struct user_regs *r)
{
    const unsigned long pc = r->uregs[ARM_pc];
    if (r->uregs[ARM_cpsr] & THUMB_BITS) return 0;
    for (int i = 0; i < 2; i++) {
        errno = 0;
        const long w = h_ptrace(PTRACE_PEEKDATA, pid, (void *)(pc - 4 * (unsigned long)i), NULL);
        if (!(w == -1 && errno) && ((unsigned long)w & 0xffffffffUL) == SVC) return 1;
    }
    return 0;
}

/* take_hold, and the registers; elsewhere than at a system call it is let go and asked again, a millisecond later. The main thread of the player sleeps
 * nearly all the time. If it does not within REST_MS we go on as every version before did. Only looks: nothing is written to it. */
static int hold_at_rest(pid_t pid, struct user_regs *r)
{
    long t0 = h_ms();
    for (int tries = 1; ; tries++) {
        if (take_hold(pid) != 0) return -1;
        if (h_ptrace(PTRACE_GETREGS, pid, NULL, r) != 0) { printf("RESULT=GETREGS_FAILED errno=%d\n", errno); let_go(pid); return -1; }
        const int rests = at_system_call(pid, r);
        if (rests || h_ms() - t0 >= REST_MS) {
            printf("RBP_INJECT=attached_and_stopped\nRBP_INJECT=%s tries=%d r7=%lu\n", rests ? "at_a_system_call" : "not_at_a_system_call", tries, r->uregs[7]);      /* r7: which one */
            return 0;
        }
        if (h_ptrace(PTRACE_DETACH, pid, NULL, NULL) != 0) { printf("RESULT=DETACH_FAILED errno=%d\n", errno); return -1; }
        h_nap();
    }
}

/* The path into the target's memory, word by word; what stood there goes to was[] first. Returns how many words were changed, or -1 - that when it failed. */
static int put_path(pid_t pid, unsigned long at, const char *path, size_t len, long *was)
{
    int n = (int)((len + 3) / 4), i;
    for (i = 0; i < n; i++) {                  /* read them all before the first is written */
        errno = 0;
        was[i] = h_ptrace(PTRACE_PEEKDATA, pid, (void *)(at + (unsigned long)i * 4), NULL);
        if (was[i] == -1 && errno) { printf("RESULT=PEEK_STACK_FAILED errno=%d\n", errno); return -1; }
    }
    for (i = 0; i < n; i++) {
        long word = 0;
        size_t left = len - (size_t)i * 4;
        memcpy(&word, path + i * 4, left < 4 ? left : 4);
        if (h_ptrace(PTRACE_POKEDATA, pid, (void *)(at + (unsigned long)i * 4), (void *)word) != 0) { printf("RESULT=POKE_STRING_FAILED errno=%d\n", errno); return -1 - i; }
    }
    return n;
}

static int put_back(pid_t pid, unsigned long at, const long *was, int n)
{
    int bad = 0;
    for (int i = 0; i < n; i++) if (h_ptrace(PTRACE_POKEDATA, pid, (void *)(at + (unsigned long)i * 4), (void *)was[i]) != 0) bad++;
    printf("RBP_INJECT=memory_restored words=%d of %d\n", n - bad, n);
    return bad;
}

/* The whole call. The target is stopped and orig holds its registers. 0 = the library is in. */
/* After the call was begun the thread is only let go with its own registers: with others it would go on inside dlopen and then to address 0, and so it
 * would if we ended. So what gives them back, and the letting go after it, is asked for again until it works or the thread is no more. -1 = it is no more. */
static int insist(pid_t pid, int what, void *data, const char *name)
{
    long t0 = h_ms();
    int status = 0, said = 0;
    while (h_ptrace(what, pid, NULL, data) != 0) {
        if (!said) { printf("RBP_INJECT=%s_refused errno=%d\n", name, errno); said = 1; }
        if (wait_for(pid, &status, 0) == ENDED) { printf("RESULT=TARGET_ENDED status=%d\n", status); return -1; }
        if (said == 1 && h_ms() - t0 >= STOP_MS) { printf("RESULT=RESTORE_FAILED\n"); say_end(1); said = 2; }      /* the loader goes on, we stay */
        h_nap();
    }
    return 0;
}

/* Registers, memory, detach. A word of memory that cannot be put back is told and no more: it is far below the stack pointer, where nobody reads
 * before writing. held_stop: a SIGSTOP of ours is still on its way and would freeze the whole player. */
static int give_back(pid_t pid, const struct user_regs *orig, unsigned long at, const long *was, int n, int held_stop)
{
    if (insist(pid, PTRACE_SETREGS, (void *)orig, "original_regs") != 0) return -1;
    printf("RBP_INJECT=original_regs_restored\n");
    put_back(pid, at, was, n);
    if (held_stop) h_signal(pid, SIGCONT);
    if (insist(pid, PTRACE_DETACH, NULL, "detach") != 0) return -1;
    printf("RBP_INJECT=detached\nRBP_INJECT=held_ms=%ld\n", h_ms() - held_from);
    return 0;
}

static int call_dlopen(pid_t pid, const struct user_regs *orig, unsigned long target_dlopen, const char *so_path)
{
    long was[WORDS];
    int status = 0, n, r, sig = 0, stop_sent = 0, given = 0;
    enum { RETURNED = 1, CRASHED, HUNG, LOST } how = 0;
    struct user_regs work = *orig, after = *orig;
    unsigned long at = (orig->uregs[ARM_sp] - 2048) & ~7UL;      /* well below its stack pointer, 8-byte aligned (ARM EABI) */

    n = put_path(pid, at, so_path, strlen(so_path) + 1, was);
    if (n < 0) { put_back(pid, at, was, -1 - n); let_go(pid); return 1; }
    printf("RBP_INJECT=wrote_path_at=%08lx\n", at);

    work.uregs[ARM_r0] = at;                                     /* dlopen arg 1: filename */
    work.uregs[ARM_r1] = 2;                                      /* dlopen arg 2: RTLD_NOW */
    work.uregs[ARM_sp] = (at - 256) & ~7UL;
    work.uregs[ARM_lr] = 0;                                      /* return -> jump to 0 -> trap, our completion signal */
    work.uregs[ARM_pc] = target_dlopen;
    work.uregs[ARM_cpsr] &= ~THUMB_BITS;                         /* dlopen is ARM code, whatever the thread was in; orig puts them back */
    work.uregs[ARM_orig_r0] = (unsigned long)-1;                 /* most likely stopped inside a system call: the kernel must not start that again now */
    if (h_ptrace(PTRACE_SETREGS, pid, NULL, &work) != 0) {
        printf("RESULT=SETREGS_CALL_FAILED errno=%d\n", errno);
        give_back(pid, orig, at, was, n, 0);
        return 1;
    }
    printf("RBP_INJECT=call_registers_set\n");
    if (h_ptrace(PTRACE_CONT, pid, NULL, NULL) != 0) {
        printf("RESULT=CONT_FAILED errno=%d\n", errno);
        give_back(pid, orig, at, was, n, 0);
        return 1;
    }

    for (long t0 = h_ms(); !how; ) {
        long left = stop_sent ? STOP_MS : CALL_MS - (h_ms() - t0);
        r = wait_for(pid, &status, left > 0 ? left : 0);
        if (r == NOTHING && !stop_sent) {
            printf("RBP_INJECT=call_takes_too_long ms=%d\n", CALL_MS);
            h_signal(pid, SIGSTOP); stop_sent = 1;
            continue;
        }
        if (r == NOTHING) {                                      /* it hangs so deep that it does not even stop: the loader goes on, we stay */
            printf("RESULT=CALL_HANGS_AND_DOES_NOT_STOP\n");
            say_end(5);
            r = wait_for(pid, &status, -1);
        }
        if (r == ENDED) { printf("RESULT=TARGET_ENDED status=%d\n", status); return 1; }
        sig = WSTOPSIG(status);
        if (h_ptrace(PTRACE_GETREGS, pid, NULL, &after) != 0) { printf("RESULT=TARGET_LOST errno=%d\n", errno); how = LOST; }
        else if (sig == SIGSEGV && after.uregs[ARM_pc] == work.uregs[ARM_lr] && after.uregs[ARM_sp] == work.uregs[ARM_sp]) how = RETURNED;
        else if (sig == SIGSTOP && stop_sent) { how = HUNG; stop_sent = 0; }
        else if (is_crash(sig)) how = CRASHED;
        else {
            if (given++ < 8) printf("RBP_INJECT=%s signal=%d\n", is_stop(sig) ? "held_back" : "gave_on", sig);
            if (h_ptrace(PTRACE_CONT, pid, NULL, (void *)(long)(is_stop(sig) ? 0 : sig)) != 0) { printf("RESULT=TARGET_LOST errno=%d\n", errno); how = LOST; }
        }
    }
    if (how == RETURNED) printf("RBP_INJECT=trapped_as_expected signal=%d\nRBP_INJECT=dlopen_returned handle=%08lx\n", sig, after.uregs[ARM_r0]);
    else if (how != LOST) printf("RBP_INJECT=%s signal=%d pc=%08lx lr=%08lx sp=%08lx\n", how == HUNG ? "call_stopped" : "crash_in_the_call", sig, after.uregs[ARM_pc], after.uregs[ARM_lr], after.uregs[ARM_sp]);

    /* stop_sent: it returned just as we asked it to stop, and that SIGSTOP was not seen yet */
    if (give_back(pid, orig, at, was, n, stop_sent && sig != SIGSTOP) != 0 || how == LOST) return 1;
    if (how == HUNG) { printf("RESULT=CALL_TIMEOUT\n"); return 5; }
    if (how == CRASHED) { printf("RESULT=CALL_CRASH_CHECK_LOG signal=%d\n", sig); return 4; }
    if (!after.uregs[ARM_r0]) { printf("RESULT=DLOPEN_RETURNED_NULL\n"); return 2; }
    printf("RESULT=INJECT_OK handle=%08lx\n", after.uregs[ARM_r0]);
    return 0;
}

#endif
