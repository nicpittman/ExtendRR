/* ia_rules.c -- ExtendRR: the injector audit, what its numbers mean (see injaudit.h). No system call and nothing of the player's in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include "injaudit.h"

unsigned long ia_num(const char *p, int base)    /* by hand: strtoul would be a symbol that the player's C library does not have */
{
    unsigned long v = 0;
    while (*p == ' ' || *p == '\t') p++;
    for (;; p++) {
        const int c = *p, d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 99;
        if (d >= base) return v;
        v = v * (unsigned)base + (unsigned)d;
    }
}
const char *ia_value(const char *text, const char *key)
{
    const size_t n = strlen(key);
    for (const char *l = text; l && *l; l = (l = strchr(l, '\n')) ? l + 1 : NULL) if (!strncmp(l, key, n)) return l + n;
    return NULL;
}

/* "pid (name) S ...": the name may hold blanks and brackets, so the fields are counted from the last ')' */
int ia_stat_of(const char *text, struct ia_stat *o)
{
    const char *a = strchr(text, '('), *b = strrchr(text, ')'), *p;
    memset(o, 0, sizeof *o); o->cpu = -1;
    if (!a || !b || b < a || b[1] != ' ') return -1;
    snprintf(o->name, sizeof o->name, "%.*s", (int)(b - a - 1), a + 1);
    p = b + 2; o->state = *p;
    int field = 3;
    for (; field < 41 && (p = strchr(p, ' ')); ) {
        const int minus = *++p == '-'; const unsigned long v = ia_num(p + minus, 10);
        switch (++field) {
        case 14: case 15: o->ticks += v; break;
        case 18: o->prio = minus ? -(int)v : (int)v; break;
        case 29: o->sp = (uint32_t)v; break;
        case 30: o->pc = (uint32_t)v; break;
        case 39: o->cpu = (int)v; break;
        case 40: o->rt = (int)v; break;
        case 41: o->policy = (int)v; break;
        default: break;
        }
    }
    return field >= 39 ? 0 : -1;
}
const char *ia_map_line(const char *l, struct ia_map *o)
{
    const char *e = strchr(l, '\n'), *p = strchr(l, '-');
    memset(o, 0, sizeof *o);
    if (!e || !p || p > e) return NULL;
    o->from = (uint32_t)ia_num(l, 16); o->to = (uint32_t)ia_num(p + 1, 16);
    if (!(p = strchr(p, ' ')) || p + 6 > e) return NULL;
    memcpy(o->perms, p + 1, 4); p += 6;
    o->off = (uint32_t)ia_num(p, 16);
    for (int i = 0; i < 2 && p; i++) if ((p = strchr(p, ' '))) p++;       /* the device, the file's number */
    while (p && p < e && *p != ' ') p++;
    while (p && p < e && *p == ' ') p++;
    if (p && p < e) { o->name = p; o->len = (int)(e - p); }
    return e + 1;
}

/* ---- system calls: "mov r7, #number" stands just before "svc 0" in the player's C library ---- */
#define SVC 0xef000000u
int ia_call_nr(const uint32_t *w, int n)
{
    const int at = w[n - 1] == SVC ? n - 1 : w[n] == SVC ? n : -1;        /* behind it, or at it: the kernel starts that one again */
    if (at < 0) return -1;
    for (int i = at - 1; i >= 0; i--) {
        if ((w[i] & 0xfffff000u) == 0xe3a07000u) { const unsigned v = w[i] & 0xff, r = (w[i] >> 8 & 15) * 2; return (int)(r ? v >> r | v << (32 - r) : v); }
        if ((w[i] & 0xfff0f000u) == 0xe3007000u) return (int)((w[i] >> 4 & 0xf000) | (w[i] & 0xfff));
    }
    return -2;
}
const char *ia_call_name(int nr)                 /* ARM's own numbers */
{
    static const struct { int nr; const char *is; } N[] = { { 3, "read" }, { 4, "write" }, { 5, "open" }, { 6, "close" }, { 29, "pause" }, { 45, "brk" }, { 54, "ioctl" }, { 91, "munmap" }, { 114, "wait4" }, { 125, "mprotect" },
        { 142, "select" }, { 158, "sched_yield" }, { 162, "nanosleep" }, { 163, "mremap" }, { 168, "poll" }, { 192, "mmap" }, { 240, "futex" }, { 252, "epoll_wait" }, { 265, "clock_nanosleep" }, { 335, "pselect" }, { 336, "ppoll" } };
    for (unsigned i = 0; i < sizeof N / sizeof *N; i++) if (N[i].nr == nr) return N[i].is;
    return "call";
}
int ia_call_memory(int nr) { return nr == 45 || nr == 91 || nr == 125 || nr == 163 || nr == 192; }

/* ---- what the main thread does ---- */
const char *const ia_scene_name[IA_SCENES] = { "both decks stopped", "two songs play", "a song loads", "other" };
void ia_break(struct ia_seen *s) { s->going = s->open = 0; }
void ia_add(struct ia_seen *s, long ms, const struct ia_stat *t, int nr, long wakes)
{
    s->n++;
    if (t->cpu >= 0) s->on[t->cpu != 0]++;
    if (s->going) { s->ms += ms - s->last_ms; s->ticks += t->ticks - s->last_ticks; s->wakes += wakes - s->last_wakes; }
    if (t->state != 'R' && nr != -1) {
        int i = 0;
        s->waits++; s->open = 0; s->memory += (unsigned)ia_call_memory(nr);
        while (i < IA_ATS - 1 && s->at[i].n && s->at[i].pc != t->pc) i++;                  /* the last place takes the rest */
        if (!s->at[i].n) { s->at[i].nr = nr; s->at[i].pc = t->pc; }
        s->at[i].n++;
    } else if (!s->open || !s->going || wakes != s->last_wakes) { s->open = 1; s->open_ms = ms; }      /* it slept since the last look: a new stretch */
    else if (ms - s->open_ms > s->longest) s->longest = ms - s->open_ms;
    s->going = 1; s->last_ms = ms; s->last_ticks = t->ticks; s->last_wakes = wakes;
}
int ia_bad10(const struct ia_seen *s)            /* we only look when processor 1 has nothing else to do, so a main thread that works there is seen too rarely: its own clock counts as well */
{
    if (s->n < 20) return -1;
    const int looks = (int)((uint64_t)(s->n - s->waits + s->memory) * 1000 / s->n), worked = s->ms > 0 ? (int)((uint64_t)s->ticks * 10000 / (unsigned long)s->ms) : 0;
    return looks > worked ? looks : worked > 1000 ? 1000 : worked;
}

/* ---- the answer ---- */
int ia_verdict(const struct ia_facts *f, char *head, size_t n, char *why, size_t m)
{
    const char *no = NULL; char some[48] = "", unseen[48] = ""; int worst = 0, at = -1, any = 0; long wait = 0; unsigned memory = 0;
    *why = 0;
    for (int i = 0; i < IA_SCENES; i++) {
        const int b = ia_bad10(&f->seen[i]);
        any |= f->seen[i].waits > 0;
        if (b > worst) { worst = b; at = i; }
        if (f->seen[i].longest > wait) wait = f->seen[i].longest;
        memory += f->seen[i].memory;
        if (b < 0 && i < IA_OTHER) snprintf(unseen + strlen(unseen), sizeof unseen - strlen(unseen), "%s%s", unseen[0] ? ", " : "", i == IA_IDLE ? "stopped" : i == IA_SONGS ? "two songs" : "a load");
    }
    if (f->tracer) no = "another program already holds the player";
    else if (f->strange) { snprintf(some, sizeof some, "%d changed places that nobody owns", f->strange); no = some; }
    else if (f->why) no = NULL;                  /* stopped before it looked at the rest: nothing is said about that */
    else if (!f->zero) no = "address 0 is in use, so the call could not return";
    else if (!f->libdl) no = "libdl is not the known one: dlopen may lie elsewhere";
    else if (f->room < IA_PATH_ROOM) no = "the main thread has too little stack left";
    if (no) { snprintf(head, n, "Not feasible now"); snprintf(why, m, "%s", no); return IA_NO; }
    if (f->why || !any || f->libdl < 0) { snprintf(head, n, "No answer"); snprintf(why, m, "%s", f->why ? f->why : any ? "the files were not compared" : "the main thread could not be read"); return IA_UNKNOWN; }
    const int limits = worst > 100 || wait > 50 || memory;
    snprintf(head, n, limits ? "Feasible, with limits" : "Feasible");
    if (limits) snprintf(why, m, "wait up to %ld ms for a quiet moment; %d.%d %% bad moments%s%s%s", wait < 20 ? 20 : wait * 2, worst / 10, worst % 10, at >= 0 ? " while " : "", at >= 0 ? ia_scene_name[at] : "", memory ? "; never inside malloc" : "");
    else snprintf(why, m, "at most %d.%d %% bad moments, none longer than %ld ms", worst / 10, worst % 10, wait);
    if (unseen[0]) snprintf(why + strlen(why), m - strlen(why), ". Not seen: %s", unseen);
    return limits ? IA_LIMITS : IA_YES;
}
