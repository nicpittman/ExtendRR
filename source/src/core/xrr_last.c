/* xrr_last.c -- ExtendRR core: the last line. When the player's process gets a fatal signal, it says which, where, and what a mod did.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The log is in memory and reaches the stick only when the player's own code runs the loader again. After a crash it never does,
 * and with the power it is gone (test9, RACERR). With safety_net = on the five signals that end a process get a handler: SIGILL,
 * SIGABRT, SIGBUS, SIGFPE, SIGSEGV. The player sets none of these itself (its code: only 2, 3, 13 and 14), so without us they end
 * it at once, and the music with it. What happens then:
 *   1. a CRASH line goes to the log in memory, then to ExtendRR_LOG/crash.txt on the stick with ExtendRR.txt, with the end of the log,
 *   2. was it a screen of ours, in a guarded section (xrr_guard.h has the rules)? That screen is over, its thread goes on after the
 *      section, and nobody else notices. This is the only fault that is ever kept from the player,
 *   3. all others: the five are put back to what they were and the signal goes on to who had it before: a fault happens again when
 *      we return, one that was sent is sent again.
 * A fault in 1 itself goes straight to 3. A second thread that falls meanwhile waits for 1, 2 s at most. Only system calls and
 * this file's own code run here: no lock, no allocation, no printf. The other threads run on, also the sound.
 *
 * An address is given as file + offset, for addr2line. CALLS: words on the stack that are return addresses into our library.
 * Switched off while it runs: the old handlers are back.
 */
#include "xrr.h"
#include "xrr_guard.h"
#include "xrr_last.h"
#include "../platform/media.h"
#include "../platform/stick.h"
#include <dirent.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <time.h>
#include <ucontext.h>

const char *volatile xrr_last_what, *volatile xrr_last_step;

static const struct { int sig; const char *name; } SIG[] = {
    { SIGILL, "4 (no such instruction)" }, { SIGABRT, "6 (gave up by itself)" }, { SIGBUS, "7 (bad address)" }, { SIGFPE, "8 (divided by zero)" }, { SIGSEGV, "11 (no memory there)" } };
#define NSIG_ (int)(sizeof SIG / sizeof *SIG)
static struct sigaction g_old[NSIG_];
static int g_on;                                  /* the handlers are ours: poll thread and handler */
#define PATH 320
static char g_path[2][PATH]; static int g_use;    /* the stick's root folder, "" = none: g_path[g_use] counts */
#define TAIL (24 * 1024)                          /* so much of the log's end goes with it */
#ifndef LAST_OPEN
#define LAST_OPEN open                            /* the tests have a stick that does not answer */
#endif
#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)

/* ---- a line, by hand ---- */
struct line { int n; char t[700]; };
static void put(struct line *l, const char *s) { while (*s && l->n < (int)sizeof l->t - 2) l->t[l->n++] = *s++; }
static void num(struct line *l, unsigned long v, unsigned base)
{
    char d[24]; int n = 0;
    do { d[n++] = "0123456789abcdef"[v % base]; v /= base; } while (v && n < 20);
    while (n && l->n < (int)sizeof l->t - 2) l->t[l->n++] = d[--n];
}
static void all(int fd, const char *s, size_t n) { while (n) { ssize_t k = write(fd, s, n); if (k > 0) { s += k; n -= (size_t)k; } else if (k == 0 || errno != EINTR) return; } }

/* ---- where an address is: /proc/self/maps, read in pieces ---- */
#define PLACES 13
#define FIRST 7                                   /* pc, lr, sp, our code, our .data, who called, the stack: then the calls */
#define place xrr_place
void xrr_where(struct place *p, int n, char *b, size_t cap)      /* b: the caller's, so that the watch (xrr_watch.c) and a fall do not share one */
{
    char row[300]; int len = 0; ssize_t k; int fd = open("/proc/self/maps", O_RDONLY | O_CLOEXEC);
    while (fd >= 0 && (k = read(fd, b, cap)) > 0) for (ssize_t i = 0; i < k; i++) {
        if (b[i] != '\n') { if (len < (int)sizeof row - 1) row[len++] = b[i]; continue; }
        row[len] = 0; len = 0;
        uintptr_t v[3] = { 0, 0, 0 }; const char *s = row, *base; int field = 0, d, can = 0;      /* "start-end rwxp offset dev inode   path" */
        for (; *s && field < 3; s++) {
            if (field == 2 && *s == ' ') break;
            d = *s >= '0' && *s <= '9' ? *s - '0' : *s >= 'a' && *s <= 'f' ? *s - 'a' + 10 : -1;
            if (d >= 0) v[field] = v[field] << 4 | (uintptr_t)d; else { field++; if (field == 2) { while (*s == ' ') s++; can = (*s == 'r') | (s[0] && s[1] && s[2] == 'x') << 1; while (*s && *s != ' ') s++; } }
        }
        base = strrchr(row, '/'); base = base ? base + 1 : strchr(row, '['); if (!base) base = "?";
        for (int q = 0; q < n; q++) if (p[q].at >= v[0] && p[q].at < v[1]) {
            size_t m = strlen(base); if (m > sizeof p[q].file - 1) m = sizeof p[q].file - 1;
            p[q].start = v[0]; p[q].end = v[1]; p[q].can = (uint8_t)can; p[q].off = v[2]; memcpy(p[q].file, base, m); p[q].file[m] = 0;
        }
    }
    if (fd >= 0) close(fd);
}
static void find(struct place *p, int n) { static char b[1024]; xrr_where(p, n, b, sizeof b); }
static void say(struct line *l, const struct place *p)
{
    if (!p->end) { put(l, "0x"); num(l, p->at, 16); return; }
    put(l, p->file); put(l, "+0x"); num(l, p->at - p->start + p->off, 16);
}

/* ---- the stick: only the folder that has ExtendRR.txt in it at this moment, so never the player's own memory ---- */
static void to_stick(const struct line *l)
{
    static char b[4096]; const char *path = g_path[__atomic_load_n(&g_use, __ATOMIC_ACQUIRE)]; ssize_t k;
    int root = *path ? open(path, DIR_FLAGS) : -1, dir = -1, fd = -1, log;
    if (!xrr_stick_is(root)) return;
    mkdirat(root, "ExtendRR_LOG", 0755);
    if ((dir = openat(root, "ExtendRR_LOG", DIR_FLAGS)) >= 0) fd = openat(dir, "crash.txt", O_WRONLY | O_CREAT | O_APPEND | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (fd < 0) return;
    all(fd, "\n==== ", 6); all(fd, l->t, (size_t)l->n); fsync(fd);              /* the line first: it is there even if the rest is not */
    if ((log = open(XRR_LOG, O_RDONLY | O_CLOEXEC)) >= 0) {
        off_t size = lseek(log, 0, SEEK_END); lseek(log, size > TAIL ? size - TAIL : 0, SEEK_SET);
        while ((k = read(log, b, sizeof b)) > 0) all(fd, b, (size_t)k);
    }
    fsync(fd); fsync(dir);
}

#if defined __arm__
#define REG(u, r) ((uintptr_t)(u)->uc_mcontext.arm_##r)
#elif defined __aarch64__ && defined __linux__
#define arm64_pc pc
#define arm64_lr regs[30]
#define arm64_sp sp
#define REG(u, r) ((uintptr_t)(u)->uc_mcontext.arm64_##r)
#else
#define REG(u, r) ((uintptr_t)(u) & 0)            /* the host tests elsewhere: no addresses */
#endif
int xrr_called(uintptr_t at)                   /* the instruction before it is a call */
{
#ifdef __arm__
    uint32_t i; memcpy(&i, (const void *)(at - 4), 4); return !(at & 3) && ((i >> 24) == 0xeb || (i & 0x0ffffff0u) == 0x012fff30u);
#else
    return !(at & 3);
#endif
}
static void give_back(void) { for (int i = 0; i < NSIG_; i++) sigaction(SIG[i].sig, &g_old[i], NULL); }
static struct line g_l; static struct place g_p[PLACES];     /* the handler's, one thread at a time */
__attribute__((no_sanitize_address))              /* it reads the whole stack, a checker's gaps too */
static int calls(struct place *p)
{
    static struct place t[24]; int n = FIRST, k = 0; uintptr_t s = p[2].at & ~(uintptr_t)(sizeof s - 1), end;
    p[6] = p[2]; if (p[2].end && !(p[2].can & 1)) { p[6].at = s = p[2].end; p[6].end = 0; find(p + 6, 1); }      /* in the gap below a full stack: that begins behind it */
    end = !(p[6].can & 1) ? 0 : s + 6144 < p[6].end ? s + 6144 : p[6].end;
    /* who called the piece of code that pc is in: lr says it, or, where memcpy has long used lr for something else, the first return address on the stack */
    p[5] = p[1];
    if (!(p[1].can & 2) || p[1].at < p[1].start + 4 || !xrr_called(p[1].at)) {
        memset(t, 0, sizeof t); p[5] = t[0];
        for (; k < 24 && s + (uintptr_t)(k + 1) * sizeof s <= end; k++) memcpy(&t[k].at, (const char *)s + (uintptr_t)k * sizeof s, sizeof s);
        find(t, k); for (int i = 0; i < k && !p[5].end; i++) if (t[i].can & 2 && t[i].at >= t[i].start + 4 && xrr_called(t[i].at)) p[5] = t[i];
    }
    for (; s + sizeof s <= end && n < PLACES; s += sizeof s) {
        uintptr_t w; memcpy(&w, (const void *)s, sizeof w);
        if (w >= p[3].start + 4 && w < p[3].end && xrr_called(w)) { p[n] = p[3]; p[n++].at = w; }
    }
    return n;
}
static void handler(int sig, siginfo_t *si, void *ctx)
{
    static volatile struct { int busy, done, gap[4]; } f;      /* the gap: this must never look like a lock that we hold (xrr_guard.c) */
    struct line *l = &g_l; struct place *p = g_p; ucontext_t *u = ctx; const char *what = xrr_last_what, *step = xrr_last_step, *no = "", *in = xrr_guard_name();
    int e = errno, n, log, self = (int)getpid(), tid = (int)syscall(SYS_gettid), hangs = xrr_guard_kicked(sig, si), first;
    if (hangs < 0) { errno = e; return; }         /* the watch was too late: that picture is done */
    first = __sync_val_compare_and_swap(&f.busy, 0, tid);
    if (first && hangs) { errno = e; return; }    /* another thread falls at this moment: the watch tries again */
    for (int i = 0; first && first != tid && i < 100 && !f.done; i++) { long t[2] = { 0, 20000000 }; syscall(SYS_nanosleep, t, NULL); /* the player's glibc has no __nanosleep64 */ first = __sync_val_compare_and_swap(&f.busy, 0, tid); }
    if (!first) {
        const char *name = "?"; for (int i = 0; i < NSIG_; i++) if (SIG[i].sig == sig) name = SIG[i].name;
        memset(p, 0, sizeof g_p); l->n = 0;
        p[0].at = REG(u, pc); p[1].at = REG(u, lr); p[2].at = REG(u, sp); p[3].at = (uintptr_t)xrr_called; p[4].at = (uintptr_t)&xrr_guard_data; find(p, 5);
        n = calls(p); no = xrr_guard_no(sig, si, &p[0], &p[5], &p[3], &p[4]);
        if (hangs && no) { f.busy = 0; errno = e; return; }        /* not here: the watch tries again */
        num(l, (unsigned long)xrr_now_ms(), 10); put(l, " tid="); num(l, (unsigned long)tid, 10); put(l, hangs ? " HANGS" : " CRASH signal "); if (!hangs) put(l, name);
        put(l, si->si_code <= 0 ? ", sent, at " : ", at "); say(l, &p[0]); put(l, " from "); say(l, &p[1]);
        if (si->si_code > 0) { put(l, ", address 0x"); num(l, (unsigned long)si->si_addr, 16); }
        if (!no) { put(l, "; CAUGHT: "); put(l, in); put(l, " is over until power off, all else goes on"); } else { put(l, "; NOT CAUGHT, "); put(l, no); if (in) { put(l, ", in "); put(l, in); } }
        put(l, "; mods: "); put(l, what ? what : "nothing special"); if (step) { put(l, ", "); put(l, step); }
        put(l, "; CALLS"); for (int i = FIRST; i < n; i++) { put(l, " "); say(l, &p[i]); }
        l->t[l->n++] = '\n';
        if ((log = open(XRR_LOG, O_WRONLY | O_APPEND | O_CLOEXEC)) >= 0) { all(log, l->t, (size_t)l->n); close(log); }
        to_stick(l);
        if (!no) { __atomic_store_n(&f.busy, 0, __ATOMIC_RELEASE); errno = e; xrr_guard_land(&u->uc_sigmask, hangs); }
        f.done = 1;
    }
    give_back(); errno = e;
    if (si->si_code <= 0) syscall(SYS_tgkill, self, tid, sig);   /* abort(), raise(), also what ARM does with x / 0: it waits until we return */
}

/* ---- the poll thread ---- */
static void live(int on)
{
    struct sigaction a, now; int i;
    if (on == g_on) return;
    if (!on) {
        xrr_guard_on(0);
        for (i = 0; i < NSIG_; i++) if (!sigaction(SIG[i].sig, NULL, &now) && now.sa_sigaction == handler) sigaction(SIG[i].sig, &g_old[i], NULL);      /* somebody else's stays */
        g_on = 0; xrr_log("SAFETY_NET off: fatal signals are the player's own again"); return;
    }
    memset(&a, 0, sizeof a); a.sa_sigaction = handler; a.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART; sigemptyset(&a.sa_mask);
    for (i = 0; i < NSIG_; i++) if (sigaction(SIG[i].sig, NULL, &g_old[i])) break;      /* all known before one is changed */
    if (i == NSIG_) for (i = 0; i < NSIG_; i++) if (sigaction(SIG[i].sig, &a, NULL)) { give_back(); break; }
    if (i < NSIG_) { xrr_log("SAFETY_NET REFUSED: no handler for signal %d (%d)", SIG[i].sig, errno); g_on = 1; return; }      /* 1: do not ask again */
    g_on = 1; xrr_guard_on(1); xrr_log("SAFETY_NET on: a fatal signal writes its last line here and to ExtendRR_LOG/crash.txt, then ends the player as always; in a screen of ours it ends only that");
}
static void look(char to[PATH])                   /* where the stick with ExtendRR.txt is now, "" = nowhere */
{
    const char *root = rrp_media_root(); char usb[200]; DIR *m = opendir(root), *d; int best = 0;
    to[0] = 0;
    for (struct dirent *u, *v; m && best < XRR_STICK_NEW && (u = readdir(m));) {
        if (strncmp(u->d_name, "usb", 3)) continue;
        snprintf(usb, sizeof usb, "%.127s/%.64s", root, u->d_name); d = opendir(usb);
        while (d && best < XRR_STICK_NEW && (v = readdir(d))) {
            char f[PATH] = ""; int dir, is;
            if (v->d_name[0] == '.' || !strcmp(v->d_name, "mfi") || !strcmp(v->d_name, "mtp")) continue;      /* as media.c */
            snprintf(f, sizeof f, "%.199s/%.100s", usb, v->d_name);
            if ((is = xrr_stick_is(dir = LAST_OPEN(f, DIR_FLAGS))) > best) { best = is; memcpy(to, f, PATH); }
            if (dir >= 0) close(dir);
        }
        if (d) closedir(d);
    }
    if (m) closedir(m);
}
static pthread_mutex_t g_look = PTHREAD_MUTEX_INITIALIZER; static unsigned g_asked; static int g_alive;      /* g_look: the last look that was asked for, and how many are under way */
static void found(const char *to)                 /* under g_look, but for the handler */
{
    int now = g_use;
    if (strcmp(to, g_path[now])) { memcpy(g_path[!now], to, PATH); __atomic_store_n(&g_use, !now, __ATOMIC_RELEASE); }
}
static void *looker(void *arg)                    /* one look, then it is gone. A stick that does not answer keeps it, and nobody else */
{
    char to[PATH]; const unsigned nr = (unsigned)(uintptr_t)arg;
    xrr_thread_tag("safety", "xrr-laststick"); look(to);
    pthread_mutex_lock(&g_look);
    if (nr == g_asked) found(to);                 /* else a later one knows better */
    g_alive--;
    pthread_mutex_unlock(&g_look);
    return NULL;
}
/* The folders of the sticks by name, and what is mounted: another sum when a stick comes or goes. Nothing on a stick is touched for that */
static uint32_t sticks_sum(int *some)              /* some = there is a folder of a stick */
{
    *some = 0; char b[512]; uint32_t h = 2166136261u; ssize_t k; const char *root = rrp_media_root(); DIR *m = opendir(root), *d;
    for (struct dirent *u, *v; m && (u = readdir(m));) {
        if (strncmp(u->d_name, "usb", 3)) continue;
        snprintf(b, sizeof b, "%.127s/%.64s", root, u->d_name); d = opendir(b);
        while (d && (v = readdir(d))) { *some |= v->d_name[0] != '.'; for (const char *c = v->d_name; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u; h = (h ^ (uint8_t)u->d_name[3]) * 16777619u; }
        if (d) closedir(d);
    }
    if (m) closedir(m);
    const int fd = open("/proc/mounts", O_RDONLY | O_CLOEXEC);
    while (fd >= 0 && (k = read(fd, b, sizeof b)) > 0) for (ssize_t i = 0; i < k; i++) h = (h ^ (uint8_t)b[i]) * 16777619u;
    if (fd >= 0) close(fd);
    return h ? h : 1;
}
static void look_again(void)                      /* every 2 s. The first look is made here: the player has just read the mods from that stick */
{
    static uint32_t was; static unsigned none; int some; const uint32_t is = sticks_sum(&some); char to[PATH]; pthread_t th; pthread_attr_t at;
    pthread_mutex_lock(&g_look);
    none = *g_path[g_use] || g_alive || !some ? 0 : none + 1;    /* a stick is in, and none with ExtendRR.txt is known: again after 4 s, the file may come later */
    if (is == was && none < 2) { pthread_mutex_unlock(&g_look); return; }
    none = 0;
    if (!was) { was = is; look(to); found(to); }
    else if (g_alive < 3) {                       /* else later: that many sticks do not answer */
        pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 64 * 1024);
        g_alive++; g_asked++;
        if (pthread_create(&th, &at, looker, (void *)(uintptr_t)g_asked)) g_alive--; else was = is;
        pthread_attr_destroy(&at);
    }
    pthread_mutex_unlock(&g_look);
}
static int wants(void) { return xrr_mods_on() && xrr_cfg_on("safety_net", 1); }
static void poll(void)
{
    static unsigned n;
    live(wants());                                /* from the first look on, not at the start: the injector itself ends with a fault that it catches */
    if (g_on && n++ % 8 == 0) look_again();       /* every 2 s */
    if (g_on) xrr_guard_watch(xrr_now_ms());
    if (xrr_stopped_poll) xrr_stopped_poll(xrr_now_ms());
}
static void switched(int on) { (void)on; live(wants()); }      /* the menu's row; poll() goes on either way */
const xrr_module xrr_mod_safety_net = { "safety_net", 1, NULL, poll, 1, switched, NULL };
