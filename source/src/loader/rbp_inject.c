/* rbp_inject.c -- ptrace-based dlopen() injector for ARM / glibc 2.13 (XDJ-RR fw 1.08).
 * Part of RRFX. Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Attaches to the already-running player process (rbp), makes it call
 * dlopen(so_path, RTLD_NOW) once on its own main thread, reads the returned
 * handle, then restores the ORIGINAL register state exactly and detaches. The
 * target resumes precisely where it was, with the library loaded and its
 * constructor (which installs the hooks) already run. rbp is never stopped for
 * longer than the single call and is never restarted.
 *
 * Usage: rbp_inject <pid> <so_path> <start-time> <exe>
 * A pid alone can be another program's by the time it is used. The loader gives the start time (/proc/<pid>/stat, field 22)
 * and the program (/proc/<pid>/exe) it looked at; both are compared before the attach and again when the process stands still,
 * before a register or a word of memory is touched.
 *
 * It works on an XDJ-RR with firmware 1.08 and on nothing else, also when somebody starts it by hand: before it attaches, the
 * program must be /root/pdj/rbp with the SHA-1 of 1.08, and so must the libdl that this program has loaded, for the call
 * goes to a fixed place in it. Otherwise it says so and the process is not even stopped.
 *
 * Two processes: the one that holds the player (inject_call.h) and the one the loader waits for. The second passes on what
 * the first says, and goes home after TOTAL_MS at the latest: the player reports the USB stick only when the loader is done.
 *
 * Details that matter:
 * - The tracee is usually stopped inside a syscall (select/poll/futex), so
 *   orig_r0 is forced to -1 before SETREGS+CONT; otherwise the kernel's
 *   syscall-restart logic interferes with the injected call.
 * - The call returns into lr = 0, which traps (SIGSEGV) back to us; that trap
 *   is expected and is how the return value is collected. The kernel gives
 *   exactly 0 as pc then (3.0.101, vector_pabt: the address that was jumped to).
 * - libdl's base address is found in /proc/<pid>/maps by the bare substring
 *   "libdl": the maps file shows the symlink target "libdl-2.13.so", which
 *   does not contain "libdl.so".
 * - dlopen's offset inside the device's libdl.so.2 (0xae4, ARM mode) is
 *   hardcoded. The calling script and this program verify that file by SHA1.
 *
 * Status: the sequence of the call is proven on real hardware since v1.0.16. This program around it is new (December 2026)
 * and NOT yet proven on a player. Build: arm-linux-gnueabi-gcc -static -O2 -Wall.
 */
#ifndef RBP_INJECT_TEST                        /* the test brings a kernel of its own */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ptrace.h>
#include <sys/syscall.h>
#include <sys/user.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static long ms_of(long sec, long nsec);
/* The player's kernel is 3.0, the C library in here much newer: for the time, only the calls that kernel has. */
static long h_ms(void) { long t[2] = { 0, 0 }; syscall(SYS_clock_gettime, CLOCK_MONOTONIC, t); return ms_of(t[0], t[1]); }
static void h_nap(void) { poll(NULL, 0, 1); }
static int h_wait(pid_t pid, int *status) { int r; do r = waitpid(pid, status, WNOHANG); while (r < 0 && errno == EINTR); return r; }
static int h_signal(pid_t pid, int sig) { return (int)syscall(SYS_tgkill, pid, pid, sig); }      /* the main thread, not any of the process */
#define h_ptrace(what, pid, addr, data) ptrace(what, pid, addr, data)
#endif

/* Milliseconds since this program first asked. Not since power-on: that does not fit into 32 bits after 24 days, and cutting it off
 * somewhere makes it jump back there (until December 2026 after every 11.6 days: a wait that was under way then had no end). */
static long ms_of(long sec, long nsec)
{
    static long first; static int asked;
    if (!asked) { asked = 1; first = sec; }
    return (sec - first) * 1000 + nsec / 1000000;
}

/* struct user_regs { unsigned long uregs[18]; } -- r0..r15, cpsr, orig_r0 */
#define ARM_r0       0
#define ARM_r1       1
#define ARM_sp       13
#define ARM_lr       14
#define ARM_pc       15
#define ARM_cpsr     16
#define ARM_orig_r0  17

/* dlopen's offset within the real device's /lib/libdl.so.2 (SHA1
 * 700c14efe86238f6cd1dcb1fa969e9f78b32e824, checked by the caller).
 * Symbol value has bit0==0 -> plain ARM-mode code, not Thumb: no address
 * masking, and call_dlopen() clears the Thumb bits for the call. */
#define DLOPEN_LIBDL_OFFSET 0x00000ae4UL
/* The player it is made for: the same three as in autoexec.in.sh. (The rehearsal on another computer brings its own.) */
#ifndef RBP_PATH
#define RBP_PATH "/root/pdj/rbp"
#endif
#ifndef RBP_SHA1
#define RBP_SHA1 "5501b31257262756ce8c64bf3b08e0ea6d61ccce"
#endif
#ifndef LIBDL_SHA1
#define LIBDL_SHA1 "700c14efe86238f6cd1dcb1fa969e9f78b32e824"
#endif
#define SO_PATH_CAP 512
#define END_MARK 4                             /* after it one digit: the exit code */

/* The last word to the loader: from here on it waits no longer. Whatever is said after it goes nowhere. */
static void say_end(int rc)
{
    static int said;
    if (said) return;
    said = 1;
    printf("%c%d", END_MARK, rc);
    fflush(stdout);
#ifndef RBP_INJECT_TEST
    int fd = open("/dev/null", O_RDWR);
    if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); if (fd > 2) close(fd); }
#endif
}

#include "inject_call.h"

#ifndef RBP_INJECT_TEST
#include "sha1.h"
#define TOTAL_MS (REST_MS + ATTACH_MS + CALL_MS + STOP_MS + 4000)

static int pid_of(const char *s)               /* 2 ... 9999999, or 0 */
{
    size_t n = strlen(s);
    return n >= 1 && n <= 7 && strspn(s, "0123456789") == n && atol(s) > 1 ? (int)atol(s) : 0;
}

/* Is it (still) the program that the loader looked at? Field 22 of stat is compared as it stands there; the name before it can have spaces and brackets. */
static int same_program(pid_t pid, const char *start, const char *exe, const char *when)
{
    char path[64], buf[1024], is[SO_PATH_CAP], *p = NULL;
    snprintf(path, sizeof path, "/proc/%d/stat", (int)pid);
    FILE *f = fopen(path, "r");
    size_t n = f ? fread(buf, 1, sizeof buf - 1, f) : 0;
    if (f) fclose(f);
    buf[n] = 0;
    if ((p = strrchr(buf, ')'))) p = strtok(p + 1, " \n");       /* field 3 */
    for (int field = 3; p && field < 22; field++) p = strtok(NULL, " \n");
    if (!p) { printf("RESULT=PID_STAT_UNAVAILABLE\n"); return 0; }
    if (strcmp(p, start)) { printf("RBP_INJECT=%s start=%s wanted=%s\nRESULT=PID_START_MISMATCH\n", when, p, start); return 0; }
    snprintf(path, sizeof path, "/proc/%d/exe", (int)pid);
    ssize_t k = readlink(path, is, sizeof is - 1);
    if (k <= 0) { printf("RESULT=PID_EXE_UNAVAILABLE\n"); return 0; }
    is[k] = 0;
    if (strcmp(is, exe) || strcmp(is, RBP_PATH)) { printf("RBP_INJECT=%s\nRESULT=PID_EXE_MISMATCH\n", when); return 0; }
    return 1;
}

/* Where a library starts in the target's memory, and which file it came from. */
static int find_lib_base(pid_t pid, const char *libname, unsigned long *base_out, char *file, size_t cap) {
    char path[64];
    snprintf(path, sizeof(path), "/proc/%d/maps", (int)pid);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char line[512];
    int found = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, libname)) {
            unsigned long start, offset;
            if (sscanf(line, "%lx-%*x %*4s %lx", &start, &offset) == 2 && offset == 0) {
                char *name = strchr(line, '/');
                *base_out = start;
                snprintf(file, cap, "%s", name ? name : "");
                file[strcspn(file, "\n")] = 0;
                found = 1;
                break;
            }
        }
    }
    fclose(f);
    return found ? 0 : -1;
}

/* An XDJ-RR with 1.08? Only read, and before anything is stopped. */
static int right_player(pid_t pid, unsigned long *libdl_base)
{
    char path[64], libdl[SO_PATH_CAP];
    snprintf(path, sizeof path, "/proc/%d/exe", (int)pid);
    if (!sha1_is(path, RBP_SHA1)) { printf("RESULT=PLAYER_PROGRAM_REFUSED\n"); return 0; }
    /* Match the resolved real filename, not just the symlink name: on
     * this device /lib/libdl.so.2 is itself a symlink to libdl-2.13.so,
     * and /proc/pid/maps shows the path of the actual opened file, which
     * does NOT contain the substring "libdl.so" (dot vs dash right after
     * "libdl"). This was the exact cause of the real-device
     * LIBDL_BASE_NOT_FOUND failure in v1.0.15. */
    if (find_lib_base(pid, "libdl", libdl_base, libdl, sizeof libdl) != 0) { printf("RESULT=LIBDL_BASE_NOT_FOUND\n"); return 0; }
    if (!sha1_is(libdl, LIBDL_SHA1)) { printf("RESULT=LIBDL_IDENTITY_REFUSED\n"); return 0; }
    return 1;
}

static int inject(pid_t pid, const char *so_path, const char *start, const char *exe)
{
    struct user_regs orig;
    unsigned long libdl_base = 0;
    printf("RBP_INJECT=attaching pid=%d\n", (int)pid);
    if (!same_program(pid, start, exe, "before_attach") || !right_player(pid, &libdl_base)) return 1;
    if (hold_at_rest(pid, &orig) != 0) return 1;
    if (!same_program(pid, start, exe, "after_attach")) { let_go(pid); return 1; }      /* nothing was written to it: it just runs on */
    printf("RBP_INJECT=saved_orig_regs pc=%08lx sp=%08lx\n", orig.uregs[ARM_pc], orig.uregs[ARM_sp]);
    if (getenv("RBP_INJECT_DRYRUN")) {         /* attach, look, let go: without touching a register or memory */
        if (let_go(pid) == 0) printf("RESULT=DRYRUN_OK_NOTHING_TOUCHED\n");
        return 0;
    }
    printf("RBP_INJECT=libdl_base=%08lx target_dlopen=%08lx\n", libdl_base, libdl_base + DLOPEN_LIBDL_OFFSET);
    return call_dlopen(pid, &orig, libdl_base + DLOPEN_LIBDL_OFFSET, so_path);
}

/* What the other process says goes to our stdout, up to its last word or until the time is over. Returns the exit code. */
static int pass_on(int fd)
{
    long t0 = h_ms(), left;
    char buf[512];
    int rc = -1;
    while (rc < 0 && (left = TOTAL_MS - (h_ms() - t0)) > 0) {
        struct pollfd p = { fd, POLLIN, 0 };
        if (poll(&p, 1, (int)left) <= 0) continue;
        ssize_t n = read(fd, buf, sizeof buf - 1);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;                     /* it is gone without a last word */
        char *end = memchr(buf, END_MARK, (size_t)n);
        fwrite(buf, 1, end ? (size_t)(end - buf) : (size_t)n, stdout);
        if (!end) continue;
        if (end + 1 == buf + n && read(fd, end + 1, 1) != 1) break;
        rc = end[1] - '0';
    }
    if (rc < 0) { printf(h_ms() - t0 >= TOTAL_MS ? "RESULT=INJECTOR_TIMEOUT\n" : "RESULT=INJECTOR_DIED_UNEXPECTED\n"); rc = 6; }
    return rc;
}

int main(int argc, char **argv)
{
    int fd[2], pid;
    if (argc != 5) { fprintf(stderr, "usage: %s <pid> <so_path> <start-time> <exe>\n", argv[0]); return 1; }
    if (!(pid = pid_of(argv[1]))) { printf("RESULT=PID_INVALID\n"); return 1; }
    if (argv[2][0] != '/' || strlen(argv[2]) >= SO_PATH_CAP) { printf("RESULT=PATH_INVALID\n"); return 1; }
    if (pipe(fd) != 0) { printf("RESULT=PIPE_FAILED errno=%d\n", errno); return 1; }
    pid_t child = fork();
    if (child < 0) { printf("RESULT=FORK_FAILED errno=%d\n", errno); return 1; }
    if (child > 0) { close(fd[1]); return pass_on(fd[0]); }

    /* From here: the one that holds the player. It keeps nothing open of the stick or of /mnt/iso, and nobody ends it by a signal
     * to the loader's group: if it went away in the middle of the call, the player would go with it. */
    int null = open("/dev/null", O_RDWR);
    if (null >= 0) dup2(null, 0);
    dup2(fd[1], 1); dup2(fd[1], 2);
    for (int i = 3; i < 64; i++) close(i);
    if (chdir("/") != 0) printf("RBP_INJECT=chdir errno=%d\n", errno);
    setsid();
    signal(SIGPIPE, SIG_IGN); signal(SIGTERM, SIG_IGN); signal(SIGHUP, SIG_IGN); signal(SIGINT, SIG_IGN); signal(SIGQUIT, SIG_IGN);
    setvbuf(stdout, NULL, _IOLBF, 0);          /* a pipe is written in blocks otherwise, and a hang would keep the last lines */
    say_end(inject((pid_t)pid, argv[2], argv[3], argv[4]));
    return 0;
}
#endif
