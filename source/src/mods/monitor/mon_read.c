/* mon_read.c -- ExtendRR: the numbers of the Performance page out of /proc (see mon.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * WHAT IT COSTS. Once a second, only while the page is open or the line is on:
 *   3 small files      /proc/stat, /proc/meminfo, /proc/self/stat (how many threads there are)
 *   1 a thread         the sound's and each of ours: 8 to 14 with everything on
 * The list of all threads (about 90 files) is only read at the start, when their number has changed, and once a minute.
 * With the page open also, every 10 s, how much memory is ours for sure (lookinside/li_size.h).
 * No lock, no memory, no log; nothing of the sound thread is touched. Only while the page is open, or while the sound is tight and
 * the line has to say why, the clocks round our effects run (core/xrr_span.h: two readings of the clock for each effect and block).
 * That the sound broke off is counted by prof.c's two watch-only places, which check the player's code first.
 */
#include <dirent.h>
#include "../../core/xrr.h"
#include "../lookinside/li_size.h"
#include "../../platform/meminfo.h"
#include "../lookinside/li.h"
#include "../../ask/prof.h"
#include "mon.h"
#include "../keep/keep.h"

#ifndef MON_PROC
#define MON_PROC "/proc"
#endif
#ifndef MON_HEAT
#define MON_HEAT "/sys/class/thermal/thermal_zone0/temp"
#endif
#define SOUND "JuceALSA"
#define AGAIN_MS 60000
#define OWN_MS   10000                           /* our own memory, and only for the page */
static struct { int n, threads; long at, sound; long tid[MON_OURS]; uint32_t reads; int fine, asked, counted; int own_kb; long own_at; } M;

long mon_us(void) { struct { int32_t s, ns; } t = { 0, 0 }; syscall(263, 3 /* CLOCK_THREAD_CPUTIME_ID */, &t); return (long)(t.s % 1000) * 1000000L + t.ns / 1000; }
static int slurp(const char *path, char *b, size_t n)      /* -> letters, 0 = not there */
{
    int fd = open(path, O_RDONLY | O_CLOEXEC); ssize_t k = fd < 0 ? 0 : read(fd, b, n - 1);
    if (fd >= 0) close(fd);
    b[k > 0 ? k : 0] = 0; M.reads++;
    return k > 0 ? (int)k : 0;
}
/* "tid (name) S ...": the name may have anything in it, so the numbers are counted from its last bracket */
static int one(long tid, struct mon_thread *o, int *threads)
{
    char p[64], b[600]; unsigned long f[42] = { 0 };
    if (tid) snprintf(p, sizeof p, MON_PROC "/self/task/%ld/stat", tid); else snprintf(p, sizeof p, MON_PROC "/self/stat");
    if (!slurp(p, b, sizeof b)) return 0;
    const char *a = strchr(b, '('), *z = strrchr(b, ')');
    if (!a || !z || z < a) return 0;
    size_t k = (size_t)(z - a - 1); if (k > sizeof o->name - 1) k = sizeof o->name - 1;
    memcpy(o->name, a + 1, k); o->name[k] = 0;
    z++;
    for (int i = 3; i < 42 && *z; i++) { while (*z == ' ') z++; while (*z >= '0' && *z <= '9') f[i] = f[i] * 10 + (unsigned)(*z++ - '0'); while (*z && *z != ' ') z++; }
    o->tid = tid; o->t = f[14] + f[15]; o->core = f[39] == 1; o->spare = f[41] == 5 /* SCHED_IDLE */;
    if (threads) *threads = (int)f[20];
    return 1;
}
static void find(long now, int threads)
{
    DIR *d = opendir(MON_PROC "/self/task"); struct mon_thread t; long self = (long)syscall(SYS_gettid);
    M.n = 0; M.sound = 0; M.at = now; M.threads = threads; M.reads++;
    for (struct dirent *e; d && (e = readdir(d));) {
        long tid = 0;
        for (const char *p = e->d_name; *p >= '0' && *p <= '9'; p++) tid = tid * 10 + (*p - '0');
        if (!tid || !one(tid, &t, NULL)) continue;
        if (!strncmp(t.name, SOUND, sizeof SOUND - 1)) M.sound = tid;
        else if ((tid == self || !strncmp(t.name, "xrr", 3)) && M.n < MON_OURS) M.tid[M.n++] = tid;
    }
    if (d) closedir(d);
}
static void clocks(int on) { if (on != M.fine) { xrr_span_use(on); M.fine = on; } }
XRR_MAY_LACK(xrr_keep_percent);      /* ../keep/keep.h */
XRR_MAY_LACK(xrr_keep_mb);
XRR_MAY_LACK(xrr_keep_bare);
/* The processor's own sensor, in degrees C; -1 = the player does not say. It changes slowly: read every ten seconds. Any thread */
int mon_heat(void)
{
    static int heat = -1; static long at; char b[24]; const long now = xrr_now_ms();
    if (at && now - at < 10000) return heat;
    const long h = slurp(MON_HEAT, b, sizeof b) ? strtol(b, NULL, 10) : 0, c = h > 1000 ? h / 1000 : h;      /* some say thousandths */
    at = now ? now : 1; heat = c < 1 || c > 150 ? -1 : (int)c;
    return heat;
}
void mon_read(struct mon_raw *o, int fine)
{
    static const int SPAN[MS_N] = { [MS_COLOR] = SP_CFX, [MS_BEAT] = SP_BFX, [MS_MASTER] = SP_MASTER };
    char b[1600]; long t0 = mon_us(); struct mon_thread t; int threads = 0, gone = 0;
    memset(o, 0, sizeof *o); M.reads = 0;
    o->ms = xrr_now_ms(); o->left_mb = -1; o->heat = -1;
    clocks(fine);
    if (!M.asked) { M.asked = 1; M.counted = xrr_prof_start() == 0; }
    b[0] = '\n';                                 /* li_cpu looks for the start of a line */
    if (slurp(MON_PROC "/stat", b + 1, sizeof b - 1)) for (int c = 0; c < 2; c++) { struct li_cpu k; if (li_cpu(b, c, &k)) { o->all[c] = k.all; o->busy[c] = k.busy; } }
    o->heat = mon_heat();
    if (slurp(MON_PROC "/meminfo", b, sizeof b)) { o->all_mb = (int)(rrp_meminfo_kb(b, "MemTotal:") / 1024); if (o->all_mb) o->left_mb = (int)rrp_mem_left_mb(b, NULL); }
    one(0, &t, &threads);
    if (!M.at || threads != M.threads || o->ms - M.at >= AGAIN_MS || o->ms < M.at) find(o->ms, threads);
    if (M.sound) { if (one(M.sound, &t, NULL)) { o->sound = 1; o->sound_t = t.t; } else gone = 1; }
    for (int i = 0; i < M.n; i++) if (one(M.tid[i], &o->th[o->n], NULL)) o->n++; else gone = 1;
    if (gone) M.at = 0;
    if (fine && li_own && (!M.own_at || o->ms - M.own_at >= OWN_MS || o->ms < M.own_at)) { struct li_own m; M.own_kb = li_own(&m); M.own_at = o->ms ? o->ms : 1; }
    o->own_kb = M.own_kb; o->fine = M.fine;
    for (int d = 0; d < 2; d++) o->rescue[d] = xrr_keep_percent ? xrr_keep_percent(d) : 0;
    o->rescue_mb = xrr_keep_mb ? xrr_keep_mb() : 0;
    for (int d = 0; d < 2; d++) o->bare[d] = xrr_keep_bare && xrr_keep_bare(d);
    for (int i = 0; i < MS_N; i++) o->fx_us[i] = __atomic_load_n(&xrr_span_sum[SPAN[i]].us, __ATOMIC_RELAXED);
    o->counted = M.counted; if (M.counted) o->drops = xrr_prof_drops();
    o->reads = M.reads; t0 = mon_us() - t0; o->cost_us = (uint32_t)(t0 < 0 ? 0 : t0);
}
void mon_read_end(void) { clocks(0); M.at = 0; }
