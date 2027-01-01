/* pf_proc.c -- ExtendRR: the performance profile, what the player's system says about itself (see pf.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player runs Linux 3.0.101 on a two-core i.MX6 (Cortex-A9). Read out of the kernel's own configuration (CODE):
 *   /proc/self/task/N/stat    user and system time in hundredths of a second, core, place
 *   /proc/self/task/N/sched   time to the microsecond, and how often a thread went to sleep or had to make room. Read, never written
 *   .../schedstat             is NOT there (SCHEDSTATS is off): how long a thread waited for the processor is not said by anybody
 * The clock may go up and down with the load (governor INTERACTIVE), and there is a sensor for the heat. Both stand below /sys, where the
 * player itself never looks, so nor do we (pf.h): pf_read takes nothing but /proc.
 * Every file is opened for reading only, read once and closed. A file that is missing, empty or odd leaves zeros: nothing is guessed.
 * profile_root (bench): a folder that stands before /proc.
 */
#include "../../core/xrr.h"
#include "pf.h"
#include <dirent.h>

int pf_read(const char *path, char *to, size_t n)
{
    char root[128], full[256];
    size_t at = 0;
    if (!xrr_cfg("profile_root", root, sizeof root) || root[0] != '/') root[0] = 0;
    to[0] = 0;
    if (strncmp(path, "/proc/", 6) || strstr(path, "/../")) return -1;
    if (snprintf(full, sizeof full, "%s%s", root, path) >= (int)sizeof full) return -1;
    int fd = open(full, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) return -1;
    while (at + 1 < n) {
        ssize_t k = read(fd, to + at, n - 1 - at);
        if (k > 0) at += (size_t)k; else if (!k || errno != EINTR) { if (k && !at) { close(fd); to[0] = 0; return -1; } break; }
    }
    close(fd);
    to[at] = 0;
    return (int)at;
}
static const char *skip(const char *p) { while (*p == ' ' || *p == '\t') p++; return p; }
static int digit(const char *p) { return *p >= '0' && *p <= '9'; }
static const char *number(const char *p, uint64_t *v)            /* past blanks and the digits; no digit: 0, and it stays where it is */
{
    p = skip(p); *v = 0;
    for (int i = 0; digit(p) && i < 20; i++) *v = *v * 10 + (unsigned)(*p++ - '0');
    while (digit(p)) p++;
    return p;
}
static const char *next_line(const char *p) { p = strchr(p, '\n'); return p ? p + 1 : NULL; }
static const char *line_of(const char *t, const char *key)       /* the line that begins with key, behind it */
{
    size_t n = strlen(key);
    for (const char *p = t; p && *p; p = next_line(p)) if (!strncmp(p, key, n)) return p + n;
    return NULL;
}

int pf_stat(const char *t, struct pf_cores *o)
{
    memset(o, 0, sizeof *o);
    for (int c = 0; c < 2; c++) {
        char name[8]; uint64_t v[8];
        snprintf(name, sizeof name, "cpu%d ", c);
        const char *p = line_of(t, name);
        if (!p) continue;
        for (int i = 0; i < 8; i++) p = number(p, &v[i]);        /* user nice system idle iowait irq softirq steal */
        o->user[c] = (uint32_t)(v[0] + v[1]); o->sys[c] = (uint32_t)v[2]; o->idle[c] = (uint32_t)(v[3] + v[4]); o->irq[c] = (uint32_t)v[5]; o->soft[c] = (uint32_t)v[6];
        for (int i = 0; i < 8; i++) o->all[c] += (uint32_t)v[i];
        o->n = c + 1;
    }
    uint64_t v; const char *p;
    if ((p = line_of(t, "ctxt "))) { number(p, &v); o->switches = (uint32_t)v; }
    if ((p = line_of(t, "intr "))) { number(p, &v); o->interrupts = (uint32_t)v; }
    if ((p = line_of(t, "procs_running "))) { number(p, &v); o->wants = (uint32_t)v; }
    if ((p = line_of(t, "procs_blocked "))) { number(p, &v); o->stuck = (uint32_t)v; }
    return o->n > 0;
}

/* "123 (a name (with) more) S 1 ...": the name ends at the last bracket. Fields as in proc(5) */
int pf_task_stat(const char *t, struct pf_task *o)
{
    uint64_t v; const char *p = number(t, &v), *end = strrchr(t, ')'), *from = strchr(t, '(');
    memset(o, 0, sizeof *o);
    if (!v || !from || !end || end < from || end[1] != ' ' || !end[2]) return 0;
    o->tid = (int32_t)v; o->state = end[2];
    size_t n = 0;
    for (p = from + 1; p < end && n + 1 < sizeof o->name; p++) o->name[n++] = *p >= 32 && *p < 127 && *p != '"' ? *p : '?';
    p = end + 3;
    for (int f = 4; f <= 41; f++) {
        p = skip(p);
        int minus = *p == '-';
        if (!digit(p + minus)) return f > 15;                    /* cut off: the times are here, the rest stays 0 */
        p = number(p + minus, &v);
        if (f == 14) o->user = (uint32_t)v; else if (f == 15) o->sys = (uint32_t)v; else if (f == 39) o->core = (int32_t)v; else if (f == 40 && !minus) o->prio = (int32_t)v;
    }
    return 1;
}
static uint64_t of_line(const char *t, const char *key, uint32_t *fraction)          /* "key      :    12345.678901" */
{
    uint64_t v = 0; const char *p = line_of(t, key);
    if (fraction) *fraction = 0;
    if (!p) return 0;
    p = skip(p);
    if (*p != ':') return 0;
    p = number(p + 1, &v);
    if (fraction && *p == '.') { int n = 0; for (p++; digit(p) && n < 3; p++, n++) *fraction = *fraction * 10 + (unsigned)(*p - '0'); for (; n < 3; n++) *fraction *= 10; }
    return v;
}
void pf_task_more(const char *t, struct pf_task *o)
{
    uint32_t us;
    uint64_t ms = of_line(t, "se.sum_exec_runtime", &us);
    if (ms || us) { o->us = ms * 1000 + us; o->free_ = (uint32_t)of_line(t, "nr_voluntary_switches", NULL); o->forced = (uint32_t)of_line(t, "nr_involuntary_switches", NULL); return; }
    o->free_ = (uint32_t)of_line(t, "voluntary_ctxt_switches", NULL); o->forced = (uint32_t)of_line(t, "nonvoluntary_ctxt_switches", NULL);
}
int pf_tasks(struct pf_task *o, int most)
{
    char root[128], path[192], b[2048];
    int n = 0;
    if (!xrr_cfg("profile_root", root, sizeof root) || root[0] != '/') root[0] = 0;
    snprintf(path, sizeof path, "%s/proc/self/task", root);
    DIR *d = opendir(path);
    for (struct dirent *e; d && n < most && (e = readdir(d));) {
        if (!digit(e->d_name) || strlen(e->d_name) > 10) continue;
        snprintf(path, sizeof path, "/proc/self/task/%.12s/stat", e->d_name);
        if (pf_read(path, b, sizeof b) <= 0 || !pf_task_stat(b, &o[n])) continue;            /* it ended just now */
        snprintf(path, sizeof path, "/proc/self/task/%.12s/sched", e->d_name);
        if (pf_read(path, b, sizeof b) <= 0) { snprintf(path, sizeof path, "/proc/self/task/%.12s/status", e->d_name); pf_read(path, b, sizeof b); }
        pf_task_more(b, &o[n]);
        n++;
    }
    if (d) closedir(d);
    return n;
}

int pf_irqs(const char *t, struct pf_irq *o, int most)
{
    int n = 0, cores = 0;
    for (const char *p = t; (p = strstr(p, "CPU")) && p - t < 200; p += 3) cores++;
    if (cores < 1) return 0;
    for (const char *p = next_line(t); p && *p && n < most; p = next_line(p)) {
        const char *q = skip(p), *colon = strchr(q, ':'), *end = strchr(q, '\n');
        uint64_t v;
        if (!colon || (end && colon > end) || colon - q > 7 || colon == q) continue;
        memset(&o[n], 0, sizeof o[n]);
        memcpy(o[n].id, q, (size_t)(colon - q));
        q = colon + 1;
        for (int c = 0; c < cores; c++) { q = number(q, &v); if (c < 2) o[n].n[c] = (uint32_t)v; }
        q = skip(q);
        size_t k = 0;
        for (; *q && *q != '\n' && k + 1 < sizeof o[n].what; q++) {
            char c = *q >= 32 && *q < 127 && *q != '"' ? *q : ' ';
            if (c != ' ' || (k && o[n].what[k - 1] != ' ')) o[n].what[k++] = c;
        }
        while (k && o[n].what[k - 1] == ' ') o[n].what[--k] = 0;
        n++;
    }
    return n;
}

long pf_number(const char *path, long unknown)
{
    char b[64]; uint64_t v;
    if (pf_read(path, b, sizeof b) <= 0) return unknown;
    const char *p = skip(b); int minus = *p == '-';
    if (!digit(p + minus)) return unknown;
    number(p + minus, &v);
    return v > 2000000000u ? unknown : minus ? -(long)v : (long)v;
}
void pf_word(const char *t, const char *key, char *o, size_t n)
{
    const char *p = line_of(t, key); size_t k = 0;
    o[0] = 0;
    if (!p || *(p = skip(p)) != ':') return;
    for (p = skip(p + 1); *p && *p != '\n' && k + 1 < n; p++) o[k++] = *p >= 32 && *p < 127 && *p != '"' ? *p : '?';
    o[k] = 0;
}
