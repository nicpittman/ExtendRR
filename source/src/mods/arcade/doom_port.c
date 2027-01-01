/* doom_port.c -- ExtendRR: RR Arcade, DoomRR: starts the program that is Doom, hands it the keys, takes its pictures, ends it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Settings: none. The switch is the game file: DOOM/doom1.wad (or another of NAMES) on either stick. Without one nothing here
 * does anything, and the arcade has no DoomRR.
 * Why a program of its own: Doom takes memory as it likes and ends its process on any error. In the player's process that would
 * be the end of the music. src/doom/doom_main.c has what it may use and how it gives up the rest.
 * Threads: the view's thread asks for a game, moves its clock and looks at its pictures: start(), step(), look(). The poll thread does all
 * that takes time: files, starting, ending. start() to poll: g_order; poll to look(): g_ready. Nobody waits.
 * The start: vfork(), so the player's page tables are not copied, only this thread stands still until execve, and its other threads run on. Not the
 * library's clone(): with shared memory the player's would leave -1 behind as this thread's own number. The end sends SIGCHLD, as for any
 * child; the player has no handler for it. A wait() of the player's for any child would see this one: the poll takes "no such child" for its end.
 * To wait, it is stopped (SIGSTOP), so also when it would not listen; when this thread ends, the system ends it (doom_main.c).
 * State: the shared block stays from the first game until power off (195 KB). The program itself is gone with the arcade.
 * Failure: anything at all: the page says why, the arcade goes on.
 * Evidence: emulator and tests/doom_test.sh. On a player twice, 88 and 80 s, on 1 January 2027: it started, and no block of sound was late.
 */
#include "arc_small.h"
#include "../../core/xrr.h"
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <sched.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include "../../platform/media.h"
#include "../../platform/meminfo.h"
#include "doom.h"
#include "doom_watch.h"
#include "../decks/decks.h"
#pragma weak xd_count
#include "../../ask/prof.h"
XRR_MAY_LACK(xrr_prof_audio); XRR_MAY_LACK(xrr_prof_late);

/* tools/doom_build.sh; a build without it has no Doom */
extern const uint8_t xrr_doom_blob[] __attribute__((weak, visibility("hidden"))), xrr_doom_blob_end[] __attribute__((weak, visibility("hidden")));

#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)
#define FILE_FLAGS (O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC)
#define WAD_MOST_MB 72                    /* as doom_wad.c */
#define OWN_MB 16                         /* what the program takes besides the game file: 14 with Freedoom, in the emulator */
#define LEFT_MB 60                        /* and what has to be left for the player after that */
#define KEEP_MB 40                        /* less than that while it runs (Decks 3 and 4 were switched on): it has to go */
#ifndef DOOM_MEMINFO
#define DOOM_MEMINFO "/proc/meminfo"      /* the test has its own */
#endif
#define P_EXE   XRR_DIR "/doom.new"
#define P_SHARE XRR_DIR "/doom.share"

/* whole games only, by the names Doom knows them by; the first that is there */
static const char *const NAMES[] = { "doom.wad", "doom2.wad", "doom1.wad", "tnt.wad", "plutonia.wad", "freedoom1.wad", "freedoom2.wad" };
static struct { char path[320]; const char *name; int mb; } g_wad;      /* poll thread */

static struct doom_share *volatile g_share; static int g_share_fd = -1;
static volatile unsigned g_order;         /* what is asked for: a number that counts up << 4 | skill; skill 0 = none */
static volatile unsigned g_ready;         /* the order whose program runs, or ran: from here on the block is this game's */
static volatile int g_gone; static char g_why[96];      /* it ended, and why: g_why is written before g_gone */
static pid_t g_pid;                       /* poll thread */
static int g_killed; static struct doom_watch g_watch;
static int g_stands, g_pictured; static long g_since, g_began, g_looked;      /* it is stopped, and since when; its first picture came; the start; the last look at the memory */
static volatile long g_page; static const char *volatile g_short;      /* the start page asks (its thread); what it is told */
static unsigned g_front; static int g_have; static uint32_t g_held; static int32_t g_jog;      /* the view's thread */

/* ---- the game file ---- */
static int wad_in(int part, const char *where)       /* a stick's root folder, open */
{
    static const char *const FOLDER[] = { "DOOM", "doom" };
    for (int f = 0; f < 2; f++) {
        int dir = openat(part, FOLDER[f], DIR_FLAGS); if (dir < 0) continue;
        for (unsigned i = 0; i < sizeof NAMES / sizeof *NAMES; i++) for (int big = 0; big < 2; big++) {
            char n[24]; size_t k = 0; for (; NAMES[i][k]; k++) n[k] = (char)(big && NAMES[i][k] >= 'a' && NAMES[i][k] <= 'z' ? NAMES[i][k] - 32 : NAMES[i][k]);
            n[k] = 0;
            int fd = openat(dir, n, FILE_FLAGS); if (fd < 0) continue;
            char mark[4] = { 0 }; const off_t bytes = lseek(fd, 0, SEEK_END); const int whole = pread(fd, mark, 4, 0) == 4 && !memcmp(mark, "IWAD", 4); close(fd);
            if (bytes < 1024 || bytes > ((off_t)WAD_MOST_MB << 20)) { xrr_log("DOOM %s: %ld bytes, not a size a game has", n, (long)bytes); continue; }
            if (!whole) { xrr_log("DOOM %s: not a whole game (it does not begin with IWAD), the next name", n); continue; }
            snprintf(g_wad.path, sizeof g_wad.path, "%s/%s/%s", where, FOLDER[f], n); g_wad.name = NAMES[i]; g_wad.mb = (int)(bytes >> 20) + 1;
            close(dir); return 1;
        }
        close(dir);
    }
    return 0;
}
static void start(int skill); static void step(uint32_t held, const uint8_t downs[DOOM_KEYS], int jog); static void look(struct doom_look *o); static const char *missing(void);
int doom_port_there(void)
{
    static const struct doom_table TABLE = { start, step, look, missing };
    const char *root = rrp_media_root(); DIR *m; int found = 0;
    if (!xrr_doom_blob || !xrr_doom_blob_end || &xrr_doom_blob_end[0] == &xrr_doom_blob[0]) return 0;
    if (!(m = opendir(root))) return 0;
    for (struct dirent *u; !found && (u = readdir(m));) {
        char name[256]; DIR *d; if (strncmp(u->d_name, "usb", 3)) continue;
        snprintf(name, sizeof name, "%.127s/%.40s", root, u->d_name);
        if (!(d = opendir(name))) continue;
        for (struct dirent *v; !found && (v = readdir(d));) {
            if (v->d_name[0] == '.' || !strcmp(v->d_name, "mfi") || !strcmp(v->d_name, "mtp")) continue;      /* as platform/media.c */
            int part = openat(dirfd(d), v->d_name, DIR_FLAGS); if (part < 0) continue;
            char at[280]; if (snprintf(at, sizeof at, "%s/%s", name, v->d_name) < (int)sizeof at) found = wad_in(part, at);
            close(part);
        }
        closedir(d);
    }
    closedir(m);
    if (found) __atomic_store_n(&arc_doom_table, &TABLE, __ATOMIC_RELEASE);
    return found;
}

/* ---- the start ---- */
static int left_mb(void)
{
    char b[2048]; int fd = open(DOOM_MEMINFO, O_RDONLY | O_CLOEXEC); ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : 0;
    if (fd >= 0) close(fd);
    if (n <= 0) return -1;
    b[n] = 0; return (int)rrp_mem_left_mb(b, NULL);
}
static int need_mb(void) { return g_wad.mb + OWN_MB + LEFT_MB; }
static const char *too_full(int mb) { return mb < 0 || mb >= need_mb() ? NULL : xd_count && xd_count() ? "Not enough memory: turn Decks 3 and 4 off first" : "Not enough memory free now"; }
static int new_file(const char *path, mode_t mode) { unlink(path); return open(path, O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, mode); }
static int program(void)                  /* the program as an open file that has no name any more; -1 = no */
{
    const size_t n = (size_t)(xrr_doom_blob_end - xrr_doom_blob); size_t at = 0; int fd = new_file(P_EXE, 0700), ro;
    if (fd < 0) return -1;
    while (at < n) { ssize_t k = write(fd, xrr_doom_blob + at, n - at); if (k > 0) at += (size_t)k; else if (k == 0 || errno != EINTR) break; }
    close(fd);
    ro = at == n ? open(P_EXE, O_RDONLY | O_NOFOLLOW | O_CLOEXEC) : -1;
    unlink(P_EXE);
    return ro;
}
static struct doom_share *share(void)
{
    if (g_share) return g_share;
    if ((g_share_fd = new_file(P_SHARE, 0600)) < 0) return NULL;
    unlink(P_SHARE);
    void *m = ftruncate(g_share_fd, sizeof(struct doom_share)) ? MAP_FAILED : mmap(NULL, sizeof(struct doom_share), PROT_READ | PROT_WRITE, MAP_SHARED, g_share_fd, 0);
    if (m == MAP_FAILED) { close(g_share_fd); g_share_fd = -1; return NULL; }
    __atomic_store_n(&g_share, m, __ATOMIC_RELEASE);
    return g_share;
}
struct born { int fd[3]; int most; char *const *argv; };
/* In the new process, still in the player's memory: system calls only, and nothing is written but the stack below the thread that waits */
static void __attribute__((noinline, noreturn)) born(const struct born *b)
{
    static char *const env[] = { NULL }; int up[3], null; struct sched_param usual = { 0 };
    sched_setscheduler(0, SCHED_OTHER, &usual); setpriority(PRIO_PROCESS, 0, 19);      /* nothing of a sound thread's rank; doom_main.c goes on to SCHED_IDLE */
    for (int i = 0; i < 3; i++) if ((up[i] = (int)syscall(55, b->fd[i], F_DUPFD, 20)) < 0) _exit(126);
    if ((null = open("/dev/null", O_RDWR)) < 0) _exit(126);
    if ((null = (int)syscall(55, null, F_DUPFD, 20)) < 0) _exit(126);      /* 55 = fcntl: the host headers would bind it to one that glibc 2.13 lacks */
    for (int i = 0; i < 3; i++) dup2(null, i);
    for (int i = 0; i < 3; i++) if (dup2(up[i], DOOM_FD_SHARE + i) < 0) _exit(126);
    for (int i = DOOM_FD_SELF + 1; i < b->most; i++) close(i);      /* the player's sticks, sound and screen are none of its business */
    execve("/proc/self/fd/5", b->argv, env);
    _exit(127);
}
_Static_assert(DOOM_FD_SELF == 5, "the path in born()");
static pid_t __attribute__((noinline)) bear(const struct born *b) { const pid_t pid = vfork(); if (!pid) born(b); return pid; }      /* a frame of its own: nothing here changes after vfork() */
static pid_t start_it(int exe, int wad, int skill)
{
    char what[2] = { (char)('0' + skill), 0 }, name[24]; struct rlimit most; sigset_t all, was;
    char *const argv[] = { (char *)"doom", name, what, NULL }; struct born b = { { g_share_fd, wad, exe }, 1024, argv };
    snprintf(name, sizeof name, "%s", g_wad.name);
    if (!getrlimit(RLIMIT_NOFILE, &most) && most.rlim_cur > 1024) b.most = most.rlim_cur < 8192 ? (int)most.rlim_cur : 8192;
    sigfillset(&all); pthread_sigmask(SIG_SETMASK, &all, &was);      /* no handler of the player's may run in the child */
    const pid_t pid = bear(&b);
    int e = errno; pthread_sigmask(SIG_SETMASK, &was, NULL); errno = e;
    return pid;
}
static void gone(const char *why) { snprintf(g_why, sizeof g_why, "%s", why); __atomic_store_n(&g_gone, 1, __ATOMIC_RELEASE); xrr_log("DOOM not running: %s", g_why); }
static void launch(unsigned order)
{
    struct doom_share *s = share(); int exe = -1, wad = -1, mb = left_mb(); const char *full = too_full(mb); const int skill = (int)(order & 15);
    g_gone = 0; g_killed = g_stands = g_pictured = 0; g_began = g_looked = xrr_now_ms(); g_watch = (struct doom_watch){ 0 };
    if (s) {
        memset(s, 0, sizeof *s); s->magic = DOOM_MAGIC; s->bytes = sizeof *s;
        if (!xrr_prof_late || !xrr_prof_audio || xrr_prof_audio(1)) gone("The sound can not be watched here");      /* without that it may not run */
        else if (full) { xrr_log("DOOM needs %d MB, there are %d", need_mb(), mb); gone(full); }
        else if (!g_wad.name || (wad = open(g_wad.path, FILE_FLAGS)) < 0) gone("The game file is not there any more");
        else if ((exe = program()) < 0) gone("It could not be put into memory");
        else if ((g_pid = start_it(exe, wad, skill)) <= 0) { g_pid = 0; xrr_log("DOOM start: %s", strerror(errno)); gone("It did not start"); }
        else xrr_log("DOOM starts: process %d, %s, %d MB, skill %d, %d MB of memory were free", (int)g_pid, g_wad.name, g_wad.mb, skill, mb);
    } else gone("No memory to share");
    if (exe >= 0) close(exe);
    if (wad >= 0) close(wad);
    __atomic_store_n(&g_ready, order, __ATOMIC_RELEASE);
}

/* ---- the poll thread, every 250 ms ---- */
static void end_it(const char *why) { g_killed = 1; kill(g_pid, SIGKILL); if (why) gone(why); }
static void for_the_music(struct doom_share *s, int loads)
{
    const long now = xrr_now_ms(); const int may = doom_may(&g_watch, xrr_prof_late(), loads, now), stands = may == DOOM_HAS_TO_WAIT;
    if (may == DOOM_HAS_TO_END) { end_it("Stopped: the music needs the player"); return; }
    if (now - g_looked >= 1000) {
        const int mb = left_mb(); g_looked = now;
        if (mb >= 0 && mb < KEEP_MB) { xrr_log("DOOM: %d MB of memory are left", mb); end_it("Stopped: the music needs the memory"); return; }
    }
    if (stands == g_stands) return;
    g_stands = stands; s->waits = (uint32_t)stands; kill(g_pid, stands ? SIGSTOP : SIGCONT);      /* the flag is for the page, and in case the signal is not enough */
    if (stands) { g_since = now; xrr_log("DOOM waits: %s", loads ? "a deck loads" : "the sound came late"); } else xrr_log("DOOM goes on after %ld ms", now - g_since);
}
/* What the start page has to say, so that nobody goes through all the questions first. Only while it asks, once a second */
static void for_the_page(void)
{
    static long at; const long now = xrr_now_ms(), asked = __atomic_load_n(&g_page, __ATOMIC_ACQUIRE);
    if (!asked || now - asked > 2000) { g_short = NULL; at = 0; return; }
    if (at && now - at < 1000) return;
    at = now; g_short = too_full(left_mb());
}
void doom_port_poll(int loads)
{
    const unsigned order = __atomic_load_n(&g_order, __ATOMIC_ACQUIRE);
    if (g_pid) {
        int st = 0; const pid_t r = waitpid(g_pid, &st, WNOHANG | __WALL); struct doom_share *s = g_share;
        if (r == g_pid || (r < 0 && errno == ECHILD)) {
            char why[96]; snprintf(why, sizeof why, "%.79s", s->why); why[79] = 0;
            for (char *p = why; *p; p++) if (*p < 32 || *p > 126) *p = '?';
            xrr_log("DOOM ended%s: %s %d, %u pictures, %u ms of game", g_killed ? " as asked" : " by itself",
                WIFSIGNALED(st) ? "signal" : "exit", WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st), (unsigned)s->pictures, (unsigned)s->ms);
            g_pid = 0;
            if (!g_killed) gone(why[0] ? why : WIFEXITED(st) && WEXITSTATUS(st) >= 126 ? "It did not start" : "Doom has stopped. The music is fine");
        } else {
            s->beat++;
            if (!g_pictured && s->pictures) { g_pictured = 1; xrr_log("DOOM first picture %ld ms after its start", xrr_now_ms() - g_began); }
            if (order != g_ready && !g_killed) end_it(NULL);
            if (!g_killed) for_the_music(s, loads);
            return;
        }
    }
    for_the_page();
    if (order == g_ready) return;
    if (order & 15 && loads) return;      /* later: the deck first */
    if (order & 15) launch(order); else __atomic_store_n(&g_ready, order, __ATOMIC_RELEASE);
}

/* ---- the view's thread ---- */
static void ask(int skill)
{
    unsigned was = __atomic_load_n(&g_order, __ATOMIC_RELAXED);
    while (!__atomic_compare_exchange_n(&g_order, &was, ((was >> 4) + 1) << 4 | (unsigned)skill, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) { }
}
void doom_port_stop(void) { if (__atomic_load_n(&g_order, __ATOMIC_ACQUIRE) & 15) ask(0); }
static void start(int skill) { g_front = 2; g_have = 0; g_held = 0; g_jog = 0; ask(skill); }
static int mine(void) { return __atomic_load_n(&g_ready, __ATOMIC_ACQUIRE) == __atomic_load_n(&g_order, __ATOMIC_ACQUIRE); }
static const char *missing(void) { __atomic_store_n(&g_page, xrr_now_ms() | 1, __ATOMIC_RELEASE); return g_short; }
static void step(uint32_t held, const uint8_t downs[DOOM_KEYS], int jog)
{
    struct doom_share *s = g_share;
    if (!mine() || g_gone || !s || s->waits) return;
    for (int i = 0; i < DOOM_KEYS; i++) if (downs[i]) s->downs[i] += downs[i];
    if (held != g_held) s->held = g_held = held;
    if (jog) s->jog = g_jog = (int32_t)((uint32_t)g_jog + (uint32_t)jog);
    if (s->state == DOOM_PLAYS || s->state == DOOM_LOADS) s->ms += ARC_STEP_MS;
}
static void look(struct doom_look *o)
{
    struct doom_share *s = g_share; *o = (struct doom_look){ .is = DOOM_IS_COMING };
    if (!mine()) return;
    if (__atomic_load_n(&g_gone, __ATOMIC_ACQUIRE)) { o->is = DOOM_IS_GONE; o->why = g_why; return; }
    if (!s) return;
    o->waits = s->waits != 0;
    const uint32_t percent = s->percent; o->percent = percent > 100 ? 100 : (int)percent;
    if (__atomic_load_n(&s->middle, __ATOMIC_ACQUIRE) & DOOM_NEW) {
        const uint32_t m = __atomic_exchange_n(&s->middle, g_front, __ATOMIC_ACQ_REL) & 3;
        if (m <= 2) { g_front = m; g_have = 1; }      /* 3: nobody writes that. Stay with what there is */
    }
    o->is = s->state == DOOM_PLAYS || g_have ? DOOM_IS_ON : DOOM_IS_LOADING;
    if (g_have) { o->px = s->px[g_front]; o->pal = s->pal[g_front]; }
}
