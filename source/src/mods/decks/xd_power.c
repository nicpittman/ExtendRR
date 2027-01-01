/* xd_power.c -- ExtendRR, extra decks: what the processor has left, and what an extra deck costs.
 * See decks.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * "Idle" alone would be the wrong question. CDJ View and VJ View draw as many pictures as they can in the left over time of
 * cpu1 (SCHED_IDLE): a core can stand at 0 % idle and still have half of itself for whoever has to be in time. So their share
 * is counted too: /proc/self/task/N/stat of the threads that said so (xrr_thread_background). What they lose is pictures.
 * Only half of it: the views are to go on. CDJ View does so with all of its pictures while there is room, and with half of them while
 * the core is short (xrr_xd_short; cdjview.c, frame_ms); VJ View too, and it goes further down by itself (visual_pace.h).
 *
 * The workers of the extra decks are all sent to cpu1. A thread begins on the core of the one that started it, and that was
 * cpu0 for ours. Measured on the player with two songs: cpu0 has 15 % left, its screen task alone takes 65 %; cpu1 has 54 %, with
 * the audio thread on it, which goes before everything of ours. Each worker reads its own processor clock and says what it
 * used, so the cost of each stage is in the log.
 */
#include "xd_int.h"

static volatile uint32_t g_us[XD_COSTS];
static struct xd_power g_p; static pthread_mutex_t g_m = PTHREAD_MUTEX_INITIALIZER;

void xd_power_mine(int which, struct xd_self *me)
{
    struct { int32_t sec, nsec; } t = { 0, 0 };
    syscall(263, 3 /* CLOCK_THREAD_CPUTIME_ID */, &t);
    uint32_t us = (uint32_t)t.sec * 1000000u + (uint32_t)(t.nsec / 1000);
    __atomic_fetch_add(&g_us[which], us - me->us, __ATOMIC_RELAXED); me->us = us;
    if (!me->there) { me->there = 1; xrr_thread_set_affinity(1ul << XD_CORE); }
}
void xd_power_audio(uint32_t us) { __atomic_fetch_add(&g_us[XD_C_AUDIO], us, __ATOMIC_RELAXED); }

static int slurp(const char *path, char *b, int cap)
{
    int fd = open(path, O_RDONLY), n = fd >= 0 ? (int)read(fd, b, (size_t)cap - 1) : 0;
    if (fd >= 0) close(fd);
    b[n > 0 ? n : 0] = 0;
    return n > 0;
}
static uint64_t number(const char **p) { uint64_t v = 0; while (**p == ' ') ++*p; while (**p >= '0' && **p <= '9') v = v * 10 + (unsigned)(*(*p)++ - '0'); return v; }
static uint32_t ticks_of(long tid)               /* user and system time of one of our threads */
{
    char b[512], path[64]; const char *p;
    snprintf(path, sizeof path, "/proc/self/task/%ld/stat", tid);
    if (!slurp(path, b, sizeof b) || !(p = strrchr(b, ')'))) return 0;
    for (int f = 2; *p && f < 14; p++) if (*p == ' ') f++;
    uint64_t u = number(&p);
    return (uint32_t)(u + number(&p));
}
#define BACKS 16                                 /* core/xrr_cpu.c NBACK */
struct seen { uint64_t tot[2], idle[2]; long tid[BACKS]; uint32_t back[BACKS], us[XD_COSTS]; };
static uint32_t back_since(const struct seen *s, const struct seen *was)        /* each thread for itself: one that has ended takes nothing from the others, one that is new counts from the next look on */
{
    uint32_t n = 0;
    for (int i = 0; i < BACKS; i++) if (s->tid[i] && s->tid[i] == was->tid[i] && s->back[i] > was->back[i]) n += s->back[i] - was->back[i];
    return n;
}
static void look(struct seen *o)
{
    char b[1024];
    memset(o, 0, sizeof *o);
    slurp("/proc/stat", b, sizeof b);
    for (int c = 0; c < 2; c++) {
        const char *p = strstr(b, c ? "\ncpu1 " : "\ncpu0 ");
        if (!p) continue;
        p += 6;
        for (int i = 0; i < 8; i++) { uint64_t v = number(&p); o->tot[c] += v; if (i == 3 || i == 4) o->idle[c] += v; }       /* idle, iowait */
    }
    for (int i = 0; i < BACKS && (o->tid[i] = xrr_thread_background_nth(i)); i++) o->back[i] = ticks_of(o->tid[i]);
    for (int i = 0; i < XD_COSTS; i++) o->us[i] = g_us[i];
}

/* Is the core short for the views? Of 1000, what is not used by those who have to be in time: idle, and all of the left over time that was
 * used. So the answer does not hang on how much the views draw, and halving cannot take back its own reason. Short at once under SHORT_AT
 * (Deck 3 is stopped far below that, dc_guard.h); enough again after SHORT_OK seconds in a row over SHORT_OFF */
#define SHORT_AT  150
#define SHORT_OFF 250
#define SHORT_OK  3
static int xd_power_short(int was, int rest, int *calm)
{
    if (rest < SHORT_AT) { *calm = 0; return 1; }
    *calm = rest >= SHORT_OFF ? *calm + 1 : 0;
    return was && *calm < SHORT_OK;
}
static volatile int g_short = 1; static volatile long g_short_at;         /* and when that was measured; nothing known, or not for a while = short */
int xrr_xd_short(void) { return g_short || xrr_now_ms() - g_short_at > 3000; }

void xd_power_tick(long now)
{
    static int calm;
    static struct seen was; static long at;
    struct seen s; struct xd_power p;
    if (at && now - at < 1000) return;
    int first = !at || now - at > 5000; long ms = now - at;      /* nobody asked for a while: this second starts it again */
    look(&s);
    if (first) { was = s; at = now; g_short = 1; calm = 0; pthread_mutex_lock(&g_m); g_p.seconds = 0; pthread_mutex_unlock(&g_m); return; }
    pthread_mutex_lock(&g_m); p = g_p; pthread_mutex_unlock(&g_m);
    p.costs = 0;
    for (int i = 0; i < XD_COSTS; i++) { p.cost[i] = (int)((s.us[i] - was.us[i]) / (uint32_t)ms); p.costs += p.cost[i]; }
    for (int c = 0; c < 2; c++) {
        uint64_t n = s.tot[c] - was.tot[c];
        p.idle[c] = n && s.idle[c] >= was.idle[c] ? (int)((s.idle[c] - was.idle[c]) * 1000 / n) : 0;
        if (c == XD_CORE) p.back = n ? (int)((uint64_t)back_since(&s, &was) * 1000 / n) : 0;     /* xrr_thread_background sends them there too */
    }
    p.left = p.idle[XD_CORE] + p.back / 2 + p.costs;
    if (p.left > 1000) p.left = 1000;
    p.seconds++;
    int is = xd_power_short(g_short, p.idle[XD_CORE] + p.back, &calm);
    if (is != g_short) xrr_log("DECKS cpu1 has %d of 1000 left for the views: CDJ View draws %s of its pictures", p.idle[XD_CORE] + p.back, is ? "half" : "all");
    g_short = is; g_short_at = now;
    pthread_mutex_lock(&g_m); g_p = p; pthread_mutex_unlock(&g_m);
    was = s; at = now;
}
void xd_power(struct xd_power *o) { pthread_mutex_lock(&g_m); *o = g_p; pthread_mutex_unlock(&g_m); }
