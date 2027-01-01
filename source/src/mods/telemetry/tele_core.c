/* tele_core.c -- ExtendRR: the telemetry recorder's memory and its file. See tele_core.h and FORMAT.md.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "tele_core.h"

#define LOADA(p) __atomic_load_n(p, __ATOMIC_ACQUIRE)
#define STORE(p, v) __atomic_store_n(p, v, __ATOMIC_RELEASE)
#define ADD(p, v) __atomic_fetch_add(p, v, __ATOMIC_RELAXED)

/* ---- keys ---- */
/* A place is taken first and filled after; seq says that it is filled. So a second thread with keys would be safe too. */
void tc_key_put(struct tc_ring *q, unsigned ms, unsigned id, unsigned ch, unsigned op)
{
    unsigned w = __atomic_load_n(&q->w, __ATOMIC_RELAXED);
    do {
        if (w - LOADA(&q->r) >= TC_KEYS) { ADD(&q->lost, 1); return; }
    } while (!__atomic_compare_exchange_n(&q->w, &w, w + 1, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED));
    q->s[w % TC_KEYS].k = (struct tc_rec){ ms, TC_V(TK_KEY, ch == 1 || ch == 2 ? ch : 0, (id & 0xffff) | (ch & 15) << 20 | (op & 15) << 16) };
    STORE(&q->s[w % TC_KEYS].seq, w + 1);
}
int tc_key_get(struct tc_ring *q, unsigned until, struct tc_rec *out)
{
    unsigned r = q->r, there = __atomic_load_n(&q->w, __ATOMIC_RELAXED) - r;
    if (there > q->most) q->most = there;
    if (LOADA(&q->s[r % TC_KEYS].seq) != r + 1 || q->s[r % TC_KEYS].k.ms > until) return 0;
    *out = q->s[r % TC_KEYS].k;
    STORE(&q->r, r + 1);
    return 1;
}

/* ---- records ---- */
static int put(struct tc_store *s, unsigned ms, unsigned v, unsigned spare)
{
    unsigned i = s->n;
    if (i + spare >= s->cap) { s->refused++; return 0; }
    for (; i > s->floor && s->r[i - 1].ms > ms; i--) s->r[i] = s->r[i - 1];                 /* a key that came in while we read the decks: a few places at most */
    if (i && s->r[i - 1].ms > ms) ms = s->r[i - 1].ms;
    s->r[i] = (struct tc_rec){ ms, v };
    STORE(&s->n, s->n + 1);
    if (ms / 60000 != s->minute) { s->minute = ms / 60000; s->in_minute = 0; }
    if (++s->in_minute > s->fullest) s->fullest = s->in_minute;
    return 1;
}
int tc_put(struct tc_store *s, unsigned ms, unsigned kind, unsigned deck, unsigned val) { return put(s, ms, TC_V(kind, deck, val), TC_SPARE); }
int tc_note(struct tc_store *s, unsigned ms, unsigned what, unsigned val) { return put(s, ms, TC_V(TK_NOTE, 0, what | (val > 0xffff ? 0xffff : val) << 8), 0); }

/* A place that follows something says where in the song that happened (telemetry.c writes it 60 ms after a key): it stays. */
#define NEAR_MS 150
static int marks(unsigned k) { return k == TK_KEY || k == TK_LOAD || k == TK_STATE || k == TK_JUMP || k == TK_LOOP; }
static int turns_join(struct tc_rec *a, struct tc_rec b)                /* b into a: the pulses add up, so none is lost */
{
    if (tc_kind(b) != TK_TURN || (a->v ^ b.v) & 0xff0000ffu || b.ms - a->ms > 2000) return 0;
    int sum = (short)(tc_val(*a) & 0xffff) + (short)(tc_val(b) & 0xffff);
    if (sum < -32768 || sum > 32767) return 0;
    a->v = (a->v & 0xff0000ffu) | ((unsigned)sum & 0xffff) << 8;
    return 1;
}
int tc_thin(struct tc_store *s, unsigned now)
{
    unsigned odd[2][8] = { { 0 } }, mark[8] = { 0 }, marked[8] = { 0 }, w = 0, n = s->n;
    if (s->floor) return 0;
    int places = s->thinned < 3;
    if (!places && s->turns >= 3) return 0;
    long open[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };                                  /* the last turn of each deck, while it may still take one */
    for (unsigned i = 0; i < n; i++) {
        struct tc_rec r = s->r[i];
        unsigned k = tc_kind(r), d = tc_deck(r);
        if (marks(k)) { mark[d] = r.ms; marked[d] = 1; }
        if (places && (k == TK_PLACE || k == TK_BEAT)) {
            int stays = k == TK_PLACE && marked[d] && r.ms - mark[d] <= NEAR_MS;
            if (!stays && odd[k == TK_BEAT][d]++ & 1) continue;
        } else if (!places && k == TK_TURN) {
            if (open[d] >= 0 && turns_join(&s->r[open[d]], r)) { open[d] = -1; continue; }
            open[d] = (long)w;
        } else if (!places && k == TK_KEY) open[d] = -1;                /* a press between two turns stays between them */
        s->r[w++] = r;
    }
    if (places) s->thinned++; else s->turns++;
    STORE(&s->n, w);
    tc_note(s, now, TN_THIN, s->thinned + s->turns);
    return 1;
}

/* ---- songs ---- */
int tc_utf8(char *s)
{
    size_t n = strlen(s), i = n;
    while (i && ((uint8_t)s[i - 1] & 0xc0) == 0x80) i--;                /* back to the letter's first byte */
    if (i) {
        uint8_t c = (uint8_t)s[i - 1];
        size_t want = c < 0x80 ? 1 : c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : 2;
        if (n - (i - 1) < want) s[n = i - 1] = 0;
    }
    return (int)n;
}
static uint8_t *le(uint8_t *p, unsigned v, int bytes) { while (bytes--) { *p++ = (uint8_t)v; v >>= 8; } return p; }
static uint8_t *text(uint8_t *p, const char *s) { size_t n = strlen(s); if (n > 255) n = 255; *p++ = (uint8_t)n; memcpy(p, s, n); return p + n; }
int tc_song_put(struct tc_songs *g, const struct tc_song *s)
{
    unsigned np = s->phrases > TC_PHRASES ? TC_PHRASES : s->phrases;
    size_t n = 20 + 4 * np + 3 + strlen(s->title) + strlen(s->artist) + strlen(s->name);
    if (g->used + 4 + n > g->cap) { g->full = 1; return 0; }
    uint8_t *at = g->b + g->used, *p = le(at, (unsigned)n, 4);
    p = le(p, s->nr, 2); *p++ = s->stick; *p++ = s->key;
    p = le(p, s->bpm_x100, 2); p = le(p, np, 2); p = le(p, s->len_ms, 4); p = le(p, s->id, 4); p = le(p, s->file, 4);
    for (unsigned i = 0; i < np; i++) p = le(p, s->phrase[i], 4);
    p = text(text(text(p, s->title), s->artist), s->name);
    STORE(&g->used, (unsigned)(p - g->b));
    return 1;
}

/* ---- the file ---- */
unsigned tc_crc(unsigned c, const void *p, size_t n)
{
    static const unsigned T[16] = { 0, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
                                    0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c };
    const uint8_t *b = p;
    for (c = ~c; n--; b++) { c = T[(c ^ *b) & 15] ^ c >> 4; c = T[(c ^ *b >> 4) & 15] ^ c >> 4; }
    return ~c;
}
struct sink { int (*out)(void *, const void *, size_t); void *ctx; };
static int chunk(const struct sink *o, const char *name, const void *p, unsigned n)
{
    uint8_t h[8], e[4];
    memcpy(h, name, 4); le(h + 4, n, 4);
    le(e, tc_crc(tc_crc(0, h, 8), p, n), 4);
    return o->out(o->ctx, h, 8) || (n && o->out(o->ctx, p, n)) || o->out(o->ctx, e, 4) ? -1 : 0;
}
int tc_file(int (*out)(void *, const void *, size_t), void *ctx, const struct tc_store *s, unsigned n, const struct tc_songs *g, unsigned used, const struct tc_head *h)
{
    struct sink o = { out, ctx };
    uint8_t b[160], *p = b;
    size_t v = strlen(h->versions);
    if (v > 100) v = 100;
    p = le(p, TC_FORMAT, 2); p = le(p, sizeof(struct tc_rec), 2);
    p = le(p, h->session, 4); p = le(p, h->ms, 4); p = le(p, n, 4); p = le(p, h->songs, 4); p = le(p, h->lost, 4);
    p = le(p, h->thinned, 2); p = le(p, h->full, 2);
    memcpy(p, h->versions, v); p += v;
    if (chunk(&o, "RRT1", b, (unsigned)(p - b))) return -1;
    for (unsigned at = 0; at + 4 <= used;) {
        unsigned k = g->b[at] | g->b[at + 1] << 8 | g->b[at + 2] << 16 | (unsigned)g->b[at + 3] << 24;
        if (chunk(&o, "SONG", g->b + at + 4, k)) return -1;
        at += 4 + k;
    }
    for (unsigned i = 0; i < n; i += 512) {                             /* both of ours are little-endian: as it lies in memory */
        unsigned k = n - i < 512 ? n - i : 512;
        if (chunk(&o, "EVTS", s->r + i, k * (unsigned)sizeof(struct tc_rec))) return -1;
    }
    return chunk(&o, "DONE", NULL, 0);
}

/* ---- knobs ---- */
int tc_knob_feed(struct tc_knob *k, unsigned ms, int val)
{
    if (!k->have) { *k = (struct tc_knob){ 1, val, val, ms, ms }; return 1; }
    if (val != k->last) { k->last = val; k->moved = ms; }
    int by = val > k->val ? val - k->val : k->val - val, end = val == 0 || val == 1000;
    if (!by || ms - k->wrote < TC_KNOB_MS) return 0;
    if (by < TC_STEP && !(ms - k->moved >= TC_REST_MS && (by >= TC_REST || end))) return 0;
    k->val = val; k->wrote = ms;
    return 1;
}
