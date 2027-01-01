/* xd_tempo.c -- ExtendRR, extra decks: the player's tempo engine, with and without Master Tempo. See xd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A real deck's sound goes through a dsp::TimeStretchManager (rr108.h). An extra deck has one of its own, made by the
 * player's constructor, so it sounds the same, and the running one can later be given to a real deck. It is fed by a
 * reader object with the few functions it calls. Two differences to a real deck:
 *   - It does not run in the audio thread but ahead of it (xd_engine.c). So before each block we look whether Master
 *     Tempo's worker has the frames; the player's code would give none and the block would be a hole.
 *   - Only Master Tempo is the player's. Its plain way does most of that work too, even at 0 %. At 0 % it then gives the
 *     song's own samples from one after its place (measured, to the bit), so we copy them; else xd_vary.c.
 * One made is never destroyed: the player never does it either, and stopping its worker can take 5 seconds.
 */
#include "xd_int.h"

#define LONGEST 512                              /* changeBufferSize: as in the player */
#define V_SLOTS 32
#define GET(v)    __atomic_load_n(&(v), __ATOMIC_ACQUIRE)
#define SET(v, x) __atomic_store_n(&(v), (x), __ATOMIC_RELEASE)
static uint32_t g_vt[V_SLOTS];

int xd_tempo_known(void)
{
    static const uint32_t C[][2] = { XD_TEMPO_CODE };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) if (*(const volatile uint32_t *)(uintptr_t)C[i][0] != C[i][1]) return 0;
    return 1;
}
/* Below every sound thread of the player (juce priorities 1 .. 10 are 12 and more here), above the drawing. With
 * SCHED_RR refused it stays an ordinary thread. */
void xd_worker_prio(void)
{
    struct { int prio; } sp = { 6 };
    syscall(SYS_sched_setscheduler, (long)syscall(SYS_gettid), 2 /* SCHED_RR */, &sp);
}

static int way(uint32_t mgr) { return (int)U32(U32(mgr, TSM_FGPR), FGPR_WAY); }
static int waiting(uint32_t mgr) { uint32_t ring = U32(U32(mgr, TSM_FGPR), FGPR_RING); return ring ? (int)U32(ring, FGPR_RING_WAITING) : 0; }

/* ---- what the manager takes for a reader ---- */
static uint32_t v_stream(uint32_t *self, uint32_t pos, xd_f2 *out, uint32_t n)
{
    struct xd_tempo *t = (struct xd_tempo *)(uintptr_t)self[1];
    if (GET(t->stale) && !waiting(t->mgr)) SET(t->stale, 0);     /* the worker empties the ring when it begins, and then reads */
    if (!pthread_equal(pthread_self(), t->owner)) {          /* Master Tempo's worker */
        if (!t->worker_known) { t->worker_known = 1; xd_worker_prio(); xrr_thread_tag("xd_worker", "xrr_xd_mt"); }
        xd_power_mine(XD_C_TEMPO, &t->worker);
    }
    int k = t->read(t->who, (int32_t)pos, out, (int)n);
    if (k < (int)n) memset(out + (k > 0 ? k : 0), 0, (n - (uint32_t)(k > 0 ? k : 0)) * sizeof *out);
    return n;
}
static int v_yes(void) { return 1; }
static int v_no(void) { return 0; }
static int v_length(uint32_t *self) { struct xd_tempo *t = (struct xd_tempo *)(uintptr_t)self[1]; return t->length(t->who); }

int xd_tempo_make(struct xd_tempo *t)
{
    if (t->mgr) return 0;
    if (!xd_tempo_known()) return -1;
    if (!g_vt[0]) {
        for (int i = 0; i < V_SLOTS; i++) g_vt[i] = (uint32_t)(uintptr_t)v_no;
        g_vt[4] = (uint32_t)(uintptr_t)v_stream; g_vt[5] = g_vt[13] = (uint32_t)(uintptr_t)v_yes; g_vt[14] = (uint32_t)(uintptr_t)v_length;
    }
    uint32_t m = (uint32_t)(uintptr_t)calloc(1, XD_TSM_BYTES);
    if (!m) return -1;
    t->obj[0] = (uint32_t)(uintptr_t)g_vt; t->obj[1] = (uint32_t)(uintptr_t)t;
    t->owner = pthread_self();
    CALL(void (*)(uint32_t, int, const void *), A_TSM_CTOR)(m, 5, t->obj);
    if (U32(U32(m, TSM_FGPR), 0) != FGPR_VPTR) return -1;            /* not what we know: left alone */
    CALL(void (*)(uint32_t, int), A_TSM_BUFFER_SIZE)(m, LONGEST);
    CALL(void (*)(uint32_t, void *), A_TSM_SET_READER)(m, t->obj);
    CALL(void (*)(uint32_t, int), A_TSM_SET_PLAYING)(m, 1);
    t->mt = -1; t->speed = 0; t->frac = 0;
    xd_vary_make();
    t->mgr = m;
    return 0;
}
void xd_tempo_new_song(struct xd_tempo *t) { t->frac = 0; t->fresh = 1; if (t->mgr) CALL(void (*)(uint32_t), A_TSM_CHANGE_TRACK)(t->mgr); }
void xd_tempo_set(struct xd_tempo *t, float speed, int mt)
{
    mt = mt && speed != 1.f;
    if (mt != t->mt) { CALL(void (*)(uint32_t, int), A_TSM_SET_MODE)(t->mgr, mt); t->mt = mt; t->speed = 0; t->fresh = 1; }
    if (speed != t->speed) { if (mt) CALL(void (*)(uint32_t, float, int), A_TSM_SET_SPEED)(t->mgr, speed, 1); t->speed = speed; }
}
int xd_tempo_waiting(uint32_t mgr) { return way(mgr) == 2 ? waiting(mgr) : -1; }
/* Is the worker behind? The player's code looks at every 512th frame (a mark) whether enough frames of it wait, and goes by that until the
 * next one: 512 for the real way, 1024 to go over to it. If not, it begins anew: 56 blocks the plain way. On a real deck that is a full
 * processor. Here we did it ourselves: we work ahead faster than the worker, which has our place and gets no turn before we sleep. With two
 * extra decks the plain blocks then came slower than they were played, so we hurried again, and it never got out of that (26 December 2026:
 * 2183 late blocks in 18 s with a quarter of the core free). So at a mark we wait for the worker. After a start its sound is there once 40
 * blocks are made, then 512 frames every 8 blocks (COUNTED, -50 to +99 %). When it begins it sets a mark of its own, and all later ones
 * move with it: the last one before the 57th block is anywhere from the 50th on, and that one has to find the 1024.
 * With the ring nearly empty we do not wait: the plain way is the same place in the song. But never over to frames of the sound before */
#define ASKED 512
#define TO_GO 1024
#define FIRST 40
#define OVER  56
#define LONG  100                                /* ms: a start is not as we know it, then. Plain blocks can always be made */
#define PLACE(t, at) (*(volatile double *)(uintptr_t)(U32((t)->mgr, TSM_FGPR) + (at)))
static int mark(const struct xd_tempo *t) { return (int32_t)U32(U32(t->mgr, TSM_FGPR), FGPR_LEFT) <= 0; }
static int there(const struct xd_tempo *t) { double d = PLACE(t, FGPR_AIM) - PLACE(t, FGPR_BEGUN); return GET(t->stale) || !(d > -1 && d < 1) ? 0 : waiting(t->mgr); }
static int not_long(struct xd_tempo *t) { long now = xrr_now_ms(); if (!t->waits) t->waits = now ? now : 1; return now - t->waits < LONG; }
static int behind(struct xd_tempo *t)
{
    int real = way(t->mgr), need = real ? ASKED : t->plain > OVER - 8 ? TO_GO : t->plain > FIRST ? (t->plain - FIRST) * XD_BLOCK : 1;
    if (t->fresh || !mark(t) || (!real && t->plain < FIRST)) return 0;
    if ((real ? waiting(t->mgr) : there(t)) < need && !t->hurry && (not_long(t) || real)) return 1;
    t->waits = 0;
    if (!real && t->plain >= OVER - 8 && GET(t->stale)) PLACE(t, FGPR_AIM) = -1e12;         /* the same place again: the player's code would take the old frames for the new ones */
    return 0;
}
int xd_tempo_run(struct xd_tempo *t, xd_f2 *out)
{
    if (t->mt != 1) { xd_vary_run(t, out); return 1; }
    t->frac = 0;
    uint32_t f = U32(t->mgr, TSM_FGPR);
    int none = way(t->mgr) == 2 && !t->fresh && waiting(t->mgr) < XD_BLOCK;
    if (none ? !t->hurry && not_long(t) : behind(t)) {
        /* What was asked for may still lie here: the player's code hands it to the worker only if nobody holds the queue at
         * that moment, else with the next block. No block, no next time: silent for good (measured with the lock held 150 ms). */
        CALL(void (*)(uint32_t), A_TSM_EMIT)(t->mgr);
        return 0;
    }
    if (none) U32(f, FGPR_LEFT) = 0;             /* a hole otherwise, and nothing asked for, so more of them: as a mark it begins anew */
    t->pos = CALL(int32_t (*)(uint32_t, int32_t, xd_f2 *, int32_t, int32_t), A_TSM_OPERATE)(t->mgr, t->pos, out, XD_BLOCK, t->pos);
    if (!way(t->mgr) && U32(f, FGPR_PLAIN) == OVER * XD_BLOCK - XD_BLOCK) {             /* it began (anew), and the worker does not know yet */
        t->plain = 0; t->waits = 0; SET(t->stale, waiting(t->mgr) > 0);
        if (!t->fresh) __atomic_add_fetch(&t->anew, 1, __ATOMIC_RELAXED);
    }
    t->fresh = 0;
    CALL(void (*)(uint32_t), A_TSM_EMIT)(t->mgr);
    if (way(t->mgr) != 2) t->plain++;
    return 1;
}
