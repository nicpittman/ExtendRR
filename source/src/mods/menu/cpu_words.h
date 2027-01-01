/* cpu_words.h -- ExtendRR: how busy the player is, as Info says it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The kernel counts the time of all threads of the player together, so with two processors a second has two seconds in it, and
 * "99 %" of one was half of what there is. Info says the part of all of them: 100 % = nothing left.
 */
#ifndef XRR_CPU_WORDS_H
#define XRR_CPU_WORDS_H
#include <stdio.h>

/* so many ticks (hz a second) in ms, of cores processors -> 0 .. 100 */
static inline int cpu_part(unsigned long ticks, long hz, long ms, long cores)
{
    if (hz <= 0) hz = 100;
    if (cores < 1) cores = 1;
    if (ms < 1) return 0;
    double p = (double)ticks * 100000. / (double)hz / (double)ms / (double)cores;
    return p > 100. ? 100 : (int)(p + .5);
}
static inline const char *cpu_count(long cores, char t[8])
{
    static const char *const W[] = { "one", "two", "three", "four" };
    if (cores >= 1 && cores <= 4) return W[cores - 1];
    snprintf(t, 8, "%d", (int)(cores < 1 ? 1 : cores > 999 ? 999 : cores)); return t;
}
/* the short line of the small menus, and what the full screen has beside "Player CPU" */
static inline void cpu_short(char *o, size_t n, int part, long cores) { snprintf(o, n, "Player CPU %d%% of %ld processor%s", part, cores < 1 ? 1 : cores, cores > 1 ? "s" : ""); }
static inline void cpu_long(char *o, size_t n, int part, long cores) { char t[8]; snprintf(o, n, "%d%% of the player's %s processor%s", part, cpu_count(cores, t), cores > 1 ? "s" : ""); }
#endif
