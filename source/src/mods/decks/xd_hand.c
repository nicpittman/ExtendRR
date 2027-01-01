/* xd_hand.c -- ExtendRR, extra decks: the hand on the record. While the wheel leads, the song runs as fast as it is turned, both ways.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The blocks are made ahead as ever, by the same thread, so the audio thread copies, filters and adds as before. Two things differ:
 *   Few blocks wait, 12 and not 96, or the hand would be heard 139 ms late. Those that are made already beyond them are taken back when the
 * hand comes: without Master Tempo the sound goes on in the very sample where it was; Master Tempo's own blocks are faded over in 5.8 ms.
 * If the audio thread found none, 4 more wait from then on, 40 at most. A block that is missing here is no lateness for the guard (dc_guard.c).
 *   The speed goes evenly from one value to the next within a block, so no turn of the wheel is a step. How loud it is follows the speed as on
 * the player: standing is silence, half the song's speed is nearly all of it. Master Tempo is off meanwhile, as there.
 * What is not decoded cannot be heard: then it comes to a stand within a block, and goes on once it is there. Behind the place lie 3 s in a song that has
 * played for so long (XD_BACK), and while the hand is on it the decoder keeps two there (dec_back, xd_load.c).
 * When the hand has gone and the song's speed is there, the ring fills up again, and after that Master Tempo comes back.
 */
#include "xd_int.h"
#include <arm_neon.h>

#define FEW   12u
#define MORE  4u
#define MANY  40u
#define TAIL  40                                 /* as in xd_hop.c: what xd_vary.c reads past a place */
#define US    1451                               /* a block */
enum { NO_HAND, LEADS, FILLS };                  /* xd_hand.on */

/* ---- the order: one word, so nobody waits for anybody ---- */
#define ON    0x80000000u
#define MS(a) ((int)((a) >> 14 & 0x3fff))
#define TO(a) ((float)((int)((a) & 0x3fff) - 8192) / 1000.f)
static uint32_t order(const struct xd_deck *k) { return __atomic_load_n(&k->w.ask, __ATOMIC_ACQUIRE); }
int xd_wheel(int x, int on, float speed, int ms)
{
    struct xd_deck *k = xd_hop_deck(x);
    if (!k) return XD_W_OFF;
    if (on && (!k->play || !k->song || __atomic_load_n(&k->hold.on, __ATOMIC_ACQUIRE))) return XD_W_BUSY;          /* the emergency loop has to let go first */
    int v = (int)((speed > XD_FASTEST ? XD_FASTEST : speed < -XD_FASTEST ? -XD_FASTEST : speed) * 1000.f), t = ms < 0 ? 0 : ms > 10000 ? 10000 : ms;
    if (!on && !(order(k) & ON)) return XD_OK;               /* it is over, or on its way out: with the time that was asked for first */
    __atomic_store_n(&k->w.ask, (on ? ON : 0) | (uint32_t)t << 14 | (uint32_t)((on ? v : 0) + 8192), __ATOMIC_RELEASE);
    return XD_OK;
}
int xd_wheel_leads(int x) { const struct xd_deck *k = xd_hop_deck(x); return k && k->play && (order(k) & ON || __atomic_load_n(&k->w.on, __ATOMIC_ACQUIRE) == LEADS); }
void xd_wheel_look(int x, uint32_t *missing, int *ahead) { const struct xd_deck *k = xd_hop_deck(x); *missing = k ? k->w.rough : 0; *ahead = k ? (int)k->w.few : 0; }

/* ---- the thread that works ahead ---- */
int xd_hand_wants(const struct xd_deck *k) { return k->w.on == LEADS || order(k) & ON; }
static float song_speed(const struct xd_deck *k) { int32_t v = k->tempo + k->bend; return 1.f + (float)(v > 100000 ? 100000 : v < -99000 ? -99000 : v) / 100000.f; }
/* The hand has come: only so many blocks are left as have to be */
static void hand_on(struct xd_deck *k)
{
    struct xd_hand *w = &k->w; uint32_t in = k->in; const int mt = k->t.mt == 1; int32_t late = mt ? (int32_t)((int64_t)TSM_MT_LATE * k->tempo / 100000) : 0;
    if (w->few < FEW) w->few = FEW; else if (w->few > FEW) w->few--;
    w->v = song_speed(k); w->fade = 0; w->seen = w->rough;
    __atomic_store_n(&w->on, LEADS, __ATOMIC_SEQ_CST);       /* before a block goes: from now on few are no fault */
    uint32_t at = __atomic_load_n(&k->out, __ATOMIC_ACQUIRE) + w->few; const struct xd_block *b = &k->ring[at % XD_AHEAD];
    if ((int32_t)(in - at) > 0 && b->turn == k->turn) {
        __atomic_store_n(&k->in, at, __ATOMIC_SEQ_CST);
        if ((int32_t)(__atomic_load_n(&k->out, __ATOMIC_SEQ_CST) - at) >= 0) __atomic_store_n(&k->in, in, __ATOMIC_SEQ_CST);       /* this thread stood still so long: they are played as they are */
        else {
            k->t.pos = b->v - (b->plain ? 0 : late); k->t.frac = b->plain ? b->frac : 0;
            if (!b->plain) for (uint32_t i = 0; i < XD_HAND_FADE && (int32_t)(in - at - i) > 0; i++) { memcpy(w->was[i], k->ring[(at + i) % XD_AHEAD].s, sizeof w->was[i]); w->fade++; }
        }
    } else if (mt) k->t.pos -= late;
    k->made_all = 0;
    xd_tempo_set(&k->t, w->v, 0);
}
static void finish(struct xd_deck *k, int how)
{
    xd_hop_lock(k); k->h.read_to = k->t.pos + TAIL; xd_hop_unlock(k);        /* what was read beyond that is in no block */
    __atomic_store_n(&k->w.on, how, __ATOMIC_SEQ_CST);
}
/* The player's own curve. From the song's speed on: all of it */
float xd_hand_loud(float v)
{
    if (v < 0) v = -v;
    return v >= 1.f ? 1.f : v < 0.2835f ? 18.165f * v * v * (1.f - 2.f * v) : 1.f - (1.f - v) * (1.f - v) * (1.f - v);
}
static void loud(xd_f2 *x, float a, float b)     /* from a to b, evenly */
{
    if (a == 1.f && b == 1.f) return;
    float d = (b - a) / XD_BLOCK; float32x4_t g = { a + d * .5f, a + d * .5f, a + d * 1.5f, a + d * 1.5f }, s = vdupq_n_f32(2 * d);
    for (int i = 0; i < XD_BLOCK; i += 2, g = vaddq_f32(g, s)) vst1q_f32(&x[i].l, vmulq_f32(vld1q_f32(&x[i].l), g));
}
static void over_from(struct xd_hand *w, xd_f2 *x)    /* Master Tempo's sound goes over into the plain one */
{
    int n = XD_HAND_FADE - w->fade; const xd_f2 *o = w->was[n];
    for (int i = 0; i < XD_BLOCK; i++) { float g = ((float)(n * XD_BLOCK + i) + .5f) / (XD_HAND_FADE * XD_BLOCK); x[i].l = o[i].l + (x[i].l - o[i].l) * g; x[i].r = o[i].r + (x[i].r - o[i].r) * g; }
    w->fade--;
}
static float toward(float v, float to, float by) { return v < to - by ? v + by : v > to + by ? v - by : to; }
/* The song is decoded where a block from v0 to v1 goes, and does not end there, and there is half a block more to come to a stand in: so that is always possible */
#define WAY (XD_BLOCK * 3 / 2)
static int can(struct xd_deck *k, float v0, float v1)
{
    float lo = v0 < v1 ? v0 : v1, hi = v0 < v1 ? v1 : v0; int32_t pos = k->t.pos, a = lo < 0 ? (int32_t)(lo * WAY) : 0, b = hi > 0 ? (int32_t)(hi * WAY) : 0, here = xd_hop_at(k, pos);
    if (a < 0 && here + a < 0) return 0;
    if (b > 0 && k->len && here + b + TAIL >= (int32_t)k->len) return 0;
    return xd_hop_has(k, pos + a - TAIL, pos + b + TAIL);
}
/* Instead of make_ahead(), as long as it leads. How long to wait before the next look, in microseconds */
unsigned xd_hand_ahead(struct xd_deck *k)
{
    struct xd_hand *w = &k->w;
    if (w->on != LEADS) hand_on(k);
    xd_hop_step(k);                              /* what the line does not need any more */
    if (w->rough != w->seen) { w->seen = w->rough; if (w->few < MANY) w->few += MORE; }
    for (int n = 0; n < 8; n++) {
        uint32_t a = order(k); float song = song_speed(k), v0 = w->v, v1; int over = !(a & ON), ms = MS(a);
        if (!k->play) { __atomic_store_n(&w->ask, 0, __ATOMIC_RELEASE); finish(k, NO_HAND); return 0; }
        if (k->in - __atomic_load_n(&k->out, __ATOMIC_ACQUIRE) >= w->few) return 500;
        v1 = toward(v0, over ? song : TO(a), ms ? song * US / (1000.f * (float)ms) : 100.f);
        int32_t pos = k->t.pos, here = xd_hop_at(k, pos);
        __atomic_store_n(&k->place, xd_hop_place(k, pos), __ATOMIC_RELEASE);
        struct xd_block *b = &k->ring[k->in % XD_AHEAD]; b->frac = k->t.frac;
        if (!can(k, v0, v1)) {                   /* not decoded yet, or the song begins or ends here */
            if (v0 == 0 && over && k->len && here + 2 * (WAY + TAIL) >= (int32_t)k->len) { finish(k, FILLS); return 0; }           /* its end: that is the usual way's */
            v1 = 0;
        }
        if (v0 == 0 && v1 == 0) memset(b->s, 0, sizeof b->s);
        else { xd_vary_way(&k->t, b->s, v0, v1); loud(b->s, xd_hand_loud(v0), xd_hand_loud(v1)); }
        w->v = v1;
        if (w->fade) over_from(w, b->s);
        b->pos = here; b->v = pos; b->plain = 1; b->turn = k->turn; b->next = xd_hop_at(k, k->t.pos);
        __atomic_store_n(&k->in, k->in + 1, __ATOMIC_RELEASE);
        if (over && w->v == song) { finish(k, FILLS); return 0; }
    }
    return 0;
}
/* After it, in the usual way: 1 = Master Tempo has to wait until the ring is full again: it needs all of that to begin */
int xd_hand_fills(struct xd_deck *k)
{
    if (k->w.on != FILLS) return 0;
    if (k->in - __atomic_load_n(&k->out, __ATOMIC_ACQUIRE) < XD_AHEAD - 4 && k->play && !k->made_all) return 1;
    __atomic_store_n(&k->w.on, NO_HAND, __ATOMIC_SEQ_CST);
    return 0;
}
