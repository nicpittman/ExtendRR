/* li_live.c -- ExtendRR: Look inside, the numbers of the processor and the memory out of /proc (see li.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * And a date in words. Only reads what it is given. By hand: the player's C library has no strtoul that this build could call.
 */
#include <stdio.h>
#include <string.h>
#include "li.h"

static const char *number(const char *p, unsigned long *v)
{
    *v = 0;
    while (*p == ' ' || *p == '\t') p++;
    if (*p < '0' || *p > '9') return NULL;
    while (*p >= '0' && *p <= '9') *v = *v * 10 + (unsigned)(*p++ - '0');
    return p;
}
/* "cpu1 user nice system idle iowait irq softirq steal": idle and waiting for a disk are not busy */
int li_cpu(const char *stat, int core, struct li_cpu *o)
{
    char name[8] = "\ncpu0 ";
    unsigned long v, idle = 0;
    if (core < 0 || core > 9) return 0;
    name[4] = (char)('0' + core);
    const char *p = strstr(stat, name);
    if (!p) return 0;
    p += 6; o->all = 0;
    for (int i = 0; i < 8 && (p = number(p, &v)); i++) { o->all += v; if (i == 3 || i == 4) idle += v; }
    o->busy = o->all - idle;
    return o->all > 0;
}
int li_percent(const struct li_cpu *was, const struct li_cpu *now)
{
    unsigned long all = now->all - was->all, busy = now->busy - was->busy;
    if (!was->all || !all || now->all < was->all) return -1;
    return busy > all ? 0 : (int)((busy * 100 + all / 2) / all);       /* the wait for a disk may count backwards */
}
unsigned long li_kb(const char *text, const char *name)
{
    unsigned long v; size_t n = strlen(name);
    for (const char *p = text; (p = strstr(p, name)); p += n)
        if (p == text || p[-1] == '\n') return number(p + n, &v) ? v : 0;
    return 0;
}
/* Seconds since 1970 -> "2026-12-24 12:45". Years begin in March here, so that the odd day of February comes last */
void li_date(uint32_t t, char *out, size_t n)
{
    unsigned day = t / 86400 + 719468, min = t % 86400 / 60, era = day / 146097, d = day % 146097, y = (d - d / 1460 + d / 36524 - d / 146096) / 365;
    unsigned in = d - (365 * y + y / 4 - y / 100), m = (5 * in + 2) / 153, month = m < 10 ? m + 3 : m - 9;
    snprintf(out, n, "%04u-%02u-%02u %02u:%02u", era * 400 + y + (month < 3), month, in - (153 * m + 2) / 5 + 1, min / 60, min % 60);
}
