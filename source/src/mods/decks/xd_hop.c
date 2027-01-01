/* xd_hop.c -- ExtendRR, extra decks: jumps and loops, the part that makes them. The calls: xd_hop.h, xd_hop_ask.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The tempo engine never jumps. A new place is a new start for it, and Master Tempo needs up to 0.3 s for that. So it reads one
 * long line of sound that only goes on, and this file says which frame of the song each frame of the line is: pieces, each "from
 * the line's frame v on it is the song's r and on", a loop being a piece that goes round between in and out for ever. A jump is one more
 * piece. It has to begin after everything that was read already (read_to), and that is all there is to wait for.
 *   Without Master Tempo the blocks made ahead cost little, so all but the next KEEP of them are thrown away and made again: a jump
 * is heard 46 ms after the press. With it nothing can be made again, and the jump comes where Master Tempo has read to.
 *   The joint. In the last XD_FADE frames before it (5.8 ms) the old sound goes over into what comes before the new place, so from
 * the new place on, a kick for instance, every sample is the song's own.
 *   Decoded before. The window (xd_load.c) stays around the old place until the joint is passed. So every place a piece goes to is a
 * landing of its own: 1.5 s of sound, by the decoder's thread, from the window if that has it. No piece begins before its landing is there,
 * so nothing is ever silent or old. Hot cues have theirs from the moment the song is in. After a joint the window moves, takes over
 * what the landing has, and goes on from there. A loop that fits into the window stays in it and is decoded once.
 *
 * Threads: the pieces are changed only by the one that works ahead, under the deck's lock; it and Master Tempo's worker read under it, so
 * a frame is never read twice in two ways. Landings go FREE, WANT (the one ahead), READY or BAD (the decoder), FREE. The audio
 * thread knows nothing of all this: it takes blocks.
 */
#include "xd_int.h"

#define KEEP 32u                                 /* blocks, 46 ms: on the player the one that works ahead was up to 23 of them behind (dc_guard.c) */
#define MOST 32768                               /* Master Tempo's worker never reads further than this ahead of the place */
#define TAIL 40                                  /* xd_vary.c reads so many frames past the end of a block, or fewer */
#define FAR  (INT32_MAX / 2)
enum { FREE, WANT, READY = XD_LAND_READY, BAD };
static int stage(const struct xd_land *l) { return __atomic_load_n(&l->st, __ATOMIC_ACQUIRE); }
static void set_stage(struct xd_land *l, int st) { __atomic_store_n(&l->st, st, __ATOMIC_RELEASE); }

static pthread_mutex_t g_line[XD_MAX] = { PTHREAD_MUTEX_INITIALIZER, PTHREAD_MUTEX_INITIALIZER };
static const char *g_has[XD_MAX]; static uint32_t g_waited; static const char *g_by;          /* the last two: of the one that works ahead alone */
void xd_hop_lock_by(struct xd_deck *k, const char *who)
{
    int x = (int)(k - xd_deck);
    if (pthread_mutex_trylock(&g_line[x])) {
        const char *by = __atomic_load_n(&g_has[x], __ATOMIC_RELAXED); long t = xd_us();
        pthread_mutex_lock(&g_line[x]);
        if (pthread_equal(pthread_self(), k->t.owner)) { g_waited += (uint32_t)(xd_us() - t); g_by = by; }
    }
    __atomic_store_n(&g_has[x], who, __ATOMIC_RELAXED);
}
uint32_t xd_hop_waited(const char **by) { uint32_t us = g_waited; *by = us ? g_by : NULL; g_waited = 0; return us; }
void xd_hop_unlock(struct xd_deck *k) { pthread_mutex_unlock(&g_line[k - xd_deck]); }

/* ---- the line ---- */
struct run { int32_t r, n, next, before; };      /* here it is the song's r; n frames of the song follow each other, then comes next; frames since the last joint */
static struct run run_of(const struct xd_hop *h, int np, int32_t v)      /* by its first np pieces */
{
    int i = np - 1;
    while (i > 0 && h->p[i].v > v) i--;
    const struct xd_piece *p = &h->p[i]; int32_t d = v - p->v;
    struct run u = { p->r + d, FAR, 0, d >= 0 ? d : FAR };
    if (p->out > p->in) {
        if (u.r >= p->out) { int32_t q = (u.r - p->in) % (p->out - p->in); u.r = p->in + q; if (q < u.before) u.before = q; }
        u.n = p->out - u.r; u.next = p->in;
    }
    if (i + 1 < np && h->p[i + 1].v - v <= u.n) { u.n = h->p[i + 1].v - v; u.next = h->p[i + 1].r; }
    return u;
}
static struct run run_at(const struct xd_hop *h, int32_t v) { return run_of(h, h->np, v); }
int32_t xd_hop_wrap(int32_t r, int32_t in, int32_t out) { return out > in && r >= out ? in + (r - in) % (out - in) : r; }
static int plain(const struct xd_hop *h) { return h->np == 1 && h->p[0].to < 0 && h->p[0].out <= h->p[0].in; }       /* no joint and no landing anywhere near: the window alone */
int32_t xd_hop_was(const struct xd_hop *h, int32_t v) { return run_at(h, v).r; }
int32_t xd_hop_at(struct xd_deck *k, int32_t v) { xd_hop_lock(k); int32_t r = run_at(&k->h, v).r; xd_hop_unlock(k); return r; }
int xd_hop_length(void *deck)                    /* for the tempo engine: where the line ends, as far as anybody knows */
{
    struct xd_deck *k = deck; uint32_t n = k->len;
    return n && !k->h.hopped ? (int)n : FAR;
}

/* ---- its sound. The lock is held ---- */
static const struct xd_land *land_with(const struct xd_hop *h, int32_t r)
{
    for (int i = 0; i < XD_LANDS; i++) { const struct xd_land *l = &h->land[i]; if (stage(l) == READY && r >= l->at && r < l->at + l->n) return l; }
    return NULL;
}
static void song(struct xd_deck *k, int32_t r, xd_f2 *o, int32_t n)
{
    while (n > 0) {
        const struct xd_land *l = r < 0 ? NULL : land_with(&k->h, r); int32_t m = n;
        if (l) { if (m > l->at + l->n - r) m = l->at + l->n - r; memcpy(o, l->s + (r - l->at), (size_t)m * sizeof *o); }
        else if (r < 0) { if (m > -r) m = -r; memset(o, 0, (size_t)m * sizeof *o); }
        else xd_win_read(k, r, o, m);
        if (r >= 0) xd_stems_segment(k, r, o, m);            /* before a joint's own crossfade */
        r += m; o += m; n -= m;
    }
}
static int there(const struct xd_deck *k, int32_t a, int32_t b)
{
    uint32_t len = k->len; const struct xd_land *l;
    if (a < 0) a = 0;
    if (len && b > (int32_t)len) b = (int32_t)len;
    while (a < b) {
        if ((l = land_with(&k->h, a))) { a = l->at + l->n; continue; }
        if (!xd_win_has(k, a, a + 1)) return 0;
        a = (int32_t)__atomic_load_n(&k->to, __ATOMIC_ACQUIRE);
    }
    return 1;
}
int xd_hop_read(void *deck, int32_t v, xd_f2 *out, int n)
{
    struct xd_deck *k = deck; struct xd_hop *h = &k->h;
    xd_hop_lock(k);
    xd_stems_begin(k);
    if (v + n > h->read_to) h->read_to = v + n;
    if (plain(h)) { int32_t r = h->p[0].r + (v - h->p[0].v); int rc = xd_stems_plain(k, r, out, n); xd_hop_unlock(k); return rc; }
    for (int32_t left = n; left > 0; ) {
        struct run u = run_at(h, v); int32_t m = left < u.n ? left : u.n;
        song(k, u.r, out, m);
        if (u.next != u.r + u.n && u.n < FAR) {
            int32_t f = u.before < XD_FADE && u.before + u.n < XD_FADE ? u.before + u.n : XD_FADE, a = u.n > f ? u.n - f : 0, c = m - a;         /* the fade: the last f before the joint; a: where it begins from here */
            if (c > 0) {
                song(k, u.next - (u.n - a), h->fade, c);
                for (int32_t i = 0; i < c; i++) {
                    float w = ((float)(f - (u.n - a) + i) + 0.5f) / (float)f;
                    out[a + i].l += (h->fade[i].l - out[a + i].l) * w; out[a + i].r += (h->fade[i].r - out[a + i].r) * w;
                }
            }
        }
        v += m; out += m; left -= m;
    }
    xd_hop_unlock(k);
    return n;
}
int xd_hop_has(struct xd_deck *k, int32_t from, int32_t to)              /* the line from .. to is decoded, or the song begins or ends in it */
{
    struct xd_hop *h = &k->h; int all = 1;
    xd_hop_lock(k);
    if (plain(h)) { int32_t d = h->p[0].r - h->p[0].v; xd_hop_unlock(k); return xd_win_has(k, from + d, to + d); }
    for (int32_t v = from; all && v < to; ) {
        struct run u = run_at(h, v); int32_t m = to - v < u.n ? to - v : u.n;
        all = there(k, u.r, u.r + m); v += m;
    }
    xd_hop_unlock(k);
    return all;
}
/* Where the window has to be: around v; but as long as the tempo engine may still look back over a joint, before the oldest of those.
 * What lies after a joint is in its landing till then. XD_STAYS is what the engine looks back and what cut() goes back, together */
int32_t xd_hop_place(struct xd_deck *k, int32_t v)
{
    const struct xd_hop *h = &k->h;
    xd_hop_lock(k);
    int32_t r = run_at(h, v).r;
    if (!plain(h)) for (int32_t at = v; ; ) {
        int32_t before = run_at(h, at).before;
        if (before >= XD_STAYS - (v - at)) break;
        at -= before;                            /* the joint */
        int32_t was = run_at(h, at - 1).r;
        if (was + 1 != run_at(h, at).r) r = was;
        at--;
    }
    xd_hop_unlock(k);
    return r;
}

/* ---- landings: the decoder's thread ---- */
static void win_copy(const struct xd_deck *k, int32_t r, xd_f2 *o, int32_t n)
{
    while (n > 0) { uint32_t at = (uint32_t)r & (XD_WIN - 1); int32_t m = n < (int32_t)(XD_WIN - at) ? n : (int32_t)(XD_WIN - at); memcpy(o, k->win + at, (size_t)m * sizeof *o); r += m; o += m; n -= m; }
}
/* A piece of one that is wanted: 1 = done, there may be more. The sound that plays goes first: a jump's landing is begun with 1.5 s
 * decoded ahead of the place and left with half a second, that of a hot cue nobody pressed yet with 5.5 and 2.5, so that LOAD does not wait for it. Each change costs
 * an MP3 a run-up of 20 frames, so not one piece here and one there */
int xd_land_fill(struct xd_deck *k, int32_t place)
{
    static const uint8_t ORDER[XD_LANDS] = { 8, 9, 10, 11, 12, 0, 1, 2, 3, 4, 5, 6, 7 };
    struct xd_hop *h = &k->h; uint32_t p = place < 0 ? 0 : (uint32_t)place, len = k->len, lim = (uint32_t)h->lim; int did = 0;
    int32_t ahead = xd_win_low(k, p) ? -1 : (len && k->to >= len) || (lim >= p + XD_HOP_MORE && k->to >= lim) ? INT32_MAX : (int32_t)(k->to - p);
    for (int o = 0; o < XD_LANDS; o++) {
        int i = ORDER[o]; struct xd_land *l = &h->land[i];
        if (stage(l) != WANT) continue;
        if (ahead < (i < XD_CUES && !(h->urgent & 1u << i) ? h->fills ? 2 : 5 : h->fills ? 0 : 1) * XD_RATE + XD_RATE / 2) continue;
        int32_t at = l->at + l->n, n = XD_LAND - l->n; int got;
        if (at >= (int32_t)k->from && at < (int32_t)k->to) { if (n > (int32_t)k->to - at) n = (int32_t)k->to - at; win_copy(k, at, l->s + l->n, n); got = n; }
        else got = xd_dec_read44(&k->d, (uint32_t)at, l->s + l->n, n < 1152 ? n : 1152);
        if (got == XD_NOT_YET && !k->why) continue;              /* not read from the stick yet */
        if (got > 0) l->n += got;
        if (!got && (uint32_t)at < k->len) k->len = (uint32_t)at;            /* fewer frames than its header says */
        if (got <= 0 || l->n == XD_LAND) set_stage(l, got < 0 ? BAD : READY);
        did = 1;
        break;
    }
    h->fills = did;
    return did;
}
uint32_t xd_land_take(struct xd_deck *k, uint32_t at)        /* the window begins anew at this frame: what a landing has from there on. -> its end */
{
    struct xd_land l = { 0 };
    xd_hop_lock(k);
    const struct xd_land *q = land_with(&k->h, (int32_t)at);
    if (q) l = *q;                               /* somebody may free it now, but only this thread writes sound into it */
    xd_hop_unlock(k);
    if (!q) return at;
    for (int32_t r = (int32_t)at, end = l.at + l.n; r < end; ) {
        uint32_t w = (uint32_t)r & (XD_WIN - 1); int32_t m = end - r < (int32_t)(XD_WIN - w) ? end - r : (int32_t)(XD_WIN - w);
        memcpy(k->win + w, l.s + (r - l.at), (size_t)m * sizeof *k->win); r += m;
    }
    return (uint32_t)(l.at + l.n);
}

/* ---- landings: the thread that works ahead, with the lock ---- */
static int want(struct xd_land *l, int32_t r)
{
    if (!l->s) { void *p = mmap(NULL, XD_LAND * sizeof *l->s, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (p == MAP_FAILED) return -1; l->s = p; }
    l->at = r > XD_LOOKS ? r - XD_LOOKS : 0; l->n = 0;
    set_stage(l, WANT);
    return 0;
}
static int land(struct xd_hop *h, int32_t r)     /* one with the song around r -> its number; -1 = none is free, -2 = it cannot be had */
{
    int32_t a = r > XD_FADE ? r - XD_FADE : 0;
    for (int i = 0; i < XD_LANDS; i++) {
        const struct xd_land *l = &h->land[i]; int st = stage(l);
        if (st != FREE && a >= l->at && r + XD_STAYS + 20000 <= l->at + XD_LAND) return st == BAD ? -2 : i;
    }
    for (int i = XD_CUES; i < XD_LANDS; i++) if (stage(&h->land[i]) == FREE) return want(&h->land[i], r) ? -2 : i;
    return -1;
}
static int ready(const struct xd_hop *h, int i) { return i < 0 || stage(&h->land[i]) == READY; }
static void tidy(struct xd_deck *k)
{
    struct xd_hop *h = &k->h; int32_t pos = k->t.pos, back = k->heard_v < pos ? k->heard_v : pos; uint32_t used = 0;
    while (h->np > 1 && back - XD_LOOKS > h->p[1].v) {
        if (h->p[1].to < 0) h->p[1].to = h->p[0].to;         /* it went on in the same sound: the window may not have that yet */
        h->np--; memmove(h->p, h->p + 1, (size_t)h->np * sizeof *h->p);
    }
    struct xd_piece *p = &h->p[h->np - 1]; int32_t r = run_at(h, pos).r; int round = p->out > p->in;
    if (h->np == 1 && p->to >= 0 && pos - XD_STAYS > p->v && xd_win_has(k, r - XD_LOOKS, r + 3 * XD_LOOKS)) p->to = -1;
    for (int i = 0; i < h->np; i++) { if (h->p[i].to >= 0) used |= 1u << h->p[i].to; if (h->p[i].back >= 0) used |= 1u << h->p[i].back; }
    uint32_t soon = 0; if (h->plan.on) { if (h->plan.to >= 0) soon |= 1u << h->plan.to; if (h->plan.back >= 0) soon |= 1u << h->plan.back; }
    h->urgent = soon; used |= soon;
    for (int i = XD_CUES; i < XD_LANDS; i++) if (!(used & 1u << i) && stage(&h->land[i]) >= READY) set_stage(&h->land[i], FREE);
    if (h->cues_new && !k->want) {
        h->cues_new = 0;                         /* one whose old landing is still being filled, or in use: next time */
        for (int i = 0; i < XD_CUES; i++) {
            struct xd_land *l = &h->land[i]; int st = stage(l), a = h->c[i].at > XD_LOOKS ? h->c[i].at - XD_LOOKS : 0;
            if (h->c[i].set ? st != FREE && l->at == a : st == FREE) continue;
            if (st == WANT || used & 1u << i) { h->cues_new = 1; continue; }
            if (h->c[i].set) want(l, h->c[i].at); else set_stage(l, FREE);
        }
    }
    h->lim = round && p->out + (int32_t)XD_HOP_MORE - (p->in - XD_LOOKS) <= (int32_t)XD_WIN ? p->out + (int32_t)XD_HOP_MORE : 0;
}

/* ---- a jump or a loop that was asked for ---- */
/* The first frame of the line a piece can begin at. *cut: the block from which on they have to be made again for that, 0 = none */
static int32_t first_free(struct xd_deck *k, uint32_t *cut)
{
    if (k->h.read_to > k->t.pos + MOST) k->h.read_to = k->t.pos + MOST;          /* Master Tempo's worker may have said so for the place before */
    int32_t first = k->h.read_to + XD_FADE; uint32_t at = __atomic_load_n(&k->out, __ATOMIC_ACQUIRE) + KEEP;
    const struct xd_block *b = &k->ring[at % XD_AHEAD];
    *cut = 0;
    if (k->t.mt != 1 && (int32_t)(k->in - at) > 0 && b->turn == k->turn && b->plain && b->v + TAIL + XD_FADE < first) { *cut = at; first = b->v + TAIL + XD_FADE; }
    return first;
}
static int cut(struct xd_deck *k, uint32_t at)
{
    uint32_t in = k->in; const struct xd_block *b = &k->ring[at % XD_AHEAD];
    __atomic_store_n(&k->in, at, __ATOMIC_SEQ_CST);
    if ((int32_t)(__atomic_load_n(&k->out, __ATOMIC_SEQ_CST) - at) >= 0) { __atomic_store_n(&k->in, in, __ATOMIC_SEQ_CST); return 0; }       /* we stood still for 46 ms: they are played as they are */
    k->t.pos = b->v; k->t.frac = b->frac; k->h.read_to = b->v + TAIL; k->made_all = 0;
    return 1;
}
static void try(struct xd_deck *k)
{
    struct xd_hop *h = &k->h; struct xd_plan *p = &h->plan; uint32_t c; int round = p->out > p->in;
    int32_t v = first_free(k, &c), r;
    if (p->jump) {
        if (p->every > 0) { while (p->first < v) p->first += p->every; v = (int32_t)(p->first + 0.5); }
        r = p->r;
    } else {
        if (p->r + (v - p->v) < 0) v = p->v - p->r;              /* before the song's first frame there is nothing */
        r = xd_hop_wrap(p->r + (v - p->v), p->in, p->out);
    }
    int n = h->np;
    while (n > 1 && h->p[n - 1].v >= v) n--;     /* one that was to begin then or later never does. What it had is not there either: a second press often comes to the same frame */
    int32_t old = run_of(h, n, v).r;
    if (p->slip && k->len && r >= (int32_t)k->len - XD_FADE) r = old;            /* the song is shorter than it said */
    if (k->len && (old >= (int32_t)k->len || r >= (int32_t)k->len - XD_FADE)) { p->on = 0; return; }         /* the song is over before that */
    int to = old == r ? -1 : land(h, r), back = round ? land(h, p->in) : -1;
    if (to == -2 && p->slip) { r = old; to = -1; }           /* the stick is out, say: only out of the loop, then */
    if (to == -2 || back == -2) { p->on = 0; h->failed++; return; }
    p->to = (int8_t)to; p->back = (int8_t)back;
    if ((old != r && to < 0) || (round && back < 0) || !ready(h, to) || !ready(h, back)) return;
    if (n == XD_PIECES || (v - XD_FADE < h->read_to && !(c && cut(k, c)))) return;
    h->p[n] = (struct xd_piece){ v, r, p->in, p->out, p->to, p->back, p->cue }; h->np = n + 1;
    h->hopped = 1; h->jumps++; p->on = 0; p->to = p->back = -1;
}
int xd_hop_step(struct xd_deck *k)               /* before blocks are made; 1 = something waits, look again soon */
{
    xd_hop_lock(k);
    if (!k->play || k->ended) k->h.plan.on = 0;
    tidy(k);
    if (k->h.plan.on && !xd_hand_wants(k)) try(k);           /* a jump waits until the hand has let go */
    int on = k->h.plan.on;
    xd_hop_unlock(k);
    return on;
}

/* ---- another place, another song ---- */
static void anew(struct xd_hop *h) { h->np = 1; h->p[0] = (struct xd_piece){ 0, 0, 0, 0, -1, -1, -1 }; h->plan.on = 0; h->plan.to = h->plan.back = -1; h->read_to = -FAR; h->lim = 0; h->hopped = 0; }
void xd_hop_new_place(struct xd_deck *k) { xd_hop_lock(k); anew(&k->h); tidy(k); xd_hop_unlock(k); }
void xd_hop_gone(struct xd_deck *k)              /* the thread that works ahead: the song is gone, and the decoder waits until we have said so */
{
    xd_hop_lock(k);
    anew(&k->h);
    for (int i = 0; i < XD_LANDS; i++) set_stage(&k->h.land[i], FREE);
    xd_hop_unlock(k);
}
void xd_hop_forget(struct xd_deck *k, uint32_t bpm_x100)     /* another song was asked for: of the old one's beats and cues nothing counts */
{
    struct xd_hop *h = &k->h; double *was;
    xd_hop_lock(k);
    was = h->g.at; h->g = (struct xd_grid){ 0, NULL, bpm_x100 ? XD_RATE * 6000. / bpm_x100 : 0 };
    memset(h->c, 0, sizeof h->c); h->cues_new = 0; h->set = 0; h->last_in = h->last_out = 0; h->plan.on = 0;
    xd_hop_unlock(k);
    free(was);
}
void xd_hop_clear(struct xd_deck *k)             /* before the threads run, and again when a stopped engine is cleared: the line's lock keeps a tempo worker out */
{
    struct xd_hop *h = &k->h; xd_f2 *s[XD_LANDS];
    xd_hop_lock(k);
    free(h->g.at);
    for (int i = 0; i < XD_LANDS; i++) s[i] = h->land[i].s;
    memset(h, 0, sizeof *h); anew(h);
    for (int i = 0; i < XD_LANDS; i++) h->land[i].s = s[i];
    xd_hop_unlock(k);
}
int xd_hop_give_back(struct xd_deck *k)          /* the memory; the addresses stay. n is how much of it was filled */
{
    int n = 0;
    xd_hop_lock(k);
    for (int i = 0; i < XD_LANDS; i++) { struct xd_land *l = &k->h.land[i]; if (l->s) madvise(l->s, XD_LAND * sizeof(xd_f2), MADV_DONTNEED); n += l->n; l->n = 0; }
    xd_hop_unlock(k);
    return n * (int)sizeof(xd_f2);
}
