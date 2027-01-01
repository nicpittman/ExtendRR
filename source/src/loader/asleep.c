/* asleep.c -- ExtendRR asleep, the part outside the player: a small program that waits for one byte, and then loads ExtendRR once.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * usage: asleep <pid> <start time> <library> <its SHA-1> <injector> <its SHA-1> <mark>
 * The script on the stick (autoexec_asleep.in.sh) starts it, before the watcher goes into the player (asleep_watch.c). It lives in RAM, holds
 * nothing of the stick and nothing of /mnt/iso, and sleeps in the kernel: no processor time until both SHIFT keys were held. The watcher
 * has then given the player's key slot back, and this program looks at everything once more by itself, with no other tool and no shell: the
 * player's program (pid AND start time, path, SHA-1), the libdl it runs with, that no other version of ours is there, and the two files.
 * Then rbp_inject loads the library, as it does for a stick that loads at once.
 *
 * One try for each power-on. Whatever is not as it should be ends the same way: the player runs on as it is, and the last line in
 * asleep.log says why (ASLEEP_RESULT=...). Every step has a limit of time; only the sleep itself has none. */
#ifndef ASLEEP_TEST                              /* the test brings its own, with faults to order */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#endif
#include "sha1.h"

#ifndef A_SHM
#define A_SHM "/dev/shm"
#endif
#define A_RAM A_SHM "/extendrr"
#ifndef A_PROC
#define A_PROC "/proc"
#endif
#ifndef RBP_PATH                                 /* the player it is made for: the same three as in autoexec.in.sh and rbp_inject.c */
#define RBP_PATH "/root/pdj/rbp"
#endif
#ifndef RBP_SHA1
#define RBP_SHA1 "5501b31257262756ce8c64bf3b08e0ea6d61ccce"
#endif
#ifndef LIBDL_SHA1
#define LIBDL_SHA1 "700c14efe86238f6cd1dcb1fa969e9f78b32e824"
#endif
#define A_FIFO  A_RAM "/asleep.fifo"
#define A_LOG   A_RAM "/asleep.log"
#define A_LOCK  A_RAM "/loader.lock"             /* the same lock as the script's: one file, made in one step, "pid start time" in it */
#define A_LIBLOG A_RAM "/extendrr.log"
#define A_WATCHER "extendrr_asleep.so"
#define A_OWN_MARK "rrmods-asleep-applied"
#ifndef HERE_MS
#define HERE_MS 45000                            /* until the watcher says "here": rbp_inject comes back after 32 s at the most */
#endif
#ifndef LOCK_MS
#define LOCK_MS 20000                            /* a stick that was put in just now: its loader is done in a few seconds */
#endif
#ifndef INJECT_MS
#define INJECT_MS 40000
#endif
#ifndef READY_MS
#define READY_MS 3000
#endif
#ifndef STEP_S
#define STEP_S 15                                /* reading one file of a few MB out of RAM */
#endif

#define END_S 10

static int g_log = -1, g_locked;
static const char *g_step = "start";
static char g_me[40];                            /* "pid start time": which process this is, for the script and in the lock */
static const char *a_start, *a_lib, *a_lib_sum, *a_inj, *a_inj_sum, *a_mark, *a_pid;

static long ms_now(void) { struct timespec t = { 0, 0 }; clock_gettime(CLOCK_MONOTONIC, &t); return (long)t.tv_sec % 1000000 * 1000 + t.tv_nsec / 1000000; }
static void nap(int ms) { poll(NULL, 0, ms); }
static char *put(char *to, const char *end, const char *s) { while (*s && to < end - 1) *to++ = *s++; *to = 0; return to; }
static char *num(char *to, const char *end, long v)
{
    char d[24]; int n = 0;
    if (v < 0) { to = put(to, end, "-"); v = -v; }
    do d[n++] = (char)('0' + v % 10); while (v /= 10);
    while (n && to < end - 1) *to++ = d[--n];
    *to = 0;
    return to;
}
static void say(const char *what, const char *more)      /* one line, in one write: "<ms since power-on> what more" */
{
    char s[256], *p = num(s, s + sizeof s, ms_now());
    p = put(put(put(put(p, s + sizeof s - 1, " "), s + sizeof s - 1, what), s + sizeof s - 1, more), s + sizeof s, "\n");
    if (write(g_log, s, (size_t)(p - s)) < 0) return;      /* no room left for a line: it goes on without */
}
static void unlock(void);
static void end(const char *result, const char *words)      /* the last line, and gone */
{
    signal(SIGALRM, SIG_DFL); alarm(END_S);      /* what is left to do has a limit too: after it the kernel ends us. A lock that stays then is a dead one, and blocks nobody */
    char s[200]; put(put(put(s, s + sizeof s, result), s + sizeof s, " "), s + sizeof s, words);
    say("ASLEEP_RESULT=", s);
    unlink(A_FIFO);
    unlock();
    _exit(strcmp(result, "LOADED") ? 1 : 0);
}
#define STOCK "nothing was loaded, the player is stock"
#define POWER "switch the player off and on before you play"
static void too_long(int sig) { (void)sig; end("STEP_TOOK_TOO_LONG", g_step); }
static void step(const char *name, unsigned s) { g_step = name; alarm(s); }
static void limits_on(void) { struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = too_long; a.sa_flags = SA_NODEFER; sigaction(SIGALRM, &a, NULL); }      /* NODEFER: end() needs the clock once more, from inside too_long() */

static long slurp(const char *path, char *b, size_t n)      /* a small file, with a 0 behind it; -1 = not there */
{
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    size_t got = 0; long r = -1;
    if (fd < 0) return -1;
    while (got < n - 1 && (r = read(fd, b + got, n - 1 - got)) != 0) { if (r < 0) { if (errno == EINTR) continue; break; } got += (size_t)r; }
    close(fd);
    b[got] = 0;
    return r < 0 ? -1 : (long)got;
}
static const char *proc_file(const char *pid, const char *what) { static char p[96]; put(put(put(put(p, p + sizeof p, A_PROC "/"), p + sizeof p, pid), p + sizeof p, "/"), p + sizeof p, what); return p; }

/* Field 22 of /proc/<pid>/stat, as it stands there: since when it runs. The name before it can have spaces and brackets. "" = no such process */
static const char *start_of(const char *pid, char out[24])
{
    char b[1024], *p;
    out[0] = 0;
    if (slurp(proc_file(pid, "stat"), b, sizeof b) <= 0 || !(p = strrchr(b, ')'))) return out;
    for (int field = 2; *p && field < 22; field++) if (!(p = strchr(p, ' '))) return out; else p++;
    int n = 0;
    while (n < 23 && p[n] >= '0' && p[n] <= '9') { out[n] = p[n]; n++; }
    out[n] = 0;
    return out;
}
static int same_player(void)
{
    char s[24], exe[256];
    if (strcmp(start_of(a_pid, s), a_start) || !s[0]) return 0;
    ssize_t n = readlink(proc_file(a_pid, "exe"), exe, sizeof exe - 1);
    if (n <= 0) return 0;
    exe[n] = 0;
    return !strcmp(exe, RBP_PATH);
}

/* What the player has in memory: which libdl, and is there another version of ours? The names are those the script looks for. */
static char g_libdl[256];
static int g_other;
static void map_line(char *l)
{
    static const char *const OURS[] = { "rrfx_ui", "rrmods_", "rrmodx_", "extendrr_" };
    char *path = strchr(l, '/'), *name = path ? strrchr(path, '/') + 1 : NULL;
    if (!path) return;
    if (!g_libdl[0] && !strncmp(name, "libdl", 5)) put(g_libdl, g_libdl + sizeof g_libdl, path);
    if (!strncmp(name, A_WATCHER, sizeof A_WATCHER - 1)) return;
    for (unsigned i = 0; i < sizeof OURS / sizeof *OURS; i++) if (!strncmp(name, OURS[i], strlen(OURS[i]))) g_other = 1;
}
static int read_maps(void)
{
    char b[1024], l[512]; int n = 0; long r;
    int fd = open(proc_file(a_pid, "maps"), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    g_libdl[0] = 0; g_other = 0;
    while ((r = read(fd, b, sizeof b)) != 0) {
        if (r < 0) { if (errno == EINTR) continue; break; }
        for (long i = 0; i < r; i++) { if (b[i] == '\n') { l[n] = 0; map_line(l); n = 0; } else if (n < (int)sizeof l - 1) l[n++] = b[i]; }
    }
    close(fd);
    return r < 0 ? -1 : 0;
}
static int other_mark(void)                      /* 1 = another version was loaded since power-on, -1 = cannot tell */
{
    DIR *d = opendir(A_SHM);
    struct dirent *e; int found = 0;
    if (!d) return -1;
    while ((e = readdir(d))) {
        const size_t n = strlen(e->d_name);
        if (n > 8 && !strcmp(e->d_name + n - 8, "-applied") && (!strncmp(e->d_name, "rrmods-", 7) || !strncmp(e->d_name, "rrfx-v", 6)) && strcmp(e->d_name, A_OWN_MARK)) found = 1;
    }
    closedir(d);
    return found;
}

/* ---- the lock, as in autoexec.in.sh ---- */
static void unlock(void)
{
    char is[48];
    const size_t n = strlen(g_me);
    if (g_locked && slurp(A_LOCK, is, sizeof is) > 0 && !strncmp(is, g_me, n) && is[n] == '\n') unlink(A_LOCK);
    g_locked = 0;
}
static int lock_owner_lives(const char *who)     /* "pid start time": the number alone can be another program's by now */
{
    char pid[16], s[24]; int n = 0;
    while (n < 15 && who[n] >= '0' && who[n] <= '9') { pid[n] = who[n]; n++; }
    pid[n] = 0;
    if (!n || who[n] != ' ' || !start_of(pid, s)[0]) return 0;
    const char *is = who + n + 1; const size_t k = strlen(s);
    return !strncmp(is, s, k) && (is[k] == '\n' || !is[k]);
}
static int lock(void)
{
    char pid[16], mine[96], old[96], who[48], is[48];
    const long t0 = ms_now();
    num(pid, pid + sizeof pid, getpid());
    put(put(mine, mine + sizeof mine, A_LOCK "."), mine + sizeof mine, pid);
    put(put(old, old + sizeof old, A_LOCK ".old."), old + sizeof old, pid);
    unlink(mine);
    int fd = open(mine, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0) return -1;
    const ssize_t w = write(fd, g_me, strlen(g_me)), nl = write(fd, "\n", 1);
    close(fd);
    while (w == (ssize_t)strlen(g_me) && nl == 1 && !g_locked && ms_now() - t0 < LOCK_MS) {
        if (!link(mine, A_LOCK)) { g_locked = 1; break; }
        if (errno != EEXIST) break;
        if (slurp(A_LOCK, who, sizeof who) < 0) continue;      /* just given back */
        if (lock_owner_lives(who)) { nap(100); continue; }
        if (!rename(A_LOCK, old)) {              /* a loader that died. A new owner's in that very moment: it gets it back */
            const int gone = slurp(old, is, sizeof is) < 0 || !strcmp(is, who) || link(old, A_LOCK);
            (void)gone; unlink(old);
        }
    }
    unlink(mine);
    return g_locked ? 0 : -1;
}

/* ---- the load ---- */
static int run_injector(void)                    /* its exit code; -1 = it was not started, -2 = it does not come back */
{
    char *const argv[] = { (char *)a_inj, (char *)a_pid, (char *)a_lib, (char *)a_start, (char *)RBP_PATH, NULL }, *const env[] = { NULL };
    const long t0 = ms_now();
    int st = 0;
    pid_t c = fork();
    if (c < 0) return -1;
    if (!c) {
        alarm(0);                                /* it has limits of its own, and must never be stopped by ours */
        dup2(g_log, 1); dup2(g_log, 2);
        execve(a_inj, argv, env);
        _exit(127);
    }
    for (;;) {
        pid_t r = waitpid(c, &st, WNOHANG);
        if (r == c) return WIFEXITED(st) ? WEXITSTATUS(st) : 128;
        if (r < 0 && errno != EINTR) return 128;
        if (ms_now() - t0 >= INJECT_MS) return -2;      /* left alone, not killed: it may hold the player, and lets it go by itself */
        nap(20);
    }
}
static long size_of(const char *path) { int fd = open(path, O_RDONLY | O_CLOEXEC); if (fd < 0) return 0; long n = (long)lseek(fd, 0, SEEK_END); close(fd); return n < 0 ? 0 : n; }
static int is_ready(long from)                   /* did the library say so in its own log, after what was there before? */
{
    static char b[8192 + 16];
    static const char WORD[] = " CORE_READY\n";
    const size_t w = sizeof WORD - 1;
    size_t keep = 0; long all = 0, r;
    int fd = open(A_LIBLOG, O_RDONLY | O_CLOEXEC), found = 0;
    if (fd < 0) return 0;
    if (lseek(fd, (off_t)from, SEEK_SET) < 0) { close(fd); return 0; }
    while (!found && all < 262144 && (r = read(fd, b + keep, 8192)) != 0) {
        if (r < 0) { if (errno == EINTR) continue; break; }
        const size_t n = keep + (size_t)r; all += r;
        b[n] = 0;
        found = strstr(b, WORD) != NULL;
        keep = n < w ? n : w;
        for (size_t i = 0; i < keep; i++) b[i] = b[n - keep + i];
    }
    close(fd);
    return found;
}

static void wake(void)
{
    step("the lock", LOCK_MS / 1000 + 10);
    say("ASLEEP=WOKEN", "");
    if (lock()) end("OTHER_LOADER_AT_WORK", STOCK);
    step("the marks", STEP_S);
    const int mark = other_mark();
    if (mark) end(mark < 0 ? "MARKS_NOT_READABLE" : "OTHER_VERSION_THIS_POWER_ON", STOCK);
    step("the player", STEP_S);
    if (!same_player()) end("PLAYER_CHANGED", STOCK);
    if (!sha1_is(proc_file(a_pid, "exe"), RBP_SHA1)) end("PLAYER_PROGRAM_REFUSED", STOCK);
    step("the player's memory", STEP_S);
    if (read_maps()) end("PLAYER_MEMORY_NOT_READABLE", STOCK);
    if (g_other) end("OTHER_VERSION_IS_LOADED", STOCK);
    if (!g_libdl[0] || !sha1_is(g_libdl, LIBDL_SHA1)) end("LIBDL_REFUSED", STOCK);
    step("the injector's checksum", STEP_S);
    if (!sha1_is(a_inj, a_inj_sum)) end("INJECTOR_REFUSED", STOCK);
    step("the library's checksum", STEP_S);
    if (!sha1_is(a_lib, a_lib_sum)) end("LIBRARY_REFUSED", STOCK);
    if (!same_player()) end("PLAYER_CHANGED", STOCK);
    const int m = open(a_mark, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);      /* a new file, never through a link: from here on this power-on has its ExtendRR */
    if (m < 0) end("MARK_FAILED", STOCK);
    close(m);
    say("ASLEEP=CHECKED", "");
    step("the injector", INJECT_MS / 1000 + 10);
    const long before = size_of(A_LIBLOG);
    const int rc = run_injector();
    step("the last look", STEP_S);
    if (rc) {
        char w[80]; put(num(put(w, w + sizeof w, "injector said "), w + sizeof w, rc), w + sizeof w, ", see above: " POWER);
        end(rc == -1 || rc == 127 ? "INJECTOR_NOT_STARTED" : rc == -2 ? "INJECTOR_TOOK_TOO_LONG" : "LOAD_FAILED", rc == -1 || rc == 127 ? STOCK : w);
    }
    for (const long t0 = ms_now(); !is_ready(before); nap(100)) if (ms_now() - t0 >= READY_MS) end("LOADED_BUT_NOT_READY", POWER);
    if (!same_player()) end("PLAYER_CHANGED_AFTER_LOADING", POWER);
    end("LOADED", "ExtendRR runs until power off");
}

/* One byte out of the pipe, or: 0 = nobody has it open any more (the player ended), -1 = the time is over. ms < 0: for as long as it takes. */
static int next_byte(int fd, long ms)
{
    const long t0 = ms_now();
    for (;;) {
        struct pollfd p = { fd, POLLIN, 0 };
        long left = ms < 0 ? -1 : ms - (ms_now() - t0);
        char c;
        if (ms >= 0 && left <= 0) return -1;
        if (ms < 0) alarm(0);                    /* the sleep: the one step without a limit */
        const int k = poll(&p, 1, (int)left);
        if (ms < 0) step("the pipe", STEP_S);
        if (!k || (k < 0 && errno == EINTR)) continue;
        if (k < 0) return -1;
        ssize_t n = read(fd, &c, 1);
        if (n == 1) return (unsigned char)c;
        if (n == 0) return 0;
        if (errno != EAGAIN && errno != EINTR) return -1;
    }
}
static void sleeper(int fd)
{
    char pid[16], s[24];
    step("the watcher", HERE_MS / 1000 + 10);
    num(pid, pid + sizeof pid, getpid());
    put(put(put(g_me, g_me + sizeof g_me, pid), g_me + sizeof g_me, " "), g_me + sizeof g_me, start_of(pid, s));
    int c = next_byte(fd, HERE_MS);
    if (c != 'h') end(c ? "WATCHER_DID_NOT_COME" : "WATCHER_FOUND_NO_PLACE", STOCK);
    say("ASLEEP=WAITING ", g_me);
    c = next_byte(fd, -1);
    if (c != 'w') end(c > 0 ? "UNKNOWN_WORD" : c ? "PIPE_FAILED" : "PLAYER_ENDED", STOCK);
    wake();
}

static int digits(const char *s, size_t most) { size_t n = 0; while (s[n] >= '0' && s[n] <= '9') n++; return n && n <= most && !s[n]; }
static int sum_ok(const char *s) { int n = 0; while ((s[n] >= '0' && s[n] <= '9') || (s[n] >= 'a' && s[n] <= 'f')) n++; return n == 40 && !s[n]; }
static int path_ok(const char *s) { return s[0] == '/' && strlen(s) < 200; }

int main(int argc, char **argv)
{
    if (argc != 8 || !digits(argv[1], 7) || !strcmp(argv[1], "0") || !strcmp(argv[1], "1") || !digits(argv[2], 22) || !path_ok(argv[3]) || !sum_ok(argv[4]) || !path_ok(argv[5]) ||
        !sum_ok(argv[6]) || !path_ok(argv[7])) return 2;
    a_pid = argv[1]; a_start = argv[2]; a_lib = argv[3]; a_lib_sum = argv[4]; a_inj = argv[5]; a_inj_sum = argv[6]; a_mark = argv[7];
    for (int i = 3; i < 64; i++) close(i);       /* whatever the script had open */
    if (chdir("/")) return 3;                    /* a program whose folder is the stick would hold the stick */
    unlink(A_LOG);
    const int log = open(A_LOG, O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_CLOEXEC, 0600), null = open("/dev/null", O_RDWR | O_CLOEXEC);
    if (log < 0 || null < 0) return 3;
    unlink(A_FIFO);
    if (mkfifo(A_FIFO, 0600)) return 4;
    const int fifo = open(A_FIFO, O_RDONLY | O_NONBLOCK | O_CLOEXEC);      /* open before the watcher comes: without a reader it does not take its place */
    if (fifo < 0) return 4;
    const pid_t c = fork();
    if (c) return c < 0 ? 5 : 0;                 /* the script goes on */

    setsid();
    signal(SIGHUP, SIG_IGN); signal(SIGINT, SIG_IGN); signal(SIGQUIT, SIG_IGN); signal(SIGPIPE, SIG_IGN); limits_on();
    dup2(log, 10); dup2(fifo, 11);
    for (int i = 0; i < 3; i++) dup2(null, i);
    for (int i = 3; i < 64; i++) if (i != 10 && i != 11) close(i);
    g_log = 10;
    sleeper(11);
    return 0;
}
