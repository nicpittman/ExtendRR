/* xd_engine.c -- ExtendRR: extra decks 3 and 4, their commands, the thread that works ahead, the audio thread's part.
 * See xd_int.h for the whole way, decks.h for the outside.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The hook here, in MasterOutChannel::update, calls the player's function with what it got and writes to nothing of the
 * player's. Without xd_ways() (xd_out.c) that is the only one: the blocks are made, filtered, added up into a number and
 * thrown away, for the test (src/mods/decktest). xd_give says XD_W_NOT_YET.
 */
#include "xd_int.h"
#include <arm_neon.h>
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../../ask/dc_sign.h"
#include "../../ask/busy.h"


struct xd_deck xd_deck[XD_MAX];
pthread_mutex_t xd_m = PTHREAD_MUTEX_INITIALIZER;
volatile unsigned xd_run;
volatile int xd_threads;
static volatile int g_decks;
static unsigned g_runs, g_gen;

static int64_t clock_us(int which) { struct { int32_t sec, nsec; } t = { 0, 0 }; syscall(263, which, &t); return (int64_t)t.sec * 1000000 + t.nsec / 1000; }
int64_t xd_clock(void) { return clock_us(1 /* CLOCK_MONOTONIC */); }
long xd_us(void) { return (long)xd_clock(); }

/* ------------------------------ working ahead ---------------------------- */
#define NEEDS_BEFORE 8000                        /* sound that has to be in the window around a block: Master Tempo compares over this much (measured, see the probe) */
#define NEEDS_AFTER  16384
#define HURRY        12                          /* blocks, 17 ms: with fewer in the ring nobody waits for Master Tempo */
void xd_new_place(struct xd_deck *k, int32_t pos)
{
    xd_tempo_new_song(&k->t);
    k->t.pos = pos; k->made_all = k->ended = 0;
    __atomic_store_n(&k->place, pos, __ATOMIC_RELEASE);
    __atomic_add_fetch(&k->turn, 1, __ATOMIC_SEQ_CST);
    xd_hop_new_place(k);
}
/* Ready to play: half of the ring is made and 4 s are decoded after it, or all of the song; less would run dry at once on a slow stick */
static void look_ready(struct xd_deck *k)
{
    int32_t to = (int32_t)__atomic_load_n(&k->to, __ATOMIC_ACQUIRE);
    int all = k->len && to >= (int32_t)k->len;
    /* A growing FLAC advertises frames whose bytes have not arrived yet.
     * Its end counts only once the decoder has actually reached it. */
    if (__atomic_load_n(&k->partial_flac, __ATOMIC_ACQUIRE)) all = 0;
    if (k->ready_ms || k->why || !(k->made_all || (k->in - k->out >= XD_AHEAD / 2 && (all || to - k->place >= 4 * XD_RATE)))) return;
    long ms = xrr_now_ms() - k->t0;
    __atomic_store_n(&k->ready_ms, ms > 0 ? (uint32_t)ms : 1, __ATOMIC_RELEASE);
}
/* Fills the ring. How long to wait before the next look, in microseconds */
static unsigned make_ahead(struct xd_deck *k)
{
    uint32_t song = __atomic_load_n(&k->song, __ATOMIC_ACQUIRE);
    if (!song || !k->t.mgr) { if (k->t_song) { __atomic_add_fetch(&k->turn, 1, __ATOMIC_SEQ_CST); xd_hop_gone(k); __atomic_store_n(&k->t_song, 0, __ATOMIC_RELEASE); } return 10000; }
    const int changed = song != k->t_song;
    if (changed) {
        /* Announce the reader before checking that the decoder still owns
         * this song. A CLOSE may have arrived since the first load above. */
        __atomic_store_n(&k->t_song, song, __ATOMIC_SEQ_CST);
        if (__atomic_load_n(&k->song, __ATOMIC_SEQ_CST) != song) {
            __atomic_store_n(&k->t_song, 0, __ATOMIC_RELEASE);
            return 1000;
        }
        k->ready_ms = 0;
    }
    uint32_t go = k->go_n;
    long now = xrr_now_ms();
    if (changed || k->went != go) {
        k->hurries = !changed && now - k->went_ms < 200;
        k->went_ms = now;
        xd_new_place(k, k->go);
        __atomic_store_n(&k->went, go, __ATOMIC_RELEASE);
    }
    look_ready(k); xd_hold_ahead(k);
    if (xd_hand_wants(k)) return xd_hand_ahead(k);
    const int no_mt = xd_hand_fills(k);
    unsigned full = xd_hop_step(k) ? 2000 : 10000;
    uint32_t most = XD_AHEAD;                    /* it stands and place follows place, 16 a second: a sixth of the ring each, for nobody hears it, and the views stood still for a second; the rest when it stops */
    if (k->hurries && !k->play && now - k->went_ms < 120) { most = XD_AHEAD / 6; full = 5000; }
    for (int n = 0; n < 8; n++) {
        uint32_t has = k->in - __atomic_load_n(&k->out, __ATOMIC_ACQUIRE);
        if (has >= most || k->made_all) return full;
        int32_t pos = k->t.pos, here = xd_hop_at(k, pos);    /* the line's, the song's: xd_hop.c */
        __atomic_store_n(&k->place, xd_hop_place(k, pos), __ATOMIC_RELEASE);  /* what is behind it was read: the decoder may write there */
        if ((k->len && here >= (int32_t)k->len) || (k->why && !xd_hop_has(k, pos, pos + 256))) { k->made_all = 1; return full; }
        if (!xd_hop_has(k, pos - NEEDS_BEFORE, pos + NEEDS_AFTER) && !k->why) return full < 3000 ? full : 3000;
        int32_t v = k->tempo + k->bend;
        xd_tempo_set(&k->t, 1.f + (float)(v > 100000 ? 100000 : v < -99000 ? -99000 : v) / 100000.f, k->mt && !no_mt);
        struct xd_block *b = &k->ring[k->in % XD_AHEAD];
        b->frac = k->t.frac;
        k->t.hurry = has < HURRY;
        if (!xd_tempo_run(&k->t, b->s)) return 1000;          /* its worker gets its turn */
        b->pos = here; b->v = pos; b->plain = k->t.mt != 1; b->turn = k->turn;
        b->next = xd_hop_at(k, pos + XD_BLOCK + (int32_t)((int64_t)XD_BLOCK * v / 100000));
        __atomic_store_n(&k->in, k->in + 1, __ATOMIC_RELEASE);
    }
    return 0;
}
/* The longest time it stood, for the log. One writes, one reads: g_stood_n is odd while it is written, and the reader counts g_stood_seen */
static struct xd_stood g_stood; static unsigned g_stood_n, g_stood_seen;
#define EACH(to, from) do { PUT(to, from, us); PUT(to, from, own); PUT(to, from, line); PUT(to, from, woke); PUT(to, from, by); } while (0)
#define PUT(to, from, m) __atomic_store_n(&(to).m, __atomic_load_n(&(from).m, __ATOMIC_RELAXED), __ATOMIC_RELAXED)
static void stood(struct xd_stood s)
{
    static unsigned seen; unsigned now = __atomic_load_n(&g_stood_seen, __ATOMIC_ACQUIRE);
    if (now == seen && s.us <= g_stood.us) return;
    seen = now;
    __atomic_add_fetch(&g_stood_n, 1, __ATOMIC_SEQ_CST); EACH(g_stood, s); __atomic_add_fetch(&g_stood_n, 1, __ATOMIC_SEQ_CST);
}
static struct xd_stood stood_look(void)
{
    struct xd_stood s = { 0, 0, 0, 0, NULL }; static unsigned was; unsigned n = __atomic_load_n(&g_stood_n, __ATOMIC_SEQ_CST);
    if (n & 1 || n == was) return s;             /* nothing new, or just now: the next look has it */
    EACH(s, g_stood); __atomic_thread_fence(__ATOMIC_SEQ_CST);
    if (__atomic_load_n(&g_stood_n, __ATOMIC_SEQ_CST) != n) return (struct xd_stood){ 0, 0, 0, 0, NULL };
    was = n; __atomic_add_fetch(&g_stood_seen, 1, __ATOMIC_SEQ_CST);
    return s;
}
static void *ahead_thread(void *run)
{
    xrr_thread_tag("xd_ahead", "xrr_xd");
    struct xd_self me = { 0, 0 };
    uint32_t own = 0, woke = 0; long at = 0; unsigned slept = 0;
    xd_worker_prio();
    for (int x = 0; x < XD_MAX; x++) xd_deck[x].t.owner = pthread_self();
    while (__atomic_load_n(&xd_run, __ATOMIC_ACQUIRE) == (unsigned)(uintptr_t)run) {
        unsigned wait = 10000; long now = xd_us();
        xd_power_mine(XD_C_AHEAD, &me);
        if (at) { struct xd_stood s = { (uint32_t)(now - at) - slept, me.us - own, 0, woke, NULL }; s.line = xd_hop_waited(&s.by); stood(s); }
        at = now; own = me.us;
        for (int x = 0; x < g_decks; x++) {
            struct xd_deck *k = &xd_deck[x];
            if (!k->t.mgr && !k->why) { k->t.read = xd_hop_read; k->t.length = xd_hop_length; k->t.who = k; if (xd_tempo_make(&k->t)) k->why = XD_W_MEMORY; }
            unsigned w = make_ahead(k);
            if (w < wait) wait = w;
        }
        slept = wait; woke = 0;
        if (wait) { long t = xd_us(); usleep(wait); woke = (uint32_t)(xd_us() - t); woke = woke > wait ? woke - wait : 0; }
    }
    __atomic_sub_fetch(&xd_threads, 1, __ATOMIC_SEQ_CST);
    return NULL;
}

/* ------------------------------- audio thread ---------------------------- */
static volatile struct xd_diag g_now;                     /* the sums only grow; the extremes are taken away by xd_look */
static volatile long g_last, g_work;            /* the last block: when, and the thread's own processor time then */
static volatile unsigned g_left;                 /* counts the audio thread out of here */
static volatile uint32_t g_watch[2];             /* the real decks' tempo managers, looked at by xd_real_deck */

/* A start. Master Tempo begins anew at each new place, and on the player the first blocks then come a little slower than they are
 * played (24 December 2026: deck 3 was stopped as "could not keep up" 0.2 to 0.3 s after PLAY, unheard, with half the processor
 * free). So what is missing before the first block that is heard is no lateness, and one that is to be heard at once waits until
 * FILLED blocks are there. Not for ever: more than START_MOST missing in one start is a fault as any other */
#define FILLED     (XD_AHEAD / 2)
#define START_MOST 690                           /* blocks: a second */
static void take(struct xd_deck *k)
{
    xd_f2 *x = k->now; int some = 0, there = __atomic_load_n(&k->went, __ATOMIC_ACQUIRE) == k->go_n;          /* before turn: new_place counts that first */
    uint32_t in = __atomic_load_n(&k->in, __ATOMIC_ACQUIRE), out = k->out, turn = __atomic_load_n(&k->turn, __ATOMIC_ACQUIRE);
    int play = k->play;
    if ((int32_t)(in - out) < 0) in = out;                    /* blocks are taken back for a jump just now (xd_hop.c) */
    const struct xd_block *old = out != in && k->ring[out % XD_AHEAD].turn == k->heard_turn ? &k->ring[out % XD_AHEAD] : NULL;       /* nobody writes there before out has gone on */
    while (out != in && k->ring[out % XD_AHEAD].turn != turn) out++;
    const int held = xd_hold_take(k, &out, in, turn, there);
    if (held) {                                  /* the emergency loop */
        const int on = play && held == 1;
        some = 1; k->peak = xd_peak(x); xd_eq_run(&k->eq, x); xd_gain_run(&k->gain, on ? k->vol : 0.f, x); xd_bound(x);
        k->runs = on; g_now.blocks++;
    } else if (k->runs && k->heard_turn != turn && k->t_song) {          /* the new place was ready before the old one was silent (CUE is let go): the old one fades out, and of the new one nothing is heard or used up */
        if (old) { memcpy(x, old->s, sizeof k->now); some = 1; xd_eq_run(&k->eq, x); xd_gain_run(&k->gain, 0.f, x); xd_bound(x); }
        k->gain = 0; k->runs = 0;
    } else if ((play || k->runs) && k->t_song) {
        uint32_t left = there || k->runs ? in - out : 0;         /* it begins at another place: nothing of the old one */
        if (k->start != turn) { k->start = turn; k->missed = 0; }
        int fills = play && k->vol > 0 && k->heard_turn != turn && left < (k->w.on ? k->w.few / 2 : FILLED) && !k->made_all && k->missed < START_MOST;
        if (left && !fills) {
            const struct xd_block *b = &k->ring[out % XD_AHEAD];
            memcpy(x, b->s, sizeof k->now); some = 1; xd_hold_keep(k, b, k->heard_turn != turn);
            k->peak = xd_peak(x);
            xd_eq_run(&k->eq, x);
            xd_gain_run(&k->gain, play ? k->vol : 0.f, x);
            xd_bound(x);
            uint32x4_t s = vdupq_n_u32(0);
            for (int i = 0; i < XD_BLOCK; i += 2) s = vaddq_u32(s, vreinterpretq_u32_f32(vld1q_f32(&x[i].l)));
            g_now.sum += vgetq_lane_u32(s, 0) + vgetq_lane_u32(s, 1) + vgetq_lane_u32(s, 2) + vgetq_lane_u32(s, 3);
            k->heard = b->pos; k->heard_next = b->next; k->heard_v = b->v; k->heard_turn = turn; k->runs = play; out++; if (play && k->vol > 0) k->opened = turn;
            g_now.blocks++; if (left - 1 < g_now.least && !k->w.on) g_now.least = left - 1;
        } else {
            k->gain = 0;
            if (!there) { }                                   /* it is on its way to another place */
            else if (k->made_all) { k->play = k->runs = 0; k->ended = 1; }
            else if (k->opened != turn && k->missed < START_MOST) { k->missed++; g_now.unheard++; }
            else if (k->w.on) k->w.rough++;                   /* the wheel leads and few blocks are kept ahead (xd_hand.c) */
            else { g_now.late++; g_now.late_of[k - xd_deck]++; g_now.least = 0; }
        }
    } else if (out != in) { const struct xd_block *b = &k->ring[out % XD_AHEAD]; k->heard = b->pos; k->heard_next = b->next; k->heard_v = b->v; }          /* it stands here */
    if (!some && k->sounds) memset(x, 0, sizeof k->now);
    k->sounds = some;
    __atomic_store_n(&k->out, out, __ATOMIC_RELEASE);
}
void xd_take_all(void)
{
    long t = xd_us(); int n = __atomic_load_n(&g_decks, __ATOMIC_ACQUIRE);
    for (int x = 0; x < XD_MAX; x++) if (x < n) take(&xd_deck[x]); else if (xd_deck[x].sounds) { memset(xd_deck[x].now, 0, sizeof xd_deck[x].now); xd_deck[x].sounds = 0; }
    uint32_t us = (uint32_t)(xd_us() - t);
    g_now.cost_us += us; if (us > g_now.most_us) g_now.most_us = us;
    xd_power_audio(us);
    if (__atomic_load_n(&xrr_span_users, __ATOMIC_RELAXED) > 0) xrr_span_put(SP_DECKS, us, 0);
    __atomic_store_n(&g_left, g_left + 1, __ATOMIC_RELEASE);          /* here too: when the hooks go, the last round can end in a channel, with no h_master() after it */
}
static void h_master(void *self, int frames)
{
    long t0 = xd_us(), w0 = (long)clock_us(3 /* CLOCK_THREAD_CPUTIME_ID */);
    if (g_last) {
        uint32_t work = (uint32_t)(w0 - g_work);
        g_now.work_us += work; if (work > g_now.work_most_us) g_now.work_most_us = work;
        uint32_t gap = (uint32_t)(t0 - g_last);
        if (gap > g_now.gap_us) g_now.gap_us = gap;
        if (gap > 2000) g_now.gaps[gap > 5800 ? 3 : gap > 2900 ? 2 : gap > 2400 ? 1 : 0]++;
    }
    g_last = t0; g_work = w0; g_now.calls++;
    xd_f2 own[XD_BLOCK]; int added = frames == XD_BLOCK && xd_ways_in() & XD_MIX ? xd_join(self, own) : 0;
    CALL(void (*)(void *, int), A_MASTERCH_UPDATE)(self, frames);
    if (added) xd_join_back(self, own);
    for (int d = 0; d < 2; d++) {
        uint32_t m = g_watch[d], n;
        if (m && U32(U32(m, TSM_FGPR), FGPR_WAY) == 2 && (n = U32(U32(U32(m, TSM_FGPR), FGPR_RING), FGPR_RING_WAITING)) < g_now.tempo_least[d]) g_now.tempo_least[d] = n;
    }
    if (frames == XD_BLOCK) xd_round_over();
    __atomic_store_n(&g_left, g_left + 1, __ATOMIC_RELEASE);
}

/* -------------------------------- on and off ----------------------------- */
static int room_for(struct xd_deck *k)
{
    if (!k->win) { void *p = mmap(NULL, XD_WIN * sizeof *k->win, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (p != MAP_FAILED) k->win = p; }
    if (!k->ring) k->ring = calloc(XD_AHEAD, sizeof *k->ring);
    return k->win && k->ring;
}
static void clear(struct xd_deck *k)
{
    if (!g_runs) k->f.fd = -1;
    memset(&k->i, 0, sizeof k->i);
    k->play = k->runs = k->ended = k->made_all = 0; k->tempo = k->bend = k->go = 0; k->mt = 1; k->why = XD_OK;
    k->in = k->out = k->from = k->to = k->t_song = 0; k->where = 0; k->gain = k->fader = 0; k->vol = 1; k->squeezed = 1000; k->heard = k->heard_next = k->heard_v = k->place = 0;
    xd_hop_clear(k); xd_hold_clear(k); memset(&k->w, 0, sizeof k->w);
    memset(&k->eq, 0, sizeof k->eq);
    k->i.volume = k->i.bass = k->i.mid = k->i.high = 1; k->i.master_tempo = 1;
}
int xd_count(void) { return g_decks; }
static int g_hooked;                             /* the hook in the master's update is in */
static int g_held;                               /* bits of XD_BY_ */
void xd_busy(int who, int on) { if (on) __atomic_fetch_or(&g_held, who, __ATOMIC_SEQ_CST); else __atomic_fetch_and(&g_held, ~who, __ATOMIC_SEQ_CST); }
int xrr_xd_in_use(void)
{
    if (__atomic_load_n(&g_held, __ATOMIC_SEQ_CST)) return 1;
    for (int x = 0, n = xd_run ? __atomic_load_n(&g_decks, __ATOMIC_ACQUIRE) : 0; x < n; x++) {       /* in the order a load goes through them */
        if (__atomic_load_n(&xd_deck[x].want, __ATOMIC_ACQUIRE) == 1 || __atomic_load_n(&xd_deck[x].opens, __ATOMIC_ACQUIRE)) return 1;
        if (__atomic_load_n(&xd_deck[x].phase, __ATOMIC_ACQUIRE) != XD_P_NONE) return 1;
    }
    return 0;
}
int xd_start(int decks)
{
    static const xrr_patch IN = { MASTERCH_SLOT_UPDATE, A_MASTERCH_UPDATE, h_master, "extra decks: MasterOutChannel::update" };
    if (decks < 0 || decks > XD_MAX) return XD_W_RANGE;
    if (!decks) {
        xrr_patch out = { MASTERCH_SLOT_UPDATE, (uint32_t)(uintptr_t)h_master, (void *)(uintptr_t)A_MASTERCH_UPDATE, "extra decks: back to stock" };
        g_decks = 0; g_watch[0] = g_watch[1] = 0;
        __atomic_store_n(&xd_run, 0, __ATOMIC_RELEASE);
        for (int x = 0; x < XD_MAX; x++) xd_dec_end(&xd_deck[x]);
        if (!g_hooked) return XD_OK;
        if (xd_ways(0) || xrr_patch_all(&out, 1)) return XD_W_BUSY;
        g_hooked = 0;
        return XD_OK;
    }
    if (!xd_run && __atomic_load_n(&xd_threads, __ATOMIC_ACQUIRE)) return XD_W_BUSY;
    for (int x = 0; x < decks; x++) {
        if (!room_for(&xd_deck[x])) return XD_W_MEMORY;
    }
    if (xd_run) { __atomic_store_n(&g_decks, decks, __ATOMIC_RELEASE); return XD_OK; }
    (void)__atomic_load_n(&g_left, __ATOMIC_ACQUIRE);
    if (!xd_tempo_known() || *(volatile uint32_t *)(uintptr_t)A_MASTERCH_UPDATE != MASTERCH_UPDATE_W0) return XD_W_OFF;
    for (int x = 0; x < XD_MAX; x++) clear(&xd_deck[x]);
    g_now = (struct xd_diag){ 0 }; g_now.least = XD_AHEAD; g_now.tempo_least[0] = g_now.tempo_least[1] = UINT32_MAX; g_last = 0;
    if (!g_hooked && xrr_patch_all(&IN, 1)) return XD_W_OFF;
    g_hooked = 1;
    unsigned run = ++g_runs;
    static void *(*const T[3])(void *) = { ahead_thread, xd_dec_thread, xd_read_thread };
    __atomic_store_n(&xd_run, run, __ATOMIC_RELEASE);
    __atomic_store_n(&xd_threads, 3, __ATOMIC_RELEASE);
    __atomic_store_n(&g_decks, decks, __ATOMIC_RELEASE);
    pthread_attr_t a; int bad = 0;
    pthread_attr_init(&a); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&a, 256 * 1024);
    for (int i = 0; i < 3; i++) { pthread_t t; if (pthread_create(&t, &a, T[i], (void *)(uintptr_t)run)) { bad = 1; __atomic_sub_fetch(&xd_threads, 1, __ATOMIC_SEQ_CST); } }
    pthread_attr_destroy(&a);
    if (bad) { xd_start(0); return XD_W_MEMORY; }
    return XD_OK;
}

XRR_MAY_LACK(xrr_movie_on);                /* ../movies: a film is on the screen, or on its way there */
static int g_four;
int xrr_deck4_on(void) { return __atomic_load_n(&g_four, __ATOMIC_SEQ_CST); }
int xrr_vj_four_playing(void)
{
    /* The Deck test deliberately measures the heavy picture with all four playing. */
    if (__atomic_load_n(&g_held, __ATOMIC_ACQUIRE) & XD_BY_TEST) return 0;
    if (!xrr_deck4_on() || !xd_deck[0].play || !xd_deck[1].play) return 0;
    return rrp_deck_may_play(0) && rrp_deck_may_play(1);
}
const char *xd_four(int on)
{
    __atomic_store_n(&g_four, !!on, __ATOMIC_SEQ_CST);       /* before we look: a film cannot open meanwhile */
    const char *why = !on ? NULL : xrr_movie_on && xrr_movie_on() ? "NOT WITH A FILM: END IT FIRST" : NULL;
    if (why) __atomic_store_n(&g_four, 0, __ATOMIC_SEQ_CST);
    return why;
}

/* -------------------------------- commands ------------------------------- */
static struct xd_deck *deck(int x) { return x >= 0 && x < g_decks && xd_run ? &xd_deck[x] : NULL; }
struct xd_deck *xd_hop_deck(int x) { return deck(x); }
#define DECK(k, x) struct xd_deck *k = deck(x); if (!k) return XD_W_OFF
static int in_a_place(int x) { return xd_seat(0) == x + 1 || xd_seat(1) == x + 1; }
int xd_load_song(int x, const char *path, const struct xd_info *about)
{
    DECK(k, x);
    if (!path || !path[0] || strlen(path) >= sizeof k->path) return XD_W_NO_SONG;
    if (k->play && in_a_place(x)) return XD_W_BUSY;
    k->play = 0; k->fader = 0;
    pthread_mutex_lock(&xd_m);
    strcpy(k->path, path);
    k->i.file_type = RRP_FILE_UNKNOWN;
    k->i.kind = 0; k->i.id = 0; k->i.title[0] = k->i.artist[0] = k->i.anlz[0] = 0; k->i.bpm_x100 = 0; k->i.gen = ++g_gen;
    if (about) { k->i.kind = about->kind; k->i.id = about->id; k->i.bpm_x100 = about->bpm_x100; memcpy(k->i.title, about->title, sizeof k->i.title); memcpy(k->i.artist, about->artist, sizeof k->i.artist); memcpy(k->i.anlz, about->anlz, sizeof k->i.anlz); }
    k->t0 = xrr_now_ms(); k->go = 0; k->go_n++; k->left = 0; k->want = 1;
    pthread_mutex_unlock(&xd_m);
    xd_hop_forget(k, about ? about->bpm_x100 : 0);
    return XD_OK;
}
int xd_load_path(int x, const char *path) { return xd_load_song(x, path, NULL); }

/* Poll/worker only: one song's identity and source path under the same lock.
 * A LOAD or EJECT still pending cannot supply the bank for its old path. */
int xd_song_snapshot(int x, struct xd_info *info, char *path, size_t n)
{
    if (x < 0 || x >= XD_MAX || !info || !path || !n) return -1;
    struct xd_deck *k = deck(x);
    if (!k) { memset(info, 0, sizeof *info); return -1; }
    pthread_mutex_lock(&xd_m);
    *info = k->i; info->stick_goes = k->left != 0;
    const int want = k->want, opens = k->opens, phase = k->phase, why = k->why;
    const uint32_t song = __atomic_load_n(&k->song, __ATOMIC_ACQUIRE);
    const uint32_t ready_ms = __atomic_load_n(&k->ready_ms, __ATOMIC_ACQUIRE);
    const uint32_t size = k->f.size, got = k->f.got, to = k->to, len = k->len;
    const int play = k->play, ended = k->ended, where = k->where, mt = k->mt, tempo = k->tempo;
    const int32_t pos = k->heard, go = k->go;
    const uint32_t went = k->went, go_n = k->go_n;
    const float vol = k->vol, peak = k->peak;
    int rc = want || !k->path[0] || strlen(k->path) >= n ? -1 : 0;
    if (!rc) snprintf(path, n, "%s", k->path);
    else path[0] = 0;
    pthread_mutex_unlock(&xd_m);
    info->state = want == 1 || (opens && !want) ? XD_LOADING : !want && why && (!song || !ready_ms) ? XD_FAILED : phase == XD_P_CLOSE || phase == XD_P_CLOSED ? XD_LOADING :
                  phase == XD_P_NONE ? XD_EMPTY : !song || !ready_ms ? XD_LOADING : ended ? XD_ENDED : play ? XD_PLAYING : XD_READY;
    info->pos = info->state != XD_PLAYING && went != go_n ? go : pos;
    info->why = (uint8_t)why; info->out = (uint8_t)((where & XD_PHONES) | (xd_seat(0) == x + 1 ? XD_DECK1 : 0) | (xd_seat(1) == x + 1 ? XD_DECK2 : 0)); info->master_tempo = (uint8_t)mt;
    info->len = len; info->loaded = size ? (uint32_t)((uint64_t)got * 1000 / size) : 0;
    info->ahead = to > (uint32_t)(pos < 0 ? 0 : pos) ? to - (uint32_t)(pos < 0 ? 0 : pos) : 0;
    info->tempo = tempo; info->volume = vol; info->peak = play ? peak : 0;
    return rc;
}
/* Ten cache entries: CUE, hot A-H and the slip background. Missing entries
 * stay STC_NOCUE. Reading this never advances the slip background. */
int xd_song_cues(int x, uint32_t frame[XD_STEM_CUES])
{
    if (x < 0 || x >= XD_MAX || !frame) return -1;
    for (int c = 0; c < XD_STEM_CUES; c++) frame[c] = UINT32_MAX;
    struct xd_deck *k = xd_hop_deck(x);
    if (!k) return -1;
    if (xrr_deckc_cue) {
        int32_t cue;
        if (xrr_deckc_cue(x, &cue) && cue >= 0) frame[0] = (uint32_t)cue;
    }
    xd_hop_lock(k);
    for (int c = 0; c < XD_CUES; c++) if (k->h.c[c].set && k->h.c[c].at >= 0) frame[c + 1] = (uint32_t)k->h.c[c].at;
    if (xrr_deckc_slipping && xrr_deckc_slipping(x) && k->h.slip_v >= 0 && k->h.slip_r >= 0) {
        int64_t background = (int64_t)k->h.slip_r + k->heard_v - k->h.slip_v;
        if (background >= 0 && background <= UINT32_MAX) frame[XD_STEM_CUES - 1] = (uint32_t)background;
    }
    xd_hop_unlock(k);
    return 0;
}
int xd_eject(int x)
{
    DECK(k, x);
    k->play = 0;
    pthread_mutex_lock(&xd_m);
    k->want = 2;
    k->i.file_type = RRP_FILE_UNKNOWN;
    k->i.gen = ++g_gen;
    pthread_mutex_unlock(&xd_m);
    xd_hop_forget(k, 0);
    return XD_OK;
}
/* Another song or none is ordered, and the deck still has the old one: now neither PLAY nor a place counts. The old one would be heard, and the
 * new one start by itself */
static int leaving(struct xd_deck *k) { pthread_mutex_lock(&xd_m); int w = k->want; pthread_mutex_unlock(&xd_m); return w != 0; }
int xd_play(int x, int on)
{
    DECK(k, x);
    if (on && leaving(k)) return XD_W_BUSY;
    if (on && !k->song) return XD_W_NO_SONG;
    if (on) k->ended = 0;
    k->play = !!on;
    return XD_OK;
}
int xd_seek(int x, int32_t pos)
{
    DECK(k, x);
    if (leaving(k)) return XD_W_BUSY;
    if (k->len && pos >= (int32_t)k->len) return XD_W_RANGE;
    k->go = pos; __atomic_add_fetch(&k->go_n, 1, __ATOMIC_SEQ_CST);
    return XD_OK;
}
static int percent(volatile int32_t *to, int32_t v) { if (v <= -100000 || v > 100000) return XD_W_RANGE; *to = v; return XD_OK; }
int xd_bend(int x, int32_t v) { DECK(k, x); return percent(&k->bend, v); }
int xd_tempo(int x, int32_t v) { DECK(k, x); return percent(&k->tempo, v); }
int xd_master_tempo(int x, int on) { DECK(k, x); k->mt = !!on; return XD_OK; }
int xd_out(int x, int where)
{
    DECK(k, x);
    int places = !!(where & XD_MIX) + !!(where & XD_DECK1) + !!(where & XD_DECK2);
    if (places > 1) return XD_W_RANGE;
    if (where & ~xd_ways_in()) return XD_W_OFF;
    __atomic_store_n(&k->where, where, __ATOMIC_SEQ_CST);
    return XD_OK;
}
int xd_volume(int x, float v) { DECK(k, x); if (!(v >= 0 && v <= 4)) return XD_W_RANGE; k->vol = v; return XD_OK; }
int xd_fader(int x, float v) { DECK(k, x); if (!(v >= 0 && v <= 1)) return XD_W_RANGE; k->fader = v; return XD_OK; }
int xd_squeezed(int x) { return (unsigned)x < XD_MAX ? __atomic_exchange_n(&xd_deck[x].squeezed, 1000, __ATOMIC_SEQ_CST) : 1000; }
int xd_eq(int x, float bass, float mid, float high)
{
    DECK(k, x);
    float g[3] = { bass, mid, high };
    for (int i = 0; i < 3; i++) if (!(g[i] >= 0 && g[i] <= 2)) return XD_W_RANGE;
    pthread_mutex_lock(&xd_m);
    if (g[0] != k->i.bass || g[1] != k->i.mid || g[2] != k->i.high) { k->i.bass = g[0]; k->i.mid = g[1]; k->i.high = g[2]; xd_eq_set(&k->eq, g); }
    pthread_mutex_unlock(&xd_m);
    return XD_OK;
}
int xd_isolator(int x, int on) { DECK(k, x); __atomic_store_n(&k->eq.iso, on != 0, __ATOMIC_RELAXED); return XD_OK; }
int xd_where(int x, int32_t *pos)
{
    const struct xd_deck *k = deck(x);
    if (!k) return 0;
    *pos = k->heard_next;
    if (__atomic_load_n(&k->hold.on, __ATOMIC_ACQUIRE)) return k->play && __atomic_load_n(&k->went, __ATOMIC_ACQUIRE) == k->go_n;          /* the emergency loop: the place of what is heard, as in any loop */
    return k->play && k->runs && __atomic_load_n(&k->went, __ATOMIC_ACQUIRE) == k->go_n && k->heard_turn == __atomic_load_n(&k->turn, __ATOMIC_ACQUIRE);
}
int xd_give(int x, int to) { DECK(k, x); (void)k; (void)to; return XD_W_NOT_YET; }
int xd_get(int x, struct xd_info *o)
{
    char path[1];
    if (x < 0 || x >= XD_MAX || !o) return -1;
    /* One lock and one state calculation, also used by the stems worker.
     * A pending load/eject leaves no usable source path, but all public
     * state fields still come from the same coherent snapshot. */
    if (!deck(x)) { memset(o, 0, sizeof *o); return -1; }
    (void)xd_song_snapshot(x, o, path, sizeof path);
    return 0;
}

/* ------------------------------ for the test ----------------------------- */
#define PLENTY (10 * XD_RATE)                    /* a real deck's own reader stops at 17.4 s decoded and stays about there, so not that number */
/* Nothing is left to decode. The length in a file's header is not to the frame what comes out of it: on the player 0.1 s was too
 * little, and a song that was simply ending looked like a deck that starves. So 2 s, and the player's own remaining time as well */
#define NEAR_END (2 * XD_RATE)
/* For the log, once a minute and only if there is something to say */
static void tell(const struct xd_diag *o)
{
    static struct xd_stood most; static uint32_t anew[XD_MAX], late[XD_MAX]; static long said; long now = xrr_now_ms(); uint32_t some = 0;
    if (o->stood.us > most.us) most = o->stood;
    for (int x = 0; x < XD_MAX; x++) some |= (anew[x] += o->anew[x]) | (late[x] += o->late_of[x]);
    if (now - said < 60000) return;
    if (some || most.us > 20000) xrr_log("XD working ahead stood %u ms at most (own work %u, the song's line %u, had by %s, woke %u late); Master Tempo began anew by itself: deck 3 %u times, deck 4 %u; late blocks: deck 3 %u, deck 4 %u",
        (unsigned)most.us / 1000, (unsigned)most.own / 1000, (unsigned)most.line / 1000, most.by ? most.by : "nobody", (unsigned)most.woke / 1000, (unsigned)anew[0], (unsigned)anew[1], (unsigned)late[0], (unsigned)late[1]);
    said = now; most.us = 0; memset(anew, 0, sizeof anew); memset(late, 0, sizeof late);
}
void xd_look(struct xd_diag *o)
{
    static struct xd_diag was;
    struct xd_diag n;
    n = g_now;
    if (n.calls < was.calls) memset(&was, 0, sizeof was);    /* a new run */
    *o = n;
    o->blocks -= was.blocks; o->late -= was.late; o->unheard -= was.unheard; o->cost_us -= was.cost_us; o->work_us -= was.work_us; o->calls -= was.calls;
    for (int i = 0; i < 4; i++) o->gaps[i] -= was.gaps[i];
    static uint32_t anew[XD_MAX];                /* these are counted on for as long as the player is on */
    for (int x = 0; x < XD_MAX; x++) { uint32_t a = __atomic_load_n(&xd_deck[x].t.anew, __ATOMIC_RELAXED); o->late_of[x] -= was.late_of[x]; o->anew[x] = a - anew[x]; anew[x] = a; }
    o->stood = stood_look(); tell(o);
    was = n;
    o->least = __atomic_exchange_n(&g_now.least, XD_AHEAD, __ATOMIC_RELAXED);
    o->most_us = __atomic_exchange_n(&g_now.most_us, 0, __ATOMIC_RELAXED);
    o->work_most_us = __atomic_exchange_n(&g_now.work_most_us, 0, __ATOMIC_RELAXED);
    o->gap_us = __atomic_exchange_n(&g_now.gap_us, 0, __ATOMIC_RELAXED);
    for (int d = 0; d < 2; d++) o->tempo_least[d] = __atomic_exchange_n(&g_now.tempo_least[d], UINT32_MAX, __ATOMIC_RELAXED);
    o->window_ms = UINT32_MAX;
    for (int x = 0; x < g_decks; x++) {
        const struct xd_deck *k = &xd_deck[x]; uint32_t p = k->place > 0 ? (uint32_t)k->place : 0, to = k->to;
        if (!k->play || (k->len && to >= k->len)) continue;
        uint32_t ms = to > p ? (to - p) / (XD_RATE / 100) * 10 : 0;
        if (ms < o->window_ms) o->window_ms = ms;
    }
}
void xd_load_info(int x, struct xd_load_info *o)
{
    const struct xd_deck *k = &xd_deck[x]; const char *format = k->format;      /* k->d is the decoder's alone */
    *o = (struct xd_load_info){ k->f.got, k->f.read_ms, k->f.worst_ms, k->wait_ms, k->ready_ms, k->hungry, format ? format : "no song" };
}
void xd_real_deck(int d, struct xd_real *o)
{
    uint32_t pe, v, player, r, vt, file, info, len = 0, state, id, ahead[7]; int kind;
    struct rrp_transport t = { 0, 0, 0 };
    *o = (struct xd_real){ -1, -1, 0, 0, 0, 0 };
    int timed = !rrp_deck_transport(d, &t, &v) && t.total_ms > 0;
    o->playing = timed && t.playing;
    if (rrp_deck_rec(d, &state, &kind, &id)) return;
    if (state == RRP_DECK_LOADING) { o->needs = 1; return; }                /* it loads */
    if (state != RRP_DECK_LOADED) return;
    o->loaded = o->needs = 1;                                /* as long as we do not know better */
    if (rrp_peek_word(PE_CELL, &pe) || !pe || rrp_peek_word(pe + PE_PLAYERS, &v) || !v || rrp_peek_word(v + 4u * (unsigned)d, &player) || !player) return;
    if (!rrp_peek_word(player + PLAYER_TSM + TSM_FGPR, &r) && r && !rrp_peek_word(r, &vt) && vt == FGPR_VPTR) {
        g_watch[d] = xd_run ? player + PLAYER_TSM : 0;
        o->tempo = xd_tempo_waiting(player + PLAYER_TSM);
    }
    if (rrp_peek_word(player + PLAYER_PCMREADER, &r) || !r || rrp_peek_word(r, &vt) || vt != PCMR_VPTR || rrp_peek(r + PCMR_POSITION, ahead, sizeof ahead)) return;
    if (!rrp_peek_word(r + PCMR_FILE, &file) && file && !rrp_peek_word(file + PCMR_FILE_INFO, &info) && info) rrp_peek_word(info + PCMR_INFO_LENGTH, &len);
    o->ahead = (int32_t)ahead[(PCMR_AHEAD - PCMR_POSITION) / 4];
    o->at_end = o->ahead >= 0 && ((len && ahead[0] + (uint32_t)o->ahead + NEAR_END >= len) || (timed && ((int64_t)o->ahead + NEAR_END) * 10 >= ((int64_t)t.total_ms - t.elapsed_ms) * 441));
    o->needs = !o->at_end && o->ahead < PLENTY;
}
