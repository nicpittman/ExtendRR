/* pf_cal.c -- ExtendRR: the performance profile, work of a known size: the clock, the memory, system calls, waveform columns,
 * and every effect on made-up sound (see pf.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Nothing of it is heard or seen, and nothing of the player's is touched. The thread gets only the time nobody else wants, on the
 * second core; a piece takes 2 ms at most, then it rests for 5, so that it never keeps the memory busy for longer either. Every time
 * is the thread's own (what others do meanwhile does not count), and both the least and the mean are given: the least is the work
 * alone, the mean has what the player pushes out of the caches in between.
 */
#include "../../core/xrr.h"
#include "pf_save.h"
#include "pf_effects.h"
#include "pf_pieces.h"
#include "../groove/groove.h"
#if __has_include("ui/layered_wave.h")
#include "ui/layered_wave.h"
#endif
#include <sched.h>

#define REST_MS 5

struct times { int n; long least, most; long long sum; };
static void took(struct times *t, long ns) { if (!t->n || ns < t->least) t->least = ns; if (ns > t->most) t->most = ns; t->sum += ns; t->n++; }
static int mean(const struct times *t) { return t->n ? (int)(t->sum / t->n) : 0; }
static volatile uint32_t g_sink;                 /* so that no work is left out */

/* What one of so many takes, in ns with one place: "of" of them were done each time */
static void say_piece(const char *name, const struct times *t, int of, unsigned instructions)
{
    if (!t->n || of < 1) return;
    long long least = (long long)t->least * 10 / of, avg = (long long)mean(t) * 10 / of;
    pf_say("PROFILE_PIECE name=\"%s\" least_ns=%ld.%ld mean_ns=%ld.%ld runs=%d instructions=%u", name, (long)(least / 10), (long)(least % 10), (long)(avg / 10), (long)(avg % 10), t->n, instructions);
}

/* ---- the clock, system calls, columns ---- */
int pf_mhz(void)                                 /* the quickest of three: an interrupt in one of them does not count */
{
    long least = 0;
    for (int i = 0; i < 3; i++) {
        long from = pf_own_ns();
        g_sink += pc_clock(1000);
        long ns = pf_since_ns(from);
        if (ns > 0 && (!least || ns < least)) least = ns;
    }
    return least ? (int)(1000ll * PC_CLOCK_CYCLES * 1000 / least) : 0;
}
static void prio_pair(void)                      /* what the player does twice for every waveform column: this thread a place up, and down again */
{
    struct { int prio; } p;
    for (int up = 1; up >= 0; up--) {
        g_sink += (uint32_t)(sched_get_priority_min(SCHED_RR) + sched_get_priority_max(SCHED_RR));
        p.prio = 1 + up;                         /* the lowest place of a thread of the player is 12 */
        syscall(SYS_sched_setscheduler, 0, SCHED_RR, &p);
    }
}
static int prio_piece(struct times *t)           /* 0 = the system let it. For half a millisecond at most the thread is not at idle time, and only ours */
{
    struct { int prio; } idle = { 0 }, one = { 1 };
    if (syscall(SYS_sched_setscheduler, 0, SCHED_RR, &one)) return -1;
    long from = pf_own_ns();
    for (int i = 0; i < 20; i++) prio_pair();
    took(t, pf_since_ns(from));
    return syscall(SYS_sched_setscheduler, 0, 5 /* SCHED_IDLE */, &idle) ? -1 : 0;
}
void pf_pieces(struct pf_found *f)
{
    struct { const char *name; int of; unsigned instr; } P[] = { { "clock turn", 1000, PC_CLOCK_INSTR }, { "empty system call", 200, 0 }, { "reading the clock", 200, 0 }, { "place up and down", 20, 0 }, { "waveform column", 536, 2875 } };      /* counted under qemu, one instruction at a time, built as here (-O2 -fPIC): 1,540,742 for 536 columns */
    enum { N = sizeof P / sizeof *P };
    struct times t[N];
    memset(t, 0, sizeof t);
    int prio = 1;
#ifdef XZ_LAYERED_WAVE_H
    enum { W = 536, H = 134, SAMPLES = 4096 };
    uint16_t *px = malloc(W * H * 2); uint8_t *bands = malloc(3 * SAMPLES);
    for (int i = 0; bands && i < SAMPLES; i++) { bands[3 * i] = (uint8_t)(i * 7 % 70); bands[3 * i + 1] = (uint8_t)(i * 5 % 40); bands[3 * i + 2] = (uint8_t)(i * 3 % 30); }
    if (px) memset(px, 0, W * H * 2);
#endif
    for (int run = 0; run < 30; run++)
        for (int k = 0; k < N; k++) {
            if (!k) pf_now("Round", run + 1, 30, "");
            if (pf_wait(REST_MS)) goto out;
            long from = pf_own_ns();
            switch (k) {
            case 0: g_sink += pc_clock(1000); took(&t[k], pf_since_ns(from)); break;
            case 1: for (int i = 0; i < 200; i++) syscall(SYS_getppid); took(&t[k], pf_since_ns(from)); break;
            case 2: for (int i = 0; i < 200; i++) g_sink += (uint32_t)pf_own_ns(); took(&t[k], pf_since_ns(from)); break;
            case 3: if (prio) prio = prio_piece(&t[k]) == 0; break;
#ifdef XZ_LAYERED_WAVE_H
            case 4: {
                if (!px || !bands) break;
                const struct xz_layered_data d = { bands, SAMPLES, 120, XZ_LAYERED_THREE_BAND, { 0, 0, 0 } };
                for (unsigned x = 0; x < W; x++) xz_layered_column(px, W, W, H, x, 65, 52, &d, x, x + 1, 0, 0, NULL);
                took(&t[k], pf_since_ns(from));
                break;
            }
#endif
            default: break;
            }
        }
out:
#ifdef XZ_LAYERED_WAVE_H
    free(px); free(bands);
#endif
    for (int k = 0; k < N; k++) say_piece(P[k].name, &t[k], P[k].of, P[k].instr);
    if (!prio) pf_say("PROFILE_PIECE name=\"place up and down\" refused=1");
    if (t[0].n && t[0].least > 0) f->mhz = (int)(1000ll * PC_CLOCK_CYCLES * 1000 / t[0].least);
    if (t[4].n) f->column_ns = (int)(t[4].least / P[4].of);
}

/* ---- the memory ---- */
#define BIG (4u * 1024 * 1024)
static int chain(uint32_t *t, unsigned kb, uint32_t turns, struct times *r)        /* eight reads a turn, 25 times. Not 0 = give up */
{
    uint32_t at = 0, left = 0, seed = 0;
    memset(r, 0, sizeof *r);
    do { pc_ring(t, kb * 1024 / 32, &left, &seed); if (pf_wait(REST_MS)) return 1; } while (left);
    for (int run = 0; run < 25; run++) {
        long from = pf_own_ns();
        at = pc_chain(t, at, turns);
        took(r, pf_since_ns(from));
        if (pf_wait(REST_MS)) return 1;
    }
    g_sink += at;
    return 0;
}
void pf_cache(void)                              /* a second cache of 512 KB answers the first two quickly and the third slowly */
{
    static const unsigned KB[] = { 128, 384, 768 }; long long ns[3];
    char *mem = malloc(768 * 1024 + 64); struct times r;
    if (!mem) { pf_say("PROFILE_CACHE refused=\"no memory for it\""); return; }
    for (int k = 0; k < 3; k++) {
        if (chain((uint32_t *)(void *)(mem + (64 - ((uintptr_t)mem & 63))), KB[k], 500, &r)) { free(mem); return; }
        ns[k] = (long long)r.least * 10 / 4000;
    }
    free(mem);
    pf_say("PROFILE_CACHE read128_ns=%ld.%ld read384_ns=%ld.%ld read768_ns=%ld.%ld", (long)(ns[0] / 10), (long)(ns[0] % 10), (long)(ns[1] / 10), (long)(ns[1] % 10), (long)(ns[2] / 10), (long)(ns[2] % 10));
}
void pf_memory(struct pf_found *f)
{
    static const unsigned KB[] = { 16, 128, 1024, 4096 };
    char *mem = malloc(BIG + 64);
    uint32_t *t = mem ? (uint32_t *)(void *)(mem + (64 - ((uintptr_t)mem & 63))) : NULL;
    if (!t) { pf_say("PROFILE_MEMORY refused=\"no 4 MB for it\""); return; }
    for (int k = 0; k < 4; k++) {
        struct times r; char kb[16]; snprintf(kb, sizeof kb, "%u KB", KB[k]); pf_now("Memory", k + 1, 6, kb);
        if (chain(t, KB[k], k < 2 ? 1000 : 500, &r)) goto out;
        int of = k < 2 ? 8000 : 4000;
        long long least = (long long)r.least * 10 / of, avg = (long long)mean(&r) * 10 / of;
        pf_say("PROFILE_MEMORY kb=%u read_ns=%ld.%ld mean_ns=%ld.%ld", KB[k], (long)(least / 10), (long)(least % 10), (long)(avg / 10), (long)(avg % 10));
        if (k == 3) f->ram_ns = (int)(least / 10);
    }
    for (int what = 0; what < 2; what++) {
        const unsigned part = 256 * 1024;
        struct times r; pf_now("Memory", 5 + what, 6, what ? "clearing" : "copying");
        memset(&r, 0, sizeof r);
        for (int run = 0; run < 24; run++) {     /* always memory that was not touched for a while */
            char *from_ = (char *)t + (unsigned)run % 8 * part, *to = from_ + BIG / 2;
            long from = pf_own_ns();
            if (what) memset(to, run, part); else memcpy(to, from_, part);
            took(&r, pf_since_ns(from));
            if (pf_wait(REST_MS)) goto out;
        }
        int mb = mean(&r) ? (int)(250000000ll / mean(&r)) : 0;
        pf_say("PROFILE_COPY what=%s mb_s=%d", what ? "clear" : "copy", mb);
        if (!what) f->copy_mb = mb;
    }
out:
    free(mem);
}

/* ---- the effects ---- */
/* The groovebox, if this build has it: groove/groove.h. "Chords" has the echo with it, everything has what "empty" has */
XRR_MAY_LACK(xrr_groove_cost_begin);
XRR_MAY_LACK(xrr_groove_cost_block);
XRR_MAY_LACK(xrr_groove_cost_end);
static void groove(int warm, int count)
{
    const char *name;
    for (int k = 0; xrr_groove_cost_begin && (name = xrr_groove_cost_begin(k)); k++) {
        struct times t; int stop = pf_wait(REST_MS); pf_now("Groovebox", k + 1, 6, name);
        memset(&t, 0, sizeof t);
        for (int i = 0; i < warm + count && !stop; i++) {
            long from = pf_own_ns();
            xrr_groove_cost_block();
            long ns = pf_since_ns(from);
            if (i >= warm) took(&t, ns);
            if (i % 10 == 9) stop = pf_wait(REST_MS);
        }
        if (stop) break;
        pf_say("PROFILE_EFFECT kind=groove name=\"%s\" mean_us=%d.%d longest_us=%d blocks=%d", name, mean(&t) / 1000, mean(&t) / 100 % 10, (int)(t.most / 1000), t.n);
    }
    if (xrr_groove_cost_end) xrr_groove_cost_end();
}
#define WARM  60                                 /* blocks until every glide of an effect has arrived */
#define COUNT 200
void pf_effects(struct pf_found *f)
{
    static const char *const KIND[] = { "color", "page" };
    int cap = (int)FX_MEM;
#define X(name, n, m, t) if ((m) > cap) cap = (m);
    COLOR_FX(X)
#undef X
    float *mem = calloc((size_t)cap, sizeof *mem), in[2 * FRAMES], out[2 * FRAMES];
    union color *u = malloc(sizeof *u); struct fx_unit *unit = NULL;
    void *raw = malloc(sizeof *unit + 64);
    if (raw) unit = (struct fx_unit *)(void *)((char *)raw + (64 - ((uintptr_t)raw & 63)));
    uint32_t s = 1;
    if (!mem || !u || !unit) { pf_say("PROFILE_EFFECT refused=\"no memory for it\""); goto out; }
    for (int k = 0; k < K_N + FX_LIST_N; k++) {
        int page = k >= K_N;
        struct times t; struct fx_beat b = { 0, 126.f, 1, 0 };
        struct fx_want w = { page ? &FX_LIST[k - K_N] : NULL, 1, 1.f, 1.f, page ? FX_LIST[k - K_N].first : 0, FX_SPEED_FIRST };
        pf_now("Effect", k + 1, K_N + FX_LIST_N, page ? FX_LIST[k - K_N].name : COLOR_NAME[k]);
        memset(&t, 0, sizeof t);
        memset(mem, 0, (size_t)cap * sizeof *mem);
        if (page) fx_unit_init(unit, mem); else { memset(u, 0, sizeof *u); color_begin(k, u, mem, cap); }
        for (int i = 0; i < WARM + COUNT; i++) {
            for (int j = 0; j < 2 * FRAMES; j++) { s = (uint32_t)((s * 1664525u + 1013904223u) & 0xffffffffu); in[j] = ((float)(s >> 9) / 4194304.f - 1.f) * 0.4f; }
            long from = pf_own_ns();
            if (page) { memcpy(out, in, sizeof out); fx_unit_run(unit, &w, &b, RATE, out, FRAMES); } else color_run(k, u, in, out);
            long ns = pf_since_ns(from);
            if (i >= WARM) took(&t, ns);
            b.beats += 126. / 60. / 44100. * FRAMES;
            if (i % 10 == 9 && pf_wait(REST_MS)) goto out;       /* about 1 ms of work */
        }
        g_sink += (uint32_t)(int)(out[3] * 1000.f);
        const char *name = page ? FX_LIST[k - K_N].name : COLOR_NAME[k];
        pf_say("PROFILE_EFFECT kind=%s name=\"%s\" mean_us=%d.%d longest_us=%d blocks=%d", KIND[page], name, mean(&t) / 1000, mean(&t) / 100 % 10, (int)(t.most / 1000), t.n);
        if (mean(&t) / 1000 > f->effect_us) { f->effect_us = mean(&t) / 1000; f->effect_longest = (int)(t.most / 1000); snprintf(f->effect, sizeof f->effect, "%s", name); }
    }
    groove(WARM, COUNT);
out:
    free(mem); free(u); free(raw);
}
