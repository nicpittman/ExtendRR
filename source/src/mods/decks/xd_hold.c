/* xd_hold.c -- ExtendRR, extra decks: the emergency loop. The last bars that were heard go round, and the song waits for its turn.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * For the moment when the processor cannot keep up with an extra deck (../deckc/dc_ladder.h). A pause is heard by the whole room; bars that come once
 * more are not, or as something the DJ did. So it is made of FINISHED sound: every block that is played is also kept, after Master Tempo and before EQ
 * and volume, as 16 bits. The loop reads only that: no decoding, no Master Tempo. EQ, volume and crossfader come after it and work as always.
 *
 * How long: 16 bars, or 8 or 4 if there is not so much yet or no memory for it; less only right after a start (2 bars, 1, half of one). They are counted on the
 * song's beats by the place that was kept with each block, so a jump or another tempo in between does no harm.
 *
 * The joints, all between blocks. In: the sound that would have come next goes over into the loop's beginning within XD_FADE frames; with nothing ready it is
 * the last frame's value that does, so there is no step. Round: the last XD_FADE frames of a round go over into what was heard before the beginning of the
 * next. The rounds are 64 frames longer or shorter by turns, so they never leave the beat by more than 32 frames. Out: the last round is played to
 * its end as it was, and the next frame is the song's next frame. The ring was not used up, so that has been waiting there all the time: the thread that works
 * ahead fills it and then rests. The song is so many whole bars later than it would have been, as after any loop, and its phrases still fit.
 *
 * Out at once (XD_NOW), for a hand that wants to do something else: the ring is filled anew from the place in the song that the loop has a moment later, and the same
 * sound goes over into itself.
 *
 * Another tempo meanwhile: the loop is played faster or slower and its pitch goes with it, as on a turntable. Beside the beat would be heard more than that.
 *
 * The memory is taken and written to once by the reader's thread when a song comes (xd_load.c), so the audio thread never meets a page that is not there. Where
 * memory is short it is this that gets smaller, never the song.
 */
#include "xd_int.h"
#include <math.h>
#include <arm_neon.h>

#define HOLD_LEAD   11025                        /* frames, 250 ms: out at once. The first 40 blocks after a new place are made quickly, with Master Tempo too (xd_tempo.c) */
#define HOLD_FULL   (XD_AHEAD / 2)
#define HOLD_FADES  (XD_FADE / XD_BLOCK)
#define HOLD_ONE    0x100000000ull
#define HOLD_CHUNK  16                           /* blocks, 23 ms: so finely the beats are counted; between them the tempo is even */
#define HOLD_LETS_GO 50                          /* ms: the audio thread comes by every 1.5 */
#define LOOK(x)     __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define SAY(x, v)   __atomic_store_n(&(x), v, __ATOMIC_RELEASE)
#define EASY(x)     __atomic_load_n(&(x), __ATOMIC_RELAXED)

/* ---- the memory: the reader's thread, while nothing of this deck plays ---- */
static uint32_t hold_blocks(double beats, uint32_t bpm_x100)         /* of the song at -8 %: slower ones get fewer bars */
{
    const double n = beats * XD_RATE * 6000. / (bpm_x100 >= 4000 && bpm_x100 <= 30000 ? bpm_x100 : 12000) / 0.92 / XD_BLOCK + 2 * HOLD_CHUNK;
    return n > XD_KEPT_MOST ? XD_KEPT_MOST : (uint32_t)n;
}
void xd_hold_room(struct xd_deck *k, uint32_t bpm_x100, int left_mb)            /* left_mb: what is over once the song is here; below 0 = cannot tell */
{
    struct xd_hold *h = &k->hold; uint32_t n = 0;
    if (!h->s) { void *p = mmap(NULL, XD_KEPT_MOST * sizeof *h->s, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (p == MAP_FAILED) return; h->s = p; }          /* none: then there is no such loop, and the ladder goes on without it */
    for (double beats = 64; beats >= 8; beats /= 2) { n = hold_blocks(beats, bpm_x100); if (left_mb < 0 || (n * sizeof *h->s) >> 20 < (unsigned)left_mb) break; }
    SAY(h->room, 0);
    /* until the audio thread has seen it, for it may be in the middle of a block. When no sound goes out nobody writes there */
    for (int i = 0; i < HOLD_LETS_GO && LOOK(h->took); i++) usleep(1000);
    if (n > h->there) memset(h->s + h->there, 0, (n - h->there) * sizeof *h->s);
    else if (n < h->there) madvise(h->s + n, (h->there - n) * sizeof *h->s, MADV_DONTNEED);
    h->there = n; SAY(h->room, n);
}
uint32_t xd_hold_give_back(struct xd_deck *k)    /* bytes */
{
    struct xd_hold *h = &k->hold; const uint32_t n = h->there;
    SAY(h->room, 0); h->there = 0;
    if (n) madvise(h->s, n * sizeof *h->s, MADV_DONTNEED);
    return n * (uint32_t)sizeof *h->s;
}
void xd_hold_clear(struct xd_deck *k) { struct xd_kept *s = k->hold.s; memset(&k->hold, 0, sizeof k->hold); k->hold.s = s; if (s) madvise(s, XD_KEPT_MOST * sizeof *s, MADV_DONTNEED); }          /* before the threads run */

/* ---- the orders: any thread but the audio thread, one at a time ---- */
/* The deck's beats that were heard, counted back from now: how many blocks ago each of 64, 32 .. 2 of them began. The song's lock is held */
static double blocks_back(const struct xd_hop *hop, const struct xd_hold *h, uint32_t nb, uint32_t has, int *beats)
{
    const struct xd_grid *g = &hop->g; const int known = g->n >= 2 || g->one > 0; const uint32_t room = LOOK(h->room); double sum = 0, best = 0; int next = 2;
    int32_t p1 = EASY(h->s[(nb - 1) % room].pos); double b1 = known ? xd_grid_beat(g, p1) : 0;
    *beats = 0;
    for (uint32_t c = 1; c + HOLD_CHUNK + HOLD_FADES + 1 < has && next <= 64; c += HOLD_CHUNK) {
        const struct xd_kept *q = &h->s[(nb - c - HOLD_CHUNK) % room]; const int32_t p0 = EASY(q->pos); const double way = HOLD_CHUNK * XD_BLOCK * (1 + EASY(q->tempo) / 100000.), off = p1 - p0 - way;
        const double b0 = known ? xd_grid_beat(g, p0) : 0; double n = b1 - b0;
        if (!known) n = way / (XD_RATE / 2); else if (off > way / 8 || off < -way / 8) n = way / (xd_grid_frame(g, b0 + 1) - xd_grid_frame(g, b0));          /* a jump in there: so many beats passed all the same */
        if (n <= 0) break;
        while (next <= 64 && sum + n >= next) { best = c - 1 + HOLD_CHUNK * (next - sum) / n; *beats = next; next *= 2; }
        sum += n; p1 = p0; b1 = b0;
    }
    return best;
}
int xd_hold(int x)
{
    struct xd_deck *k = xd_hop_deck(x);
    if (!k) return XD_W_OFF;
    struct xd_hold *h = &k->hold;
    if (!LOOK(h->room)) return XD_W_MEMORY;
    if (LOOK(h->on) || LOOK(h->ask) != LOOK(h->taken)) return XD_OK;
    if (!k->play || !k->runs || xd_wheel_leads(x)) return XD_W_BUSY;
    const uint32_t has = LOOK(h->has), nb = LOOK(h->nb); int beats = 0; double n = 0;
    if (has > 2 * HOLD_CHUNK && has <= LOOK(h->room)) { xd_hop_lock(k); n = blocks_back(&k->h, h, nb, has, &beats); h->known = k->h.g.n >= 2 || k->h.g.one > 0; xd_hop_unlock(k); }
    if (!beats || n < 8 * HOLD_FADES) return XD_W_NOT_YET;
    h->len = n; h->beats = beats;
    SAY(h->want, XD_STAY); __atomic_add_fetch(&h->ask, 1, __ATOMIC_SEQ_CST);
    return XD_OK;
}
int xd_hold_on(int x, struct xd_hold_look *o)
{
    const struct xd_deck *k = xd_hop_deck(x); const int on = k && LOOK(k->hold.on);
    if (o) *o = on ? (struct xd_hold_look){ k->hold.known ? k->hold.beats : 0, (int)LOOK(k->hold.rounds), (int)(k->hold.len * XD_BLOCK / (XD_RATE / 1000.)) } : (struct xd_hold_look){ 0, 0, 0 };
    return on;
}
int xd_hold_go(int x, int how)
{
    struct xd_deck *k = xd_hop_deck(x);
    if (!k) return XD_W_OFF;
    if (!LOOK(k->hold.on)) return XD_W_BUSY;
    if (LOOK(k->hold.want) != XD_NOW) SAY(k->hold.want, how);            /* a hand is not taken back */
    return XD_OK;
}
void xd_hold_less(int x)                         /* memory is short: half of it, for as long as this song is here. Not while it loops */
{
    struct xd_deck *k = xd_hop_deck(x); struct xd_hold *h = k ? &k->hold : NULL; const uint32_t n = h ? LOOK(h->room) : 0;
    if (n > hold_blocks(8, 0) && !LOOK(h->on) && LOOK(h->took) == n) SAY(h->room, n / 2);
}

/* ---- the thread that works ahead, before make_ahead(). The usual way goes on beside the loop, until the ring is full ---- */
void xd_hold_ahead(struct xd_deck *k)
{
    struct xd_hold *h = &k->hold; const uint32_t room = LOOK(h->room), go = LOOK(h->go_n);
    if (room && LOOK(h->took) == room && h->there > room) { madvise(h->s + room, (h->there - room) * sizeof *h->s, MADV_DONTNEED); h->there = room; }        /* the audio thread keeps to the smaller one now */
    if (go == h->went) return;
    if (LOOK(h->on)) { SAY(h->go_turn, k->turn + 1); xd_new_place(k, h->go_pos); }
    SAY(h->went, go);                            /* last: from now on the turn is the new one */
}

/* ---- the audio thread ---- */
void xd_hold_keep(struct xd_deck *k, const struct xd_block *b, int anew)        /* a block that is heard now */
{
    struct xd_hold *h = &k->hold; const uint32_t room = h->had;
    if (anew || k->w.on) h->have = 0;            /* another place; or a hand turned it, and that is no beat */
    if (!room) return;
    struct xd_kept *q = &h->s[h->nb % room]; const int loud = xd_peak(b->s) >= 32767.f / 32768.f; const float32x4_t one = vdupq_n_f32(loud ? .5f : 1.f);
    q->loud = loud;                              /* so a song of 16 bits comes back as it was, bit for bit */
    for (int i = 0; i < XD_BLOCK; i += 4) {
        const int32x4_t l = vcvtq_n_s32_f32(vmulq_f32(vld1q_f32(&b->s[i].l), one), 31), r = vcvtq_n_s32_f32(vmulq_f32(vld1q_f32(&b->s[i + 2].l), one), 31);
        vst1q_s16(q->s[i], vcombine_s16(vqrshrn_n_s32(l, 16), vqrshrn_n_s32(r, 16)));
    }
    __atomic_store_n(&q->pos, b->pos, __ATOMIC_RELAXED); __atomic_store_n(&q->tempo, k->tempo, __ATOMIC_RELAXED);
    h->last = b->s[XD_BLOCK - 1]; if (h->have < room) h->have++;
    SAY(h->nb, h->nb + 1); SAY(h->has, h->have);
}
static void hold_read(const struct xd_hold *h, uint32_t frame, xd_f2 *o, int n)       /* so many frames of one block; frame: counted as h->nb counts blocks */
{
    const struct xd_kept *k = &h->s[frame / XD_BLOCK % h->had]; const int16_t *q = k->s[frame % XD_BLOCK]; int i = 0; const float one = (k->loud ? 2.f : 1.f) / 32768.f; const float32x4_t f = vdupq_n_f32(one);
    for (; i + 4 <= n; i += 4) {
        const int16x8_t v = vld1q_s16(q + 2 * i);
        vst1q_f32(&o[i].l, vmulq_f32(vcvtq_f32_s32(vmovl_s16(vget_low_s16(v))), f)); vst1q_f32(&o[i + 2].l, vmulq_f32(vcvtq_f32_s32(vmovl_s16(vget_high_s16(v))), f));
    }
    for (; i < n; i++) { o[i].l = (float)q[2 * i] * one; o[i].r = (float)q[2 * i + 1] * one; }
}
static uint32_t hold_round(const struct xd_hold *h, uint32_t r) { return (uint32_t)lrint(r * h->len) - (uint32_t)lrint((r - 1) * h->len); }       /* blocks of round r = 1, 2 .. */
/* The loop from its frame `at` on: over the end of this round into the next one, or, on the way out, into the ring, where the song goes on */
static void hold_sound(const struct xd_deck *k, uint32_t at, uint32_t out, xd_f2 *o, int n)
{
    const struct xd_hold *h = &k->hold; const uint32_t all = h->this * XD_BLOCK, end = h->nb * XD_BLOCK; xd_f2 t[XD_BLOCK];
    while (n > 0) {
        const int over = at >= all; uint32_t i = over ? at - all : at; int m = XD_BLOCK - (int)(i % XD_BLOCK); if (m > n) m = n;
        if (over && h->leaves == 1) memcpy(o, k->ring[(out + i / XD_BLOCK) % XD_AHEAD].s + i % XD_BLOCK, (size_t)m * sizeof *o);
        else {
            hold_read(h, end - (over ? h->next * XD_BLOCK : all) + i, o, m);
            if (!over && h->leaves != 1 && at + XD_FADE >= all) {
                const uint32_t f = at + XD_FADE - all; hold_read(h, end - h->next * XD_BLOCK - XD_FADE + f, t, m);
                for (int j = 0; j < m; j++) { const float w = ((float)(f + (uint32_t)j) + .5f) / XD_FADE; o[j].l += (t[j].l - o[j].l) * w; o[j].r += (t[j].r - o[j].r) * w; }
            }
        }
        at += (uint32_t)m; o += m; n -= m;
    }
}
static void over_into(xd_f2 *x, const xd_f2 *from, xd_f2 still, const xd_f2 *to, int at, int all)      /* from NULL: one value, still; frames at .. of all */
{
    for (int i = 0; i < XD_BLOCK; i++) {
        const xd_f2 a = from ? from[i] : still, b = to[i]; const float w = ((float)(at + i) + .5f) / (float)all;
        x[i].l = a.l + (b.l - a.l) * w; x[i].r = a.r + (b.r - a.r) * w;
    }
}
static int32_t hold_place(const struct xd_hold *h, uint32_t at)      /* the song's frame there */
{
    const uint32_t all = h->this * XD_BLOCK, over = at >= all;
    if (over && h->leaves == 1) return h->r;
    if (over) at -= all;
    const struct xd_kept *q = &h->s[(h->nb - (over ? h->next : h->this) + at / XD_BLOCK) % h->had];
    return q->pos + (int32_t)((float)(at % XD_BLOCK) * (1 + (float)q->tempo / 100000.f));
}
static void lets_go(struct xd_hold *h) { h->runs = 0; h->have = 0; SAY(h->has, 0); SAY(h->on, 0); }
/* 0 = there is no loop, or it has just ended and the ring goes on; 1 = this round's block is in k->now, before EQ and volume; 2 = the same, and it is the last one: it fades
 * out. *out: a block of the ring was used up for a joint */
int xd_hold_take(struct xd_deck *k, uint32_t *out, uint32_t in, uint32_t turn, int there)
{
    struct xd_hold *h = &k->hold; xd_f2 *x = k->now; const uint32_t ask = LOOK(h->ask);
    if (!h->runs) {
        const uint32_t room = LOOK(h->room);
        if (room != h->had) { h->had = room; h->have = 0; SAY(h->has, 0); SAY(h->took, room); }
        if (ask == h->taken) return 0;
        if (k->play && k->runs && there && k->heard_turn == turn && !k->w.on && h->have > (uint32_t)h->len + HOLD_FADES + 1) {
            h->runs = 1; h->at = h->frac = 0; h->fade = h->leaves = h->sure = 0; h->turn = turn; h->r = k->heard_next; h->go = h->out_n = 0;
            SAY(h->rounds, 1); h->this = hold_round(h, 1); h->next = hold_round(h, 2); SAY(h->on, 1);
        }
        SAY(h->taken, ask);                      /* after on: taken and not on = it could not be */
        if (!h->runs) return 0;
    }
    if (!k->runs) { lets_go(h); return 0; }      /* it was paused, and the last block has faded out */
    const int32_t t = k->tempo + k->bend, was = h->s[(h->nb - h->this + h->at / XD_BLOCK) % h->had].tempo; const int want = LOOK(h->want), full = in - *out >= HOLD_FULL || k->made_all;
    const int ends = !k->play || !there || (turn != h->turn && !(h->go && turn == LOOK(h->go_turn)));
    float speed = t == was ? 1.f : (1 + (float)(t > 100000 ? 100000 : t < -99000 ? -99000 : t) / 100000.f) / (1 + (float)was / 100000.f); if (speed > 4.f) speed = 4.f;
    const uint64_t step = speed == 1.f ? HOLD_ONE : (uint64_t)((double)speed * 4294967296.); const uint32_t all = h->this * XD_BLOCK, near = (uint32_t)(speed * (XD_BLOCK / 2));
    /* the way out at the end of this round: decided once, before its last frames go over into the next one */
    if (!h->sure && h->at + 4 * XD_FADE >= all) { h->sure = 1; if (want == XD_AT_END && turn == h->turn && full && !h->leaves) h->leaves = 1; }
    if (h->leaves == 1 && h->at + near >= all && !ends) {
        if ((h->at == all && !h->frac) || in == *out) { lets_go(h); return 0; }              /* frame for frame: the ring goes on in this very round */
        h->leaves = 3;                           /* the tempo has changed: at most 32 frames beside it, so they go over into each other */
    }
    /* out at once: the place is chosen here, and once more if the ring is not there by then */
    if (want == XD_NOW && !h->go && !h->leaves && !ends) {
        uint32_t to = h->at + (uint32_t)(HOLD_LEAD * speed); to -= to % XD_BLOCK; h->go_at = to; h->go = 1; h->go_round = h->rounds;
        h->go_pos = hold_place(h, to); __atomic_add_fetch(&h->go_n, 1, __ATOMIC_SEQ_CST);
    }
    if (h->go && !h->leaves && h->at + (h->rounds != h->go_round ? h->was_all : 0) + near >= h->go_at) { if (turn == LOOK(h->go_turn) && LOOK(h->went) == h->go_n && full) { h->leaves = 2; h->fade = HOLD_FADES; } else { h->go = 0; h->turn = turn; } }

    xd_f2 q[4 * XD_BLOCK + 2]; const uint32_t at = h->at;
    if (step == HOLD_ONE && !h->frac) { hold_sound(k, at, *out, x, XD_BLOCK); h->at += XD_BLOCK; }           /* nearly always */
    else {
        const uint64_t end = h->frac + step * XD_BLOCK; hold_sound(k, at, *out, q, (int)(end >> 32) + 2);
        for (int i = 0; i < XD_BLOCK; i++) {
            const uint64_t p = h->frac + step * (uint64_t)i; const xd_f2 a = q[p >> 32], b = q[(p >> 32) + 1]; const float f = (float)(uint32_t)(p & 0xffffffffu) * (1.f / 4294967296.f);
            x[i].l = a.l + (b.l - a.l) * f; x[i].r = a.r + (b.r - a.r) * f;
        }
        h->at += (uint32_t)(end >> 32); h->frac = (uint32_t)(end & 0xffffffffu);
    }
    if (h->fade < HOLD_FADES) {                  /* in: the ring keeps these blocks, they come at the end */
        const struct xd_block *b = in - *out > (uint32_t)h->fade && turn == h->turn ? &k->ring[(*out + (uint32_t)h->fade) % XD_AHEAD] : NULL;
        over_into(x, b ? b->s : NULL, h->last, x, h->fade++ * XD_BLOCK, XD_FADE);
        if (b) h->last = b->s[XD_BLOCK - 1];
    }
    k->heard = hold_place(h, at); k->heard_next = hold_place(h, h->at);
    if (h->leaves > 1 && !ends) {
        const struct xd_block *b = &k->ring[*out % XD_AHEAD]; const int one = h->leaves == 3;
        over_into(x, x, h->last, b->s, one ? 0 : (h->out_n * XD_BLOCK), one ? XD_BLOCK : XD_FADE);
        k->heard = b->pos; k->heard_next = b->next; k->heard_v = b->v; ++*out;
        if (one || ++h->out_n == HOLD_FADES) { h->out_n = 0; k->heard_turn = k->start = k->opened = turn; k->missed = 0; lets_go(h); return 1; }
    }
    if (h->at >= all && h->leaves != 1) { h->at -= all; h->was_all = all; SAY(h->rounds, h->rounds + 1); h->this = h->next; h->next = hold_round(h, h->rounds + 1); h->sure = 0; }
    return ends ? 2 : 1;
}
