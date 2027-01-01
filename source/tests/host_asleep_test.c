/* host_asleep_test.c -- ExtendRR asleep: the program that waits (src/loader/asleep.c), against a player, an injector and a /proc that are only files
 * here. Every system call of it can be refused, can hang, or can be the last one (somebody ended the program just there).
 * Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* ---- faults to order, in the process that waits only ---- */
enum { OFF, REFUSE, HANG, DIE, COUNT };
static int f_mode, f_at, f_n, f_pid, f_errno; static const char *f_what = "-";
static int gate(const char *what)                /* 1 = this call is refused */
{
    if (!f_mode || getpid() != f_pid || ++f_n != f_at) return 0;
    f_what = what;
    if (f_mode == DIE) _exit(77);
    if (f_mode == HANG) for (;;) pause();        /* the clock of the step is what ends it */
    errno = f_errno;
    return f_mode == REFUSE;
}
static int t_open(const char *p, int fl, ...) { va_list a; va_start(a, fl); int m = fl & O_CREAT ? va_arg(a, int) : 0; va_end(a); return gate("open") ? -1 : open(p, fl, m); }
static ssize_t t_read(int fd, void *b, size_t n) { return gate("read") ? -1 : read(fd, b, n); }
static ssize_t t_write(int fd, const void *b, size_t n) { return gate("write") ? -1 : write(fd, b, n); }
static off_t t_lseek(int fd, off_t o, int w) { return gate("lseek") ? -1 : lseek(fd, o, w); }
static int t_unlink(const char *p) { return gate("unlink") ? -1 : unlink(p); }
static int t_link(const char *a, const char *b) { return gate("link") ? -1 : link(a, b); }
static int t_rename(const char *a, const char *b) { return gate("rename") ? -1 : rename(a, b); }
static ssize_t t_readlink(const char *p, char *b, size_t n) { return gate("readlink") ? -1 : readlink(p, b, n); }
static int t_mkfifo(const char *p, mode_t m) { return gate("mkfifo") ? -1 : mkfifo(p, m); }
static pid_t t_fork(void) { return gate("fork") ? -1 : fork(); }
static pid_t t_waitpid(pid_t p, int *s, int o) { return gate("waitpid") ? -1 : waitpid(p, s, o); }
static int t_poll(struct pollfd *p, nfds_t n, int ms) { if (ms < 0 && f_mode == HANG) return poll(p, n, ms); return gate("poll") ? -1 : poll(p, n, ms); }      /* the sleep itself has no limit */
static FILE *t_fopen(const char *p, const char *m) { return gate("fopen") ? NULL : fopen(p, m); }
static size_t t_fread(void *b, size_t o, size_t n, FILE *f) { return gate("fread") ? 0 : fread(b, o, n, f); }
static DIR *t_opendir(const char *p) { return gate("opendir") ? NULL : opendir(p); }
static struct dirent *t_readdir(DIR *d) { return gate("readdir") ? NULL : readdir(d); }
static int t_chdir(const char *p) { return strcmp(p, "/") ? -1 : 0; }      /* the test's folders are beside it */
static int no_exec;
static int t_execve(const char *p, char *const v[], char *const e[]) { if (no_exec) { errno = ENOMEM; return -1; } return execve(p, v, e); }
static unsigned t_alarm(unsigned s) { struct itimerval v = { { 0, 0 }, { s / 4, (int)(s % 4 * 250000) } }; setitimer(ITIMER_REAL, &v, NULL); return 0; }      /* four times as fast */
#define open t_open
#define read t_read
#define write t_write
#define lseek t_lseek
#define unlink t_unlink
#define link t_link
#define rename t_rename
#define readlink t_readlink
#define mkfifo t_mkfifo
#define fork t_fork
#define waitpid t_waitpid
#define poll t_poll
#define fopen t_fopen
#define fread t_fread
#define opendir t_opendir
#define readdir t_readdir
#define chdir t_chdir
#define execve t_execve
#define alarm t_alarm
#define main asleep_main
#define ASLEEP_TEST
#define A_SHM "shm"
#define A_PROC "proc"
#define RBP_PATH g_rbp
#define RBP_SHA1 g_rbp_sum
#define LIBDL_SHA1 g_libdl_sum
#define HERE_MS 1500
#define LOCK_MS 1200
#define INJECT_MS 2500
#define READY_MS 300
#define STEP_S 6
static char g_rbp[300], g_rbp_sum[41], g_libdl_sum[41];
#include "../src/loader/asleep.c"
#undef open
#undef read
#undef write
#undef lseek
#undef unlink
#undef link
#undef rename
#undef readlink
#undef mkfifo
#undef fork
#undef waitpid
#undef poll
#undef fopen
#undef fread
#undef opendir
#undef readdir
#undef chdir
#undef execve
#undef alarm
#undef main

static int fails, checks;
static void ok(int good, const char *what) { checks++; fails += !good; printf("%s %s\n", good ? "PASS" : "FAIL", what); fflush(stdout); }
static char here[256], lib[300], inj[300], mark[300], lib_sum[41], inj_sum[41], pid_s[16] = "100", start_s[24] = "12345";
static void file(const char *p, const char *text) { unlink(p); FILE *f = fopen(p, "w"); fputs(text, f); fclose(f); }
static void sum_of(const char *p, char out[41])      /* by another program than ours */
{
    char c[400]; snprintf(c, sizeof c, "sha1sum '%s' 2>/dev/null || shasum '%s'", p, p);
    FILE *f = popen(c, "r"); if (!f || fscanf(f, "%40s", out) != 1) { printf("no sha1sum here\n"); exit(2); } pclose(f);
}
static void stat_file(const char *pid, const char *start) { char p[64], t[256]; snprintf(p, sizeof p, "proc/%s", pid); mkdir(p, 0700); snprintf(p, sizeof p, "proc/%s/stat", pid); snprintf(t, sizeof t, "%s (r b) p) S 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 %s 20 21\n", pid, start); file(p, t); }
#define MAPS "00008000-01000000 r-xp 00000000 00:01 5 %s\n40000000-40010000 r-xp 00000000 00:01 7 %s/libdl-2.13.so\n40020000-40021000 r-xp 00000000 00:0c 9 /dev/shm/extendrr/extendrr_asleep.so\n%s7e000000-7e100000 rwxp 00000000 00:00 0 [stack]\n"
static void maps(const char *more) { char t[2400]; snprintf(t, sizeof t, MAPS, g_rbp, here, more); file("proc/100/maps", t); }
static void gone(const char *p)                  /* rm -rf, without a shell: it runs a thousand times */
{
    DIR *d; struct dirent *e; char q[400]; struct stat st;
    if (lstat(p, &st)) return;
    if (!S_ISDIR(st.st_mode)) { unlink(p); return; }
    if (!(d = opendir(p))) return;
    while ((e = readdir(d))) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) { snprintf(q, sizeof q, "%s/%s", p, e->d_name); gone(q); }
    closedir(d); rmdir(p);
}
static void player(void)                         /* just switched on, and the script has put everything into its place */
{
    gone("shm"); gone("proc"); gone("said"); gone("fin");
    mkdir("shm", 0700); mkdir("shm/extendrr", 0700); mkdir("proc", 0700); stat_file("100", "12345");
    file("rbp", "the player's program"); file("libdl-2.13.so", "libdl"); file("shm/rrmods-asleep-applied", ""); file("shm/extendrr/extendrr.log", "old CORE_READY\n");
    maps("");
    char big[4096]; memset(big, 'x', sizeof big); FILE *f = fopen(lib, "w"); for (int i = 0; i < 50; i++) { big[0] = (char)i; fwrite(big, 1, sizeof big, f); } fputs("end", f); fclose(f);
    file(inj, "#!/bin/sh\nPATH=/usr/bin:/bin\ncd \"${0%/*}\"\necho \"$*\" >> said\necho RBP_INJECT=attached\n[ ! -f no ] || exit $(cat no)\n[ ! -f slow ] || { sleep 9 & echo $! > slow.pid; wait; }\n[ -f mute ] || printf '1 tid=2 (x) loaded pid=100\\n2 tid=2 CORE_READY\\n' >> shm/extendrr/extendrr.log\necho RESULT=INJECT_OK\n: > fin\n");
    chmod(inj, 0700); unlink("no"); unlink("slow"); unlink("mute"); unlink("proc/100/exe"); if (symlink(g_rbp, "proc/100/exe")) exit(2);
}
/* the program, from its sleep on. words: what comes through the pipe; '-' = the other end is closed, '.' = 200 ms of nothing. what: done before 'w' */
static char log_[8192]; static int rc_, faults_seen;
static int runs(const char *words, void (*what)(void), int mode, int at, int err)
{
    unlink(A_FIFO); if (mkfifo(A_FIFO, 0600)) return -1;
    int r = open(A_FIFO, O_RDONLY | O_NONBLOCK), w = open(A_FIFO, O_RDWR | O_NONBLOCK), st = 0;
    if (r < 0 || w < 0) return -1;
    int back[2]; if (pipe(back)) return -1;
    fflush(stdout);
    pid_t c = fork();
    if (!c) {
        close(w); close(back[0]);
        a_pid = pid_s; a_start = start_s; a_lib = lib; a_lib_sum = lib_sum; a_inj = inj; a_inj_sum = inj_sum; a_mark = mark;
        char me[16]; snprintf(me, sizeof me, "%d", (int)getpid()); stat_file(me, "777");
        unlink(A_LOG); g_log = open(A_LOG, O_WRONLY | O_CREAT | O_APPEND, 0600);
        dup2(back[1], 40); limits_on(); signal(SIGPIPE, SIG_IGN); no_exec = mode == COUNT + 1;
        if (no_exec) mode = 0;
        f_pid = getpid(); f_mode = mode; f_at = mode == COUNT ? -1 : at; f_errno = err; f_n = 0;
        if (mode == COUNT) { f_mode = REFUSE; }
        g_step = "the sleep";
        sleeper(r);
        _exit(66);
    }
    close(r); close(back[1]);
    for (const char *p = words; *p; p++) {
        if (*p == '-') { usleep(150000); close(w); w = -1; }
        else if (*p == '.') usleep(200000);
        else { if (*p == 'w' && what) what(); if (write(w, p, 1) != 1) return -1; if (*p == 'h') usleep(mode ? 20000 : 60000); }
    }
    int left = 0; pid_t got;
    while ((got = waitpid(c, &st, WNOHANG)) == 0 && left++ < 3000) usleep(5000);
    if (!got) { kill(c, SIGKILL); waitpid(c, &st, 0); rc_ = -9; } else rc_ = WIFEXITED(st) ? WEXITSTATUS(st) : -WTERMSIG(st);
    if (w >= 0) close(w);
    if (mode) {                                  /* its injector may live on: not into the next run. It has the other end of this pipe as long as it does */
        char z; fcntl(back[0], F_SETFL, O_NONBLOCK);
        for (int i = 0; i < 3000 && read(back[0], &z, 1) != 0; i++) usleep(5000);
    }
    close(back[0]);
    int fd = open(A_LOG, O_RDONLY); ssize_t n = fd < 0 ? 0 : read(fd, log_, sizeof log_ - 1); if (fd >= 0) close(fd); log_[n > 0 ? n : 0] = 0;
    char p[64]; snprintf(p, sizeof p, "proc/%d", (int)c); gone(p);
    return 0;
}
static int lines(const char *p) { FILE *f = fopen(p, "r"); int n = 0, c; if (!f) return 0; while ((c = fgetc(f)) != EOF) n += c == '\n'; fclose(f); return n; }
static int there(const char *p) { struct stat s; return !lstat(p, &s); }
static int said(const char *result) { char w[96]; snprintf(w, sizeof w, "ASLEEP_RESULT=%s ", result); const char *at = strstr(log_, w); return at && strchr(at, '\n') && !strchr(at, '\n')[1]; }      /* and it is the last line */
static int untouched(void) { return !there("said") && !there(A_LOCK) && !there(A_FIFO); }
static void show(void) { printf("     rc %d, log: %s\n", rc_, log_); }
#define CASE(words, what, result, more, text) do { runs(words, what, 0, 0, 0); int g = said(result) && (more); ok(g, text); if (!g) show(); } while (0)

static void newer_start(void) { stat_file("100", "12346"); }
static void other_exe(void) { unlink("proc/100/exe"); if (symlink("/bin/sh", "proc/100/exe")) exit(2); }
static void other_rbp(void) { file("rbp", "the player's program, 1.09"); }
static void no_player(void) { unlink("proc/100/stat"); }
static void other_libdl(void) { file("libdl-2.13.so", "libdm"); }
static void no_maps(void) { unlink("proc/100/maps"); }
static void no_libdl(void) { file("proc/100/maps", "00008000-01000000 r-xp 00000000 00:01 5 /root/pdj/rbp\n"); }
static void lib_bit(void) { FILE *f = fopen(lib, "r+"); fseek(f, 150000, SEEK_SET); fputc('y', f); fclose(f); }
static void lib_short(void) { if (truncate(lib, 200000)) exit(2); }
static void lib_gone(void) { unlink(lib); }
static void inj_bit(void) { FILE *f = fopen(inj, "a"); fputs("#", f); fclose(f); }
static void mark_link(void) { file("outside", "keep"); if (symlink("../outside", "shm/rrmods-x-applied")) exit(2); }
static void lock_dead(void) { file(A_LOCK, "9999 77\n"); }
static void lock_reused(void) { stat_file("200", "888"); file(A_LOCK, "200 77\n"); }
static void lock_alive(void) { stat_file("200", "888"); file(A_LOCK, "200 888\n"); }
static void lock_a_while(void) { lock_alive(); if (!fork()) { usleep(500000); unlink(A_LOCK); _exit(0); } }

int main(void)
{
    char w[200];
    const char *tmp = getenv("TMPDIR"); snprintf(here, sizeof here, "%s/asleep.XXXXXX", tmp && *tmp ? tmp : "/tmp");
    if (!mkdtemp(here) || chdir(here) || !getcwd(here, sizeof here)) return 2;
    snprintf(g_rbp, sizeof g_rbp, "%s/rbp", here); snprintf(lib, sizeof lib, "%s/lib.so", here); snprintf(inj, sizeof inj, "%s/inject", here); snprintf(mark, sizeof mark, "%s/shm/rrmods-x-applied", here);
    player(); sum_of("rbp", g_rbp_sum); sum_of("libdl-2.13.so", g_libdl_sum); sum_of(lib, lib_sum); sum_of(inj, inj_sum);
    ok(sha1_is(lib, lib_sum) && !sha1_is(lib, inj_sum) && !sha1_is("nothing", lib_sum), "A0 our SHA-1 is the one of sha1sum");

    CASE("h.w", NULL, "LOADED", rc_ == 0 && lines("said") == 1 && there(mark) && !there(A_LOCK) && !there(A_FIFO) && strstr(log_, "ASLEEP=WAITING ") && strstr(log_, "ASLEEP=WOKEN") && strstr(log_, "RBP_INJECT=attached"), "A1 the byte came: everything looked at, the injector ran once, the library says it is ready");
    { char is[900], want[900]; FILE *f = fopen("said", "r"); if (!fgets(is, sizeof is, f)) is[0] = 0; fclose(f); snprintf(want, sizeof want, "100 %s 12345 %s\n", lib, g_rbp); ok(!strcmp(is, want), "A1b the injector was given the player's number, the library, the start time and the program"); }
    player(); CASE("", NULL, "WATCHER_DID_NOT_COME", untouched(), "A2 the watcher never came: it ends by itself");
#ifdef __linux__                                 /* a Mac's poll() does not wake up when the last one at the other end goes */
    player(); CASE("-", NULL, "WATCHER_FOUND_NO_PLACE", untouched(), "A3 the watcher came and left without a word");
    player(); CASE("h-", NULL, "PLAYER_ENDED", untouched(), "A4 the player's program ended while it slept");
#endif
    player(); CASE("hx", NULL, "UNKNOWN_WORD", untouched(), "A5 another byte than the agreed one");
    player(); CASE("hw", newer_start, "PLAYER_CHANGED", untouched(), "A6 the same number, another start time");
    player(); CASE("hw", no_player, "PLAYER_CHANGED", untouched(), "A6b no such process any more");
    player(); CASE("hw", other_exe, "PLAYER_CHANGED", untouched(), "A6c another program under that number");
    player(); CASE("hw", other_rbp, "PLAYER_PROGRAM_REFUSED", untouched(), "A7 another firmware");
    player(); CASE("hw", other_libdl, "LIBDL_REFUSED", untouched(), "A8 another libdl");
    player(); CASE("hw", no_libdl, "LIBDL_REFUSED", untouched(), "A8b no libdl in its memory");
    player(); CASE("hw", no_maps, "PLAYER_MEMORY_NOT_READABLE", untouched(), "A8c its memory cannot be read");
    player(); CASE("hw", lib_bit, "LIBRARY_REFUSED", untouched(), "A9 one byte of the library changed in RAM");
    player(); CASE("hw", lib_short, "LIBRARY_REFUSED", untouched(), "A9b the library is cut off");
    player(); CASE("hw", lib_gone, "LIBRARY_REFUSED", untouched(), "A9c the library is gone");
    player(); CASE("hw", inj_bit, "INJECTOR_REFUSED", untouched(), "A9d the injector changed");
    static const char *const NAME[] = { "/dev/shm/rrfx_ui3.so", "/dev/shm/rrmods_v110.so", "/dev/shm/extendrr/rrmodx_v1.2.0-test12.so", "/dev/shm/extendrr/extendrr_v1.2.0-test14.so", "/dev/shm/extendrr/extendrr_x.so (deleted)" };
    int bad = 0; for (unsigned i = 0; i < 5; i++) { char l[200]; player(); snprintf(l, sizeof l, "41000000-41400000 r-xp 00000000 00:0c 12 %s\n", NAME[i]); maps(l); runs("hw", NULL, 0, 0, 0); if (!said("OTHER_VERSION_IS_LOADED") || !untouched()) { bad++; show(); } }
    ok(!bad, "A10 any other version of ours in its memory, by all five names it had");
    { char l[2000]; memset(l, 'a', sizeof l); memcpy(l, "41000000-41400000 r-xp 00000000 00:0c 12 /", 42); strcpy(l + 1500, "\n"); player(); maps(l); } CASE("hw", NULL, "LOADED", 1, "A10b a very long name in between is no reason to stop");
    static const char *const MARK[] = { "shm/rrfx-v1.0.16-applied", "shm/rrmods-v1.1.1-applied", "shm/rrmods-v1.2.0-test14-applied" };
    bad = 0; for (unsigned i = 0; i < 3; i++) { player(); file(MARK[i], ""); runs("hw", NULL, 0, 0, 0); if (!said("OTHER_VERSION_THIS_POWER_ON") || !untouched()) { bad++; show(); } }
    ok(!bad, "A11 the mark of any other version");
    player(); CASE("hw", mark_link, "OTHER_VERSION_THIS_POWER_ON", untouched() && there("outside"), "A11b our own mark there already, as a link: refused, and nothing is written through it");
    for (int i = 1; i < 8; i++) { char no[16]; player(); snprintf(no, sizeof no, "%d", i); file("no", no); runs("hw", NULL, 0, 0, 0); if (!said("LOAD_FAILED") || lines("said") != 1 || !there(mark) || there(A_LOCK) || !strstr(log_, "switch the player off")) { bad++; show(); } }
    ok(!bad, "A12 each way the injector can fail: told, no second try");
    player(); file("slow", ""); runs("hw", NULL, 0, 0, 0); ok(said("INJECTOR_TOOK_TOO_LONG") && lines("said") == 1 && !there(A_LOCK), "A13 the injector does not come back: told after its time");
    { FILE *f = fopen("slow.pid", "r"); int p = 0; if (f) { if (fscanf(f, "%d", &p) != 1) p = 0; fclose(f); } ok(p > 1 && !kill(p, 0), "A13b and it is left alone, not ended: it may hold the player"); if (p > 1) kill(p, SIGKILL); }
    player(); runs("hw", NULL, COUNT + 1, 0, 0); ok(said("INJECTOR_NOT_STARTED") && !there("said"), "A14 the injector cannot be started");
    player(); file("mute", ""); CASE("hw", NULL, "LOADED_BUT_NOT_READY", lines("said") == 1, "A15 the library does not say it is ready (what an older one said in the same log does not count)");
    player(); CASE("hw", lock_dead, "LOADED", !there(A_LOCK), "A16 the lock of a loader that died does not block");
    player(); CASE("hw", lock_reused, "LOADED", !there(A_LOCK), "A16b nor one whose number belongs to another program now");
    player(); CASE("hw", lock_a_while, "LOADED", !there(A_LOCK), "A17 a stick was put in just now: it waits until that loader is done");
    player(); runs("hw", lock_alive, 0, 0, 0); { char l[48] = ""; int fd = open(A_LOCK, O_RDONLY); if (fd >= 0) { if (read(fd, l, 47) < 0) l[0] = 0; close(fd); } ok(said("OTHER_LOADER_AT_WORK") && !there("said") && !strcmp(l, "200 888\n"), "A18 it never ends: this one gives up, and leaves the other's lock alone"); }

    /* every system call refused, hanging, or the last one. A hang takes seconds each: every third one, or all with ASLEEP_ALL=1 */
    static const int ERR[] = { EIO, EINTR, ENOMEM };
    static const char *const HOW[] = { "", "refused", "hanging", "the last one it makes" };
    int n = 0;
    for (n = 1; n < 2000; n++) { player(); runs("hw", NULL, REFUSE, n, ENOSYS); if (strstr(log_, "ASLEEP_RESULT=LOADED ") && lines("said") == 1) { int more = 0; for (int k = 1; k <= 8; k++) { player(); runs("hw", NULL, DIE, n + k, 0); more += rc_ == 77; } if (!more) break; } }
    const int all = n;
    const char *q = getenv("ASLEEP_QUICK"); const int by = q ? atoi(q) : 1;
    for (int mode = REFUSE; mode <= DIE; mode++) {
        int wrong = 0, loaded = 0, ran = 0, stock = 0, done = 0;
        for (int e = 0; e < (mode == REFUSE ? 3 : 1); e++) for (int k = 1; k <= all; k += mode == HANG && !getenv("ASLEEP_ALL") ? 3 * by : by) {
            player(); runs("hw", NULL, mode, k, ERR[e]);
            const int inj_n = lines("said"), end = strstr(log_, "ASLEEP_RESULT=") != NULL, l = strstr(log_, "ASLEEP_RESULT=LOADED ") != NULL;
            char own[48] = ""; int fd = open(A_LOCK, O_RDONLY); if (fd >= 0) { if (read(fd, own, 47) < 0) own[0] = 0; close(fd); }
            int no = rc_ == -9 || rc_ == 66 || inj_n > 1 || (l && (inj_n != 1 || !there(mark))) || (inj_n && !there(mark)) || (mode != DIE && !end && rc_ != 0 && rc_ != 1 && rc_ != -SIGALRM) || (rc_ < 0 && !(mode == HANG && rc_ == -SIGALRM));      /* a hang in the very last steps: the kernel ends it */
            if (no) { wrong++; if (wrong < 4) { printf("     call %d %s (%s): the injector ran %d times, its mark is %s\n", k, HOW[mode], strerror(ERR[e]), inj_n, there(mark) ? "there" : "missing"); show(); } }
            done++; loaded += l; ran += inj_n; stock += !inj_n;
        }
        snprintf(w, sizeof w, "A%d each of its %d system calls %s, %d runs: always an end in time, the injector never twice, never \"loaded\" without it (%d loaded, %d stock)", 18 + mode, all, HOW[mode], done, loaded, stock);
        ok(!wrong && all > 40, w);
        (void)ran;
    }
    if (chdir("/")) return 2;
    gone(here);
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    (void)faults_seen; (void)asleep_main;
    return fails != 0;
}
