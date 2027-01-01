/* pf_where.c -- ExtendRR: the performance profile, WHERE in the program the busy threads are (see pf.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Nothing is attached to a thread and none is stopped. The system notes a thread's place in its program each time it comes into the
 * kernel. /proc/self/task/N/stat shows that place, and this reads it a few hundred times a second while the thread runs.
 *
 * NOT TIME SPENT. The place stands until the thread comes into the kernel again. One that calls the kernel often is therefore seen at
 * its calls, and the first instruction with decimals after a wake-up is such a way in too: 0x36920 and 0x2dc6c stood out in test14 for
 * that alone and cost next to nothing. Good for: which calls it makes, and which part of the program it is in at all. Never add the places
 * up to a share of the time; that takes a count in the emulator or a clock around the function. Each first line says so too (`is=`).
 *
 * A thread can only be seen at work from the OTHER core, for on its own this one would have to wait until it rests. So this thread looks
 * from core 0 at those on core 1, then the other way round, always with idle time only, and goes back to where it was.
 *
 *   WHERE   one thread on one screen: how often it was looked at, how often it ran, and the places, most often first: "0x34d100:12"
 *           is 12 times somewhere in the 64 bytes from there. Names are given to them on a computer, from the program itself.
 * A place in a library: LIB (pf_mem.c) says where each one lies.
 */
#include "../../core/xrr.h"
#include "pf.h"

#define PLACES 512                               /* different places for each thread; more: counted as "others" */
#define EACH   4                                 /* so many threads on each core */
static struct { uint32_t at, n; } g_place[EACH][PLACES];

/* "123 (a name) R 1 ...": the state, and field 30, the place */
static int look(int tid, uint32_t *at)
{
    char path[48], b[512]; uint32_t v = 0;
    snprintf(path, sizeof path, "/proc/self/task/%d/stat", tid);
    if (pf_read(path, b, sizeof b) <= 0) return 0;
    const char *p = strrchr(b, ')');
    if (!p || p[1] != ' ' || !p[2]) return 0;
    const char state = p[2];
    int f = 2;
    for (; *p && f < 30; p++) if (*p == ' ') f++;
    for (; *p >= '0' && *p <= '9'; p++) v = v * 10 + (uint32_t)(*p - '0');
    *at = v;
    return state;
}
static int put(int k, uint32_t at)
{
    at &= ~63u;
    for (uint32_t i = (at >> 6) * 2654435761u % PLACES, n = 0; n < 16; n++, i = (i + 1) % PLACES) {
        if (!g_place[k][i].n) g_place[k][i].at = at;
        if (g_place[k][i].at == at) { g_place[k][i].n++; return 1; }
    }
    return 0;
}
static void say(int k, const struct pf_task *t, const char *screen, unsigned looks, unsigned ran, unsigned others)
{
    char b[256]; size_t at = 0; int part = 1, most = 72;
    b[0] = 0;
    while (most) {
        int top = -1;
        for (int i = 0; i < PLACES; i++) if (g_place[k][i].n && (top < 0 || g_place[k][i].n > g_place[k][top].n)) top = i;
        if (top >= 0) { at += (size_t)snprintf(b + at, sizeof b - at, "%s0x%x:%u", at ? " " : "", (unsigned)g_place[k][top].at, (unsigned)g_place[k][top].n); g_place[k][top].n = 0; most--; }
        if ((top < 0 || !most || at > sizeof b - 32) && (at || part == 1)) {
            pf_say("PROFILE_WHERE screen=\"%s\" name=\"%s\" core=%d looks=%u ran=%u others=%u part=%d at=\"%s\"%s", screen, t->name, (int)t->core, looks, ran, others, part, b,
                   part == 1 ? " is=\"last way into the kernel, not time spent\"" : "");
            part++;
            at = 0; b[0] = 0;
        }
        if (top < 0) break;
    }
}
/* busy: the busiest first. Not 0 = give up */
int pf_where(const char *screen, const struct pf_task *busy, int n, int ms)
{
    const unsigned long mine = xrr_thread_affinity(); const long own = (long)syscall(SYS_gettid); int stop = 0;
    for (int core = 1; core >= 0 && !stop; core--) {
        const struct pf_task *who[EACH]; unsigned looks[EACH] = { 0 }, ran[EACH] = { 0 }, others[EACH] = { 0 }; int k = 0;
        for (int i = 0; i < n && k < EACH; i++) if (busy[i].core == core && busy[i].tid != own) who[k++] = &busy[i];
        if (!k) continue;
        memset(g_place, 0, sizeof g_place);
        xrr_thread_set_affinity(core ? 1 : 2);
        for (long from = xrr_now_ms(); !stop && xrr_now_ms() - from < ms / 2; ) {
            for (int i = 0; i < k; i++) {
                uint32_t at = 0; int state = look(who[i]->tid, &at);
                if (!state) continue;
                looks[i]++;
                if (state != 'R') continue;
                ran[i]++;
                if (at && !put(i, at)) others[i]++;
            }
            usleep(1700);                        /* no part of a block of sound (1451 us) and none of the clock's 1000 */
            stop = pf_go_on();
        }
        for (int i = 0; i < k && !stop; i++) say(i, who[i], screen, looks[i], ran[i], others[i]);
    }
    if (mine) xrr_thread_set_affinity(mine);
    return stop;
}
