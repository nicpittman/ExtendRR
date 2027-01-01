/* doom_main.c -- ExtendRR: Doom as a small program of its own, beside the player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Started by src/mods/arcade/doom_port.c while the game is on the arcade's screen, and stopped with it. The Doom sources are in
 * third_party/doomgeneric, unchanged; here is what they stand on: time, keys, memory, the end.
 *
 * It must never cost the music anything:
 *   - it only gets processor time that nobody else wants (SCHED_IDLE, set before it starts), and the stick the same way (idle);
 *   - at most DOOM_ROOM of memory, and it is the first to go when the player has none left (oom_score_adj 1000);
 *   - it holds no file: the game file is read once and closed, everything the player had open is closed first;
 *   - it can write no file: after reading it gives up root, may open nothing more, and its sources' calls are refused (doom_files.h);
 *   - while a deck loads, and when the sound came late, it stands still (doom_watch.h);
 *   - it ends when nobody has moved the beat for DOOM_LOST_MS, and the system ends it, whatever it does, when the thread that started it is gone.
 * No sound: the song that plays is the sound.
 *
 * Usage: doom <name of the game file> <skill 1 .. 5>, with the open files of doom_share.h. One thread.
 */
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <sched.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include "doom_int.h"
#include "doomgeneric.h"
#include "m_argv.h"
#include "m_controls.h"

#define DOOM_ROOM (112u << 20)            /* the largest game file, Doom's own 8 MB and the program */
#define NOBODY 65534

struct doom_share *g_share;
extern int joybspeed;                     /* g_game.c: which button runs. A number no button has means always (vanilla) */
extern int key_prevweapon, key_nextweapon;

long doom_real_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000; }

void doom_nap(long ms) { struct timespec t = { ms / 1000, ms % 1000 * 1000000L }; nanosleep(&t, NULL); }

/* ---- the end ---- */
void doom_fail(const char *why)
{
    if (g_share) {
        size_t n = strlen(why); if (n >= sizeof g_share->why) n = sizeof g_share->why - 1;
        memcpy(g_share->why, why, n); g_share->why[n] = 0;
        for (char *p = g_share->why; *p; p++) if (*p < 32 || *p > 126) *p = ' ';
        __atomic_store_n(&g_share->state, DOOM_BAD, __ATOMIC_RELEASE);
    }
    _exit(1);
}
static void anybody(void)
{
    static uint32_t beat; static long since; const uint32_t b = g_share->beat; const long now = doom_real_ms();
    if (b != beat || !since) { beat = b; since = now; }
    else if (now - since > DOOM_LOST_MS) _exit(2);
}
void doom_look_after(void)                /* is anybody there, and may it go on? From every place that waits, reads or draws */
{
    for (anybody(); g_share->waits; anybody()) doom_nap(40);
}

/* ---- time ---- */
uint32_t DG_GetTicksMs(void) { return g_share->ms; }
void DG_SleepMs(uint32_t ms)              /* only while Doom waits for its next step (28 ms), 1 ms at a time: longer naps wake the processor less */
{
    static uint32_t was; static long since; const uint32_t at = g_share->ms; const long now = doom_real_ms(); (void)ms;
    if (at != was || !since) { was = at; since = now; }
    doom_look_after();
    doom_nap(now - since > 200 ? 40 : 4);      /* the clock stands: paused */
}
void DG_SetWindowTitle(const char *title) { (void)title; }

/* ---- files: none ---- */
static const char *g_name = "";
FILE *doom_no_file(const char *path, const char *how)
{
    static char one[1];
    if (how[0] == 'r' && !strcmp(path, g_name)) return fmemopen(one, sizeof one, "r");      /* M_FileExists asks for the game file: it is there, in memory */
    errno = ENOENT; return NULL;
}
int doom_no(const char *path) { (void)path; errno = EACCES; return -1; }
int doom_no2(const char *from, const char *to) { (void)from; (void)to; errno = EACCES; return -1; }
int doom_no_dir(const char *path, mode_t mode) { (void)path; (void)mode; errno = EACCES; return -1; }

/* ---- what it may ---- */
static void limit(int what, rlim_t most) { struct rlimit r = { most, most }; setrlimit((__rlimit_resource_t)what, &r); }
static void modest(void)
{
    sigset_t none; struct sched_param p = { 0 };
    for (int s = 1; s < 32; s++) if (s != SIGKILL && s != SIGSTOP) signal(s, SIG_DFL);      /* the player's own were for the player */
    signal(SIGPIPE, SIG_IGN); signal(SIGXFSZ, SIG_IGN);
    sigemptyset(&none); sigprocmask(SIG_SETMASK, &none, NULL);
    for (int fd = DOOM_FD_SELF; fd < 1024; fd++) close(fd);      /* itself, too: started is started. doom_port.c closed the rest already */
    if (chdir("/")) { }
    sched_setscheduler(0, SCHED_IDLE, &p);
    setpriority(PRIO_PROCESS, 0, 19);
    syscall(SYS_ioprio_set, 1, 0, 3 << 13);                      /* the disk: only when nobody else reads */
    int fd = open("/proc/self/oom_score_adj", O_WRONLY | O_CLOEXEC);
    if (fd >= 0) { if (write(fd, "1000", 4) != 4) { } close(fd); }
    limit(RLIMIT_CORE, 0); limit(RLIMIT_AS, DOOM_ROOM);
}
static void harmless(void)                /* from here on it can calculate, and draw into the block: nothing else */
{
    limit(RLIMIT_FSIZE, 0); limit(RLIMIT_NOFILE, 0);
    if (!geteuid() && (setgroups(0, NULL) || setgid(NOBODY) || setuid(NOBODY) || !setuid(0))) doom_fail("could not give up its rights");
    prctl(PR_SET_PDEATHSIG, SIGKILL, 0, 0, 0);                    /* last: giving up the rights takes it back */
}

int main(int argc, char **argv)
{
    static char *args[] = { "doom", "-iwad", NULL, "-skill", NULL, "-warp", "1", "1", "-nogui", "-nosound", "-nomusic", NULL };
    struct stat st;
    if (argc != 3 || argv[2][0] < '1' || argv[2][0] > '5' || argv[2][1] || strchr(argv[1], '/')) return 64;
    if (fstat(DOOM_FD_SHARE, &st) || st.st_size < (off_t)sizeof *g_share) return 65;
    void *m = mmap(NULL, sizeof *g_share, PROT_READ | PROT_WRITE, MAP_SHARED, DOOM_FD_SHARE, 0);
    if (m == MAP_FAILED) return 66;
    struct doom_share *s = m;
    if (s->magic != DOOM_MAGIC || s->bytes != sizeof *s) return 67;
    g_share = s; close(DOOM_FD_SHARE);
    modest();
    doom_wad_read(DOOM_FD_WAD);
    harmless();

    g_name = argv[1]; args[2] = argv[1]; args[4] = argv[2];
    myargc = (int)(sizeof args / sizeof *args) - 1; myargv = args;
    joybspeed = 29; key_prevweapon = '['; key_nextweapon = ']';
    D_DoomMain();
    __atomic_store_n(&s->state, DOOM_PLAYS, __ATOMIC_RELEASE);
    for (;;) { doom_look_after(); doom_screen_wanted(); doomgeneric_Tick(); }
}
