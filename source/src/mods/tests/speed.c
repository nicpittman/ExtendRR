/* speed.c -- ExtendRR: Tests > Speed for stems: how much arithmetic each half of the processor has to spare (see speed.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * To split a song into stems while it plays is multiply and add, thousands of millions of times. Two threads do only that, one on each
 * core, for SP_SECONDS / 2 with numbers that stay in the first cache (near) and as long with numbers from the main memory (far): what a
 * split would get lies between the two. They get idle time only (SCHED_IDLE), as a split would, so the player goes first at every moment,
 * and what they count is what the player leaves over. Nothing is changed and nothing is heard.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __linux__
#include <fcntl.h>
#include <sched.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "../../platform/meminfo.h"
#endif
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../decks/decks.h"
#include "../stems/stmdeck.h"
#include "tests.h"
#include "speed.h"

#define NEAR 1024                                /* numbers: 2 x 4 KB */
#define FAR  (256 * 1024)                        /* 2 x 1 MB, for each core: more than the second cache holds */
#pragma weak xd_get
static struct { pthread_t t[2]; int made, ends, stop, mb, decks; long part_ms; struct { uint64_t n[2]; int share[2]; } core[2]; } S;
static volatile float g_sink[2];                 /* each worker keeps its own sums, so nobody leaves them out */
#ifdef __arm__      /* raw, as in xrr_now_ms(): the player's glibc has no clock_gettime64, which the headers of today ask for */
static long ms_of(int c) { struct { int32_t sec, nsec; } t = { 0, 0 }; syscall(263, c, &t); return (long)(t.sec % 1000000) * 1000 + t.nsec / 1000000; }
#else
static long ms_of(int c) { struct timespec t; clock_gettime(c, &t); return (long)(t.tv_sec % 1000000) * 1000 + t.tv_nsec / 1000000; }
#endif

static float sums(const float *a, const float *b, int n)         /* n is a multiple of 16 */
{
#ifdef __ARM_NEON
    float32x4_t s0 = vdupq_n_f32(0), s1 = s0, s2 = s0, s3 = s0;
    for (int i = 0; i < n; i += 16) {
        s0 = vmlaq_f32(s0, vld1q_f32(a + i), vld1q_f32(b + i)); s1 = vmlaq_f32(s1, vld1q_f32(a + i + 4), vld1q_f32(b + i + 4));
        s2 = vmlaq_f32(s2, vld1q_f32(a + i + 8), vld1q_f32(b + i + 8)); s3 = vmlaq_f32(s3, vld1q_f32(a + i + 12), vld1q_f32(b + i + 12));
    }
    s0 = vaddq_f32(vaddq_f32(s0, s1), vaddq_f32(s2, s3));
    return vgetq_lane_f32(s0, 0) + vgetq_lane_f32(s0, 1) + vgetq_lane_f32(s0, 2) + vgetq_lane_f32(s0, 3);
#else
    float s = 0; for (int i = 0; i < n; i++) s += a[i] * b[i];
    return s;
#endif
}
static void idle_on(int core)
{
#ifdef __linux__
    struct sched_param p = { 0 };
    syscall(SYS_sched_setscheduler, 0, 5 /* SCHED_IDLE */, &p); xrr_thread_set_affinity(1ul << core);
#else
    (void)core;
#endif
}
static void *work(void *arg)
{
    const int me = (int)(intptr_t)arg; float *a = malloc(2 * FAR * sizeof *a);
    idle_on(me);
    for (int i = 0; a && i < 2 * FAR; i++) a[i] = (float)(i % 7) * .125f;
    for (int far = 0; a && far < 2; far++) {
        const long from = ms_of(CLOCK_MONOTONIC), cpu = ms_of(CLOCK_THREAD_CPUTIME_ID); long went = 0; uint64_t n = 0; int at = 0; float s = 0;
        while (!__atomic_load_n(&S.stop, __ATOMIC_ACQUIRE) && (went = ms_of(CLOCK_MONOTONIC) - from) < S.part_ms) {
            for (int k = 0; k < 16; k++) { s += sums(a + at, a + FAR + at, NEAR); if (far) at = (at + NEAR) % FAR; }
            n += 16 * NEAR;
        }
        g_sink[me] = s;
        if (went > 0) { S.core[me].n[far] = n / 1000 / (uint64_t)went; S.core[me].share[far] = (int)((ms_of(CLOCK_THREAD_CPUTIME_ID) - cpu) * 100 / went); }      /* millions a second */
    }
    free(a);
    __atomic_add_fetch(&S.ends, 1, __ATOMIC_ACQ_REL);
    return NULL;
}
/* ---- which decks play: what is to spare is what all of them leave over ---- */
enum { IT_PLAYS, IT_STILL, IT_EMPTY, IT_OFF };
static int deck_is(int d)
{
    struct xd_info x; uint32_t state, id; int kind;
    if (d < 2) return rrp_deck_plays(d) == 1 ? IT_PLAYS : !rrp_deck_rec(d, &state, &kind, &id) && state == RRP_DECK_LOADED ? IT_STILL : IT_EMPTY;
    if (!xd_get || xd_get(d - 2, &x) || x.state == XD_OFF) return IT_OFF;
    return x.state == XD_PLAYING ? IT_PLAYS : x.state == XD_READY || x.state == XD_ENDED ? IT_STILL : IT_EMPTY;
}
static int play_now(void) { int m = 0; for (int d = 0; d < STM_DECKS; d++) m |= (deck_is(d) == IT_PLAYS) << d; return m; }
static int names(int mask, char *o, unsigned n)  /* "deck 2", "decks 1, 2 and 4" */
{
    int all = 0, k = 0; unsigned at;
    for (int d = 0; d < STM_DECKS; d++) all += mask >> d & 1;
    at = (unsigned)snprintf(o, n, "deck%s", all == 1 ? "" : "s");
    for (int d = 0; d < STM_DECKS && at < n; d++) if (mask >> d & 1) { k++; at += (unsigned)snprintf(o + at, n - at, "%s%d", k == 1 ? " " : k == all ? " and " : ", ", d + 1); }
    return all;
}
int sp_decks(int of, char line[SP_LINES][96])
{
    static const char *const WHY[] = { [IT_PLAYS] = "came later", [IT_STILL] = "stopped", [IT_EMPTY] = "has no song", [IT_OFF] = "is off" };
    const int in = of ? S.decks : play_now(); int n = 0; unsigned at; char t[40];
    memset(line, 0, SP_LINES * sizeof *line);
    if (names(in, t, sizeof t)) snprintf(line[n++], sizeof *line, "Measured while %s play%s", t, in & (in - 1) ? "" : "s");
    else snprintf(line[n++], sizeof *line, "No deck plays: with music there is less to spare");
    at = (unsigned)snprintf(line[n], sizeof *line, "Not in it: ");
    const unsigned none = at;
    for (int d = 0; d < STM_DECKS; d++) if (!(in >> d & 1))
        at += (unsigned)snprintf(line[n] + at, at < sizeof *line ? sizeof *line - at : 0, "%sdeck %d %s", at > none ? ", " : "", d + 1, WHY[deck_is(d)]);
    if (at > none) n++; else line[n][0] = 0;
    if (in >> 2 && !stm4_on() && names(in & 12, t, sizeof t)) { snprintf(line[n], sizeof *line, "%s: stems are off there. Menu, Stems: ON + 3/4", t); line[n++][0] = 'D'; }
    return n;
}
static int left_mb(void)
{
#ifdef __linux__
    char b[2048]; int f = open("/proc/meminfo", O_RDONLY | O_CLOEXEC), n = f < 0 ? 0 : (int)read(f, b, sizeof b - 1);
    if (f >= 0) close(f);
    b[n > 0 ? n : 0] = 0;
    return strstr(b, "MemFree:") ? (int)rrp_mem_left_mb(b, NULL) : -1;
#else
    return -1;
#endif
}
int sp_start(int scale)
{
    if (S.made > __atomic_load_n(&S.ends, __ATOMIC_ACQUIRE)) return -1;          /* the last one still puts itself away */
    memset(&S, 0, sizeof S); S.part_ms = SP_SECONDS * 500L * scale / 1000; S.mb = left_mb(); S.decks = play_now();
    for (int i = 0; i < 2; i++) {
        pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 64 * 1024);
        if (!pthread_create(&S.t[i], &at, work, (void *)(intptr_t)i)) S.made++;
        pthread_attr_destroy(&at);
    }
    return S.made ? 0 : -1;
}
void sp_stop(void) { __atomic_store_n(&S.stop, 1, __ATOMIC_RELEASE); }
int sp_done(unsigned drops, char *t, unsigned n)
{
    if (__atomic_load_n(&S.ends, __ATOMIC_ACQUIRE) < S.made) return 0;
    char with[40]; unsigned near = 0, far = 0;
    S.decks &= play_now(); const int songs = names(S.decks, with, sizeof with);
    for (int i = 0; i < 2; i++) {
        near += (unsigned)S.core[i].n[0]; far += (unsigned)S.core[i].n[1];
        xrr_log("STEMS_SPEED core=%d near=%u far=%u million a second, idle time %d %% and %d %%", i + 1, (unsigned)S.core[i].n[0], (unsigned)S.core[i].n[1], S.core[i].share[0], S.core[i].share[1]);
    }
    xrr_log("STEMS_SPEED songs=%d near=%u far=%u free_mb=%d dropouts=%u", songs, near, far, S.mb, drops);
    xrr_log("STEMS_SPEED measured with %s playing, stems on 3 and 4 %s", songs ? with : "no deck", stm4_on() ? "on" : "off");
    if (!near) { snprintf(t, n, "there was no idle time to measure"); return 1 + TG_LOOK; }
    if (drops) { snprintf(t, n, "the sound dropped out %u time%s meanwhile", drops, drops == 1 ? "" : "s"); return 1 + TG_LOOK; }
    snprintf(t, n, "%u to %u million sums a second to spare, %s%s", far < near ? far : near, far < near ? near : far, songs ? "with " : "nothing plays", songs ? with : "");
    return 1 + TG_OK;
}
