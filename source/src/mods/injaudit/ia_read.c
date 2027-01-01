/* ia_read.c -- ExtendRR: the injector audit, the thread that reads (see injaudit.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What keeps the music safe from it:
 *  - it has processor 1 only when nobody else wants it (SCHED_IDLE), works for a millisecond or two, then sleeps;
 *  - when a sleep takes far too long several times running, the player is busy, and it gives up. After two minutes it ends in any case;
 *  - no lock that the sound thread takes. One belongs to the kernel and cannot be avoided: whoever reads the memory map holds the map for that moment,
 *    and a thread that got no time meanwhile would hold it on. So the map is read with a normal thread's place, and only twice;
 *  - a page of the program is read from the disk FIRST and in memory after that. So no page fault of ours waits for the flash with the map held;
 *  - memory is read through a pipe (platform/peek.c): an address that is gone is an error and no crash. Nothing is written but the log.
 */
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#include "../../loader/sha1.h"
#include "../../ask/savelog.h"
#include "injaudit.h"
#include <dirent.h>
#include <signal.h>
#include <sched.h>
#ifndef SCHED_IDLE
#define SCHED_IDLE 5
#endif

#define ALL_MS 120000                            /* never longer */
#define WATCH_MS 90000                           /* so long it waits for the decks to do what it wants to see */
#define ENOUGH_MS 18000                          /* of each scene */
#define BRIEF_MS 15000
#define LATE_MS 150                              /* a sleep that took so much longer than asked */
#define LATE_MOST 5
#define MAPS 512
#define NAMES 96
#define PAGE 4096u
#define TEXT_MAX 49152

static struct piece { uint32_t from, to, off; char perms[5]; int8_t name; } g_map[MAPS];       /* name: in g_name, -1 = none */
static char g_name[NAMES][96];
static uint32_t g_base[NAMES];                   /* where each file begins in memory */
static int g_maps, g_names;
static char g_text[TEXT_MAX]; static uint8_t g_page[2][PAGE];
static struct ia_facts F;
static struct { int runs, phase, scene, brief, quick, late, need, left; const char *stop; long end, begin; uint32_t sum; int lines; } A;
#define GET(x) __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
static long D(long ms) { return ms * A.quick / 1000; }

int  ia_state(struct ia_show *o) { if (o) { o->phase = GET(A.phase); o->left_s = GET(A.left); o->need = GET(A.need); o->runs = GET(A.runs); } return GET(A.runs); }
void ia_stop(const char *why) { const char *was = NULL; __atomic_compare_exchange_n(&A.stop, &was, why, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); }
void ia_scene(int scene) { SET(A.scene, scene); }
const struct ia_facts *ia_result(void) { return &F; }

/* 1 = go on. Every pause is here, and so is every reason to end */
static int rest(int ms)
{
    const long t = xrr_now_ms();
    usleep((unsigned)ms * 1000);
    const long now = xrr_now_ms(), over = now - t - ms;
    if (over <= (A.quick < 1000 ? 20 * LATE_MS : LATE_MS)) A.late = 0; else if (++A.late >= LATE_MOST) ia_stop("the player was busy");
    if (now > A.end) ia_stop("its two minutes were over");
    const long left = (A.end - now) / 1000; SET(A.left, (int)(left > 0 ? left : 0));
    return !GET(A.stop);
}
static void line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void line(const char *fmt, ...)           /* into the log, a few at a time */
{
    char t[400]; va_list a;
    va_start(a, fmt); vsnprintf(t, sizeof t, fmt, a); va_end(a);
    xrr_log("%s", t);
    if (++A.lines % 8 == 0) rest(10);
}
static int slurp(int dir, const char *path, char *to, size_t n)
{
    const int fd = openat(dir, path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK); size_t got = 0; ssize_t k = 0;
    if (fd >= 0) { while (got < n - 1 && (k = read(fd, to + got, n - 1 - got)) > 0) got += (size_t)k; close(fd); }
    to[got] = 0;
    return got > 0 ? 0 : -1;
}
static int number_in(const char *path) { char t[32]; return slurp(AT_FDCWD, path, t, sizeof t) ? -1 : (int)ia_num(t, 10); }
static void one_line(char *t) { t[strcspn(t, "\r\n")] = 0; }

/* ---- the memory map ---- */
static int name_nr(const char *s, int len)
{
    for (int i = 0; i < g_names; i++) if ((int)strlen(g_name[i]) == len && !memcmp(g_name[i], s, (size_t)len)) return i;
    if (g_names == NAMES || len >= (int)sizeof g_name[0]) return -1;
    memcpy(g_name[g_names], s, (size_t)len); g_name[g_names][len] = 0; g_base[g_names] = 0;
    return g_names++;
}
static int map_read(void)
{
    struct { int prio; } p = { 0 }; const long tid = syscall(SYS_gettid); struct ia_map m;
    if (rest(20) == 0) return -1;
    const int moved = syscall(SYS_sched_getscheduler, tid) == SCHED_IDLE && syscall(SYS_sched_setscheduler, tid, SCHED_OTHER, &p) == 0;      /* a normal thread for this moment: see above */
    const int bad = slurp(AT_FDCWD, "/proc/self/maps", g_text, sizeof g_text);
    if (moved) syscall(SYS_sched_setscheduler, tid, SCHED_IDLE, &p);
    if (bad) return -1;
    g_maps = 0;
    for (const char *l = g_text; g_maps < MAPS && (l = ia_map_line(l, &m)); ) {
        struct piece *o = &g_map[g_maps++];
        o->from = m.from; o->to = m.to; o->off = m.off; memcpy(o->perms, m.perms, sizeof o->perms); o->name = (int8_t)(m.name ? name_nr(m.name, m.len) : -1);
        if (o->name >= 0 && !m.off && !g_base[o->name]) g_base[o->name] = m.from;
    }
    return g_maps ? 0 : -1;
}
static const struct piece *piece_at(uint32_t a) { for (int i = 0; i < g_maps; i++) if (a >= g_map[i].from && a < g_map[i].to) return &g_map[i]; return NULL; }
static const char *short_name(int k) { const char *s = strrchr(g_name[k], '/'); return s ? s + 1 : g_name[k]; }
static const char *where(uint32_t a, char *t, size_t n)
{
    const struct piece *p = piece_at(a);
    if (!p) snprintf(t, n, "%x (nothing there)", (unsigned)a);
    else if (p->name >= 0 && g_name[p->name][0] == '/') snprintf(t, n, "%s+0x%x", short_name(p->name), (unsigned)(a - g_base[p->name]));
    else snprintf(t, n, "%x (%s)", (unsigned)a, p->name >= 0 ? g_name[p->name] : "memory");
    return t;
}
static int ours(int k) { return k >= 0 && !strncmp(g_name[k], XRR_DIR "/", sizeof XRR_DIR); }

/* ---- 1. the main thread ---- */
static int call_at(uint32_t pc)                  /* its system call, kept: the code does not change */
{
    static struct { uint32_t pc; int nr; } had[16]; static int next; uint32_t w[6];
    if (pc < 0x1000 + 20 || pc & 3) return -1;
    for (int i = 0; i < 16; i++) if (had[i].pc == pc) return had[i].nr;
    const int nr = rrp_peek(pc - 20, w, sizeof w) ? -1 : ia_call_nr(w, 5);
    had[next].pc = pc; had[next].nr = nr; next = (next + 1) % 16;
    return nr;
}
static int still_needs(void)
{
    if (A.brief) return 0;
    return (F.seen[IA_IDLE].ms < D(ENOUGH_MS)) << IA_IDLE | (F.seen[IA_SONGS].ms < D(ENOUGH_MS)) << IA_SONGS | (F.seen[IA_LOADS].n < 20) << IA_LOADS;
}
static void watch(void)
{
    char path[64], t[512]; const int pid = (int)getpid(); int was = -1;
    snprintf(path, sizeof path, "/proc/self/task/%d/stat", pid); const int stat = open(path, O_RDONLY | O_CLOEXEC);
    snprintf(path, sizeof path, "/proc/self/task/%d/status", pid); const int more = open(path, O_RDONLY | O_CLOEXEC);
    const long t0 = xrr_now_ms();
    for (unsigned n = 0; stat >= 0 && rest(4 + (int)((n * 7 + n / 11) % 11)); n++) {      /* 4 to 14 ms, never in step with a loop of the player's */
        struct ia_stat s; const int scene = GET(A.scene); ssize_t k = pread(stat, t, sizeof t - 1, 0);
        const long now = xrr_now_ms();
        if (k <= 0) break;
        t[k] = 0;
        if (ia_stat_of(t, &s)) break;
        const char *v = NULL; char m[1536];
        if ((k = more >= 0 ? pread(more, m, sizeof m - 1, 0) : -1) > 0) { m[k] = 0; v = ia_value(m, "voluntary_ctxt_switches:"); }
        if (scene != was) { ia_break(&F.seen[scene]); was = scene; }
        ia_add(&F.seen[scene], now, &s, call_at(s.pc), v ? (long)ia_num(v, 10) : (long)n);       /* without that line each look is a stretch of its own */
        const int need = still_needs(); SET(A.need, need);
        if (now - t0 > D(A.brief ? BRIEF_MS : WATCH_MS) || (!A.brief && !need)) break;
    }
    if (stat >= 0) close(stat);
    if (more >= 0) close(more);
}
static void say_main(void)
{
    char w[80], wchan[40] = "";
    for (int i = 0; i < IA_SCENES; i++) {
        const struct ia_seen *s = &F.seen[i]; const int bad = ia_bad10(s);
        if (!s->n) continue;
        line("IA_MAIN scene=\"%s\" looks=%u in %ld.%ld s, waiting at a system call %u, elsewhere %u, in malloc's calls %u; bad moments %d.%d %%; worked %lu %%; woke up %ld times; longest without a wait %ld ms; processor 0 %u, 1 %u",
             ia_scene_name[i], s->n, s->ms / 1000, s->ms / 100 % 10, s->waits, s->n - s->waits, s->memory, bad < 0 ? 0 : bad / 10, bad < 0 ? 0 : bad % 10, s->ms > 0 ? s->ticks * 1000 / (unsigned long)s->ms : 0, s->wakes, s->longest, s->on[0], s->on[1]);
        for (int k = 0; k < IA_ATS && s->at[k].n; k++) line("IA_MAIN   %u times at %s (%d), %s", s->at[k].n, ia_call_name(s->at[k].nr), s->at[k].nr, where(s->at[k].pc, w, sizeof w));
    }
    snprintf(w, sizeof w, "/proc/self/task/%d/wchan", (int)getpid());
    if (!slurp(AT_FDCWD, w, wchan, sizeof wchan)) line("IA_MAIN now in the kernel's %s", wchan);
}

/* ---- 2. the start: the loader's own log on the stick ---- */
static void injector(void)
{
    static const char *const WANT[] = { "UPTIME=", "RBP_START=", "RBP_STATE_BEFORE=", "INJECTING=", "RBP_INJECT=", "RESULT=", "INJECTOR_RC=", "RBP_STATE_AFTER=", "CORE=" };
    char stick[200] = "", path[64], pid[32]; int best = 0, found = 0;
    F.held_ms = F.tries = -1;
    snprintf(pid, sizeof pid, "RBP_PID=%d\n", (int)getpid());
    for (int back = 0; back < 6 && !found && rest(20); back++) {      /* the newest one that belongs to this start. The stick is let go after each: USB STOP waits for that */
        const int root = savelog_stick(stick, sizeof stick);
        const int logs = root >= 0 ? openat(root, "ExtendRR_LOG", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC) : -1;
        if (root >= 0) close(root);
        if (logs < 0) break;
        if (!best) { DIR *d = fdopendir(dup(logs)); struct dirent *e; while (d && (e = readdir(d))) if (!strncmp(e->d_name, "attempt-", 8)) { const int k = (int)ia_num(e->d_name + 8, 10); if (k > best && k <= 100) best = k; } if (d) closedir(d); }
        else best--;
        snprintf(path, sizeof path, "attempt-%d/log.txt", best);
        found = best > 0 && !slurp(logs, path, g_text, sizeof g_text) && strstr(g_text, pid) && strstr(g_text, "\nINJECTING=");
        close(logs);
        if (best <= 1) break;
    }
    if (!found) { line("IA_START the loader's log of this start was not found on the stick"); return; }
    line("IA_START from attempt-%d", best);
    for (char *l = g_text, *e; *l; l = e + 1) {
        if (!(e = strchr(l, '\n'))) break;
        *e = 0;
        for (unsigned i = 0; i < sizeof WANT / sizeof *WANT; i++) if (!strncmp(l, WANT[i], strlen(WANT[i]))) { line("IA_START %.200s", l); break; }
        const char *v = strstr(l, "tries="); if (v) F.tries = (int)ia_num(v + 6, 10);
        if ((v = strstr(l, "held_ms="))) F.held_ms = (int)ia_num(v + 8, 10);
    }
}

/* ---- 3. and 4. the files, and every word that is not as in its file ---- */
static uint32_t word(const uint8_t *p) { uint32_t v = 0; memcpy(&v, p, 4); return v; }
static void changed(uint32_t at, uint32_t is, uint32_t was)
{
    const char *who = "", *what = ""; char to[96] = "";
    const int known = xrr_code_owner(at, &who, &what);
    F.changed++;
    if (known && A.brief) return;
    if ((is & 0x0e000000u) == 0x0a000000u && (is >> 28) == 0xe) { char w[80]; snprintf(to, sizeof to, " jumps to %s", where(at + 8 + ((is & 0xffffffu) ^ 0x800000u) * 4 - 0x2000000u, w, sizeof w)); }      /* b, bl */
    else if (piece_at(is) && is > 0x1000) { char w[80]; snprintf(to, sizeof to, " is %s", where(is, w, sizeof w)); }
    if (known) line("IA_CHANGED %08x now=%08x was=%08x by=%s \"%s\"%s", (unsigned)at, (unsigned)is, (unsigned)was, who, what, to);
    else if (++F.strange <= 40) line("IA_NOBODYS %08x now=%08x was=%08x%s", (unsigned)at, (unsigned)is, (unsigned)was, to);
}
struct load { uint32_t off, at, len, flags; };
static int loads_of(const uint8_t *p, size_t n, struct load *o, int most, uint32_t *dyn)      /* what the file has loaded, from its first page */
{
    int k = 0;
    if (n < 52 || memcmp(p, "\177ELF\1\1", 6)) return 0;
    const uint32_t at = word(p + 28), size = p[42] | p[43] << 8, many = p[44] | p[45] << 8;
    for (uint32_t i = 0; i < many && size >= 32 && at + (i + 1) * size <= n; i++) {
        const uint8_t *h = p + at + i * size;
        if (dyn && word(h) == 2) *dyn = word(h + 8);
        if (word(h) == 1 && k < most) { o[k].off = word(h + 4); o[k].at = word(h + 8); o[k].len = word(h + 16); o[k++].flags = word(h + 24); }
    }
    return k;
}
static void compare(int k)
{
    struct load ld[4]; int nl = 0; uint32_t h[5] = { 0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u }, off = 0, base = 0; char sha[41]; size_t left = 0;
    const int c0 = F.changed, u0 = F.unread, fd = open(g_name[k], O_RDONLY | O_CLOEXEC);
    if (fd < 0) { line("IA_FILE %s cannot be opened", g_name[k]); return; }
    (void)sha1_is;
    for (;;) {
        ssize_t got = 0, r;
        while (got < (ssize_t)PAGE && (r = read(fd, g_page[0] + got, PAGE - (size_t)got)) > 0) got += r;
        if (!off) { nl = loads_of(g_page[0], (size_t)got, ld, 4, NULL); if (nl) base = g_base[k] - (ld[0].at & ~(PAGE - 1)); }
        for (left = 0; left + 64 <= (size_t)got; left += 64) sha1_block(h, g_page[0] + left);
        for (int i = 0; i < nl; i++) {           /* only what is never written to: the other part belongs to the program as it runs */
            const uint32_t a = off > ld[i].off ? off : ld[i].off, z = off + (uint32_t)got < ld[i].off + ld[i].len ? off + (uint32_t)got : ld[i].off + ld[i].len;
            if (ld[i].flags & 2 || a >= z) continue;
            const uint32_t at = base + ld[i].at + (a - ld[i].off); const uint8_t *file = g_page[0] + (a - off);
            if (rrp_peek(at, g_page[1], z - a)) { F.unread++; continue; }
            if (memcmp(g_page[1], file, z - a)) for (uint32_t b = 0; b + 4 <= z - a; b += 4) if (word(g_page[1] + b) != word(file + b)) changed(at + b, word(g_page[1] + b), word(file + b));
        }
        off += (uint32_t)got;
        if (got < (ssize_t)PAGE) break;
        if (off / PAGE % 16 == 0 && !rest(10)) { close(fd); return; }
    }
    close(fd);
    {   uint8_t end[128] = { 0 }; const size_t n = off % 64, len = n < 56 ? 64 : 128;
        memcpy(end, g_page[0] + left, n); end[n] = 0x80;
        for (int i = 0; i < 8; i++) end[len - 1 - (size_t)i] = (uint8_t)((uint64_t)off * 8 >> (8 * i));
        for (size_t i = 0; i < len; i += 64) sha1_block(h, end + i);
        for (int i = 0; i < 5; i++) snprintf(sha + i * 8, 9, "%08x", (unsigned)h[i]); }
    F.files++;
    if (strstr(g_name[k], "libdl")) F.libdl = !strcmp(sha, IA_LIBDL_SHA1);
    line("IA_FILE %s at %08x size=%u sha1=%.12s changed=%d%s", g_name[k], (unsigned)g_base[k], (unsigned)off, sha, F.changed - c0, F.unread > u0 ? ", not all of it could be read" : "");
}
static void files(void)
{
    char done[NAMES] = { 0 }; uint32_t mark;
    F.libdl = -1;
    const char *mem = slurp(AT_FDCWD, "/proc/meminfo", g_text, 2048) ? NULL : ia_value(g_text, "MemFree:"), *cache = mem ? ia_value(g_text, "Cached:") : NULL;
    if (mem && cache && ia_num(mem, 10) + ia_num(cache, 10) < 32 * 1024) { ia_stop("too little free memory"); return; }
    for (int i = 0; i < g_maps && !GET(A.stop); i++) {
        const int k = g_map[i].name;
        if (k < 0 || done[k] || g_map[i].perms[2] != 'x' || g_name[k][0] != '/' || ours(k)) continue;
        done[k] = 1;
        if (rrp_peek(g_base[k], &mark, 4) || mark != 0x464c457fu) continue;      /* no program and no library. The player's memory may all be run, so 'x' alone says little */
        if (strncmp(g_name[k], "/dev/", 5) && !strstr(g_name[k], " (deleted)")) { compare(k); continue; }
        /* Code out of /dev/shm that is not ours: somebody else is in here */
        if (!strncmp(g_name[k], "/dev/shm/", 9)) F.strange++;
        line(strncmp(g_name[k], "/dev/shm/", 9) ? "IA_FILE %s not looked at" : "IA_NOBODYS code from %s", g_name[k]);
    }
}
/* the program's own table of library calls, and its data: does anything there lead to us, or to nowhere? */
static void tables(void)
{
    char exe[96] = ""; const ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1); struct load ld[4]; uint32_t dyn = 0, w[2], rel = 0, size = 0; int k = -1, us = 0, off = 0, libs = 0, not_yet = 0, words = 0; char t[80], first[80] = "";
    if (n > 0) exe[n] = 0;
    for (int i = 0; i < g_names; i++) if (!strcmp(g_name[i], exe)) k = i;
    if (k < 0 || rrp_peek(g_base[k], g_page[0], PAGE)) return;
    const int nl = loads_of(g_page[0], PAGE, ld, 4, &dyn); const uint32_t base = nl ? g_base[k] - (ld[0].at & ~(PAGE - 1)) : 0;
    for (uint32_t a = base + dyn; dyn && a < base + dyn + 1024 && !rrp_peek(a, w, 8) && w[0]; a += 8) { if (w[0] == 23) rel = w[1]; if (w[0] == 2) size = w[1]; }
    for (uint32_t i = 0; rel && i < size && i < 16384; i += 8) {
        uint32_t v; const struct piece *p;
        if (i % 1024 == 0 && !rest(5)) return;
        if (rrp_peek(rel + i, w, 8) || (w[1] & 0xff) != 22 || rrp_peek(w[0], &v, 4)) continue;          /* R_ARM_JUMP_SLOT */
        p = piece_at(v & ~1u);
        if (p && p->name == k) not_yet++; else if (p && ours(p->name)) us++; else if (p && p->name >= 0 && p->perms[2] == 'x') libs++;
        else { off++; line("IA_NOBODYS %08x a library call that goes to %s", (unsigned)w[0], where(v, t, sizeof t)); }
    }
    for (int i = 0; i < nl; i++) for (uint32_t b = 0; ld[i].flags & 2 && b < ld[i].len; b += PAGE) {
        const uint32_t m = ld[i].len - b < PAGE ? ld[i].len - b : PAGE;
        if (b / PAGE % 16 == 15 && !rest(10)) return;
        if (rrp_peek(base + ld[i].at + b, g_page[1], m)) continue;
        for (uint32_t q = 0; q + 4 <= m; q += 4) { const struct piece *p; const uint32_t v = word(g_page[1] + q); if (v > 0x1000 && (p = piece_at(v)) && ours(p->name)) { if (!words++) snprintf(first, sizeof first, ", the first at %08x", (unsigned)(base + ld[i].at + b + q)); } }
    }
    F.strange += off;
    line("IA_TABLES library calls: %d go into libraries, %d were not used yet, %d go to us, %d elsewhere; in its data %d words point to us%s", libs, not_yet, us, off, words, first);
}

/* ---- 3. the machine, in short ---- */
static int count_dir(const char *path) { int n = 0; DIR *d = opendir(path); struct dirent *e; while (d && (e = readdir(d))) n += e->d_name[0] != '.'; if (d) closedir(d); return n; }
static void machine(void)
{
    char t[200], *v; uint32_t kb[4] = { 0 }; int n[4] = { 0 }, heap = -1, stack = -1; uint32_t sum = 2166136261u;
    if (!slurp(AT_FDCWD, "/proc/version", t, sizeof t)) { one_line(t); if ((v = strstr(t, " ("))) *v = 0; line("IA_SYSTEM %s, program start %d, addresses by chance %d", t, number_in("/proc/sys/vm/mmap_min_addr"), number_in("/proc/sys/kernel/randomize_va_space")); }
    if (!slurp(AT_FDCWD, "/tmp/smdj.rev", t, sizeof t)) { one_line(t); line("IA_SYSTEM release %.60s", t); }
    for (int i = 0; i < g_maps; i++) {
        const struct piece *p = &g_map[i]; const int is = p->name >= 0 && g_name[p->name][0] == '/' ? p->perms[2] == 'x' ? 0 : 1 : p->perms[2] == 'x' ? 2 : 3;
        n[is]++; kb[is] += (p->to - p->from) / 1024;
        if (p->name >= 0 && !strcmp(g_name[p->name], "[heap]")) heap = i;
        if (p->name >= 0 && !strcmp(g_name[p->name], "[stack]")) stack = i;
        if (p->name >= 0 && g_name[p->name][0] == '/' && !p->off && !ours(p->name)) { for (const char *c = g_name[p->name]; *c; c++) sum = (sum ^ (uint8_t)*c) * 16777619u; for (int b = 0; b < 32; b += 8) sum = (sum ^ (p->from >> b & 0xff)) * 16777619u; }
    }
    line("IA_MAP %d pieces: code of files %d (%u KB), their data %d (%u KB), code in memory %d (%u KB), memory %d (%u KB)", g_maps, n[0], (unsigned)kb[0], n[1], (unsigned)kb[1], n[2], (unsigned)kb[2], n[3], (unsigned)kb[3]);
    line("IA_PLACES files=%08x heap=%08x stack=%08x (the same after every power-on = nothing moves)", (unsigned)sum, heap < 0 ? 0 : (unsigned)g_map[heap].from, stack < 0 ? 0 : (unsigned)g_map[stack].to);
    if (!slurp(AT_FDCWD, "/proc/meminfo", g_text, 2048)) {
        const char *a = ia_value(g_text, "MemTotal:"), *b = ia_value(g_text, "MemFree:"), *c = ia_value(g_text, "Cached:"); long shm = -1;
#ifdef __arm__
        struct { uint32_t type, bsize; uint64_t blocks, bfree, bavail, files, ffree; uint32_t rest[8]; } __attribute__((packed, aligned(4))) f; memset(&f, 0, sizeof f);
        if (!syscall(266, "/dev/shm", (long)84, &f)) shm = (long)(f.bavail * f.bsize / 1024);
#endif
        line("IA_MEMORY total=%lu free=%lu cached=%lu KB, /dev/shm free %ld KB, open files %d", a ? ia_num(a, 10) : 0, b ? ia_num(b, 10) : 0, c ? ia_num(c, 10) : 0, shm, count_dir("/proc/self/fd"));
    }
}
static void threads(void)
{
    char path[64], t[400] = "", one[64]; int n = 0, k = 0; DIR *d = opendir("/proc/self/task"); struct dirent *e; struct ia_stat s;
    while (d && (e = readdir(d)) && !GET(A.stop)) {
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof path, "/proc/self/task/%.12s/stat", e->d_name);
        if (slurp(AT_FDCWD, path, g_text, 1024) || ia_stat_of(g_text, &s)) continue;
        snprintf(one, sizeof one, "%s%s %s%d%s cpu%d", k ? ", " : "", s.name, s.policy == 1 || s.policy == 2 ? "real-time " : s.policy == SCHED_IDLE ? "idle " : "", s.policy == 1 || s.policy == 2 ? s.rt : s.prio, s.state == 'R' ? " runs" : "", s.cpu);
        if (n++ < 160) snprintf(t + strlen(t), sizeof t - strlen(t), "%s", one);
        if (++k == 6) { if (!A.brief) line("IA_THREADS %s", t); t[0] = 0; k = 0; }
    }
    if (d) closedir(d);
    if (k && !A.brief) line("IA_THREADS %s", t);
    line("IA_THREADS %d in all", n);
}

/* ---- 5. what an injector needs ---- */
static void needs(void)
{
    static const struct { int sig; const char *is; } SIG[] = { { SIGSEGV, "SEGV" }, { SIGBUS, "BUS" }, { SIGILL, "ILL" }, { SIGFPE, "FPE" }, { SIGABRT, "ABRT" }, { SIGTRAP, "TRAP" }, { SIGSTOP, "STOP" }, { SIGCHLD, "CHLD" }, { SIGWINCH, "WINCH" }, { SIGURG, "URG" } };
    char t[300] = "", path[64], w[80]; struct ia_stat s; uint32_t low = 0xffffffffu, under = 0, top = 0, bottom = 0, code = 0, dl = 0; unsigned long most = 0;
    if (!slurp(AT_FDCWD, "/proc/self/status", g_text, 2048)) {
        const char *v = ia_value(g_text, "TracerPid:"); F.tracer = v ? (int)ia_num(v, 10) : 0;
        static const char *const M[] = { "SigBlk:", "SigIgn:", "SigCgt:" };
        for (int i = 0; i < 3; i++) if ((v = ia_value(g_text, M[i]))) snprintf(t + strlen(t), sizeof t - strlen(t), " %s%.16s", M[i], v + 1);
        line("IA_NEEDS traced by %d; signals%s", F.tracer, t); t[0] = 0;
    }
    for (unsigned i = 0; i < sizeof SIG / sizeof *SIG; i++) {
        struct sigaction a; if (sigaction(SIG[i].sig, NULL, &a)) continue;
        snprintf(t + strlen(t), sizeof t - strlen(t), "%s%s %s", i ? ", " : "", SIG[i].is, a.sa_handler == SIG_DFL ? "-" : a.sa_handler == SIG_IGN ? "ignored" : where((uint32_t)(uintptr_t)a.sa_handler, w, sizeof w));
    }
    line("IA_NEEDS handlers: %s", t);
    snprintf(path, sizeof path, "/proc/self/task/%d/stat", (int)getpid());
    if (slurp(AT_FDCWD, path, g_text, 1024) || ia_stat_of(g_text, &s)) s.sp = 0;
    if (!slurp(AT_FDCWD, "/proc/self/limits", g_text, 4096)) { const char *v = ia_value(g_text, "Max stack size"); most = v ? ia_num(v, 10) : 0; v = ia_value(g_text, "Max open files"); snprintf(t, sizeof t, "%lu", v ? ia_num(v, 10) : 0); }
    for (int i = 0; i < g_maps; i++) {
        if (g_map[i].from < low) low = g_map[i].from;
        if (s.sp >= g_map[i].from && s.sp < g_map[i].to) { top = g_map[i].to; bottom = g_map[i].from; } else if (g_map[i].to <= s.sp && g_map[i].to > under) under = g_map[i].to;
        if (g_map[i].name >= 0 && strstr(g_name[g_map[i].name], "/libdl") && !g_map[i].off) dl = g_base[g_map[i].name];
    }
    F.zero = low >= 0x1000 && low != 0xffffffffu;
    if (top) { if (most && top - most > under && top - most < bottom) under = (uint32_t)(top - most); F.room = s.sp - (under > s.sp ? s.sp : under); }
    line("IA_NEEDS stack sp=%08x, mapped below it %u KB, room %u KB (limit %lu KB); lowest address in use %08x; open files at most %s", (unsigned)s.sp, top ? (unsigned)(s.sp - bottom) / 1024 : 0, (unsigned)F.room / 1024, most / 1024, (unsigned)low, t);
    if (dl && !rrp_peek(dl + IA_DLOPEN, &code, 4)) line("IA_NEEDS dlopen would be called at %08x, first word %08x", (unsigned)(dl + IA_DLOPEN), (unsigned)code);
}

/* ---- all of it ---- */
static void result(void)
{
    static const char *const WORD[] = { "feasible", "feasible, with limits", "not feasible", "no answer" };
    char head[48], why[200], start[60] = ""; const int v = ia_verdict(&F, head, sizeof head, why, sizeof why);
    if (F.held_ms >= 0) snprintf(start, sizeof start, "; the start held the player %d ms, tries %d", F.held_ms, F.tries);
    xrr_log("INJECT_AUDIT RESULT %s: %s. Files %d, changed places %d, nobody's %d%s%s. It only looked: a second injection was not tried%s", WORD[v], why, F.files, F.changed, F.strange, F.unread ? ", some pages unread" : "", start, v == IA_YES || v == IA_LIMITS ? " and is not proven" : "");
}
static void *run(void *arg)
{
    (void)arg;
    xrr_thread_tag("audit", "xrr-audit"); xrr_thread_io_low(); xrr_thread_background("INJECT_AUDIT");
    line("INJECT_AUDIT begins, %s, build %s, %ld s after power-on. It only reads", A.brief ? "short, automatic" : "from the Tests page", XRR_BUILD, A.begin / 1000);
    watch(); SET(A.phase, 1);
    if (!GET(A.stop) && !map_read()) {
        void (*const STEP[])(void) = { say_main, injector, machine, threads, needs, files, tables };
        for (unsigned i = 0; i < sizeof STEP / sizeof *STEP && !GET(A.stop); i++) { STEP[i](); rest(20); }
    }
    F.why = GET(A.stop);
    result();
    SET(A.runs, 0);
    return NULL;
}
int ia_start(int brief, int quick)
{
    pthread_t th; pthread_attr_t at; int off = 0;
    if (!__atomic_compare_exchange_n(&A.runs, &off, 1, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) return -1;
    memset(&F, 0, sizeof F); F.held_ms = F.tries = -1; F.libdl = -1; g_names = g_maps = 0;
    A.brief = brief; A.quick = quick; A.late = A.lines = 0; A.begin = xrr_now_ms(); A.end = A.begin + (quick < 1000 ? 2 * ALL_MS : ALL_MS);
    SET(A.phase, 0); SET(A.stop, NULL); SET(A.need, brief ? 0 : 7); SET(A.left, (int)((A.end - A.begin) / 1000));
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 128 * 1024);
    const int rc = pthread_create(&th, &at, run, NULL);
    pthread_attr_destroy(&at);
    if (rc) SET(A.runs, 0);
    return rc ? -1 : 0;
}
